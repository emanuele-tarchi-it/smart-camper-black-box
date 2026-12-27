package it.scbb.companion

import android.app.Application
import android.graphics.Bitmap
import android.graphics.ImageDecoder
import android.net.Uri
import android.provider.OpenableColumns
import android.util.AtomicFile
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import com.goterl.lazysodium.SodiumAndroid
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import scbb.companion.core.CodeError
import scbb.companion.core.DiaryKeys
import scbb.companion.core.Exports
import scbb.companion.core.FileError
import scbb.companion.core.Files
import scbb.companion.core.Fix
import scbb.companion.core.OpenDiary
import scbb.companion.core.Qr
import scbb.companion.core.ReadableError
import scbb.companion.core.RecoveryCode
import java.io.File
import java.io.IOException

/** I file che l'app sa creare. Solo le correzioni sono cifrate. */
enum class Output(val label: String, val extension: String, val mime: String) {
    FIXES("correzioni", "scbc", "application/octet-stream"),
    REFUELS("rifornimenti", "csv", "text/csv"),
    TRIPS("viaggi", "csv", "text/csv"),
    GPX("punti", "gpx", "application/gpx+xml"),
    JSON("completo", "json", "application/json"),
}

class PickedFile(val uri: Uri, val name: String)

/**
 * Codice, chiavi e diario aperto stanno solo qui, in memoria: mai in log, file o stati salvati da Android.
 * Su disco va una cosa sola: le correzioni, cifrate con le chiavi del diario.
 */
class CompanionModel(private val app: Application) : AndroidViewModel(app) {
    // Apertura
    var diaryFile by mutableStateOf<PickedFile?>(null)
    var fixFiles by mutableStateOf<List<PickedFile>>(emptyList())
    var words by mutableStateOf("")
    var qrCode by mutableStateOf<String?>(null)
        private set
    var codeStatus by mutableStateOf<String?>(null)
        private set
    var error by mutableStateOf<String?>(null)
        private set
    var busy by mutableStateOf(false)
        private set
    var progress by mutableFloatStateOf(0f)
        private set

    // Diario aperto
    var diary by mutableStateOf<OpenDiary?>(null)
        private set
    var message by mutableStateOf<String?>(null)
    var notes by mutableStateOf<List<String>>(emptyList())
        private set
    var exportWarned by mutableStateOf(false) // avviso "non cifrato" gia' letto per questo diario
    private var savedUntil by mutableLongStateOf(0) // ora dell'ultima correzione gia' in un file dell'utente
    val unsaved get() = diary?.fixes?.count { it.utc > savedUntil } ?: 0

    private var keys: DiaryKeys? = null
    private var pendingOutput: Output? = null

    /** Un lavoro alla volta. Solo i messaggi scritti da noi: un errore imprevisto non deve mostrare contenuti. */
    private fun work(report: (String) -> Unit, action: suspend () -> Unit) {
        if (busy) return
        busy = true
        viewModelScope.launch {
            try {
                action()
            } catch (e: CancellationException) {
                throw e
            } catch (e: ReadableError) {
                report(e.message!!)
            } catch (_: IOException) {
                report("Il file non si legge o non si scrive più: sceglilo di nuovo.")
            } catch (_: SecurityException) {
                report("Android non permette più di usare quel file: sceglilo di nuovo.")
            } catch (_: Exception) {
                report("Qualcosa non ha funzionato. Riprova: il diario non è stato modificato.")
            } finally {
                busy = false
            }
        }
    }

    fun picked(uri: Uri): PickedFile {
        val name = try {
            app.contentResolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { if (it.moveToFirst()) it.getString(0) else null }
        } catch (_: Exception) { null }
        return PickedFile(uri, name ?: uri.lastPathSegment?.substringAfterLast('/') ?: "file scelto")
    }

    private fun read(uri: Uri): ByteArray {
        val input = app.contentResolver.openInputStream(uri) ?: throw IOException()
        return input.use {
            val out = java.io.ByteArrayOutputStream()
            val buffer = ByteArray(64 * 1024)
            while (true) {
                val n = it.read(buffer)
                if (n < 0) break
                out.write(buffer, 0, n)
                if (out.size() > Files.MAX_BYTES) throw FileError("Il file è troppo grande per essere un diario.")
            }
            out.toByteArray()
        }
    }

    // --- Codice ---
    /** Vero se era un codice SCBB. */
    fun scanned(text: String): Boolean {
        if (!RecoveryCode.isQr(text)) {
            codeStatus = "Questo QR non è un codice di recupero SCBB."
            return false
        }
        qrCode = text
        codeStatus = "Codice letto dal QR."
        return true
    }

    fun readPhoto(uri: Uri) {
        qrCode = null
        codeStatus = "Cerco il QR…"
        work({ codeStatus = it }) {
            val text = withContext(Dispatchers.Default) { qrIn(uri) }
                ?: throw CodeError("Non trovo il QR nella foto. Ritagliala attorno al QR, oppure scrivi le 12 parole.")
            scanned(text)
        }
    }

    // Piu' ingrandimenti: la foto puo' essere enorme, o avere il QR piccolo.
    private fun qrIn(uri: Uri): String? {
        val photo = try {
            ImageDecoder.decodeBitmap(ImageDecoder.createSource(app.contentResolver, uri)) { decoder, info, _ ->
                decoder.allocator = ImageDecoder.ALLOCATOR_SOFTWARE
                val scale = minOf(1.0, 2200.0 / maxOf(info.size.width, info.size.height))
                decoder.setTargetSize(maxOf(1, (info.size.width * scale).toInt()), maxOf(1, (info.size.height * scale).toInt()))
            }
        } catch (_: IOException) {
            throw CodeError("Questa immagine non si apre: prova con un'altra foto, o scrivi le 12 parole.")
        }
        var foreign: String? = null
        for (crop in listOf(1.0, 0.6)) for (size in listOf(800, 1400, 500, 2200)) {
            val w = maxOf(1, (photo.width * crop).toInt())
            val h = maxOf(1, (photo.height * crop).toInt())
            val scale = size.toDouble() / maxOf(w, h)
            if (scale > 3) continue
            val part = Bitmap.createBitmap(photo, (photo.width - w) / 2, (photo.height - h) / 2, w, h)
            val scaled = Bitmap.createScaledBitmap(part, maxOf(1, (w * scale).toInt()), maxOf(1, (h * scale).toInt()), true)
            val pixels = IntArray(scaled.width * scaled.height)
            scaled.getPixels(pixels, 0, scaled.width, 0, 0, scaled.width, scaled.height)
            val text = Qr.fromPixels(pixels, scaled.width, scaled.height)
            pixels.fill(0)
            if (text != null && RecoveryCode.isQr(text)) return text
            foreign = foreign ?: text
        }
        return foreign
    }

    // --- Apertura ---
    fun open() {
        error = null
        progress = 0f
        work({ error = it }) {
            val file = diaryFile ?: throw FileError("Scegli il file del diario, quello che finisce con .dia.")
            val code = words.trim().ifEmpty { qrCode } ?: throw CodeError("Serve il codice: inquadra il QR, scegli la sua foto o scrivi le 12 parole.")
            val chosen = fixFiles
            withContext(Dispatchers.Default) {
                val newKeys = DiaryKeys.from(sodium, RecoveryCode.entropy(code))
                try {
                    val opened = Files.openDiary(newKeys, read(file.uri)) { progress = it }
                    val warnings = mutableListOf<String>()
                    val stored = storedFixes(newKeys, warnings)
                    val loaded = loadFixes(newKeys, chosen, warnings)
                    val fixes = Files.merge(stored, loaded.flatten())
                    if (fixes != stored) store(newKeys, fixes)
                    val until = maxOf(savedMark(newKeys.name), if (loaded.any { it.toSet() == fixes.toSet() }) fixes.lastOrNull()?.utc ?: 0 else 0)
                    val result = OpenDiary(newKeys.name, opened, fixes)
                    withContext(Dispatchers.Main) {
                        keys = newKeys
                        savedUntil = until
                        notes = warnings
                        diary = result
                        message = null
                        forgetCode()
                    }
                } catch (e: Throwable) {
                    newKeys.wipe()
                    throw e
                }
            }
        }
    }

    private fun forgetCode() {
        words = ""
        qrCode = null
        codeStatus = null
        fixFiles = emptyList()
    }

    fun close() {
        if (busy) return
        keys?.wipe()
        keys = null
        diary = null
        exportWarned = false
        notes = emptyList()
        message = null
        error = null
        forgetCode()
    }

    override fun onCleared() {
        keys?.wipe()
    }

    // --- Correzioni ---
    private fun loadFixes(with: DiaryKeys, files: List<PickedFile>, warnings: MutableList<String>) = files.map { file ->
        val result = Files.openFixes(with, read(file.uri))
        if (result.incomplete) warnings += "File di correzioni rovinato o incompleto: ${file.name}. Ne uso la parte leggibile; non cancellarlo."
        result.fixes
    }

    private val folder get() = File(app.filesDir, "correzioni")
    private fun storedFile(name: String) = AtomicFile(File(folder, "$name.scbc"))
    private fun markFile(name: String) = File(folder, "$name.salvate")
    private fun savedMark(name: String) = try { markFile(name).readText().trim().toLong() } catch (_: Exception) { 0L }

    private fun storedFixes(with: DiaryKeys, warnings: MutableList<String>): List<Fix> {
        val file = storedFile(with.name)
        if (!file.baseFile.exists() && !File(file.baseFile.path + ".bak").exists()) return emptyList()
        val result = try { Files.openFixes(with, file.readFully()) } catch (_: Exception) { null }
        if (result == null || result.incomplete) {
            // La copia rovinata resta da parte: la prossima scrittura non la cancella.
            try { file.baseFile.copyTo(File(folder, "${with.name}-rovinato-${System.currentTimeMillis()}.scbc")) } catch (_: Exception) { }
            warnings += "Le correzioni conservate nel telefono sono rovinate, in tutto o in parte. Aggiungi l'ultimo file di correzioni salvato."
        }
        return result?.fixes.orEmpty()
    }

    private fun store(with: DiaryKeys, fixes: List<Fix>) {
        val bytes = Files.writeFixes(with, fixes)
        folder.mkdirs()
        val file = storedFile(with.name)
        val out = file.startWrite()
        try {
            out.write(bytes)
            file.finishWrite(out)
        } catch (e: Exception) {
            file.failWrite(out)
            throw e
        }
    }

    private suspend fun applyFixes(fixes: List<Fix>, done: String) {
        val current = diary ?: return
        val with = keys ?: return
        val (stored, next) = withContext(Dispatchers.Default) {
            val ok = try { store(with, fixes); true } catch (_: Exception) { false }
            ok to OpenDiary(current.name, current.file, fixes)
        }
        diary = next
        message = if (stored) done else "La correzione c'è, ma il telefono non riesce a conservarla: salva subito il file di correzioni."
    }

    fun addFix(body: String) = work({ message = it }) {
        val fixes = diary?.fixes ?: return@work
        applyFixes(fixes + Files.newFix(fixes, body, now()), "Correzione aggiunta.")
    }

    fun addFixFiles(uris: List<Uri>) = work({ message = it }) {
        val fixes = diary?.fixes ?: return@work
        val with = keys ?: return@work
        val warnings = mutableListOf<String>()
        val loaded = withContext(Dispatchers.Default) { loadFixes(with, uris.map(::picked), warnings) }
        applyFixes(Files.merge(fixes, loaded.flatten()), "Correzioni aggiunte.")
        notes = notes + warnings
    }

    // --- Salvataggi ---
    private fun now() = System.currentTimeMillis() / 1000

    fun prepare(output: Output): String {
        pendingOutput = output
        return "${diary?.name}-${output.label}-${Exports.stamp(now())}.${output.extension}"
    }

    fun save(uri: Uri?) {
        val output = pendingOutput
        pendingOutput = null
        if (uri == null) {
            message = "Salvataggio annullato."
            return
        }
        if (output == null || diary == null) {
            error = "Android ha chiuso l'app nel frattempo: il file appena creato è vuoto. Riapri il diario e salva di nuovo."
            return
        }
        work({ message = it }) {
            val current = diary ?: return@work
            val with = keys ?: return@work
            withContext(Dispatchers.Default) {
                val bytes = when (output) {
                    Output.FIXES -> Files.writeFixes(with, current.fixes)
                    Output.REFUELS -> Exports.refuelsCsv(current).toByteArray()
                    Output.TRIPS -> Exports.tripsCsv(current).toByteArray()
                    Output.GPX -> Exports.gpx(current, now()).toByteArray()
                    Output.JSON -> Exports.json(current, now()).toByteArray()
                }
                deliver(uri, bytes)
                if (output == Output.FIXES) current.fixes.lastOrNull()?.let {
                    try { markFile(current.name).writeText("${it.utc}") } catch (_: IOException) { }
                    withContext(Dispatchers.Main) { savedUntil = it.utc }
                }
            }
            message = "File salvato e ricontrollato: ${picked(uri).name}"
        }
    }

    /** Mai sopra un diario o altre correzioni; dopo la scrittura si rilegge tutto. */
    private fun deliver(uri: Uri, bytes: ByteArray) {
        val start = try {
            app.contentResolver.openInputStream(uri)?.use { input -> ByteArray(16).let { it.copyOf(maxOf(0, input.read(it))) } }
        } catch (_: IOException) { null }
        if (start != null && Files.isScbbFile(start)) {
            throw FileError("Lì c'è già un diario o un file di correzioni SCBB: non lo sovrascrivo. Salva con un nome nuovo.")
        }
        (app.contentResolver.openOutputStream(uri, "wt") ?: throw IOException()).use { it.write(bytes) }
        if (!read(uri).contentEquals(bytes)) throw FileError("Il file salvato non torna uguale: riprova, magari in un'altra cartella.")
    }

    companion object {
        private val sodium by lazy { SodiumAndroid() }
    }
}

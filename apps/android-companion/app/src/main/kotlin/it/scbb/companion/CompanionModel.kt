package it.scbb.companion

import android.app.Application
import android.graphics.Bitmap
import android.graphics.ImageDecoder
import android.net.Uri
import android.provider.OpenableColumns
import android.util.AtomicFile
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import com.goterl.lazysodium.SodiumAndroid
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import scbb.companion.core.Archive
import scbb.companion.core.ArchiveFile
import scbb.companion.core.CodeError
import scbb.companion.core.Diary
import scbb.companion.core.DiaryKeys
import scbb.companion.core.Event
import scbb.companion.core.Exports
import scbb.companion.core.FileError
import scbb.companion.core.Files
import scbb.companion.core.Fix
import scbb.companion.core.OpenDiary
import scbb.companion.core.OpenedFile
import scbb.companion.core.PhoneDiary
import scbb.companion.core.Qr
import scbb.companion.core.ReadableError
import scbb.companion.core.RecoveryCode
import scbb.companion.core.Refuel
import java.io.File
import java.io.IOException

/** I file che l'app sa creare. Solo [encrypted] sono cifrati. */
enum class Output(val label: String, val extension: String, val mime: String, val encrypted: Boolean = false) {
    ARCHIVE("copia", "scbb", "application/octet-stream", true),
    FIXES("correzioni", "scbc", "application/octet-stream", true),
    REFUELS("rifornimenti", "csv", "text/csv"),
    TRIPS("viaggi", "csv", "text/csv"),
    GPX("punti", "gpx", "application/gpx+xml"),
    JSON("completo", "json", "application/json"),
}

class PickedFile(val uri: Uri, val name: String)

enum class EventKind(val title: String, val saved: String) {
    DEPART("Partenza", "Partenza salvata."), STOP("Sosta", "Sosta salvata."), ARRIVE("Arrivo", "Arrivo salvato: viaggio concluso."),
    REFUEL("Nuovo rifornimento", "Rifornimento salvato."),
}

/** Un evento che l'utente sta scrivendo. Sta nel modello, non negli stati salvati da Android: contiene un luogo. */
class Draft(val kind: EventKind, now: Long) {
    var time by mutableStateOf(PhoneDiary.showTime(now))
    var place by mutableStateOf("")
    var kilometres by mutableStateOf("")
    var litres by mutableStateOf("")
    var cost by mutableStateOf("")
    var full by mutableStateOf<Boolean?>(null)
    var spot by mutableStateOf<Place?>(null)
    var finding by mutableStateOf(false)
    var status by mutableStateOf<String?>(null)
    var error by mutableStateOf<String?>(null)
}

/**
 * Codice, chiavi e diario aperto stanno solo qui, in memoria: mai in log o stati salvati da Android.
 * Su disco vanno solo cose cifrate: le correzioni e, per chi lo crea, il diario di questo telefono ([PhoneStore]).
 */
class CompanionModel(private val app: Application) : AndroidViewModel(app) {
    // Apertura
    var diaryFile by mutableStateOf<PickedFile?>(null)
    var fixFiles by mutableStateOf<List<PickedFile>>(emptyList())
    var energyFiles by mutableStateOf<List<PickedFile>>(emptyList())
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
    var mapWarned by mutableStateOf(false)
    private var savedUntil by mutableLongStateOf(0) // ora dell'ultima correzione gia' in un file dell'utente
    val unsaved get() = diary?.fixes?.count { it.utc > savedUntil } ?: 0

    private var keys: DiaryKeys? = null
    private var diaryBytes = ByteArray(0)
    private var others: List<ArchiveFile> = emptyList() // registro energia e file sconosciuti: tornano identici nella copia
    val energyCount get() = others.count { it.type == Archive.ENERGY }
    private var pendingOutput: Output? = null

    // Il diario di questo telefono
    private val phone = PhoneStore(File(app.filesDir, "telefono"))
    var ownName by mutableStateOf(phone.name())
        private set
    var ownLocked by mutableStateOf(false) // Android non apre piu' la chiave: servono le 12 parole
        private set
    var own by mutableStateOf(false) // il diario aperto e' quello di questo telefono: qui si scrive
        private set
    var codeKept by mutableStateOf(true)
        private set
    private var copiedRows by mutableIntStateOf(0)
    val uncopied get() = if (own) (diary?.file?.records?.size ?: 0) - copiedRows + unsaved else 0
    var code by mutableStateOf<List<String>?>(null) // mostrato adesso sullo schermo
        private set
    var draft by mutableStateOf<Draft?>(null)
        private set
    private var finding: Job? = null
    private var adoptable: ByteArray? = null // codice di una copia fatta da un telefono, finche' resta aperta
    var canAdopt by mutableStateOf(false)
        private set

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
                if (out.size() > Archive.MAX_BYTES) throw FileError("Il file è troppo grande per essere un diario.")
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
                val entropy = RecoveryCode.entropy(code)
                val kept = entropy.copyOf()
                val newKeys = DiaryKeys.from(sodium, entropy)
                try {
                    val picked = read(file.uri)
                    val archive = if (Archive.isArchive(picked)) Archive.open(picked) else null
                    val bytes = archive?.of(Archive.DIARY)?.single()?.bytes ?: picked
                    val opened = Files.openDiary(newKeys, bytes) { progress = it }
                    val warnings = archive?.problems.orEmpty().toMutableList()
                    val rest = collectOthers(newKeys.name, archive?.files.orEmpty().filter { it.type != Archive.DIARY && it.type != Archive.FIXES })
                    val stored = storedFixes(newKeys, warnings)
                    val inside = archive?.of(Archive.FIXES).orEmpty().map { readFixes(newKeys, it.bytes, it.path, warnings) }
                    val loaded = inside + loadFixes(newKeys, chosen, warnings)
                    val fixes = Files.merge(stored, loaded.flatten())
                    if (fixes != stored) store(newKeys, fixes)
                    val until = maxOf(savedMark(newKeys.name), if (loaded.any { it.toSet() == fixes.toSet() }) fixes.lastOrNull()?.utc ?: 0 else 0)
                    val result = OpenDiary(newKeys.name, opened, fixes)
                    val mine = file.uri == ownUri()
                    if (mine) phone.saveCode(newKeys.name, kept)
                    // Si continua solo cio' che ha scritto un telefono, e solo se qui non c'e' gia' un diario.
                    val adopt = !mine && result.phone && phone.name() == null && rest.isEmpty()
                    withContext(Dispatchers.Main) {
                        others = rest
                        adoptable = if (adopt) kept.copyOf() else null
                        canAdopt = adopt
                        show(newKeys, bytes, result, until, warnings, mine)
                    }
                } catch (e: Throwable) {
                    newKeys.wipe()
                    throw e
                } finally {
                    kept.fill(0)
                }
            }
        }
    }

    private fun show(newKeys: DiaryKeys, bytes: ByteArray, result: OpenDiary, until: Long, warnings: List<String>, mine: Boolean) {
        keys = newKeys
        diaryBytes = bytes
        savedUntil = until
        notes = warnings
        own = mine
        if (mine) {
            ownLocked = false
            codeKept = phone.codeKept(result.name)
            copiedRows = phone.copied(result.name)
        }
        diary = result
        message = null
        forgetCode()
    }

    // --- Diario di questo telefono ---
    private fun ownUri() = phone.name()?.let { Uri.fromFile(phone.file(it)) }

    /** Crea il diario e mostra subito il codice. Non serve altro: si puo' cominciare a scrivere. */
    fun createOwn() {
        error = null
        work({ error = it }) {
            if (phone.name() != null) return@work
            val entropy = PhoneDiary.newCode()
            val words = RecoveryCode.words(entropy)
            withContext(Dispatchers.Default) {
                val newKeys = DiaryKeys.from(sodium, entropy.copyOf())
                try {
                    val bytes = PhoneDiary.start(newKeys)
                    // Prima il codice: un diario senza chiave non servirebbe a nulla.
                    phone.saveCode(newKeys.name, entropy)
                    phone.write(newKeys.name, bytes)
                    val result = OpenDiary(newKeys.name, Files.openDiary(newKeys, bytes), emptyList())
                    withContext(Dispatchers.Main) {
                        ownName = newKeys.name
                        code = words
                        show(newKeys, bytes, result, 0, emptyList(), mine = true)
                    }
                } catch (e: CancellationException) {
                    throw e
                } catch (_: Exception) {
                    newKeys.wipe()
                    throw FileError("Il telefono non riesce a creare il diario. Controlla lo spazio libero e riprova.")
                } finally {
                    entropy.fill(0)
                }
            }
        }
    }

    fun openOwn() {
        error = null
        progress = 0f
        work({ error = it }) {
            val name = phone.name() ?: return@work
            withContext(Dispatchers.Default) {
                val entropy = phone.code(name)
                if (entropy == null) {
                    withContext(Dispatchers.Main) { ownLocked = true }
                    throw CodeError("Android non apre più la chiave di questo diario. Il diario c'è ancora: serve il codice di recupero.")
                }
                val newKeys = DiaryKeys.from(sodium, entropy)
                try {
                    val bytes = phone.read(name)
                    val warnings = mutableListOf<String>()
                    val opened = Files.openDiary(newKeys, bytes) { progress = it }
                    val result = OpenDiary(name, opened, storedFixes(newKeys, warnings))
                    withContext(Dispatchers.Main) { show(newKeys, bytes, result, savedMark(name), warnings, mine = true) }
                } catch (e: Throwable) {
                    newKeys.wipe()
                    throw e
                }
            }
        }
    }

    fun clearError() { error = null }

    /** Prepara la schermata del codice per il diario di questo telefono. */
    fun unlockOwn() {
        ownUri()?.let { diaryFile = PickedFile(it, "il diario di questo telefono") }
        error = null
    }

    fun showCode() = work({ message = it }) {
        val name = diary?.name ?: return@work
        val entropy = withContext(Dispatchers.Default) { phone.code(name) }
            ?: throw CodeError("Android non apre più la chiave: il codice non si può mostrare. Salva subito una copia e usa quello che hai annotato.")
        code = RecoveryCode.words(entropy)
        entropy.fill(0)
    }

    fun hideCode(kept: Boolean) {
        code = null
        val name = diary?.name ?: return
        if (kept) try {
            phone.keepCode(name)
            codeKept = true
        } catch (_: IOException) { }
    }

    /** Dopo aver cambiato telefono o reinstallato l'app: si riprende a scrivere da una copia. */
    fun adopt() = work({ message = it }) {
        val current = diary ?: return@work
        val entropy = adoptable ?: return@work
        if (phone.name() != null) return@work
        withContext(Dispatchers.Default) {
            phone.saveCode(current.name, entropy)
            phone.write(current.name, diaryBytes)
            phone.keepCode(current.name)
            phone.markCopied(current.name, current.file.records.size)
        }
        forgetAdoptable()
        ownName = current.name
        codeKept = true
        copiedRows = current.file.records.size
        own = true
        message = "Ora scrivi qui questo diario."
    }

    private fun forgetAdoptable() {
        adoptable?.fill(0)
        adoptable = null
        canAdopt = false
    }

    private fun addRows(done: String, rows: (OpenedFile) -> List<String>) = work({ message = it }) {
        val current = diary ?: return@work
        val with = keys ?: return@work
        if (!own) return@work
        val (bytes, next) = withContext(Dispatchers.Default) {
            val (bytes, file) = PhoneDiary.append(with, diaryBytes, current.file, rows(current.file))
            try { phone.write(current.name, bytes) } catch (_: IOException) {
                throw FileError("NON SALVATO: il telefono non riesce a scrivere. Controlla lo spazio libero e riprova.")
            }
            bytes to OpenDiary(current.name, file, current.fixes)
        }
        diaryBytes = bytes
        diary = next
        dropDraft()
        message = done
    }

    fun newDraft(kind: EventKind) {
        dropDraft()
        message = null
        draft = Draft(kind, now())
    }

    fun dropDraft() {
        finding?.cancel()
        draft = null
    }

    fun locate() {
        val current = draft ?: return
        if (current.finding) return
        if (!PhonePosition.ready(app)) {
            current.status = "La posizione del telefono è spenta: accendila, oppure salva senza."
            return
        }
        current.finding = true
        current.status = "Cerco la posizione… all'aperto è più facile. Puoi anche salvare senza."
        finding = viewModelScope.launch {
            try {
                val found = try { PhonePosition.find(app) } catch (_: SecurityException) { null }
                if (found != null) current.spot = found
                current.status = if (found == null) "Posizione non trovata. Riprova all'aperto, oppure salva senza." else null
            } finally {
                current.finding = false
            }
        }
    }

    fun saveDraft() {
        val d = draft ?: return
        val view = diary?.view ?: return
        val utc = PhoneDiary.readTime(d.time)
        val km = Diary.readAmount(d.kilometres, 0, PhoneDiary.MAX_KILOMETRES)
        val litres = Diary.readAmount(d.litres, 2, 99_999)
        val cost = Diary.readAmount(d.cost, 2, 999_999)
        val last = PhoneDiary.lastStage(view)
        d.error = when {
            utc == null -> "Data e ora: scrivi come 30/12/2026 14:05."
            utc > now() + 60 -> "L'ora è nel futuro: ricontrollala."
            d.kind != EventKind.REFUEL && utc < last -> "C'è già una tappa del ${PhoneDiary.showTime(last)}: le tappe si scrivono in ordine di tempo."
            litres == null -> "Litri: scrivi un numero come 45,30."
            cost == null -> "Costo: scrivi un numero come 81,90."
            km == null -> "Chilometri: scrivi solo il numero intero, come 123456."
            !PhoneDiary.placeFits(d.place) -> "Il nome del luogo è troppo lungo: accorcialo."
            else -> null
        }
        if (d.error != null || utc == null || km == null || litres == null || cost == null) return
        // Per una tappa i chilometri sono l'odometro; per un rifornimento un suo dato, come nel M5Stack.
        val event = Event(utc, d.spot?.point, if (d.kind == EventKind.REFUEL) 0 else km, d.place)
        addRows(d.kind.saved) { file ->
            when (d.kind) {
                EventKind.DEPART -> listOf(PhoneDiary.depart(event))
                EventKind.STOP -> listOf(PhoneDiary.stop(event))
                EventKind.ARRIVE -> listOf(PhoneDiary.stop(event), PhoneDiary.END)
                EventKind.REFUEL -> PhoneDiary.refuel(file, event, litres, cost, km, d.full)
            }
        }
    }

    fun endTrip() = addRows("Viaggio concluso.") { listOf(PhoneDiary.END) }

    /** Nel diario del telefono si aggiunge una riga; in quello di un M5Stack una correzione a parte. */
    fun complete(refuel: Refuel, body: String) {
        // Una correzione vale dopo tutto il diario: se ce n'e' gia' una, una riga nuova non si vedrebbe.
        val fixed = diary?.fixes.orEmpty().any { it.body.startsWith("RD;r=${refuel.id};") }
        if (own && !fixed) addRows("Rifornimento aggiornato.") { listOf(PhoneDiary.details(body)) } else addFix(body)
    }

    private fun forgetCode() {
        words = ""
        qrCode = null
        codeStatus = null
        fixFiles = emptyList()
        energyFiles = emptyList()
    }

    fun close() {
        if (busy) return
        keys?.wipe()
        keys = null
        dropDraft()
        forgetAdoptable()
        code = null
        own = false
        diary = null
        diaryFile = null
        diaryBytes = ByteArray(0)
        others = emptyList()
        exportWarned = false
        notes = emptyList()
        message = null
        error = null
        forgetCode()
    }

    override fun onCleared() {
        keys?.wipe()
        forgetAdoptable()
    }

    // --- Correzioni ---
    private fun loadFixes(with: DiaryKeys, files: List<PickedFile>, warnings: MutableList<String>) = files.map { file ->
        readFixes(with, read(file.uri), file.name, warnings)
    }

    private fun readFixes(with: DiaryKeys, bytes: ByteArray, name: String, warnings: MutableList<String>): List<Fix> {
        val result = Files.openFixes(with, bytes)
        if (result.incomplete) warnings += "File di correzioni rovinato o incompleto: $name. Ne uso la parte leggibile; non cancellarlo."
        return result.fixes
    }

    /** Lo stesso registro due volte conta una volta: cresce soltanto, quindi vale il piu' lungo. */
    private fun collectOthers(name: String, inside: List<ArchiveFile>): List<ArchiveFile> {
        val found = LinkedHashMap<String, ArchiveFile>()
        for (file in inside + energyFiles.map { ArchiveFile(Archive.pathFor(it.name), Archive.ENERGY, read(it.uri)) }) {
            if (file.type == Archive.ENERGY) Files.checkEnergy(name, file)
            val same = found[file.path]
            if (same == null || same.bytes.size < file.bytes.size) found[file.path] = file
        }
        return found.values.toList()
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
        storedFile(with.name).replace(Files.writeFixes(with, fixes))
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

    private fun addFix(body: String) = work({ message = it }) {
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
                    Output.ARCHIVE -> archive(with, current)
                    Output.FIXES -> Files.writeFixes(with, current.fixes)
                    Output.REFUELS -> Exports.refuelsCsv(current).toByteArray()
                    Output.TRIPS -> Exports.tripsCsv(current).toByteArray()
                    Output.GPX -> Exports.gpx(current, now()).toByteArray()
                    Output.JSON -> Exports.json(current, now()).toByteArray()
                }
                deliver(uri, bytes)
                if (output.encrypted) current.fixes.lastOrNull()?.let {
                    try { markFile(current.name).writeText("${it.utc}") } catch (_: IOException) { }
                    withContext(Dispatchers.Main) { savedUntil = it.utc }
                }
                if (output == Output.ARCHIVE && own) {
                    val rows = current.file.records.size
                    try { phone.markCopied(current.name, rows) } catch (_: IOException) { }
                    withContext(Dispatchers.Main) { copiedRows = rows }
                }
            }
            message = "File salvato e ricontrollato: ${picked(uri).name}"
        }
    }

    private fun archive(with: DiaryKeys, current: OpenDiary): ByteArray {
        val files = mutableListOf(ArchiveFile("vault/${current.name}.dia", Archive.DIARY, diaryBytes))
        if (current.fixes.isNotEmpty()) files += ArchiveFile("vault/${current.name}-correzioni.scbc", Archive.FIXES, Files.writeFixes(with, current.fixes))
        return Archive.write(current.name, files + others, now())
    }

    /** Mai sopra un diario o altre correzioni; dopo la scrittura si rilegge tutto. */
    private fun deliver(uri: Uri, bytes: ByteArray) {
        val start = try {
            app.contentResolver.openInputStream(uri)?.use { input -> ByteArray(16).let { it.copyOf(maxOf(0, input.read(it))) } }
        } catch (_: IOException) { null }
        if (start != null && Files.isScbbFile(start)) {
            throw FileError("Lì c'è già un file SCBB o uno ZIP: non lo sovrascrivo. Salva con un nome nuovo.")
        }
        (app.contentResolver.openOutputStream(uri, "wt") ?: throw IOException()).use { it.write(bytes) }
        if (!read(uri).contentEquals(bytes)) throw FileError("Il file salvato non torna uguale: riprova, magari in un'altra cartella.")
    }

    companion object {
        private val sodium by lazy { SodiumAndroid() }
    }
}

package it.scbb.companion

import android.app.Activity
import android.app.Instrumentation
import android.content.Context
import android.content.Intent
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Rect
import android.media.MediaScannerConnection
import android.net.Uri
import android.os.ParcelFileDescriptor
import android.os.SystemClock
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import androidx.test.uiautomator.By
import androidx.test.uiautomator.BySelector
import androidx.test.uiautomator.Direction
import androidx.test.uiautomator.StaleObjectException
import androidx.test.uiautomator.UiDevice
import androidx.test.uiautomator.UiObject2
import androidx.test.uiautomator.Until
import com.google.zxing.BarcodeFormat
import com.google.zxing.qrcode.QRCodeWriter
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import java.util.regex.Pattern

/**
 * Prova dell'APK su un emulatore, con il diario INVENTATO di tools/check_files.py e il suo codice pubblico.
 * Non dice nulla su un telefono o un diario veri.
 */
@RunWith(AndroidJUnit4::class)
class PhoneTest {
    private val instrumentation = InstrumentationRegistry.getInstrumentation()
    private val context: Context = instrumentation.targetContext
    private val device = UiDevice.getInstance(instrumentation)
    private val folder = File(context.cacheDir, "prova").apply { deleteRecursively(); mkdirs() }
    private fun asset(name: String) = instrumentation.context.assets.open(name).use { it.readBytes() }
    private val diary = File(folder, "f3894d01.dia").apply { writeBytes(asset("f3894d01.dia")) }
    private val code = asset("codice-di-prova.txt").decodeToString().trim().lines().last()

    /** Risposta finta della schermata di scelta dei file; null = usa quella vera di Android. */
    @Volatile private var answer: File? = null
    private val picker = object : Instrumentation.ActivityMonitor() {
        override fun onStartActivity(intent: Intent): Instrumentation.ActivityResult? {
            if (intent.action != Intent.ACTION_OPEN_DOCUMENT && intent.action != Intent.ACTION_CREATE_DOCUMENT) return null
            val file = answer ?: return null
            return Instrumentation.ActivityResult(Activity.RESULT_OK, Intent().setData(Uri.fromFile(file)))
        }
    }

    @Before fun start() {
        File(context.filesDir, "correzioni").deleteRecursively()
        instrumentation.addMonitor(picker)
        context.startActivity(
            context.packageManager.getLaunchIntentForPackage(context.packageName)!!
                .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_CLEAR_TASK),
        )
        find("SCBB Companion")
    }

    @After fun end() = instrumentation.removeMonitor(picker)

    private fun visible() = device.findObjects(By.text(Pattern.compile("(?s).+")))
        .joinToString("\n") { try { "${it.visibleBounds.toShortString()} ${it.text}" } catch (_: Exception) { "-" } }

    private fun find(text: String): UiObject2 {
        // Prima in giu', poi fino in cima e di nuovo in giu'.
        repeat(20) { attempt ->
            device.wait(Until.findObject(By.textContains(text)), if (attempt == 0) 5000 else 500)?.let { return it }
            try {
                device.findObject(By.scrollable(true))?.scroll(if (attempt in 6..12) Direction.UP else Direction.DOWN, 0.5f)
            } catch (_: StaleObjectException) { }
        }
        shot("errore")
        throw AssertionError("Non trovo: $text\nSullo schermo:\n${visible()}")
    }

    private fun tap(text: String) {
        // Mentre la pagina scorre o si apre la tastiera il pulsante si sposta: si tocca solo quando e' fermo.
        var before: Rect? = null
        repeat(15) {
            val now = try { find(text).visibleBounds } catch (_: StaleObjectException) { null }
            if (now != null && now == before) {
                device.click(now.centerX(), now.centerY())
                device.waitForIdle(1500)
                return
            }
            before = now
            SystemClock.sleep(250)
        }
        throw AssertionError("Non sta fermo: $text\n${visible()}")
    }

    /** Nelle schermate di Android, che si ridisegnano da sole: cerca di nuovo finche' il primo trovato e' fermo, poi tocca. */
    private fun touch(vararg what: BySelector) {
        val end = SystemClock.uptimeMillis() + 20_000
        var before: Rect? = null
        while (SystemClock.uptimeMillis() < end) {
            val now = try { what.firstNotNullOfOrNull { device.findObject(it) }?.visibleBounds } catch (_: StaleObjectException) { null }
            if (now != null && !now.isEmpty && now == before) {
                device.click(now.centerX(), now.centerY())
                device.waitForIdle(1500)
                return
            }
            before = now
            SystemClock.sleep(300)
        }
        val described = device.findObjects(By.desc(Pattern.compile("(?s).+")))
            .joinToString("\n") { try { "${it.resourceName}: ${it.contentDescription}" } catch (_: StaleObjectException) { "-" } }
        throw AssertionError("Non trovo: ${what.joinToString()}\nSullo schermo:\n${visible()}\n$described")
    }

    private fun pick(button: String, file: File) {
        answer = file
        tap(button)
        SystemClock.sleep(500)
        answer = null
    }

    private fun shot(name: String) {
        SystemClock.sleep(700)
        println("SCHERMATA $name ${device.displayWidth}x${device.displayHeight}\n${visible()}\nFINE")
        val shots = File(context.filesDir, "shots").apply { mkdirs() }
        File(shots, "$name.png").outputStream().use { instrumentation.uiAutomation.takeScreenshot()?.compress(Bitmap.CompressFormat.PNG, 100, it) }
    }

    private fun typeWords(text: String) {
        find("Oppure scrivi le 12 parole")
        device.findObject(By.clazz("android.widget.EditText")).text = text
        device.waitForIdle(1000)
    }

    private fun openWithWords() {
        pick("Scegli il file .dia", diary)
        find("Scelto: f3894d01.dia")
        typeWords(code)
        tap("Apri il diario")
        find("Diario f3894d01")
    }

    /** Dal pulsante in fondo alla scheda: sullo schermo ce ne possono essere due uguali. */
    private fun completeFirst() {
        tap("Completa")
        find("Litri")
        find("Chilometri del cruscotto")
        val fields = device.findObjects(By.clazz("android.widget.EditText")).sortedBy { it.visibleBounds.top }
        assertEquals("campi: ${visible()}", 3, fields.size)
        fields[0].text = "45,30"
        fields[1].text = "81,90"
        fields[2].text = "100300"
        tap("Sì, pieno")
        tap("Conferma")
        find("Correzione aggiunta")
    }

    private fun qr(text: String, size: Int): Bitmap {
        val matrix = QRCodeWriter().encode(text, BarcodeFormat.QR_CODE, size, size)
        return Bitmap.createBitmap(IntArray(size * size) { if (matrix[it % size, it / size]) 0xFF101010.toInt() else -1 }, size, size, Bitmap.Config.ARGB_8888)
    }

    /** Come una foto: QR storto e decentrato su uno sfondo grigio, in JPEG. Senza testo, solo lo sfondo. */
    private fun photo(name: String, text: String?): File {
        val image = Bitmap.createBitmap(3000, 2250, Bitmap.Config.ARGB_8888)
        Canvas(image).apply {
            drawColor(Color.rgb(120, 116, 108))
            rotate(8f, 1500f, 1125f)
            text?.let { drawBitmap(qr(it, 1000), 850f, 520f, null) }
        }
        return File(context.getExternalFilesDir(null), name).apply { outputStream().use { image.compress(Bitmap.CompressFormat.JPEG, 75, it) } }
    }

    private fun shell(command: String) =
        ParcelFileDescriptor.AutoCloseInputStream(instrumentation.uiAutomation.executeShellCommand(command)).use { it.readBytes().decodeToString() }

    /** Una foto salvata fra le immagini del telefono, scelta con la vera schermata di Android. */
    @Test fun fotoDelQrDallaGalleria() {
        pick("Scegli il file .dia", diary)
        pick("Scegli la foto del QR", photo("vuota.jpg", null))
        find("Non trovo il QR nella foto")
        pick("Scegli la foto del QR", photo("altro.jpg", "https://example.org"))
        find("Questo QR non è un codice di recupero SCBB")

        val saved = "/sdcard/Pictures/qr-scbb.jpg"
        try {
            shell("mkdir -p /sdcard/Pictures")
            shell("cp ${photo("qr-scbb.jpg", "SCBB1 $code").path} $saved")
            val scanned = CountDownLatch(1)
            MediaScannerConnection.scanFile(context, arrayOf(saved), arrayOf("image/jpeg")) { _, _ -> scanned.countDown() }
            scanned.await(10, TimeUnit.SECONDS)
            tap("Scegli la foto del QR")
            // Android riapre l'ultima cartella usata: dal menu si passa alle immagini recenti.
            touch(By.desc("Show roots"))
            touch(By.text("Recent"))
            device.wait(Until.hasObject(By.textContains("qr-scbb")), 5_000)
            shot("9-galleria-android")
            // Android 15 mostra le immagini in una griglia senza nomi: c'e' solo questa, e il codice letto lo conferma.
            touch(By.textContains("qr-scbb"), By.res(Pattern.compile(".*:id/(icon_thumb|thumbnail)")))
            find("Codice letto dal QR")
            tap("Apri il diario")
            find("Diario f3894d01")
        } finally {
            shell("rm -f $saved")
            context.getExternalFilesDir(null)?.listFiles()?.forEach { it.delete() }
        }
        // Nell'area dell'app non resta ne' la foto ne' il codice.
        val left = listOf(context.filesDir, context.cacheDir, context.noBackupFilesDir)
            .flatMap { dir -> dir.walk().onEnter { it != folder && it.name != "shots" }.filter { it.isFile } }
        for (file in left) {
            val bounds = BitmapFactory.Options().apply { inJustDecodeBounds = true }
            BitmapFactory.decodeFile(file.path, bounds)
            assertTrue("immagine rimasta: ${file.name}", bounds.outWidth <= 0)
            assertFalse("codice rimasto: ${file.name}", file.readBytes().decodeToString().contains(code))
        }
    }

    @Test fun giroCompleto() {
        // Errori spiegati, senza aprire nulla.
        tap("Apri il diario")
        find("Scegli il file del diario")
        pick("Scegli il file .dia", diary)
        typeWords(code.split(" ").drop(1).joinToString(" "))
        tap("Apri il diario")
        find("Servono 12 parole: ne vedo 11")
        typeWords("accadere arazzzo ")
        find("La parola 2 non")
        typeWords("")

        // La foto del QR.
        val photo = File(folder, "qr.png")
        photo.outputStream().use { qr("SCBB1 $code", 700).compress(Bitmap.CompressFormat.PNG, 100, it) }
        pick("Scegli la foto del QR", photo)
        find("Codice letto dal QR")
        tap("Apri il diario")
        find("Diario f3894d01")
        find("2 viaggi, 2 soste, 3 rifornimenti, 2 da completare")
        find("Nessuna riga rovinata")
        shot("1-viaggi")
        find("250,0 km, stimati")
        tap("Mostra 2 fermate")
        find("fermo 30 min")
        shot("2-fermate")

        tap("Rifornimenti")
        find("Da completare")
        shot("3-rifornimenti")
        completeFirst()
        shot("4-corretto")
        find("1,808 €/l")

        // Mai sopra un diario; poi in un file nuovo.
        val before = diary.readBytes()
        pick("Salva il file di correzioni", diary)
        find("non lo sovrascrivo")
        assertTrue(before.contentEquals(diary.readBytes()))
        val fixes = File(folder, "nuovo.scbc")
        pick("Salva il file di correzioni", fixes)
        find("File salvato e ricontrollato")
        assertTrue(fixes.readText().startsWith("SCBB-CORREZIONI;1;f3894d01\nC1;1;"))
        assertFalse("avviso sparito", device.hasObject(By.textContains("non ancora in un file tuo")))
        println("CORREZIONI ${fixes.readText().replace("\n", "|")}")

        // Esportazioni.
        device.findObject(By.text("File")).click()
        find("Correzioni: 1")
        shot("5-file")
        for ((button, start) in listOf("Rifornimenti, per Excel" to "\uFEFFriga;", "Viaggi e soste" to "\uFEFFviaggio;", "Punti per le mappe" to "<?xml", "Tutto (JSON)" to "{\n")) {
            val out = File(folder, "export-${start.length}")
            // L'avviso compare una volta sola per diario aperto.
            if (start.endsWith("riga;")) {
                tap(button)
                find("File leggibile da chiunque")
                pick("Crea il file", out)
            } else pick(button, out)
            find("File salvato e ricontrollato")
            assertTrue(button, out.readText().startsWith(start))
            device.findObject(By.text("Viaggi")).click()
            device.waitForIdle(1000)
            device.findObject(By.text("File")).click()
        }

        // Chiuso e riaperto: la correzione c'e' ancora, il codice no.
        tap("Chiudi")
        find("SCBB Companion")
        assertFalse(device.hasObject(By.textContains("Codice letto")))
        val onDisk = context.filesDir.walk().filter { it.isFile && it.extension != "png" }.joinToString("") { it.readText() }
        assertTrue(onDisk.contains("SCBB-CORREZIONI"))
        for (secret in listOf("accadere", "briglia", "RD;r=", "45,30")) assertFalse(secret, onDisk.contains(secret))
        openWithWords()
        tap("Rifornimenti")
        find("1,808 €/l")
    }

    @Test fun copiaCompleta() {
        openWithWords()
        device.findObject(By.text("File")).click()
        val copy = File(folder, "copia.scbb")
        pick("Salva la copia", copy)
        find("File salvato e ricontrollato")
        tap("Chiudi")
        find("SCBB Companion")
        pick("Scegli il file .dia", copy)
        find("Scelto: copia.scbb")
        typeWords(code)
        tap("Apri il diario")
        find("Diario f3894d01")
        find("2 viaggi, 2 soste, 3 rifornimenti, 2 da completare")
        find("Nessuna riga rovinata")
    }

    @Test fun fileRovinatoECodiceDiUnAltro() {
        val lines = diary.readText().trimEnd().split("\n")
        val foreign = lines[1].reversed()
        diary.writeText((lines.take(3) + lines.drop(5).dropLast(1) + foreign + lines.last().take(80)).joinToString("\n"))
        openWithWords()
        find("2 righe rovinate o estranee, saltate")
        find("2 righe mancanti: numeri 3-4")
        shot("6-rovinato")
        tap("Chiudi")
        diary.writeText("SCBB-DIARIO;1;00000000\n")
        pick("Scegli il file .dia", diary)
        typeWords(code)
        tap("Apri il diario")
        find("Il codice è di un altro diario")
        diary.writeText("lista della spesa")
        tap("Apri il diario")
        find("non è un diario SCBB")
    }

    /** Con la vera schermata di Android: salva le correzioni e le riapre. */
    @Test fun sceltaDeiFileVera() {
        openWithWords()
        tap("Rifornimenti")
        completeFirst()
        tap("Salva il file di correzioni")
        val save = device.wait(Until.findObject(By.text(Pattern.compile("save|salva", Pattern.CASE_INSENSITIVE)).clickable(true)), 10_000)
        shot("7-salva-android")
        save.click()
        find("File salvato e ricontrollato")
        File(context.filesDir, "correzioni").deleteRecursively()
        tap("Chiudi")
        openWithWords()
        device.findObject(By.text("File")).click()
        find("Correzioni: 0")
        tap("Aggiungi un file di correzioni")
        device.wait(Until.hasObject(By.textContains("f3894d01-correzioni")), 10_000)
        shot("8-scegli-android")
        touch(By.textContains("f3894d01-correzioni"))
        if (!device.wait(Until.hasObject(By.textContains("Correzioni: 1")), 4000)) {
            // Con la scelta multipla alcune versioni vogliono una conferma.
            device.findObject(By.text(Pattern.compile("open|select|apri|seleziona", Pattern.CASE_INSENSITIVE)))?.click()
        }
        find("Correzioni: 1")
    }

    @Test fun fotocameraSiApreESiChiude() {
        tap("Inquadra il QR")
        val cancel = find("Annulla")
        SystemClock.sleep(3000)
        println("FOTOCAMERA ${visible()}")
        cancel.click()
        find("SCBB Companion")
        tap("Licenze e componenti")
        find("Lazysodium")
        tap("Indietro")
        find("SCBB Companion")
    }
}

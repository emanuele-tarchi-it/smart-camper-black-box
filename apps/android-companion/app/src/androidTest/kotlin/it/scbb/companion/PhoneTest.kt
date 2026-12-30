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
import android.location.Criteria
import android.location.Location
import android.location.LocationManager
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
        File(context.filesDir, "telefono").deleteRecursively()
        instrumentation.addMonitor(picker)
        launch()
    }

    private fun launch() {
        context.startActivity(
            context.packageManager.getLaunchIntentForPackage(context.packageName)!!
                .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_CLEAR_TASK),
        )
        find("SCBB Companion")
    }

    @After fun end() = instrumentation.removeMonitor(picker)

    /** Il codice creato durante la prova: inventato, ma comunque mai nei log. */
    private var hidden = "\u0000"
    private fun hide(text: String) = text.replace(hidden, "•").replace(Regex("([0-9]{1,2}\\. )[a-z]+"), "$1•")
    private fun visible() = hide(device.findObjects(By.text(Pattern.compile("(?s).+")))
        .joinToString("\n") { try { "${it.visibleBounds.toShortString()} ${it.text}" } catch (_: Exception) { "-" } })

    private fun other() {
        tap("Apri un altro diario")
        find("Scegli il file .dia")
    }

    private fun tab(name: String) {
        device.wait(Until.findObject(By.text(name)), 5000).click()
        device.waitForIdle(1000)
    }

    /** Il campo piu' vicino alla sua etichetta. */
    private fun type(label: String, text: String) {
        val at = find(label).visibleBounds.centerY()
        device.findObjects(By.clazz("android.widget.EditText")).minBy { kotlin.math.abs(it.visibleBounds.centerY() - at) }.text = text
        device.waitForIdle(1000)
    }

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
        other()
        pick("Scegli il file .dia", diary)
        find("Scelto: f3894d01.dia")
        typeWords(code)
        tap("Apri il diario")
        find("Diario f3894d01")
    }

    /** Dal pulsante in fondo alla scheda: sullo schermo ce ne possono essere due uguali. */
    private fun completeFirst(done: String = "Correzione aggiunta") {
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
        find(done)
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
        other()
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
        other()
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
        other()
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
        other()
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

    /** Il GPS dell'emulatore, sostituito con un punto in mezzo all'oceano. */
    private fun fakePosition() {
        shell("appops set ${context.packageName} android:mock_location allow")
        val gps = context.getSystemService(LocationManager::class.java)
        gps.addTestProvider(LocationManager.GPS_PROVIDER, false, false, false, false, true, true, true, Criteria.POWER_LOW, Criteria.ACCURACY_FINE)
        try {
            gps.setTestProviderEnabled(LocationManager.GPS_PROVIDER, true)
            tap("Aggiungi la posizione")
            repeat(15) {
                gps.setTestProviderLocation(LocationManager.GPS_PROVIDER, Location(LocationManager.GPS_PROVIDER).apply {
                    latitude = 0.5
                    longitude = -1.25
                    accuracy = 5f
                    time = System.currentTimeMillis()
                    elapsedRealtimeNanos = SystemClock.elapsedRealtimeNanos()
                })
                if (device.wait(Until.hasObject(By.textContains("Posizione aggiunta, precisa a circa 5 m")), 1000)) return
            }
            throw AssertionError("posizione non arrivata\n${visible()}")
        } finally {
            gps.removeTestProvider(LocationManager.GPS_PROVIDER)
        }
    }

    /** Primo avvio di chi non ha un M5Stack: crea, annota, completa, copia, e riprende dopo aver perso il telefono. */
    @Test fun senzaM5Stack() {
        find("Basta il telefono")
        shot("10-primo-avvio")
        tap("Crea il tuo diario")
        find("Scrivi queste 12 parole")
        val words = (1..12).map { device.findObject(By.text(Pattern.compile("$it\\. [a-z]+"))).text.substringAfter(" ") }
        hidden = words.joinToString(" ")
        tap("Più tardi")
        find("Non hai ancora annotato il codice")
        tap("Mostra il codice")
        tap("Ho annotato il codice")
        find("Il diario è vuoto")
        assertFalse(device.hasObject(By.textContains("Non hai ancora annotato")))

        tap("Segna la partenza")
        type("Luogo, se vuoi", "Porto Inventato")
        fakePosition()
        type("Chilometri del cruscotto", "100000")
        shot("11-partenza")
        tap("Salva")
        find("Partenza salvata")
        find("In viaggio")

        tab("Rifornimenti")
        tap("Aggiungi un rifornimento")
        tap("Salva")
        find("Rifornimento salvato")
        find("Da completare")
        completeFirst("Rifornimento aggiornato")
        find("1,808 €/l")
        assertFalse("un pieno solo non basta", device.hasObject(By.textContains("l/100 km")))
        tap("Aggiungi un rifornimento")
        type("Litri", "20")
        type("Costo totale", "36")
        type("Chilometri del cruscotto", "100500")
        tap("Sì, pieno")
        tap("Salva")
        find("Rifornimento salvato")
        // Da pieno a pieno, non dalla partenza: 20 litri e 36 euro fra 100300 (completeFirst) e 100500 km.
        find("10,0 l/100 km")
        find("0,18 €/km, su 200 km")
        shot("12-consumo")

        tab("Viaggi")
        tap("Segna l'arrivo")
        type("Data e ora", "01/01/2020 10:00")
        tap("Salva")
        find("le tappe si scrivono in ordine")
        tap("Annulla")
        tap("Segna l'arrivo")
        type("Chilometri del cruscotto", "100500")
        tap("Salva")
        find("viaggio concluso")
        find("500,0 km, dal cruscotto")
        shot("13-viaggio")
        tab("Mappa")
        find("Schizzo dei luoghi")
        find("Apri nelle mappe")
        shot("14-mappa")
        tab("File")
        val copy = File(folder, "telefono.scbb")
        pick("Salva la copia", copy)
        find("File salvato e ricontrollato")
        find("La copia è aggiornata")
        shot("15-file")

        // Sul disco solo cose cifrate.
        val onDisk = context.filesDir.walk().filter { it.isFile && it.extension != "png" }.joinToString("") { it.readBytes().decodeToString() }
        assertTrue(onDisk.contains("SCBB-DIARIO"))
        for (clear in listOf("Porto", "Inventato", ";DP", "RD;r=", hidden, words.take(2).joinToString(" "))) assertFalse(onDisk.contains(clear))

        // Si riapre senza codice.
        tap("Chiudi")
        tap("Apri il mio diario")
        find("1 viaggio, 1 sosta, 2 rifornimenti.")

        // Android ha perso la chiave: il diario c'e' ancora e si apre con le parole.
        tap("Chiudi")
        val own = File(context.filesDir, "telefono")
        assertTrue(own.listFiles()!!.single { it.name.endsWith(".chiave") }.delete())
        tap("Apri il mio diario")
        find("serve il codice di recupero")
        tap("Aprilo con il codice")
        typeWords(hidden)
        tap("Apri il diario")
        find("Il mio diario")
        tap("Chiudi")
        tap("Apri il mio diario")
        find("1 viaggio, 1 sosta, 2 rifornimenti.")

        // Telefono nuovo: dalla copia si riprende a scrivere.
        tap("Chiudi")
        own.deleteRecursively()
        launch()
        find("Crea il tuo diario")
        other()
        pick("Scegli il file .dia", copy)
        find("Scelto: telefono.scbb")
        typeWords(hidden)
        tap("Apri il diario")
        find("1 viaggio, 1 sosta, 2 rifornimenti.")
        tab("File")
        tap("Continua su questo telefono")
        tap("Continua qui")
        find("Ora scrivi qui questo diario")
        tab("Viaggi")
        tap("Segna la partenza")
        tap("Salva")
        find("Partenza salvata")
        find("2 viaggi, 1 sosta, 2 rifornimenti.")
    }

    @Test fun fotocameraSiApreESiChiude() {
        other()
        tap("Inquadra il QR")
        val cancel = find("Annulla")
        SystemClock.sleep(3000)
        println("FOTOCAMERA ${visible()}")
        cancel.click()
        find("Scegli il file .dia")
        tap("Indietro")
        tap("Licenze e componenti")
        find("Lazysodium")
        tap("Indietro")
        find("SCBB Companion")
    }
}

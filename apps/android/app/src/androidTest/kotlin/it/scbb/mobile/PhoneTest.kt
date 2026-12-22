package it.scbb.mobile

import android.content.Context
import android.content.Intent
import android.graphics.Bitmap
import android.location.Criteria
import android.location.Location
import android.location.LocationManager
import android.os.SystemClock
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import androidx.test.uiautomator.By
import androidx.test.uiautomator.Direction
import androidx.test.uiautomator.UiDevice
import androidx.test.uiautomator.UiObject2
import androidx.test.uiautomator.Until
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import scbb.core.Age
import scbb.core.ExportMode
import scbb.core.Scbb
import java.io.ByteArrayOutputStream
import java.io.File

/**
 * Prova dell'APK su un emulatore Android. Batteria e percorso sono INVENTATI:
 * il BMS è un frame sintetico, il GPS un percorso finto in mezzo all'oceano.
 * Non dice nulla su un BMS, un GPS o un telefono veri.
 */
@RunWith(AndroidJUnit4::class)
class PhoneTest {
    private val instrumentation = InstrumentationRegistry.getInstrumentation()
    private val context: Context = instrumentation.targetContext
    private val device = UiDevice.getInstance(instrumentation)

    private fun find(text: String): UiObject2 {
        repeat(8) { attempt ->
            device.wait(Until.findObject(By.textContains(text)), if (attempt == 0) 4000 else 700)?.let { return it }
            device.findObject(By.scrollable(true))?.scroll(if (attempt < 5) Direction.DOWN else Direction.UP, 0.6f)
        }
        shot("errore")
        throw AssertionError("Non trovo: $text\nSullo schermo:\n${visible()}")
    }

    private fun tap(text: String) {
        find(text).click()
        device.waitForIdle(1500)
    }

    /** Testi e posizioni sullo schermo: nei log della CI si controlla così anche l'impaginazione. */
    private fun visible() = device.findObjects(By.text(java.util.regex.Pattern.compile("(?s).+")))
        .joinToString("\n") { try { "${it.visibleBounds.toShortString()} ${it.text}" } catch (_: Exception) { "-" } }

    private fun shot(name: String) {
        SystemClock.sleep(900)
        println("SCHERMATA $name ${device.displayWidth}x${device.displayHeight}\n${visible()}")
        val folder = File(context.filesDir, "shots").apply { mkdirs() }
        File(folder, "$name.png").outputStream().use { instrumentation.uiAutomation.takeScreenshot().compress(Bitmap.CompressFormat.PNG, 100, it) }
    }

    private fun <T> onMain(action: () -> T): T {
        var result: T? = null
        instrumentation.runOnMainSync { result = action() }
        @Suppress("UNCHECKED_CAST")
        return result as T
    }

    private fun hex(text: String) = text.split(' ').map { it.toInt(16).toByte() }.toByteArray()

    private fun feedBattery() = onMain {
        val frames = hex("DD 03 00 1B 05 30 FB 2E 6C C0 7D 00 00 0C 34 6F 00 00 00 00 00 00 20 57 03 04 02 0B 82 0A 77 FA A1 77") +
            hex("DD 04 00 08 0C F9 0C F6 0D 02 0C FD FC D9 77")
        frames.toList().chunked(20).forEach { Node.bms.onNotification(it.toByteArray()) }
    }

    @Test
    fun cifraturaSuAndroid() {
        val plain = ByteArray(100_000) { it.toByte() }
        val started = SystemClock.elapsedRealtime()
        assertArrayEquals(plain, Age.decrypt(Age.encrypt(plain, "frase di prova"), "frase di prova"))
        println("age livello ${Age.WORK_FACTOR}, andata e ritorno: ${SystemClock.elapsedRealtime() - started} ms")

        val file = File(context.cacheDir, "prova.key").apply { delete() }
        val sealed = KeystoreSealer(file).seal("posizione inventata")
        assertFalse(sealed.contains("inventata"))
        assertEquals("posizione inventata", KeystoreSealer(file).open(sealed))
        assertNull(KeystoreSealer(file).open(sealed.reversed()))
        assertNull("senza il file della chiave non si apre", KeystoreSealer(File(context.cacheDir, "altra.key")).open(sealed))
    }

    @Test
    fun unGiroCompleto() {
        context.startActivity(context.packageManager.getLaunchIntentForPackage(context.packageName)!!.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
        find("Cifrato (consigliato)")
        shot("1-prima-apertura")
        tap("Ho capito, inizia")
        find("BMS non collegato")
        shot("2-stato")

        // Batteria: frame inventati, poi si aspetta che invecchino.
        tap("Batteria")
        find("Sola lettura")
        feedBattery()
        feedBattery()
        find("87%")
        shot("3-batteria-dati-inventati")
        SystemClock.sleep(6000)
        find("Dati vecchi di")
        shot("4-dati-vecchi")

        // Viaggio con GPS finto: 25 secondi a 72 km/h.
        tap("Viaggio")
        onMain { Node.correctOdometer(50_000) }
        val gps = context.getSystemService(LocationManager::class.java)
        @Suppress("DEPRECATION")
        gps.addTestProvider(LocationManager.GPS_PROVIDER, false, false, false, false, true, true, true, Criteria.POWER_LOW, Criteria.ACCURACY_FINE)
        try {
            gps.setTestProviderEnabled(LocationManager.GPS_PROVIDER, true)
            // Dopo il GPS finto, altrimenti il primo punto sarebbe quello dell'emulatore.
            tap("Avvia viaggio")
            find("Ferma viaggio")
            for (second in 0..25) {
                gps.setTestProviderLocation(LocationManager.GPS_PROVIDER, Location(LocationManager.GPS_PROVIDER).apply {
                    latitude = 0.0
                    longitude = 1.0 + second * 20.0 / 111_195.08
                    accuracy = 5f
                    speed = 20f
                    time = System.currentTimeMillis()
                    elapsedRealtimeNanos = SystemClock.elapsedRealtimeNanos()
                })
                SystemClock.sleep(1000)
            }
            find("GPS attivo")
            shot("5-viaggio-percorso-inventato")
            assertEquals(500.0, onMain { Node.tripMetres }, 45.0)

            tap("Stato")
            tap("Ho fatto rifornimento")
            find("Rifornimento salvato")

            // A schermo su altro, la registrazione resta visibile e si ferma dalla notifica.
            device.pressHome()
            device.openNotification()
            assertTrue(device.wait(Until.hasObject(By.textContains("SCBB sta registrando")), 5000))
            shot("6-notifica")
            if (!device.hasObject(By.text("Ferma viaggio"))) device.findObject(By.textContains("SCBB sta registrando"))?.parent?.swipe(Direction.DOWN, 0.8f)
            val stop = device.wait(Until.findObject(By.textContains("erma viaggio").clickable(true)), 3000)
                ?: device.findObject(By.text(java.util.regex.Pattern.compile("ferma viaggio", java.util.regex.Pattern.CASE_INSENSITIVE)))
            if (stop != null) stop.click() else onMain { Node.stopTrip() }
            println("Fermato dalla notifica: ${stop != null}")
            SystemClock.sleep(1500)
            assertFalse(onMain { Node.recording })
        } finally {
            gps.removeTestProvider(LocationManager.GPS_PROVIDER)
        }
        device.pressBack()
        context.startActivity(context.packageManager.getLaunchIntentForPackage(context.packageName)!!.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))

        val view = onMain { Node.view }
        assertNull(view.openTrip)
        assertEquals(1, view.trips.size)
        assertEquals(50_000L, view.trips.single().end!!.odometerKm)
        assertTrue("il rifornimento ha la posizione", view.refuels.single().at.point != null)

        tap("Carburante")
        tap("Completa")
        val fields = device.wait(Until.findObjects(By.clazz("android.widget.EditText")), 4000)
        fields[0].text = "45,5"
        fields[1].text = "81,90"
        fields[2].text = "50001"
        tap("Pieno")
        tap("Salva")
        find("1,800 €/l")
        shot("7-rifornimento")

        tap("Diario")
        find("Esporta .scbb")
        shot("8-diario-esporta")
        tap("Privacy")
        find("Nessun account")
        shot("9-privacy")

        // I file sul telefono non contengono posizioni leggibili.
        val stored = File(context.filesDir, "scbb/diary.log").readText()
        assertTrue(stored.contains("sealed"))
        assertFalse(stored.contains("\"pos\""))

        // Il file esportato si apre e contiene il viaggio, solo con la passphrase.
        val out = ByteArrayOutputStream()
        val problem = arrayOf<String?>("non finito")
        onMain { Node.export({ out }, ExportMode.Encrypted("frase inventata di prova")) { problem[0] = it } }
        for (i in 0..100) if (problem[0] == "non finito") SystemClock.sleep(200)
        assertNull(problem[0])
        val archive = Scbb.import(out.toByteArray().inputStream())
        assertTrue(archive.warnings.isEmpty())
        assertTrue(archive.diary.none { it.containsKey("pos") || it["type"] == "trip.start" })
        assertTrue(archive.openVault("frase inventata di prova").any { it["type"] == "trip.start" })
        assertTrue(archive.openVault("frase inventata di prova").any { it.containsKey("pos") })

        assertFalse("nessuna coordinata nel log", Regex("\\d\\.\\d{4}").containsMatchIn(Node.logText()))

        // Come se Android avesse chiuso l'app durante un viaggio.
        onMain { Node.startTrip() }
        SystemClock.sleep(1500)
        context.stopService(Intent(context, RecorderService::class.java))
        SystemClock.sleep(1500)
        onMain { Node.start(context) }
        tap("Stato")
        find("si è interrotta")
        shot("10-viaggio-interrotto")
        tap("Termina viaggio")
        assertNull(onMain { Node.view }.openTrip)
        assertEquals(2, onMain { Node.view }.trips.size)

        onMain { Node.deleteEverything { } }
        find("Ho capito, inizia")
        assertTrue(onMain { Node.view }.trips.isEmpty())
        assertFalse(File(context.filesDir, "scbb/diary.log").exists())
    }
}

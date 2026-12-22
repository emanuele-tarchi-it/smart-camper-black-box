package it.scbb.mobile

import android.content.Context
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import scbb.core.BatteryReading
import scbb.core.CellReading
import scbb.core.DiagLog
import scbb.core.Diary
import scbb.core.DiaryView
import scbb.core.EnergyMeter
import scbb.core.EnergyTotals
import scbb.core.ExportMode
import scbb.core.Fix
import scbb.core.Journal
import scbb.core.Json
import scbb.core.Moment
import scbb.core.Odometer
import scbb.core.PositionPolicy
import scbb.core.RefuelData
import scbb.core.Scbb
import scbb.core.StopDetector
import scbb.core.TrackFilter
import scbb.core.flag
import scbb.core.long
import scbb.core.number
import scbb.core.replaceSafely
import scbb.core.text
import scbb.core.toJson
import java.io.File
import java.io.IOException
import java.io.OutputStream
import java.util.concurrent.Executors

enum class GpsState(val label: String) { Off("GPS spento"), Waiting("In attesa del segnale"), Active("GPS attivo") }

/**
 * Il nodo SCBB sul telefono: tiene insieme BMS, GPS, diario ed energia.
 * Si usa dal thread principale; i file grandi passano dal thread `files`.
 */
object Node {
    private lateinit var context: Context
    val appContext get() = context
    private lateinit var folder: File
    private val main = Handler(Looper.getMainLooper())
    private val files = Executors.newSingleThreadExecutor()
    private val sealer by lazy { KeystoreSealer(File(folder, "diary.key")) }
    private val log = DiagLog()

    lateinit var bms: BmsClient private set
    private lateinit var diary: Diary

    var view by mutableStateOf(DiaryView(emptyList())); private set
    var odometer by mutableStateOf(Odometer()); private set
    var policy by mutableStateOf(PositionPolicy.Encrypted); private set
    var introduced by mutableStateOf(false); private set
    var gps by mutableStateOf(GpsState.Off); private set
    var accuracy by mutableStateOf<Double?>(null); private set
    var tripMetres by mutableStateOf(0.0); private set
    var speedKmh by mutableStateOf<Double?>(null); private set
    var bridgedMetres by mutableStateOf(0.0); private set
    /** Un salvataggio non riuscito resta visibile finche' uno successivo riesce. */
    var storageProblem by mutableStateOf<String?>(null); private set
    var savedAddress: String? = null; private set

    val recording get() = RecorderService.recordingTrip
    val interrupted get() = view.openTrip != null && !recording

    private var filter = TrackFilter()
    private var stops = StopDetector()
    private var lastFix: Fix? = null
    private var energy = EnergyMeter()
    private var odometerSavedMs = 0L
    /** Ultimo istante registrato davvero: serve se Android chiude l'app durante un viaggio. */
    private var trackedUntil: Long? = null

    fun start(app: Context) {
        context = app.applicationContext
        folder = File(context.filesDir, "scbb")
        val settings = readState("settings.json")
        policy = PositionPolicy.entries.firstOrNull { it.name == settings.text("policy") } ?: PositionPolicy.Encrypted
        introduced = settings.flag("introduced") ?: false
        savedAddress = settings.text("bms")
        val state = readState("odometer.json")
        odometer = Odometer(state.number("base"), state.number("gps") ?: 0.0)
        tripMetres = state.number("trip") ?: 0.0
        trackedUntil = state.long("until")
        openDiary()
        bms = BmsClient(context, { note("BMS", it) }, ::onReading)
        note("APP", "Avvio ${BuildInfo.version(context)}, diario ${view.trips.size} viaggi, ${diary.damaged} righe rovinate")
    }

    private fun openDiary() {
        diary = Diary(Journal(File(folder, "diary.log")), sealer)
        view = diary.view
    }

    val damagedRows get() = diary.damaged
    val unreadableRows get() = diary.unreadable()

    fun note(tag: String, message: String) = log.add(tag, message, nowSeconds())
    fun logText() = log.text()
    fun nowSeconds() = System.currentTimeMillis() / 1000

    // --- Impostazioni ---------------------------------------------------------------

    fun choosePolicy(value: PositionPolicy) { policy = value; saveSettings() }
    fun finishIntroduction() { introduced = true; saveSettings() }

    private fun saveSettings() = guarded {
        File(folder, "settings.json").replaceSafely(Json.write(mapOf("policy" to policy.name, "introduced" to introduced, "bms" to savedAddress)))
    }

    private fun readState(name: String): Map<String, Any?> = try {
        Json.parseObject(File(folder, name).readText())
    } catch (_: IOException) {
        emptyMap()
    } catch (_: Json.ParseException) {
        emptyMap()
    }

    /** Un salvataggio fallito non deve mai sembrare riuscito. */
    private fun <T> guarded(action: () -> T): T? = try {
        action().also { storageProblem = null }
    } catch (e: IOException) {
        storageProblem = "Salvataggio non riuscito: memoria piena o non disponibile."
        note("FILE", "Errore di scrittura")
        null
    } catch (e: Exception) {
        // Il Keystore segnala i guasti con tipi diversi secondo il telefono.
        if (e !is java.security.GeneralSecurityException && e !is java.security.ProviderException) throw e
        storageProblem = "Cifratura non riuscita: niente e' stato salvato."
        note("FILE", "Errore del Keystore")
        null
    }

    // --- BMS ed energia -------------------------------------------------------------

    fun connectBms(address: String) {
        savedAddress = address
        saveSettings()
        if (bms.connect(address)) RecorderService.refresh(context)
    }

    fun disconnectBms() {
        bms.disconnect()
        energy.finish(nowSeconds(), bms.cells)?.let(::saveSample)
        RecorderService.refresh(context)
    }

    private fun onReading(reading: BatteryReading, cells: CellReading?) {
        energy.add(SystemClock.elapsedRealtime(), nowSeconds(), reading, cells)?.let(::saveSample)
    }

    private fun saveSample(sample: EnergyMeter.Sample) {
        val row = sample.toJson()
        files.execute {
            try {
                Journal(File(folder, "energy-${month(sample.endSeconds)}.log")).append(row)
            } catch (_: IOException) {
                main.post { storageProblem = "Energia non salvata: memoria piena o non disponibile." }
            }
        }
    }

    private fun month(seconds: Long) =
        java.time.Instant.ofEpochSecond(seconds).atZone(java.time.ZoneOffset.UTC).let { "%04d-%02d".format(java.util.Locale.ROOT, it.year, it.monthValue) }

    private fun readEnergy(): List<Map<String, Any?>> =
        folder.listFiles { f -> f.name.startsWith("energy-") }.orEmpty().sorted().flatMap { Journal(it).read() }

    /** Totali delle ultime 24 ore, calcolati fuori dal thread principale. */
    fun energyLastDay(done: (EnergyTotals) -> Unit) = files.execute {
        val from = nowSeconds() - 86_400
        val rows = folder.listFiles { f -> f.name.startsWith("energy-") }.orEmpty().sorted().takeLast(2).flatMap { Journal(it).read() }
        val totals = EnergyTotals.of(rows.filter { (it.long("t") ?: 0) >= from })
        main.post { done(totals) }
    }

    // --- Viaggio --------------------------------------------------------------------

    private fun moment(fix: Fix? = lastFix?.takeIf { SystemClock.elapsedRealtime() - it.timeMs < 60_000 }): Moment {
        val age = if (fix != null) (SystemClock.elapsedRealtime() - fix.timeMs) / 1000 else 0
        return Moment(nowSeconds() - age, fix?.point, odometer.km)
    }

    fun startTrip(): Boolean {
        if (view.openTrip == null) {
            guarded { diary.startTrip(moment(null), policy) } ?: return false
            tripMetres = 0.0
        }
        beginTracking()
        view = diary.view
        RecorderService.startTrip(context)
        note("GPS", "Viaggio avviato")
        return true
    }

    private fun beginTracking() {
        filter = TrackFilter()
        stops = StopDetector().apply { resume(view.openStop != null) }
        lastFix = null
        gps = GpsState.Waiting
        accuracy = null
        speedKmh = null
        bridgedMetres = 0.0
    }

    fun stopTrip() {
        val start = view.openTrip?.start?.seconds ?: return
        // Un viaggio interrotto finisce quando si e' smesso di registrare, non adesso.
        val end = if (recording) moment() else Moment(maxOf(start, trackedUntil ?: start), null, odometer.km)
        saveOdometer()
        guarded { diary.endTrip(end, policy) } ?: return
        view = diary.view
        trackingStopped()
        RecorderService.stopTrip(context)
        note("GPS", "Viaggio terminato")
    }

    fun trackingStopped() {
        gps = GpsState.Off
        speedKmh = null
        accuracy = null
        lastFix = null
    }

    fun gpsLost(why: String) {
        gps = GpsState.Waiting
        note("GPS", why)
    }

    fun onFix(fix: Fix) {
        lastFix = fix
        accuracy = fix.accuracyMetres
        gps = if (fix.accuracyMetres <= 30) GpsState.Active else GpsState.Waiting
        speedKmh = fix.speedMs * 3.6
        val metres = filter.update(fix)
        bridgedMetres = filter.bridgedMetres
        if (metres > 0) {
            tripMetres += metres
            odometer = odometer.plus(metres)
        }
        trackedUntil = nowSeconds()
        if (SystemClock.elapsedRealtime() - odometerSavedMs > 30_000) saveOdometer()
        if (fix.accuracyMetres > 30) return
        when (val event = stops.update(fix)) {
            is StopDetector.Event.Arrived -> { guarded { diary.arrive(moment(event.fix), policy) }; saveOdometer(); note("GPS", "Sosta candidata") }
            is StopDetector.Event.Left -> { guarded { diary.leave(moment(event.fix), policy) }; note("GPS", "Ripartenza") }
            null -> return
        }
        view = diary.view
    }

    /** Il segnale e' considerato perso se non arrivano punti da dieci secondi. */
    fun checkGps() {
        val fix = lastFix ?: return
        if (gps == GpsState.Active && SystemClock.elapsedRealtime() - fix.timeMs > 10_000) {
            gps = GpsState.Waiting
            speedKmh = null
        }
    }

    fun correctOdometer(km: Long) {
        odometer = odometer.corrected(km)
        saveOdometer()
    }

    private fun saveOdometer() {
        odometerSavedMs = SystemClock.elapsedRealtime()
        guarded {
            File(folder, "odometer.json").replaceSafely(Json.write(mapOf("base" to odometer.baseMetres, "gps" to odometer.gpsMetres, "trip" to tripMetres, "until" to trackedUntil)))
        }
    }

    // --- Rifornimenti e note --------------------------------------------------------

    /** null se il salvataggio non e' riuscito. */
    fun refuel(): String? = guarded { diary.refuel(moment(), policy) }.also { view = diary.view }

    fun completeRefuel(id: String, data: RefuelData): Boolean {
        val saved = guarded { diary.completeRefuel(id, data, nowSeconds()) } != null
        view = diary.view
        return saved
    }

    fun addNote(ref: String?, text: String): Boolean {
        val saved = guarded { diary.note(ref, text, nowSeconds(), policy) } != null
        view = diary.view
        return saved
    }

    // --- File .scbb -----------------------------------------------------------------

    fun export(open: () -> OutputStream?, mode: ExportMode, done: (String?) -> Unit) {
        val rows = diary.rows()
        val version = BuildInfo.version(context)
        files.execute {
            val problem = try {
                val out = open() ?: throw IOException()
                out.use { Scbb.export(it, rows, readEnergy(), mode, nowSeconds(), version) }
                null
            } catch (_: IOException) {
                "File non scritto. Quello creato puo' essere incompleto: cancellalo."
            } catch (_: OutOfMemoryError) {
                "Memoria insufficiente per cifrare su questo telefono."
            } catch (_: SecurityException) {
                "La cartella scelta non permette di scrivere."
            }
            note("FILE", if (problem == null) "Esportazione completata" else "Esportazione fallita")
            main.post { done(problem) }
        }
    }

    fun <T> inBackground(work: () -> T, done: (Result<T>) -> Unit) = files.execute {
        val result = try {
            Result.success(work())
        } catch (e: Exception) {
            Result.failure(e)
        } catch (_: OutOfMemoryError) {
            Result.failure(IOException("memoria insufficiente"))
        }
        main.post { done(result) }
    }

    // --- Cancellazione --------------------------------------------------------------

    fun deleteEverything(done: (Boolean) -> Unit) {
        bms.disconnect()
        bms.forgetReadings()
        energy = EnergyMeter()
        trackingStopped()
        RecorderService.stopAll(context)
        files.execute {
            val removed = folder.deleteRecursively()
            sealer.destroyKey()
            main.post {
                odometer = Odometer()
                tripMetres = 0.0
                trackedUntil = null
                savedAddress = null
                policy = PositionPolicy.Encrypted
                introduced = false
                storageProblem = null
                log.clear()
                openDiary()
                done(removed)
            }
        }
    }
}

object BuildInfo {
    fun version(context: Context): String = context.packageManager.getPackageInfo(context.packageName, 0).versionName ?: "?"
}

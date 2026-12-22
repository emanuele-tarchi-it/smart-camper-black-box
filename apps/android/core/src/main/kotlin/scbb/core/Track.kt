package scbb.core

import kotlin.math.asin
import kotlin.math.cos
import kotlin.math.sin
import kotlin.math.sqrt

data class GeoPoint(val lat: Double, val lon: Double) {
    init { require(lat in -90.0..90.0 && lon in -180.0..180.0) { "coordinate non valide" } }

    // Una stampa accidentale non deve mai rivelare dove si trova il camper.
    override fun toString() = "GeoPoint(nascosto)"
}

fun distanceMetres(a: GeoPoint, b: GeoPoint): Double {
    val latA = Math.toRadians(a.lat)
    val latB = Math.toRadians(b.lat)
    val sinLat = sin((latB - latA) / 2)
    val sinLon = sin(Math.toRadians(b.lon - a.lon) / 2)
    val h = sinLat * sinLat + cos(latA) * cos(latB) * sinLon * sinLon
    return 2 * 6371008.8 * asin(sqrt(h.coerceIn(0.0, 1.0)))
}

data class Fix(val timeMs: Long, val point: GeoPoint, val speedMs: Double, val accuracyMetres: Double)

/** Metri percorsi dai punti GPS, senza contare il tremolio da fermi. */
class TrackFilter(
    private val maxAccuracyMetres: Double = 30.0,
    private val minSpeedMs: Double = 3 / 3.6,
    private val minStepMetres: Double = 10.0,
    private val maxSpeedMs: Double = 150 / 3.6,
    private val gapMs: Long = 5_000,
    private val maxGapMs: Long = 15 * 60_000,
) {
    private var anchor: Fix? = null
    private var lastGoodMs = 0L
    private var jumps = 0
    var bridgedMetres = 0.0
        private set
    var lostGaps = 0
        private set

    fun update(fix: Fix): Double {
        if (fix.accuracyMetres > maxAccuracyMetres || fix.accuracyMetres <= 0) return 0.0
        val from = anchor
        if (from == null) {
            restart(fix)
            return 0.0
        }
        val gap = fix.timeMs - lastGoodMs
        val metres = distanceMetres(from.point, fix.point)
        val seconds = (fix.timeMs - from.timeMs) / 1000.0
        if (metres > maxSpeedMs * seconds + TOLERANCE) {
            // Un salto isolato si ignora; se insiste si riparte da li' senza inventare la strada.
            if (++jumps >= 5) {
                restart(fix)
                lostGaps++
            }
            lastGoodMs = fix.timeMs
            return 0.0
        }
        jumps = 0
        if (gap > maxGapMs) {
            if (metres > TOLERANCE) lostGaps++
            restart(fix)
            return 0.0
        }
        if (gap > gapMs && metres > TOLERANCE) {
            restart(fix)
            bridgedMetres += metres
            return metres
        }
        lastGoodMs = fix.timeMs
        if (fix.speedMs < minSpeedMs || metres < minStepMetres) return 0.0
        restart(fix)
        return metres
    }

    private fun restart(fix: Fix) {
        anchor = fix
        lastGoodMs = fix.timeMs
        jumps = 0
    }

    private companion object { const val TOLERANCE = 30.0 }
}

/**
 * Odometro stimato: ultimo valore inserito a mano piu' i metri GPS dei viaggi.
 * L'app conta solo mentre registra, quindi non impara un fattore di correzione
 * come fa il firmware: i chilometri fatti senza registrare lo falserebbero.
 */
data class Odometer(val baseMetres: Double? = null, val gpsMetres: Double = 0.0) {
    val metres: Double? get() = baseMetres?.plus(gpsMetres)
    val km: Long? get() = metres?.let { (it / 1000).toLong() }
    fun plus(metres: Double) = copy(gpsMetres = gpsMetres + maxOf(0.0, metres))
    fun corrected(km: Long) = Odometer(km * 1000.0, 0.0)
}

/** Durante un viaggio avviato a mano, riconosce soste candidate dalla velocita'. */
class StopDetector(
    private val haltMs: Double = 3 / 3.6,
    private val leaveMs: Double = 10 / 3.6,
    private val stopAfterMs: Long = 5 * 60_000,
    private val leaveAfterMs: Long = 15_000,
) {
    sealed interface Event {
        /** fix e' il primo punto da fermi, non quello di cinque minuti dopo. */
        data class Arrived(val fix: Fix) : Event
        data class Left(val fix: Fix) : Event
    }

    private var stopped = false
    private var candidate: Fix? = null

    fun resume(alreadyStopped: Boolean) { stopped = alreadyStopped; candidate = null }

    fun update(fix: Fix): Event? {
        val changing = if (stopped) fix.speedMs >= leaveMs else fix.speedMs < haltMs
        if (!changing) {
            candidate = null
            return null
        }
        val since = candidate ?: fix.also { candidate = it }
        if (fix.timeMs - since.timeMs < (if (stopped) leaveAfterMs else stopAfterMs)) return null
        candidate = null
        stopped = !stopped
        return if (stopped) Event.Arrived(since) else Event.Left(since)
    }
}

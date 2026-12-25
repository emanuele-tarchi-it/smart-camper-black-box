package scbb.core

/**
 * Logbook energia minimo: un campione al minuto. Entrata e uscita restano
 * separate, i buchi non vengono riempiti e abbassano la copertura.
 */
class EnergyMeter(private val periodMs: Long = 60_000, private val maxStepMs: Long = 5_000) {
    data class Sample(
        val endSeconds: Long,
        val seconds: Long,
        val coverage: Int,
        val whIn: Double,
        val whOut: Double,
        val volts: Double,
        val amps: Double,
        val last: BatteryReading,
        val cells: CellReading?,
    )

    private var startMs: Long? = null
    private var previousMs = 0L
    private var previousWatts = 0.0
    private var previousAmps = 0.0
    private var coveredMs = 0L
    private var joulesIn = 0.0
    private var joulesOut = 0.0
    private var ampMs = 0.0
    private var voltSum = 0.0
    private var readings = 0
    private var last: BatteryReading? = null

    /**
     * monotonicMs viene da un orologio che non torna indietro; wallSeconds è l'ora.
     * Restituisce un campione quando un intervallo si chiude.
     */
    fun add(monotonicMs: Long, wallSeconds: Long, reading: BatteryReading, cells: CellReading? = null): Sample? {
        val start = startMs
        if (start == null) {
            begin(monotonicMs, reading)
            return null
        }
        val step = monotonicMs - previousMs
        if (step > periodMs) {
            // Collegamento assente a lungo: quel tempo non finisce in nessun campione.
            return finish(wallSeconds - step / 1000, null).also { begin(monotonicMs, reading) }
        }
        if (step in 1..maxStepMs) {
            // Media tra le due letture; se la corrente ha cambiato verso, si divide.
            split(previousWatts, reading.watts, step)
            ampMs += (previousAmps + reading.amps) / 2 * step
            coveredMs += step
        }
        previousMs = monotonicMs
        previousWatts = reading.watts
        previousAmps = reading.amps
        voltSum += reading.volts
        readings++
        last = reading
        if (monotonicMs - start < periodMs) return null
        return close(monotonicMs, wallSeconds, cells).also { begin(monotonicMs, reading) }
    }

    /** Chiude l'intervallo in corso, per esempio quando si scollega il BMS. */
    fun finish(wallSeconds: Long, cells: CellReading? = null): Sample? {
        val sample = if (startMs != null && coveredMs > 0) close(previousMs, wallSeconds, cells) else null
        startMs = null
        return sample
    }

    private fun split(from: Double, to: Double, ms: Long) {
        val seconds = ms / 1000.0
        if (from >= 0 && to >= 0) {
            joulesIn += (from + to) / 2 * seconds
        } else if (from <= 0 && to <= 0) {
            joulesOut -= (from + to) / 2 * seconds
        } else {
            val crossing = from / (from - to) * seconds
            val first = from / 2 * crossing
            val second = to / 2 * (seconds - crossing)
            joulesIn += maxOf(first, second)
            joulesOut -= minOf(first, second)
        }
    }

    private fun close(endMs: Long, wallSeconds: Long, cells: CellReading?): Sample {
        val length = endMs - startMs!!
        return Sample(
            endSeconds = wallSeconds,
            seconds = (length + 500) / 1000,
            coverage = if (length > 0) (coveredMs * 100 / length).toInt() else 0,
            whIn = joulesIn / 3600,
            whOut = joulesOut / 3600,
            volts = voltSum / readings,
            amps = if (coveredMs > 0) ampMs / coveredMs else last!!.amps,
            last = last!!,
            cells = cells,
        )
    }

    private fun begin(ms: Long, reading: BatteryReading) {
        startMs = ms
        previousMs = ms
        previousWatts = reading.watts
        previousAmps = reading.amps
        coveredMs = 0
        joulesIn = 0.0
        joulesOut = 0.0
        ampMs = 0.0
        voltSum = reading.volts
        readings = 1
        last = reading
    }
}

fun Double.rounded(decimals: Int): Double {
    var scale = 1.0
    repeat(decimals) { scale *= 10 }
    return Math.round(this * scale) / scale
}

fun EnergyMeter.Sample.toJson(): Map<String, Any?> = buildMap {
    put("t", endSeconds)
    put("type", "energy.sample")
    put("dt", seconds)
    put("cov", coverage)
    put("soc", last.soc)
    put("ah", last.remainingAh)
    put("v", volts.rounded(2))
    put("a", amps.rounded(2))
    put("wh_in", whIn.rounded(3))
    put("wh_out", whOut.rounded(3))
    if (last.temperatures.isNotEmpty()) put("tc", last.temperatures)
    cells?.let { put("cell", it.millivolts) }
    if (last.protection != 0) put("prot", last.protection)
}

/** Totali da righe energy.sample, con la copertura media pesata sul tempo. */
data class EnergyTotals(val whIn: Double, val whOut: Double, val seconds: Long, val coverage: Int) {
    companion object {
        fun of(rows: List<Map<String, Any?>>): EnergyTotals {
            val samples = rows.filter { it.text("type") == "energy.sample" }
            val seconds = samples.sumOf { it.long("dt") ?: 0 }
            val covered = samples.sumOf { (it.long("dt") ?: 0) * (it.number("cov") ?: 0.0) }
            return EnergyTotals(
                samples.sumOf { it.number("wh_in") ?: 0.0 }, samples.sumOf { it.number("wh_out") ?: 0.0 },
                seconds, if (seconds > 0) Math.round(covered / seconds).toInt() else 0,
            )
        }
    }
}

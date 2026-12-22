package scbb.core

/**
 * Protocollo JBD/Xiaoxiang in sola lettura, stesse regole del firmware SCBB.
 * Le due richieste qui sotto sono le uniche che l'app sa costruire: non esiste
 * una funzione per inviare byte qualsiasi.
 */
enum class JbdRequest(val command: Int) {
    BasicInfo(0x03),
    CellVoltages(0x04);

    fun bytes(): ByteArray = when (this) {
        BasicInfo -> bytesOf(0xDD, 0xA5, 0x03, 0x00, 0xFF, 0xFD, 0x77)
        CellVoltages -> bytesOf(0xDD, 0xA5, 0x04, 0x00, 0xFF, 0xFC, 0x77)
    }
}

fun bytesOf(vararg values: Int) = ByteArray(values.size) { values[it].toByte() }

object JbdUuid {
    const val SERVICE = "0000ff00-0000-1000-8000-00805f9b34fb"
    const val NOTIFY = "0000ff01-0000-1000-8000-00805f9b34fb"
    const val WRITE = "0000ff02-0000-1000-8000-00805f9b34fb"
    const val CLIENT_CONFIG = "00002902-0000-1000-8000-00805f9b34fb"
}

fun jbdChecksum(bytes: ByteArray, from: Int, to: Int): Int {
    var sum = 0
    for (i in from until to) sum += bytes[i].toInt() and 0xFF
    return (0x10000 - (sum and 0xFFFF)) and 0xFFFF
}

class JbdFrame(val raw: ByteArray) {
    val command get() = raw[1].toInt() and 0xFF
    val status get() = raw[2].toInt() and 0xFF
    val length get() = raw[3].toInt() and 0xFF
    fun u8(at: Int) = raw[4 + at].toInt() and 0xFF
    fun u16(at: Int) = (u8(at) shl 8) or u8(at + 1)
    fun s16(at: Int) = u16(at).toShort().toInt()
}

/** Ricompone i frame da notifiche spezzate in punti qualsiasi. */
class JbdAssembler {
    enum class Problem { Header, Length, Footer, Checksum, Overflow }

    private var buffer = ByteArray(0)
    var problems = 0
        private set
    var lastProblem: Problem? = null
        private set

    fun reset() { buffer = ByteArray(0) }

    fun push(data: ByteArray): List<JbdFrame> {
        if (buffer.size + data.size > 2 * MAX_FRAME) {
            buffer = ByteArray(0)
            problem(Problem.Overflow)
            return emptyList()
        }
        buffer += data
        val frames = ArrayList<JbdFrame>()
        while (true) {
            val start = buffer.indexOf(START)
            if (start < 0) { buffer = ByteArray(0); return frames }
            if (start > 0) drop(start)
            if (buffer.size < 2) return frames
            if (JbdRequest.entries.none { it.command == byte(1) }) { reject(Problem.Header); continue }
            if (buffer.size < 4) return frames
            val length = byte(3)
            if (length > MAX_PAYLOAD) { reject(Problem.Length); continue }
            val total = length + 7
            if (buffer.size < total) return frames
            if (byte(total - 1) != 0x77) { reject(Problem.Footer); continue }
            if (!checksumMatches(length)) { reject(Problem.Checksum); continue }
            frames.add(JbdFrame(buffer.copyOf(total)))
            drop(total)
        }
    }

    private fun byte(at: Int) = buffer[at].toInt() and 0xFF
    private fun drop(count: Int) { buffer = buffer.copyOfRange(count, buffer.size) }
    private fun problem(kind: Problem) { problems++; lastProblem = kind }
    private fun reject(kind: Problem) { problem(kind); drop(1) }

    private fun checksumMatches(length: Int): Boolean {
        val received = (byte(4 + length) shl 8) or byte(5 + length)
        if (jbdChecksum(buffer, 2, 4 + length) == received) return true
        // Risposte di errore vuote: le fonti non dicono se lo stato conta.
        return byte(2) != 0 && length == 0 && jbdChecksum(buffer, 3, 4) == received
    }

    companion object {
        const val MAX_PAYLOAD = 96
        const val MAX_FRAME = MAX_PAYLOAD + 7
        private const val START = 0xDD.toByte()
    }
}

data class BatteryReading(
    val volts: Double,
    /** Positiva in carica, negativa in scarica. */
    val amps: Double,
    val remainingAh: Double,
    val nominalAh: Double,
    val soc: Int,
    val cycles: Int,
    val protection: Int,
    val chargeEnabled: Boolean,
    val dischargeEnabled: Boolean,
    val cellCount: Int,
    val temperatures: List<Double>,
) {
    val watts get() = volts * amps

    fun flow(idleAmps: Double = 0.1) = when {
        amps >= idleAmps -> Flow.Charging
        amps <= -idleAmps -> Flow.Discharging
        else -> Flow.Idle
    }

    enum class Flow { Charging, Discharging, Idle }

    fun warnings(): List<String> = buildList {
        for (bit in 0 until 16) if (protection and (1 shl bit) != 0) add(PROTECTIONS.getOrElse(bit) { "Protezione sconosciuta" })
        if (!chargeEnabled) add("Carica disattivata nel BMS")
        if (!dischargeEnabled) add("Scarica disattivata nel BMS")
    }

    companion object {
        private val PROTECTIONS = listOf(
            "Cella: tensione alta", "Cella: tensione bassa", "Tensione totale alta", "Tensione totale bassa",
            "Carica: temperatura alta", "Carica: temperatura bassa", "Scarica: temperatura alta",
            "Scarica: temperatura bassa", "Carica: corrente alta", "Scarica: corrente alta", "Corto circuito",
            "BMS: errore interno", "BMS: blocco software",
        )
    }
}

data class CellReading(val millivolts: List<Int>) {
    val min get() = millivolts.min()
    val max get() = millivolts.max()
    val delta get() = max - min
}

object JbdDecoder {
    /** null se il frame non e' una risposta 0x03 coerente. */
    fun battery(frame: JbdFrame): BatteryReading? {
        if (frame.command != 0x03 || frame.status != 0 || frame.length < 23) return null
        val sensors = frame.u8(22)
        if (frame.length < 23 + 2 * sensors) return null
        val soc = frame.u8(19)
        if (soc > 100) return null
        val fet = frame.u8(20)
        return BatteryReading(
            volts = frame.u16(0) / 100.0,
            amps = frame.s16(2) / 100.0,
            remainingAh = frame.u16(4) / 100.0,
            nominalAh = frame.u16(6) / 100.0,
            soc = soc,
            cycles = frame.u16(8),
            protection = frame.u16(16),
            chargeEnabled = fet and 1 != 0,
            dischargeEnabled = fet and 2 != 0,
            cellCount = frame.u8(21),
            temperatures = List(minOf(sensors, 8)) { (frame.u16(23 + 2 * it) - 2731) / 10.0 },
        )
    }

    fun cells(frame: JbdFrame): CellReading? {
        if (frame.command != 0x04 || frame.status != 0) return null
        if (frame.length == 0 || frame.length % 2 != 0 || frame.length > 64) return null
        return CellReading(List(frame.length / 2) { frame.u16(2 * it) })
    }
}

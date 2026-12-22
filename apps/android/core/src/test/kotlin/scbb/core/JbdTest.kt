package scbb.core

import org.junit.Assert.*
import org.junit.Test
import kotlin.random.Random

/** Frame inventati, o esempi pubblicati nella documentazione del protocollo: nessuna batteria reale. */
class JbdTest {
    private val synthetic = hex("DD 03 00 1B 05 30 FB 2E 6C C0 7D 00 00 0C 34 6F 00 00 00 00 00 00 20 57 03 04 02 0B 82 0A 77 FA A1 77")
    private val syntheticCells = hex("DD 04 00 08 0C F9 0C F6 0D 02 0C FD FC D9 77")
    private val documented = hex("DD 03 00 1F 19 DF F8 24 0D A5 0F A0 00 02 24 91 00 00 00 00 00 00 12 57 03 11 04 0B 98 0B A9 0B 96 0B 97 F8 9A 77")
    private val documentedCells = hex("DD 04 00 1E 0F 66 0F 63 0F 63 0F 64 0F 3E 0F 63 0F 37 0F 5B 0F 65 0F 3B 0F 63 0F 63 0F 3C 0F 66 0F 3D F9 F9 77")

    @Test fun `le uniche richieste possibili sono le due di lettura`() {
        assertEquals(2, JbdRequest.entries.size)
        assertArrayEquals(hex("DD A5 03 00 FF FD 77"), JbdRequest.BasicInfo.bytes())
        assertArrayEquals(hex("DD A5 04 00 FF FC 77"), JbdRequest.CellVoltages.bytes())
        // 0xA5 = lettura; 0x5A sarebbe scrittura.
        JbdRequest.entries.forEach { assertEquals(0xA5.toByte(), it.bytes()[1]) }
    }

    @Test fun `legge i valori principali`() {
        val r = JbdDecoder.battery(JbdAssembler().push(synthetic).single())!!
        assertEquals(13.28, r.volts, 1e-9)
        assertEquals(-12.34, r.amps, 1e-9)
        assertEquals(278.4, r.remainingAh, 1e-9)
        assertEquals(320.0, r.nominalAh, 1e-9)
        assertEquals(87, r.soc)
        assertEquals(12, r.cycles)
        assertEquals(listOf(21.5, -5.2), r.temperatures)
        assertEquals(BatteryReading.Flow.Discharging, r.flow())
        assertEquals(-163.8752, r.watts, 1e-9)
        assertTrue(r.warnings().isEmpty())
    }

    @Test fun `legge l'esempio della documentazione`() {
        val r = JbdDecoder.battery(JbdAssembler().push(documented).single())!!
        assertEquals(66.23, r.volts, 1e-9)
        assertEquals(-20.12, r.amps, 1e-9)
        assertEquals(87, r.soc)
        val cells = JbdDecoder.cells(JbdAssembler().push(documentedCells).single())!!
        assertEquals(15, cells.millivolts.size)
        assertEquals(3895, cells.min)
        assertEquals(47, cells.delta)
    }

    @Test fun `ricompone frame spezzati in ogni punto`() {
        val stream = synthetic + syntheticCells
        for (cut in 1 until stream.size) {
            val a = JbdAssembler()
            val frames = a.push(stream.copyOf(cut)) + a.push(stream.copyOfRange(cut, stream.size))
            assertEquals("taglio $cut", listOf(3, 4), frames.map { it.command })
            assertEquals(0, a.problems)
        }
        val byteByByte = JbdAssembler()
        assertEquals(2, stream.toList().flatMap { byteByByte.push(byteArrayOf(it)) }.size)
    }

    @Test fun `un frame alterato non viene mai accettato`() {
        for (i in synthetic.indices) for (bit in 0 until 8) {
            val broken = synthetic.copyOf().also { it[i] = (it[i].toInt() xor (1 shl bit)).toByte() }
            assertTrue("byte $i bit $bit", JbdAssembler().push(broken).mapNotNull(JbdDecoder::battery).isEmpty())
        }
    }

    @Test fun `dopo dati rovinati riprende dal frame buono`() {
        val a = JbdAssembler()
        val broken = synthetic.copyOf().also { it[10] = 0x55 }
        assertEquals(1, a.push(broken + hex("00 DD 12") + syntheticCells).size)
        assertTrue(a.problems > 0)
        assertEquals(3334, JbdDecoder.cells(a.push(syntheticCells).single())!!.max + 4)
    }

    @Test fun `rumore casuale non produce eccezioni`() {
        val random = Random(7)
        val a = JbdAssembler()
        repeat(20_000) {
            val noise = random.nextBytes(random.nextInt(0, 40))
            if (noise.isNotEmpty() && random.nextBoolean()) noise[0] = 0xDD.toByte()
            a.push(noise).forEach { JbdDecoder.battery(it); JbdDecoder.cells(it) }
        }
    }

    @Test fun `rifiuta risposte incoerenti`() {
        assertNull(JbdDecoder.battery(frame(3, 0x80, ByteArray(0))))
        assertNull(JbdDecoder.battery(frame(3, 0, ByteArray(10))))
        assertNull("carica oltre 100", JbdDecoder.battery(frame(3, 0, ByteArray(23).also { it[19] = 101 })))
        assertNull("sensori dichiarati ma assenti", JbdDecoder.battery(frame(3, 0, ByteArray(23).also { it[22] = 2 })))
        assertNull(JbdDecoder.cells(frame(4, 0, ByteArray(3))))
        assertNull(JbdDecoder.cells(frame(4, 0, ByteArray(0))))
    }

    @Test fun `spiega protezioni e interruttori spenti`() {
        val r = JbdDecoder.battery(frame(3, 0, ByteArray(23).also { it[17] = 0x02; it[20] = 1 }))!!
        assertEquals(listOf("Cella: tensione bassa", "Scarica disattivata nel BMS"), r.warnings())
    }

    @Test fun `le celle si chiedono solo dopo i dati principali`() {
        val p = PollScheduler()
        p.begin(0)
        assertEquals(PollScheduler.Action.Send(JbdRequest.BasicInfo), p.next(0))
        assertEquals(PollScheduler.Action.None, p.next(500))
        p.onResponse(JbdRequest.BasicInfo, 600)
        assertEquals(PollScheduler.Action.Send(JbdRequest.CellVoltages), p.next(600))
        assertEquals("una richiesta alla volta", PollScheduler.Action.None, p.next(1590))
        // Le celle non rispondono: si torna ai dati principali senza bloccarsi.
        assertEquals(PollScheduler.Action.Send(JbdRequest.BasicInfo), p.next(1600))
    }

    @Test fun `senza dati validi il collegamento scade`() {
        val p = PollScheduler()
        p.begin(0)
        var now = 0L
        while (p.next(now) != PollScheduler.Action.LinkTimeout) now += 100
        assertEquals(10_000, now)
    }

    @Test fun `attese crescenti azzerate da un dato valido`() {
        val b = Backoff()
        assertEquals(listOf(2000L, 4000L, 8000L, 15_000L, 15_000L), List(5) { b.nextMs() })
        b.reset()
        assertEquals(2000, b.nextMs())
    }

    @Test fun `collegato senza dati freschi si mostra come dati vecchi`() {
        assertEquals(BmsStatus.Connected, shownStatus(BmsStatus.Connected, 5000))
        assertEquals(BmsStatus.Stale, shownStatus(BmsStatus.Connected, 5001))
        assertEquals(BmsStatus.Searching, shownStatus(BmsStatus.Searching, null))
    }

    @Test fun `il log non contiene indirizzi ne' coordinate`() {
        val log = DiagLog(2)
        val address = List(6) { "A$it" }.joinToString(":")
        log.add("BLE", "collegato a $address", 1)
        log.add("GPS", "punto 0.00123 1.40000 distanza 12.5", 2)
        assertEquals("1 BLE collegato a [indirizzo]\n2 GPS punto [posizione] [posizione] distanza 12.5", log.text())
        log.add("X", "y", 3)
        assertEquals(2, log.text().lines().size)
        assertFalse(GeoPoint(0.5, 1.5).toString().contains("5"))
    }

    private fun frame(command: Int, status: Int, payload: ByteArray): JbdFrame {
        val body = bytesOf(0xDD, command, status, payload.size) + payload
        val sum = jbdChecksum(body, 2, body.size)
        return JbdAssembler().push(body + bytesOf(sum shr 8, sum and 0xFF, 0x77)).single()
    }
}

fun hex(text: String) = text.split(' ').map { it.toInt(16).toByte() }.toByteArray()

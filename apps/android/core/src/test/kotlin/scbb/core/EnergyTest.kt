package scbb.core

import org.junit.Assert.*
import org.junit.Test

class EnergyTest {
    private fun reading(amps: Double, volts: Double = 13.0) =
        BatteryReading(volts, amps, 200.0, 320.0, 62, 3, 0, true, true, 4, listOf(20.0))

    @Test fun `un'ora di scarica costante`() {
        val m = EnergyMeter()
        val samples = (0..3600).mapNotNull { m.add(it * 1000L, 1_800_000_000L + it, reading(-10.0)) }
        assertEquals(60, samples.size)
        assertEquals(130.0, samples.sumOf { it.whOut }, 1e-6)
        assertEquals(0.0, samples.sumOf { it.whIn }, 0.0)
        assertTrue(samples.all { it.coverage == 100 && it.seconds == 60L })
        assertEquals(1_800_000_060L, samples.first().endSeconds)
    }

    @Test fun `entrata e uscita non si annullano`() {
        val m = EnergyMeter()
        val s = (0..60).mapNotNull { m.add(it * 1000L, it.toLong(), reading(if (it < 30) 10.0 else -10.0)) }.single()
        // Nel secondo di passaggio l'energia si divide a metà.
        assertEquals(130.0 * 29.25 / 3600, s.whIn, 1e-9)
        assertEquals(130.0 * 30.25 / 3600, s.whOut, 1e-9)
    }

    @Test fun `i buchi restano buchi`() {
        val m = EnergyMeter()
        m.add(0, 0, reading(-10.0))
        m.add(3000, 3, reading(-10.0))
        val s = m.add(60_000, 60, reading(-10.0))!!
        assertEquals(5, s.coverage)
        assertEquals(130.0 * 3 / 3600, s.whOut, 1e-9)
    }

    @Test fun `una notte scollegati non diventa un campione`() {
        val m = EnergyMeter()
        (0..20).forEach { m.add(it * 1000L, it.toLong(), reading(-10.0)) }
        val before = m.add(8 * 3_600_000L, 8 * 3600L, reading(-10.0))!!
        assertEquals(20L, before.seconds)
        assertEquals(20L, before.endSeconds)
        assertNull(m.add(8 * 3_600_000L + 1000, 8 * 3600L + 1, reading(-10.0)))
        assertEquals(1L, m.finish(8 * 3600L + 1)!!.seconds)
    }

    @Test fun `la chiusura salva l'intervallo parziale e non quello vuoto`() {
        val m = EnergyMeter()
        assertNull(m.finish(0))
        m.add(0, 0, reading(5.0))
        assertNull(m.finish(1))
        m.add(10_000, 10, reading(5.0))
        m.add(12_000, 12, reading(5.0))
        assertEquals(2L, m.finish(12)!!.seconds)
        assertNull(m.finish(13))
    }

    @Test fun `la riga segue il formato e i totali tornano`() {
        val m = EnergyMeter()
        val s = (0..60).mapNotNull { m.add(it * 1000L, 1_800_000_000L + it, reading(-12.0), CellReading(listOf(3300, 3310))) }.single()
        val row = Json.parseObject(Json.write(s.toJson()))
        assertEquals("energy.sample", row["type"])
        assertEquals(listOf(3300L, 3310L), row["cell"])
        assertEquals(2.6, row.number("wh_out")!!, 1e-9)
        val totals = EnergyTotals.of(listOf(row, row + ("cov" to 50L), mapOf("type" to "altro")))
        assertEquals(5.2, totals.whOut, 1e-9)
        assertEquals(75, totals.coverage)
        assertEquals(120, totals.seconds)
    }
}

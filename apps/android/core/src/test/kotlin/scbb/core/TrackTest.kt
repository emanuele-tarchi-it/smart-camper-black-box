package scbb.core

import org.junit.Assert.*
import org.junit.Test
import java.util.Random

/** Percorsi inventati, in mezzo all'Oceano Atlantico vicino a 0,0. */
class TrackTest {
    private val metre = 1 / 111_195.08
    private fun fix(seconds: Double, metres: Double, kmh: Double, accuracy: Double = 5.0, side: Double = 0.0) =
        Fix((seconds * 1000).toLong(), GeoPoint(side * metre, metres * metre), kmh / 3.6, accuracy)

    @Test fun `misura una distanza nota`() {
        assertEquals(111_195.08, distanceMetres(GeoPoint(0.0, 0.0), GeoPoint(0.0, 1.0)), 0.5)
        assertEquals(1000.0, distanceMetres(GeoPoint(0.0, 179.9955), GeoPoint(0.0, -179.9955)), 2.0)
    }

    @Test fun `conta la strada fatta`() {
        val f = TrackFilter()
        val total = (0..600).sumOf { f.update(fix(it.toDouble(), it * 20.0, 72.0)) }
        assertEquals(12_000.0, total, 15.0)
    }

    @Test fun `otto ore da fermi con tremolio fanno al massimo pochi metri`() {
        val f = TrackFilter()
        val r = Random(1)
        val total = (0 until 8 * 3600).sumOf {
            f.update(fix(it.toDouble(), r.nextGaussian() * 6, Math.abs(r.nextGaussian()) * 0.8, 12.0, r.nextGaussian() * 6))
        }
        assertTrue("$total metri", total < 50)
    }

    @Test fun `ignora punti imprecisi e salti isolati`() {
        val f = TrackFilter()
        f.update(fix(0.0, 0.0, 50.0))
        assertEquals(0.0, f.update(fix(1.0, 500.0, 50.0, accuracy = 80.0)), 0.0)
        assertEquals(0.0, f.update(fix(2.0, 5000.0, 50.0)), 0.0)
        assertEquals(42.0, f.update(fix(3.0, 42.0, 50.0)), 0.1)
    }

    @Test fun `una galleria breve si unisce, una lunga pausa no`() {
        val f = TrackFilter()
        f.update(fix(0.0, 0.0, 70.0))
        assertEquals(1200.0, f.update(fix(60.0, 1200.0, 70.0)), 1.0)
        assertEquals(1200.0, f.bridgedMetres, 1.0)
        assertEquals(0.0, f.update(fix(60.0 + 3600, 40_000.0, 70.0)), 0.0)
        assertEquals(1, f.lostGaps)
        assertEquals(20.0, f.update(fix(61.0 + 3600, 40_020.0, 70.0)), 0.1)
    }

    @Test fun `un salto che insiste sposta il punto senza contare strada`() {
        val f = TrackFilter()
        f.update(fix(0.0, 0.0, 50.0))
        assertEquals(0.0, (1..5).sumOf { f.update(fix(it.toDouble(), 9000.0 + it * 14, 50.0)) }, 0.0)
        assertEquals(14.0, f.update(fix(6.0, 9084.0, 50.0)), 0.1)
    }

    @Test fun `odometro sconosciuto finche' non si inserisce, poi stimato`() {
        val unknown = Odometer().plus(500.0)
        assertNull(unknown.km)
        val o = unknown.corrected(50_000).plus(1_600.0)
        assertEquals(50_001L, o.km)
        assertEquals(50_010L, o.corrected(50_010).km)
        assertEquals("mai indietro", 50_001L, o.plus(-900.0).km)
    }

    @Test fun `riconosce sosta e ripartenza con gli orari giusti`() {
        val d = StopDetector()
        val events = ArrayList<Pair<Int, StopDetector.Event>>()
        for (s in 0..2000) {
            val kmh = when (s) { in 0..99 -> 60.0; in 100..1499 -> 0.5; else -> 40.0 }
            d.update(fix(s.toDouble(), 0.0, kmh))?.let { events.add(s to it) }
        }
        assertEquals(2, events.size)
        assertEquals(400, events[0].first)
        assertEquals(100_000L, (events[0].second as StopDetector.Event.Arrived).fix.timeMs)
        assertEquals(1_500_000L, (events[1].second as StopDetector.Event.Left).fix.timeMs)
    }

    @Test fun `un semaforo non e' una sosta e una manovra non e' una partenza`() {
        val d = StopDetector()
        assertTrue((0..280).all { d.update(fix(it.toDouble(), 0.0, 0.0)) == null })
        assertNull(d.update(fix(281.0, 0.0, 30.0)))
        d.resume(alreadyStopped = true)
        assertTrue((300..310).all { d.update(fix(it.toDouble(), 0.0, 12.0)) == null })
        assertNull(d.update(fix(311.0, 0.0, 0.0)))
    }
}

package scbb.core

import org.junit.Assert.*
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.File

/** Finto cifrario, solo per i test: basta a dimostrare che il testo non resta in chiaro. */
class TestSealer(var available: Boolean = true) : Sealer {
    override fun seal(plain: String) = plain.reversed().map { (it.code xor 1).toChar() }.joinToString("")
    override fun open(sealed: String) = if (available) sealed.map { (it.code xor 1).toChar() }.joinToString("").reversed() else null
}

class DiaryTest {
    @get:Rule val folder = TemporaryFolder()
    private val file by lazy { File(folder.root, "diary.log") }
    private fun diary(sealer: Sealer = TestSealer()) = Diary(Journal(file), sealer)
    private fun at(t: Long, km: Long? = null) = Moment(t, GeoPoint(0.25, 0.75), km)

    @Test fun `un viaggio con sosta sopravvive al riavvio`() {
        val d = diary()
        assertNotNull(d.startTrip(at(1000, 50_000), PositionPolicy.Encrypted))
        assertNull("un solo viaggio aperto", d.startTrip(at(1001), PositionPolicy.Encrypted))
        d.arrive(at(2000, 50_040), PositionPolicy.Encrypted)
        assertNotNull(diary().view.openStop)
        diary().leave(at(2000 + 35 * 60, 50_040), PositionPolicy.Encrypted)
        diary().endTrip(at(9000, 50_100), PositionPolicy.Encrypted)
        val view = diary().view
        assertEquals(35L, view.stops.single().minutes)
        assertEquals(50_100L, view.trips.single().end!!.odometerKm)
        assertEquals(0.75, view.trips.single().start.point!!.lon, 0.0)
        assertNull(view.openTrip)
        assertNull(view.openStop)
    }

    @Test fun `posizioni e note cifrate non compaiono nel file`() {
        val d = diary()
        val stop = d.arrive(at(1000), PositionPolicy.Encrypted)
        d.note(stop, "Nota inventata", 1001, PositionPolicy.None)
        val text = file.readText()
        assertFalse(text.contains("0.25") || text.contains("inventata") || text.contains("\"pos\""))
        assertEquals("Nota inventata", diary().view.notes.single().text)
    }

    @Test fun `senza la chiave il diario si legge e dichiara che cosa manca`() {
        diary().arrive(at(1000), PositionPolicy.Encrypted)
        val d = diary(TestSealer(available = false))
        assertEquals(1, d.unreadable())
        assertNull(d.view.stops.single().at.point)
        assertEquals(1000L, d.view.stops.single().at.seconds)
    }

    @Test fun `senza posizioni precise non si salva nulla`() {
        diary().arrive(at(1000), PositionPolicy.None)
        assertFalse(file.readText().contains("sealed"))
        assertNull(diary().view.stops.single().at.point)
    }

    @Test fun `rifornimento in sospeso, completato a pezzi`() {
        val d = diary()
        val id = d.refuel(at(1000, 50_110), PositionPolicy.Encrypted)
        assertTrue(d.view.pending.single().data == RefuelData())
        d.completeRefuel(id, RefuelData(litres = 45.5, cost = 81.9), 2000)
        assertTrue("mancano ancora chilometri e pieno", d.view.refuels.single().pending)
        assertEquals("la stima non diventa reale", null, d.view.refuels.single().data.odometerKm)
        assertEquals(1.8, d.view.refuels.single().data.pricePerLitre!!, 1e-9)
        d.completeRefuel(id, RefuelData(odometerKm = 50_112, full = false), 2100)
        assertTrue(diary().view.pending.isEmpty())
        d.completeRefuel(id, RefuelData(litres = 46.0), 2200)
        assertEquals("la correzione vale", 46.0, diary().view.refuels.single().data.litres!!, 0.0)
    }

    @Test fun `valori impossibili rifiutati`() {
        val d = diary()
        val id = d.refuel(at(1), PositionPolicy.None)
        listOf(RefuelData(), RefuelData(litres = 0.0), RefuelData(cost = -1.0), RefuelData(litres = Double.NaN), RefuelData(odometerKm = 0))
            .forEach { assertNull(d.completeRefuel(id, it, 2)) }
        assertNull(d.completeRefuel("inesistente", RefuelData(litres = 1.0), 2))
    }

    private fun Diary.fill(t: Long, litres: Double?, km: Long, full: Boolean): String {
        val id = refuel(at(t), PositionPolicy.None)
        completeRefuel(id, RefuelData(litres, litres?.times(2), km, full), t)
        return id
    }

    @Test fun `consumo da pieno a pieno con parziale in mezzo`() {
        val d = diary()
        val first = d.fill(1, 60.0, 50_000, true)
        val partial = d.fill(2, 20.0, 50_300, false)
        val last = d.fill(3, 40.0, 50_600, true)
        assertNull(d.view.fuelStats(first))
        assertNull(d.view.fuelStats(partial))
        val stats = d.view.fuelStats(last)!!
        assertEquals(600, stats.km)
        assertEquals(10.0, stats.litresPer100Km, 1e-9)
        assertEquals(0.2, stats.costPerKm, 1e-9)
    }

    @Test fun `nessun consumo se manca un dato o i chilometri non salgono`() {
        val d = diary()
        d.fill(1, 60.0, 50_000, true)
        d.fill(2, null, 50_300, false)
        assertNull(d.view.fuelStats(d.fill(3, 40.0, 50_600, true)))
        d.fill(4, 10.0, 50_700, true)
        assertNull(d.view.fuelStats(d.fill(5, 10.0, 50_700, true)))
    }

    @Test fun `scrittura interrotta in ogni punto perde al massimo l'ultima riga`() {
        val d = diary()
        d.startTrip(at(1000), PositionPolicy.Encrypted)
        val first = file.length().toInt()
        d.refuel(at(2000), PositionPolicy.Encrypted)
        val whole = file.readBytes()
        for (cut in first until whole.size) {
            file.writeBytes(whole.copyOf(cut))
            val after = diary()
            assertNotNull(after.view.openTrip)
            after.refuel(at(3000), PositionPolicy.None)
            val again = diary()
            assertTrue("taglio $cut", again.view.refuels.any { it.at.seconds == 3000L })
        }
    }

    @Test fun `righe rovinate contate e saltate`() {
        val d = diary()
        d.startTrip(at(1000), PositionPolicy.None)
        file.appendText("spazzatura\n")
        d.refuel(at(2000), PositionPolicy.None)
        val again = diary()
        assertEquals(1, again.damaged)
        assertEquals(1, again.view.refuels.size)
    }

    @Test fun `lo stato piccolo si sostituisce intero`() {
        val state = File(folder.root, "a/stato.json")
        state.replaceSafely("uno")
        state.replaceSafely("due")
        assertEquals("due", state.readText())
        assertEquals(1, state.parentFile.list()!!.size)
    }

    @Test fun `identificativi sempre diversi`() = assertEquals(5000, List(5000) { randomId() }.toSet().size)
}

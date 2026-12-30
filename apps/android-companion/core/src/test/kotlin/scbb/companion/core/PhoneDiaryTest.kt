package scbb.companion.core

import com.goterl.lazysodium.SodiumJava
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import scbb.companion.core.DiaryKeys.Kind
import java.io.File

/** Il diario scritto dal telefono. Codice pubblico, posizioni in mezzo all'oceano, luoghi e spese inventati. */
class PhoneDiaryTest {
    private val sodium = SodiumJava()
    private val code = Regex("(?m)^codice\\s*=\\s*(.+)$").find(File(System.getProperty("privacy.doc")).readText())!!.groupValues[1].trim()
    private val keys = DiaryKeys.from(sodium, RecoveryCode.entropy(code))
    private val T = 1800000000L
    private val here = Point(5000000, -12500000)

    /** Come fa l'app: ogni gruppo di righe si aggiunge a cio' che c'e'. */
    private inner class Phone {
        var bytes = PhoneDiary.start(keys)
        var file = Files.openDiary(keys, bytes)
        val view get() = Diary.interpret(file.records)
        fun add(bodies: List<String>) { PhoneDiary.append(keys, bytes, file, bodies).let { bytes = it.first; file = it.second } }
        fun add(vararg bodies: String) = add(bodies.toList())
        fun refuel(event: Event, l: Long = 0, c: Long = 0, k: Long = 0, full: Boolean? = null) = add(PhoneDiary.refuel(file, event, l, c, k, full))
    }

    private fun story() = Phone().apply {
        refuel(Event(T, here), 6000, 10800, 100000, true)
        add(PhoneDiary.depart(Event(T + 600, here, 100000, "Casa; \"base\" <1> & però")))
        add(PhoneDiary.stop(Event(T + 7800, null, 0, "=Lago")))
        refuel(Event(T + 7900)) // niente di niente: da completare
        add(PhoneDiary.depart(Event(T + 9600)))
        add(PhoneDiary.stop(Event(T + 16800, Point(5200000, -12700000), 100250)), PhoneDiary.END)
    }

    @Test fun codiceNuovo() {
        val codes = List(50) { PhoneDiary.newCode() }
        assertEquals(50, codes.map { it.toList() }.toSet().size)
        for (entropy in codes + listOf(ByteArray(16), ByteArray(16) { -1 })) {
            val words = RecoveryCode.words(entropy)
            assertEquals(12, words.size)
            assertArrayEquals(entropy, RecoveryCode.entropy(words.joinToString(" ")))
        }
        assertEquals(code, RecoveryCode.words(RecoveryCode.entropy(code)).joinToString(" "))
        val pixels = Qr.draw("SCBB1 $code", 400)
        assertEquals("SCBB1 $code", Qr.fromPixels(pixels, 400, 400))
        assertNotEquals(DiaryKeys.from(sodium, codes[0]).name, DiaryKeys.from(sodium, codes[1]).name)
    }

    @Test fun diarioVuotoSiApre() {
        val phone = Phone()
        assertEquals(0, phone.file.records.size)
        assertFalse(phone.file.headerDamaged)
        assertFalse("vuoto: non si sa di chi e'", PhoneDiary.isPhone(phone.file))
        assertEquals(1L, PhoneDiary.next(phone.file))
        assertNull(phone.view.openTrip)
        assertEquals(0L, PhoneDiary.lastStage(phone.view))
    }

    @Test fun viaggioScrittoAMano() {
        val phone = story()
        // Cio' che sta in memoria e' cio' che si rilegge dal file.
        val again = Files.openDiary(keys, phone.bytes)
        assertEquals(phone.file.records.map { it.number to it.text }, again.records.map { it.number to it.text })
        assertEquals(0L, again.bad + again.conflicts + again.missing)
        assertTrue(PhoneDiary.isPhone(again))
        val view = phone.view
        val trip = view.trips.single()
        assertEquals(250_000L, trip.metres)
        assertFalse(trip.open)
        assertEquals("Casa; \"base\" <1> & però", trip.start.place)
        assertEquals(listOf("=Lago", null), trip.stops.map { it.moment.place })
        assertEquals(listOf(false, true), trip.stops.map { it.arrival })
        assertEquals(30L, trip.stops[0].minutes)
        assertEquals(listOf(false, true), view.refuels.map { it.pending })
        assertEquals(0, view.unknown + view.orphans)
        assertEquals(T + 16800, PhoneDiary.lastStage(view))
        File(System.getProperty("fixes.out")).resolveSibling("telefono.dia").writeBytes(phone.bytes) // riaperto da Python in CI
    }

    @Test fun statoDelViaggio() {
        val phone = Phone()
        phone.add(PhoneDiary.depart(Event(T)))
        assertTrue(phone.view.openTrip != null && phone.view.resting == null)
        phone.add(PhoneDiary.stop(Event(T + 60)))
        assertTrue(phone.view.openTrip != null && phone.view.resting != null)
        phone.add(PhoneDiary.END)
        assertNull(phone.view.openTrip)
        phone.add(PhoneDiary.depart(Event(T + 120)))
        assertEquals(2, phone.view.trips.size)
        assertNull(phone.view.resting)
    }

    @Test fun rifornimentoCompletatoDopo() {
        val phone = Phone()
        phone.refuel(Event(T), 5000, 9000, 1000, true)
        phone.refuel(Event(T + 100))
        assertNull(phone.view.fuelStats(1))
        val pending = phone.view.refuels[1]
        phone.add(PhoneDiary.details(Diary.fixBody(pending, 4000, 7600, 0, null)!!))
        assertTrue("mancano km e pieno", phone.view.refuels[1].pending)
        assertNull(phone.view.fuelStats(1))
        phone.add(PhoneDiary.details(Diary.fixBody(phone.view.refuels[1], 4000, 7600, 1400, true)!!))
        val stats = phone.view.fuelStats(1)!!
        assertEquals(listOf(400L, 10_000L, 190L), listOf(stats.kilometres, stats.milliLitresPer100Km, stats.tenthCentsPerKm))
        assertNull("il primo pieno non ha un prima", phone.view.fuelStats(0))
    }

    @Test fun scontrinoAggiuntoInRitardo() {
        val phone = Phone()
        phone.refuel(Event(T), 5000, 9000, 1000, true)
        phone.refuel(Event(T + 200), 4000, 7600, 2000, true)
        assertEquals(4000L, phone.view.fuelStats(1)!!.milliLitresPer100Km)
        phone.refuel(Event(T + 100), 3000, 5400, 1500, false)
        assertEquals(listOf(T, T + 100, T + 200), phone.view.refuels.map { it.moment.utc })
        assertEquals("conta anche quello in mezzo", 7000L, phone.view.fuelStats(2)!!.milliLitresPer100Km)
    }

    @Test fun rigaPiuLungaPossibileENomiStrani() {
        val worst = Event(4294967295, Point(-900000000, -1800000000), PhoneDiary.MAX_KILOMETRES, "à".repeat(14) + "abc")
        assertTrue(PhoneDiary.placeFits(worst.place))
        assertFalse(PhoneDiary.placeFits("à".repeat(15)))
        for (body in listOf(PhoneDiary.depart(worst), PhoneDiary.stop(worst))) {
            assertTrue("S1;4294967295;$body".length < Diary.MAX_TEXT)
            assertEquals(worst.place, Diary.parse("S1;4294967295;$body")!!.place)
        }
        assertNull(Diary.parse("S1;1;$T;ST;n=%")!!.place)
        assertNull(Diary.parse("S1;1;$T;ST;n=")!!.place)
        assertEquals("ab", Diary.parse("S1;1;$T;ST;n=a%00%0Ab")!!.place)
        assertFalse(Diary.parse("S1;1;$T;ST;a=9")!!.phone)
    }

    @Test fun copiaTagliataSiContinua() {
        val whole = story()
        for (cut in listOf(1, 10, 200)) {
            val bytes = whole.bytes.copyOf(whole.bytes.size - cut)
            val file = Files.openDiary(keys, bytes)
            val (more, after) = PhoneDiary.append(keys, bytes, file, listOf(PhoneDiary.depart(Event(T + 90000))))
            val again = Files.openDiary(keys, more)
            assertEquals(after.records.map { it.text }, again.records.map { it.text })
            assertEquals(0L, again.missing)
        }
    }

    @Test fun maiSulDiarioDiUnM5Stack() {
        val firmware = PhoneDiary.start(keys) + (keys.seal(1, "S1;1;$T;RF", Kind.DIARY) + "\n").toByteArray()
        val file = Files.openDiary(keys, firmware)
        assertFalse(PhoneDiary.isPhone(file))
        // Nemmeno se solo una riga e' di un altro.
        assertFalse(PhoneDiary.isPhone(PhoneDiary.append(keys, firmware, file, listOf(PhoneDiary.stop(Event(T + 9)))).second))
    }

    @Test fun oraScrittaAMano() {
        assertEquals("15/01/2027 09:00", PhoneDiary.showTime(T))
        for (typed in listOf("15/01/2027 09:00", " 15/1/2027  9:00 ")) assertEquals(T, PhoneDiary.readTime(typed))
        for (bad in listOf("", "ieri", "31/02/2027 09:00", "15/01/27 09:00", "15/01/2027", "15/01/2027 25:00")) assertNull(bad, PhoneDiary.readTime(bad))
    }

    @Test fun esportazioniConILuoghi() {
        val phone = story()
        val diary = OpenDiary(keys.name, phone.file, emptyList())
        val trips = Exports.tripsCsv(diary).split("\r\n")
        assertTrue(trips[0].endsWith(";luogo"))
        assertTrue(trips[1], trips[1].endsWith(";250,0;\"Casa; \"\"base\"\" <1> & però\""))
        assertTrue("non e' una formula", trips[2].endsWith(";30;;'=Lago"))
        assertTrue(Exports.refuelsCsv(diary).split("\r\n")[2].contains(";da completare;no;;;"))
        assertTrue("\"luogo\": \"=Lago\"" in Exports.json(diary, T))
        val xml = javax.xml.parsers.DocumentBuilderFactory.newInstance().newDocumentBuilder().parse(Exports.gpx(diary, T).byteInputStream())
        val names = xml.getElementsByTagName("name").let { list -> List(list.length) { list.item(it).textContent } }
        assertTrue("$names", "Partenza: Casa; \"base\" <1> & però" in names)
    }

    @Test fun copiaCompletaDelTelefono() {
        val phone = story()
        val archive = Archive.open(Archive.write(keys.name, listOf(ArchiveFile("vault/${keys.name}.dia", Archive.DIARY, phone.bytes)), T))
        assertArrayEquals(phone.bytes, archive.files.single().bytes)
    }

    @Test fun schizzoInMetri() {
        val sketch = Sketch(listOf(Point(0, 0), Point(10_000_000, 0), Point(10_000_000, 10_000_000)))
        assertEquals(111_195.0, sketch.height, 1.0)
        assertEquals(111_195.0, sketch.width, 10.0)
        assertTrue(sketch.north(Point(10_000_000, 0)) > 0 && sketch.east(Point(0, 0)) < 0)
        assertEquals(0.0, Sketch(listOf(here)).width, 0.0)
    }
}

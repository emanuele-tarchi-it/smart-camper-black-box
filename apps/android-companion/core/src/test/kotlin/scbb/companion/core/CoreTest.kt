package scbb.companion.core

import com.goterl.lazysodium.SodiumJava
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Test
import scbb.companion.core.DiaryKeys.Kind
import java.io.File

/** Solo codici pubblici o fatti di numeri in fila, posizioni in mezzo all'oceano, spese inventate. */
class CoreTest {
    companion object {
        private val sodium = SodiumJava()
        private val doc = File(System.getProperty("privacy.doc")).readText()
        private fun vector(name: String) = Regex("(?m)^$name\\s*=\\s*(.+)$").find(doc)!!.groupValues[1].trim()
        private val CODE = vector("codice")
        private val LINE = vector("riga")
        private val keys = DiaryKeys.from(sodium, RecoveryCode.entropy(CODE))
        private val otherKeys = DiaryKeys.from(sodium, ByteArray(16) { (50 + it).toByte() })
        private const val T = 1800000000L
    }

    private fun hex(data: ByteArray) = data.joinToString("") { "%02x".format(it) }
    private fun lines(vararg bodies: String, with: DiaryKeys = keys) =
        bodies.mapIndexed { i, body -> with.seal(i + 1L, "S1;${i + 1};$body", Kind.DIARY) }
    private fun file(lines: List<String>, name: String = keys.name) =
        ("SCBB-DIARIO;1;$name\n" + lines.joinToString("") { it + "\n" }).toByteArray(Charsets.ISO_8859_1)
    private fun open(vararg bodies: String, fixes: List<Fix> = emptyList()) = OpenDiary(keys.name, Files.openDiary(keys, file(lines(*bodies))), fixes)
    private fun fails(part: String, action: () -> Unit) {
        val error = assertThrows(ReadableError::class.java) { action() }
        assertTrue(error.message, error.message!!.contains(part))
    }

    // --- Codice e chiavi ---
    @Test fun vettorePubblicato() {
        assertEquals(vector("entropia"), hex(RecoveryCode.entropy(CODE)))
        assertEquals(vector("pubblica"), hex(keys.publicKey))
        assertEquals(vector("nome"), keys.name)
        val opened = keys.open(LINE, Kind.DIARY)!!
        assertEquals(1L, opened.number)
        assertEquals(vector("testo"), opened.text)
    }

    @Test fun codiceScrittoInModiDiversi() {
        val words = CODE.split(" ")
        for (typed in listOf("SCBB1 $CODE", CODE.uppercase(), words.joinToString(",\n"), words.mapIndexed { i, w -> "${i + 1}. $w" }.joinToString(" "))) {
            assertArrayEquals(RecoveryCode.entropy(CODE), RecoveryCode.entropy(typed))
        }
    }

    @Test fun codiceSbagliato() {
        val words = CODE.split(" ")
        fails("Servono 12 parole: ne vedo 11") { RecoveryCode.entropy(words.drop(1).joinToString(" ")) }
        fails("ne vedo 0") { RecoveryCode.entropy("") }
        fails("La parola 3 non") { RecoveryCode.entropy(words.mapIndexed { i, w -> if (i == 2) "satirox" else w }.joinToString(" ")) }
        // Il controllo e' di 4 bit: in media uno scambio su 16 lo supera, e allora non torna il nome del diario.
        val swaps = (0 until 11).map { i -> words.toMutableList().also { it[i] = words[i + 1]; it[i + 1] = words[i] }.joinToString(" ") }
        val refused = swaps.filter { typed -> runCatching { RecoveryCode.entropy(typed) }.exceptionOrNull()?.message.orEmpty().contains("una parola è diversa") }
        assertTrue("${refused.size}", refused.size >= 8)
        for (typed in swaps - refused.toSet()) assertFalse(DiaryKeys.from(sodium, RecoveryCode.entropy(typed)).name == keys.name)
        assertEquals(2, RecoveryCode.firstWrongWord("accadere arazzzo satira"))
        assertNull("una parola a meta' non e' ancora sbagliata", RecoveryCode.firstWrongWord("accadere araz"))
        assertEquals(2, RecoveryCode.firstWrongWord("accadere araz "))
    }

    @Test fun chiaviCancellate() {
        val some = DiaryKeys.from(sodium, RecoveryCode.entropy(CODE))
        some.wipe()
        assertNull(some.open(LINE, Kind.DIARY))
        val entropy = RecoveryCode.entropy(CODE)
        DiaryKeys.from(sodium, entropy)
        assertArrayEquals(ByteArray(16), entropy)
    }

    // --- Righe rovinate ---
    @Test fun ogniByteCambiatoSiNota() {
        for (i in LINE.indices) for (c in listOf('A', 'B', ';', '0', '\u00ff')) {
            if (LINE[i] != c) assertNull("posizione $i", keys.open(LINE.replaceRange(i, i + 1, c.toString()), Kind.DIARY))
        }
        // L'ultimo carattere del MAC ha due bit di scarto: anche quelli contano.
        val alphabet = ('A'..'Z') + ('a'..'z') + ('0'..'9') + '-' + '_'
        assertEquals(1, alphabet.count { keys.open(LINE.dropLast(1) + it, Kind.DIARY) != null })
    }

    @Test fun ogniTaglioSiNota() {
        for (n in LINE.indices) assertNull(keys.open(LINE.take(n), Kind.DIARY))
        val good = lines("$T;RF")[0]
        val opened = Files.openDiary(keys, file(listOf(good, "E1;2;" + LINE.drop(5).take(200), "", good)))
        assertEquals(1, opened.records.size)
        assertEquals(1, opened.bad)
        assertEquals(0, opened.conflicts)
    }

    @Test fun righeEstraneeRinumerateOdAltroTipo() {
        assertNull(otherKeys.open(LINE, Kind.DIARY))
        assertNull(keys.open(LINE.replaceFirst("E1;1;", "E1;2;"), Kind.DIARY))
        assertNull(keys.open(LINE, Kind.FIX))
        assertNull(keys.open(keys.seal(1, "C1;1;5;RD;r=1;l=5", Kind.FIX), Kind.DIARY))
        assertNull("numero interno diverso", keys.open(keys.seal(2, "S1;3;$T;RF", Kind.DIARY), Kind.DIARY))
        val mixed = Files.openDiary(keys, file(lines("$T;RF") + lines("$T;RF", "$T;RF", with = otherKeys)))
        assertEquals(1, mixed.records.size)
        assertEquals(2, mixed.bad)
    }

    // --- File ---
    @Test fun righeMancantiDoppieEInDisordine() {
        val all = lines("$T;RF", "$T;RF", "$T;RF", "$T;RF", "$T;RF", "$T;RF")
        val opened = Files.openDiary(keys, file(listOf(all[5], all[2], all[2], all[1])))
        assertEquals(listOf(2L, 3L, 6L), opened.records.map { it.number })
        assertEquals(listOf(1L..1L, 4L..5L), opened.gaps)
        assertEquals(3L, opened.missing)
        assertEquals(0, opened.conflicts)
        val twice = Files.openDiary(keys, file(all + keys.seal(3, "S1;3;$T;TE", Kind.DIARY)))
        assertEquals(1, twice.conflicts)
        assertEquals("S1;3;$T;RF", twice.records[2].text)
    }

    @Test fun fileSbagliati() {
        fails("altro diario: apre f3894d01") { Files.openDiary(keys, file(lines("$T;RF", with = otherKeys), otherKeys.name)) }
        fails("non è un diario SCBB") { Files.openDiary(keys, "una foto\nqualsiasi".toByteArray()) }
        fails("non è un diario SCBB") { Files.openDiary(keys, ByteArray(0)) }
        fails("non è un diario SCBB") { Files.openDiary(keys, ByteArray(5000) { (it * 31).toByte() }) }
        fails("versione più nuova") { Files.openDiary(keys, "SCBB-DIARIO;2;f3894d01\n".toByteArray()) }
        fails("file di correzioni") { Files.openDiary(keys, Files.writeFixes(keys, emptyList())) }
        fails("Questo è un diario") { Files.openFixes(keys, file(emptyList())) }
        assertTrue(Files.openDiary(keys, file(emptyList())).records.isEmpty())
    }

    @Test fun primaRigaRovinataEFineRigaWindows() {
        val text = String(file(lines("$T;RF")), Charsets.ISO_8859_1)
        val damaged = Files.openDiary(keys, text.replaceFirst("SCBB", "\u0000CBB").toByteArray(Charsets.ISO_8859_1))
        assertTrue(damaged.headerDamaged)
        assertEquals(1, damaged.records.size)
        assertEquals(0, damaged.bad)
        val windows = Files.openDiary(keys, text.replace("\n", "\r\n").toByteArray(Charsets.ISO_8859_1))
        assertEquals(1, windows.records.size)
        assertEquals(0, windows.bad)
    }

    // --- Significato ---
    private val story = arrayOf(
        "$T;RF;p=5000000,-12500000;o=100000000", "0;RD;r=1;l=6000;c=10800;k=100000;f=1",
        "${T + 600};DP;p=5000000,-12500000;o=100000000", "${T + 7800};ST;p=5100000,-12600000;o=100120500",
        "${T + 7800};RF;p=5100000,-12600000;o=100120500", "${T + 9600};DP;p=5100000,-12600000;o=100120500",
        "${T + 16800};ST;p=5200000,-12700000;o=100250000", "0;TE",
        "${T + 86400};DP;m=1160;p=5200000,-12700000;o=100250000", "${T + 90000};RF;p=5300000,-12800000;o=100300000",
    )

    @Test fun viaggiSosteERifornimenti() {
        val view = open(*story).view
        assertEquals(2, view.trips.size)
        val (first, second) = view.trips
        assertEquals(250000L, first.metres)
        assertEquals(T + 16800, first.end!!.utc)
        assertEquals(listOf(30L, 1160L), first.stops.map { it.minutes })
        assertEquals(listOf(false, true), first.stops.map { it.arrival })
        assertTrue(second.open)
        assertNull(second.metres)
        assertEquals(listOf(false, true, true), view.refuels.map { it.pending })
        assertEquals(1800L, view.refuels[0].milliEuroPerLitre)
    }

    @Test fun regoleDiFineViaggio() {
        fun trips(vararg bodies: String) = open(*bodies).view.trips
        assertEquals("sotto le 4 ore continua", 1, trips("$T;DP", "$T;ST", "${T + 14399};DP").size)
        assertEquals("4 ore: viaggio nuovo", 2, trips("$T;DP", "$T;ST", "${T + 14400};DP").size)
        assertEquals("senza ora valgono i minuti", 2, trips("0;DP", "0;ST", "0;DP;m=240").size)
        assertEquals("riavvio in marcia", 1, trips("$T;DP", "${T + 99999};DP").size)
        assertNull("odometro corretto all'indietro", trips("$T;DP;o=900", "$T;ST;o=500", "0;TE")[0].metres)
        val loose = open("$T;ST").view
        assertNull(loose.stops.single().tripId)
        assertFalse(loose.stops.single().ended)
    }

    @Test fun righeStraneNonFermanoLaLettura() {
        val diary = open("$T;XX;q=1", "0;GP", "0;RD;r=77;l=5", "$T;RF;z=ciao;abc;o=7", "$T;RF;p=1,2,3", "$T;RF;p=999999999,1", "$T;RF;o=99999999999")
        assertEquals(1, diary.view.unknown)
        assertEquals(1, diary.view.losses)
        assertEquals(1, diary.view.orphans)
        assertEquals(1, diary.view.refuels.size)
        assertEquals(3, diary.file.bad)
    }

    @Test fun consumoSoloConDatiCompleti() {
        fun stats(vararg fixes: Fix) = open(*story, fixes = fixes.toList()).view.fuelStats(2)
        val last = Fix(20, "RD;r=10;l=2000;c=3600;k=100500;f=1")
        assertNull("in mezzo ne manca uno", stats(last))
        val got = stats(Fix(10, "RD;r=5;l=3000;c=5400;k=100120;f=0"), last)!!
        assertEquals(500L, got.kilometres)
        assertEquals(10000L, got.milliLitresPer100Km)
        assertEquals(180L, got.tenthCentsPerKm)
        assertNull("cruscotto che torna indietro", stats(Fix(10, "RD;r=5;l=3000;c=5400;k=100120;f=0"), Fix(20, "RD;r=10;l=2000;c=3600;k=99000;f=1")))
    }

    @Test fun numeriScrittiAMano() {
        fun money(text: String) = Diary.readAmount(text, 2, 999999)
        assertEquals(4530L, money("45,30"))
        assertEquals(4530L, money(" 45.3 € "))
        assertEquals(123450L, money("1.234,50"))
        assertEquals(0L, money(""))
        for (bad in listOf("45,305", "1,2,3", "abc", "-5", "0", "1.23,4", ",5", "99999", "45,", "٤٥")) assertNull(bad, money(bad))
        assertEquals(123456L, Diary.readAmount("123.456", 0, 9999999))
        assertEquals(123456L, Diary.readAmount("123456", 0, 9999999))
        for (bad in listOf("123,4", "123.4", "99999999")) assertNull(bad, Diary.readAmount(bad, 0, 9999999))
    }

    // --- Correzioni ---
    @Test fun correzioniAndataERitorno() {
        val refuel = open(*story).view.refuels[1]
        assertNull(Diary.fixBody(refuel, 0, 0, 0, null))
        val body = Diary.fixBody(refuel, 4530, 8190, 100121, true)!!
        assertEquals("RD;r=5;l=4530;c=8190;k=100121;f=1", body)
        val first = Files.newFix(emptyList(), body, T)
        val second = Files.newFix(listOf(first), "RD;r=5;l=4600", T - 5000)
        assertEquals("l'orologio indietro non cambia l'ordine", T + 1, second.utc)
        val bytes = Files.writeFixes(keys, listOf(first, second))
        val again = Files.openFixes(keys, bytes)
        assertFalse(again.incomplete)
        assertEquals(listOf(first, second), again.fixes)
        val fixed = open(*story, fixes = again.fixes).view.refuels[1]
        assertEquals(4600L, fixed.litres)
        assertFalse(fixed.pending)
        assertTrue(fixed.fixed)
        assertEquals(1, open("$T;DP", fixes = listOf(first)).view.strayFixes)
        assertEquals(listOf(first, second), Files.merge(listOf(second, first), listOf(first)))
        File(System.getProperty("fixes.out")).writeBytes(bytes) // riaperto da tools/check_files.py
    }

    @Test fun correzioniTagliate() {
        val bytes = Files.writeFixes(keys, listOf(Fix(1, "RD;r=1;l=5"), Fix(2, "RD;r=1;l=6")))
        val lines = String(bytes).trimEnd().split("\n")
        assertTrue(Files.openFixes(keys, lines.dropLast(1).joinToString("\n").toByteArray()).incomplete)
        assertTrue(Files.openFixes(keys, bytes.copyOf(bytes.size - 10)).incomplete)
        val middle = Files.openFixes(keys, (lines.take(1) + lines.drop(2)).joinToString("\n").toByteArray())
        assertTrue(middle.incomplete)
        assertEquals(listOf(Fix(2, "RD;r=1;l=6")), middle.fixes)
        fails("altro diario") { Files.openFixes(otherKeys, bytes) }
    }

    @Test fun riconosceIFileDaNonSovrascrivere() {
        assertTrue(Files.isScbbFile(file(emptyList()).copyOf(16)))
        assertFalse(Files.isScbbFile(ByteArray(0)))
        assertTrue(Files.isScbbFile(Files.writeFixes(keys, emptyList()).copyOf(16)))
    }

    @Test fun stessaOraStessoRisultatoInOgniOrdine() {
        val a = listOf(Fix(5, "RD;r=1;l=100"))
        val b = listOf(Fix(5, "RD;r=1;l=200"))
        assertEquals(Files.merge(a, b), Files.merge(b, a))
        assertEquals(b, Files.merge(b, a).drop(1))
    }

    // --- Copia .scbb ---
    private val twoFixes = listOf(Fix(T + 1, "RD;r=5;l=2000;c=3400;k=100300;f=0"), Fix(T + 2, "RD;r=10;l=4000;c=7600;k=100500;f=1"))
    private fun whole(): List<ArchiveFile> {
        val energy = "SCBB-ENERGIA;1;${keys.name}\n" +
            keys.seal(1, "W1;1;$T;CA;b=1;u=300;d=300,297;z=2,0;s=87,278400;v=13280;w=-250000,-90000;e=0,13600;a=0,1025;p=0,3,12", Kind.ENERGY) + "\n"
        return listOf(
            ArchiveFile("vault/${keys.name}.dia", Archive.DIARY, file(lines(*story))),
            ArchiveFile("vault/${keys.name}-correzioni.scbc", Archive.FIXES, Files.writeFixes(keys, twoFixes)),
            ArchiveFile("vault/${keys.name}-001.ene", Archive.ENERGY, energy.toByteArray()),
        )
    }

    @Test fun copiaAndataERitorno() {
        val files = whole() + ArchiveFile("vault/futuro.bin", "x-futuro", ByteArray(256) { it.toByte() })
        val bytes = Archive.write(keys.name, files, T)
        val again = Archive.open(bytes)
        assertEquals(emptyList<String>(), again.problems)
        assertEquals(files.map { it.path to it.type }, again.files.map { it.path to it.type })
        again.files.zip(files).forEach { (a, b) -> assertArrayEquals(a.path, b.bytes, a.bytes) }
        Files.checkEnergy(keys.name, again.of(Archive.ENERGY).single())
        fails("altro diario") { Files.checkEnergy(otherKeys.name, again.of(Archive.ENERGY).single()) }
        fails("non è un registro") { Files.checkEnergy(keys.name, again.of(Archive.DIARY).single()) }
        assertTrue(Files.isScbbFile(bytes.copyOf(16)))
        File(System.getProperty("fixes.out")).resolveSibling("prova.scbb").writeBytes(Archive.write(keys.name, whole(), T)) // riletto da Python in CI
    }

    /** Scritti dall'app web, e da questa: docs/scbb-file.md */
    @Test fun copieScritteDalleDueApp() {
        val vectors = File(System.getProperty("vectors")).listFiles { f -> f.name.endsWith(".scbb.b64") }!!
        assertTrue(vectors.any { it.name == "web.scbb.b64" })
        for (vector in vectors) {
            val archive = Archive.open(java.util.Base64.getMimeDecoder().decode(vector.readBytes()))
            assertEquals(vector.name, emptyList<String>(), archive.problems)
            val opened = Files.openDiary(keys, archive.of(Archive.DIARY).single().bytes)
            assertEquals(0, opened.bad)
            val fixes = Files.openFixes(keys, archive.of(Archive.FIXES).single().bytes)
            assertFalse(fixes.incomplete)
            val view = OpenDiary(keys.name, opened, fixes.fixes).view
            assertEquals(vector.name, listOf(2, 2, 3), listOf(view.trips.size, view.stops.size, view.refuels.size))
            assertEquals(listOf(6000L, 2000L, 4000L), view.refuels.map { it.litres })
            assertTrue(view.refuels.none { it.pending })
            assertEquals(12000L, view.fuelStats(2)!!.milliLitresPer100Km)
            archive.of(Archive.ENERGY).also { assertTrue(it.isNotEmpty()) }.forEach { Files.checkEnergy(keys.name, it) }
        }
    }

    @Test fun copieRovinate() {
        fun zip(vararg entries: Pair<String, ByteArray>): ByteArray {
            val out = java.io.ByteArrayOutputStream()
            java.util.zip.ZipOutputStream(out).use { z ->
                for ((name, data) in entries) { z.putNextEntry(java.util.zip.ZipEntry(name)); z.write(data); z.closeEntry() }
            }
            return out.toByteArray()
        }
        fun manifest(path: String, data: ByteArray, version: String = "0.1.0", type: String = "diary") = "manifest.json" to Exports.toJson(
            mapOf("format" to "scbb", "version" to version, "diary" to keys.name, "files" to listOf(mapOf(
                "path" to path, "type" to type, "bytes" to data.size,
                "sha256" to hex(java.security.MessageDigest.getInstance("SHA-256").digest(data)),
            ))),
        ).toByteArray()
        val data = file(lines(*story))
        val good = zip(manifest("vault/a.dia", data), "vault/a.dia" to data, "estraneo" to data) // compresso: rifatto da un altro programma
        assertArrayEquals(data, Archive.open(good).files.single().bytes)
        fails("rovinato o incompleto") { Archive.open(good.copyOf(good.size - 30)) }
        fails("rovinato o incompleto") { Archive.open(good.copyOf(good.size / 2)) }
        fails("versione diversa") { Archive.open(zip(manifest("a.dia", data, "0.2.0"), "a.dia" to data)) }
        fails("non un archivio SCBB") { Archive.open(zip("ciao.txt" to data)) }
        fails("non c'è un diario") { Archive.open(zip(manifest("a.dia", data))) }
        fails("non c'è un diario") { Archive.open(zip(manifest("a.dia", data, type = "fixes"), "a.dia" to data)) }
        for (bad in listOf("../a.dia", "/a.dia", "a/../../b", "a\\b", "c:a", "a//b", "è.dia")) {
            fails("rovinato") { Archive.open(zip(manifest(bad, data), bad to data)) }
        }
        val other = data.copyOf().also { it[200] = (it[200] + 1).toByte() }
        assertTrue(Archive.open(zip(manifest("a.dia", data), "a.dia" to other)).problems.single().contains("a.dia è rovinato"))
        // Un byte cambiato ovunque: o si apre, o c'e' un messaggio nostro. Mai un errore imprevisto.
        for (i in good.indices) {
            val changed = good.copyOf().also { it[i] = (it[i].toInt() xor 0x41).toByte() }
            try { Archive.open(changed) } catch (_: ReadableError) { }
        }
        for (text in listOf("", "{", "[1,", "{\"a\":}", "nul", "\"\\u12", "{} x", "[".repeat(50))) {
            assertThrows(text, Exception::class.java) { Json.read(text) }
        }
        assertEquals(mapOf("a" to listOf(1L, -2.5, true, null, "è\n")), Json.read("{ \"a\" : [1, -2.5, true, null, \"\\u00e8\\n\"] }"))
    }

    // --- Esportazioni ---
    private val full get() = open(*story, fixes = listOf(Fix(T, "RD;r=5;l=4530;c=8190;k=100121;f=1")))

    @Test fun csvPerExcelItaliano() {
        val rows = Exports.refuelsCsv(full).split("\r\n")
        assertTrue(rows[0].startsWith("\uFEFFriga;data_ora_italia"))
        assertEquals("1;2027-01-15 09:00:00;2027-01-15T08:00:00Z;0,5000000;-1,2500000;100000,0;60,00;108,00;1,800;100000;sì;completo;no;;;", rows[1])
        assertTrue(rows[2], rows[2].endsWith(";45,30;81,90;1,808;100121;sì;completo;sì;37,438;0,676;"))
        assertTrue(rows[3], rows[3].endsWith(";;;;;;da completare;no;;;"))
        val trips = Exports.tripsCsv(full).split("\r\n")
        assertEquals("3;partenza;3;2027-01-15 09:10:00;2027-01-15T08:10:00Z;0,5000000;-1,2500000;100000,0;;250,0;", trips[1])
        assertEquals(1, trips.map { it.count { c -> c == ';' } }.filter { it > 0 }.toSet().size)
    }

    @Test fun gpxValido() {
        val text = Exports.gpx(full, T)
        val builder = javax.xml.parsers.DocumentBuilderFactory.newInstance().newDocumentBuilder()
        val xml = builder.parse(text.byteInputStream())
        assertEquals(5, xml.getElementsByTagName("wpt").length)
        assertEquals(2, xml.getElementsByTagName("rte").length)
        assertEquals("0.5000000", xml.getElementsByTagName("rtept").item(0).attributes.getNamedItem("lat").nodeValue)
        assertEquals(0, builder.parse(Exports.gpx(open("$T;DP", "0;RF"), T).byteInputStream()).getElementsByTagName("rte").length)
    }

    @Test fun jsonCompleto() {
        val text = Exports.json(full, T)
        File(System.getProperty("fixes.out")).resolveSibling("prova.json").writeText(text) // riletto da Python in CI
        for (part in listOf("\"latitudine\": 0.51", "\"litri\": 45.3,", "\"pieno\": null", "\"testo\": \"RD;r=5;l=4530;c=8190;k=100121;f=1\"", "S1;10;")) {
            assertNotNull(part, text.takeIf { part in it })
        }
    }

    @Test fun qrDalleImmagini() {
        val size = 300
        val matrix = com.google.zxing.qrcode.QRCodeWriter().encode("SCBB1 $CODE", com.google.zxing.BarcodeFormat.QR_CODE, size, size)
        val pixels = IntArray(size * size) { if (matrix[it % size, it / size]) 0xFF202020.toInt() else 0xFFE0E0E0.toInt() }
        assertEquals("SCBB1 $CODE", Qr.fromPixels(pixels, size, size))
        // Come arriva dalla fotocamera: righe piu' lunghe dell'immagine, e l'ultima senza riempimento.
        val stride = 320
        val luma = ByteArray(stride * size - 20) { val x = it % stride; if (x < size && matrix[x, it / stride]) 20 else 230.toByte() }
        assertEquals("SCBB1 $CODE", Qr.fromLuma(luma, stride, size, size))
        assertNull(Qr.fromPixels(IntArray(size * size) { -1 }, size, size))
    }

    @Test fun diarioDiAnniSiApreInFretta() {
        val many = file((1..4000).map { keys.seal(it.toLong(), "S1;$it;${T + it};RF;p=5000000,-12500000;o=1", Kind.DIARY) })
        val started = System.nanoTime()
        assertEquals(4000, Files.openDiary(keys, many).records.size)
        val seconds = (System.nanoTime() - started) / 1e9
        println("4000 righe in $seconds s")
        assertTrue("$seconds s", seconds < 20)
    }
}

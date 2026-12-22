package scbb.core

import org.junit.Assert.*
import org.junit.Test
import java.io.ByteArrayOutputStream
import java.util.zip.ZipEntry
import java.util.zip.ZipInputStream
import java.util.zip.ZipOutputStream

class ScbbTest {
    private val phrase = "frase inventata per i test"
    private val diary = listOf(
        mapOf("id" to "a", "type" to "trip.start", "t" to 1_800_000_000L, "pos" to listOf(0.125, 0.875)),
        mapOf("id" to "b", "type" to "stop", "t" to 1_800_000_500L, "pos" to listOf(0.125, 0.875)),
        mapOf("id" to "c", "type" to "refuel", "t" to 1_800_000_600L, "pos" to listOf(0.125, 0.875), "pending" to true),
        mapOf("id" to "d", "type" to "refuel.data", "ref" to "c", "litres" to 40.5, "cost" to 70.5, "odo_km" to 50_000L, "odo_src" to "manual", "full" to true),
        mapOf("id" to "e", "type" to "note", "ref" to "b", "text" to "segreto inventato"),
        mapOf("id" to "f", "type" to "x-futuro", "valore" to "segreto inventato"),
    )
    private val energy = listOf(
        mapOf("t" to 1_800_000_060L, "type" to "energy.sample", "dt" to 60L, "cov" to 100L, "wh_out" to 2.5),
        mapOf("t" to 1_810_000_060L, "type" to "energy.sample", "dt" to 60L, "cov" to 100L, "wh_out" to 2.5),
    )

    private fun export(mode: ExportMode, rows: List<Map<String, Any?>> = diary) =
        ByteArrayOutputStream().also { Scbb.export(it, rows, energy, mode, 1_800_001_000L, "test", 10) }.toByteArray()

    private fun entries(zip: ByteArray): Map<String, ByteArray> = ZipInputStream(zip.inputStream()).use { input ->
        generateSequence { input.nextEntry }.associate { it.name to input.readBytes() }
    }

    private fun zip(vararg files: Pair<String, ByteArray>) = ByteArrayOutputStream().also { out ->
        ZipOutputStream(out).use { z -> files.forEach { (n, c) -> z.putNextEntry(ZipEntry(n)); z.write(c); z.closeEntry() } }
    }.toByteArray()

    private fun manifest(files: String = "[]", version: String = "0.1.0") =
        "manifest.json" to """{"format":"scbb","version":"$version","files":$files}""".toByteArray()

    private fun rejected(zip: ByteArray) = assertThrows(Scbb.InvalidFile::class.java) { Scbb.import(zip.inputStream()) }

    @Test fun `esporta cifrato e rilegge tutto con la passphrase`() {
        val file = export(ExportMode.Encrypted(phrase))
        val a = Scbb.import(file.inputStream())
        assertEquals("0.1.0", a.version)
        assertTrue(a.warnings.isEmpty())
        assertEquals(2, a.energy.size)
        assertEquals(diary, a.openVault(phrase))
        assertThrows(Age.WrongPassphrase::class.java) { a.openVault("frase sbagliata qualsiasi") }
    }

    @Test fun `fuori dal vault nessun dato sensibile`() {
        for (mode in listOf(ExportMode.Encrypted(phrase), ExportMode.WithoutSensitive)) {
            val clear = entries(export(mode)).filterKeys { it != "vault/diary.age" }
            val text = clear.values.joinToString("\n") { String(it) }
            listOf("0.125", "0.875", "segreto", "trip.start", "\"stop\"", "\"pos\"", "x-futuro", phrase).forEach {
                assertFalse("$mode: $it", text.contains(it))
            }
            assertEquals(listOf("refuel", "refuel.data"), Scbb.import(export(mode).inputStream()).diary.map { it["type"] })
        }
        assertFalse(entries(export(ExportMode.WithoutSensitive)).keys.any { it.startsWith("vault") })
    }

    @Test fun `l'esportazione in chiaro lo dichiara`() {
        val files = entries(export(ExportMode.AllClear))
        assertTrue(String(files["LEGGIMI.txt"]!!).contains("NON E' CIFRATO"))
        assertTrue(String(files["manifest.json"]!!).contains("\"privacy\":\"sensitive\""))
        assertEquals(diary, Scbb.import(export(ExportMode.AllClear).inputStream()).diary)
    }

    @Test fun `il blocco cifrato del telefono non esce mai`() {
        val row = mapOf("id" to "z", "type" to "stop", "t" to 1L, Diary.SEALED to "bloccoillegibile")
        val a = Scbb.import(export(ExportMode.Encrypted(phrase), listOf(row)).inputStream())
        assertEquals(listOf(row - Diary.SEALED), a.openVault(phrase))
    }

    @Test fun `passphrase corta rifiutata`() {
        assertThrows(IllegalArgumentException::class.java) { export(ExportMode.Encrypted("corta")) }
    }

    @Test fun `un file per mese`() =
        assertEquals(setOf("energy/2027-01.jsonl", "energy/2027-05.jsonl"), entries(export(ExportMode.WithoutSensitive)).keys.filter { it.startsWith("energy") }.toSet())

    @Test fun `legge il file campione della documentazione`() {
        val names = listOf("manifest.json", "LEGGIMI.txt", "profile.json", "diary.jsonl", "energy/2026-06.jsonl")
        val a = Scbb.import(zip(*names.map { it to javaClass.getResourceAsStream("/sample-scbb-file/$it")!!.readBytes() }.toTypedArray()).inputStream())
        assertTrue(a.synthetic)
        assertTrue(a.warnings.toString(), a.warnings.isEmpty())
        val view = DiaryView(a.diary)
        assertEquals(1, view.trips.size)
        assertNotNull(view.trips.single().end)
        assertEquals(35L, view.stops.single().minutes)
        assertEquals("Nota inventata", view.notes.single().text)
        assertEquals(1.8, view.refuels.single().data.pricePerLitre!!, 1e-9)
        assertEquals(0, view.unknown)
        assertTrue(a.energy.isNotEmpty())
    }

    @Test fun `contenuto rovinato segnalato e ignorato`() {
        val files = entries(export(ExportMode.AllClear)).toMutableMap()
        files["diary.jsonl"] = files["diary.jsonl"]!!.copyOf().also { it[5] = 'X'.code.toByte() }
        files["extra.txt"] = byteArrayOf(1)
        val a = Scbb.import(zip(*files.toList().toTypedArray()).inputStream())
        assertTrue(a.diary.isEmpty())
        assertEquals(2, a.energy.size)
        assertEquals(2, a.warnings.size)
    }

    @Test fun `archivi ostili o estranei rifiutati`() {
        listOf("../fuori", "/assoluto", "a/../b", "a//b", "a\\b", "c:x", "./a").forEach { rejected(zip(manifest(), it to ByteArray(1))) }
        rejected(ByteArray(0))
        rejected("non uno zip".toByteArray())
        rejected(zip("altro.txt" to ByteArray(3)))
        rejected(zip("manifest.json" to "{".toByteArray()))
        rejected(zip("manifest.json" to """{"format":"altro"}""".toByteArray()))
        rejected(zip(manifest(version = "1.0.0")))
        rejected(zip(manifest(version = "x")))
        rejected(zip(manifest(files = "[1]")))
        rejected(zip(manifest(files = """[{"path":"a"},{"path":"a"}]""")))
        rejected(zip(*(listOf(manifest()) + List(2001) { "f$it" to ByteArray(0) }).toTypedArray()))
    }

    @Test fun `un archivio che si gonfia viene fermato`() {
        val bomb = zip(manifest(), "bomba" to ByteArray(17 * 1024 * 1024))
        assertTrue(bomb.size < 100_000)
        rejected(bomb)
        rejected(zip(manifest(), *Array(4) { "b$it" to ByteArray(15 * 1024 * 1024) }))
    }

    @Test fun `troncato in un punto qualsiasi non provoca crash`() {
        val file = export(ExportMode.AllClear)
        for (cut in 0 until file.size step 7) try { Scbb.import(file.copyOf(cut).inputStream()) } catch (_: Scbb.InvalidFile) {}
    }

    @Test fun `json severo`() {
        listOf("{", "[1,]", "{\"a\":1,\"a\":2}", "01", "1 2", "\"\\x\"", "nul", "[".repeat(40) + "]".repeat(40), "1e999").forEach {
            assertThrows(it, Json.ParseException::class.java) { Json.parse(it) }
        }
        val value = mapOf("t" to "a\"\\\n\u0001è🚐", "n" to 1.25, "i" to 1_800_000_000L, "z" to null, "l" to listOf(true, 0.0000125))
        assertEquals(value, Json.parse(Json.write(value)))
    }
}

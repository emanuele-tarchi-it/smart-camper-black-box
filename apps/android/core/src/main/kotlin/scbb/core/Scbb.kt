package scbb.core

import java.io.ByteArrayInputStream
import java.io.ByteArrayOutputStream
import java.io.InputStream
import java.io.OutputStream
import java.security.MessageDigest
import java.time.Instant
import java.time.ZoneOffset
import java.time.format.DateTimeFormatter
import java.util.zip.ZipEntry
import java.util.zip.ZipException
import java.util.zip.ZipInputStream
import java.util.zip.ZipOutputStream

/** Che cosa finisce in un file esportato. */
sealed interface ExportMode {
    /** Energia e rifornimenti senza posizione in chiaro; tutto il diario in vault/diary.age. */
    data class Encrypted(val passphrase: String) : ExportMode
    /** Solo la parte non sensibile: niente viaggi, soste, note o posizioni. */
    data object WithoutSensitive : ExportMode
    /** Tutto leggibile da chiunque abbia il file. Solo su scelta esplicita. */
    data object AllClear : ExportMode
}

object Scbb {
    const val VERSION = "0.1.0"
    const val MIN_PASSPHRASE = 12
    private const val VAULT_DIARY = "vault/diary.age"
    private const val MAX_ENTRIES = 2000
    private const val MAX_FILE = 16 * 1024 * 1024
    private const val MAX_TOTAL = 48 * 1024 * 1024

    class InvalidFile(message: String) : Exception(message)

    // --- Esportazione ---------------------------------------------------------------

    fun export(
        out: OutputStream,
        diary: List<Map<String, Any?>>,
        energy: List<Map<String, Any?>>,
        mode: ExportMode,
        createdSeconds: Long,
        appVersion: String,
        workFactor: Int = Age.WORK_FACTOR,
    ) {
        if (mode is ExportMode.Encrypted) require(mode.passphrase.length >= MIN_PASSPHRASE) { "passphrase troppo corta" }
        // Il blocco cifrato dal telefono si aprirebbe solo su questo telefono: non si esporta.
        val rows = diary.map { it - Diary.SEALED }
        val clearRows = if (mode == ExportMode.AllClear) rows else rows.mapNotNull(::withoutSensitive)
        val files = LinkedHashMap<String, Pair<ByteArray, String>>()
        files["LEGGIMI.txt"] = readme(mode).toByteArray() to "public"
        files["profile.json"] = Json.write(mapOf("bms" to mapOf("protocol" to "jbd"))).plus("\n").toByteArray() to "private"
        files["diary.jsonl"] = lines(clearRows) to if (mode == ExportMode.AllClear) "sensitive" else "private"
        energy.groupBy { month(it.long("t") ?: 0) }.toSortedMap().forEach { (month, samples) ->
            files["energy/$month.jsonl"] = lines(samples) to "private"
        }
        if (mode is ExportMode.Encrypted) files[VAULT_DIARY] = Age.encrypt(lines(rows), mode.passphrase, workFactor) to "encrypted"

        val manifest = linkedMapOf(
            "format" to "scbb",
            "version" to VERSION,
            "created" to createdSeconds,
            "generator" to mapOf("name" to "SCBB Mobile", "version" to appVersion),
            "files" to files.map { (path, content) ->
                linkedMapOf("path" to path, "sha256" to sha256(content.first), "bytes" to content.first.size, "privacy" to content.second)
            },
            "extensions" to emptyList<String>(),
        )
        val zip = ZipOutputStream(out)
        put(zip, "manifest.json", (Json.write(manifest) + "\n").toByteArray(), createdSeconds)
        files.forEach { (path, content) -> put(zip, path, content.first, createdSeconds) }
        zip.finish()
    }

    /** Classe "privata" della specifica: spese e rifornimenti senza posizione. Il resto non passa. */
    internal fun withoutSensitive(row: Map<String, Any?>): Map<String, Any?>? {
        val allowed = when (row.text("type")) {
            "refuel" -> setOf("id", "type", "t", "odo_km", "odo_src", "pending")
            "refuel.data" -> setOf("id", "type", "t", "ref", "litres", "cost", "currency", "odo_km", "odo_src", "full")
            else -> return null
        }
        return row.filterKeys { it in allowed }
    }

    private fun readme(mode: ExportMode) = buildString {
        append("File .scbb $VERSION creato da SCBB Mobile. E' uno ZIP: cambia l'estensione in .zip per aprirlo.\n")
        append("Formato sperimentale, puo' cambiare.\n\n")
        append(
            when (mode) {
                is ExportMode.Encrypted -> "Viaggi, soste, note e posizioni sono in vault/diary.age, cifrati con la tua passphrase.\n" +
                    "Si apre anche senza SCBB, con il programma libero age (age-encryption.org):\n  age -d vault/diary.age\n" +
                    "Energia e rifornimenti, con data ma senza posizione, sono leggibili da chiunque abbia questo file.\n" +
                    "Se perdi la passphrase, la parte cifrata non la recupera nessuno.\n"
                ExportMode.WithoutSensitive -> "Non contiene viaggi, soste, note o posizioni.\n" +
                    "Energia e rifornimenti, con data, NON sono cifrati.\n"
                ExportMode.AllClear -> "ATTENZIONE: NON E' CIFRATO. Chiunque abbia questo file legge posizioni, orari, soste e note.\n"
            },
        )
    }

    private fun lines(rows: List<Map<String, Any?>>) = rows.joinToString("") { Json.write(it) + "\n" }.toByteArray()

    private fun month(seconds: Long) = DateTimeFormatter.ofPattern("yyyy-MM").withZone(ZoneOffset.UTC).format(Instant.ofEpochSecond(seconds))

    private fun put(zip: ZipOutputStream, path: String, content: ByteArray, seconds: Long) {
        zip.putNextEntry(ZipEntry(path).apply { time = seconds * 1000 })
        zip.write(content)
        zip.closeEntry()
    }

    // --- Lettura --------------------------------------------------------------------

    class Archive internal constructor(
        val version: String,
        val generator: String?,
        val synthetic: Boolean,
        val diary: List<Map<String, Any?>>,
        val energy: List<Map<String, Any?>>,
        /** Problemi che non impediscono di leggere il resto. */
        val warnings: List<String>,
        private val vault: ByteArray?,
    ) {
        val hasVault get() = vault != null

        /** Il diario completo. @throws Age.WrongPassphrase, Age.FormatException */
        fun openVault(passphrase: String): List<Map<String, Any?>> =
            rows(Age.decrypt(vault ?: throw InvalidFile("nessuna parte cifrata"), passphrase), ArrayList(), VAULT_DIARY)
    }

    /** Un file ricevuto da altri e' un dato non fidato: tutto e' controllato e limitato. */
    fun import(input: InputStream): Archive {
        val contents = unzip(input)
        val manifestBytes = contents.remove("manifest.json") ?: throw InvalidFile("manca manifest.json")
        val manifest = try { Json.parseObject(String(manifestBytes)) } catch (_: Json.ParseException) { throw InvalidFile("manifest.json rovinato") }
        if (manifest.text("format") != "scbb") throw InvalidFile("non e' un file .scbb")
        val version = manifest.text("version")?.takeIf { Regex("\\d{1,4}\\.\\d{1,4}\\.\\d{1,4}").matches(it) } ?: throw InvalidFile("versione non valida")
        if (version.substringBefore('.') != "0") throw InvalidFile("versione $version piu' nuova di questa app")

        val warnings = ArrayList<String>()
        val good = HashMap<String, ByteArray>()
        val listed = HashSet<String>()
        for (item in manifest["files"] as? List<*> ?: throw InvalidFile("manifest senza elenco dei file")) {
            @Suppress("UNCHECKED_CAST")
            val entry = item as? Map<String, Any?> ?: throw InvalidFile("elenco dei file non valido")
            val path = entry.text("path") ?: throw InvalidFile("elenco dei file non valido")
            if (!listed.add(path)) throw InvalidFile("file ripetuto nel manifest")
            val content = contents[path]
            when {
                content == null -> warnings.add("Manca ${shown(path)}")
                sha256(content) != entry.text("sha256") -> warnings.add("Rovinato, ignorato: ${shown(path)}")
                else -> good[path] = content
            }
        }
        (contents.keys - listed).forEach { warnings.add("Non dichiarato, ignorato: ${shown(it)}") }

        val diary = good["diary.jsonl"]?.let { rows(it, warnings, "diary.jsonl") } ?: emptyList()
        val energy = good.keys.filter { Regex("energy/\\d{4}-\\d{2}\\.jsonl").matches(it) }.sorted().flatMap { rows(good.getValue(it), warnings, it) }
        @Suppress("UNCHECKED_CAST")
        val generator = (manifest["generator"] as? Map<String, Any?>)?.text("name")?.take(60)
        return Archive(version, generator, manifest.flag("synthetic") == true, diary, energy, warnings, good[VAULT_DIARY])
    }

    private fun unzip(input: InputStream): HashMap<String, ByteArray> {
        val contents = HashMap<String, ByteArray>()
        var total = 0
        try {
            val zip = ZipInputStream(input)
            while (true) {
                val entry = zip.nextEntry ?: break
                if (contents.size >= MAX_ENTRIES) throw InvalidFile("troppi file")
                checkPath(entry.name)
                if (entry.isDirectory) continue
                val content = readLimited(zip, minOf(MAX_FILE, MAX_TOTAL - total))
                total += content.size
                if (contents.put(entry.name, content) != null) throw InvalidFile("file doppio")
            }
        } catch (e: ZipException) {
            // Anche Android, dalla 14, rifiuta da solo i percorsi pericolosi con questa eccezione.
            throw InvalidFile("archivio rovinato o non ammesso")
        } catch (e: java.io.EOFException) {
            throw InvalidFile("archivio incompleto")
        } catch (e: IllegalArgumentException) {
            throw InvalidFile("nomi dei file non validi")
        }
        if (contents.isEmpty()) throw InvalidFile("non e' uno ZIP o e' vuoto")
        return contents
    }

    private fun checkPath(path: String) {
        val bad = path.isEmpty() || path.length > 200 || path.startsWith("/") || '\\' in path || ':' in path ||
            path.any { it < ' ' } || path.removeSuffix("/").split('/').any { it.isEmpty() || it == "." || it == ".." }
        if (bad) throw InvalidFile("percorso non ammesso")
    }

    private fun readLimited(input: InputStream, limit: Int): ByteArray {
        val out = ByteArrayOutputStream()
        val buffer = ByteArray(16 * 1024)
        while (true) {
            val count = input.read(buffer)
            if (count < 0) return out.toByteArray()
            if (out.size() + count > limit) throw InvalidFile("contenuto troppo grande")
            out.write(buffer, 0, count)
        }
    }

    private fun rows(content: ByteArray, warnings: MutableList<String>, name: String): List<Map<String, Any?>> {
        var bad = 0
        val rows = ByteArrayInputStream(content).bufferedReader().lineSequence().filter { it.isNotBlank() }.mapNotNull {
            try { Json.parseObject(it) } catch (_: Json.ParseException) { bad++; null }
        }.toList()
        if (bad > 0) warnings.add("$bad righe rovinate in $name")
        return rows
    }

    private fun shown(path: String) = path.filter { it >= ' ' }.take(60)
    private fun sha256(content: ByteArray) = MessageDigest.getInstance("SHA-256").digest(content).joinToString("") { "%02x".format(it) }
}

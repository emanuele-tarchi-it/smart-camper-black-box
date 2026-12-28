// File .scbb: uno ZIP con dentro i file gia' cifrati, identici. Formato: docs/scbb-file.md
// Stesse regole di app/js/archive.js: chi apre un file deve decidere allo stesso modo.
package scbb.companion.core

import java.io.ByteArrayOutputStream
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.security.MessageDigest
import java.util.Locale
import java.util.zip.CRC32
import java.util.zip.Inflater
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream

class ArchiveFile(val path: String, val type: String, val bytes: ByteArray)
class OpenedArchive(val files: List<ArchiveFile>, val problems: List<String>) {
    fun of(type: String) = files.filter { it.type == type }
}

object Archive {
    const val MAX_BYTES = 100 * 1024 * 1024
    const val DIARY = "diary"
    const val FIXES = "fixes"
    const val ENERGY = "energy"
    private const val MAX_ENTRIES = 1000
    private val SAFE = Regex("(?!(.*/)?\\.{1,2}(/|$))[A-Za-z0-9._-]+(/[A-Za-z0-9._-]+)*")

    private fun broken() = FileError("Il file .scbb è rovinato o incompleto: usa un'altra copia, o i file sciolti.")
    private fun sha256(data: ByteArray) =
        MessageDigest.getInstance("SHA-256").digest(data).joinToString("") { "%02x".format(Locale.ROOT, it) }

    fun isArchive(start: ByteArray) =
        start.size >= 4 && start[0] == 'P'.code.toByte() && start[1] == 'K'.code.toByte() && start[2] == 3.toByte() && start[3] == 4.toByte()

    /** Percorso dentro l'archivio per un file scelto dall'utente. */
    fun pathFor(name: String) = "vault/" + name.replace(Regex("[^A-Za-z0-9._-]"), "_").ifEmpty { "file" }

    private fun inflate(data: ByteArray, size: Int): ByteArray {
        val out = ByteArray(size)
        val inflater = Inflater(true)
        try {
            inflater.setInput(data + 0) // un byte in piu', come chiede Inflater senza intestazione
            var used = 0
            while (used < size) {
                val n = inflater.inflate(out, used, size - used)
                if (n == 0) throw broken()
                used += n
            }
            // Non deve restare altro oltre alla misura dichiarata.
            if (!inflater.finished() && inflater.inflate(ByteArray(1)) != 0) throw broken()
        } finally {
            inflater.end()
        }
        return out
    }

    /** Vale l'indice in fondo allo ZIP. */
    private fun unzip(bytes: ByteArray): Map<String, ByteArray> {
        val view = ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN)
        fun u16(at: Int) = view.getShort(at).toInt() and 0xffff
        fun u32(at: Int) = view.getInt(at).toLong() and 0xffffffffL
        fun offset(at: Int) = u32(at).also { if (it >= bytes.size) throw broken() }.toInt()
        var end = bytes.size - 22
        while (end >= 0 && end > bytes.size - 65558 && view.getInt(end) != 0x06054b50) --end
        if (end < 0 || end <= bytes.size - 65558) throw broken()
        val count = u16(end + 10)
        if (count > MAX_ENTRIES) throw broken()
        val files = LinkedHashMap<String, ByteArray>()
        var at = offset(end + 16)
        var total = 0L
        repeat(count) {
            if (view.getInt(at) != 0x02014b50) throw broken()
            val flags = u16(at + 8)
            val method = u16(at + 10)
            val packed = u32(at + 20)
            val size = u32(at + 24)
            val nameLength = u16(at + 28)
            val local = offset(at + 42)
            val path = String(bytes, at + 46, nameLength, Charsets.UTF_8)
            at += 46 + nameLength + u16(at + 30) + u16(at + 32)
            if (path.endsWith("/") && SAFE.matches(path.dropLast(1))) return@repeat
            total += size
            if (!SAFE.matches(path) || path in files || flags and 1 != 0 || (method != 0 && method != 8) || total > MAX_BYTES) throw broken()
            if (view.getInt(local) != 0x04034b50) throw broken()
            val start = local + 30L + u16(local + 26) + u16(local + 28)
            if (start + packed > bytes.size || (method == 0 && packed != size)) throw broken()
            val data = bytes.copyOfRange(start.toInt(), (start + packed).toInt())
            files[path] = if (method == 0) data else inflate(data, size.toInt())
        }
        return files
    }

    fun open(bytes: ByteArray): OpenedArchive {
        if (bytes.size > MAX_BYTES) throw FileError("Il file .scbb è troppo grande per questa app.")
        val entries: Map<String, ByteArray>
        val manifest: Map<*, *>?
        try {
            entries = unzip(bytes)
            manifest = entries["manifest.json"]?.let { Json.read(String(it, Charsets.UTF_8)) as? Map<*, *> }
        } catch (e: FileError) {
            throw e
        } catch (_: Exception) { // indici fuori dal file, JSON o dati compressi rovinati
            throw broken()
        }
        val listed = manifest?.get("files") as? List<*>
        if (manifest == null || manifest["format"] != "scbb" || listed == null) throw FileError("Il file è uno ZIP, ma non un archivio SCBB.")
        if ((manifest["version"] as? String)?.startsWith("0.1.") != true) {
            throw FileError("L'archivio .scbb è di una versione diversa: serve un'app aggiornata.")
        }
        val files = mutableListOf<ArchiveFile>()
        val problems = mutableListOf<String>()
        val seen = HashSet<String>()
        for (item in listed) {
            val entry = item as? Map<*, *> ?: throw broken()
            val path = entry["path"] as? String ?: throw broken()
            val type = entry["type"] as? String ?: throw broken()
            if (!seen.add(path)) throw broken()
            val data = entries[path]
            if (data == null) {
                problems += "Nell'archivio manca ${if (SAFE.matches(path)) path else "un file"}."
                continue
            }
            if (entry["bytes"] != data.size.toLong() || entry["sha256"] != sha256(data)) {
                problems += "Nell'archivio $path è rovinato: uso la parte leggibile."
            }
            files += ArchiveFile(path, type, data)
        }
        if (files.count { it.type == DIARY } != 1) throw FileError("Nell'archivio .scbb non c'è un diario.")
        return OpenedArchive(files, problems)
    }

    private fun readme(name: String) = "Copia di un diario Smart Camper Black Box.\r\n\r\n" +
        "I file nella cartella vault sono cifrati. Si aprono solo con il codice di recupero di questo diario, con l'app SCBB.\r\n" +
        "Senza il codice non li recupera nessuno. Non conservare il codice insieme a questo file.\r\n\r\n" +
        "Diario: $name\r\nFormato: https://github.com/emanuele-tarchi-it/smart-camper-black-box\r\n"

    /** [files] con il diario per primo. Riletto prima di restituirlo. */
    fun write(name: String, files: List<ArchiveFile>, now: Long): ByteArray {
        val manifest = linkedMapOf(
            "format" to "scbb", "version" to "0.1.0", "created" to now, "generator" to linkedMapOf("name" to "scbb-android", "version" to "1"),
            "diary" to name,
            "files" to files.map {
                linkedMapOf("path" to it.path, "type" to it.type, "privacy" to "encrypted", "bytes" to it.bytes.size, "sha256" to sha256(it.bytes))
            },
            "extensions" to emptyList<Any>(),
        )
        val out = ByteArrayOutputStream()
        ZipOutputStream(out).use { zip ->
            fun add(path: String, data: ByteArray) {
                // Senza compressione, con misura e controllo gia' nell'intestazione.
                zip.putNextEntry(ZipEntry(path).apply {
                    method = ZipEntry.STORED
                    size = data.size.toLong()
                    compressedSize = size
                    crc = CRC32().apply { update(data) }.value
                    time = now * 1000
                })
                zip.write(data)
                zip.closeEntry()
            }
            add("manifest.json", Exports.toJson(manifest).toByteArray(Charsets.UTF_8))
            add("LEGGIMI.txt", readme(name).toByteArray(Charsets.UTF_8))
            files.forEach { add(it.path, it.bytes) }
        }
        val bytes = out.toByteArray()
        val again = open(bytes)
        check(again.problems.isEmpty() && again.files.size == files.size) { "rilettura" }
        again.files.zip(files).forEach { (a, b) -> check(a.path == b.path && a.bytes.contentEquals(b.bytes)) { "rilettura" } }
        return bytes
    }
}

/** Il JSON che serve al manifest. Numeri interi come Long. Lancia un'eccezione se il testo non e' JSON. */
internal object Json {
    fun read(text: String): Any? {
        val reader = Reader(text)
        val value = reader.value(0)
        reader.space()
        require(reader.at == text.length)
        return value
    }

    private class Reader(private val text: String) {
        var at = 0
        fun space() { while (at < text.length && text[at] in " \t\r\n") ++at }
        private fun take(c: Char) { space(); require(text[at] == c); ++at }
        private fun next(c: Char): Boolean { space(); return (text[at] == c).also { if (it) ++at } }

        fun value(depth: Int): Any? {
            require(depth < 20)
            space()
            return when (val c = text[at]) {
                '{' -> {
                    ++at
                    val map = LinkedHashMap<String, Any?>()
                    if (next('}')) return map
                    while (true) {
                        space()
                        val key = string()
                        take(':')
                        map[key] = value(depth + 1)
                        if (!next(',')) break
                    }
                    take('}')
                    map
                }
                '[' -> {
                    ++at
                    val list = mutableListOf<Any?>()
                    if (next(']')) return list
                    while (true) {
                        list += value(depth + 1)
                        if (!next(',')) break
                    }
                    take(']')
                    list
                }
                '"' -> string()
                't' -> word("true", true)
                'f' -> word("false", false)
                'n' -> word("null", null)
                else -> {
                    require(c == '-' || c.isDigit())
                    val found = Regex("-?[0-9]+(\\.[0-9]+)?([eE][+-]?[0-9]+)?").matchAt(text, at)!!.value
                    at += found.length
                    found.toLongOrNull() ?: found.toDouble()
                }
            }
        }

        private fun <T> word(word: String, value: T): T {
            require(text.startsWith(word, at))
            at += word.length
            return value
        }

        private fun string(): String {
            require(text[at] == '"')
            ++at
            val out = StringBuilder()
            while (text[at] != '"') {
                val c = text[at++]
                require(c.code >= 32)
                if (c != '\\') {
                    out.append(c)
                    continue
                }
                when (val e = text[at++]) {
                    '"', '\\', '/' -> out.append(e)
                    'b' -> out.append('\b')
                    'f' -> out.append('\u000c')
                    'n' -> out.append('\n')
                    'r' -> out.append('\r')
                    't' -> out.append('\t')
                    'u' -> { out.append(text.substring(at, at + 4).toInt(16).toChar()); at += 4 }
                    else -> throw IllegalArgumentException()
                }
            }
            ++at
            return out.toString()
        }
    }
}

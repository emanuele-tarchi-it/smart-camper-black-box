package scbb.core

import java.io.File
import java.io.FileOutputStream
import java.io.IOException
import java.io.RandomAccessFile
import java.util.zip.CRC32

/**
 * File a sola aggiunta: una riga JSON e il suo CRC32. Una scrittura interrotta
 * rovina al massimo l'ultima riga; le righe rovinate si contano e si saltano.
 */
class Journal(private val file: File) {
    var damaged = 0
        private set
    private var dirtyTail: Boolean? = null // null = non ancora guardato

    @Synchronized
    fun read(): List<Map<String, Any?>> {
        damaged = 0
        dirtyTail = false
        if (!file.exists()) return emptyList()
        val rows = ArrayList<Map<String, Any?>>()
        val text = file.readText()
        dirtyTail = text.isNotEmpty() && !text.endsWith("\n")
        for (line in text.lineSequence()) {
            if (line.isEmpty()) continue
            val row = decode(line)
            if (row == null) damaged++ else rows.add(row)
        }
        return rows
    }

    /** Ritorna solo quando il sistema dichiara di aver scritto sul disco. */
    @Synchronized
    @Throws(IOException::class)
    fun append(row: Map<String, Any?>) {
        val json = Json.write(row)
        val line = (if (dirtyTail ?: endsMidLine()) "\n" else "") + json + "\t" + crc(json) + "\n"
        dirtyTail = true
        file.parentFile?.mkdirs()
        FileOutputStream(file, true).use {
            it.write(line.toByteArray())
            it.fd.sync()
        }
        dirtyTail = false
    }

    private fun endsMidLine(): Boolean {
        if (file.length() == 0L) return false
        return RandomAccessFile(file, "r").use { it.seek(it.length() - 1); it.read() != '\n'.code }
    }

    private fun decode(line: String): Map<String, Any?>? {
        val tab = line.lastIndexOf('\t')
        if (tab < 0 || crc(line.substring(0, tab)) != line.substring(tab + 1)) return null
        return try { Json.parseObject(line.substring(0, tab)) } catch (_: Json.ParseException) { null }
    }

    private fun crc(text: String) = "%08x".format(CRC32().apply { update(text.toByteArray()) }.value)
}

/** Sostituisce un piccolo file di stato senza lasciarlo mai a meta'. */
fun File.replaceSafely(text: String) {
    parentFile?.mkdirs()
    val temporary = File(parentFile, "$name.tmp")
    FileOutputStream(temporary).use {
        it.write(text.toByteArray())
        it.fd.sync()
    }
    if (!temporary.renameTo(this)) throw IOException("stato non salvato")
}

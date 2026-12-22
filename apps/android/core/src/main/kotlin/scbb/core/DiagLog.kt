package scbb.core

/**
 * Log diagnostico in memoria. Tutto passa da redact(): indirizzi Bluetooth e
 * coordinate vengono tolti anche se qualcuno li scrive per errore.
 */
class DiagLog(private val capacity: Int = 400) {
    private val lines = ArrayDeque<String>()

    @Synchronized
    fun add(tag: String, message: String, seconds: Long) {
        if (lines.size >= capacity) lines.removeFirst()
        lines.addLast("$seconds $tag ${redact(message)}")
    }

    @Synchronized
    fun text(): String = lines.joinToString("\n")

    @Synchronized
    fun clear() = lines.clear()

    companion object {
        private val MAC = Regex("(?:[0-9A-Fa-f]{2}[:-]){5}[0-9A-Fa-f]{2}")
        private val COORDINATE = Regex("-?\\d{1,3}\\.\\d{4,}")
        fun redact(text: String) = text.replace(MAC, "[indirizzo]").replace(COORDINATE, "[posizione]")
    }
}

fun ByteArray.toHex() = joinToString(" ") { "%02X".format(it) }

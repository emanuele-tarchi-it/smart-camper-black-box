package scbb.core

/**
 * JSON minimo, senza dipendenze: il nucleo gira uguale su telefono e computer.
 * Gli oggetti sono Map ordinate, i numeri interi Long e gli altri Double.
 */
object Json {
    class ParseException(message: String) : Exception(message)

    fun write(value: Any?): String = StringBuilder().also { write(value, it) }.toString()

    private fun write(value: Any?, out: StringBuilder) {
        when (value) {
            null -> out.append("null")
            is Boolean -> out.append(value)
            is Double, is Float -> {
                val number = (value as Number).toDouble()
                require(number.isFinite()) { "numero non valido" }
                if (number == Math.rint(number) && Math.abs(number) < 1e15) out.append(number.toLong())
                else out.append(java.math.BigDecimal(number.toString()).toPlainString())
            }
            is Number -> out.append(value.toLong())
            is String -> writeString(value, out)
            is Map<*, *> -> {
                out.append('{')
                var first = true
                for ((key, item) in value) {
                    if (!first) out.append(',')
                    first = false
                    writeString(key as String, out)
                    out.append(':')
                    write(item, out)
                }
                out.append('}')
            }
            is Iterable<*> -> {
                out.append('[')
                var first = true
                for (item in value) {
                    if (!first) out.append(',')
                    first = false
                    write(item, out)
                }
                out.append(']')
            }
            else -> throw IllegalArgumentException("tipo non previsto: ${value.javaClass}")
        }
    }

    private fun writeString(text: String, out: StringBuilder) {
        out.append('"')
        for (c in text) when {
            c == '"' -> out.append("\\\"")
            c == '\\' -> out.append("\\\\")
            c == '\n' -> out.append("\\n")
            c < ' ' || c == '\u2028' || c == '\u2029' -> out.append(String.format("\\u%04x", c.code))
            else -> out.append(c)
        }
        out.append('"')
    }

    fun parse(text: String): Any? {
        val parser = Parser(text)
        val value = parser.value(0)
        parser.end()
        return value
    }

    @Suppress("UNCHECKED_CAST")
    fun parseObject(text: String): Map<String, Any?> =
        parse(text) as? Map<String, Any?> ?: throw ParseException("atteso un oggetto")

    private class Parser(val text: String) {
        var at = 0

        fun fail(why: String): Nothing = throw ParseException("$why alla posizione $at")

        fun spaces() {
            while (at < text.length && text[at] in " \t\r\n") at++
        }

        fun end() {
            spaces()
            if (at != text.length) fail("testo in piu'")
        }

        fun value(depth: Int): Any? {
            if (depth > 32) fail("troppi livelli")
            spaces()
            if (at >= text.length) fail("fine inattesa")
            return when (text[at]) {
                '{' -> obj(depth)
                '[' -> array(depth)
                '"' -> string()
                't' -> word("true", true)
                'f' -> word("false", false)
                'n' -> word("null", null)
                else -> number()
            }
        }

        fun word(word: String, value: Any?): Any? {
            if (!text.startsWith(word, at)) fail("parola non valida")
            at += word.length
            return value
        }

        fun obj(depth: Int): Map<String, Any?> {
            val map = LinkedHashMap<String, Any?>()
            at++
            spaces()
            if (at < text.length && text[at] == '}') { at++; return map }
            while (true) {
                spaces()
                if (at >= text.length || text[at] != '"') fail("atteso un nome")
                val key = string()
                spaces()
                if (at >= text.length || text[at++] != ':') fail("attesi i due punti")
                if (map.containsKey(key)) fail("nome ripetuto")
                map[key] = value(depth + 1)
                spaces()
                if (at >= text.length) fail("oggetto non chiuso")
                when (text[at++]) {
                    ',' -> continue
                    '}' -> return map
                    else -> fail("oggetto non valido")
                }
            }
        }

        fun array(depth: Int): List<Any?> {
            val list = ArrayList<Any?>()
            at++
            spaces()
            if (at < text.length && text[at] == ']') { at++; return list }
            while (true) {
                list.add(value(depth + 1))
                spaces()
                if (at >= text.length) fail("elenco non chiuso")
                when (text[at++]) {
                    ',' -> continue
                    ']' -> return list
                    else -> fail("elenco non valido")
                }
            }
        }

        fun string(): String {
            val out = StringBuilder()
            at++
            while (true) {
                if (at >= text.length) fail("testo non chiuso")
                val c = text[at++]
                when {
                    c == '"' -> return out.toString()
                    c < ' ' -> fail("carattere di controllo")
                    c != '\\' -> out.append(c)
                    else -> {
                        if (at >= text.length) fail("testo non chiuso")
                        when (text[at++]) {
                            '"' -> out.append('"')
                            '\\' -> out.append('\\')
                            '/' -> out.append('/')
                            'b' -> out.append('\b')
                            'f' -> out.append('\u000C')
                            'n' -> out.append('\n')
                            'r' -> out.append('\r')
                            't' -> out.append('\t')
                            'u' -> {
                                if (at + 4 > text.length) fail("codice incompleto")
                                val hex = text.substring(at, at + 4)
                                if (!hex.all { it in "0123456789abcdefABCDEF" }) fail("codice non valido")
                                out.append(hex.toInt(16).toChar())
                                at += 4
                            }
                            else -> fail("sequenza non valida")
                        }
                    }
                }
            }
        }

        fun number(): Number {
            val match = NUMBER.matchAt(text, at) ?: fail("valore non valido")
            at = match.range.last + 1
            val raw = match.value
            if (raw.none { it in ".eE" }) raw.toLongOrNull()?.let { return it }
            val number = raw.toDouble()
            if (!number.isFinite()) fail("numero troppo grande")
            return number
        }
    }

    private val NUMBER = Regex("-?(0|[1-9][0-9]*)(\\.[0-9]+)?([eE][+-]?[0-9]+)?")
}

fun Map<String, Any?>.text(key: String): String? = this[key] as? String
fun Map<String, Any?>.number(key: String): Double? = (this[key] as? Number)?.toDouble()
fun Map<String, Any?>.long(key: String): Long? = (this[key] as? Number)?.toLong()
fun Map<String, Any?>.flag(key: String): Boolean? = this[key] as? Boolean

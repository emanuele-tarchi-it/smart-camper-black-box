// Dai byte dei file alle righe aperte, e file delle correzioni.
// Il file .dia viene solo letto: ha un solo scrittore, il M5Stack. Quello del telefono si scrive in PhoneDiary.kt.
package scbb.companion.core

import scbb.companion.core.DiaryKeys.Kind

class OpenedFile(
    val records: List<OpenedLine>, val bad: Int, val conflicts: Int, val gaps: List<LongRange>, val headerDamaged: Boolean,
) {
    val missing get() = gaps.sumOf { it.last - it.first + 1 }
}

class OpenedFixes(val fixes: List<Fix>, val incomplete: Boolean)

object Files {
    const val MAX_BYTES = 50 * 1024 * 1024
    internal const val DIARY = "SCBB-DIARIO"
    private const val FIXES = "SCBB-CORREZIONI"
    private val HEADER = Regex("(SCBB-[A-Z]+);([0-9]+);([0-9a-f]{8})")

    private const val ENERGY = "SCBB-ENERGIA"

    /** Vero se [start], l'inizio di un file, e' di SCBB o di uno ZIP come .scbb: li' non si scrive mai sopra. */
    fun isScbbFile(start: ByteArray) = String(start, Charsets.ISO_8859_1).startsWith("SCBB-") || Archive.isArchive(start)

    /** Il registro energia qui non si apre: si controlla solo che sia di questo diario, per la copia completa. */
    fun checkEnergy(name: String, file: ArchiveFile) {
        val first = String(file.bytes, 0, minOf(file.bytes.size, 64), Charsets.ISO_8859_1).substringBefore('\n').removeSuffix("\r")
        val header = HEADER.matchEntire(first)?.groupValues
        if (header == null || header[1] != ENERGY) throw FileError("${file.path.substringAfterLast('/')} non è un registro energia SCBB.")
        if (header[3] != name) throw FileError("${file.path.substringAfterLast('/')} è il registro energia di un altro diario.")
    }

    fun openDiary(keys: DiaryKeys, bytes: ByteArray, onProgress: (Float) -> Unit = {}) = open(keys, bytes, Kind.DIARY, onProgress)

    private fun open(keys: DiaryKeys, bytes: ByteArray, kind: Kind, onProgress: (Float) -> Unit = {}): OpenedFile {
        if (bytes.size > MAX_BYTES) throw FileError("Il file è troppo grande per essere un diario.")
        val wanted = if (kind == Kind.DIARY) DIARY else FIXES
        val what = if (kind == Kind.DIARY) "un diario SCBB" else "un file di correzioni SCBB"
        // Un byte = un carattere: una riga rovinata resta una riga.
        val lines = String(bytes, Charsets.ISO_8859_1).split('\n').map { it.removeSuffix("\r") }
        val header = HEADER.matchEntire(lines[0])?.groupValues
        if (header != null) {
            if (header[1] != wanted) throw FileError(
                when (header[1]) {
                    FIXES -> "Questo è un file di correzioni, non un diario: serve il file .dia."
                    DIARY -> "Questo è un diario, non un file di correzioni."
                    else -> "Il file non è $what."
                },
            )
            if (header[2] != "1") throw FileError("Il file è di una versione più nuova: serve un'app aggiornata.")
            if (header[3] != keys.name) {
                throw FileError("Il codice è di un altro diario: apre ${keys.name}, il file scelto è ${header[3]}.")
            }
        }
        val byNumber = java.util.TreeMap<Long, OpenedLine>()
        var bad = 0
        var conflicts = 0
        lines.forEachIndexed { i, line ->
            if (i % 64 == 0) onProgress(i.toFloat() / lines.size)
            if (line.isEmpty() || line.startsWith("$wanted;1;")) return@forEachIndexed
            val record = keys.open(line, kind)?.takeIf { Diary.parse(it.text) != null }
            if (record == null) {
                // La prima riga rovinata si segnala a parte.
                if (i > 0) ++bad
                return@forEachIndexed
            }
            val same = byNumber.putIfAbsent(record.number, record)
            if (same != null && same.text != record.text) ++conflicts // vale la prima; i numeri non si riusano
        }
        // Prima riga rovinata: si prosegue solo se almeno una riga e' davvero di questo codice.
        if (header == null && byNumber.isEmpty()) throw FileError("Il file non è $what, è rovinato o è di un altro codice.")
        val gaps = mutableListOf<LongRange>()
        var expected = 1L
        for (number in byNumber.keys) {
            if (number > expected) gaps += expected until number
            expected = number + 1
        }
        return OpenedFile(byNumber.values.toList(), bad, conflicts, gaps, header == null)
    }

    /** L'ultima riga "FI" dice che il file e' intero. */
    fun openFixes(keys: DiaryKeys, bytes: ByteArray): OpenedFixes {
        val file = open(keys, bytes, Kind.FIX)
        val fixes = mutableListOf<Fix>()
        var closed = false
        for (record in file.records) {
            val parts = record.text.split(";", limit = 4)
            if (parts[3] == "FI") closed = true else fixes += Fix(parts[2].toLong(), parts[3])
        }
        return OpenedFixes(fixes, !closed || file.missing > 0 || file.bad > 0 || file.headerDamaged)
    }

    /** Unisce senza doppioni, in ordine di tempo. */
    // A parita' di ora decide il testo: lo stesso risultato in qualunque ordine si aprano i file.
    fun merge(a: List<Fix>, b: List<Fix>) = (a + b).distinct().sortedWith(compareBy({ it.utc }, { it.body }))

    /** Ora sempre strettamente crescente, anche con l'orologio del telefono sbagliato. */
    fun newFix(fixes: List<Fix>, body: String, now: Long) = Fix(maxOf(now, (fixes.maxOfOrNull { it.utc } ?: 0) + 1), body)

    /** Rilegge cio' che ha preparato, con la stessa procedura di apertura, prima di consegnarlo. */
    fun writeFixes(keys: DiaryKeys, fixes: List<Fix>): ByteArray {
        val lines = mutableListOf("$FIXES;1;${keys.name}")
        (fixes.map { "${it.utc};${it.body}" } + "${fixes.lastOrNull()?.utc ?: 0};FI").forEachIndexed { i, body ->
            lines += keys.seal(i + 1L, "C1;${i + 1};$body", Kind.FIX)
        }
        val bytes = (lines.joinToString("\n") + "\n").toByteArray(Charsets.US_ASCII)
        val again = openFixes(keys, bytes)
        check(!again.incomplete && again.fixes == fixes) { "rilettura" }
        return bytes
    }
}

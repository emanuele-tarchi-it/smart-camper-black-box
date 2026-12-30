// Il diario scritto dal telefono, per chi non ha un M5Stack. Stesso file cifrato e stesse righe di M3: lo aprono anche
// l'app web e tools/diary_reference.py. Regola di sempre: un file ha un solo scrittore, e qui e' il telefono.
package scbb.companion.core

import scbb.companion.core.DiaryKeys.Kind
import java.net.URLDecoder
import java.net.URLEncoder
import java.security.SecureRandom
import java.time.DateTimeException
import java.time.Instant
import java.time.LocalDateTime
import java.time.ZoneId
import java.time.format.DateTimeFormatter
import java.time.format.ResolverStyle
import java.util.Locale
import kotlin.math.cos

/** Cio' che l'utente ha scritto. Tutto facoltativo tranne l'ora; [kilometres] del cruscotto, 0 = non inserito. */
class Event(val utc: Long, val position: Point? = null, val kilometres: Long = 0, val place: String = "")

object PhoneDiary {
    /** Oltre, i metri non stanno nel campo dell'odometro. */
    const val MAX_KILOMETRES = 4_294_967L
    const val END = "0;TE;a=1"
    private const val MAX_PLACE = 87 // con tutti gli altri campi la riga resta sotto Diary.MAX_TEXT
    private val TYPED = DateTimeFormatter.ofPattern("d/M/uuuu H:mm", Locale.ROOT).withResolverStyle(ResolverStyle.STRICT)
    private val SHOWN = DateTimeFormatter.ofPattern("dd/MM/uuuu HH:mm", Locale.ROOT)
    private val ITALY = ZoneId.of("Europe/Rome")

    fun newCode() = ByteArray(16).also(SecureRandom()::nextBytes)
    fun start(keys: DiaryKeys) = "${Files.DIARY};1;${keys.name}\n".toByteArray(Charsets.US_ASCII)

    /** Vero solo se ogni riga e' stata scritta da un telefono: mai continuare qui il file di un M5Stack. */
    fun isPhone(file: OpenedFile) = file.records.isNotEmpty() && file.records.all { Diary.parse(it.text)?.phone == true }

    private fun encoded(place: String) = URLEncoder.encode(place.trim(), "UTF-8")
    fun placeFits(place: String) = encoded(place).length <= MAX_PLACE

    /** null se il nome e' vuoto o rovinato. Senza caratteri di controllo, che romperebbero GPX e CSV. */
    internal fun readPlace(value: String): String? =
        try { URLDecoder.decode(value, "UTF-8") } catch (_: IllegalArgumentException) { "" }
            .filterNot { it.isISOControl() || it.isSurrogate() || it.code >= 0xFFFE }.trim().ifEmpty { null }

    private fun row(type: String, event: Event): String = buildString {
        append(event.utc).append(';').append(type)
        event.position?.let { append(";p=${it.latE7},${it.lonE7}") }
        if (event.kilometres > 0) append(";o=${event.kilometres * 1000}")
        append(";a=1")
        if (event.place.isNotBlank()) append(";n=").append(encoded(event.place))
    }

    fun depart(event: Event) = row("DP", event)
    fun stop(event: Event) = row("ST", event)

    fun next(file: OpenedFile) = (file.records.lastOrNull()?.number ?: 0) + 1

    /** Un rifornimento, anche senza alcun dato: si completa dopo. */
    fun refuel(file: OpenedFile, event: Event, litres: Long, cost: Long, kilometres: Long, full: Boolean?): List<String> {
        val empty = Refuel(next(file), Moment(event.utc, event.position, 0))
        return listOf(row("RF", event)) + listOfNotNull(Diary.fixBody(empty, litres, cost, kilometres, full)?.let(::details))
    }

    /** [body] = "RD;r=…", come nelle correzioni. */
    fun details(body: String) = "0;$body;a=1"

    /** Aggiunge in fondo, senza toccare cio' che c'e'. Riapre ogni riga nuova prima di restituirla. */
    fun append(keys: DiaryKeys, bytes: ByteArray, file: OpenedFile, bodies: List<String>): Pair<ByteArray, OpenedFile> {
        val added = bodies.mapIndexed { i, body -> (next(file) + i).let { OpenedLine(it, "S1;$it;$body") } }
        val lines = added.map { line ->
            check(Diary.parse(line.text) != null) { "riga non valida" }
            keys.seal(line.number, line.text, Kind.DIARY).also { check(keys.open(it, Kind.DIARY)?.text == line.text) { "rilettura" } }
        }
        // Una copia tagliata a meta' riga: si va a capo prima di scrivere, come il M5Stack.
        val newLine = if (bytes.isNotEmpty() && bytes.last() != '\n'.code.toByte()) "\n" else ""
        val all = bytes + (newLine + lines.joinToString("") { it + "\n" }).toByteArray(Charsets.US_ASCII)
        return all to OpenedFile(file.records + added, file.bad, file.conflicts, file.gaps, file.headerDamaged)
    }

    // --- Ora scritta a mano, sempre italiana ---
    fun showTime(utc: Long): String = SHOWN.format(Instant.ofEpochSecond(utc).atZone(ITALY))
    fun readTime(typed: String): Long? = try {
        LocalDateTime.parse(typed.trim().replace(Regex("\\s+"), " "), TYPED).atZone(ITALY).toEpochSecond().takeIf { it > 0 }
    } catch (_: DateTimeException) { null }

    /** Una tappa non puo' venire prima dell'ultima gia' scritta: le righe si leggono in ordine. 0 se non ce ne sono. */
    fun lastStage(view: DiaryView) = (view.trips.map { it.start.utc } + view.stops.map { it.moment.utc }).maxOrNull() ?: 0L
}

/** Posizioni su un piano, in metri dal centro: basta per uno schizzo, non e' una cartografia. */
class Sketch(points: List<Point>) {
    private val middleLat = (points.minOf { it.latE7 } + points.maxOf { it.latE7 }) / 2e7
    private val middleLon = (points.minOf { it.lonE7 } + points.maxOf { it.lonE7 }) / 2e7
    private val shrink = cos(Math.toRadians(middleLat))
    fun east(p: Point) = (p.lonE7 / 1e7 - middleLon) * shrink * METRES
    fun north(p: Point) = (p.latE7 / 1e7 - middleLat) * METRES
    val width = points.maxOf(::east) - points.minOf(::east)
    val height = points.maxOf(::north) - points.minOf(::north)

    private companion object { const val METRES = 111_195.0 }
}

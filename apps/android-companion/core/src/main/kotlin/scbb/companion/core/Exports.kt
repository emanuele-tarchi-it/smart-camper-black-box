// Esportazioni leggibili da altri programmi. NON sono cifrate.
// Stessi nomi e stesse colonne dell'app web M5, piu' il luogo scritto a mano nel diario del telefono.
package scbb.companion.core

import java.math.BigDecimal
import java.time.Instant
import java.time.ZoneId
import java.time.format.DateTimeFormatter

class OpenDiary(val name: String, val file: OpenedFile, val fixes: List<Fix>) {
    val view = Diary.interpret(file.records, fixes)
    val phone = PhoneDiary.isPhone(file)
}

object Exports {
    private val ITALY = ZoneId.of("Europe/Rome")
    private val ITALIAN = DateTimeFormatter.ofPattern("yyyy-MM-dd HH:mm:ss", java.util.Locale.ROOT).withZone(ITALY)
    private val STAMP = DateTimeFormatter.ofPattern("yyyyMMdd-HHmmss", java.util.Locale.ROOT).withZone(ITALY)

    private fun iso(utc: Long) = if (utc > 0) Instant.ofEpochSecond(utc).toString() else ""
    private fun italian(utc: Long) = if (utc > 0) ITALIAN.format(Instant.ofEpochSecond(utc)) else ""
    fun stamp(utc: Long): String = STAMP.format(Instant.ofEpochSecond(utc))

    /** [value] diviso per 10^[scale], senza passare dai numeri in virgola mobile. */
    private fun decimal(value: Long, scale: Int) = BigDecimal.valueOf(value, scale)
    private fun degrees(e7: Long) = decimal(e7, 7).toPlainString()

    // --- JSON ---
    private fun write(value: Any?, out: StringBuilder, indent: String) {
        val inner = "$indent  "
        fun <T> block(open: Char, close: Char, items: Collection<T>, each: (T) -> Unit) {
            out.append(open)
            items.forEachIndexed { i, item ->
                out.append(if (i == 0) "\n" else ",\n").append(inner)
                each(item)
            }
            if (items.isNotEmpty()) out.append('\n').append(indent)
            out.append(close)
        }
        when (value) {
            is Map<*, *> -> block('{', '}', value.entries) { (k, v) ->
                write(k, out, inner)
                out.append(": ")
                write(v, out, inner)
            }
            is List<*> -> block('[', ']', value) { write(it, out, inner) }
            is String -> {
                out.append('"')
                for (c in value) when {
                    c == '"' || c == '\\' -> out.append('\\').append(c)
                    c.code < 32 || c.code > 126 -> out.append("\\u").append(c.code.toString(16).padStart(4, '0'))
                    else -> out.append(c)
                }
                out.append('"')
            }
            is BigDecimal -> out.append(if (value.signum() == 0) "0" else value.stripTrailingZeros().toPlainString())
            else -> out.append(value) // null, numeri interi, vero o falso
        }
    }

    fun toJson(tree: Any?) = StringBuilder().also { write(tree, it, "") }.append('\n').toString()

    private fun moment(m: Moment) = arrayOf(
        "ora_utc" to iso(m.utc).ifEmpty { null },
        "latitudine" to m.position?.let { decimal(it.latE7, 7) },
        "longitudine" to m.position?.let { decimal(it.lonE7, 7) },
        "odometro_stimato_m" to m.odometer.takeIf { it > 0 }, "luogo" to m.place,
    )
    private fun stop(s: Stop) = linkedMapOf("riga" to s.id, *moment(s.moment), "durata_minuti" to s.minutes.takeIf { s.ended }, "arrivo" to s.arrival)

    fun json(diary: OpenDiary, now: Long): String {
        val view = diary.view
        val tree = linkedMapOf(
            "formato" to "scbb-esportazione", "versione" to 1, "cifrato" to false, "diario" to diary.name, "creato_utc" to iso(now),
            "avvisi" to linkedMapOf(
                "righe_rovinate_o_estranee" to diary.file.bad,
                "numeri_mancanti" to diary.file.gaps.map { listOf(it.first, it.last) },
                "numeri_ripetuti_con_testo_diverso" to diary.file.conflicts, "prosecuzioni_dopo_perdita" to view.losses,
            ),
            "viaggi" to view.trips.map { t ->
                linkedMapOf(
                    "riga" to t.id, "partenza" to linkedMapOf(*moment(t.start)), "arrivo" to t.end?.let { linkedMapOf(*moment(it)) },
                    "concluso" to !t.open, "metri_stimati" to t.metres, "soste" to t.stops.map(::stop),
                )
            },
            "soste_fuori_viaggio" to view.stops.filter { it.tripId == null }.map(::stop),
            "rifornimenti" to view.refuels.mapIndexed { i, r ->
                val stats = view.fuelStats(i)
                linkedMapOf(
                    "riga" to r.id, *moment(r.moment), "litri" to r.litres.takeIf { it > 0 }?.let { decimal(it, 2) },
                    "costo_euro" to r.cost.takeIf { it > 0 }?.let { decimal(it, 2) }, "km_cruscotto" to r.kilometres.takeIf { it > 0 },
                    "pieno" to r.full, "da_completare" to r.pending, "corretto_nell_app" to r.fixed,
                    "litri_100km" to stats?.let { decimal(it.milliLitresPer100Km, 3) }, "euro_km" to stats?.let { decimal(it.tenthCentsPerKm, 3) },
                )
            },
            // Testo originale: conserva anche cio' che questa versione non capisce.
            "righe_originali" to diary.file.records.map { it.text },
            "correzioni" to diary.fixes.map { linkedMapOf("ora_utc" to iso(it.utc), "testo" to it.body) },
        )
        return toJson(tree)
    }

    // --- CSV: punto e virgola, decimali con la virgola e BOM, cosi' lo apre Excel italiano ---
    private fun csv(rows: List<List<Any?>>) =
        "\uFEFF" + rows.joinToString("") { row -> row.joinToString(";") { it?.toString().orEmpty() } + "\r\n" }

    private fun comma(value: Long?, scale: Int) =
        if (value == null || value == 0L) "" else decimal(value, scale).toPlainString().replace('.', ',')

    /** Testo libero: tra virgolette se serve, e mai una formula per Excel. */
    private fun text(value: String?): String {
        val safe = if (value != null && value.first() in "=+-@") "'$value" else value.orEmpty()
        return if (safe.any { it in ";\"\n\r" }) "\"${safe.replace("\"", "\"\"")}\"" else safe
    }

    private val MOMENT = listOf("data_ora_italia", "data_ora_utc", "latitudine", "longitudine", "odometro_stimato_km")
    private fun cells(m: Moment) = listOf(
        italian(m.utc), iso(m.utc), m.position?.let { degrees(it.latE7).replace('.', ',') }, m.position?.let { degrees(it.lonE7).replace('.', ',') },
        km(m.odometer.takeIf { it > 0 }),
    )
    private fun km(metres: Long?) = metres?.let { decimal((it + 50) / 100, 1).toPlainString().replace('.', ',') }.orEmpty()

    fun refuelsCsv(diary: OpenDiary) = csv(
        listOf(listOf("riga") + MOMENT + listOf("litri", "costo_euro", "euro_litro", "km_cruscotto", "pieno", "stato", "corretto_nell_app", "litri_100km", "euro_km", "luogo")) +
            diary.view.refuels.mapIndexed { i, r ->
                val stats = diary.view.fuelStats(i)
                listOf<Any?>(r.id) + cells(r.moment) + listOf(
                    comma(r.litres, 2), comma(r.cost, 2), comma(r.milliEuroPerLitre, 3), r.kilometres.takeIf { it > 0 },
                    r.full?.let { if (it) "sì" else "no" }, if (r.pending) "da completare" else "completo", if (r.fixed) "sì" else "no",
                    comma(stats?.milliLitresPer100Km, 3), comma(stats?.tenthCentsPerKm, 3), text(r.moment.place),
                )
            },
    )

    fun tripsCsv(diary: OpenDiary): String {
        fun row(s: Stop) = listOf<Any?>(s.tripId, if (s.arrival) "arrivo" else "sosta", s.id) + cells(s.moment) + listOf(s.minutes.takeIf { s.ended }, "", text(s.moment.place))
        return csv(
            listOf(listOf("viaggio", "evento", "riga") + MOMENT + listOf("durata_sosta_minuti", "km_viaggio_stimati", "luogo")) +
                diary.view.trips.flatMap { t ->
                    listOf(listOf<Any?>(t.id, "partenza", t.id) + cells(t.start) + listOf("", km(t.metres), text(t.start.place))) + t.stops.map(::row)
                } + diary.view.stops.filter { it.tripId == null }.map(::row),
        )
    }

    private fun xml(text: String) = text.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")

    /** Solo i punti annotati: il diario non contiene la strada percorsa. */
    fun gpx(diary: OpenDiary, now: Long): String {
        val view = diary.view
        val out = StringBuilder("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n")
            .append("<gpx version=\"1.1\" creator=\"Smart Camper Black Box\" xmlns=\"http://www.topografix.com/GPX/1/1\">\n")
            .append("<metadata><time>${iso(now)}</time></metadata>\n")
        fun point(tag: String, m: Moment, name: String) = m.position?.let {
            val time = if (m.utc > 0) "<time>${iso(m.utc)}</time>" else ""
            out.append("<$tag lat=\"${degrees(it.latE7)}\" lon=\"${degrees(it.lonE7)}\">$time<name>${xml(listOfNotNull(name, m.place).joinToString(": "))}</name></$tag>\n")
        }
        fun name(s: Stop) = if (s.arrival) "Arrivo" else "Sosta"
        view.stops.forEach { point("wpt", it.moment, name(it)) }
        view.refuels.forEach { point("wpt", it.moment, "Rifornimento") }
        for (t in view.trips) {
            if (t.start.position == null && t.stops.all { it.moment.position == null }) continue
            out.append("<rte><name>Viaggio ${italian(t.start.utc).ifEmpty { "riga ${t.id}" }}</name>\n")
            point("rtept", t.start, "Partenza")
            t.stops.forEach { point("rtept", it.moment, name(it)) }
            out.append("</rte>\n")
        }
        return out.append("</gpx>\n").toString()
    }
}

// Che cosa significano le righe gia' aperte. Stesse regole di lib/diary_reader,
// senza i suoi limiti di memoria: docs/m3-trip-diary.md
package scbb.companion.core

data class Point(val latE7: Long, val lonE7: Long)

/** [place]: il nome scritto a mano nel diario del telefono. */
data class Moment(val utc: Long, val position: Point?, val odometer: Long, val place: String? = null)

class Stop(val id: Long, val moment: Moment, val tripId: Long?) {
    var minutes = 0L; internal set
    var ended = false; internal set
    var arrival = false; internal set
}

class Trip(val id: Long, val start: Moment) {
    var end: Moment? = null; internal set
    var open = true; internal set
    val stops = mutableListOf<Stop>()

    /** Metri dell'odometro stimato; null se non si puo' dire (anche se e' stato corretto a mano nel frattempo). */
    val metres: Long?
        get() {
            val last = end ?: return null
            if (start.odometer == 0L || last.odometer == 0L) return null
            return (last.odometer - start.odometer).takeIf { it >= 0 }
        }
}

/** Centilitri, centesimi, km del cruscotto: 0 = non inserito. */
class Refuel(val id: Long, val moment: Moment) {
    var litres = 0L; internal set
    var cost = 0L; internal set
    var kilometres = 0L; internal set
    var full: Boolean? = null; internal set
    var fixed = false; internal set
    val pending get() = litres == 0L || cost == 0L || kilometres == 0L || full == null

    /** Millesimi di euro al litro; 0 se mancano litri o costo. */
    val milliEuroPerLitre get() = if (litres > 0 && cost > 0) (cost * 1000 + litres / 2) / litres else 0L
}

/** Una correzione dell'app: [body] = "RD;r=…", come nel diario. */
data class Fix(val utc: Long, val body: String)

class FuelStats(val kilometres: Long, val milliLitresPer100Km: Long, val tenthCentsPerKm: Long)

class DiaryView(
    val trips: List<Trip>, val stops: List<Stop>, val refuels: List<Refuel>,
    val losses: Int, val orphans: Int, val unknown: Int, val strayFixes: Int,
) {
    val openTrip get() = trips.lastOrNull()?.takeIf { it.open }

    /** La sosta in corso: dopo l'ultima fermata non c'e' ancora una partenza. */
    val resting get() = stops.lastOrNull()?.takeIf { !it.ended }

    /** Da pieno a pieno, con tutti i rifornimenti in mezzo completi. Altrimenti null. */
    fun fuelStats(index: Int): FuelStats? {
        val last = refuels[index]
        if (last.pending || last.full != true) return null
        var litres = 0L
        var cost = 0L
        for (i in index downTo 0) {
            val r = refuels[i]
            if (r.pending) return null
            if (i != index && r.full == true) {
                val km = last.kilometres - r.kilometres
                return if (km <= 0) null else FuelStats(km, litres * 1000 / km, cost * 10 / km)
            }
            litres += r.litres
            cost += r.cost
        }
        return null
    }
}

object Diary {
    const val MAX_TEXT = 160
    private const val TRIP_END_MINUTES = 240L
    private val NUMBER = Regex("[0-9]{1,15}")
    private val POSITION = Regex("(-?[0-9]{1,15}),(-?[0-9]{1,15})")

    internal class Line(val id: Long, val utc: Long, val type: String) {
        var position: Point? = null
        var place: String? = null
        var phone = false // scritta dal telefono: PhoneDiary
        val fields = HashMap<Char, Long>()
        operator fun get(key: Char) = fields[key] ?: 0L
        fun moment() = Moment(utc, position, this['o'], place)
    }

    private fun u32(text: String) = if (NUMBER.matches(text)) text.toLong().takeIf { it <= 0xFFFFFFFFL } else null

    /** "S1;numero;utc;TIPO[;campo=valore...]", oppure null se non e' una riga valida. */
    internal fun parse(text: String): Line? {
        val parts = text.split(";")
        if (text.length >= MAX_TEXT || parts.size < 4 || parts[0] !in setOf("S1", "C1") || parts[3].length != 2) return null
        val line = Line(u32(parts[1])?.takeIf { it > 0 } ?: return null, u32(parts[2]) ?: return null, parts[3])
        for (part in parts.drop(4)) {
            if (part.getOrNull(1) != '=') continue
            val value = part.substring(2)
            when (val key = part[0]) {
                'p' -> {
                    val pair = POSITION.matchEntire(value)?.groupValues ?: return null
                    val point = Point(pair[1].toLong(), pair[2].toLong())
                    if (point.latE7 !in -900000000L..900000000L || point.lonE7 !in -1800000000L..1800000000L) return null
                    line.position = point
                }
                'o', 'r', 'l', 'c', 'k', 'm', 'f' -> line.fields[key] = u32(value) ?: return null
                'a' -> line.phone = value == "1"
                'n' -> line.place = PhoneDiary.readPlace(value)
                // campi sconosciuti: di una versione futura
            }
        }
        return line
    }

    private fun apply(refuel: Refuel, line: Line, fromApp: Boolean) {
        line['l'].let { if (it > 0) refuel.litres = it }
        line['c'].let { if (it > 0) refuel.cost = it }
        line['k'].let { if (it > 0) refuel.kilometres = it }
        line.fields['f']?.let { refuel.full = it != 0L }
        if (fromApp) refuel.fixed = true
    }

    /** [records] in ordine di numero; le [fixes] dell'app valgono dopo tutto il diario, in ordine di ora. */
    fun interpret(records: List<OpenedLine>, fixes: List<Fix> = emptyList()): DiaryView {
        val trips = mutableListOf<Trip>()
        val stops = mutableListOf<Stop>()
        val refuels = LinkedHashMap<Long, Refuel>()
        var losses = 0
        var orphans = 0 // dati di un rifornimento la cui riga manca
        var unknown = 0
        var strayFixes = 0
        var trip: Trip? = null // quello aperto
        var stop: Stop? = null // sosta in corso
        fun close(end: Moment) {
            trip?.end = end
            trip?.open = false
            trip = null
        }
        for (record in records) {
            val line = parse(record.text) ?: continue
            when (line.type) {
                "DP" -> {
                    stop?.let {
                        val from = it.moment.utc
                        it.minutes = if (from > 0 && line.utc > from) (line.utc - from) / 60 else line['m']
                        it.ended = true
                        if (trip != null && it.minutes >= TRIP_END_MINUTES) {
                            it.arrival = true
                            close(it.moment)
                        }
                    }
                    stop = null
                    if (trip == null) trip = Trip(line.id, line.moment()).also(trips::add)
                }
                "TE" -> if (trip != null) {
                    stop?.arrival = true
                    close(stop?.moment ?: line.moment())
                }
                "ST" -> stop = Stop(line.id, line.moment(), trip?.id).also {
                    stops += it
                    trip?.stops?.add(it)
                }
                "RF" -> refuels[line.id] = Refuel(line.id, line.moment())
                "RD" -> refuels[line['r']]?.let { apply(it, line, fromApp = false) } ?: ++orphans
                "GP" -> ++losses
                else -> ++unknown
            }
        }
        for (fix in fixes) {
            val line = parse("C1;1;${fix.utc};${fix.body}")
            val refuel = if (line?.type == "RD") refuels[line['r']] else null
            if (line != null && refuel != null) apply(refuel, line, fromApp = true) else ++strayFixes
        }
        // Sul telefono si puo' annotare dopo uno scontrino di ieri: il consumo da pieno a pieno vuole l'ordine di tempo.
        // Per il M5Stack non cambia nulla: scrive gia' in ordine.
        val inOrder = refuels.values.toList().let { all -> if (all.all { it.moment.utc > 0 }) all.sortedBy { it.moment.utc } else all }
        return DiaryView(trips, stops, inOrder, losses, orphans, unknown, strayFixes)
    }

    /** "45,30" -> 4530 con 2 decimali. "" -> 0. null se non e' un numero chiaro. */
    fun readAmount(typed: String, decimals: Int, max: Long): Long? {
        var text = typed.filterNot { it.isWhitespace() || it == '€' || it == '\'' }
        if (text.isEmpty()) return 0
        val grouped = Regex("[0-9]{1,3}(\\.[0-9]{3})+")
        if (decimals == 0) {
            if (grouped.matches(text)) text = text.replace(".", "")
        } else if (',' in text) {
            val whole = text.substringBefore(',')
            text = (if (grouped.matches(whole)) whole.replace(".", "") else whole) + "." + text.substringAfter(',')
        }
        val parts = Regex("([0-9]{1,12})(?:\\.([0-9]+))?").matchEntire(text)?.groupValues ?: return null
        if (parts[2].length > decimals) return null
        return (parts[1] + parts[2].padEnd(decimals, '0')).toLong().takeIf { it in 1..max }
    }

    /** Corpo della correzione: solo cio' che cambia. null se non cambia nulla. */
    fun fixBody(refuel: Refuel, litres: Long, cost: Long, kilometres: Long, full: Boolean?): String? {
        val body = buildString {
            if (litres > 0 && litres != refuel.litres) append(";l=$litres")
            if (cost > 0 && cost != refuel.cost) append(";c=$cost")
            if (kilometres > 0 && kilometres != refuel.kilometres) append(";k=$kilometres")
            if (full != null && full != refuel.full) append(if (full) ";f=1" else ";f=0")
        }
        return if (body.isEmpty()) null else "RD;r=${refuel.id}$body"
    }
}

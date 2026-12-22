package scbb.core

import java.security.SecureRandom

enum class PositionPolicy { Encrypted, Clear, None }

/** Protegge i campi sensibili sul telefono. Su Android usa una chiave del Keystore. */
interface Sealer {
    fun seal(plain: String): String
    /** null se la chiave non c'e' piu' o il dato e' alterato. */
    fun open(sealed: String): String?
}

data class Moment(val seconds: Long, val point: GeoPoint?, val odometerKm: Long?, val odometerManual: Boolean = false)

data class RefuelData(
    val litres: Double? = null,
    val cost: Double? = null,
    /** Letto sul cruscotto, mai una stima. */
    val odometerKm: Long? = null,
    val full: Boolean? = null,
) {
    val complete get() = litres != null && cost != null && odometerKm != null && full != null
    val pricePerLitre: Double? get() = if (litres != null && cost != null && litres > 0) cost / litres else null

    fun problem(): String? = when {
        litres != null && (!litres.isFinite() || litres <= 0 || litres > 500) -> "Litri non plausibili"
        cost != null && (!cost.isFinite() || cost <= 0 || cost > 5000) -> "Costo non plausibile"
        odometerKm != null && odometerKm !in 1..2_000_000 -> "Chilometri non plausibili"
        else -> null
    }

    fun merge(newer: RefuelData) = RefuelData(
        newer.litres ?: litres, newer.cost ?: cost, newer.odometerKm ?: odometerKm, newer.full ?: full,
    )
}

data class Trip(val id: String, val start: Moment, val end: Moment? = null)
data class Stop(val id: String, val at: Moment, val left: Moment? = null, val minutes: Long? = null)
data class Refuel(val id: String, val at: Moment, val data: RefuelData = RefuelData()) {
    val pending get() = !data.complete
}
data class Note(val id: String, val ref: String?, val text: String, val seconds: Long = 0)

data class FuelStats(val km: Long, val litres: Double, val cost: Double) {
    val litresPer100Km get() = litres * 100 / km
    val costPerKm get() = cost / km
}

/** Stato ricostruito dalle righe del diario, nello stesso formato di diary.jsonl. */
class DiaryView(rows: List<Map<String, Any?>>) {
    val trips: List<Trip>
    val stops: List<Stop>
    val refuels: List<Refuel>
    val notes: List<Note>
    /** Righe di tipo non riconosciuto o incomplete: si conservano, non si mostrano. */
    val unknown: Int

    init {
        val trips = LinkedHashMap<String, Trip>()
        val stops = LinkedHashMap<String, Stop>()
        val refuels = LinkedHashMap<String, Refuel>()
        val notes = ArrayList<Note>()
        val seen = HashSet<String>()
        var unknown = 0
        for (row in rows) {
            val id = row.text("id")
            val ref = row.text("ref")
            if (id == null) { unknown++; continue }
            if (!seen.add(id)) continue
            when (row.text("type")) {
                "trip.start" -> trips[id] = Trip(id, moment(row))
                "trip.end" -> {
                    val open = trips[ref] ?: trips.values.lastOrNull { it.end == null }
                    if (open == null) unknown++ else trips[open.id] = open.copy(end = moment(row))
                }
                "stop" -> stops[id] = Stop(id, moment(row), minutes = row.long("minutes"))
                "stop.end" -> stops[ref]?.let { stops[it.id] = it.copy(left = moment(row), minutes = row.long("minutes")) } ?: unknown++
                "refuel" -> refuels[id] = Refuel(id, moment(row))
                "refuel.data" -> refuels[ref]?.let { refuels[it.id] = it.copy(data = it.data.merge(refuelData(row))) } ?: unknown++
                "note" -> notes.add(Note(id, ref, row.text("text") ?: "Nota non leggibile", row.long("t") ?: 0))
                else -> unknown++
            }
        }
        this.trips = trips.values.toList()
        this.stops = stops.values.toList()
        this.refuels = refuels.values.sortedBy { it.at.seconds }
        this.notes = notes
        this.unknown = unknown
    }

    val openTrip get() = trips.lastOrNull { it.end == null }
    val openStop get() = stops.lastOrNull()?.takeIf { it.minutes == null }
    val pending get() = refuels.filter { it.pending }

    /**
     * Consumo da pieno a pieno. Serve un pieno precedente completo e nessun
     * rifornimento incompleto in mezzo; i parziali si sommano.
     */
    fun fuelStats(refuelId: String): FuelStats? {
        val index = refuels.indexOfFirst { it.id == refuelId }
        if (index < 0) return null
        val last = refuels[index].data
        if (!last.complete || last.full != true) return null
        var litres = last.litres!!
        var cost = last.cost!!
        for (i in index - 1 downTo 0) {
            val data = refuels[i].data
            if (!data.complete) return null
            if (data.full == true) {
                val km = last.odometerKm!! - data.odometerKm!!
                return if (km > 0) FuelStats(km, litres, cost) else null
            }
            litres += data.litres!!
            cost += data.cost!!
        }
        return null
    }

    private fun moment(row: Map<String, Any?>): Moment {
        val pos = row["pos"] as? List<*>
        val lat = (pos?.getOrNull(0) as? Number)?.toDouble()
        val lon = (pos?.getOrNull(1) as? Number)?.toDouble()
        val point = if (lat != null && lon != null && lat in -90.0..90.0 && lon in -180.0..180.0) GeoPoint(lat, lon) else null
        return Moment(row.long("t") ?: 0, point, row.long("odo_km"), row.text("odo_src") == "manual")
    }

    private fun refuelData(row: Map<String, Any?>) = RefuelData(
        litres = row.number("litres"),
        cost = row.number("cost"),
        // Una stima non diventa mai il chilometraggio reale.
        odometerKm = row.long("odo_km").takeIf { row.text("odo_src") == "manual" },
        full = row.flag("full"),
    )
}

/** Diario del telefono: scrive nel Journal e protegge posizioni e note. */
class Diary(private val journal: Journal, private val sealer: Sealer, private val newId: () -> String = ::randomId) {
    private val stored = ArrayList(journal.read())
    private val opened = ArrayList(stored.map(::open))
    val damaged get() = journal.damaged
    var view = DiaryView(opened)
        private set

    /** Righe complete, con i campi sensibili leggibili quando la chiave c'e'. */
    @Synchronized
    fun rows(): List<Map<String, Any?>> = opened.toList()

    /** Righe con dati sensibili che questo telefono non riesce piu' ad aprire. */
    @Synchronized
    fun unreadable() = opened.count { it.containsKey(SEALED) }

    fun startTrip(at: Moment, policy: PositionPolicy): String? =
        if (view.openTrip != null) null else event("trip.start", at, policy)

    fun endTrip(at: Moment, policy: PositionPolicy): String? =
        view.openTrip?.let { event("trip.end", at, policy, mapOf("ref" to it.id)) }

    fun arrive(at: Moment, policy: PositionPolicy): String? = if (view.openStop != null) null else event("stop", at, policy)

    fun leave(at: Moment, policy: PositionPolicy): String? = view.openStop?.let {
        val minutes = maxOf(0, at.seconds - it.at.seconds) / 60
        event("stop.end", at, policy, mapOf("ref" to it.id, "minutes" to minutes))
    }

    fun refuel(at: Moment, policy: PositionPolicy): String = event("refuel", at, policy, mapOf("pending" to true))

    fun completeRefuel(id: String, data: RefuelData, seconds: Long): String? {
        if (view.refuels.none { it.id == id } || data == RefuelData() || data.problem() != null) return null
        return write(buildMap {
            put("type", "refuel.data")
            put("ref", id)
            put("t", seconds)
            data.litres?.let { put("litres", it) }
            data.cost?.let { put("cost", it); put("currency", "EUR") }
            data.odometerKm?.let { put("odo_km", it); put("odo_src", "manual") }
            data.full?.let { put("full", it) }
        }, emptyMap(), PositionPolicy.Encrypted)
    }

    /** Il testo di una nota e' sempre cifrato sul telefono, tranne se si e' scelto tutto in chiaro. */
    fun note(ref: String?, text: String, seconds: Long, policy: PositionPolicy): String? {
        val clean = text.trim().take(500)
        if (clean.isEmpty()) return null
        val protection = if (policy == PositionPolicy.Clear) policy else PositionPolicy.Encrypted
        return write(mapOf("type" to "note", "ref" to ref, "t" to seconds), mapOf("text" to clean), protection)
    }

    private fun event(type: String, at: Moment, policy: PositionPolicy, more: Map<String, Any?> = emptyMap()): String {
        val row = buildMap {
            put("type", type)
            put("t", at.seconds)
            putAll(more)
            at.odometerKm?.let { put("odo_km", it); put("odo_src", if (at.odometerManual) "manual" else "estimated") }
        }
        val point = at.point?.takeIf { policy != PositionPolicy.None }
        return write(row, if (point == null) emptyMap() else mapOf("pos" to listOf(point.lat, point.lon)), policy)
    }

    @Synchronized
    private fun write(row: Map<String, Any?>, sensitive: Map<String, Any?>, policy: PositionPolicy): String {
        val id = newId()
        val base = linkedMapOf<String, Any?>("id" to id) + row
        val saved = when {
            sensitive.isEmpty() -> base
            policy == PositionPolicy.Clear -> base + sensitive
            else -> base + (SEALED to sealer.seal(Json.write(sensitive)))
        }
        journal.append(saved)
        stored.add(saved)
        opened.add(base + sensitive)
        view = DiaryView(opened)
        return id
    }

    private fun open(row: Map<String, Any?>): Map<String, Any?> {
        val sealed = row.text(SEALED) ?: return row
        val plain = sealer.open(sealed) ?: return row
        return try { row - SEALED + Json.parseObject(plain) } catch (_: Json.ParseException) { row }
    }

    companion object {
        /** Campo solo locale: non compare mai in un file .scbb. */
        const val SEALED = "sealed"
    }
}

private val random = SecureRandom()
private const val ID_LETTERS = "abcdefghijkmnpqrstuvwxyz23456789"

/** 80 bit casuali: due file si uniscono senza doppioni e l'id non dice nulla. */
fun randomId() = String(CharArray(16) { ID_LETTERS[random.nextInt(ID_LETTERS.length)] })

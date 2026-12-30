package it.scbb.companion

import android.content.ActivityNotFoundException
import android.content.Intent
import android.graphics.Bitmap
import android.net.Uri
import androidx.activity.compose.BackHandler
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts.RequestMultiplePermissions
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.Image
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.foundation.lazy.LazyListScope
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.FilterQuality
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.unit.dp
import scbb.companion.core.Moment
import scbb.companion.core.OpenDiary
import scbb.companion.core.Point
import scbb.companion.core.Qr
import scbb.companion.core.Sketch
import kotlin.math.max
import kotlin.math.roundToLong

// --- Codice di recupero ---
@Composable
fun CodeScreen(model: CompanionModel, words: List<String>) {
    BackHandler { model.hideCode(kept = false) }
    val qr = remember(words) {
        Bitmap.createBitmap(Qr.draw("SCBB1 " + words.joinToString(" "), QR_SIZE), QR_SIZE, QR_SIZE, Bitmap.Config.ARGB_8888).asImageBitmap()
    }
    Surface(Modifier.fillMaxSize()) {
        Column(
            Modifier.fillMaxSize().safeDrawingPadding().verticalScroll(rememberScrollState()).padding(16.dp),
            verticalArrangement = Arrangement.spacedBy(12.dp),
        ) {
            Text("Codice di recupero", style = MaterialTheme.typography.headlineSmall)
            Text(
                "Su questo telefono il diario si apre da solo. Il codice serve se lo perdi, lo cambi o disinstalli l'app: " +
                    "con il codice e una copia .scbb riapri tutto. Senza, non può farlo nessuno.",
            )
            Section("Scrivi queste 12 parole su carta") {
                for (row in 0 until 6) Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
                    for (i in listOf(row, row + 6)) Text("${i + 1}. ${words[i]}", Modifier.weight(1f), style = MaterialTheme.typography.titleMedium)
                }
            }
            Section("Oppure fotografa il QR con un altro telefono") {
                Image(qr, "QR del codice di recupero", Modifier.fillMaxWidth(0.8f).aspectRatio(1f).align(Alignment.CenterHorizontally), filterQuality = FilterQuality.None)
            }
            Hint("Non tenere il codice insieme alla copia del diario. Qui gli screenshot sono vietati: resterebbero nella galleria.")
            BigButton("Ho annotato il codice", primary = true) { model.hideCode(kept = true) }
            BigButton(if (model.codeKept) "Chiudi il codice" else "Più tardi") { model.hideCode(kept = false) }
        }
    }
}

private const val QR_SIZE = 600

// --- Tappe ---
@Composable
fun StageCard(diary: OpenDiary, model: CompanionModel) {
    val view = diary.view
    val trip = view.openTrip
    val resting = view.resting
    val draft = model.draft
    var ending by remember { mutableStateOf(false) }
    if (ending) Confirm(
        "Concludere il viaggio?", "Il viaggio finisce all'ultima sosta. La prossima partenza ne comincia uno nuovo.", "Concludi", model::endTrip,
    ) { ending = false }
    if (draft != null && draft.kind != EventKind.REFUEL) return DraftForm(draft, model)
    Section(if (trip == null) "Pronto a partire?" else if (resting == null) "In viaggio" else "In sosta") {
        if (trip != null) {
            Text("Partenza: ${trip.start.time()}")
            resting?.let { Text("Fermo da: ${it.moment.time()}") }
        }
        if (trip == null || resting != null) {
            BigButton(if (trip == null) "Segna la partenza" else "Segna la ripartenza", primary = true, enabled = !model.busy) { model.newDraft(EventKind.DEPART) }
            if (trip != null) {
                BigButton("Il viaggio finisce qui", enabled = !model.busy) { ending = true }
                Hint("Se riparti dopo 4 ore o più comincia da solo un viaggio nuovo.")
            }
        } else {
            BigButton("Segna una sosta", primary = true, enabled = !model.busy) { model.newDraft(EventKind.STOP) }
            BigButton("Segna l'arrivo", enabled = !model.busy) { model.newDraft(EventKind.ARRIVE) }
        }
    }
}

/** Un evento nuovo. Basta l'ora, che c'e' gia': il resto e' facoltativo. */
@Composable
fun DraftForm(draft: Draft, model: CompanionModel) {
    val context = LocalContext.current
    val ask = rememberLauncherForActivityResult(RequestMultiplePermissions()) {
        if (PhonePosition.allowed(context)) model.locate() else draft.status = "Senza permesso si salva lo stesso, senza posizione. Puoi scrivere il nome del luogo."
    }
    BackHandler { model.dropDraft() }
    Section(draft.kind.title) {
        Field("Data e ora", draft.time, KeyboardType.Text, 16) { draft.time = it }
        Field("Luogo, se vuoi", draft.place, KeyboardType.Text, 40) { draft.place = it }
        draft.spot?.let { Text("Posizione aggiunta, precisa a circa ${it.metres} m.") }
        draft.status?.let { Text(it, color = MaterialTheme.colorScheme.tertiary) }
        BigButton(if (draft.spot == null) "Aggiungi la posizione" else "Rileggi la posizione", enabled = !draft.finding) {
            if (PhonePosition.allowed(context)) model.locate() else ask.launch(PhonePosition.PERMISSIONS)
        }
        Hint("È la posizione di adesso, letta una volta sola e salvata nel diario cifrato.")
        if (draft.kind == EventKind.REFUEL) {
            Field("Litri", draft.litres, KeyboardType.Decimal) { draft.litres = it }
            Field("Costo totale, in euro", draft.cost, KeyboardType.Decimal) { draft.cost = it }
        }
        Field("Chilometri del cruscotto", draft.kilometres, KeyboardType.Number) { draft.kilometres = it }
        if (draft.kind == EventKind.REFUEL) {
            FullTank(draft.full) { draft.full = it }
            Hint("Quello che non sai lascialo vuoto: lo completi quando vuoi.")
        } else Hint("Se scrivi i chilometri a partenza e arrivo, l'app calcola la distanza.")
        draft.error?.let { Banner(it, error = true) }
        BigButton("Salva", primary = true, enabled = !model.busy, onClick = model::saveDraft)
        TextButton(model::dropDraft) { Text("Annulla") }
        Hint("Una riga salvata non si cancella: ricontrolla prima di salvare.")
    }
}

// --- Mappa ---
private class Spot(val kind: String, val moment: Moment, val point: Point)

private fun spots(diary: OpenDiary): List<Spot> {
    fun spot(kind: String, m: Moment) = m.position?.let { Spot(kind, m, it) }
    val view = diary.view
    return (view.trips.mapNotNull { spot("Partenza", it.start) } +
        view.stops.mapNotNull { spot(if (it.arrival) "Arrivo" else "Sosta", it.moment) } +
        view.refuels.mapNotNull { spot("Rifornimento", it.moment) }).sortedByDescending { it.moment.utc }
}

fun LazyListScope.mapPage(diary: OpenDiary, model: CompanionModel) {
    val spots = spots(diary)
    if (spots.isEmpty()) {
        item { Section { Text("Nessuna posizione da mostrare. Compaiono qui le tappe e i rifornimenti salvati con la posizione.") } }
        return
    }
    item(key = "schizzo") { MapSketch(diary, spots) }
    items(spots) { spot -> SpotCard(spot, model) }
}

@Composable
private fun MapSketch(diary: OpenDiary, spots: List<Spot>) = Section("Schizzo dei luoghi") {
    val sketch = remember(diary) { Sketch(spots.map { it.point }) }
    val trips = remember(diary) {
        diary.view.trips.map { trip -> (listOf(trip.start) + trip.stops.map { it.moment }).mapNotNull { it.position } }
    }
    val road = MaterialTheme.colorScheme.outline
    val stage = MaterialTheme.colorScheme.primary
    val fuel = MaterialTheme.colorScheme.tertiary
    Canvas(Modifier.fillMaxWidth().aspectRatio(1.2f).semantics { contentDescription = "Schizzo di ${plural(spots.size, "luogo", "luoghi")}, nord in alto" }) {
        val margin = 14.dp.toPx()
        // Un luogo solo, o tutti vicinissimi: almeno 100 metri, altrimenti si ingrandirebbe l'errore del GPS.
        val scale = minOf((size.width - 2 * margin) / max(sketch.width, 100.0), (size.height - 2 * margin) / max(sketch.height, 100.0))
        fun at(p: Point) = Offset((size.width / 2 + sketch.east(p) * scale).toFloat(), (size.height / 2 - sketch.north(p) * scale).toFloat())
        for (trip in trips) trip.zipWithNext { a, b -> drawLine(road, at(a), at(b), 2.dp.toPx()) }
        for (spot in spots.asReversed()) {
            if (spot.kind == "Rifornimento") drawCircle(fuel, 9.dp.toPx(), at(spot.point), style = androidx.compose.ui.graphics.drawscope.Stroke(3.dp.toPx()))
            else drawCircle(stage, 5.dp.toPx(), at(spot.point))
        }
    }
    val wide = max(sketch.width, sketch.height)
    Hint(
        "Nord in alto. Punto pieno: tappa. Cerchio: rifornimento. " +
            (if (wide >= 1000) "Il disegno copre circa ${number((wide / 1000).roundToLong())} km. " else "I luoghi sono a meno di 1 km fra loro. ") +
            "Le linee uniscono le tappe: non sono la strada percorsa. Senza Internet l'app non ha una cartina.",
    )
}

@Composable
private fun SpotCard(spot: Spot, model: CompanionModel) = Section("${spot.kind}: ${spot.moment.time()}") {
    val context = LocalContext.current
    var asking by remember { mutableStateOf(false) }
    fun open() {
        val at = listOf(spot.point.latE7, spot.point.lonE7).joinToString(",") { java.math.BigDecimal.valueOf(it, 7).toPlainString() }
        try { context.startActivity(Intent(Intent.ACTION_VIEW, Uri.parse("geo:$at?q=$at"))) } catch (_: ActivityNotFoundException) {
            model.message = "Su questo telefono non c'è un'app di mappe."
        }
    }
    if (asking) Confirm(
        "Aprire un'altra app?", "L'app di mappe riceve questa posizione, e può usare Internet.", "Apri", { model.mapWarned = true; open() },
    ) { asking = false }
    Text(spot.moment.place())
    TextButton({ if (model.mapWarned) open() else asking = true }) { Text("Apri nelle mappe") }
}

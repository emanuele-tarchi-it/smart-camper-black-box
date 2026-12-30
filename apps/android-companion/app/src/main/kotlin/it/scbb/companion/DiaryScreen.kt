package it.scbb.companion

import android.app.Activity
import android.content.Context
import android.content.Intent
import android.net.Uri
import androidx.activity.compose.BackHandler
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContract
import androidx.activity.result.contract.ActivityResultContracts.OpenMultipleDocuments
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.LazyListScope
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.NavigationBar
import androidx.compose.material3.NavigationBarItem
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.RadioButton
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.material3.TopAppBar
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.unit.dp
import scbb.companion.core.Diary
import scbb.companion.core.OpenDiary
import scbb.companion.core.Refuel
import scbb.companion.core.Stop
import scbb.companion.core.Trip

private const val COPY_AFTER = 10 // righe del diario del telefono, prima di ricordare la copia

private enum class Tab(val title: String, val mark: String) { Trips("Viaggi", "km"), Refuels("Rifornimenti", "L"), Map("Mappa", "◎"), Files("File", "≡") }

/** Le esportazioni leggibili vanno solo in memorie del telefono: niente Drive e simili fra le scelte. */
private class CreateFile : ActivityResultContract<Pair<Output, String>, Uri?>() {
    override fun createIntent(context: Context, input: Pair<Output, String>) = Intent(Intent.ACTION_CREATE_DOCUMENT)
        .addCategory(Intent.CATEGORY_OPENABLE).setType(input.first.mime).putExtra(Intent.EXTRA_TITLE, input.second)
        .putExtra(Intent.EXTRA_LOCAL_ONLY, !input.first.encrypted)

    override fun parseResult(resultCode: Int, intent: Intent?) = intent?.data.takeIf { resultCode == Activity.RESULT_OK }
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun DiaryScreen(model: CompanionModel) {
    val diary = model.diary ?: return
    var tab by rememberSaveable { mutableStateOf(if (!model.own && diary.view.trips.isEmpty() && diary.view.refuels.isNotEmpty()) Tab.Refuels else Tab.Trips) }
    var closing by remember { mutableStateOf(false) }
    val create = rememberLauncherForActivityResult(CreateFile(), model::save)
    val addFixes = rememberLauncherForActivityResult(OpenMultipleDocuments()) { if (it.isNotEmpty()) model.addFixFiles(it) }
    val save = { output: Output -> create.launch(output to model.prepare(output)) }
    val close: () -> Unit = { if (model.unsaved > 0 && !model.own) closing = true else model.close() }

    BackHandler { close() }
    if (closing) Confirm(
        "Chiudere il diario?",
        "Le correzioni restano cifrate in questo telefono, ma non sono ancora in un file tuo: se disinstalli l'app o perdi il telefono, le perdi.",
        "Chiudi lo stesso", model::close,
    ) { closing = false }

    Scaffold(
        topBar = {
            TopAppBar(title = { Text(if (model.own) "Il mio diario" else "Diario ${diary.name}") }, actions = { TextButton(close, enabled = !model.busy) { Text("Chiudi") } })
        },
        bottomBar = {
            NavigationBar {
                Tab.entries.forEach {
                    NavigationBarItem(tab == it, { tab = it; model.message = null }, icon = { Text(it.mark) }, label = { Text(it.title) })
                }
            }
        },
    ) { padding ->
        Column(Modifier.padding(padding).imePadding().fillMaxSize().padding(horizontal = 16.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
            if (model.own && !model.codeKept) {
                Banner("Non hai ancora annotato il codice: se perdi il telefono, perdi il diario.", action = "Mostra il codice") { model.showCode() }
            } else if (model.uncopied >= COPY_AFTER) {
                Banner("${plural(model.uncopied, "riga nuova", "righe nuove")} non ancora in una copia tua.", action = "Salva una copia") {
                    if (!model.busy) save(Output.ARCHIVE)
                }
            }
            if (model.unsaved > 0 && !model.own) {
                Banner("${plural(model.unsaved, "correzione", "correzioni")} non ancora in un file tuo.", action = "Salva il file di correzioni") {
                    if (!model.busy) save(Output.FIXES)
                }
            }
            model.message?.let { Text(it, color = MaterialTheme.colorScheme.tertiary) }
            LazyColumn(Modifier.fillMaxSize(), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                if (model.own && tab == Tab.Trips) item(key = "adesso") { StageCard(diary, model) }
                if (model.own && tab == Tab.Refuels) item(key = "nuovo") {
                    val draft = model.draft
                    if (draft?.kind == EventKind.REFUEL) DraftForm(draft, model)
                    else BigButton("Aggiungi un rifornimento", primary = true, enabled = !model.busy) { model.newDraft(EventKind.REFUEL) }
                }
                if (tab == Tab.Trips || tab == Tab.Refuels) item(key = "salute") { Health(diary, model.notes, model.own) }
                when (tab) {
                    Tab.Trips -> trips(diary)
                    Tab.Refuels -> refuels(diary, model)
                    Tab.Map -> mapPage(diary, model)
                    Tab.Files -> item { FilesPage(diary, model, save) { addFixes.launch(arrayOf("*/*")) } }
                }
                item { Text("") }
            }
        }
    }
}

/** Tutto cio' che manca o non torna, in parole semplici. */
private fun problems(diary: OpenDiary, notes: List<String>) = buildList {
    val file = diary.file
    val view = diary.view
    if (file.headerDamaged) add("La prima riga del file è rovinata, ma le altre sono di questo codice.")
    if (file.bad > 0) add("${plural(file.bad, "riga rovinata o estranea, saltata", "righe rovinate o estranee, saltate")}. Le altre si leggono.")
    if (file.missing > 0) {
        val list = file.gaps.take(5).joinToString { if (it.first == it.last) "${it.first}" else "${it.first}-${it.last}" }
        add("${plural(file.missing, "riga mancante", "righe mancanti")}: numeri $list${if (file.gaps.size > 5) "…" else ""}. I viaggi lì vicino possono essere incompleti.")
    }
    if (file.conflicts > 0) add("${plural(file.conflicts, "numero ripetuto", "numeri ripetuti")} con un testo diverso: vale il primo.")
    if (view.losses > 0) add("Il M5Stack ha proseguito ${plural(view.losses, "volta", "volte")} dopo una perdita di righe.")
    if (view.orphans > 0) add("${plural(view.orphans, "completamento", "completamenti")} di rifornimenti la cui riga manca.")
    if (view.unknown > 0) add("${plural(view.unknown, "riga", "righe")} di un tipo che questa versione non conosce.")
    if (view.strayFixes > 0) {
        add("${plural(view.strayFixes, "correzione", "correzioni")} di rifornimenti che non sono in questo file: forse è una copia vecchia del diario. Restano conservate.")
    }
    addAll(notes)
}

@Composable
private fun Health(diary: OpenDiary, notes: List<String>, own: Boolean) {
    val view = diary.view
    val problems = problems(diary, notes)
    val pending = view.refuels.count { it.pending }
    Section {
        Text(
            "${plural(view.trips.size, "viaggio", "viaggi")}, ${plural(view.stops.size, "sosta", "soste")}, " +
                plural(view.refuels.size, "rifornimento", "rifornimenti") + if (pending > 0) ", $pending da completare." else ".",
        )
        if (problems.isNotEmpty()) Banner("Da sapere\n" + problems.joinToString("\n") { "• $it" })
        if (own) {
            if (diary.file.records.isEmpty()) Hint("Il diario è vuoto: comincia da una partenza o da un rifornimento.")
        } else Hint(
            if (diary.file.records.isEmpty()) "Il file non contiene ancora eventi."
            else (if (problems.isEmpty()) "Nessuna riga rovinata o mancante. " else "") +
                "Se mancassero le ultime righe, l'app non potrebbe accorgersene.",
        )
    }
}

// --- Viaggi ---
private fun LazyListScope.trips(diary: OpenDiary) {
    if (diary.view.trips.isEmpty()) item { Section { Text("Nessun viaggio in questo diario.") } }
    items(diary.view.trips.asReversed(), key = { "v${it.id}" }) { TripCard(it, diary.phone) }
    val loose = diary.view.stops.filter { it.tripId == null }
    if (loose.isNotEmpty()) item(key = "sciolte") {
        Section("Soste senza un viaggio") { Stops(loose) }
    }
}

@Composable
private fun TripCard(trip: Trip, phone: Boolean) = Section("Viaggio del ${trip.start.time()}") {
    if (trip.open) Text("In corso, o fine non ancora scritta", color = MaterialTheme.colorScheme.tertiary)
    Line("Partenza da", trip.start.place())
    trip.end?.let { Line("Arrivo", "${it.time()}\n${it.place()}") }
    Line("Distanza", trip.metres?.let { "${number((it + 50) / 100, 1)} km, ${if (phone) "dal cruscotto" else "stimati"}" } ?: if (trip.open) null else "non calcolabile")
    if (trip.stops.isNotEmpty()) Stops(trip.stops)
}

@Composable
private fun Stops(stops: List<Stop>) {
    var shown by rememberSaveable { mutableStateOf(false) }
    TextButton({ shown = !shown }) { Text(if (shown) "Nascondi le fermate" else "Mostra ${plural(stops.size, "fermata", "fermate")}") }
    if (shown) stops.forEach { stop ->
        val length = if (!stop.ended) ", ancora fermo all'ultima riga" else if (stop.minutes > 0) ", fermo ${duration(stop.minutes)}" else ""
        Text("${if (stop.arrival) "Arrivo" else "Sosta"}: ${stop.moment.time()}$length. ${stop.moment.place()}")
    }
}

// --- Rifornimenti ---
private fun LazyListScope.refuels(diary: OpenDiary, model: CompanionModel) {
    val refuels = diary.view.refuels
    if (refuels.isEmpty()) item { Section { Text("Nessun rifornimento in questo diario.") } }
    // Prima quelli da completare, poi gli altri; dal piu' recente.
    items(refuels.indices.reversed().sortedByDescending { refuels[it].pending }, key = { "r${refuels[it].id}" }) { RefuelCard(diary, it, model) }
}

@Composable
private fun RefuelCard(diary: OpenDiary, index: Int, model: CompanionModel) {
    val refuel = diary.view.refuels[index]
    var editing by rememberSaveable { mutableStateOf(false) }
    Section("Rifornimento: ${refuel.moment.time()}") {
        if (refuel.pending) Text("Da completare", color = MaterialTheme.colorScheme.tertiary)
        Line("Luogo", refuel.moment.place())
        Line("Litri", refuel.litres.takeIf { it > 0 }?.let { number(it, 2) })
        Line("Costo", refuel.cost.takeIf { it > 0 }?.let { cost ->
            "${number(cost, 2)} €" + if (refuel.milliEuroPerLitre > 0) " (${number(refuel.milliEuroPerLitre, 3)} €/l)" else ""
        })
        Line("Cruscotto", refuel.kilometres.takeIf { it > 0 }?.let { "${number(it)} km" })
        Line("Pieno", refuel.full?.let { if (it) "sì" else "no, parziale" })
        Line("Consumo", diary.view.fuelStats(index)?.let {
            "${number(it.milliLitresPer100Km, 3, 1)} l/100 km\n${number(it.tenthCentsPerKm, 3, 2)} €/km, su ${number(it.kilometres)} km"
        })
        if (refuel.fixed) Hint("Con dati inseriti in questa app.")
        if (editing) RefuelForm(refuel, model) { editing = false }
        else BigButton(if (refuel.pending) "Completa" else "Correggi", enabled = !model.busy) { editing = true }
    }
}

@Composable
private fun RefuelForm(refuel: Refuel, model: CompanionModel, onDone: () -> Unit) {
    fun shown(value: Long, scale: Int) = if (value > 0) java.math.BigDecimal.valueOf(value, scale).toPlainString().replace('.', ',') else ""
    var litres by rememberSaveable { mutableStateOf(shown(refuel.litres, 2)) }
    var cost by rememberSaveable { mutableStateOf(shown(refuel.cost, 2)) }
    var kilometres by rememberSaveable { mutableStateOf(shown(refuel.kilometres, 0)) }
    var full by rememberSaveable { mutableStateOf(refuel.full) }
    var error by remember { mutableStateOf<String?>(null) }

    Field("Litri", litres, KeyboardType.Decimal) { litres = it }
    Field("Costo totale, in euro", cost, KeyboardType.Decimal) { cost = it }
    Field("Chilometri del cruscotto", kilometres, KeyboardType.Number) { kilometres = it }
    Hint("Leggili sul cruscotto." + if (refuel.moment.odometer > 0) " Stima del M5Stack: ${number(refuel.moment.odometer / 1000)}." else "")
    FullTank(full) { full = it }
    Hint("Quello che non sai lascialo vuoto: ciò che era già scritto resta com'è.")
    error?.let { Banner(it, error = true) }
    BigButton("Conferma", primary = true, enabled = !model.busy) {
        val l = Diary.readAmount(litres, 2, 99_999)
        val c = Diary.readAmount(cost, 2, 999_999)
        val k = Diary.readAmount(kilometres, 0, 9_999_999)
        val body = if (l != null && c != null && k != null) Diary.fixBody(refuel, l, c, k, full) else null
        error = when {
            l == null -> "Litri: scrivi un numero come 45,30."
            c == null -> "Costo: scrivi un numero come 81,90."
            k == null -> "Chilometri: scrivi solo il numero intero, come 123456."
            body == null -> "Non hai cambiato nulla."
            else -> null
        }
        if (body != null) {
            model.complete(refuel, body)
            onDone()
        }
    }
    TextButton(onDone) { Text("Annulla") }
}

@Composable
fun FullTank(full: Boolean?, onChange: (Boolean?) -> Unit) = Column {
    Text("Hai fatto il pieno?")
    for ((value, text) in listOf(null to "Non lo so", true to "Sì, pieno", false to "No, parziale")) {
        Row(
            Modifier.fillMaxWidth().selectable(full == value, role = Role.RadioButton) { onChange(value) }.padding(vertical = 8.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            RadioButton(full == value, null, Modifier.padding(end = 8.dp))
            Text(text)
        }
    }
}

@Composable
fun Field(label: String, value: String, keyboard: KeyboardType, longest: Int = 12, onChange: (String) -> Unit) = OutlinedTextField(
    value, { onChange(it.take(longest)) }, Modifier.fillMaxWidth(), label = { Text(label) }, singleLine = true,
    keyboardOptions = KeyboardOptions(keyboardType = keyboard),
)

// --- File ---
@Composable
private fun FilesPage(diary: OpenDiary, model: CompanionModel, save: (Output) -> Unit, addFixes: () -> Unit) {
    val busy = model.busy
    var asking by remember { mutableStateOf<Output?>(null) }
    asking?.let { output ->
        Confirm(
            "File leggibile da chiunque", "Questo file non è cifrato: chi lo riceve vede luoghi, orari e spese. Crearlo?", "Crea il file",
            { model.exportWarned = true; save(output) },
        ) { asking = null }
    }
    Column(verticalArrangement = Arrangement.spacedBy(12.dp)) {
        if (model.canAdopt) Section("Diario di un telefono") {
            var adopting by remember { mutableStateOf(false) }
            if (adopting) Confirm(
                "Continuare qui?", "Scrivi questo diario su un telefono solo: se lo fanno in due, le righe si confondono.", "Continua qui", model::adopt,
            ) { adopting = false }
            Hint("Questa copia viene da un telefono. Se quello non lo usi più, puoi riprendere a scrivere da qui.")
            BigButton("Continua su questo telefono", primary = true, enabled = !busy) { adopting = true }
        }
        Section("Copia completa") {
            if (model.own) Text(
                if (diary.file.records.isEmpty()) "Il diario è ancora vuoto."
                else if (model.uncopied > 0) "${plural(model.uncopied, "riga nuova", "righe nuove")} dopo l'ultima copia." else "La copia è aggiornata.",
            )
            Hint(
                if (model.own) "Il diario sta solo in questo telefono: se disinstalli l'app o lo perdi, resta la copia. È cifrata, e si riapre con il codice " +
                    "qui, su un altro telefono Android o nell'app web, anche da iPhone. Tieni il codice altrove."
                else "Un solo file .scbb con diario, correzioni e registro energia, ancora cifrati. Lo aprono questa app e quella web, con lo stesso codice. " +
                    "Conservane una copia, e il codice altrove." +
                    if (model.energyCount > 0) " Registro energia: ${plural(model.energyCount, "file", "file")}; i grafici sono nell'app web." else "",
            )
            BigButton("Salva la copia (.scbb)", primary = true, enabled = !busy) { save(Output.ARCHIVE) }
        }
        if (model.own) Section("Codice di recupero") {
            Hint(if (model.codeKept) "L'hai già annotato." else "Non l'hai ancora annotato.")
            BigButton("Mostra il codice", enabled = !busy) { model.showCode() }
        }
        if (!model.own || diary.fixes.isNotEmpty()) Section("Correzioni: ${diary.fixes.size}") {
            Hint(
                "Il file .dia non viene mai modificato: lo scrive solo il M5Stack. I dati aggiunti qui vanno in un file a parte, cifrato con lo stesso codice. " +
                    "Sul display del M5Stack il rifornimento può risultare ancora da completare.",
            )
            BigButton("Salva correzioni (.scbc)", enabled = !busy && diary.fixes.isNotEmpty()) { save(Output.FIXES) }
            BigButton("Aggiungi un file di correzioni", enabled = !busy, onClick = addFixes)
        }
        Section("Esporta per altri programmi") {
            Hint("Questi file non sono cifrati.")
            for ((output, text) in listOf(
                Output.REFUELS to "Rifornimenti, per Excel (CSV)", Output.TRIPS to "Viaggi e soste, per Excel (CSV)",
                Output.GPX to "Punti per le mappe (GPX)", Output.JSON to "Tutto (JSON)",
            )) BigButton(text, enabled = !busy) { if (model.exportWarned) save(output) else asking = output }
            Hint("Le linee del GPX uniscono i punti annotati: non sono la strada percorsa.")
        }
    }
}

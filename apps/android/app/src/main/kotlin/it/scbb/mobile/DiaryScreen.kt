package it.scbb.mobile

import android.net.Uri
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.RadioButton
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.input.PasswordVisualTransformation
import androidx.compose.ui.text.input.VisualTransformation
import androidx.compose.ui.unit.dp
import scbb.core.Age
import scbb.core.DiaryView
import scbb.core.EnergyTotals
import scbb.core.ExportMode
import scbb.core.Scbb
import java.time.LocalDate

@Composable
fun DiaryScreen() {
    // Un file aperto vive solo qui: non si mescola mai con il diario del telefono.
    var opened by remember { mutableStateOf<Scbb.Archive?>(null) }
    val archive = opened
    if (archive != null) return ArchiveScreen(archive) { opened = null }
    Page {
        if (Node.damagedRows > 0) Banner("${Node.damagedRows} righe rovinate, saltate. Le altre sono intatte.")
        if (Node.unreadableRows > 0) Banner("${Node.unreadableRows} posizioni o note non si possono decifrare: la chiave di questo telefono e' cambiata.")
        ExportSection()
        ImportSection { opened = it }
        NoteSection()
        Timeline(Node.view)
    }
}

// --- Esporta ----------------------------------------------------------------------------

private enum class Choice { Encrypted, WithoutSensitive, AllClear }

@Composable
private fun ExportSection() = Section("Esporta .scbb") {
    val context = LocalContext.current
    var choice by remember { mutableStateOf(Choice.Encrypted) }
    // Volutamente non sopravvivono alla chiusura della schermata.
    var phrase by remember { mutableStateOf("") }
    var again by remember { mutableStateOf("") }
    var visible by remember { mutableStateOf(false) }
    var askClear by remember { mutableStateOf(false) }
    var working by remember { mutableStateOf(false) }
    var result by remember { mutableStateOf<String?>(null) }
    val save = rememberLauncherForActivityResult(ActivityResultContracts.CreateDocument("application/octet-stream")) { uri: Uri? ->
        if (uri == null) return@rememberLauncherForActivityResult
        val mode = when (choice) {
            Choice.Encrypted -> if (phrase.length >= Scbb.MIN_PASSPHRASE) ExportMode.Encrypted(phrase) else null
            Choice.WithoutSensitive -> ExportMode.WithoutSensitive
            Choice.AllClear -> ExportMode.AllClear
        }
        if (mode == null) {
            result = "Esportazione annullata: reinserisci la passphrase. Il file creato e' vuoto, cancellalo."
            return@rememberLauncherForActivityResult
        }
        working = true
        Node.export({ context.contentResolver.openOutputStream(uri, "wt") }, mode) {
            working = false
            result = it ?: "File salvato."
            if (it == null) { phrase = ""; again = "" }
        }
    }
    fun launch() = save.launch("scbb-${LocalDate.now()}.scbb")

    ChoiceRow(choice == Choice.Encrypted, "Cifrato (consigliato)", "Viaggi, soste, posizioni e note protetti da passphrase. Energia e rifornimenti restano leggibili.") { choice = Choice.Encrypted }
    ChoiceRow(choice == Choice.WithoutSensitive, "Senza dati sensibili", "Solo energia e rifornimenti con data, senza posizioni. Non e' cifrato.") { choice = Choice.WithoutSensitive }
    ChoiceRow(choice == Choice.AllClear, "Tutto in chiaro", "NON cifrato: chi ha il file vede dove sei stato e quando.") { choice = Choice.AllClear }
    if (choice == Choice.Encrypted) {
        PhraseField("Passphrase, almeno ${Scbb.MIN_PASSPHRASE} caratteri", phrase, visible) { phrase = it }
        PhraseField("Ripeti la passphrase", again, visible) { again = it }
        TextButton({ visible = !visible }) { Text(if (visible) "Nascondi" else "Mostra") }
        Hint("Meglio cinque o sei parole a caso. Se la perdi, questi dati non li recupera nessuno. Nemmeno noi.")
        if (again.isNotEmpty() && again != phrase) Text("Le due passphrase sono diverse", color = MaterialTheme.colorScheme.error)
    }
    val ready = choice != Choice.Encrypted || (phrase.length >= Scbb.MIN_PASSPHRASE && phrase == again)
    BigButton(if (working) "Preparo il file..." else "Esporta", primary = true, enabled = ready && !working) {
        if (choice == Choice.AllClear) askClear = true else launch()
    }
    result?.let { Text(it) }
    if (askClear) Confirm(
        "Esportare senza cifratura?",
        "Il file conterra' posizioni, orari, soste e note leggibili da chiunque lo abbia. Una copia scaricata o inviata non si puo' piu' richiamare.",
        "Esporta in chiaro", ::launch,
    ) { askClear = false }
}

@Composable
private fun ChoiceRow(selected: Boolean, title: String, text: String, choose: () -> Unit) = Row(
    Modifier.fillMaxWidth().selectable(selected, role = Role.RadioButton, onClick = choose).padding(vertical = 4.dp),
    verticalAlignment = Alignment.CenterVertically,
) {
    RadioButton(selected, null, Modifier.padding(end = 12.dp))
    Column { Text(title); Hint(text) }
}

@Composable
private fun PhraseField(label: String, value: String, visible: Boolean, onChange: (String) -> Unit) = OutlinedTextField(
    value, onChange, Modifier.fillMaxWidth(), label = { Text(label) }, singleLine = true,
    visualTransformation = if (visible) VisualTransformation.None else PasswordVisualTransformation(),
    keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Password, autoCorrectEnabled = false),
)

// --- Apri -------------------------------------------------------------------------------

@Composable
private fun ImportSection(onOpen: (Scbb.Archive) -> Unit) = Section("Apri un file .scbb") {
    val context = LocalContext.current
    var problem by remember { mutableStateOf<String?>(null) }
    val pick = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri: Uri? ->
        if (uri == null) return@rememberLauncherForActivityResult
        problem = "Apro il file..."
        Node.inBackground({
            (context.contentResolver.openInputStream(uri) ?: throw Scbb.InvalidFile("file non leggibile")).use { Scbb.import(it) }
        }) { result ->
            result.onSuccess { problem = null; onOpen(it) }
                .onFailure { problem = "Non si apre: ${(it as? Scbb.InvalidFile)?.message ?: "file non leggibile"}." }
        }
    }
    Hint("Solo per guardarlo: non si aggiunge al tuo diario.")
    BigButton("Scegli un file") { pick.launch(arrayOf("*/*")) }
    problem?.let { Text(it) }
}

@Composable
fun ArchiveScreen(archive: Scbb.Archive, close: () -> Unit) = Page {
    var rows by remember { mutableStateOf(archive.diary) }
    var unlocked by remember { mutableStateOf(false) }
    var phrase by remember { mutableStateOf("") }
    var message by remember { mutableStateOf<String?>(null) }
    BigButton("Chiudi il file") { close() }
    Section("File aperto") {
        if (archive.synthetic) Text("Dati inventati, a scopo di esempio", color = MaterialTheme.colorScheme.tertiary)
        Line("Versione formato", archive.version)
        archive.generator?.let { Line("Creato da", it) }
        val energy = EnergyTotals.of(archive.energy)
        if (energy.seconds > 0) {
            Line("Energia in entrata", "%.0f Wh".format(energy.whIn))
            Line("Energia in uscita", "%.0f Wh".format(energy.whOut))
        }
        archive.warnings.forEach { Text(it, color = MaterialTheme.colorScheme.error) }
    }
    if (archive.hasVault && !unlocked) Section("Parte cifrata") {
        PhraseField("Passphrase", phrase, false) { phrase = it }
        BigButton("Apri la parte cifrata", enabled = phrase.isNotEmpty()) {
            message = "Decifro, puo' servire qualche secondo..."
            val typed = phrase
            Node.inBackground({ archive.openVault(typed) }) { result ->
                result.onSuccess { rows = it; unlocked = true; message = null; phrase = "" }
                    .onFailure { message = if (it is Age.WrongPassphrase) "Passphrase errata." else "Non si apre: ${it.message ?: "errore"}." }
            }
        }
        message?.let { Text(it) }
    }
    Timeline(remember(rows) { DiaryView(rows) })
}

// --- Elenco -----------------------------------------------------------------------------

@Composable
private fun NoteSection() = Section("Nota") {
    var text by remember { mutableStateOf("") }
    OutlinedTextField(text, { text = it.take(500) }, Modifier.fillMaxWidth(), label = { Text("Scrivi una nota") })
    BigButton("Salva nota", enabled = text.isNotBlank()) { if (Node.addNote(null, text)) text = "" }
}

@Composable
private fun Timeline(view: DiaryView) {
    class Item(val seconds: Long, val title: String, val text: String)
    val items = buildList {
        view.trips.forEach {
            val end = it.end
            val km = end?.odometerKm?.let { a -> it.start.odometerKm?.let { b -> ", circa ${a - b} km" } } ?: ""
            add(Item(it.start.seconds, "Viaggio", if (end == null) "in corso" else "fino a ${dateText(end.seconds)}$km"))
        }
        view.stops.forEach { add(Item(it.at.seconds, "Sosta candidata", (it.minutes?.let(::minutesText) ?: "in corso") + place(it.at.point != null))) }
        view.refuels.forEach { add(Item(it.at.seconds, "Rifornimento", (if (it.pending) "da completare" else "%.2f l, %.2f €".format(it.data.litres, it.data.cost)) + place(it.at.point != null))) }
        view.notes.forEach { add(Item(it.seconds, "Nota", it.text)) }
    }.sortedByDescending { it.seconds }
    Section("Diario") {
        if (items.isEmpty()) Hint("Ancora vuoto.")
        items.take(200).forEach {
            Column(Modifier.padding(vertical = 4.dp)) {
                Text(it.title + if (it.seconds > 0) "  ${dateText(it.seconds)}" else "", style = MaterialTheme.typography.titleSmall)
                Hint(it.text)
            }
        }
        if (items.size > 200) Hint("Mostrati i 200 piu' recenti di ${items.size}. L'esportazione li contiene tutti.")
        if (view.unknown > 0) Hint("${view.unknown} righe di un tipo che questa versione non conosce: sono conservate.")
    }
}

private fun place(known: Boolean) = if (known) ", con posizione" else ""

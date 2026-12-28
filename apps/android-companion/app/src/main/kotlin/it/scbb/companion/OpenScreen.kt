package it.scbb.companion

import androidx.activity.compose.BackHandler
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts.OpenDocument
import androidx.activity.result.contract.ActivityResultContracts.OpenMultipleDocuments
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.selection.toggleable
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Checkbox
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.input.PasswordVisualTransformation
import androidx.compose.ui.text.input.VisualTransformation
import androidx.compose.ui.unit.dp
import scbb.companion.core.RecoveryCode

private val ANY = arrayOf("*/*") // Android non conosce i file .dia

@Composable
fun OpenScreen(model: CompanionModel) {
    var camera by rememberSaveable { mutableStateOf(false) }
    var licences by rememberSaveable { mutableStateOf(false) }
    Surface(Modifier.fillMaxSize()) {
        when {
            camera -> QrCamera({ if (model.scanned(it)) camera = false }, model.codeStatus) { camera = false }
            licences -> Licences { licences = false }
            else -> OpenForm(model, { camera = true }, { licences = true })
        }
    }
}

@Composable
private fun OpenForm(model: CompanionModel, onCamera: () -> Unit, onLicences: () -> Unit) {
    val pickDiary = rememberLauncherForActivityResult(OpenDocument()) { uri -> uri?.let { model.diaryFile = model.picked(it) } }
    val pickPhoto = rememberLauncherForActivityResult(OpenDocument()) { uri -> uri?.let(model::readPhoto) }
    val pickFixes = rememberLauncherForActivityResult(OpenMultipleDocuments()) { uris -> if (uris.isNotEmpty()) model.fixFiles = uris.map(model::picked) }
    val pickEnergy = rememberLauncherForActivityResult(OpenMultipleDocuments()) { uris -> if (uris.isNotEmpty()) model.energyFiles = uris.map(model::picked) }
    var hidden by remember { mutableStateOf(false) }

    Column(
        Modifier.fillMaxSize().safeDrawingPadding().imePadding().verticalScroll(rememberScrollState()).padding(16.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        Text("SCBB Companion", style = MaterialTheme.typography.headlineSmall)
        Hint("Legge il diario cifrato del tuo Smart Camper Black Box. Tutto resta sul telefono: l'app non può usare Internet.")
        Banner("Versione di prova: usala per ora solo con diari di prova.")

        Section("1. Il diario") {
            Text(model.diaryFile?.let { "Scelto: ${it.name}" } ?: "È il file .dia nella cartella scbb della microSD, o una copia .scbb. L'app lo legge soltanto.")
            BigButton("Scegli il file .dia", enabled = !model.busy) { pickDiary.launch(ANY) }
        }
        Section("2. Il codice di recupero") {
            BigButton("Inquadra il QR", enabled = !model.busy, onClick = onCamera)
            BigButton("Scegli la foto del QR", enabled = !model.busy) { pickPhoto.launch(arrayOf("image/*")) }
            model.codeStatus?.let { Text(it, color = MaterialTheme.colorScheme.tertiary) }
            // Tastiera da password: non impara le parole e non le suggerisce.
            OutlinedTextField(
                model.words, { model.words = it.take(400) }, Modifier.fillMaxWidth(), enabled = !model.busy,
                label = { Text("Oppure scrivi le 12 parole") }, supportingText = { Text(wordsStatus(model.words)) },
                visualTransformation = if (hidden) PasswordVisualTransformation() else VisualTransformation.None,
                keyboardOptions = KeyboardOptions(autoCorrectEnabled = false, keyboardType = KeyboardType.Password),
            )
            Row(
                Modifier.fillMaxWidth().toggleable(hidden, role = Role.Checkbox) { hidden = it }, verticalAlignment = Alignment.CenterVertically,
            ) {
                Checkbox(hidden, null, Modifier.padding(end = 8.dp))
                Text("Nascondi le parole")
            }
            Hint("Il codice non viene salvato né inviato: l'app lo dimentica appena il diario si apre.")
        }
        Section("3. Correzioni, se ne hai") {
            if (model.fixFiles.isNotEmpty()) Text("Scelti: " + model.fixFiles.joinToString { it.name })
            Hint("Quelle fatte su questo telefono si ritrovano da sole. Un file .scbc serve se arrivi da un altro dispositivo o hai reinstallato l'app.")
            BigButton("Scegli file di correzioni", enabled = !model.busy) { pickFixes.launch(ANY) }
        }
        Section("4. Registro energia, se vuoi") {
            if (model.energyFiles.isNotEmpty()) Text("Scelti: " + model.energyFiles.joinToString { it.name })
            Hint("I file .ene accanto al diario. Qui si aggiungono alla copia completa; i grafici per ora sono nell'app web.")
            BigButton("Scegli i file .ene", enabled = !model.busy) { pickEnergy.launch(ANY) }
        }
        model.error?.let { Banner(it, error = true) }
        if (model.busy) LinearProgressIndicator({ model.progress }, Modifier.fillMaxWidth())
        BigButton(if (model.busy) "Attendi…" else "Apri il diario", primary = true, enabled = !model.busy, onClick = model::open)
        Hint("Ideato e creato da Emanuele Tarchi. Software libero, GPL-3.0-or-later, senza garanzia.")
        TextButton(onLicences) { Text("Licenze e componenti") }
    }
}

private fun wordsStatus(typed: String): String {
    val count = RecoveryCode.split(typed).size
    val wrong = RecoveryCode.firstWrongWord(typed)
    return when {
        count == 0 -> "Separate da spazi, nell'ordine"
        wrong != null -> "La parola $wrong non è nell'elenco: ricontrollala."
        else -> "$count di 12 parole"
    }
}

@Composable
private fun Licences(onClose: () -> Unit) {
    BackHandler(onBack = onClose)
    val lines = remember {
        listOf("componenti", "Apache-2.0", "GPL-3.0").flatMap { name ->
            RecoveryCode::class.java.getResourceAsStream("/scbb/companion/core/$name.txt")!!.bufferedReader().readLines() + listOf("", "")
        }
    }
    Column(Modifier.fillMaxSize().safeDrawingPadding().padding(16.dp)) {
        TextButton(onClose) { Text("Indietro") }
        LazyColumn { items(lines) { Text(it, style = MaterialTheme.typography.bodySmall, fontFamily = FontFamily.Monospace) } }
    }
}

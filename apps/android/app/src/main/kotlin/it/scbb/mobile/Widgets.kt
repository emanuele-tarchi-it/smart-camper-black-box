package it.scbb.mobile

import android.os.SystemClock
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.State
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.produceState
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.delay
import java.time.Instant
import java.time.ZoneId
import java.time.format.DateTimeFormatter

@Composable
fun Page(content: @Composable ColumnScope.() -> Unit) = Column(
    Modifier.fillMaxSize().imePadding().verticalScroll(rememberScrollState()).padding(horizontal = 16.dp, vertical = 8.dp),
    verticalArrangement = Arrangement.spacedBy(12.dp),
) {
    Node.storageProblem?.let { Banner(it, error = true) }
    content()
}

@Composable
fun Section(title: String? = null, content: @Composable ColumnScope.() -> Unit) = Card(
    Modifier.fillMaxWidth(), colors = CardDefaults.cardColors(MaterialTheme.colorScheme.surfaceContainer),
) {
    Column(Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
        title?.let { Text(it, style = MaterialTheme.typography.titleMedium) }
        content()
    }
}

@Composable
fun Banner(text: String, error: Boolean = false) = Card(
    Modifier.fillMaxWidth(),
    colors = CardDefaults.cardColors(if (error) Color(0xFF5C1512) else Color(0xFF4A3208), if (error) Color(0xFFFFE3E0) else Color(0xFFFFE7C2)),
) { Text(text, Modifier.padding(16.dp)) }

@Composable
fun Line(label: String, value: String, color: Color = Color.Unspecified) = Row(
    Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(12.dp), verticalAlignment = Alignment.CenterVertically,
) {
    Text(label, Modifier.weight(1f), color = MaterialTheme.colorScheme.onSurfaceVariant)
    Text(value, color = color, textAlign = TextAlign.End, style = MaterialTheme.typography.titleMedium)
}

@Composable
fun Hint(text: String) = Text(text, style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)

@Composable
fun BigButton(text: String, modifier: Modifier = Modifier, primary: Boolean = false, enabled: Boolean = true, onClick: () -> Unit) = Button(
    onClick, modifier.fillMaxWidth().heightIn(min = 60.dp), enabled = enabled,
    colors = if (primary) ButtonDefaults.buttonColors(MaterialTheme.colorScheme.primaryContainer, MaterialTheme.colorScheme.onPrimaryContainer)
    else ButtonDefaults.buttonColors(MaterialTheme.colorScheme.secondaryContainer, MaterialTheme.colorScheme.onSecondaryContainer),
) { Text(text, style = MaterialTheme.typography.titleMedium, textAlign = TextAlign.Center) }

@Composable
fun Confirm(title: String, text: String, yes: String, onYes: () -> Unit, onClose: () -> Unit) = AlertDialog(
    onDismissRequest = onClose,
    title = { Text(title) },
    text = { Text(text, Modifier.verticalScroll(rememberScrollState())) },
    confirmButton = { TextButton({ onClose(); onYes() }) { Text(yes) } },
    dismissButton = { TextButton(onClose) { Text("Annulla") } },
)

@Composable
fun NumberField(label: String, value: String, decimals: Boolean = false, onChange: (String) -> Unit) = OutlinedTextField(
    value, { text -> onChange(text.filter { it.isDigit() || (decimals && it in ",.") }.take(10)) },
    Modifier.fillMaxWidth(), label = { Text(label) }, singleLine = true,
    keyboardOptions = KeyboardOptions(keyboardType = if (decimals) KeyboardType.Decimal else KeyboardType.Number),
)

/** Virgola o punto vanno bene; due separatori non si interpretano, si rifiutano. */
fun String.toDecimal(): Double? = replace(',', '.').toDoubleOrNull()

/** Tempo monotono aggiornato ogni secondo, per l'eta' dei dati. */
@Composable
fun ticking(): State<Long> = produceState(SystemClock.elapsedRealtime()) {
    while (true) {
        value = SystemClock.elapsedRealtime()
        delay(500)
    }
}

/** Chiede i permessi solo quando servono, dopo averne spiegato il motivo. */
class Asker(val ask: (names: Array<String>, title: String, why: String, granted: () -> Boolean, then: () -> Unit) -> Unit)

@Composable
fun rememberAsker(): Asker {
    val context = LocalContext.current
    var pending by remember { mutableStateOf<Request?>(null) }
    var running by remember { mutableStateOf<Request?>(null) }
    var refused by remember { mutableStateOf(false) }
    val launcher = rememberLauncherForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) {
        val request = running
        running = null
        if (request != null) if (request.granted()) request.then() else refused = true
    }
    pending?.let { request ->
        Confirm(request.title, request.why, "Continua", { running = request; launcher.launch(request.names) }) { pending = null }
    }
    if (refused) Confirm(
        "Permesso non concesso", "Senza questo permesso la funzione non puo' partire. Se Android non lo chiede piu', aprilo dalle impostazioni dell'app.",
        "Impostazioni", { SystemPages.app(context) },
    ) { refused = false }
    return remember { Asker { names, title, why, granted, then -> if (granted()) then() else pending = Request(names, title, why, granted, then) } }
}

private class Request(val names: Array<String>, val title: String, val why: String, val granted: () -> Boolean, val then: () -> Unit)

private val DATE = DateTimeFormatter.ofPattern("dd/MM/yyyy HH:mm")
fun dateText(seconds: Long): String = if (seconds <= 0) "ora sconosciuta" else DATE.withZone(ZoneId.systemDefault()).format(Instant.ofEpochSecond(seconds))
fun minutesText(minutes: Long) = if (minutes < 60) "$minutes min" else "${minutes / 60} h ${minutes % 60} min"
fun kmText(metres: Double) = "%.1f km".it(metres / 1000)
fun ageText(ms: Long) = if (ms < 60_000) "${ms / 1000} s" else minutesText(ms / 60_000)

/** L'app e' in italiano anche se il telefono e' impostato in un'altra lingua. */
fun String.it(vararg values: Any?): String = format(java.util.Locale.ITALY, *values)

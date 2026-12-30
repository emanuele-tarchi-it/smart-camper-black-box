package it.scbb.companion

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import scbb.companion.core.Moment
import java.math.BigDecimal
import java.text.NumberFormat
import java.time.Instant
import java.time.ZoneId
import java.time.format.DateTimeFormatter
import java.util.Locale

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
fun Banner(text: String, error: Boolean = false, action: String? = null, onAction: () -> Unit = {}) = Card(
    Modifier.fillMaxWidth(),
    colors = CardDefaults.cardColors(if (error) Color(0xFF5C1512) else Color(0xFF4A3208), if (error) Color(0xFFFFE3E0) else Color(0xFFFFE7C2)),
) {
    Column(Modifier.padding(16.dp)) {
        Text(text)
        action?.let { TextButton(onAction) { Text(it, color = Color.White) } }
    }
}

@Composable
fun Line(label: String, value: String?) {
    if (value == null) return
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
        Text(label, Modifier.weight(0.38f), color = MaterialTheme.colorScheme.onSurfaceVariant)
        Text(value, Modifier.weight(0.62f), textAlign = TextAlign.End)
    }
}

@Composable
fun Hint(text: String) = Text(text, style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)

@Composable
fun BigButton(text: String, primary: Boolean = false, enabled: Boolean = true, onClick: () -> Unit) = Button(
    onClick, Modifier.fillMaxWidth().heightIn(min = 56.dp), enabled = enabled,
    colors = if (primary) ButtonDefaults.buttonColors(MaterialTheme.colorScheme.primaryContainer, MaterialTheme.colorScheme.onPrimaryContainer)
    else ButtonDefaults.buttonColors(MaterialTheme.colorScheme.secondaryContainer, MaterialTheme.colorScheme.onSecondaryContainer),
) { Text(text, style = MaterialTheme.typography.titleMedium, textAlign = TextAlign.Center) }

@Composable
fun Confirm(title: String, text: String, yes: String, onYes: () -> Unit, onClose: () -> Unit) = AlertDialog(
    onDismissRequest = onClose,
    title = { Text(title) },
    text = { Text(text) },
    confirmButton = { TextButton({ onClose(); onYes() }) { Text(yes) } },
    dismissButton = { TextButton(onClose) { Text("Annulla") } },
)

// L'app e' in italiano, con l'ora italiana, anche se il telefono e' impostato diversamente: come il M5Stack.
private val WHEN = DateTimeFormatter.ofPattern("EEE d MMM yyyy, HH:mm", Locale.ITALY).withZone(ZoneId.of("Europe/Rome"))

fun Moment.time(): String = if (utc > 0) WHEN.format(Instant.ofEpochSecond(utc)) else "ora non nota"
fun Moment.place(): String = listOfNotNull(place, position?.let { "%.5f, %.5f".format(Locale.ROOT, it.latE7 / 1e7, it.lonE7 / 1e7) })
    .joinToString(" · ").ifEmpty { "luogo non noto" }

/** [value] diviso per 10^[scale], con [digits] decimali. */
fun number(value: Long, scale: Int = 0, digits: Int = scale): String = NumberFormat.getNumberInstance(Locale.ITALY).apply {
    minimumFractionDigits = digits
    maximumFractionDigits = digits
}.format(BigDecimal.valueOf(value, scale))

fun plural(n: Number, one: String, many: String) = "${number(n.toLong())} ${if (n.toLong() == 1L) one else many}"

fun duration(minutes: Long): String {
    val days = minutes / 1440
    val hours = minutes % 1440 / 60
    return when {
        days > 0 -> plural(days, "giorno", "giorni") + if (hours > 0) " e $hours h" else ""
        hours > 0 -> "$hours h ${minutes % 60} min"
        else -> "$minutes min"
    }
}

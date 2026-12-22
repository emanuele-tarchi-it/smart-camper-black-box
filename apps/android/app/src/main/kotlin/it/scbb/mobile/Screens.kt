package it.scbb.mobile

import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.FilterChip
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.RadioButton
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.unit.dp
import scbb.core.BatteryReading
import scbb.core.BmsStatus
import scbb.core.EnergyTotals
import scbb.core.PositionPolicy
import scbb.core.Refuel
import scbb.core.RefuelData
import scbb.core.shownStatus

private val Good = Color(0xFF7FD99A)
private val Warn = Color(0xFFFFB45C)

// --- Prima apertura e privacy -----------------------------------------------------------

@Composable
fun Introduction() = Surface(color = MaterialTheme.colorScheme.background) {
    Column(Modifier.safeDrawingPadding()) {
        Page {
            Text("SCBB Mobile", style = MaterialTheme.typography.headlineMedium)
            Text("Il computer di bordo del camper, sul telefono. Bozza di prova: non è un apparecchio di sicurezza.")
            PolicyChoice()
            Hint("Nessun account, nessuna rete. I dati restano su questo telefono finché non li esporti tu.")
            BigButton("Ho capito, inizia", primary = true) { Node.finishIntroduction() }
        }
    }
}

@Composable
private fun PolicyChoice() {
    var askClear by remember { mutableStateOf(false) }
    Section("Dove ti fermi: come salvarlo") {
        PolicyRow(PositionPolicy.Encrypted, "Cifrato (consigliato)", "Posizioni e note sono cifrate nel telefono.") { Node.choosePolicy(it) }
        PolicyRow(PositionPolicy.None, "Non salvare coordinate", "Restano chilometri, date e durata delle soste.") { Node.choosePolicy(it) }
        PolicyRow(PositionPolicy.Clear, "In chiaro", "Solo per prove: chi legge i file vede dove dormi e quando sei via.") { askClear = true }
        Hint("Vale da adesso in poi: i dati già salvati non cambiano.")
    }
    if (askClear) Confirm(
        "Salvare le posizioni in chiaro?",
        "Chi riesce a leggere la memoria del telefono vedra' dove sei stato, quando e le tue note. Le copie già fatte non si possono richiamare.",
        "Salva in chiaro", { Node.choosePolicy(PositionPolicy.Clear) },
    ) { askClear = false }
}

@Composable
private fun PolicyRow(value: PositionPolicy, title: String, text: String, choose: (PositionPolicy) -> Unit) = Row(
    Modifier.fillMaxWidth().selectable(Node.policy == value, role = Role.RadioButton) { choose(value) }.padding(vertical = 4.dp),
    verticalAlignment = Alignment.CenterVertically,
) {
    RadioButton(Node.policy == value, null, Modifier.padding(end = 12.dp))
    Column { Text(title); Hint(text) }
}

@Composable
fun PrivacyScreen() = Page {
    val context = LocalContext.current
    var delete by remember { mutableStateOf(false) }
    var copied by remember { mutableStateOf(false) }
    var result by remember { mutableStateOf<String?>(null) }
    result?.let { Banner(it) }
    Section("Rete") { Text("Nessun account, nessuna telemetria. L'app non chiede il permesso Internet, quindi non può inviare dati.") }
    PolicyChoice()
    Section("Permessi: a che cosa servono") {
        Text("Bluetooth: trovare il BMS e leggerlo. Non può modificarlo.")
        Text("Posizione: contare i chilometri e segnare le soste, solo durante un viaggio che avvii tu. Fino ad Android 11 serve anche per cercare il BMS.")
        Text("Notifiche: mostrare che la registrazione è attiva e poterla fermare.")
        Text("Batteria del telefono: alcuni modelli chiudono le app a schermo spento. Se succede, escludi SCBB dal risparmio energetico.")
        Row {
            TextButton({ SystemPages.app(context) }) { Text("Permessi") }
            TextButton({ SystemPages.battery(context) }) { Text("Risparmio energetico") }
        }
    }
    Section("Log diagnostico") {
        Hint("Non contiene indirizzi Bluetooth, nomi di altri apparecchi o coordinate. Resta in memoria finché l'app è aperta.")
        BigButton(if (copied) "Copiato" else "Copia il log") { SystemPages.copy(context, Node.logText()); copied = true }
    }
    Section("Cancella") {
        Hint("Elimina diario, energia, impostazioni e la chiave di cifratura. I file che hai già esportato restano dove sono.")
        BigButton("Cancella tutti i dati") { delete = true }
    }
    if (delete) Confirm(
        "Cancellare tutto?",
        "Viaggi, soste, rifornimenti ed energia di questo telefono. Non si può annullare. Se ti servono, esportali prima.",
        "Cancella tutto", { Node.deleteEverything { ok -> if (!ok) result = "Alcuni file non si sono cancellati. Riprova, o disinstalla l'app." } },
    ) { delete = false }
}

// --- Stato ------------------------------------------------------------------------------

@Composable
fun HomeScreen(go: (Screen) -> Unit) = Page {
    val now by ticking()
    val asker = rememberAsker()
    var saved by remember { mutableStateOf<String?>(null) }
    val status = shownStatus(Node.bms.status, Node.bms.batteryAtMs?.let { now - it })
    Image(
        painterResource(R.drawable.logo), "Logo SCBB: un camper", contentScale = ContentScale.Fit,
        modifier = Modifier.fillMaxWidth().clip(RoundedCornerShape(16.dp)).background(Color.White).height(120.dp).padding(8.dp),
    )
    InterruptedTrip()
    saved?.let { Banner(it) }
    Section {
        Line("BMS", status.label, statusColor(status))
        Node.bms.battery?.takeIf { status == BmsStatus.Connected }?.let { Line("Batteria", "${it.soc}%") }
        Line("GPS", Node.gps.label, if (Node.gps == GpsState.Active) Good else Color.Unspecified)
        if (Node.recording) Line("Viaggio", kmText(Node.tripMetres))
        if (Node.view.pending.isNotEmpty()) Line("Rifornimenti da completare", "${Node.view.pending.size}", Warn)
    }
    BigButton(if (Node.bms.active) "Vedi batteria" else "Collega BMS") { go(Screen.Battery) }
    if (Node.recording) BigButton("Ferma viaggio", primary = true) { Node.stopTrip() }
    else if (!Node.interrupted) BigButton("Avvia viaggio", primary = true) { startTrip(asker) }
    BigButton("Ho fatto rifornimento") { saved = refuelMessage(Node.refuel()) }
    BigButton("Esporta .scbb") { go(Screen.Diary) }
}

private fun statusColor(status: BmsStatus) = when (status) {
    BmsStatus.Connected -> Good
    BmsStatus.Stale, BmsStatus.Retrying -> Warn
    else -> Color.Unspecified
}

private fun refuelMessage(id: String?): String? = id?.let {
    "Rifornimento salvato, da completare" + if (Node.view.refuels.last { r -> r.id == it }.at.point == null) " (senza posizione)." else "."
}

@Composable
private fun InterruptedTrip() {
    if (!Node.interrupted) return
    val asker = rememberAsker()
    Banner("La registrazione del viaggio si è interrotta: Android ha chiuso l'app o il telefono si è spento. I chilometri fatti nel frattempo non sono contati.")
    BigButton("Riprendi viaggio", primary = true) { startTrip(asker) }
    BigButton("Termina viaggio") { Node.stopTrip() }
}

private fun startTrip(asker: Asker) {
    val context = Node.appContext
    asker.ask(
        Permissions.LOCATION + Permissions.NOTIFICATIONS, "Posizione durante il viaggio",
        "Serve per contare i chilometri e segnare le soste. Scegli \"Mentre usi l'app\" e posizione esatta: il GPS si accende solo adesso e si spegne quando fermi il viaggio.",
        { Permissions.location(context) },
    ) { Node.startTrip() }
}

// --- Batteria ---------------------------------------------------------------------------

@Composable
fun BatteryScreen() = Page {
    val context = LocalContext.current
    val now by ticking()
    val asker = rememberAsker()
    val bms = Node.bms
    val age = bms.batteryAtMs?.let { now - it }
    val status = shownStatus(if (bms.scanning) BmsStatus.Searching else bms.status, age)
    var showAll by rememberSaveable { mutableStateOf(false) }

    Section {
        Line("Stato", status.label, statusColor(status))
        bms.message?.let { Text(it, color = Warn) }
        Hint("Sola lettura: l'app non può cambiare nulla nel BMS.")
    }
    bms.battery?.let { Reading(it, fresh = status == BmsStatus.Connected, age = age ?: 0, now = now) }

    if (bms.active) {
        BigButton("Scollega BMS") { Node.disconnectBms() }
    } else {
        fun withBluetooth(action: () -> Unit) = asker.ask(
            Permissions.BLUETOOTH, "Bluetooth", "Serve per trovare il BMS della batteria e leggerlo.", { Permissions.bluetooth(context) }, action,
        )
        Node.savedAddress?.let { address -> BigButton("Collega l'ultimo BMS", primary = true) { withBluetooth { Node.connectBms(address) } } }
        BigButton(if (bms.scanning) "Ricerca in corso..." else "Cerca BMS", enabled = !bms.scanning) { withBluetooth { bms.startScan() } }
        if (bms.found.isNotEmpty() || bms.scanning) Section("Scegli il BMS") {
            val shown = bms.found.filter { it.likelyBms || showAll }.sortedByDescending { it.rssi }
            if (shown.isEmpty()) Hint("Nessun BMS JBD riconosciuto finora. Chiudi l'app originale della batteria: il BMS accetta un collegamento alla volta.")
            shown.forEach { device ->
                Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                    Column(Modifier.weight(1f)) {
                        Text(device.name ?: "Senza nome")
                        Hint("...${device.address.takeLast(5)}, segnale ${device.rssi} dBm" + if (device.likelyBms) ", servizio JBD" else "")
                    }
                    TextButton({ Node.connectBms(device.address) }) { Text("Collega") }
                }
            }
            FilterChip(showAll, { showAll = !showAll }, { Text("Mostra tutti gli apparecchi vicini") })
        }
    }
    LastDay()
}

@Composable
private fun Reading(r: BatteryReading, fresh: Boolean, age: Long, now: Long) {
    val color = if (fresh) Color.Unspecified else MaterialTheme.colorScheme.outline
    if (!fresh) Banner("Dati vecchi di ${ageText(age)}: non descrivono la batteria adesso.")
    if (fresh) r.warnings().forEach { Banner(it, error = true) }
    Section {
        Text("${r.soc}%", style = MaterialTheme.typography.displayLarge, color = color)
        LinearProgressIndicator({ r.soc / 100f }, Modifier.fillMaxWidth())
        Line("Capacità", "%.1f di %.0f Ah".it(r.remainingAh, r.nominalAh), color)
        Line(
            when (r.flow()) { BatteryReading.Flow.Charging -> "In carica"; BatteryReading.Flow.Discharging -> "In uso"; BatteryReading.Flow.Idle -> "A riposo" },
            "%.0f W".it(Math.abs(r.watts)), color,
        )
        Line("Corrente", "%+.2f A".it(r.amps), color)
        Line("Tensione", "%.2f V".it(r.volts), color)
        Line("Temperatura", r.temperatures.joinToString("  ") { "%.1f".it(it) }.ifEmpty { "--" } + " °C", color)
        Line("Età dei dati", ageText(age), color)
    }
    val cells = Node.bms.cells ?: return
    val cellsAge = now - (Node.bms.cellsAtMs ?: 0)
    val cellColor = if (cellsAge < 10_000) Color.Unspecified else MaterialTheme.colorScheme.outline
    Section("Celle") {
        Line("Minima", "${cells.min} mV", cellColor)
        Line("Massima", "${cells.max} mV", cellColor)
        Line("Differenza", "${cells.delta} mV", cellColor)
        Hint(cells.millivolts.mapIndexed { i, mv -> "${i + 1}: $mv" }.joinToString("   ") + if (cellsAge < 10_000) "" else "  (vecchie di ${ageText(cellsAge)})")
    }
}

@Composable
private fun LastDay() {
    var totals by remember { mutableStateOf<EnergyTotals?>(null) }
    LaunchedEffect(Unit) { Node.energyLastDay { totals = it } }
    val t = totals ?: return
    Section("Energia, ultime 24 ore") {
        if (t.seconds == 0L) return@Section Hint("Nessun dato registrato. Si registra mentre il BMS è collegato.")
        Line("Entrata", "%.0f Wh".it(t.whIn))
        Line("Uscita", "%.0f Wh".it(t.whOut))
        Hint("Solo nei ${minutesText(t.seconds / 60)} registrati, dati presenti al ${t.coverage}%. Il resto della giornata non è stimato.")
    }
}

// --- Viaggio ----------------------------------------------------------------------------

@Composable
fun TripScreen() = Page {
    val asker = rememberAsker()
    val view = Node.view
    InterruptedTrip()
    if (Node.recording) {
        Section {
            Text(kmText(Node.tripMetres), style = MaterialTheme.typography.displayMedium)
            Line("GPS", Node.gps.label, if (Node.gps == GpsState.Active) Good else Warn)
            Node.accuracy?.let { Line("Precisione", "%.0f m".it(it)) }
            Node.speedKmh?.let { Line("Velocità", "%.0f km/h".it(it)) }
            view.openTrip?.let { Line("Partenza", dateText(it.start.seconds)) }
            view.openStop?.let { Line("Sosta candidata dalle", dateText(it.at.seconds)) }
            if (Node.gps == GpsState.Waiting) Hint("All'aperto può servire qualche minuto. Se non arriva, controlla che la Posizione del telefono sia attiva.")
            if (Node.bridgedMetres > 0) Hint("Di cui ${kmText(Node.bridgedMetres)} in linea retta, dove mancava il segnale.")
        }
        BigButton("Ferma viaggio", primary = true) { Node.stopTrip() }
    } else if (!Node.interrupted) {
        Hint("Il viaggio si avvia e si ferma a mano. Dopo 5 minuti da fermo l'app segna una sosta. Con lo schermo spento resta una notifica visibile.")
        BigButton("Avvia viaggio", primary = true) { startTrip(asker) }
    }
    OdometerSection()
    Hint("Imposta tutto prima di partire. L'app non va usata mentre guidi.")
}

@Composable
private fun OdometerSection() = Section("Chilometri del camper") {
    var text by rememberSaveable { mutableStateOf("") }
    val km = Node.odometer.km
    Line(if (km == null) "Non impostati" else "Stima", km?.let { "%,d km".it(it) } ?: "--")
    Hint(if (km == null) "Inserisci i chilometri letti sul cruscotto." else "Ultimo valore inserito più i viaggi registrati. Se guidi senza registrare, correggilo.")
    NumberField("Chilometri sul cruscotto", text) { text = it }
    val value = text.toLongOrNull()?.takeIf { it in 1..2_000_000 }
    BigButton(if (km == null) "Imposta" else "Correggi", enabled = value != null) { value?.let(Node::correctOdometer); text = "" }
}

// --- Rifornimenti -----------------------------------------------------------------------

@Composable
fun FuelScreen() = Page {
    var editing by rememberSaveable { mutableStateOf<String?>(null) }
    var message by remember { mutableStateOf<String?>(null) }
    val refuels = Node.view.refuels
    BigButton("Ho fatto rifornimento", primary = true) { message = refuelMessage(Node.refuel()) }
    message?.let { Banner(it) }
    val pending = refuels.filter { it.pending }.reversed()
    if (pending.isNotEmpty()) Text("Da completare", style = MaterialTheme.typography.titleLarge)
    pending.forEach { RefuelCard(it) { editing = it.id } }
    val complete = refuels.filter { !it.pending }.reversed()
    if (complete.isNotEmpty()) Text("Completi", style = MaterialTheme.typography.titleLarge)
    complete.forEach { RefuelCard(it) { editing = it.id } }
    if (refuels.isEmpty()) Hint("Premi il pulsante quando hai finito al distributore. Litri, costo e chilometri si possono aggiungere dopo, con calma.")
    refuels.firstOrNull { it.id == editing }?.let { RefuelEditor(it) { editing = null } }
}

@Composable
private fun RefuelCard(refuel: Refuel, edit: () -> Unit) = Section {
    val d = refuel.data
    Text(dateText(refuel.at.seconds), style = MaterialTheme.typography.titleMedium)
    refuel.at.odometerKm?.let { Line("Km stimati", "%,d".it(it)) }
    Line("Litri", d.litres?.let { "%.2f".it(it) } ?: "--")
    Line("Costo", d.cost?.let { "%.2f €".it(it) } ?: "--")
    Line("Km reali", d.odometerKm?.let { "%,d".it(it) } ?: "--")
    Line("Pieno", d.full?.let { if (it) "sì" else "no" } ?: "--")
    d.pricePerLitre?.let { Line("Prezzo", "%.3f €/l".it(it)) }
    if (!refuel.pending) {
        val stats = Node.view.fuelStats(refuel.id)
        if (stats != null) {
            Line("Consumo", "%.1f l/100 km".it(stats.litresPer100Km))
            Line("Costo al km", "%.2f €".it(stats.costPerKm))
            Hint("Su ${stats.km} km, da pieno a pieno.")
        } else if (d.full == true) {
            Hint("Consumo non calcolabile: serve un pieno precedente completo, senza rifornimenti incompleti in mezzo.")
        }
    }
    TextButton(edit) { Text(if (refuel.pending) "Completa" else "Correggi") }
}

@Composable
private fun RefuelEditor(refuel: Refuel, close: () -> Unit) {
    val d = refuel.data
    fun show(value: Double?) = value?.let { java.math.BigDecimal(it.toString()).stripTrailingZeros().toPlainString().replace('.', ',') } ?: ""
    var litres by rememberSaveable(refuel.id) { mutableStateOf(show(d.litres)) }
    var cost by rememberSaveable(refuel.id) { mutableStateOf(show(d.cost)) }
    var km by rememberSaveable(refuel.id) { mutableStateOf(d.odometerKm?.toString() ?: "") }
    var full by rememberSaveable(refuel.id) { mutableStateOf(d.full) }
    var problem by remember { mutableStateOf<String?>(null) }
    androidx.compose.material3.AlertDialog(
        onDismissRequest = close,
        title = { Text("Rifornimento") },
        text = {
            Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                NumberField("Litri", litres, decimals = true) { litres = it }
                NumberField("Costo in euro", cost, decimals = true) { cost = it }
                NumberField("Km letti sul cruscotto", km) { km = it }
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    FilterChip(full == true, { full = true }, { Text("Pieno") })
                    FilterChip(full == false, { full = false }, { Text("Parziale") })
                }
                Hint(problem ?: "Puoi salvare anche solo una parte. La stima dei chilometri non sostituisce quelli reali.")
            }
        },
        confirmButton = {
            TextButton({
                val badNumber = (litres.isNotBlank() && litres.toDecimal() == null) || (cost.isNotBlank() && cost.toDecimal() == null)
                val data = RefuelData(litres.toDecimal(), cost.toDecimal(), km.toLongOrNull(), full)
                problem = if (badNumber) "Numero non valido" else data.problem()
                if (problem == null) {
                    if (data == RefuelData() || data == d || Node.completeRefuel(refuel.id, data)) close() else problem = "Non salvato, riprova"
                }
            }) { Text("Salva") }
        },
        dismissButton = { TextButton(close) { Text("Annulla") } },
    )
}

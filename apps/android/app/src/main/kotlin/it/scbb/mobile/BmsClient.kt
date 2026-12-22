package it.scbb.mobile

import android.annotation.SuppressLint
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothGatt
import android.bluetooth.BluetoothGattCallback
import android.bluetooth.BluetoothGattCharacteristic
import android.bluetooth.BluetoothGattDescriptor
import android.bluetooth.BluetoothManager
import android.bluetooth.BluetoothProfile
import android.bluetooth.BluetoothStatusCodes
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanResult
import android.bluetooth.le.ScanSettings
import android.content.Context
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.os.ParcelUuid
import android.os.SystemClock
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import scbb.core.Backoff
import scbb.core.BatteryReading
import scbb.core.BmsStatus
import scbb.core.CellReading
import scbb.core.JbdAssembler
import scbb.core.JbdDecoder
import scbb.core.JbdRequest
import scbb.core.JbdUuid
import scbb.core.PollScheduler
import java.util.UUID

/** Un apparecchio Bluetooth visto nella ricerca. Nome e indirizzo non vanno mai nel log. */
data class FoundDevice(val address: String, val name: String?, val rssi: Int, val likelyBms: Boolean)

/**
 * Collegamento al BMS JBD, in sola lettura. L'unica scrittura verso il BMS e'
 * send(), che accetta solo le due richieste di JbdRequest.
 * Tutto lo stato vive sul thread principale; le risposte Bluetooth ci arrivano con post().
 */
@SuppressLint("MissingPermission") // ogni ingresso controlla Permissions.bluetooth()
class BmsClient(
    private val context: Context,
    private val log: (String) -> Unit,
    private val onReading: (BatteryReading, CellReading?) -> Unit,
) {
    private val main = Handler(Looper.getMainLooper())
    private val adapter get() = context.getSystemService(BluetoothManager::class.java)?.adapter

    var status by mutableStateOf(BmsStatus.NotConnected); private set
    var battery by mutableStateOf<BatteryReading?>(null); private set
    var cells by mutableStateOf<CellReading?>(null); private set
    var batteryAtMs by mutableStateOf<Long?>(null); private set
    var cellsAtMs by mutableStateOf<Long?>(null); private set
    var scanning by mutableStateOf(false); private set
    /** Spiegazione per la persona, null se va tutto bene. */
    var message by mutableStateOf<String?>(null); private set
    val found = mutableStateListOf<FoundDevice>()

    private var target: String? = null
    val active get() = target != null

    private var gatt: BluetoothGatt? = null
    private var writer: BluetoothGattCharacteristic? = null
    private val assembler = JbdAssembler()
    private val scheduler = PollScheduler()
    private val backoff = Backoff()

    // --- Ricerca --------------------------------------------------------------------

    fun startScan() {
        if (scanning || !ready()) return
        val scanner = adapter?.bluetoothLeScanner ?: return
        found.clear()
        scanning = true
        log("Ricerca avviata")
        scanner.startScan(null, ScanSettings.Builder().setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY).build(), scanCallback)
        main.postDelayed(stopScan, SCAN_MS)
    }

    val stopScan = Runnable {
        if (scanning) {
            scanning = false
            if (Permissions.bluetooth(context)) adapter?.bluetoothLeScanner?.stopScan(scanCallback)
            log("Ricerca finita: ${found.size} apparecchi, ${found.count { it.likelyBms }} con servizio JBD")
        }
    }

    private val scanCallback = object : ScanCallback() {
        override fun onScanResult(callbackType: Int, result: ScanResult) {
            main.post {
                val services = result.scanRecord?.serviceUuids.orEmpty()
                val device = FoundDevice(
                    result.device.address, result.scanRecord?.deviceName?.take(40), result.rssi,
                    ParcelUuid(UUID.fromString(JbdUuid.SERVICE)) in services,
                )
                val index = found.indexOfFirst { it.address == device.address }
                if (index >= 0) {
                    val old = found[index]
                    found[index] = device.copy(name = device.name ?: old.name, likelyBms = device.likelyBms || old.likelyBms)
                } else if (scanning && found.size < 100) {
                    found.add(device)
                }
            }
        }

        override fun onScanFailed(errorCode: Int) {
            main.post {
                scanning = false
                message = "Ricerca non riuscita (codice $errorCode). Spegni e riaccendi il Bluetooth."
                log("Ricerca fallita: codice $errorCode")
            }
        }
    }

    // --- Collegamento ---------------------------------------------------------------

    fun connect(address: String): Boolean {
        if (!ready()) return false
        stopScan.run()
        disconnect()
        target = address
        backoff.reset()
        open()
        return true
    }

    fun disconnect() {
        target = null
        main.removeCallbacks(retry)
        closeGatt()
        if (status != BmsStatus.NotConnected) log("Scollegato")
        status = BmsStatus.NotConnected
        message = null
    }

    fun forgetReadings() {
        battery = null
        cells = null
        batteryAtMs = null
        cellsAtMs = null
    }

    private fun ready(): Boolean {
        message = when {
            adapter == null -> "Questo telefono non ha il Bluetooth."
            !Permissions.bluetooth(context) -> "Manca il permesso Bluetooth."
            adapter?.isEnabled != true -> "Il Bluetooth e' spento."
            else -> null
        }
        return message == null
    }

    private val retry = Runnable { if (target != null) open() }

    private fun open() {
        val address = target ?: return
        if (!ready()) return scheduleRetry()
        status = BmsStatus.Connecting
        log("Mi collego")
        val device: BluetoothDevice = try { adapter!!.getRemoteDevice(address) } catch (_: IllegalArgumentException) { return disconnect() }
        gatt = device.connectGatt(context, false, callback, BluetoothDevice.TRANSPORT_LE)
        main.postDelayed(connectTimeout, CONNECT_MS)
    }

    private val connectTimeout = Runnable { fail("Nessuna risposta dal BMS. Se l'app del BMS e' aperta su un altro telefono, chiudila.") }

    private fun fail(why: String) {
        if (target == null) return
        message = why
        log("Collegamento perso o non riuscito, tentativo ${backoff.failures + 1}")
        closeGatt()
        scheduleRetry()
    }

    private fun scheduleRetry() {
        status = BmsStatus.Retrying
        main.removeCallbacks(retry)
        main.postDelayed(retry, backoff.nextMs())
    }

    private fun closeGatt() {
        main.removeCallbacks(connectTimeout)
        main.removeCallbacks(poll)
        val old = gatt
        gatt = null
        writer = null
        assembler.reset()
        if (old != null && Permissions.bluetooth(context)) {
            old.disconnect()
            old.close()
        }
    }

    private val callback = object : BluetoothGattCallback() {
        /** Ignora le risposte di un collegamento gia' chiuso. */
        private fun post(from: BluetoothGatt, action: () -> Unit) = main.post { if (from === gatt) action() }

        override fun onConnectionStateChange(g: BluetoothGatt, code: Int, state: Int) {
            post(g) {
                if (state == BluetoothProfile.STATE_CONNECTED && code == BluetoothGatt.GATT_SUCCESS) {
                    status = BmsStatus.WaitingData
                    if (!g.discoverServices()) fail("Servizi Bluetooth non leggibili.")
                } else if (state == BluetoothProfile.STATE_DISCONNECTED || code != BluetoothGatt.GATT_SUCCESS) {
                    log("Codice Bluetooth $code")
                    fail("Collegamento interrotto. Avvicinati alla batteria.")
                }
            }
        }

        override fun onServicesDiscovered(g: BluetoothGatt, code: Int) {
            post(g) { subscribe(g) }
        }

        override fun onDescriptorWrite(g: BluetoothGatt, descriptor: BluetoothGattDescriptor, code: Int) {
            post(g) { if (code == BluetoothGatt.GATT_SUCCESS) startPolling() else fail("Il BMS non accetta le notifiche.") }
        }

        @Deprecated("Usato fino ad Android 12")
        @Suppress("DEPRECATION")
        override fun onCharacteristicChanged(g: BluetoothGatt, c: BluetoothGattCharacteristic) {
            if (Build.VERSION.SDK_INT < 33) c.value?.copyOf()?.let { data -> post(g) { onNotification(data) } }
        }

        override fun onCharacteristicChanged(g: BluetoothGatt, c: BluetoothGattCharacteristic, value: ByteArray) {
            val data = value.copyOf()
            post(g) { onNotification(data) }
        }
    }

    private fun subscribe(g: BluetoothGatt) {
        val service = g.getService(UUID.fromString(JbdUuid.SERVICE))
        val notify = service?.getCharacteristic(UUID.fromString(JbdUuid.NOTIFY))
        val write = service?.getCharacteristic(UUID.fromString(JbdUuid.WRITE))
        val config = notify?.getDescriptor(UUID.fromString(JbdUuid.CLIENT_CONFIG))
        if (notify == null || write == null || config == null) {
            log("Servizio JBD assente")
            disconnect()
            message = "Questo apparecchio non e' un BMS JBD: manca il servizio FF00."
            return
        }
        writer = write
        g.setCharacteristicNotification(notify, true)
        // Chiede al Bluetooth di consegnare le risposte: non cambia nulla nel BMS.
        val enable = BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE
        val accepted = if (Build.VERSION.SDK_INT >= 33) {
            g.writeDescriptor(config, enable) == BluetoothStatusCodes.SUCCESS
        } else {
            @Suppress("DEPRECATION")
            run { config.value = enable; g.writeDescriptor(config) }
        }
        if (!accepted) fail("Il BMS non accetta le notifiche.")
    }

    private fun startPolling() {
        scheduler.begin(SystemClock.elapsedRealtime())
        main.removeCallbacks(poll)
        main.post(poll)
    }

    private val poll = object : Runnable {
        override fun run() {
            when (val action = scheduler.next(SystemClock.elapsedRealtime())) {
                is PollScheduler.Action.Send -> send(action.request)
                PollScheduler.Action.LinkTimeout -> return fail("Il BMS e' collegato ma non manda dati.")
                PollScheduler.Action.None -> Unit
            }
            main.postDelayed(this, 100)
        }
    }

    /** L'unico punto dell'app che scrive verso il BMS. */
    private fun send(request: JbdRequest) {
        val g = gatt ?: return
        val c = writer ?: return
        val quick = c.properties and BluetoothGattCharacteristic.PROPERTY_WRITE_NO_RESPONSE != 0
        val type = if (quick) BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE else BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT
        if (Build.VERSION.SDK_INT >= 33) {
            g.writeCharacteristic(c, request.bytes(), type)
        } else {
            @Suppress("DEPRECATION")
            run { c.writeType = type; c.value = request.bytes(); g.writeCharacteristic(c) }
        }
    }

    /** Pezzo di risposta ricevuto. internal perche' il test su emulatore ci passa frame inventati. */
    internal fun onNotification(data: ByteArray) {
        val before = assembler.problems
        val frames = assembler.push(data)
        if (assembler.problems != before) log("Dati scartati: ${assembler.lastProblem}")
        for (frame in frames) {
            val now = SystemClock.elapsedRealtime()
            JbdDecoder.battery(frame)?.let {
                if (battery == null || status != BmsStatus.Connected) log("Dati validi: ${it.cellCount} celle, ${it.temperatures.size} sensori")
                main.removeCallbacks(connectTimeout)
                battery = it
                batteryAtMs = now
                status = BmsStatus.Connected
                message = null
                backoff.reset()
                scheduler.onResponse(JbdRequest.BasicInfo, now)
                onReading(it, cells.takeIf { cellsAtMs != null && now - cellsAtMs!! < 10_000 })
            } ?: JbdDecoder.cells(frame)?.let {
                cells = it
                cellsAtMs = now
                scheduler.onResponse(JbdRequest.CellVoltages, now)
            } ?: log("Risposta non utilizzabile al comando ${frame.command}, stato ${frame.status}")
        }
    }

    private companion object {
        const val SCAN_MS = 12_000L
        const val CONNECT_MS = 20_000L
    }
}

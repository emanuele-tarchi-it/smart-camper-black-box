package it.scbb.mobile

import android.annotation.SuppressLint
import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.location.Location
import android.location.LocationListener
import android.location.LocationManager
import android.os.Build
import android.os.Handler
import android.os.IBinder
import android.os.Looper
import android.os.PowerManager
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import scbb.core.Fix
import scbb.core.GeoPoint

/**
 * Tiene vivi GPS e Bluetooth a schermo spento, sempre con una notifica visibile.
 * Se Android lo chiude non riparte da solo: riavviare il GPS di nascosto non e'
 * permesso, quindi l'app dichiara il viaggio interrotto e chiede che cosa fare.
 */
class RecorderService : Service(), LocationListener {
    private val main = Handler(Looper.getMainLooper())
    private var wake: PowerManager.WakeLock? = null
    private var listening = false

    override fun onBind(intent: Intent?): IBinder? = null

    override fun onCreate() {
        super.onCreate()
        val channel = NotificationChannel(CHANNEL, "Registrazione in corso", NotificationManager.IMPORTANCE_LOW)
        getSystemService(NotificationManager::class.java).createNotificationChannel(channel)
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        when (intent?.action) {
            ACTION_START_TRIP -> recordingTrip = true
            ACTION_STOP_TRIP -> recordingTrip = false
            ACTION_STOP_BUTTON -> {
                // Pulsante della notifica: ferma tutto cio' che e' in corso.
                if (recordingTrip) Node.stopTrip()
                recordingTrip = false
                if (Node.bms.active) Node.disconnectBms()
            }
            ACTION_STOP_ALL -> recordingTrip = false
        }
        // Android pretende startForeground anche se poi il servizio si ferma subito.
        if (!enterForeground()) {
            recordingTrip = false
            Node.trackingStopped()
            Node.note("APP", "Registrazione a schermo spento rifiutata da Android")
        }
        if (!recordingTrip && !Node.bms.active) {
            finish()
            return START_NOT_STICKY
        }
        if (recordingTrip) startGps() else stopGps()
        holdAwake()
        main.removeCallbacks(tick)
        main.post(tick)
        return START_NOT_STICKY
    }

    private fun enterForeground(): Boolean {
        var types = 0
        if (recordingTrip && Permissions.location(this)) types = types or ServiceInfo.FOREGROUND_SERVICE_TYPE_LOCATION
        if (Permissions.bluetooth(this) && (Node.bms.active || types == 0)) types = types or ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE
        if (types == 0 && Permissions.location(this)) types = ServiceInfo.FOREGROUND_SERVICE_TYPE_LOCATION
        return try {
            if (Build.VERSION.SDK_INT >= 29) startForeground(NOTIFICATION, notification(), types) else startForeground(NOTIFICATION, notification())
            true
        } catch (_: SecurityException) {
            false
        } catch (_: IllegalStateException) {
            false
        }
    }

    private fun finish() {
        stopGps()
        main.removeCallbacks(tick)
        wake?.takeIf { it.isHeld }?.release()
        wake = null
        stopForeground(STOP_FOREGROUND_REMOVE)
        stopSelf()
    }

    override fun onDestroy() {
        stopGps()
        main.removeCallbacks(tick)
        wake?.takeIf { it.isHeld }?.release()
        if (recordingTrip) {
            recordingTrip = false
            Node.trackingStopped()
        }
        super.onDestroy()
    }

    @SuppressLint("WakelockTimeout") // dura quanto la registrazione, con notifica sempre visibile
    private fun holdAwake() {
        if (wake != null) return
        wake = getSystemService(PowerManager::class.java).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "scbb:registrazione").apply {
            setReferenceCounted(false)
            acquire()
        }
    }

    private val tick = object : Runnable {
        override fun run() {
            Node.checkGps()
            getSystemService(NotificationManager::class.java).notify(NOTIFICATION, notification())
            main.postDelayed(this, 5_000)
        }
    }

    /** Nessuna posizione nella notifica: si legge anche a telefono bloccato. */
    private fun notification(): Notification {
        val parts = buildList {
            if (recordingTrip) add("Viaggio: %.1f km, %s".format(Node.tripMetres / 1000, Node.gps.label.lowercase()))
            if (Node.bms.active) add(Node.bms.battery?.let { "Batteria ${it.soc}%" } ?: Node.bms.status.label)
        }
        val open = PendingIntent.getActivity(this, 0, Intent(this, MainActivity::class.java), PendingIntent.FLAG_IMMUTABLE)
        val stop = PendingIntent.getService(this, 1, intent(this, ACTION_STOP_BUTTON), PendingIntent.FLAG_IMMUTABLE)
        val label = if (recordingTrip) "Ferma viaggio" else "Scollega BMS"
        return Notification.Builder(this, CHANNEL)
            .setSmallIcon(R.drawable.ic_notification)
            .setContentTitle("SCBB sta registrando")
            .setContentText(parts.joinToString(" - "))
            .setContentIntent(open)
            .setOngoing(true)
            .setOnlyAlertOnce(true)
            .addAction(Notification.Action.Builder(null, label, stop).build())
            .build()
    }

    // --- GPS ------------------------------------------------------------------------

    @SuppressLint("MissingPermission")
    private fun startGps() {
        if (listening) return
        if (!Permissions.location(this)) return Node.gpsLost("Permesso di posizione assente")
        val manager = getSystemService(LocationManager::class.java)
        if (!manager.allProviders.contains(LocationManager.GPS_PROVIDER)) return Node.gpsLost("GPS assente su questo telefono")
        manager.requestLocationUpdates(LocationManager.GPS_PROVIDER, 1000, 0f, this, Looper.getMainLooper())
        listening = true
    }

    private fun stopGps() {
        if (listening) getSystemService(LocationManager::class.java).removeUpdates(this)
        listening = false
    }

    override fun onLocationChanged(location: Location) {
        if (!recordingTrip || !location.hasAccuracy()) return
        Node.onFix(
            Fix(
                location.elapsedRealtimeNanos / 1_000_000, GeoPoint(location.latitude, location.longitude),
                if (location.hasSpeed()) location.speed.toDouble() else 0.0, location.accuracy.toDouble(),
            ),
        )
    }

    override fun onProviderDisabled(provider: String) = Node.gpsLost("Posizione disattivata nelle impostazioni")
    override fun onProviderEnabled(provider: String) = Unit

    @Deprecated("Serve fino ad Android 9: senza, l'app si chiude da sola")
    override fun onStatusChanged(provider: String?, status: Int, extras: android.os.Bundle?) = Unit

    companion object {
        private const val CHANNEL = "registrazione"
        private const val NOTIFICATION = 1
        private const val ACTION_START_TRIP = "start-trip"
        private const val ACTION_STOP_TRIP = "stop-trip"
        private const val ACTION_STOP_ALL = "stop-all"
        private const val ACTION_STOP_BUTTON = "stop-button"
        private const val ACTION_REFRESH = "refresh"

        var recordingTrip by mutableStateOf(false)
            private set

        private fun intent(context: Context, action: String) = Intent(context, RecorderService::class.java).setAction(action)

        fun startTrip(context: Context) {
            recordingTrip = true
            context.startForegroundService(intent(context, ACTION_START_TRIP))
        }

        fun stopTrip(context: Context) = command(context, ACTION_STOP_TRIP)
        fun stopAll(context: Context) = command(context, ACTION_STOP_ALL)

        /** Da chiamare quando il BMS si collega o si scollega. */
        fun refresh(context: Context) {
            if (Node.bms.active) context.startForegroundService(intent(context, ACTION_REFRESH)) else command(context, ACTION_REFRESH)
        }

        private fun command(context: Context, action: String) {
            if (action != ACTION_REFRESH) recordingTrip = false
            try {
                context.startService(intent(context, action))
            } catch (_: IllegalStateException) {
                // App in secondo piano e servizio gia' fermo: non c'e' nulla da fermare.
            }
        }
    }
}

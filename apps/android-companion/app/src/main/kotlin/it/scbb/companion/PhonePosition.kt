package it.scbb.companion

import android.Manifest
import android.annotation.SuppressLint
import android.content.Context
import android.content.pm.PackageManager
import android.location.Location
import android.location.LocationListener
import android.location.LocationManager
import android.os.Bundle
import android.os.Looper
import android.os.SystemClock
import kotlinx.coroutines.suspendCancellableCoroutine
import kotlinx.coroutines.withTimeoutOrNull
import scbb.companion.core.Point
import kotlin.coroutines.resume
import kotlin.math.roundToLong

class Place(val point: Point, val metres: Int)

/** Una posizione sola, quando si preme il pulsante. Niente in sottofondo, niente servizi di Google: solo il telefono. */
object PhonePosition {
    val PERMISSIONS = arrayOf(Manifest.permission.ACCESS_FINE_LOCATION, Manifest.permission.ACCESS_COARSE_LOCATION)
    private const val GOOD_METRES = 30f
    private const val WAIT_MS = 45_000L
    private const val FRESH_NS = 60_000_000_000L

    fun allowed(context: Context) = PERMISSIONS.any { context.checkSelfPermission(it) == PackageManager.PERMISSION_GRANTED }

    private fun providers(context: Context, manager: LocationManager): List<String> {
        val precise = context.checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION) == PackageManager.PERMISSION_GRANTED
        return listOfNotNull(LocationManager.GPS_PROVIDER.takeIf { precise }, LocationManager.NETWORK_PROVIDER)
            .filter { it in manager.allProviders && manager.isProviderEnabled(it) }
    }

    /** Vero se la posizione del telefono e' accesa. */
    fun ready(context: Context) = providers(context, context.getSystemService(LocationManager::class.java)).isNotEmpty()

    /** La prima posizione precisa; se non arriva in tempo, la migliore vista. null se non ne arriva nessuna. */
    suspend fun find(context: Context): Place? {
        var best: Location? = null
        withTimeoutOrNull(WAIT_MS) { listen(context) { best = it } }
        return best?.let { Place(Point((it.latitude * 1e7).roundToLong(), (it.longitude * 1e7).roundToLong()), it.accuracy.roundToLong().toInt()) }
    }

    @SuppressLint("MissingPermission") // providers() elenca solo quelli permessi
    private suspend fun listen(context: Context, onBetter: (Location) -> Unit) = suspendCancellableCoroutine<Unit> { waiting ->
        val manager = context.getSystemService(LocationManager::class.java)
        var accuracy = Float.MAX_VALUE
        val listener = object : LocationListener {
            override fun onLocationChanged(location: Location) {
                // Una posizione vecchia sarebbe un altro luogo.
                val old = SystemClock.elapsedRealtimeNanos() - location.elapsedRealtimeNanos > FRESH_NS
                if (old || !location.hasAccuracy() || location.accuracy >= accuracy) return
                accuracy = location.accuracy
                onBetter(location)
                if (accuracy <= GOOD_METRES && waiting.isActive) {
                    manager.removeUpdates(this)
                    waiting.resume(Unit)
                }
            }

            // Fino ad Android 10 vanno scritti tutti, altrimenti l'app si chiude da sola.
            override fun onProviderEnabled(provider: String) = Unit
            override fun onProviderDisabled(provider: String) = Unit

            @Deprecated("Serve fino ad Android 9")
            override fun onStatusChanged(provider: String?, status: Int, extras: Bundle?) = Unit
        }
        waiting.invokeOnCancellation { manager.removeUpdates(listener) }
        providers(context, manager).forEach { manager.requestLocationUpdates(it, 1000, 0f, listener, Looper.getMainLooper()) }
    }
}

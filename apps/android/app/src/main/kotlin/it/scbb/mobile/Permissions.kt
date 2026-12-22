package it.scbb.mobile

import android.Manifest
import android.content.Context
import android.content.pm.PackageManager
import android.os.Build

object Permissions {
    val BLUETOOTH: Array<String> =
        if (Build.VERSION.SDK_INT >= 31) arrayOf(Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT)
        else arrayOf(Manifest.permission.ACCESS_FINE_LOCATION, Manifest.permission.ACCESS_COARSE_LOCATION) // richiesto da Android per cercare

    val LOCATION = arrayOf(Manifest.permission.ACCESS_FINE_LOCATION, Manifest.permission.ACCESS_COARSE_LOCATION)

    /** La notifica si vede solo con questo permesso, ma la registrazione funziona anche senza. */
    val NOTIFICATIONS: Array<String> = if (Build.VERSION.SDK_INT >= 33) arrayOf(Manifest.permission.POST_NOTIFICATIONS) else emptyArray()

    fun bluetooth(context: Context) = BLUETOOTH.all { granted(context, it) }
    fun location(context: Context) = granted(context, Manifest.permission.ACCESS_FINE_LOCATION)
    fun notifications(context: Context) = NOTIFICATIONS.all { granted(context, it) }

    private fun granted(context: Context, name: String) = context.checkSelfPermission(name) == PackageManager.PERMISSION_GRANTED
}

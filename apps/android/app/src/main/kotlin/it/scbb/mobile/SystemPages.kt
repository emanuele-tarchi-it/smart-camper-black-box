package it.scbb.mobile

import android.content.ActivityNotFoundException
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.content.Intent
import android.net.Uri
import android.provider.Settings

object SystemPages {
    fun app(context: Context) = open(context, Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.fromParts("package", context.packageName, null)))
    fun battery(context: Context) = open(context, Intent(Settings.ACTION_IGNORE_BATTERY_OPTIMIZATION_SETTINGS))

    fun copy(context: Context, text: String) =
        context.getSystemService(ClipboardManager::class.java).setPrimaryClip(ClipData.newPlainText("Log SCBB", text))

    private fun open(context: Context, intent: Intent) = try {
        context.startActivity(intent)
    } catch (_: ActivityNotFoundException) {
        Node.note("APP", "Pagina di sistema non disponibile")
    }
}

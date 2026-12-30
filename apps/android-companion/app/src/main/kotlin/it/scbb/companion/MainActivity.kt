package it.scbb.companion

import android.os.Build
import android.os.Bundle
import android.view.WindowManager
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.viewModels
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.SideEffect
import androidx.compose.ui.graphics.Color

class MainActivity : ComponentActivity() {
    private val model: CompanionModel by viewModels()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        // L'anteprima fra le app recenti mostrerebbe luoghi e orari.
        if (Build.VERSION.SDK_INT >= 33) setRecentsScreenshotEnabled(false)
        window.addFlags(WindowManager.LayoutParams.FLAG_SECURE)
        enableEdgeToEdge()
        setContent {
            val opened = model.diary != null
            val secret = !opened || model.code != null
            // Dove si vede il codice: niente screenshot, registrazione dello schermo o anteprima. Prima che si disegni.
            SideEffect {
                if (!secret) window.clearFlags(WindowManager.LayoutParams.FLAG_SECURE)
                else window.addFlags(WindowManager.LayoutParams.FLAG_SECURE)
            }
            MaterialTheme(colorScheme = ScbbColors) {
                val code = model.code
                when {
                    code != null -> CodeScreen(model, code)
                    opened -> DiaryScreen(model)
                    else -> OpenScreen(model)
                }
            }
        }
    }
}

/** I colori del logo: blu della fascia, rosso della riga, arancio delle frecce. */
private val ScbbColors = darkColorScheme(
    primary = Color(0xFF7DB0FF), onPrimary = Color(0xFF00214D),
    primaryContainer = Color(0xFF0B57D0), onPrimaryContainer = Color.White,
    secondaryContainer = Color(0xFF1D3A66), onSecondaryContainer = Color(0xFFDCE8FF),
    tertiary = Color(0xFFFFB45C), error = Color(0xFFFF8A80), onError = Color(0xFF450A0A),
    background = Color(0xFF0C1118), onBackground = Color(0xFFE8EDF4),
    surface = Color(0xFF0C1118), onSurface = Color(0xFFE8EDF4),
    surfaceContainer = Color(0xFF151C26), surfaceContainerHighest = Color(0xFF1B2430),
    surfaceVariant = Color(0xFF1B2430), onSurfaceVariant = Color(0xFFB5C0CF), outline = Color(0xFF7B8798),
)

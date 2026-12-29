package it.scbb.mobile

import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.NavigationBar
import androidx.compose.material3.NavigationBarItem
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.material3.TopAppBar
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        setContent {
            MaterialTheme(colorScheme = ScbbColors) { ScbbUi() }
        }
    }
}

/** I colori del logo: blu della fascia, rosso della riga, arancio delle frecce. */
val ScbbColors = darkColorScheme(
    primary = Color(0xFF7DB0FF), onPrimary = Color(0xFF00214D),
    primaryContainer = Color(0xFF0B57D0), onPrimaryContainer = Color.White,
    secondaryContainer = Color(0xFF1D3A66), onSecondaryContainer = Color(0xFFDCE8FF),
    tertiary = Color(0xFFFFB45C), error = Color(0xFFFF8A80), onError = Color(0xFF450A0A),
    background = Color(0xFF0C1118), onBackground = Color(0xFFE8EDF4),
    surface = Color(0xFF0C1118), onSurface = Color(0xFFE8EDF4),
    surfaceContainer = Color(0xFF151C26), surfaceContainerHighest = Color(0xFF1B2430),
    surfaceVariant = Color(0xFF1B2430), onSurfaceVariant = Color(0xFFB5C0CF), outline = Color(0xFF7B8798),
)

enum class Screen(val title: String, val mark: String) {
    Home("Stato", "●"), Battery("Batteria", "%"), Trip("Viaggio", "km"), Fuel("Carburante", "L"), Diary("Diario", "≡"), Privacy("Privacy", "")
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun ScbbUi() {
    var screen by rememberSaveable { mutableStateOf(Screen.Home) }
    if (!Node.introduced) return Introduction()
    BackHandler(enabled = screen != Screen.Home) { screen = Screen.Home }
    Scaffold(
        topBar = {
            TopAppBar(
                title = { Text(if (screen == Screen.Home) "SCBB Mobile" else screen.title) },
                actions = { if (screen != Screen.Privacy) TextButton({ screen = Screen.Privacy }) { Text("Privacy") } },
            )
        },
        bottomBar = {
            NavigationBar {
                Screen.entries.filter { it != Screen.Privacy }.forEach {
                    NavigationBarItem(selected = screen == it, onClick = { screen = it }, icon = { Text(it.mark) }, label = { Text(it.title) })
                }
            }
        },
    ) { padding ->
        Column(Modifier.padding(padding).fillMaxSize()) {
            when (screen) {
                Screen.Home -> HomeScreen { screen = it }
                Screen.Battery -> BatteryScreen()
                Screen.Trip -> TripScreen()
                Screen.Fuel -> FuelScreen()
                Screen.Diary -> DiaryScreen()
                Screen.Privacy -> PrivacyScreen()
            }
        }
    }
}

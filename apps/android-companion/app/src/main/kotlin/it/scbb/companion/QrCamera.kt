package it.scbb.companion

import android.Manifest
import android.content.pm.PackageManager
import android.util.Size
import androidx.activity.compose.BackHandler
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts.RequestPermission
import androidx.camera.compose.CameraXViewfinder
import androidx.camera.core.CameraSelector
import androidx.camera.core.ImageAnalysis
import androidx.camera.core.ImageProxy
import androidx.camera.core.Preview
import androidx.camera.core.SurfaceRequest
import androidx.camera.core.resolutionselector.ResolutionSelector
import androidx.camera.core.resolutionselector.ResolutionStrategy
import androidx.camera.lifecycle.ProcessCameraProvider
import androidx.camera.lifecycle.awaitInstance
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.LocalLifecycleOwner
import kotlinx.coroutines.awaitCancellation
import scbb.companion.core.Qr
import java.util.concurrent.Executors

/** Fotogrammi letti e buttati, uno alla volta: nessuna foto viene scattata o salvata. */
@Composable
fun QrCamera(onText: (String) -> Unit, status: String?, onClose: () -> Unit) {
    BackHandler(onBack = onClose)
    val context = LocalContext.current
    val owner = LocalLifecycleOwner.current
    val found by rememberUpdatedState(onText)
    var allowed by remember { mutableStateOf(context.checkSelfPermission(Manifest.permission.CAMERA) == PackageManager.PERMISSION_GRANTED) }
    var problem by remember { mutableStateOf<String?>(null) }
    var surface by remember { mutableStateOf<SurfaceRequest?>(null) }
    val ask = rememberLauncherForActivityResult(RequestPermission()) {
        allowed = it
        if (!it) problem = "Senza fotocamera puoi scegliere la foto del QR o scrivere le 12 parole."
    }

    LaunchedEffect(allowed) {
        if (!allowed) return@LaunchedEffect ask.launch(Manifest.permission.CAMERA)
        val reader = Executors.newSingleThreadExecutor()
        var provider: ProcessCameraProvider? = null
        try {
            provider = ProcessCameraProvider.awaitInstance(context)
            val preview = Preview.Builder().build().apply { setSurfaceProvider { surface = it } }
            val size = ResolutionStrategy(Size(1280, 720), ResolutionStrategy.FALLBACK_RULE_CLOSEST_HIGHER_THEN_LOWER)
            val analysis = ImageAnalysis.Builder().setResolutionSelector(ResolutionSelector.Builder().setResolutionStrategy(size).build()).build()
            analysis.setAnalyzer(reader) { image ->
                val text = image.use(::readQr)
                if (text != null) context.mainExecutor.execute { found(text) }
            }
            provider.unbindAll()
            provider.bindToLifecycle(owner, CameraSelector.DEFAULT_BACK_CAMERA, preview, analysis)
            awaitCancellation()
        } catch (e: kotlinx.coroutines.CancellationException) {
            throw e
        } catch (_: Exception) {
            problem = "La fotocamera non si apre. Scegli la foto del QR o scrivi le 12 parole."
        } finally {
            provider?.unbindAll()
            reader.shutdown()
        }
    }

    Column(Modifier.fillMaxSize().safeDrawingPadding().padding(16.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
        Text(problem ?: status ?: "Inquadra il QR del codice di recupero.")
        Box(Modifier.weight(1f).fillMaxWidth()) {
            surface?.let { CameraXViewfinder(it, Modifier.fillMaxSize()) }
        }
        BigButton("Annulla", onClick = onClose)
    }
}

private fun readQr(image: ImageProxy): String? {
    val plane = image.planes[0] // luminosita'
    val luma = ByteArray(plane.buffer.remaining()).also { plane.buffer.get(it) }
    return Qr.fromLuma(luma, plane.rowStride, image.width, image.height).also { luma.fill(0) }
}

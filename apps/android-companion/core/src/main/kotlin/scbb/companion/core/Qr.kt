// Lettura del QR sul telefono, con ZXing. L'immagine non va da nessuna parte.
package scbb.companion.core

import com.google.zxing.BarcodeFormat
import com.google.zxing.BinaryBitmap
import com.google.zxing.DecodeHintType
import com.google.zxing.LuminanceSource
import com.google.zxing.PlanarYUVLuminanceSource
import com.google.zxing.RGBLuminanceSource
import com.google.zxing.ReaderException
import com.google.zxing.common.HybridBinarizer
import com.google.zxing.qrcode.QRCodeReader
import com.google.zxing.qrcode.QRCodeWriter

object Qr {
    private val HINTS = mapOf(DecodeHintType.TRY_HARDER to true)

    /** Pixel ARGB di una foto. */
    fun fromPixels(pixels: IntArray, width: Int, height: Int) = read(RGBLuminanceSource(width, height, pixels))

    /** Piano della luminosita' di un fotogramma; [stride] e' la lunghezza vera di ogni riga. */
    fun fromLuma(luma: ByteArray, stride: Int, width: Int, height: Int): String? {
        val whole = if (luma.size >= stride * height) luma else luma.copyOf(stride * height)
        return read(PlanarYUVLuminanceSource(whole, stride, height, 0, 0, width, height, false))
    }

    /** Pixel ARGB, bianco e nero, di un quadrato di [size] punti con il suo bordo. */
    fun draw(text: String, size: Int): IntArray {
        val matrix = QRCodeWriter().encode(text, BarcodeFormat.QR_CODE, size, size)
        return IntArray(size * size) { if (matrix[it % size, it / size]) 0xFF000000.toInt() else -1 }
    }

    private fun read(source: LuminanceSource): String? =
        try { QRCodeReader().decode(BinaryBitmap(HybridBinarizer(source)), HINTS).text } catch (_: ReaderException) { null }
}

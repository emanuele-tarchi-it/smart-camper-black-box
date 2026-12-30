package it.scbb.companion

import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyProperties
import android.util.AtomicFile
import java.io.File
import java.io.IOException
import java.security.KeyStore
import javax.crypto.Cipher
import javax.crypto.KeyGenerator
import javax.crypto.SecretKey
import javax.crypto.spec.GCMParameterSpec

/** Scrive tutto o niente: se manca la corrente a meta' resta il file di prima. */
fun AtomicFile.replace(bytes: ByteArray) {
    baseFile.parentFile?.mkdirs()
    val out = startWrite()
    try {
        out.write(bytes)
        finishWrite(out)
    } catch (e: Exception) {
        failWrite(out)
        throw e
    }
    // finishWrite segnala alcuni errori solo nel log di Android.
    if (!readFully().contentEquals(bytes)) throw IOException()
}

/**
 * Il diario di questo telefono, uno solo: il file .dia cifrato e il suo codice, chiuso con una chiave di Android Keystore
 * che non esce dal telefono. Senza quella chiave il file si apre comunque con le 12 parole.
 */
class PhoneStore(private val folder: File) {
    /** Nome del diario, oppure null se non ce n'e' ancora uno. */
    // Fino ad Android 10 una scrittura interrotta puo' lasciare solo il .bak, che AtomicFile rimette a posto da solo.
    fun name(): String? = folder.list().orEmpty().map { it.removeSuffix(".bak") }.firstOrNull { it.endsWith(".dia") }?.removeSuffix(".dia")

    fun file(name: String) = File(folder, "$name.dia")
    fun read(name: String): ByteArray = AtomicFile(file(name)).readFully()
    fun write(name: String, bytes: ByteArray) = AtomicFile(file(name)).replace(bytes)

    private fun codeFile(name: String) = AtomicFile(File(folder, "$name.chiave"))

    private fun cipher(mode: Int, name: String, key: SecretKey, iv: ByteArray? = null) = Cipher.getInstance("AES/GCM/NoPadding").apply {
        if (iv == null) init(mode, key) else init(mode, key, GCMParameterSpec(128, iv))
        updateAAD(name.toByteArray())
    }

    private fun existingKey() = KeyStore.getInstance(STORE).apply { load(null) }.getKey(ALIAS, null) as? SecretKey

    private fun newKey(): SecretKey = KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, STORE).run {
        init(
            KeyGenParameterSpec.Builder(ALIAS, KeyProperties.PURPOSE_ENCRYPT or KeyProperties.PURPOSE_DECRYPT)
                .setBlockModes(KeyProperties.BLOCK_MODE_GCM).setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE).setKeySize(256).build(),
        )
        generateKey()
    }

    fun saveCode(name: String, entropy: ByteArray) {
        val cipher = cipher(Cipher.ENCRYPT_MODE, name, existingKey() ?: newKey())
        val sealed = cipher.doFinal(entropy)
        codeFile(name).replace(cipher.iv + sealed)
        if (!code(name).contentEquals(entropy)) throw IOException()
    }

    /** null se Android non apre piu' la chiave: allora servono le 12 parole. */
    fun code(name: String): ByteArray? = try {
        val bytes = codeFile(name).readFully()
        existingKey()?.let { cipher(Cipher.DECRYPT_MODE, name, it, bytes.copyOf(IV)).doFinal(bytes, IV, bytes.size - IV) }
    } catch (_: Exception) {
        null
    }

    /** L'utente ha confermato di avere il codice altrove. */
    fun codeKept(name: String) = File(folder, "$name.codice-annotato").exists()
    fun keepCode(name: String) { File(folder, "$name.codice-annotato").writeText("") }

    /** Quante righe del diario sono gia' in una copia dell'utente. */
    fun copied(name: String) = try { File(folder, "$name.copiate").readText().trim().toInt() } catch (_: Exception) { 0 }
    fun markCopied(name: String, rows: Int) = File(folder, "$name.copiate").writeText("$rows")

    private companion object {
        const val STORE = "AndroidKeyStore"
        const val ALIAS = "scbb-diario-telefono"
        const val IV = 12
    }
}

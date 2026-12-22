package it.scbb.mobile

import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyProperties
import android.util.Base64
import scbb.core.Sealer
import scbb.core.replaceSafely
import java.io.File
import java.io.IOException
import java.security.GeneralSecurityException
import java.security.KeyStore
import java.security.ProviderException
import java.security.SecureRandom
import javax.crypto.Cipher
import javax.crypto.KeyGenerator
import javax.crypto.SecretKey
import javax.crypto.spec.GCMParameterSpec
import javax.crypto.spec.SecretKeySpec

/**
 * AES-256-GCM. La chiave dei dati e' casuale e sta nel file wrapped, cifrata a
 * sua volta da una chiave del Keystore che non esce dal telefono. Cosi' il
 * Keystore, lento, si interroga una volta sola e non per ogni riga del diario.
 */
class KeystoreSealer(private val wrapped: File) : Sealer {
    private var dataKey: SecretKey? = null

    private fun keystoreKey(create: Boolean): SecretKey? {
        val store = KeyStore.getInstance("AndroidKeyStore").apply { load(null) }
        (store.getKey(ALIAS, null) as? SecretKey)?.let { return it }
        if (!create) return null
        return KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, "AndroidKeyStore").run {
            init(
                KeyGenParameterSpec.Builder(ALIAS, KeyProperties.PURPOSE_ENCRYPT or KeyProperties.PURPOSE_DECRYPT)
                    .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
                    .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE)
                    .setKeySize(256)
                    .build(),
            )
            generateKey()
        }
    }

    private fun loadKey(): SecretKey? {
        dataKey?.let { return it }
        if (!wrapped.exists()) return null
        return try {
            keystoreKey(create = false)?.let { SecretKeySpec(decrypt(it, wrapped.readText()), "AES") }.also { dataKey = it }
        } catch (_: GeneralSecurityException) {
            null
        } catch (_: ProviderException) {
            null
        } catch (_: IllegalArgumentException) {
            null
        } catch (_: IOException) {
            null
        }
    }

    private fun createKey(): SecretKey {
        // Se quella vecchia non si apre si mette da parte: il guasto puo' essere passeggero.
        if (wrapped.exists()) wrapped.renameTo(File(wrapped.parentFile, "${wrapped.name}.${System.currentTimeMillis()}"))
        val raw = ByteArray(32).also(SecureRandom()::nextBytes)
        wrapped.replaceSafely(encrypt(keystoreKey(create = true)!!, raw))
        return SecretKeySpec(raw, "AES").also { dataKey = it }
    }

    override fun seal(plain: String) = encrypt(loadKey() ?: createKey(), plain.toByteArray())

    override fun open(sealed: String): String? = try {
        loadKey()?.let { String(decrypt(it, sealed)) }
    } catch (_: GeneralSecurityException) {
        null
    } catch (_: IllegalArgumentException) {
        null
    }

    /** Senza la chiave, cio' che era cifrato non si legge piu' nemmeno recuperando i file. */
    fun destroyKey() {
        dataKey = null
        KeyStore.getInstance("AndroidKeyStore").apply { load(null) }.deleteEntry(ALIAS)
    }

    private fun encrypt(key: SecretKey, plain: ByteArray): String {
        val cipher = Cipher.getInstance(TRANSFORMATION).apply { init(Cipher.ENCRYPT_MODE, key) }
        return Base64.encodeToString(cipher.iv + cipher.doFinal(plain), Base64.NO_WRAP)
    }

    private fun decrypt(key: SecretKey, text: String): ByteArray {
        val bytes = Base64.decode(text, Base64.NO_WRAP)
        require(bytes.size > IV)
        val cipher = Cipher.getInstance(TRANSFORMATION).apply { init(Cipher.DECRYPT_MODE, key, GCMParameterSpec(128, bytes, 0, IV)) }
        return cipher.doFinal(bytes, IV, bytes.size - IV)
    }

    private companion object {
        const val ALIAS = "scbb-diary"
        const val TRANSFORMATION = "AES/GCM/NoPadding"
        const val IV = 12
    }
}

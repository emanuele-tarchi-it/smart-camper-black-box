package scbb.core

import java.io.ByteArrayOutputStream
import java.security.GeneralSecurityException
import java.security.MessageDigest
import java.security.SecureRandom
import java.util.Base64
import javax.crypto.Cipher
import javax.crypto.Mac
import javax.crypto.spec.IvParameterSpec
import javax.crypto.spec.SecretKeySpec

/**
 * Formato age v1, solo con passphrase (https://c2sp.org/age).
 * Gli algoritmi HMAC-SHA256 e ChaCha20-Poly1305 sono quelli del sistema; qui ci
 * sono il contenitore, HKDF e scrypt. Il risultato si apre con il programma age.
 */
object Age {
    class FormatException(message: String) : Exception(message)
    class WrongPassphrase : Exception("passphrase errata")

    /** 2^16 richiede 64 MB: di piu' molti telefoni non lo concedono a un'app. */
    const val WORK_FACTOR = 16
    private const val MAX_WORK_FACTOR = 18
    private const val CHUNK = 64 * 1024
    private const val TAG = 16
    private const val INTRO = "age-encryption.org/v1"
    private const val LABEL = "age-encryption.org/v1/scrypt"

    fun encrypt(plain: ByteArray, passphrase: String, workFactor: Int = WORK_FACTOR, random: SecureRandom = SecureRandom()): ByteArray {
        require(passphrase.isNotEmpty()) { "passphrase vuota" }
        val fileKey = ByteArray(16).also(random::nextBytes)
        val salt = ByteArray(16).also(random::nextBytes)
        val body = seal(wrapKey(passphrase, salt, workFactor), ByteArray(12), fileKey)
        val header = "$INTRO\n-> scrypt ${encode(salt)} $workFactor\n${encode(body)}\n---"
        val nonce = ByteArray(16).also(random::nextBytes)
        val out = ByteArrayOutputStream(plain.size + 512)
        out.write("$header ${encode(headerMac(fileKey, header.toByteArray(Charsets.US_ASCII)))}\n".toByteArray(Charsets.US_ASCII))
        out.write(nonce)
        val key = hkdf(fileKey, nonce, "payload")
        var at = 0
        var counter = 0L
        do {
            val size = minOf(CHUNK, plain.size - at)
            val last = at + size == plain.size
            out.write(seal(key, chunkNonce(counter++, last), plain.copyOfRange(at, at + size)))
            at += size
        } while (!last)
        return out.toByteArray()
    }

    fun decrypt(data: ByteArray, passphrase: String): ByteArray {
        val lines = ArrayList<String>()
        var at = 0
        while (lines.lastOrNull()?.startsWith("---") != true) {
            if (lines.size > 8) throw FormatException("intestazione troppo lunga")
            val end = (at until minOf(data.size, at + 256)).firstOrNull { data[it] == '\n'.code.toByte() }
                ?: throw FormatException("intestazione incompleta")
            lines.add(String(data, at, end - at, Charsets.ISO_8859_1))
            at = end + 1
        }
        if (lines[0] != INTRO) throw FormatException("non e' un file age v1")
        if (lines.size != 4 || !lines[1].startsWith("-> scrypt ")) throw FormatException("non e' protetto da una sola passphrase")
        val args = lines[1].split(' ')
        if (args.size != 4) throw FormatException("dati scrypt non validi")
        val salt = decode(args[2], 16)
        if (!Regex("[1-9][0-9]?").matches(args[3])) throw FormatException("livello scrypt non valido")
        val workFactor = args[3].toInt()
        if (workFactor > MAX_WORK_FACTOR) throw FormatException("livello scrypt troppo alto per un telefono")
        val body = decode(lines[2], 32)
        val fileKey = open(wrapKey(passphrase, salt, workFactor), ByteArray(12), body) ?: throw WrongPassphrase()

        if (!lines[3].startsWith("--- ")) throw FormatException("chiusura non valida")
        val mac = decode(lines[3].substring(4), 32)
        val signed = lines.take(3).joinToString("\n", postfix = "\n---").toByteArray(Charsets.ISO_8859_1)
        if (!MessageDigest.isEqual(mac, headerMac(fileKey, signed))) throw FormatException("intestazione alterata")

        if (data.size - at < 16 + TAG) throw FormatException("contenuto incompleto")
        val key = hkdf(fileKey, data.copyOfRange(at, at + 16), "payload")
        at += 16
        val out = ByteArrayOutputStream(data.size - at)
        var counter = 0L
        while (true) {
            val size = minOf(CHUNK + TAG, data.size - at)
            val last = at + size == data.size
            val plain = (if (size >= TAG) open(key, chunkNonce(counter, last), data.copyOfRange(at, at + size)) else null)
                ?: throw FormatException("contenuto alterato o incompleto")
            if (last && plain.isEmpty() && counter > 0) throw FormatException("blocco finale vuoto")
            out.write(plain)
            at += size
            counter++
            if (last) return out.toByteArray()
        }
    }

    private fun encode(bytes: ByteArray) = Base64.getEncoder().withoutPadding().encodeToString(bytes)

    private fun decode(text: String, size: Int): ByteArray {
        val bytes = try { Base64.getDecoder().decode(text) } catch (_: IllegalArgumentException) { throw FormatException("base64 non valido") }
        if (bytes.size != size || encode(bytes) != text) throw FormatException("base64 non valido")
        return bytes
    }

    private fun wrapKey(passphrase: String, salt: ByteArray, workFactor: Int) =
        Scrypt.derive(passphrase.toByteArray(Charsets.UTF_8), LABEL.toByteArray() + salt, 1 shl workFactor, 8, 1, 32)

    private fun headerMac(fileKey: ByteArray, header: ByteArray) = hmac(hkdf(fileKey, ByteArray(0), "header"), header)

    private fun chunkNonce(counter: Long, last: Boolean) = ByteArray(12).also {
        for (i in 0 until 8) it[10 - i] = (counter ushr (8 * i)).toByte()
        it[11] = if (last) 1 else 0
    }

    internal fun hkdf(input: ByteArray, salt: ByteArray, info: String): ByteArray {
        val pseudoRandom = hmac(if (salt.isEmpty()) ByteArray(32) else salt, input)
        return hmac(pseudoRandom, info.toByteArray() + 1)
    }

    private fun hmac(key: ByteArray, data: ByteArray) =
        Mac.getInstance("HmacSHA256").run { init(SecretKeySpec(key, "HmacSHA256")); doFinal(data) }

    private fun cipher(mode: Int, key: ByteArray, nonce: ByteArray): Cipher {
        // Stesso algoritmo, nomi diversi: il primo su Java, il secondo su Android.
        val cipher = try {
            Cipher.getInstance("ChaCha20-Poly1305")
        } catch (_: GeneralSecurityException) {
            Cipher.getInstance("ChaCha20/Poly1305/NoPadding")
        }
        cipher.init(mode, SecretKeySpec(key, "ChaCha20"), IvParameterSpec(nonce))
        return cipher
    }

    private fun seal(key: ByteArray, nonce: ByteArray, plain: ByteArray) = cipher(Cipher.ENCRYPT_MODE, key, nonce).doFinal(plain)

    private fun open(key: ByteArray, nonce: ByteArray, sealed: ByteArray): ByteArray? {
        val cipher = cipher(Cipher.DECRYPT_MODE, key, nonce)
        return try { cipher.doFinal(sealed) } catch (_: GeneralSecurityException) { null }
    }
}

/** scrypt, RFC 7914. Verificato in CI con gli esempi della RFC. */
internal object Scrypt {
    fun derive(password: ByteArray, salt: ByteArray, n: Int, r: Int, p: Int, length: Int): ByteArray {
        require(n > 1 && n and (n - 1) == 0 && password.isNotEmpty())
        val mac = Mac.getInstance("HmacSHA256").apply { init(SecretKeySpec(password, "HmacSHA256")) }
        val block = 128 * r
        val bytes = pbkdf2(mac, salt, p * block)
        val words = 32 * r
        val memory = IntArray(Math.multiplyExact(n, words))
        val x = IntArray(words)
        val scratch = IntArray(words)
        for (part in 0 until p) {
            for (i in 0 until words) x[i] = readInt(bytes, part * block + 4 * i)
            for (i in 0 until n) {
                System.arraycopy(x, 0, memory, i * words, words)
                mix(x, scratch, r)
            }
            for (i in 0 until n) {
                val j = (x[words - 16] and (n - 1)) * words
                for (k in 0 until words) x[k] = x[k] xor memory[j + k]
                mix(x, scratch, r)
            }
            for (i in 0 until words) writeInt(bytes, part * block + 4 * i, x[i])
        }
        return pbkdf2(mac, bytes, length)
    }

    private fun pbkdf2(mac: Mac, salt: ByteArray, length: Int): ByteArray {
        val out = ByteArray(length)
        var at = 0
        var index = 1
        while (at < length) {
            mac.update(salt)
            val block = mac.doFinal(byteArrayOf((index ushr 24).toByte(), (index ushr 16).toByte(), (index ushr 8).toByte(), index.toByte()))
            val size = minOf(block.size, length - at)
            System.arraycopy(block, 0, out, at, size)
            at += size
            index++
        }
        return out
    }

    private fun mix(b: IntArray, y: IntArray, r: Int) {
        val x = b.copyOfRange(b.size - 16, b.size)
        val z = IntArray(16)
        for (i in 0 until 2 * r) {
            for (k in 0 until 16) x[k] = x[k] xor b[16 * i + k]
            salsa(x, z)
            System.arraycopy(x, 0, y, 16 * (i / 2 + if (i % 2 == 0) 0 else r), 16)
        }
        System.arraycopy(y, 0, b, 0, b.size)
    }

    private fun salsa(x: IntArray, z: IntArray) {
        System.arraycopy(x, 0, z, 0, 16)
        repeat(4) {
            quarter(z, 0, 4, 8, 12); quarter(z, 5, 9, 13, 1); quarter(z, 10, 14, 2, 6); quarter(z, 15, 3, 7, 11)
            quarter(z, 0, 1, 2, 3); quarter(z, 5, 6, 7, 4); quarter(z, 10, 11, 8, 9); quarter(z, 15, 12, 13, 14)
        }
        for (i in 0 until 16) x[i] += z[i]
    }

    private fun quarter(z: IntArray, a: Int, b: Int, c: Int, d: Int) {
        z[b] = z[b] xor (z[a] + z[d]).rotateLeft(7)
        z[c] = z[c] xor (z[b] + z[a]).rotateLeft(9)
        z[d] = z[d] xor (z[c] + z[b]).rotateLeft(13)
        z[a] = z[a] xor (z[d] + z[c]).rotateLeft(18)
    }

    private fun readInt(b: ByteArray, at: Int) = (b[at].toInt() and 0xFF) or ((b[at + 1].toInt() and 0xFF) shl 8) or
        ((b[at + 2].toInt() and 0xFF) shl 16) or ((b[at + 3].toInt() and 0xFF) shl 24)

    private fun writeInt(b: ByteArray, at: Int, v: Int) {
        for (i in 0 until 4) b[at + i] = (v ushr (8 * i)).toByte()
    }
}

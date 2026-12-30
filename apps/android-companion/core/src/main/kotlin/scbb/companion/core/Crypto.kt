// Codice di recupero, chiavi e righe cifrate. Formato: docs/m3-privacy.md.
// Niente qui scrive su disco, nei log o in rete.
package scbb.companion.core

import com.goterl.lazysodium.Sodium
import java.security.MessageDigest
import java.util.Base64
import java.util.Locale

/** Errori con un testo scritto da noi, da mostrare cosi' com'e'. */
open class ReadableError(message: String) : Exception(message)
class CodeError(message: String) : ReadableError(message)
class FileError(message: String) : ReadableError(message)

class OpenedLine(val number: Long, val text: String)

object RecoveryCode {
    private val words: List<String> by lazy {
        RecoveryCode::class.java.getResourceAsStream("/scbb/companion/core/words.txt")!!.bufferedReader().readLines()
    }

    /** Accetta il testo del QR, parole numerate, a capo e virgole. */
    fun split(typed: String): List<String> {
        val found = typed.lowercase(Locale.ROOT).split(Regex("[^a-z]+")).filter { it.isNotEmpty() }
        return if (found.firstOrNull() == "scbb") found.drop(1) else found
    }

    /** Posizione, da 1, della prima parola finita che non e' nell'elenco. */
    fun firstWrongWord(typed: String): Int? {
        val all = split(typed)
        val finished = if (typed.lastOrNull()?.lowercaseChar() in 'a'..'z') all.dropLast(1) else all
        return finished.indexOfFirst { it !in words }.takeIf { it >= 0 }?.plus(1)
    }

    fun isQr(text: String) = text.startsWith("SCBB1 ")

    /** Le 12 parole di 16 byte casuali: il contrario di [entropy]. */
    fun words(entropy: ByteArray): List<String> {
        require(entropy.size == 16)
        val check = MessageDigest.getInstance("SHA-256").digest(entropy)[0].toInt() and 0xf0
        val bytes = entropy + check.toByte()
        fun bit(i: Int) = bytes[i / 8].toInt() shr (7 - i % 8) and 1
        return List(12) { word -> words[(0 until 11).fold(0) { sum, b -> sum * 2 + bit(word * 11 + b) }] }.also { bytes.fill(0) }
    }

    fun entropy(typed: String): ByteArray {
        val found = split(typed)
        if (found.size != 12) throw CodeError("Servono 12 parole: ne vedo ${found.size}.")
        val bits = BooleanArray(132)
        found.forEachIndexed { i, word ->
            val index = words.indexOf(word)
            if (index < 0) throw CodeError("La parola ${i + 1} non è nell'elenco: ricontrollala.")
            for (b in 0 until 11) bits[i * 11 + b] = index shr (10 - b) and 1 == 1
        }
        fun value(from: Int, count: Int) = (from until from + count).fold(0) { sum, i -> sum * 2 + if (bits[i]) 1 else 0 }
        val entropy = ByteArray(16) { value(it * 8, 8).toByte() }
        val check = MessageDigest.getInstance("SHA-256").digest(entropy)[0].toInt() and 0xff shr 4
        val expected = value(128, 4)
        bits.fill(false)
        if (check != expected) {
            entropy.fill(0)
            throw CodeError("Codice sbagliato: una parola è diversa o fuori posto.")
        }
        return entropy
    }
}

/** Le chiavi di un diario. [wipe] le cancella dalla memoria, per quanto Java lo permetta. */
class DiaryKeys private constructor(
    private val sodium: Sodium, private val secretKey: ByteArray, private val macKey: ByteArray, val publicKey: ByteArray,
) {
    val name: String

    init {
        val hash = ByteArray(16)
        ok(sodium.crypto_generichash(hash, hash.size, publicKey, publicKey.size.toLong(), null, 0))
        name = hash.take(4).joinToString("") { "%02x".format(Locale.ROOT, it) }
    }

    fun wipe() {
        secretKey.fill(0)
        macKey.fill(0)
    }

    private fun mac(signed: String): String {
        val out = ByteArray(32)
        val data = signed.toByteArray(Charsets.ISO_8859_1)
        ok(sodium.crypto_auth(out, data, data.size.toLong(), macKey))
        return encode(out)
    }

    /** null se la riga e' rovinata, rinumerata, di un altro tipo o di un altro codice. */
    fun open(line: String, kind: Kind): OpenedLine? {
        val parts = LINE.matchEntire(line)?.groupValues ?: return null
        if (parts[1] != kind.outer) return null
        val signed = line.substringBeforeLast(';')
        // Confronto a tempo costante, e sulla forma scritta: anche i bit di scarto della base64 devono tornare.
        if (!MessageDigest.isEqual(mac(signed).toByteArray(), parts[4].toByteArray())) return null
        val sealed = try { Base64.getUrlDecoder().decode(parts[3]) } catch (_: IllegalArgumentException) { return null }
        if (sealed.size <= SEAL) return null
        val padded = ByteArray(sealed.size - SEAL)
        if (sodium.crypto_box_seal_open(padded, sealed, sealed.size.toLong(), publicKey, secretKey) != 0) return null
        val end = padded.indexOfLast { it != 0.toByte() }
        val valid = padded.size % PAD == 0 && end >= padded.size - PAD && padded[end] == 0x80.toByte()
        val text = if (valid) String(padded, 0, end, Charsets.ISO_8859_1) else ""
        padded.fill(0)
        val inner = text.split(";")
        if (inner[0] != kind.inner || inner.getOrNull(1) != parts[2]) return null
        return OpenedLine(parts[2].toLong(), text)
    }

    fun seal(number: Long, text: String, kind: Kind): String {
        require(text.length < Diary.MAX_TEXT && text.all { it.code in 32..126 }) { "riga non valida" }
        val plain = text.toByteArray(Charsets.US_ASCII) + 0x80.toByte()
        val padded = plain.copyOf((plain.size + PAD - 1) / PAD * PAD)
        val sealed = ByteArray(padded.size + SEAL)
        ok(sodium.crypto_box_seal(sealed, padded, padded.size.toLong(), publicKey))
        val signed = "${kind.outer};$number;${encode(sealed)}"
        return "$signed;${mac(signed)}"
    }

    /** Il MAC copre anche il tipo: una riga del diario non passa mai per una correzione, e viceversa. */
    enum class Kind(val outer: String, val inner: String) { DIARY("E1", "S1"), FIX("C1", "C1"), ENERGY("W1", "W1") }

    companion object {
        private const val PAD = 128
        private const val SEAL = 48
        private val LINE = Regex("([A-Z][0-9]);([1-9][0-9]{0,9});([A-Za-z0-9_-]+);([A-Za-z0-9_-]{43})")

        private fun ok(result: Int) = check(result == 0) { "libsodium" }
        private fun encode(data: ByteArray) = Base64.getUrlEncoder().withoutPadding().encodeToString(data)

        /** Cancella [entropy] prima di tornare. */
        fun from(sodium: Sodium, entropy: ByteArray): DiaryKeys {
            check(sodium.sodium_init() >= 0) { "libsodium" }
            val label = "SCBB diario chiave v1".toByteArray(Charsets.US_ASCII)
            val main = ByteArray(32)
            val seed = ByteArray(32)
            val mac = ByteArray(32)
            val public = ByteArray(32)
            val secret = ByteArray(32)
            try {
                ok(sodium.crypto_generichash(main, 32, entropy, entropy.size.toLong(), label, label.size))
                ok(sodium.crypto_kdf_derive_from_key(seed, 32, 1, "scbbbox1".toByteArray(), main))
                ok(sodium.crypto_kdf_derive_from_key(mac, 32, 2, "scbbmac1".toByteArray(), main))
                ok(sodium.crypto_box_seed_keypair(public, secret, seed))
            } finally {
                entropy.fill(0)
                main.fill(0)
                seed.fill(0)
            }
            return DiaryKeys(sodium, secret, mac, public)
        }
    }
}

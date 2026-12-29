package scbb.core

import org.junit.Assert.*
import org.junit.Assume.assumeTrue
import org.junit.Test
import java.io.File
import java.security.MessageDigest
import java.util.zip.InflaterInputStream

class AgeTest {
    private fun ByteArray.hexText() = joinToString("") { "%02x".format(it) }

    @Test fun `scrypt come negli esempi della RFC 7914`() {
        assertEquals(
            "fdbabe1c9d3472007856e7190d01e9fe7c6ad7cbc8237830e77376634b3731622eaf30d92e22a3886ff109279d9830dac727afb94a83ee6d8360cbdfa2cc0640",
            Scrypt.derive("password".toByteArray(), "NaCl".toByteArray(), 1024, 8, 16, 64).hexText(),
        )
        assertEquals(
            "7023bdcb3afd7348461c06cd81fd38ebfda8fbba904f8e3ea9b543f6545da1f2d5432955613f0fcf62d49705242a9af9e61e85dc0d651e40dfcf017b45575887",
            Scrypt.derive("pleaseletmein".toByteArray(), "SodiumChloride".toByteArray(), 16384, 8, 1, 64).hexText(),
        )
    }

    @Test fun `andata e ritorno ai confini dei blocchi`() {
        for (size in listOf(0, 1, 65_535, 65_536, 65_537, 131_072)) {
            val plain = ByteArray(size) { (it * 31).toByte() }
            assertArrayEquals("$size", plain, Age.decrypt(Age.encrypt(plain, "frase di prova", 4), "frase di prova"))
        }
    }

    @Test fun `ogni alterazione viene scoperta`() {
        val good = Age.encrypt("contenuto inventato".toByteArray(), "frase di prova", 2)
        for (i in good.indices) {
            val bad = good.copyOf().also { it[i] = (it[i].toInt() xor 1).toByte() }
            try {
                Age.decrypt(bad, "frase di prova")
                fail("byte $i")
            } catch (_: Age.FormatException) {} catch (_: Age.WrongPassphrase) {}
        }
        for (cut in good.indices) assertThrows(Exception::class.java) { Age.decrypt(good.copyOf(cut), "frase di prova") }
    }

    @Test fun `due file uguali non si somigliano`() =
        assertFalse(Age.encrypt(ByteArray(9), "frase", 2).contentEquals(Age.encrypt(ByteArray(9), "frase", 2)))

    /** Vettori ufficiali C2SP/CCTV, scaricati in CI. Senza la cartella il test si salta e JUnit lo dichiara. */
    @Test fun `vettori ufficiali age con passphrase`() {
        val folder = System.getenv("AGE_VECTORS")
        assumeTrue("AGE_VECTORS non impostata", folder != null)
        var checked = 0
        for (file in File(folder!!).listFiles()!!.sorted()) {
            val bytes = file.readBytes()
            var split = 0
            while (!(bytes[split] == '\n'.code.toByte() && bytes[split + 1] == '\n'.code.toByte())) split++
            val info = String(bytes, 0, split).lines().groupBy({ it.substringBefore(": ") }, { it.substringAfter(": ") })
            // L'app usa solo passphrase e file binari: chiavi X25519 e formato testo sono fuori.
            if (info["passphrase"] == null || info["identity"] != null || info["armored"] != null) continue
            var data = bytes.copyOfRange(split + 2, bytes.size)
            if (info["compressed"]?.single() == "zlib") data = InflaterInputStream(data.inputStream()).readBytes()
            val expect = info.getValue("expect").single()
            val opened = info.getValue("passphrase").firstNotNullOfOrNull {
                try { Age.decrypt(data, it) } catch (_: Age.FormatException) { null } catch (_: Age.WrongPassphrase) { null }
            }
            if (expect == "success") {
                assertNotNull(file.name, opened)
                assertEquals(file.name, info.getValue("payload").single(), MessageDigest.getInstance("SHA-256").digest(opened!!).hexText())
            } else {
                assertNull(file.name, opened)
            }
            checked++
        }
        println("Vettori age verificati: $checked")
        assertTrue(checked >= 15)
    }
}

// Codice di recupero, chiavi e righe cifrate. Solo funzioni di libsodium.
// Formato: docs/m3-privacy.md (diario) e docs/m5-app.md (correzioni).
// Nessuna funzione qui scrive da qualche parte o usa la rete.
"use strict";
const ScbbCrypto = (() => {
  const PAD = 128;
  const MAX_PLAIN = 160;
  const INNER = { E1: "S1", C1: "C1", W1: "W1" };
  const B64 = () => sodium.base64_variants.URLSAFE_NO_PADDING;
  const ascii = (text) => Uint8Array.from(text, (c) => c.charCodeAt(0));

  class CodeError extends Error {}

  // Accetta il testo del QR, parole numerate, a capo e virgole.
  function splitWords(typed) {
    const words = typed.toLowerCase().replace(/[^a-z]+/g, " ").trim().split(" ").filter(Boolean);
    if (words[0] === "scbb") words.shift();
    return words;
  }

  function entropyFrom(typed) {
    const words = splitWords(typed);
    if (words.length !== 12) throw new CodeError(`Servono 12 parole: ne vedo ${words.length}.`);
    let bits = "";
    words.forEach((word, i) => {
      const index = SCBB_WORDS.indexOf(word);
      if (index < 0) throw new CodeError(`La parola ${i + 1} non è nell'elenco: ricontrollala.`);
      bits += index.toString(2).padStart(11, "0");
    });
    const entropy = new Uint8Array(16);
    for (let i = 0; i < 16; ++i) entropy[i] = parseInt(bits.slice(i * 8, i * 8 + 8), 2);
    const check = sodium.crypto_hash_sha256(entropy)[0] >> 4;
    if (check !== parseInt(bits.slice(128), 2)) {
      sodium.memzero(entropy);
      throw new CodeError("Codice sbagliato: una parola è diversa o fuori posto.");
    }
    return entropy;
  }

  function keysFrom(entropy) {
    const main = sodium.crypto_generichash(32, entropy, ascii("SCBB diario chiave v1"));
    const seed = sodium.crypto_kdf_derive_from_key(32, 1, "scbbbox1", main);
    const mac = sodium.crypto_kdf_derive_from_key(32, 2, "scbbmac1", main);
    const pair = sodium.crypto_box_seed_keypair(seed);
    sodium.memzero(main);
    sodium.memzero(seed);
    const name = sodium.to_hex(sodium.crypto_generichash(16, pair.publicKey, null)).slice(0, 8);
    return { mac, name, publicKey: pair.publicKey, secretKey: pair.privateKey };
  }

  // tag: "E1" per il diario, "C1" per le correzioni, "W1" per il registro energia. Il MAC copre anche il tag:
  // una riga di un tipo non passa mai per l'altro.
  function openLine(keys, line, tag) {
    const parts = /^([A-Z]\d);([1-9]\d{0,9});([\w-]+);([\w-]{43})$/.exec(line);
    if (!parts || parts[1] !== tag) return null;
    try {
      const signed = ascii(line.slice(0, line.lastIndexOf(";")));
      if (!sodium.crypto_auth_verify(sodium.from_base64(parts[4], B64()), signed, keys.mac)) return null;
      const padded = sodium.crypto_box_seal_open(sodium.from_base64(parts[3], B64()), keys.publicKey, keys.secretKey);
      const text = String.fromCharCode(...sodium.unpad(padded, PAD));
      const number = Number(parts[2]);
      const inner = text.split(";");
      if (inner[0] !== INNER[tag] || inner[1] !== parts[2]) return null;
      return { number, text };
    } catch {
      return null; // rovinata o estranea
    }
  }

  function sealLine(keys, number, text, tag) {
    if (text.length > MAX_PLAIN) throw new Error("riga troppo lunga");
    const sealed = sodium.crypto_box_seal(sodium.pad(ascii(text), PAD), keys.publicKey);
    const signed = `${tag};${number};${sodium.to_base64(sealed, B64())}`;
    return `${signed};${sodium.to_base64(sodium.crypto_auth(ascii(signed), keys.mac), B64())}`;
  }

  return { CodeError, splitWords, entropyFrom, keysFrom, openLine, sealLine };
})();

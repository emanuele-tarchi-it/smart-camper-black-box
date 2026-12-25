#!/usr/bin/env python3
"""Riferimento per chi scrivera' l'app: apre un diario SCBB come descritto in docs/m3-privacy.md.

NON e' l'app e non va usato con il codice di un diario vero: le parole passano da un computer.
Non usa il codice del firmware, tranne l'elenco delle parole. Serve la libreria libsodium.

  diary_reference.py --self-test        controlla il vettore pubblicato
  diary_reference.py FILE.dia           chiede il codice e conta le righe, senza mostrarle
  diary_reference.py FILE.dia --show    mostra anche il contenuto: posizioni comprese
"""
import argparse
import base64
import ctypes
import ctypes.util
import getpass
import hashlib
import hmac
import pathlib
import re
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SEAL_BYTES = 48  # chiave usa e getta (32) + Poly1305 (16)
BLOCK = 128


def word_list():
    source = (ROOT / "lib/vault/WordList.cpp").read_text(encoding="utf-8")
    words = re.findall(r'"([a-z]+)"', source)
    if len(words) != 2048:
        raise ValueError("elenco delle parole incompleto")
    return words


def entropy_from(text):
    words = text.lower().split()
    if words and words[0] == "scbb1":  # testo del QR
        words = words[1:]
    if len(words) != 12:
        raise ValueError("servono 12 parole")
    known = word_list()
    try:
        bits = "".join(f"{known.index(word):011b}" for word in words)
    except ValueError:
        raise ValueError("una parola non e' nell'elenco") from None
    entropy = int(bits[:128], 2).to_bytes(16, "big")
    if f"{hashlib.sha256(entropy).digest()[0] >> 4:04b}" != bits[128:]:
        raise ValueError("codice sbagliato: il controllo non torna")
    return entropy


def subkey(main, number, context):  # crypto_kdf_derive_from_key
    return hashlib.blake2b(b"", digest_size=32, key=main, salt=struct.pack("<Q", number) + bytes(8),
                           person=context + bytes(8)).digest()


class Keys:
    def __init__(self, entropy):
        name = ctypes.util.find_library("sodium")
        self.sodium = ctypes.CDLL(name) if name else None
        if self.sodium is None or self.sodium.sodium_init() < 0:
            raise RuntimeError("libsodium non trovata")
        main = hashlib.blake2b(entropy, digest_size=32, key=b"SCBB diario chiave v1").digest()
        self.mac = subkey(main, 2, b"scbbmac1")
        # crypto_box_seed_keypair
        self.secret = hashlib.sha512(subkey(main, 1, b"scbbbox1")).digest()[:32]
        public = ctypes.create_string_buffer(32)
        self.sodium.crypto_scalarmult_base(public, self.secret)
        self.public = public.raw
        self.name = hashlib.blake2b(self.public, digest_size=16).hexdigest()[:8]

    def open(self, line):
        """Una riga E1 -> (numero, testo), oppure None se e' rovinata o estranea."""
        try:
            tag, number, sealed64, mac64 = line.split(";")
            mac = hmac.new(self.mac, line.rsplit(";", 1)[0].encode(), hashlib.sha512).digest()[:32]
            sealed = base64.urlsafe_b64decode(sealed64 + "=" * (-len(sealed64) % 4))
            if tag != "E1" or not hmac.compare_digest(mac, base64.urlsafe_b64decode(mac64 + "=")):
                return None
            padded = ctypes.create_string_buffer(max(1, len(sealed) - SEAL_BYTES))
            if self.sodium.crypto_box_seal_open(padded, sealed, ctypes.c_ulonglong(len(sealed)), self.public,
                                                self.secret) != 0:
                return None
            data = padded.raw.rstrip(b"\0")
            if len(padded.raw) % BLOCK or not data.endswith(b"\x80"):
                return None
            text = data[:-1].decode("ascii")
            version, inner = text.split(";")[:2]
            return (int(number), text) if version == "S1" and inner == number else None
        except (ValueError, IndexError):
            return None


def self_test():
    doc = (ROOT / "docs/m3-privacy.md").read_text(encoding="utf-8")
    value = lambda name: re.search(rf"^{name}\s*=\s*(.+)$", doc, re.M).group(1).strip()
    entropy = entropy_from(value("codice"))
    keys = Keys(entropy)
    line = value("riga")
    changed = line.replace("E1;1;", "E1;2;", 1)
    checks = {
        "entropia": entropy.hex() == value("entropia"),
        "chiave pubblica": keys.public.hex() == value("pubblica"),
        "chiave del MAC": keys.mac.hex() == value("mac"),
        "nome del file": keys.name == value("nome"),
        "testo": keys.open(line) == (1, value("testo")),
        "riga rinumerata rifiutata": keys.open(changed) is None,
        "altro codice rifiutato": Keys(bytes(16)).open(line) is None,
    }
    for name, passed in checks.items():
        print("ok    " if passed else "ERRORE", name)
    return 0 if all(checks.values()) else 1


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("file", nargs="?")
    parser.add_argument("--show", action="store_true")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        return self_test()
    if not args.file:
        parser.error("indica il file del diario")
    try:
        keys = Keys(entropy_from(getpass.getpass("12 parole di un diario di PROVA: ")))
    except (ValueError, RuntimeError) as error:
        print(error, file=sys.stderr)
        return 1
    lines = pathlib.Path(args.file).read_text(encoding="ascii", errors="replace").split("\n")
    if lines[0] != f"SCBB-DIARIO;1;{keys.name}":
        print("Intestazione diversa: questo codice e' di un altro diario?", file=sys.stderr)
    good, bad, seen = 0, 0, set()
    for line in lines[1:]:
        if not line:
            continue
        record = keys.open(line)
        if record is None:
            bad += 1
            continue
        good += 1
        seen.add(record[0])
        if args.show:
            print(record[1])
    print(f"righe aperte {good}, rovinate o estranee {bad}, numeri mancanti {max(seen, default=0) - len(seen)}")
    return 0 if good and not bad else 1


if __name__ == "__main__":
    sys.exit(main())

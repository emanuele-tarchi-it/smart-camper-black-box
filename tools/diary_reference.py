#!/usr/bin/env python3
"""Riferimento per chi scrivera' l'app: apre un diario SCBB come descritto in docs/m3-privacy.md.

NON e' l'app e non va usato con il codice di un diario vero: le parole passano da un computer.
Non usa il codice del firmware, tranne l'elenco delle parole. Non usa la rete, non scrive file
sulla microSD e non salva il codice. Serve PyNaCl, che contiene gia' libsodium:

  python -m pip install --only-binary :all: -r tools/requirements-diary.txt

  diary_reference.py --self-test          controlla il vettore pubblicato e un file di prova
  diary_reference.py CARTELLA             cerca in /scbb il file di quel codice e conta le righe
  diary_reference.py FILE.dia             lo stesso, con un file preciso
  diary_reference.py ... --show           mostra anche il contenuto: posizioni comprese
"""
import argparse
import base64
import getpass
import hashlib
import hmac
import pathlib
import re
import struct
import sys
import tempfile

try:
    from nacl.exceptions import CryptoError
    from nacl.public import PrivateKey, SealedBox
except ImportError:
    sys.exit("Manca PyNaCl: python -m pip install --only-binary :all: -r tools/requirements-diary.txt")

ROOT = pathlib.Path(__file__).resolve().parent.parent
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
        main = hashlib.blake2b(entropy, digest_size=32, key=b"SCBB diario chiave v1").digest()
        self.mac = subkey(main, 2, b"scbbmac1")
        # crypto_box_seed_keypair
        secret = PrivateKey(hashlib.sha512(subkey(main, 1, b"scbbbox1")).digest()[:32])
        self.public = bytes(secret.public_key)
        self.box = SealedBox(secret)  # crypto_box_seal_open
        self.name = hashlib.blake2b(self.public, digest_size=16).hexdigest()[:8]

    def open(self, line, outer="E1", start="S1"):
        """Una riga E1 -> (numero, testo), oppure None se e' rovinata o estranea.

        Le correzioni dell'app (docs/m5-app.md) usano outer e start "C1".
        """
        try:
            tag, number, sealed64, mac64 = line.split(";")
            mac = hmac.new(self.mac, line.rsplit(";", 1)[0].encode(), hashlib.sha512).digest()[:32]
            sealed = base64.urlsafe_b64decode(sealed64 + "=" * (-len(sealed64) % 4))
            if tag != outer or not hmac.compare_digest(mac, base64.urlsafe_b64decode(mac64 + "=")):
                return None
            padded = self.box.decrypt(sealed)
            data = padded.rstrip(b"\0")
            if len(padded) % BLOCK or not data.endswith(b"\x80"):
                return None
            text = data[:-1].decode("ascii")
            version, inner = text.split(";")[:2]
            return (int(number), text) if version == start and inner == number else None
        except (ValueError, IndexError, CryptoError):
            return None


def read_diary(path, keys, show=False):
    """(aperte, rovinate, mancanti), oppure None se la prima riga e' di un altro diario."""
    lines = path.read_text(encoding="ascii", errors="replace").split("\n")
    if lines[0] != f"SCBB-DIARIO;1;{keys.name}":
        return None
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
        if show:
            print(record[1])
    return good, bad, max(seen, default=0) - len(seen)


def diary_file(place, keys):
    """Il file di questo codice, se viene indicata una cartella o la radice della scheda."""
    if not place.is_dir():
        return place
    for folder in (place, place / "scbb"):
        if (folder / f"{keys.name}.dia").is_file():
            return folder / f"{keys.name}.dia"
    raise ValueError("in questa cartella non c'e' il diario di questo codice")


def ask_code():
    """Una parola alla volta, senza mostrarla. Alla prima si puo' anche dare tutto il codice."""
    known = set(word_list())
    words = []
    print("Codice di un diario di PROVA. Quello che scrivi non compare: dopo ogni parola premi Invio.")
    while len(words) < 12:
        typed = getpass.getpass(f"Parola {len(words) + 1} di 12: ").lower().split()
        if not words and len(typed) > 1:
            return entropy_from(" ".join(typed))
        if len(typed) == 1 and typed[0] in known:
            words += typed
        else:
            print("  non e' nell'elenco: riscrivila")
    return entropy_from(" ".join(words))


def self_test():
    doc = (ROOT / "docs/m3-privacy.md").read_text(encoding="utf-8")
    value = lambda name: re.search(rf"^{name}\s*=\s*(.+)$", doc, re.M).group(1).strip()
    entropy = entropy_from(value("codice"))
    keys = Keys(entropy)
    line = value("riga")
    changed = line.replace("E1;1;", "E1;2;", 1)
    with tempfile.TemporaryDirectory() as folder:  # dati pubblici, non un diario vero
        path = pathlib.Path(folder) / f"{keys.name}.dia"
        path.write_bytes(f"SCBB-DIARIO;1;{keys.name}\n{line}\n".encode())
        whole = read_diary(diary_file(pathlib.Path(folder), keys), keys)
        path.write_bytes(f"SCBB-DIARIO;1;{keys.name}\n{changed}\n{line}\n".encode())
        damaged = read_diary(path, keys)
        foreign = read_diary(path, Keys(bytes(16)))
    checks = {
        "entropia": entropy.hex() == value("entropia"),
        "chiave pubblica": keys.public.hex() == value("pubblica"),
        "chiave del MAC": keys.mac.hex() == value("mac"),
        "nome del file": keys.name == value("nome"),
        "testo": keys.open(line) == (1, value("testo")),
        "riga rinumerata rifiutata": keys.open(changed) is None,
        "altro codice rifiutato": Keys(bytes(16)).open(line) is None,
        "file intero": whole == (1, 0, 0),
        "file con una riga rovinata": damaged == (1, 1, 0),
        "file di un altro diario rifiutato": foreign is None,
    }
    for name, passed in checks.items():
        print("ok    " if passed else "ERRORE", name)
    return 0 if all(checks.values()) else 1


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("place", nargs="?", metavar="CARTELLA_O_FILE")
    parser.add_argument("--show", action="store_true")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        return self_test()
    if not args.place:
        parser.error("indica la microSD, la cartella o il file del diario")
    place = pathlib.Path(args.place)
    if not place.exists():  # prima di far scrivere le parole
        print("cartella o file non trovato", file=sys.stderr)
        return 1
    try:
        keys = Keys(ask_code())
        result = read_diary(diary_file(place, keys), keys, args.show)
    except ValueError as error:
        print(error, file=sys.stderr)
        return 1
    except OSError:
        print("file non leggibile", file=sys.stderr)
        return 1
    if result is None:
        print("la prima riga e' di un altro diario: codice o file sbagliato", file=sys.stderr)
        return 1
    good, bad, missing = result
    print(f"righe aperte {good}, rovinate o estranee {bad}, numeri mancanti {missing}")
    if good + bad == 0:
        print("il file non contiene ancora eventi: registrane uno e riprova")
    return 0 if good and not bad and not missing else 1


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        sys.exit("\ninterrotto")

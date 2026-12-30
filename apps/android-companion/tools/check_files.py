#!/usr/bin/env python3
"""Diari di prova e controllo delle correzioni, con PyNaCl e non con il codice dell'app.

Codice pubblico di docs/m3-privacy.md, posizioni in mezzo all'oceano, orari e spese inventati: mai dati veri.

  check_files.py make CARTELLA     crea il diario di prova da copiare sul telefono
  check_files.py check FILE.scbc   riapre un file di correzioni di quel diario
  check_files.py phone FILE.dia    riapre il diario scritto dal telefono
  check_files.py archive FILE.scbb riapre una copia completa: docs/scbb-file.md
"""
import base64
import hashlib
import hmac
import json
import pathlib
import re
import sys
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools"))
from diary_reference import Keys, entropy_from  # noqa: E402
from nacl.public import PublicKey, SealedBox  # noqa: E402

CODE = re.search(r"^codice\s*=\s*(.+)$", (ROOT / "docs/m3-privacy.md").read_text(encoding="utf-8"), re.M).group(1).strip()
KEYS = Keys(entropy_from(CODE))
T = 1800000000
# Un viaggio chiuso con due rifornimenti, uno completo; poi un viaggio in corso.
STORY = [
    f"{T};RF;p=5000000,-12500000;o=100000000",                 # 1 pieno, completo
    "0;RD;r=1;l=6000;c=10800;k=100000;f=1",                    # 2
    f"{T + 600};DP;p=5000000,-12500000;o=100000000",           # 3 viaggio 1
    f"{T + 7800};ST;p=5100000,-12600000;o=100120500",          # 4 sosta di 30 minuti
    f"{T + 7800};RF;p=5100000,-12600000;o=100120500",          # 5 da completare
    f"{T + 9600};DP;p=5100000,-12600000;o=100120500",          # 6
    f"{T + 16800};ST;p=5200000,-12700000;o=100250000",         # 7 arrivo
    "0;TE",                                                    # 8
    f"{T + 86400};DP;m=1160;p=5200000,-12700000;o=100250000",  # 9 viaggio 2, aperto
    f"{T + 90000};RF;p=5300000,-12800000;o=100300000",         # 10 da completare
]


def b64(data):
    return base64.urlsafe_b64encode(data).decode().rstrip("=")


def mac(signed):
    return b64(hmac.new(KEYS.mac, signed.encode(), hashlib.sha512).digest()[:32])


def seal(number, body):
    data = f"S1;{number};{body}".encode() + b"\x80"
    data += bytes(-len(data) % 128)
    signed = f"E1;{number};{b64(SealedBox(PublicKey(KEYS.public)).encrypt(data))}"
    return f"{signed};{mac(signed)}"


def make(folder):
    folder.mkdir(parents=True, exist_ok=True)
    lines = [f"SCBB-DIARIO;1;{KEYS.name}"] + [seal(n, body) for n, body in enumerate(STORY, 1)]
    (folder / f"{KEYS.name}.dia").write_bytes(("\n".join(lines) + "\n").encode())
    (folder / "codice-di-prova.txt").write_bytes(
        ("Codice PUBBLICO, solo per questo diario di prova. Non usarlo mai per un diario vero.\r\n\r\n" + CODE + "\r\n").encode())
    print(f"creato {KEYS.name}.dia, {len(STORY)} righe")


def archive(path):
    with zipfile.ZipFile(path) as file:
        if file.testzip() or file.namelist()[0] != "manifest.json" or {i.compress_type for i in file.infolist()} != {zipfile.ZIP_STORED}:
            sys.exit("ZIP non valido")
        manifest = json.loads(file.read("manifest.json"))
        if (manifest["format"], manifest["version"], manifest["diary"]) != ("scbb", "0.1.0", KEYS.name):
            sys.exit("manifest non valido")
        for item in manifest["files"]:
            data = file.read(item["path"])
            if (len(data), hashlib.sha256(data).hexdigest()) != (item["bytes"], item["sha256"]):
                sys.exit(f"{item['path']}: impronta sbagliata")
            print(item["type"], item["path"], len(data))
        first = file.read(f"vault/{KEYS.name}.dia").decode("ascii").splitlines()
        if first[0] != f"SCBB-DIARIO;1;{KEYS.name}" or not all(KEYS.open(line) for line in first[1:]):
            sys.exit("diario non valido")
        check_text(file.read(f"vault/{KEYS.name}-correzioni.scbc").decode("ascii"))


def phone(path):
    first, *lines = path.read_text(encoding="ascii").splitlines()
    records = [KEYS.open(line) for line in lines]
    if first != f"SCBB-DIARIO;1;{KEYS.name}" or not records or not all(records):
        sys.exit("diario del telefono non valido")
    for expected, (number, text) in enumerate(records, 1):
        if number != expected or ";a=1" not in text:
            sys.exit(f"riga {number} non valida")
    print(f"diario del telefono: {len(records)} righe aperte")


def check(path):
    check_text(path.read_text(encoding="ascii"))


def check_text(text):
    lines = text.splitlines()
    if lines[0] != f"SCBB-CORREZIONI;1;{KEYS.name}":
        sys.exit("intestazione sbagliata")
    texts = []
    for expected, line in enumerate(lines[1:], 1):
        tag, number, sealed, got = line.split(";")
        if tag != "C1" or int(number) != expected or got != mac(line.rsplit(";", 1)[0]):
            sys.exit(f"riga {expected} non valida")
        padded = KEYS.box.decrypt(base64.urlsafe_b64decode(sealed + "=" * (-len(sealed) % 4)))
        text = padded.rstrip(b"\0")
        if len(padded) % 128 or text[-1:] != b"\x80" or not text.startswith(f"C1;{number};".encode()):
            sys.exit(f"testo {expected} non valido")
        texts.append(text[:-1].decode("ascii"))
    if not texts or not texts[-1].endswith(";FI"):
        sys.exit("manca la riga finale")
    print("\n".join(texts))


if __name__ == "__main__":
    if len(sys.argv) != 3 or sys.argv[1] not in ("make", "check", "archive", "phone"):
        sys.exit(__doc__)
    {"make": make, "check": check, "archive": archive, "phone": phone}[sys.argv[1]](pathlib.Path(sys.argv[2]))

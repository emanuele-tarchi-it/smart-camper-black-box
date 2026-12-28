"""Diari di prova, scritti con PyNaCl e non con il codice dell'app. Codice pubblico, posizioni in
mezzo all'oceano, orari e spese inventati: mai dati veri."""
import base64
import hashlib
import hmac
import pathlib
import re
import sys

from nacl.public import PublicKey, SealedBox

ROOT = pathlib.Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from diary_reference import Keys, entropy_from, word_list  # noqa: E402

DOC = (ROOT / "docs/m3-privacy.md").read_text(encoding="utf-8")


def vector(name):
    return re.search(rf"^{name}\s*=\s*(.+)$", DOC, re.M).group(1).strip()


CODE = vector("codice")
KEYS = Keys(entropy_from(CODE))


def code_for(entropy):
    bits = "".join(f"{b:08b}" for b in entropy) + f"{hashlib.sha256(entropy).digest()[0] >> 4:04b}"
    words = word_list()
    return " ".join(words[int(bits[i:i + 11], 2)] for i in range(0, 132, 11))


OTHER_CODE = code_for(bytes(range(50, 66)))
OTHER_KEYS = Keys(entropy_from(OTHER_CODE))


def b64(data):
    return base64.urlsafe_b64encode(data).decode().rstrip("=")


def seal(keys, number, text, outer="E1"):
    data = text.encode() + b"\x80"
    data += bytes(-len(data) % 128)
    signed = f"{outer};{number};{b64(SealedBox(PublicKey(keys.public)).encrypt(data))}"
    return f"{signed};{b64(hmac.new(keys.mac, signed.encode(), hashlib.sha512).digest()[:32])}"


def lines_of(bodies, keys=KEYS):
    return [seal(keys, n, f"S1;{n};{body}") for n, body in enumerate(bodies, 1)]


def diary(lines, keys=KEYS):
    return ("\n".join([f"SCBB-DIARIO;1;{keys.name}", *lines]) + "\n").encode("latin-1")


T = 1800000000


def energy(bodies, keys=KEYS, first=1):
    """Un file .ene. bodies: testo dopo il numero."""
    lines = [seal(keys, n, f"W1;{n};{body}", "W1") for n, body in enumerate(bodies, first)]
    return ("\n".join([f"SCBB-ENERGIA;1;{keys.name}", *lines]) + "\n").encode()


def energy_story():
    """Tre giorni inventati: scarica di notte, carica di giorno. L'ora arriva solo dalla quarta riga."""
    bodies, left = [], 120000
    for i in range(3 * 288):
        charging = 96 <= i % 288 < 192
        gain = 1500 if charging else -500  # mAh in 5 minuti
        left += gain
        session = i // 288 * 86400 + (0 if i % 288 < 96 else 28800 if charging else 57600)
        inside, outside = (max(0, gain), max(0, -gain))
        bodies.append(f"{T + (i + 1) * 300 if i >= 3 else 0};CA;b=1;u={(i + 1) * 300};d=300,{300 if i % 50 else 150};"
                      f"z={1 if charging else 2},{session};s={left // 3200},{left};v=13200;w={gain * 150},{gain * 160};"
                      f"e={inside * 13},{outside * 13};a={inside},{outside};t=180,215;c=3300,3312,12;p=0,3,12")
    return bodies


# Un viaggio chiuso con due rifornimenti, uno completo; poi un viaggio in corso.
STORY = [
    f"{T};RF;p=5000000,-12500000;o=100000000",                      # 1 pieno, completo
    "0;RD;r=1;l=6000;c=10800;k=100000;f=1",                         # 2
    f"{T + 600};DP;p=5000000,-12500000;o=100000000",                # 3 viaggio 1
    f"{T + 7800};ST;p=5100000,-12600000;o=100120500",               # 4 sosta di 30 minuti
    f"{T + 7800};RF;p=5100000,-12600000;o=100120500",               # 5 da completare
    f"{T + 9600};DP;p=5100000,-12600000;o=100120500",               # 6
    f"{T + 16800};ST;p=5200000,-12700000;o=100250000",              # 7 arrivo
    "0;TE",                                                         # 8
    f"{T + 86400};DP;m=1160;p=5200000,-12700000;o=100250000",       # 9 viaggio 2, aperto
    f"{T + 90000};RF;p=5300000,-12800000;o=100300000",              # 10 da completare
]

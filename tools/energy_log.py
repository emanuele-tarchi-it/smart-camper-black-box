#!/usr/bin/env python3
"""Apre il registro energia SCBB (.ene) e lo esporta. Formato: docs/energy-log-format.md

Come diary_reference.py e' un riferimento scritto dalla pagina, non dal codice del firmware. Da usare
SOLO con diari di prova: le parole passano da un computer. Non usa la rete e non scrive sulla microSD.

  energy_log.py --self-test
  energy_log.py CARTELLA_O_FILE.ene... --out CARTELLA    scrive energia.csv, sessioni.csv, energia.json
"""
import argparse
import base64
import datetime
import hashlib
import hmac
import json
import pathlib
import re
import sys
import tempfile

from diary_reference import BLOCK, ROOT, Keys, ask_code, entropy_from
from nacl.exceptions import CryptoError
from nacl.public import PublicKey, SealedBox

PHASES = ("riposo", "carica", "scarica")
# campo -> nomi dei valori, in ordine
FIELDS = {
    "b": ["accensione"], "u": ["fine_s"], "d": ["durata_s", "osservati_s"], "z": ["fase", "sessione_s"],
    "s": ["soc", "residui_mah"], "v": ["media_mv"], "w": ["min_mw", "max_mw"], "e": ["entrati_mwh", "usciti_mwh"],
    "a": ["entrati_mah", "usciti_mah"], "t": ["temp_min_dc", "temp_max_dc"],
    "c": ["cella_min_mv", "cella_max_mv", "delta_max_mv"], "p": ["protezioni", "mos", "cicli"],
}
REQUIRED = "budzsvweap"


def b64(data):
    return base64.urlsafe_b64encode(data).decode().rstrip("=")


def unb64(text):
    return base64.urlsafe_b64decode(text + "=" * (-len(text) % 4))


def mac_of(keys, signed):
    return hmac.new(keys.mac, signed.encode(), hashlib.sha512).digest()[:32]


def seal(keys, number, text):
    data = text.encode() + b"\x80"
    data += bytes(-len(data) % BLOCK)
    signed = f"W1;{number};{b64(SealedBox(PublicKey(keys.public)).encrypt(data))}"
    return f"{signed};{b64(mac_of(keys, signed))}"


def open_line(keys, line):
    """Una riga W1 -> testo, oppure None."""
    try:
        tag, number, sealed, mac = line.split(";")
        if tag != "W1" or not hmac.compare_digest(mac_of(keys, line.rsplit(";", 1)[0]), unb64(mac)):
            return None
        padded = keys.box.decrypt(unb64(sealed))
        data = padded.rstrip(b"\0")
        if len(padded) % BLOCK or not data.endswith(b"\x80"):
            return None
        text = data[:-1].decode("ascii")
        return text if text.startswith(f"W1;{number};") else None
    except (ValueError, CryptoError):
        return None


def parse(text):
    """Testo di una riga -> dizionario, None se e' di un tipo sconosciuto."""
    parts = text.split(";")
    if len(parts) < 4 or parts[3] != "CA":
        return None
    row = {"numero": int(parts[1]), "utc": int(parts[2]) or None}
    seen = set()
    for part in parts[4:]:
        key, _, values = part.partition("=")
        if key in FIELDS:
            row.update(zip(FIELDS[key], map(int, values.split(","))))
            seen.add(key)
    return row if seen >= set(REQUIRED) and row["fase"] in range(3) else None


def read_files(paths, keys):
    rows, bad, unknown = {}, 0, 0
    for path in paths:
        lines = path.read_text(encoding="ascii", errors="replace").split("\n")
        if lines[0] != f"SCBB-ENERGIA;1;{keys.name}":
            raise ValueError(f"{path.name}: non e' il registro energia di questo codice")
        for line in filter(None, lines[1:]):
            text = open_line(keys, line)
            if text is None:
                bad += 1
                continue
            row = parse(text)
            if row is None:
                unknown += 1
            else:
                rows.setdefault(row["numero"], row)
    return date([rows[n] for n in sorted(rows)]), bad, unknown


def date(rows):
    """Il GPS puo' trovare l'ora tardi: la riga piu' vicina della stessa accensione data le altre."""
    for boot in {r["accensione"] for r in rows}:
        group = [r for r in rows if r["accensione"] == boot]
        known = [r for r in group if r["utc"]]
        for r in group:
            if not r["utc"] and known:
                near = min(known, key=lambda k: abs(k["fine_s"] - r["fine_s"]))
                r["utc"] = near["utc"] + r["fine_s"] - near["fine_s"]
    return rows


def sessions(rows):
    found = {}
    for r in rows:
        key = (r["accensione"], r["sessione_s"], r["fase"])
        s = found.setdefault(key, {
            "accensione": key[0], "tipo": PHASES[r["fase"]], "inizio_s": key[1], "inizio_utc": None, "fine_utc": None,
            "osservati_s": 0, "soc_iniziale": r["soc"], "entrati_mwh": 0, "usciti_mwh": 0, "entrati_mah": 0, "usciti_mah": 0,
            "potenza_max_mw": 0})
        for name in ("osservati_s", "entrati_mwh", "usciti_mwh", "entrati_mah", "usciti_mah"):
            s[name] += r[name]
        s["durata_s"] = r["fine_s"] - key[1]
        s["soc_finale"] = r["soc"]
        s["potenza_max_mw"] = max(s["potenza_max_mw"], abs(r["min_mw"]), abs(r["max_mw"]))
        if r["utc"]:
            s["inizio_utc"], s["fine_utc"] = r["utc"] - r["fine_s"] + key[1], r["utc"]
    return list(found.values())


def iso(utc):
    return datetime.datetime.fromtimestamp(utc, datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ") if utc else ""


def cell(value):
    return "" if value is None else str(value).replace(".", ",") if isinstance(value, float) else str(value)


def csv(header, rows):  # come le altre esportazioni: si apre in Excel italiano
    return "\ufeff" + "".join(";".join(map(cell, row)) + "\r\n" for row in [header, *rows])


def energy_csv(rows):
    scaled = lambda r, name, by: r[name] / by if name in r else None
    return csv(["riga", "fine_utc", "accensione", "fine_s", "durata_s", "osservati_s", "fase", "soc", "ah_residui", "volt",
                "watt_min", "watt_max", "wh_entrati", "wh_usciti", "ah_entrati", "ah_usciti", "temp_min", "temp_max",
                "cella_min_mv", "cella_max_mv", "delta_max_mv", "protezioni", "mos", "cicli"],
               [[r["numero"], iso(r["utc"]), r["accensione"], r["fine_s"], r["durata_s"], r["osservati_s"], PHASES[r["fase"]],
                 r["soc"], r["residui_mah"] / 1000, r["media_mv"] / 1000, r["min_mw"] / 1000, r["max_mw"] / 1000,
                 r["entrati_mwh"] / 1000, r["usciti_mwh"] / 1000, r["entrati_mah"] / 1000, r["usciti_mah"] / 1000,
                 scaled(r, "temp_min_dc", 10), scaled(r, "temp_max_dc", 10), r.get("cella_min_mv"), r.get("cella_max_mv"),
                 r.get("delta_max_mv"), r["protezioni"], r["mos"], r["cicli"]] for r in rows])


def sessions_csv(rows):
    return csv(["tipo", "inizio_utc", "fine_utc", "accensione", "inizio_s", "durata_s", "osservati_s", "soc_iniziale",
                "soc_finale", "wh_entrati", "wh_usciti", "ah_entrati", "ah_usciti", "watt_max"],
               [[s["tipo"], iso(s["inizio_utc"]), iso(s["fine_utc"]), s["accensione"], s["inizio_s"], s["durata_s"],
                 s["osservati_s"], s["soc_iniziale"], s["soc_finale"], s["entrati_mwh"] / 1000, s["usciti_mwh"] / 1000,
                 s["entrati_mah"] / 1000, s["usciti_mah"] / 1000, s["potenza_max_mw"] / 1000] for s in sessions(rows)])


def export(rows, name, out):
    out.mkdir(parents=True, exist_ok=True)
    tree = {"formato": "scbb-energia", "versione": 1, "cifrato": False, "diario": name, "tratti": rows, "sessioni": sessions(rows)}
    (out / "energia.csv").write_bytes(energy_csv(rows).encode())
    (out / "sessioni.csv").write_bytes(sessions_csv(rows).encode())
    (out / "energia.json").write_bytes((json.dumps(tree, indent=2) + "\n").encode())


def self_test():
    doc = (ROOT / "docs/m3-privacy.md").read_text(encoding="utf-8")
    vector = lambda text, name: re.search(rf"^{name}\s*=\s*(.+)$", text, re.M).group(1).strip()
    keys = Keys(entropy_from(vector(doc, "codice")))
    published = vector((ROOT / "docs/energy-log-format.md").read_text(encoding="utf-8"), "testo")
    published_line = vector((ROOT / "docs/energy-log-format.md").read_text(encoding="utf-8"), "riga")
    texts = [published,
             "W1;2;0;CA;b=1;u=600;d=300,300;z=1,300;s=88,281000;v=13500;w=0,130000;e=10000,0;a=750,0;p=0,3,12",
             "W1;3;0;CA;b=1;u=900;d=300,150;z=1,300;s=89,284000;v=13500;w=0,140000;e=5000,0;a=375,0;p=0,3,12;x=9"]
    lines = [seal(keys, n, text) for n, text in enumerate(texts, 1)]
    with tempfile.TemporaryDirectory() as folder:
        path = pathlib.Path(folder) / f"{keys.name}-001.ene"
        path.write_text("\n".join([f"SCBB-ENERGIA;1;{keys.name}", lines[0], lines[1], lines[1][:200], lines[2]]) + "\n")
        rows, bad, unknown = read_files([path], keys)
        export(rows, keys.name, pathlib.Path(folder) / "out")
        text = (pathlib.Path(folder) / "out/sessioni.csv").read_text(encoding="utf-8-sig")
    found = sessions(rows)
    checks = {
        "riga pubblicata": open_line(keys, published_line) == published,
        "righe": [r["numero"] for r in rows] == [1, 2, 3] and bad == 1 and unknown == 0,
        "ora ricavata dalla stessa accensione": rows[2]["utc"] == rows[0]["utc"] + 600,
        "sessioni": [s["tipo"] for s in found] == ["scarica", "carica"],
        "somme": found[1]["entrati_mwh"] == 15000 and found[1]["osservati_s"] == 450 and found[1]["durata_s"] == 600,
        "csv con la virgola": ";15,0;0,0;1,125;" in text,
        "una riga del diario non passa": open_line(keys, vector(doc, "riga")) is None,
        "altro codice rifiutato": open_line(Keys(bytes(16)), lines[0]) is None,
    }
    for name, passed in checks.items():
        print("ok    " if passed else "ERRORE", name)
    return 0 if all(checks.values()) else 1


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("places", nargs="*", metavar="CARTELLA_O_FILE", type=pathlib.Path)
    parser.add_argument("--out", type=pathlib.Path)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        return self_test()
    if not args.places or not args.out:
        parser.error("servono il registro energia e --out")
    try:
        keys = Keys(ask_code())
        paths = [p for place in args.places
                 for p in (sorted(place.glob(f"{keys.name}-*.ene")) if place.is_dir() else [place])]
        if not paths:
            raise ValueError("nessun registro energia di questo codice")
        rows, bad, unknown = read_files(paths, keys)
        export(rows, keys.name, args.out)
    except (ValueError, OSError) as error:
        print(error, file=sys.stderr)
        return 1
    print(f"tratti {len(rows)}, righe rovinate {bad}, di tipo sconosciuto {unknown}. I file esportati NON sono cifrati.")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        sys.exit("\ninterrotto")

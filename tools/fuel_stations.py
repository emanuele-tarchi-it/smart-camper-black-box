#!/usr/bin/env python3
"""Scarica i distributori da OpenStreetMap e scrive il file per la microSD di SCBB.

Basta Python: niente da installare. Formato, licenza e limiti: docs/m4-fuel-stations.md

  fuel_stations.py E:\\ IT SM VA          Paesi indicati, nella cartella scbb della scheda E:
  fuel_stations.py E:\\ --json FILE...    da risposte di Overpass gia' scaricate
  fuel_stations.py --check FILE.scbf     controlla un file e ne mostra i dati
  fuel_stations.py --near FILE.scbf      chiede un punto e dice quanto dista il distributore piu' vicino
  fuel_stations.py --self-test           controlla il file di prova pubblicato

Dati (c) OpenStreetMap contributors, licenza ODbL 1.0: https://www.openstreetmap.org/copyright
"""
import argparse
import bisect
import datetime
import gzip
import json
import math
import os
import pathlib
import re
import struct
import sys
import tempfile
import time
import urllib.error
import urllib.parse
import urllib.request
import zlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
SERVER = "https://overpass-api.de/api/interpreter"
AGENT = "SCBB-fuel-stations/1 (+https://github.com/emanuele-tarchi-it/smart-camper-black-box)"
ATTRIBUTION = "(c) OpenStreetMap contributors ODbL openstreetmap.org/copyright"  # al massimo 64 byte
NAME = "distributori.scbf"
LICENCE_NAME = "distributori-licenza.txt"
CELL = 1000000  # 0,1 gradi in decimilionesimi
HEADER = struct.Struct("<4sB3xIIII64s")  # seguita dal suo CRC32
HEADER_SIZE = HEADER.size + 4
CLOSED = {"private", "no"}


class Problem(Exception):
    """Errore da mostrare all'utente senza dettagli interni."""


# --- Dati di OpenStreetMap ------------------------------------------------------------------
def query(country):
    return (f'[out:json][timeout:300];area["ISO3166-1"="{country}"][admin_level=2]->.paese;'
            'nwr["amenity"="fuel"](area.paese);out center;')


def download(country, server):
    request = urllib.request.Request(server, urllib.parse.urlencode({"data": query(country)}).encode(),
                                     {"User-Agent": AGENT, "Accept-Encoding": "gzip"})
    for wait in (30, 90, None):
        try:
            with urllib.request.urlopen(request, timeout=360) as answer:
                data = answer.read()
                return gzip.decompress(data) if answer.headers.get("Content-Encoding") == "gzip" else data
        except urllib.error.HTTPError as error:
            if error.code not in (429, 502, 503, 504) or wait is None:
                raise Problem(f"{country}: il server risponde con errore {error.code}. Riprova piu' tardi.") from None
        except (OSError, EOFError, zlib.error):
            if wait is None:
                raise Problem(f"{country}: scaricamento non riuscito. Controlla la rete e riprova.") from None
        print(f"  server occupato, riprovo tra {wait} secondi")
        time.sleep(wait)


def parse(raw, label):
    """Risposta di Overpass -> (data dei dati, punti in decimilionesimi di grado, esclusi)."""
    try:
        answer = json.loads(raw)
        elements = answer["elements"]
        stamp = datetime.datetime.strptime(answer["osm3s"]["timestamp_osm_base"], "%Y-%m-%dT%H:%M:%SZ")
        created = int(stamp.replace(tzinfo=datetime.timezone.utc).timestamp())
    except (ValueError, KeyError, TypeError):
        raise Problem(f"{label}: non e' una risposta JSON completa di Overpass") from None
    if answer.get("remark"):  # Overpass segnala cosi' i risultati interrotti a meta'
        raise Problem(f"{label}: il server si e' fermato prima della fine, dati incompleti. Riprova piu' tardi.")
    points, skipped = [], 0
    for element in elements:
        tags = element.get("tags", {})
        if tags.get("amenity") != "fuel":
            continue
        if any(tags.get(key) in CLOSED for key in ("access", "motor_vehicle", "motorcar")):
            skipped += 1
            continue
        place = element if element.get("type") == "node" else element.get("center", {})
        if "lat" not in place or "lon" not in place:
            skipped += 1
            continue
        points.append((round(place["lat"] * 1e7), round(place["lon"] * 1e7)))
    if not points:
        raise Problem(f"{label}: nessun distributore. Il codice del Paese e' giusto?")
    return created, points, skipped


# --- File ---------------------------------------------------------------------------------------
def build(created, points, attribution=ATTRIBUTION):
    stations = set()
    for lat, lon in points:
        if not -900000000 <= lat <= 900000000 or not -1800000000 <= lon <= 1800000000:
            raise Problem("coordinate impossibili nei dati")
        lat = min(lat + 900000000, 1799999999)
        lon = (lon + 1800000000) % 3600000000
        stations.add((lat // CELL * 3600 + lon // CELL, lat % CELL * 65536 // CELL, lon % CELL * 65536 // CELL))
    ordered = sorted(stations)
    index, body, last = bytearray(), bytearray(), None
    for number, (cell, down, across) in enumerate(ordered):
        if cell != last:
            index += struct.pack("<II", cell, number)
            last = cell
        body += struct.pack("<HH", down, across)
    text = attribution.encode("ascii")
    if not 0 < len(text) <= 64:
        raise ValueError("attribuzione assente o troppo lunga")
    content = bytes(index + body)
    header = HEADER.pack(b"SCBF", 1, len(index) // 8, len(ordered), created, zlib.crc32(content), text)
    return header + struct.pack("<I", zlib.crc32(header)) + content


class Stations:
    """Lettore, con gli stessi controlli del firmware."""

    def __init__(self, data):
        if len(data) < HEADER_SIZE:
            raise Problem("file troppo corto")
        magic, version, cells, count, self.created, body, text = HEADER.unpack_from(data)
        content = data[HEADER_SIZE:]
        if (magic != b"SCBF" or version != 1 or zlib.crc32(data[:HEADER.size]) != struct.unpack_from("<I", data, HEADER.size)[0]
                or len(content) != cells * 8 + count * 4 or zlib.crc32(content) != body or not text.strip(b"\0")):
            raise Problem("file rovinato, incompleto o di un altro formato")
        self.attribution = text.rstrip(b"\0").decode("ascii")
        self.count = count
        index = list(struct.iter_unpack("<II", content[:cells * 8]))
        self.cells, starts = [c for c, _ in index], [s for _, s in index] + [count]
        if self.cells != sorted(set(self.cells)) or starts != sorted(starts):
            raise Problem("indice del file non ordinato")
        self.starts, self.body = starts, content[cells * 8:]

    def nearest(self, lat, lon, limit=5000):
        """Metri dal distributore piu' vicino, oppure None."""
        row, column = (lat + 900000000) // CELL, (lon + 1800000000) // CELL
        best = None
        for r in range(max(row - 1, 0), min(row + 2, 1800)):
            for c in range(column - 1, column + 2):
                at = bisect.bisect_left(self.cells, r * 3600 + c % 3600)
                if at == len(self.cells) or self.cells[at] != r * 3600 + c % 3600:
                    continue
                for down, across in struct.iter_unpack("<HH", self.body[self.starts[at] * 4:self.starts[at + 1] * 4]):
                    metres = distance(lat, lon, r * CELL - 900000000 + down * CELL // 65536,
                                      c % 3600 * CELL - 1800000000 + across * CELL // 65536)
                    if metres <= limit and (best is None or metres < best):
                        best = metres
        return best


def distance(lat1, lon1, lat2, lon2):
    scale = math.radians(1e-7)
    east = ((lon2 - lon1 + 1800000000) % 3600000000 - 1800000000) * scale * math.cos((lat1 + lat2) / 2 * scale)
    return 6371008.8 * math.hypot((lat2 - lat1) * scale, east)


def day(created):
    return datetime.datetime.fromtimestamp(created, datetime.timezone.utc).strftime("%Y-%m-%d")


def licence(created, count, places):
    return f"""{NAME}: distributori di carburante per Smart Camper Black Box

Contiene dati di OpenStreetMap: © OpenStreetMap contributors
https://www.openstreetmap.org/copyright

Questo file è un database derivato, disponibile con la Open Database License (ODbL) 1.0:
https://opendatacommons.org/licenses/odbl/1-0/
This database is made available under the Open Database License 1.0.

Se lo dai ad altri, consegna anche questo testo e mantieni la stessa licenza.

Dati del {day(created)}, {count} distributori. Origine: {places}
Modifiche: tenute solo le coordinate degli oggetti amenity=fuel, esclusi quelli privati o chiusi alle auto,
arrotondate a circa 17 cm. Programma e formato:
https://github.com/emanuele-tarchi-it/smart-camper-black-box (tools/fuel_stations.py, docs/m4-fuel-stations.md)
"""


def replace(path, data):
    """Scrive a parte, rilegge e solo allora sostituisce: il file vecchio resta fino all'ultimo."""
    partial = path.with_name(path.name + ".tmp")
    try:
        with open(partial, "wb") as file:
            file.write(data)
            file.flush()
            os.fsync(file.fileno())
        if partial.read_bytes() != data:
            raise Problem("la scheda non ha conservato i dati scritti")
        os.replace(partial, path)
    except OSError:
        raise Problem("scrittura non riuscita: spazio, protezione o scheda difettosa") from None
    finally:
        partial.unlink(missing_ok=True)


def write(place, created, points, places):
    data = build(created, points)
    count = Stations(data).count
    folder = place if place.name.lower() == "scbb" else place / "scbb"
    try:
        folder.mkdir(exist_ok=True)
    except OSError:
        raise Problem("cartella scbb non creata") from None
    replace(folder / LICENCE_NAME, licence(created, count, places).encode("utf-8"))
    replace(folder / NAME, data)
    print(f"scritti {count} distributori, {len(data)} byte, dati del {day(created)}")
    print(ATTRIBUTION)


# --- Comandi ------------------------------------------------------------------------------------
def convert(place, sources):
    """sources: coppie (nome, funzione che restituisce la risposta)."""
    if not place.is_dir():  # prima di scaricare
        raise Problem("cartella o microSD non trovata")
    oldest, points = None, []
    for label, fetch in sources:
        print(f"{label}...")
        created, found, skipped = parse(fetch(), label)
        print(f"  {len(found)} distributori, {skipped} esclusi")
        oldest = created if oldest is None else min(oldest, created)
        points += found
    write(place, oldest, points, ", ".join(label for label, _ in sources))


def read_file(path):
    try:
        return pathlib.Path(path).read_bytes()
    except OSError:
        raise Problem("file non leggibile") from None


def check(path):
    stations = Stations(read_file(path))
    print(f"file integro: {stations.count} distributori, dati del {day(stations.created)}")
    print(stations.attribution)
    return stations


def near(path):
    stations = check(path)
    typed = re.findall(r"-?\d+(?:\.\d+)?", input("Latitudine, longitudine (resta su questo computer): "))
    if len(typed) != 2 or abs(float(typed[0])) > 90 or abs(float(typed[1])) > 180:
        raise Problem("scrivi due numeri con il punto decimale, per esempio 0.5, -1.25")
    metres = stations.nearest(round(float(typed[0]) * 1e7), round(float(typed[1]) * 1e7))
    print("nessun distributore entro 5 km" if metres is None else f"il piu' vicino e' a {metres:.0f} metri")


def self_test():
    # Risposta INVENTATA, in mezzo all'oceano, con la struttura di quelle di Overpass.
    def element(kind, lat, lon, **tags):
        where = {"lat": lat, "lon": lon}
        return {"type": kind, "id": 1, "tags": {"amenity": "fuel", **tags}, **(where if kind == "node" else {"center": where})}
    answer = {"osm3s": {"timestamp_osm_base": "2027-01-15T08:00:00Z"}, "elements": [
        element("way", 0.25, -0.35), element("node", 0.05, 0.05, name="Inventato"), element("node", 0.05, 0.05),
        element("node", 0.06, 0.05, access="customers"), element("relation", -0.0001, -179.9999),
        element("node", 0.07, 0.07, access="private"), element("node", 0.08, 0.08, motor_vehicle="no"),
        {"type": "node", "id": 2, "lat": 0.09, "lon": 0.09, "tags": {"amenity": "bar"}},
        {"type": "way", "id": 3, "tags": {"amenity": "fuel"}}]}
    created, points, skipped = parse(json.dumps(answer), "prova")
    data = build(created, points)
    doc = (ROOT / "docs/m4-fuel-stations.md").read_text(encoding="utf-8")
    published = "".join(re.search(r"```text\n(5343[0-9a-f\n]+)```", doc).group(1).split())
    firmware = "".join(re.findall(r'"([0-9a-f]{16,})"', (ROOT / "test/test_fuel/test_main.cpp").read_text(encoding="utf-8")))

    def refused(action, *args):
        try:
            action(*args)
        except Problem:
            return True
        return False
    stations = Stations(data)
    with tempfile.TemporaryDirectory() as folder:
        place = pathlib.Path(folder)
        (place / "scbb").mkdir()
        (place / "scbb" / "ABCD.dia").write_bytes(b"non toccare")
        (place / "scbb" / NAME).write_bytes(b"vecchio")
        failed = refused(convert, place, [("prova", lambda: json.dumps({**answer, "remark": "runtime error"}))])
        kept = (place / "scbb" / NAME).read_bytes() == b"vecchio"
        convert(place, [("prova", lambda: json.dumps(answer))])
        written = (place / "scbb" / NAME).read_bytes() == data
        text = (place / "scbb" / LICENCE_NAME).read_text(encoding="utf-8")
        names = sorted(path.name for path in (place / "scbb").iterdir())
    checks = {
        "distributori scelti": (len(points), skipped, stations.count) == (5, 3, 4),
        "file pubblicato nella documentazione": data.hex() == published,
        "lo stesso file nei test del firmware": data.hex() == firmware,
        "ordine dei dati ininfluente": build(created, points[::-1]) == data,
        "distanza": abs(stations.nearest(500000, 500000) - 0) < 0.3 and abs(stations.nearest(510000, 500000) - 111.2) < 0.5,
        "antimeridiano": stations.nearest(0, 1799999000) < 32,
        "lontano da tutto": stations.nearest(300000000, 0) is None,
        "ogni byte rovinato rifiutato": all(refused(Stations, data[:i] + bytes([data[i] ^ 32]) + data[i + 1:])
                                            for i in range(len(data))),
        "ogni file accorciato rifiutato": all(refused(Stations, data[:i]) for i in range(len(data))),
        "risposta incompleta: resta il file vecchio": failed and kept,
        "risposta vuota rifiutata": refused(parse, json.dumps({**answer, "elements": []}), "prova"),
        "scrittura sulla scheda": written and names == ["ABCD.dia", LICENCE_NAME, NAME],
        "attribuzione e licenza": stations.attribution == ATTRIBUTION and "© OpenStreetMap contributors" in text
                                  and "https://opendatacommons.org/licenses/odbl/1-0/" in text,
    }
    for name, passed in checks.items():
        print("ok    " if passed else "ERRORE", name)
    return 0 if all(checks.values()) else 1


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("place", nargs="?", metavar="SCHEDA")
    parser.add_argument("countries", nargs="*", metavar="PAESE", help="codice di due lettere: IT, FR, DE")
    parser.add_argument("--json", nargs="+", metavar="FILE")
    parser.add_argument("--check", metavar="FILE")
    parser.add_argument("--near", metavar="FILE")
    parser.add_argument("--server", default=SERVER)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        return self_test()
    if args.check:
        check(args.check)
        return 0
    if args.near:
        near(args.near)
        return 0
    countries = list(dict.fromkeys(country.upper() for country in args.countries))
    if not args.place or bool(countries) == bool(args.json):
        parser.error("indica la microSD e almeno un Paese, per esempio: E:\\ IT")
    if not all(re.fullmatch("[A-Z]{2}", country) for country in countries):
        parser.error("i Paesi si indicano con due lettere, per esempio IT")
    if args.json:
        sources = [(pathlib.Path(name).name, lambda name=name: read_file(name)) for name in args.json]
    else:
        sources = [(country, lambda country=country: download(country, args.server)) for country in countries]
    convert(pathlib.Path(args.place), sources)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Problem as problem:
        sys.exit(str(problem))
    except KeyboardInterrupt:
        sys.exit("\ninterrotto")

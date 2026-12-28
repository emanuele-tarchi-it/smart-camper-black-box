#!/usr/bin/env python3
"""Controlla che gli esempi sintetici siano coerenti e restino nell'oceano."""
import hashlib
import json
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent / "examples"
errors = []


def check(condition, message):
    if not condition:
        errors.append(message)


def bms_frame_ok(raw):
    if len(raw) < 7 or raw[0] != 0xDD or raw[-1] != 0x77 or len(raw) != raw[3] + 7:
        return False
    return (0x10000 - sum(raw[2:-3])) & 0xFFFF == int.from_bytes(raw[-3:-1], "big")


def in_the_ocean(lat, lon):
    return abs(lat) < 1 and 0 <= lon < 3


for number, line in enumerate((ROOT / "synthetic-bms-frames/frames.jsonl").read_text().splitlines(), 1):
    row = json.loads(line)
    raw = bytes.fromhex(row["frame"])
    check(bms_frame_ok(raw) == row["valid"], f"frames.jsonl:{number}: validita' diversa da quella dichiarata")
    if row["valid"] and raw[1] == 0x03:
        p = raw[4:-3]
        expected = row["expected"]
        check(int.from_bytes(p[0:2], "big") == round(expected["voltage_v"] * 100), f"frames.jsonl:{number}: tensione")
        check(int.from_bytes(p[2:4], "big", signed=True) == round(expected["current_a"] * 100), f"frames.jsonl:{number}: corrente")
        check(p[19] == expected["soc"], f"frames.jsonl:{number}: SOC")

for path in sorted((ROOT / "synthetic-gps-tracks").glob("*.nmea")):
    for number, line in enumerate(path.read_text().splitlines(), 1):
        body, _, given = line[1:].partition("*")
        value = 0
        for char in body:
            value ^= ord(char)
        check(line.startswith("$") and given == f"{value:02X}", f"{path.name}:{number}: checksum")
        fields = body.split(",")
        lat, lon = (fields[3], fields[5]) if fields[0].endswith("RMC") else (fields[2], fields[4])
        if lat:
            check(in_the_ocean(int(lat[:2]) + float(lat[2:]) / 60, int(lon[:3]) + float(lon[3:]) / 60), f"{path.name}:{number}: posizione")

sample = ROOT / "sample-scbb-file"
manifest = json.loads((sample / "manifest.json").read_text())
check(manifest["format"] == "scbb" and manifest["synthetic"] is True, "manifest: formato o dichiarazione mancante")
listed = {entry["path"] for entry in manifest["files"]}
present = {p.relative_to(sample).as_posix() for p in sample.rglob("*") if p.is_file()} - {"manifest.json", "README.md"}
check(listed == present, f"manifest: elenco diverso dai file presenti: {sorted(listed ^ present)}")
for entry in manifest["files"]:
    data = (sample / entry["path"]).read_bytes()
    check(len(data) == entry["bytes"] and hashlib.sha256(data).hexdigest() == entry["sha256"], f"{entry['path']}: impronta")
for path in sample.rglob("*.jsonl"):
    for line in path.read_text().splitlines():
        row = json.loads(line)
        if "pos" in row:
            check(in_the_ocean(*row["pos"]), f"{path.name}: posizione")

print("\n".join(errors) if errors else "Esempi coerenti.")
sys.exit(1 if errors else 0)

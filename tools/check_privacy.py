#!/usr/bin/env python3
"""Cerca segreti e dati personali nei file e nei messaggi di commit.

Uso: python3 tools/check_privacy.py [--history]
Trova gli errori comuni, non sostituisce una lettura attenta.
"""
import re
import subprocess
import sys

RULES = {
    "token o chiave": r"gh[pousr]_[A-Za-z0-9]{20,}|github_pat_\w{20,}|AKIA[0-9A-Z]{16}|AIza[\w-]{30,}"
                      r"|xox[bp]-\w+|sk-[A-Za-z0-9]{20,}|BEGIN [A-Z ]*PRIVATE KEY",
    "password assegnata": r"(?i)\b(password|passwd|wifi_pass|api_?key|secret)\b\s*[=:]\s*[\"'][^\"']{4,}",
    "indirizzo MAC": r"\b(?:[0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}\b",
    "email": r"\b[\w.+-]+@[\w-]+\.(?:com|it|net|org|eu)\b",
    # Latitudini italiane con almeno 4 decimali, o in formato NMEA.
    "posizione in Italia": r"(?<![\d.])(?:3[5-9]|4[0-7])\.\d{4,}|(?<!\d)(?:3[5-9]|4[0-7])\d{2}\.\d{2,},N",
}
ALLOWED = {"aa:bb:cc:dd:ee:ff", "noreply@anthropic.com"}


def git(*args):
    return subprocess.run(("git",) + args, check=True, capture_output=True).stdout.decode("utf-8", "replace")


def scan(name, text):
    found = 0
    for number, line in enumerate(text.splitlines(), 1):
        for label, pattern in RULES.items():
            for match in re.finditer(pattern, line):
                if match.group(0).lower() in ALLOWED:
                    continue
                found += 1
                # Mai stampare il valore trovato: i log della CI sono pubblici.
                print(f"{name}:{number}: possibile {label}")
    return found


def main():
    total = 0
    for path in git("ls-files", "-z").split("\0"):
        if not path or path in ("LICENSE", "tools/check_privacy.py"):
            continue
        with open(path, "rb") as file:
            data = file.read()
        if path.endswith((".webp", ".png", ".jpg", ".jpeg")):
            if b"Exif" in data or b"http://ns.adobe.com/xap" in data:
                print(f"{path}: immagine con metadati")
                total += 1
            continue
        total += scan(path, data.decode("utf-8", "replace"))
    total += scan("messaggi di commit", git("log", "--format=%B"))
    if "--history" in sys.argv:
        total += scan("cronologia", git("log", "--all", "-p", "--format=", "--", ".", ":!LICENSE", ":!tools/check_privacy.py"))
    print("Nessun problema trovato." if total == 0 else f"{total} da controllare.")
    return 1 if total else 0


if __name__ == "__main__":
    sys.exit(main())

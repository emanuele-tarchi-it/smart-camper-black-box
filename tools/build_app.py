#!/usr/bin/env python3
"""Prepara l'app del diario (M5) in build/app. Solo libreria standard, nessuna rete.

  python tools/build_app.py

index.html contiene tutto: si apre anche da solo, con un doppio clic. Gli altri file servono
soltanto a installarla da un indirizzo https. Guida: docs/m5-app.md
"""
import base64
import hashlib
import html
import json
import pathlib
import re
import shutil

ROOT = pathlib.Path(__file__).resolve().parent.parent
APP = ROOT / "app"
VENDOR = {  # versioni e impronte: app/vendor/README.md
    "libsodium-sumo.js": "4af27b44403c8f7585777ffb7574051660192c1f26131883ad01082d5cedb7f3",
    "libsodium-wrappers-sumo.js": "a1e110bd09d7d1147e54ba2f449888dbaffc699a3a8467a6e6812234813a5e42",
    "jsQR.js": "bc40c8a15196236b2314db0856f72ca0b49980cd5413b8c852a7349f5fee0859",
}
SOURCES = ["crypto.js", "diary.js", "files.js", "archive.js", "energy.js", "export.js", "chart.js", "ui.js"]


def text(path):
    return path.read_text(encoding="utf-8").replace("\r\n", "\n")


def word_list():
    words = re.findall(r'"([a-z]+)"', text(ROOT / "lib/vault/WordList.cpp"))
    if len(words) != 2048:
        raise SystemExit("elenco delle parole incompleto")
    return words


def csp_hash(content):
    return "'sha256-" + base64.b64encode(hashlib.sha256(content.encode()).digest()).decode() + "'"


def build(out):
    scripts = []
    for name, expected in VENDOR.items():
        data = (APP / "vendor" / name).read_bytes()
        if hashlib.sha256(data).hexdigest() != expected:
            raise SystemExit(f"{name}: impronta diversa da quella attesa")
        scripts.append(data.decode("utf-8").replace("\r\n", "\n"))
    scripts.append('"use strict";\nconst SCBB_WORDS = ' + json.dumps(word_list()) + ";\n")
    scripts += [text(APP / "js" / name) for name in SOURCES]
    if any("</script" in script.lower() for script in scripts):
        raise SystemExit("uno script chiuderebbe la pagina")
    style = text(APP / "style.css")
    licences = "\n\n".join(
        ["App SCBB Diario: GPL-3.0-or-later, testo in fondo.\nSorgenti: https://github.com/emanuele-tarchi-it/smart-camper-black-box",
         text(APP / "vendor/README.md"), "libsodium e libsodium.js", text(APP / "vendor/libsodium-LICENSE.txt"),
         "jsQR", text(APP / "vendor/jsQR-LICENSE.txt"), "SCBB", text(ROOT / "LICENSE")])
    # connect-src 'none': il browser stesso vieta alla pagina di inviare dati.
    csp = "; ".join([
        "default-src 'none'", "connect-src 'none'", "form-action 'none'", "base-uri 'none'",
        "script-src " + " ".join(map(csp_hash, scripts)) + " 'wasm-unsafe-eval'", "style-src " + csp_hash(style),
        "img-src 'self' blob:", "manifest-src 'self'", "worker-src 'self'"])
    page, worker = text(APP / "index.html"), text(APP / "sw.js")
    everything = "\0".join([page, style, worker, licences, text(APP / "manifest.webmanifest"), *scripts])
    version = hashlib.sha256(everything.encode()).hexdigest()[:8]
    page = page.replace("@VERSION@", version).replace("@CSP@", csp).replace("@STYLE@", style)
    page = page.replace("@LICENCES@", html.escape(licences))
    page = page.replace("@SCRIPTS@", "\n".join(f"<script>{script}</script>" for script in scripts))
    out.mkdir(parents=True, exist_ok=True)
    (out / "index.html").write_bytes(page.encode())
    (out / "sw.js").write_bytes(worker.replace("@VERSION@", version).encode())
    for name in ("manifest.webmanifest", "icon-180.png", "icon-512.png"):
        shutil.copyfile(APP / name, out / name)
    return version


if __name__ == "__main__":
    target = ROOT / "build/app"
    print("versione", build(target), "in", target)

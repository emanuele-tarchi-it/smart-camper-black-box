#!/usr/bin/env python3
"""Cartella per provare l'app su un telefono dalla rete di casa, con un diario INVENTATO e il suo codice pubblico.

  python app/test/demo.py          crea build/prova-telefono: l'app, e in prova/ il diario, la foto del QR e le parole

Dipendenze: app/test/requirements.txt. Guida: docs/m5-app.md
"""
import shutil

import segno

from diaries import CODE, KEYS, ROOT, STORY, diary, lines_of

import build_app  # da tools/, aggiunto da diaries.py


def make(out):
    build_app.build(out)
    folder = out / "prova"
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir()
    (folder / f"{KEYS.name}.dia").write_bytes(diary(lines_of(STORY)))
    segno.make("SCBB1 " + CODE, error="l", micro=False).save(str(folder / "qr-di-prova.png"), scale=12, border=6)
    (folder / "codice-di-prova.txt").write_bytes(
        ("Codice PUBBLICO, solo per questo diario di prova. Non usarlo mai per un diario vero.\r\n\r\n" + CODE + "\r\n").encode())
    return folder


if __name__ == "__main__":
    print("creata", make(ROOT / "build/prova-telefono"))

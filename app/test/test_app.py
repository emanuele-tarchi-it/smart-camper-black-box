#!/usr/bin/env python3
"""Prove dell'app del diario in un browser vero. Nessun dato reale: vedi diaries.py.

  python -m pip install --only-binary :all: -r app/test/requirements.txt
  python app/test/test_app.py                  Edge, gia' presente su Windows
  python app/test/test_app.py edge qr offline  solo le prove con questi nomi
  python app/test/test_app.py webkit           motore di Safari, dopo "playwright install webkit"

Le prove sono indipendenti e girano insieme, ognuna nel suo browser.
"""
import concurrent.futures
import contextlib
import csv
import functools
import http.server
import io
import json
import os
import pathlib
import re
import sys
import tempfile
import threading
import time
import traceback
import xml.etree.ElementTree as ET

import segno
from PIL import Image, ImageFilter
from playwright.sync_api import expect, sync_playwright

from diaries import (CODE, KEYS, OTHER_CODE, OTHER_KEYS, ROOT, STORY, T, diary, lines_of, seal, vector)

import build_app  # da tools/, aggiunto da diaries.py
import demo

OUT = ROOT / "build/app"
PAGE = (OUT / "index.html").as_uri()
SETUP = """async (code) => { await sodium.ready; window.k = ScbbCrypto.keysFrom(ScbbCrypto.entropyFrom(code)); }"""
OPEN = """async (text) => {
  const bytes = Uint8Array.from(text, (c) => c.charCodeAt(0));
  try { const r = await ScbbFiles.openDiary(k, bytes); r.texts = r.records.map((x) => x.text); return r; }
  catch (e) { return {error: e.message, known: e instanceof ScbbFiles.FileError}; }
}"""


def same(found, expected, what=""):
    if found != expected:
        raise AssertionError(f"{what}: trovato {found!r}, atteso {expected!r}")


def shows(page, selector, text):
    """Attende un testo. Niente wait_for_function: usa eval, che la CSP dell'app giustamente vieta."""
    expect(page.locator(selector)).to_contain_text(text, timeout=20000)


def fresh(browser, url=PAGE, **options):
    """Pagina nuova che segnala errori, messaggi di console e richieste di rete."""
    page = browser.new_context(locale="it-IT", **options).new_page()
    page.noise, page.requests = [], []
    page.on("console", lambda m: page.noise.append(m.text))
    page.on("pageerror", lambda e: page.noise.append(str(e)))
    page.on("request", lambda r: page.requests.append(r.url))
    page.goto(url)
    return page


def opened(page, data):
    return page.evaluate(OPEN, data.decode("latin-1"))


def read_with(page, bodies, fixes=()):
    return page.evaluate("""([b, f]) => { const v = ScbbDiary.interpret(b.map((x, i) => ({number: i + 1, text: `S1;${i + 1};${x}`})), f);
      v.metres = v.trips.map(ScbbDiary.tripMetres); v.stats = v.refuels.map((r, i) => ScbbDiary.fuelStats(v.refuels, i));
      v.milli = v.refuels.map(ScbbDiary.milliEuroPerLitre); return v; }""", [list(bodies), list(fixes)])


# --- Formato e chiavi ---------------------------------------------------------------------
def test_vector_and_code(browser):
    page = fresh(browser)
    page.evaluate(SETUP, CODE)
    same(page.evaluate("[sodium.to_hex(k.publicKey), sodium.to_hex(k.mac), k.name]"),
         [vector("pubblica"), vector("mac"), vector("nome")], "chiavi")
    same(page.evaluate("(l) => ScbbCrypto.openLine(k, l, 'E1')", vector("riga")), {"number": 1, "text": vector("testo")}, "vettore")
    tell = """(t) => { try { return sodium.to_hex(ScbbCrypto.entropyFrom(t)); }
                       catch (e) { return e instanceof ScbbCrypto.CodeError ? e.message : 'IMPREVISTO ' + e; } }"""
    words = CODE.split()
    numbered = "\n".join(f"{i}. {w.upper()}," for i, w in enumerate(words, 1))
    for text in (CODE, "SCBB1 " + CODE, numbered, f"  {CODE}\n"):
        same(page.evaluate(tell, text), vector("entropia"), "codice")
    # Il controllo ha 4 bit: uno scambio su 16 passa, e lo ferma il nome nella prima riga del diario.
    swapped = " ".join([*words[:2], words[3], words[2], *words[4:]])
    for text, reason in ((" ".join(words[:11]), "ne vedo 11"), (CODE.replace("satira", "satiro"), "La parola 3"),
                         (swapped, "Codice sbagliato"), ("", "ne vedo 0")):
        found = page.evaluate(tell, text)
        assert reason in found and "satiro" not in found, found


def test_every_byte_and_cut(browser):
    page = fresh(browser)
    page.evaluate(SETUP, CODE)
    line = seal(KEYS, 7, f"S1;7;{T};ST;p=5000000,-12500000")
    wrong = page.evaluate("""(line) => { const bad = [];
      for (let i = 0; i < line.length; ++i) {
        const other = String.fromCharCode(line.charCodeAt(i) ^ 1);
        if (ScbbCrypto.openLine(k, line.slice(0, i) + other + line.slice(i + 1), 'E1')) bad.push('byte ' + i);
        if (ScbbCrypto.openLine(k, line.slice(0, i), 'E1')) bad.push('taglio ' + i);
      }
      if (!ScbbCrypto.openLine(k, line, 'E1')) bad.push('intera');
      return bad; }""", line)
    same(wrong, [], "righe rovinate accettate")
    same(page.evaluate("(l) => ScbbCrypto.openLine(k, l, 'C1')", line), None, "diario letto come correzione")
    fix = seal(KEYS, 1, "C1;1;5;RD;r=1;l=9", "C1")
    same(page.evaluate("(l) => ScbbCrypto.openLine(k, l, 'E1')", fix), None, "correzione letta come diario")
    same(page.evaluate("(l) => ScbbCrypto.openLine(k, l, 'E1')", seal(KEYS, 8, "S1;9;0;ST")), None, "numeri diversi")


def test_damaged_files(browser):
    page = fresh(browser)
    page.evaluate(SETUP, CODE)
    lines = lines_of(STORY)
    whole = opened(page, diary(lines))
    same([len(whole["records"]), whole["bad"], whole["missing"]], [10, 0, 0], "intero")
    same(whole["texts"][2], f"S1;3;{STORY[2]}", "testo")
    same(opened(page, diary(lines).replace(b"\n", b"\r\n"))["bad"], 0, "a capo di Windows")
    same(opened(page, diary(lines)[:-1])["bad"], 0, "senza ultimo a capo")

    broken = opened(page, diary(lines[:2] + [lines[2][:200], "\xff\xfe spazzatura"] + lines[3:]))
    same([len(broken["records"]), broken["bad"], broken["gaps"]], [9, 2, [[3, 3]]], "rovinate")
    lost = opened(page, diary([lines[0], lines[4], lines[9]]))
    same([lost["bad"], lost["missing"], lost["gaps"]], [0, 7, [[2, 4], [6, 9]]], "mancanti")
    strangers = opened(page, diary(lines + lines_of(STORY[:3], OTHER_KEYS)))
    same([len(strangers["records"]), strangers["bad"]], [10, 3], "estranee")
    mixed = opened(page, diary(lines[::-1] + lines[:4]))
    same([mixed["texts"], mixed["conflicts"]], [whole["texts"], 0], "disordine e doppioni")
    twice = opened(page, diary(lines + [seal(KEYS, 3, "S1;3;0;GP")]))
    same([twice["conflicts"], twice["texts"][2]], [1, whole["texts"][2]], "numero ripetuto")
    huge = opened(page, diary([seal(KEYS, 4294967290, "S1;4294967290;0;TE")]))
    same(huge["missing"], 4294967289, "numero enorme")

    head = opened(page, b"SCBB-DIA\xff\n" + diary(lines).split(b"\n", 1)[1])
    same([len(head["records"]), head["headerDamaged"]], [10, True], "prima riga rovinata")
    same(opened(page, diary([]))["records"], [], "diario ancora vuoto")
    for data, reason in ((diary(lines, OTHER_KEYS), "di un altro diario"), (b"", "non è un diario"), (bytes(range(256)) * 50, "non è un diario"),
                         (diary(lines).replace(b"DIARIO;1", b"DIARIO;2"), "più nuova"),
                         (f"SCBB-CORREZIONI;1;{KEYS.name}\n".encode(), "file di correzioni")):
        found = opened(page, data)
        assert found.get("known") and reason in found["error"], found
    same(page.noise, [], "console")


# --- Significato: stessi casi di test/test_diary -----------------------------------------------
def test_refuels(browser):
    page = fresh(browser)
    steps = ["1800000000;RF", "0;RD;r=1;l=4550"]
    same(read_with(page, steps)["refuels"][0]["pending"], True, "a passi")
    view = read_with(page, steps + ["0;RD;r=1;c=8190", "0;RD;r=1;k=1002;f=1", "0;RD;r=1;c=8200", "0;RD;r=99;l=1"])
    same([view["refuels"][0]["pending"], view["refuels"][0]["cost"], view["milli"], view["orphans"]], [False, 8200, [1802], 1], "completo")

    three = ["0;RF", "0;RF", "0;RF", "0;RD;r=1;l=6000;c=10800;k=100000;f=1", "0;RD;r=3;l=4000;c=7600;k=100500;f=1"]
    same(read_with(page, three)["stats"], [None, None, None], "in mezzo da completare")
    stats = {"kilometres": 500, "litres": 6000, "cost": 11000, "milliLitresPer100Km": 12000, "tenthCentsPerKm": 220}
    part = "RD;r=2;l=2000;c=3400;k=100300;f=0"
    same(read_with(page, three + ["0;" + part])["stats"], [None, None, stats], "da pieno a pieno")
    fixed = read_with(page, three, [{"utc": 9, "body": part}, {"utc": 10, "body": "RD;r=77;l=5"}])
    same([fixed["stats"][2], fixed["refuels"][1]["fixed"], fixed["strayFixes"]], [stats, True, 1], "con le correzioni")
    same(read_with(page, three[:3] + [three[3], "0;RD;r=2;l=1;c=1;k=100000;f=1"])["stats"][1], None, "chilometri fermi")


def test_trips(browser):
    page = fresh(browser)
    view = read_with(page, STORY)
    first, second = view["trips"]
    same([first["id"], first["open"], first["end"]["utc"], view["metres"]], [3, False, T + 16800, [250000, None]], "viaggio 1")
    same([(s["minutes"], s["arrival"]) for s in first["stops"]], [(30, False), (1160, True)], "fermate")
    same([second["id"], second["open"]], [9, True], "viaggio 2")
    night = read_with(page, [f"{T};DP", f"{T + 60};ST", f"{T + 60 + 14400};DP"])
    same([(t["open"], (t["end"] or {}).get("utc")) for t in night["trips"]], [(False, T + 60), (True, None)], "spento nella notte")
    same(len(read_with(page, [f"{T};DP", f"{T + 60};ST", f"{T + 60 + 14399};DP"])["trips"]), 1, "poco meno di 4 ore")
    same(len(read_with(page, [f"{T};DP", f"{T + 900};DP"])["trips"]), 1, "riavvio in marcia")
    clockless = read_with(page, ["0;DP", "0;ST", "0;DP;m=300"])
    same([len(clockless["trips"]), clockless["stops"][0]["minutes"]], [2, 300], "senza ora")
    other = read_with(page, [f"{T};ST", "0;TE", "0;GP", "0;ZZ;x=ciao"])
    same([len(other["stops"]), other["trips"], other["losses"], other["unknown"]], [1, [], 1, 1], "casi vari")
    same(read_with(page, ["5;DP;o=9000", "9;ST;o=8000", "0;TE"])["metres"], [None], "odometro corretto a mano")
    accepted = page.evaluate("(all) => all.filter((t) => ScbbDiary.parse(t))", [
        "S2;1;0;RF", "S1;0;0;RF", "S1;x;0;RF", "S1;1;4294967296;RF", "S1;1;0", "S1;1;0;RFX", "S1;1;0;RF;p=1", "S1;1;0;RF;p=900000001,0",
        "S1;1;0;RF;o=", "S1;1;0;RF;o=-1", "S1;1;0;RF;" + "x" * 160, "S1;1;0;RF;q=nuovo;altro"])
    same(accepted, ["S1;1;0;RF;q=nuovo;altro"], "righe non valide")


def test_amounts(browser):
    page = fresh(browser)
    cases = [("45,30", 2, 4530), ("45.3", 2, 4530), ("45", 2, 4500), ("", 2, 0), ("1.234,50", 2, 123450), ("81,90 €", 2, 8190),
             ("1.234", 2, None), ("45,301", 2, None), ("-4", 2, None), ("0", 2, None), ("dieci", 2, None), ("1,2,3", 2, None),
             ("1e3", 2, None), ("123.456", 0, 123456), ("123 456", 0, 123456), ("123456,5", 0, None), ("99999999", 0, None)]
    for typed, decimals, expected in cases:
        same(page.evaluate("([t, d]) => ScbbDiary.readAmount(t, d, 9999999)", [typed, decimals]), expected, typed)


# --- Uso completo -----------------------------------------------------------------------------
def write(folder, name, data):
    path = pathlib.Path(folder) / name
    path.write_bytes(data)
    return path


def enter(page, path, code=CODE, fixes=()):
    page.set_input_files("#diary-file", path)
    if fixes:
        page.locator("details:has(#fixes-file) summary").click()
        page.set_input_files("#fixes-file", list(fixes))
    page.fill("#words", code)
    page.click("#open")


def save(page, selector, folder):
    with page.expect_download() as waiting:
        page.locator(selector).click()
    path = pathlib.Path(folder) / waiting.value.suggested_filename
    waiting.value.save_as(path)
    return path


def fixes_in(path):
    """Le correzioni, aperte con il riferimento in Python e non con l'app."""
    header, *lines = path.read_text(encoding="ascii").splitlines()
    same(header, f"SCBB-CORREZIONI;1;{KEYS.name}", "prima riga")
    records = [KEYS.open(line, "C1", "C1") for line in lines]
    same([r[0] for r in records], list(range(1, len(lines) + 1)), "numeri")
    texts = [r[1].split(";", 3) for r in records]
    same(texts[-1][3], "FI", "chiusura")
    return [t[3] for t in texts[:-1]]


def test_complete_and_reopen(browser):
    with tempfile.TemporaryDirectory() as folder:
        data = diary(lines_of(STORY))
        path = write(folder, "prova.dia", data)
        page = fresh(browser)
        enter(page, path)
        page.wait_for_selector("#diary:visible")
        health = page.inner_text("#health")
        assert "2 viaggi, 2 soste, 3 rifornimenti, 2 da completare" in health and "Nessuna riga rovinata" in health, health
        trips = page.inner_text("#trips")
        assert "250,0 km, stimati" in trips and "in corso" in trips and "0.51000, -1.26000" in page.text_content("#trips"), trips
        html = page.content()  # il codice non resta nella pagina
        body = html[html.index("<body>"):html.index("<script>", html.index("<body>"))]
        assert page.input_value("#words") == "" and not any(w in body for w in ("arazzo", "motivato"))

        page.click("[data-tab=refuels]")
        first = page.locator("#refuels article").nth(1)  # il rifornimento 5
        first.locator("summary").click()
        first.get_by_label("Litri").fill("tanti")
        first.get_by_role("button", name="Conferma").click()
        assert "Litri: scrivi un numero" in first.inner_text() and page.locator("#unsaved").is_hidden()
        first.get_by_label("Litri").fill("20,00")
        first.get_by_label("Costo totale, in euro").fill("34")
        first.get_by_label("Chilometri del cruscotto").fill("100.300")
        first.get_by_label("Hai fatto il pieno?").select_option("0")
        first.get_by_role("button", name="Conferma").click()
        assert "1 correzione non salvata" in page.inner_text("#unsaved")
        last = page.locator("#refuels article").nth(0)  # il rifornimento 10
        last.locator("summary").click()
        last.get_by_label("Litri").fill("40")
        last.get_by_label("Costo totale, in euro").fill("76,00")
        last.get_by_role("button", name="Conferma").click()
        one = save(page, "#unsaved [data-save-fixes]", folder)
        assert page.locator("#unsaved").is_hidden()
        half = "RD;r=5;l=2000;c=3400;k=100300;f=0", "RD;r=10;l=4000;c=7600"
        same(fixes_in(one), list(half), "primo salvataggio")
        assert re.fullmatch(KEYS.name + r"-correzioni-\d{8}-\d{6}\.scbc", one.name), one.name
        assert b"RD" not in one.read_bytes().replace(KEYS.name.encode(), b"")[:20]

        # Riaperto da capo con le correzioni: si continua e il nuovo file contiene tutto.
        page = fresh(browser)
        enter(page, path, "SCBB1 " + CODE, [one])
        page.wait_for_selector("#diary:visible")
        page.click("[data-tab=refuels]")
        card = page.locator("#refuels article").nth(0)
        assert "da completare" in card.inner_text() and "40,00" in card.inner_text(), card.inner_text()
        card.locator("summary").click()
        card.get_by_label("Chilometri del cruscotto").fill("100500")
        card.get_by_label("Hai fatto il pieno?").select_option("1")
        card.get_by_role("button", name="Conferma").click()
        text = page.inner_text("#refuels")
        assert "da completare" not in text and "12,0 l/100 km" in text and "0,22 €/km" in text, text
        page.click("[data-tab=export]")
        two = save(page, "#export [data-save-fixes]", folder)
        same(fixes_in(two), [*half, "RD;r=10;k=100500;f=1"], "secondo salvataggio")
        page.set_input_files("#more-fixes", [one])  # un file vecchio non toglie e non raddoppia nulla
        shows(page, "#message", "Correzioni aggiunte")
        assert "da completare" not in page.inner_text("#health")

        same(path.read_bytes(), data, "il diario non deve cambiare")
        same(page.evaluate("[localStorage.length, sessionStorage.length, document.cookie]"), [0, 0, ""], "memoria del browser")
        same(page.noise, [], "console")
        outside = [u for u in page.requests if not u.startswith(("file:", "blob:"))]
        same(outside, [], "richieste di rete")


def test_exports(browser):
    with tempfile.TemporaryDirectory() as folder:
        page = fresh(browser)
        enter(page, write(folder, "a.dia", diary(lines_of(STORY + ["0;ZZ;x=<b>&nuovo"]))))
        page.wait_for_selector("#diary:visible")
        assert "1 riga di un tipo" in page.inner_text("#health")
        page.click("[data-tab=export]")
        paths = {name: save(page, f"[data-export={name}]", folder) for name in ("refuels", "trips", "gpx", "json")}
        raw = paths["refuels"].read_bytes()
        assert raw.startswith(b"\xef\xbb\xbf")
        rows = list(csv.DictReader(io.StringIO(raw.decode("utf-8-sig")), delimiter=";"))
        same(len(rows), 3, "righe CSV")
        same([rows[0][k] for k in ("data_ora_italia", "data_ora_utc", "latitudine", "longitudine", "litri", "euro_litro", "pieno", "stato")],
             ["2027-01-15 09:00:00", "2027-01-15T08:00:00Z", "0,5000000", "-1,2500000", "60,00", "1,800", "sì", "completo"], "CSV")
        same([rows[2]["litri"], rows[2]["pieno"], rows[2]["stato"]], ["", "", "da completare"], "CSV incompleto")
        rows = list(csv.DictReader(io.StringIO(paths["trips"].read_text(encoding="utf-8-sig")), delimiter=";"))
        same([(r["viaggio"], r["evento"], r["durata_sosta_minuti"], r["km_viaggio_stimati"]) for r in rows],
             [("3", "partenza", "", "250,0"), ("3", "sosta", "30", ""), ("3", "arrivo", "1160", ""), ("9", "partenza", "", "")], "viaggi")
        root = ET.parse(paths["gpx"]).getroot()
        ns = {"g": "http://www.topografix.com/GPX/1/1"}
        same(len(root.findall("g:wpt", ns)), 5, "punti")
        same([len(r.findall("g:rtept", ns)) for r in root.findall("g:rte", ns)], [3, 1], "percorsi")
        same(root.find("g:wpt", ns).attrib, {"lat": "0.5100000", "lon": "-1.2600000"}, "posizione")
        found = json.loads(paths["json"].read_text(encoding="utf-8"))
        same([found["cifrato"], len(found["viaggi"]), len(found["rifornimenti"]), found["righe_originali"][10]],
             [False, 2, 3, "S1;11;0;ZZ;x=<b>&nuovo"], "JSON")
        same(found["viaggi"][0]["metri_stimati"], 250000, "JSON viaggio")
        assert not any(w in p.read_text(encoding="utf-8") for p in paths.values() for w in ("arazzo", vector("mac")))
        same(page.noise, [], "console")


def test_errors_on_screen(browser):
    with tempfile.TemporaryDirectory() as folder:
        good = write(folder, "a.dia", diary(lines_of(STORY)))
        page = fresh(browser)
        page.click("#open")
        assert "Scegli il file" in page.inner_text("#open-error")
        for path, code, reason in ((good, "", "Serve il codice"), (good, "uno due", "Servono 12 parole"), (good, OTHER_CODE, "altro diario"),
                                   (write(folder, "b.dia", b"\0" * 5000), CODE, "non è un diario")):
            enter(page, path, code)
            shows(page, "#open-error", reason)
            assert page.locator("#diary").is_hidden()
        page.fill("#words", "accadere arazzi ")
        assert "La parola 2" in page.inner_text("#words-status")

        # Correzioni rovinate, di un altro diario, tagliate.
        texts = ["C1;1;50;RD;r=5;l=2000", "C1;2;60;RD;r=44;l=1", "C1;3;60;FI"]
        lines = [seal(KEYS, i, t, "C1") for i, t in enumerate(texts, 1)]
        whole = "\n".join([f"SCBB-CORREZIONI;1;{KEYS.name}", *lines, ""])
        cut = write(folder, "tagliato.scbc", "\n".join(whole.split("\n")[:3]).encode())
        enter(page, good, CODE, [cut])
        page.wait_for_selector("#diary:visible")
        health = page.inner_text("#health")
        assert "tagliato.scbc" in health and "1 correzione di rifornimenti che non sono" in health, health
        page.click("[data-tab=export]")
        page.set_input_files("#more-fixes", good)
        shows(page, "#message", "non un file di correzioni")
        page.set_input_files("#more-fixes", write(folder, "x.scbc", whole.replace(KEYS.name, OTHER_KEYS.name).encode()))
        shows(page, "#message", "altro diario")

        # Righe rovinate e mancanti si vedono, le altre si leggono.
        page = fresh(browser)
        rows = lines_of(STORY)
        enter(page, write(folder, "c.dia", diary(rows[:3] + [rows[3][:90]] + rows[6:])))
        page.wait_for_selector("#diary:visible")
        health = page.inner_text("#health")
        assert "1 riga rovinata" in health and "3 righe mancanti: numeri 4-6" in health, health
        page.click("#close")
        page.wait_for_selector("#open-form:visible")
        same(page.input_value("#words"), "", "codice dopo la chiusura")
        same(page.noise, [], "console")


# --- Foto del QR --------------------------------------------------------------------------------
def photo(folder, name, text, size, angle=0.0, blur=0.0, kind="PNG"):
    """Una foto finta: QR piccolo, storto e sfocato su uno sfondo non uniforme."""
    raw = io.BytesIO()
    segno.make(text, error="l", micro=False).save(raw, kind="png", scale=8, border=4)
    code = Image.open(raw).convert("L")
    code = code.resize((size, size)).rotate(angle, expand=True, fillcolor=255, resample=Image.BICUBIC)
    picture = Image.linear_gradient("L").resize((1600, 1200)).point(lambda v: 60 + v // 3)
    picture.paste(code, ((1600 - code.width) // 2, (1200 - code.height) // 2))
    path = pathlib.Path(folder) / name
    picture.filter(ImageFilter.GaussianBlur(blur)).convert("RGB").save(path, kind)
    return path


def test_qr_photo(browser):
    with tempfile.TemporaryDirectory() as folder:
        page = fresh(browser)
        for path, reason in ((photo(folder, "link.png", "https://example.invalid/", 500), "non è un codice"),
                             (write(folder, "finta.png", b"non sono un'immagine"), "non si apre"),
                             (photo(folder, "dritta.png", "SCBB1 " + CODE, 700), "Codice letto"),
                             (photo(folder, "storta.jpg", "SCBB1 " + CODE, 520, 12, 1.2, "JPEG"), "Codice letto")):
            page.set_input_files("#qr-file", path)
            shows(page, "#qr-status", reason)
        same(page.input_value("#words"), "", "il codice letto non si mostra")
        page.set_input_files("#diary-file", write(folder, "a.dia", diary(lines_of(STORY))))
        page.click("#open")
        page.wait_for_selector("#diary:visible")
        assert not any(w in page.inner_text("body") for w in ("arazzo", "motivato"))
        same(page.noise, [], "console")


def test_phone_kit(browser):
    """La cartella della prova su telefono: gli stessi file che riceve chi la fa."""
    with tempfile.TemporaryDirectory() as folder:
        kit = demo.make(pathlib.Path(folder))
        page = fresh(browser, (kit.parent / "index.html").as_uri())
        page.set_input_files("#diary-file", kit / f"{KEYS.name}.dia")
        page.set_input_files("#qr-file", kit / "qr-di-prova.png")
        shows(page, "#qr-status", "Codice letto")
        page.click("#open")
        shows(page, "#health", "2 viaggi, 2 soste, 3 rifornimenti, 2 da completare")
        same(page.noise, [], "console")


# --- Installata, senza rete, e diario lungo --------------------------------------------------------
class Quiet(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


def test_offline(browser):
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Quiet, directory=str(OUT)))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    page = fresh(browser, f"http://localhost:{server.server_port}/")
    page.evaluate("async () => { await navigator.serviceWorker.ready; }")
    same(page.locator("link[rel=manifest]").get_attribute("href"), "manifest.webmanifest", "installabile")
    page.reload()
    same(page.evaluate("navigator.serviceWorker.controller !== null"), True, "copia locale in uso")
    with contextlib.suppress(OSError):
        server.shutdown()
        server.server_close()
    page.reload()
    same(page.title(), "SCBB Diario", "senza rete")
    licences = page.text_content("footer pre")
    assert all(t in licences for t in ("GNU GENERAL PUBLIC LICENSE", "Frank Denis", "Apache License", "Cozmo"))
    with tempfile.TemporaryDirectory() as folder:
        enter(page, write(folder, "a.dia", diary(lines_of(STORY))))
        page.wait_for_selector("#diary:visible")
    names = page.evaluate("async () => { const c = await caches.open((await caches.keys())[0]); return (await c.keys()).map((r) => new URL(r.url).pathname); }")
    same(sorted(names), ["/", "/icon-180.png", "/icon-512.png", "/manifest.webmanifest"], "solo l'app nella copia locale")


def test_long_diary(browser):
    bodies = []
    for i in range(1000):  # quattro anni di uso
        t = T + i * 86400
        bodies += [f"{t};DP;p=5000000,-12500000;o={1000 + i * 90000}", f"{t + 5000};ST;p=5100000,-12600000;o={91000 + i * 90000}", "0;TE"]
    with tempfile.TemporaryDirectory() as folder:
        path = write(folder, "lungo.dia", diary(lines_of(bodies)))
        page = fresh(browser)
        start = time.monotonic()
        enter(page, path)
        page.wait_for_selector("#diary:visible", timeout=60000)
        print(f"  3000 righe aperte in {time.monotonic() - start:.1f} s")
        assert "1.000 viaggi" in page.inner_text("#health"), page.inner_text("#health")
        same(page.locator("#trips article").count(), 50, "a pagine")
        page.get_by_role("button", name="Mostra altri (950)").click()
        same(page.locator("#trips article").count(), 100, "a pagine")


TESTS = [  # le piu' lunghe per prime
    test_complete_and_reopen, test_offline, test_qr_photo, test_long_diary, test_exports, test_errors_on_screen, test_vector_and_code,
    test_trips, test_refuels, test_damaged_files, test_amounts, test_every_byte_and_cut, test_phone_kit,
]


BROWSER = None  # uno per processo, riusato: avviarlo costa piu' delle prove


def start_browser(engine):
    global BROWSER
    p = sync_playwright().start()
    BROWSER = p.chromium.launch(channel="msedge") if engine == "edge" else getattr(p, engine).launch()


def run(test):
    start = time.monotonic()
    try:
        test(BROWSER)
        error = ""
    except Exception:  # si riporta e si prosegue con le altre
        error = traceback.format_exc(limit=-3)
    for context in BROWSER.contexts:  # ogni prova parte da zero
        context.close()
    return time.monotonic() - start, error


def main():
    engine = sys.argv[1] if len(sys.argv) > 1 else "edge"
    print("app", build_app.build(OUT), "su", engine)
    forgotten = {name for name in globals() if name.startswith("test_")} - {test.__name__ for test in TESTS}
    if forgotten:
        raise SystemExit(f"prove non in elenco: {forgotten}")
    failed = 0
    wanted = [test for test in TESTS if len(sys.argv) < 3 or any(name in test.__name__ for name in sys.argv[2:])]
    workers = min(len(wanted), max(2, min(4, (os.cpu_count() or 2) - 1)))
    with concurrent.futures.ProcessPoolExecutor(workers, initializer=start_browser, initargs=(engine,)) as pool:
        for test, (seconds, error) in zip(wanted, pool.map(run, wanted)):
            failed += bool(error)
            print("ERRORE" if error else "ok    ", f"{test.__name__} ({seconds:.1f} s)", error)
            if error and os.environ.get("GITHUB_ACTIONS"):  # leggibile nella pagina della PR, senza aprire il log
                message = error[-1500:].replace("%", "%25").replace("\r", "").replace("\n", "%0A")
                print(f"::error title={test.__name__} su {engine}::{message}")
    print("tutto a posto" if not failed else f"{failed} prove fallite")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())

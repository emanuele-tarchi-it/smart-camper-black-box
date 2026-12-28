// Schermate. Chiavi e dati aperti stanno solo in memoria, dentro questa funzione:
// niente localStorage, cookie, console o rete.
"use strict";
(() => {
  const $ = (id) => document.getElementById(id);
  const PAGE = 50;
  let keys = null;
  let diary = null; // {name, records, fixes, view, health, bytes, energy, kept, problems}
  let unsaved = 0;
  let qrText = "";
  let shownTrips = PAGE;
  let shownRefuels = PAGE;

  // Sempre testo, mai HTML: il contenuto dei file non puo' diventare codice.
  function el(tag, text, className) {
    const node = document.createElement(tag);
    if (text !== undefined && text !== null) node.textContent = text;
    if (className) node.className = className;
    return node;
  }
  const number = (value, digits) => value.toLocaleString("it-IT",
    { minimumFractionDigits: digits, maximumFractionDigits: digits, useGrouping: "always" }); // 1.000 in ogni browser
  const when = new Intl.DateTimeFormat("it-IT", { timeZone: "Europe/Rome", weekday: "short", day: "numeric", month: "short",
    year: "numeric", hour: "2-digit", minute: "2-digit" });
  const time = (m) => (m.utc ? when.format(new Date(m.utc * 1000)) : "ora non nota");
  const place = (m) => (m.position ? `${(m.position.latE7 / 1e7).toFixed(5)}, ${(m.position.lonE7 / 1e7).toFixed(5)}` : "luogo non noto");
  const plural = (n, one, many) => `${number(n, 0)} ${n === 1 ? one : many}`;
  function duration(minutes) {
    const days = Math.floor(minutes / 1440);
    const hours = Math.floor((minutes % 1440) / 60);
    if (days) return `${plural(days, "giorno", "giorni")}${hours ? ` e ${hours} h` : ""}`;
    return hours ? `${hours} h ${minutes % 60} min` : `${minutes} min`;
  }
  function facts(pairs) {
    const list = el("dl");
    for (const [name, value] of pairs) if (value) list.append(el("dt", name), el("dd", value));
    return list;
  }
  const say = (text) => { $("message").textContent = text; };
  const bytesOf = async (file) => new Uint8Array(await file.arrayBuffer());

  // Solo i messaggi scritti da noi: un errore imprevisto non deve mostrare contenuti.
  function explain(error) {
    if (error instanceof ScbbCrypto.CodeError || error instanceof ScbbFiles.FileError) return error.message;
    if (error && error.name === "NotReadableError") return "Il file non si legge più: sceglilo di nuovo.";
    return "Qualcosa non ha funzionato. Chiudi l'app, riaprila e riprova: il diario non è stato modificato.";
  }

  // --- Codice -----------------------------------------------------------------------
  // Piu' ingrandimenti: la foto puo' essere enorme, o avere il QR piccolo.
  async function readQr(file) {
    const url = URL.createObjectURL(file);
    try {
      const image = new Image();
      image.src = url;
      await image.decode();
      const canvas = document.createElement("canvas");
      const context = canvas.getContext("2d", { willReadFrequently: true });
      let foreign = false;
      for (const crop of [1, 0.6]) {
        for (const size of [800, 1400, 500, 2200]) {
          const [w, h] = [image.naturalWidth * crop, image.naturalHeight * crop];
          const scale = Math.min(size / Math.max(w, h), 3);
          canvas.width = Math.round(w * scale);
          canvas.height = Math.round(h * scale);
          context.fillStyle = "#fff";
          context.fillRect(0, 0, canvas.width, canvas.height);
          context.drawImage(image, (image.naturalWidth - w) / 2, (image.naturalHeight - h) / 2, w, h, 0, 0, canvas.width, canvas.height);
          const pixels = context.getImageData(0, 0, canvas.width, canvas.height);
          const found = jsQR(pixels.data, pixels.width, pixels.height);
          pixels.data.fill(0);
          if (found && /^SCBB1 /.test(found.data)) {
            canvas.width = 0;
            return found.data;
          }
          foreign = foreign || Boolean(found && found.data);
          await new Promise((resolve) => setTimeout(resolve, 0));
        }
      }
      canvas.width = 0;
      throw new ScbbCrypto.CodeError(foreign ? "Il QR della foto non è un codice di recupero SCBB."
        : "Non trovo il QR nella foto. Ritagliala attorno al QR, oppure scrivi le 12 parole.");
    } catch (error) {
      if (error instanceof ScbbCrypto.CodeError) throw error;
      throw new ScbbCrypto.CodeError("Questa immagine non si apre: prova con uno screenshot, o scrivi le 12 parole.");
    } finally {
      URL.revokeObjectURL(url);
    }
  }

  $("qr-file").addEventListener("change", async (event) => {
    const file = event.target.files[0];
    qrText = "";
    $("qr-status").textContent = file ? "Cerco il QR…" : "";
    if (!file) return;
    try {
      const text = await readQr(file);
      if (event.target.files[0] !== file) return; // nel frattempo ne e' stata scelta un'altra
      qrText = text;
      $("qr-status").textContent = "Codice letto dalla foto.";
    } catch (error) {
      $("qr-status").textContent = explain(error);
    }
  });

  $("words").addEventListener("input", () => {
    const words = ScbbCrypto.splitWords($("words").value);
    const finished = /[^a-z]$/i.test($("words").value) ? words : words.slice(0, -1);
    const wrong = finished.findIndex((word) => !SCBB_WORDS.includes(word));
    $("words-status").textContent = words.length === 0 ? ""
      : wrong >= 0 ? `La parola ${wrong + 1} non è nell'elenco: ricontrollala.` : `${words.length} di 12 parole`;
  });
  $("hide-words").addEventListener("change", (event) => $("words").classList.toggle("hidden-text", event.target.checked));

  // --- Apertura ---------------------------------------------------------------------
  function refresh() {
    diary.view = ScbbDiary.interpret(diary.records, diary.fixes);
    renderHealth();
    renderTrips();
    renderRefuels();
    renderEnergy();
    $("unsaved").hidden = unsaved === 0;
    $("unsaved-text").textContent = `${plural(unsaved, "correzione non salvata", "correzioni non salvate")}.`;
  }

  // Aggiunge i file scelti. Se uno non va bene non ne aggiunge nessuno.
  async function loadFixes(openKeys, current, files) {
    let fixes = current;
    const damaged = [];
    for (const file of files) {
      const result = await ScbbFiles.openFixes(openKeys, await bytesOf(file));
      fixes = ScbbFiles.mergeFixes(fixes, result.fixes);
      if (result.incomplete) damaged.push(file.name);
    }
    return { fixes, damaged };
  }

  // Lo stesso file scelto due volte conta una volta. Le righe si riconoscono comunque dal numero.
  async function loadEnergy(openKeys, inside, picked, progress) {
    const files = [...inside];
    for (const file of picked) {
      const bytes = await bytesOf(file);
      const path = `vault/${file.name.replace(/[^A-Za-z0-9._-]/g, "_")}`;
      const same = files.findIndex((f) => f.path === path);
      if (same >= 0 && files[same].bytes.length >= bytes.length) continue; // il registro cresce soltanto: vale il piu' lungo
      if (same >= 0) files.splice(same, 1);
      files.push({ path, type: "energy", bytes });
    }
    return { files, ...(await ScbbEnergy.open(openKeys, files, progress)) };
  }

  $("open-form").addEventListener("submit", async (event) => {
    event.preventDefault();
    $("open-error").hidden = true;
    $("open").disabled = true;
    try {
      const file = $("diary-file").files[0];
      if (!file) throw new ScbbFiles.FileError("Scegli il file del diario, quello che finisce con .dia.");
      const typed = $("words").value.trim();
      if (!typed && !qrText) throw new ScbbCrypto.CodeError("Serve il codice: scegli la foto del QR o scrivi le 12 parole.");
      await sodium.ready;
      const entropy = ScbbCrypto.entropyFrom(typed || qrText);
      const newKeys = ScbbCrypto.keysFrom(entropy);
      sodium.memzero(entropy);
      let bytes = await bytesOf(file);
      const chosen = { energy: [], fixes: [], kept: [], problems: [] };
      if (ScbbArchive.isArchive(bytes)) {
        const archive = await ScbbArchive.open(bytes);
        chosen.problems = archive.problems;
        for (const f of archive.files) {
          if (f.type === "diary") bytes = f.bytes;
          else (f.type === "energy" ? chosen.energy : f.type === "fixes" ? chosen.fixes : chosen.kept).push(f);
        }
      }
      const progress = (part) => { $("progress").textContent = `Apro il diario… ${Math.round(part * 100)}%`; };
      const { records, ...health } = await ScbbFiles.openDiary(newKeys, bytes, progress);
      const inside = chosen.fixes.map((f) => new File([f.bytes], f.path.split("/").pop()));
      const loaded = await loadFixes(newKeys, [], [...inside, ...$("fixes-file").files]);
      const energy = await loadEnergy(newKeys, chosen.energy, $("energy-file").files, progress);
      keys = newKeys;
      diary = { name: keys.name, records, fixes: loaded.fixes, damagedFixes: loaded.damaged, health, view: null, bytes, energy,
                kept: chosen.kept, problems: chosen.problems };
      qrText = "";
      $("open-form").reset();
      $("words").classList.remove("hidden-text");
      $("words-status").textContent = $("qr-status").textContent = "";
      refresh();
      $("open-form").hidden = true;
      $("diary").hidden = $("close").hidden = false;
      showTab(diary.view.trips.length || !diary.view.refuels.length ? "trips" : "refuels");
      window.scrollTo(0, 0);
    } catch (error) {
      $("open-error").textContent = explain(error);
      $("open-error").hidden = false;
      $("open-error").scrollIntoView({ block: "center" });
    } finally {
      $("open").disabled = false;
      $("progress").textContent = "";
    }
  });

  // Ricaricare la pagina e' il modo piu' sicuro di dimenticare tutto.
  $("close").addEventListener("click", () => {
    if (unsaved && !confirm("Ci sono correzioni non salvate: chiudendo le perdi. Chiudere lo stesso?")) return;
    unsaved = 0;
    location.reload();
  });
  window.addEventListener("beforeunload", (event) => {
    if (unsaved) event.preventDefault();
  });

  // --- Sezioni ----------------------------------------------------------------------
  function showTab(name) {
    for (const button of document.querySelectorAll("[data-tab]")) {
      const active = button.dataset.tab === name;
      button.setAttribute("aria-current", String(active));
      $(button.dataset.tab).hidden = !active;
    }
  }
  document.querySelectorAll("[data-tab]").forEach((b) => b.addEventListener("click", () => {
    say("");
    showTab(b.dataset.tab);
  }));

  function renderHealth() {
    const { health, view, damagedFixes } = diary;
    const box = $("health");
    const pending = view.refuels.filter((r) => r.pending).length;
    const problems = [...diary.problems];
    if (health.headerDamaged) problems.push("La prima riga del file è rovinata, ma le altre sono di questo codice.");
    if (health.bad) problems.push(`${plural(health.bad, "riga rovinata o estranea", "righe rovinate o estranee")}: illeggibili, saltate.`);
    if (health.missing) {
      const list = health.gaps.slice(0, 5).map(([a, b]) => (a === b ? a : `${a}-${b}`)).join(", ");
      problems.push(`${plural(health.missing, "riga mancante", "righe mancanti")}: numeri ${list}${health.gaps.length > 5 ? "…" : ""}. ` +
        "I viaggi lì vicino possono essere incompleti.");
    }
    if (health.conflicts) problems.push(`${plural(health.conflicts, "numero ripetuto", "numeri ripetuti")} con un testo diverso: vale il primo.`);
    if (view.losses) problems.push(`Il M5Stack ha proseguito ${plural(view.losses, "volta", "volte")} dopo una perdita di righe.`);
    if (view.orphans) problems.push(`${plural(view.orphans, "completamento", "completamenti")} di rifornimenti la cui riga manca.`);
    if (view.unknown) problems.push(`${plural(view.unknown, "riga", "righe")} di un tipo che questa versione non conosce.`);
    if (view.strayFixes) problems.push(`${plural(view.strayFixes, "correzione", "correzioni")} di rifornimenti che non sono in questo file: ` +
      "forse è una copia vecchia del diario. Le correzioni sono conservate.");
    if (damagedFixes.length) problems.push(`File di correzioni rovinato o incompleto: ${damagedFixes.join(", ")}. Non cancellarlo.`);
    if (diary.energy.bad) problems.push(`Registro energia: ${plural(diary.energy.bad, "riga rovinata, saltata", "righe rovinate, saltate")}.`);
    if (diary.energy.unknown) problems.push(`Registro energia: ${plural(diary.energy.unknown, "riga", "righe")} di un tipo che questa versione non conosce.`);
    box.replaceChildren(el("h2", `Diario ${diary.name}`));
    box.append(el("p", `${plural(view.trips.length, "viaggio", "viaggi")}, ${plural(view.stops.length, "sosta", "soste")}, ` +
      `${plural(view.refuels.length, "rifornimento", "rifornimenti")}${pending ? `, ${pending} da completare` : ""}.`));
    if (problems.length) {
      const warning = el("div", null, "warning");
      warning.append(el("strong", "Da sapere"));
      const list = el("ul");
      problems.forEach((p) => list.append(el("li", p)));
      warning.append(list);
      box.append(warning);
    }
    box.append(el("p", !diary.records.length ? "Il file non contiene ancora eventi." : `${problems.length ? "" : "Nessuna riga rovinata o mancante. "}` +
      "Se dal fondo del file mancassero le ultime righe, l'app non potrebbe accorgersene.", "hint"));
  }

  function more(parent, total, shown, action) {
    if (total <= shown) return;
    const button = el("button", `Mostra altri (${total - shown})`);
    button.type = "button";
    button.addEventListener("click", action);
    parent.append(button);
  }

  function stopItem(stop) {
    const kind = stop.arrival ? "Arrivo" : "Sosta";
    const length = stop.ended ? (stop.minutes ? `, fermo ${duration(stop.minutes)}` : "") : ", ancora fermo all'ultima riga";
    return el("li", `${kind}: ${time(stop.moment)}${length}. ${place(stop.moment)}`);
  }

  function renderTrips() {
    const box = $("trips");
    const { trips, stops } = diary.view;
    box.replaceChildren();
    if (!trips.length) box.append(el("p", "Nessun viaggio in questo diario.", "card"));
    for (const trip of trips.slice(-shownTrips).reverse()) {
      const card = el("article", null, "card");
      const metres = ScbbDiary.tripMetres(trip);
      card.append(el("h2", `Viaggio del ${time(trip.start)}`));
      if (trip.open) card.append(el("span", "in corso, o fine non ancora scritta", "tag"));
      card.append(facts([
        ["Partenza da", place(trip.start)],
        ["Arrivo", trip.end && `${time(trip.end)}, ${place(trip.end)}`],
        ["Distanza", metres === null ? (trip.open ? "" : "non calcolabile") : `${number(metres / 1000, 1)} km, stimati`],
      ]));
      if (trip.stops.length) {
        const details = el("details");
        const list = el("ol");
        trip.stops.forEach((s) => list.append(stopItem(s)));
        details.append(el("summary", plural(trip.stops.length, "fermata", "fermate")), list);
        card.append(details);
      }
      box.append(card);
    }
    more(box, trips.length, shownTrips, () => { shownTrips += PAGE; renderTrips(); });
    const loose = stops.filter((s) => !s.trip);
    if (loose.length) {
      const card = el("details", null, "card");
      const list = el("ol");
      loose.forEach((s) => list.append(stopItem(s)));
      card.append(el("summary", `Soste senza un viaggio: ${loose.length}`), list);
      box.append(card);
    }
  }

  function field(form, id, label, value, hint, mode) {
    const name = el("label", label);
    name.htmlFor = id;
    const input = el("input");
    Object.assign(input, { id, value, type: "text", inputMode: mode, autocomplete: "off" });
    form.append(name, input);
    if (hint) form.append(el("p", hint, "hint"));
    return input;
  }

  function refuelForm(refuel) {
    const form = el("form");
    form.autocomplete = "off";
    const id = `r${refuel.id}`;
    const shown = (value) => (value ? number(value / 100, 2) : "");
    const litres = field(form, `${id}-l`, "Litri", shown(refuel.litres), "", "decimal");
    const cost = field(form, `${id}-c`, "Costo totale, in euro", shown(refuel.cost), "", "decimal");
    const estimate = refuel.moment.odometer ? ` Stima del M5Stack: ${number(Math.floor(refuel.moment.odometer / 1000), 0)}.` : "";
    const kilometres = field(form, `${id}-k`, "Chilometri del cruscotto", refuel.kilometres || "", `Leggili sul cruscotto.${estimate}`, "numeric");
    const label = el("label", "Hai fatto il pieno?");
    label.htmlFor = `${id}-f`;
    const full = el("select");
    full.id = `${id}-f`;
    [["-1", "Non lo so"], ["1", "Sì, pieno"], ["0", "No, parziale"]].forEach(([value, text]) => {
      const option = el("option", text);
      option.value = value;
      full.append(option);
    });
    full.value = String(refuel.full);
    const error = el("p", "", "error");
    error.setAttribute("role", "alert");
    error.hidden = true;
    const save = el("button", "Conferma", "main");
    save.type = "submit";
    form.append(label, full, el("p", "Quello che non sai lascialo vuoto: ciò che era già scritto resta com'è.", "hint"), error, save);

    form.addEventListener("submit", (event) => {
      event.preventDefault();
      const wanted = {
        litres: ScbbDiary.readAmount(litres.value, 2, 99999),
        cost: ScbbDiary.readAmount(cost.value, 2, 999999),
        kilometres: ScbbDiary.readAmount(kilometres.value, 0, 9999999),
        full: Number(full.value),
      };
      const wrong = wanted.litres === null ? ["Litri: scrivi un numero come 45,30.", litres]
        : wanted.cost === null ? ["Costo: scrivi un numero come 81,90.", cost]
        : wanted.kilometres === null ? ["Chilometri: scrivi solo il numero intero, come 123456.", kilometres] : null;
      if (wrong) {
        error.textContent = wrong[0];
        error.hidden = false;
        wrong[1].focus();
        return;
      }
      const body = ScbbDiary.fixBody(refuel, wanted);
      if (!body) {
        error.textContent = "Non hai cambiato nulla.";
        error.hidden = false;
        return;
      }
      diary.fixes = [...diary.fixes, ScbbFiles.newFix(diary.fixes, body, Math.floor(Date.now() / 1000))];
      ++unsaved;
      refresh();
      say("Correzione aggiunta. Ricordati di salvare il file di correzioni.");
    });
    return form;
  }

  function renderRefuels() {
    const box = $("refuels");
    const { refuels } = diary.view;
    box.replaceChildren();
    if (!refuels.length) box.append(el("p", "Nessun rifornimento in questo diario.", "card"));
    // Prima quelli da completare, poi gli altri; dal piu' recente.
    const order = refuels.map((r, i) => [r, i]).reverse().sort(([a], [b]) => Number(b.pending) - Number(a.pending));
    for (const [refuel, index] of order.slice(0, shownRefuels)) {
      const card = el("article", null, "card");
      const price = ScbbDiary.milliEuroPerLitre(refuel);
      const stats = ScbbDiary.fuelStats(refuels, index);
      card.append(el("h2", `Rifornimento: ${time(refuel.moment)}`));
      if (refuel.pending) card.append(el("span", "da completare", "tag"));
      card.append(facts([
        ["Luogo", place(refuel.moment)],
        ["Litri", refuel.litres && number(refuel.litres / 100, 2)],
        ["Costo", refuel.cost && `${number(refuel.cost / 100, 2)} €${price ? ` (${number(price / 1000, 3)} €/l)` : ""}`],
        ["Cruscotto", refuel.kilometres && `${number(refuel.kilometres, 0)} km`],
        ["Pieno", ["", "no, parziale", "sì"][refuel.full + 1]],
        ["Consumo", stats && `${number(stats.milliLitresPer100Km / 1000, 1)} l/100 km, ${number(stats.tenthCentsPerKm / 1000, 2)} €/km, ` +
          `su ${number(stats.kilometres, 0)} km`],
        ["", refuel.fixed && "con dati inseriti in questa app"],
      ]));
      const details = el("details");
      details.append(el("summary", refuel.pending ? "Completa" : "Correggi"));
      details.addEventListener("toggle", () => {
        if (details.open && details.children.length === 1) details.append(refuelForm(refuel));
      });
      card.append(details);
      box.append(card);
    }
    more(box, refuels.length, shownRefuels, () => { shownRefuels += PAGE; renderRefuels(); });
  }

  // --- Energia ----------------------------------------------------------------------
  const dayKey = new Intl.DateTimeFormat("sv-SE", { timeZone: "Europe/Rome", dateStyle: "short" });
  const shortTime = new Intl.DateTimeFormat("it-IT", { timeZone: "Europe/Rome", day: "2-digit", month: "2-digit", hour: "2-digit", minute: "2-digit" });
  const dayText = (key) => `${key.slice(8)}/${key.slice(5, 7)}`;
  const wh = (mwh) => (mwh >= 1e7 ? `${number(mwh / 1e6, 1)} kWh` : `${number(mwh / 1000, 0)} Wh`);

  function stat(value, label) {
    const box = el("div");
    box.append(el("strong", value), el("span", label, "soft"));
    return box;
  }

  function table(header, rows) {
    const box = el("div", null, "scroll");
    const grid = el("table");
    const line = (cells, tag) => {
      const row = el("tr");
      cells.forEach((cell) => row.append(el(tag, cell)));
      return row;
    };
    const head = el("thead");
    head.append(line(header, "th"));
    const body = el("tbody");
    rows.forEach((row) => body.append(line(row, "td")));
    grid.append(head, body);
    box.append(grid);
    return box;
  }

  function legend(items) {
    const box = el("p", null, "legend");
    for (const [kind, text] of items) {
      const swatch = document.createElementNS("http://www.w3.org/2000/svg", "svg");
      swatch.setAttribute("viewBox", "0 0 10 10");
      const mark = document.createElementNS("http://www.w3.org/2000/svg", "rect");
      Object.entries({ width: 10, height: 10, rx: 2, class: kind }).forEach(([k, v]) => mark.setAttribute(k, v));
      swatch.append(mark);
      const item = el("span");
      item.append(swatch, text);
      box.append(item);
    }
    return box;
  }

  function renderEnergy() {
    const box = $("energy");
    const { rows } = diary.energy;
    document.querySelectorAll("[data-needs-energy]").forEach((b) => { b.hidden = !rows.length; });
    if (box.children.length) return; // non dipende dalle correzioni
    if (!rows.length) {
      const empty = el("div", null, "card");
      empty.append(el("p", "Nessun registro energia. Quando apri il diario, aggiungi i file .ene che trovi accanto, nella microSD."));
      box.append(empty);
      return;
    }
    const last = rows[rows.length - 1];
    const days = ScbbEnergy.days(rows, (utc) => dayKey.format(new Date(utc * 1000))).slice(-31);
    const sum = (name) => rows.reduce((total, r) => total + r[name], 0);
    const summary = el("div", null, "card");
    const stats = el("div", null, "stats");
    stats.append(stat(`${last.soc}%`, last.utc ? `il ${when.format(new Date(last.utc * 1000))}` : "all'ultima riga"),
      stat(wh(sum("inMwh")), "entrati in batteria"), stat(wh(sum("outMwh")), "usciti dalla batteria"));
    summary.append(el("h2", "Batteria"), stats,
      el("p", "Uscita dalla batteria, non consumo degli apparecchi: ciò che il solare dà direttamente al frigo qui non compare.", "hint"));
    box.append(summary);

    if (days.length) {
      const card = el("div", null, "card");
      const describe = (d) => `${dayText(d.day)}: entrati ${wh(d.inMwh)}, usciti ${wh(d.outMwh)}, carica ${d.minSoc}-${d.maxSoc}%` +
        (d.observed < 77760 ? `, osservate ${number(d.observed / 3600, 1)} ore` : "");
      const readout = el("p", describe(days[days.length - 1]), "hint");
      readout.setAttribute("role", "status");
      const list = el("details");
      list.append(el("summary", "Tabella dei giorni"), table(["Giorno", "Entrati", "Usciti", "Carica", "Ore osservate"],
        [...days].reverse().map((d) => [dayText(d.day), wh(d.inMwh), wh(d.outMwh), `${d.minSoc}-${d.maxSoc}%`, number(d.observed / 3600, 1)])));
      card.append(el("h2", "Energia al giorno, in Wh"), legend([["energy-in", "Entrati"], ["energy-out", "Usciti"]]),
        ScbbChart.bars(days.map((d) => ({ label: dayText(d.day), up: d.inMwh / 1000, down: d.outMwh / 1000 })),
          "Energia entrata e uscita per giorno; i valori sono nella tabella dei giorni", (i) => { readout.textContent = describe(days[i]); }),
        readout, list);
      box.append(card);
    }

    const dated = rows.filter((r) => r.utc).sort((a, b) => a.utc - b.utc);
    const recent = dated.filter((r) => r.utc > dated[dated.length - 1].utc - 7 * 86400);
    if (recent.length > 1) {
      const card = el("div", null, "card");
      const describe = (r) => `${when.format(new Date(r.utc * 1000))}: ${r.soc}%, ${number(r.leftMah / 1000, 1)} Ah, ${number(r.mv / 1000, 2)} V`;
      const readout = el("p", describe(recent[recent.length - 1]), "hint");
      card.append(el("h2", "Carica della batteria, ultimi 7 giorni"),
        ScbbChart.line(recent.map((r) => ({ x: r.utc, y: r.soc })), 2700, [recent[0], recent[recent.length - 1]].map((r) => shortTime.format(new Date(r.utc * 1000))),
          "Percentuale di carica nel tempo", (i) => { readout.textContent = describe(recent[i]); }),
        readout, el("p", "Dove la linea si interrompe, SCBB era spento o non leggeva la batteria.", "hint"));
      box.append(card);
    }

    const sessions = ScbbEnergy.sessions(rows).filter((s) => s.type !== "riposo").reverse();
    const card = el("div", null, "card");
    card.append(el("h2", "Cariche e scariche"));
    if (!sessions.length) card.append(el("p", "Nessuna ancora."));
    else {
      card.append(table(["Inizio", "Tipo", "Durata", "Energia", "Carica"], sessions.slice(0, 100).map((s) => [
        s.startUtc ? shortTime.format(new Date(s.startUtc * 1000)) : "ora non nota",
        s.type + (s.observed < s.seconds * 0.9 ? ", in parte" : ""), duration(Math.round(s.seconds / 60)),
        s.type === "carica" ? `+${wh(s.inMwh)}` : `−${wh(s.outMwh)}`,
        `${s.firstSoc} → ${s.lastSoc}%`])));
      card.append(el("p", "“In parte”: per più di un decimo del tempo SCBB non ha letto la batteria.", "hint"));
    }
    box.append(card);
  }

  // --- Salvataggi -------------------------------------------------------------------
  // iPhone e iPad: il foglio di condivisione, con "Salva su File". Altrove: scaricamento.
  async function deliver(name, text, type) {
    const file = new File([text], name, { type });
    const apple = typeof navigator.standalone === "boolean" && navigator.maxTouchPoints > 1;
    if (apple && navigator.canShare && navigator.canShare({ files: [file] })) {
      try {
        await navigator.share({ files: [file] });
        return `File passato a iOS: ${name}. Controlla che sia dove volevi.`;
      } catch (error) {
        if (error.name === "AbortError") return "";
      }
    }
    const link = el("a");
    link.href = URL.createObjectURL(file);
    link.download = name;
    document.body.append(link);
    link.click();
    link.remove();
    setTimeout(() => URL.revokeObjectURL(link.href), 60000);
    return `File scaricato: ${name}. Controlla che sia nella cartella dei download.`;
  }
  const stamp = () => ScbbExport.italian(Math.floor(Date.now() / 1000)).replace(/[-:]/g, "").replace(" ", "-");

  async function saveFixes() {
    if (!diary.fixes.length) return say("Non ci sono ancora correzioni da salvare.");
    const count = unsaved;
    const saved = diary.fixes;
    try {
      const text = ScbbFiles.writeFixes(keys, saved);
      // Riletto con la stessa procedura di apertura, prima di consegnarlo.
      const lines = text.trim().split("\n").slice(1).map((line) => ScbbCrypto.openLine(keys, line, "C1"));
      const same = lines.length === saved.length + 1 &&
        saved.every((fix, i) => lines[i] && lines[i].text === `C1;${i + 1};${fix.utc};${fix.body}`);
      if (!same) throw new Error("rilettura");
      const result = await deliver(`${keys.name}-correzioni-${stamp()}.scbc`, text, "application/octet-stream");
      if (!result) return say("Salvataggio annullato: le correzioni non sono ancora in un file.");
      unsaved -= count;
      refresh();
      say(result);
    } catch (error) {
      say("Non sono riuscito a preparare il file di correzioni. Non chiudere l'app e riprova.");
    }
  }
  $("save-archive").addEventListener("click", async () => {
    const count = unsaved;
    try {
      const files = [{ path: `vault/${diary.name}.dia`, type: "diary", bytes: diary.bytes }];
      if (diary.fixes.length) {
        files.push({ path: `vault/${diary.name}-correzioni.scbc`, type: "fixes", bytes: new TextEncoder().encode(ScbbFiles.writeFixes(keys, diary.fixes)) });
      }
      files.push(...diary.energy.files, ...diary.kept);
      const bytes = await ScbbArchive.write(diary.name, files, Math.floor(Date.now() / 1000));
      const result = await deliver(`${diary.name}-copia-${stamp()}.scbb`, bytes, "application/octet-stream");
      if (!result) return say("Salvataggio annullato.");
      unsaved -= count;
      refresh();
      say(result);
    } catch (error) {
      say("Non sono riuscito a preparare la copia. Salva il file di correzioni e riprova.");
    }
  });
  document.querySelectorAll("[data-save-fixes]").forEach((b) => b.addEventListener("click", saveFixes));

  $("more-fixes").addEventListener("change", async (event) => {
    try {
      const loaded = await loadFixes(keys, diary.fixes, event.target.files);
      diary.fixes = loaded.fixes;
      diary.damagedFixes = [...diary.damagedFixes, ...loaded.damaged];
      refresh();
      say("Correzioni aggiunte. Il prossimo file che salvi le contiene tutte.");
    } catch (error) {
      say(explain(error));
    }
    event.target.value = "";
  });

  const EXPORTS = {
    refuels: (now) => ["rifornimenti", "csv", "text/csv", ScbbExport.refuelsCsv(diary, now)],
    trips: (now) => ["viaggi", "csv", "text/csv", ScbbExport.tripsCsv(diary, now)],
    gpx: (now) => ["punti", "gpx", "application/gpx+xml", ScbbExport.gpx(diary, now)],
    json: (now) => ["completo", "json", "application/json", ScbbExport.json(diary, now)],
    energy: () => ["energia", "csv", "text/csv", ScbbEnergy.rowsCsv(diary.energy.rows)],
    sessions: () => ["sessioni", "csv", "text/csv", ScbbEnergy.sessionsCsv(diary.energy.rows)],
  };
  document.querySelectorAll("[data-export]").forEach((button) => button.addEventListener("click", async () => {
    const [what, extension, type, text] = EXPORTS[button.dataset.export](Math.floor(Date.now() / 1000));
    say(await deliver(`${diary.name}-${what}-${stamp()}.${extension}`, text, type) || "Esportazione annullata.");
  }));

  // Per installarla serve un indirizzo web. Da file:// WebKit rifiuta il manifest con un errore.
  if (location.protocol !== "file:") {
    const manifest = el("link");
    manifest.rel = "manifest";
    manifest.href = "manifest.webmanifest";
    document.head.append(manifest);
  }
  // Copia per l'uso senza rete: solo dove il browser la permette (https).
  if ("serviceWorker" in navigator && window.isSecureContext && location.protocol !== "file:") {
    navigator.serviceWorker.register("sw.js").catch(() => {});
  }
})();

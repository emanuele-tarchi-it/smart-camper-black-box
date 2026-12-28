// Registro energia (.ene): righe, sessioni, giorni, esportazione. Formato: docs/energy-log-format.md
"use strict";
const ScbbEnergy = (() => {
  const KIND = "SCBB-ENERGIA";
  const PHASES = ["riposo", "carica", "scarica"];
  const FIELDS = {
    b: ["boot"], u: ["end"], d: ["seconds", "observed"], z: ["phase", "session"], s: ["soc", "leftMah"], v: ["mv"],
    w: ["minMw", "maxMw"], e: ["inMwh", "outMwh"], a: ["inMah", "outMah"], t: ["minDeciC", "maxDeciC"],
    c: ["minCell", "maxCell", "delta"], p: ["protection", "fets", "cycles"],
  };
  const REQUIRED = "budzsvweap";
  const isLog = (bytes) => new TextDecoder("latin1").decode(bytes.subarray(0, KIND.length)) === KIND;

  // null = riga che questa versione non capisce
  function parse(text) {
    const parts = text.split(";");
    if (parts.length < 4 || parts[3] !== "CA" || !/^\d+$/.test(parts[2])) return null;
    const row = { number: Number(parts[1]), utc: Number(parts[2]) };
    for (const part of parts.slice(4)) {
      const names = Object.hasOwn(FIELDS, part[0]) && part[1] === "=" ? FIELDS[part[0]] : [];
      const values = part.slice(2).split(",");
      if (names.length && (values.length < names.length || !values.every((v) => /^-?\d{1,12}$/.test(v)))) return null;
      names.forEach((name, i) => { row[name] = Number(values[i]); });
    }
    const complete = [...REQUIRED].every((key) => FIELDS[key].every((name) => name in row));
    return complete && row.phase in PHASES ? row : null;
  }

  // files: [{path, bytes}] -> {rows, bad, unknown, missing}
  async function open(keys, files, onProgress) {
    const byNumber = new Map();
    let bad = 0;
    let unknown = 0;
    let last = performance.now();
    for (const file of files) {
      const lines = new TextDecoder("latin1").decode(file.bytes).split("\n");
      const header = /^SCBB-ENERGIA;(\d+);([0-9a-f]{8})$/.exec(lines[0]);
      if (!header) throw new ScbbFiles.FileError(`${file.path}: non è un registro energia SCBB.`);
      if (header[1] !== "1") throw new ScbbFiles.FileError(`${file.path}: è di una versione più nuova, serve un'app aggiornata.`);
      if (header[2] !== keys.name) throw new ScbbFiles.FileError(`${file.path}: è di un altro diario.`);
      for (let i = 1; i < lines.length; ++i) {
        if (!lines[i]) continue;
        const record = ScbbCrypto.openLine(keys, lines[i], "W1");
        const row = record && parse(record.text);
        if (!record) ++bad;
        else if (!row) ++unknown;
        else if (!byNumber.has(row.number)) byNumber.set(row.number, row);
        if (performance.now() - last > 100) { // lascia respirare lo schermo
          if (onProgress) onProgress(i / lines.length);
          await new Promise((resolve) => setTimeout(resolve, 0));
          last = performance.now();
        }
      }
    }
    const rows = [...byNumber.values()].sort((a, b) => a.number - b.number);
    return { rows: date(rows), bad, unknown };
  }

  // Il GPS puo' trovare l'ora tardi: la riga piu' vicina della stessa accensione data le altre.
  function date(rows) {
    for (let start = 0; start < rows.length;) {
      let end = start;
      while (end < rows.length && rows[end].boot === rows[start].boot) ++end;
      let known = null;
      const near = (row, other) => {
        if (other && !row.utc && (!row.guess || Math.abs(other.end - row.end) < row.guess[0])) {
          row.guess = [Math.abs(other.end - row.end), other.utc + row.end - other.end];
        }
      };
      for (let i = start; i < end; ++i) {
        near(rows[i], known);
        if (rows[i].utc) known = rows[i];
      }
      known = null;
      for (let i = end - 1; i >= start; --i) {
        near(rows[i], known);
        if (rows[i].utc) known = rows[i];
      }
      for (let i = start; i < end; ++i) {
        if (rows[i].guess) rows[i].utc = rows[i].guess[1];
        delete rows[i].guess;
      }
      start = end;
    }
    return rows;
  }

  const SUMS = ["observed", "inMwh", "outMwh", "inMah", "outMah"];

  function sessions(rows) {
    const found = new Map();
    for (const r of rows) {
      const key = `${r.boot};${r.session};${r.phase}`;
      if (!found.has(key)) {
        found.set(key, { type: PHASES[r.phase], boot: r.boot, start: r.session, startUtc: 0, endUtc: 0, firstSoc: r.soc, maxMw: 0,
                         observed: 0, inMwh: 0, outMwh: 0, inMah: 0, outMah: 0 });
      }
      const s = found.get(key);
      SUMS.forEach((name) => { s[name] += r[name]; });
      s.seconds = r.end - r.session;
      s.lastSoc = r.soc;
      s.maxMw = Math.max(s.maxMw, Math.abs(r.minMw), Math.abs(r.maxMw));
      if (r.utc) [s.startUtc, s.endUtc] = [r.utc - r.end + r.session, r.utc];
    }
    return [...found.values()];
  }

  // Un tratto vale per il giorno in cui finisce. Senza ora non si inventa un giorno.
  function days(rows, dayOf) {
    const found = new Map();
    for (const r of rows) {
      if (!r.utc) continue;
      const day = dayOf(r.utc);
      if (!found.has(day)) found.set(day, { day, observed: 0, inMwh: 0, outMwh: 0, inMah: 0, outMah: 0, minSoc: 100, maxSoc: 0 });
      const d = found.get(day);
      SUMS.forEach((name) => { d[name] += r[name]; });
      d.minSoc = Math.min(d.minSoc, r.soc);
      d.maxSoc = Math.max(d.maxSoc, r.soc);
    }
    return [...found.values()];
  }

  const iso = (utc) => (utc ? new Date(utc * 1000).toISOString().replace(".000", "") : "");
  const comma = (value, scale) => (value === undefined ? "" : String(value / scale).replace(".", ","));
  const csv = (rows) => "\ufeff" + rows.map((row) => row.join(";")).join("\r\n") + "\r\n";

  const rowsCsv = (rows) => csv([
    ["riga", "fine_utc", "accensione", "fine_s", "durata_s", "osservati_s", "fase", "soc", "ah_residui", "volt", "watt_min", "watt_max",
     "wh_entrati", "wh_usciti", "ah_entrati", "ah_usciti", "temp_min", "temp_max", "cella_min_mv", "cella_max_mv", "delta_max_mv",
     "protezioni", "mos", "cicli"],
    ...rows.map((r) => [r.number, iso(r.utc), r.boot, r.end, r.seconds, r.observed, PHASES[r.phase], r.soc, comma(r.leftMah, 1000),
      comma(r.mv, 1000), comma(r.minMw, 1000), comma(r.maxMw, 1000), comma(r.inMwh, 1000), comma(r.outMwh, 1000), comma(r.inMah, 1000),
      comma(r.outMah, 1000), comma(r.minDeciC, 10), comma(r.maxDeciC, 10), r.minCell ?? "", r.maxCell ?? "", r.delta ?? "",
      r.protection, r.fets, r.cycles]),
  ]);

  const sessionsCsv = (rows) => csv([
    ["tipo", "inizio_utc", "fine_utc", "accensione", "inizio_s", "durata_s", "osservati_s", "soc_iniziale", "soc_finale", "wh_entrati",
     "wh_usciti", "ah_entrati", "ah_usciti", "watt_max"],
    ...sessions(rows).map((s) => [s.type, iso(s.startUtc), iso(s.endUtc), s.boot, s.start, s.seconds, s.observed, s.firstSoc, s.lastSoc,
      comma(s.inMwh, 1000), comma(s.outMwh, 1000), comma(s.inMah, 1000), comma(s.outMah, 1000), comma(s.maxMw, 1000)]),
  ]);

  return { isLog, open, parse, sessions, days, rowsCsv, sessionsCsv };
})();

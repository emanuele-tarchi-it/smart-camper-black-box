// Dai byte dei file alle righe aperte, e file delle correzioni.
// Il file .dia viene solo letto: ha un solo scrittore, il M5Stack.
"use strict";
const ScbbFiles = (() => {
  const DIARY = "SCBB-DIARIO";
  const FIXES = "SCBB-CORREZIONI";
  const MAX_BYTES = 50 * 1024 * 1024;

  class FileError extends Error {}

  function linesOf(bytes) {
    if (bytes.length > MAX_BYTES) throw new FileError("Il file è troppo grande per essere un diario.");
    // Un byte = un carattere: una riga rovinata resta una riga.
    const text = new TextDecoder("latin1").decode(bytes);
    return text.split("\n").map((line) => (line.endsWith("\r") ? line.slice(0, -1) : line));
  }

  function headerOf(line) {
    const parts = /^(SCBB-[A-Z]+);(\d+);([0-9a-f]{8})$/.exec(line);
    return parts && { kind: parts[1], version: parts[2], name: parts[3] };
  }

  // Intervalli di numeri che mancano: [[da, a], ...]
  function gapsIn(sorted) {
    const gaps = [];
    let expected = 1;
    for (const { number } of sorted) {
      if (number > expected) gaps.push([expected, number - 1]);
      expected = number + 1;
    }
    return gaps;
  }

  async function openLines(keys, lines, tag, kind, onProgress) {
    const byNumber = new Map();
    let bad = 0;
    let conflicts = 0;
    let last = performance.now();
    for (let i = 0; i < lines.length; ++i) {
      const line = lines[i];
      if (line && !line.startsWith(`${kind};1;`)) {
        const record = ScbbCrypto.openLine(keys, line, tag);
        if (!record || !ScbbDiary.parse(record.text)) {
          ++bad;
        } else if (!byNumber.has(record.number)) {
          byNumber.set(record.number, record);
        } else if (byNumber.get(record.number).text !== record.text) {
          ++conflicts; // vale la prima; i numeri non si riusano
        }
      }
      if (performance.now() - last > 100) { // lascia respirare lo schermo
        if (onProgress) onProgress(i / lines.length);
        await new Promise((resolve) => setTimeout(resolve, 0));
        last = performance.now();
      }
    }
    const records = [...byNumber.values()].sort((a, b) => a.number - b.number);
    const gaps = gapsIn(records);
    const missing = gaps.reduce((sum, [from, to]) => sum + to - from + 1, 0);
    return { records, bad, conflicts, gaps, missing };
  }

  async function openFile(keys, bytes, kind, tag, onProgress) {
    const lines = linesOf(bytes);
    const header = headerOf(lines[0]);
    const what = kind === DIARY ? "un diario SCBB" : "un file di correzioni SCBB";
    if (header && header.kind !== kind) {
      if (header.kind === FIXES) throw new FileError("Questo è un file di correzioni, non un diario: serve il file .dia.");
      if (header.kind === DIARY) throw new FileError("Questo è un diario, non un file di correzioni.");
      throw new FileError(`Il file non è ${what}.`);
    }
    if (header && header.version !== "1") {
      throw new FileError("Il file è di una versione più nuova: serve un'app aggiornata.");
    }
    if (header && header.name !== keys.name) {
      throw new FileError(`Il codice è di un altro diario: apre ${keys.name}, il file scelto è ${header.name}.`);
    }
    const result = await openLines(keys, lines, tag, kind, onProgress);
    // Prima riga rovinata: si prosegue solo se almeno una riga e' davvero di questo codice.
    if (!header && result.records.length === 0) {
      throw new FileError(`Il file non è ${what}, è rovinato o è di un altro codice.`);
    }
    result.headerDamaged = !header;
    return result;
  }

  const openDiary = (keys, bytes, onProgress) => openFile(keys, bytes, DIARY, "E1", onProgress);

  // Correzioni: [{utc, body}], body = "RD;r=...". L'ultima riga "FI" dice che il file e' intero.
  async function openFixes(keys, bytes) {
    const result = await openFile(keys, bytes, FIXES, "C1");
    const fixes = [];
    let closed = false;
    for (const { text } of result.records) {
      const [, , utc, ...rest] = text.split(";");
      if (rest[0] === "FI") closed = true;
      else fixes.push({ utc: Number(utc), body: rest.join(";") });
    }
    return { fixes, bad: result.bad, incomplete: !closed || result.missing > 0 || result.bad > 0 };
  }

  // Unisce senza doppioni, in ordine di tempo.
  function mergeFixes(a, b) {
    const seen = new Map();
    for (const fix of [...a, ...b]) seen.set(`${fix.utc};${fix.body}`, fix);
    // A parita' di ora decide il testo: lo stesso risultato in qualunque ordine si aprano i file.
    return [...seen.values()].sort((x, y) => x.utc - y.utc || (x.body < y.body ? -1 : x.body > y.body ? 1 : 0));
  }

  // Sempre strettamente crescente, anche con l'orologio del telefono sbagliato.
  function newFix(fixes, body, nowSeconds) {
    const last = fixes.reduce((max, fix) => Math.max(max, fix.utc), 0);
    return { utc: Math.max(nowSeconds, last + 1), body };
  }

  function writeFixes(keys, fixes) {
    const lines = [`${FIXES};1;${keys.name}`];
    fixes.forEach((fix, i) => {
      lines.push(ScbbCrypto.sealLine(keys, i + 1, `C1;${i + 1};${fix.utc};${fix.body}`, "C1"));
    });
    const end = fixes.length + 1;
    const utc = fixes.length ? fixes[fixes.length - 1].utc : 0;
    lines.push(ScbbCrypto.sealLine(keys, end, `C1;${end};${utc};FI`, "C1"));
    return lines.join("\n") + "\n";
  }

  return { FileError, openDiary, openFixes, mergeFixes, newFix, writeFixes };
})();

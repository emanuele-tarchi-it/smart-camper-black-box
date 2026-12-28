// File .scbb: uno ZIP con dentro i file gia' cifrati, identici. Formato: docs/scbb-file.md
"use strict";
const ScbbArchive = (() => {
  const { FileError } = ScbbFiles;
  const MAX_BYTES = 100 * 1024 * 1024;
  const MAX_ENTRIES = 1000;
  const SAFE = /^(?!.*(^|\/)\.{1,2}(\/|$))[A-Za-z0-9._-]+(\/[A-Za-z0-9._-]+)*$/;
  const utf8 = new TextEncoder();
  const broken = () => new FileError("Il file .scbb è rovinato o incompleto: usa un'altra copia, o i file sciolti.");

  const CRC = Uint32Array.from({ length: 256 }, (_, n) => {
    for (let k = 0; k < 8; ++k) n = n & 1 ? (n >>> 1) ^ 0xedb88320 : n >>> 1;
    return n >>> 0;
  });
  function crc32(bytes) {
    let crc = 0xffffffff;
    for (let i = 0; i < bytes.length; ++i) crc = CRC[(crc ^ bytes[i]) & 255] ^ (crc >>> 8);
    return (crc ^ 0xffffffff) >>> 0;
  }
  const sha256 = (bytes) => sodium.to_hex(sodium.crypto_hash_sha256(bytes));
  const isArchive = (bytes) => bytes[0] === 0x50 && bytes[1] === 0x4b && bytes[2] === 3 && bytes[3] === 4;

  // entries: [{path, bytes}] -> ZIP senza compressione
  function zip(entries, date) {
    const time = (date.getHours() << 11) | (date.getMinutes() << 5) | (date.getSeconds() >> 1);
    const day = (Math.max(0, date.getFullYear() - 1980) << 9) | ((date.getMonth() + 1) << 5) | date.getDate();
    const parts = [];
    const index = [];
    let offset = 0;
    for (const { path, bytes } of entries) {
      const name = utf8.encode(path);
      const common = new DataView(new ArrayBuffer(26)); // versione ... lunghezza dei campi extra
      [[0, 10], [6, time], [8, day], [22, name.length]].forEach(([at, value]) => common.setUint16(at, value, true));
      [[10, crc32(bytes)], [14, bytes.length], [18, bytes.length]].forEach(([at, value]) => common.setUint32(at, value, true));
      const shared = new Uint8Array(common.buffer);
      parts.push(Uint8Array.of(0x50, 0x4b, 3, 4), shared, name, bytes);
      const tail = new DataView(new ArrayBuffer(14)); // commento, disco, attributi, posizione
      tail.setUint32(10, offset, true);
      index.push(Uint8Array.of(0x50, 0x4b, 1, 2, 10, 0), shared, new Uint8Array(tail.buffer), name);
      offset += 30 + name.length + bytes.length;
    }
    const size = index.reduce((sum, part) => sum + part.length, 0);
    const end = new DataView(new ArrayBuffer(22));
    end.setUint32(0, 0x06054b50, true);
    end.setUint16(8, entries.length, true);
    end.setUint16(10, entries.length, true);
    end.setUint32(12, size, true);
    end.setUint32(16, offset, true);
    const out = new Uint8Array(offset + size + 22);
    let at = 0;
    for (const part of [...parts, ...index, new Uint8Array(end.buffer)]) {
      out.set(part, at);
      at += part.length;
    }
    return out;
  }

  async function inflate(data, size) {
    if (typeof DecompressionStream === "undefined") throw new FileError("Questo browser non apre gli ZIP compressi: usa il file .scbb originale.");
    const out = new Uint8Array(size);
    let used = 0;
    const reader = new Blob([data]).stream().pipeThrough(new DecompressionStream("deflate-raw")).getReader();
    for (;;) {
      const { done, value } = await reader.read();
      if (done) break;
      if (used + value.length > size) throw broken(); // si espande oltre il dichiarato
      out.set(value, used);
      used += value.length;
    }
    if (used !== size) throw broken();
    return out;
  }

  // -> Map(percorso -> byte). Vale l'indice in fondo.
  async function unzip(bytes) {
    const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    let end = bytes.length - 22;
    while (end >= 0 && end > bytes.length - 65558 && view.getUint32(end, true) !== 0x06054b50) --end;
    if (end < 0 || end <= bytes.length - 65558) throw broken();
    const count = view.getUint16(end + 10, true);
    if (count > MAX_ENTRIES) throw broken();
    const files = new Map();
    let at = view.getUint32(end + 16, true);
    let total = 0;
    for (let i = 0; i < count; ++i) {
      if (view.getUint32(at, true) !== 0x02014b50) throw broken();
      const [flags, method] = [view.getUint16(at + 8, true), view.getUint16(at + 10, true)];
      const [packed, size] = [view.getUint32(at + 20, true), view.getUint32(at + 24, true)];
      const nameLength = view.getUint16(at + 28, true);
      const local = view.getUint32(at + 42, true);
      const path = new TextDecoder().decode(bytes.subarray(at + 46, at + 46 + nameLength));
      at += 46 + nameLength + view.getUint16(at + 30, true) + view.getUint16(at + 32, true);
      if (path.endsWith("/") && SAFE.test(path.slice(0, -1))) continue;
      total += size;
      if (!SAFE.test(path) || files.has(path) || flags & 1 || (method !== 0 && method !== 8) || total > MAX_BYTES) throw broken();
      if (view.getUint32(local, true) !== 0x04034b50) throw broken();
      const start = local + 30 + view.getUint16(local + 26, true) + view.getUint16(local + 28, true);
      if (start + packed > bytes.length || (method === 0 && packed !== size)) throw broken();
      const data = bytes.subarray(start, start + packed);
      files.set(path, method === 0 ? data.slice() : await inflate(data, size));
    }
    return files;
  }

  // -> {name, files: [{path, type, bytes}], problems: [testo]}
  async function open(bytes) {
    if (bytes.length > MAX_BYTES) throw new FileError("Il file .scbb è troppo grande per questa app.");
    let entries;
    let manifest;
    try {
      entries = await unzip(bytes);
      if (entries.has("manifest.json")) manifest = JSON.parse(new TextDecoder().decode(entries.get("manifest.json")));
    } catch (error) {
      throw error instanceof FileError ? error : broken();
    }
    if (!manifest || manifest.format !== "scbb" || !Array.isArray(manifest.files)) throw new FileError("Il file è uno ZIP, ma non un archivio SCBB.");
    if (!/^0\.1\./.test(manifest.version)) throw new FileError("L'archivio .scbb è di una versione diversa: serve un'app aggiornata.");
    const files = [];
    const problems = [];
    const seen = new Set();
    for (const item of manifest.files) {
      if (!item || typeof item.path !== "string" || typeof item.type !== "string" || seen.has(item.path)) throw broken();
      seen.add(item.path);
      const data = entries.get(item.path);
      if (!data) {
        problems.push(`Nell'archivio manca ${SAFE.test(item.path) ? item.path : "un file"}.`);
        continue;
      }
      if (data.length !== item.bytes || sha256(data) !== item.sha256) problems.push(`Nell'archivio ${item.path} è rovinato: uso la parte leggibile.`);
      files.push({ path: item.path, type: item.type, bytes: data });
    }
    if (files.filter((f) => f.type === "diary").length !== 1) throw new FileError("Nell'archivio .scbb non c'è un diario.");
    return { name: String(manifest.diary), files, problems };
  }

  const README = (name) => "Copia di un diario Smart Camper Black Box.\r\n\r\n" +
    "I file nella cartella vault sono cifrati. Si aprono solo con il codice di recupero di questo diario, con l'app SCBB.\r\n" +
    "Senza il codice non li recupera nessuno. Non conservare il codice insieme a questo file.\r\n\r\n" +
    `Diario: ${name}\r\nFormato: https://github.com/emanuele-tarchi-it/smart-camper-black-box\r\n`;

  // files: [{path, type, bytes}], il diario per primo. Riletto prima di restituirlo.
  async function write(name, files, nowSeconds) {
    const manifest = {
      format: "scbb", version: "0.1.0", created: nowSeconds, generator: { name: "scbb-web", version: "1" }, diary: name,
      files: files.map((f) => ({ path: f.path, type: f.type, privacy: "encrypted", bytes: f.bytes.length, sha256: sha256(f.bytes) })),
      extensions: [],
    };
    const bytes = zip([
      { path: "manifest.json", bytes: utf8.encode(JSON.stringify(manifest, null, 2) + "\n") },
      { path: "LEGGIMI.txt", bytes: utf8.encode(README(name)) }, ...files,
    ], new Date(nowSeconds * 1000));
    const again = await open(bytes);
    const same = again.problems.length === 0 && again.files.length === files.length &&
      again.files.every((f, i) => f.path === files[i].path && sha256(f.bytes) === manifest.files[i].sha256);
    if (!same) throw new Error("rilettura");
    return bytes;
  }

  return { isArchive, open, write };
})();

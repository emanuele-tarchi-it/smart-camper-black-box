// Che cosa significano le righe gia' aperte. Stesse regole di lib/diary_reader,
// senza i suoi limiti di memoria: docs/m3-trip-diary.md
"use strict";
const ScbbDiary = (() => {
  const TRIP_END_MINUTES = 240;
  const MAX_TEXT = 160;
  const U32 = 0xffffffff;
  const FIELDS = { o: "odometer", r: "ref", l: "litres", c: "cost", k: "kilometres", m: "minutes", f: "full" };

  function u32(text) {
    if (!/^\d+$/.test(text)) return null;
    const value = Number(text);
    return value <= U32 ? value : null;
  }

  // "S1;numero;utc;TIPO[;campo=valore...]" -> oggetto, oppure null.
  function parse(text) {
    const parts = text.split(";");
    if (text.length >= MAX_TEXT || parts.length < 4 || !/^[SC]1$/.test(parts[0]) || parts[3].length !== 2) return null;
    const line = { id: u32(parts[1]), utc: u32(parts[2]), type: parts[3], position: null, full: -1,
                   odometer: 0, ref: 0, litres: 0, cost: 0, kilometres: 0, minutes: 0 };
    if (!line.id || line.utc === null) return null;
    for (const part of parts.slice(4)) {
      if (part[1] !== "=") continue;
      const key = part[0];
      const value = part.slice(2);
      if (key === "p") {
        const pair = /^(-?\d+),(-?\d+)$/.exec(value);
        if (!pair) return null;
        const [latE7, lonE7] = [Number(pair[1]), Number(pair[2])];
        if (Math.abs(latE7) > 900000000 || Math.abs(lonE7) > 1800000000) return null;
        line.position = { latE7, lonE7 };
      } else if (Object.hasOwn(FIELDS, key)) {
        const number = u32(value);
        if (number === null) return null;
        line[FIELDS[key]] = key === "f" ? (number ? 1 : 0) : number;
      } // campi sconosciuti: di una versione futura
    }
    return line;
  }

  const isComplete = (r) => Boolean(r.litres && r.cost && r.kilometres && r.full >= 0);

  function applyDetails(refuel, line, fromApp) {
    for (const field of ["litres", "cost", "kilometres"]) {
      if (!line[field]) continue;
      refuel[field] = line[field];
      if (fromApp) refuel.fixed = true;
    }
    if (line.full >= 0) {
      refuel.full = line.full;
      if (fromApp) refuel.fixed = true;
    }
  }

  // records: righe in ordine di numero. fixes: correzioni dell'app, dopo il diario.
  function interpret(records, fixes = []) {
    const trips = [];
    const stops = [];
    const refuels = [];
    const byId = new Map();
    let losses = 0;
    let orphans = 0; // dati di un rifornimento la cui riga manca
    let unknown = 0;
    let trip = null; // quello aperto
    let stop = null; // sosta in corso
    const moment = (l) => ({ utc: l.utc, position: l.position, odometer: l.odometer });
    const close = (end) => {
      trip.end = end;
      trip.open = false;
      trip = null;
    };

    for (const record of records) {
      const l = parse(record.text);
      if (l.type === "DP") {
        if (stop) {
          const from = stop.moment.utc;
          stop.minutes = from && l.utc > from ? Math.floor((l.utc - from) / 60) : l.minutes;
          stop.ended = true;
          if (trip && stop.minutes >= TRIP_END_MINUTES) {
            stop.arrival = true;
            close(stop.moment);
          }
          stop = null;
        }
        if (!trip) {
          trip = { id: l.id, start: moment(l), end: null, open: true, stops: [] };
          trips.push(trip);
        }
      } else if (l.type === "TE") {
        if (trip) {
          if (stop) stop.arrival = true;
          close(stop ? stop.moment : moment(l));
        }
      } else if (l.type === "ST") {
        stop = { id: l.id, moment: moment(l), minutes: 0, ended: false, arrival: false, trip: trip ? trip.id : 0 };
        stops.push(stop);
        if (trip) trip.stops.push(stop);
      } else if (l.type === "RF") {
        const refuel = { id: l.id, moment: moment(l), litres: 0, cost: 0, kilometres: 0, full: -1, fixed: false };
        refuels.push(refuel);
        byId.set(l.id, refuel);
      } else if (l.type === "RD") {
        const refuel = byId.get(l.ref);
        if (refuel) applyDetails(refuel, l, false);
        else ++orphans;
      } else if (l.type === "GP") {
        ++losses;
      } else {
        ++unknown;
      }
    }
    let strayFixes = 0;
    for (const fix of fixes) {
      const l = parse(`C1;1;${fix.utc};${fix.body}`);
      const refuel = l && l.type === "RD" && byId.get(l.ref);
      if (refuel) applyDetails(refuel, l, true);
      else ++strayFixes;
    }
    for (const refuel of refuels) refuel.pending = !isComplete(refuel);
    return { trips, stops, refuels, losses, orphans, unknown, strayFixes };
  }

  // Metri dell'odometro stimato; null se non si puo' dire.
  function tripMetres(trip) {
    if (!trip.end || !trip.start.odometer || !trip.end.odometer) return null;
    const metres = trip.end.odometer - trip.start.odometer;
    return metres >= 0 ? metres : null; // odometro corretto a mano nel frattempo
  }

  // Millesimi di euro al litro; 0 se mancano litri o costo.
  function milliEuroPerLitre(r) {
    return r.litres && r.cost ? Math.floor((r.cost * 1000 + Math.floor(r.litres / 2)) / r.litres) : 0;
  }

  // Da pieno a pieno, con tutti i rifornimenti in mezzo completi. Altrimenti null.
  function fuelStats(refuels, index) {
    const last = refuels[index];
    if (last.pending || last.full !== 1) return null;
    let litres = 0;
    let cost = 0;
    for (let i = index; i >= 0; --i) {
      const r = refuels[i];
      if (r.pending) return null;
      if (i !== index && r.full === 1) {
        const kilometres = last.kilometres - r.kilometres;
        if (kilometres <= 0) return null;
        return { kilometres, litres, cost, milliLitresPer100Km: Math.floor((litres * 1000) / kilometres),
                 tenthCentsPerKm: Math.floor((cost * 10) / kilometres) };
      }
      litres += r.litres;
      cost += r.cost;
    }
    return null;
  }

  // "45,30" -> 4530 con decimals 2. "" -> 0. null se non e' un numero chiaro.
  function readAmount(typed, decimals, max) {
    let text = typed.replace(/[\s€']/g, "");
    if (text === "") return 0;
    if (decimals === 0) {
      if (/^\d{1,3}(\.\d{3})+$/.test(text)) text = text.replaceAll(".", "");
      if (!/^\d+$/.test(text)) return null;
    } else if (text.includes(",")) {
      if (!/^(\d+|\d{1,3}(\.\d{3})+),\d+$/.test(text)) return null;
      text = text.replaceAll(".", "").replace(",", ".");
    }
    const parts = /^(\d+)(?:\.(\d+))?$/.exec(text);
    if (!parts || (parts[2] || "").length > decimals) return null;
    const value = Number(parts[1] + (parts[2] || "").padEnd(decimals, "0"));
    return value > 0 && value <= max ? value : null;
  }

  // Corpo della correzione: solo cio' che cambia. "" se non cambia nulla.
  function fixBody(refuel, wanted) {
    let body = "";
    for (const [key, field] of [["l", "litres"], ["c", "cost"], ["k", "kilometres"]]) {
      if (wanted[field] && wanted[field] !== refuel[field]) body += `;${key}=${wanted[field]}`;
    }
    if (wanted.full >= 0 && wanted.full !== refuel.full) body += `;f=${wanted.full}`;
    return body && `RD;r=${refuel.id}${body}`;
  }

  return { parse, interpret, tripMetres, milliEuroPerLitre, fuelStats, readAmount, fixBody };
})();

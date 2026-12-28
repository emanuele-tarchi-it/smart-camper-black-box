// Esportazioni leggibili da altri programmi. NON sono cifrate.
"use strict";
const ScbbExport = (() => {
  const zone = new Intl.DateTimeFormat("sv-SE", { timeZone: "Europe/Rome", dateStyle: "short", timeStyle: "medium" });
  const iso = (utc) => (utc ? new Date(utc * 1000).toISOString().replace(".000", "") : "");
  const italian = (utc) => (utc ? zone.format(new Date(utc * 1000)) : "");
  const degrees = (e7) => (e7 / 1e7).toFixed(7);
  const fixed = (value, scale, digits) => (value ? (value / scale).toFixed(digits) : "");
  const comma = (text) => text.replace(".", ",");

  function momentJson(m) {
    return {
      ora_utc: iso(m.utc) || null,
      latitudine: m.position ? m.position.latE7 / 1e7 : null,
      longitudine: m.position ? m.position.lonE7 / 1e7 : null,
      odometro_stimato_m: m.odometer || null,
    };
  }
  const stopJson = (s) => ({ riga: s.id, ...momentJson(s.moment), durata_minuti: s.ended ? s.minutes : null, arrivo: s.arrival });

  // diary: {name, records, fixes, view, health}
  function json(diary, now) {
    const { view } = diary;
    return JSON.stringify({
      formato: "scbb-esportazione", versione: 1, cifrato: false, diario: diary.name, creato_utc: iso(now),
      avvisi: {
        righe_rovinate_o_estranee: diary.health.bad, numeri_mancanti: diary.health.gaps,
        numeri_ripetuti_con_testo_diverso: diary.health.conflicts, prosecuzioni_dopo_perdita: view.losses,
      },
      viaggi: view.trips.map((t) => ({
        riga: t.id, partenza: momentJson(t.start), arrivo: t.end ? momentJson(t.end) : null, concluso: !t.open,
        metri_stimati: ScbbDiary.tripMetres(t), soste: t.stops.map(stopJson),
      })),
      soste_fuori_viaggio: view.stops.filter((s) => !s.trip).map(stopJson),
      rifornimenti: view.refuels.map((r, i) => {
        const stats = ScbbDiary.fuelStats(view.refuels, i);
        return {
          riga: r.id, ...momentJson(r.moment), litri: r.litres / 100 || null, costo_euro: r.cost / 100 || null,
          km_cruscotto: r.kilometres || null, pieno: r.full < 0 ? null : r.full === 1, da_completare: r.pending,
          corretto_nell_app: r.fixed, litri_100km: stats && stats.milliLitresPer100Km / 1000,
          euro_km: stats && stats.tenthCentsPerKm / 1000,
        };
      }),
      // Testo originale: conserva anche cio' che questa versione non capisce.
      righe_originali: diary.records.map((r) => r.text),
      correzioni: diary.fixes.map((f) => ({ ora_utc: iso(f.utc), testo: f.body })),
    }, null, 2) + "\n";
  }

  // Punto e virgola, decimali con la virgola e BOM: cosi' lo apre Excel italiano.
  const csv = (rows) => "\ufeff" + rows.map((row) => row.join(";")).join("\r\n") + "\r\n";
  const momentCsv = (m) => [
    italian(m.utc), iso(m.utc), m.position ? comma(degrees(m.position.latE7)) : "",
    m.position ? comma(degrees(m.position.lonE7)) : "", comma(fixed(m.odometer, 1000, 1)),
  ];
  const MOMENT = ["data_ora_italia", "data_ora_utc", "latitudine", "longitudine", "odometro_stimato_km"];

  function refuelsCsv(diary) {
    const rows = [["riga", ...MOMENT, "litri", "costo_euro", "euro_litro", "km_cruscotto", "pieno", "stato",
                   "corretto_nell_app", "litri_100km", "euro_km"]];
    diary.view.refuels.forEach((r, i) => {
      const stats = ScbbDiary.fuelStats(diary.view.refuels, i);
      rows.push([
        r.id, ...momentCsv(r.moment), comma(fixed(r.litres, 100, 2)), comma(fixed(r.cost, 100, 2)),
        comma(fixed(ScbbDiary.milliEuroPerLitre(r), 1000, 3)), r.kilometres || "", ["", "no", "sì"][r.full + 1],
        r.pending ? "da completare" : "completo", r.fixed ? "sì" : "no",
        stats ? comma(fixed(stats.milliLitresPer100Km, 1000, 3)) : "", stats ? comma(fixed(stats.tenthCentsPerKm, 1000, 3)) : "",
      ]);
    });
    return csv(rows);
  }

  function tripsCsv(diary) {
    const rows = [["viaggio", "evento", "riga", ...MOMENT, "durata_sosta_minuti", "km_viaggio_stimati"]];
    const stopRow = (s) => [s.trip || "", s.arrival ? "arrivo" : "sosta", s.id, ...momentCsv(s.moment), s.ended ? s.minutes : "", ""];
    for (const t of diary.view.trips) {
      const metres = ScbbDiary.tripMetres(t);
      rows.push([t.id, "partenza", t.id, ...momentCsv(t.start), "", metres === null ? "" : comma((metres / 1000).toFixed(1))]);
      t.stops.forEach((s) => rows.push(stopRow(s)));
    }
    diary.view.stops.filter((s) => !s.trip).forEach((s) => rows.push(stopRow(s)));
    return csv(rows);
  }

  // Solo i punti annotati: il diario non contiene la strada percorsa.
  function gpx(diary, now) {
    const { view } = diary;
    const point = (tag, m, name) =>
      `<${tag} lat="${degrees(m.position.latE7)}" lon="${degrees(m.position.lonE7)}">` +
      `${m.utc ? `<time>${iso(m.utc)}</time>` : ""}<name>${name}</name></${tag}>`;
    const has = (m) => m && m.position;
    const out = ['<?xml version="1.0" encoding="UTF-8"?>',
                 '<gpx version="1.1" creator="Smart Camper Black Box" xmlns="http://www.topografix.com/GPX/1/1">',
                 `<metadata><time>${iso(now)}</time></metadata>`];
    for (const s of view.stops) if (has(s.moment)) out.push(point("wpt", s.moment, s.arrival ? "Arrivo" : "Sosta"));
    for (const r of view.refuels) if (has(r.moment)) out.push(point("wpt", r.moment, "Rifornimento"));
    for (const t of view.trips) {
      const points = [[t.start, "Partenza"], ...t.stops.map((s) => [s.moment, s.arrival ? "Arrivo" : "Sosta"])]
        .filter(([m]) => has(m));
      if (points.length === 0) continue;
      out.push(`<rte><name>Viaggio ${italian(t.start.utc) || `riga ${t.id}`}</name>`);
      points.forEach(([m, name]) => out.push(point("rtept", m, name)));
      out.push("</rte>");
    }
    out.push("</gpx>", "");
    return out.join("\n");
  }

  return { json, refuelsCsv, tripsCsv, gpx, italian };
})();

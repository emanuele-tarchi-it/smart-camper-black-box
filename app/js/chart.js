// Due grafici SVG del registro energia. Solo disegno: i numeri arrivano da energy.js.
"use strict";
const ScbbChart = (() => {
  const NS = "http://www.w3.org/2000/svg";
  const [HEIGHT, LEFT, RIGHT, TOP, BOTTOM] = [220, 52, 12, 12, 26];
  let WIDTH = 640; // circa quanto lo schermo, cosi' il testo resta leggibile anche sul telefono

  function node(parent, tag, attributes, text) {
    const n = document.createElementNS(NS, tag);
    for (const [name, value] of Object.entries(attributes)) n.setAttribute(name, value);
    if (text !== undefined) n.textContent = text;
    parent.append(n);
    return n;
  }

  function frame(label) {
    WIDTH = Math.min(640, Math.max(300, window.innerWidth - 66));
    const svg = document.createElementNS(NS, "svg");
    svg.setAttribute("viewBox", `0 0 ${WIDTH} ${HEIGHT}`);
    svg.setAttribute("role", "img");
    svg.setAttribute("aria-label", label);
    svg.setAttribute("class", "chart");
    return svg;
  }

  function grid(svg, y, value, text) {
    node(svg, "line", { x1: LEFT, x2: WIDTH - RIGHT, y1: y(value), y2: y(value), class: value === 0 ? "axis" : "grid" });
    node(svg, "text", { x: LEFT - 6, y: y(value) + 4, "text-anchor": "end" }, text);
  }

  // Passo tondo: 1, 2 o 5 per una potenza di 10.
  function niceStep(range) {
    const power = 10 ** Math.floor(Math.log10(range));
    return [1, 2, 5, 10].map((n) => n * power).find((step) => range / step <= 3);
  }

  // Colonna con la punta arrotondata, dritta sulla linea dello zero.
  function column(svg, x, width, zero, tip, kind) {
    const height = Math.abs(tip - zero);
    if (height < 0.5) return;
    const r = Math.min(4, height, width / 2);
    const up = tip < zero ? 1 : -1;
    node(svg, "path", { class: kind, d: `M${x},${zero}V${tip + up * r}Q${x},${tip} ${x + r},${tip}H${x + width - r}` +
      `Q${x + width},${tip} ${x + width},${tip + up * r}V${zero}Z` });
  }

  // items: [{label, up, down}] in Wh. pick(i) quando si tocca o si passa sopra una colonna.
  function bars(items, label, pick) {
    const svg = frame(label);
    const top = Math.max(1, ...items.map((d) => d.up));
    const bottom = Math.max(0, ...items.map((d) => d.down));
    const step = niceStep(Math.max(top, bottom));
    const [high, low] = [Math.ceil(top / step) * step, Math.ceil(bottom / step) * step];
    const y = (wh) => TOP + ((high - wh) / (high + low)) * (HEIGHT - TOP - BOTTOM);
    for (let v = -low; v <= high + step / 2; v += step) grid(svg, y, Math.round(v * 1000) / 1000, Math.abs(v).toLocaleString("it-IT"));
    const slot = (WIDTH - LEFT - RIGHT) / items.length;
    const width = Math.min(24, Math.max(2, slot - 2));
    const every = Math.ceil((items.length * 48) / (WIDTH - LEFT - RIGHT));
    items.forEach((d, i) => {
      const x = LEFT + slot * i + (slot - width) / 2;
      column(svg, x, width, y(0) - 1, y(d.up), "energy-in");
      column(svg, x, width, y(0) + 1, y(-d.down), "energy-out");
      if (i % every === 0) node(svg, "text", { x: x + width / 2, y: HEIGHT - 8, "text-anchor": "middle" }, d.label);
      const hit = node(svg, "rect", { x: LEFT + slot * i, y: TOP, width: slot, height: HEIGHT - TOP - BOTTOM, class: "hit" });
      ["pointerenter", "click"].forEach((event) => hit.addEventListener(event, () => pick(i)));
    });
    return svg;
  }

  // points: [{x: secondi, y: 0-100}]; una distanza oltre maxGap interrompe la linea.
  function line(points, maxGap, labels, label, pick) {
    const svg = frame(label);
    const [first, last] = [points[0].x, points[points.length - 1].x];
    const x = (s) => LEFT + ((s - first) / Math.max(1, last - first)) * (WIDTH - LEFT - RIGHT);
    const y = (v) => TOP + (1 - v / 100) * (HEIGHT - TOP - BOTTOM);
    [0, 50, 100].forEach((v) => grid(svg, y, v, `${v}%`));
    let path = "";
    points.forEach((p, i) => { path += `${i && p.x - points[i - 1].x <= maxGap ? "L" : "M"}${x(p.x).toFixed(1)},${y(p.y).toFixed(1)}`; });
    node(svg, "path", { d: path, class: "soc-line" });
    node(svg, "text", { x: LEFT, y: HEIGHT - 8 }, labels[0]);
    node(svg, "text", { x: WIDTH - RIGHT, y: HEIGHT - 8, "text-anchor": "end" }, labels[1]);
    const dot = node(svg, "circle", { r: 5, class: "soc-dot", cx: x(last), cy: y(points[points.length - 1].y) });
    const hit = node(svg, "rect", { x: LEFT, y: TOP, width: WIDTH - LEFT - RIGHT, height: HEIGHT - TOP - BOTTOM, class: "hit" });
    const move = (event) => {
      const box = svg.getBoundingClientRect();
      const wanted = first + (((event.clientX - box.left) / box.width) * WIDTH - LEFT) / (WIDTH - LEFT - RIGHT) * (last - first);
      let best = 0;
      points.forEach((p, i) => { if (Math.abs(p.x - wanted) < Math.abs(points[best].x - wanted)) best = i; });
      dot.setAttribute("cx", x(points[best].x));
      dot.setAttribute("cy", y(points[best].y));
      pick(best);
    };
    ["pointermove", "click"].forEach((event) => hit.addEventListener(event, move));
    return svg;
  }

  return { bars, line };
})();

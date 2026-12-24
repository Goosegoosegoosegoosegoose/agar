// The look of Petri on a canvas: plugin/AgarTheme.m, line for line where it matters, so both draw the same strokes.
// Letters: GFS Neohellenic for all words (the plugin has Cinzel and Patrick Hand), the system's own on the keys of the grid.
const PAINTS = {  // [papyrus, night]
  Page: ["#F1E4C8", "#17110D"], Plate: ["#F8EEDB", "#30231A"], Ink: ["#2B2118", "#F5EAD4"], Soft: ["#554030", "#D2BE9C"], Title: ["#7A2C14", "#F4A67C"], Border: ["#8C3A1F", "#C4623A"],
  Leaf: ["#667330", "#9DA85C"], Chosen: ["#17565B", "#86CDCB"], OnChosen: ["#FDF7EA", "#17110D"], Clay: ["#B0421C", "#E07A4C"], Sea: ["#23757A", "#5FB4B8"], Alarm: ["#8E170B", "#FFB04F"]};
const ORDER = Object.keys(PAINTS);
let night = false;
const color = name => PAINTS[name][night ? 1 : 0];
const paints = new Map();
function paint(c) {  // what the core calls a color: 0xRRGGBBAA, or one of the theme's
  if (!c) return null;
  if (!(c & 255)) return color(ORDER[(c >>> 8) - 1]);
  let s = paints.get(c);
  if (!s) paints.set(c, s = `rgba(${c >>> 24},${c >>> 16 & 255},${c >>> 8 & 255},${(c & 255) / 255})`);
  return s;
}

const KEYS = 0, HAND = 1, BOLD = 2, GREEK = 3;
const CAPS = [.71, .621, .623, .623], FACE = ['600 1px -apple-system, "SF Pro Text", system-ui, "Segoe UI", Roboto, sans-serif', '400 1px "GFS Neohellenic", sans-serif', '700 1px "GFS Neohellenic", sans-serif', '700 1px "GFS Neohellenic", sans-serif'];
const fontOf = (font, size) => FACE[font].replace("1px", size.toFixed(2) + "px");
const widths = new Map();
function wide(g, text, font, size) {
  const k = font + text;
  let w = widths.get(k);
  if (w === undefined) {
    if (widths.size > 4000) widths.clear();
    g.font = fontOf(font, 100);
    g.wordSpacing = font === KEYS ? "0px" : "-7px";  // its spaces are wide. Safari may not know this, then they stay so
    widths.set(k, w = g.measureText(text).width / 100);
  }
  return w * size;
}
const forgetWidths = () => widths.clear();  // once the fonts are there
function letters(g, text, x, base, font, size, ink) {
  g.font = fontOf(font, size);
  g.wordSpacing = font === KEYS ? "0px" : (-.07 * size).toFixed(2) + "px";
  g.textAlign = "left"; g.textBaseline = "alphabetic";
  g.fillStyle = ink;
  g.fillText(text, x, base);
}
// One line, made smaller if it has to be. align: 0 left, 1/2 middle, 1 right.
function write(g, text, x, y, w, h, align, font, size, ink) {
  if (font !== KEYS) size *= font === GREEK ? 1.27 : 1.07;  // the sizes are for the plugin's letters, and these are smaller
  let long = wide(g, text, font, size);
  if (long > w) { size = Math.max(size * w / long, font === KEYS ? 6 : 1); long = wide(g, text, font, size); }
  letters(g, text, x + (w - long) * align, y + h / 2 + size * CAPS[font] * (font === KEYS ? .5 : .48), font, size, ink);
}
const middle = (g, text, x, y, w, size, font, ink) => write(g, text, x - w / 2, y, w, 0, .5, font, size, ink);
const LINE = 1.13;  // of the size
function lines(g, text, font, size, w) {
  const rows = [];
  for (const part of text.split("\n")) {
    let row = "";
    for (const word of part.split(" ")) {
      const longer = row ? row + " " + word : word;
      if (row && wide(g, longer, font, size) > w) { rows.push(row); row = word; } else row = longer;
    }
    rows.push(row);
  }
  return rows;
}
function paragraph(g, text, x, y, w, h, align, font, size, ink) {
  let rows = lines(g, text, font, size, w);
  while (h > 0 && size > 12 && rows.length * size * LINE > h + 3) rows = lines(g, text, font, size -= .5, w);
  const each = size * LINE;
  let top = y + Math.max(0, (h - rows.length * each) / 2);
  rows.forEach((row, i) => letters(g, row, x + (w - wide(g, row, font, size)) * align, top + (i + 1) * each - size * .27, font, size, ink));
}

// ---------------------------------------------------------------- a pen with a hand behind it

// Looks random but is the same every time, so nothing trembles when it is drawn again.
function chance(n) {  // 0 to 1
  n = (n ^ 61 ^ (n >>> 16)) >>> 0;
  n = Math.imul(n, 9) >>> 0;
  n = (n ^ n >>> 4) >>> 0;
  n = Math.imul(n, 0x27D4EB2D) >>> 0;
  return (n >>> 15 & 0xFFFF) / 65535;
}
function drift(seed, x) {  // -1 to 1, wandering slowly along x
  const i = Math.floor(x), f = x - i, k = f * f * (3 - 2 * f), from = Math.imul(seed, 7919);
  return (chance(from + i >>> 0) * (1 - k) + chance(from + i + 1 >>> 0) * k) * 2 - 1;
}
const shaken = (x, y, at, shake, seed) => [x + shake * (drift(seed, at / 23) + .3 * drift(seed + 1, at / 6)), y + shake * (drift(seed + 2, at / 23) + .3 * drift(seed + 3, at / 6))];

// One stroke through some points. It wavers, swells and thins, and is lighter where it starts and ends.
function stroke(g, p, width, shake, seed, ink) {
  let total = 0, at = 0;
  for (let i = 1; i < p.length; i++) total += Math.hypot(p[i][0] - p[i - 1][0], p[i][1] - p[i - 1][1]);
  let from = shaken(p[0][0], p[0][1], 0, shake, seed);
  g.lineCap = "round";
  g.strokeStyle = ink;
  for (let i = 1; i < p.length; i++) {
    const dx = p[i][0] - p[i - 1][0], dy = p[i][1] - p[i - 1][1], length = Math.hypot(dx, dy), parts = Math.max(Math.ceil(length / 4), 1);
    for (let k = 1; k <= parts; k++) {
      at += length / parts;
      const to = shaken(p[i - 1][0] + dx * k / parts, p[i - 1][1] + dy * k / parts, at, shake, seed), end = Math.min(1, .6 + Math.min(at, total - at) / (4 * width));
      g.lineWidth = width * end * (1 + .22 * drift(seed + 4, at / 15));
      g.beginPath(); g.moveTo(from[0], from[1]); g.lineTo(to[0], to[1]); g.stroke();
      from = to;
    }
  }
}
function fill(g, p, ink) {
  g.beginPath();
  p.forEach((q, i) => i ? g.lineTo(q[0], q[1]) : g.moveTo(q[0], q[1]));
  g.closePath();
  g.fillStyle = ink;
  g.fill();
}
const line = (g, a, b, width, ink) => stroke(g, [a, b], width, .9, Math.max(0, Math.trunc(a[0] * 3 + a[1] * 7 + b[0] + 11)) >>> 0, ink);
function ring(g, x, y, radius, width, ink) {
  const p = [];
  for (let i = 0; i < 52; i++) {  // a little more than once around, and not quite back to where it began
    const a = i * Math.PI / 24 - 2, r = radius * (1 + .012 * (i / 51 - .5));
    p.push([x + r * Math.cos(a), y + r * Math.sin(a)]);
  }
  stroke(g, p, width, Math.min(radius * .03, 1), Math.trunc(radius * 5), ink);
}
// A box with four corners that are not quite alike, gone over twice, each time from another corner.
function box(g, x, y, w, h, hand, inside, ink) {
  const seed = hand % 9973 * 11 + Math.trunc(w), most = Math.min(w - 4.8, h - 4.8) / 2, p = [];
  x += 2.4; y += 2.4; w -= 4.8; h -= 4.8;
  if (most <= 0) return;
  for (let i = 0; i < 24; i++) {
    const corner = i / 6 | 0, r = Math.min(most, 7 + 7 * chance(seed + corner)), a = (corner - 1) * Math.PI / 2 + i % 6 * Math.PI / 10;
    p.push([(corner < 2 ? x + w - r : x + r) + r * Math.cos(a), (corner % 3 ? y + h - r : y + r) + r * Math.sin(a)]);
  }
  if (inside) fill(g, p, inside);
  if (ink) for (let pass = 0; pass < 2; pass++) {
    const from = Math.trunc(chance(seed + 20 + pass) * 24), around = [];
    for (let i = 0; i < (pass ? 19 : 25); i++) around.push(p[(from + i) % 24]);
    stroke(g, around, pass ? 1 : 2, pass ? 1.2 : .8, seed + 9 + pass, ink);
  }
}

// ---------------------------------------------------------------- meanders, laurels, the lamp, the mascot

const GREEK_KEY = [[0, 1.4], [0, -1.4], [3, -1.4], [3, .6], [1, .6], [1, -.4], [2, -.4]];
function meander(g, x, y, w, h) {  // a row of Greek keys between two lines, each one drawn by itself
  const half = h / 2 - 1, u = half / 2, width = Math.min(1 + half * .06, 2), ink = color("Border"), count = Math.trunc((w - u) / (4 * u));
  g.save();
  g.translate(x + w / 2, y + h / 2);
  for (const side of [-1, 1]) stroke(g, [[-w / 2 + 1, side * half], [w / 2 - 1, side * half]], width, .5, 21 + side, ink);
  for (let i = 0; i < count; i++) stroke(g, GREEK_KEY.map(k => [(i - count / 2) * 4 * u + u * (k[0] + .5), u * k[1]]), width, u * .13, 100 + i * 5, ink);
  g.restore();
}
function leaf(g, x, y, angle, length) {
  g.save();
  g.translate(x, y); g.rotate(angle);
  g.beginPath(); g.moveTo(0, 0);
  g.bezierCurveTo(length * .25, -length * .3, length * .7, -length * .26, length, 0);
  g.bezierCurveTo(length * .7, length * .2, length * .25, length * .26, 0, 0);
  g.fill();
  g.restore();
}
function laurel(g, x, y, w, h, toLeft) {
  const long = Math.min(h * .46, w * .2), pairs = Math.max(Math.trunc(w / (long * .78)) - 1, 2), stem = [], reach = w - long - 3;
  g.save();
  g.translate(toLeft ? x + w : x, y);
  if (toLeft) g.scale(-1, 1);
  for (let i = 0; i < 12; i++) { const t = i / 11; stem.push([2 + reach * t, h * (.8 - .52 * t * t)]); }
  stroke(g, stem, 1.5, .4, 31, color("Leaf"));
  g.fillStyle = color("Leaf");
  for (let i = 0; i <= pairs; i++) {
    const t = .16 + .84 * i / pairs, slope = Math.atan2(-1.04 * t * h, w - long), ax = 2 + reach * t, ay = h * (.8 - .52 * t * t), size = long * (.88 + .24 * chance(i + 60));
    if (i === pairs) leaf(g, ax, ay, slope, size);
    leaf(g, ax, ay, slope - .8 - .2 * chance(i + 70), size * .92);
    leaf(g, ax, ay, slope + .75 + .2 * chance(i + 80), size * .92);
  }
  g.restore();
}
function frieze(g, w, h) {  // the name between two laurels, in the middle of a meander
  const name = h * 4.1, long = h * 2.3, gap = h * .35, mid = w / 2, side = mid - name / 2 - long - 2 * gap;
  write(g, "Petri", mid - name / 2, 0, name, h, .5, GREEK, h * 1.22, color("Title"));
  laurel(g, mid - name / 2 - long, 0, long, h, true);
  laurel(g, mid + name / 2, 0, long, h, false);
  if (side < 40) return;
  meander(g, 0, 0, side, h);
  meander(g, w - side, 0, side, h);
}
function lamp(g, w, h, sun) {
  const x = w / 2, y = h / 2, r = Math.min(w, h) / 2 - 1, ink = color("Ink"), at = (a, far, dx = 0, dy = 0) => [x + dx + far * Math.cos(a), y + dy + far * Math.sin(a)];
  if (sun) {
    const p = Array.from({length: 26}, (_, i) => at(i * Math.PI / 12, r * .5));
    fill(g, p.slice(0, 24), "#E8B23A");
    stroke(g, p, 1.8, .4, 3, ink);
    for (let i = 0; i < 10; i++) { const a = i * Math.PI / 5 - 1.5 + .1 * chance(i); stroke(g, [at(a, r * .7), at(a + .06, r * (i % 2 ? .86 : 1))], 2, 0, i + 8, ink); }
  } else {
    const p = [];
    for (let i = 0; i < 20; i++) {  // out along the back, home along the inside
      const a = .35 + i * 4.24 / 19;
      p[i] = at(a, r * .88, -r * .1);
      p[39 - i] = at(a * .72 + .69, r * .62, r * .27, -r * .16);
    }
    p[0] = p[39] = [x + r * .74, y + r * .34];
    p[19] = p[20] = [x + r * .02, y - r * .86];
    fill(g, p, "#F3E3B4");
    stroke(g, [...p, p[0], p[1]], 1.8, .2, 4, ink);
  }
}
const MASCOT = [  // outlines as letters of an SVG path, E is an ellipse. Fill, line
  ["M70 338 L73 368 C110 400 290 400 327 368 L330 338 Z", "#DDE7EB", 5], ["E200 338 130 30", "#FAFCFD", 5], ["E200 340 112 22", "#EEF4F2", 3],
  ["M196 215 L108 150 L22 180 C72 200 122 236 184 274 Z", "#6E9A84", 5], ["M228 222 L312 206 L392 244 C344 252 290 268 238 286 Z", "#6E9A84", 5],
  ["M175 250 C170 205 200 186 222 200 C246 216 246 282 214 306 C190 322 177 292 175 250 Z", "#86B099", 5], ["M207 206 C213 176 228 160 240 150 L253 159 C241 171 231 191 229 213 Z", "#86B099", 5],
  ["M238 134 L168 100 L248 126 Z", "#D9744A", 5], ["M232 140 C245 122 270 124 281 136 L342 150 L283 157 C270 167 245 167 234 157 Z", "#86B099", 5],
  ["M282 147 L338 151", 0, 3], ["M194 302 L186 334 L176 340", 0, 4], ["M186 334 L190 342", 0, 4], ["M216 304 L222 334 L214 342", 0, 4], ["M222 334 L232 340", 0, 4],
  ["M108 150 C104 142 98 142 96 146", 0, 3], ["M108 150 C110 141 106 136 102 138", 0, 3], ["M312 206 C318 198 324 199 325 203", 0, 3], ["M312 206 C312 197 317 194 320 196", 0, 3],
  ["M211 238 L211 290", 0, 2.5], ["M197 246 C203 252 219 252 225 246", 0, 2.5], ["M198 262 C204 268 218 268 224 262", 0, 2.5], ["M200 278 C205 283 217 283 222 278", 0, 2.5],
  ["E150 340 12 7", "#FF71CE", 2], ["E238 336 11 5", "#01CDFE", 2], ["E200 347 13 6.5", "#05FFA1", 2], ["E262 345 8 4", "#B967FF", 2], ["E122 343 6 3.5", "#FFFB96", 2], ["E180 331 7 3.5", "#FF71CE", 2], ["E262 140 3 3", "#2A2620", 3]];
function outline(path) {
  const p = [];
  for (const [, what, rest] of path.matchAll(/([MLCZE])([^MLCZE]*)/g)) {
    const v = rest.trim().split(/\s+/).map(Number);
    if (what === "E") for (let i = 0; i < 50; i++) p.push([v[0] + v[2] * Math.cos(i * Math.PI / 24 - 2), v[1] + v[3] * Math.sin(i * Math.PI / 24 - 2)]);
    else if (what === "C") {
      const a = p[p.length - 1];
      for (let i = 1; i <= 12; i++) { const t = i / 12, q = 1 - t, on = k => q * q * q * a[k] + 3 * q * q * t * v[k] + 3 * q * t * t * v[2 + k] + t * t * t * v[4 + k]; p.push([on(0), on(1)]); }
    } else p.push(what === "Z" ? p[0] : [v[0], v[1]]);
  }
  return p;
}
function mascot(g, w, h) {
  const k = Math.min(w / 384, h / 304), x = w / 2 - 207 * k, y = h / 2 - 247 * k;
  for (let pass = night ? 0 : 1; pass < 2; pass++)  // at night a light edge first, or its dark outline would be lost
    MASCOT.forEach(([path, inside, thick], i) => {
      const p = outline(path).map(q => [x + q[0] * k, y + q[1] * k]), width = Math.max(thick * k, Math.min(thick * .3, 1.3));
      if (pass && inside) fill(g, p, inside);
      stroke(g, p, pass ? width : width + Math.max(5 * k, 1.8), Math.min(2.4 * k, 1.2), i * 6, pass ? "#2A2620" : "#F5EAD4");
    });
}
function papyrus() {  // a tile of fibers so faint that text on them reads the same
  const side = 220, c = document.createElement("canvas"), g = c.getContext("2d");
  c.width = c.height = side;
  g.fillStyle = color("Page"); g.fillRect(0, 0, side, side);
  g.lineCap = "round";
  for (let i = 0; i < 70; i++) {
    const x = chance(i * 5) * side, y = chance(i * 5 + 1) * side, length = 8 + 30 * chance(i * 5 + 2), rise = length * .3 * (chance(i * 5 + 3) - .5);
    g.strokeStyle = `rgba(${night ? "138,90,60" : "140,107,64"},${.02 + .05 * chance(i * 5 + 4)})`;
    g.lineWidth = .5 + .8 * chance(i + 900);
    g.beginPath();
    for (let k = 0; k < 9; k++) { const ox = (k % 3 - 1) * side, oy = (k / 3 | 0) * side - side; g.moveTo(x + ox, y + oy); g.lineTo(x + ox + length, y + oy + rise); }
    g.stroke();
  }
  return c.toDataURL();
}

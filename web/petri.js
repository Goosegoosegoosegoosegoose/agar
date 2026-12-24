// Petri in the browser. The core is the plugin's, as WebAssembly (web/petri.c). Here: time, touches, drawing, sound, MIDI.
"use strict";
const $ = id => document.getElementById(id);
const keep = {  // what the browser remembers. It may say no
  get(k, other) { try { const v = localStorage.getItem("petri-web-" + k); return v === null ? other : JSON.parse(v); } catch (e) { return other; } },
  set(k, v) { try { localStorage.setItem("petri-web-" + k, JSON.stringify(v)); } catch (e) {} }};
const VERSION = "@VERSION@";

// ---------------------------------------------------------------- the core

let P, view, bytes, offsets;
const utf = new TextDecoder(), coded = new TextEncoder();
function memory() {  // it may have grown since the last look
  if (!view || view.buffer !== P.memory.buffer) { view = new DataView(P.memory.buffer); bytes = new Uint8Array(P.memory.buffer); }
  return view;
}
function textAt(at, most = 1 << 20) {
  memory();
  let end = at;
  while (bytes[end] && end - at < most) end++;
  return utf.decode(bytes.subarray(at, end));
}
function textIn(s) {
  const b = coded.encode(s), at = P.web_text(b.length + 1);
  memory();
  bytes.set(b, at); bytes[at + b.length] = 0;
  return b.length;
}
const textOut = (n, at = P.web_text(0)) => { memory(); return n > 0 ? utf.decode(bytes.subarray(at, at + n)) : null; };
const said = name => JSON.parse(textAt(P[name]()));

// On the iPad a host gives the time and the tempo. Here the page does.
const PLACES = [["Press play in AUM, or the Play key when AUM is stopped", "Press Play, at the bottom left"], ["On its own, at AUM's tempo", "The tempo is set below the window"],
  ["Petri follows AUM, so set the tempo there. Below: the count before recording", "Set it below the window. On this page: the count before recording"], ["The tempo comes from AUM.", "The tempo is set below the window."],
  [" While AUM plays, it stops only Petri. Tap it again and Petri is back in step.", ""], ["The tempo itself comes from AUM.", "The tempo itself is set below the window."]];
function here(s) {
  if (s.includes("AUM")) for (const [a, b] of PLACES) s = s.replace(a, b);
  return s;
}

async function load() {
  const nothing = () => 0;
  const wasi = {
    fd_write(fd, list, n, out) { let all = 0; for (let i = 0; i < n; i++) all += memory().getUint32(list + i * 8 + 4, true); memory().setUint32(out, all, true); return 0; },
    proc_exit(code) { throw Error("The core stopped: " + code); }};
  const code = Uint8Array.from(atob(CORE), ch => ch.charCodeAt(0));
  const env = new Proxy(wasi, {get: (o, k) => o[k] || nothing});
  const m = await WebAssembly.compile(code), imports = {};
  for (const i of WebAssembly.Module.imports(m)) (imports[i.module] ||= {})[i.name] = env[i.name];
  P = (await WebAssembly.instantiate(m, imports)).exports;
  if (P._initialize) P._initialize();
  P.web_init();
  offsets = Array.from(new Int32Array(P.memory.buffer, P.web_offsets(), 25));
}

// ---------------------------------------------------------------- time and notes

const sound = new Sound();
let tempo = keep.get("tempo", 104), done = 0, midiOut = null;
const clock = () => sound.running ? sound.ctx.currentTime : performance.now() / 1000;
function hearSounds() { if (sound.update(new Int16Array(P.memory.buffer, P.web_sounds(), 70)) && panel === "sound") setTimeout(showPanel, 0); }  // chosen in the window? The panel shows it too
function play(n, from, rate) {
  if (n) hearSounds();  // a sound that was chosen just now is there before its first note
  const at = P.web_events(), [size, frame, cable, b, track] = offsets.slice(20);
  memory();
  for (let i = 0; i < n; i++) {
    const q = at + i * size, t = from + view.getUint32(q + frame, true) / rate, port = bytes[q + cable], m = [bytes[q + b], bytes[q + b + 1], bytes[q + b + 2]];
    if (port === 1) continue;  // for a grid behind a host
    sound.midi(t, port, view.getInt8(q + track), m[0], m[1], m[2]);
    if (midiOut) try { midiOut.send(m[0] >> 4 === 13 ? m.slice(0, 2) : m, performance.now() + Math.max(0, t - clock()) * 1000); } catch (e) {}
  }
}
let wasRunning = false;
function tick() {
  hearSounds();
  const now = clock(), rate = sound.ctx ? sound.ctx.sampleRate : 48000, ahead = document.hidden ? 1.6 : .05, block = 128;
  if (sound.running !== wasRunning) { wasRunning = sound.running; done = now; }  // another clock
  if (done < now - .4 || done > now + 3) done = now;
  while (done < now + ahead) { const from = done; done += block / rate; play(P.web_render(block, rate, tempo), from, rate); }
}

// ---------------------------------------------------------------- the window

const NAMES = ["COLUMNS", "GRID", "TRACKS", "ROLL", "KEYS", "FACTS", "LEARN", "CURVE", "HELP"], ROLL = NAMES.indexOf("ROLL"), LEARN = NAMES.indexOf("LEARN");
const seconds = () => performance.now() / 1000;
const dots = () => Math.min(window.devicePixelRatio || 1, 3);
function sized(canvas, w, h) {  // sharp on every screen
  const d = dots(), W = Math.round(w * d), H = Math.round(h * d);
  if (canvas.width !== W || canvas.height !== H) { canvas.width = W; canvas.height = H; canvas.style.width = w + "px"; canvas.style.height = h + "px"; }
  const g = canvas.getContext("2d");
  g.setTransform(d, 0, 0, d, 0, 0);
  g.clearRect(0, 0, w, h);
  return g;
}
function rounded(g, x, y, w, h, r) { g.beginPath(); if (g.roundRect) g.roundRect(x, y, Math.max(w, 0), Math.max(h, 0), Math.max(0, r)); else g.rect(x, y, w, h); }

let W = 0, H = 0, small = false, repaint = true;
function drawBoard() {
  const g = sized($("board"), W, H), n = P.web_inks(), start = P.web_ink(), points = P.web_points();
  const [size, kind, font, align, rows, x_, round, fill_, big, first, text] = offsets;
  memory();
  for (let i = 0; i < n; i++) {
    const q = start + i * size, f = k => view.getFloat32(q + x_ + k * 4, true), what = bytes[q + kind], x = f(0), y = f(1), w = f(2), h = f(3);
    const r = view.getFloat32(q + round, true), thick = view.getFloat32(q + round + 4, true), from = view.getFloat32(q + round + 8, true), to = view.getFloat32(q + round + 12, true);
    const inside = paint(view.getUint32(q + fill_, true)), edge = paint(view.getUint32(q + fill_ + 4, true)), ink = paint(view.getUint32(q + fill_ + 8, true)), many = view.getInt16(q + first + 2, true);
    g.lineCap = g.lineJoin = "round";
    let path = true;
    if (what === 4) { box(g, x, y, w, h, i, inside, edge); path = false; }
    else if (what === 0) rounded(g, x + thick / 2, y + thick / 2, w - thick, h - thick, Math.min(r, Math.min(w, h) / 2 - thick / 2));
    else if (what === 1) { g.beginPath(); g.moveTo(x, y); g.lineTo(w, h); }
    else if (what === 2) { g.beginPath(); g.arc(x, y, Math.max(w, 1), from - Math.PI / 2, to - Math.PI / 2); }
    else if (what === 3 && many > 1) {
      const a = points + view.getInt16(q + first, true) * 8;
      g.beginPath();
      for (let k = 0; k < many; k++) { const px = view.getFloat32(a + k * 8, true), py = view.getFloat32(a + k * 8 + 4, true); if (k) g.lineTo(px, py); else g.moveTo(px, py); }
      g.closePath();
    } else path = false;
    if (path && inside) { g.fillStyle = inside; g.fill(); }
    if (path && thick > 0 && edge) { g.lineWidth = thick; g.strokeStyle = edge; g.stroke(); }
    if (!bytes[q + text]) continue;
    const s = here(textAt(q + text, 260)), size_ = view.getFloat32(q + big, true), face = bytes[q + font];
    if (face === KEYS) write(g, s, x, y, w, h, .5, KEYS, size_, ink);
    else if (bytes[q + rows]) write(g, s, x, y, w, h, bytes[q + align] / 2, face, size_, ink);
    else paragraph(g, s, x, y, w, h, bytes[q + align] ? .5 : 0, HAND, size_, ink);
  }
}
let room = [0, 0, 0, 0];
function drawRoll() {
  const g = sized($("roll"), room[2], room[3]), n = P.web_marks(), start = P.web_mark(), [size, x_, fill_, big, text] = offsets.slice(11);
  memory();
  for (let i = 0; i < n; i++) {
    const q = start + i * size, f = k => view.getFloat32(q + x_ + k * 4, true), x = f(0), y = f(1), w = f(2), h = f(3), r = f(4), thick = f(5);
    const inside = view.getUint32(q + fill_, true), edge = view.getUint32(q + fill_ + 4, true), ink = view.getUint32(q + fill_ + 8, true);
    if (r > 0 || thick > 0) {
      rounded(g, x + thick / 2, y + thick / 2, w - thick, h - thick, r);
      if (inside & 255) { g.fillStyle = paint(inside); g.fill(); }
      if (thick > 0) { g.lineWidth = thick; g.strokeStyle = paint(edge); g.stroke(); }
    } else if (inside & 255) { g.fillStyle = paint(inside); g.fillRect(x, y, w, h); }
    if (bytes[q + text]) write(g, textAt(q + text, 12), x + 1.5, y, w - 3, h, .5, KEYS, view.getFloat32(q + big, true), paint(ink));
  }
}

const shades = [];
function screenColor(c) {  // lights look brighter than the same numbers on a screen
  if (!shades[c]) {
    const v = P.web_color(c), rgb = [v >> 16, v >> 8 & 255, v & 255].map(q => .12 + (q / 210) ** .6 * .88);
    shades[c] = {css: `rgb(${rgb.map(q => Math.round(Math.min(q, 1) * 255)).join()})`, bright: rgb[0] * .3 + rgb[1] * .59 + rgb[2] * .11 > .47};
  }
  return shades[c];
}
const hue = (h, level) => screenColor(h * 8 + level).css;
function cell(i) {
  const [size, tint, label, under] = offsets.slice(16), q = P.web_cells() + i * size;
  memory();
  return {color: bytes[q + tint], label: textAt(q + label, 11), under: textAt(q + under, 5)};
}

let played = false, words = "", tabs = "", wordsNow = {kind: 0, hue: 0, title: "", detail: ""}, gridOn = keep.get("grid", true), helpLit = null;
function drawHead() {
  const w = $("window").clientWidth;
  if (!small) { frieze(sized($("frieze"), w - 16, 13), w - 16, 13); if (w >= 800) mascot(sized($("mascot"), 52, 43), 52, 43); }
  lamp(sized($("lampface"), 32, 32), 32, 32, night);
  drawWords();
}
const CHANGED = 1, ALREADY = 2, CANT = 3, WAITS = 4;
function sign(g, kind, x, y, r) {  // which answer it is, for eyes that don't tell colors apart too
  const line = (...p) => { g.beginPath(); g.moveTo(x + p[0] * r, y + p[1] * r); for (let i = 2; i < p.length; i += 2) g.lineTo(x + p[i] * r, y + p[i + 1] * r); g.stroke(); };
  g.lineCap = g.lineJoin = "round"; g.lineWidth = r * .32;
  if (kind === CHANGED) { line(-1, 0, 1, 0); line(.35, -.65, 1, 0, .35, .65); }
  if (kind === ALREADY) { line(-.8, -.4, .8, -.4); line(-.8, .4, .8, .4); }
  if (kind === CANT) { line(-.7, -.7, .7, .7); line(-.7, .7, .7, -.7); }
  if (kind === WAITS) { g.lineWidth = r * .24; g.beginPath(); g.arc(x, y, r, 0, 7); g.stroke(); line(0, -.55, 0, 0, .4, .25); }
}
function wasIs(g, text, x, y, w, h, size, ink) {  // "Velocity 87 → 95". The letters have no arrow, so it is drawn
  const [was, is] = text.split(" \u2192 ");
  if (!is) { write(g, text, x, y, w, h, 0, BOLD, size, ink); return; }
  const gap = 38, long = [was, is].map(s => wide(g, s, BOLD, size * 1.07)), k = Math.min(1, w / (long[0] + long[1] + gap)), at = x + (long[0] + 9) * k, mid = y + h / 2 + 1, tip = at + 20 * k;
  write(g, was, x, y, long[0] * k + 1, h, 0, BOLD, size, ink);
  write(g, is, x + (long[0] + gap) * k, y, long[1] * k + 1, h, 0, BOLD, size, ink);
  g.lineCap = g.lineJoin = "round"; g.lineWidth = 2.6 * k; g.strokeStyle = ink;
  g.beginPath(); g.moveTo(at, mid); g.lineTo(tip, mid); g.moveTo(tip - 6 * k, mid - 5 * k); g.lineTo(tip, mid); g.lineTo(tip - 6 * k, mid + 5 * k); g.stroke();
}
let hintFits = true;
function drawWords() {
  const c = $("words"), w = c.parentElement.clientWidth, h = small ? 32 : 43.5, g = sized(c, w, h), two = h >= 38, {kind, hue: tint, title, detail} = wordsNow;
  const lit = kind === CHANGED || kind === WAITS, from = kind ? (two ? 42 : 32) : 1, room = w - from - (kind ? 8 : 1), rim = kind === CANT ? 3 : 2;
  const ink = lit ? (screenColor(tint * 8 + 3).bright ? "#000" : "#fff") : color(kind === CANT ? "Alarm" : "Ink");
  if (kind) {
    rounded(g, rim / 2, rim / 2, w - rim, h - rim, 9);
    g.fillStyle = lit ? hue(tint, 3) : color("Plate"); g.fill();
    g.lineWidth = rim; g.strokeStyle = lit ? hue(tint, 6) : color(kind === CANT ? "Alarm" : "Border"); g.stroke();
    g.strokeStyle = ink;
    sign(g, kind, from / 2 + 1, h / 2, two ? 11 : 9);
  }
  hintFits = two && wide(g, detail, HAND, 15.5) <= room;
  const y = kind && two && detail && hintFits ? 3 : 0, high = two && (!kind || detail && hintFits) ? h * .46 : h;
  if (kind) wasIs(g, title, from, y, room, high, two ? 22 : 21, lit ? ink : color("Ink")); else write(g, title, from, y, room, high, 0, BOLD, 24, color("Title"));
  if (hintFits) write(g, detail, from, h * .5, room, h * .42, 0, HAND, kind ? 16 : 17, lit ? ink : color("Ink"));
  c.parentElement.setAttribute("aria-label", `${title.replace(" \u2192 ", " to ")}. ${detail}`);
  status();
}
function status() {
  const s = wordsNow.detail && !hintFits ? wordsNow.detail : `Petri ${VERSION} in the browser.  ${grid.port ? "Grid connected.  " : ""}Tempo ${tempo}${midiOut ? ".  Notes go to " + midiOut.name : ""}`;
  if ($("status").textContent !== s) $("status").textContent = s;
}
let card = null;  // an answer of this page itself, for what the window has no part in. The core's own ones come first
function answer(kind, title, detail = "", was = null, now = null) {
  const again = card && card.name === title && was !== null && performance.now() < card.until;  // a run of changes is one card
  if (again) was = card.was;
  if (was !== null && was === now && kind === CHANGED && !again) { kind = ALREADY; }
  card = {kind, hue: 9, name: title, was, title: was === null ? title : kind === ALREADY || was === now ? `${title} is ${kind === ALREADY ? "already" : "back at"} ${now}` : `${title} ${was} \u2192 ${now}`, detail, until: performance.now() + 3000, over: textAt(P.web_words())};
  words = "";
  showWords();
}
function showWords() {
  const s = textAt(P.web_words());
  if (card && performance.now() > card.until) { card = null; words = ""; }
  if (s === words) return;
  words = s;
  const w = JSON.parse(s);
  w.title = here(w.title); w.detail = here(w.detail);
  if (card && s !== card.over) card = null;
  if (card) Object.assign(w, {kind: card.kind, hue: card.hue, title: card.title, detail: card.detail});
  if (P.web_running()) played = true;
  if (!w.detail && !played && !w.kind) w.detail = "Press Play, the green key at the bottom left, to hear it";
  if (["kind", "hue", "title", "detail"].some(k => w[k] !== wordsNow[k])) { wordsNow = w; drawWords(); }
  const names = w.tabs.join();
  if (names !== tabs) {
    tabs = names;
    $("tabs").replaceChildren(...w.tabs.map((name, i) => button(name, () => { P.web_tab(i); look(); })));
  }
  [...$("tabs").children].forEach((b, i) => press(b, w.lit >> i & 1));
}

let page = -1;
function look() {
  if (!W || !P) return;
  const what = P.web_look(W, H, seconds()), now = P.web_page();
  memory();
  const at = P.web_room();
  room = [0, 1, 2, 3].map(i => view.getFloat64(at + i * 8, true));
  const roll = now === ROLL, learn = now === LEARN;
  if (now !== page) { page = now; $("roll").hidden = !roll; $("learn").hidden = !learn; if (!roll) $("playhead").hidden = true; repaint = true; }
  for (const id of ["roll", "learn"]) {
    const s = $(id).style;
    if (!$(id).hidden) { s.left = room[0] + "px"; s.top = room[1] + "px"; if (id === "learn") { s.width = room[2] + "px"; s.height = room[3] + "px"; } }
  }
  if (what & 1 || repaint) drawBoard();
  if (roll) {
    if (what & 2 || repaint) drawRoll();
    const a = P.web_playhead(), x = view.getFloat64(a, true), y = view.getFloat64(a + 8, true), b = view.getFloat64(a + 16, true), s = $("playhead").style;
    $("playhead").hidden = x < 0;
    if (x >= 0) { s.transform = `translate(${room[0] + x - 1.5}px,${room[1] + y}px)`; s.height = b - y + "px"; }
  }
  if (gridOn && (what & 4 || repaint)) drawGrid();
  if (learn) showLearn(what & 4 || repaint);
  showWords();
  const help = !!P.web_help();
  if (help !== helpLit) { helpLit = help; press($("help"), help); }
  grid.lights();
  pads.paint();
  repaint = false;
}

// ---------------------------------------------------------------- the grid

let gridSide = 0;
function drawGrid() {
  const c = $("grid"), w = $("gridcase").clientWidth - 20, s = w / 16, g = sized(c, w, s * 8);
  gridSide = s;
  for (let i = 0; i < 128; i++) {
    const q = cell(i), {css, bright} = screenColor(q.color), x = i % 16 * s, y = (i >> 4) * s, pad = Math.max(1.2, s * .05);
    rounded(g, x + pad, y + pad, s - 2 * pad, s - 2 * pad, s * .16);
    g.fillStyle = css; g.fill();
    if (s < 27 || !q.label) continue;
    const ink = bright ? "#000" : `rgba(255,255,255,${q.color ? 1 : .4})`, two = q.color && q.under;
    write(g, q.label, x + pad + 2, y + s * (two ? .2 : .3), s - 2 * pad - 4, s * .4, .5, KEYS, Math.min(s * .3, 15), ink);
    if (two) write(g, q.under, x + pad + 2, y + s * .58, s - 2 * pad - 4, s * .26, .5, KEYS, Math.min(s * .23, 12), ink);
  }
}

// ---------------------------------------------------------------- touches

let stay = false;  // Shift is down: what is pressed stays down
const waiting = [];
function touching(el, most, finger) {
  const down = new Map();
  const free = () => { for (let i = 0; i < most; i++) if (![...down.values()].includes(i)) return i; return -1; };
  const place = e => { const b = el.getBoundingClientRect(); return [(e.clientX - b.left) * (el.offsetWidth / b.width), (e.clientY - b.top) * (el.offsetHeight / b.height)]; };
  el.addEventListener("pointerdown", e => {
    if (e.button > 0) return;
    sound.open();
    const f = free();
    if (f < 0) return;
    e.preventDefault();
    down.set(e.pointerId, f);
    try { el.setPointerCapture(e.pointerId); } catch (err) {}
    finger(0, f, ...place(e));
    look();
  });
  el.addEventListener("pointermove", e => { const f = down.get(e.pointerId); if (f !== undefined) finger(1, f, ...place(e)); });
  const up = phase => e => {
    const f = down.get(e.pointerId);
    if (f === undefined) return;
    down.delete(e.pointerId);
    const at = place(e);
    if (stay && phase === 2 && e.pointerType === "mouse") { const id = Symbol(); down.set(id, f); waiting.push(() => { down.delete(id); finger(2, f, ...at); }); return; }
    finger(phase, f, ...at);
    look();
  };
  el.addEventListener("pointerup", up(2));
  el.addEventListener("pointercancel", up(3));
  el.addEventListener("contextmenu", e => e.preventDefault());
}
function letGo() { stay = false; for (const f of waiting.splice(0)) f(); look(); }

function touches() {
  touching($("board"), 10, (phase, f, x, y) => P.web_finger(phase, f, x, y, seconds()));
  touching($("roll"), 2, (phase, f, x, y) => P.web_roll_finger(phase, f, x, y, seconds()));
  const held = [];
  touching($("grid"), 10, (phase, f, x, y) => {
    if (phase === 1) return;
    if (phase === 0) held[f] = Math.min(15, Math.max(0, x / gridSide | 0)) + 16 * Math.min(7, Math.max(0, y / gridSide | 0));
    P.web_key(held[f], phase === 0 ? 1 : 0);
  });
  $("roll").addEventListener("wheel", e => { e.preventDefault(); const k = e.deltaMode ? 30 : 1; P.web_roll_wheel((e.shiftKey ? e.deltaY : e.deltaX) * k, e.shiftKey ? 0 : e.deltaY * k); look(); }, {passive: false});
  const tap = (key, is) => { P.web_key(key, is ? 1 : 0); look(); };
  $("help").addEventListener("pointerdown", e => { e.preventDefault(); $("help").setPointerCapture(e.pointerId); $("help").focus(); sound.open(); tap(113, true); });
  for (const what of ["pointerup", "pointercancel"]) $("help").addEventListener(what, () => tap(113, false));
  $("help").addEventListener("click", e => { if (!e.detail) { tap(113, true); setTimeout(() => tap(113, false), 60); } });  // from the keyboard
  addEventListener("keydown", e => {
    if (e.key === "Shift") { stay = true; return; }
    if (e.repeat || e.altKey || e.target.closest("input,select,textarea")) return;
    const key = e.key === " " && !e.target.closest("button,a") ? 112 : (e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "z" ? 121 : -1;
    if (key < 0) return;
    e.preventDefault();
    sound.open();
    tap(key, true); setTimeout(() => tap(key, false), 40);
  });
  addEventListener("keyup", e => { if (e.key === "Shift") letGo(); });
  addEventListener("click", e => { if (e.detail && e.target.closest("button")) document.activeElement?.blur?.(); });  // so the space bar stays Play
  addEventListener("blur", letGo);
  addEventListener("pointerdown", () => sound.open(), true);
  addEventListener("touchend", () => sound.open(), true);  // an iPhone wants this one
}

// ---------------------------------------------------------------- buttons and boxes drawn by hand

const boxes = new Set();
function boxed(el, inside, edge = () => color("Ink"), hand) {
  const c = document.createElement("canvas");
  c.className = "ink"; c.setAttribute("aria-hidden", "true");
  el.classList.add("boxed");
  el.prepend(c);
  hand ??= [...(el.textContent || el.id || "x")].reduce((a, ch) => Math.imul(a, 31) + ch.charCodeAt(0) >>> 0, 7);
  el.redraw = () => { const w = el.offsetWidth, h = el.offsetHeight; if (w && h) box(sized(c, w, h), 0, 0, w, h, hand, inside(el), edge(el)); };
  new ResizeObserver(() => { if (el.isConnected) { boxes.add(el); el.redraw(); } else boxes.delete(el); }).observe(el);
  return el;
}
const isLit = el => el.getAttribute("aria-pressed") === "true";
function button(name, act, id) {
  const b = document.createElement("button"), s = document.createElement("span");
  b.type = "button"; b.className = "key"; s.textContent = name;
  if (id) b.id = id;
  b.append(s);
  boxed(b, el => color(isLit(el) ? "Chosen" : "Plate"));
  if (act) b.addEventListener("click", act);
  return b;
}
function press(b, on) { if (isLit(b) === !!on && b.hasAttribute("aria-pressed")) return; b.setAttribute("aria-pressed", on ? "true" : "false"); if (b.redraw) b.redraw(); }

// ---------------------------------------------------------------- the lessons and the games

let index, chapter = -1, learnt = "", state = {}, listed = "";
const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text !== undefined) e.textContent = text; return e; };
const DO = {LEARN: 32, SHOW: 33, NEXT: 34, ROOT: 2, SOUND: 108, SHAPE: 109}, MODE = {LIST: 1, PAGE: 2, FADE: 3, FIND: 4, ECHO: 5, FOLLOW: 6};
const open = (mode, item) => { P.web_do(DO.LEARN, mode << 8 | item); };
function heading(e, text) { e.textContent = text; return e; }
function bar(h, level) { const b = el("i", "bar"); boxed(b, () => hue(h, level), undefined, h * 7 + level); return b; }
function canvasOf(cls, label, draw) { const c = el("canvas", cls); c.setAttribute("role", "img"); c.setAttribute("aria-label", label); c.draw = draw; return c; }

function listPages() {
  const s = state, out = [], mark = `${chapter}/${s.mode}/${s.item}`;
  if (mark === listed) return;
  listed = mark;
  const row = (name, h, level, cls, here_, act) => {
    const b = el("button", "row " + cls), t = el("span", "", name);
    b.type = "button";
    b.append(bar(h, level), t);
    if (here_) { b.setAttribute("aria-current", "page"); }
    b.addEventListener("click", act);
    out.push(b);
  };
  for (const q of index.games) row(q.name, q.hue, 7, "game", s.mode === q.mode, () => open(q.mode, q.mode === MODE.FIND ? 4 : q.mode === MODE.FOLLOW ? 2 : 0));
  index.chapters.forEach((q, i) => {
    row(q.name + (i === chapter ? "  \u25BE" : "  \u25B8"), q.hue, 5, "chapter", false, () => { chapter = chapter === i ? -1 : i; listPages(); });
    if (i === chapter) q.pages.forEach((name, k) => row(name, q.hue, 5, "page", s.mode === MODE.PAGE && s.item === q.first + k, () => open(MODE.PAGE, q.first + k)));
  });
  $("pages").replaceChildren(...out);
  const now = $("pages").querySelector("[aria-current]");
  if (now) { const a = $("pages"), top = now.offsetTop, low = top + now.offsetHeight; if (top < a.scrollTop || low > a.scrollTop + a.clientHeight) a.scrollTop = top - a.clientHeight / 3; }
}

let parts = {};
function buildLearn() {
  const s = state, right = $("lesson"), out = [], head = el("header"), title = heading(el("h2"), s.title || "Learn");
  parts = {examples: []};
  if (s.mode > MODE.LIST) head.append(bar(s.hue, 7));
  head.append(title, el("span", "tune", s.circle.title));
  out.push(head);
  if (s.mode === MODE.PAGE && s.paper) {
    const a = el("a", "key"); a.href = "https://archive.bridgesmathart.org/2005/bridges2005-47.pdf"; a.target = "_blank"; a.rel = "noopener";
    a.append(el("span", "", "Open the paper"));
    boxed(a, () => color("Chosen")); a.classList.add("lit");
    const place = el("div", "keys"); place.append(a);
    out.push(el("p", "", "The Euclidean Algorithm Generates Traditional Musical Rhythms, by Godfried Toussaint, 2005. The way Pulses spreads its hits comes from this paper."), place, el("p", "soft", "It opens from its archive, archive.bridgesmathart.org."));
  } else if (s.mode === MODE.PAGE) {
    if (s.rows) out.push(parts.shape = canvasOf("shape", "The example on the grid", drawShape));
    if (s.steps) out.push(parts.steps = canvasOf("steps", s.steps.map(d => d.name + " " + d.part).join(", "), drawSteps));
    out.push(el("p", "", s.text));
    s.examples.forEach((x, i) => {
      const b = el("button", "example"), t = el("span", "texts"), show = el("span", "show", "Show me");
      b.type = "button";
      t.append(el("strong", "", x.title), el("span", "", x.text));
      b.append(el("i", "edge"), t, show);
      boxed(b, () => color("Plate"), undefined, i);
      boxed(show, () => hue(s.hue, b.classList.contains("playing") ? 7 : 4), undefined, i + 20);
      show.classList.toggle("dark", !screenColor(s.hue * 8 + 4).bright);
      b.firstElementChild.style.background = "";
      b.style.setProperty("--hue", hue(s.hue, 7));
      b.addEventListener("click", () => P.web_do(DO.SHOW, i));
      parts.examples.push(b);
      out.push(b);
    });
  } else if (s.mode > MODE.PAGE) {
    if (s.mode === MODE.FOLLOW) out.push(parts.chords = canvasOf("chords", "The chords", drawChords)); else out.push(parts.ask = el("p", "ask"));
    out.push(parts.tell = el("p", "tell"), parts.facts = el("p", "soft facts"));
    const keys = el("div", "keys three");
    keys.append(button("Show me", () => P.web_do(DO.SHOW, -1)), button("Next", () => P.web_do(DO.NEXT, 0)), button("Close", () => open(0, 0)));
    out.push(keys);
    if (s.kinds.length) { const k = el("div", "keys kinds"); s.kinds.forEach((name, i) => { const b = button("", () => open(s.mode, i)); heading(b.querySelector("span"), name); press(b, i === s.kind); k.append(b); }); out.push(k); }
    out.push(el("p", "", s.text));
  } else {
    out.push(el("p", "", "Pick a game or a page. Everything follows the key of the track you are on. Tap the circle for another one."));
  }
  if (s.mode !== MODE.PAGE) out.push(parts.weak = el("p", "soft"));
  if (s.mode === MODE.PAGE) { const b = button("", () => open(MODE.PAGE, s.next)); heading(b.querySelector("span"), "Next page: " + s.nextTitle); b.classList.add("onward"); out.push(b); }
  if (s.mode === MODE.PAGE ? s.chapter === 2 : s.mode <= MODE.LIST || s.mode === MODE.FADE) {
    out.push(parts.circle = canvasOf("circle", "Circle of fifths. Tap a note to make it the root", drawCircle));
    parts.circle.addEventListener("pointerdown", e => {
      const b = parts.circle.getBoundingClientRect(), size = Math.min(b.width, b.height), x = e.clientX - b.left - b.width / 2, y = e.clientY - b.top - b.height / 2;
      for (let i = 0; i < 12; i++) { const a = i * Math.PI / 6; if (Math.hypot(x - size * .4 * Math.sin(a), y + size * .4 * Math.cos(a)) < size * .105) P.web_do(DO.ROOT, i * 7 % 12); }
    });
  }
  right.replaceChildren(...out);
}
function drawParts() { for (const k of ["shape", "steps", "chords", "circle"]) if (parts[k] && parts[k].isConnected && $("lesson").clientWidth > 60) parts[k].draw(parts[k]); }

let learnKey = "", shapeOf = "";
function showLearn(lights) {
  const s = textAt(P.web_learn());
  if (s !== learnt) {
    learnt = s;
    state = JSON.parse(s);
    const key = [state.mode, state.item, state.kind, state.circle.title].join();
    const other = key !== learnKey;
    if (other) {
      if (state.mode === MODE.PAGE) chapter = state.chapter;
      const same = learnKey.split(",").slice(0, 2).join() === key.split(",").slice(0, 2).join();
      learnKey = key;
      buildLearn();
      if (!same) $("lesson").scrollTop = 0;
      $("learn").classList.toggle("opened", state.mode > MODE.LIST);
      shapeOf = "";
    }
    listPages();
    const put = (e, t) => { if (e && e.textContent !== t) e.textContent = t; };
    put(parts.ask, state.ask); put(parts.tell, state.tell); put(parts.facts, state.facts);
    put(parts.weak, state.weak ? "You miss these most, so they come up more often: " + state.weak : "");
    parts.examples.forEach((b, i) => {
      b.classList.toggle("open", i === state.example);
      const plays = i === state.example && state.now >= 0;
      if (b.classList.contains("playing") !== plays) { b.classList.toggle("playing", plays); b.querySelector(".show").redraw?.(); }
    });
    drawParts();
  } else if (lights && parts.shape && $("lesson").clientWidth > 60) parts.shape.draw(parts.shape);
}

function drawShape(c) {
  const s = state, w = c.parentElement.clientWidth - 24, side = Math.min((w - 10) / s.columns, 56, Math.max(26, ($("lesson").clientHeight * .4 - 10) / s.rows)), g = sized(c, w, side * s.rows + 10), x0 = (w - side * s.columns) / 2;
  rounded(g, 0, 0, w, side * s.rows + 10, 10); g.fillStyle = "#121212"; g.fill();
  for (let r = 0; r < s.rows; r++) for (let x = 0; x < s.columns; x++) {
    const q = cell((s.top + r) * 16 + s.left + x), {css, bright} = screenColor(q.color), two = q.color && q.under, bx = x0 + x * side + 1.5, by = 5 + r * side + 1.5, big = side - 3;
    rounded(g, bx, by, big, big, side * .13); g.fillStyle = css; g.fill();
    const ink = bright ? "#000" : `rgba(255,255,255,${q.color ? 1 : .4})`;
    if (q.label) write(g, q.label, bx + 2, by - (two ? side * .13 : 0), big - 4, big, .5, KEYS, Math.min(side * .38, 22), ink);
    if (two) write(g, q.under, bx + 2, by + side * .23, big - 4, big, .5, KEYS, Math.min(side * .3, 17), ink);
  }
}
function drawSteps(c) {
  const all = state.steps, n = all.length, w = c.parentElement.clientWidth - 4, h = 50, g = sized(c, w, h), gap = Math.min(w / (n + 1), 110), wd = Math.min(gap * .56, 58);
  let x = (w - gap * (n + 1)) / 2 + gap / 2;
  for (let i = 0; i <= n; i++, x += gap) {
    const d = all[i % n], {css, bright} = screenColor(d.color), ink = bright ? "#000" : "#fff";
    rounded(g, x - wd / 2, 1, wd, h - 2, 7); g.fillStyle = css; g.fill();
    middle(g, d.name, x, h * .33, wd - 4, 23, BOLD, ink);
    middle(g, d.part, x, h * .74, wd - 4, 17, HAND, ink);
    if (i < n) middle(g, ["", "H", "W", "W+H"][d.step] || String(d.step), x + gap / 2, h / 2, gap - wd - 6, 19, BOLD, color("Ink"));
  }
}
function drawCircle(c) {
  const size = Math.min(c.parentElement.clientWidth - 8, 320), g = sized(c, size, size), r = size * .076, m = size / 2, q = state.circle;
  ring(g, m, m, size * .4, 1.6, color("Border"));
  q.notes.forEach((d, i) => {  // the notes of the scale in their colors: most scales are neighbors here
    const a = i * Math.PI / 6, x = m + size * .4 * Math.sin(a), y = m - size * .4 * Math.cos(a), {css, bright} = screenColor(d.color);
    g.beginPath(); g.arc(x, y, r, 0, 7); g.fillStyle = css; g.fill();
    ring(g, x, y, r + (d.root ? 1 : 0), d.root ? 3 : 1.4, color("Ink"));
    middle(g, d.name, x, y, r * 1.7, r * 1.15, BOLD, bright ? "#000" : d.in ? "#fff" : "#d1d1d1");
  });
  middle(g, q.title, m, m - size * .1, size * .6, Math.max(size * .09, 15), BOLD, color("Title"));
  const big = Math.max(size * .063, 14);
  lines(g, q.about, HAND, big, size * .58).slice(0, 4).forEach((row, i) => middle(g, row, m, m - size * .01 + i * big * LINE, size * .58, big, HAND, color("Ink")));
  const e = Math.max(size * .065, 13);
  write(g, "4ths \u21BA", 1, 0, size * .25, e * 1.3, 0, HAND, e, color("Ink"));
  write(g, "5ths \u21BB", size * .75 - 2, 0, size * .25, e * 1.3, 1, HAND, e, color("Ink"));
}
function drawChords(c) {
  const all = state.chords, n = all.length, w = c.parentElement.clientWidth - 4, h = Math.min(Math.max($("lesson").clientHeight * .5, 180), 330), g = sized(c, w, h);
  if (!n) return;
  const rows = n > 8 ? 3 : 1, row = Math.min(h * .2, 44), top = h - row * rows - (n > 8 ? 16 : 8), now = all[Math.max(state.now, 0) % n], next = all[(state.now + 1) % n];
  const side = w * .66, tile = Math.min(side * .53 / Math.max(now.notes.length, 3) - 6, top * .42, 76), big = Math.min(top * .46, 70);
  middle(g, now.name, side * .18, top * .32, side * .33, big * 1.12, BOLD, color("Title"));
  middle(g, now.numeral, side * .18, top * .74, side * .33, Math.max(big * .48, 21), HAND, color("Ink"));
  const x0 = side * .47, y0 = (top - tile) / 2, many = now.notes.length;
  rounded(g, x0 - 9, y0 - 9, many * (tile + 6) + 12, tile + 18, 10); g.fillStyle = "#121212"; g.fill();
  now.notes.forEach((q, i) => {
    const {css, bright} = screenColor(q.color), x = x0 + i * (tile + 6), ink = bright ? "#000" : "#fff";
    rounded(g, x, y0, tile, tile, 8); g.fillStyle = css; g.fill();
    write(g, q.name, x + 3, y0 - tile * .17, tile - 6, tile, .5, KEYS, Math.max(tile * .38, 15), ink);
    write(g, ["root", "3rd", "5th", "7th"][q.job], x + 3, y0 + tile * .26, tile - 6, tile, .5, KEYS, Math.max(tile * .26, 14), ink);
  });
  if (n > 1) {
    const x = side + (w - side) * .5, gap = Math.min((w - side) / 9, 20);
    write(g, "Next", side, top * .14, w - side, 0, .5, GREEK, 18, color("Ink"));
    middle(g, next.name, x, top * .45, w - side - 8, big * .83, BOLD, color("Ink"));
    for (let i = 0; i < 8; i++) {  // the beats that are left
      const cx = x + (i - 3.5) * gap;
      g.beginPath(); g.arc(cx, top * .84, gap * .36, 0, 7); g.fillStyle = i < state.beats ? (state.beats === 1 ? hue(3, 7) : hue(14, 6)) : color("Plate"); g.fill();
      ring(g, cx, top * .84, gap * .36, 1.4, color("Ink"));
    }
  }
  const across = n > 8 ? 4 : n, each = Math.min(w / across, 150);
  all.forEach((q, i) => {
    const x = i % across * each + 2, y = top + 8 + (i / across | 0) * (row + 4), on = i === state.now;
    box(g, x, y, each - 4, row, i, color(on ? "Chosen" : "Plate"), color("Ink"));
    middle(g, q.name, x + each / 2 - 2, y + row / 2, each - 14, 21, BOLD, color(on ? "OnChosen" : "Ink"));
  });
}

// ---------------------------------------------------------------- MIDI: a synth, an instrument, the real grid

let access = null, midiIn = null;
const grid = {
  port: null, asked: new Map(), heard: 0, turn: 0,
  look() {  // twice a second: is there a grid, does it still answer?
    if (!access) return;
    const now = performance.now();
    if (this.port) {
      if (now - this.heard > 3500) { this.port = null; P.web_grid_gone(); status(); return; }
      this.send([0xAE, 5, 0, 0xAE, 4, this.turn = (this.turn + 1) % 128]);
      return;
    }
    for (const i of access.inputs.values()) {
      if (!/iii|monome|freepoet/i.test(`${i.name} ${i.manufacturer}`)) continue;
      const o = [...access.outputs.values()].find(q => q.name === i.name);
      if (!o) continue;
      i.onmidimessage = e => this.receive(e.data, o);
      try { o.send([0xAE, 3, 2]); } catch (e) {}
    }
  },
  receive(d, from) {
    for (let i = 0; i + 2 < d.length; i += 3) {
      const [a, b, v] = [d[i], d[i + 1], d[i + 2]];
      if (a === 0xAE && b === 3) { this.port = from; this.heard = performance.now(); P.web_grid_hello(v); status(); }
      else if (a === 0xAE && b === 4) this.heard = performance.now();
      else if (this.port) P.web_grid_key(a, b, v);
    }
  },
  send(m) { try { this.port.send(m); } catch (e) { this.port = null; } },
  lights() {
    if (!this.port) return;
    const n = P.web_lights();
    if (!n) return;
    memory();
    const at = P.web_light_bytes(), all = bytes.slice(at, at + n);
    for (let i = 0; i < n; i += 192) this.send(all.slice(i, i + 192));
  }};
// An instrument whose pads have lights. What they show, and how its layout is read from it, is in core/pads.c.
const pads = {
  out: null, input: null, shows: false,
  find() {
    const is = p => /linnstrument/i.test(p.name), out = [...access.outputs.values()].find(is) || null;
    if (out === this.out) return;
    this.out = out;
    this.input = [...access.inputs.values()].find(is) || null;
    this.shows = false;
    P.web_pads_there(!out ? 0 : keep.get("pads", false) ? 2 : 1);
  },
  look() {  // the Pads key of the Channel page and the button below the window say if they are on
    const on = !!this.out && P.web_pads() === 2;
    if (on === this.shows) return;
    this.shows = on;
    keep.set("pads", on);
    if (on) { P.web_pads_start(); if (!midiIn && this.input) { keep.set("in", this.input.name); chooseMidi(); } } else this.send(P.web_pads_stop());
    if (panel === "midi") showPanel();
  },
  send(n) { if (n && this.out) { memory(); const at = P.web_pad_bytes(); try { this.out.send(bytes.slice(at, at + n)); } catch (e) {} } },
  ask() { if (this.shows) this.send(P.web_pads_ask(seconds())); },
  heard(a, b, v = 0) { return this.shows && !!P.web_pads_heard(a, b, v, seconds()); },
  bend() { return this.shows ? P.web_pads_bend() : 0; },
  paint() { this.look(); if (this.shows) this.send(P.web_pads_paint()); },
  stop() { if (this.shows) this.send(P.web_pads_stop()); this.shows = false; }
};
async function openMidi() {
  if (access || !navigator.requestMIDIAccess) return !!access;
  try { access = await navigator.requestMIDIAccess(); } catch (e) { return false; }
  access.onstatechange = () => { chooseMidi(); pads.find(); if (panel === "midi") showPanel(); };
  chooseMidi();
  pads.find();
  setInterval(() => grid.look(), 500);
  setInterval(() => pads.ask(), 250);
  grid.look();
  keep.set("midi", true);
  return true;
}
// While Rec is on the core plays and records it. Otherwise it plays the sound of the chosen track, as a host would do it.
const playing = new Map();
function instrument(each, a, b, v = 0) {  // each: every note has a channel of its own
  const kind = a >> 4, id = (a & 15) << 7 | b, track = P.web_track(), own = P.web_channel(track) - 1, apart = each || P.web_mpe(track), now = (m, live) => { sound.own = own; if (apart) sound.setRange(live ? pads.bend() || 48 : 2); sound.midi(clock(), apart ? 3 : 0, track, ...m); if (midiOut) try { midiOut.send(m); } catch (e) {} };
  P.web_instrument(0, a, b, v);
  if (kind === 8 || kind === 9) {
    const was = playing.get(id);
    if (was) { now([0x80 | was.ch, b, 0], was.live); playing.delete(id); }
    if (kind === 9 && v && !P.web_recording()) { const ch = each ? a & 15 : own; playing.set(id, {ch, live: each}); now([0x90 | ch, b, v], each); }
  } else if (!P.web_recording() && (each || kind === 14 || kind === 11)) now([kind << 4 | (each ? a & 15 : own), b, v], each);
}
function chooseMidi() {
  const find = (ports, name) => [...ports.values()].find(p => p.name === name) || null;
  midiOut = find(access.outputs, keep.get("out", ""));
  const i = find(access.inputs, keep.get("in", ""));
  if (midiIn && midiIn !== i) midiIn.onmidimessage = null;
  midiIn = i;
  const listen = p => { if (p) p.onmidimessage = e => {
    if (e.data[0] < 0x80 || e.data[0] >= 0xF0 || (p === pads.input && pads.heard(...e.data)) || p !== midiIn) return;
    sound.open();
    instrument(p === pads.input && !!pads.bend(), ...e.data);
  }; };
  listen(i);
  if (pads.input !== i) listen(pads.input);
  status();
}

// ---------------------------------------------------------------- songs

let fresh = "", saved = "";
const store = () => textOut(P.web_store());
function restore(text, bpm) {
  const n = P.web_silence();
  play(n, clock(), 48000);
  sound.quiet();
  const ok = P.web_restore(textIn(text));
  if (ok && bpm) setTempo(bpm);
  for (let i = 0; i < 3; i++) P.web_render(128, 48000, tempo);
  repaint = true;
  look();
  return ok;
}
function autosave() {
  const s = store();
  if (s && s !== saved) keep.set("song", saved = s);
  const n = P.web_memory_changes();
  if (n !== autosave.at) { autosave.at = n; keep.set("memory", textOut(P.web_memory())); }
}
function setTempo(v) { tempo = Math.min(240, Math.max(40, Math.round(v))); keep.set("tempo", tempo); $("bpm").value = tempo; status(); }
function askTempo(v) {
  const was = tempo;
  setTempo(v);
  if (v < 40 || v > 240) answer(CANT, `Tempo goes from 40 to 240`, `It is ${tempo} now`); else answer(CHANGED, "Tempo", "Beats in a minute", was, tempo);
}
async function saveFile() {
  const a = el("a"), url = URL.createObjectURL(new Blob([`tempo ${tempo}\n${store()}`], {type: "text/plain"}));
  a.href = url; a.download = "petri-song.txt";
  document.body.append(a); a.click(); a.remove();
  setTimeout(() => URL.revokeObjectURL(url), 5000);
}
function openText(s) {
  const t = /^tempo (\d+)\n/.exec(s);
  return restore(t ? s.slice(t[0].length) : s, t ? +t[1] : 0);
}

// ---------------------------------------------------------------- below the window

let panel = "";
function select(options, now, change, label) {
  const s = el("select");
  s.setAttribute("aria-label", label);
  const add = (to, list) => { for (const [v, name] of list) { if (Array.isArray(name)) { const g = el("optgroup"); g.label = v; add(g, name); to.append(g); continue; } const o = el("option", "", name); o.value = v; o.selected = v === now; to.append(o); } };  // a list in place of a name is a group
  add(s, options);
  s.addEventListener("change", () => change(s.value));
  return s;
}
const field = (name, ...e) => { const l = el("label", "field"); l.append(el("span", "", name), ...e); return l; };
function range(value, change, label) { const r = el("input"); r.type = "range"; r.min = 0; r.max = 100; r.value = value * 100; r.setAttribute("aria-label", label); r.addEventListener("input", () => change(r.value / 100)); return r; }
const percent = v => Math.round(v * 100) + "%";
const framed = window.top !== window;  // shown inside another page, where nothing can be downloaded
let shaping = -1;  // the track whose sound is open
const SETTINGS = ["Harmonics", "Timbre", "Morph", "Decay", "Hold", "Color", "Blend"];
const PANELS = {
  songs() {
    const row = el("div", "keys");
    for (const q of SONGS) row.append(button(q.name, () => { restore(q.text, q.tempo); say(`${q.name}. Press Play in the window to hear it.`); answer(CHANGED, `${q.name} is open`, "Another song. Press Play to hear it"); }));
    row.append(button("Empty song", () => { restore(fresh, 120); say("The song a new Petri starts with: a small arpeggio on track 1."); answer(CHANGED, "An empty song is open", "It starts with a small arpeggio on track 1"); }));
    const files = el("div", "keys"), file = el("input");
    file.type = "file"; file.accept = ".txt,text/plain"; file.hidden = true;
    file.addEventListener("change", async () => { if (!file.files[0]) return; const ok = openText(await file.files[0].text()); say(ok ? "Opened." : "This file is not a song from Petri."); if (ok) answer(CHANGED, "Your song is open", "Press Play to hear it"); else answer(CANT, "This file is not a song from Petri", "Nothing was changed"); });
    files.append(framed ? button("Copy as text", async () => { try { await navigator.clipboard.writeText(`tempo ${tempo}\n${store()}`); say("Copied. Paste it into a text file to keep it."); } catch (e) { say("The browser did not allow copying."); } }) : button("Save to a file", saveFile), button("Open a file", () => file.click()), file);
    const note = el("p", "soft", "Opening another song replaces this one. Your song is kept in this browser while you work.");
    note.id = "note"; note.setAttribute("role", "status");
    return [row, files, note];
  },
  sound() {
    const on = button("Sound on", () => { sound.on = !sound.on; if (!sound.on) sound.quiet(); press(on, sound.on); keep.set("sound", sound.on); answer(CHANGED, "Sound", "Of this page", sound.on ? "off" : "on", sound.on ? "on" : "off"); });
    press(on, sound.on);
    const top = el("div", "keys"), list = el("div", "fields");
    top.append(on, field("Volume", range(sound.volume, v => { const was = percent(sound.volume); sound.setVolume(v); keep.set("volume", v); answer(CHANGED, "Volume", "Of this page, all tracks together", was, percent(v)); }, "Volume")));
    const names = sound.list.map(q => q.name), pairs = (from, to) => names.slice(from, to).map((n, i) => [String(from + i), n]), drums = names.indexOf("Kick"), kits = names.indexOf("Lyre");
    const command = (what, value) => P.web_do(what, value), hear = i => { if (!P.web_running()) setTimeout(() => sound.sample(i, P.web_channel(i) - 1), 60); };
    for (let i = 0; i < 7; i++) {
      const now = sound.tracks[i].slice(), is = sound.list[now[0]], usual = sound.kit(i, P.web_channel(i) - 1, P.web_mpe(i)), row = el("div", "sound");
      const choice = [["0", now[0] ? "Usual" : `Usual: ${usual}`], ["Models", pairs(1, drums)], ["Drum models", pairs(drums, kits)], ["Instruments", pairs(kits, names.length - 1)], [String(names.length - 1), "Off"]];
      const pick = v => { sound.open(); command(DO.SOUND, i << 8 | v); shaping = sound.list[v].model >= 0 ? i : -1; hear(i); };
      const slide = (k, act) => range(now[k + 1] / 100, v => { now[k + 1] = Math.round(v * 100); command(DO.SHAPE, i << 10 | k << 7 | now[k + 1]); if (act) act(); }, `${k === 7 ? "Volume" : SETTINGS[k]} of track ${i + 1}`);
      row.append(field(`Track ${i + 1}`, select(choice, String(now[0]), pick, `Sound of track ${i + 1}`)), slide(7));
      if (is.model >= 0) {
        const b = button("Shape", () => { shaping = shaping === i ? -1 : i; showPanel(); });
        b.setAttribute("aria-label", `Shape the sound of track ${i + 1}`);
        press(b, shaping === i);
        row.append(b);
      }
      list.append(row);
      if (is.model < 0 || shaping !== i) continue;
      const box = el("div", "shaper");
      SETTINGS.forEach((word, k) => {
        if (!is.settings[k]) return;
        const line = el("div", "sound"), note = el("span", "soft", ""), tell = () => { note.textContent = is.settings[k] === "chord" ? `chord: ${textAt(P.web_chord(now[k + 1]))}` : is.settings[k]; }, r = slide(k, tell);
        r.addEventListener("change", () => hear(i));
        tell();
        line.append(field(word, r), note);
        box.append(line);
      });
      box.append(button("As it was", () => { command(DO.SOUND, i << 8 | now[0]); setTimeout(showPanel, 60); hear(i); }));
      list.append(box);
    }
    return [top, list, el("p", "soft", "The Sound key in the window does the same for the track you work on. The models are open code by Emilie Gillet, under the MIT license.")];
  },
  midi() {
    if (!navigator.requestMIDIAccess) return [el("p", "", "This browser has no MIDI. Chrome and Edge on a computer or an Android device do.")];
    if (!access) { const p = el("p", "soft", "The browser asks you once if this page may use MIDI."); return [button("Connect MIDI", async () => { if (await openMidi()) showPanel(); else p.textContent = "The browser said no. MIDI may be switched off for this page."; }), p]; }
    const names = ports => [["", "None"], ...[...ports.values()].map(p => [p.name, p.name])], pick = (k, v) => { const was = keep.get(k, "") || "nowhere"; keep.set(k, v); chooseMidi(); answer(CHANGED, k === "out" ? "Notes go to" : "Record from", "", was, v || "nowhere"); };
    return [field("Notes to", select(names(access.outputs), midiOut ? midiOut.name : "", v => pick("out", v), "Notes to")), field("Record from", select(names(access.inputs), midiIn ? midiIn.name : "", v => pick("in", v), "Record from")),
      ...pads.out ? [field(pads.out.name, padsKey()), el("p", "soft", "The scale of your track, the notes it plays and what Learn shows, on the pads. Switch it off and the usual lights are back.")] : [],
      el("p", "soft", grid.port ? "The grid is connected. Its lights follow this page." : "A grid with Petri's script is found by itself.")];
  }};
function padsKey() {
  const b = button("Light up its pads", () => { P.web_pads_there(pads.shows ? 1 : 2); pads.look(); });
  b.setAttribute("aria-label", "Light up its pads");
  press(b, pads.shows);
  return b;
}
const say = s => { if ($("note")) $("note").textContent = s; };
function showPanel(name = panel) {
  panel = name;
  for (const k of Object.keys(PANELS)) press($("b-" + k), k === panel);
  $("panel").hidden = !panel;
  $("panel").replaceChildren(...panel ? PANELS[panel]() : []);
}

function buildBar() {
  const bpm = el("input"), step = by => () => askTempo(tempo + by), speed = el("div", "tempo");
  bpm.id = "bpm"; bpm.type = "number"; bpm.min = 40; bpm.max = 240; bpm.value = tempo; bpm.inputMode = "numeric"; bpm.setAttribute("aria-label", "Tempo");
  bpm.addEventListener("change", () => askTempo(+bpm.value || 120));
  const less = button("\u2212", step(-1)), more = button("+", step(1));
  less.setAttribute("aria-label", "Slower"); more.setAttribute("aria-label", "Faster");
  speed.append(el("span", "", "Tempo"), less, bpm, more);
  $("bar").append(speed);
  for (const [k, name] of [["songs", "Songs"], ["sound", "Sound"], ["midi", "MIDI"]]) $("bar").append(button(name, () => showPanel(panel === k ? "" : k), "b-" + k));
  const g = button("Grid", () => { gridOn = !gridOn; keep.set("grid", gridOn); showGrid(); }, "b-grid");
  $("bar").append(g);
  if (document.fullscreenEnabled) $("bar").append(button("Full screen", () => { if (document.fullscreenElement) document.exitFullscreen(); else document.documentElement.requestFullscreen().catch(() => {}); }, "b-full"));
  showPanel("");
}
function showGrid() { press($("b-grid"), gridOn); $("gridcase").hidden = !gridOn; repaint = true; look(); }

// ---------------------------------------------------------------- the page

function dress() {
  document.documentElement.classList.toggle("night", night);
  document.documentElement.style.setProperty("--paper", `url(${papyrus()})`);
  for (const name of ORDER) document.documentElement.style.setProperty("--" + name, color(name));
  for (const b of boxes) if (b.isConnected) b.redraw(); else boxes.delete(b);
  drawHead();
  drawParts();
  repaint = true;
}
function arrange() {
  const w = $("window").clientWidth, tall = innerHeight, upright = w < 700 && tall > w, narrow = w < 560;
  small = w < 700 || tall < 500;  // the ornaments go, the keys get their room
  const high = Math.round(upright ? Math.min(tall - 74, w * 1.62) : tall < 500 ? Math.max(tall - 4, 330) : Math.min(Math.max(tall - 74, 430), w * .76, 860));
  $("window").style.height = high + "px";
  for (const [name, on] of [["small", small], ["tight", w < 800], ["narrow", narrow]]) $("window").classList.toggle(name, on);
  W = w - 2 * (small ? 9 : 14);
  H = high - (small ? 5 + 32 + 6 + 20 + (narrow ? 38 : 0) : 18 + 43.5 + 4 + 26);
  $("place").style.height = H + "px";
  $("turn").hidden = !(upright && narrow && matchMedia("(pointer:coarse)").matches);
  drawHead();
  drawParts();
  repaint = true;
  look();
}

async function start() {
  night = keep.get("night", false);
  sound.on = keep.get("sound", true);
  sound.volume = keep.get("volume", .8);
  await Promise.all([load(), ...["400 20px 'GFS Neohellenic'", "700 20px 'GFS Neohellenic'"].map(f => document.fonts.load(f).catch(() => {}))]);
  forgetWidths();
  index = said("web_index");
  sound.list = said("web_sound_list");
  boxed($("help"), e => color(isLit(e) ? "Chosen" : "Plate"));
  buildBar();
  touches();
  done = clock();
  for (let i = 0; i < 8; i++) P.web_render(128, 48000, tempo);
  fresh = store();
  const old = keep.get("song", null), m = keep.get("memory", null);
  if (m) P.web_memory_back(textIn(m));
  if (!old || !P.web_restore(textIn(old))) { P.web_restore(textIn(SONGS[0].text)); setTempo(SONGS[0].tempo); }
  for (let i = 0; i < 4; i++) P.web_render(128, 48000, tempo);
  dress();
  $("lamp").addEventListener("click", () => { night = !night; keep.set("night", night); dress(); look(); });
  $("all").append(button("All pages and games", () => open(0, 0)));
  new ResizeObserver(arrange).observe($("window").parentElement);
  addEventListener("resize", arrange);
  arrange();
  showGrid();
  $("wait").remove();
  setInterval(tick, 10);
  let last = 0;
  const frame = t => { if (t - last > 30 || (page === ROLL && !$("playhead").hidden && t - last > 14)) { last = t; look(); } requestAnimationFrame(frame); };
  requestAnimationFrame(frame);
  setInterval(autosave, 2000);
  addEventListener("pagehide", () => { autosave(); pads.stop(); });
  addEventListener("pageshow", e => { if (e.persisted) pads.look(); });
  document.addEventListener("visibilitychange", () => { if (document.hidden) autosave(); tick(); });
  if (keep.get("midi", false) && navigator.requestMIDIAccess) openMidi();
  window.petri = {P, sound, look, tick, restore, store, get state() { return state; }, get words() { return wordsNow; }, get page() { return NAMES[page]; }, get done() { return done; }, pads};
}
start().catch(e => { console.error(e); $("wait").textContent = "Petri could not start in this browser. It needs WebAssembly: try the newest version of Chrome, Safari, Edge or Firefox."; });

// What plays the notes when there is no synth: seven instruments and a drum kit made of oscillators, and the sound models of
// web/dsp. Every MIDI channel has one, and the MPE tracks have one together: there each note bends, swells and brightens by itself.
const KITS = {Lyre: 1, Bass: 1, Bells: 1, Pad: 1, Keys: 1, Organ: 1, Reed: 1, Drums: 1, Off: 1};
const USUAL = ["Lyre", "Bass", "Bells", "Pad", "Keys", "Organ", "Reed", "Lyre", "Bells", "Drums", "Pad", "Keys", "Organ", "Reed", "Lyre", "Bass", "Reed"];
const MPE = 16;  // its place in the lists: after the 16 channels
// The number of the model, what Harmonics, Timbre and Morph are here, and how it begins: these three, Decay, Hold, Color, Blend
const MODELS = {
  Filter: [0, "resonance, brightness, wave", [.3, .5, .25, .5, .5, .3, 0]],
  Phase: [1, "formant, amount, slant", [.3, .4, .5, .5, .4, .3, 0]],
  Twin: [8, "distance, square, saw", [.52, .5, .5, .5, .5, .3, 0]],
  Fold: [9, "wave, folds, slant", [.3, .35, .5, .5, .4, .3, 0]],
  FM: [10, "ratio, amount, feedback", [.473, .35, .5, .55, .2, .4, 0]],
  Formant: [11, "spread, formant, shape", [.4, .4, .4, .5, .5, .3, 0]],
  Additive: [12, "peaks, place, shape", [.2, .15, .4, .55, .4, .4, 0]],
  Wavetable: [13, "bank, row, column", [.1, .3, .4, .5, .5, .4, 0]],
  Terrain: [5, "terrain, size, place", [.3, .4, .5, .5, .5, .3, 0]],
  Chords: [14, "chord, inversion, wave", [.12, .3, .4, .6, .5, .4, 0]],
  Ensemble: [6, "chord, brightness, wave", [0, .5, .5, .65, 1, .5, 0]],
  Chip: [7, "chord, inversion, pulse", [.12, .1, .5, .35, .4, .8, 0]],
  Vowels: [15, "voice, size, vowel", [.3, .5, .3, .45, .9, .5, 0]],
  String: [19, "stiffness, brightness, ringing", [.3, .5, .6, .5, 0, .5, 0]],
  Bar: [20, "material, brightness, ringing", [.3, .4, .6, .5, 0, .5, 0]],
  Swarm: [16, "spread, density, grains", [.2, .6, .7, .6, .9, .5, 0]],
  Noise: [17, "kind, clock, resonance", [.5, .5, .85, .5, .3, .4, 0]],
  Particles: [18, "spread, density, filter", [.3, .5, .3, .6, .6, .5, 0]],
  Kick: [21, "punch, brightness, length", [.3, .4, .45, .5, 0, .5, 0]],
  Snare: [22, "noise, tone, length", [.5, .5, .4, .5, 0, .5, 0]],
  Hat: [23, "metal or noise, brightness, length", [.4, .6, .3, .5, 0, .5, 0]],
  Machine: [24, "character, brightness, length", [.5, .5, .5, .5, 0, .5, 0]],
};
const CHORDS = "octave,fifth,fourth,minor,minor 7,minor 9,minor 11,6/9,major 9,major 7,major".split(",");

class Sound {
  constructor() {
    this.on = true;
    this.volume = .8;
    this.kit = USUAL.slice();
    this.level = Array(17).fill(1);
    this.shapes = Array.from({length: 17}, () => ({}));  // the settings of the models that were changed
    this.sounding = 0;  // how many notes the models play
    this.voices = [];
    const each = v => [0, 1, 2].map(() => Array(16).fill(v));  // plain notes, MPE, an instrument that is played live with a channel per note
    this.bend = each(0);  // in cents
    this.press = each(0);
    this.slide = each(.5);
    this.range = [2, 48, 48];  // how far they bend, in half steps
    this.live = 0;  // the place in the lists of the sound that is played live
    this.pedal = Array(16).fill(false);
  }

  open() {  // only after a tap: browsers allow no sound before
    if (this.ctx) { if (this.ctx.state !== "running") this.ctx.resume(); return; }
    const Context = window.AudioContext || window.webkitAudioContext;
    if (!Context) return;
    const c = this.ctx = new Context({latencyHint: "interactive"});
    if (navigator.audioSession) try { navigator.audioSession.type = "playback"; } catch (e) {}  // iPhone: sound in silent mode too
    c.resume();
    this.master = c.createGain();
    this.master.gain.value = this.volume;
    const squeeze = c.createDynamicsCompressor();
    squeeze.threshold.value = -14; squeeze.ratio.value = 5; squeeze.attack.value = .004; squeeze.release.value = .18;
    this.master.connect(squeeze).connect(c.destination);
    this.dry = c.createGain(); this.dry.connect(this.master);
    this.hall = c.createConvolver();
    this.hall.buffer = this.room(2.6);
    this.send = c.createGain(); this.send.gain.value = .5;
    this.send.connect(this.hall).connect(this.master);
    this.noise = c.createBuffer(1, c.sampleRate, c.sampleRate);
    const d = this.noise.getChannelData(0);
    for (let i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1;
    if (this.kit.some(k => MODELS[k])) this.load();
  }
  load() { return this.ctx ? this.loading = this.loading || this.bring() : Promise.resolve(); }  // the models, when the first of them is chosen
  async bring() {
    const c = this.ctx, bytes = Uint8Array.from(atob(VOICES), ch => ch.charCodeAt(0)), tell = n => { this.sounding = n; };
    let node, send;
    for (const place of [t => URL.createObjectURL(new Blob([t], {type: "text/javascript"})), t => "data:text/javascript," + encodeURIComponent(t)]) if (!node && c.audioWorklet) try {
      await c.audioWorklet.addModule(place(Voices.toString() + "\n" + VOICES_BESIDE));
      node = new AudioWorkletNode(c, "petri-voices", {numberOfInputs: 0, numberOfOutputs: 1, outputChannelCount: [3], processorOptions: {bytes}});
      node.port.onmessage = e => tell(e.data);
      send = m => node.port.postMessage(m);
    } catch (e) { node = undefined; }
    if (!node) {
      const v = new Voices(await WebAssembly.compile(bytes), c.sampleRate, tell);
      node = c.createScriptProcessor(1024, 0, 3);
      node.onaudioprocess = e => v.fill(e.playbackTime || c.currentTime, [0, 1, 2].map(k => e.outputBuffer.getChannelData(k)));
      send = m => v.take(m);
    }
    const split = c.createChannelSplitter(3), both = c.createChannelMerger(2);
    node.channelInterpretation = "discrete";
    node.connect(split);
    split.connect(both, 0, 0); split.connect(both, 1, 1); split.connect(this.send, 2);
    both.connect(this.dry);
    this.node = node; this.tell = send;
    for (let i = 0; i < 17; i++) this.shapeOf(i);
    for (let m = 0; m < 3; m++) for (let ch = 0; ch < 16; ch++) { send([0, "voices_bend", m * 16 + ch, this.bend[m][ch] / 100]); send([0, "voices_press", m * 16 + ch, this.press[m][ch]]); send([0, "voices_slide", m * 16 + ch, this.slide[m][ch]]); }
  }
  choose(i, kit) {
    this.kit[i] = kit;
    if (this.node) this.tell([0, "voices_quiet", i]);
    if (MODELS[kit]) this.load();
    this.shapeOf(i);
  }
  settings(i) { const m = MODELS[this.kit[i]]; return m && (this.shapes[i][this.kit[i]] || m[2]); }
  shapeOf(i) {  // tells the models how sound i is
    const s = this.settings(i);
    if (!this.node || !s) return;
    this.tell([0, "voices_model", i, MODELS[this.kit[i]][0]]);
    [...s, this.level[i]].forEach((v, k) => this.tell([0, "voices_set", i, k, v]));
  }
  async sample(i) {  // so that you hear what you choose
    if (!this.ctx) return;
    await this.ctx.resume();
    if (MODELS[this.kit[i]]) await this.load();
    const at = this.ctx.currentTime + .02, low = /Bass|Kick/.test(this.kit[i]), was = this.live;
    this.live = i;
    for (const [n, t] of /Drums|Machine/.test(this.kit[i]) ? [[36, 0], [42, .14], [38, .28], [46, .42]] : [[low ? 33 : 57, 0]]) { this.midi(at + t, 3, 0x9F, n, 100); this.midi(at + t + .35, 3, 0x8F, n, 0); }
    this.live = was;
  }
  room(seconds) {
    const c = this.ctx, n = c.sampleRate * seconds | 0, b = c.createBuffer(2, n, c.sampleRate);
    for (let ch = 0; ch < 2; ch++) {
      const d = b.getChannelData(ch);
      let low = 0;
      for (let i = 0; i < n; i++) {
        const t = i / n, k = .5 - .42 * t;  // the end is darker than the beginning
        low += ((Math.random() * 2 - 1) * (1 - t) ** 3 - low) * k;
        d[i] = low * (i < 400 ? i / 400 : 1) * .55;
      }
    }
    return b;
  }
  get running() { return this.ctx && this.ctx.state === "running"; }
  setVolume(v) { this.volume = v; if (this.master) this.master.gain.setTargetAtTime(v, this.ctx.currentTime, .02); }

  midi(at, cable, a, b, d) {  // cable 0: plain notes, 2: MPE, 3: live
    const ch = a & 15, mpe = cable === 2 ? 1 : cable === 3 ? 2 : 0, kind = a >> 4;
    if (kind === 9 && d) return this.start(at, mpe, ch, b, d);
    if (kind === 8 || kind === 9) { if (this.node) this.tell([at, "voices_off", mpe * 16 + ch, b]); return this.end(at, mpe, ch, b); }
    if (kind === 14) this.bend[mpe][ch] = ((d << 7 | b) - 8192) / 8192 * this.range[mpe] * 100;
    else if (kind === 13) this.press[mpe][ch] = b / 127;
    else if (kind === 11 && b === 74) this.slide[mpe][ch] = d / 127;
    else if (kind === 11 && b === 64) { this.pedal[ch] = d > 63; if (this.node) for (const m of [0, 32]) this.tell([at, "voices_pedal", m + ch, d > 63 ? 1 : 0]); if (d < 64) for (const v of this.voices.slice()) if (v.waits && v.ch === ch) this.release(v, at); return; }
    else return;
    if (this.node) this.tell(kind === 14 ? [at, "voices_bend", mpe * 16 + ch, this.bend[mpe][ch] / 100] : kind === 13 ? [at, "voices_press", mpe * 16 + ch, b / 127] : [at, "voices_slide", mpe * 16 + ch, d / 127]);
    for (const v of this.voices) if (v.mpe === mpe && v.ch === ch) this.shape(v, at);
  }
  shape(v, at) {
    if (!v.tuned) return;
    for (const p of v.tuned) p.setTargetAtTime(this.bend[v.mpe][v.ch], at, .004);
    const more = this.press[v.mpe][v.ch], bright = this.slide[v.mpe][v.ch];
    v.swell.gain.setTargetAtTime(1 + more * .9, at, .012);
    if (v.filter) v.filter.detune.setTargetAtTime((bright - .5) * 3600 + more * 1400, at, .012);
  }
  start(at, mpe, ch, note, velocity) {
    if (!this.running || !this.on) return;
    const own = mpe === 2 ? this.live : mpe === 1 ? MPE : ch, kit = this.kit[own];
    if (kit === "Off") return;
    if (MODELS[kit]) { if (this.node) this.tell([at, "voices_on", mpe * 16 + ch, own, note, velocity]); return; }
    const c = this.ctx, loud = (velocity / 127) ** 1.5 * this.level[own], amp = c.createGain(), swell = c.createGain();
    at = Math.max(at, c.currentTime);
    swell.connect(this.dry);
    const v = {mpe, ch, note, amp, swell, tuned: [], from: at, all: [], kit};
    if (kit === "Drums") { amp.connect(swell); this.drum(v, at, note, loud); return; }
    const wet = c.createGain();
    swell.connect(wet).connect(this.send);
    amp.gain.setValueAtTime(0, at);
    const f = 440 * 2 ** ((note - 69) / 12);
    const osc = (type, times, cents, gain, to) => {
      const o = c.createOscillator(), g = c.createGain();
      o.type = type; o.frequency.value = f * times; g.gain.value = gain;
      const tune = c.createConstantSource(); tune.offset.value = this.bend[mpe][ch]; tune.connect(o.detune); tune.start(at);
      o.detune.value = cents;
      v.tuned.push(tune.offset); v.all.push(o, tune);
      o.connect(g).connect(to); o.start(at);
      return {o, g};
    };
    const low = (start, end, time, q = .7) => {
      const l = v.filter = c.createBiquadFilter();
      l.type = "lowpass"; l.Q.value = q;
      l.frequency.setValueAtTime(Math.min(start, 18000), at);
      l.frequency.setTargetAtTime(Math.min(end, 18000), at, time);
      l.connect(amp);
      return l;
    };
    const env = (attack, peak, fall, stays) => { amp.gain.linearRampToValueAtTime(peak, at + attack); amp.gain.setTargetAtTime(peak * stays, at + attack, fall); };
    const fm = (times, depth, fall, to) => {  // a sine that shakes another one's pitch
      const m = osc("sine", times, 0, f * depth, to.o.frequency);
      m.g.gain.setValueAtTime(f * depth, at); m.g.gain.setTargetAtTime(f * depth * .06, at, fall);
    };
    amp.connect(swell);
    v.fade = .08;
    if (kit === "Lyre") { const l = low(f * (3 + 7 * loud), f * 1.4, .16, 1.4); osc("sawtooth", 1, -4, .5, l); osc("triangle", 1, 5, .7, l); osc("triangle", 2, 0, .16, l); env(.002, .34 * loud, .42, .0); wet.gain.value = .55; v.fade = .16; }
    if (kit === "Bass") { const l = low(180 + f * 5 * loud, 90 + f * 1.6, .12, 2.4); osc("sawtooth", 1, 0, .5, l); osc("square", .5, 0, .3, l); osc("sine", 1, 0, .6, l); env(.004, .42 * loud, .5, .45); wet.gain.value = .05; v.fade = .05; }
    if (kit === "Bells") { const a = osc("sine", 1, 0, .8, amp); fm(3.5, 1.7 * loud, .35, a); osc("sine", 4.02, 0, .07, amp); env(.002, .3 * loud, .8, 0); wet.gain.value = .9; v.fade = .5; }
    if (kit === "Pad") { const l = low(300 + f, 500 + f * 2.6, .6, .6); osc("sawtooth", 1, -9, .3, l); osc("sawtooth", 1, 8, .3, l); osc("triangle", .5, 0, .3, l); osc("sawtooth", 2, 4, .06, l); env(.22, .2 * loud, .6, .8); wet.gain.value = .85; v.fade = .42; }
    if (kit === "Keys") { const a = osc("sine", 1, 0, .8, amp), b = osc("sine", 1, 3, .22, amp); fm(1, 1.5 * loud, .5, a); fm(14, .5 * loud, .06, b); env(.002, .36 * loud, .8, .12); wet.gain.value = .3; v.fade = .12; }
    if (kit === "Organ") { for (const [t, g] of [[.5, .3], [1, .5], [2, .3], [3, .13], [4, .12], [6, .05]]) osc("sine", t, t * .7, g, amp); env(.018, .24 * loud, .2, .92); wet.gain.value = .5; v.fade = .06; }
    if (kit === "Reed") {
      const l = low(f * 2 + 500, f * 3.2 + 900 * loud, .08, 1.1); osc("sawtooth", 1, -3, .34, l); osc("square", 1, 4, .26, l); env(.03, .24 * loud, .3, .8); wet.gain.value = .45; v.fade = .09;
      if (!mpe) { const s = c.createOscillator(), d = c.createGain(); s.frequency.value = 5.1; d.gain.setValueAtTime(0, at); d.gain.linearRampToValueAtTime(11, at + .7); s.connect(d); for (const o of v.all) if (o.detune) d.connect(o.detune); s.start(at); v.all.push(s); }
    }
    if (mpe) this.shape(v, at);
    this.voices.push(v);
    while (this.voices.length > 72) this.release(this.voices[0], at, .02);
  }
  end(at, mpe, ch, note) {
    const v = this.voices.find(q => q.mpe === mpe && q.ch === ch && q.note === note && !q.waits);
    if (!v) return;
    if (this.pedal[ch] && !mpe) v.waits = true; else this.release(v, at);
  }
  release(v, at, fade = v.fade) {
    const i = this.voices.indexOf(v);
    if (i >= 0) this.voices.splice(i, 1);
    at = Math.max(at, this.ctx.currentTime, v.from + .004);
    const g = v.amp.gain;
    if (g.cancelAndHoldAtTime) g.cancelAndHoldAtTime(at); else g.cancelScheduledValues(at);
    g.setTargetAtTime(0, at, fade / 2.2);
    this.stop(v, at + fade * 3.2 + .05);
  }
  stop(v, at) {
    for (const o of v.all) o.stop(at);
    v.all[0].onended = () => v.swell.disconnect();
  }
  quiet() { if (this.node) this.tell([0, "voices_quiet", -1]); if (this.ctx) for (const v of this.voices.slice()) this.release(v, this.ctx.currentTime, .03); }

  drum(v, at, note, loud) {
    const c = this.ctx, g = v.amp.gain;
    const tone = (from, to, slide, peak, fall, type = "sine") => {
      const o = c.createOscillator(), a = c.createGain();
      o.type = type;
      o.frequency.setValueAtTime(from, at); o.frequency.exponentialRampToValueAtTime(to, at + slide);
      a.gain.setValueAtTime(peak * loud, at); a.gain.exponentialRampToValueAtTime(.0005, at + fall);
      o.connect(a).connect(v.amp); o.start(at); o.stop(at + fall + .02); v.all.push(o);
    };
    const hiss = (type, freq, q, peak, fall, begin = 0) => {
      const s = c.createBufferSource(), l = c.createBiquadFilter(), a = c.createGain(), t = at + begin;
      s.buffer = this.noise; s.loop = true; l.type = type; l.frequency.value = freq; l.Q.value = q;
      a.gain.setValueAtTime(peak * loud, t); a.gain.exponentialRampToValueAtTime(.0005, t + fall);
      s.connect(l).connect(a).connect(v.amp); s.start(t, Math.random() * .8); s.stop(t + fall + .02); v.all.push(s);
    };
    g.value = 1;
    const TOMS = {41: 82, 43: 98, 45: 118, 47: 140, 48: 168, 50: 200};
    if (note === 42 || note === 44 || note === 46) {  // a closed hat ends an open one
      if (this.hat && this.hat.until > at) { this.hat.g.setTargetAtTime(0, at, .012); }
      hiss("highpass", 7600, .8, .42, note === 46 ? .42 : .055); hiss("bandpass", 10200, 2.5, .3, note === 46 ? .3 : .035);
      this.hat = {g, until: at + .5};
    } else if (note === 35 || note === 36) { tone(150, 46, .07, 1.05, .34); hiss("lowpass", 2400, .5, .18, .014); }
    else if (note === 38 || note === 40) { tone(230, 168, .05, .42, .12, "triangle"); hiss("bandpass", 2700, .6, .62, .17); }
    else if (note === 39) { for (const t of [0, .011, .023]) hiss("bandpass", 1500, 1.3, .55, t > .02 ? .16 : .02, t); }
    else if (note === 37) { tone(1700, 1500, .01, .4, .035, "triangle"); hiss("bandpass", 2400, 2, .25, .03); }
    else if (TOMS[note]) { tone(TOMS[note] * 1.6, TOMS[note], .08, .75, .3); hiss("lowpass", 1400, .5, .1, .03); }
    else if (note === 49 || note === 57) { hiss("highpass", 5200, .5, .42, 1.3); hiss("bandpass", 8200, 1, .25, .8); }
    else if (note === 51 || note === 53 || note === 59) { hiss("bandpass", 9000, 4, .4, .5); tone(note === 53 ? 1050 : 620, note === 53 ? 1045 : 615, .1, .12, .4, "square"); }
    else if (note === 54 || note === 69 || note === 70) hiss("highpass", 6200, 1.4, .4, .07);
    else if (note === 56) { tone(800, 795, .05, .22, .22, "square"); tone(540, 536, .05, .22, .22, "square"); }
    else { const f = 440 * 2 ** ((note - 69) / 12); tone(f * 1.5, f, .03, .5, .16, "triangle"); }
    setTimeout(() => v.swell.disconnect(), (at - c.currentTime) * 1000 + 1800);
  }
}

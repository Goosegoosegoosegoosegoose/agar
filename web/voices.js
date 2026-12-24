// The sound models (web/dsp) beside the page: notes and settings come with their time, sound goes out. This class goes into
// an audio worklet as text. Where a browser doesn't allow that, the page runs it itself.
class Voices {
  constructor(module, rate, tell) {
    this.E = new WebAssembly.Instance(module, {wasi_snapshot_preview1: new Proxy({}, {get: () => () => 0})}).exports;
    this.E._initialize();
    this.v = this.E.voices_new(rate);
    this.rate = rate;
    this.later = [];
    this.count = 0;
    this.tell = tell;
  }
  take(m) {  // [time, what, ...]
    if (m[1] === "voices_quiet" && m[2] < 0) this.later = [];
    let i = this.later.length;
    while (i && this.later[i - 1][0] > m[0]) i--;
    this.later.splice(i, 0, m);
  }
  fill(from, out) {  // out: left, right and the part for the room
    const E = this.E, n = out[0].length;
    if (!this.later.length && !this.count) return;
    for (let i = 0; i < n;) {
      while (this.later.length && this.later[0][0] <= from + (i + .5) / this.rate) { const [, what, ...rest] = this.later.shift(); E[what](this.v, ...rest); }
      const next = this.later.length ? Math.ceil((this.later[0][0] - from) * this.rate) : n, to = Math.min(n, Math.max(i + 1, next));
      E.voices_render(this.v, i, to - i);
      i = to;
    }
    for (let k = 0; k < out.length; k++) out[k].set(new Float32Array(E.memory.buffer, E.voices_out(this.v, k), n));
    const c = E.voices_playing(this.v);
    if (c !== this.count) this.tell(this.count = c);
  }
}
const VOICES_BESIDE = `registerProcessor("petri-voices", class extends AudioWorkletProcessor {
  constructor(o) { super(); this.v = new Voices(new WebAssembly.Module(o.processorOptions.bytes), sampleRate, n => this.port.postMessage(n)); this.port.onmessage = e => this.v.take(e.data); }
  process(ins, outs) { this.v.fill(currentTime, outs[0]); return true; }
});`;

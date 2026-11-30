// Type Designer Deluxe (the NES version, nes/) in the browser, on jsnes (Apache 2.0, vendored in vendor/jsnes,
// loaded as the global `jsnes`). Two players, sound through Web Audio, and the cartridge's 8 KB of battery RAM
// at $6000 as the save: the same bytes as an emulator's .sav, in the same format as the Game Boy game's.
//
// It also runs with no page (tests/deluxe_web_check.mjs): no canvas or sound, and frames run by hand.

const SRAM_START = 0x6000, SRAM_SIZE = 0x2000;
const WIDTH = 256, HEIGHT = 240;
const FPS = 60.0988;              // the NES's frame rate (NTSC)
const MAX_FRAMES_PER_STEP = 4;    // after a stall, catch up a little, not all at once
const SRAM_CHECK = 10;            // frames between looks at the save
const SRAM_QUIET = 3;             // ... and how many unchanged looks before it counts as saved (the game re-seals
                                  // its checksums over several frames: see nes/src/nsave.c)
const AUDIO_LATENCY_SEC = 0.1;
const VOLUME = 0.6;
const BUTTONS = ["a", "b", "select", "start", "up", "down", "left", "right"];   // jsnes Controller.BUTTON_* 0-7

/** A ROM file as jsnes wants it: one character per byte. */
function binaryString(buffer) {
  const bytes = new Uint8Array(buffer);
  let s = "";
  for (let i = 0; i < bytes.length; i += 0x8000) s += String.fromCharCode(...bytes.subarray(i, i + 0x8000));
  return s;
}

export class Deluxe {
  /**
   * Start the ROM. sram (Uint8Array, optional): a save from before. canvas: where to draw, or null. audio: an
   * AudioContext for sound, or null. run: drive itself with requestAnimationFrame (false: call frames()).
   */
  constructor(romBuffer, { sram = null, canvas = null, audio = null, run = true } = {}) {
    this.audio = audio;
    this.samples = [[], []];
    this.audioStart = 0;
    this.nes = new jsnes.NES({
      onFrame: (fb) => this.draw(fb),
      onAudioSample: (l, r) => {
        this.samples[0].push(l);
        this.samples[1].push(r);
      },
      sampleRate: audio ? audio.sampleRate : 44100,
      emulateSound: !!audio,
    });
    this.nes.loadROM(binaryString(romBuffer));
    if (sram) this.loadSram(sram);
    this.ctx = canvas ? canvas.getContext("2d") : null;
    if (this.ctx) {
      this.image = this.ctx.createImageData(WIDTH, HEIGHT);
      this.pixels = new Uint32Array(this.image.data.buffer);
    }
    this.held = [new Set(), new Set()];
    this.onFrame = null;        // called before each frame, e.g. to read game controllers
    this.onSramChange = null;   // called with the save once the game has finished writing it
    this.lastSram = this.getSram();
    this.sramDirty = false;
    this.quiet = 0;
    this.frameCount = 0;
    this.acc = 0;
    this.lastMs = 0;
    this.raf = run ? requestAnimationFrame((t) => this.step(t)) : 0;
  }

  stop() {
    if (this.raf) cancelAnimationFrame(this.raf);
    this.raf = 0;
  }

  /** Press or release a button for player 1 or 2. */
  set(player, button, down) {
    if (!BUTTONS.includes(button)) return;
    const held = this.held[player - 1];
    if (down === held.has(button)) return;
    if (down) held.add(button);
    else held.delete(button);
    this.nes[down ? "buttonDown" : "buttonUp"](player, BUTTONS.indexOf(button));
  }

  releaseAll() {
    for (const p of [1, 2]) for (const b of [...this.held[p - 1]]) this.set(p, b, false);
  }

  step(ms) {
    this.raf = requestAnimationFrame((t) => this.step(t));
    const dt = this.lastMs ? Math.min((ms - this.lastMs) / 1000, 0.25) : 1 / FPS;
    this.lastMs = ms;
    this.acc += dt * FPS;
    let n = Math.min(Math.floor(this.acc), MAX_FRAMES_PER_STEP);
    this.acc = Math.min(this.acc - n, 1);
    this.frames(n);
  }

  /** Run n frames (the page's loop does this; tests call it directly). */
  frames(n) {
    for (let i = 0; i < n; i++) {
      if (this.onFrame) this.onFrame();
      this.nes.frame();
      this.pushAudio();
      if (++this.frameCount % SRAM_CHECK === 0) this.watchSram();
    }
  }

  draw(fb) {
    if (!this.ctx) return;
    for (let i = 0; i < WIDTH * HEIGHT; i++) this.pixels[i] = 0xff000000 | fb[i];   // jsnes: 0xBBGGRR
    this.ctx.putImageData(this.image, 0, 0);
  }

  // Each frame's samples, queued to play right after the last ones (as the Game Boy player does).
  pushAudio() {
    const [left, right] = this.samples;
    const ctx = this.audio;
    if (!ctx || ctx.state !== "running" || !left.length) {
      left.length = right.length = 0;
      return;
    }
    const now = ctx.currentTime;
    // keep the buffers back to back; start again a little ahead only if they ran out (or piled up too far)
    if (this.audioStart < now || this.audioStart > now + 4 * AUDIO_LATENCY_SEC) this.audioStart = now + AUDIO_LATENCY_SEC;
    const buffer = ctx.createBuffer(2, left.length, ctx.sampleRate);
    const l = buffer.getChannelData(0), r = buffer.getChannelData(1);
    for (let i = 0; i < left.length; i++) {
      l[i] = left[i] * VOLUME;
      r[i] = right[i] * VOLUME;
    }
    const src = ctx.createBufferSource();
    src.buffer = buffer;
    src.connect(ctx.destination);
    src.start(this.audioStart);
    this.audioStart += left.length / ctx.sampleRate;
    left.length = right.length = 0;
  }

  // The game writes its save a little at a time: report it once it has stayed the same for a while.
  watchSram() {
    const now = this.getSram();
    let changed = false;
    for (let i = 0; i < SRAM_SIZE; i++) if (now[i] !== this.lastSram[i]) { changed = true; break; }
    if (changed) {
      this.lastSram = now;
      this.sramDirty = true;
      this.quiet = 0;
    } else if (this.sramDirty && ++this.quiet >= SRAM_QUIET) {
      this.sramDirty = false;
      if (this.onSramChange) this.onSramChange(now);
    }
  }

  /** The cartridge's battery RAM: the bytes an emulator writes to a .sav. */
  getSram() {
    return Uint8Array.from(this.nes.cpu.mem.slice(SRAM_START, SRAM_START + SRAM_SIZE));
  }

  loadSram(data) {
    for (let i = 0; i < SRAM_SIZE; i++) this.nes.cpu.mem[SRAM_START + i] = i < data.length ? data[i] : 0;
  }
}

// Drive a NES ROM headless in jsnes (web/vendor/jsnes): buttons, the screen as text, the battery save, PNGs.
import { readFileSync, writeFileSync } from "node:fs";
import { createRequire } from "node:module";
import { deflateSync } from "node:zlib";

const { NES, Controller } = createRequire(import.meta.url)("../web/vendor/jsnes/jsnes.min.js");
export const BUTTONS = {
  a: Controller.BUTTON_A, b: Controller.BUTTON_B, select: Controller.BUTTON_SELECT, start: Controller.BUTTON_START,
  up: Controller.BUTTON_UP, down: Controller.BUTTON_DOWN, left: Controller.BUTTON_LEFT, right: Controller.BUTTON_RIGHT,
};
const TILE_UI = 128;

export class Cart {
  /** Power on. sram: 8 KB of battery RAM from an earlier run, or nothing for a new cartridge. sound: run
   *  the sound chip, adding up how loud it is in `energy`. */
  constructor(romPath, sram = null, { sound = false } = {}) {
    this.fb = null;
    this.energy = 0;
    this.nes = new NES({ onFrame: (fb) => (this.fb = fb), emulateSound: sound,
                         onAudioSample: (l, r) => (this.energy += Math.abs(l) + Math.abs(r)) });
    this.nes.loadROM(String.fromCharCode(...readFileSync(romPath)));
    if (sram) for (let i = 0; i < 0x2000; i++) this.nes.cpu.mem[0x6000 + i] = sram[i];
    this.frames(120);   // power-on: formatting a new save and drawing the first screen take about a second
  }

  frames(n) {
    for (let i = 0; i < n; i++) this.nes.frame();
  }

  press(button, { pad = 1, hold = 3, after = 6 } = {}) {
    this.nes.buttonDown(pad, BUTTONS[button]);
    this.frames(hold);
    this.nes.buttonUp(pad, BUTTONS[button]);
    this.frames(after);
  }

  /** Press a button that changes screens, and wait for the new one to be drawn (about half a second). */
  go(button, opts = {}) {
    this.press(button, opts);
    this.frames(45);
  }

  /** Hold one button (SELECT) while pressing another. */
  combo(held, button, opts = {}) {
    this.nes.buttonDown(opts.pad || 1, BUTTONS[held]);
    this.frames(3);
    this.press(button, opts);
    this.nes.buttonUp(opts.pad || 1, BUTTONS[held]);
    this.frames(6);
  }

  tile(x, y) {
    return this.nes.ppu.vramMem[0x2000 + y * 32 + x];
  }

  /** The background palette (0-3) of the 16x16 area at x, y (in 16x16 areas: 16 across, 15 down). */
  attr(x, y) {
    const b = this.nes.ppu.vramMem[0x23c0 + (y >> 1) * 8 + (x >> 1)];
    return (b >> (((y & 1) * 2 + (x & 1)) * 2)) & 3;
  }

  /** Palette RAM ($3F00-$3F1F): 16 background colours, then 16 sprite colours, as NES colour numbers. */
  palettes() {
    return Array.from(this.nes.ppu.vramMem.slice(0x3f00, 0x3f20), (c) => c & 0x3f);
  }

  /** A row of the screen: UI tiles as their characters, anything else as "·". */
  text(y) {
    let s = "";
    for (let x = 0; x < 32; x++) {
      const t = this.tile(x, y);
      s += t >= TILE_UI && t < TILE_UI + 95 ? String.fromCharCode(t - TILE_UI + 32) : "·";
    }
    return s.replace(/[ ·]+$/, "");
  }

  sram() {
    return Uint8Array.from(this.nes.cpu.mem.slice(0x6000, 0x8000));
  }

  png(path) {
    const fb = this.fb, raw = Buffer.alloc(240 * 769);
    for (let y = 0; y < 240; y++)
      for (let x = 0; x < 256; x++) {
        const c = fb[y * 256 + x], o = y * 769 + 1 + x * 3;
        raw[o] = c & 0xff; raw[o + 1] = (c >> 8) & 0xff; raw[o + 2] = (c >> 16) & 0xff;
      }
    const table = Array.from({ length: 256 }, (_, n) => {
      let c = n;
      for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
      return c >>> 0;
    });
    const crc = (b) => { let c = 0xffffffff; for (const x of b) c = table[(c ^ x) & 0xff] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; };
    const chunk = (type, data) => {
      const len = Buffer.alloc(4), sum = Buffer.alloc(4), td = Buffer.concat([Buffer.from(type), data]);
      len.writeUInt32BE(data.length);
      sum.writeUInt32BE(crc(td));
      return Buffer.concat([len, td, sum]);
    };
    const ihdr = Buffer.alloc(13);
    ihdr.writeUInt32BE(256, 0); ihdr.writeUInt32BE(240, 4); ihdr[8] = 8; ihdr[9] = 2;
    writeFileSync(path, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk("IHDR", ihdr),
      chunk("IDAT", deflateSync(raw)), chunk("IEND", Buffer.alloc(0))]));
  }
}

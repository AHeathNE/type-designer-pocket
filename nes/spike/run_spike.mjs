// The NES spike, run headless in jsnes (web/vendor/jsnes): live tiles, two controllers, a battery save that
// survives a power cycle. Prints JSON for tests/test_nes_spike.py and writes two screenshots next to the ROM.
//   node nes/spike/run_spike.mjs build/nes/spike.nes
import { readFileSync, writeFileSync } from "node:fs";
import { createRequire } from "node:module";
import { deflateSync } from "node:zlib";
const { NES, Controller } = createRequire(import.meta.url)("../../web/vendor/jsnes/jsnes.min.js");
const [romPath] = process.argv.slice(2);
const romData = String.fromCharCode(...readFileSync(romPath));

function boot(sram) {
  let frame = null;
  const nes = new NES({ onFrame: (fb) => (frame = fb), onAudioSample: () => {}, emulateSound: false });
  nes.loadROM(romData);
  if (sram) for (let i = 0; i < 0x2000; i++) nes.cpu.mem[0x6000 + i] = sram[i];
  return { nes, frame: () => frame };
}

function png(fb, path) {   // 256x240, jsnes gives 0xBBGGRR
  const raw = Buffer.alloc(240 * (1 + 256 * 3));
  for (let y = 0; y < 240; y++) {
    raw[y * (1 + 768)] = 0;
    for (let x = 0; x < 256; x++) {
      const c = fb[y * 256 + x], o = y * 769 + 1 + x * 3;
      raw[o] = c & 0xff; raw[o + 1] = (c >> 8) & 0xff; raw[o + 2] = (c >> 16) & 0xff;
    }
  }
  const crcT = Array.from({ length: 256 }, (_, n) => { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; return c >>> 0; });
  const crc = (b) => { let c = 0xffffffff; for (const x of b) c = crcT[(c ^ x) & 0xff] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; };
  const chunk = (t, d) => { const len = Buffer.alloc(4); len.writeUInt32BE(d.length); const td = Buffer.concat([Buffer.from(t), d]); const c = Buffer.alloc(4); c.writeUInt32BE(crc(td)); return Buffer.concat([len, td, c]); };
  const ihdr = Buffer.alloc(13); ihdr.writeUInt32BE(256, 0); ihdr.writeUInt32BE(240, 4); ihdr[8] = 8; ihdr[9] = 2;
  writeFileSync(path, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk("IHDR", ihdr), chunk("IDAT", deflateSync(raw)), chunk("IEND", Buffer.alloc(0))]));
}

const out = {};
try {
  let g = boot(null);
  for (let i = 0; i < 30; i++) g.nes.frame();
  g.nes.buttonDown(1, Controller.BUTTON_RIGHT);
  g.nes.buttonDown(2, Controller.BUTTON_A);
  for (let i = 0; i < 40; i++) g.nes.frame();
  out.save = Array.from(g.nes.cpu.mem.slice(0x6000, 0x6007));
  png(g.frame(), romPath.replace(/\.nes$/, "-1.png"));
  const sram = g.nes.cpu.mem.slice(0x6000, 0x8000);
  g = boot(sram);                     // power off and on with the battery RAM
  for (let i = 0; i < 30; i++) g.nes.frame();
  out.saveAfterReboot = Array.from(g.nes.cpu.mem.slice(0x6000, 0x6005));
  out.tiles = [2, 4, 6].map((tx) => {   // nametable row 2: A, the boot count's tile, the live bar
    const v = 0x2000 + 2 * 32 + tx;
    return g.nes.ppu.vramMem[v];
  });
  png(g.frame(), romPath.replace(/\.nes$/, "-2.png"));
} catch (e) {
  out.error = String(e && e.stack || e).split("\n").slice(0, 3).join(" | ");
}
console.log(JSON.stringify(out));

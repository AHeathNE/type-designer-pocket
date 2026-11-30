// Run by tests/test_deluxe_web.py: the website's NES player (web/js/nes.js) with no page: a fake canvas and
// AudioContext, frames run by hand. Prints JSON.
//   node tests/deluxe_web_check.mjs ROM
import { readFileSync } from "node:fs";
import { createRequire } from "node:module";

globalThis.jsnes = createRequire(import.meta.url)("../web/vendor/jsnes/jsnes.min.js");
const { Deluxe } = await import("../web/js/nes.js");
const { parseSave } = await import("../web/js/save.js");

const rom = readFileSync(process.argv[2]);
const out = {};

// a canvas that keeps the last picture, and an AudioContext that records what it's asked to play
let picture = null, puts = 0;
const canvas = { getContext: () => ({
  createImageData: (w, h) => ({ width: w, height: h, data: new Uint8ClampedArray(w * h * 4) }),
  putImageData: (img) => { picture = img; puts++; },
}) };
const played = [];
const audio = {
  state: "running", currentTime: 0, sampleRate: 44100, destination: {},
  createBuffer: (channels, length) => {
    const data = [new Float32Array(length), new Float32Array(length)];
    return { length, getChannelData: (c) => data[c], data };
  },
  createBufferSource: () => ({ connect() {}, start(at) { played.push({ at, buffer: this.buffer }); } }),
};

const saves = [];
const game = new Deluxe(rom.buffer.slice(rom.byteOffset, rom.byteOffset + rom.length), { canvas, audio, run: false });
game.onSramChange = (data) => saves.push(data);
game.onFrame = () => (audio.currentTime += 1 / 60.0988);   // the sound card's clock runs on
const press = (player, button, frames = 4) => {
  game.set(player, button, true);
  game.frames(frames);
  game.set(player, button, false);
  game.frames(8);
};

game.frames(120);
const px = (x, y) => Array.from(picture.data.slice((y * 256 + x) * 4, (y * 256 + x) * 4 + 4));
out.drawn = { puts, paper: px(128, 100), border: px(128, 2), size: [picture.width, picture.height] };
out.savesAtBoot = saves.length;   // a new cartridge formats its save: reported once it settles
out.played = { buffers: played.length, gaps: played.slice(1).map((p, i) => p.at - (played[i].at + played[i].buffer.length / 44100)).filter((g) => Math.abs(g) > 1e-9).length };

played.length = 0;
press(1, "down");                   // a blip on the title
out.blip = played.reduce((sum, p) => sum + p.buffer.data[0].reduce((s, v) => s + Math.abs(v), 0), 0);

press(1, "start");
game.frames(45);                    // fonts
press(1, "select");
game.frames(45);                    // 2 PLAYERS (SIDE BY SIDE)
press(1, "a");
game.frames(45);
press(1, "a");                      // P1 draws (1,1)
press(2, "right");
press(2, "a");                      // P2 draws (2,1)
const before = saves.length;
game.frames(120);
out.savedAfterDrawing = saves.length > before;
const save = parseSave(saves[saves.length - 1]);
out.fonts = save.slots.map((s) => ({ name: s.name, crcOk: s.crcOk, A: Array.from(s.glyphs[33]) }));

// buttons only change on a change; releaseAll lets everything go
game.set(2, "a", true);
game.set(2, "a", true);
out.held = [...game.held[1]];
game.releaseAll();
out.released = game.held.map((h) => h.size);

// a save loads back in
const again = new Deluxe(rom.buffer.slice(rom.byteOffset, rom.byteOffset + rom.length), { sram: game.getSram(), run: false });
again.frames(120);
out.reloaded = parseSave(again.getSram()).slots[1].glyphs[33][1];
console.log(JSON.stringify(out));

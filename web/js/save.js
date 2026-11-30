// Type Designer Pocket save format and GB Studio's view of a font.
// A port of tools/tdpsave.py and tools/sav2font.py: keep all three (and src/save.h, src/gfx.c) in step.

export const MAGIC = "TDPF";
export const VERSION = 1;
export const HEADER_SIZE = 16;
export const SLOT_SIZE = 2060;
export const SLOT_STRIDE = 2064;
export const SLOT_COUNT = 3;
export const GLYPHS = 224;
export const FIRST_CODE = 32;
export const SAVE_SIZE = 8192;
export const AUTO = 0xff;
export const LINE_PX = 144; // GB Studio's 18-tile text width, also the game's type test
export const TEMPLATES = { 0: "Pocket Sans", 1: "Pocket Serif", 2: "Classic 8×8", 255: "no guide" };

// Colour (Type Designer Deluxe on the NES): see tools/tdpsave.py for the pool. A pixel is off, ink 1 (the
// shape), ink 2 (inside it) or ink 3 (outside it); the glyph rows stay the shape, a plane adds the colour bits.
export const POOL_OFFSET = 0x1840;
export const POOL_SIZE = 1984;
export const POOL_ENTRY = 11;
export const INK_AUTO = 0xff; // ink 1 only: the text's own colour
export const DEFAULT_INKS = [INK_AUTO, 0x16, 0x21];
// NES colour numbers as RGB: the common NTSC palette (FCEUX's default), as in tools/tdpsave.py
export const NES_RGB = `
7C7C7C 0000FC 0000BC 4428BC 940084 A80020 A81000 881400 503000 007800 006800 005800 004058 000000 000000 000000
BCBCBC 0078F8 0058F8 6844FC D800CC E40058 F83800 E45C10 AC7C00 00B800 00A800 00A844 008888 000000 000000 000000
F8F8F8 3CBCFC 6888FC 9878F8 F878F8 F85898 F87858 FCA044 F8B800 B8F818 58D854 58F898 00E8D8 787878 000000 000000
FCFCFC A4E4FC B8B8F8 D8B8F8 F8B8F8 F8A4C0 F0D0B0 FCE0A8 F8D878 D8F878 B8F8B8 B8F8D8 00FCFC F8D8F8 000000 000000
`.trim().split(/\s+/);

/** An ink's colour as "#RRGGBB", or null for INK_AUTO (the text colour). */
export const inkHex = (colour) => (colour === INK_AUTO ? null : `#${NES_RGB[colour & 63]}`);

// The character set. Codes 32-126 are ASCII and 160-255 are Latin-1, so GB Studio needs no mapping for them.
// 128-159 hold symbols, which GB Studio reaches through the font's "mapping". 127 isn't used.
export const EXTRA = "←→↑↓▲▼◀▶♥♦♣♠★♪●○‘’“”•…–—€™Œœ✓✗■□";
export const UNUSED = 127;

/** The Unicode character a code stands for, or null for 127. */
export function charOf(code) {
  if (code === UNUSED) return null;
  return code >= 128 && code < 160 ? EXTRA[code - 128] : String.fromCharCode(code);
}

/** The code for a character typed on the web page, or -1 if it isn't in the set. */
export function codeOf(ch) {
  const k = EXTRA.indexOf(ch);
  if (k >= 0) return 128 + k;
  const c = ch.charCodeAt(0);
  return (c >= 32 && c < 127) || (c >= 160 && c <= 255) ? c : -1;
}

/** GB Studio font JSON "mapping" for the symbols: {"←": 128, ...}. */
export const gbsMapping = () => Object.fromEntries([...EXTRA].map((ch, k) => [ch, 128 + k]));

/** The same letter in the other case, if it has one in this set (ASCII and Latin-1), else -1. */
export function otherCase(c) {
  if ((c >= 65 && c <= 90) || (c >= 192 && c <= 222 && c !== 215)) return c + 32;
  if ((c >= 97 && c <= 122) || (c >= 224 && c <= 254 && c !== 247)) return c - 32;
  return -1;
}

// CRC-16/CCITT-FALSE: poly 0x1021, init 0xFFFF, no reflection, no final xor
const CRC_TABLE = (() => {
  const t = new Uint16Array(256);
  for (let i = 0; i < 256; i++) {
    let c = i << 8;
    for (let b = 0; b < 8; b++) c = c & 0x8000 ? ((c << 1) ^ 0x1021) & 0xffff : (c << 1) & 0xffff;
    t[i] = c;
  }
  return t;
})();

export function crc16(bytes) {
  let crc = 0xffff;
  for (const b of bytes) crc = ((crc << 8) & 0xffff) ^ CRC_TABLE[((crc >> 8) ^ b) & 0xff];
  return crc;
}

export class NotASave extends Error {}

function u16(bytes, at) {
  return bytes[at] | (bytes[at + 1] << 8);
}

function parseSlot(raw) {
  const g0 = 266;
  const glyphs = [];
  for (let i = 0; i < GLYPHS; i++) glyphs.push(raw.slice(g0 + i * 8, g0 + i * 8 + 8));
  return {
    name: String.fromCharCode(...raw.slice(0, 12)).replace(/\s+$/, ""),
    templateId: raw[12],
    spaceWidth: raw[13],
    widths: raw.slice(42, g0),
    glyphs,
    crcOk: crc16(raw.subarray(0, SLOT_SIZE - 2)) === u16(raw, SLOT_SIZE - 2),
    planes: new Map(), // glyph index -> its colour plane (8 bytes), current ones only
    inks: [...DEFAULT_INKS],
  };
}

const checkOf = (rows) => {
  const c = crc16(rows);
  return (c >> 8) ^ (c & 0xff);
};

/** The colour pool, if there is one: each slot's inks and colour planes. Returns whether its checksum passed. */
function readPool(data, slots) {
  if (data.length < POOL_OFFSET + POOL_SIZE) return true;
  const pool = data.subarray(POOL_OFFSET, POOL_OFFSET + POOL_SIZE);
  if (String.fromCharCode(...pool.slice(0, 4)) !== "TDPC") return true;
  slots.forEach((slot, i) => (slot.inks = Array.from(pool.slice(6 + i * 3, 9 + i * 3))));
  const max = Math.floor((POOL_SIZE - 18) / POOL_ENTRY);
  for (let k = 0; k < Math.min(pool[5], max); k++) {
    const e = pool.subarray(16 + k * POOL_ENTRY, 16 + (k + 1) * POOL_ENTRY);
    const slot = slots[e[0]];
    if (!slot || e[1] >= GLYPHS || checkOf(slot.glyphs[e[1]]) !== e[2]) continue; // stale: the glyph changed
    slot.planes.set(e[1], e.slice(3, 11));
  }
  return crc16(pool.subarray(0, POOL_SIZE - 2)) === u16(pool, POOL_SIZE - 2);
}

/** Glyph i as 8 rows of inks: 0 off, 1 the shape, 2 inside it, 3 outside it. */
export function inkRows(slot, i) {
  const g = slot.glyphs[i], p = slot.planes?.get(i) || new Uint8Array(8); // (fonts from QR codes have no colour)
  return Array.from({ length: 8 }, (_, y) => Array.from({ length: 8 }, (_, x) => {
    const shape = (g[y] >> (7 - x)) & 1, extra = (p[y] >> (7 - x)) & 1;
    return shape ? (extra ? 2 : 1) : extra ? 3 : 0;
  }));
}

/** The font has colour: a colour glyph, or an ink 1 that isn't the text colour. */
export const hasColour = (slot) => (slot.planes?.size ?? 0) > 0 || (slot.inks?.[0] ?? INK_AUTO) !== INK_AUTO;
export const inksOf = (slot) => slot.inks ?? DEFAULT_INKS;

/** Parse a .sav / .ram image (Uint8Array). Throws NotASave if it isn't a Type Designer Pocket save. */
export function parseSave(data) {
  if (data.length < HEADER_SIZE + SLOT_COUNT * SLOT_STRIDE)
    throw new NotASave(`This file is ${data.length} bytes, too small to be a Type Designer Pocket save.`);
  if (String.fromCharCode(...data.slice(0, 4)) !== MAGIC)
    throw new NotASave("This isn't a Type Designer Pocket save, or the game hasn't been started with it yet.");
  if (data[4] !== VERSION) throw new NotASave(`Save version ${data[4]} isn't supported (expected ${VERSION}).`);
  const count = Math.min(data[5], SLOT_COUNT);
  const slots = [];
  for (let i = 0; i < count; i++) {
    const o = HEADER_SIZE + i * SLOT_STRIDE;
    slots.push(parseSlot(data.slice(o, o + SLOT_SIZE)));
  }
  return {
    slots,
    active: data[6] < count ? data[6] : 0,
    headerOk: crc16(data.subarray(0, 14)) === u16(data, 14),
    poolOk: readPool(data, slots),
  };
}

export const hasInk = (slot, i) => slot.glyphs[i].some((b) => b);

export function rows(slot, i) {
  return Array.from(slot.glyphs[i], (b) => Array.from({ length: 8 }, (_, x) => (b >> (7 - x)) & 1));
}

const countInk = (slot, from, to) => slot.glyphs.slice(from, to).filter((g) => g.some((b) => b)).length;
export const drawnCount = (slot) => countInk(slot, 0, 95);             // codes 32-126
export const drawnExtCount = (slot) => countInk(slot, 96, GLYPHS);    // codes 128-255

/** Glyph rows for a character code: its own drawing, else the other case of the same letter
 * (A-Z and the Latin-1 letters: é falls back to É and the other way round). */
export function tileFor(slot, code) {
  const i = code - FIRST_CODE;
  if (i < 0 || i >= GLYPHS) return { rows: null, override: AUTO, index: -1 };
  if (hasInk(slot, i)) return { rows: rows(slot, i), override: slot.widths[i], index: i };
  const other = otherCase(code) - FIRST_CODE;
  if (other >= 0 && hasInk(slot, other)) return { rows: rows(slot, other), override: slot.widths[other], index: other };
  return { rows: null, override: slot.widths[i], index: -1 };
}

/**
 * GB Studio placement for one glyph: the ink moved to start at column 1 (column 0 if it fills all 8) and the
 * width (ink plus a blank column each side, capped at 8). An undrawn glyph is blank and spaceWidth wide. A
 * fixed width (override != AUTO) replaces the computed one.
 */
export function exportTile(glyphRows, override = AUTO, spaceWidth = 4) {
  const out = Array.from({ length: 8 }, () => new Array(8).fill(0));
  let width = spaceWidth, dx = 0;
  const cols = glyphRows ? [0, 1, 2, 3, 4, 5, 6, 7].filter((x) => glyphRows.some((r) => r[x])) : [];
  if (cols.length) {
    const lo = cols[0], hi = cols[cols.length - 1];
    const inkW = hi - lo + 1;
    const left = inkW >= 8 ? 0 : 1;
    width = Math.min(8, left + inkW + 1);
    dx = left - lo; // (how far the drawing moves: colour layers move with it)
    for (let y = 0; y < 8; y++) for (let x = lo; x <= hi; x++) if (glyphRows[y][x]) out[y][left + x - lo] = 1;
  }
  if (override !== AUTO) width = Math.max(1, Math.min(8, override));
  return { ink: out, width, dx };
}

/** A character as GB Studio sets it. Characters outside the set get the space width, like undrawn ones. */
export function glyphFor(slot, ch) {
  const code = codeOf(ch);
  if (code < 0) return { ...exportTile(null, AUTO, slot.spaceWidth), drawn: false, index: -1 };
  const { rows: r, override, index } = tileFor(slot, code);
  return { ...exportTile(r, override, slot.spaceWidth), drawn: !!r, index };
}

/** Greedy word wrap at `width` px: break at the last space that fits; never start a line with spaces. */
export function layout(slot, text, width = LINE_PX, maxLines = Infinity) {
  const lines = [];
  let i = 0;
  while (i < text.length && lines.length < maxLines) {
    while (i < text.length && text[i] === " ") i++;
    if (i >= text.length) break;
    const start = i;
    let x = 0, brk = -1, j = i;
    for (; j < text.length; j++) {
      const w = glyphFor(slot, text[j]).width;
      if (x + w > width) break;
      if (text[j] === " ") brk = j;
      x += w;
    }
    if (j < text.length && brk > start) {
      lines.push(text.slice(start, brk));
      i = brk + 1;
    } else {
      lines.push(text.slice(start, Math.max(j, start + 1)));
      i = Math.max(j, start + 1);
    }
  }
  return lines;
}

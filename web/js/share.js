// SHARE: reading the game's QR codes back into a font. The format is described at the top of src/share.c.
//
// Each code is a link: https://aheathne.github.io/type-designer-pocket/f/#DIGITS. Every 4 digits are 13 bits;
// the bits are one part: [1, part << 4 | (count - 1), crc hi, crc lo, data...]. The parts' data, in order,
// make the payload, and the CRC-16 of the payload ties the parts of one font together.
import { crc16, GLYPHS, AUTO } from "./save.js";
import { TEMPLATE_GLYPHS } from "./templates.js";

export const PART_DATA = 152;   // data bytes in every part but the last (src/share.c PART_DATA)

export class ShareError extends Error {}

export function digitsToBytes(digits) {
  if (!/^\d+$/.test(digits) || digits.length % 4) throw new ShareError("This link isn't a whole code. Scan it again.");
  const out = [];
  let acc = 0, n = 0;
  for (let i = 0; i < digits.length; i += 4) {
    const v = Number(digits.slice(i, i + 4));
    if (v > 8191) throw new ShareError("This link isn't a whole code. Scan it again.");
    for (let b = 12; b >= 0; b--) {
      acc = (acc << 1) | ((v >> b) & 1);
      if (++n === 8) {
        out.push(acc);
        acc = 0;
        n = 0;
      }
    }
  }
  return Uint8Array.from(out);
}

/** One scanned code (the digits after #): { index, count, crc, data, digits }. */
export function readPart(digits) {
  const b = digitsToBytes(digits.replace(/^#/, ""));
  if (b.length < 5 || b[0] !== 1) throw new ShareError("This code is from a newer version of the game, or isn't a font.");
  return { index: b[1] >> 4, count: (b[1] & 15) + 1, crc: (b[2] << 8) | b[3], data: b.subarray(4), digits };
}

/** The payload, once every part is in: parts[i] is part i. */
export function joinParts(parts) {
  const count = parts.length;
  const out = new Uint8Array(PART_DATA * (count - 1) + parts[count - 1].data.length);
  parts.forEach((p, i) => out.set(i < count - 1 ? p.data.subarray(0, PART_DATA) : p.data, i * PART_DATA));
  return out;
}

/** Rebuild the font (the same shape as save.js's slots) from a payload. Throws ShareError if it's damaged. */
export function decodeFont(bytes, crc) {
  let p = 0;
  const damaged = () => new ShareError("The codes didn't add up to a whole font. Start again and scan each one.");
  const next = () => {
    if (p >= bytes.length) throw damaged();
    return bytes[p++];
  };
  if (next() !== 1) throw new ShareError("This font is from a newer version of the game.");
  const templateId = next();
  const spaceWidth = next();
  const nameLen = next();
  if (nameLen > 12) throw damaged();
  let name = "";
  for (let i = 0; i < nameLen; i++) name += String.fromCharCode(next());
  const bitmap = [];
  for (let i = 0; i < GLYPHS / 8; i++) bitmap.push(next());
  const inked = (i) => (bitmap[i >> 3] >> (i & 7)) & 1;
  // what each inked glyph is compared with: 0 for the font's own guide, or 1 and 3 bits
  // (0 nothing, 1-3 a guide font by template id + 1; +4 inverted)
  const own = templateId < TEMPLATE_GLYPHS.length ? templateId + 1 : 0;
  let acc = 0, bits = 0;
  const take = (n) => {
    while (bits < n) {
      acc = ((acc << 8) | next()) & 0xffff;
      bits += 8;
    }
    bits -= n;
    return (acc >> bits) & ((1 << n) - 1);
  };
  const refs = [];
  for (let i = 0; i < GLYPHS; i++) if (inked(i)) refs[i] = take(1) ? take(3) : own;
  const glyphs = [];
  for (let i = 0; i < GLYPHS; i++) {
    const g = new Uint8Array(8);
    if (inked(i)) {
      const base = refs[i] & 3 ? TEMPLATE_GLYPHS[(refs[i] & 3) - 1][i] : null;
      const inv = refs[i] & 4 ? 0xff : 0;
      const mask = next();
      for (let r = 0; r < 8; r++) g[r] = ((mask >> r) & 1 ? next() : 0) ^ (base ? base[r] : 0) ^ inv;
    }
    glyphs.push(g);
  }
  const widths = new Uint8Array(GLYPHS).fill(AUTO);
  for (let n = next(); n > 0; n--) {
    const i = next();
    const w = next();
    if (i >= GLYPHS) throw damaged();
    widths[i] = w;
  }
  if (crc16(bytes.subarray(0, p)) !== crc) throw damaged();
  return { name, templateId, spaceWidth, widths, glyphs, crcOk: true };
}

// Run by tests/test_share.py: reads SHARE (QR) links the way the website does and prints the font as JSON.
//   node tests/share_check.mjs URL...      (one URL per code, any order)
import { readPart, joinParts, decodeFont } from "../web/js/share.js";

const parts = [];
for (const url of process.argv.slice(2)) {
  const p = readPart(url.slice(url.indexOf("#") + 1));
  parts[p.index] = p;
}
const count = parts.find(Boolean).count;
const missing = Array.from({ length: count }, (_, i) => i).filter((i) => !parts[i]);
if (missing.length) throw new Error(`missing parts ${missing}`);
const slot = decodeFont(joinParts(parts), parts[0].crc);
console.log(JSON.stringify({
  count,
  crc: parts[0].crc,
  name: slot.name,
  templateId: slot.templateId,
  spaceWidth: slot.spaceWidth,
  widths: Array.from(slot.widths),
  glyphs: slot.glyphs.map((g) => Array.from(g)),
}));

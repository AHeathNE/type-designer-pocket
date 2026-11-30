// Run by tests/test_colour.py: a save with colour (from tools/tdpsave.py) through the website's JavaScript.
//   node tests/colour_check.mjs SAVE.sav
// Prints JSON: what save.js read, the previews' inks, and each slot's .otf (base64) for Python to take apart.
import { readFileSync } from "node:fs";
import { createRequire } from "node:module";
import { parseSave, inkRows, hasColour, glyphFor } from "../web/js/save.js";
import { buildOtf } from "../web/js/otf.js";

globalThis.opentype = createRequire(import.meta.url)("../web/vendor/opentype.min.js");

function area(commands) {
  let sum = 0, start = null, prev = null;
  for (const c of commands) {
    if (c.type === "M") start = prev = [c.x, c.y];
    else if (c.type === "L") { sum += prev[0] * c.y - c.x * prev[1]; prev = [c.x, c.y]; }
    else if (c.type === "Z") { sum += prev[0] * start[1] - start[0] * prev[1]; }
  }
  return Math.abs(sum / 2) / (125 * 125);
}

const save = parseSave(new Uint8Array(readFileSync(process.argv[2])));
const out = { poolOk: save.poolOk, slots: [] };
for (const slot of save.slots) {
  const otf = buildOtf(slot, slot.name || "Font");
  const font = opentype.parse(otf);   // opentype.js still reads it, colour tables and all
  out.slots.push({
    inks: slot.inks,
    planes: Object.fromEntries([...slot.planes].map(([i, p]) => [i, Array.from(p)])),
    colour: hasColour(slot),
    inkRowsA: inkRows(slot, 33),
    glyphA: (({ dx, index, width }) => ({ dx, index, width }))(glyphFor(slot, "A")),
    glyphAccent: glyphFor(slot, "á").index,   // undrawn: falls back to... nothing here (Á isn't drawn)
    glyphs: font.glyphs.length,
    names: Array.from({ length: font.glyphs.length }, (_, g) => font.glyphs.get(g).name),
    // each colour layer's outline area, in pixels (shoelace over its contours): must be its ink's pixel count
    areas: Object.fromEntries(Array.from({ length: font.glyphs.length }, (_, g) => font.glyphs.get(g))
      .filter((g) => g.name.includes(".ink")).map((g) => [g.name, area(g.path.commands)])),
    otf: Buffer.from(otf).toString("base64"),
  });
}
console.log(JSON.stringify(out));

// Pixel font -> OpenType (.otf), built with opentype.js (window.opentype, vendored).
// Every glyph uses the same placement and width as the GB Studio export, so text set with the .otf
// matches the game's type test. One pixel is 125 units: 8 px = 1000 units per em.
//
// A colour font (from Type Designer Deluxe: see save.js) also gets COLR and CPAL tables (version 0), which
// opentype.js 1.3 can't write, so they're added to its output here. Each colour glyph is drawn as layers:
// ink 3 (outside the shape) behind, then ink 1, then ink 2. An ink 1 left on AUTO uses the text's own colour.
// Apps without colour fonts see the plain shape, as in a font without colour.
import { FIRST_CODE, GLYPHS, tileFor, exportTile, charOf, inkRows, hasColour, inksOf, INK_AUTO, NES_RGB } from "./save.js";

const PX = 125;
const BASELINE_ROW = 7; // the baseline sits under row 6: rows 0-6 above it, row 7 descends

// Directions in screen space (y down), clockwise order: E, S, W, N.
const DIRS = [[1, 0], [0, 1], [-1, 0], [0, -1]];

/**
 * Outline the ink of an 8x8 tile as closed polygons, merging touching pixels. Edges run clockwise in
 * screen space (filled side on the right). Where two pixels touch only at a corner the tracer turns right,
 * so they stay separate shapes. Collinear points are dropped.
 */
export function traceInk(ink) {
  const on = (x, y) => x >= 0 && y >= 0 && x < 8 && y < 8 && ink[y][x] === 1;
  const edges = new Map(); // "x,y" -> list of {to, dir}
  const add = (x0, y0, x1, y1, dir) => {
    const k = `${x0},${y0}`;
    if (!edges.has(k)) edges.set(k, []);
    edges.get(k).push({ x: x1, y: y1, dir, used: false });
  };
  for (let y = 0; y < 8; y++)
    for (let x = 0; x < 8; x++) {
      if (!on(x, y)) continue;
      if (!on(x, y - 1)) add(x, y, x + 1, y, 0);
      if (!on(x + 1, y)) add(x + 1, y, x + 1, y + 1, 1);
      if (!on(x, y + 1)) add(x + 1, y + 1, x, y + 1, 2);
      if (!on(x - 1, y)) add(x, y + 1, x, y, 3);
    }
  const contours = [];
  for (const [key, list] of edges) {
    for (const first of list) {
      if (first.used) continue;
      const [sx, sy] = key.split(",").map(Number);
      const pts = [[sx, sy]];
      let e = first;
      for (;;) {
        e.used = true;
        const next = (edges.get(`${e.x},${e.y}`) || []).filter((n) => !n.used);
        if (e.x === sx && e.y === sy) break;
        pts.push([e.x, e.y]);
        if (!next.length) break;
        // prefer a right turn, then straight on, then left
        const rank = (n) => [1, 0, 3, 2].indexOf((n.dir - e.dir + 4) % 4);
        next.sort((a, b) => rank(a) - rank(b));
        e = next[0];
      }
      contours.push(dropCollinear(pts));
    }
  }
  return contours;
}

function dropCollinear(pts) {
  const out = [];
  for (let i = 0; i < pts.length; i++) {
    const a = pts[(i + pts.length - 1) % pts.length], b = pts[i], c = pts[(i + 1) % pts.length];
    if ((b[0] - a[0]) * (c[1] - b[1]) !== (b[1] - a[1]) * (c[0] - b[0])) out.push(b);
  }
  return out;
}

function glyphPath(ink, dx = 0) {
  const path = new opentype.Path();
  for (const pts of traceInk(ink)) {
    // screen (y down) -> font units (y up); the flip turns clockwise outlines counter-clockwise, as CFF wants
    pts.forEach(([x, y], i) => path[i ? "lineTo" : "moveTo"]((x + dx) * PX, (BASELINE_ROW - y) * PX));
    path.close();
  }
  return path;
}

const LAYER_ORDER = [3, 1, 2]; // back to front
const TEXT_COLOUR = 0xffff;    // COLR's palette index for the text's own colour

export function buildOtf(slot, name) {
  const glyphs = [new opentype.Glyph({ name: ".notdef", unicode: 0, advanceWidth: 4 * PX, path: new opentype.Path() })];
  const colour = hasColour(slot), inks = inksOf(slot);
  const layered = []; // [{ base glyph index, layers: [{ grid, dx, ink, name }] }]
  for (let code = FIRST_CODE; code < FIRST_CODE + GLYPHS; code++) {
    const ch = charOf(code);
    if (!ch) continue; // 127
    const { rows, override } = tileFor(slot, code);
    // undrawn: leave it out so apps fall back instead of showing a gap (the two spaces stay, blank)
    if (!rows && code !== 32 && code !== 160) continue;
    const { ink, width, dx } = exportTile(rows, override, slot.spaceWidth);
    const uni = ch.codePointAt(0); // ASCII and Latin-1 as they are; 128-159 are the symbols (see save.js)
    const glyphName = code === 32 ? "space" : `uni${uni.toString(16).toUpperCase().padStart(4, "0")}`;
    const index = tileFor(slot, code).index;
    // layers for a glyph with colour, or for every glyph when ink 1 has a colour of its own
    if (colour && rows && (inks[0] !== INK_AUTO || slot.planes?.has(index))) {
      const g = inkRows(slot, index);
      const layers = LAYER_ORDER.map((k) => ({ grid: g.map((r) => r.map((v) => (v === k ? 1 : 0))), dx, ink: k }))
        .filter((l) => l.grid.some((r) => r.some(Boolean)))
        .map((l) => ({ ...l, name: `${glyphName}.ink${l.ink}` }));
      layered.push({ base: glyphs.length, layers });
    }
    glyphs.push(new opentype.Glyph({ name: glyphName, unicode: uni, advanceWidth: width * PX, path: glyphPath(ink) }));
  }
  const records = layered.map(({ base, layers }) => ({
    base,
    layers: layers.map((l) => {
      glyphs.push(new opentype.Glyph({ name: l.name, advanceWidth: 0, path: glyphPath(l.grid, l.dx) }));
      const palette = l.ink === 1 && inks[0] === INK_AUTO ? TEXT_COLOUR : l.ink - 1;
      return { glyph: glyphs.length - 1, palette };
    }),
  }));
  const font = new opentype.Font({
    familyName: name,
    styleName: "Regular",
    unitsPerEm: 8 * PX,
    ascender: BASELINE_ROW * PX,
    descender: -(8 - BASELINE_ROW) * PX,
    designer: "Made in Type Designer Pocket",
    glyphs,
  });
  const otf = font.toArrayBuffer();
  return records.length ? addTables(otf, { COLR: colrTable(records), CPAL: cpalTable(inks) }) : otf;
}

// ---- colour tables (OpenType COLR and CPAL, version 0) ----

function colrTable(records) {
  const layers = records.reduce((n, r) => n + r.layers.length, 0);
  const out = new DataView(new ArrayBuffer(14 + 6 * records.length + 4 * layers));
  out.setUint16(0, 0);                            // version
  out.setUint16(2, records.length);               // base glyph records, sorted by glyph id
  out.setUint32(4, 14);
  out.setUint32(8, 14 + 6 * records.length);      // layer records
  out.setUint16(12, layers);
  let first = 0;
  records.forEach((r, i) => {
    out.setUint16(14 + 6 * i, r.base);
    out.setUint16(16 + 6 * i, first);
    out.setUint16(18 + 6 * i, r.layers.length);
    r.layers.forEach((l, k) => {
      const o = 14 + 6 * records.length + 4 * (first + k);
      out.setUint16(o, l.glyph);
      out.setUint16(o + 2, l.palette);
    });
    first += r.layers.length;
  });
  return new Uint8Array(out.buffer);
}

function cpalTable(inks) {
  const out = new DataView(new ArrayBuffer(14 + 4 * 3));
  out.setUint16(0, 0);    // version
  out.setUint16(2, 3);    // entries per palette: inks 1-3
  out.setUint16(4, 1);    // palettes
  out.setUint16(6, 3);    // colour records
  out.setUint32(8, 14);   // where they start
  out.setUint16(12, 0);   // palette 0's first record
  inks.forEach((c, k) => {
    const rgb = c === INK_AUTO ? 0 : parseInt(NES_RGB[c & 63], 16);
    out.setUint8(14 + 4 * k, rgb & 0xff);              // blue, green, red, alpha
    out.setUint8(15 + 4 * k, (rgb >> 8) & 0xff);
    out.setUint8(16 + 4 * k, rgb >> 16);
    out.setUint8(17 + 4 * k, 0xff);
  });
  return new Uint8Array(out.buffer);
}

function checksum(bytes, at, length) {
  const view = new DataView(bytes.buffer, bytes.byteOffset);
  let sum = 0;
  for (let i = 0; i < length; i += 4) {
    let word = 0;
    for (let k = 0; k < 4; k++) word = (word << 8) | (i + k < length ? bytes[at + i + k] : 0);
    sum = (sum + (word >>> 0)) >>> 0;
  }
  return sum;
}

/** The font file with more tables: the table directory is rebuilt (sorted by tag), every table's checksum
 * set, and head's checkSumAdjustment worked out again. */
export function addTables(buffer, extra) {
  const src = new DataView(buffer), bytes = new Uint8Array(buffer);
  const tables = [];
  for (let i = 0; i < src.getUint16(4); i++) {
    const o = 12 + 16 * i;
    tables.push({ tag: String.fromCharCode(...bytes.slice(o, o + 4)),
                  data: bytes.slice(src.getUint32(o + 8), src.getUint32(o + 8) + src.getUint32(o + 12)) });
  }
  for (const [tag, data] of Object.entries(extra)) tables.push({ tag, data });
  tables.sort((a, b) => (a.tag < b.tag ? -1 : a.tag > b.tag ? 1 : 0));
  const n = tables.length, pad = (len) => (len + 3) & ~3;
  const size = 12 + 16 * n + tables.reduce((t, x) => t + pad(x.data.length), 0);
  const out = new Uint8Array(size), dv = new DataView(out.buffer);
  const pow = 2 ** Math.floor(Math.log2(n));
  dv.setUint32(0, src.getUint32(0));   // the sfnt version ('OTTO')
  dv.setUint16(4, n);
  dv.setUint16(6, 16 * pow);
  dv.setUint16(8, Math.log2(pow));
  dv.setUint16(10, 16 * n - 16 * pow);
  let at = 12 + 16 * n, head = -1;
  tables.forEach((t, i) => {
    const o = 12 + 16 * i;
    for (let k = 0; k < 4; k++) out[o + k] = t.tag.charCodeAt(k);
    out.set(t.data, at);
    if (t.tag === "head") {
      head = at;
      dv.setUint32(at + 8, 0);   // checkSumAdjustment: 0 while the checksums are worked out
    }
    dv.setUint32(o + 4, checksum(out, at, t.data.length));
    dv.setUint32(o + 8, at);
    dv.setUint32(o + 12, t.data.length);
    at += pad(t.data.length);
  });
  dv.setUint32(head + 8, (0xb1b0afba - checksum(out, 0, size)) >>> 0);
  return out.buffer;
}

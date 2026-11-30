// Run by tests/test_deluxe.py: play Type Designer Deluxe headless and print what happened as JSON.
//   node tests/deluxe_check.mjs ROM SHOTS_DIR
import { Cart } from "./nes_game.mjs";

const [rom, shots] = process.argv.slice(2);
const out = {};
const CELL = (c, x, y) => c.tile(8 + 2 * x, 6 + 2 * y) - 224;   // canvas state: 0 off, 4 guide, 8 ink

let c = new Cart(rom);
// the palette of named 16x16 areas: [x, y] in areas
const AREAS = { title: [5, 1], stripRef: [0, 2], stripGlyph: [1, 2], stripRef2: [2, 7], stripGlyph2: [3, 7],
                canvas: [4, 3], canvasEnd: [11, 10], tick: [3, 4], panelRef: [12, 3], preview: [12, 4],
                width: [13, 4], hint: [4, 11], message: [4, 13], belowStrip: [0, 14] };
const areas = (c) => Object.fromEntries(Object.entries(AREAS).map(([k, [x, y]]) => [k, c.attr(x, y)]));
out.fresh = { title: c.text(2), name: c.text(3), header: c.text(6), hints: [23, 24, 25].map((y) => c.text(y).slice(8)),   // (the strip shares the rows)
              strip: c.text(5), guideCell: CELL(c, 2, 1), inkCell: CELL(c, 1, 1), areas: areas(c),
              palettes: c.palettes() };
c.png(`${shots}/deluxe-fresh.png`);

c.press("a");                       // ink at (1,1)
c.press("right");
c.press("a");                       // and (2,1)
out.drawn = { cells: [CELL(c, 1, 1), CELL(c, 2, 1)], width: c.text(8) };
c.combo("select", "right");         // next glyph: B (A is committed to the save)
out.next = c.text(6);
c.press("down");
c.press("a");                       // B: ink at (2,2)
c.press("start");                   // save
out.saved = c.text(27);
out.hintRow = c.text(25).slice(8);
c.png(`${shots}/deluxe-drawn.png`);
c.combo("select", "left");          // back to A: what was committed
out.back = { header: c.text(6), cells: [CELL(c, 1, 1), CELL(c, 2, 1)] };
c.combo("select", "a");             // colours: GREY -> GREEN
out.green = { message: c.text(27).slice(8), paper: c.palettes()[0], guideCell: CELL(c, 3, 1) };   // (A row 1 is ..###...; 1 and 2 are inked)
c.combo("select", "a");
c.combo("select", "a");             // -> PAPER -> NIGHT
out.night = { message: c.text(27).slice(8), palettes: c.palettes(), areas: areas(c) };
c.png(`${shots}/deluxe-night.png`);
const sram = c.sram();

c = new Cart(rom, sram);            // power off and on
out.reboot = { header: c.text(6), cells: [CELL(c, 1, 1), CELL(c, 2, 1)], name: c.text(3), paper: c.palettes()[0] };
for (let i = 0; i < 3; i++) c.combo("select", "a");   // NIGHT -> BLUEPRINT -> CANDY -> back round to GREY
out.wrapped = { message: c.text(27).slice(8), paper: c.palettes()[0], accent: c.palettes()[11] };
out.sram = Buffer.from(sram).toString("base64");
console.log(JSON.stringify(out));

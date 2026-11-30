// Run by tests/test_deluxe.py: play Type Designer Deluxe headless and print what happened as JSON.
//   node tests/deluxe_check.mjs ROM SHOTS_DIR
import { Cart } from "./nes_game.mjs";

const [rom, shots] = process.argv.slice(2);
const out = {};
const CELL = (c, x, y) => c.tile(8 + 2 * x, 6 + 2 * y) - 224;   // canvas state: 0 off, 4 guide, 13/17/21 inks 1-3
const MSG = (c) => c.text(27).slice(8);                         // the editor's message line
const HINTS = (c) => [23, 24, 25].map((y) => c.text(y).slice(8));   // (the strip shares the rows)
const MENU = (c, i) => c.text(10 + i).slice(24);                // menu item i, with its > column
const CATTR = (c, x, y) => c.attr(4 + x, 3 + y);                    // a canvas cell's palette
const OAM_X = (c, n) => c.nes.ppu.spriteMem[n * 4 + 3];
// the palette of named 16x16 areas: [x, y] in areas
const AREAS = { title: [5, 1], stripRef: [0, 2], stripGlyph: [1, 2], stripRef2: [2, 7], stripGlyph2: [3, 7],
                canvas: [4, 3], canvasEnd: [11, 10], tick: [3, 4], panelRef: [12, 3], preview: [12, 4],
                width: [13, 4], menu: [13, 7], hint: [4, 11], message: [4, 13], belowStrip: [0, 14] };
const areas = (c) => Object.fromEntries(Object.entries(AREAS).map(([k, [x, y]]) => [k, c.attr(x, y)]));
// the editor's START menu: open it, move down to item i, choose it
const menu = (c, i) => {
  c.press("start");
  for (let k = 0; k < i; k++) c.press("down");
  c.press("a");
};
const [M_UNDO, M_COPY, M_PASTE, M_FLIPH, M_FLIPV, M_NUDGE, M_WIDTH, M_CLEAR, M_FROM, M_GUIDE, M_INKS, M_FONTS] =
  [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11];

// ---- title ----
let c = new Cart(rom);
out.title = { name: c.text(15), start: c.text(18), sound: c.text(21), colors: c.text(22), hint: c.text(25),
              areas: { letters: c.attr(4, 3), name: c.attr(5, 7), settings: c.attr(5, 10), hint: c.attr(3, 12) } };
c.png(`${shots}/deluxe-title.png`);
c.press("down");
c.press("right");                   // COLORS: GREY -> GREEN
out.titleGreen = { colors: c.text(22), paper: c.palettes()[0] };
c.press("left");                    // and back
out.titleGrey = c.text(22);
c.press("up");
c.press("right");                   // SOUND off
out.soundOff = { text: c.text(21), mute: c.sram()[8] };
c.press("a");                       // on again
out.soundOn = { text: c.text(21), mute: c.sram()[8] };

// ---- fonts ----
c.go("start");
out.fonts = { slot1: c.text(6), guide1: c.text(7), slot2: c.text(12), hints: [c.text(25), c.text(26)],
              az: c.attr(2, 4), name: c.attr(5, 1) };
c.png(`${shots}/deluxe-fonts.png`);
c.go("a");

// ---- editor: drawing ----
out.fresh = { title: c.text(2), name: c.text(3), header: c.text(6), hints: HINTS(c), strip: c.text(5),
              guideCell: CELL(c, 2, 1), inkCell: CELL(c, 1, 1), areas: areas(c), palettes: c.palettes(),
              menu: Array.from({ length: 12 }, (_, i) => MENU(c, i)) };
c.png(`${shots}/deluxe-fresh.png`);
c.press("a");                       // ink at (1,1)
c.press("right");
c.press("a");                       // and (2,1)
out.drawn = { cells: [CELL(c, 1, 1), CELL(c, 2, 1)], width: c.text(8) };
c.combo("select", "right");         // next glyph: B (A was saved as the stroke ended)
out.next = c.text(6);
c.press("down");
c.press("a");                       // B: ink at (2,2)

// ---- editor: the menu ----
c.press("start");
out.menuOpen = { hints: HINTS(c), first: MENU(c, 0) };
c.press("down");
out.menuDown = { hints: HINTS(c), second: MENU(c, 1) };
c.press("b");                       // closed
out.menuClosed = { hints: HINTS(c), first: MENU(c, 0) };
menu(c, M_COPY);
out.copied = MSG(c);
c.combo("select", "right");         // C
out.fromLabel = MENU(c, M_FROM);
menu(c, M_PASTE);
out.pasted = { msg: MSG(c), cell: CELL(c, 2, 2) };
menu(c, M_FLIPH);
out.flipH = [CELL(c, 2, 2), CELL(c, 5, 2)];
menu(c, M_FLIPV);
out.flipV = [CELL(c, 5, 2), CELL(c, 5, 5)];
c.combo("select", "b");             // undo the flip
out.undone = { msg: MSG(c), cells: [CELL(c, 5, 2), CELL(c, 5, 5)] };
menu(c, M_NUDGE);
out.nudgeHint = HINTS(c)[0];
c.press("left");
c.press("a");
out.nudged = { cells: [CELL(c, 4, 2), CELL(c, 5, 2)], hint: HINTS(c)[0] };
menu(c, M_CLEAR);
out.cleared = { msg: MSG(c), cell: CELL(c, 4, 2) };
menu(c, M_UNDO);
out.menuUndo = { msg: MSG(c), cell: CELL(c, 4, 2) };
menu(c, M_WIDTH);
out.widthAuto = { width: c.text(8).slice(27), hint: HINTS(c)[0], marks: [OAM_X(c, 8), OAM_X(c, 16)] };
c.press("right");
out.widthSet = { width: c.text(8).slice(27), marks: [OAM_X(c, 8), OAM_X(c, 16)] };
c.png(`${shots}/deluxe-width.png`);
c.press("a");
out.widthDone = { hint: HINTS(c)[0], marks: c.nes.ppu.spriteMem[8 * 4] };
menu(c, M_FROM);
out.fromFail = MSG(c);              // C starts from O, which isn't drawn
c.press("start");
for (let k = 0; k < M_GUIDE; k++) c.press("down");
out.guideBefore = HINTS(c)[1];
c.press("a", { after: 30 });        // (the canvas and strip redraw for the new guide)
out.guideAfter = { hint: HINTS(c)[1], open: MENU(c, M_GUIDE) };
c.press("b");

// ---- editor: colour themes ----
c.combo("select", "a");             // GREY -> GREEN
out.green = { message: MSG(c), paper: c.palettes()[0] };
c.combo("select", "a");
c.combo("select", "a");             // -> PAPER -> NIGHT
out.night = { message: MSG(c), palettes: c.palettes(), areas: areas(c) };
c.png(`${shots}/deluxe-night.png`);
c.combo("select", "left");
c.combo("select", "left");          // back to A
out.back = { header: c.text(6), cells: [CELL(c, 1, 1), CELL(c, 2, 1)] };

// ---- fonts again, and a new font ----
menu(c, M_FONTS);
c.frames(45);
out.fonts2 = { slot1: c.text(6), guide1: c.text(7) };
c.press("down");
c.go("start");                      // a new font in slot 2
out.newFont = { title: c.text(2), guide: c.text(5), start: c.text(7), hint: c.text(25), preview: c.attr(1, 5) };
c.press("down");
c.press("right");                   // START: COPY IT
out.copyIt = c.text(7);
c.png(`${shots}/deluxe-new.png`);
c.go("a");                          // (copying 224 glyphs, then the editor)
c.frames(20);
out.newEditor = { name: c.text(3), header: c.text(6) };
c.combo("select", "right");
c.combo("select", "right");         // C
menu(c, M_FROM);
out.fromOk = { msg: MSG(c), header: c.text(6) };
menu(c, M_FONTS);
c.frames(45);
c.go("start");                      // slot 2 again: it has a font now, so it asks first
c.press("a");
out.confirm = c.text(25).slice(4);
c.press("b");
out.unconfirmed = c.text(25).slice(4);
c.go("b");
out.backToFonts = c.text(26);
const sram = c.sram();

// ---- power off and on ----
c = new Cart(rom, sram);
out.reboot = { title: c.text(15), paper: c.palettes()[0] };
c.go("start");
c.press("up");                      // slot 1 (the cursor starts on the active slot, 2)
c.go("a");
out.reboot.name = c.text(3);
out.reboot.header = c.text(6);
out.reboot.cells = [CELL(c, 1, 1), CELL(c, 2, 1)];
for (let i = 0; i < 3; i++) c.combo("select", "a");   // NIGHT -> BLUEPRINT -> CANDY -> back round to GREY
out.wrapped = { message: MSG(c), paper: c.palettes()[0], accent: c.palettes()[11] };
out.sram = Buffer.from(sram).toString("base64");

// ---- two players ----
c = new Cart(rom);
const p2 = (b, opts = {}) => c.press(b, { pad: 2, ...opts });
const DCELL = (p, x, y) => c.tile([4, 20][p] + x, 8 + y) - 224;   // a split-screen cell: 0 off, 4 guide, 8 ink
const OAM_Y = (n) => c.nes.ppu.spriteMem[n * 4];
c.go("start");
c.go("select");
out.two = { rows: [2, 5, 6, 9, 11, 13, 15, 17, 23, 24].map((y) => c.text(y)), title: c.attr(5, 1) };
c.png(`${shots}/deluxe-2p.png`);

// SIDE BY SIDE
c.go("a");
out.side = { title: c.text(2), names: c.text(4), glyphs: c.text(6), hints: [23, 24, 25].map((y) => c.text(y)),
             canvases: [c.attr(3, 5), c.attr(11, 5)], cursors: [OAM_Y(30), OAM_Y(31)] };
c.press("a");                       // P1: A (1,1)
p2("right");
p2("a");                            // P2: their A (2,1)
c.combo("select", "right", { pad: 2 });   // P2 on to B; P1 stays on A
p2("a");                            // P2: B (2,1)
out.sideDrawn = { glyphs: c.text(6), p1: [DCELL(0, 1, 1)], p2: [DCELL(1, 2, 1)] };
c.png(`${shots}/deluxe-side.png`);
c.combo("select", "b");             // P1 undoes
out.sideUndo = DCELL(0, 1, 1);
c.press("a");                       // and draws it again
c.go("start");                      // P1: back
out.sideBack = c.text(2);

// HEAD TO HEAD: 5 rounds of 5 seconds
c.press("right");                   // MODE: HEAD TO HEAD
for (let i = 0; i < 4; i++) c.press("down");   // P1 FONT, P2 FONT, LETTERS, ROUNDS
c.press("left");                    // 10 -> 5
c.press("down");
for (let i = 0; i < 3; i++) c.press("left");   // TIME 15 -> 10 -> 7 -> 5
out.headSettings = [5, 6, 13, 15, 17].map((y) => c.text(y));
c.go("a");
out.countdown = c.text(14).slice(13);
c.frames(170);                      // 3, 2, 1, GO
out.head1 = { round: c.text(10).slice(13, 18), status: c.text(19), cursors: [OAM_Y(30), OAM_Y(31)],
              letter: c.tile(15, 12), blank: DCELL(0, 1, 1), bar: c.tile(4, 21) };
c.press("a");                       // P1 draws (1,1)
c.press("start");                   // and is done first: a star
p2("start");                        // P2 can't be done with nothing drawn
out.head1Empty = c.text(27).slice(2);
p2("a");
p2("start");                        // done second: next round
c.frames(10);
out.head2 = { round: c.text(10).slice(13, 18), status: c.text(19), blank: DCELL(0, 1, 1) };
c.press("a");                       // P1 draws, then the clock runs out
c.frames(5 * 60 + 10);
out.head3 = { round: c.text(10).slice(13, 18) };
c.combo("select", "start");         // P1 stops: the results so far
c.frames(45);
out.headResults = { rows: [2, 4, 5, 8].map((y) => c.text(y)), glyphs: c.attr(1, 4), hint: c.text(25) };
c.png(`${shots}/deluxe-head-results.png`);
c.go("a");                          // PLAY AGAIN: new letters, a new countdown
out.again = { round: c.text(10).slice(13, 18), countdown: c.text(14).slice(13).trim(), status: c.text(19) };
c.frames(170);                      // (the countdown takes no buttons)
c.combo("select", "start");
c.frames(45);
c.go("b");

// RELAY: the same 5 rounds and 5 seconds, A-Z in order
for (let i = 0; i < 5; i++) c.press("up");     // back up to MODE (TIME, ROUNDS, LETTERS, P2, P1)
for (let i = 0; i < 3; i++) c.press("left");   // HEAD -> SIDE -> TOGETHER -> RELAY
out.relaySettings = [5, 6, 11].map((y) => c.text(y));
c.go("a");
c.frames(170);
out.relay1 = { status: c.text(19), cursors: [OAM_Y(30), OAM_Y(31)] };
p2("a");                            // not P2's turn: nothing
out.relay1P2 = DCELL(1, 1, 1);
c.press("a");
c.press("start");                   // P1: A (1,1), and hands over
c.frames(10);
out.relay2 = { glyphs: c.text(6), status: c.text(19), cursors: [OAM_Y(30), OAM_Y(31)], waiting: DCELL(0, 1, 1) };
c.png(`${shots}/deluxe-relay.png`);
p2("down");
p2("a");
p2("start");                        // P2: B (1,2)
c.frames(10);
out.relay3 = c.text(6);
c.combo("select", "start");         // stop
c.frames(45);
out.relayResults = [2, 4, 8].map((y) => c.text(y));
c.go("b");

// TOGETHER: the editor, with player 2's cursor
c.press("right");                   // RELAY -> TOGETHER
c.go("a");
out.together = { header: c.text(6), p2: OAM_Y(24) };
p2("left");
p2("left");
p2("a");                            // P2 (their cursor starts at (6,6)): (4,6)
c.press("down");
c.press("a");                       // P1: (1,2)
out.togetherCells = [CELL(c, 4, 6), CELL(c, 1, 2)];
c.png(`${shots}/deluxe-together.png`);
p2("start");                        // P2 leaves
out.p2Leaves = { msg: MSG(c), sprite: OAM_Y(24) };
p2("start");                        // and comes back
out.p2Joins = { msg: MSG(c), sprite: OAM_Y(24) };
p2("down");
p2("a");                            // P2: (4,7)
c.combo("select", "b", { pad: 2 });   // and undoes it
out.p2Undo = { cell: CELL(c, 4, 7), kept: CELL(c, 4, 6), msg: MSG(c) };
menu(c, M_FONTS);
c.frames(45);
out.twoSram = Buffer.from(c.sram()).toString("base64");

// ---- colour ----
c = new Cart(rom);
c.go("start");
c.go("a");                          // FONT 1, A
c.press("a");                       // ink 1 at (1,1)
c.press("right");
c.combo("select", "down");          // ink 2
out.ink2 = { msg: MSG(c), cursor: c.palettes()[16 + 3] };
c.press("a");                       // (2,1)
c.combo("select", "down");          // ink 3
out.ink3Cursor = c.palettes()[16 + 3];
c.press("down");
c.press("a");                       // (2,2)
c.press("left");
c.press("a");                       // (1,2)
out.inked = { cells: [CELL(c, 1, 1), CELL(c, 2, 1), CELL(c, 2, 2), CELL(c, 1, 2)],
              attrs: [CATTR(c, 1, 1), CATTR(c, 2, 2), CATTR(c, 0, 0)], fontPal: c.palettes().slice(12, 16),
              strip: [c.attr(1, 10), c.attr(1, 11)] };   // @ (undrawn, row 21) in the canvas palette, A (row 23) the font's
c.press("a");                       // A on ink 3 again: rubbed out
out.toggled = CELL(c, 1, 2);
c.press("a");                       // and back
c.png(`${shots}/deluxe-colour.png`);
menu(c, M_INKS);
out.inks = { lines: [23, 24, 25].map((y) => c.text(y).slice(8)), msg: MSG(c), swatch: c.attr(8, 11) };
c.press("right");                   // ink 3: $21 -> $31
out.inkChanged = { line: c.text(25).slice(8), fontPal: c.palettes()[15], cursor: c.palettes()[19] };
c.press("up");
c.press("up");                      // ink 1
c.press("left");                    // AUTO -> round to the last colour, $3C
out.ink1Changed = { line: c.text(23).slice(8), fontPal: c.palettes()[13] };
c.press("right");                   // back to AUTO
c.press("a");
out.inksClosed = { hint: HINTS(c)[0], swatch: c.attr(8, 11) };
menu(c, M_FLIPH);
out.flipped = [CELL(c, 6, 1), CELL(c, 5, 1), CELL(c, 5, 2)];   // (1,1) -> (6,1), (2,1) ink 2 -> (5,1), (2,2) ink 3 -> (5,2)
c.combo("select", "b");             // undo
out.unflipped = [CELL(c, 1, 1), CELL(c, 2, 1), CELL(c, 2, 2)];
menu(c, M_COPY);
c.combo("select", "right");         // B
menu(c, M_PASTE);
out.pastedColour = [CELL(c, 2, 1), CELL(c, 1, 2)];
c.frames(30);
out.poolAfterPaste = c.sram()[0x1845];
menu(c, M_CLEAR);
c.frames(30);
out.poolAfterClear = c.sram()[0x1845];
c.combo("select", "left");          // A again
out.colourBack = [CELL(c, 2, 1), CELL(c, 2, 2)];
menu(c, M_FONTS);
c.frames(45);
out.colourSram = Buffer.from(c.sram()).toString("base64");
// SIDE BY SIDE draws on A in ink 1, and keeps its colour
c.go("select");
c.go("a");
for (let i = 0; i < 2; i++) c.press("right");
for (let i = 0; i < 2; i++) c.press("down");
c.press("a");                       // P1: (3,3)
out.sideShows = c.tile(4 + 2, 8 + 1) - 224;   // A's ink 2 pixel shows as ink
c.go("start");
c.frames(30);
out.sideSram = Buffer.from(c.sram()).toString("base64");
// a new font in slot 1 forgets its colour
c.go("b");                          // fonts
c.go("start");                      // NEW FONT (slot 1)
c.press("a");                       // it has a font: ERASE?
c.go("a");                          // yes
c.frames(20);
menu(c, M_FONTS);
c.frames(45);
out.newSram = Buffer.from(c.sram()).toString("base64");

// ---- sound ----
c = new Cart(rom, null, { sound: true });
c.energy = 0;
c.frames(20);
out.sound = { idle: c.energy };
c.energy = 0;
c.press("down");                    // a menu move on the title: a blip
c.frames(10);
out.sound.move = c.energy;
c.press("up");
c.press("right");                   // SOUND off
c.frames(30);
c.energy = 0;
c.press("down");
c.frames(10);
out.sound.muted = c.energy;

console.log(JSON.stringify(out));

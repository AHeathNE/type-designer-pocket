# Type Designer Deluxe (NES)

The NES version of Type Designer Pocket: a bigger screen (the glyphs down the side, the drawing in the middle)
and two players. It shares the save format, so the website and `tools/sav2font.py` read its saves unchanged.

Status: **D4, colour fonts.** A title screen (sound and colours), the fonts screen (three save slots, each
with its A-Z shown), a new-font screen (a guide, empty or a copy of it), the editor with the Game Boy game's
whole START menu and three inks to draw with, and four ways to play with two controllers. `tests/test_deluxe.py` plays all of it headless
in jsnes and reads the save back with `tools/tdpsave.py`. The feasibility spike that came first is in `spike/`.

| Screen | Does |
| --- | --- |
| Title | Up/Down choose SOUND or COLORS, Left/Right (or A) change it; START goes on |
| Fonts | Up/Down choose a slot; A opens it, START makes a new font in it, SELECT goes to 2 PLAYERS, B back to the title |
| New font | GUIDE: Pocket Sans, Pocket Serif, Classic 8x8 or none; START: empty (trace over the guide) or a copy of it. A creates (asking first if the slot has a font), B cancels |

| Editor | Does |
| --- | --- |
| D-pad | Move the cursor (hold to repeat) |
| A | Paint with the chosen ink (A on a pixel already in that ink rubs it out; hold and move to keep painting) |
| B | Erase (hold and move to keep erasing) |
| SELECT (tap) | Guide on/off |
| SELECT + Left/Right | Previous / next glyph (codes 32-126, then 128-255) |
| SELECT + Up/Down | Choose the ink: 1, 2 or 3. The cursor takes its colour |
| SELECT + B | Undo |
| SELECT + A | Next colour theme |
| START | The menu, down the right-hand side: UNDO (8 steps per glyph, a stroke at a time), COPY, PASTE, FLIP H, FLIP V, NUDGE (the d-pad moves the glyph, A when done), WIDTH (Left/Right a fixed GB Studio width, B automatic; dashed lines show where the glyph starts and where the next one begins, and a fixed width shows as `W5*`), CLEAR, FROM (start from a related glyph, shown beside it, as in the Game Boy game: `src/from.h` is shared), GUIDE (cycle the guide font), INKS (each ink's colour: Up/Down an ink, Left/Right its colour, A done) and FONTS. The hint lines say what the chosen item does. The tools carry the colour along |

Everything is saved as you go: a stroke when A and B are both up, a tool when it's done. Sound is the Game
Boy game's effects on the NES's pulse and noise channels (`src/sound.c`).

## Two players

SELECT on the fonts screen opens **2 PLAYERS**: Up/Down choose a setting, Left/Right change it, A plays. A
setting the mode doesn't use shows `-`. Each player has their own colour (the theme's two cursor colours).

| Mode | How it plays |
| --- | --- |
| TOGETHER | The editor, with player 2's cursor on the same glyph. P2: d-pad, A paint, B erase, SELECT + B undo, START leaves (and joins again: P2 can also join any time in the editor with START). P1 keeps the menu and the glyph choice |
| SIDE BY SIDE | Two canvases, each player on their own font (P1 FONT, P2 FONT) and their own glyph, as long as they like. Each: SELECT + Left/Right another glyph, SELECT + B undo, SELECT tap guide. P1's START goes back |
| HEAD TO HEAD | Both draw the same letter against one clock: LETTERS (A-Z, a-z, 0-9, both cases) shuffled, ROUNDS (5, 10, 20, 26), TIME (5-60 seconds). 3-2-1-GO, then each glyph starts blank with the guide off (SELECT shows it). START says you're done: done first, with ink, earns a star. A round ends when both are done or the clock runs out. The results show both players' glyphs for each letter, the stars and who won |
| RELAY | One font, the players take turns a glyph each against the clock, through the letters in order. Only the one whose turn it is has a cursor; START hands over early, and the waiting side shows the glyph just drawn. The results show each glyph and who drew it |

In the timed modes a glyph is saved at the end of its round if it has ink, and left as it was if not. P1's
SELECT + START stops the game and shows the results so far; from the results A plays again (new letters) and
B goes back to 2 PLAYERS. The code is `src/twop.c` (the settings) and `src/duo.c` (the split screen and the
results), each canvas a tile per pixel, the mode, round and letter between them and the clock bar below.

**Colour (D1):** the screen uses all four of the NES's background palettes: one for text, one for your drawing
(the canvas, the glyphs in the strip and the actual-size preview, each font's A-Z), one for the title and
messages and one for the hints. Six themes, picked on the title screen or with SELECT + A, and kept in the
save: GREY, GREEN, PAPER, NIGHT (the Game Boy Color themes' names, in NES colours), BLUEPRINT and CANDY. Each
also colours the cursor, and has a second cursor colour ready for player 2.

## Colour fonts

A pixel is off or one of three inks:

| Ink | What it is | Default colour |
| --- | --- | --- |
| 1 | The shape: what the plain font has | AUTO: the theme's ink on screen, the text's own colour in an exported font |
| 2 | A second colour inside the shape (an inline, a highlight) | `$16` red |
| 3 | Outside the shape (a shadow, an outline): not part of the plain font | `$21` sky blue |

Each font has its own three colours, chosen from the NES's colours with INKS. On the canvas an inked cell is
drawn in the font's palette (in the editor palette 3 holds the font's inks, so the hint lines go in the text
colour); the strip and the actual-size preview show the glyphs in colour too. The fonts screen and the split
screen show the shape in one colour, and the split screen paints in ink 1 but keeps a glyph's colour.

**In the save** (`src/save.h`, `tools/tdpsave.py`): a font's glyph rows stay the shape (inks 1 and 2), so the
Game Boy game, the GB Studio export and everything else that reads the one-bit font see what they always did.
A glyph with colour adds a plane, one bit per pixel, set for inks 2 and 3. Planes are kept in a pool in the
save's spare 1,984 bytes (from `$7840`), only for the glyphs that use colour: 178 glyphs across the three
fonts (COLOR STORE FULL says when it's full; the shape is saved anyway). Each entry keeps a check of the shape
it was drawn on: if the Game Boy game changes that glyph, the colour is stale and ignored rather than wrong. A
new font forgets its slot's colour. The pool is sealed with a CRC-16 a piece at a time, like the slots.

**On the website** a colour font's cards show it in colour, and its `.otf` is a colour font (COLR and CPAL
tables, version 0): ink 3 drawn behind, then ink 1, then ink 2; ink 1 on AUTO follows the text colour. Apps
without colour fonts draw the plain shape. NES colour numbers become RGB with FCEUX's default palette.

## On the website

`deluxe.html` plays it in the browser on jsnes (`web/js/nes.js`): two players on the keyboard or two game
controllers, sound, full screen, the save kept in the browser (apart from Pocket's) with download and load,
and the fonts underneath with their exports, colour `.otf` included. The page reports a save once the game
has stopped writing it for a moment, since the game re-seals its checksums over several frames.

**Next:** try it on real hardware and the Miyoo Mini (FCEUmm): the save, the colours, a second controller.
Still to do from D2: trying it on the Miyoo Mini (FCEUmm). Not ported: design orders, LEARN, the challenge, the
type test and SHARE.

## Colour on the NES

The NES shows 13 background colours at once: four palettes of three colours plus one paper colour they all
share (and four more palettes for sprites). A palette is picked per 16x16 pixel area, which is why the screen
is laid out on a 2-tile grid: each canvas pixel is exactly one area, and the strip's reference characters and
your glyphs sit in different areas (columns 1-2 and 5-6). Each screen has a `screen_map` (in `src/editor.c`,
`src/title.c`, `src/slots.c`) that draws its layout as one digit per area.

The attribute table packs four areas into a byte. GBDK's `set_bkg_attributes_nes16x16` takes that packed form
and scrambles areas when a write starts on an odd area, so `screen_colors()` in `src/ui.c` builds the whole
table and sends it in one aligned call. (`set_bkg_attribute_xy_nes16x16` sets one area correctly, for later.)

## Banks

UNROM has a fixed 16 KB bank at `$C000` and one switchable 16 KB window at `$8000`; the ROM is 64 KB, banks
0-2 switchable and 3 fixed. The fixed bank holds what every screen uses (`main.c`, `ui.c`, `nsave.c`,
`sound.c`); bank 0 the three template fonts (5.4 KB) and the editor; bank 1 the title, fonts, new-font, 2
PLAYERS, split-screen and results screens. Bank 2 is empty. Each file says its bank (`#pragma bank N`) and
its screen functions are `BANKED`: GBDK calls them through a trampoline that maps their bank in. Only one
switchable bank is mapped at a time, so code in bank 1 can't read the fonts in bank 0: it gets them from
`template_rows()` in `ui.c` (fixed), which maps bank 0 in, copies the glyph's 8 rows out and maps the caller's
bank back. At D4: fixed bank about 1.1 KB free, bank 0 about 3.0 KB, bank 1 about 2.4 KB, bank 2 all 16 KB.

The linker doesn't stop when a bank overflows; it writes a ROM that crashes. So `tools/nes_header.py` reads the
link map and refuses a ROM whose code or data ran past its bank, or whose variables ran past the NES's 2 KB.

## Memory

The NES has 2 KB of RAM: `$0000-$00FF` the zero page (fast, and the only place some 6502 instructions can
use), `$0100` the stack and GBDK's screen-write buffer, `$0200` the sprite table, and `$0300-$07FF` our
variables. RAM is the tightest thing: at D4, 42 bytes are free, and 10 of the zero page.
- SDCC keeps its temporaries ("spills") in the zero page. With the 2-player screens they no longer fitted (the
  build stopped with `_ZP Length Error`), so the bank-1 screens are compiled with `--no-zp-spill` (theirs go in
  ordinary RAM) and the rest keep the zero page; the `Makefile` builds each file on its own for that.
- Buffers only the screen on show needs share `screen_ram` (192 bytes): the editor's undo history (shape and
  plane) and canvas cache, the split screen's glyphs, planes, undo and scratch rows.
- SDCC gives every function's local arrays RAM of their own for good, so tile-building code in `ui.c` shares one
  16-byte buffer and the split screen builds rows in `screen_ram`.

## Keeping the buttons live

GBDK sends screen writes through a buffer that empties in each vertical blank, about 40 bytes a frame, and a
write waits while it's full. While it waits the game doesn't read the buttons, so a quick press can be lost.
So the big redraws are kept small or spread out:
- the canvas only redraws cells whose state changed (`shown` in `src/editor.c`): redrawing all 64 took 8 frames
- a new page of the strip is drawn a cell a frame, and the new-font preview two glyphs a frame (each all at
  once when a screen is first drawn, with the display off)
- the save's checksum (2060 bytes, about 5 frames of work) is done 128 bytes a frame after each change
  (`nsave_tick`), and finished at once before anything reads it or changes slot. If the power goes in between,
  the font is all there and its slot shows SAVE CHECK! until it next changes
- changing screens takes about half a second, with the display off


## What the spike showed

Built with the same GBDK-2020 4.5.0 as the Game Boy game (`lcc -mmos6502:nes`) and run headless in
[jsnes](https://github.com/bfirsh/jsnes) (`web/vendor/jsnes`), checked by `tests/test_nes_spike.py`:

| Question | Answer |
| --- | --- |
| Redraw tiles while running (the editor needs this)? | Yes. GBDK's NES ROMs use 8 KB of CHR-RAM, and `set_bkg_1bpp_data` writes it live |
| Two controllers? | Yes: `joypad_init(2, ...)` and `joypad_ex()` |
| A battery save? | Yes, with a header change. 8 KB of battery RAM at `$6000-$7FFF`, the same size as the Game Boy save, kept across a power cycle |
| Memory clash at `$6000`? | No. GBDK keeps its variables in the NES's internal RAM and code from `$C000` |

**The catch: the cartridge type.** GBDK builds mapper 30 (UNROM-512) ROMs. On real UNROM-512 boards a save
means reprogramming the cartridge's flash, which GBDK doesn't do (its save-RAM calls are marked as placeholders
on the NES), and jsnes doesn't run mapper 30 at all. `tools/nes_header.py` re-labels the ROM as mapper 2
(UNROM: same bank switching, 8 KB CHR-RAM) with the battery flag, so emulators add the battery RAM.
- Emulators: jsnes, as tested. Others (FCEUmm on handhelds, Mesen, FCEUX) generally give a battery-flagged
  ROM its 8 KB of save RAM, but that's still to be tried.
- Real cartridges, later: a plain UNROM board has no save RAM, so a physical release needs a board with it
  (for example MMC1/SNROM) or UNROM-512 flash saving. Not needed while the game is played in emulators.

**Smaller gaps** in GBDK 4.5's NES support:
- no `set_1bpp_colors` and no `memcmp` in the library (easy to replace)
- `set_bkg_attributes_nes16x16` wants packed attribute bytes and must start on an even area (see above)
- `set_bkg_data` takes tiles in the Game Boy's 2bpp layout and converts them, so tile code is the same as the
  Game Boy game's
- its C compiler wants declarations at the top of a block
- it mis-compiles an `x++` inside a call's arguments (`set_bkg_tile_xy(x++, ...)` drew text one column right
  and dropped the last character): step counters on their own line
- the NES has 2 KB of work RAM, too little for the Game Boy game's 2 KB working copy of a font, so Deluxe
  edits the font where it sits in battery RAM and re-seals the slot's checksum as it goes
- GBDK has a function called `mode()`, so a variable of that name doesn't compile
- SDCC won't cast a byte array to a pointer to arrays: shared RAM is indexed with macros (`UNDO_ROW()`)
- GBDK queues screen writes and sends a limited amount each frame; the first screen takes about a second
  (formatting a new save is most of it)

## Try it

```bash
make -C nes
```

`build/nes/type-designer-deluxe.nes` is the game. `build/nes/spike.nes`, the spike: the top row shows `A`, then a letter that counts power-ons (A, B, U, blank, A...) from the
battery save, then a bar redrawn every frame. Player 1's Right moves an `A` along row 4; player 2's A button
shows a `U` on row 6.

On a Miyoo Mini with Onion OS, NES games go in `Roms/FC` (cores: FCEUmm, Nestopia, QuickNES). For the spike:
start it, quit through the menu, start it again: if the second letter moved on, the handheld keeps the save.
The save is a `.srm` like the Game Boy game's, in the same format, so the website opens it too.

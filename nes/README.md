# Type Designer Deluxe (NES)

The NES version of Type Designer Pocket: a bigger screen (the glyphs down the side, the drawing in the middle)
and, coming, two players. It shares the save format, so the website and `tools/sav2font.py` read its saves unchanged.

Status: **first slice playable.** The editor runs (`src/`): the glyph strip down the left side, the canvas in
the middle, the reference character, width and an actual-size preview on the right. Player 1 draws; leaving a
glyph or pressing START saves it in the shared format. `tests/test_deluxe.py` plays it headless in jsnes and
reads the save back with `tools/tdpsave.py`. The feasibility spike that came first is in `spike/`.

**Colour (D1):** the screen uses all four of the NES's background palettes: one for text, one for your drawing
(the canvas, the glyphs in the strip and the actual-size preview), one for the title and messages and one for
the hints. Six themes, picked with SELECT + A and kept in the save: GREY, GREEN, PAPER, NIGHT (the Game Boy
Color themes' names, in NES colours), BLUEPRINT and CANDY. Each also colours the cursor, and has a second
cursor colour ready for player 2.

| Player 1 | Does |
| --- | --- |
| D-pad | Move the cursor (hold to repeat) |
| A | Paint (toggles; hold and move to keep painting) |
| B | Erase |
| SELECT (tap) | Guide on/off |
| SELECT + a direction | Previous / next glyph (codes 32-126, then 128-255) |
| SELECT + A | Next colour theme |
| START | Save |

**Next slices:** D2 catches up with the Game Boy game (font slots, undo, copy/paste, flips, width, sound, a
title screen, a try on the Miyoo); D3 the second player; D4 colour fonts (glyphs with two or three inks, an
extra bit per pixel, with the one-bit shape kept so everything that reads saves today still works); D5 playing
it on the website.

## Colour on the NES

The NES shows 13 background colours at once: four palettes of three colours plus one paper colour they all
share (and four more palettes for sprites). A palette is picked per 16x16 pixel area, which is why the screen
is laid out on a 2-tile grid: each canvas pixel is exactly one area, and the strip's reference characters and
your glyphs sit in different areas (columns 1-2 and 5-6). `screen_map` in `src/main.c` draws the layout as one
digit per area.

The attribute table packs four areas into a byte. GBDK's `set_bkg_attributes_nes16x16` takes that packed form
and scrambles areas when a write starts on an odd area, so `screen_colors()` in `src/ui.c` builds the whole
table and sends it in one aligned call. (`set_bkg_attribute_xy_nes16x16` sets one area correctly, for later.)

## Banks

UNROM has a fixed 16 KB bank at `$C000` (all the code) and a switchable one at `$8000`. The three template
fonts (5.4 KB) live in switchable bank 0 (`FONT_BANK` in the `Makefile`), which `ui_init()` maps in and leaves
there, since nothing else is banked yet. The linker doesn't stop when the fixed bank overflows; it writes a ROM
that crashes. So `tools/nes_header.py` reads the link map and refuses a ROM whose code or data ran past its bank.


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
  edits the font where it sits in battery RAM and re-seals the slot's checksum when you leave a glyph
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

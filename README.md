# Type Designer Pocket

A Game Boy game for designing pixel fonts, one 8×8 glyph at a time. Your fonts live in the cartridge's battery save. The website plays the game in your browser and turns that save into a GB Studio font or an `.otf`.

**Play it: https://aheathne.github.io/type-designer-pocket/** (full screen, game controllers, and the save in a file on your computer)

Working title.

## Status

**Website.** The page runs the same `type-designer-pocket.gb`, full screen if you like, with game controllers (USB or Bluetooth) and, in Chrome and Edge, the save kept in a real `.sav` file on your computer that the game writes to as you play.

**M7: sound, title screen, Game Boy Color.** Sound effects for drawing, menus and the challenge; a title screen with SOUND and COLORS settings; four colour themes on a Game Boy Color (grey, green, paper, night); a 64 KB ROM with real bank switching. The website plays the sound too.

**M6: design orders and LEARN.** Draw in the order type designers use (n o H O first, a test word, or the most frequent letters), start a glyph from a related one (h from n, b from a mirrored d, é from e), and learn the parts of a letter and where fonts come from in 20 illustrated pages.

**M5: challenge mode and the full character set.** A timed challenge, like the web Type Making Game: pick the seconds per glyph and which characters, then draw each one before its timer runs out. Fonts now cover all of GB Studio's codes 32–255: ASCII, symbols (arrows, card suits, hearts, stars, curly quotes and more) and Latin-1 accents, and all three templates come with them.

**M4: the website.** Play in the browser, and export your fonts as a GB Studio zip or an `.otf`, straight from the running game or from any `.sav`.

**M3: type test and widths.** The type test sets sample text, or your own, in your font exactly as GB Studio will, with variable width and word wrap. Each glyph can have a fixed width, and the space's width sets the word spacing.

Earlier milestones: three fonts on the cartridge, each started from a template (a guide to trace over, or a copy to remix), and an editor with undo, copy/paste, flips, nudge and clear.

## Playing

**Title screen** (at power-on). START goes on to the fonts.

| Setting | Does |
| --- | --- |
| SOUND | ON or OFF (A or Left/Right) |
| COLORS | GREY, GREEN, PAPER or NIGHT. Only on a Game Boy Color; the original shows its four greys |

Both are kept in the save.

**Fonts screen.** This lists the three save slots, each with its name, guide font and how many glyphs are drawn.

| Control | Does |
| --- | --- |
| Up/Down, A | Pick a font and open it |
| START | New font in that slot |
| SELECT | LEARN |
| B | Credits |

**New font.**
- Pick the **guide** with Left/Right: Pocket Sans, Pocket Serif, Classic 8×8 or no guide.
- Pick how to **start**:
  - **EMPTY** shows the guide in light grey to trace over.
  - **COPY IT** fills the font with the template, ready to remix.
- The preview below shows the 95 ASCII characters. **COPY IT** copies all 223, symbols and accents too. If the slot already has drawings, the game asks before erasing them.

**Character map.** The character set in a 16-wide grid, one page at a time, in the design order chosen under ORDER. A-Z is the same order as a GB Studio font sheet (its pages are the code ranges); any other order lists its characters in that order across three pages, and the title shows **ORDER: name**. Characters you haven't drawn show the guide in light grey.

| Page | Codes | Characters |
| --- | --- | --- |
| 1 BASIC | 32–126 | ASCII: letters, digits, punctuation |
| 2 SYMBOLS | 128–191 | `← → ↑ ↓ ▲ ▼ ◀ ▶ ♥ ♦ ♣ ♠ ★ ♪ ● ○ ‘ ’ “ ” • … – — € ™ Œ œ ✓ ✗ ■ □`, then Latin-1 punctuation (`¡ ¢ £ ¥ § © « ° ± ² ½ ¿`…) |
| 3 ACCENTS | 192–255 | Latin-1 letters: `À`–`ÿ`, plus `Æ Ð Ø Þ ß × ÷` |

| Control | Does |
| --- | --- |
| D-pad | Pick a character. Moving off the top or bottom row turns the page |
| SELECT | Next page |
| A | Edit it |
| START | Menu (below) |
| B | Back to the fonts screen |

Row 2 shows **NEXT:**, the next character you haven't drawn in the design order. The START menu has:

| Item | Does |
| --- | --- |
| TYPE TEST | See text set in your font |
| CHALLENGE | Draw against the clock (below) |
| NEXT GLYPH | Jump to the next undrawn character in the design order |
| ORDER | A cycles the design order. It's kept in the save and used by the map's grid, NEXT, the editor's SELECT + ←/→ and the challenge |
| RENAME | Name the font (up to 12 characters) on the keyboard: A adds, B deletes, SELECT adds a space, START saves. The name shows on the fonts screen and is the default name when you export |
| LEARN | The LEARN pages, coming back here |
| SHARE (QR) | The font as QR codes for a phone's camera (see **SHARE** below). A or Right: next code, Left: previous, B: back |
| FONTS | Back to the fonts screen |
| CLEAR FONT | Erase every glyph and width in the font at once. It asks first (A erases, B keeps), and keeps the name and guide font |

| Order | Draws first | Why |
| --- | --- | --- |
| A-Z | Code order: punctuation, digits, A–Z, a–z, then symbols and accents | The GB Studio sheet's order |
| CONTROL | `n o`, then straights (`h m u r l i`), rounds (`c e d b p q`), diagonals (`v w x y k z`), the rest; then `H O`, `E F L T I`, `C G D Q`, `B P R U J`, `A V W X Y K M N Z S` | n and o set the stems, spacing and curves, and every family borrows from them |
| HAMBURG | `hamburgefonstiv`, then `HAMBURGEFONSTIV` | A classic type designer's test word that shows a font's style fast |
| FREQUENT | `e t a o i n s h r d l c u m w f g y p b v k j x q z`, then the capitals the same way | Real English words read soonest |

Everything an order doesn't list follows in code order.

**Type test.** Sets text in your font exactly as GB Studio will. It uses the same rules as the exporter:
- variable width
- ink moved to start at column 1
- letters drawn in one case used for both
- word wrap at 144 px

Left/Right cycles through seven samples: a pangram, an all-caps pangram, digits and punctuation, a shop-dialogue line, accented Latin-1, symbols, and **your own text**. The screen lists any characters the sample needs that you haven't drawn yet.

| Control | Does |
| --- | --- |
| Left/Right | Change sample |
| A | Write your own text on the keyboard screen (up to 40 characters): A adds, B deletes, SELECT adds a space, START shows it. The keyboard has the same three pages as the map; move off the top or bottom row to turn the page |
| B | Back to the map |

**Challenge.** From the map's START menu. The same idea as the web Type Making Game: a countdown, then one glyph after another, each with its own timer.

| Setting | Choices |
| --- | --- |
| TIME | 3, 5, 7, 10, 15, 20, 30 or 60 seconds per glyph (7 to start) |
| Characters | A–Z, a–z, 0–9, PUNCTUATION, SYMBOLS, ACCENTS (A–Z, 0–9 and punctuation to start) |
| ONLY UNDRAWN | On: only the characters this font is missing. Off: every character in the chosen sets |

- START begins the challenge with a 3-2-1-GO countdown. B cancels it.
- Each glyph starts blank, with the guide off (SELECT shows it). A bar along the top runs down.
- When the time runs out, the next glyph comes up. START pauses the clock: **RESUME**, **NEXT** (done with this one) or **QUIT**.
- If you leave a glyph empty, its old drawing (if it had one) comes back. The game saves after every glyph.
- The results screen shows every glyph from the round, with the ones you missed in light grey. **A** tries one again, timed. **B** goes back to the map.

**Editor.**

| Control | Does |
| --- | --- |
| D-pad | Move the cursor (hold to repeat) |
| A | Paint. Toggles the pixel; hold A and move to keep painting |
| B | Erase (hold and move to keep erasing) |
| SELECT + ←/→ | Previous/next character |
| SELECT (tap) | Guide on/off |
| SELECT + B | Undo |
| START | Menu |

The START menu has:

| Item | Does |
| --- | --- |
| UNDO | 16 steps per character; a whole stroke is one step |
| COPY | Copy the current glyph |
| PASTE | Paste onto any character |
| FLIP H, FLIP V | Mirror the glyph across or up and down |
| NUDGE | Move the whole glyph with the d-pad; A when done |
| WIDTH | Set a fixed GB Studio width with Left/Right; B goes back to automatic. Dashed lines show where the glyph starts and where the next one begins. On the space, this sets the word spacing. A fixed width shows as `W5*` |
| CLEAR | Empty the glyph |
| FROM | Start from a related glyph, shown next to it: h m r from n, u from n turned over, b from d mirrored, accented letters from their base letter, `)` from `(`, and so on. One undo step takes it back. `-` means there's no source |
| G: | Cycle the guide font for this font |
| DONE | Save and go back to the map |

SELECT + ←/→ steps through all 223 characters (127 isn't used), in the design order chosen on the map. The editor shows your glyph at actual size in the top-right corner. It also shows the width GB Studio will give it: the ink plus one blank column on each side. The ticks on the left mark the cap line, the x-height and the baseline. They use GB Studio's own metrics: capitals on rows 1–6, x-height on rows 2–6, descenders on row 7.

If a save fails its checksum, the fonts screen and the map show **SAVE CHECK!**. The game never wipes a save it recognises.

**SHARE (QR).** Gets a font off a real cartridge with nothing plugged in. The game shows the font as a series of QR codes; each is a link to the website's `f/` page, which a phone's camera app opens. The page keeps the codes on the phone until it has them all (in any order), then shows the font with the usual GB Studio and `.otf` exports. Each glyph is sent as its difference from whichever of the three guide fonts is closest, or the inverse of one, so a font traced over its guide is small, and so is a blackout font that fills every cell its guide leaves empty. 95 traced letters take 2–3 codes, all 223 glyphs identical to a guide take 2 (even on NO GUIDE: Classic 8×8's own shapes take 3), and the most any font can need (all 223 glyphs unlike any guide) is 14 of the 16 the game can show. The next code appears about a quarter of a second after you press A, because the game works it out while you're scanning the current one. Opening SHARE takes about three seconds. The format is described at the top of `src/share.c`.

**LEARN.** Twenty short pages, each with one or two letters drawn big, the part being explained in dark grey (or a space like a counter in light grey) and guide lines for the baseline, x-height and cap height. Left/Right turns the page; B goes back.

| Pages | Topics |
| --- | --- |
| 1–10 | The parts of a letter: baseline, cap height, x-height, ascenders and descenders, stems, bowls and counters, crossbars, apex and vertex, serifs, accents |
| 11–15 | Designing: spacing, control letters, letter families, test words, letter frequency |
| 16–20 | Where fonts come from: movable type, roman and sans serif type, bitmap fonts, Game Boy tiles, proportional and monospace |

## Starter templates

| Template | Style | Source |
| --- | --- | --- |
| Pocket Sans | 5×6 capitals, GB Studio metrics | Drawn for this project (OFL) |
| Pocket Serif | Slab serifs, GB Studio metrics | Drawn for this project (OFL) |
| Classic 8×8 | Heavy, full-cell, 7-row capitals | [font8x8](https://github.com/dhepper/font8x8) by Daniel Hepper, public domain (its symbols are bold copies of Pocket Sans's, OFL) |

Each template is a text file in `fonts/` that you can edit. It's converted to C at build time, and `fonts/LICENSES.md` records where each one came from. Every template covers all 223 characters. In Pocket Sans and Pocket Serif, the accented letters start from the font's own A–Z and a–z, with accents on rows 0–1; accented capitals drop one row to fit under them, as in IBM's VGA font.

**The character set.** Codes 32–126 are ASCII and 160–255 are Latin-1, which is what GB Studio uses for any character below 256, so those work in GB Studio dialogue as you type them. Codes 128–159 hold the symbols, and the exported `.json` maps each one (`"♥": 136`), so they work as typed too. Code 127 isn't used. The table is `EXTRA` in [`tools/tdpsave.py`](tools/tdpsave.py), mirrored in `web/js/save.js`.

## Website

`web/` is a static site with no build step. `make web` copies it into `build/web` together with freshly built ROMs (Pocket's and Deluxe's); serve that folder with any static server, for example `python3 -m http.server --directory build/web`.

- **Play.** The ROM runs in [binjgb](https://github.com/binji/binjgb), vendored in `web/vendor/binjgb`, as a Game Boy Color, so the game's COLORS setting picks the colours. Sound plays through Web Audio once you click or press a key (browsers don't allow it before, and a controller doesn't count).
  - **Controls:** the on-screen buttons, the keyboard (arrows, X = A, Z = B, Enter = START, Shift = SELECT), or a game controller through the browser's Gamepad API, once it's paired with the computer: press any button on it and the page names it. D-pad or left stick move; the right face button is A and the bottom one B, as on a Game Boy; Start and Select (Back/View) are START and SELECT. **Swap A and B** is there for controllers labelled the other way, and is remembered.
  - **Full screen** (or <kbd>F</kbd>): just the game screen, as big as it fits. Hidden where the browser can't do it (iPhones).
  - **Save.** The save is always kept in the browser. In Chrome, Edge and other Chromium browsers, **Open save file…** links an existing `.sav` (or a handheld's `.srm`) and restarts the game with it, and **New save file…** creates one holding the game in progress. From then on every in-game save is written to that file too. The page remembers the file; after a reload the browser asks for one click to reconnect it. Elsewhere, **Load a .sav** restarts the game with one. **Download .sav** saves a copy anywhere.
  - `play.html`, the old separate Play page, now sends you to the main page.
- **Type Designer Deluxe** (`deluxe.html`): the NES version (`nes/`), on [jsnes](https://github.com/bfirsh/jsnes) (`web/vendor/jsnes`, `web/js/nes.js`). Two players on one keyboard (player 1: arrows, X, Z, Enter, Shift; player 2: W A S D, E = A, Q = B, 2 = START, 1 = SELECT) or two game controllers (the first is player 1). Its save is kept in the browser apart from Pocket's, with **Download .sav** and **Load a .sav** (a Pocket save loads too); its fonts show below the game with the same exports, in colour where they were drawn in colour.
- **Fonts from SHARE (QR)** (`f/`). The page each code opens. It reads the code (`web/js/share.js`), keeps the parts in the phone's local storage until the font is whole, then shows it with the same exports as below. It needs the three guide fonts to rebuild the glyphs, which `tools/font2js.py` writes to `web/js/templates.js`.
- **Your fonts.** Each slot shows its glyphs, a type-test box and a font name. The fonts come from the running game, refreshed whenever it saves, or from a `.sav` you drop in. Each slot exports as:
  - **GB Studio (.zip)**: the same PNG, JSON and how-to as `tools/sav2font.py`.
  - **.otf**: one pixel is 125 units on a 1000-unit em, with the baseline under row 6. Each character sits at its real Unicode code point, so the symbols at 128–159 come out as ← ♥ ★ and so on. Glyph placement and widths match the GB Studio export. Pixels are traced into merged outlines, and undrawn characters are left out so apps fall back to another font. A colour font from Type Designer Deluxe (the NES version) comes out as a colour `.otf` (COLR/CPAL), and its card shows it in colour: see `nes/README.md`.
- **Checks.**
  - `tests/test_deluxe_web.py` runs the Deluxe player (`web/js/nes.js`) under Node with a fake canvas and sound card: it draws, plays sound with no gaps between buffers, takes both players' buttons and reports the save only once the game has re-sealed it. `tests/test_colour.py` takes a colour `.otf` apart.
  - `tests/test_web.py` runs `web/js/save.js` and `otf.js` under Node and compares every glyph, width, outline area and line break with the Python tools. It also checks the controller mapping (`web/js/gamepad.js`) with a fake controller.
  - `tests/test_share.py` opens SHARE in the emulator, reads every code off the screen with a QR decoder (zxing-cpp, as a phone would), and checks that the website's decoder rebuilds exactly the font in the save.
  - In a browser, I checked that:
    - the zip's PNG matches `sav2font.py` byte for byte
    - the `.otf` passes the browser's font sanitizer
    - text set with the `.otf` matches the type test pixel for pixel
- **Publishing.** `.github/workflows/website.yml` runs the tests, builds the site and deploys it to GitHub Pages (https://aheathne.github.io/type-designer-pocket/) on every push to `main`.

## Exporting with the command line

Emulators keep the cartridge save next to the ROM, as `type-designer-pocket.sav` (mGBA, SameBoy) or `.gb.ram` (PyBoy). A cartridge dumped with a flash cart or cart reader gives you the same bytes.

```bash
python3 tools/sav2font.py type-designer-pocket.sav --list
```

```bash
python3 tools/sav2font.py type-designer-pocket.sav --name "My Font" --out fonts-out/
```

This writes `my-font.png`, `my-font.json` (with the symbol mapping) and `HOW-TO-USE.txt`. Add `--zip` to get a single `my-font-gbstudio.zip` instead. Copy the PNG and JSON into your GB Studio project's `assets/fonts` folder. The PNG follows GB Studio's font format:
- a 128×112 sheet covering characters 32–255
- a GB light green background
- magenta columns marking each character's width

Letters you drew in only one case are used for both, accented ones too (`é` ↔ `É`). Characters you haven't drawn come out blank, 4 px wide. The script uses only the Python standard library.

## Build

Needs `make`, `curl`, `tar` and `python3`. The first build downloads the pinned GBDK-2020 release into `vendor/gbdk` and checks its SHA-256.

```bash
make
```

The ROM lands in `build/type-designer-pocket.gb`. Open it in any Game Boy emulator, for example mGBA (`sudo apt install mgba-qt`).

## Test

```bash
make test
```

This creates `.venv`, installs [PyBoy](https://github.com/Baekalfen/PyBoy), and runs `tests/` headless. The tests:
- drive the game with button presses (draw, erase, switch glyphs, toggle the guide, create fonts from templates, use every editor menu item, type on the keyboard, turn the map's pages, play a whole challenge with pause, retry and quit)
- compare the type test's pixels, line by line, with the same text laid out by the exporter's code
- power-cycle the cartridge
- check the save the game writes against `tools/tdpsave.py`
- export it to a GB Studio sheet
- load saves written by Python, including a damaged one
- check that every template covers codes 32–255
- check every LEARN page shows all of its text within the screen
- check the cartridge header, the title screen settings, the sound registers and the colour themes
- play Type Designer Deluxe (the NES version) headless in jsnes and read its save with `tools/tdpsave.py`
- run the SNES spike headless in LakeSnes (`tests/lakesnes.py`): tiles, colours, the 32 KB save, pads and the mouse

PyBoy runs the ROM as a Game Boy Color, as its header asks. To run every test on the original Game Boy instead:

```bash
TDP_DMG=1 make test
```

Screenshots go to `build/screens/`. Ubuntu needs `python3-venv` installed first.

## Cartridge and save format

| Setting | Value |
| --- | --- |
| MBC | MBC5 + RAM + battery (type `0x1B`) |
| Save RAM | 8 KB, one bank |
| ROM | 64 KB, four banks. Bank 0: main loop, input, save, graphics, sound. Bank 1: editor, map, fonts and new-font screens, credits. Bank 2: challenge, type test, design orders, title, SHARE. Bank 3: the template fonts and LEARN. See the Makefile for the rules |
| Hardware | Original Game Boy, Pocket and Color (header `0x80`: Color-compatible) |

The save holds the same header bytes on every machine, so a `.sav` moves between an emulator, a flash cart and the website.

The save holds a 16-byte header (which also keeps the design order, sound and colour settings) and three font slots of 2060 bytes each. Each slot has:
- a name and the space width
- a width setting for each glyph
- 224 glyphs, 8 bytes each (one byte per row)
- a CRC-16

After the slots, Type Designer Deluxe (the NES version) keeps its colour pool: each font's ink colours and the colour planes of the glyphs that use them. The Game Boy game leaves it alone.

[`tools/tdpsave.py`](tools/tdpsave.py) documents every byte. [`src/save.h`](src/save.h) must stay in step with it.

## Playing on a handheld (Miyoo Mini with Onion OS)

Handhelds that run Game Boy games through an emulator are the easiest way to play away from the computer. This is the setup for a Miyoo Mini with [Onion OS](https://onionui.github.io/); other handhelds running RetroArch work the same way, with different folder names.

1. **Copy the game** to `Roms/GBC/type-designer-pocket.gb` on the SD card ([Onion's folders](https://onionui.github.io/docs/emulators/folders)). Folder names are case-sensitive.
2. **Core.** Onion offers Gambatte, Gearboy and TGB Dual for Game Boy ([GBC page](https://onionui.github.io/docs/emulators/gbc)); Gambatte is a good choice. Press Y on the game in the list to choose. Gambatte sees the game's Color flag and runs it as a Game Boy Color, so the COLORS setting works.
3. **Saves** are `.srm` files in `Saves/CurrentProfile/saves/<core name>/` ([Onion FAQ](https://onionui.github.io/docs/4.0/faq)), named like the ROM: `type-designer-pocket.srm`. It's the same 8 KB as a `.sav`.
4. **Quit through the menu** (the Menu button's in-game menu, then exit) before switching off. RetroArch usually writes the `.srm` when the game closes.

5. **After replacing the ROM with a new build,** delete the game's old save state in `Saves/CurrentProfile/states/<core name>/` (or turn off RetroArch's Auto Load State). Onion resumes the last state when you launch, and an old build's state can give a white screen on a new ROM. Your fonts are in the `.srm`, which stays.

**Fonts from the handheld to the computer:** put the SD card in the computer and open the `.srm` on the website (**From a .sav file**, or **Open save file…** under the game) or with `sav2font.py`.

**Fonts from the computer to the handheld:** on the website, **Download .sav** (or use the file the website saves to), rename it to `type-designer-pocket.srm`, and copy it into the saves folder above.

## Real hardware

Not yet tried on a real Game Boy. The code was reviewed for the things emulators forgive:
- all video memory is written through GBDK's routines, which wait until it's safe, and colour palettes are only written in the vertical blank
- save RAM is enabled only while it's read or written, then disabled again, so switching off mid-game can't corrupt it
- the joypad interrupt and every routine that switches ROM banks live in bank 0
- sound is powered on (NR52) before any other sound register is written

To try it: put `type-designer-pocket.gb` on a flash cart with battery-save support (EverDrive GB, EZ-Flash Junior and similar). The cart writes the save to its SD card as a `.sav`, which the website or `sav2font.py` reads. Some carts only write it after a reset or on the next boot.

## Toolchain notes

The project is pinned to **GBDK-2020 4.5.0**. 4.6.0 (SDCC 4.6.2) miscompiled code that indexes a pointer by `y * 2`: it dropped the `add hl, hl`, so tiles built pixel by pixel came out blank. `tests/test_m1.py` checks those tiles' pixels so a toolchain upgrade can't break them silently.

**Save RAM rule.** Read and write save RAM only by copying whole structs with `memcpy` into and out of normal RAM. SDCC (in 4.5.0 and 4.6.0) can compile `SAVE->field++` followed by a read of `SAVE->field` through a fixed pointer into a read of the wrong address.

## Project layout

| Path | What it is |
| --- | --- |
| `src/main.c` | Main loop and screen switching |
| `src/slots.c`, `src/picker.c`, `src/credits.c` | Fonts screen, new-font screen, credits |
| `src/map.c`, `src/editor.c` | Character map, editor and its menu |
| `src/typetest.c` | Type test and keyboard |
| `src/challenge.c` | Challenge setup, countdown and results (the timer runs in the editor) |
| `src/order.c`, `src/from.h` | Design orders and the START FROM sources (`from.h` is shared with the NES version) |
| `src/learn.c` | The LEARN pages: text and diagrams |
| `src/share.c`, `src/qr_gf.h` | SHARE (QR): the font as QR codes (a QR encoder with its tables, the hot loop in assembly) |
| `src/save.c` | Battery save: format, slots, checksums, write |
| `src/gfx.c` | Tiles, text, templates, glyph rendering, width rule, variable-width text and word wrap |
| `src/input.c` | Joypad read in VBlank: every press is queued in order and handed out one per frame, so taps are never lost, merged or reordered |
| `src/sound.c` | Sound effects: short note sequences, stepped once a frame |
| `src/title.c` | Title screen and the SOUND and COLORS settings |
| `fonts/*.txt` | Starter templates as editable text art; Pocket Sans is also the UI font |
| `tools/font2c.py` | Turns the text fonts into C at build time |
| `tools/import_font8x8.py` | Rebuilds `fonts/classic-8x8.txt` from font8x8's headers and Pocket Sans's symbols |
| `tools/tdpsave.py` | Save format (read and write) |
| `tools/sav2font.py` | Save → GB Studio font |
| `tools/get-gbdk.sh` | Downloads the pinned GBDK-2020 toolchain |
| `tests/` | Headless PyBoy tests, plus a Node check of the website's JavaScript |
| `web/` | The website: player, font previews, GB Studio and `.otf` export |
| `web/f/`, `web/js/receive.js`, `web/js/share.js` | The page a SHARE code opens, and the decoder |
| `web/js/fontcard.js`, `web/js/templates.js` | A font's card (glyphs, type test, exports); the guide fonts for the decoder (`tools/font2js.py`) |
| `web/js/store.js`, `web/js/gamepad.js` | The save in the browser and in a file; game controllers |
| `web/vendor/` | binjgb (Game Boy emulator, MIT), jsnes (NES emulator, Apache 2.0) and opentype.js (MIT), with their licences |
| `nes/` | Type Designer Deluxe, the NES version: the first editor slice, and the spike before it. See `nes/README.md` |
| `tools/nes_header.py` | Marks a GBDK NES ROM as mapper 2 with battery-backed save RAM |
| `snes/` | Super Type Designer, the SNES version: the plan and the S0 spike, and LakeSnes (SNES emulator, MIT) for the tests. See `snes/README.md` |
| `tools/get-pvsneslib.sh` | Downloads the pinned PVSnesLib toolchain (SNES) |
| `packaging/` | Box die-lines in four sizes (Pocket, Japanese small and large, Western), printable test boxes. See `packaging/README.md` |
| `.github/workflows/website.yml` | Test, build and publish the website to GitHub Pages |

## Roadmap

| Stage | Contents |
| --- | --- |
| **M0** ✓ | Toolchain, hello ROM, test harness |
| **M1** ✓ | Character map and editor for the 95 ASCII glyphs, one save slot with a checksum, `.sav` to GB Studio font |
| **M2** ✓ | Templates shown as a ghost under your pixels, three slots, copy/paste/flip/nudge/undo, credits |
| **M3** ✓ | Type test screen with variable width, per-glyph and space widths |
| **M4** ✓ | Website: play in the browser, export fonts from the live game or a `.sav` (GB Studio zip and `.otf`) |
| **M5** ✓ | Challenge mode, characters 128–255 (symbols and Latin-1) in the game, templates and exports |
| **M6** ✓ | Design orders, START FROM, LEARN pages |
| **M7** ✓ | Real ROM bank switching, sound, title screen, Game Boy Color themes, sound on the website |
| **Spike** ✓ | SHARE (QR): fonts off a real cartridge through a phone's camera |
| **Next** | *Type Designer Deluxe*, the NES version (first slice playable: see `nes/README.md`); title art and a design pass; later, cartridges and boxes (die-lines are ready: `packaging/`) |

## Licences

- **Code:** [MIT](LICENSE).
- **Fonts:** Pocket Sans and Pocket Serif are under the [SIL Open Font License 1.1](fonts/OFL.txt). Classic 8×8 is public domain, apart from its symbols (codes 128–159), which are bold copies of Pocket Sans's and so OFL. See [`fonts/LICENSES.md`](fonts/LICENSES.md).
- **Toolchain:** GBDK-2020's runtime library is GPLv2 with a linking exception, so ROMs built with it can use any licence.
- **Website:** binjgb by Ben Smith and opentype.js by Frederik De Bleser, both MIT; their licences are in `web/vendor/`.

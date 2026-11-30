# Super Type Designer (SNES): the plan

The SNES version of Type Designer Pocket, after the NES version (Type Designer Deluxe, `nes/`). Working title
**Super Type Designer**. Planned 2026-11-30. **S0 done** (2026-11-30): the spike and the test emulator, see [README.md](README.md).

## Why the SNES

Deluxe was shaped by the NES's limits. The SNES lifts most of them and adds hardware made for drawing:

| | NES (Deluxe) | SNES |
| --- | --- | --- |
| Work RAM | 2 KB, 42 bytes free at D5 | 128 KB |
| Colours | 4 palettes of 3 + paper, each covering a 16×16 area | 8 palettes of 15 from 32,768 colours, chosen per 8×8 tile |
| Video memory | 8 KB of tiles; about 40 bytes of updates a frame (input stalls) | 64 KB, with DMA |
| Save | 8 KB, full | 32 KB is an ordinary cartridge size |
| Input | 2 pads | 2 pads, the SNES Mouse (Mario Paint's), the multitap for up to 4 players |
| Sound | 2 pulse channels + noise | 8 sampled voices, music |

So the SNES version can bring three things Deluxe can't: **drawing with a mouse** (the SNES Mouse, or the
computer's mouse on the website), **real colour fonts** (up to 15 inks per font, any colours), and **up to
four players**.

## Tools (checked 2026-11-30)

- **PVSnesLib** (https://github.com/alekmaul/pvsneslib): MIT, actively maintained, 4.8.0 released 2026-11-26
  (Linux, macOS, Windows builds). Its headers handle the SNES Mouse on both ports (`mouseConnect`,
  `mouse_x/y`, `mouseButton`, sensitivity), the MultiPlay5 multitap (`snes_mplay5`, 5 pads in `pad_keys`), the
  Super Scope, and save RAM (`consoleCopySram`, `consoleLoadSram`, with offsets). Pin it in `vendor/` the way
  GBDK 4.5.0 is pinned.
- **LakeSnes** (https://github.com/elzo-d/LakeSnes, also angelo-wf/LakeSnes): a SNES emulator in C, MIT,
  archived (finished, not maintained). The API the tests need: `snes_loadRom`, `snes_runFrame`,
  `snes_setButtonState`, `snes_setPixels`, `snes_setSamples`, `snes_saveBattery`, `snes_loadBattery`. It builds
  with gcc here, so a shared library and a Python (ctypes) driver would do what PyBoy does for the Game Boy
  and jsnes for the NES. Gaps: standard pads only (no mouse, no multitap); we'd add the mouse ourselves (a
  small, documented 32-bit serial report). The same code compiled to WebAssembly (Emscripten, not installed
  yet) could be the website's player.
- **Mesen2**: much more accurate, with mouse and multitap. It probably has a headless test mode with Lua
  scripting; the spike should confirm that, as the fallback test runner.
- Not for the website: Snes9x (its licence forbids commercial use; the project is MIT) and EmulatorJS (GPL, and
  it loads cores from its own servers).

## Colour: Deluxe's inks, generalised

Deluxe has ink 1 and ink 2 inside the shape and ink 3 outside it. The SNES version gives each font up to
**15 inks**, each marked **inside** or **outside**:
- the one-bit font is still every pixel whose ink is inside, so the Game Boy game, the GB Studio export and the
  plain `.otf` are unaffected
- Deluxe's three inks are the case of two inside and one outside, so its colour fonts carry over exactly
- ink colours are 15-bit RGB, with an R/G/B picker
- the save keeps the current layout up to `$1840` (header, three slots), so every existing reader still works,
  and puts a larger colour block in the rest of the 32 KB (planes for 15 inks: 4 bits a pixel)
- the website's `.otf` COLR/CPAL export already takes any number of layers, so it exports up to 15

## Steps

| Step | What | Done when |
| --- | --- | --- |
| **S0 Spike** | PVSnesLib 4.8 pinned in `vendor/`. A test ROM: 4bpp tiles redrawn live, 15-bit palettes, a 32 KB battery save kept across a power cycle, 2 pads and the mouse read. Pick the headless test runner: LakeSnes with a mouse added, or Mesen2. Try the ROM on the Miyoo Mini's SNES core | Python tests run it headless and check all of that |
| **S1 Shared core** | Code that doesn't depend on the machine moves to `common/`: the save layout, CRC, the START FROM table (`src/from.h`), the width rule, the colour pool, design orders. Pocket and Deluxe build from it, and so does PVSnesLib's compiler | Every existing test still passes |
| **S2 Editor** | Title, fonts screen, new font, the editor with the whole START menu (Deluxe's, on a bigger, freer screen) | Played headless; `tools/tdpsave.py` reads the save |
| **S3 Colour** | 15 inks, inside/outside per ink, the RGB picker, the save's colour block, the readers (`tdpsave.py`, `web/js/save.js`), `.otf` with up to 15 layers | Deluxe's colour saves load; colour round-trips to `.otf` |
| **S4 Mouse** | Draw with the SNES Mouse: left button paints, right rubs out, point at the tools | Mouse input scripted in the tests |
| **S5 Players** | Deluxe's 2-player modes (TOGETHER, SIDE BY SIDE, HEAD TO HEAD, RELAY), then up to 4 with the multitap | Depends on the test emulator's multitap |
| **S6 The rest** | What Deluxe left out: the type test (text set in your font), the challenge, design orders, LEARN, SHARE (QR), music | Their tests, ported |
| **S7 Website** | `super.html`: the emulator compiled to WebAssembly and vendored like binjgb, the computer's mouse as the SNES Mouse, gamepads, the save | A headless test like Deluxe's, and a check in the browser |

## Risks

- **Emulator accuracy:** LakeSnes may not run PVSnesLib's output correctly. The spike checks first; Mesen2 is
  the fallback for tests.
- **Multitap:** LakeSnes doesn't emulate it, and adding it is more than the mouse. Four players might stay a
  real-hardware and desktop-emulator feature.
- **Miyoo Mini:** its SNES core almost certainly has no SNES Mouse, so everything must work with a pad and the
  mouse is a bonus.
- **A third C compiler:** PVSnesLib's (816-tcc). The shared code in S1 has to stay plain C89, as GBDK's SDCC
  already demands.

## Decisions still open

1. Name: Super Type Designer?
2. Colour: 15 inks with inside/outside per ink (recommended), or Deluxe's 3
3. Mouse: a core feature (S4) or later
4. Four players: in S5, or later
5. Where: `snes/` in this repository, like `nes/` (assumed by this file)

S0 doesn't depend on any of them.

## Lessons from Deluxe to carry over

- The linker may not stop on an overflowing bank or RAM: check the map in the build (`tools/nes_header.py`).
- Keep the buttons live: never let a redraw or a checksum block input for frames (Deluxe's `nsave_tick`, the
  canvas's changed-cells cache, the strip drawn a cell a frame).
- Test headless from the first slice, read the save back with `tools/tdpsave.py`, and keep the save format
  shared so the website reads every version.
- Hidden screen edges: keep UI inside the area TVs and emulators show.
- Commit after each step; push only when asked (pushing deploys the website).

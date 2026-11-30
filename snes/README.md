# Super Type Designer (SNES)

The SNES version of Type Designer Pocket (working title). The plan, its steps and the decisions still open
are in [PLAN.md](PLAN.md).

Status: **S0, the spike, is done.** Nothing of the game is built yet.

| Folder | What |
| --- | --- |
| `spike/` | The S0 test ROM: live 4bpp tiles, 15-bit colours, a 32 KB battery save, two pads, the SNES Mouse |
| `lakesnes/` | Our copy of [LakeSnes](https://github.com/elzo-d/LakeSnes) (MIT), the test emulator, with the SNES Mouse added ([lakesnes/README.md](lakesnes/README.md)) |

## Building

```bash
make -C snes
```

That builds `build/snes/spike.sfc` (and its symbol file, `spike.sym`) and `build/snes/liblakesnes.so`.
`make snes` from the top folder does the same. The first build downloads the pinned PVSnesLib 4.8.0
(`tools/get-pvsneslib.sh`, checked against its SHA-256) into `vendor/pvsneslib`, which isn't committed, the
same way GBDK goes into `vendor/gbdk`.

PVSnesLib's own makefile rules (`devkitsnes/snes_rules`) build next to the sources. `snes/Makefile` does the
same steps into `build/snes` instead:
1. `816-tcc` turns the C into 65816 assembly.
2. `816-opt` optimises it.
3. `constify` moves `const` data into ROM.
4. `wla-65816` assembles it.
5. `wlalink` links it with the library's `crt0`, `libc`, `libm` and `libtcc`.

The cartridge header is made from PVSnesLib's `hdr.asm.in`:
- LoROM, SlowROM
- cartridge type `$02` (ROM, RAM and a battery)
- SRAM size `$05`, which is 32 KB

## Tests

`tests/test_snes_spike.py` builds the spike and plays it headless in LakeSnes. It runs from `tests/lakesnes.py`,
which loads `liblakesnes.so` through Python's ctypes, as `tests/game.py` drives PyBoy. The helper can:
- press buttons
- plug a pad or a mouse into either port, move the mouse and press its buttons
- read work RAM by symbol name (from wlalink's `.sym` file), VRAM, CGRAM and the battery RAM
- take the 256×224 picture
- switch the console off and on again with the battery RAM

It runs in `make test` with everything else.

## What the spike showed

Built with PVSnesLib 4.8.0 and run headless in LakeSnes, checked by `tests/test_snes_spike.py`:

| Question | Answer |
| --- | --- |
| Redraw 4bpp tiles while running? | Yes. After `WaitForVBlank()`, `dmaCopyVram` rewrites a tile (32 bytes) and map cells every frame. The test watches the moving bar on all 8 rows, frame by frame |
| 15-bit colours? | Yes. `dmaCopyCGram` sets all 16 colours of a palette, and one changes every frame. The picture LakeSnes draws has exactly those colours |
| A 32 KB battery save kept across a power cycle? | Yes. With SRAM size `$05` the save is one 32 KB LoROM bank at `$70:0000`, all of it reachable with `consoleCopySramWithOffset` / `consoleLoadSramWithOffset` (16-bit offsets). The whole 32 KB pattern comes back after switching off and on, with no mirroring |
| Two pads? | Yes: `pad_keys[0]`, `pad_keys[1]` with PVSnesLib's `KEY_` bits |
| The SNES Mouse? | Yes, after `initMouse(MOUSE_SLOW)`, in either port or both. Its movement, both buttons, and a pad still read in the other port. On connection PVSnesLib sets the sensitivity it was asked for. LakeSnes had no mouse, so we added it |
| Does LakeSnes run PVSnesLib's output correctly? | Yes, for everything the spike does. Also, 71 of the 72 example ROMs that come with PVSnesLib draw a picture in it. The 72nd only prints to a debugger. LakeSnes runs about 360 frames a second here (six times real speed): the whole spike test takes about 6 seconds. **Mesen2 isn't needed for now.** It stays the fallback if a later step needs more accuracy, or the multitap (S5) |

**Things to carry into S1 and S2:**
- **Byte loops in C are slow.**
  - Filling and checking all 32 KB a byte at a time, through the library's SRAM calls, takes about 350 frames (six seconds) at the first switch-on.
  - Checking alone takes about 190 frames.
  - The game must not check the whole save at once. It should seal it a piece at a time as Deluxe does, or use assembly or DMA for big copies.
- **Backgrounds start one line late.**
  - With no vertical scroll, the screen's line y shows the background's line y + 1. Line 0 is never shown. That's how the SNES works, and LakeSnes copies it.
  - The tests allow for it.
  - The game should either set the vertical scroll to -1 (`bgSetScroll`) or leave the top line of every tile row blank.
- **Variables live in two places.**
  - The game's variables go in work RAM from `$7E:2000`.
  - PVSnesLib's own variables (`pad_keys`, `mouseConnect`, ...) are in the low 8 KB (`$00:0000`), which is the start of work RAM too.
  - `tests/lakesnes.py` reads both by name from the `.sym` file.
- **`static const` data goes into ROM** (`constify`). The compiler wants declarations at the top of a block, like GBDK's.
- **The ROM title is at most 21 characters.** "SUPER TYPE DESIGNER" fits.
- **The compiler's output includes `hdr.asm` from the current folder,** so it is assembled from inside its build folder.
- **The mouse moves one frame late:**
  - The ISR reads the movement at the start of vertical blank.
  - The main loop uses it after `WaitForVBlank()`.

**Not tried yet:**
- the Miyoo Mini's SNES core (copy `build/snes/spike.sfc` to it: the mouse won't be there, but the tiles, colours, pads and the save should be)
- the multitap
- sound
- a second compiler check: whether the shared C for S1 builds with 816-tcc as well as SDCC

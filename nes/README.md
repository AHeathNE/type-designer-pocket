# Super Type Designer (NES) — working title

The NES version of Type Designer Pocket: a bigger screen (the glyphs down the side, the drawing in the middle)
and two players. It shares the save format, so the website and `tools/sav2font.py` read its saves unchanged.

Status: **feasibility spike done** (`spike/`). Nothing of the game itself yet.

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

**Smaller gaps** in GBDK 4.5's NES library: no `set_1bpp_colors` and no `memcmp` (easy to replace). Its C
compiler also wants declarations at the top of a block.

## Try it

```bash
make -C nes
```

`build/nes/spike.nes`: the top row shows `A`, then a letter that counts power-ons (A, B, U, blank, A...) from the
battery save, then a bar redrawn every frame. Player 1's Right moves an `A` along row 4; player 2's A button
shows a `U` on row 6.

On a Miyoo Mini with Onion OS, NES games go in `Roms/FC` (cores: FCEUmm, Nestopia, QuickNES). Start it, quit
through the menu, start it again: if the second letter moved on, the handheld keeps the save.

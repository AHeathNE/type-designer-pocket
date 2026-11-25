#!/usr/bin/env python3
"""Rewrite a GBDK-built .nes file's iNES header for a battery-backed save.

  nes_header.py IN.nes OUT.nes

GBDK-2020 4.5 builds NES ROMs for mapper 30 (UNROM-512), whose saves mean reprogramming the cartridge's flash,
which GBDK doesn't do (its save-RAM functions are placeholders on the NES). This marks the ROM as mapper 2
(UNROM: the same PRG bank switching and 8 KB of CHR-RAM, as long as the code doesn't use UNROM-512's extra
CHR banks) with the battery flag set, so emulators give it 8 KB of battery-backed RAM at $6000-$7FFF and
write it to a .sav. Mirroring is vertical. See nes/README.md.
"""
import sys
from pathlib import Path

MAPPER = 2
FLAG_VERTICAL, FLAG_BATTERY = 0x01, 0x02


def patch(rom):
    rom = bytearray(rom)
    if rom[:4] != b"NES\x1a":
        raise SystemExit("not an iNES file")
    rom[6] = ((MAPPER & 0x0F) << 4) | FLAG_BATTERY | FLAG_VERTICAL
    rom[7] = MAPPER & 0xF0
    rom[8] = 1                       # 8 KB of PRG-RAM (iNES 1.0)
    rom[9:16] = bytes(7)
    return bytes(rom)


if __name__ == "__main__":
    src, out = sys.argv[1:3]
    Path(out).write_bytes(patch(Path(src).read_bytes()))

#!/usr/bin/env python3
"""Rewrite a GBDK-built .nes file's iNES header for a battery-backed save.

  nes_header.py IN.nes OUT.nes

GBDK-2020 4.5 builds NES ROMs for mapper 30 (UNROM-512), whose saves mean reprogramming the cartridge's flash,
which GBDK doesn't do (its save-RAM functions are placeholders on the NES). This marks the ROM as mapper 2
(UNROM: the same PRG bank switching and 8 KB of CHR-RAM, as long as the code doesn't use UNROM-512's extra
CHR banks) with the battery flag set, so emulators give it 8 KB of battery-backed RAM at $6000-$7FFF and
write it to a .sav. Mirroring is vertical. See nes/README.md.

It also reads the link map next to IN.nes (IN.map), if there is one, and stops if code or data ran past the end
of its bank, or variables past the end of the NES's 2 KB of RAM: the linker doesn't, and the ROM it writes
then crashes.
"""
import re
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


VECTORS = 0xFFFA   # the fixed bank ($C000-$FFFF) ends with the CPU's vectors
RAM_END = 0x0800   # the NES's 2 KB of RAM


def check_map(text):
    """Areas that run past their bank's end, as messages: the fixed bank's past the vectors, switchable banks'
    (_CODE_n at $8000; the map puts bank n's addresses at n * $10000 + $8000) past $C000."""
    errors = []
    for name, start, size in re.findall(r"^(_\w+)\s+([0-9A-F]{8})\s+([0-9A-F]{8}) =", text, re.M):
        start, size = int(start, 16), int(size, 16)
        if not size:
            continue
        bank, addr = start >> 16, start & 0xFFFF
        end = addr + size
        limit = 0xC000 if (bank or name.startswith("_CODE_")) and addr >= 0x8000 else \
            VECTORS if addr >= 0xC000 else None
        if name in ("_DATA", "_BSS"):   # variables: the NES has 2 KB of RAM, $0000-$07FF
            limit = RAM_END
        if limit is not None and end > limit:
            where = f"bank {bank} " if bank else ""
            errors.append(f"{name} ends at {where}${end:04X}, past ${limit:04X}: {end - limit} bytes too many")
    return errors


if __name__ == "__main__":
    src, out = sys.argv[1:3]
    mapfile = Path(src).with_suffix(".map")
    if mapfile.exists() and (errors := check_map(mapfile.read_text())):
        raise SystemExit("ROM or RAM too full (see nes/Makefile and nes/README.md, \"Banks\"):\n  " + "\n  ".join(errors))
    Path(out).write_bytes(patch(Path(src).read_bytes()))

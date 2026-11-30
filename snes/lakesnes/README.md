# LakeSnes (our copy)

The SNES emulator the tests use, from https://github.com/elzo-d/LakeSnes at commit
`9db90b86e46a377609305e298dd92d71cd1d4c8a` (the last; the repository is archived). MIT licence, in
`LICENSE.txt`. Only the emulator core (its `snes/` folder) is here, without the SDL front end and the zip reader.

`make -C snes` builds it into `build/snes/liblakesnes.so`, which `tests/lakesnes.py` loads through ctypes.

## What we changed

Every change is marked `Type Designer` in the source.

- **The SNES Mouse** (`input.c`, `input.h`). A port can be a pad or a mouse (`type`, 1 or 2). The mouse sends
  its 32-bit report as Nintendo's does (https://snes.nesdev.org/wiki/Mouse):
  - Latching takes a new report.
  - While latched the report keeps reloading, and each clock cycles the sensitivity (slow, medium, fast). PVSnesLib uses this when it finds a mouse.
  - Movement isn't scaled by the sensitivity, so tests move it exactly.
  - A move of more than 127 is sent over as many reports as it takes. A real mouse would cap it.
- **`tdp.c`**, new: `tdp_setDevice` (plug a pad or a mouse into port 1 or 2), `tdp_moveMouse`,
  `tdp_mouseSensitivity`, and `tdp_memory` (pointers to work RAM, VRAM, CGRAM and the battery RAM).
- **`snes_other.c`**: built with `-DLAKESNES_QUIET`, the "Loaded rom" messages are left out.

Not added: the multitap (four or five pads), the Super Scope.

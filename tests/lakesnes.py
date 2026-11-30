"""Shared helpers: a SNES cartridge running headless in LakeSnes (snes/lakesnes, built by `make -C snes` into
build/snes/liblakesnes.so), driven from Python through ctypes, the way game.py drives PyBoy."""
import ctypes
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LIB = ROOT / "build" / "snes" / "liblakesnes.so"

# LakeSnes's button numbers (snes_setButtonState): the order the pad sends them in
BUTTONS = {"b": 0, "y": 1, "select": 2, "start": 3, "up": 4, "down": 5, "left": 6, "right": 7,
           "a": 8, "x": 9, "l": 10, "r": 11}
# PVSnesLib's pad_keys bits (KEY_A ...): the first button sent is bit 15
KEY = {name: 1 << (15 - n) for name, n in BUTTONS.items()}
PAD, MOUSE = 1, 2           # what can be plugged into a port (tdp_setDevice)
MOUSE_L, MOUSE_R = 1, 2
WRAM, VRAM, CGRAM, SRAM = 0, 1, 2, 3

_lib = None


def lib():
    global _lib
    if _lib is None:
        _lib = ctypes.CDLL(str(LIB))
        p, i, b = ctypes.c_void_p, ctypes.c_int, ctypes.c_bool
        u8p = ctypes.POINTER(ctypes.c_uint8)
        for name, res, args in [
            ("snes_init", p, []), ("snes_free", None, [p]), ("snes_reset", None, [p, b]),
            ("snes_loadRom", b, [p, ctypes.c_char_p, i]), ("snes_runFrame", None, [p]),
            ("snes_setButtonState", None, [p, i, i, b]), ("snes_setPixels", None, [p, ctypes.c_char_p]),
            ("snes_saveBattery", i, [p, ctypes.c_char_p]), ("snes_loadBattery", b, [p, ctypes.c_char_p, i]),
            ("tdp_setDevice", None, [p, i, i]), ("tdp_moveMouse", None, [p, i, i, i, i]),
            ("tdp_mouseSensitivity", i, [p, i]), ("tdp_memory", u8p, [p, i, ctypes.POINTER(i)]),
        ]:
            fn = getattr(_lib, name)
            fn.restype, fn.argtypes = res, args
    return _lib


def symbols(sym_path):
    """wlalink's symbol file (-s): 'bbaaaa name' lines, the SNES address in hex."""
    syms = {}
    for line in Path(sym_path).read_text().splitlines():
        parts = line.split()
        if len(parts) == 2 and not line.startswith(";") and not parts[1].startswith("__local"):
            try:
                syms[parts[1]] = int(parts[0], 16)
            except ValueError:
                pass
    return syms


class Snes:
    """One console with a cartridge in it. `battery` is the save RAM to switch on with (bytes)."""

    def __init__(self, rom, battery=None, sym=None):
        self.rom = Path(rom).read_bytes()
        self.syms = symbols(sym or Path(rom).with_suffix(".sym"))
        self.lib = lib()
        self.s = self.lib.snes_init()
        if not self.lib.snes_loadRom(self.s, self.rom, len(self.rom)):
            raise RuntimeError(f"LakeSnes couldn't load {rom}")
        if battery is not None:
            if not self.lib.snes_loadBattery(self.s, bytes(battery), len(battery)):
                raise RuntimeError("battery RAM is the wrong size for this cartridge")
            self.lib.snes_reset(self.s, True)
        self.frames = 0

    def close(self):
        if self.s:
            self.lib.snes_free(self.s)
            self.s = None

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()

    def run(self, frames=1):
        for _ in range(frames):
            self.lib.snes_runFrame(self.s)
        self.frames += frames

    # input
    def button(self, player, name, pressed=True):
        self.lib.snes_setButtonState(self.s, player, BUTTONS[name], pressed)

    def plug(self, player, device):
        self.lib.tdp_setDevice(self.s, player, device)

    def mouse(self, player, dx=0, dy=0, buttons=0):
        self.lib.tdp_moveMouse(self.s, player, dx, dy, buttons)

    def mouse_sensitivity(self, player):
        return self.lib.tdp_mouseSensitivity(self.s, player)

    # memory
    def memory(self, which):
        size = ctypes.c_int()
        ptr = self.lib.tdp_memory(self.s, which, ctypes.byref(size))
        return ctypes.string_at(ptr, size.value) if size.value else b""

    def battery(self):
        buf = ctypes.create_string_buffer(len(self.memory(SRAM)))
        n = self.lib.snes_saveBattery(self.s, buf)
        return buf.raw[:n]

    def wram_addr(self, name):
        """Offset in work RAM of a symbol (banks $7E-$7F, or the low 8 KB mirrored in banks $00-$3F)."""
        a = self.syms[name]
        bank, off = a >> 16, a & 0xFFFF
        if bank in (0x7E, 0x7F):
            return (bank - 0x7E) << 16 | off
        if off < 0x2000:
            return off
        raise ValueError(f"{name} at {a:06x} isn't in work RAM")

    def u8(self, name, i=0):
        return self.memory(WRAM)[self.wram_addr(name) + i]

    def u16(self, name, i=0):
        ram, a = self.memory(WRAM), self.wram_addr(name) + 2 * i
        return ram[a] | ram[a + 1] << 8

    def vram_words(self, word_addr, count):
        v = self.memory(VRAM)
        return [v[2 * (word_addr + i)] | v[2 * (word_addr + i) + 1] << 8 for i in range(count)]

    def colour(self, n):
        """CGRAM entry n, a 15-bit colour (0bbbbbgggggrrrrr)."""
        c = self.memory(CGRAM)
        return c[2 * n] | c[2 * n + 1] << 8

    def screen(self):
        """The 256x224 picture as rows of (r, g, b). LakeSnes draws 512x480, each pixel twice each way,
        starting 16 lines down; its default byte order is ?BGR, the main screen's in the second 4 bytes.
        (On the SNES a background with no scroll shows its line y + 1 on line y: the first line isn't shown.)"""
        buf = ctypes.create_string_buffer(512 * 480 * 4)
        self.lib.snes_setPixels(self.s, buf)
        raw = buf.raw
        rows = []
        for y in range(224):
            base = (2 * y + 16) * 2048
            rows.append([(raw[base + 8 * x + 7], raw[base + 8 * x + 6], raw[base + 8 * x + 5])
                         for x in range(256)])
        return rows

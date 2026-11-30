"""The SNES spike (snes/spike): PVSnesLib's output can redraw 4bpp tiles live, set 15-bit colours, keep a
32 KB battery save across a power cycle, and read two pads and the SNES Mouse, run headless in LakeSnes
(snes/lakesnes, with the mouse added) through tests/lakesnes.py."""
import subprocess
import unittest

from lakesnes import KEY, MOUSE, MOUSE_L, MOUSE_R, PAD, ROOT, Snes

ROM = ROOT / "build" / "snes" / "spike.sfc"
MAP, TILES = 0x6800, 0x2000     # VRAM word addresses (spike.c)
GLYPH_A = [0x00, 0x38, 0x44, 0x44, 0x7C, 0x44, 0x44, 0x00]


def tile_words(pixels):
    """8x8 colour numbers -> the 16 VRAM words of a 4bpp tile (planes 0+1, then planes 2+3)."""
    words = []
    for planes in ((0, 1), (2, 3)):
        for y in range(8):
            lo = hi = 0
            for x in range(8):
                c = pixels[y][x]
                lo |= ((c >> planes[0]) & 1) << (7 - x)
                hi |= ((c >> planes[1]) & 1) << (7 - x)
            words.append(lo | hi << 8)
    return words


def rgb(c):
    """A 15-bit colour as LakeSnes draws it at full brightness."""
    return tuple(((c >> s) & 31) << 3 | ((c >> s) & 31) >> 2 for s in (0, 5, 10))


def expected_palette():
    pal = [0x2108] + [(i * 2) | (31 - i * 2) << 10 | i << 5 for i in range(1, 16)]
    pal[12:16] = [0x7C00, 0x03E0, 0x001F, 0x7FFF]
    return pal


def pattern(i):
    return (i & 0xFF) ^ (i >> 8) ^ 0x5A


def boot(battery=None):
    """Switch on and run until the main loop starts (the first boot fills and checks all 32 KB, byte by
    byte in C: about 350 frames)."""
    s = Snes(ROM, battery=battery)
    for _ in range(40):
        s.run(30)
        if s.u16("spk_frame") > 0:
            return s
    raise AssertionError("the spike never reached its main loop")


class SnesSpike(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        subprocess.run(["make", "-C", "snes", "-s"], check=True, cwd=ROOT, capture_output=True)

    def test_header(self):
        h = ROM.read_bytes()[0x7FC0:0x7FE0]   # LoROM: the header ends the first 32 KB bank
        self.assertEqual(h[:21].rstrip(b"\0 "), b"SUPER TYPE DESIGNER")
        self.assertEqual(h[0x15], 0x20, "LoROM, SlowROM")
        self.assertEqual(h[0x16], 0x02, "ROM + RAM + battery")
        self.assertEqual(0x400 << h[0x18], 32 * 1024, "32 KB of save RAM")

    def test_tiles_and_colours(self):
        with boot() as s:
            # tile 1: every colour; tile 2: an A in colour 15; the map puts them on row 2
            self.assertEqual(s.vram_words(TILES + 16, 16), tile_words([[(x + y * 8) & 15 for x in range(8)] for y in range(8)]))
            self.assertEqual(s.vram_words(TILES + 32, 16), tile_words([[15 if GLYPH_A[y] & (0x80 >> x) else 0 for x in range(8)] for y in range(8)]))
            self.assertEqual(s.vram_words(MAP + 2 * 32, 8), [0, 0, 1, 0, 2, 0, 3, 0])
            # 15-bit colours, all 16 of palette 0 (11 is the live one)
            pal = expected_palette()
            got = [s.colour(i) for i in range(16)]
            self.assertEqual(got[:11] + got[12:], pal[:11] + pal[12:])
            # the picture: tile 1 at (16, 16) in its colours. A background with no scroll shows its line y + 1
            # on line y, so screen lines 16-22 are the tile's rows 1-7
            screen = s.screen()
            for row in range(1, 8):
                want = [rgb(s.colour((x + row * 8) & 15)) for x in range(8)]
                self.assertEqual(screen[16 + row - 1][16:24], want, f"tile 1, row {row}")
            paper, white = rgb(0x2108), rgb(0x7FFF)
            self.assertEqual(screen[16][32:40], [paper] * 2 + [white] * 3 + [paper] * 3, "the A's top (row 1) in white")

    def test_live_redraw(self):
        with boot() as s:
            rows, colours = set(), set()
            for _ in range(40):
                s.run(1)
                drawn = s.u16("spk_frame") - 1          # the frame number the loop drew with
                tile = s.vram_words(TILES + 48, 16)
                bar = (drawn >> 2) & 7
                want = [[13 if y == bar else 0 for _ in range(8)] for y in range(8)]
                self.assertEqual(tile, tile_words(want), f"frame {drawn}: the bar on row {bar}")
                self.assertEqual(s.colour(11), drawn & 0x7FFF, "a colour changed every frame")
                rows.add(bar)
                colours.add(s.colour(11))
            self.assertEqual(rows, set(range(8)))
            self.assertEqual(len(colours), 40)

    def test_save_survives_power_cycle(self):
        with boot() as s:
            self.assertEqual(s.u16("spk_boots"), 1)
            self.assertEqual(s.u16("spk_sram_ok"), 1)
            first = s.battery()
        self.assertEqual(len(first), 32 * 1024)
        self.assertEqual(first[:6], b"TDPS\x01\x00")
        self.assertEqual(first[-2:], b"\x01\x00", "the count at the very end too")
        self.assertEqual(first[8:-2], bytes(pattern(i) for i in range(8, 0x8000 - 2)), "all 32 KB, no mirroring")
        with boot(first) as s:                          # switched off and on again, with the battery RAM
            self.assertEqual(s.u16("spk_boots"), 2)
            self.assertEqual(s.u16("spk_sram_ok"), 1, "the 32 KB read back whole")
            second = s.battery()
        self.assertEqual(second[4:6], b"\x02\x00")
        self.assertEqual(second[-2:], b"\x02\x00")
        self.assertEqual(second[8:-2], first[8:-2])

    def test_two_pads(self):
        with boot() as s:
            s.button(1, "right")
            s.button(2, "a")
            s.run(2)
            self.assertEqual(s.u16("spk_pad", 0), KEY["right"])
            self.assertEqual(s.u16("spk_pad", 1), KEY["a"])
            s.button(1, "right", False)
            s.button(1, "start")
            s.button(1, "l")
            s.button(2, "y")
            s.run(2)
            self.assertEqual(s.u16("spk_pad", 0), KEY["start"] | KEY["l"])
            self.assertEqual(s.u16("spk_pad", 1), KEY["a"] | KEY["y"])
            self.assertEqual(s.u8("spk_mouse", 0) | s.u8("spk_mouse", 1), 0, "pads aren't mice")

    def test_mouse(self):
        s = Snes(ROM)
        s.plug(1, MOUSE)                                # in port 1, as Mario Paint has it; a pad in port 2
        for _ in range(40):
            s.run(30)
            if s.u16("spk_frame") > 0:
                break
        with s:
            s.run(2)
            self.assertEqual(s.u8("spk_mouse", 0), 1, "found in port 1")
            self.assertEqual(s.u8("spk_mouse", 1), 0)
            self.assertEqual(s.mouse_sensitivity(1), 0, "PVSnesLib set it to slow when it found it")
            start = s.u16("spk_mx", 0), s.u16("spk_my", 0)
            self.assertEqual(start, (128, 112))
            s.mouse(1, dx=10, dy=-5)
            s.run(2)
            self.assertEqual((s.u16("spk_mx", 0), s.u16("spk_my", 0)), (138, 107))
            self.assertEqual(s.vram_words(MAP + (107 >> 3) * 32 + (138 >> 3), 1), [2], "the cursor tile")
            s.mouse(1, dx=-300, dy=300)                 # more than one report holds: it arrives over 3
            s.run(5)
            self.assertEqual((s.u16("spk_mx", 0), s.u16("spk_my", 0)), (0, 223), "kept on the screen")
            s.mouse(1, buttons=MOUSE_L)
            s.run(2)
            self.assertEqual(s.u8("spk_held", 0), 1, "left")
            s.mouse(1, buttons=MOUSE_R)
            s.run(2)
            self.assertEqual(s.u8("spk_held", 0), 2, "right")
            s.mouse(1, buttons=MOUSE_L | MOUSE_R)
            s.run(2)
            self.assertEqual(s.u8("spk_held", 0), 3, "both")
            s.button(2, "b")                            # the pad in port 2 still reads
            s.run(2)
            self.assertEqual(s.u16("spk_pad", 1), KEY["b"])
            # a second mouse, in port 2
            s.plug(2, MOUSE)
            s.run(2)
            self.assertEqual(s.u8("spk_mouse", 1), 1, "found in port 2")
            s.mouse(2, dx=40, dy=30, buttons=MOUSE_R)
            s.run(2)
            self.assertEqual((s.u16("spk_mx", 1), s.u16("spk_my", 1), s.u8("spk_held", 1)), (168, 142, 2))
            self.assertEqual((s.u16("spk_mx", 0), s.u16("spk_my", 0)), (0, 223), "each mouse its own")
            # unplugged
            s.plug(1, PAD)
            s.run(2)
            self.assertEqual(s.u8("spk_mouse", 0), 0)


if __name__ == "__main__":
    unittest.main()

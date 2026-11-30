"""Colour fonts (Type Designer Deluxe, src/save.h): the colour pool in tools/tdpsave.py and the website's
save.js, and the colour .otf (COLR and CPAL tables added to opentype.js's output), taken apart here with
nothing but struct. Skipped without Node."""
import base64
import json
import shutil
import struct
import subprocess
import tempfile
import unittest
from pathlib import Path

from game import ROOT, glyph_index
import tdpsave  # noqa: E402

NODE = shutil.which("node")
A, B, C, LOWER_A = glyph_index("A"), glyph_index("B"), glyph_index("C"), glyph_index("a")

# A: a bar of ink 1 with ink 2 in the middle, and an ink 3 shadow under it
A_ROWS = bytes([0, 0x70, 0, 0, 0, 0, 0, 0])            # row 1: x = 1, 2, 3
A_PLANE = bytes([0, 0x20, 0x70, 0, 0, 0, 0, 0])         # row 1 x = 2 (ink 2); row 2 x = 1-3 (ink 3)


def save_with_colour():
    one = tdpsave.Slot(name="COLOUR")
    one.glyphs[A] = A_ROWS
    one.planes[A] = A_PLANE
    one.glyphs[B] = bytes([0, 0x40, 0x40, 0, 0, 0, 0, 0])
    one.glyphs[C] = bytes([0, 0x60, 0, 0, 0, 0, 0, 0])
    one.planes[C] = bytes([0, 0x40, 0, 0, 0, 0, 0, 0])   # (made stale below)
    one.inks = [tdpsave.INK_AUTO, 0x16, 0x21]
    two = tdpsave.Slot(name="BLUE")                       # no colour glyphs, but ink 1 is blue
    two.glyphs[LOWER_A] = bytes([0, 0, 0, 0x30, 0x30, 0, 0, 0])
    two.inks = [0x11, 0x16, 0x21]
    three = tdpsave.Slot(name="PLAIN")
    three.glyphs[A] = A_ROWS
    data = bytearray(tdpsave.build([one, two, three]))
    # C's shape changes behind the pool's back (as if the Game Boy game redrew it): its plane is stale
    o = tdpsave.HEADER_SIZE + 266 + C * 8
    data[o + 1] = 0x70
    body = data[tdpsave.HEADER_SIZE : tdpsave.HEADER_SIZE + tdpsave.SLOT_SIZE - 2]
    data[tdpsave.HEADER_SIZE + tdpsave.SLOT_SIZE - 2 : tdpsave.HEADER_SIZE + tdpsave.SLOT_SIZE] = \
        struct.pack("<H", tdpsave.crc16(bytes(body)))
    return bytes(data)


def tables(otf):
    """The font's table directory: tag -> (checksum, offset, length)."""
    n = struct.unpack_from(">H", otf, 4)[0]
    out = {}
    for i in range(n):
        tag, check, off, length = struct.unpack_from(">4sIII", otf, 12 + 16 * i)
        out[tag.decode()] = (check, off, length)
    return out


def checksum(data):
    data = data + bytes(-len(data) % 4)
    return sum(struct.unpack(f">{len(data) // 4}I", data)) & 0xFFFFFFFF


def colr(otf):
    _, off, _ = tables(otf)["COLR"]
    version, nbase, base_off, layer_off, nlayers = struct.unpack_from(">HHIIH", otf, off)
    layers = [struct.unpack_from(">HH", otf, off + layer_off + 4 * k) for k in range(nlayers)]
    return version, {gid: layers[first : first + n]
                     for gid, first, n in (struct.unpack_from(">HHH", otf, off + base_off + 6 * k) for k in range(nbase))}


def cpal(otf):
    _, off, _ = tables(otf)["CPAL"]
    version, entries, palettes, records, rec_off, first = struct.unpack_from(">HHHHIH", otf, off)
    return version, palettes, [struct.unpack_from("4B", otf, off + rec_off + 4 * k) for k in range(entries)]


@unittest.skipUnless(NODE, "Node.js isn't installed")
class Colour(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data = save_with_colour()
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "colour.sav"
            path.write_bytes(cls.data)
            cls.out = json.loads(subprocess.run([NODE, str(ROOT / "tests" / "colour_check.mjs"), str(path)],
                                                capture_output=True, text=True, check=True, cwd=ROOT).stdout)
        cls.otf = [base64.b64decode(s["otf"]) for s in cls.out["slots"]]

    def test_python_reads_the_pool(self):
        save = tdpsave.parse(self.data)
        self.assertTrue(save.pool_ok)
        self.assertEqual(save.stale, 1)                        # C's plane: its shape changed
        one = save.slots[0]
        self.assertEqual(one.planes, {A: A_PLANE})
        self.assertEqual([one.ink(A, x, 1) for x in range(5)], [0, 1, 2, 1, 0])
        self.assertEqual([one.ink(A, x, 2) for x in range(5)], [0, 3, 3, 3, 0])
        self.assertEqual(save.slots[1].inks, [0x11, 0x16, 0x21])
        self.assertEqual(tdpsave.ink_rgb(0x16), 0xF83800)
        self.assertEqual(tdpsave.ink_rgb(tdpsave.INK_AUTO), 0)
        # a save without colour has no pool, and reads as before
        plain = tdpsave.parse(tdpsave.build([tdpsave.Slot(name="X")]))
        self.assertEqual(plain.slots[0].inks, tdpsave.DEFAULT_INKS)
        self.assertEqual(plain.slots[0].planes, {})

    def test_website_reads_the_pool(self):
        self.assertTrue(self.out["poolOk"])
        one, two, three = self.out["slots"]
        self.assertEqual(one["planes"], {str(A): list(A_PLANE)})   # not C: stale
        self.assertEqual(one["inkRowsA"][1][:5], [0, 1, 2, 1, 0])
        self.assertEqual(one["inkRowsA"][2][:5], [0, 3, 3, 3, 0])
        self.assertEqual(one["inks"], [255, 0x16, 0x21])
        self.assertEqual([s["colour"] for s in self.out["slots"]], [True, True, False])
        # A's shape is x 1-3: GB Studio moves it to start at column 1 (dx 0), 5 wide; colour moves with it
        self.assertEqual(one["glyphA"], {"dx": 0, "index": A, "width": 5})

    def test_otf_is_well_formed(self):
        for otf in self.otf:
            dirs = tables(otf)
            for tag, (check, off, length) in dirs.items():
                data = otf[off : off + length]
                if tag == "head":   # its checksum is taken with checkSumAdjustment zeroed
                    data = data[:8] + bytes(4) + data[12:]
                self.assertEqual(check, checksum(data), tag)
            self.assertEqual(checksum(otf), 0xB1B0AFBA)   # the whole file, with head's adjustment
            self.assertEqual(list(dirs), sorted(dirs))    # the directory is sorted by tag

    def test_colour_layers(self):
        one = self.out["slots"][0]
        names = one["names"]
        version, records = colr(self.otf[0])
        self.assertEqual(version, 0)
        base = names.index("uni0041")
        layers = [(names[g], palette) for g, palette in records[base]]
        # back to front: ink 3, ink 1 (AUTO: the text colour, 0xFFFF), ink 2 (palette entry 1)
        self.assertEqual(layers, [("uni0041.ink3", 2), ("uni0041.ink1", 0xFFFF), ("uni0041.ink2", 1)])
        # (a, undrawn, falls back to A, colour and all)
        self.assertEqual(one["areas"], {"uni0041.ink3": 3, "uni0041.ink1": 2, "uni0041.ink2": 1,
                                        "uni0061.ink3": 3, "uni0061.ink1": 2, "uni0061.ink2": 1})
        self.assertEqual(sorted(names[g] for g in records), ["uni0041", "uni0061"])   # B and C (stale) stay plain
        version, palettes, colours = cpal(self.otf[0])
        self.assertEqual((version, palettes), (0, 1))
        self.assertEqual(colours[1], (0x00, 0x38, 0xF8, 0xFF))   # $16 as blue, green, red, alpha
        self.assertEqual(colours[2], (0xFC, 0xBC, 0x3C, 0xFF))   # $21

    def test_ink_one_coloured(self):
        two = self.out["slots"][1]
        names = two["names"]
        _, records = colr(self.otf[1])
        self.assertEqual({names[g]: [(names[l], p) for l, p in layers] for g, layers in records.items()},
                         {"uni0041": [("uni0041.ink1", 0)], "uni0061": [("uni0061.ink1", 0)]})
        # (every drawn glyph, in ink 1's own colour; A falls back to a)
        self.assertEqual(cpal(self.otf[1])[2][0], (0xF8, 0x78, 0x00, 0xFF))   # $11

    def test_no_colour_no_tables(self):
        self.assertNotIn("COLR", tables(self.otf[2]))
        self.assertNotIn("CPAL", tables(self.otf[2]))
        self.assertNotIn("uni0041.ink1", self.out["slots"][2]["names"])


if __name__ == "__main__":
    unittest.main()

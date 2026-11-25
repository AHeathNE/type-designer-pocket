"""Type Designer Deluxe (NES, nes/): the editor draws, switches glyphs and saves in the shared format, which
tools/tdpsave.py reads, and the save survives a power cycle. Played headless in jsnes. Skipped without Node."""
import base64
import json
import shutil
import subprocess
import unittest

from game import ROOT, SANS, SHOTS, glyph_index
import tdpsave  # noqa: E402

NODE = shutil.which("node")
OFF, GUIDE, INK = 0, 4, 8


@unittest.skipUnless(NODE, "Node.js isn't installed")
class Deluxe(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        subprocess.run(["make", "-C", "nes", "-s"], check=True, cwd=ROOT, capture_output=True)
        SHOTS.mkdir(parents=True, exist_ok=True)
        rom = ROOT / "build" / "nes" / "type-designer-deluxe.nes"
        cls.out = json.loads(subprocess.run([NODE, str(ROOT / "tests" / "deluxe_check.mjs"), str(rom), str(SHOTS)],
                                            capture_output=True, text=True, check=True, cwd=ROOT).stdout)

    def test_first_screen(self):
        fresh = self.out["fresh"]
        self.assertEqual(fresh["title"], "      TYPE DESIGNER DELUXE")    # column 6
        self.assertEqual(fresh["name"], " FONT 1")
        self.assertTrue(fresh["header"].endswith("A #65"))
        self.assertEqual(fresh["guideCell"], GUIDE)        # Pocket Sans's A under the canvas (row 1: ..###...)
        self.assertEqual(fresh["inkCell"], OFF)
        self.assertEqual(fresh["strip"], " 8· D")            # the strip page holding A starts at 8
        self.assertEqual(self.out["hintRow"], "        START:SAVE")   # text lands in the right column

    def test_draw_switch_and_save(self):
        self.assertEqual(self.out["drawn"]["cells"], [INK, INK])
        self.assertTrue(self.out["next"].endswith("B #66"))
        self.assertEqual(self.out["saved"].strip().split()[-1], "SAVED")
        self.assertEqual(self.out["back"]["cells"], [INK, INK])     # A kept what was drawn
        self.assertEqual(self.out["reboot"]["cells"], [INK, INK])   # and so did the battery save

    def test_save_is_the_shared_format(self):
        save = tdpsave.parse(base64.b64decode(self.out["sram"]))
        self.assertTrue(save.header_ok)
        slot = save.slots[0]
        self.assertTrue(slot.crc_ok)
        self.assertEqual(slot.name, "FONT 1")
        self.assertEqual(slot.template_id, 0)
        drawn = {i + 32: list(slot.glyphs[i]) for i in range(tdpsave.GLYPHS) if slot.has_ink(i)}
        self.assertEqual(drawn, {ord("A"): [0, 0x60, 0, 0, 0, 0, 0, 0], ord("B"): [0, 0, 0x20, 0, 0, 0, 0, 0]})
        self.assertTrue(all(s.crc_ok for s in save.slots))
        self.assertEqual(len(SANS), 224)   # (the same templates as the Game Boy game)
        self.assertEqual(glyph_index("A"), 33)


if __name__ == "__main__":
    unittest.main()

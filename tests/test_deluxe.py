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
UI, INK_PAL, ACCENT, HINT = 0, 1, 2, 3   # nes/src/deluxe.h PAL_
# NES colour numbers (nes/src/ui.c themes): per palette, the paper then colours 1-3
GREY_BKG = [0x30, 0x10, 0x00, 0x0F, 0x30, 0x10, 0x00, 0x0F, 0x30, 0x10, 0x00, 0x16, 0x30, 0x10, 0x00, 0x00]
GREY_SPR = [0x30, 0x30, 0x00, 0x16, 0x30, 0x30, 0x00, 0x12]
NIGHT_BKG = [0x0F, 0x00, 0x10, 0x30, 0x0F, 0x01, 0x11, 0x30, 0x0F, 0x00, 0x10, 0x2C, 0x0F, 0x00, 0x10, 0x10]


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
        self.assertEqual(fresh["strip"], " 8·  D")            # the strip page holding A starts at 8
        # (from column 8 on: a leading space would mean text landed a column to the right)
        self.assertEqual(fresh["hints"], ["A:INK B:RUB START:SAVE", "SEL:GUIDE SEL+A:COLORS", "SEL+<>:GLYPH"])
        self.assertEqual(self.out["hintRow"], "SEL+<>:GLYPH")

    def test_screen_colours(self):
        # each part of the screen has its own palette (16x16 areas), with no spill between neighbours
        self.assertEqual(self.out["fresh"]["areas"], {
            "title": ACCENT, "stripRef": UI, "stripGlyph": INK_PAL, "stripRef2": UI, "stripGlyph2": INK_PAL,
            "canvas": INK_PAL, "canvasEnd": INK_PAL, "tick": INK_PAL, "panelRef": UI, "preview": INK_PAL,
            "width": UI, "hint": HINT, "message": ACCENT, "belowStrip": UI})
        self.assertEqual(self.out["night"]["areas"], self.out["fresh"]["areas"])   # a theme only swaps colours

    def test_themes(self):
        pal = self.out["fresh"]["palettes"]   # a new save starts on theme 0, GREY
        self.assertEqual(pal[:16], GREY_BKG)
        self.assertEqual(pal[16:24], GREY_SPR)
        green = self.out["green"]
        self.assertEqual(green["message"].split(), ["COLORS", "GREEN"])
        self.assertEqual(green["paper"], 0x39)
        self.assertEqual(green["guideCell"], GUIDE)          # SELECT+A doesn't also switch the guide off
        night = self.out["night"]
        self.assertEqual(night["message"].split(), ["COLORS", "NIGHT"])
        self.assertEqual(night["palettes"][:16], NIGHT_BKG)
        self.assertEqual(self.out["reboot"]["paper"], 0x0F)   # kept in the save
        wrapped = self.out["wrapped"]                         # after CANDY, round to GREY
        self.assertEqual(wrapped["message"].split(), ["COLORS", "GREY"])
        self.assertEqual((wrapped["paper"], wrapped["accent"]), (0x30, 0x16))

    def test_rom_fits(self):
        # nes_header.py refuses a ROM whose code ran past its bank (the linker doesn't)
        import nes_header
        self.assertEqual(nes_header.check_map((ROOT / "build" / "nes" / "type-designer-deluxe-raw.map").read_text()), [])
        too_full = ("_CODE                  0000C000    0000366E =       13934. bytes (REL,CON)\n"
                    "_HOME                  0000F66E    00000BD8 =        3032. bytes (REL,CON)\n")
        self.assertEqual(nes_header.check_map(too_full), ["_HOME ends at $10246, past $FFFA: 588 bytes too many"])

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
        self.assertEqual(save.theme, 3)   # NIGHT, in the header byte the Game Boy game uses for its themes
        drawn = {i + 32: list(slot.glyphs[i]) for i in range(tdpsave.GLYPHS) if slot.has_ink(i)}
        self.assertEqual(drawn, {ord("A"): [0, 0x60, 0, 0, 0, 0, 0, 0], ord("B"): [0, 0, 0x20, 0, 0, 0, 0, 0]})
        self.assertTrue(all(s.crc_ok for s in save.slots))
        self.assertEqual(len(SANS), 224)   # (the same templates as the Game Boy game)
        self.assertEqual(glyph_index("A"), 33)


if __name__ == "__main__":
    unittest.main()

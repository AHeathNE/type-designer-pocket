"""The website's Type Designer Deluxe player (web/js/nes.js, deluxe.html): the ROM runs, draws, plays sound,
takes both players' buttons and reports the save once the game has written it. With no page: a fake canvas
and AudioContext (tests/deluxe_web_check.mjs). Skipped without Node."""
import json
import shutil
import subprocess
import unittest

from game import ROOT

NODE = shutil.which("node")


@unittest.skipUnless(NODE, "Node.js isn't installed")
class DeluxeWeb(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        subprocess.run(["make", "-C", "nes", "-s"], check=True, cwd=ROOT, capture_output=True)
        rom = ROOT / "build" / "nes" / "type-designer-deluxe.nes"
        cls.out = json.loads(subprocess.run([NODE, str(ROOT / "tests" / "deluxe_web_check.mjs"), str(rom)],
                                            capture_output=True, text=True, check=True, cwd=ROOT).stdout)

    def test_draws(self):
        drawn = self.out["drawn"]
        self.assertGreater(drawn["puts"], 100)              # a picture every frame
        self.assertEqual(drawn["size"], [256, 240])
        self.assertEqual(drawn["paper"][3], 255)            # opaque
        self.assertGreater(sum(drawn["paper"][:3]), 600)    # GREY's paper: near white
        self.assertEqual(drawn["border"], [0, 0, 0, 255])   # (jsnes blacks out the top 8 lines, as many TVs hide them)

    def test_sound(self):
        self.assertGreater(self.out["played"]["buffers"], 100)   # a buffer a frame
        self.assertEqual(self.out["played"]["gaps"], 0)            # each right after the last: no clicks
        self.assertGreater(self.out["blip"], 1)                  # a menu move makes a sound

    def test_two_players_and_the_save(self):
        self.assertEqual(self.out["savesAtBoot"], 1)        # the new save, once formatted
        self.assertTrue(self.out["savedAfterDrawing"])
        fonts = self.out["fonts"]
        self.assertTrue(all(f["crcOk"] for f in fonts))     # reported only once the game had re-sealed it
        self.assertEqual(fonts[0]["A"][1], 0x40)            # player 1's A, (1,1)
        self.assertEqual(fonts[1]["A"][1], 0x20)            # player 2's, (2,1), on keys of their own
        self.assertEqual(self.out["held"], ["a"])
        self.assertEqual(self.out["released"], [0, 0])
        self.assertEqual(self.out["reloaded"], 0x20)        # a save given to a new game is the one it plays


if __name__ == "__main__":
    unittest.main()

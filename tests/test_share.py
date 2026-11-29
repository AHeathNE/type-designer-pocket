"""SHARE (QR): the font leaves the cartridge as QR codes that a phone opens as links to the website.

Each test boots the game with a font in the save, opens SHARE from the character map, reads every code off
the emulated screen with a QR decoder (zxing-cpp, as a phone's camera would), then feeds the links to the
website's decoder (tests/share_check.mjs) and checks the font that comes out is the one in the save.
"""
import json
import random
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from PIL import Image
import zxingcpp

from game import FONTS, ROM, ROOT, SANS, SHOTS, Game, glyph_index
import tdpsave  # noqa: E402

sys.path.insert(0, str(ROOT / "tools"))
import font2js  # noqa: E402

URL = "https://aheathne.github.io/type-designer-pocket/f/#"
SERIF, CLASSIC = FONTS["pocket-serif"], FONTS["classic-8x8"]
MENU_SHARE = 6


class Share(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp())
        self.rom = self.tmp / ROM.name
        self.ram = Path(str(self.rom) + ".ram")
        shutil.copy(ROM, self.rom)

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    def boot(self, slot):
        self.ram.write_bytes(tdpsave.build([slot]))
        game = Game(self.rom)
        game.open_slot(1)
        return game

    def scan(self, game):
        """Read the code on screen, like a phone camera: the screen image, scaled up, through zxing."""
        img = game.gb.screen.image.convert("RGB").resize((640, 576), Image.NEAREST)
        found = zxingcpp.read_barcodes(img)
        self.assertEqual(len(found), 1, "one QR code on screen")
        return found[0].text

    def share(self, game):
        """Open SHARE, scan every code, step back to the first; return the links."""
        game.map_menu(MENU_SHARE)
        game.settle()
        first = self.scan(game)
        urls = [first]
        while True:
            game.press("a")
            game.settle()
            url = self.scan(game)
            if url == first:
                return urls
            urls.append(url)
            self.assertLess(len(urls), 16)

    def decode(self, urls):
        out = subprocess.run(["node", str(ROOT / "tests" / "share_check.mjs"), *urls],
                             capture_output=True, text=True, check=True).stdout
        return json.loads(out)

    def assertSameFont(self, got, slot):
        self.assertEqual(got["name"], slot.name.rstrip())
        self.assertEqual(got["templateId"], slot.template_id)
        self.assertEqual(got["spaceWidth"], slot.space_width)
        self.assertEqual(got["widths"], list(slot.widths))
        self.assertEqual([bytes(g) for g in got["glyphs"]], [bytes(g) for g in slot.glyphs])

    # ---- tests ----

    def test_traced_font_with_widths(self):
        """A font drawn over its guide with a few changes: small, so few codes. Widths and the name come too."""
        random.seed(7)
        glyphs = []
        for i in range(tdpsave.GLYPHS):
            g = bytearray(SANS[i]) if i < 95 else bytearray(8)
            if i < 95 and any(g):
                g[random.randrange(8)] ^= 1 << random.randrange(8)
            glyphs.append(bytes(g))
        slot = tdpsave.Slot(name="TRACED", template_id=0, space_width=3, glyphs=glyphs)
        slot.widths[glyph_index("i")] = 3
        slot.widths[glyph_index("W")] = 8
        game = self.boot(slot)
        urls = self.share(game)
        for u in urls:
            self.assertTrue(u.startswith(URL), u)
        got = self.decode(urls)
        self.assertEqual(got["count"], len(urls))
        self.assertLessEqual(len(urls), 3)
        self.assertSameFont(got, slot)
        SHOTS.mkdir(parents=True, exist_ok=True)
        game.gb.screen.image.convert("RGB").resize((480, 432), Image.NEAREST).save(SHOTS / "share-qr.png")

    def test_full_font_no_guide(self):
        """All 223 glyphs, on NO GUIDE: each glyph is still compared with whichever guide font is closest, so
        Classic 8x8's own shapes cost a byte each. Parts can be scanned in any order."""
        slot = tdpsave.Slot(name="CLASSIC ALL", template_id=0xFF, glyphs=[bytes(g) for g in CLASSIC])
        game = self.boot(slot)
        urls = self.share(game)
        self.assertEqual(len(urls), 3)
        random.seed(1)
        random.shuffle(urls)
        self.assertSameFont(self.decode(urls), slot)

    def test_blackout(self):
        """Every cell the guide doesn't use, and none that it does: the inverted guide makes it cheap."""
        glyphs = [bytes(255 ^ b for b in SANS[i]) if 0 < i < 95 else bytes(8) for i in range(tdpsave.GLYPHS)]
        slot = tdpsave.Slot(name="BLACKOUT", template_id=0, glyphs=glyphs)
        urls = self.share(self.boot(slot))
        self.assertEqual(len(urls), 2)
        self.assertSameFont(self.decode(urls), slot)

    def test_biggest_font(self):
        """Noise in all 223 glyphs, like nothing: the most codes a font can need, still under the limit of 16."""
        random.seed(3)
        glyphs = [bytes(random.randrange(1, 255) for _ in range(8)) if i != 95 else bytes(8)
                  for i in range(tdpsave.GLYPHS)]
        slot = tdpsave.Slot(name="NOISE", template_id=0xFF, glyphs=glyphs)
        urls = self.share(self.boot(slot))
        self.assertEqual(len(urls), 14)
        self.assertSameFont(self.decode(urls), slot)

    def test_other_guide_and_back_to_map(self):
        """Serif drawn over the Serif guide, every page; B goes back to a working character map."""
        glyphs = [bytes(g) for g in SERIF]
        slot = tdpsave.Slot(name="MY SERIF ", template_id=1, glyphs=glyphs)
        game = self.boot(slot)
        before = game.screen()
        urls = self.share(game)
        self.assertEqual(len(urls), 2)   # identical to its guide: a byte per glyph, 223 glyphs in two codes
        self.assertSameFont(self.decode(urls), slot)
        game.press("b")
        game.wait_map()
        game.settle()
        self.assertEqual(game.screen(), before)
        game.open_editor()                       # the editor's tiles are back too

    def test_busy_dots(self):
        """Dots blink under MAKING QR CODES, and in the side panel while the next code is worked out."""
        slot = tdpsave.Slot(name="DOTS", template_id=0xFF, glyphs=[bytes(g) for g in CLASSIC])
        game = self.boot(slot)
        game.press("start")
        for _ in range(MENU_SHARE):
            game.press("down")
        game.gb.button_press("a")
        game.tick(2)
        game.gb.button_release("a")
        seen = set()
        for _ in range(240):
            game.tick()
            if game.text(8).strip() == "MAKING QR CODES":
                seen.add(game.text(10).strip())
        self.assertEqual(seen, {"", ".", "..", "..."})
        game.settle()
        blank = {game.tile(x, 7) for x in (17, 18, 19)}
        self.assertEqual(len(blank), 1)              # the panel's dots are off once the next code is ready
        game.press("left")                           # the code before: worked out now, with the dots
        panel = set()
        for _ in range(60):
            game.tick()
            panel.add(tuple(game.tile(x, 7) for x in (17, 18, 19)))
        self.assertGreater(len(panel), 1)
        game.settle()
        self.assertEqual({game.tile(x, 7) for x in (17, 18, 19)}, blank)   # blank again

    def test_templates_js_up_to_date(self):
        self.assertEqual((ROOT / "web" / "js" / "templates.js").read_text(), font2js.render(),
                         "run: python3 tools/font2js.py web/js/templates.js")


if __name__ == "__main__":
    unittest.main()

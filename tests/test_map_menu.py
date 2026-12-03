"""The character map follows the design order, and CLEAR FONT wipes the font."""
import shutil
import tempfile
import unittest
from pathlib import Path

from game import ROM, SANS, Game, glyph_index
import tdpsave  # noqa: E402

MENU_ORDER, MENU_CLEAR = 3, 8


class MapMenu(unittest.TestCase):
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
        game.settle()
        return game

    def drawn(self, chars, name="FONT 1", width=None):
        slot = tdpsave.Slot(name=name, template_id=0)
        for ch in chars:
            slot.glyphs[glyph_index(ch)] = bytes(SANS[glyph_index(ch)])
        if width:
            slot.widths[glyph_index(chars[0])] = width
        return slot

    def code(self, game):
        return game.text(15)[6:10]

    def test_grid_follows_the_order(self):
        game = self.boot(self.drawn("h"))
        self.assertEqual(game.text(0)[:12], "BASIC 32-126")
        game.press("start")
        for _ in range(MENU_ORDER):
            game.press("down")
        game.press("a")                                          # A-Z -> CONTROL, the menu stays open
        game.settle()
        game.press("b")
        game.settle()
        self.assertEqual(game.text(0)[:14], "ORDER: CONTROL")
        self.assertEqual(game.text(0)[17:], "1/3")
        game.map_menu(2)                                         # NEXT GLYPH: n, the first of the order
        game.settle()
        self.assertEqual(self.code(game), "#110")
        game.press("right")
        game.press("right")                                      # n o h in CONTROL; n o p in A-Z
        self.assertEqual(self.code(game), "#104")
        # the grid's own tiles agree: cell 2 holds h, which is drawn, so it shows ink
        self.assertEqual(game.bg_tile(game.tile(4, 3))[0], SANS[glyph_index("h")])
        # the third cell is the cursor's one, and the page holds 95 places: 6 rows of 16
        for _ in range(95 - 3):
            game.press("right")
        self.assertEqual(game.text(0)[17:], "1/3")
        game.press("right")
        game.settle()
        self.assertEqual(game.text(0)[17:], "2/3")
        game.shot("map-order-page2")

    def test_a_z_is_the_sheet(self):
        game = self.boot(self.drawn("n"))
        game.press("right")
        self.assertEqual(self.code(game), "#66 ")                # A, then B
        game.press("select")
        self.assertEqual(game.text(0)[:15], "SYMBOLS 128-191")

    def test_clear_font(self):
        slot = self.drawn("noH", name="KEEPME", width=5)
        slot.space_width = 6
        game = self.boot(slot)
        self.assertIn("DRAWN 3/95", game.text(16))
        game.map_menu(MENU_CLEAR)
        game.settle()
        self.assertEqual(game.win_text(1 + MENU_CLEAR + 1, 16).lstrip("| "), "A:ERASE B:NO")
        game.press("b")                                          # backs out: nothing changes
        game.settle()
        game.press("b")
        game.settle()
        self.assertIn("DRAWN 3/95", game.text(16))
        game.map_menu(MENU_CLEAR)
        game.press("a")                                          # confirmed
        game.settle()
        self.assertIn("DRAWN 0/95", game.text(16))
        game.power_off()
        saved = tdpsave.parse(self.ram.read_bytes()).slots[0]
        self.assertEqual(saved.name.rstrip(), "KEEPME")          # the name and guide stay
        self.assertEqual(saved.template_id, 0)
        self.assertTrue(all(g == bytes(8) for g in saved.glyphs))
        self.assertTrue(all(w == 0xFF for w in saved.widths))    # widths are automatic again


if __name__ == "__main__":
    unittest.main()

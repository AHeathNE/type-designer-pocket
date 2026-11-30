"""Type Designer Deluxe (NES, nes/): the title, fonts, new-font and editor screens, the editor's menu tools,
colour themes and sound, and the save in the shared format (tools/tdpsave.py reads it), kept across a power
cycle. Played headless in jsnes (tests/deluxe_check.mjs). Skipped without Node."""
import base64
import json
import shutil
import subprocess
import unittest

from game import FONTS, ROOT, SANS, SHOTS, glyph_index
import tdpsave  # noqa: E402

NODE = shutil.which("node")
OFF, GUIDE = 0, 4
INK, INK2, INK3 = 13, 17, 21   # the editor's colour cells (TILE_COLOUR - TILE_CANVAS + (ink - 1) * 4)
DUO_INK = 8                    # the split screen shows any ink as ink
UI, INK_PAL, ACCENT, HINT = 0, 1, 2, 3   # nes/src/deluxe.h PAL_
FONT_PAL = 3                             # the editor's palette 3: the font's own inks
# NES colour numbers (nes/src/ui.c themes): per palette, the paper then colours 1-3
GREY_BKG = [0x30, 0x10, 0x00, 0x0F, 0x30, 0x10, 0x00, 0x0F, 0x30, 0x10, 0x00, 0x16, 0x30, 0x10, 0x00, 0x00]
GREY_SPR = [0x30, 0x30, 0x00, 0x16, 0x30, 0x30, 0x00, 0x12]
NIGHT_BKG = [0x0F, 0x00, 0x10, 0x30, 0x0F, 0x01, 0x11, 0x30, 0x0F, 0x00, 0x10, 0x2C, 0x0F, 0x00, 0x10, 0x10]
# in the editor: palette 3 holds the font's inks (AUTO: the theme's ink), and each cursor is its ink's colour
GREY_EDITOR = GREY_BKG[:12] + [0x30, 0x0F, 0x16, 0x21]
GREY_EDITOR_SPR = [0x30, 0x30, 0x00, 0x0F, 0x30, 0x30, 0x00, 0x0F]
NIGHT_EDITOR = NIGHT_BKG[:12] + [0x0F, 0x30, 0x16, 0x21]
TEMPLATE_SERIF = 1


def rows(*cells):
    """A glyph's 8 rows from (x, y) pixels."""
    out = [0] * 8
    for x, y in cells:
        out[y] |= 0x80 >> x
    return out


@unittest.skipUnless(NODE, "Node.js isn't installed")
class Deluxe(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        subprocess.run(["make", "-C", "nes", "-s"], check=True, cwd=ROOT, capture_output=True)
        SHOTS.mkdir(parents=True, exist_ok=True)
        rom = ROOT / "build" / "nes" / "type-designer-deluxe.nes"
        cls.out = json.loads(subprocess.run([NODE, str(ROOT / "tests" / "deluxe_check.mjs"), str(rom), str(SHOTS)],
                                            capture_output=True, text=True, check=True, cwd=ROOT).stdout)
        cls.save = tdpsave.parse(base64.b64decode(cls.out["sram"]))

    # ---- title and fonts ----

    def test_title(self):
        title = self.out["title"]
        self.assertEqual(title["name"].strip(), "TYPE DESIGNER DELUXE")
        self.assertEqual(title["start"].strip(), "PRESS START")
        self.assertEqual(title["sound"].split(), [">", "SOUND", "ON"])
        self.assertEqual(title["colors"].split(), ["COLORS", "GREY"])
        self.assertEqual(title["areas"], {"letters": INK_PAL, "name": ACCENT, "settings": UI, "hint": HINT})
        self.assertEqual(self.out["titleGreen"], {"colors": "         > COLORS  GREEN", "paper": 0x39})
        self.assertEqual(self.out["titleGrey"].split(), [">", "COLORS", "GREY"])   # Left goes back
        self.assertEqual(self.out["soundOff"], {"text": "         > SOUND   OFF", "mute": 1})   # header byte 8
        self.assertEqual(self.out["soundOn"]["mute"], 0)

    def test_fonts_screen(self):
        fonts = self.out["fonts"]
        self.assertEqual(fonts["slot1"].split(), [">", "FONT", "1", "0/95"])
        self.assertEqual(fonts["guide1"].strip(), "POCKET SANS")
        self.assertEqual(fonts["slot2"].split(), ["FONT", "2", "0/95"])
        self.assertEqual([h.strip() for h in fonts["hints"]], ["A:OPEN  START:NEW FONT", "B:TITLE SELECT:2 PLAYERS"])
        self.assertEqual((fonts["az"], fonts["name"]), (INK_PAL, ACCENT))   # each font's A-Z in its ink colours
        later = self.out["fonts2"]   # after drawing A, B and C and switching the guide
        self.assertEqual(later["slot1"].split(), [">", "FONT", "1", "3/95"])
        self.assertEqual(later["guide1"].strip(), "POCKET SERIF")

    def test_new_font(self):
        new = self.out["newFont"]
        self.assertEqual(new["title"].strip(), "NEW FONT IN SLOT 2")
        self.assertEqual(new["guide"].split(), [">", "GUIDE", "<", "POCKET", "SANS", ">"])
        self.assertEqual(new["start"].split(), ["START", "<", "EMPTY", ">"])
        self.assertEqual(new["preview"], INK_PAL)
        self.assertEqual(self.out["copyIt"].split(), [">", "START", "<", "COPY", "IT", ">"])
        self.assertEqual(self.out["newEditor"]["name"].strip(), "FONT 2")
        # a font is there now, so it asks before starting again: Pocket Sans inks 221 of the 223 characters
        self.assertEqual(self.out["confirm"], "ERASE 221? A:YES B:NO")
        self.assertEqual(self.out["unconfirmed"], "A:CREATE  B:CANCEL")
        self.assertEqual(self.out["backToFonts"].strip(), "B:TITLE SELECT:2 PLAYERS")

    # ---- editor ----

    def test_first_screen(self):
        fresh = self.out["fresh"]
        self.assertEqual(fresh["title"], "      TYPE DESIGNER DELUXE")    # column 6
        self.assertEqual(fresh["name"], " FONT 1")
        self.assertTrue(fresh["header"].endswith("A #65"))
        self.assertEqual(fresh["guideCell"], GUIDE)        # Pocket Sans's A under the canvas (row 1: ..###...)
        self.assertEqual(fresh["inkCell"], OFF)
        self.assertEqual(fresh["strip"], " 8·  D")          # the strip page holding A starts at 8
        # (from column 8 on: a leading space would mean text landed a column to the right)
        self.assertEqual(fresh["hints"], ["A:DRAW B:RUB START:MENU", "SEL:GUIDE  SEL+UP:INK",
                                          "SEL<>:GLYPH SEL+B:UNDO"])
        # the menu down the right, in columns 25-30 (0 and 31 are hidden on many TVs); A has no FROM source
        self.assertEqual([m.strip() for m in fresh["menu"]], ["UNDO", "COPY", "PASTE", "FLIP H", "FLIP V", "NUDGE",
                                                              "WIDTH", "CLEAR", "FROM -", "GUIDE", "INKS",
                                                              "FONTS"])
        self.assertTrue(all(len(m) <= 7 for m in fresh["menu"]))

    def test_draw_and_switch(self):
        self.assertEqual(self.out["drawn"]["cells"], [INK, INK])
        self.assertTrue(self.out["drawn"]["width"].endswith("W4"))   # ink in columns 1-2, plus a column each side
        self.assertTrue(self.out["next"].endswith("B #66"))
        self.assertEqual(self.out["back"]["cells"], [INK, INK])      # A kept what was drawn
        self.assertEqual(self.out["reboot"]["cells"], [INK, INK])    # and so did the battery save
        self.assertTrue(self.out["reboot"]["header"].endswith("A #65"))

    def test_menu(self):
        self.assertEqual(self.out["menuOpen"], {"hints": ["UP/DOWN:CHOOSE A:DO", "TAKE BACK A STROKE", "B:CLOSE"],
                                                "first": ">UNDO"})
        self.assertEqual(self.out["menuDown"]["hints"][1], "COPY THIS GLYPH")   # says what the choice does
        self.assertEqual(self.out["menuDown"]["second"], ">COPY")
        self.assertEqual(self.out["menuClosed"]["first"], " UNDO")
        self.assertEqual(self.out["menuClosed"]["hints"][0], "A:DRAW B:RUB START:MENU")

    def test_tools(self):
        # B has one pixel at (2,2); it's copied, pasted onto C, then C is turned about
        self.assertEqual(self.out["copied"], "COPIED")
        self.assertEqual(self.out["fromLabel"], " FROM O")   # C starts from O
        self.assertEqual(self.out["pasted"], {"msg": "PASTED", "cell": INK})
        self.assertEqual(self.out["flipH"], [OFF, INK])                 # (2,2) -> (5,2)
        self.assertEqual(self.out["flipV"], [GUIDE, INK])               # (5,2) -> (5,5); C's guide shows again
        self.assertEqual(self.out["undone"], {"msg": "UNDONE", "cells": [INK, GUIDE]})   # SELECT+B
        self.assertEqual(self.out["nudgeHint"], "D-PAD:NUDGE  A:OK")
        self.assertEqual(self.out["nudged"], {"cells": [INK, GUIDE], "hint": "A:DRAW B:RUB START:MENU"})   # -> (4,2)
        self.assertEqual(self.out["cleared"], {"msg": "CLEARED", "cell": OFF})
        self.assertEqual(self.out["menuUndo"], {"msg": "UNDONE", "cell": INK})
        self.assertEqual(self.out["fromFail"], "SOURCE NOT DRAWN")
        self.assertEqual(self.out["fromOk"]["msg"], "STARTED FROM IT")   # in the copied font, O is there

    def test_width(self):
        auto = self.out["widthAuto"]
        self.assertEqual((auto["width"], auto["hint"]), ("W3", "<>:WIDTH B:AUTO A:OK"))
        # the dashed lines: where the glyph starts (column 3: its ink is column 4) and where the next one would
        self.assertEqual(auto["marks"], [8 * 8 + 3 * 16 - 1, 8 * 8 + 6 * 16 - 1])
        wider = self.out["widthSet"]
        self.assertEqual(wider["width"], "W4*")   # * marks a fixed width
        self.assertEqual(wider["marks"], [111, 111 + 4 * 16])
        self.assertEqual(self.out["widthDone"]["hint"], "A:DRAW B:RUB START:MENU")
        self.assertGreaterEqual(self.out["widthDone"]["marks"], 239)   # the lines are put away

    def test_guide_font(self):
        self.assertEqual(self.out["guideBefore"], "GUIDE: POCKET SANS")
        self.assertEqual(self.out["guideAfter"], {"hint": "GUIDE: POCKET SERIF", "open": ">GUIDE"})   # stays open

    # ---- colour ----

    def test_screen_colours(self):
        # each part of the screen has its own palette (16x16 areas), with no spill between neighbours
        self.assertEqual(self.out["fresh"]["areas"], {
            "title": ACCENT, "stripRef": UI, "stripGlyph": INK_PAL, "stripRef2": UI, "stripGlyph2": INK_PAL,
            "canvas": INK_PAL, "canvasEnd": INK_PAL, "tick": INK_PAL, "panelRef": UI, "preview": FONT_PAL,
            "width": UI, "menu": UI, "hint": UI, "message": ACCENT, "belowStrip": UI})
        self.assertEqual(self.out["night"]["areas"], self.out["fresh"]["areas"])   # a theme only swaps colours

    def test_themes(self):
        pal = self.out["fresh"]["palettes"]   # a new save starts on theme 0, GREY
        self.assertEqual(pal[:16], GREY_EDITOR)
        self.assertEqual(pal[16:24], GREY_EDITOR_SPR)
        self.assertEqual(self.out["green"], {"message": "COLORS GREEN", "paper": 0x39})
        night = self.out["night"]
        self.assertEqual(night["message"], "COLORS NIGHT")
        self.assertEqual(night["palettes"][:16], NIGHT_EDITOR)
        self.assertEqual(self.out["reboot"]["paper"], 0x0F)   # kept in the save
        self.assertEqual(self.out["wrapped"], {"message": "COLORS GREY", "paper": 0x30, "accent": 0x16})

    # ---- sound ----

    def test_sound(self):
        sound = self.out["sound"]
        self.assertEqual(sound["idle"], 0)
        self.assertGreater(sound["move"], 1)   # a menu move on the title blips
        self.assertEqual(sound["muted"], 0)    # and nothing once SOUND is OFF

    # ---- the save ----

    def test_save_is_the_shared_format(self):
        save = self.save
        self.assertTrue(save.header_ok)
        self.assertTrue(all(s.crc_ok for s in save.slots))   # every change re-sealed
        self.assertEqual(save.active, 1)   # the font made last
        self.assertEqual(save.theme, 3)    # NIGHT, in the header byte the Game Boy game uses for its themes
        self.assertEqual(save.mute, 0)
        first = save.slots[0]
        self.assertEqual(first.name, "FONT 1")
        self.assertEqual(first.template_id, TEMPLATE_SERIF)   # the menu's GUIDE
        drawn = {i + 32: list(first.glyphs[i]) for i in range(tdpsave.GLYPHS) if first.has_ink(i)}
        self.assertEqual(drawn, {ord("A"): rows((1, 1), (2, 1)), ord("B"): rows((2, 2)),
                                 ord("C"): rows((4, 2))})
        self.assertEqual(first.widths[glyph_index("C")], 4)   # fixed in width mode
        self.assertEqual(first.widths[glyph_index("A")], tdpsave.AUTO)
        second = save.slots[1]
        self.assertEqual((second.name, second.template_id), ("FONT 2", 0))
        sans = FONTS["pocket-sans"]
        # a copy of Pocket Sans, with C started from O
        self.assertEqual(list(second.glyphs[glyph_index("C")]), list(sans[glyph_index("O")]))
        self.assertEqual(list(second.glyphs[glyph_index("B")]), list(sans[glyph_index("B")]))
        self.assertEqual(sum(second.has_ink(i) for i in range(tdpsave.GLYPHS)), 221)
        self.assertEqual(save.slots[2].name, "FONT 3")
        self.assertEqual(len(SANS), 224)   # (the same templates as the Game Boy game)

    # ---- two players ----

    def test_two_players_screen(self):
        rows = [r.strip() for r in self.out["two"]["rows"]]
        self.assertEqual(rows, ["2 PLAYERS", "> MODE      < SIDE BY SIDE >", "YOUR OWN FONTS, NO CLOCK",
                                "P1 FONT   < FONT 1       >", "P2 FONT   < FONT 2       >", "LETTERS     -",
                                "ROUNDS      -", "TIME        -", "UP/DOWN:CHOOSE  <>:CHANGE", "A:PLAY  B:BACK"])
        settings = [r.strip() for r in self.out["headSettings"]]
        self.assertEqual(settings, ["MODE      < HEAD TO HEAD >", "SAME LETTER, BEAT THE CLOCK",
                                    "LETTERS   < A-Z          >", "ROUNDS    < 5            >",
                                    "> TIME      < 5S           >"])
        relay = [r.strip() for r in self.out["relaySettings"]]
        self.assertEqual(relay, ["> MODE      < RELAY        >", "ONE FONT, TAKE TURNS", "P2 FONT     -"])

    def test_side_by_side(self):
        side = self.out["side"]
        self.assertEqual(side["title"].strip(), "SIDE BY SIDE")
        self.assertEqual(side["names"].split(), ["P1", "FONT", "1", "P2", "FONT", "2"])
        self.assertEqual(side["glyphs"].split(), ["A", "#65", "A", "#65"])
        self.assertEqual([h.strip() for h in side["hints"]], ["A:INK B:RUB SEL:GUIDE", "SEL<>:GLYPH SEL+B:UNDO",
                                                              "P1 START:BACK"])
        self.assertEqual(side["canvases"], [INK_PAL, INK_PAL])
        self.assertTrue(all(y < 239 for y in side["cursors"]))   # both cursors showing
        drawn = self.out["sideDrawn"]
        self.assertEqual(drawn["glyphs"].split(), ["A", "#65", "B", "#66"])   # each side picks its own glyph
        self.assertEqual((drawn["p1"], drawn["p2"]), ([DUO_INK], [DUO_INK]))
        self.assertEqual(self.out["sideUndo"], OFF)
        self.assertEqual(self.out["sideBack"].strip(), "2 PLAYERS")

    def test_head_to_head(self):
        self.assertEqual(self.out["countdown"].strip(), "3")
        first = self.out["head1"]
        self.assertEqual(first["round"], "1/5")
        self.assertEqual(first["status"].split(), ["*0", "*0"])
        self.assertTrue(all(y < 239 for y in first["cursors"]))
        self.assertEqual(first["blank"], OFF)   # starts blank, guide off
        self.assertEqual(first["bar"], 108)     # the clock bar starts full (TILE_BAR + 8)
        self.assertEqual(self.out["head1Empty"], "DRAW SOMETHING FIRST")
        second = self.out["head2"]
        self.assertEqual((second["round"], second["status"].split()), ("2/5", ["*1", "*0"]))   # P1 was first
        self.assertEqual(self.out["head3"]["round"], "3/5")   # the clock ran out on round 2
        results = self.out["headResults"]
        self.assertEqual([r.strip() for r in results["rows"][:3]], ["HEAD TO HEAD", "P1 *1    P2 *0", "P1 WINS!"])
        self.assertEqual(results["glyphs"], INK_PAL)
        self.assertEqual(results["hint"].strip(), "A:PLAY AGAIN  B:DONE")
        again = self.out["again"]   # PLAY AGAIN: a new game, scores back to nothing
        self.assertEqual((again["round"], again["countdown"], again["status"].split()), ("1/5", "3", ["*0", "*0"]))

    def test_head_to_head_save(self):
        # stopped in round 3: three letters, shuffled; what has ink is in each player's own font
        row = self.out["headResults"]["rows"][3]
        letters = [row[1], row[9], row[17]]
        self.assertTrue(all(ch.isupper() for ch in letters))
        self.assertEqual(len(set(letters)), 3)
        save = tdpsave.parse(base64.b64decode(self.out["twoSram"]))
        p1, p2 = save.slots[0], save.slots[1]
        first, second, third = (glyph_index(ch) for ch in letters)
        # (the letters are shuffled, from when A was pressed; this run's are O, J, F. A and B are drawn in the
        # other modes too, so they'd hold other drawings)
        if not set(letters) & {"A", "B"}:
            self.assertEqual(list(p1.glyphs[first]), rows((1, 1)))    # round 1: both drew
            self.assertEqual(list(p2.glyphs[first]), rows((1, 1)))
            self.assertEqual(list(p1.glyphs[second]), rows((1, 1)))   # round 2: only P1, then the clock ran out
            self.assertFalse(p2.has_ink(second))
            self.assertFalse(p1.has_ink(third))                       # stopped in round 3 before drawing

    def test_relay(self):
        first = self.out["relay1"]
        self.assertEqual(first["status"].strip(), "YOUR GO")
        self.assertLess(first["cursors"][0], 239)
        self.assertGreaterEqual(first["cursors"][1], 239)   # P2 waits: no cursor
        self.assertEqual(self.out["relay1P2"], OFF)          # and their buttons do nothing
        second = self.out["relay2"]
        self.assertEqual(second["glyphs"].split(), ["A", "#65", "B", "#66"])   # P1 shows the A just drawn
        self.assertEqual(second["status"].strip(), "YOUR GO")
        self.assertGreaterEqual(second["cursors"][0], 239)
        self.assertLess(second["cursors"][1], 239)
        self.assertEqual(second["waiting"], DUO_INK)
        self.assertEqual(self.out["relay3"].split(), ["C", "#67", "B", "#66"])
        self.assertEqual([r.strip() for r in self.out["relayResults"]],
                         ["RELAY", "ONE FONT BY TWO", "A·1     B·2     C·1"])   # the glyph, then who drew it

    def test_together(self):
        together = self.out["together"]
        self.assertTrue(together["header"].endswith("A #65"))
        self.assertLess(together["p2"], 239)                  # P2's cursor is up from the start
        self.assertEqual(self.out["togetherCells"], [INK, INK])
        self.assertEqual(self.out["p2Leaves"], {"msg": "PLAYER 2 LEAVES", "sprite": 240})
        self.assertEqual(self.out["p2Joins"]["msg"], "PLAYER 2 JOINS")
        self.assertLess(self.out["p2Joins"]["sprite"], 239)
        self.assertEqual(self.out["p2Undo"], {"cell": OFF, "kept": INK, "msg": "UNDONE"})

    def test_two_player_save(self):
        save = tdpsave.parse(base64.b64decode(self.out["twoSram"]))
        self.assertTrue(save.header_ok)
        self.assertTrue(all(s.crc_ok for s in save.slots))   # both players' fonts re-sealed
        p1, p2 = save.slots[0], save.slots[1]
        # FONT 1: SIDE BY SIDE's A (1,1), RELAY's B by P2 (1,2), and TOGETHER's (4,6) and (1,2) on A
        self.assertEqual(list(p1.glyphs[glyph_index("A")]), rows((1, 1), (1, 2), (4, 6)))
        self.assertEqual(list(p1.glyphs[glyph_index("B")]), rows((1, 2)))
        self.assertFalse(p1.has_ink(glyph_index("C")))      # RELAY stopped before C was drawn
        # FONT 2: P2's side of SIDE BY SIDE
        self.assertEqual(list(p2.glyphs[glyph_index("A")]), rows((2, 1)))
        self.assertEqual(list(p2.glyphs[glyph_index("B")]), rows((2, 1)))
        self.assertFalse(any(save.slots[2].has_ink(i) for i in range(tdpsave.GLYPHS)))

    # ---- colour ----

    def test_colour_drawing(self):
        self.assertEqual(self.out["ink2"], {"msg": "INK 2", "cursor": 0x16})   # the cursor takes the ink's colour
        self.assertEqual(self.out["ink3Cursor"], 0x21)
        inked = self.out["inked"]
        self.assertEqual(inked["cells"], [INK, INK2, INK3, INK3])
        self.assertEqual(inked["attrs"], [FONT_PAL, FONT_PAL, INK_PAL])   # inked cells in the font's palette
        self.assertEqual(inked["fontPal"], [0x30, 0x0F, 0x16, 0x21])      # paper, AUTO (GREY's ink), red, sky blue
        self.assertEqual(inked["strip"], [INK_PAL, FONT_PAL])             # @ undrawn, A in colour
        self.assertEqual(self.out["toggled"], GUIDE)   # A on the same ink rubs it out (Pocket Sans's A shows)

    def test_inks_menu(self):
        inks = self.out["inks"]
        self.assertEqual(inks["lines"], [" INK 1  · AUTO", " INK 2  · $16", ">INK 3  · $21"])   # on the ink in use
        self.assertEqual((inks["msg"], inks["swatch"]), ("<>:COLOR A:OK", FONT_PAL))
        self.assertEqual(self.out["inkChanged"], {"line": ">INK 3  · $31", "fontPal": 0x31, "cursor": 0x31})
        self.assertEqual(self.out["ink1Changed"], {"line": ">INK 1  · $3C", "fontPal": 0x3C})
        self.assertEqual(self.out["inksClosed"], {"hint": "A:DRAW B:RUB START:MENU", "swatch": UI})

    def test_colour_tools(self):
        self.assertEqual(self.out["flipped"], [INK, INK2, INK3])     # FLIP H moves the colour too
        self.assertEqual(self.out["unflipped"], [INK, INK2, INK3])
        self.assertEqual(self.out["pastedColour"], [INK2, INK3])
        self.assertEqual(self.out["poolAfterPaste"], 2)              # A and B have colour
        self.assertEqual(self.out["poolAfterClear"], 1)              # CLEAR: B's entry goes
        self.assertEqual(self.out["colourBack"], [INK2, INK3])       # and A's is read back from the pool

    def test_colour_save(self):
        save = tdpsave.parse(base64.b64decode(self.out["colourSram"]))
        self.assertTrue(save.pool_ok)
        self.assertEqual(save.stale, 0)
        a = save.slots[0]
        self.assertEqual(a.inks, [tdpsave.INK_AUTO, 0x16, 0x31])
        self.assertEqual(list(a.glyphs[glyph_index("A")]), rows((1, 1), (2, 1)))   # the shape: inks 1 and 2
        self.assertEqual(list(a.planes[glyph_index("A")]), rows((2, 1), (1, 2), (2, 2)))   # ink 2, ink 3 x2
        self.assertEqual([a.ink(glyph_index("A"), x, 1) for x in range(3)], [0, 1, 2])
        self.assertEqual([a.ink(glyph_index("A"), x, 2) for x in range(3)], [0, 3, 3])
        self.assertNotIn(glyph_index("B"), a.planes)
        self.assertFalse(a.has_ink(glyph_index("B")))
        # SIDE BY SIDE drew (3,3) in ink 1 and kept the colour
        side = tdpsave.parse(base64.b64decode(self.out["sideSram"])).slots[0]
        self.assertEqual(self.out["sideShows"], DUO_INK)
        self.assertEqual(list(side.glyphs[glyph_index("A")]), rows((1, 1), (2, 1), (3, 3)))
        self.assertEqual(list(side.planes[glyph_index("A")]), rows((2, 1), (1, 2), (2, 2)))
        # a new font forgets the slot's colour, and its inks go back to the defaults
        new = tdpsave.parse(base64.b64decode(self.out["newSram"]))
        self.assertTrue(new.pool_ok)
        self.assertEqual(new.slots[0].planes, {})
        self.assertEqual(new.slots[0].inks, tdpsave.DEFAULT_INKS)

    def test_rom_fits(self):
        # nes_header.py refuses a ROM whose code ran past its bank (the linker doesn't)
        import nes_header
        self.assertEqual(nes_header.check_map((ROOT / "build" / "nes" / "type-designer-deluxe-raw.map").read_text()), [])
        too_full = ("_CODE                  0000C000    0000366E =       13934. bytes (REL,CON)\n"
                    "_HOME                  0000F66E    00000BD8 =        3032. bytes (REL,CON)\n")
        self.assertEqual(nes_header.check_map(too_full), ["_HOME ends at $10246, past $FFFA: 588 bytes too many"])
        banked = "_CODE_1                00018000    00004100 =       16640. bytes (REL,CON)\n"
        self.assertEqual(nes_header.check_map(banked), ["_CODE_1 ends at bank 1 $C100, past $C000: 256 bytes too many"])
        ram = "_BSS                   0000031B    00000587 =        1415. bytes (REL,CON)\n"   # D3 before the fix
        self.assertEqual(nes_header.check_map(ram), ["_BSS ends at $08A2, past $0800: 162 bytes too many"])


if __name__ == "__main__":
    unittest.main()

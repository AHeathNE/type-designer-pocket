// Type Designer Deluxe (NES): shared declarations.
#ifndef DELUXE_H
#define DELUXE_H

#include <gbdk/platform.h>
#include <stdint.h>
#include "../../src/save.h"   // the save layout, shared with the Game Boy game and tools/tdpsave.py

// Background tiles (GBDK's NES port: 256 BG tiles; 128-255 are shared with sprites, which use 0-127 here).
// 0-127 are each screen's own: the editor's are
//   0-23     the glyph strip: your glyphs
//   24       the actual-size preview
//   32-55    the strip's reference characters, for codes 128-255 (ASCII ones use the UI font)
//   56       the editor header's reference character, for codes 128-255
//   57       the menu's START FROM source
// the fonts screen's 0-77 (A-Z of each slot), the new-font screen's 0-94 (its preview).
//   128-222  UI text in Pocket Sans (code c at 128 + c - 32; 128 is blank)
//   224-235  canvas cells: state * 4 + corner
//   236      guide tick
//   237-248  colour canvas cells, in the font's palette: (ink - 1) * 4 + corner
#define TILE_UI(c) (128u + (uint8_t)(c) - 32u)
#define TILE_BLANK 128u
#define TILE_CANVAS 224u
#define TILE_TICK 236u
#define TILE_COLOUR 237u
#define CELL_OFF 0
#define CELL_GUIDE 1
#define CELL_INK 2

// Background palettes (a palette covers a 16x16 pixel area; colour 0 of each is the shared paper)
#define PAL_UI 0       // text and the strip's reference characters
#define PAL_INK 1      // your drawing: the canvas, the strip's glyphs, the actual-size preview
#define PAL_ACCENT 2   // the title, the font name and messages
#define PAL_HINT 3     // the button hints
#define PAL_FONT 3     // in the editor: the font's own three ink colours (the hints use PAL_UI there)

// Sprite tiles
#define SPR_CORNER 0
#define SPR_BAR 1
#define SPR_MARK 2   // width mode's dashed lines
#define SPR_BOX 3    // the split screen's cursor: a box round one 8x8 cell

// Guide fonts (template_id in the save)
#define TEMPLATE_COUNT 3
#define TEMPLATE_NONE 0xFF

// ---- input (main.c): this frame's buttons, presses, releases, and d-pad moves with auto-repeat ----
// RAM only the screen being shown needs (the NES has 2 KB, nearly all used): the editor's undo history and
// canvas cache, the split screen's glyphs and undo. A screen's enter() sets up its part.
#define SCREEN_RAM 192
extern uint8_t screen_ram[SCREEN_RAM];

#define J_DPAD (J_UP | J_DOWN | J_LEFT | J_RIGHT)
extern uint8_t keys, pressed, released, moves;        // player 1
extern uint8_t keys2, pressed2, released2, moves2;    // player 2
extern uint8_t frame;                                 // counts frames (for the random letters)

// ---- banks (see the Makefile) ----
#define FONT_BANK 0   // the template fonts and the editor; the other screens are in bank 1

// ---- screens: each has enter() and update(), which returns the next screen or SCR_STAY. They live in
// switchable banks, so they're BANKED: called through GBDK's trampoline, which maps their bank in ----
enum { SCR_STAY, SCR_TITLE, SCR_FONTS, SCR_NEW, SCR_EDITOR, SCR_TWO, SCR_DUO, SCR_RESULTS };
void title_enter(void) BANKED;
uint8_t title_update(void) BANKED;
void fonts_enter(void) BANKED;
uint8_t fonts_update(void) BANKED;
extern uint8_t new_slot;   // the slot the new-font screen starts again
void newfont_enter(void) BANKED;
uint8_t newfont_update(void) BANKED;
void editor_enter(void) BANKED;
uint8_t editor_update(void) BANKED;
extern uint8_t editor_p2;   // player 2 starts joined (TOGETHER)

// ---- two players (twop.c: the choices; duo.c: the split screen and results) ----
enum { MODE_TOGETHER, MODE_SIDE, MODE_HEAD, MODE_RELAY, TWO_MODES };
extern uint8_t two_mode, two_slot[2], two_seconds, two_rounds;
extern uint8_t two_list[52], two_count;   // the characters to draw, in order (glyph indexes)
void two_build_list(void);   // (bank 1: twop.c, called from duo.c in the same bank) the letters, from the settings
void twop_enter(void) BANKED;
uint8_t twop_update(void) BANKED;
void duo_enter(void) BANKED;
uint8_t duo_update(void) BANKED;
void results_enter(void) BANKED;
uint8_t results_update(void) BANKED;

// ---- sound (sound.c) ----
enum { SFX_MOVE, SFX_OK, SFX_BACK, SFX_INK, SFX_ERASE, SFX_ERROR,
       SFX_COUNT, SFX_GO, SFX_TICK, SFX_NEXT, SFX_DONE,   // timed rounds: 3-2-1, GO, last seconds, next, over
       SFX_COUNT_ALL };
void sound_init(void);
void sfx(uint8_t id);      // start an effect (nothing when sound is off)
void sound_update(void);   // once per frame
void sound_apply(void);    // after the sound setting changes

// ---- save (nsave.c): the fonts live in battery RAM at $6000 and are edited there ----
extern uint8_t nsave_status;   // SAVE_OK, SAVE_NEW or SAVE_DAMAGED (save.h), for the active slot
void nsave_init(void);
FontSlot *nsave_slot(uint8_t i);
uint8_t nsave_slot_ok(uint8_t i);   // its checksum passes
uint8_t nsave_active(void);
FontSlot *active_slot(void);
void nsave_select(uint8_t i);       // make slot i the active one (kept in the header)
void nsave_reset(uint8_t tmpl, uint8_t copy);   // start the active slot again
void nsave_seal(void);              // re-seal the active slot after changing it in place (over the next frames)
void nsave_seal_slot(uint8_t i);    // ... or slot i
void nsave_tick(void);              // once a frame: carry on re-sealing
void nsave_flush(void);             // finish re-sealing now
uint8_t slot_has_ink(uint8_t i);
// write glyph i (its rows and colour plane, which may be 0 for none) into the active slot or any slot, and
// re-seal it: 0 if the colour didn't fit (the pool is full; the rows are written anyway)
uint8_t commit_glyph(uint8_t i, const uint8_t *rows, const uint8_t *plane);
uint8_t commit_glyph_to(uint8_t slot, uint8_t i, const uint8_t *rows, const uint8_t *plane);
uint8_t nsave_plane(uint8_t slot, uint8_t glyph, uint8_t *out);   // its colour plane (0s and 0 if none)
uint8_t nsave_ink(uint8_t slot, uint8_t k);                      // ink k (0-2)'s NES colour, or INK_AUTO
void nsave_set_ink(uint8_t slot, uint8_t k, uint8_t colour);
uint8_t nsave_pool_used(void);                                   // colour glyphs kept, of POOL_MAX
uint8_t nsave_theme(void);
void nsave_set_theme(uint8_t t);   // written to the header straight away
uint8_t nsave_sound(void);         // 1: on
void nsave_set_sound(uint8_t on);

// ---- screen (ui.c) ----
void ui_init(void);
void screen_begin(void);                    // display off, screen cleared, sprites hidden
void screen_end(const char *const *map);    // colours (see screen_colors; 0: already set), display on
void text(uint8_t x, uint8_t y, const char *s);
void text_pad(uint8_t x, uint8_t y, const char *s, uint8_t width);
void text_num(uint8_t x, uint8_t y, uint8_t n);   // up to 3 digits, padded with spaces to 3
void tile_from(uint8_t tile, const uint8_t *ink, const uint8_t *guide);   // either may be 0
void tile_colour(uint8_t tile, const uint8_t *rows, const uint8_t *plane);  // a colour glyph: inks 1-3 as colours 1-3
void tile_solid(uint8_t tile, uint8_t colour);                             // every pixel colour 0-3
uint8_t ref_tile(uint8_t i, uint8_t spare);   // character i in Pocket Sans: a UI tile, or drawn into spare
const uint8_t *template_rows(uint8_t tmpl, uint8_t i);   // a template font's glyph i (a copy, valid until
                                                         // the next call), or 0 (no guide)
const char *template_name(uint8_t tmpl);    // up to 12 characters
uint8_t template_next(uint8_t tmpl);        // SANS, SERIF, 8X8, none, round again
uint8_t rows_width(const uint8_t *rows, uint8_t width_setting, uint8_t space);   // GB Studio's width
uint8_t rows_left(const uint8_t *rows);     // the first inked column (1 when empty)
void theme_apply(void);                 // load the saved theme's palettes
uint8_t ink_colour(uint8_t c);          // a font ink's NES colour, INK_AUTO as the theme's ink
void font_palette(uint8_t slot);        // PAL_FONT: the font's inks
void cursor_ink(uint8_t p, uint8_t c);  // player p's cursor (sprite palette p) in NES colour c (or INK_AUTO)
void theme_step(int8_t dir);            // next (1) or previous (-1) theme, saved
const char *theme_name(void);
void screen_colors(const char *const *rows);   // 15 rows of 16 digits: the palette of each 16x16 area

#endif

// Type Designer Deluxe (NES): shared declarations.
#ifndef DELUXE_H
#define DELUXE_H

#include <gbdk/platform.h>
#include <stdint.h>
#include "../../src/save.h"   // the save layout, shared with the Game Boy game and tools/tdpsave.py

// Background tiles (GBDK's NES port: 256 BG tiles; 128-255 are shared with sprites, which use 0-127 here)
//   0-23     the glyph strip: your glyphs
//   24       the actual-size preview
//   32-55    the strip's reference characters, for codes 128-255 (ASCII ones use the UI font)
//   56       the editor header's reference character, for codes 128-255
//   128-222  UI text in Pocket Sans (code c at 128 + c - 32; 128 is blank)
//   224-235  canvas cells: state * 4 + corner
//   236      guide tick
#define TILE_UI(c) (128u + (uint8_t)(c) - 32u)
#define TILE_BLANK 128u
#define TILE_CANVAS 224u
#define TILE_TICK 236u
#define CELL_OFF 0
#define CELL_GUIDE 1
#define CELL_INK 2

// Background palettes (a palette covers a 16x16 pixel area; colour 0 of each is the shared paper)
#define PAL_UI 0       // text and the strip's reference characters
#define PAL_INK 1      // your drawing: the canvas, the strip's glyphs, the actual-size preview
#define PAL_ACCENT 2   // the title, the font name and messages
#define PAL_HINT 3     // the button hints

// Sprite tiles
#define SPR_CORNER 0
#define SPR_BAR 1

// ---- save (nsave.c): the font lives in battery RAM at $6000 and is edited there ----
#define SAVE_DAMAGED 2
extern uint8_t nsave_status;   // SAVE_OK, SAVE_NEW or SAVE_DAMAGED (save.h)
void nsave_init(void);
FontSlot *active_slot(void);
uint8_t slot_has_ink(uint8_t i);
uint8_t nsave_theme(void);
void nsave_set_theme(uint8_t t);   // written to the header straight away
void commit_glyph(uint8_t i, const uint8_t *rows);   // write glyph i into the active slot and re-seal it

// ---- screen (ui.c) ----
void ui_init(void);
void text(uint8_t x, uint8_t y, const char *s);
void text_pad(uint8_t x, uint8_t y, const char *s, uint8_t width);
void text_num(uint8_t x, uint8_t y, uint8_t n);
void tile_from(uint8_t tile, const uint8_t *ink, const uint8_t *guide);   // either may be 0
uint8_t ref_tile(uint8_t i, uint8_t spare);   // character i in Pocket Sans: a UI tile, or drawn into spare
const uint8_t *template_rows(uint8_t tmpl, uint8_t i);   // a template font's glyph i, or 0 (no guide)
void theme_apply(void);                 // load the saved theme's palettes
void theme_step(void);                  // next theme, saved
const char *theme_name(void);
void screen_colors(const char *const *rows);   // 15 rows of 16 digits: the palette of each 16x16 area

#endif

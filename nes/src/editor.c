#pragma bank 0   // a switchable bank: its screen functions are BANKED (see the Makefile)
// Type Designer Deluxe (NES): the editor. The glyphs down the side, the drawing in the middle, the tools on
// the right.
//
//  row 2         TYPE DESIGNER DELUXE
//  row 3         font name, SAVE CHECK! if a checksum failed
//  rows 5-27     the glyph strip, every other row: 2 columns of 12 (reference character, then yours), in
//                columns 1-2 and 5-6 so the two sit in different 16x16 colour areas
//  rows 6-21     the canvas, columns 8-23 (a glyph pixel is 2x2 tiles, one colour area); guide ticks in column 7
//  rows 6-8      right: reference character, code, width, actual-size preview
//  rows 10-20    right: the menu (START), always shown; > marks the choice while it's open, and the hints
//                say what it does
//  rows 23-25    hints; row 27 a message line
//  colours: see screen_map below
//
//  Player 1: D-pad move · A paint with the chosen ink (toggles; hold and move to keep painting) · B erase ·
//  SELECT tap guide on/off · SELECT + Left/Right previous/next glyph · SELECT + Up/Down choose the ink ·
//  SELECT + B undo · SELECT + A next colour theme · START menu: undo, copy, paste, flip, nudge, width, clear,
//  start from, guide font, inks (their colours), back to the fonts
//
//  Colour (src/save.h): a pixel is off or ink 1 (the shape), ink 2 (inside the shape) or ink 3 (outside it).
//  `glyph` holds the shape, `plane` the colour bits. Inked canvas cells and the glyphs in the strip use the
//  font's own palette (PAL_FONT); the cursor takes the colour of the ink it paints with.
//
//  Player 2 (TOGETHER, or START on pad 2 at any time): their own cursor in their own colour on the same
//  canvas · D-pad move · A paint · B erase · SELECT + Up/Down their ink · SELECT + B undo · START leave.
//  Player 1 keeps the menu and the glyph choice.
//
//  Every change is written to the battery save when the stroke ends (A and B both up, on both pads) or the
//  tool is done.
#include <string.h>
#include "deluxe.h"
#include "../../src/from.h"   // START FROM's table, shared with the Game Boy game

#define CANVAS_X 8
#define CANVAS_Y 6
#define STRIP_Y 5
#define STRIP_LEN 24          // glyphs shown in the strip at once
#define PREVIEW_TILE 24
#define STRIP_REF_TILE 32     // + k: reference characters for codes 128-255
#define HEADER_REF_TILE 56
#define FROM_TILE 57
#define RIGHT_X 25
#define MENU_Y 10
#define HINT_Y 23
#define MSG_Y 27
#define MSG_FRAMES 90
#define UNDO_MAX 8            // power of two (each step is the shape and the plane: 16 bytes)
#define SWATCH_TILE 58        // + k: ink k + 1, solid (the INKS menu)
#define MARK_SPRITE 8         // sprites 8-15 the start line, 16-23 the advance line
#define P2_SPRITE 24          // sprites 24-27 player 2's cursor, in sprite palette 1

enum { MODE_DRAW, MODE_MENU, MODE_NUDGE, MODE_WIDTH, MODE_INKS };
enum { M_UNDO, M_COPY, M_PASTE, M_FLIPH, M_FLIPV, M_NUDGE, M_WIDTH, M_CLEAR, M_FROM, M_GUIDE, M_INKS, M_FONTS,
       MENU_COUNT };
// (columns 0 and 31 are hidden on many TVs, and in jsnes: everything stays in columns 1-30)
static const char *const menu_labels[MENU_COUNT] = {
    "UNDO", "COPY", "PASTE", "FLIP H", "FLIP V", "NUDGE", "WIDTH", "CLEAR", "FROM", "GUIDE", "INKS", "FONTS"};
static const char *const menu_about[MENU_COUNT] = {   // the hint line while the item is chosen
    "TAKE BACK A STROKE", "COPY THIS GLYPH", "PASTE THE COPY HERE", "MIRROR LEFT TO RIGHT",
    "MIRROR TOP TO BOTTOM", "MOVE THE WHOLE GLYPH", "SET ITS WIDTH IN TEXT", "EMPTY THIS GLYPH",
    "COPY IN A RELATED GLYPH", 0, "PICK THE INK COLORS", "BACK TO YOUR FONTS"};

static uint8_t current = 'A' - FIRST_CODE;   // glyph index (code - 32), never 95 (code 127)
static uint8_t glyph[8];                     // the glyph being drawn: its shape (inks 1 and 2)
static uint8_t plane[8];                     // ... and its colour bits (inks 2 and 3)
static uint8_t ink = 1, p2_ink = 1;          // the ink each player paints with (1-3)
static uint8_t inks_sel;                     // the INKS menu's chosen ink (0-2)
static uint8_t dirty, guide = 1, select_combo, stroke_pending;
static uint8_t cx = 1, cy = 1, paint, msg_timer, ed_mode, menu_sel;
uint8_t editor_p2;                           // player 2 is drawing too
static uint8_t p2x = 6, p2y = 6, p2_paint;
static uint8_t strip_page;
static uint8_t undo_top, undo_count;
#define UNDO_ROW(k) (screen_ram + (uint8_t)(k) * 16)  // undo step k: shape, plane (the screen's RAM, deluxe.h)
static uint8_t clip[16], has_clip;
// the state each canvas cell shows (0xFF: not drawn yet). GBDK sends screen writes through a buffer that
// empties each frame, and the main loop waits while it's full: redrawing all 64 cells takes 8 frames, during
// which buttons aren't read. So only the cells that change are sent.
#define shown (screen_ram + UNDO_MAX * 16)      // [64]

static void menu_draw_from(void);

// ---- the glyph strip ----

// glyph indexes in strip order: 0-94 (codes 32-126), then 96-223 (128-255)
static uint8_t pos_of(uint8_t i) { return i < UNUSED_GLYPH ? i : i - 1; }
static uint8_t index_at(uint8_t pos) { return pos < UNUSED_GLYPH ? pos : pos + 1; }
#define STRIP_TOTAL (GLYPH_COUNT - 1)

static void strip_cell(uint8_t k, uint8_t *x, uint8_t *y) {
    *x = 1 + 4 * (k / 12);
    *y = STRIP_Y + 2 * (k % 12);
}

// tile k of the strip: your glyph in its colours (the font's palette), or the guide in the light colour while
// it's undrawn (the canvas palette)
static void strip_glyph(uint8_t k, uint8_t i) {
    const uint8_t *rows = (i == current) ? glyph : active_slot()->glyphs[i];
    uint8_t pl[8], x, y, any, r;
    if (i == current) memcpy(pl, plane, 8);
    else nsave_plane(nsave_active(), i, pl);
    any = 0;
    for (r = 0; r < 8; r++) any |= rows[r] | pl[r];
    strip_cell(k, &x, &y);
    set_bkg_attribute_xy_nes16x16((x + 1) >> 1, y >> 1, any ? PAL_FONT : PAL_INK);
    if (any) tile_colour(k, rows, pl);
    else tile_from(k, 0, template_rows(active_slot()->template_id, i));
}

// A new strip page is drawn one cell a frame (strip_step, from editor_update): a whole page is up to 48
// tiles, which would hold up the buttons for 10 frames (see `shown` above).
static uint8_t strip_next = STRIP_LEN;

static void strip_step(void) {
    uint8_t k = strip_next, x, y, pos, i;
    if (k >= STRIP_LEN) return;
    strip_next++;
    strip_cell(k, &x, &y);
    pos = strip_page * STRIP_LEN + k;
    if (pos >= STRIP_TOTAL) {
        set_bkg_tile_xy(x, y, TILE_BLANK);
        set_bkg_tile_xy(x + 1, y, TILE_BLANK);
        return;
    }
    i = index_at(pos);
    set_bkg_tile_xy(x, y, ref_tile(i, STRIP_REF_TILE + k));
    strip_glyph(k, i);
    set_bkg_tile_xy(x + 1, y, k);
}

static void draw_strip(void) {
    strip_next = 0;
}

static void place_strip_bars(void) {
    uint8_t x, y, k = pos_of(current) % STRIP_LEN;
    strip_cell(k, &x, &y);
    x = (x + 1) * 8 + DEVICE_SPRITE_PX_OFFSET_X;
    y = y * 8 + DEVICE_SPRITE_PX_OFFSET_Y;
    move_sprite(4, x, y - 8);
    move_sprite(5, x, y + 8);
}

// ---- canvas ----

// a pixel's ink: 0 off, 1 (the shape), 2 (inside it), 3 (outside it)
static uint8_t pix(uint8_t x, uint8_t y) {
    uint8_t shape = (glyph[y] >> (7 - x)) & 1, extra = (plane[y] >> (7 - x)) & 1;
    return shape ? (extra ? 2 : 1) : (extra ? 3 : 0);
}

// shown states: 0 off, 1 guide, 2-4 inks 1-3. An inked cell is in the font's palette, the others the canvas's.
static void draw_cell(uint8_t x, uint8_t y) {
    const uint8_t *g = guide ? template_rows(active_slot()->template_id, current) : 0;
    uint8_t c = pix(x, y), state, was, base, t[4];
    if (c) state = 1 + c;
    else if (g && ((g[y] >> (7 - x)) & 1)) state = CELL_GUIDE;
    else state = CELL_OFF;
    was = shown[y * 8 + x];
    if (was == state) return;
    shown[y * 8 + x] = state;
    if ((was >= 2 && was != 0xFF) != (state >= 2) || was == 0xFF)
        set_bkg_attribute_xy_nes16x16(CANVAS_X / 2 + x, CANVAS_Y / 2 + y, state >= 2 ? PAL_FONT : PAL_INK);
    base = state >= 2 ? TILE_COLOUR + (state - 2) * 4 : TILE_CANVAS + state * 4;
    t[0] = base; t[1] = base + 1; t[2] = base + 2; t[3] = base + 3;
    set_bkg_tiles(CANVAS_X + 2 * x, CANVAS_Y + 2 * y, 2, 2, t);
}

static void draw_canvas(void) {
    uint8_t x, y;
    for (y = 0; y < 8; y++)
        for (x = 0; x < 8; x++) draw_cell(x, y);
}

static void place_cursor(void) {
    uint8_t x = (CANVAS_X + 2 * cx) * 8 + DEVICE_SPRITE_PX_OFFSET_X;
    uint8_t y = (CANVAS_Y + 2 * cy) * 8 + DEVICE_SPRITE_PX_OFFSET_Y;
    move_sprite(0, x, y);
    move_sprite(1, x + 8, y);
    move_sprite(2, x, y + 8);
    move_sprite(3, x + 8, y + 8);
}

static void place_cursor2(void) {
    uint8_t x = (CANVAS_X + 2 * p2x) * 8 + DEVICE_SPRITE_PX_OFFSET_X;
    uint8_t y = (CANVAS_Y + 2 * p2y) * 8 + DEVICE_SPRITE_PX_OFFSET_Y;
    move_sprite(P2_SPRITE, x, y);
    move_sprite(P2_SPRITE + 1, x + 8, y);
    move_sprite(P2_SPRITE + 2, x, y + 8);
    move_sprite(P2_SPRITE + 3, x + 8, y + 8);
}

static void hide_cursor2(void) {
    uint8_t i;
    for (i = P2_SPRITE; i < P2_SPRITE + 4; i++) hide_sprite(i);
}

static void hide_cursor(void) {
    uint8_t i;
    for (i = 0; i < 4; i++) hide_sprite(i);
}

static uint8_t glyph_width(void) {
    return rows_width(glyph, active_slot()->widths[current], active_slot()->space_width);
}

static void draw_width(void) {
    text(RIGHT_X + 2, 8, "W");
    text_num(RIGHT_X + 3, 8, glyph_width());
    set_bkg_tile_xy(RIGHT_X + 4, 8, active_slot()->widths[current] != WIDTH_AUTO ? TILE_UI('*') : TILE_BLANK);
}

static void draw_preview(void) {
    tile_colour(PREVIEW_TILE, glyph, plane);
    strip_glyph(pos_of(current) % STRIP_LEN, current);
    draw_width();
}

static void draw_header(void) {
    set_bkg_tile_xy(RIGHT_X, 6, ref_tile(current, HEADER_REF_TILE));
    text(RIGHT_X + 2, 6, "#");
    text_num(RIGHT_X + 3, 6, FIRST_CODE + current);
    set_bkg_tile_xy(RIGHT_X, 8, PREVIEW_TILE);
}

static void hints(const char *a, const char *b, const char *c) {
    text_pad(CANVAS_X, HINT_Y, a, 24);
    text_pad(CANVAS_X, HINT_Y + 1, b, 24);
    text_pad(CANVAS_X, HINT_Y + 2, c, 24);
}

static void draw_hints(void) {
    if (ed_mode == MODE_MENU) {
        hints("UP/DOWN:CHOOSE A:DO", "", "B:CLOSE");
        if (menu_sel == M_GUIDE) {   // "GUIDE: POCKET SANS"
            text(CANVAS_X, HINT_Y + 1, "GUIDE:");
            text(CANVAS_X + 7, HINT_Y + 1, template_name(active_slot()->template_id));
        } else {
            text(CANVAS_X, HINT_Y + 1, menu_about[menu_sel]);
        }
    } else if (ed_mode == MODE_NUDGE) hints("D-PAD:NUDGE  A:OK", "", "");
    else if (ed_mode == MODE_WIDTH) hints("<>:WIDTH B:AUTO A:OK", "", "");
    else if (ed_mode != MODE_INKS) hints("A:DRAW B:RUB START:MENU", "SEL:GUIDE  SEL+UP:INK", "SEL<>:GLYPH SEL+B:UNDO");
}

static void message(const char *s) {
    text_pad(CANVAS_X, MSG_Y, s, 16);
    msg_timer = MSG_FRAMES;
    sfx(SFX_OK);
}

static void fail(const char *s) {   // a message for something that can't be done
    message(s);
    sfx(SFX_ERROR);
}

// ---- glyphs ----

static void commit(void) {
    if (!dirty) return;
    if (!commit_glyph(current, glyph, plane)) fail("COLOR STORE FULL");   // (the shape is saved anyway)
    dirty = 0;
}

static void open_glyph(uint8_t i) {
    uint8_t page;
    current = i;
    memcpy(glyph, active_slot()->glyphs[i], 8);
    nsave_plane(nsave_active(), i, plane);
    undo_count = 0;   // undo history belongs to one glyph
    page = pos_of(i) / STRIP_LEN;
    if (page != strip_page) {
        strip_page = page;
        draw_strip();
    }
    place_strip_bars();
    draw_header();
    draw_canvas();
    draw_preview();
    menu_draw_from();
}

static void step_glyph(int8_t dir) {
    uint8_t pos = pos_of(current);
    commit();
    if (dir < 0) pos = pos ? pos - 1 : STRIP_TOTAL - 1;
    else pos = pos + 1 < STRIP_TOTAL ? pos + 1 : 0;
    open_glyph(index_at(pos));
}

static void snapshot(void) {
    memcpy(UNDO_ROW(undo_top), glyph, 8);
    memcpy(UNDO_ROW(undo_top) + 8, plane, 8);
    undo_top = (undo_top + 1) & (UNDO_MAX - 1);
    if (undo_count < UNDO_MAX) undo_count++;
}

// the whole glyph changed (undo, paste, flip, nudge, clear, start from): redraw and save it
static void glyph_changed(void) {
    dirty = 1;
    draw_canvas();
    draw_preview();
    commit();
}

static void undo(void) {
    if (!undo_count) {
        fail("NOTHING TO UNDO");
        return;
    }
    undo_top = (undo_top - 1) & (UNDO_MAX - 1);
    undo_count--;
    memcpy(glyph, UNDO_ROW(undo_top), 8);
    memcpy(plane, UNDO_ROW(undo_top) + 8, 8);
    glyph_changed();
    message("UNDONE");
}

// set a pixel to ink c (0: off)
static void set_pix(uint8_t x, uint8_t y, uint8_t c) {
    uint8_t bit = 0x80 >> x;
    if (pix(x, y) == c) return;
    if (stroke_pending) {
        snapshot();
        stroke_pending = 0;
    }
    if (c == 1 || c == 2) glyph[y] |= bit;
    else glyph[y] &= ~bit;
    if (c >= 2) plane[y] |= bit;
    else plane[y] &= ~bit;
    sfx(c ? SFX_INK : SFX_ERASE);
    dirty = 1;
    draw_cell(x, y);
    draw_preview();
}

// ---- whole-glyph tools (the Game Boy game's, src/editor.c) ----

// (each on 8 rows: the tools call them for the shape and the plane)
static void flip_h_rows(uint8_t *g) {
    uint8_t r, b, out, i;
    for (r = 0; r < 8; r++) {
        b = g[r];
        out = 0;
        for (i = 0; i < 8; i++) {
            out = (out << 1) | (b & 1);
            b >>= 1;
        }
        g[r] = out;
    }
}

static void flip_v_rows(uint8_t *g) {
    uint8_t r, t;
    for (r = 0; r < 4; r++) {
        t = g[r];
        g[r] = g[7 - r];
        g[7 - r] = t;
    }
}

static void nudge_rows(uint8_t *g, uint8_t dir) {
    uint8_t r;
    if (dir & J_LEFT) for (r = 0; r < 8; r++) g[r] <<= 1;
    if (dir & J_RIGHT) for (r = 0; r < 8; r++) g[r] >>= 1;
    if (dir & J_UP) { for (r = 0; r < 7; r++) g[r] = g[r + 1]; g[7] = 0; }
    if (dir & J_DOWN) { for (r = 7; r > 0; r--) g[r] = g[r - 1]; g[0] = 0; }
}

static void flip_h(void) { flip_h_rows(glyph); flip_h_rows(plane); }
static void flip_v(void) { flip_v_rows(glyph); flip_v_rows(plane); }
static void nudge(uint8_t dir) { nudge_rows(glyph, dir); nudge_rows(plane, dir); }

// ---- width ed_mode ----

// A dashed vertical line at the boundary before glyph column `col` (-1 .. 9).
static void place_mark(uint8_t first_sprite, int8_t col) {
    uint8_t k, x = (uint8_t)(CANVAS_X * 8 + col * 16 - 1 + DEVICE_SPRITE_PX_OFFSET_X);
    for (k = 0; k < 8; k++) {
        set_sprite_tile(first_sprite + k, SPR_MARK);
        set_sprite_prop(first_sprite + k, 0);
        move_sprite(first_sprite + k, x, CANVAS_Y * 8 + k * 16 + 4 + DEVICE_SPRITE_PX_OFFSET_Y);
    }
}

// Where GB Studio will put this glyph: its ink moves to start at column 1 (0 if 8 wide), and the next glyph
// starts `width` columns after the left edge of the cell.
static void place_width_marks(void) {
    uint8_t lo = rows_left(glyph), w = glyph_width(), cols = 0, inkw = 0, r, hi;
    int8_t start;
    for (r = 0; r < 8; r++) cols |= glyph[r];
    if (cols) {
        for (hi = 7; !(cols & (0x80 >> hi)); hi--) {}
        inkw = hi - lo + 1;
    }
    start = (int8_t)lo - (cols && inkw >= 8 ? 0 : 1);
    place_mark(MARK_SPRITE, start);
    place_mark(MARK_SPRITE + 8, start + w);
}

static void hide_marks(void) {
    uint8_t i;
    for (i = MARK_SPRITE; i < MARK_SPRITE + 16; i++) hide_sprite(i);
}

static void width_update(void) {
    uint8_t w = glyph_width(), changed = 0;
    FontSlot *s = active_slot();
    if (moves & (J_LEFT | J_RIGHT)) {
        if ((moves & J_LEFT) && w > 1) w--;
        if ((moves & J_RIGHT) && w < 8) w++;
        s->widths[current] = w;
        changed = 1;
    }
    if (pressed & J_B) {
        s->widths[current] = WIDTH_AUTO;
        changed = 1;
    }
    if (changed) {
        nsave_seal();
        sfx(SFX_MOVE);
        draw_width();
        place_width_marks();
    }
    if (pressed & (J_A | J_START)) {
        ed_mode = MODE_DRAW;
        hide_marks();
        draw_hints();
        place_cursor();
    }
}

// ---- inks: each ink's colour (the INKS menu item) ----
//
//  rows 23-25   > INK 1  [swatch]  AUTO      (Up/Down choose an ink, Left/Right its colour, A done)

// NES colours to choose from: the greys, then each hue dark to light (AUTO, ink 1 only: the theme's ink)
static const uint8_t ink_choices[] = {
    INK_AUTO, 0x0F, 0x00, 0x10, 0x30,
    0x01, 0x11, 0x21, 0x31, 0x02, 0x12, 0x22, 0x32, 0x03, 0x13, 0x23, 0x33, 0x04, 0x14, 0x24, 0x34,
    0x05, 0x15, 0x25, 0x35, 0x06, 0x16, 0x26, 0x36, 0x07, 0x17, 0x27, 0x37, 0x08, 0x18, 0x28, 0x38,
    0x09, 0x19, 0x29, 0x39, 0x0A, 0x1A, 0x2A, 0x3A, 0x0B, 0x1B, 0x2B, 0x3B, 0x0C, 0x1C, 0x2C, 0x3C};
#define INK_CHOICES (sizeof ink_choices)
#define SWATCH_X 16   // (a 16x16 colour area of its own: columns 16-17)

static const char hex_digits[] = "0123456789ABCDEF";

static void draw_ink_line(uint8_t k) {
    uint8_t y = HINT_Y + k, c = nsave_ink(nsave_active(), k);
    char v[4];
    set_bkg_tile_xy(CANVAS_X, y, inks_sel == k ? TILE_UI('>') : TILE_BLANK);
    text_pad(CANVAS_X + 1, y, "INK", 7);
    set_bkg_tile_xy(CANVAS_X + 5, y, TILE_UI('1' + k));
    set_bkg_tile_xy(SWATCH_X, y, SWATCH_TILE + k);
    set_bkg_tile_xy(SWATCH_X + 1, y, TILE_BLANK);
    v[0] = '$';
    v[1] = hex_digits[c >> 4];
    v[2] = hex_digits[c & 15];
    v[3] = 0;
    text_pad(SWATCH_X + 2, y, c == INK_AUTO ? "AUTO" : v, 14);   // (to the end of the hint line)
}

static void inks_attrs(uint8_t pal) {   // the swatches' areas: the font's palette while the inks are up
    set_bkg_attribute_xy_nes16x16(SWATCH_X / 2, HINT_Y / 2, pal);
    set_bkg_attribute_xy_nes16x16(SWATCH_X / 2, HINT_Y / 2 + 1, pal);
}

static void cursor_inks(void) {   // each player's cursor in the colour of the ink they paint with
    cursor_ink(0, nsave_ink(nsave_active(), ink - 1));
    cursor_ink(1, nsave_ink(nsave_active(), p2_ink - 1));
}

static void inks_open(void) {
    uint8_t k;
    ed_mode = MODE_INKS;
    inks_sel = ink - 1;
    inks_attrs(PAL_FONT);
    for (k = 0; k < 3; k++) draw_ink_line(k);
    text_pad(CANVAS_X, MSG_Y, "<>:COLOR A:OK", 16);
    msg_timer = 0;
}

static void inks_update(void) {
    uint8_t s = nsave_active(), k, c, i;
    if (moves & (J_UP | J_DOWN)) {
        k = inks_sel;
        inks_sel = (moves & J_UP) ? (k ? k - 1 : 2) : (k + 1) % 3;
        draw_ink_line(k);
        draw_ink_line(inks_sel);
        sfx(SFX_MOVE);
    }
    if (moves & (J_LEFT | J_RIGHT)) {
        c = nsave_ink(s, inks_sel);
        for (i = 0; i < INK_CHOICES && ink_choices[i] != c; i++) {}
        if (i == INK_CHOICES) i = 1;
        do {
            if (moves & J_LEFT) i = i ? i - 1 : INK_CHOICES - 1;
            else i = i + 1 < INK_CHOICES ? i + 1 : 0;
        } while (inks_sel && ink_choices[i] == INK_AUTO);   // (AUTO is ink 1's alone)
        nsave_set_ink(s, inks_sel, ink_choices[i]);
        font_palette(s);
        cursor_inks();
        draw_ink_line(inks_sel);
        sfx(SFX_MOVE);
    }
    if (pressed & (J_A | J_B | J_START)) {
        sfx(SFX_OK);
        ed_mode = MODE_DRAW;
        inks_attrs(PAL_UI);
        text_pad(CANVAS_X, MSG_Y, "", 16);
        draw_hints();
        place_cursor();
    }
}

static void next_ink(uint8_t *k, uint8_t dir) {   // SELECT + Up/Down
    *k = (dir & J_UP) ? (*k > 1 ? *k - 1 : 3) : (*k < 3 ? *k + 1 : 1);
    cursor_inks();
}

// ---- menu (the right-hand column) ----

static void menu_cursor(void) {
    uint8_t i;
    for (i = 0; i < MENU_COUNT; i++)
        set_bkg_tile_xy(RIGHT_X - 1, MENU_Y + i, ed_mode == MODE_MENU && i == menu_sel ? TILE_UI('>') : TILE_BLANK);
}

// "FROM n": START FROM's source for this glyph, drawn in Pocket Sans, or "-"
static void menu_draw_from(void) {
    uint16_t from = from_find(FIRST_CODE + current);
    set_bkg_tile_xy(RIGHT_X + 5, MENU_Y + M_FROM,
                    from == 0xFFFF ? TILE_UI('-') : ref_tile((uint8_t)from, FROM_TILE));
}

static void menu_draw(void) {
    uint8_t i;
    for (i = 0; i < MENU_COUNT; i++)
        text_pad(RIGHT_X, MENU_Y + i, menu_labels[i], i == M_FROM ? 5 : 6);
    menu_draw_from();
    menu_cursor();
}

static void menu_open(void) {
    sfx(SFX_OK);
    ed_mode = MODE_MENU;
    menu_sel = 0;
    hide_cursor();
    menu_cursor();
    draw_hints();
}

static void menu_close(void) {
    ed_mode = MODE_DRAW;
    menu_cursor();
    draw_hints();
    place_cursor();
}

static uint8_t menu_update(void) {
    uint16_t from;
    uint8_t src;
    if (pressed & (J_B | J_START)) {
        sfx(SFX_BACK);
        menu_close();
        return SCR_STAY;
    }
    if (moves & J_UP) {
        menu_sel = menu_sel ? menu_sel - 1 : MENU_COUNT - 1;
        menu_cursor();
        draw_hints();
        sfx(SFX_MOVE);
    }
    if (moves & J_DOWN) {
        menu_sel = menu_sel + 1 < MENU_COUNT ? menu_sel + 1 : 0;
        menu_cursor();
        draw_hints();
        sfx(SFX_MOVE);
    }
    if (!(pressed & J_A)) return SCR_STAY;

    switch (menu_sel) {
    case M_UNDO:
        undo();
        break;
    case M_COPY:
        memcpy(clip, glyph, 8);
        memcpy(clip + 8, plane, 8);
        has_clip = 1;
        message("COPIED");
        break;
    case M_PASTE:
        if (!has_clip) {
            fail("NOTHING COPIED");
            break;
        }
        snapshot();
        memcpy(glyph, clip, 8);
        memcpy(plane, clip + 8, 8);
        glyph_changed();
        message("PASTED");
        break;
    case M_FLIPH:
        snapshot();
        flip_h();
        glyph_changed();
        break;
    case M_FLIPV:
        snapshot();
        flip_v();
        glyph_changed();
        break;
    case M_NUDGE:
        snapshot();
        ed_mode = MODE_NUDGE;
        menu_cursor();
        draw_hints();
        return SCR_STAY;
    case M_WIDTH:
        ed_mode = MODE_WIDTH;
        menu_cursor();
        place_width_marks();
        draw_hints();
        return SCR_STAY;
    case M_CLEAR:
        snapshot();
        memset(glyph, 0, 8);
        memset(plane, 0, 8);
        glyph_changed();
        message("CLEARED");
        break;
    case M_FROM:
        from = from_find(FIRST_CODE + current);
        src = (uint8_t)from;
        if (from == 0xFFFF) {
            fail("NO SOURCE");
            break;
        }
        if (!slot_has_ink(src)) {
            fail("SOURCE NOT DRAWN");
            break;
        }
        snapshot();
        memcpy(glyph, active_slot()->glyphs[src], 8);
        nsave_plane(nsave_active(), src, plane);
        if (from & 0x100) flip_h();
        if (from & 0x200) flip_v();
        glyph_changed();
        message("STARTED FROM IT");
        break;
    case M_GUIDE:   // stays open, so you can keep cycling
        active_slot()->template_id = template_next(active_slot()->template_id);
        nsave_seal();
        guide = 1;
        sfx(SFX_MOVE);
        strip_page = 0xFF;   // the undrawn glyphs in the strip show the guide too
        open_glyph(current);
        draw_hints();
        return SCR_STAY;
    case M_INKS:
        menu_cursor();
        inks_open();
        return SCR_STAY;
    case M_FONTS:
        commit();
        sfx(SFX_BACK);
        editor_p2 = 0;
        return SCR_FONTS;
    }
    menu_close();
    return SCR_STAY;
}

// ---- player 2 ----

static void p2_update(void) {
    uint8_t moved = 0;
    if (!editor_p2) {
        if (pressed2 & J_START) {
            editor_p2 = 1;
            place_cursor2();
            message("PLAYER 2 JOINS");
        }
        return;
    }
    if (pressed2 & J_START) {
        editor_p2 = 0;
        hide_cursor2();
        message("PLAYER 2 LEAVES");
        return;
    }
    if (keys2 & J_SELECT) {
        if (pressed2 & J_B) undo();
        if (moves2 & (J_UP | J_DOWN)) next_ink(&p2_ink, moves2);
        return;
    }
    if ((moves2 & J_LEFT) && p2x > 0) { p2x--; moved = 1; }
    if ((moves2 & J_RIGHT) && p2x < 7) { p2x++; moved = 1; }
    if ((moves2 & J_UP) && p2y > 0) { p2y--; moved = 1; }
    if ((moves2 & J_DOWN) && p2y < 7) { p2y++; moved = 1; }
    if (moved) place_cursor2();
    if (pressed2 & (J_A | J_B)) stroke_pending = 1;
    if (pressed2 & J_A) {
        p2_paint = pix(p2x, p2y) == p2_ink ? 0 : p2_ink;
        set_pix(p2x, p2y, p2_paint);
    } else if ((keys2 & J_A) && moved) {
        set_pix(p2x, p2y, p2_paint);
    }
    if ((pressed2 & J_B) || ((keys2 & J_B) && moved)) set_pix(p2x, p2y, 0);
}

// ---- screen ----

// The palette of each 16x16 area (PAL_ in deluxe.h: 0 UI, 1 ink, 2 accent, 3 hints): one character per
// 2x2 tiles, 16 across and 15 down
static const char *const screen_map[15] = {
    "0000000000000000",
    "2222222222222222",   // rows 2-3: title, font name
    "0101000000000000",   // the strip: reference characters UI, your glyphs ink
    "0101111111110000",   // rows 6-21: the canvas and its ticks; right, the reference character and code
    "0101111111113000",   //   ... and the actual-size preview (the font's colours); below them the menu
    "0101111111110000",
    "0101111111110000",
    "0101111111110000",
    "0101111111110000",
    "0101111111110000",
    "0101111111110000",
    "0101000000000000",   // rows 22-25: hints (PAL_UI: the editor's PAL_FONT holds the font's inks)
    "0101000000000000",
    "0101222222222222",   // rows 26-27: messages
    "0000000000000000",
};

void editor_enter(void) BANKED {
    uint8_t i;
    FontSlot *s = active_slot();
    screen_begin();
    screen_colors(screen_map);   // (first: the cells and the strip then set their own areas)
    font_palette(nsave_active());
    cursor_inks();
    for (i = 0; i < 3; i++) tile_solid(SWATCH_TILE + i, i + 1);
    text(6, 2, "TYPE DESIGNER DELUXE");
    for (i = 0; i < 12 && s->name[i]; i++) set_bkg_tile_xy(1 + i, 3, TILE_UI(s->name[i]));
    if (nsave_status == SAVE_DAMAGED) text(20, 3, "SAVE CHECK!");
    set_bkg_tile_xy(CANVAS_X - 1, CANVAS_Y + 2 * 1, TILE_TICK);   // cap line
    set_bkg_tile_xy(CANVAS_X - 1, CANVAS_Y + 2 * 2, TILE_TICK);   // x-height
    set_bkg_tile_xy(CANVAS_X - 1, CANVAS_Y + 2 * 7, TILE_TICK);   // baseline
    set_sprite_tile(0, SPR_CORNER); set_sprite_prop(0, 0);
    set_sprite_tile(1, SPR_CORNER); set_sprite_prop(1, S_FLIPX);
    set_sprite_tile(2, SPR_CORNER); set_sprite_prop(2, S_FLIPY);
    set_sprite_tile(3, SPR_CORNER); set_sprite_prop(3, S_FLIPX | S_FLIPY);
    set_sprite_tile(4, SPR_BAR); set_sprite_prop(4, 0);
    set_sprite_tile(5, SPR_BAR); set_sprite_prop(5, S_FLIPY);
    set_sprite_tile(P2_SPRITE, SPR_CORNER); set_sprite_prop(P2_SPRITE, 1);   // (palette 1: player 2's colour)
    set_sprite_tile(P2_SPRITE + 1, SPR_CORNER); set_sprite_prop(P2_SPRITE + 1, S_FLIPX | 1);
    set_sprite_tile(P2_SPRITE + 2, SPR_CORNER); set_sprite_prop(P2_SPRITE + 2, S_FLIPY | 1);
    set_sprite_tile(P2_SPRITE + 3, SPR_CORNER); set_sprite_prop(P2_SPRITE + 3, S_FLIPX | S_FLIPY | 1);
    ed_mode = MODE_DRAW;
    dirty = 0;
    select_combo = 0;
    stroke_pending = 0;
    msg_timer = 0;
    strip_page = 0xFF;
    memset(shown, 0xFF, 64);
    open_glyph(current);
    while (strip_next < STRIP_LEN) strip_step();   // (all at once while the screen is off)
    menu_draw();
    draw_hints();
    place_cursor();
    if (editor_p2) place_cursor2();
    screen_end(0);
}

uint8_t editor_update(void) BANKED {
    uint8_t moved = 0;
    strip_step();
    if (msg_timer && --msg_timer == 0) text_pad(CANVAS_X, MSG_Y, "", 16);

    if (ed_mode == MODE_MENU) return menu_update();
    if (ed_mode == MODE_INKS) {
        inks_update();
        return SCR_STAY;
    }
    if (ed_mode == MODE_WIDTH) {
        width_update();
        return SCR_STAY;
    }
    if (ed_mode == MODE_NUDGE) {
        if (moves & J_DPAD) {
            nudge(moves);
            sfx(SFX_MOVE);
            glyph_changed();
        }
        if (pressed & (J_A | J_B | J_START)) {
            ed_mode = MODE_DRAW;
            draw_hints();
            place_cursor();
        }
        return SCR_STAY;
    }

    if (released & J_SELECT) {
        if (!select_combo) {
            guide ^= 1;
            draw_canvas();
        }
        select_combo = 0;
    }
    p2_update();
    if (keys & J_SELECT) {
        if (moves & J_LEFT) { step_glyph(-1); select_combo = 1; }
        if (moves & J_RIGHT) { step_glyph(1); select_combo = 1; }
        if (moves & (J_UP | J_DOWN)) {
            next_ink(&ink, moves);
            message("INK");
            set_bkg_tile_xy(CANVAS_X + 4, MSG_Y, TILE_UI('0' + ink));
            select_combo = 1;
        }
        if (pressed & J_B) { undo(); select_combo = 1; }
        if (pressed & J_A) {
            theme_step(1);
            font_palette(nsave_active());   // (the theme reloaded every palette)
            cursor_inks();
            message("COLORS");
            text(CANVAS_X + 7, MSG_Y, theme_name());
            select_combo = 1;
        }
        return SCR_STAY;
    }
    if (pressed & J_START) {
        commit();
        menu_open();
        return SCR_STAY;
    }
    if ((moves & J_LEFT) && cx > 0) { cx--; moved = 1; }
    if ((moves & J_RIGHT) && cx < 7) { cx++; moved = 1; }
    if ((moves & J_UP) && cy > 0) { cy--; moved = 1; }
    if ((moves & J_DOWN) && cy < 7) { cy++; moved = 1; }
    if (moved) place_cursor();
    if (pressed & (J_A | J_B)) stroke_pending = 1;
    if (pressed & J_A) {
        paint = pix(cx, cy) == ink ? 0 : ink;   // A again on the same ink rubs it out
        set_pix(cx, cy, paint);
    } else if ((keys & J_A) && moved) {
        set_pix(cx, cy, paint);
    }
    if ((pressed & J_B) || ((keys & J_B) && moved)) set_pix(cx, cy, 0);
    if (!(keys & (J_A | J_B)) && !(editor_p2 && (keys2 & (J_A | J_B)))) {   // the strokes are over: save
        stroke_pending = 0;
        commit();
    }
    return SCR_STAY;
}

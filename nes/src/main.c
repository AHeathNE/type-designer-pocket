// Type Designer Deluxe (NES): the editor, first slice. The glyphs down the side, the drawing in the middle.
//
//  row 2         TYPE DESIGNER DELUXE
//  row 3         font name, SAVE CHECK! if a checksum failed
//  rows 5-27     the glyph strip, every other row: 2 columns of 12 (reference character, then yours), in
//                columns 1-2 and 5-6 so the two sit in different 16x16 colour areas
//  rows 6-21     the canvas, columns 8-23 (a glyph pixel is 2x2 tiles, one colour area); guide ticks in column 7
//  rows 6-8      right: reference character, code, width, actual-size preview
//  rows 23-25    hints; row 27 a message line
//  colours: see screen_map below
//
//  Player 1: D-pad move · A paint (toggles; hold and move to keep painting) · B erase · SELECT tap guide
//  on/off · SELECT + a direction: previous/next glyph · SELECT + A: next colour theme · START save
#include <string.h>
#include "deluxe.h"

#define CANVAS_X 8
#define CANVAS_Y 6
#define STRIP_Y 5
#define STRIP_LEN 24          // glyphs shown in the strip at once
#define PREVIEW_TILE 24
#define STRIP_REF_TILE 32     // + k: reference characters for codes 128-255
#define HEADER_REF_TILE 56
#define RIGHT_X 25
#define HINT_Y 23
#define MSG_Y 27
#define MSG_FRAMES 90
#define REPEAT_DELAY 14
#define REPEAT_RATE 4
#define J_DPAD (J_UP | J_DOWN | J_LEFT | J_RIGHT)

static uint8_t keys, pressed, released, moves, repeat_timer;
static uint8_t current = 'A' - FIRST_CODE;   // glyph index (code - 32), never 95 (code 127)
static uint8_t glyph[8];                     // the glyph being drawn (committed to the save on leaving)
static uint8_t dirty, guide = 1, select_combo;
static uint8_t cx = 1, cy = 1, paint, msg_timer;
static uint8_t strip_page = 0xFF;

// ---- input: edges and d-pad auto-repeat ----

static void input(void) {
    uint8_t was = keys;
    keys = joypad();
    pressed = keys & ~was;
    released = was & ~keys;
    moves = 0;
    if (pressed & J_DPAD) {
        moves = pressed & J_DPAD;
        repeat_timer = REPEAT_DELAY;
    } else if ((keys & J_DPAD) && --repeat_timer == 0) {
        moves = keys & J_DPAD;
        repeat_timer = REPEAT_RATE;
    }
}

// ---- the glyph strip ----

// glyph indexes in strip order: 0-94 (codes 32-126), then 96-223 (128-255)
static uint8_t pos_of(uint8_t i) { return i < UNUSED_GLYPH ? i : i - 1; }
static uint8_t index_at(uint8_t pos) { return pos < UNUSED_GLYPH ? pos : pos + 1; }
#define STRIP_TOTAL (GLYPH_COUNT - 1)

static void strip_cell(uint8_t k, uint8_t *x, uint8_t *y) {
    *x = 1 + 4 * (k / 12);
    *y = STRIP_Y + 2 * (k % 12);
}

// tile k of the strip: your glyph, or the guide in light grey while it's undrawn
static void strip_glyph(uint8_t k, uint8_t i) {
    const uint8_t *rows = (i == current) ? glyph : active_slot()->glyphs[i];
    uint8_t ink = rows[0] | rows[1] | rows[2] | rows[3] | rows[4] | rows[5] | rows[6] | rows[7];
    tile_from(k, rows, ink ? 0 : template_rows(active_slot()->template_id, i));
}

static void draw_strip(void) {
    uint8_t k, x, y, pos, i;
    for (k = 0; k < STRIP_LEN; k++) {
        strip_cell(k, &x, &y);
        pos = strip_page * STRIP_LEN + k;
        if (pos >= STRIP_TOTAL) {
            set_bkg_tile_xy(x, y, TILE_BLANK);
            set_bkg_tile_xy(x + 1, y, TILE_BLANK);
            continue;
        }
        i = index_at(pos);
        set_bkg_tile_xy(x, y, ref_tile(i, STRIP_REF_TILE + k));
        strip_glyph(k, i);
        set_bkg_tile_xy(x + 1, y, k);
    }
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

static uint8_t pix(uint8_t x, uint8_t y) {
    return (glyph[y] >> (7 - x)) & 1;
}

static void draw_cell(uint8_t x, uint8_t y) {
    const uint8_t *g = guide ? template_rows(active_slot()->template_id, current) : 0;
    uint8_t state, base, t[4];
    if (pix(x, y)) state = CELL_INK;
    else if (g && ((g[y] >> (7 - x)) & 1)) state = CELL_GUIDE;
    else state = CELL_OFF;
    base = TILE_CANVAS + state * 4;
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

// the width GB Studio will use (same rule as src/gfx.c glyph_width and the exporters)
static uint8_t glyph_width(void) {
    uint8_t cols = 0, r, lo, hi, w = active_slot()->widths[current];
    if (w != WIDTH_AUTO) return w;
    for (r = 0; r < 8; r++) cols |= glyph[r];
    if (!cols) return active_slot()->space_width;
    for (lo = 0; !(cols & (0x80 >> lo)); lo++) {}
    for (hi = 7; !(cols & (0x80 >> hi)); hi--) {}
    w = hi - lo + 1;
    return w >= 8 ? 8 : w + 2;
}

static void draw_preview(void) {
    tile_from(PREVIEW_TILE, glyph, 0);
    strip_glyph(pos_of(current) % STRIP_LEN, current);
    text(RIGHT_X + 2, 8, "W");
    text_num(RIGHT_X + 3, 8, glyph_width());
}

static void draw_header(void) {
    set_bkg_tile_xy(RIGHT_X, 6, ref_tile(current, HEADER_REF_TILE));
    text(RIGHT_X + 2, 6, "#");
    text_num(RIGHT_X + 3, 6, FIRST_CODE + current);
    set_bkg_tile_xy(RIGHT_X, 8, PREVIEW_TILE);
}

static void message(const char *s) {
    text_pad(CANVAS_X, MSG_Y, s, 16);
    msg_timer = MSG_FRAMES;
}

// ---- glyphs ----

static void commit(void) {
    if (!dirty) return;
    commit_glyph(current, glyph);
    dirty = 0;
}

static void open_glyph(uint8_t i) {
    uint8_t page;
    current = i;
    memcpy(glyph, active_slot()->glyphs[i], 8);
    page = pos_of(i) / STRIP_LEN;
    if (page != strip_page) {
        strip_page = page;
        draw_strip();
    }
    place_strip_bars();
    draw_header();
    draw_canvas();
    draw_preview();
}

static void step_glyph(int8_t dir) {
    uint8_t pos = pos_of(current);
    commit();
    if (dir < 0) pos = pos ? pos - 1 : STRIP_TOTAL - 1;
    else pos = pos + 1 < STRIP_TOTAL ? pos + 1 : 0;
    open_glyph(index_at(pos));
}

static void set_pix(uint8_t x, uint8_t y, uint8_t v) {
    uint8_t bit = 0x80 >> x;
    if (pix(x, y) == v) return;
    if (v) glyph[y] |= bit;
    else glyph[y] &= ~bit;
    dirty = 1;
    draw_cell(x, y);
    draw_preview();
}

// ---- screen ----

// The palette of each 16x16 area (PAL_ in deluxe.h: 0 UI, 1 ink, 2 accent, 3 hints): one character per
// 2x2 tiles, 16 across and 15 down
static const char *const screen_map[15] = {
    "0000000000000000",
    "2222222222222222",   // rows 2-3: title, font name
    "0101000000000000",   // the strip: reference characters UI, your glyphs ink
    "0101111111110000",   // rows 6-21: the canvas and its ticks; right, the reference character and code
    "0101111111111000",   //   ... and the actual-size preview
    "0101111111110000",
    "0101111111110000",
    "0101111111110000",
    "0101111111110000",
    "0101111111110000",
    "0101111111110000",
    "0101333333333333",   // rows 22-25: hints
    "0101333333333333",
    "0101222222222222",   // rows 26-27: messages
    "0000000000000000",
};

static void draw_screen(void) {
    uint8_t i;
    fill_bkg_rect(0, 0, 32, 30, TILE_BLANK);
    text(6, 2, "TYPE DESIGNER DELUXE");
    for (i = 0; i < 12 && active_slot()->name[i]; i++)
        set_bkg_tile_xy(1 + i, 3, TILE_UI(active_slot()->name[i]));
    if (nsave_status == SAVE_DAMAGED) text(20, 3, "SAVE CHECK!");
    set_bkg_tile_xy(CANVAS_X - 1, CANVAS_Y + 2 * 1, TILE_TICK);   // cap line
    set_bkg_tile_xy(CANVAS_X - 1, CANVAS_Y + 2 * 2, TILE_TICK);   // x-height
    set_bkg_tile_xy(CANVAS_X - 1, CANVAS_Y + 2 * 7, TILE_TICK);   // baseline
    text(CANVAS_X, HINT_Y, "A:INK B:RUB START:SAVE");
    text(CANVAS_X, HINT_Y + 1, "SEL:GUIDE SEL+A:COLORS");
    text(CANVAS_X, HINT_Y + 2, "SEL+<>:GLYPH");
    screen_colors(screen_map);
}

void main(void) {
    DISPLAY_OFF;
    nsave_init();
    ui_init();
    draw_screen();
    set_sprite_tile(0, SPR_CORNER); set_sprite_prop(0, 0);
    set_sprite_tile(1, SPR_CORNER); set_sprite_prop(1, S_FLIPX);
    set_sprite_tile(2, SPR_CORNER); set_sprite_prop(2, S_FLIPY);
    set_sprite_tile(3, SPR_CORNER); set_sprite_prop(3, S_FLIPX | S_FLIPY);
    set_sprite_tile(4, SPR_BAR); set_sprite_prop(4, 0);
    set_sprite_tile(5, SPR_BAR); set_sprite_prop(5, S_FLIPY);
    open_glyph(current);
    place_cursor();
    SHOW_BKG;
    SHOW_SPRITES;
    DISPLAY_ON;

    while (1) {
        uint8_t moved = 0;
        vsync();
        input();
        if (msg_timer && --msg_timer == 0) text_pad(CANVAS_X, MSG_Y, "", 16);

        if (released & J_SELECT) {
            if (!select_combo) {
                guide ^= 1;
                draw_canvas();
            }
            select_combo = 0;
        }
        if (keys & J_SELECT) {
            if (moves & (J_LEFT | J_UP)) { step_glyph(-1); select_combo = 1; }
            if (moves & (J_RIGHT | J_DOWN)) { step_glyph(1); select_combo = 1; }
            if (pressed & J_A) {
                theme_step();
                message("COLORS");
                text(CANVAS_X + 7, MSG_Y, theme_name());
                select_combo = 1;
            }
            continue;
        }
        if (pressed & J_START) {
            commit();
            message("SAVED");
            continue;
        }
        if ((moves & J_LEFT) && cx > 0) { cx--; moved = 1; }
        if ((moves & J_RIGHT) && cx < 7) { cx++; moved = 1; }
        if ((moves & J_UP) && cy > 0) { cy--; moved = 1; }
        if ((moves & J_DOWN) && cy < 7) { cy++; moved = 1; }
        if (moved) place_cursor();
        if (pressed & J_A) {
            paint = !pix(cx, cy);
            set_pix(cx, cy, paint);
        } else if ((keys & J_A) && moved) {
            set_pix(cx, cy, paint);
        }
        if ((pressed & J_B) || ((keys & J_B) && moved)) set_pix(cx, cy, 0);
    }
}

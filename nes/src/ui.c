// Tiles, palettes and text for Type Designer Deluxe.
#include <string.h>
#include "deluxe.h"

extern const uint8_t pocket_sans[GLYPH_COUNT][8];
extern const uint8_t pocket_serif[GLYPH_COUNT][8];
extern const uint8_t classic_8x8[GLYPH_COUNT][8];

// Colour themes, in NES colour numbers. Each has the paper (colour 0 everywhere) and colours 1-3 of the four
// background palettes (PAL_UI, PAL_INK, PAL_ACCENT, PAL_HINT in deluxe.h) and of two sprite palettes (player
// 1's cursor, player 2's). Text is colour 3. On the canvas colour 1 is the guide and the grid, 2 the grid on
// guide and ink, 3 ink. Cursors: 1 the inner line, 3 the outline and the strip's bars.
// The theme number is the save header's (shared with the Game Boy game, whose Game Boy Color themes are 0-3
// with the same names; it shows 4 and up as GREY).
#define THEME_COUNT 6
typedef struct {
    char name[10];
    uint8_t paper;
    uint8_t bkg[4][3];
    uint8_t spr[2][3];
} Theme;
static const Theme themes[THEME_COUNT] = {
    {"GREY",      0x30, {{0x10, 0x00, 0x0F}, {0x10, 0x00, 0x0F}, {0x10, 0x00, 0x16}, {0x10, 0x00, 0x00}},
                        {{0x30, 0x00, 0x16}, {0x30, 0x00, 0x12}}},
    {"GREEN",     0x39, {{0x2A, 0x1A, 0x0B}, {0x2A, 0x1A, 0x0B}, {0x2A, 0x1A, 0x09}, {0x2A, 0x1A, 0x1A}},
                        {{0x39, 0x1A, 0x0B}, {0x39, 0x1A, 0x18}}},
    {"PAPER",     0x37, {{0x27, 0x17, 0x07}, {0x36, 0x26, 0x0F}, {0x27, 0x17, 0x16}, {0x27, 0x17, 0x17}},
                        {{0x37, 0x17, 0x16}, {0x37, 0x17, 0x02}}},
    {"NIGHT",     0x0F, {{0x00, 0x10, 0x30}, {0x01, 0x11, 0x30}, {0x00, 0x10, 0x2C}, {0x00, 0x10, 0x10}},
                        {{0x0F, 0x10, 0x2C}, {0x0F, 0x10, 0x26}}},
    {"BLUEPRINT", 0x02, {{0x12, 0x22, 0x30}, {0x12, 0x22, 0x30}, {0x12, 0x22, 0x3C}, {0x12, 0x22, 0x21}},
                        {{0x02, 0x22, 0x30}, {0x02, 0x22, 0x26}}},
    {"CANDY",     0x30, {{0x34, 0x24, 0x04}, {0x35, 0x25, 0x15}, {0x3A, 0x2A, 0x1A}, {0x34, 0x24, 0x14}},
                        {{0x30, 0x25, 0x15}, {0x30, 0x2A, 0x1A}}},
};

static const Theme *theme(void) {
    uint8_t t = nsave_theme();
    return &themes[t < THEME_COUNT ? t : 0];
}

const char *theme_name(void) {
    return theme()->name;
}

void theme_apply(void) {
    palette_color_t bkg[16], spr[8];
    const Theme *th = theme();
    uint8_t p, c;
    for (p = 0; p < 4; p++) {
        bkg[p * 4] = th->paper;
        for (c = 0; c < 3; c++) bkg[p * 4 + 1 + c] = th->bkg[p][c];
    }
    for (p = 0; p < 2; p++) {
        spr[p * 4] = th->paper;   // (sprite colour 0 is transparent, but the NES mirrors $3F10 onto the paper)
        for (c = 0; c < 3; c++) spr[p * 4 + 1 + c] = th->spr[p][c];
    }
    set_bkg_palette(0, 4, bkg);
    set_sprite_palette(0, 2, spr);
}

uint8_t ink_colour(uint8_t c) {
    return c == INK_AUTO ? theme()->bkg[PAL_INK][2] : c;
}

void font_palette(uint8_t slot) {
    palette_color_t p[4];
    uint8_t k;
    p[0] = theme()->paper;
    for (k = 0; k < 3; k++) p[1 + k] = ink_colour(nsave_ink(slot, k));
    set_bkg_palette(PAL_FONT, 1, p);
}

void cursor_ink(uint8_t p, uint8_t c) {
    set_sprite_palette_entry(p, 3, ink_colour(c));
}

void theme_step(int8_t dir) {
    uint8_t t = nsave_theme();
    if (t >= THEME_COUNT) t = 0;
    t = dir < 0 ? (t ? t - 1 : THEME_COUNT - 1) : (t + 1 < THEME_COUNT ? t + 1 : 0);
    nsave_set_theme(t);
    theme_apply();
}

// The NES picks a palette per 16x16 pixel area, and its attribute table packs a 32x32 block's four areas into a
// byte (bits 0-1 top left, 2-3 top right, 4-5 bottom left, 6-7 bottom right). GBDK's
// set_bkg_attributes_nes16x16 takes that packed form and scrambles areas when it starts on an odd 16x16 area,
// so the whole screen's table is built here and sent in one aligned call.
void screen_colors(const char *const *rows) {
    uint8_t table[64], x, y, shift;
    memset(table, 0, sizeof table);
    for (y = 0; y < 15; y++)
        for (x = 0; x < 16; x++) {
            shift = ((y & 1) * 2 + (x & 1)) * 2;
            table[(y >> 1) * 8 + (x >> 1)] |= (uint8_t)((rows[y][x] - '0') & 3) << shift;
        }
    set_bkg_attributes_nes16x16(0, 0, 16, 15, table);
}

// The template fonts are in switchable bank 0 (FONT_BANK), and code in other banks can't see them while its
// own bank is mapped in. So this (in the fixed bank) maps bank 0 in, copies the glyph out and maps the
// caller's bank back. The rows are valid until the next call.
static uint8_t trow[8];

const uint8_t *template_rows(uint8_t tmpl, uint8_t i) {
    uint8_t bank = CURRENT_BANK;
    if (tmpl >= TEMPLATE_COUNT) return 0;
    SWITCH_ROM(FONT_BANK);
    memcpy(trow, tmpl == 0 ? pocket_sans[i] : tmpl == 1 ? pocket_serif[i] : classic_8x8[i], 8);
    SWITCH_ROM(bank);
    return trow;
}

// (the Game Boy game's names, src/gfx.c)
static const char *const template_names[TEMPLATE_COUNT] = {"POCKET SANS", "POCKET SERIF", "CLASSIC 8X8"};

const char *template_name(uint8_t tmpl) {
    return tmpl < TEMPLATE_COUNT ? template_names[tmpl] : "NO GUIDE";
}

uint8_t template_next(uint8_t tmpl) {
    if (tmpl >= TEMPLATE_COUNT) return 0;
    return tmpl + 1 < TEMPLATE_COUNT ? tmpl + 1 : TEMPLATE_NONE;
}

// The width GB Studio will use (the same rule as src/gfx.c glyph_width and the exporters): a fixed width if
// one is set, else the ink plus a blank column each side (8 when the ink fills the cell), and the font's
// space width for an empty glyph.
uint8_t rows_width(const uint8_t *rows, uint8_t width_setting, uint8_t space) {
    uint8_t cols = 0, r, lo, hi, w;
    if (width_setting != WIDTH_AUTO) return width_setting;
    for (r = 0; r < 8; r++) cols |= rows[r];
    if (!cols) return space;
    for (lo = 0; !(cols & (0x80 >> lo)); lo++) {}
    for (hi = 7; !(cols & (0x80 >> hi)); hi--) {}
    w = hi - lo + 1;
    return w >= 8 ? 8 : w + 2;
}

uint8_t rows_left(const uint8_t *rows) {
    uint8_t cols = 0, r, lo;
    for (r = 0; r < 8; r++) cols |= rows[r];
    if (!cols) return 1;
    for (lo = 0; !(cols & (0x80 >> lo)); lo++) {}
    return lo;
}

void screen_begin(void) {
    uint8_t i;
    DISPLAY_OFF;
    theme_apply();   // (the editor puts the font's inks in PAL_FONT and its ink in the cursors)
    for (i = 0; i < 40; i++) hide_sprite(i);
    fill_bkg_rect(0, 0, 32, 30, TILE_BLANK);
}

void screen_end(const char *const *map) {
    if (map) screen_colors(map);
    SHOW_BKG;
    SHOW_SPRITES;
    DISPLAY_ON;
}

// GBDK's NES set_bkg_data takes tiles in the Game Boy's 2bpp layout (each row: low plane, then high plane)
// and converts them, so tiles are built exactly as in the Game Boy game.
static void px(uint8_t *t, uint8_t x, uint8_t y, uint8_t c) {
    uint8_t bit = 0x80 >> x;
    if (c & 1) t[y * 2] |= bit;
    if (c & 2) t[y * 2 + 1] |= bit;
}

// One tile's worth of bytes, shared by everything here that builds tiles (SDCC gives each function's local
// arrays RAM of their own for good, and the NES has 2 KB)
static uint8_t t[16];

// A colour glyph's tile: ink 1 (shape, no plane bit) colour 1, ink 2 (shape and plane) colour 2, ink 3 (plane
// only) colour 3. In the low and high bit planes of the tile: low = rows XOR plane, high = plane.
void tile_colour(uint8_t tile, const uint8_t *rows, const uint8_t *plane) {
    uint8_t r;
    for (r = 0; r < 8; r++) {
        t[r * 2] = rows[r] ^ plane[r];
        t[r * 2 + 1] = plane[r];
    }
    set_bkg_data(tile, 1, t);
}

void tile_solid(uint8_t tile, uint8_t colour) {
    uint8_t r;
    for (r = 0; r < 8; r++) {
        t[r * 2] = (colour & 1) ? 0xFF : 0;
        t[r * 2 + 1] = (colour & 2) ? 0xFF : 0;
    }
    set_bkg_data(tile, 1, t);
}

void tile_from(uint8_t tile, const uint8_t *ink, const uint8_t *guide) {
    uint8_t r, k, g;
    for (r = 0; r < 8; r++) {
        k = ink ? ink[r] : 0;
        g = guide ? guide[r] : 0;
        t[r * 2] = k | g;   // ink: colour 3, guide only: colour 1
        t[r * 2 + 1] = k;
    }
    set_bkg_data(tile, 1, t);
}

static void make_tiles(void) {
    static const uint8_t fill[3] = {0, 1, 3};   // off, guide, ink
    static const uint8_t line[3] = {1, 2, 2};   // grid lines along the top and left of each pixel
    uint8_t s, corner, x, y, c;
    for (s = 0; s < 3; s++) {
        for (corner = 0; corner < 4; corner++) {   // 0 TL, 1 TR, 2 BL, 3 BR
            memset(t, 0, sizeof t);
            for (y = 0; y < 8; y++)
                for (x = 0; x < 8; x++) {
                    c = fill[s];
                    if ((y == 0 && corner < 2) || (x == 0 && (corner & 1) == 0)) c = line[s];
                    px(t, x, y, c);
                }
            set_bkg_data(TILE_CANVAS + s * 4 + corner, 1, t);
        }
    }
    memset(t, 0, sizeof t);
    for (x = 2; x < 8; x++) px(t, x, 0, 3);
    set_bkg_data(TILE_TICK, 1, t);
    // colour cells (the font's palette): ink k fills them, the grid lines are the paper
    for (s = 1; s <= 3; s++) {
        for (corner = 0; corner < 4; corner++) {
            memset(t, 0, sizeof t);
            for (y = 0; y < 8; y++)
                for (x = 0; x < 8; x++)
                    if (!((y == 0 && corner < 2) || (x == 0 && (corner & 1) == 0))) px(t, x, y, s);
            set_bkg_data(TILE_COLOUR + (s - 1) * 4 + corner, 1, t);
        }
    }
    // sprites: the cursor corner (black L, white inner L) and the strip's selection bar
    memset(t, 0, sizeof t);
    for (x = 0; x < 5; x++) { px(t, x, 0, 3); px(t, 0, x, 3); }
    for (x = 1; x < 4; x++) { px(t, x, 1, 1); px(t, 1, x, 1); }
    set_sprite_data(SPR_CORNER, 1, t);
    memset(t, 0, sizeof t);
    for (x = 0; x < 8; x++) { px(t, x, 6, 3); px(t, x, 7, 3); }
    set_sprite_data(SPR_BAR, 1, t);
    memset(t, 0, sizeof t);   // width mode: a 2-pixel line, one per glyph row, so they read as dashes
    for (x = 0; x < 8; x++) { px(t, 0, x, 3); px(t, 1, x, 3); }
    set_sprite_data(SPR_MARK, 1, t);
    memset(t, 0, sizeof t);   // the split screen's cursor: an outline (colour 3) and an inner line (colour 1)
    for (x = 0; x < 8; x++) { px(t, x, 0, 3); px(t, x, 7, 3); px(t, 0, x, 3); px(t, 7, x, 3); }
    for (x = 1; x < 7; x++) { px(t, x, 1, 1); px(t, x, 6, 1); px(t, 1, x, 1); px(t, 6, x, 1); }
    set_sprite_data(SPR_BOX, 1, t);
}

void ui_init(void) {
    uint8_t i, r;
    const uint8_t *g;
    theme_apply();
    for (i = 0; i < 95; i++) {   // the UI font: ink in colour 3
        g = template_rows(0, i);
        for (r = 0; r < 8; r++) t[r * 2] = t[r * 2 + 1] = g[r];
        set_bkg_data(TILE_UI(32 + i), 1, t);
    }
    make_tiles();
}

uint8_t ref_tile(uint8_t i, uint8_t spare) {
    if (i < BASIC_COUNT) return TILE_UI(FIRST_CODE + i);
    tile_from(spare, template_rows(0, i), 0);
    return spare;
}

// (x is stepped on its own line: SDCC's 6502 code for an x++ inside the call's arguments put every character
// one column to the right)
void text(uint8_t x, uint8_t y, const char *s) {
    char c;
    while ((c = *s) != 0) {
        set_bkg_tile_xy(x, y, TILE_UI(c >= 32 && c <= 126 ? c : '?'));
        x++;
        s++;
    }
}

void text_pad(uint8_t x, uint8_t y, const char *s, uint8_t width) {
    char c;
    while (width && (c = *s) != 0) {
        set_bkg_tile_xy(x, y, TILE_UI(c >= 32 && c <= 126 ? c : '?'));
        x++;
        s++;
        width--;
    }
    while (width) {
        set_bkg_tile_xy(x, y, TILE_BLANK);
        x++;
        width--;
    }
}

void text_num(uint8_t x, uint8_t y, uint8_t n) {
    char buf[4];
    uint8_t i = 0;
    if (n >= 100) buf[i++] = '0' + n / 100;
    if (n >= 10) buf[i++] = '0' + (n / 10) % 10;
    buf[i++] = '0' + n % 10;
    while (i < 3) buf[i++] = ' ';
    buf[3] = 0;
    text(x, y, buf);
}

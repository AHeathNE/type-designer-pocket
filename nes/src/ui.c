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

void theme_step(void) {
    uint8_t t = nsave_theme() + 1;
    nsave_set_theme(t < THEME_COUNT ? t : 0);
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

const uint8_t *template_rows(uint8_t tmpl, uint8_t i) {
    if (tmpl == 0) return pocket_sans[i];
    if (tmpl == 1) return pocket_serif[i];
    if (tmpl == 2) return classic_8x8[i];
    return 0;
}

// GBDK's NES set_bkg_data takes tiles in the Game Boy's 2bpp layout (each row: low plane, then high plane)
// and converts them, so tiles are built exactly as in the Game Boy game.
static void px(uint8_t *t, uint8_t x, uint8_t y, uint8_t c) {
    uint8_t bit = 0x80 >> x;
    if (c & 1) t[y * 2] |= bit;
    if (c & 2) t[y * 2 + 1] |= bit;
}

void tile_from(uint8_t tile, const uint8_t *ink, const uint8_t *guide) {
    uint8_t t[16], r, k, g;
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
    uint8_t t[16], s, corner, x, y, c;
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
    // sprites: the cursor corner (black L, white inner L) and the strip's selection bar
    memset(t, 0, sizeof t);
    for (x = 0; x < 5; x++) { px(t, x, 0, 3); px(t, 0, x, 3); }
    for (x = 1; x < 4; x++) { px(t, x, 1, 1); px(t, 1, x, 1); }
    set_sprite_data(SPR_CORNER, 1, t);
    memset(t, 0, sizeof t);
    for (x = 0; x < 8; x++) { px(t, x, 6, 3); px(t, x, 7, 3); }
    set_sprite_data(SPR_BAR, 1, t);
}

void ui_init(void) {
    uint8_t t[16], i, r;
    // The template fonts live in switchable bank FONT_BANK (the fixed bank at $C000 is full). Nothing else is
    // banked, so it stays mapped in at $8000 from here on.
    SWITCH_ROM(FONT_BANK);
    theme_apply();
    for (i = 0; i < 95; i++) {   // the UI font: ink in colour 3
        for (r = 0; r < 8; r++) t[r * 2] = t[r * 2 + 1] = pocket_sans[i][r];
        set_bkg_data(TILE_UI(32 + i), 1, t);
    }
    make_tiles();
}

uint8_t ref_tile(uint8_t i, uint8_t spare) {
    if (i < BASIC_COUNT) return TILE_UI(FIRST_CODE + i);
    tile_from(spare, pocket_sans[i], 0);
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

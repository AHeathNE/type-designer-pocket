// Tiles, palettes and text for Type Designer Deluxe.
#include <string.h>
#include "deluxe.h"

extern const uint8_t pocket_sans[GLYPH_COUNT][8];
extern const uint8_t pocket_serif[GLYPH_COUNT][8];
extern const uint8_t classic_8x8[GLYPH_COUNT][8];

// NES colours: white, light grey, dark grey, black (the Game Boy game's four shades)
static const palette_color_t bkg_pal[4] = {0x30, 0x10, 0x00, 0x0F};
static const palette_color_t spr_pal[4] = {0x30, 0x30, 0x00, 0x0F};   // 0 is transparent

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
    set_bkg_palette(0, 1, bkg_pal);
    set_sprite_palette(0, 1, spr_pal);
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

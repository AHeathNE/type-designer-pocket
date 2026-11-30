#pragma bank 1   // a switchable bank: its screen functions are BANKED (see the Makefile)
// Title screen (at power-on): a big A and a half-drawn a, the name, and the settings. As the Game Boy
// game's (src/title.c), on the NES's bigger screen.
//
//  rows 5-12    A (Pocket Serif, all ink) and a (top drawn, the rest still guide), a tile per pixel
//  row 15       TYPE DESIGNER DELUXE
//  row 18       PRESS START
//  rows 21-22   > SOUND   ON
//                 COLORS  GREY
//  row 25       hints
#include "deluxe.h"

#define T_INK ((uint8_t)(TILE_CANVAS + CELL_INK * 4))
#define T_GUIDE ((uint8_t)(TILE_CANVAS + CELL_GUIDE * 4))
#define T_OFF ((uint8_t)(TILE_CANVAS + CELL_OFF * 4))
#define LETTER_Y 5
#define DRAWN_ROWS 5   // how much of the a is drawn so far
#define SET_X 9
#define SET_Y 21

static uint8_t row;

static const char *const screen_map[15] = {
    "0000000000000000",
    "0000000000000000",
    "0001111111111000",   // rows 4-13: the letters
    "0001111111111000",
    "0001111111111000",
    "0001111111111000",
    "0001111111111000",
    "2222222222222222",   // rows 14-15: the name
    "0000000000000000",
    "0000000000000000",
    "0000000000000000",   // rows 20-23: settings
    "0000000000000000",
    "3333333333333333",   // rows 24-25: hints
    "0000000000000000",
    "0000000000000000",
};

static void big_letter(uint8_t c, uint8_t x0, uint8_t drawn_rows) {
    const uint8_t *rows = template_rows(1, c - FIRST_CODE);   // Pocket Serif
    uint8_t r, b;
    for (r = 0; r < 8; r++)
        for (b = 0; b < 8; b++)
            set_bkg_tile_xy(x0 + b, LETTER_Y + r,
                            !((rows[r] >> (7 - b)) & 1) ? T_OFF : (r < drawn_rows ? T_INK : T_GUIDE));
}

static void draw_settings(void) {
    set_bkg_tile_xy(SET_X, SET_Y, row == 0 ? TILE_UI('>') : TILE_BLANK);
    set_bkg_tile_xy(SET_X, SET_Y + 1, row == 1 ? TILE_UI('>') : TILE_BLANK);
    text(SET_X + 2, SET_Y, "SOUND");
    text_pad(SET_X + 10, SET_Y, nsave_sound() ? "ON" : "OFF", 3);
    text(SET_X + 2, SET_Y + 1, "COLORS");
    text_pad(SET_X + 10, SET_Y + 1, theme_name(), 9);
}

void title_enter(void) BANKED {
    screen_begin();
    big_letter('A', 7, 8);
    big_letter('a', 17, DRAWN_ROWS);
    text(6, 15, "TYPE DESIGNER DELUXE");
    text(10, 18, "PRESS START");
    draw_settings();
    text(5, 25, "UP/DOWN <>:CHANGE");
    screen_end(screen_map);
}

uint8_t title_update(void) BANKED {
    if (moves & (J_UP | J_DOWN)) {
        row ^= 1;
        sfx(SFX_MOVE);
        draw_settings();
    }
    if (moves & (J_LEFT | J_RIGHT) || (pressed & J_A)) {
        if (row == 0) {
            nsave_set_sound(!nsave_sound());
            sound_apply();
        } else {
            theme_step((moves & J_LEFT) ? -1 : 1);
        }
        sfx(SFX_MOVE);
        draw_settings();
    }
    if (pressed & J_START) {
        sfx(SFX_OK);
        return SCR_FONTS;
    }
    return SCR_STAY;
}

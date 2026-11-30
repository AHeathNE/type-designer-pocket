#pragma bank 1   // a switchable bank: its screen functions are BANKED (see the Makefile)
// The 2 PLAYERS screen (SELECT on the fonts screen): the mode and its settings.
//
//  row 2         2 PLAYERS
//  row 5         > MODE     < HEAD TO HEAD >
//  row 6           what the mode is
//  rows 9-17       P1 FONT, P2 FONT, LETTERS, ROUNDS, TIME (a setting a mode doesn't use shows -)
//  rows 23-24    hints
//
//  TOGETHER      the editor, both players on one glyph (editor.c)
//  SIDE BY SIDE  two canvases, each player on their own font, no clock (duo.c)
//  HEAD TO HEAD  the same letters for both, against the clock; whoever's done first gets a star (duo.c)
//  RELAY         one font, the players take turns a glyph each, against the clock (duo.c)
#include <string.h>
#include "deluxe.h"

uint8_t two_mode = MODE_SIDE, two_slot[2] = {0, 1}, two_seconds, two_rounds;
uint8_t two_list[52], two_count;

enum { ROW_MODE, ROW_P1, ROW_P2, ROW_LETTERS, ROW_ROUNDS, ROW_TIME, ROW_COUNT };
static const uint8_t row_y[ROW_COUNT] = {5, 9, 11, 13, 15, 17};
static const char *const row_labels[ROW_COUNT] = {"MODE", "P1 FONT", "P2 FONT", "LETTERS", "ROUNDS", "TIME"};
static const char *const mode_names[TWO_MODES] = {"TOGETHER", "SIDE BY SIDE", "HEAD TO HEAD", "RELAY"};
static const char *const mode_about[TWO_MODES] = {
    "ONE GLYPH, TWO CURSORS", "YOUR OWN FONTS, NO CLOCK", "SAME LETTER, BEAT THE CLOCK", "ONE FONT, TAKE TURNS"};
#define LETTER_SETS 4
static const char *const letter_names[LETTER_SETS] = {"A-Z", "a-z", "0-9", "A-Z a-z"};
#define ROUND_CHOICES 4
static const uint8_t round_choices[ROUND_CHOICES] = {5, 10, 20, 26};
#define TIME_CHOICES 7
static const uint8_t time_choices[TIME_CHOICES] = {5, 7, 10, 15, 20, 30, 60};

static uint8_t row, letters, round_idx = 1, time_idx = 3;   // A-Z, 10 rounds, 15 seconds

#define LABEL_X 3
#define VALUE_X 15

static const char *const two_map[15] = {
    "0000000000000000",
    "2222222222222222",   // rows 2-3: title
    "0000000000000000",
    "0000000000000000",   // rows 6-7: what the mode is
    "0000000000000000",
    "0000000000000000",
    "0000000000000000",
    "0000000000000000",
    "0000000000000000",
    "0000000000000000",
    "0000000000000000",
    "0000000000000000",
    "3333333333333333",   // rows 24-25: hints (23 is in the row above, UI)
    "0000000000000000",
    "0000000000000000",
};

// which rows the mode uses
static uint8_t row_used(uint8_t r) {
    if (r == ROW_MODE || r == ROW_P1) return 1;
    if (r == ROW_P2) return two_mode == MODE_SIDE || two_mode == MODE_HEAD;
    return two_mode == MODE_HEAD || two_mode == MODE_RELAY;
}

static void slot_name(uint8_t slot, char *out) {   // the font's name, 12 characters, NUL-terminated
    memcpy(out, nsave_slot(slot)->name, 12);
    out[12] = 0;
}

static void draw_value(uint8_t r) {
    uint8_t y = row_y[r];
    char buf[13];
    const char *v = buf;
    if (!row_used(r)) v = "-";
    else if (r == ROW_MODE) v = mode_names[two_mode];
    else if (r == ROW_P1 || r == ROW_P2) slot_name(two_slot[r == ROW_P2], buf);
    else if (r == ROW_LETTERS) v = letter_names[letters];
    else if (r == ROW_ROUNDS) {
        buf[0] = '0' + round_choices[round_idx] / 10;
        buf[1] = '0' + round_choices[round_idx] % 10;
        buf[2] = 0;
        if (buf[0] == '0') v = buf + 1;
    } else {
        buf[0] = '0' + time_choices[time_idx] / 10;
        buf[1] = '0' + time_choices[time_idx] % 10;
        buf[2] = 'S';
        buf[3] = 0;
        if (buf[0] == '0') v = buf + 1;
    }
    set_bkg_tile_xy(VALUE_X - 2, y, row_used(r) ? TILE_UI('<') : TILE_BLANK);
    text_pad(VALUE_X, y, v, 12);
    set_bkg_tile_xy(VALUE_X + 13, y, row_used(r) ? TILE_UI('>') : TILE_BLANK);
}

static void draw_rows(void) {
    uint8_t r;
    for (r = 0; r < ROW_COUNT; r++) {
        set_bkg_tile_xy(LABEL_X - 2, row_y[r], r == row ? TILE_UI('>') : TILE_BLANK);
        draw_value(r);
    }
    text_pad(LABEL_X, 6, mode_about[two_mode], 28);
}

// the next slot after s, in direction dir, that isn't the other player's (for the modes with two fonts)
static uint8_t next_slot(uint8_t s, int8_t dir, uint8_t other) {
    uint8_t k;
    for (k = 0; k < SLOT_COUNT; k++) {
        s = dir < 0 ? (s ? s - 1 : SLOT_COUNT - 1) : (s + 1 < SLOT_COUNT ? s + 1 : 0);
        if (!row_used(ROW_P2) || s != other) break;
    }
    return s;
}

static void change(int8_t dir) {
    uint8_t *v;
    switch (row) {
    case ROW_MODE:
        two_mode = dir < 0 ? (two_mode ? two_mode - 1 : TWO_MODES - 1) : (two_mode + 1) % TWO_MODES;
        if (row_used(ROW_P2) && two_slot[1] == two_slot[0]) two_slot[1] = next_slot(two_slot[0], 1, 0xFF);
        break;
    case ROW_P1:
    case ROW_P2:
        v = &two_slot[row == ROW_P2];
        *v = next_slot(*v, dir, two_slot[row != ROW_P2]);
        break;
    case ROW_LETTERS:
        letters = dir < 0 ? (letters ? letters - 1 : LETTER_SETS - 1) : (letters + 1) % LETTER_SETS;
        break;
    case ROW_ROUNDS:
        round_idx = dir < 0 ? (round_idx ? round_idx - 1 : ROUND_CHOICES - 1) : (round_idx + 1) % ROUND_CHOICES;
        break;
    default:
        time_idx = dir < 0 ? (time_idx ? time_idx - 1 : TIME_CHOICES - 1) : (time_idx + 1) % TIME_CHOICES;
        break;
    }
    draw_rows();
}

// The characters to draw: the letter set, shuffled for HEAD TO HEAD (in order for RELAY), cut to the rounds.
// Also called by the results screen's PLAY AGAIN.
static uint16_t rng;

static uint8_t next_random(void) {   // a 16-bit Galois LFSR
    uint8_t k;
    for (k = 0; k < 8; k++) rng = (rng >> 1) ^ (-(rng & 1) & 0xB400u);
    return (uint8_t)rng;
}

void two_build_list(void) {
    uint8_t n = 0, i, j, t;
    if (letters == 0 || letters == 3)
        for (i = 0; i < 26; i++) two_list[n++] = 'A' - FIRST_CODE + i;
    if (letters == 1 || letters == 3)
        for (i = 0; i < 26; i++) two_list[n++] = 'a' - FIRST_CODE + i;
    if (letters == 2)
        for (i = 0; i < 10; i++) two_list[n++] = '0' - FIRST_CODE + i;
    if (two_mode == MODE_HEAD) {
        rng ^= ((uint16_t)frame << 8) | 0x5A;   // (seeded by when A was pressed)
        if (!rng) rng = 1;
        for (i = n - 1; i > 0; i--) {
            j = next_random() % (i + 1);
            t = two_list[i];
            two_list[i] = two_list[j];
            two_list[j] = t;
        }
    }
    two_count = round_choices[round_idx] < n ? round_choices[round_idx] : n;
    two_seconds = time_choices[time_idx];
}

void twop_enter(void) BANKED {
    uint8_t r;
    screen_begin();
    text(11, 2, "2 PLAYERS");
    for (r = 0; r < ROW_COUNT; r++) text(LABEL_X, row_y[r], row_labels[r]);
    draw_rows();
    text(LABEL_X, 23, "UP/DOWN:CHOOSE  <>:CHANGE");
    text(LABEL_X, 24, "A:PLAY  B:BACK");
    screen_end(two_map);
}

uint8_t twop_update(void) BANKED {
    if (moves & (J_UP | J_DOWN)) {
        do {
            if (moves & J_UP) row = row ? row - 1 : ROW_COUNT - 1;
            else row = row + 1 < ROW_COUNT ? row + 1 : 0;
        } while (!row_used(row));
        sfx(SFX_MOVE);
        draw_rows();
    }
    if (moves & (J_LEFT | J_RIGHT)) {
        change((moves & J_LEFT) ? -1 : 1);
        sfx(SFX_MOVE);
    }
    if (pressed & J_B) {
        sfx(SFX_BACK);
        return SCR_FONTS;
    }
    if (!(pressed & (J_A | J_START))) return SCR_STAY;
    sfx(SFX_OK);
    nsave_select(two_slot[0]);
    if (two_mode == MODE_TOGETHER) {
        editor_p2 = 1;
        return SCR_EDITOR;
    }
    two_build_list();
    return SCR_DUO;
}

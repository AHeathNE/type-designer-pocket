#pragma bank 1   // a switchable bank: its screen functions are BANKED (see the Makefile)
// The fonts screen (the three save slots) and the new-font screen. As the Game Boy game's (src/slots.c,
// src/picker.c), with room on the NES to show each font's A-Z.
//
// Fonts:     row 2         TYPE DESIGNER DELUXE
//            rows 6, 12, 18    > FONT 1          12/95 +3
//            rows 7, 13, 19      POCKET SANS     (or SAVE CHECK!; +n counts codes 128-255)
//            rows 9, 15, 21      A-Z: drawn in ink, undrawn as the guide
//            rows 25-26    hints (SELECT: the 2 PLAYERS screen, twop.c)
//
// New font:  row 2         NEW FONT IN SLOT n
//            rows 5, 7     > GUIDE   < POCKET SANS >
//                            START   < EMPTY | COPY IT >
//            rows 10-22    codes 32-126 (the guide in the light colour, a copy in ink); all 224 are copied
//            row 25        hints, or the overwrite confirmation
#include <string.h>
#include "deluxe.h"

uint8_t new_slot;
static uint8_t sel = 0xFF;

// ---- fonts ----

#define SLOT_Y 6
#define SLOT_GAP 6
#define AZ_X 3

static const char *const fonts_map[15] = {
    "0000000000000000",
    "2222222222222222",   // rows 2-3: the name
    "0000000000000000",
    "0000000000000000",   // rows 6-7: slot 1
    "0111111111111110",   // rows 8-9: its A-Z
    "0000000000000000",
    "0000000000000000",   // slot 2
    "0111111111111110",
    "0000000000000000",
    "0000000000000000",   // slot 3
    "0111111111111110",
    "0000000000000000",
    "3333333333333333",   // rows 24-27: hints
    "3333333333333333",
    "0000000000000000",
};

static void count_drawn(const FontSlot *s, uint8_t *basic, uint8_t *ext) {
    uint8_t i;
    *basic = *ext = 0;
    for (i = 0; i < GLYPH_COUNT; i++)
        if (s->used[i >> 3] & (1 << (i & 7))) {
            if (i < BASIC_COUNT) (*basic)++;
            else (*ext)++;
        }
}

static void draw_slot(uint8_t n) {
    FontSlot *s = nsave_slot(n);
    uint8_t y = SLOT_Y + n * SLOT_GAP, i, basic, ext, g, x;
    const uint8_t *guide;
    char name[13];
    memcpy(name, s->name, 12);
    name[12] = 0;
    text_pad(4, y, name, 12);
    count_drawn(s, &basic, &ext);
    text_num(18, y, basic);
    text(basic >= 10 ? 20 : 19, y, "/95");
    if (ext) {   // codes 128-255 drawn too: "+12"
        set_bkg_tile_xy(24, y, TILE_UI('+'));
        text_num(25, y, ext);
    }
    text_pad(4, y + 1, nsave_slot_ok(n) ? template_name(s->template_id) : "SAVE CHECK!", 12);
    for (i = 0; i < 26; i++) {
        g = 'A' - FIRST_CODE + i;
        guide = template_rows(s->template_id, g);
        if (s->used[g >> 3] & (1 << (g & 7))) guide = 0;
        tile_from(n * 26 + i, s->glyphs[g], guide);
        x = AZ_X + i;
        set_bkg_tile_xy(x, y + 3, n * 26 + i);
    }
}

static void draw_cursor(void) {
    uint8_t i;
    for (i = 0; i < SLOT_COUNT; i++) set_bkg_tile_xy(2, SLOT_Y + i * SLOT_GAP, i == sel ? TILE_UI('>') : TILE_BLANK);
}

void fonts_enter(void) BANKED {
    uint8_t i;
    if (sel == 0xFF) sel = nsave_active();
    screen_begin();
    text(6, 2, "TYPE DESIGNER DELUXE");
    for (i = 0; i < SLOT_COUNT; i++) draw_slot(i);
    draw_cursor();
    text(4, 25, "A:OPEN  START:NEW FONT");
    text(4, 26, "B:TITLE SELECT:2 PLAYERS");
    screen_end(fonts_map);
}

uint8_t fonts_update(void) BANKED {
    if ((moves & J_UP) && sel > 0) { sel--; draw_cursor(); sfx(SFX_MOVE); }
    if ((moves & J_DOWN) && sel + 1 < SLOT_COUNT) { sel++; draw_cursor(); sfx(SFX_MOVE); }
    if (pressed & J_A) {
        sfx(SFX_OK);
        nsave_select(sel);
        return SCR_EDITOR;
    }
    if (pressed & J_START) {
        sfx(SFX_OK);
        new_slot = sel;
        return SCR_NEW;
    }
    if (pressed & J_B) {
        sfx(SFX_BACK);
        return SCR_TITLE;
    }
    if (pressed & J_SELECT) {
        sfx(SFX_OK);
        return SCR_TWO;
    }
    return SCR_STAY;
}

// ---- new font ----

#define GRID_X 1
#define GRID_Y 10
#define GRID_W 15
#define CHOICE_X 13
#define NEW_HINT_Y 25

#define PREVIEW_STEP 2   // glyphs redrawn per frame (see draw_new_preview)

static uint8_t row, tmpl, copy, confirm, drawn, preview_next;

static const char *const new_map[15] = {
    "0000000000000000",
    "2222222222222222",   // rows 2-3: title
    "0000000000000000",   // rows 4-7: the choices
    "0000000000000000",
    "0000000000000000",
    "1111111111111110",   // rows 10-23: the preview
    "1111111111111110",
    "1111111111111110",
    "1111111111111110",
    "1111111111111110",
    "1111111111111110",
    "1111111111111110",
    "3333333333333333",   // rows 24-25: hints
    "0000000000000000",
    "0000000000000000",
};

static void draw_choices(void) {
    set_bkg_tile_xy(3, 5, row == 0 ? TILE_UI('>') : TILE_BLANK);
    set_bkg_tile_xy(3, 7, row == 1 ? TILE_UI('>') : TILE_BLANK);
    text_pad(CHOICE_X, 5, template_name(tmpl), 12);
    text_pad(CHOICE_X, 7, tmpl == TEMPLATE_NONE ? "EMPTY" : (copy ? "COPY IT" : "EMPTY"), 12);
}

// The preview is 95 tiles, 1520 bytes, and GBDK sends about 40 bytes of screen writes a frame, waiting (and
// missing button presses) when its buffer is full. So it's redrawn a couple of glyphs a frame instead, from
// newfont_update(): start_preview() starts it over.
static void preview_step(void) {
    uint8_t k;
    const uint8_t *g;
    for (k = 0; k < PREVIEW_STEP && preview_next < BASIC_COUNT; k++) {
        g = tmpl < TEMPLATE_COUNT ? template_rows(tmpl, preview_next) : 0;
        if (copy) tile_from(preview_next, g, 0);
        else tile_from(preview_next, 0, g);
        preview_next++;
    }
}

static void start_preview(void) {
    preview_next = 0;
}

static void new_hints(void) {
    text_pad(4, NEW_HINT_Y, "A:CREATE  B:CANCEL", 24);
}

void newfont_enter(void) BANKED {
    uint8_t i, x, y, basic, ext;
    count_drawn(nsave_slot(new_slot), &basic, &ext);
    drawn = basic + ext;
    row = 0;
    tmpl = 0;
    copy = 0;
    confirm = 0;
    screen_begin();
    text(7, 2, "NEW FONT IN SLOT");
    set_bkg_tile_xy(24, 2, TILE_UI('1' + new_slot));
    text(5, 5, "GUIDE");
    text(5, 7, "START");
    set_bkg_tile_xy(CHOICE_X - 2, 5, TILE_UI('<'));
    set_bkg_tile_xy(CHOICE_X - 2, 7, TILE_UI('<'));
    set_bkg_tile_xy(CHOICE_X + 13, 5, TILE_UI('>'));
    set_bkg_tile_xy(CHOICE_X + 13, 7, TILE_UI('>'));
    for (i = 0; i < BASIC_COUNT; i++) {
        x = GRID_X + 2 * (i % GRID_W);
        y = GRID_Y + 2 * (i / GRID_W);
        set_bkg_tile_xy(x, y, i);
    }
    draw_choices();
    start_preview();
    while (preview_next < BASIC_COUNT) preview_step();   // (all at once while the screen is off)
    new_hints();
    screen_end(new_map);
}

uint8_t newfont_update(void) BANKED {
    preview_step();
    if (confirm) {
        if (pressed & J_B) {
            sfx(SFX_BACK);
            confirm = 0;
            new_hints();
            return SCR_STAY;
        }
        if (!(pressed & J_A)) return SCR_STAY;
    } else {
        if (pressed & J_B) {
            sfx(SFX_BACK);
            return SCR_FONTS;
        }
        if (moves & J_DPAD) sfx(SFX_MOVE);
        if (moves & (J_UP | J_DOWN)) {
            row ^= 1;
            draw_choices();
        }
        if (moves & (J_LEFT | J_RIGHT)) {
            if (row == 0) {
                tmpl = (moves & J_RIGHT) ? template_next(tmpl) : template_next(template_next(template_next(tmpl)));
                if (tmpl == TEMPLATE_NONE) copy = 0;
            } else if (tmpl != TEMPLATE_NONE) {
                copy ^= 1;
            }
            draw_choices();
            start_preview();
        }
        if (!(pressed & J_A)) return SCR_STAY;
        if (drawn) {   // there's a font here: ask first
            sfx(SFX_ERROR);
            confirm = 1;
            text_pad(4, NEW_HINT_Y, "ERASE", 24);
            text_num(10, NEW_HINT_Y, drawn);
            text(drawn >= 100 ? 13 : drawn >= 10 ? 12 : 11, NEW_HINT_Y, "? A:YES B:NO");
            return SCR_STAY;
        }
    }
    sfx(SFX_OK);
    nsave_select(new_slot);
    nsave_reset(tmpl, copy && tmpl < TEMPLATE_COUNT);
    return SCR_EDITOR;
}

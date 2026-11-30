#pragma bank 1   // a switchable bank: its screen functions are BANKED (see the Makefile)
// The split screen for two players, and its results. Three modes (twop.c chooses):
//
//  SIDE BY SIDE  each player on their own font and glyph, as long as they like; P1's START goes back
//  HEAD TO HEAD  both draw the same letter against one clock, starting blank with the guide off. START says
//                you're done: done first, with ink, earns a star. Each player's glyphs go into their own font
//  RELAY         one font; the players take turns, a glyph each against the clock. Only the one whose turn
//                it is can draw; START hands over early
//
//  row 2         the mode
//  row 4         P1 FONT 1                  P2 FONT 2
//  row 6         A #65                      A #65         (each side's glyph)
//  rows 8-15     two canvases, a tile per pixel, at columns 4-11 and 20-27; guide ticks beside each
//                between them (columns 13-17): the round, the letter, the countdown
//  row 17        each side's actual-size glyph and width
//  row 19        each side's stars, DONE, or whose turn it is
//  row 21        the clock, a bar that runs down (timed modes)
//  rows 23-25    hints; row 27 a message
//
//  Each player: D-pad move · A paint · B erase · SELECT tap guide on/off · SELECT + B undo ·
//  SELECT + Left/Right another glyph (SIDE BY SIDE) · START done (timed) or back (P1, SIDE BY SIDE) ·
//  P1 SELECT + START quits a timed game.
//
// In a timed round a glyph starts blank; at the end it's saved if it has ink, and left as it was if not.
// Colour (src/save.h): the split screen shows any ink as ink and paints with ink 1, but keeps each glyph's
// colour plane, so drawing here doesn't lose colour added in the editor.
#include <string.h>
#include "deluxe.h"

#define CAN_Y 8
#define PREVIEW_Y 17
#define STATUS_Y 19
#define BAR_Y 21
#define BAR_X 4
#define BAR_TILES 24
#define HINT_Y 23
#define MSG_Y 27
#define MID_X 13
#define UNDO_MAX 4            // power of two
#define COUNT_FRAMES 40       // each step of 3-2-1-GO
// screen tiles (0-127 are this screen's)
#define REF_TILE 0            // + p: each side's reference character (codes 128-255)
#define PREVIEW_TILE 2        // + p
#define MID_REF_TILE 4
#define TILE_BAR 100          // + 0-8: the clock bar, that many columns filled
#define P_SPRITE 30           // + p: each player's cursor (sprite palette p)

static const uint8_t can_x[2] = {4, 20};

// per player
static uint8_t slot[2], cur[2], cx[2], cy[2], paint[2], guide[2], dirty[2], stroke[2], combo[2];
static uint8_t undo_top[2], undo_count[2], done[2];
// in the screen's RAM (deluxe.h): each side's glyph [2][8] and colour plane [2][8], and its undo history
// [2][UNDO_MAX][16] (glyph, plane)
#define GL(p) (screen_ram + (uint8_t)(p) * 8)
#define PL(p) (screen_ram + 16 + (uint8_t)(p) * 8)
#define UNDO_ROW(p, k) (screen_ram + 32 + (uint8_t)(p) * (UNDO_MAX * 16) + (uint8_t)(k) * 16)
#define SCRATCH (screen_ram + 160)   // [32]: rows being built (local arrays would each take RAM for good)
// the game
static uint8_t rnd, stars[2], counting, msg_timer;
static uint16_t left, total;
static uint8_t bar_px;
static uint8_t drew[2][7];   // bit k: the player drew round k's letter (results)

static const char *const duo_map[15] = {
    "0000000000000000",
    "2222222222222222",   // rows 2-3: the mode
    "0000000000000000",   // rows 4-5: the fonts
    "0000000000000000",   // rows 6-7: the glyphs
    "0111112221111100",   // rows 8-15: the canvases and ticks (ink), the middle (accent)
    "0111112221111100",
    "0111112221111100",
    "0111112221111100",
    "0010000000100000",   // rows 16-17: the actual-size glyphs
    "2222222222222222",   // rows 18-19: status
    "2222222222222222",   // rows 20-21: the clock
    "3333333333333333",   // rows 22-25: hints
    "3333333333333333",
    "2222222222222222",   // rows 26-27: messages
    "0000000000000000",
};

static uint8_t timed(void) {
    return two_mode != MODE_SIDE;
}

// RELAY: whose turn it is; the other player's pad does nothing
static uint8_t active(uint8_t p) {
    return two_mode != MODE_RELAY || (rnd & 1) == p;
}

static void message(const char *s) {
    text_pad(2, MSG_Y, s, 28);
    msg_timer = 90;
}

// ---- drawing a side ----

static uint8_t pix(uint8_t p, uint8_t x, uint8_t y) {   // any ink
    return ((GL(p)[y] | PL(p)[y]) >> (7 - x)) & 1;
}

static void draw_canvas(uint8_t p) {   // a row of 8 tiles at a time
    const uint8_t *g;
    uint8_t x, y, state;
    uint8_t *row = SCRATCH, *grow = SCRATCH + 8;
    g = guide[p] ? template_rows(nsave_slot(slot[p])->template_id, cur[p]) : 0;
    if (g) memcpy(grow, g, 8);
    for (y = 0; y < 8; y++) {
        for (x = 0; x < 8; x++) {
            if (pix(p, x, y)) state = CELL_INK;
            else if (g && ((grow[y] >> (7 - x)) & 1)) state = CELL_GUIDE;
            else state = CELL_OFF;
            row[x] = TILE_CANVAS + state * 4;   // the top-left corner tile: grid lines along its top and left
        }
        set_bkg_tiles(can_x[p], CAN_Y + y, 8, 1, row);
    }
}

static void draw_cell(uint8_t p, uint8_t x, uint8_t y) {
    const uint8_t *g = guide[p] ? template_rows(nsave_slot(slot[p])->template_id, cur[p]) : 0;
    uint8_t state;
    if (pix(p, x, y)) state = CELL_INK;
    else if (g && ((g[y] >> (7 - x)) & 1)) state = CELL_GUIDE;
    else state = CELL_OFF;
    set_bkg_tile_xy(can_x[p] + x, CAN_Y + y, TILE_CANVAS + state * 4);
}

static void draw_preview(uint8_t p) {
    FontSlot *s = nsave_slot(slot[p]);
    uint8_t *any = SCRATCH, r;
    for (r = 0; r < 8; r++) any[r] = GL(p)[r] | PL(p)[r];
    tile_from(PREVIEW_TILE + p, any, 0);
    text(can_x[p] + 2, PREVIEW_Y, "W");
    text_num(can_x[p] + 3, PREVIEW_Y, rows_width(GL(p), s->widths[cur[p]], s->space_width));
}

static void draw_header(uint8_t p) {
    set_bkg_tile_xy(can_x[p], 6, ref_tile(cur[p], REF_TILE + p));
    text(can_x[p] + 2, 6, "#");
    text_num(can_x[p] + 3, 6, FIRST_CODE + cur[p]);
}

static void place_cursor(uint8_t p) {
    if (counting || !active(p)) {
        hide_sprite(P_SPRITE + p);
        return;
    }
    move_sprite(P_SPRITE + p, (can_x[p] + cx[p]) * 8 + DEVICE_SPRITE_PX_OFFSET_X,
                (CAN_Y + cy[p]) * 8 + DEVICE_SPRITE_PX_OFFSET_Y);
}

static void draw_status(uint8_t p) {
    uint8_t x = can_x[p];
    text_pad(x, STATUS_Y, "", 8);
    if (two_mode == MODE_HEAD) {
        set_bkg_tile_xy(x, STATUS_Y, TILE_UI('*'));
        text_num(x + 1, STATUS_Y, stars[p]);
        if (done[p]) text(x + 3, STATUS_Y, "DONE");
    } else if (two_mode == MODE_RELAY && active(p) && rnd < two_count) {
        text(x, STATUS_Y, "YOUR GO");
    }
}

// open glyph i on side p (its saved drawing, or blank in a timed round)
static void open_glyph(uint8_t p, uint8_t i) {
    cur[p] = i;
    if (timed()) {
        memset(GL(p), 0, 8);
        memset(PL(p), 0, 8);
    } else {
        memcpy(GL(p), nsave_slot(slot[p])->glyphs[i], 8);
        nsave_plane(slot[p], i, PL(p));
    }
    undo_count[p] = 0;
    draw_header(p);
    draw_canvas(p);
    draw_preview(p);
}

static void commit(uint8_t p) {
    if (!dirty[p]) return;
    if (!commit_glyph_to(slot[p], cur[p], GL(p), PL(p))) message("COLOR STORE FULL");
    dirty[p] = 0;
}

static void snapshot(uint8_t p) {
    memcpy(UNDO_ROW(p, undo_top[p]), GL(p), 8);
    memcpy(UNDO_ROW(p, undo_top[p]) + 8, PL(p), 8);
    undo_top[p] = (undo_top[p] + 1) & (UNDO_MAX - 1);
    if (undo_count[p] < UNDO_MAX) undo_count[p]++;
}

static void undo(uint8_t p) {
    if (!undo_count[p]) {
        sfx(SFX_ERROR);
        return;
    }
    undo_top[p] = (undo_top[p] - 1) & (UNDO_MAX - 1);
    undo_count[p]--;
    memcpy(GL(p), UNDO_ROW(p, undo_top[p]), 8);
    memcpy(PL(p), UNDO_ROW(p, undo_top[p]) + 8, 8);
    dirty[p] = 1;
    draw_canvas(p);
    draw_preview(p);
    if (!timed()) commit(p);
    sfx(SFX_BACK);
}

static void set_pix(uint8_t p, uint8_t x, uint8_t y, uint8_t v) {
    uint8_t bit = 0x80 >> x;
    if (pix(p, x, y) == v) return;
    if (stroke[p]) {
        snapshot(p);
        stroke[p] = 0;
    }
    if (v) GL(p)[y] |= bit;   // ink 1
    else GL(p)[y] &= ~bit;
    PL(p)[y] &= ~bit;
    sfx(v ? SFX_INK : SFX_ERASE);
    dirty[p] = 1;
    draw_cell(p, x, y);
    draw_preview(p);
}

static uint8_t has_ink(uint8_t p) {
    uint8_t r, any = 0;
    for (r = 0; r < 8; r++) any |= GL(p)[r] | PL(p)[r];
    return any;
}

// SIDE BY SIDE: previous / next glyph in code order (127 skipped)
static void step_glyph(uint8_t p, int8_t dir) {
    uint8_t i = cur[p];
    commit(p);
    do {
        i = dir < 0 ? (i ? i - 1 : GLYPH_COUNT - 1) : (i + 1 < GLYPH_COUNT ? i + 1 : 0);
    } while (i == UNUSED_GLYPH);
    open_glyph(p, i);
}

// ---- the clock ----

static void bar_draw(void) {
    uint8_t px = (uint8_t)(((uint32_t)left * (BAR_TILES * 8)) / total), t, f, lo, hi;
    if (px == bar_px) return;
    lo = (px < bar_px ? px : bar_px) / 8;
    hi = (px > bar_px ? px : bar_px) / 8;
    bar_px = px;
    for (t = lo; t <= hi && t < BAR_TILES; t++) {   // only the tiles that changed
        f = px > t * 8 ? px - t * 8 : 0;
        set_bkg_tile_xy(BAR_X + t, BAR_Y, TILE_BAR + (f > 8 ? 8 : f));
    }
}

static void bar_full(void) {
    uint8_t t;
    for (t = 0; t < BAR_TILES; t++) set_bkg_tile_xy(BAR_X + t, BAR_Y, TILE_BAR + 8);
    bar_px = BAR_TILES * 8;
}

static void make_bar_tiles(void) {
    uint8_t t[16], f, x, y;
    for (f = 0; f <= 8; f++) {
        memset(t, 0, sizeof t);
        for (y = 2; y < 6; y++)
            for (x = 0; x < f; x++) { t[y * 2] |= 0x80 >> x; t[y * 2 + 1] |= 0x80 >> x; }
        set_bkg_data(TILE_BAR + f, 1, t);
    }
}

// ---- rounds ----

static void draw_middle(void) {
    text_pad(MID_X, 9, "", 5);
    text_pad(MID_X, 10, "", 5);
    if (rnd >= two_count) return;
    text(MID_X, 9, two_mode == MODE_RELAY ? "TURN" : "ROUND");
    text_num(MID_X, 10, rnd + 1);
    set_bkg_tile_xy(rnd + 1 >= 10 ? MID_X + 2 : MID_X + 1, 10, TILE_UI('/'));
    text_num(rnd + 1 >= 10 ? MID_X + 3 : MID_X + 2, 10, two_count);
    set_bkg_tile_xy(MID_X + 2, 12, ref_tile(two_list[rnd], MID_REF_TILE));
}

static void round_start(void) {
    uint8_t p;
    for (p = 0; p < 2; p++) {
        done[p] = 0;
        guide[p] = 0;   // from memory, as in the Game Boy game's challenge (SELECT shows it)
        stroke[p] = dirty[p] = 0;
        if (two_mode == MODE_RELAY && !active(p) && rnd) {   // waiting: the glyph just drawn on the other side
            cur[p] = two_list[rnd - 1];
            memcpy(GL(p), nsave_slot(slot[p])->glyphs[cur[p]], 8);
            nsave_plane(slot[p], cur[p], PL(p));
            draw_header(p);
            draw_canvas(p);
            draw_preview(p);
        } else {
            open_glyph(p, two_list[rnd]);
        }
        draw_status(p);
        place_cursor(p);
    }
    draw_middle();
    total = left = (uint16_t)two_seconds * 60u;
    bar_full();
}

static void countdown_start(void) {
    counting = 4 * COUNT_FRAMES;
    place_cursor(0);
    place_cursor(1);
}

// keep what has ink this round
static void keep_round(void) {
    uint8_t p;
    for (p = 0; p < 2; p++) {
        if (!active(p) || !has_ink(p)) continue;
        dirty[p] = 1;
        commit(p);
        drew[p][rnd >> 3] |= 1 << (rnd & 7);
    }
}

// the clock ran out, or both are done: on to the next round (or the results)
static uint8_t round_end(void) {
    keep_round();
    rnd++;
    if (rnd >= two_count) {
        sfx(SFX_DONE);
        return SCR_RESULTS;
    }
    sfx(SFX_NEXT);
    round_start();
    return SCR_STAY;
}

static void say_done(uint8_t p) {   // START in a timed round
    uint8_t other = p ^ 1;
    if (!has_ink(p)) {
        sfx(SFX_ERROR);
        message("DRAW SOMETHING FIRST");
        return;
    }
    done[p] = 1;
    if (two_mode == MODE_HEAD && !done[other]) {
        stars[p]++;
        message(p ? "P2 FIRST: A STAR" : "P1 FIRST: A STAR");
    }
    sfx(SFX_OK);
    draw_status(p);
    hide_sprite(P_SPRITE + p);
}

// ---- a player's buttons ----

static uint8_t player(uint8_t p, uint8_t k, uint8_t pr, uint8_t rel, uint8_t mv) {
    uint8_t moved = 0;
    if (p == 0 && timed() && (k & J_SELECT) && (pr & J_START)) {   // stop: the results so far
        keep_round();
        two_count = rnd + 1;
        sfx(SFX_DONE);
        return SCR_RESULTS;
    }
    if (!active(p) || done[p]) return SCR_STAY;
    if ((rel & J_SELECT) && !combo[p]) {
        guide[p] ^= 1;
        draw_canvas(p);
    }
    if (rel & J_SELECT) combo[p] = 0;
    if (k & J_SELECT) {
        if (pr & J_B) { undo(p); combo[p] = 1; }
        if (!timed() && (mv & (J_LEFT | J_UP))) { step_glyph(p, -1); combo[p] = 1; }
        if (!timed() && (mv & (J_RIGHT | J_DOWN))) { step_glyph(p, 1); combo[p] = 1; }
        if (pr & J_START) combo[p] = 1;
        return SCR_STAY;
    }
    if (pr & J_START) {
        if (!timed()) {
            if (p == 0) {
                commit(0);
                commit(1);
                sfx(SFX_BACK);
                return SCR_TWO;
            }
            return SCR_STAY;
        }
        say_done(p);
        return SCR_STAY;
    }
    if ((mv & J_LEFT) && cx[p] > 0) { cx[p]--; moved = 1; }
    if ((mv & J_RIGHT) && cx[p] < 7) { cx[p]++; moved = 1; }
    if ((mv & J_UP) && cy[p] > 0) { cy[p]--; moved = 1; }
    if ((mv & J_DOWN) && cy[p] < 7) { cy[p]++; moved = 1; }
    if (moved) place_cursor(p);
    if (pr & (J_A | J_B)) stroke[p] = 1;
    if (pr & J_A) {
        paint[p] = !pix(p, cx[p], cy[p]);
        set_pix(p, cx[p], cy[p], paint[p]);
    } else if ((k & J_A) && moved) {
        set_pix(p, cx[p], cy[p], paint[p]);
    }
    if ((pr & J_B) || ((k & J_B) && moved)) set_pix(p, cx[p], cy[p], 0);
    if (!(k & (J_A | J_B))) {
        stroke[p] = 0;
        if (!timed()) commit(p);   // (a timed round saves at its end)
    }
    return SCR_STAY;
}

// ---- screen ----

static const char *const mode_titles[TWO_MODES] = {"", "SIDE BY SIDE", "HEAD TO HEAD", "RELAY"};

void duo_enter(void) BANKED {
    uint8_t p, i, x;
    char *name = (char *)SCRATCH + 16;
    screen_begin();
    make_bar_tiles();
    x = (32 - strlen(mode_titles[two_mode])) / 2;
    text(x, 2, mode_titles[two_mode]);
    slot[0] = two_slot[0];
    slot[1] = two_mode == MODE_RELAY ? two_slot[0] : two_slot[1];
    for (p = 0; p < 2; p++) {
        text(can_x[p] - 2, 4, p ? "P2" : "P1");
        memcpy(name, nsave_slot(slot[p])->name, 12);
        name[12] = 0;
        for (i = 12; i && name[i - 1] == ' '; i--) name[i - 1] = 0;
        text(can_x[p] + 1, 4, name);
        set_bkg_tile_xy(can_x[p] - 1, CAN_Y + 1, TILE_TICK);   // cap line
        set_bkg_tile_xy(can_x[p] - 1, CAN_Y + 2, TILE_TICK);   // x-height
        set_bkg_tile_xy(can_x[p] - 1, CAN_Y + 7, TILE_TICK);   // baseline
        set_bkg_tile_xy(can_x[p], PREVIEW_Y, PREVIEW_TILE + p);
        set_sprite_tile(P_SPRITE + p, SPR_BOX);
        set_sprite_prop(P_SPRITE + p, p);   // sprite palette p: each player's colour
        cx[p] = 1;
        cy[p] = 1;
        stars[p] = 0;
        combo[p] = 0;
        guide[p] = 1;
        dirty[p] = stroke[p] = done[p] = 0;
        memset(drew[p], 0, sizeof drew[p]);
    }
    rnd = 0;
    counting = 0;
    msg_timer = 0;
    if (timed()) {
        text(2, HINT_Y, "A:INK B:RUB SEL:GUIDE");
        text(2, HINT_Y + 1, "SEL+B:UNDO  START:DONE");
        text(2, HINT_Y + 2, "P1 SEL+START:STOP");
        round_start();
        countdown_start();
    } else {
        for (p = 0; p < 2; p++) {
            open_glyph(p, 'A' - FIRST_CODE);
            place_cursor(p);
        }
        text(2, HINT_Y, "A:INK B:RUB SEL:GUIDE");
        text(2, HINT_Y + 1, "SEL<>:GLYPH SEL+B:UNDO");
        text(2, HINT_Y + 2, "P1 START:BACK");
    }
    screen_end(duo_map);
}

static const char *const count_words[4] = {"GO!", "1", "2", "3"};

uint8_t duo_update(void) BANKED {
    uint8_t next, step;
    if (msg_timer && --msg_timer == 0) text_pad(2, MSG_Y, "", 28);
    if (counting) {   // 3-2-1-GO
        if (counting % COUNT_FRAMES == 0) {
            step = counting / COUNT_FRAMES - 1;
            text_pad(MID_X + 1, 14, count_words[step], 4);
            sfx(step ? SFX_COUNT : SFX_GO);
        }
        if (--counting == 0) {
            text_pad(MID_X + 1, 14, "", 4);
            place_cursor(0);
            place_cursor(1);
            draw_status(0);
            draw_status(1);
        }
        return SCR_STAY;
    }
    next = player(0, keys, pressed, released, moves);
    if (next != SCR_STAY) return next;
    next = player(1, keys2, pressed2, released2, moves2);
    if (next != SCR_STAY) return next;
    if (!timed()) return SCR_STAY;
    if ((two_mode == MODE_HEAD && done[0] && done[1]) || (two_mode == MODE_RELAY && done[rnd & 1]))
        return round_end();
    if (--left == 0) return round_end();
    if (left <= 180 && left % 60 == 0) sfx(SFX_TICK);   // the last three seconds
    bar_draw();
    return SCR_STAY;
}

// ---- results ----
//
//  row 2         the mode
//  row 4         P1 *3   P2 *5 (HEAD TO HEAD) or ONE FONT BY TWO (RELAY)
//  row 5         P2 WINS! / A DRAW
//  rows 8-20     each round: the letter, then P1's and P2's glyphs (HEAD TO HEAD) or the glyph and who drew it
//                (RELAY), 4 to a row; a letter not drawn shows its guide in the light colour
//  row 25        hints

static const char *const results_map[15] = {
    "0000000000000000",
    "2222222222222222",   // rows 2-3: the mode
    "2222222222222222",   // rows 4-5: the score
    "0000000000000000",
    "0100010001000100",   // rows 8-21: the glyphs (ink)
    "0100010001000100",
    "0100010001000100",
    "0100010001000100",
    "0100010001000100",
    "0100010001000100",
    "0100010001000100",
    "0000000000000000",
    "3333333333333333",   // rows 24-25: hints
    "0000000000000000",
    "0000000000000000",
};

static void result_tile(uint8_t tile, uint8_t p, uint8_t k) {
    FontSlot *s = nsave_slot(slot[p]);
    uint8_t g = two_list[k];
    if (drew[p][k >> 3] & (1 << (k & 7))) tile_from(tile, s->glyphs[g], 0);
    else tile_from(tile, 0, template_rows(s->template_id, g));   // not drawn: its guide, light
}

void results_enter(void) BANKED {
    uint8_t k, x, y, owner;
    screen_begin();
    text((32 - strlen(mode_titles[two_mode])) / 2, 2, mode_titles[two_mode]);
    if (two_mode == MODE_HEAD) {
        text(8, 4, "P1 *");
        text_num(12, 4, stars[0]);
        text(17, 4, "P2 *");
        text_num(21, 4, stars[1]);
        text(11, 5, stars[0] > stars[1] ? "P1 WINS!" : stars[1] > stars[0] ? "P2 WINS!" : "A DRAW!");
    } else {
        text(9, 4, "ONE FONT BY TWO");
    }
    for (k = 0; k < two_count && k < 28; k++) {
        x = 1 + 8 * (k % 4);
        y = 8 + 2 * (k / 4);
        set_bkg_tile_xy(x, y, ref_tile(two_list[k], 64 + k));
        if (two_mode == MODE_HEAD) {
            result_tile(2 * k, 0, k);
            result_tile(2 * k + 1, 1, k);
            set_bkg_tile_xy(x + 1, y, 2 * k);
            set_bkg_tile_xy(x + 2, y, 2 * k + 1);
        } else {
            owner = k & 1;
            result_tile(2 * k, owner, k);
            set_bkg_tile_xy(x + 1, y, 2 * k);
            set_bkg_tile_xy(x + 2, y, TILE_UI('1' + owner));
        }
    }
    text(4, 25, "A:PLAY AGAIN  B:DONE");
    screen_end(results_map);
}

uint8_t results_update(void) BANKED {
    if (pressed & (J_A | J_START)) {
        sfx(SFX_OK);
        two_build_list();
        return SCR_DUO;
    }
    if (pressed & J_B) {
        sfx(SFX_BACK);
        return SCR_TWO;
    }
    return SCR_STAY;
}

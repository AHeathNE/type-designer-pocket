#pragma bank 1   // a BANKED screen or helper: see "ROM banks" in the Makefile
// Character map: one page of the character set at a time, in a 16-wide grid, in the design order (A-Z: GB Studio's sheet order).
//
//  row 0   page title, page number
//  row 1   slot name, guide font
//  row 2   SAVE CHECK! (left), NEXT: the next undrawn glyph in the design order (right)
//  rows 3-13 (odd)  glyph rows, columns 2-17: the character set in the design order (A-Z is the sheet order)
//  row 15  selected: reference char, your glyph, code, width
//  row 16  DRAWN n/95 on this page, SEL hint
//  row 17  hints; START opens a menu in the window over rows 9-17: type test, challenge, next glyph,
//          design order, rename, learn, share, fonts, clear font
#include <gb/gb.h>
#include "app.h"
#include "gfx.h"
#include "input.h"
#include "save.h"
#include "sound.h"

#define GRID_X 2
#define GRID_Y 3
#define REF_TILE 100
#define NEXT_TILE 101
#define MENU_X 4
#define MENU_Y 7
#define MENU_W 16
enum { MI_TEST, MI_CHALLENGE, MI_NEXT, MI_ORDER, MI_RENAME, MI_LEARN, MI_SHARE, MI_FONTS, MI_CLEAR, MAP_MENU_COUNT };
static const char *const menu_labels[MAP_MENU_COUNT] = {"TYPE TEST", "CHALLENGE", "NEXT GLYPH", "ORDER",
                                                        "RENAME", "LEARN", "SHARE (QR)", "FONTS", "CLEAR FONT"};
static const uint8_t menu_targets[MAP_MENU_COUNT] = {SCR_TYPETEST, SCR_CHALLENGE, SCR_STAY, SCR_STAY,
                                                     SCR_RENAME, SCR_LEARN, SCR_SHARE, SCR_SLOTS, SCR_STAY};

// The grid shows the design order: cell k of a page is the glyph at position pfirst[page] + k in order_list.
// For A-Z that is the sheet order, so the pages are the code ranges (page_titles); for the other orders they
// are runs of the list. Positions 0-222: the glyphs but code 127's.
static const uint8_t pfirst[PAGE_COUNT] = {0, 95, 159};

static uint8_t page, menu_open, menu_sel, menu_confirm;
static uint8_t pos;   // the cursor's place in the order: order_list[pos] == current

static uint8_t pos_of(uint8_t glyph) {
    uint8_t p;
    order_build();
    for (p = 0; order_list[p] != glyph; p++) {}
    return p;
}

static uint8_t page_of_pos(uint8_t p) {
    return p < pfirst[1] ? 0 : (p < pfirst[2] ? 1 : 2);
}

static uint8_t cell_glyph(uint8_t k) {
    return order_list[pfirst[page] + k];
}

static void set_pos(uint8_t p) {
    pos = p;
    current = order_list[p];
}

static void draw_info(void) {
    uint8_t k = pos - pfirst[page];
    set_bkg_tile_xy(2, 15, ref_tile(current, REF_TILE));
    set_bkg_tile_xy(4, 15, k);
    text(6, 15, "#");
    text_num(7, 15, FIRST_CODE + current);
    text(11, 15, "W");
    text_num(12, 15, glyph_width(current));
    bars_place(GRID_X, GRID_Y, k);
}

static void draw_count(void) {
    uint8_t i, n = 0, cells = page_cells[page];
    for (i = 0; i < cells; i++)
        if (glyph_has_ink(cell_glyph(i))) n++;
    text(0, 16, "DRAWN");   // columns 0-10 at most ("DRAWN 95/95"), clear of "SEL:PAGE" at 12
    text_frac(6, 16, n, cells, 5);
}

static void draw_next(void) {
    uint8_t n = order_next_undrawn();
    if (n == 0xFF) {
        text_pad(13, 2, "", 7);
        return;
    }
    text(14, 2, "NEXT:");
    set_bkg_tile_xy(19, 2, ref_tile(n, NEXT_TILE));
}

static void draw_page(void) {
    uint8_t k, g, cells = page_cells[page];
    order_build();
    if (save_order() == 0) text_pad(0, 0, page_titles[page], 17);
    else {   // "ORDER: CONTROL": the page number at the right says which third of the order this is
        text_pad(0, 0, "", 17);
        text(0, 0, "ORDER:");
        order_name(7, 0, 0);
    }
    set_bkg_tile_xy(17, 0, TILE_UI('1' + page));
    text(18, 0, "/3");
    fill_bkg_rect(GRID_X, GRID_Y, 16, 11, TILE_BLANK);
    for (k = 0; k < cells; k++) {
        g = cell_glyph(k);
        glyph_tile(k, g, !glyph_has_ink(g));
        set_bkg_tile_xy(GRID_X + k % 16, GRID_Y + 2 * (k / 16), k);
    }
    draw_count();
}

// ---- START menu, in the window layer ----

static void menu_draw(void) {
    uint8_t i;
    fill_win_rect(0, 0, MENU_W, MAP_MENU_COUNT + 2, TILE_BLANK);
    set_win_tile_xy(0, 0, TILE_FRAME_C);
    for (i = 1; i < MENU_W; i++) set_win_tile_xy(i, 0, TILE_FRAME_H);
    for (i = 1; i < MAP_MENU_COUNT + 2; i++) set_win_tile_xy(0, i, TILE_FRAME_V);
    for (i = 0; i < MAP_MENU_COUNT; i++) {
        win_text(1, 1 + i, i == menu_sel ? ">" : " ");
        win_text(2, 1 + i, menu_labels[i]);
    }
    order_name(8, 1 + MI_ORDER, 1);   // A cycles it
    win_text(2, MAP_MENU_COUNT + 1, menu_confirm ? "A:ERASE B:NO " : "B:CLOSE      ");
}

static uint8_t menu_update(void) {
    if (menu_confirm) {   // CLEAR FONT asked: A erases every glyph, anything else backs out
        if (!(pressed & (J_A | J_B | J_START))) return SCR_STAY;
        menu_confirm = 0;
        if (pressed & J_A) {
            sfx(SFX_OK);
            save_reset(font.template_id, 0);   // keeps the name and guide; every glyph, width and the space
            menu_open = 0;
            HIDE_WIN;
            bars_show();
            draw_next();
            draw_page();
            draw_info();
            return SCR_STAY;
        }
        sfx(SFX_BACK);
        menu_draw();
        return SCR_STAY;
    }
    if (pressed & (J_B | J_START)) {
        sfx(SFX_BACK);
        menu_open = 0;
        HIDE_WIN;
        bars_show();
        draw_info();
        return SCR_STAY;
    }
    if (moves & J_UP) { menu_sel = menu_sel ? menu_sel - 1 : MAP_MENU_COUNT - 1; menu_draw(); sfx(SFX_MOVE); }
    if (moves & J_DOWN) { menu_sel = (menu_sel + 1) % MAP_MENU_COUNT; menu_draw(); sfx(SFX_MOVE); }
    if (pressed & J_A) {
        sfx(SFX_OK);
        if (menu_sel == MI_ORDER) {   // stays open, so you can keep cycling
            save_set_order((save_order() + 1) % ORDER_COUNT);
            order_build();
            set_pos(pos_of(current));   // the same glyph, in its new place
            page = page_of_pos(pos);
            menu_draw();
            draw_next();
            draw_page();
            return SCR_STAY;
        }
        if (menu_sel == MI_NEXT) {    // jump to the next undrawn glyph in the order
            uint8_t n = order_next_undrawn();
            menu_open = 0;
            HIDE_WIN;
            bars_show();
            if (n != 0xFF) {
                set_pos(pos_of(n));
                if (page_of_pos(pos) != page) {
                    page = page_of_pos(pos);
                    draw_page();
                }
            }
            draw_info();
            return SCR_STAY;
        }
        if (menu_sel == MI_CLEAR) {
            menu_confirm = 1;
            menu_draw();
            return SCR_STAY;
        }
        menu_open = 0;
        learn_back = SCR_MAP;
        return menu_targets[menu_sel];
    }
    return SCR_STAY;
}

// ---- screen ----

void map_enter(void) BANKED {
    uint8_t i;
    if (current == UNUSED_GLYPH) current = UNUSED_GLYPH - 1;
    set_pos(pos_of(current));
    page = page_of_pos(pos);
    menu_open = 0;
    menu_confirm = 0;
    DISPLAY_OFF;
    gfx_clear();
    for (i = 0; i < 12 && font.name[i]; i++) set_bkg_tile_xy(i, 1, TILE_UI(font.name[i]));
    text(14, 1, font.template_id < TEMPLATE_COUNT ? template_short[font.template_id] : "-");
    if (save_status == SAVE_DAMAGED) text(0, 2, "SAVE CHECK!");
    draw_next();
    draw_page();
    text(12, 16, "SEL:PAGE");
    text(0, 17, "A:EDIT  START:MENU");
    bars_show();
    draw_info();
    SHOW_BKG;
    SHOW_SPRITES;
    DISPLAY_ON;
}

static void go_page(uint8_t p, uint8_t k) {
    page = p;
    if (k >= page_cells[p]) k = page_cells[p] - 1;
    set_pos(pfirst[p] + k);
    draw_page();
}

uint8_t map_update(void) BANKED {
    uint8_t k = pos - pfirst[page], cells = page_cells[page], was = pos;
    uint8_t last_row = (cells - 1) / 16;

    if (menu_open) return menu_update();

    if (moves & J_LEFT) {
        if (k) set_pos(pos - 1);
        else go_page(page ? page - 1 : PAGE_COUNT - 1, 0xFF);
    }
    if (moves & J_RIGHT) {
        if (k + 1 < cells) set_pos(pos + 1);
        else go_page((page + 1) % PAGE_COUNT, 0);
    }
    if (moves & J_UP) {
        if (k >= 16) set_pos(pos - 16);
        else {   // up from the top row: the bottom row of the page before, same column
            uint8_t p = page ? page - 1 : PAGE_COUNT - 1;
            go_page(p, ((page_cells[p] - 1) / 16) * 16 + k % 16);
        }
    }
    if (moves & J_DOWN) {
        if (k / 16 < last_row) set_pos((k + 16 < cells) ? pos + 16 : pfirst[page] + cells - 1);
        else go_page((page + 1) % PAGE_COUNT, k % 16);
    }
    if (pressed & J_SELECT) go_page((page + 1) % PAGE_COUNT, k);
    if (pos != was || (pressed & J_SELECT)) {
        draw_info();
        sfx(SFX_MOVE);
    }

    if (pressed & J_A) { sfx(SFX_OK); return SCR_EDITOR; }
    if (pressed & J_B) { sfx(SFX_BACK); return SCR_SLOTS; }
    if (pressed & J_START) {
        sfx(SFX_OK);
        menu_open = 1;
        menu_sel = 0;
        hide_sprites();
        menu_draw();
        move_win(MENU_X * 8 + 7, MENU_Y * 8);
        SHOW_WIN;
    }
    return SCR_STAY;
}

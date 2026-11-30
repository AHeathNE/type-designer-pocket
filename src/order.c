#pragma bank 2   // a BANKED screen or helper: see "ROM banks" in the Makefile
// Design orders: the sequence the editor's SELECT + Left/Right, the map's NEXT GLYPH and the challenge
// follow. Each order lists some characters first; everything else follows in code order.
#include <gb/gb.h>
#include <string.h>
#include "app.h"
#include "gfx.h"
#include "save.h"

static const char *const order_names[ORDER_COUNT] = {"A-Z", "CONTROL", "HAMBURG", "FREQUENT"};

void order_name(uint8_t x, uint8_t y, uint8_t win) BANKED {
    if (win) win_text(x, y, order_names[save_order()]);
    else text_pad(x, y, order_names[save_order()], 8);
}
static const char *const order_first[ORDER_COUNT] = {
    "",
    // n and o set the stems, spacing and curves, then H and O for capitals; then each family:
    // straights, rounds, diagonals, the rest
    "nohmurlicedbpqvwxykzagfstj" "HOEFLTICGDQBPRUJAVWXYKMNZS",
    // the classic test word, lowercase then capitals
    "hamburgefonstiv" "HAMBURGEFONSTIV",
    // English letters, most used first
    "etaoinshrdlcumwfgypbvkjxqz" "ETAOINSHRDLCUMWFGYPBVKJXQZ",
};

uint8_t order_list[GLYPH_COUNT - 1];   // glyph indexes, every one but 127
static uint8_t built = 0xFF;

void order_build(void) BANKED {
    uint8_t seen[GLYPH_COUNT / 8], n = 0, i;
    const char *p;
    if (built == save_order()) return;
    built = save_order();
    memset(seen, 0, sizeof seen);
    for (p = order_first[built]; *p; p++) {
        i = (uint8_t)*p - FIRST_CODE;
        if (seen[i >> 3] & (1 << (i & 7))) continue;
        seen[i >> 3] |= 1 << (i & 7);
        order_list[n++] = i;
    }
    for (i = 0; i < GLYPH_COUNT; i++) {
        if (i == UNUSED_GLYPH || (seen[i >> 3] & (1 << (i & 7)))) continue;
        order_list[n++] = i;
    }
}

uint8_t order_step(uint8_t i, int8_t dir) BANKED {
    uint8_t k;
    order_build();
    for (k = 0; order_list[k] != i; k++) {}
    if (dir < 0) k = k ? k - 1 : GLYPH_COUNT - 2;
    else k = (k + 1 < GLYPH_COUNT - 1) ? k + 1 : 0;
    return order_list[k];
}

// The first glyph in the order that isn't drawn yet (spaces and the soft hyphen don't count), or 0xFF.
uint8_t order_next_undrawn(void) BANKED {
    uint8_t k, i, code;
    order_build();
    for (k = 0; k < GLYPH_COUNT - 1; k++) {
        i = order_list[k];
        code = FIRST_CODE + i;
        if (code == 32 || code == 160 || code == 173) continue;
        if (!glyph_has_ink(i)) return i;
    }
    return 0xFF;
}

// ---- START FROM: the table is in from.h, shared with the NES version ----
#include "from.h"

uint16_t from_source(uint8_t code) BANKED {
    return from_find(code);
}

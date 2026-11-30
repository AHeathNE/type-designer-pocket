// The save, in battery RAM at $6000-$7FFF: the same bytes as the Game Boy game's save (src/save.h,
// tools/tdpsave.py), so the website and sav2font.py read it unchanged.
//
// The NES has only 2 KB of work RAM, so unlike the Game Boy game there's no working copy of the font: the
// editor keeps the one glyph being drawn in RAM and commit_glyph() writes it into the slot, each time a stroke
// or a tool is done.
//
// Re-sealing a slot means a checksum over its 2060 bytes, about 5 frames of the NES's time, and the buttons
// wait for it. So slots are re-sealed a piece at a time instead: nsave_seal_slot() starts one (two players
// can each have one going) and nsave_tick(), once a frame, does SEAL_STEP bytes of the first (about 17
// frames for a slot). Anything that reads a slot's checksum or changes the active slot finishes them first
// (nsave_flush). If the power goes in between, the data is all there and the slot shows SAVE CHECK! until it's
// next changed. The colour pool (src/save.h) is sealed the same way, as job POOL_JOB.
#include <string.h>
#include "deluxe.h"

#define SRAM ((uint8_t *)0x6000)
#define SLOT_STRIDE 2064u

#define SEAL_STEP 128

#define POOL (SRAM + POOL_OFFSET)
#define POOL_JOB SLOT_COUNT   // sealing jobs: slots 0-2, then the pool
#define JOBS (SLOT_COUNT + 1)
#define ENTRY(k) ((PoolEntry *)(POOL + sizeof(PoolHeader) + (uint16_t)(k) * POOL_ENTRY))

uint8_t nsave_status;
static uint8_t sealing;   // bit k: job k is being re-sealed
static uint8_t seal_hi[JOBS], seal_lo[JOBS];
static uint16_t seal_pos[JOBS];
static SaveHeader *const header = (SaveHeader *)0x6000;
static PoolHeader *const pool = (PoolHeader *)(0x6000 + POOL_OFFSET);

static void format_pool(void);
static void pool_forget_slot(uint8_t slot);

// CRC-16/CCITT-FALSE, table driven; the table lives in ROM (generated, like src/save.c's at boot)
static const uint8_t crc_hi[256] = {
    0x00, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x81, 0x91, 0xA1, 0xB1, 0xC1, 0xD1, 0xE1, 0xF1, 0x12, 0x02,
    0x32, 0x22, 0x52, 0x42, 0x72, 0x62, 0x93, 0x83, 0xB3, 0xA3, 0xD3, 0xC3, 0xF3, 0xE3, 0x24, 0x34, 0x04, 0x14,
    0x64, 0x74, 0x44, 0x54, 0xA5, 0xB5, 0x85, 0x95, 0xE5, 0xF5, 0xC5, 0xD5, 0x36, 0x26, 0x16, 0x06, 0x76, 0x66,
    0x56, 0x46, 0xB7, 0xA7, 0x97, 0x87, 0xF7, 0xE7, 0xD7, 0xC7, 0x48, 0x58, 0x68, 0x78, 0x08, 0x18, 0x28, 0x38,
    0xC9, 0xD9, 0xE9, 0xF9, 0x89, 0x99, 0xA9, 0xB9, 0x5A, 0x4A, 0x7A, 0x6A, 0x1A, 0x0A, 0x3A, 0x2A, 0xDB, 0xCB,
    0xFB, 0xEB, 0x9B, 0x8B, 0xBB, 0xAB, 0x6C, 0x7C, 0x4C, 0x5C, 0x2C, 0x3C, 0x0C, 0x1C, 0xED, 0xFD, 0xCD, 0xDD,
    0xAD, 0xBD, 0x8D, 0x9D, 0x7E, 0x6E, 0x5E, 0x4E, 0x3E, 0x2E, 0x1E, 0x0E, 0xFF, 0xEF, 0xDF, 0xCF, 0xBF, 0xAF,
    0x9F, 0x8F, 0x91, 0x81, 0xB1, 0xA1, 0xD1, 0xC1, 0xF1, 0xE1, 0x10, 0x00, 0x30, 0x20, 0x50, 0x40, 0x70, 0x60,
    0x83, 0x93, 0xA3, 0xB3, 0xC3, 0xD3, 0xE3, 0xF3, 0x02, 0x12, 0x22, 0x32, 0x42, 0x52, 0x62, 0x72, 0xB5, 0xA5,
    0x95, 0x85, 0xF5, 0xE5, 0xD5, 0xC5, 0x34, 0x24, 0x14, 0x04, 0x74, 0x64, 0x54, 0x44, 0xA7, 0xB7, 0x87, 0x97,
    0xE7, 0xF7, 0xC7, 0xD7, 0x26, 0x36, 0x06, 0x16, 0x66, 0x76, 0x46, 0x56, 0xD9, 0xC9, 0xF9, 0xE9, 0x99, 0x89,
    0xB9, 0xA9, 0x58, 0x48, 0x78, 0x68, 0x18, 0x08, 0x38, 0x28, 0xCB, 0xDB, 0xEB, 0xFB, 0x8B, 0x9B, 0xAB, 0xBB,
    0x4A, 0x5A, 0x6A, 0x7A, 0x0A, 0x1A, 0x2A, 0x3A, 0xFD, 0xED, 0xDD, 0xCD, 0xBD, 0xAD, 0x9D, 0x8D, 0x7C, 0x6C,
    0x5C, 0x4C, 0x3C, 0x2C, 0x1C, 0x0C, 0xEF, 0xFF, 0xCF, 0xDF, 0xAF, 0xBF, 0x8F, 0x9F, 0x6E, 0x7E, 0x4E, 0x5E,
    0x2E, 0x3E, 0x0E, 0x1E
};
static const uint8_t crc_lo[256] = {
    0x00, 0x21, 0x42, 0x63, 0x84, 0xA5, 0xC6, 0xE7, 0x08, 0x29, 0x4A, 0x6B, 0x8C, 0xAD, 0xCE, 0xEF, 0x31, 0x10,
    0x73, 0x52, 0xB5, 0x94, 0xF7, 0xD6, 0x39, 0x18, 0x7B, 0x5A, 0xBD, 0x9C, 0xFF, 0xDE, 0x62, 0x43, 0x20, 0x01,
    0xE6, 0xC7, 0xA4, 0x85, 0x6A, 0x4B, 0x28, 0x09, 0xEE, 0xCF, 0xAC, 0x8D, 0x53, 0x72, 0x11, 0x30, 0xD7, 0xF6,
    0x95, 0xB4, 0x5B, 0x7A, 0x19, 0x38, 0xDF, 0xFE, 0x9D, 0xBC, 0xC4, 0xE5, 0x86, 0xA7, 0x40, 0x61, 0x02, 0x23,
    0xCC, 0xED, 0x8E, 0xAF, 0x48, 0x69, 0x0A, 0x2B, 0xF5, 0xD4, 0xB7, 0x96, 0x71, 0x50, 0x33, 0x12, 0xFD, 0xDC,
    0xBF, 0x9E, 0x79, 0x58, 0x3B, 0x1A, 0xA6, 0x87, 0xE4, 0xC5, 0x22, 0x03, 0x60, 0x41, 0xAE, 0x8F, 0xEC, 0xCD,
    0x2A, 0x0B, 0x68, 0x49, 0x97, 0xB6, 0xD5, 0xF4, 0x13, 0x32, 0x51, 0x70, 0x9F, 0xBE, 0xDD, 0xFC, 0x1B, 0x3A,
    0x59, 0x78, 0x88, 0xA9, 0xCA, 0xEB, 0x0C, 0x2D, 0x4E, 0x6F, 0x80, 0xA1, 0xC2, 0xE3, 0x04, 0x25, 0x46, 0x67,
    0xB9, 0x98, 0xFB, 0xDA, 0x3D, 0x1C, 0x7F, 0x5E, 0xB1, 0x90, 0xF3, 0xD2, 0x35, 0x14, 0x77, 0x56, 0xEA, 0xCB,
    0xA8, 0x89, 0x6E, 0x4F, 0x2C, 0x0D, 0xE2, 0xC3, 0xA0, 0x81, 0x66, 0x47, 0x24, 0x05, 0xDB, 0xFA, 0x99, 0xB8,
    0x5F, 0x7E, 0x1D, 0x3C, 0xD3, 0xF2, 0x91, 0xB0, 0x57, 0x76, 0x15, 0x34, 0x4C, 0x6D, 0x0E, 0x2F, 0xC8, 0xE9,
    0x8A, 0xAB, 0x44, 0x65, 0x06, 0x27, 0xC0, 0xE1, 0x82, 0xA3, 0x7D, 0x5C, 0x3F, 0x1E, 0xF9, 0xD8, 0xBB, 0x9A,
    0x75, 0x54, 0x37, 0x16, 0xF1, 0xD0, 0xB3, 0x92, 0x2E, 0x0F, 0x6C, 0x4D, 0xAA, 0x8B, 0xE8, 0xC9, 0x26, 0x07,
    0x64, 0x45, 0xA2, 0x83, 0xE0, 0xC1, 0x1F, 0x3E, 0x5D, 0x7C, 0x9B, 0xBA, 0xD9, 0xF8, 0x17, 0x36, 0x55, 0x74,
    0x93, 0xB2, 0xD1, 0xF0
};

// (A page of 256 bytes at a time with an 8-bit index: SDCC's 6502 code for a 16-bit pointer and count was
// three times slower, and a slot is checked every time a stroke ends, while the buttons wait.)
static uint16_t slot_crc(const uint8_t *p, uint16_t n) {
    uint8_t hi = 0xFF, lo = 0xFF, idx, i, last;
    while (n >= 256) {
        i = 0;
        do {
            idx = hi ^ p[i];
            hi = lo ^ crc_hi[idx];
            lo = crc_lo[idx];
        } while (++i);
        p += 256;
        n -= 256;
    }
    last = (uint8_t)n;
    for (i = 0; i < last; i++) {
        idx = hi ^ p[i];
        hi = lo ^ crc_hi[idx];
        lo = crc_lo[idx];
    }
    return ((uint16_t)hi << 8) | lo;
}

FontSlot *nsave_slot(uint8_t i) {
    return (FontSlot *)(SRAM + sizeof(SaveHeader) + (uint16_t)i * SLOT_STRIDE);
}

uint8_t nsave_active(void) {
    return header->active < SLOT_COUNT ? header->active : 0;
}

FontSlot *active_slot(void) {
    return nsave_slot(nsave_active());
}

static uint8_t rows_ink(const uint8_t *g) {
    return g[0] | g[1] | g[2] | g[3] | g[4] | g[5] | g[6] | g[7];
}

uint8_t slot_has_ink(uint8_t i) {
    return rows_ink(active_slot()->glyphs[i]);
}

// a sealing job's bytes, and its length (its CRC follows)
static uint8_t *job_base(uint8_t k) {
    return k < SLOT_COUNT ? (uint8_t *)nsave_slot(k) : POOL;
}

static uint16_t job_len(uint8_t k) {
    return k < SLOT_COUNT ? sizeof(FontSlot) - 2 : POOL_SIZE - 2;
}

void nsave_tick(void) {
    uint8_t k, hi, lo, idx, i, n;
    uint16_t pos, len;
    uint8_t *base;
    const uint8_t *p;
    if (!sealing) return;
    for (k = 0; !(sealing & (1 << k)); k++) {}
    hi = seal_hi[k];
    lo = seal_lo[k];
    pos = seal_pos[k];
    base = job_base(k);
    len = job_len(k);
    p = base + pos;
    n = len - pos > SEAL_STEP ? SEAL_STEP : (uint8_t)(len - pos);
    for (i = 0; i < n; i++) {
        idx = hi ^ p[i];
        hi = lo ^ crc_hi[idx];
        lo = crc_lo[idx];
    }
    seal_hi[k] = hi;
    seal_lo[k] = lo;
    seal_pos[k] = pos + n;
    if (pos + n == len) {
        *(uint16_t *)(base + len) = ((uint16_t)hi << 8) | lo;
        sealing &= ~(1 << k);
    }
}

void nsave_flush(void) {
    while (sealing) nsave_tick();
}

uint8_t nsave_slot_ok(uint8_t i) {
    FontSlot *s = nsave_slot(i);
    nsave_flush();
    return s->crc == slot_crc((const uint8_t *)s, sizeof(FontSlot) - 2);
}

static void seal_header(void) {
    header->crc = slot_crc((const uint8_t *)header, sizeof(SaveHeader) - 2);
}

uint8_t nsave_theme(void) {
    return header->theme;
}

void nsave_set_theme(uint8_t t) {
    header->theme = t;
    seal_header();
}

uint8_t nsave_sound(void) {
    return !header->mute;
}

void nsave_set_sound(uint8_t on) {
    header->mute = !on;
    seal_header();
}

static void seal(FontSlot *s) {
    s->crc = slot_crc((const uint8_t *)s, sizeof(FontSlot) - 2);
}

void nsave_seal_slot(uint8_t i) {   // (start again from the top if one was under way: it changed; i may be POOL_JOB)
    sealing |= 1 << i;
    seal_pos[i] = 0;
    seal_hi[i] = seal_lo[i] = 0xFF;
}

void nsave_seal(void) {
    nsave_seal_slot(nsave_active());
}

void nsave_select(uint8_t i) {
    nsave_flush();
    if (header->active != i) {
        header->active = i;
        seal_header();
    }
    nsave_status = nsave_slot_ok(i) ? SAVE_OK : SAVE_DAMAGED;
}

// a new, empty font in slot i, named after it (as the Game Boy game's blank_font)
static void blank(uint8_t i) {
    FontSlot *s = nsave_slot(i);
    memset(s, 0, sizeof(FontSlot));
    memcpy(s->name, "FONT 1      ", 12);
    s->name[5] = '1' + i;
    s->space_width = 4;
    memset(s->widths, WIDTH_AUTO, sizeof s->widths);
}

static void format_save(void) {
    uint8_t i;
    memset(SRAM, 0, 0x2000);
    for (i = 0; i < SLOT_COUNT; i++) {
        blank(i);
        seal(nsave_slot(i));
    }
    memcpy(header->magic, "TDPF", 4);
    header->version = 1;
    header->slot_count = SLOT_COUNT;
    header->active = 0;
    seal_header();
    format_pool();
}

void nsave_init(void) {
    if (header->magic[0] != 'T' || header->magic[1] != 'D' || header->magic[2] != 'P' || header->magic[3] != 'F') {
        format_save();   // nothing of ours here: safe to format
        nsave_status = SAVE_NEW;
        return;
    }
    // ours: never wiped, even if a checksum fails. A save from the Game Boy game has no colour pool yet.
    if (pool->magic[0] != 'T' || pool->magic[1] != 'D' || pool->magic[2] != 'P' || pool->magic[3] != 'C')
        format_pool();
    nsave_status = (header->crc == slot_crc((const uint8_t *)header, sizeof(SaveHeader) - 2) &&
                    nsave_slot_ok(nsave_active())) ? SAVE_OK : SAVE_DAMAGED;
}

// Start the active slot again: empty, keeping its name, on guide `tmpl`, with a copy of the guide's 224
// glyphs if `copy` (as the Game Boy game's save_reset)
void nsave_reset(uint8_t tmpl, uint8_t copy) {
    uint8_t i = nsave_active(), g;
    FontSlot *s = nsave_slot(i);
    char name[12];
    const uint8_t *rows;
    sealing &= ~(1 << i);   // (sealed in full below)
    memcpy(name, s->name, 12);
    blank(i);
    memcpy(s->name, name, 12);
    s->template_id = tmpl;
    if (copy && tmpl < TEMPLATE_COUNT)
        for (g = 0; g < GLYPH_COUNT; g++) {
            rows = template_rows(tmpl, g);
            memcpy(s->glyphs[g], rows, 8);
            if (rows_ink(rows)) s->used[g >> 3] |= 1 << (g & 7);
        }
    seal(s);
    pool_forget_slot(i);
    nsave_status = SAVE_OK;
}

// ---- the colour pool (src/save.h) ----

static const uint8_t default_inks[3] = {INK_AUTO, 0x16, 0x21};   // the screen's ink, red, sky blue

static uint8_t check_of(const uint8_t *rows) {
    uint16_t c = slot_crc(rows, 8);
    return (uint8_t)(c >> 8) ^ (uint8_t)c;
}

static void format_pool(void) {
    uint8_t i;
    memset(POOL, 0, POOL_SIZE);
    memcpy(pool->magic, "TDPC", 4);
    pool->version = 1;
    for (i = 0; i < SLOT_COUNT; i++) memcpy(pool->inks[i], default_inks, 3);
    *(uint16_t *)(POOL + POOL_SIZE - 2) = slot_crc(POOL, POOL_SIZE - 2);
}

// the entry for (slot, glyph): its index, or where it would go (entries are sorted by slot, then glyph)
static uint8_t pool_find(uint8_t slot, uint8_t glyph, uint8_t *found) {
    uint8_t lo = 0, hi = pool->count, mid;
    uint16_t key = ((uint16_t)slot << 8) | glyph, k;
    PoolEntry *e;
    *found = 0;
    while (lo < hi) {
        mid = (lo + hi) >> 1;
        e = ENTRY(mid);
        k = ((uint16_t)e->slot << 8) | e->glyph;
        if (k == key) {
            *found = 1;
            return mid;
        }
        if (k < key) lo = mid + 1;
        else hi = mid;
    }
    return lo;
}

static void pool_remove(uint8_t k) {   // entries after k move down one (GBDK's NES library has no memmove)
    uint8_t *to = (uint8_t *)ENTRY(k);
    uint16_t n = (uint16_t)(pool->count - k - 1) * POOL_ENTRY, j;
    for (j = 0; j < n; j++) to[j] = to[j + POOL_ENTRY];
    pool->count--;
    memset(ENTRY(pool->count), 0, POOL_ENTRY);
}

uint8_t nsave_plane(uint8_t slot, uint8_t glyph, uint8_t *out) {
    uint8_t found, k = pool_find(slot, glyph, &found);
    PoolEntry *e = ENTRY(k);
    if (!found || e->check != check_of(nsave_slot(slot)->glyphs[glyph])) {   // none, or stale
        memset(out, 0, 8);
        return 0;
    }
    memcpy(out, e->plane, 8);
    return 1;
}

// keep (slot, glyph)'s plane, after its rows are written: 0 if the pool is full
static uint8_t pool_put(uint8_t slot, uint8_t glyph, const uint8_t *plane) {
    uint8_t found, k = pool_find(slot, glyph, &found);
    uint8_t *at;
    uint16_t n, j;
    PoolEntry *e;
    if (!plane || !rows_ink(plane)) {   // no colour: no entry
        if (found) {
            pool_remove(k);
            nsave_seal_slot(POOL_JOB);
        }
        return 1;
    }
    if (!found) {
        if (pool->count >= POOL_MAX) return 0;
        at = (uint8_t *)ENTRY(k);
        n = (uint16_t)(pool->count - k) * POOL_ENTRY;
        for (j = n; j; j--) at[j - 1 + POOL_ENTRY] = at[j - 1];   // move the rest up one, from the end
        pool->count++;
        ENTRY(k)->slot = slot;
        ENTRY(k)->glyph = glyph;
    }
    e = ENTRY(k);
    e->check = check_of(nsave_slot(slot)->glyphs[glyph]);
    memcpy(e->plane, plane, 8);
    nsave_seal_slot(POOL_JOB);
    return 1;
}

static void pool_forget_slot(uint8_t slot) {   // a font started again: its colour goes, its inks go back
    uint8_t k = 0;
    while (k < pool->count) {
        if (ENTRY(k)->slot == slot) pool_remove(k);
        else k++;
    }
    memcpy(pool->inks[slot], default_inks, 3);
    nsave_seal_slot(POOL_JOB);
}

uint8_t nsave_ink(uint8_t slot, uint8_t k) {
    return pool->inks[slot][k];
}

void nsave_set_ink(uint8_t slot, uint8_t k, uint8_t colour) {
    pool->inks[slot][k] = colour;
    nsave_seal_slot(POOL_JOB);
}

uint8_t nsave_pool_used(void) {
    return pool->count;
}

uint8_t commit_glyph_to(uint8_t slot, uint8_t i, const uint8_t *rows, const uint8_t *plane) {
    FontSlot *s = nsave_slot(slot);
    memcpy(s->glyphs[i], rows, 8);
    if (rows_ink(rows)) s->used[i >> 3] |= 1 << (i & 7);
    else s->used[i >> 3] &= ~(1 << (i & 7));
    nsave_seal_slot(slot);
    return pool_put(slot, i, plane);
}

uint8_t commit_glyph(uint8_t i, const uint8_t *rows, const uint8_t *plane) {
    return commit_glyph_to(nsave_active(), i, rows, plane);
}

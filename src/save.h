// Battery save layout. Must match tools/tdpsave.py (which documents every byte).
#ifndef SAVE_H
#define SAVE_H

#include <stdint.h>

typedef uint8_t glyph_t[8];

#define GLYPH_COUNT 224   // codes 32-255, GB Studio's full range
#define FIRST_CODE 32
#define BASIC_COUNT 95    // codes 32-126
#define UNUSED_GLYPH 95   // code 127 (DEL): not drawn, skipped everywhere
#define SLOT_COUNT 3
#define WIDTH_AUTO 0xFF

typedef struct {
    char magic[4];        // "TDPF"
    uint8_t version;      // 1
    uint8_t slot_count;   // 3
    uint8_t active;       // slot shown at boot
    uint8_t order;        // design order (order.c): 0 A-Z, 1 control, 2 hamburgefonstiv, 3 frequency
    uint8_t mute;         // 1: sound off
    uint8_t theme;        // colour theme on a Game Boy Color (gfx.c) and the NES (nes/src/ui.c, which adds 4-5)
    uint8_t reserved[4];
    uint16_t crc;         // CRC-16/CCITT-FALSE of the 14 bytes above
} SaveHeader;             // 16 bytes

typedef struct {
    char name[12];
    uint8_t template_id;  // guide font: 0 Pocket Sans, 1 Pocket Serif, 2 Classic 8x8, 0xFF none
    uint8_t space_width;
    uint8_t used[GLYPH_COUNT / 8];
    uint8_t widths[GLYPH_COUNT];
    uint8_t glyphs[GLYPH_COUNT][8];
    uint16_t crc;         // CRC-16/CCITT-FALSE of everything above
} FontSlot;               // 2060 bytes

// Colour (Type Designer Deluxe on the NES): a pool after the slots, which the Game Boy game leaves alone.
// A pixel is off, ink 1 (the shape), ink 2 (a second colour inside the shape) or ink 3 (outside it: a
// shadow, an outline). The slot's glyph rows stay the shape (inks 1 and 2), so everything that reads the
// one-bit font still works; a colour glyph adds a plane, set for inks 2 and 3. Planes are kept in the pool
// only for glyphs that use them, sorted by slot then glyph, each with a check of the shape it was drawn on: if
// the shape changes elsewhere (the Game Boy game), the plane is stale and ignored. See tools/tdpsave.py.
#define POOL_OFFSET 0x1840   // 16 + 3 * 2064
#define POOL_SIZE 1984       // to the end of the 8 KB
#define POOL_ENTRY 11
#define POOL_MAX ((POOL_SIZE - sizeof(PoolHeader) - 2) / POOL_ENTRY)   // 178 glyphs
#define INK_AUTO 0xFF        // ink 1's colour: the screen's own ink (exported as black)

typedef struct {
    char magic[4];        // "TDPC"
    uint8_t version;      // 1
    uint8_t count;        // entries in use
    uint8_t inks[SLOT_COUNT][3];   // each font's ink colours, as NES colour numbers (INK_AUTO for ink 1)
    uint8_t reserved;
} PoolHeader;             // 16 bytes, then the entries; a CRC-16 of everything before it in the last 2 bytes

typedef struct {
    uint8_t slot;
    uint8_t glyph;
    uint8_t check;        // the glyph's rows' CRC-16, high byte XOR low byte, when the plane was saved
    uint8_t plane[8];     // bit set: ink 2 (inside the shape) or ink 3 (outside it)
} PoolEntry;              // 11 bytes

#define SAVE_OK 0
#define SAVE_NEW 1        // no save found, formatted a fresh one
#define SAVE_DAMAGED 2    // a checksum failed; data kept as-is, never wiped

typedef struct {
    char name[13];        // NUL-terminated
    uint8_t template_id;
    uint8_t drawn;        // glyphs with ink among codes 32-126
    uint8_t drawn_ext;    // ... and among codes 128-255
    uint8_t ok;           // checksum passed
} SlotInfo;

extern FontSlot font;     // working copy of the active slot, in normal RAM
extern uint8_t save_status;

void save_init(void);
void save_write(void);                       // write the active slot
uint8_t save_active(void);
uint8_t save_order(void);
void save_set_order(uint8_t order);          // written to the header straight away
uint8_t save_sound(void);                    // 1: on
void save_set_sound(uint8_t on);
uint8_t save_theme(void);
void save_set_theme(uint8_t theme);
void save_select(uint8_t slot);              // make a slot active and load it into `font`
void save_slot_info(uint8_t slot, SlotInfo *out);
void save_reset(uint8_t template_id, uint8_t copy);   // blank the active slot, keep its name; copy: fill it
                                                      // with the template's 224 glyphs
uint8_t glyph_has_ink(uint8_t i);
uint16_t crc16(const uint8_t *p, uint16_t n);

#endif

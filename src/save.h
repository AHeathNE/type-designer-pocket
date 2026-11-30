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

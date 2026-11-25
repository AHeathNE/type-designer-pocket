// NES spike: can GBDK's NES port (1) redraw tiles live, (2) read two controllers, (3) keep an 8 KB save in
// battery RAM at $6000? Each answer shows on screen and in memory for tests/nes_spike.mjs to read.
#include <gbdk/platform.h>   // the NES build of GBDK's API
#include <stdint.h>
#include <string.h>

#define SAVE ((volatile uint8_t *)0x6000)

static const uint8_t font[][8] = {
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},   // 0 blank
    {0x00, 0x38, 0x44, 0x44, 0x7C, 0x44, 0x44, 0x00},   // 1 A
    {0x00, 0x78, 0x44, 0x78, 0x44, 0x44, 0x78, 0x00},   // 2 B
    {0x00, 0x44, 0x44, 0x44, 0x44, 0x44, 0x38, 0x00},   // 3 U (player 2's marker)
};

uint8_t boots;     // how many times this cartridge has been switched on (from the save)
uint8_t pad1, pad2;

void main(void) {
    uint8_t live[8], x = 0, frame = 0;
    joypads_t pads;
    DISPLAY_OFF;
    set_bkg_1bpp_data(0, 4, (const uint8_t *)font);   // (GBDK 4.5's NES library has no set_1bpp_colors)
    fill_bkg_rect(0, 0, 32, 30, 0);

    // battery RAM: "TDPF" then a boot counter
    if (SAVE[0] != 'T' || SAVE[1] != 'D' || SAVE[2] != 'P' || SAVE[3] != 'F') {   // (no memcmp either)
        memcpy((void *)SAVE, "TDPF", 4);
        SAVE[4] = 0;
    }
    SAVE[4]++;
    boots = SAVE[4];
    set_bkg_tile_xy(2, 2, 1);                      // A
    set_bkg_tile_xy(4, 2, boots & 3);              // shows the boot count, mod 4, as a tile
    DISPLAY_ON;

    joypad_init(2, &pads);
    while (1) {
        vsync();
        joypad_ex(&pads);
        pad1 = pads.joy0;
        pad2 = pads.joy1;
        // live redraw: tile 5 is a bar that moves one pixel row per frame
        memset(live, 0, 8);
        live[(frame >> 2) & 7] = 0xFF;
        set_bkg_1bpp_data(5, 1, live);
        set_bkg_tile_xy(6, 2, 5);
        // each controller moves its own marker along row 4 (player 1) and row 6 (player 2)
        if (pad1 & J_RIGHT) x++;
        set_bkg_tile_xy(2 + ((x >> 3) & 7), 4, 1);
        set_bkg_tile_xy(2, 6, (pad2 & J_A) ? 3 : 0);
        SAVE[5] = pad1;
        SAVE[6] = pad2;
        frame++;
    }
}

/* SNES spike: can PVSnesLib (1) redraw 4bpp tiles live, (2) set 15-bit palettes, (3) keep a 32 KB battery
   save across a power cycle, (4) read two pads and (5) the SNES Mouse? Each answer is on screen and in the
   variables below, which tests/test_snes_spike.py finds through the symbol file (build/snes/spike.sym).

   Screen: mode 1, BG1 in 16 colours. Row 2: tile 1 (every colour, 0-15), tile 2 (an A in colour 15),
   tile 3 (the live tile: a bar that moves down a row every 4 frames). Each mouse's cursor is tile 2 at the
   mouse's position, in 8x8 cells. */
#include <snes.h>

#define MAP 0x6800          /* VRAM word addresses: the BG1 map and its tiles */
#define TILES 0x2000
#define SRAM_SIZE 0x8000    /* 32 KB */

/* read by the tests */
u16 spk_boots;              /* how many times this cartridge has been switched on (from the save) */
u16 spk_frame;
u16 spk_pad[2];             /* pad_keys of ports 1 and 2 */
u8 spk_mouse[2];            /* mouseConnect */
u8 spk_held[2];             /* mousePressed: bit 0 left, bit 1 right */
u16 spk_mx[2], spk_my[2];   /* where each mouse points, in pixels */
u16 spk_sram_ok;            /* 1 if the 32 KB pattern read back whole at power-on */

u8 tile[32];
u16 pal[16];
u8 buf[256];
u16 mapcell;
u16 oldcell[2];

static const u8 glyph_a[8] = {0x00, 0x38, 0x44, 0x44, 0x7C, 0x44, 0x44, 0x00};

/* 4bpp tile: row r is bytes 2r, 2r+1 (planes 0, 1) and 16+2r, 17+2r (planes 2, 3) */
void tile_clear(void) {
    u8 i;
    for (i = 0; i < 32; i++) tile[i] = 0;
}

void tile_pixel(u8 x, u8 y, u8 c) {
    u8 bit;
    bit = 0x80 >> x;
    if (c & 1) tile[y * 2] |= bit;
    if (c & 2) tile[y * 2 + 1] |= bit;
    if (c & 4) tile[16 + y * 2] |= bit;
    if (c & 8) tile[16 + y * 2 + 1] |= bit;
}

void put_tile(u16 n) {
    dmaCopyVram(tile, TILES + n * 16, 32);
}

void put_cell(u16 x, u16 y, u16 t) {
    mapcell = t;
    dmaCopyVram((u8 *)&mapcell, MAP + y * 32 + x, 2);
}

/* the spike's save pattern: byte i of the 32 KB */
u8 pattern(u16 i) {
    return (u8)((i & 0xFF) ^ (i >> 8) ^ 0x5A);
}

void sram_check_and_count(void) {
    u16 at, i;
    consoleLoadSramWithOffset(buf, 8, 0);
    if (buf[0] != 'T' || buf[1] != 'D' || buf[2] != 'P' || buf[3] != 'S') {
        /* first power-on: fill all 32 KB, then the header */
        for (at = 0; at < SRAM_SIZE; at += 256) {
            for (i = 0; i < 256; i++) buf[i] = pattern(at + i);
            consoleCopySramWithOffset(buf, 256, at);
        }
        buf[0] = 'T'; buf[1] = 'D'; buf[2] = 'P'; buf[3] = 'S';
        buf[4] = 0; buf[5] = 0;
        consoleCopySramWithOffset(buf, 6, 0);
    }
    /* check every byte after the header still holds the pattern */
    spk_sram_ok = 1;
    for (at = 0; at < SRAM_SIZE; at += 256) {
        consoleLoadSramWithOffset(buf, 256, at);
        for (i = (at == 0) ? 8 : 0; i < 256; i++) {
            if (at + i >= SRAM_SIZE - 2) break;   /* the last two bytes mirror the count */
            if (buf[i] != pattern(at + i)) spk_sram_ok = 0;
        }
    }
    consoleLoadSramWithOffset(buf, 6, 0);
    spk_boots = (buf[4] | (buf[5] << 8)) + 1;
    buf[4] = spk_boots & 0xFF;
    buf[5] = spk_boots >> 8;
    consoleCopySramWithOffset(buf, 6, 0);
    consoleCopySramWithOffset(buf + 4, 2, SRAM_SIZE - 2);   /* and at the very end, so all 32 KB is used */
}

void move_cursor(u8 port) {
    u8 dx, dy;
    u16 cell;
    if (!mouseConnect[port]) return;
    /* the mouse reports movement since the last frame: bit 7 the direction (1 left/up), bits 0-6 how far */
    dx = mouse_x[port];
    dy = mouse_y[port];
    if (dx & 0x80) {
        if (spk_mx[port] >= (dx & 0x7F)) spk_mx[port] -= dx & 0x7F; else spk_mx[port] = 0;
    } else {
        spk_mx[port] += dx;
        if (spk_mx[port] > 255) spk_mx[port] = 255;
    }
    if (dy & 0x80) {
        if (spk_my[port] >= (dy & 0x7F)) spk_my[port] -= dy & 0x7F; else spk_my[port] = 0;
    } else {
        spk_my[port] += dy;
        if (spk_my[port] > 223) spk_my[port] = 223;
    }
    spk_held[port] = mousePressed[port];
    cell = (spk_my[port] >> 3) * 32 + (spk_mx[port] >> 3);
    if (cell != oldcell[port]) {
        if (oldcell[port] >= 4 * 32) put_cell(oldcell[port] & 31, oldcell[port] >> 5, 0);
        oldcell[port] = cell;
    }
    if (cell >= 4 * 32) put_cell(cell & 31, cell >> 5, 2);   /* rows 0-3 hold the test tiles */
}

int main(void) {
    u8 x, y, i;

    setScreenOff();
    initMouse(MOUSE_SLOW);
    spk_mx[0] = spk_mx[1] = 128;
    spk_my[0] = spk_my[1] = 112;

    /* 15-bit colours: 0bbbbbgggggrrrrr */
    pal[0] = 0x2108;                 /* paper: dark grey */
    for (i = 1; i < 16; i++) pal[i] = (u16)(i * 2) | ((u16)(31 - i * 2) << 10) | ((u16)i << 5);
    pal[15] = 0x7FFF;                /* white */
    pal[14] = 0x001F;                /* red */
    pal[13] = 0x03E0;                /* green */
    pal[12] = 0x7C00;                /* blue */
    dmaCopyCGram((u8 *)pal, 0, 32);

    /* tile 0 blank, tile 1 every colour, tile 2 an A in colour 15 */
    tile_clear();
    put_tile(0);
    for (y = 0; y < 8; y++)
        for (x = 0; x < 8; x++) tile_pixel(x, y, (x + y * 8) & 15);
    put_tile(1);
    tile_clear();
    for (y = 0; y < 8; y++)
        for (x = 0; x < 8; x++)
            if (glyph_a[y] & (0x80 >> x)) tile_pixel(x, y, 15);
    put_tile(2);
    for (i = 0; i < 32; i++) {
        mapcell = 0;
        for (x = 0; x < 32; x++) dmaCopyVram((u8 *)&mapcell, MAP + i * 32 + x, 2);
    }
    put_cell(2, 2, 1);
    put_cell(4, 2, 2);
    put_cell(6, 2, 3);

    bgSetGfxPtr(0, TILES);
    bgSetMapPtr(0, MAP, SC_32x32);
    setMode(BG_MODE1, 0);
    bgSetDisable(1);
    bgSetDisable(2);

    sram_check_and_count();
    setScreenOn();

    while (1) {
        WaitForVBlank();
        /* live redraw: tile 3 is a bar in colour 13 on row (frame / 4) % 8 */
        tile_clear();
        y = (spk_frame >> 2) & 7;
        for (x = 0; x < 8; x++) tile_pixel(x, y, 13);
        put_tile(3);
        /* a live colour: entry 11 follows the frame counter */
        pal[11] = spk_frame & 0x7FFF;
        dmaCopyCGram((u8 *)&pal[11], 11, 2);

        spk_pad[0] = pad_keys[0];
        spk_pad[1] = pad_keys[1];
        spk_mouse[0] = mouseConnect[0];
        spk_mouse[1] = mouseConnect[1];
        move_cursor(0);
        move_cursor(1);
        spk_frame++;
    }
    return 0;
}

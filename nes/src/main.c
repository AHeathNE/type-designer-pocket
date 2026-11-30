// Type Designer Deluxe (NES): power-on, the frame loop and input. The screens are in title.c, fonts.c and
// editor.c; each has enter() and update(), which returns the next screen.
//
//  TITLE --START--> FONTS --A--> EDITOR --menu FONTS--> FONTS
//                         --START--> NEW FONT --A--> EDITOR, B--> FONTS
//                         --B--> TITLE
#include "deluxe.h"

#define REPEAT_DELAY 14
#define REPEAT_RATE 4

uint8_t keys, pressed, released, moves;
static uint8_t repeat_timer;

static void input(void) {
    uint8_t was = keys;
    keys = joypad();
    pressed = keys & ~was;
    released = was & ~keys;
    moves = 0;
    if (pressed & J_DPAD) {
        moves = pressed & J_DPAD;
        repeat_timer = REPEAT_DELAY;
    } else if ((keys & J_DPAD) && --repeat_timer == 0) {
        moves = keys & J_DPAD;
        repeat_timer = REPEAT_RATE;
    }
}

static void enter(uint8_t scr) {
    switch (scr) {
    case SCR_TITLE: title_enter(); break;
    case SCR_FONTS: fonts_enter(); break;
    case SCR_NEW: newfont_enter(); break;
    default: editor_enter(); break;
    }
}

static uint8_t update(uint8_t scr) {
    switch (scr) {
    case SCR_TITLE: return title_update();
    case SCR_FONTS: return fonts_update();
    case SCR_NEW: return newfont_update();
    default: return editor_update();
    }
}

void main(void) {
    uint8_t scr = SCR_TITLE, next;
    // The template fonts and the screens live in switchable bank 0 (the fixed bank at $C000 is full).
    // Nothing else is banked, so it's mapped in here and stays (see nes/README.md, "Banks").
    SWITCH_ROM(0);
    DISPLAY_OFF;
    nsave_init();
    ui_init();
    sound_init();
    enter(scr);
    while (1) {
        vsync();
        input();
        sound_update();
        nsave_tick();
        next = update(scr);
        if (next != SCR_STAY) {
            scr = next;
            enter(scr);
        }
    }
}

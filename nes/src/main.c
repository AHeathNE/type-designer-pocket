// Type Designer Deluxe (NES): power-on, the frame loop and input. The screens are in title.c, fonts.c and
// editor.c; each has enter() and update(), which returns the next screen.
//
//  TITLE --START--> FONTS --A--> EDITOR --menu FONTS--> FONTS
//                         --START--> NEW FONT --A--> EDITOR, B--> FONTS
//                         --SELECT--> 2 PLAYERS --A--> EDITOR (TOGETHER) or DUO (the others) --> RESULTS
//                         --B--> TITLE
#include "deluxe.h"

#define REPEAT_DELAY 14
#define REPEAT_RATE 4

uint8_t keys, pressed, released, moves;
uint8_t keys2, pressed2, released2, moves2;
uint8_t frame;
uint8_t screen_ram[SCREEN_RAM];
static uint8_t repeat_timer, repeat_timer2;
static joypads_t pads;

// edges and d-pad auto-repeat for one pad
static void pad(uint8_t now, uint8_t *k, uint8_t *p, uint8_t *r, uint8_t *m, uint8_t *timer) {
    uint8_t was = *k;
    *k = now;
    *p = now & ~was;
    *r = was & ~now;
    *m = 0;
    if (*p & J_DPAD) {
        *m = *p & J_DPAD;
        *timer = REPEAT_DELAY;
    } else if ((now & J_DPAD) && --*timer == 0) {
        *m = now & J_DPAD;
        *timer = REPEAT_RATE;
    }
}

static void input(void) {
    joypad_ex(&pads);
    pad(pads.joy0, &keys, &pressed, &released, &moves, &repeat_timer);
    pad(pads.joy1, &keys2, &pressed2, &released2, &moves2, &repeat_timer2);
    frame++;
}

static void enter(uint8_t scr) {
    switch (scr) {
    case SCR_TITLE: title_enter(); break;
    case SCR_FONTS: fonts_enter(); break;
    case SCR_NEW: newfont_enter(); break;
    case SCR_TWO: twop_enter(); break;
    case SCR_DUO: duo_enter(); break;
    case SCR_RESULTS: results_enter(); break;
    default: editor_enter(); break;
    }
}

static uint8_t update(uint8_t scr) {
    switch (scr) {
    case SCR_TITLE: return title_update();
    case SCR_FONTS: return fonts_update();
    case SCR_NEW: return newfont_update();
    case SCR_TWO: return twop_update();
    case SCR_DUO: return duo_update();
    case SCR_RESULTS: return results_update();
    default: return editor_update();
    }
}

void main(void) {
    uint8_t scr = SCR_TITLE, next;
    SWITCH_ROM(FONT_BANK);   // (the screens map their own banks in: see nes/README.md, "Banks")
    DISPLAY_OFF;
    joypad_init(2, &pads);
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

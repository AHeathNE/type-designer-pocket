// Sound effects on the NES's sound chip (the APU): the Game Boy game's effects (src/sound.c), note for note,
// on the two pulse channels and the noise channel.
//
// The Game Boy's channels fade by themselves (a volume envelope); the NES's own envelope always starts at full
// volume, so here the volume is set directly and faded in software, a step every `pace` frames (the Game
// Boy's pace is in 64ths of a second, near enough a frame).
#include "deluxe.h"

#define APU(r) (*(volatile uint8_t *)(0x4000u + (r)))
#define APU_STATUS 0x15

// One step: channel (1, 2 pulse; 4 noise); for pulses the 11-bit period (1789773 / (16 * Hz) - 1), for
// noise the period index (0 highest); volume << 4 | rising << 3 | pace (the Game Boy's envelope byte);
// frames before the next step. A step with frames = 0 ends the effect.
typedef struct {
    uint8_t ch;
    uint16_t period;
    uint8_t env;
    uint8_t frames;
} Step;

#define C4 427u
#define C4_FLAT 477u   // (the error's second note: the Game Boy game's C4 less 60)
#define A4 253u
#define C5 213u
#define E5 169u
#define G5 142u
#define C6 106u
#define END {0, 0, 0, 0}

static const Step s_move[] = {{2, G5, 0x51, 2}, END};
static const Step s_ok[] = {{2, C5, 0x81, 3}, {2, G5, 0x81, 4}, END};
static const Step s_back[] = {{2, G5, 0x61, 3}, {2, C5, 0x61, 4}, END};
static const Step s_ink[] = {{2, C6, 0x31, 1}, END};
static const Step s_erase[] = {{4, 4, 0x31, 1}, END};
static const Step s_error[] = {{1, C4, 0x92, 6}, {1, C4_FLAT, 0x92, 8}, END};
static const Step s_count[] = {{1, A4, 0xA3, 12}, END};
static const Step s_go[] = {{1, C6, 0xC4, 24}, END};
static const Step s_tick[] = {{4, 1, 0x41, 1}, END};
static const Step s_next[] = {{2, E5, 0x82, 4}, {2, C6, 0x82, 6}, END};
static const Step s_done[] = {{1, C5, 0xB2, 6}, {1, E5, 0xB2, 6}, {1, G5, 0xB2, 6}, {1, C6, 0xB4, 18}, END};
static const Step *const effects[SFX_COUNT_ALL] = {s_move, s_ok, s_back, s_ink, s_erase, s_error,
                                                   s_count, s_go, s_tick, s_next, s_done};

static const Step *playing;
static uint8_t wait;
// per channel (0 pulse 1, 1 pulse 2, 2 noise): volume, fade pace, frames to the next fade step, rising
static uint8_t vol[3], pace[3], pace_left[3], rising[3];
static const uint8_t vol_reg[3] = {0x00, 0x04, 0x0C};
static const uint8_t duty[3] = {0x80, 0x40, 0x00};   // pulse 1 50%, pulse 2 25% (a thinner blip)

static void set_volume(uint8_t c) {
    APU(vol_reg[c]) = duty[c] | 0x30 | vol[c];   // 0x30: no length counter, constant volume
}

static void play_step(const Step *s) {
    uint8_t c = s->ch == 4 ? 2 : s->ch - 1;
    vol[c] = s->env >> 4;
    rising[c] = s->env & 0x08;
    pace[c] = pace_left[c] = s->env & 0x07;
    set_volume(c);
    if (c == 2) {
        APU(0x0E) = (uint8_t)s->period;
        APU(0x0F) = 0xF8;
    } else {
        APU(vol_reg[c] + 1) = 0x08;   // no sweep (negate set, so the sweep unit never mutes it)
        APU(vol_reg[c] + 2) = (uint8_t)s->period;
        APU(vol_reg[c] + 3) = 0xF8 | (uint8_t)(s->period >> 8);   // restarts the note
    }
    wait = s->frames;
}

void sound_apply(void) {
    uint8_t c;
    for (c = 0; c < 3; c++) {
        vol[c] = 0;
        pace[c] = 0;
        set_volume(c);
    }
    playing = 0;
    APU(APU_STATUS) = nsave_sound() ? 0x0B : 0x00;   // pulse 1, pulse 2 and noise on, or all off
}

void sound_init(void) {
    sound_apply();
}

void sfx(uint8_t id) {
    if (!nsave_sound()) return;
    playing = effects[id];
    play_step(playing);
}

void sound_update(void) {
    uint8_t c;
    for (c = 0; c < 3; c++) {
        if (!pace[c] || --pace_left[c]) continue;
        pace_left[c] = pace[c];
        if (rising[c]) {
            if (vol[c] < 15) vol[c]++;
        } else if (vol[c]) {
            vol[c]--;
        }
        set_volume(c);
    }
    if (!playing || --wait) return;
    playing++;
    if (!playing->frames) {
        playing = 0;
        return;
    }
    play_step(playing);
}

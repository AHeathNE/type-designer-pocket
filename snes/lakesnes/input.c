
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

#include "input.h"
#include "snes.h"
#include "statehandler.h"

Input* input_init(Snes* snes) {
  Input* input = malloc(sizeof(Input));
  input->snes = snes;
  // TODO: handle (where?)
  input->type = INPUT_PAD;
  input->currentState = 0;
  input->mouseButtons = 0;
  input->mouseSensitivity = 0;
  // TODO: handle I/O line (and latching of PPU)
  return input;
}

void input_free(Input* input) {
  free(input);
}

void input_reset(Input* input) {
  input->latchLine = false;
  input->latchedState = 0;
  input->mouseDx = input->mouseDy = 0;
  input->mouseReport = 0xffffffff;
}

void input_handleState(Input* input, StateHandler* sh) {
  // TODO: handle types (switch type on state load?)
  sh_handleBytes(sh, &input->type, NULL);
  sh_handleBools(sh, &input->latchLine, NULL);
  sh_handleWords(sh, &input->currentState, &input->latchedState, NULL);
}

// Type Designer: the SNES Mouse (Nintendo's, as Mario Paint uses), added to LakeSnes for the tests.
// Its report is 32 bits, read one bit per clock on data line 1, first bit first
// (https://snes.nesdev.org/wiki/Mouse):
//   bits 0-7   0
//   bits 8-15  r l s s 0 0 0 1  (right, left, sensitivity 0-2, then the signature 0001)
//   bits 16-23 d y y y y y y y  (d = 1 up; y = how far, 0-127)
//   bits 24-31 d x x x x x x x  (d = 1 left)
// then 1s. Latching takes a new report and clears the movement; a clock while latched cycles the
// sensitivity (slow, medium, fast). Movement isn't scaled by the sensitivity here: the tests move it exactly,
// and a move of more than 127 is sent over as many reports as it takes.
static uint8_t mouse_axis(int16_t d) {
  if(d < 0) return 0x80 | (d < -127 ? 127 : -d);
  return d > 127 ? 127 : d;
}

static void mouse_take_report(Input* input) {
  input->mouseReport =
    ((uint32_t)(input->mouseButtons & 2 ? 1 : 0) << 23) |
    ((uint32_t)(input->mouseButtons & 1 ? 1 : 0) << 22) |
    ((uint32_t)(input->mouseSensitivity & 3) << 20) |
    ((uint32_t)1 << 16) |
    ((uint32_t)mouse_axis(input->mouseDy) << 8) |
    mouse_axis(input->mouseDx);
  // what's reported is used up; more than 127 waits for the next report (for the tests' convenience)
  input->mouseDx -= input->mouseDx < -127 ? -127 : input->mouseDx > 127 ? 127 : input->mouseDx;
  input->mouseDy -= input->mouseDy < -127 ? -127 : input->mouseDy > 127 ? 127 : input->mouseDy;
}

void input_latch(Input* input, bool value) {
  if(input->type == INPUT_MOUSE) {
    if(value && !input->latchLine) mouse_take_report(input);
    input->latchLine = value;
    return;
  }
  input->latchLine = value;
  if(input->latchLine) input->latchedState = input->currentState;
}

uint8_t input_read(Input* input) {
  if(input->type == INPUT_MOUSE) {
    if(input->latchLine) {
      // while latched the report keeps reloading, so nothing shifts; the clock cycles the sensitivity
      input->mouseSensitivity = (input->mouseSensitivity + 1) % 3;
      mouse_take_report(input);
      return input->mouseReport >> 31;
    }
    uint8_t bit = input->mouseReport >> 31;
    input->mouseReport = (input->mouseReport << 1) | 1;
    return bit;
  }
  if(input->latchLine) input->latchedState = input->currentState;
  uint8_t ret = input->latchedState & 1;
  input->latchedState >>= 1;
  input->latchedState |= 0x8000;
  return ret;
}

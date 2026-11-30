
#ifndef INPUT_H
#define INPUT_H

#include <stdint.h>
#include <stdbool.h>

typedef struct Input Input;

#include "snes.h"
#include "statehandler.h"

struct Input {
  Snes* snes;
  uint8_t type;
  // latchline
  bool latchLine;
  // for controller
  uint16_t currentState; // actual state
  uint16_t latchedState;
  // Type Designer: the SNES Mouse (type 2). See input.c
  int16_t mouseDx, mouseDy; // movement since the last latch (+ right/down)
  uint8_t mouseButtons;     // bit 0 left, bit 1 right
  uint8_t mouseSensitivity; // 0 slow, 1 medium, 2 fast
  uint32_t mouseReport;     // the 32-bit report being shifted out, first bit in bit 31
};

enum { INPUT_PAD = 1, INPUT_MOUSE = 2 };

Input* input_init(Snes* snes);
void input_free(Input* input);
void input_reset(Input* input);
void input_handleState(Input* input, StateHandler* sh);
void input_latch(Input* input, bool value);
uint8_t input_read(Input* input);

#endif

// Type Designer: what the tests need from LakeSnes beyond its own API (snes.h). Called from tests/lakesnes.py
// through ctypes.
#include <stdint.h>
#include <stdbool.h>

#include "snes.h"
#include "ppu.h"
#include "cart.h"
#include "input.h"

static Input* port(Snes* snes, int player) {
  return player == 2 ? snes->input2 : snes->input1;
}

// What is plugged into a port (1 or 2): INPUT_PAD (1) or INPUT_MOUSE (2).
void tdp_setDevice(Snes* snes, int player, int type) {
  Input* input = port(snes, player);
  input->type = type == INPUT_MOUSE ? INPUT_MOUSE : INPUT_PAD;
  input->mouseDx = input->mouseDy = 0;
  input->mouseReport = 0xffffffff;
}

// Move the mouse (counts, + right/down; it reports up to 127 a read) and set its buttons (bit 0 left,
// bit 1 right). Movement adds up until the game reads it.
void tdp_moveMouse(Snes* snes, int player, int dx, int dy, int buttons) {
  Input* input = port(snes, player);
  int x = input->mouseDx + dx, y = input->mouseDy + dy;
  input->mouseDx = x < -32768 ? -32768 : x > 32767 ? 32767 : x;
  input->mouseDy = y < -32768 ? -32768 : y > 32767 ? 32767 : y;
  input->mouseButtons = buttons & 3;
}

int tdp_mouseSensitivity(Snes* snes, int player) {
  return port(snes, player)->mouseSensitivity;
}

// Memory: 0 work RAM (128 KB), 1 VRAM (64 KB, as 32K little-endian words), 2 CGRAM (512 bytes, 256 colours),
// 3 battery RAM. Returns a pointer and its size in bytes.
uint8_t* tdp_memory(Snes* snes, int which, int* size) {
  switch(which) {
    case 0: *size = sizeof(snes->ram); return snes->ram;
    case 1: *size = sizeof(snes->ppu->vram); return (uint8_t*)snes->ppu->vram;
    case 2: *size = sizeof(snes->ppu->cgram); return (uint8_t*)snes->ppu->cgram;
    case 3: *size = snes->cart->ramSize; return snes->cart->ram;
  }
  *size = 0;
  return 0;
}

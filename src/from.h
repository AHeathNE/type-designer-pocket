// START FROM: a related glyph to begin from. Shared by the Game Boy game (src/order.c, from_source) and
// Type Designer Deluxe on the NES (nes/src/editor.c): include it in one file of each.
#ifndef FROM_H
#define FROM_H

#include <stdint.h>
#include "save.h"

// Each entry: the character, the one to copy, and how to turn it (FROM_*). Families follow the control
// order above (n makes h m u r; o makes c e d; d makes b, and so on); accented letters start from their
// base letter, mirrored pairs from their twin.
#define FROM_COPY 0
#define FROM_FLIP_H 1
#define FROM_FLIP_V 2
#define FROM_TURN 3   // both: half a turn
static const uint8_t from_table[][3] = {
    {'h', 'n', FROM_COPY}, {'m', 'n', FROM_COPY}, {'u', 'n', FROM_TURN}, {'r', 'n', FROM_COPY},
    {'i', 'l', FROM_COPY}, {'j', 'i', FROM_COPY}, {'t', 'l', FROM_COPY}, {'f', 't', FROM_COPY},
    {'k', 'l', FROM_COPY}, {'c', 'o', FROM_COPY}, {'e', 'o', FROM_COPY}, {'d', 'o', FROM_COPY},
    {'b', 'd', FROM_FLIP_H}, {'p', 'b', FROM_COPY}, {'q', 'p', FROM_FLIP_H}, {'a', 'o', FROM_COPY},
    {'g', 'q', FROM_COPY}, {'w', 'v', FROM_COPY}, {'y', 'v', FROM_COPY}, {'x', 'v', FROM_COPY},
    {'E', 'H', FROM_COPY}, {'F', 'E', FROM_COPY}, {'L', 'E', FROM_COPY}, {'I', 'T', FROM_COPY},
    {'C', 'O', FROM_COPY}, {'G', 'C', FROM_COPY}, {'D', 'O', FROM_COPY}, {'Q', 'O', FROM_COPY},
    {'P', 'B', FROM_COPY}, {'R', 'P', FROM_COPY}, {'U', 'H', FROM_COPY}, {'J', 'U', FROM_COPY},
    {'V', 'A', FROM_FLIP_V}, {'W', 'V', FROM_COPY}, {'Y', 'V', FROM_COPY}, {'X', 'V', FROM_COPY},
    {'K', 'H', FROM_COPY}, {'M', 'H', FROM_COPY}, {'N', 'H', FROM_COPY},
    {'0', 'O', FROM_COPY}, {'1', 'I', FROM_COPY}, {'5', 'S', FROM_COPY}, {'9', '6', FROM_TURN},
    {')', '(', FROM_FLIP_H}, {']', '[', FROM_FLIP_H}, {'}', '{', FROM_FLIP_H}, {'>', '<', FROM_FLIP_H},
    {'\\', '/', FROM_FLIP_H}, {';', ':', FROM_COPY}, {'"', '\'', FROM_COPY},
    {129, 128, FROM_FLIP_H}, {131, 130, FROM_FLIP_V}, {133, 132, FROM_FLIP_V}, {135, 134, FROM_FLIP_H},
    {143, 142, FROM_COPY}, {145, 144, FROM_TURN}, {147, 146, FROM_TURN}, {151, 150, FROM_COPY},
    {155, 'o', FROM_COPY}, {154, 'O', FROM_COPY}, {157, 'x', FROM_COPY}, {159, 158, FROM_COPY},
    {161, '!', FROM_TURN}, {191, '?', FROM_TURN}, {187, 171, FROM_FLIP_H}, {189, 188, FROM_COPY},
    {190, 188, FROM_COPY}, {215, 'x', FROM_COPY}, {198, 'E', FROM_COPY}, {230, 'e', FROM_COPY},
    {208, 'D', FROM_COPY}, {222, 'P', FROM_COPY}, {254, 'p', FROM_COPY}, {223, 'B', FROM_COPY},
    {240, 'o', FROM_COPY}, {216, 'O', FROM_COPY}, {248, 'o', FROM_COPY}, {199, 'C', FROM_COPY},
    {231, 'c', FROM_COPY}, {209, 'N', FROM_COPY}, {241, 'n', FROM_COPY}, {221, 'Y', FROM_COPY},
    {253, 'y', FROM_COPY}, {255, 'y', FROM_COPY},
};

// accented vowels, in blocks: À-Å à-å È-Ë è-ë Ì-Ï ì-ï Ò-Ö ò-ö Ù-Ü ù-ü
static const uint8_t accent_blocks[][3] = {
    {192, 197, 'A'}, {224, 229, 'a'}, {200, 203, 'E'}, {232, 235, 'e'}, {204, 207, 'I'},
    {236, 239, 'i'}, {210, 214, 'O'}, {242, 246, 'o'}, {217, 220, 'U'}, {249, 252, 'u'},
};

// The glyph index to start `code` from, with its FROM_* turn in the high byte, or 0xFFFF for none.
static uint16_t from_find(uint8_t code) {
    uint8_t k;
    for (k = 0; k < sizeof accent_blocks / 3; k++)
        if (code >= accent_blocks[k][0] && code <= accent_blocks[k][1])
            return accent_blocks[k][2] - FIRST_CODE;
    for (k = 0; k < sizeof from_table / 3; k++)
        if (from_table[k][0] == code)
            return ((uint16_t)from_table[k][2] << 8) | (uint8_t)(from_table[k][1] - FIRST_CODE);
    return 0xFFFF;
}

#endif

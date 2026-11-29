// SHARE: the font shown as QR codes. A phone's camera opens each one as a link to the website, which collects
// the parts and rebuilds the font, ready to export. Nothing to plug in: it works on a real cartridge.
//
// What's sent (the "payload"; web/js/share.js reads it back):
//   1                 payload format
//   template_id, space_width
//   name length, name (trailing spaces dropped)
//   28 bytes          bit (i & 7) of byte i >> 3: glyph i has ink
//   per inked glyph, packed MSB first (padded to a byte): what the glyph is compared with, chosen per glyph
//                     as whichever leaves the fewest rows to send. One bit 0: the font's own guide (or nothing,
//                     on NO GUIDE), as traced glyphs nearly always are. Otherwise 1 and 3 bits: bits 0-1 are 0
//                     nothing, 1-3 the guide font with template id 0-2; bit 2 inverted (so a glyph that's the
//                     opposite of a guide, or mostly ink, is cheap too)
//   per inked glyph   a row mask (bit r: row r follows), then those rows, XORed with what it's compared with
//                     (so a glyph traced over its guide costs a byte or two)
//   n, n x (glyph, width)   the widths that aren't automatic
// split into parts of PART_DATA bytes, each with a 4-byte header: 1, part << 4 | (count - 1), CRC-16 (hi, lo)
// of the whole payload. Each part becomes one QR code: version 10, error correction M, mask 0, two segments:
// the URL below in byte mode, then the part as decimal digits in numeric mode (13 bits -> 4 digits), which
// packs almost as tightly as raw bytes and stays inside the URL's #fragment.
//
// On screen a module is 2x2 pixels: the code is 114 px square, 225 BG tiles. They take tiles 0-224 (the map's
// glyph tiles and the UI font), so leaving reloads the font (gfx_reload) and the map redraws its own.
#pragma bank 2
#include <gb/gb.h>
#include <gb/cgb.h>
#include <string.h>
#include "app.h"
#include "gfx.h"
#include "input.h"
#include "save.h"
#include "sound.h"

#define QR_VER 10
#define QR_N 57                     // modules per side: 17 + 4 * version
#define ECC_LEN 26                  // per block, level M
#define BLOCKS 5
#define SHORT_BLOCKS 4              // 4 blocks of 43 data codewords, then 1 of 44
#define SHORT_DATA 43
#define DATA_LEN 216
#define TOTAL_LEN 346
#define ECL_FORMAT 0                // M
#define ALIGN_A 6
#define ALIGN_B 28
#define ALIGN_C 50

#define PART_BYTES 156              // 96 groups of 13 bits -> 384 digits: exactly fills the code after the URL
#define PART_HEAD 4
#define PART_DATA (PART_BYTES - PART_HEAD)
#define MAX_PARTS 16

#define QR_TILES 15                 // 15 x 15 tiles; the code sits 1 module in from the top left
#define QR_X 1                      // where the tiles go on screen
#define QR_Y 1
#define TILE_WHITE 225
#define TILE_LABEL 226              // label characters from here (UI font copies)

static const char url[] = "https://aheathne.github.io/type-designer-pocket/f/#";

#include "qr_gf.h"                  // gf_exp, gf_log (GF(256), polynomial 0x11D) and crc_table

// The matrix is kept one module in from the left: module x is bit x + 1 (MSB first) of its row's 8 bytes, so a
// screen tile's 4 modules are exactly one nibble (the code sits 1 module in from the tile grid's edge).
static uint8_t mods[QR_N][8];       // dark modules
static uint8_t func[QR_N][8];       // function-pattern modules (finders, timing, alignment, format, version)
static uint8_t base[QR_N][8];       // those patterns drawn: every code starts from a copy
#define PREFIX_BITS (4 + 16 + 8 * (sizeof url - 1))   // the URL segment: the same in every code
static uint8_t prefix[(PREFIX_BITS + 7) / 8];
static uint8_t ready_part;          // the part whose matrix is already in mods[] (0xFF: none)
static uint8_t cw[TOTAL_LEN];       // data codewords in block order, then each block's ECC
static uint8_t ilv[TOTAL_LEN + 1];  // the same, interleaved: the order they're placed in (+1 spare)
static uint8_t work[SHORT_DATA + 1 + ECC_LEN];
static uint8_t part[PART_BYTES];
static uint8_t divisor_log[ECC_LEN];
static uint16_t bitpos;
static uint8_t part_no, part_count, part_len;
static uint16_t payload_len, payload_crc;

static const uint8_t bit_of[8] = {0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01};

// ---- payload ----

static uint16_t pl_pos, pl_from, pl_to;
static uint8_t pl_first;            // the first pass: work out the CRC and where each part starts
static uint16_t part_start[MAX_PARTS];
static uint8_t resume_glyph[MAX_PARTS];   // a part's bytes start inside this glyph (GLYPH_COUNT: the widths;
static uint16_t resume_pos[MAX_PARTS];    // 0xFF: the header), whose first byte is at this position

static void emit(uint8_t b) {
    if (pl_first) payload_crc = (payload_crc << 8) ^ crc_table[(uint8_t)(payload_crc >> 8) ^ b];
    if (pl_pos >= pl_from && pl_pos < pl_to) part[PART_HEAD + pl_pos - pl_from] = b;
    pl_pos++;
}

static uint8_t inked(uint8_t i) {
    const uint8_t *g = font.glyphs[i];
    return g[0] | g[1] | g[2] | g[3] | g[4] | g[5] | g[6] | g[7];
}

static uint8_t refs_rows[32];       // glyph i of: nothing, then the three guide fonts
static uint8_t glyph_ref[GLYPH_COUNT];   // each glyph's reference, chosen on the first pass

static void load_refs(uint8_t i) {
    memset(refs_rows, 0, 8);
    template_rows_all(i, refs_rows + 8);
}

// the font's own guide (NO GUIDE: nothing)
static uint8_t own_ref(void) {
    return font.template_id < TEMPLATE_COUNT ? font.template_id + 1 : 0;
}

// The reference that leaves the fewest rows of glyph i to send (after load_refs(i)). Ties go to the font's own
// guide (it costs one bit to name), then the first in 0, 4, 1, 5, 2, 6, 3, 7.
static uint8_t choose_ref(uint8_t i) {
    uint8_t b, r, x, plain, inv, best, best_cost;
    const uint8_t *g = font.glyphs[i], *t;
    best = own_ref();
    t = refs_rows + best * 8;
    best_cost = 0;
    for (r = 0; r < 8; r++)
        if (g[r] ^ t[r]) best_cost++;
    for (b = 0; b < 4; b++) {
        t = refs_rows + b * 8;
        plain = 0;
        inv = 0;
        for (r = 0; r < 8; r++) {
            x = g[r] ^ t[r];
            if (x) plain++;
            if (x != 0xFF) inv++;
        }
        if (plain < best_cost) { best_cost = plain; best = b; }
        if (inv < best_cost) { best_cost = inv; best = b | 4; }
    }
    return best;
}

static uint8_t next_k;

static void checkpoint(uint8_t i) {  // first pass: glyph i (or the widths) starts at pl_pos
    if (!pl_first) return;
    while (next_k < MAX_PARTS && part_start[next_k] < pl_pos) next_k++;
    if (next_k == MAX_PARTS) return;
    resume_glyph[next_k] = i;        // the last glyph to start at or before the part's first byte
    resume_pos[next_k] = pl_pos;
}

// Emit the payload, keeping bytes [from, to) in part[]. The first pass (first = 1) runs it all, setting
// payload_len and payload_crc; later passes start at part k's checkpoint and stop once they're past `to`.
static void encode_font(uint16_t from, uint16_t to, uint8_t first, uint8_t k) {
    uint8_t i, r, len, mask, bits, ref, inv, x[8];
    uint16_t acc3;
    const uint8_t *t, *g;
    pl_from = from;
    pl_to = to;
    pl_first = first;
    pl_pos = 0;
    i = 0;
    if (first) {
        payload_crc = 0xFFFF;
        for (r = 0; r < MAX_PARTS; r++) {
            part_start[r] = (uint16_t)r * PART_DATA;
            resume_glyph[r] = 0xFF;
            resume_pos[r] = 0;
        }
        next_k = 1;                  // part 0 always starts at the header
    } else if (resume_glyph[k] != 0xFF) {
        i = resume_glyph[k];
        pl_pos = resume_pos[k];
        if (i == GLYPH_COUNT) goto widths;
        goto glyphs;
    }
    emit(1);
    emit(font.template_id);
    emit(font.space_width);
    for (len = 0; len < 12 && font.name[len]; len++) {}
    while (len && font.name[len - 1] == ' ') len--;
    emit(len);
    for (i = 0; i < len; i++) emit(font.name[i]);
    for (i = 0; i < GLYPH_COUNT / 8; i++) {
        bits = 0;
        for (r = 0; r < 8; r++)
            if (inked(i * 8 + r)) bits |= bit_of[7 - r];
        emit(bits);
    }
    acc3 = 0;                        // each inked glyph's reference: 0, or 1 and 3 bits
    bits = 0;
    i = 0;
    do {
        if (!inked(i)) continue;
        if (first) {
            load_refs(i);
            glyph_ref[i] = choose_ref(i);
        }
        ref = glyph_ref[i];
        if (ref == own_ref()) {
            acc3 <<= 1;
            bits++;
        } else {
            acc3 = (acc3 << 4) | 8 | ref;
            bits += 4;
        }
        if (bits >= 8) {
            bits -= 8;
            emit(acc3 >> bits);
            acc3 &= (1 << bits) - 1;
        }
    } while (++i < GLYPH_COUNT);
    if (bits) emit(acc3 << (8 - bits));
    i = 0;
glyphs:
    do {
        if (!inked(i)) continue;
        if (!first && pl_pos >= pl_to) return;
        checkpoint(i);
        g = font.glyphs[i];
        ref = glyph_ref[i];
        inv = (ref & 4) ? 0xFF : 0;
        t = (ref & 3) ? template_rows((ref & 3) - 1, i) : refs_rows;   // refs_rows[0-7]: nothing
        mask = 0;
        for (r = 0; r < 8; r++) {
            x[r] = g[r] ^ t[r] ^ inv;
            if (x[r]) mask |= bit_of[7 - r];
        }
        emit(mask);
        for (r = 0; r < 8; r++)
            if (x[r]) emit(x[r]);
    } while (++i < GLYPH_COUNT);
widths:
    checkpoint(GLYPH_COUNT);
    len = 0;
    i = 0;
    do {
        if (font.widths[i] != WIDTH_AUTO) len++;
    } while (++i < GLYPH_COUNT);
    emit(len);
    i = 0;
    do {
        if (font.widths[i] != WIDTH_AUTO) { emit(i); emit(font.widths[i]); }
    } while (++i < GLYPH_COUNT);
    if (first) payload_len = pl_pos;
}

static void build_part(uint8_t k) {
    uint16_t from = (uint16_t)k * PART_DATA, to = from + PART_DATA;
    if (to > payload_len) to = payload_len;
    encode_font(from, to, 0, k);
    part[0] = 1;
    part[1] = (k << 4) | (part_count - 1);
    part[2] = payload_crc >> 8;   // from share_enter's pass
    part[3] = payload_crc & 0xFF;
    part_len = PART_HEAD + (uint8_t)(to - from);
}

// ---- data codewords: the URL in byte mode, then the part as digits ----

static void put_bits(uint16_t v, uint8_t n) {
    uint16_t m = (uint16_t)1 << (n - 1);
    uint8_t *p = cw + (bitpos >> 3), b = bit_of[bitpos & 7];
    bitpos += n;
    for (; m; m >>= 1) {
        if (v & m) *p |= b;
        b >>= 1;
        if (!b) { b = 0x80; p++; }
    }
}

static uint8_t rd_byte, rd_bit, rd_pos;

static uint16_t take13(void) {      // the next 13 bits of the part, zero past its end
    uint16_t v = 0;
    uint8_t i;
    for (i = 0; i < 13; i++) {
        v <<= 1;
        if (rd_byte & rd_bit) v |= 1;
        rd_bit >>= 1;
        if (!rd_bit) {
            rd_bit = 0x80;
            rd_pos++;
            rd_byte = rd_pos < part_len ? part[rd_pos] : 0;
        }
    }
    return v;
}

static uint16_t acc;
static uint8_t acc_n;

static void digit(uint8_t d) {
    acc = acc * 10 + d;
    if (++acc_n == 3) {
        put_bits(acc, 10);
        acc = 0;
        acc_n = 0;
    }
}

static void digits4(uint16_t v) {   // v < 10000, by subtraction (division is slow here)
    uint8_t d;
    for (d = 0; v >= 1000; d++) v -= 1000;
    digit(d);
    for (d = 0; v >= 100; d++) v -= 100;
    digit(d);
    for (d = 0; v >= 10; d++) v -= 10;
    digit(d);
    digit((uint8_t)v);
}

static void make_prefix(void) {
    uint8_t i;
    memset(cw, 0, sizeof prefix);
    bitpos = 0;
    put_bits(4, 4);                              // byte mode
    put_bits(sizeof url - 1, 16);
    for (i = 0; i < sizeof url - 1; i++) put_bits(url[i], 8);
    memcpy(prefix, cw, sizeof prefix);
}

static void make_codewords(void) {
    uint8_t i, groups;
    uint16_t left;
    memset(cw, 0, DATA_LEN);
    memcpy(cw, prefix, sizeof prefix);           // the URL, in byte mode
    bitpos = PREFIX_BITS;
    groups = ((uint16_t)part_len * 8 + 12) / 13;
    put_bits(1, 4);                              // numeric mode
    put_bits((uint16_t)groups * 4, 12);
    acc = 0;
    acc_n = 0;
    rd_pos = 0;
    rd_bit = 0x80;
    rd_byte = part[0];
    for (i = 0; i < groups; i++) digits4(take13());
    if (acc_n == 1) put_bits(acc, 4);
    else if (acc_n == 2) put_bits(acc, 7);
    left = DATA_LEN * 8 - bitpos;                // terminator (up to 4 zero bits), then whole bytes
    bitpos += left < 4 ? left : 4;
    bitpos = (bitpos + 7) & ~7;
    for (i = 0; (bitpos >> 3) < DATA_LEN; i ^= 1) put_bits(i ? 0x11 : 0xEC, 8);
}

// ---- error correction (Reed-Solomon over GF(256)) ----

static uint8_t gf_mul(uint8_t a, uint8_t b) {
    uint8_t s;
    if (!a || !b) return 0;
    s = gf_log[a] + gf_log[b];
    if (s < gf_log[a]) s++;         // mod 255 (gf_exp[255] == gf_exp[0])
    return gf_exp[s];
}

static void make_divisor(void) {    // the generator polynomial, kept as logs (all its terms are non-zero)
    uint8_t i, j, root = 1, d[ECC_LEN];
    memset(d, 0, ECC_LEN);
    d[ECC_LEN - 1] = 1;
    for (i = 0; i < ECC_LEN; i++) {
        for (j = 0; j < ECC_LEN; j++) {
            d[j] = gf_mul(d[j], root);
            if (j + 1 < ECC_LEN) d[j] ^= d[j + 1];
        }
        root = gf_mul(root, 2);
    }
    for (j = 0; j < ECC_LEN; j++) divisor_log[j] = gf_log[d[j]];
}

static uint8_t ecc_lf;              // log of the factor
static uint8_t *ecc_w;              // the ECC_LEN bytes it's applied to

// work[j] ^= generator[j] * factor, for the ECC_LEN terms: the inner loop of the division, by hand
// (SDCC's version was about 60 instructions a term)
static void ecc_term(void) __naked {
    __asm
    ld  hl, #_ecc_w
    ld  a, (hl+)
    ld  h, (hl)
    ld  l, a
    ld  de, #_divisor_log
    ld  a, (#_ecc_lf)
    ld  c, a
    ld  b, #ECC_LEN
99901$:
    ld  a, (de)
    inc de
    add a, c                        ; log a + log b, mod 255 (gf_exp[255] == gf_exp[0])
    jr  nc, 99902$
    inc a
99902$:
    push hl
    ld  hl, #_gf_exp
    add a, l
    ld  l, a
    jr  nc, 99903$
    inc h
99903$:
    ld  a, (hl)
    pop hl
    xor a, (hl)
    ld  (hl+), a
    dec b
    jr  nz, 99901$
    ret
    __endasm;
}

static void make_ecc(void) {
    uint8_t b, i, len, f, *w, start = 0;
    for (b = 0; b < BLOCKS; b++) {
        len = b < SHORT_BLOCKS ? SHORT_DATA : SHORT_DATA + 1;
        memcpy(work, cw + start, len);           // long division of the block by the generator
        memset(work + len, 0, ECC_LEN);
        for (i = 0; i < len; i++) {
            f = work[i];
            if (!f) continue;
            ecc_lf = gf_log[f];
            ecc_w = work + i + 1;
            ecc_term();
        }
        memcpy(cw + DATA_LEN + b * ECC_LEN, work + len, ECC_LEN);
        start += len;
    }
    // interleave: the blocks' data byte by byte, then their ECC
    w = ilv;
    for (i = 0; i <= SHORT_DATA; i++) {
        start = 0;
        for (b = 0; b < BLOCKS; b++) {
            len = b < SHORT_BLOCKS ? SHORT_DATA : SHORT_DATA + 1;
            if (i < len) *w++ = cw[start + i];
            start += len;
        }
    }
    for (i = 0; i < ECC_LEN; i++)
        for (b = 0; b < BLOCKS; b++) *w++ = cw[DATA_LEN + b * ECC_LEN + i];
}

// ---- the matrix ----

static void set_mod(uint8_t x, uint8_t y, uint8_t dark) {
    x++;
    if (dark) mods[y][x >> 3] |= bit_of[x & 7];
    else mods[y][x >> 3] &= ~bit_of[x & 7];
}

static void func_rect(uint8_t x0, uint8_t y0, uint8_t w, uint8_t h) {
    uint8_t x, y;
    for (y = y0; y < y0 + h; y++)
        for (x = x0 + 1; x < x0 + 1 + w; x++) func[y][x >> 3] |= bit_of[x & 7];
}

static void make_func(void) {       // which modules aren't data: the same for every code
    memset(func, 0, sizeof func);
    func_rect(6, 0, 1, QR_N);                                  // timing
    func_rect(0, 6, QR_N, 1);
    func_rect(0, 0, 9, 9);                                     // finders, separators, format
    func_rect(QR_N - 8, 0, 8, 9);
    func_rect(0, QR_N - 8, 9, 8);
    func_rect(QR_N - 11, 0, 3, 6);                             // version
    func_rect(0, QR_N - 11, 6, 3);
    func_rect(ALIGN_B - 2, ALIGN_A - 2, 5, 5);                 // alignment
    func_rect(ALIGN_A - 2, ALIGN_B - 2, 5, 5);
    func_rect(ALIGN_B - 2, ALIGN_B - 2, 5, 5);
    func_rect(ALIGN_C - 2, ALIGN_B - 2, 5, 5);
    func_rect(ALIGN_B - 2, ALIGN_C - 2, 5, 5);
    func_rect(ALIGN_C - 2, ALIGN_C - 2, 5, 5);
}

static void finder(uint8_t cx, uint8_t cy) {
    int8_t dx, dy;
    uint8_t d, ax, ay;
    for (dy = -4; dy <= 4; dy++)
        for (dx = -4; dx <= 4; dx++) {
            if (cx + dx < 0 || cx + dx >= QR_N || cy + dy < 0 || cy + dy >= QR_N) continue;
            ax = dx < 0 ? -dx : dx;
            ay = dy < 0 ? -dy : dy;
            d = ax > ay ? ax : ay;
            set_mod(cx + dx, cy + dy, d != 2 && d != 4);
        }
}

static void alignment(uint8_t cx, uint8_t cy) {
    int8_t dx, dy;
    uint8_t ax, ay;
    for (dy = -2; dy <= 2; dy++)
        for (dx = -2; dx <= 2; dx++) {
            ax = dx < 0 ? -dx : dx;
            ay = dy < 0 ? -dy : dy;
            set_mod(cx + dx, cy + dy, (ax > ay ? ax : ay) != 1);
        }
}

static void function_patterns(void) {
    uint8_t i;
    uint16_t f, rem;
    uint32_t v, vr;
    for (i = 0; i < QR_N; i++) {
        set_mod(6, i, !(i & 1));
        set_mod(i, 6, !(i & 1));
    }
    finder(3, 3);
    finder(QR_N - 4, 3);
    finder(3, QR_N - 4);
    alignment(ALIGN_B, ALIGN_A);
    alignment(ALIGN_A, ALIGN_B);
    alignment(ALIGN_B, ALIGN_B);
    alignment(ALIGN_C, ALIGN_B);
    alignment(ALIGN_B, ALIGN_C);
    alignment(ALIGN_C, ALIGN_C);
    // format: level and mask 0, BCH-coded
    rem = ECL_FORMAT << 3;
    for (i = 0; i < 10; i++) rem = (rem << 1) ^ ((rem >> 9) * 0x537);
    f = (((uint16_t)ECL_FORMAT << 3) << 10 | (rem & 0x3FF)) ^ 0x5412;
    for (i = 0; i <= 5; i++) set_mod(8, i, (f >> i) & 1);
    set_mod(8, 7, (f >> 6) & 1);
    set_mod(8, 8, (f >> 7) & 1);
    set_mod(7, 8, (f >> 8) & 1);
    for (i = 9; i < 15; i++) set_mod(14 - i, 8, (f >> i) & 1);
    for (i = 0; i < 8; i++) set_mod(QR_N - 1 - i, 8, (f >> i) & 1);
    for (i = 8; i < 15; i++) set_mod(8, QR_N - 15 + i, (f >> i) & 1);
    set_mod(8, QR_N - 8, 1);
    // version
    vr = QR_VER;
    for (i = 0; i < 12; i++) vr = (vr << 1) ^ ((vr >> 11) * 0x1F25);
    v = ((uint32_t)QR_VER << 12) | (vr & 0xFFF);
    for (i = 0; i < 18; i++) {
        uint8_t bit = (v >> i) & 1;
        set_mod(QR_N - 11 + i % 3, i / 3, bit);
        set_mod(i / 3, QR_N - 11 + i % 3, bit);
    }
}

// The data bits, two columns at a time from the right, up then down, skipping the function patterns.
// Mask 0 flips modules where x + y is even.
#define NEXT_BIT() do { if (!cbit) { cur = *src++; cbit = 0x80; } d = cur & cbit; cbit >>= 1; } while (0)

static void place_data(void) {
    int8_t right, step;
    uint8_t vert, o0, o1, m0, m1, even, d, cur = 0, cbit = 0, *row, *frow;
    const uint8_t *src = ilv;
    for (right = QR_N - 1; right >= 1; right -= 2) {
        if (right == 6) right = 5;
        o0 = (right + 1) >> 3;                   // x = right is bit right + 1
        m0 = bit_of[(right + 1) & 7];
        o1 = right >> 3;                         // x = right - 1
        m1 = bit_of[right & 7];
        if (((right + 1) & 2) == 0) {            // upwards
            row = mods[QR_N - 1];
            frow = func[QR_N - 1];
            step = -8;
            even = ((right + QR_N - 1) & 1) == 0;
        } else {
            row = mods[0];
            frow = func[0];
            step = 8;
            even = (right & 1) == 0;
        }
        for (vert = 0; vert < QR_N; vert++) {
            if (!(frow[o0] & m0)) {
                NEXT_BIT();
                if ((d != 0) != even) row[o0] |= m0;
            }
            if (!(frow[o1] & m1)) {
                NEXT_BIT();
                if ((d != 0) == even) row[o1] |= m1;   // x - 1: the other parity
            }
            row += step;
            frow += step;
            even ^= 1;
        }
    }
}

static void make_qr(void) {
    memcpy(mods, base, sizeof mods);
    make_codewords();
    make_ecc();
    place_data();
}

// ---- on screen ----

static const uint8_t doubled[16] = {   // 4 modules -> 8 pixels
    0x00, 0x03, 0x0C, 0x0F, 0x30, 0x33, 0x3C, 0x3F, 0xC0, 0xC3, 0xCC, 0xCF, 0xF0, 0xF3, 0xFC, 0xFF};

static void upload(void) {
    static uint8_t tiles[QR_TILES * 16];
    uint8_t tx, ty, r, b, *t;
    const uint8_t *row;
    int8_t my;
    for (ty = 0; ty < QR_TILES; ty++) {
        for (r = 0; r < 4; r++) {
            my = ty * 4 + r - 1;
            row = (my >= 0 && my < QR_N) ? mods[my] : 0;
            t = tiles + r * 4;
            for (tx = 0; tx < QR_TILES; tx++, t += 16) {
                b = row ? row[tx >> 1] : 0;
                b = doubled[(tx & 1) ? b & 0x0F : b >> 4];
                t[0] = t[1] = t[2] = t[3] = b;
            }
        }
        set_bkg_data(ty * QR_TILES, QR_TILES, tiles);
    }
}

static const char labels[] = "0123456789/<>ABX:.";

static uint8_t label_tile(char c) {
    uint8_t i;
    for (i = 0; labels[i]; i++)
        if (labels[i] == c) return TILE_LABEL + i;
    return TILE_WHITE;
}

static void label(uint8_t x, uint8_t y, const char *s) {
    while (*s) set_bkg_tile_xy(x++, y, label_tile(*s++));
}

static void make_label_tiles(void) {
    uint8_t t[16], i, r;
    const uint8_t *rows;
    memset(t, 0, sizeof t);
    set_bkg_data(TILE_WHITE, 1, t);
    for (i = 0; labels[i]; i++) {
        rows = template_rows(0, labels[i] - FIRST_CODE);   // Pocket Sans, the UI font
        for (r = 0; r < 8; r++) t[r * 2] = t[r * 2 + 1] = rows[r];
        set_bkg_data(TILE_LABEL + i, 1, t);
    }
}

#define BUSY_X 17
#define BUSY_Y 7

static void make_part(uint8_t k) {   // with the dots blinking in the side panel
    busy_start(BUSY_X, BUSY_Y, label_tile('.'), TILE_WHITE);
    build_part(k);
    make_qr();
    busy_stop();
}

static void show_part(void) {
    char buf[4], *p;
    if (ready_part != part_no) make_part(part_no);
    DISPLAY_OFF;
    upload();
    p = num_cat(buf, part_no + 1);
    *p = 0;
    fill_bkg_rect(17, 2, 3, 2, TILE_WHITE);
    label(17, 2, buf);
    buf[0] = '/';
    *num_cat(buf + 1, part_count) = 0;
    label(17, 3, buf);
    DISPLAY_ON;
    // The tiles are in video memory now, so mods[] is free: make the next code while this one is being
    // scanned, and A shows it straight away.
    ready_part = 0xFF;
    if (part_count > 1) {
        ready_part = part_no + 1 < part_count ? part_no + 1 : 0;
        make_part(ready_part);
    }
}

void share_enter(void) BANKED {
    static const palette_color_t bw[4] = {RGB8(255, 255, 255), RGB8(170, 170, 170), RGB8(85, 85, 85), RGB8(0, 0, 0)};
    uint8_t x, y, k = 0;
    gfx_clear();
    text(2, 8, "MAKING QR CODES");             // about three seconds
    busy_start(8, 10, TILE_UI('.'), TILE_BLANK);
    make_divisor();
    make_func();
    make_prefix();
    memset(mods, 0, sizeof mods);
    function_patterns();
    memcpy(base, mods, sizeof base);
    encode_font(0, 0, 1, 0);
    part_count = (payload_len + PART_DATA - 1) / PART_DATA;
    if (part_count > MAX_PARTS) {              // only if nearly every glyph is unlike its guide AND has a
        busy_stop();                           // width set by hand
        text_pad(2, 8, "TOO BIG TO SHARE", 16);
        text(2, 10, "B:BACK");
        part_count = 0;
        return;
    }
    part_no = 0;
    build_part(0);
    make_qr();
    ready_part = 0;
    busy_stop();
    DISPLAY_OFF;
    if (is_color) set_bkg_palette(0, 1, bw);   // dark on light whatever the theme, so phones can read it
    make_label_tiles();
    fill_bkg_rect(0, 0, 20, 18, TILE_WHITE);
    for (y = 0; y < QR_TILES; y++)
        for (x = 0; x < QR_TILES; x++) set_bkg_tile_xy(QR_X + x, QR_Y + y, k++);
    label(17, 12, "<>");
    label(17, 14, "B:X");
    show_part();
}

uint8_t share_update(void) BANKED {
    if (pressed & J_B) {
        sfx(SFX_BACK);
        gfx_reload();
        theme_apply();
        return SCR_MAP;
    }
    if (!part_count) return SCR_STAY;
    if ((moves & (J_RIGHT | J_DOWN)) || (pressed & J_A)) {
        part_no = part_no + 1 < part_count ? part_no + 1 : 0;
        sfx(SFX_MOVE);
        show_part();
    } else if (moves & (J_LEFT | J_UP)) {
        part_no = part_no ? part_no - 1 : part_count - 1;
        sfx(SFX_MOVE);
        show_part();
    }
    return SCR_STAY;
}

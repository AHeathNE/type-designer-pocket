"""Type Designer Pocket save format (battery RAM / emulator .sav), version 1.

Layout, little-endian, starting at the beginning of the 8 KB save RAM (0xA000 on the cartridge):

  Header (16 bytes)
    0   magic        "TDPF"
    4   version      1
    5   slot_count   3
    6   active       slot shown at boot
    7   order        design order: 0 A-Z, 1 control (n o H O first), 2 hamburgefonstiv, 3 frequency
    8   mute         1: sound off
    9   theme        colour theme on a Game Boy Color: 0 grey, 1 green, 2 paper, 3 night
                     (Type Designer Deluxe on the NES adds 4 blueprint, 5 candy; the Game Boy shows those as grey)
    10  reserved     4 bytes, zero
    14  crc16        CRC-16/CCITT-FALSE of bytes 0-13

  Slot i at 16 + i * 2064 (2060 bytes used, 4 spare)
    0     name          12 bytes, ASCII, space padded
    12    template_id   guide font: 0 Pocket Sans, 1 Pocket Serif, 2 Classic 8x8, 0xFF none
    13    space_width   pixels GB Studio gives an undrawn glyph (default 4)
    14    used          28 bytes, bit (i & 7) of byte i >> 3 set when glyph i has ink
    42    widths        224 bytes, 0xFF = auto, else a fixed GB Studio width 1-8
    266   glyphs        224 x 8 bytes, one per row, bit 7 = leftmost pixel; glyph i is code 32 + i
    2058  crc16         CRC-16/CCITT-FALSE of bytes 0-2057

  Colour pool at 6208 (0x1840) to the end, 1984 bytes (Type Designer Deluxe on the NES; the Game Boy game
  leaves it alone). A pixel is off, ink 1 (the shape), ink 2 (inside the shape) or ink 3 (outside it: a
  shadow, an outline). A slot's glyph rows stay the shape (inks 1 and 2); a colour glyph adds a plane whose
  bits are inks 2 and 3. Only glyphs that use colour have an entry.
    0     magic         "TDPC"
    4     version       1
    5     count         entries in use (up to 178)
    6     inks          3 slots x 3 NES colour numbers (inks 1-3); 0xFF (ink 1 only): the screen's own ink
    15    reserved
    16    entries       11 bytes each, sorted by slot then glyph:
                          0 slot, 1 glyph, 2 check (the glyph rows' CRC-16, high byte XOR low byte, when
                          the plane was saved: if the rows have changed since, the plane is stale and
                          ignored), 3-10 plane (8 rows, bit 7 = leftmost)
    1982  crc16         CRC-16/CCITT-FALSE of bytes 0-1981

Must match src/save.h.
"""
import struct
from dataclasses import dataclass, field

MAGIC = b"TDPF"
VERSION = 1
HEADER_SIZE = 16
SLOT_SIZE = 2060
SLOT_STRIDE = 2064
SLOT_COUNT = 3
GLYPHS = 224
FIRST_CODE = 32
SAVE_SIZE = 8192
AUTO = 0xFF
TEMPLATES = {0: "Pocket Sans", 1: "Pocket Serif", 2: "Classic 8x8", 0xFF: "no guide"}

POOL_OFFSET = 0x1840
POOL_SIZE = 1984
POOL_MAGIC = b"TDPC"
POOL_ENTRY = 11
POOL_MAX = (POOL_SIZE - 16 - 2) // POOL_ENTRY   # 178
INK_AUTO = 0xFF
DEFAULT_INKS = [INK_AUTO, 0x16, 0x21]   # the screen's ink, red, sky blue (nes/src/nsave.c)

# NES colour numbers as RGB: the common NTSC palette (FCEUX's default). Ink colours are kept as NES numbers,
# and exports turn them into these.
NES_RGB = [int(c, 16) for c in """
7C7C7C 0000FC 0000BC 4428BC 940084 A80020 A81000 881400 503000 007800 006800 005800 004058 000000 000000 000000
BCBCBC 0078F8 0058F8 6844FC D800CC E40058 F83800 E45C10 AC7C00 00B800 00A800 00A844 008888 000000 000000 000000
F8F8F8 3CBCFC 6888FC 9878F8 F878F8 F85898 F87858 FCA044 F8B800 B8F818 58D854 58F898 00E8D8 787878 000000 000000
FCFCFC A4E4FC B8B8F8 D8B8F8 F8B8F8 F8A4C0 F0D0B0 FCE0A8 F8D878 D8F878 B8F8B8 B8F8D8 00FCFC F8D8F8 000000 000000
""".split()]


def ink_rgb(colour):
    """An ink's colour as 0xRRGGBB: INK_AUTO is black."""
    return 0x000000 if colour == INK_AUTO else NES_RGB[colour & 0x3F]


def check_of(rows):
    """An entry's check: the glyph rows' CRC-16, high byte XOR low byte."""
    c = crc16(bytes(rows))
    return (c >> 8) ^ (c & 0xFF)

# The character set. Codes 32-126 are ASCII and 160-255 are Latin-1, so GB Studio needs no mapping for
# them (it writes any character below 256 as its own code). 128-159 hold symbols, which GB Studio reaches
# through the font's "mapping". 127 (DEL) isn't used: the game skips it and the sheet leaves it blank.
EXTRA = "←→↑↓▲▼◀▶♥♦♣♠★♪●○‘’“”•…–—€™Œœ✓✗■□"
UNUSED = 127


def char_of(code):
    """The Unicode character a code stands for, or None for 127."""
    if code == UNUSED:
        return None
    if 128 <= code < 160:
        return EXTRA[code - 128]
    return chr(code)


def editable(code):
    return FIRST_CODE <= code <= 255 and code != UNUSED


def gbs_mapping():
    """GB Studio font JSON "mapping" for the symbols: {"←": 128, ...}."""
    return {ch: 128 + i for i, ch in enumerate(EXTRA)}


def other_case(code):
    """The same letter in the other case, if it has one in this set (ASCII and Latin-1), else None."""
    if 65 <= code <= 90 or 192 <= code <= 222 and code != 215:
        return code + 32
    if 97 <= code <= 122 or 224 <= code <= 254 and code != 247:
        return code - 32
    return None


def crc16(data, crc=0xFFFF):
    """CRC-16/CCITT-FALSE: poly 0x1021, init 0xFFFF, no reflection, no final xor."""
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


@dataclass
class Slot:
    name: str = "FONT"
    template_id: int = 0          # see TEMPLATES
    space_width: int = 4
    widths: list = field(default_factory=lambda: [AUTO] * GLYPHS)
    glyphs: list = field(default_factory=lambda: [bytes(8) for _ in range(GLYPHS)])
    crc_ok: bool = True
    planes: dict = field(default_factory=dict)   # glyph index -> 8-byte colour plane (only current ones)
    inks: list = field(default_factory=lambda: list(DEFAULT_INKS))   # NES colour numbers of inks 1-3

    def ink(self, i, x, y):
        """Pixel (x, y) of glyph i: 0 off, 1 the shape, 2 inside it, 3 outside it."""
        shape = (self.glyphs[i][y] >> (7 - x)) & 1
        extra = (self.planes.get(i, bytes(8))[y] >> (7 - x)) & 1
        return (2 if extra else 1) if shape else (3 if extra else 0)

    def has_colour(self, i):
        return any(self.planes.get(i, bytes(8)))

    def rows(self, i):
        """Glyph i as 8 rows of 8 ints (0/1)."""
        return [[(b >> (7 - x)) & 1 for x in range(8)] for b in self.glyphs[i]]

    def has_ink(self, i):
        return any(self.glyphs[i])

    def pack(self):
        used = bytearray(GLYPHS // 8)
        for i in range(GLYPHS):
            if self.has_ink(i):
                used[i >> 3] |= 1 << (i & 7)
        name = self.name.encode("ascii", "replace")[:12].ljust(12, b" ")
        body = name + bytes([self.template_id, self.space_width]) + bytes(used) + bytes(self.widths)
        body += b"".join(bytes(g) for g in self.glyphs)
        assert len(body) == SLOT_SIZE - 2
        return body + struct.pack("<H", crc16(body))

    @classmethod
    def unpack(cls, raw):
        body, (crc,) = raw[: SLOT_SIZE - 2], struct.unpack_from("<H", raw, SLOT_SIZE - 2)
        g0 = 266
        return cls(
            name=raw[0:12].decode("ascii", "replace").rstrip(),
            template_id=raw[12],
            space_width=raw[13],
            widths=list(raw[42:g0]),
            glyphs=[bytes(raw[g0 + i * 8 : g0 + i * 8 + 8]) for i in range(GLYPHS)],
            crc_ok=crc16(body) == crc,
        )


@dataclass
class Save:
    slots: list
    active: int = 0
    header_ok: bool = True
    order: int = 0
    mute: int = 0
    theme: int = 0
    pool_ok: bool = True   # the colour pool's checksum passed (or there's no pool)
    stale: int = 0         # colour planes ignored because their glyph changed since


class NotASave(ValueError):
    pass


def parse(data):
    """Parse a .sav / .ram image. Raises NotASave if it isn't a Type Designer Pocket save."""
    if len(data) < HEADER_SIZE + SLOT_COUNT * SLOT_STRIDE:
        raise NotASave(f"file is {len(data)} bytes, too small for a Type Designer Pocket save")
    if data[0:4] != MAGIC:
        raise NotASave("no TDPF header: not a Type Designer Pocket save, or the game has never been started")
    version, count, active = data[4], data[5], data[6]
    if version != VERSION:
        raise NotASave(f"save version {version} is not supported (expected {VERSION})")
    (hcrc,) = struct.unpack_from("<H", data, 14)
    count = min(count, SLOT_COUNT)
    slots = [Slot.unpack(data[HEADER_SIZE + i * SLOT_STRIDE : HEADER_SIZE + i * SLOT_STRIDE + SLOT_SIZE]) for i in range(count)]
    save = Save(slots=slots, active=active if active < count else 0, header_ok=crc16(data[:14]) == hcrc,
                order=data[7], mute=data[8], theme=data[9])
    read_pool(save, data)
    return save


def read_pool(save, data):
    """The colour pool, if the save has one: each slot's inks and current colour planes."""
    pool = bytes(data[POOL_OFFSET : POOL_OFFSET + POOL_SIZE])
    if len(pool) < POOL_SIZE or pool[0:4] != POOL_MAGIC:
        return
    (crc,) = struct.unpack_from("<H", pool, POOL_SIZE - 2)
    save.pool_ok = crc16(pool[: POOL_SIZE - 2]) == crc
    for i, slot in enumerate(save.slots):
        slot.inks = list(pool[6 + i * 3 : 9 + i * 3])
    for k in range(min(pool[5], POOL_MAX)):
        e = pool[16 + k * POOL_ENTRY : 16 + (k + 1) * POOL_ENTRY]
        slot, glyph, check, plane = e[0], e[1], e[2], bytes(e[3:11])
        if slot >= len(save.slots) or glyph >= GLYPHS:
            continue
        if check_of(save.slots[slot].glyphs[glyph]) != check:
            save.stale += 1
            continue
        save.slots[slot].planes[glyph] = plane


def build(slots, active=0, order=0, mute=0, theme=0):
    """Build a full 8 KB save image from up to SLOT_COUNT slots (missing slots are blank)."""
    slots = list(slots) + [Slot(name=f"FONT {i + 1}") for i in range(len(slots), SLOT_COUNT)]
    head = MAGIC + bytes([VERSION, SLOT_COUNT, active, order, mute, theme]) + bytes(4)
    out = bytearray(SAVE_SIZE)
    out[0:16] = head + struct.pack("<H", crc16(head))
    for i, s in enumerate(slots[:SLOT_COUNT]):
        o = HEADER_SIZE + i * SLOT_STRIDE
        out[o : o + SLOT_SIZE] = s.pack()
    if any(s.planes or s.inks != DEFAULT_INKS for s in slots):   # (a save without colour has no pool)
        out[POOL_OFFSET : POOL_OFFSET + POOL_SIZE] = pack_pool(slots[:SLOT_COUNT])
    return bytes(out)


def pack_pool(slots):
    entries = sorted((i, g, plane) for i, s in enumerate(slots) for g, plane in s.planes.items() if any(plane))
    if len(entries) > POOL_MAX:
        raise ValueError(f"{len(entries)} colour glyphs: the pool holds {POOL_MAX}")
    pool = bytearray(POOL_SIZE)
    pool[0:6] = POOL_MAGIC + bytes([1, len(entries)])
    for i, s in enumerate(slots):
        pool[6 + i * 3 : 9 + i * 3] = bytes(s.inks)
    for k, (i, g, plane) in enumerate(entries):
        o = 16 + k * POOL_ENTRY
        pool[o : o + POOL_ENTRY] = bytes([i, g, check_of(slots[i].glyphs[g])]) + bytes(plane)
    pool[POOL_SIZE - 2 :] = struct.pack("<H", crc16(bytes(pool[: POOL_SIZE - 2])))
    return bytes(pool)


def export_tile(rows, override=AUTO, space_width=4):
    """GB Studio placement for one glyph: (ink rows shifted into place, width).

    Matches the web Type Making Game: ink moves to start at column 1 (column 0 if it fills all 8),
    and the width is the ink plus one blank column on each side, capped at 8. An undrawn glyph is blank
    and `space_width` wide. A fixed width (override != 0xFF) replaces the computed one.
    """
    cols = [x for x in range(8) if any(r[x] for r in rows)]
    if not cols:
        out, width = [[0] * 8 for _ in range(8)], space_width
    else:
        lo, hi = cols[0], cols[-1]
        ink_w = hi - lo + 1
        left = 0 if ink_w >= 8 else 1
        width = min(8, left + ink_w + 1)
        out = [[0] * 8 for _ in range(8)]
        for y in range(8):
            for x in range(lo, hi + 1):
                if rows[y][x]:
                    out[y][left + x - lo] = 1
    if override != AUTO:
        width = max(1, min(8, override))
    return out, width

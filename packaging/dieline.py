#!/usr/bin/env python3
"""Box die-lines for Type Designer Pocket.

Each size gets three pieces:
  box    a straight tuck-end carton: both closing lids hang off the back panel, so the front art is unbroken
  tray   a fold-up platform that fills the box, with a cart-shaped window and a finger notch
  riser  a flat tube under the cart, so the cart sits level with the top of the tray

and these files, in packaging/out/<size>/:
  <size>-print.pdf     to print at home at 100% and cut out: page 1 the box with test art, page 2 the tray and riser
  <size>-print-a4.pdf  the same on A4 / A3
  <size>-dieline.pdf   for a printer or for drawing your own art: cut, fold, bleed and safe-zone lines, labelled
  <size>-dieline.svg   the same, to open in Inkscape, Illustrator or Affinity and draw over
  <size>-<piece>-cut.svg  bare cut (black) and score (blue) lines for a Cricut or Silhouette

All measurements are in millimetres. The Japanese and Western sizes are taken from box-protector listings,
not from Nintendo specs: measure a real box before ordering a print run. Run with --list to see them.

    python3 packaging/dieline.py              # every size
    python3 packaging/dieline.py jp-small     # one size
    python3 packaging/dieline.py --custom 80x96x16 --name mine
"""
import argparse
import math
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FONT_FILE = ROOT / "fonts" / "pocket-sans.txt"
OUT = Path(__file__).resolve().parent / "out"

# Game Boy / Game Boy Color cartridge, width x height x thickness (about; measure yours)
CART_W, CART_H, CART_T = 57.0, 65.5, 9.0

SIZES = {
    "pocket": dict(w=72, h=84, d=14, title="Pocket",
                   note="Our own size: the smallest box that holds a cart in its tray"),
    "jp-small": dict(w=88, h=104, d=19, title="Japanese small",
                     note="Early Japanese Game Boy boxes"),
    "jp-large": dict(w=97, h=123, d=21, title="Japanese large",
                     note="Later Japanese Game Boy and Game Boy Color boxes"),
    "western": dict(w=122, h=122, d=22, title="Western",
                    note="US and European Game Boy boxes"),
}

CALIPER = 0.4       # card thickness (300-350 gsm card is about 0.35-0.45 mm)
GLUE = 12           # glue flap width
BLEED = 3
SAFE = 3

PAPERS = {"letter": (279.4, 215.9), "tabloid": (431.8, 279.4), "a4": (297.0, 210.0), "a3": (420.0, 297.0)}
PAGE_MARGIN = 6

# test-art colours
PAPER = "#f1e8cf"
INK = "#22302e"
ACCENT = "#d4502a"
CANVAS_OFF = "#e3d8b8"
GUIDE = "#c4b28a"

CUT = "#e0161b"
FOLD = "#1f5fd1"


def fmt(v):
    return f"{v:.3f}".rstrip("0").rstrip(".")


def clamp(v, lo, hi):
    return max(lo, min(hi, v))


# ---------------------------------------------------------------- the game's pixel font

def load_font(path=FONT_FILE):
    glyphs, name, rows = {}, None, []
    names = {"space": " ", "nbsp": " ", "shy": "­"}
    for line in path.read_text(encoding="utf-8").splitlines():
        if line.startswith(": "):
            name, rows = line[2:], []
            name = names.get(name, name)
        elif name is not None and len(line) == 8 and set(line) <= {"#", "."}:
            rows.append(line)
            if len(rows) == 8:
                glyphs[name] = rows
                name = None
    return glyphs


FONT = load_font()


def _cols(c):
    rows = FONT.get(c) or FONT["?"]
    cols = [x for x in range(8) if any(r[x] == "#" for r in rows)]
    return rows, cols


def text_px_width(s):
    w = 0
    for c in s:
        rows, cols = _cols(c)
        w += 3 if not cols else cols[-1] - cols[0] + 2
    return max(w - 1, 1)


def text_rows(s):
    used = [y for c in s for y, r in enumerate(_cols(c)[0]) if "#" in r]
    return (min(used), max(used)) if used else (0, 7)


def text_fit(s, maxw, maxh):
    lo, hi = text_rows(s)
    return min(maxw / text_px_width(s), maxh / (hi - lo + 1))


def pixel_text(s, cx, cy, px, color, rot=0):
    """The string in the game's font, its ink centred on (cx, cy). px = size of one pixel in mm."""
    lo, hi = text_rows(s)
    ox = -text_px_width(s) * px / 2
    oy = -(lo + hi + 1) * px / 2
    parts, x = [], 0
    for c in s:
        rows, cols = _cols(c)
        if not cols:
            x += 3
            continue
        for y, r in enumerate(rows):
            col = cols[0]
            while col <= cols[-1]:
                if r[col] == "#":
                    run = col
                    while run <= cols[-1] and r[run] == "#":
                        run += 1
                    parts.append(f"M{fmt(ox + (x + col - cols[0]) * px)} {fmt(oy + y * px)}"
                                 f"h{fmt((run - col) * px)}v{fmt(px)}h{fmt(-(run - col) * px)}z")
                    col = run
                else:
                    col += 1
        x += cols[-1] - cols[0] + 2
    tr = f"translate({fmt(cx)} {fmt(cy)})" + (f" rotate({rot})" if rot else "")
    return f'<path transform="{tr}" fill="{color}" d="{"".join(parts)}"/>'


def flow(lines, x0, y0, width, height, color, align="center"):
    """Stack lines [(text, size_weight, gap_after_in_lines)] in a box, as big as they fit."""
    # each line gets a pixel size from its weight; one scale fits the whole stack
    sizes = [text_fit(t, width, 1e9) * 1.0 for t, _, _ in lines]
    base = min(s / w for s, (_, w, _) in zip(sizes, lines))       # largest px per weight unit that fits widths
    def total(k):
        h = 0
        for t, w, gap in lines:
            lo, hi = text_rows(t)
            h += (hi - lo + 1 + gap) * w * k
        return h
    k = min(base, height / total(1))
    out, y = [], y0
    for t, w, gap in lines:
        px = w * k
        lo, hi = text_rows(t)
        th = (hi - lo + 1) * px
        tw = text_px_width(t) * px
        cx = x0 + width / 2 if align == "center" else x0 + tw / 2
        out.append(pixel_text(t, cx, y + th / 2, px, color))
        y += th + gap * px
    return out, y


# ---------------------------------------------------------------- geometry

def rounded_path(pts, close=True):
    """pts: (x, y, r). Corners with r > 0 are rounded with a quadratic curve."""
    d, n = [], len(pts)
    for i, (x, y, r) in enumerate(pts):
        if r <= 0 or (not close and i in (0, n - 1)):
            d.append(f"{'M' if not d else 'L'}{fmt(x)} {fmt(y)}")
            continue
        px, py, _ = pts[i - 1]
        nx, ny, _ = pts[(i + 1) % n]
        a = math.hypot(px - x, py - y)
        b = math.hypot(nx - x, ny - y)
        rr = min(r, a / 2, b / 2)
        ax, ay = x + (px - x) / a * rr, y + (py - y) / a * rr
        bx, by = x + (nx - x) / b * rr, y + (ny - y) / b * rr
        d.append(f"{'M' if not d else 'L'}{fmt(ax)} {fmt(ay)}Q{fmt(x)} {fmt(y)} {fmt(bx)} {fmt(by)}")
    return "".join(d) + ("Z" if close else "")


def arc_pts(cx, cy, r, a0, a1, steps=16):
    return [(cx + r * math.cos(a0 + (a1 - a0) * i / steps), cy + r * math.sin(a0 + (a1 - a0) * i / steps), 0)
            for i in range(steps + 1)]


class Piece:
    def __init__(self, name, w, h):
        self.name, self.w, self.h = name, w, h
        self.outline = ""        # closed path
        self.holes = []          # closed paths cut out of the piece
        self.folds = []          # (x1, y1, x2, y2)
        self.labels = []         # (text, x, y, rot)
        self.art = []            # svg elements, drawn under the lines
        self.bleed_art = True    # paint the background past the cut


def box_piece(W, H, D):
    tuck = clamp(D * 0.75, 9, 15)
    dust = min(D - 1, W * 0.4)
    notch = clamp(W * 0.07, 4, 7)
    T, B = D + tuck, D + tuck + H
    xs1, xb, xs2, xg = W, W + D, 2 * W + D, 2 * W + 2 * D

    top = [(0, T, 0)]
    top += arc_pts(W / 2, T, notch, math.pi, 0)                       # thumb notch in the front
    top += [(W, T, 0)]
    top += [(xs1, T - dust * 0.35, 0), (xs1 + D * 0.3, T - dust, 1.5),  # dust flap
            (xs1 + D - 1, T - dust, 1.5), (xs1 + D - 1, T - 1, 0), (xb, T, 0)]
    rt = min(6, tuck * 0.5)
    top += [(xb, T - D, 0), (xb + 1, T - D, 0), (xb + 2.5, T - D - tuck, rt),   # lid, then tuck
            (xs2 - 2.5, T - D - tuck, rt), (xs2 - 1, T - D, 0), (xs2, T - D, 0), (xs2, T, 0)]
    top += [(xs2 + 1, T - 1, 0), (xs2 + 1, T - dust, 1.5),               # dust flap
            (xg - D * 0.3, T - dust, 1.5), (xg, T - dust * 0.35, 0), (xg, T, 0)]
    glue = [(xg + GLUE, T + 4, 1), (xg + GLUE, B - 4, 1)]
    bottom = [(x, T + B - y, r) for x, y, r in reversed(top)]
    p = Piece("box", xg + GLUE, B + D + tuck)
    p.outline = rounded_path(top + glue + bottom)
    for x in (xs1, xb, xs2, xg):
        p.folds.append((x, T, x, B))
    for y, yl in ((T, T - D), (B, B + D)):
        p.folds += [(xs1, y, xb - 1, y), (xb, y, xs2, y), (xs2 + 1, y, xg, y), (xb + 1, yl, xs2 - 1, yl)]
    p.labels = [("FRONT", W / 2, T + H / 2, 0), ("SIDE", xs1 + D / 2, T + H / 2, -90),
                ("BACK", xb + W / 2, T + H / 2, 0), ("SIDE", xs2 + D / 2, T + H / 2, -90),
                ("GLUE", xg + GLUE / 2, T + H / 2, -90),
                ("LID", xb + W / 2, T - D / 2, 0), ("LID", xb + W / 2, B + D / 2, 0),
                ("TUCK", xb + W / 2, T - D - tuck / 2, 0), ("TUCK", xb + W / 2, B + D + tuck / 2, 0),
                ("DUST", xs1 + D / 2, T - dust / 2, -90), ("DUST", xs2 + D / 2, T - dust / 2, -90),
                ("DUST", xs1 + D / 2, B + dust / 2, -90), ("DUST", xs2 + D / 2, B + dust / 2, -90)]
    p.geo = dict(W=W, H=H, D=D, T=T, B=B, notch=notch, tuck=tuck, dust=dust, xs1=xs1, xb=xb, xs2=xs2, xg=xg)
    return p


def tray_dims(W, H, D):
    """The tray fills the inside of the box, less a little play."""
    wp = W - 2 * CALIPER - 1.6
    hp = H - 2 * CALIPER - 1.6
    wall = D - 2 * CALIPER - 1.0
    return wp, hp, wall


def tray_piece(W, H, D):
    wp, hp, h = tray_dims(W, H, D)
    tab = clamp(h * 0.9, 6, 14)
    X0, Y0 = max(tab, h), h
    X1, Y1 = X0 + wp, Y0 + hp
    pts = [(X0, Y0 - h, 0), (X1, Y0 - h, 0),
           (X1 + tab, Y0 - h + 1.5, 1), (X1 + tab, Y0 - 1, 1), (X1, Y0 - 1, 0), (X1, Y0, 0),
           (X1 + h, Y0 + 1, 0), (X1 + h, Y1 - 1, 0), (X1, Y1, 0), (X1, Y1 + 1, 0),
           (X1 + tab, Y1 + 1, 1), (X1 + tab, Y1 + h - 1.5, 1), (X1, Y1 + h, 0),
           (X0, Y1 + h, 0), (X0 - tab, Y1 + h - 1.5, 1), (X0 - tab, Y1 + 1, 1), (X0, Y1 + 1, 0), (X0, Y1, 0),
           (X0 - h, Y1 - 1, 0), (X0 - h, Y0 + 1, 0), (X0, Y0, 0), (X0, Y0 - 1, 0),
           (X0 - tab, Y0 - 1, 1), (X0 - tab, Y0 - h + 1.5, 1)]
    p = Piece("tray", X1 + max(tab, h), Y1 + h)
    p.outline = rounded_path(pts)
    p.folds = [(X0, Y0, X1, Y0), (X0, Y1, X1, Y1), (X0, Y0, X0, Y1), (X1, Y0, X1, Y1),
               (X0, Y0 - h, X0, Y0 - 1), (X1, Y0 - h, X1, Y0 - 1), (X0, Y1 + 1, X0, Y1 + h), (X1, Y1 + 1, X1, Y1 + h)]
    # the cart window, with a finger notch under it
    ww, wh = CART_W + 1, CART_H + 1
    room = hp - wh
    fn = clamp(room - 8, 0, 9)
    cx = X0 + wp / 2
    wy = Y0 + (hp - wh - fn) / 2
    win = [(cx - ww / 2, wy, 1.5), (cx + ww / 2, wy, 1.5), (cx + ww / 2, wy + wh, 1.5)]
    if fn >= 4:
        win += arc_pts(cx, wy + wh, fn, 0, math.pi)
    win += [(cx - ww / 2, wy + wh, 1.5)]
    p.holes.append(rounded_path(win))
    p.labels = [("TOP", cx, Y0 + 3.5, 0), ("WALL", cx, Y0 - h / 2, 0), ("WALL", cx, Y1 + h / 2, 0),
                ("WALL", X0 - h / 2, Y0 + hp / 2, -90), ("WALL", X1 + h / 2, Y0 + hp / 2, -90),
                ("GLUE", X0 - tab / 2, Y0 - h / 2, -90), ("GLUE", X1 + tab / 2, Y0 - h / 2, -90),
                ("GLUE", X0 - tab / 2, Y1 + h / 2, -90), ("GLUE", X1 + tab / 2, Y1 + h / 2, -90),
                ("CART", cx, wy + wh / 2, 0)]
    p.bleed_art = False
    p.geo = dict(wp=wp, hp=hp, wall=h, window=(ww, wh), rim_x=(wp - ww) / 2, rim_y=(room - fn) / 2, notch=fn)
    return p


def riser_piece(W, H, D):
    _, _, wall = tray_dims(W, H, D)
    r = wall - CART_T - 0.3          # lifts the cart so it sits just under the top of the tray
    if r < 2:
        return None
    a, L = CART_W - 1, CART_H - 1
    xs = [0, a, a + r, 2 * a + r, 2 * a + 2 * r]
    end = xs[-1]
    pts = [(0, 0, 0), (end, 0, 0), (end + 8, 2, 1), (end + 8, L - 2, 1), (end, L, 0), (0, L, 0)]
    p = Piece("riser", end + 8, L)
    p.outline = rounded_path(pts)
    p.folds = [(x, 0, x, L) for x in xs[1:]]
    p.labels = [("UNDER CART", a / 2, L / 2, 0), ("TOP", a + r + a / 2, L / 2, 0), ("GLUE", end + 4, L / 2, -90)]
    p.bleed_art = False
    p.geo = dict(height=r)
    return p


# ---------------------------------------------------------------- test art (Type Designer Pocket)

def box_art(p):
    g = p.geo
    W, H, D, T, B = g["W"], g["H"], g["D"], g["T"], g["B"]
    art = []
    rect = lambda x, y, w, h, c: f'<rect x="{fmt(x)}" y="{fmt(y)}" width="{fmt(w)}" height="{fmt(h)}" fill="{c}"/>'

    # front: a band down the left like a cart box spine, the title, and the editor drawing an "A"
    band = W * 0.16
    art.append(rect(-BLEED, T - BLEED, band + BLEED, H + 2 * BLEED, ACCENT))
    band_text = "8x8 FONT MAKER"
    art.append(pixel_text(band_text, band / 2, T + H / 2, text_fit(band_text, H * 0.8, band * 0.5), PAPER, -90))
    edge = g["notch"] + SAFE + 1
    cx0, cw = band + W * 0.07, W - band - W * 0.14
    title, y = flow([("Type Designer", 1, 1.6), ("POCKET", 1.9, 0)], cx0, T + edge, cw, H * 0.24, INK)
    art += title
    tag = "Make your own font"
    tag_px = text_fit(tag, cw, H * 0.032)
    lo, hi = text_rows(tag)
    tag_y = B - edge - (hi - lo + 1) * tag_px / 2
    art.append(pixel_text(tag, cx0 + cw / 2, tag_y, tag_px, INK))
    top, bot = y + H * 0.05, tag_y - (hi - lo + 1) * tag_px / 2 - H * 0.05
    cs = min(cw * 0.84, bot - top)
    cell = cs / 8
    gx, gy = cx0 + (cw - cs) / 2 + cell * 0.25, top + (bot - top - cs) / 2
    rows = FONT["A"]
    art.append(rect(gx - cell * 0.12, gy - cell * 0.12, cs + cell * 0.24, cs + cell * 0.24, CANVAS_OFF))
    cursor = None
    for yy in range(8):
        for xx in range(8):
            on = rows[yy][xx] == "#"
            colr = INK if on and yy < 4 else GUIDE if on else CANVAS_OFF
            if on and yy >= 4 and cursor is None:
                cursor = (xx, yy)
            art.append(rect(gx + xx * cell + cell * 0.06, gy + yy * cell + cell * 0.06, cell * 0.88, cell * 0.88, colr))
    for row in (1, 2, 7):     # the game's guide ticks: cap height, x-height, baseline
        art.append(rect(gx - cell * 0.55, gy + row * cell - cell * 0.06, cell * 0.3, cell * 0.12, ACCENT))
    if cursor:                # the cursor's corners, as in the game
        x, y0 = gx + cursor[0] * cell, gy + cursor[1] * cell
        t, l, o = cell * 0.12, cell * 0.38, cell * 0.06
        for sx, sy in ((0, 0), (1, 0), (0, 1), (1, 1)):
            px_, py_ = x - o + sx * (cell + 2 * o), y0 - o + sy * (cell + 2 * o)   # outer corner point
            art.append(rect(px_ - sx * l, py_ - sy * t, l, t, ACCENT))
            art.append(rect(px_ - sx * t, py_ - sy * l, t, l, ACCENT))

    # back: what it is, the alphabet, where to get it, a seal
    bx, m = g["xb"], W * 0.09
    bw = W - 2 * m
    lines = [("Draw a font,", 1.5, 0.6), ("8 pixels at a time", 1.5, 2.2),
             ("Draw 223 letters, numbers", 1, 0.7), ("and symbols. Test them,", 1, 0.7),
             ("race the clock, then take", 1, 0.7), ("your font to GB Studio", 1, 0.7),
             ("or your computer.", 1, 2.4),
             ("ABCDEFGHIJKLM", 1.15, 0.6), ("NOPQRSTUVWXYZ", 1.15, 0.6),
             ("abcdefghijklm", 1.15, 0.6), ("nopqrstuvwxyz", 1.15, 0.6), ("0123456789!?&", 1.15, 0)]
    seal_r = min(bw * 0.17, H * 0.11)
    body, _ = flow(lines, bx + m, T + SAFE + H * 0.06, bw, H - 2 * SAFE - H * 0.12 - 2.4 * seal_r, INK)
    art += body
    sy = B - SAFE - H * 0.05 - seal_r
    sx = bx + W - m - seal_r
    art.append(f'<circle cx="{fmt(sx)}" cy="{fmt(sy)}" r="{fmt(seal_r)}" fill="none" stroke="{INK}" stroke-width="{fmt(seal_r * 0.06)}"/>')
    art.append(f'<circle cx="{fmt(sx)}" cy="{fmt(sy)}" r="{fmt(seal_r * 0.84)}" fill="none" stroke="{INK}" stroke-width="{fmt(seal_r * 0.03)}"/>')
    art.append(pixel_text("TDP", sx, sy - seal_r * 0.12, text_fit("TDP", seal_r * 1.1, seal_r * 0.5), ACCENT))
    art.append(pixel_text("HOMEBREW", sx, sy + seal_r * 0.4, text_fit("HOMEBREW", seal_r * 1.2, seal_r * 0.2), INK))
    url = ["aheathne.github.io/", "type-designer-pocket"]
    upx = min(text_fit(u, bw - 2.3 * seal_r, seal_r * 0.3) for u in url)
    art.append(pixel_text(url[0], bx + m + text_px_width(url[0]) * upx / 2, sy - 5 * upx, upx, INK))
    art.append(pixel_text(url[1], bx + m + text_px_width(url[1]) * upx / 2, sy + 5 * upx, upx, INK))

    # sides and the top lid
    name = "TYPE DESIGNER POCKET"
    for x in (g["xs1"], g["xs2"]):
        art.append(pixel_text(name, x + D / 2, T + H / 2, text_fit(name, H * 0.8, D * 0.42), INK, -90))
    art.append(pixel_text(name, bx + W / 2, T - D / 2, text_fit(name, W * 0.8, D * 0.4), INK, 180))
    # the glue flap stays bare so the glue holds
    art.append(rect(g["xg"], T, GLUE + BLEED, H, "#ffffff"))
    return art


# ---------------------------------------------------------------- svg output

def line_el(x1, y1, x2, y2, color, width, dash=None):
    d = f' stroke-dasharray="{dash}"' if dash else ""
    return (f'<line x1="{fmt(x1)}" y1="{fmt(y1)}" x2="{fmt(x2)}" y2="{fmt(y2)}" stroke="{color}" '
            f'stroke-width="{width}"{d} stroke-linecap="butt"/>')


def label_el(text, x, y, rot, size=3.2, color="#8a8f98"):
    tr = f' transform="rotate({rot} {fmt(x)} {fmt(y)})"' if rot else ""
    return (f'<text x="{fmt(x)}" y="{fmt(y + size * 0.35)}" font-family="DejaVu Sans, Arial, sans-serif" '
            f'font-size="{size}" fill="{color}" text-anchor="middle"{tr}>{text}</text>')


def piece_svg(p, mode, uid):
    """mode: 'print' (art, thin grey cut lines), 'dieline' (labelled guides), 'cut' (cutter lines only)."""
    out = []
    clip = f"clip-{uid}"
    shape = p.outline + "".join(p.holes)
    if mode == "print":
        if p.art:
            out.append(f'<path d="{p.outline}" fill="{PAPER}" stroke="{PAPER}" stroke-width="{2 * BLEED}" stroke-linejoin="round"/>')
            out += p.art
            for hpath in p.holes:
                out.append(f'<path d="{hpath}" fill="#ffffff"/>')
        out.append(f'<path d="{shape}" fill="none" stroke="#3b3b3b" stroke-width="0.2" fill-rule="evenodd"/>')
        fold_color = "#9a8f74" if p.art else "#9a9a9a"
        out += [line_el(*f, fold_color, 0.18, "1.2 1.2") for f in p.folds]
    elif mode == "dieline":
        out.append(f'<defs><clipPath id="{clip}"><path d="{shape}" clip-rule="evenodd"/></clipPath></defs>')
        if p.bleed_art:
            out.append(f'<path d="{p.outline}" fill="none" stroke="#f7c6dc" stroke-width="{2 * BLEED}" stroke-linejoin="round"/>')
        out.append(f'<path d="{shape}" fill="#ffffff" fill-rule="evenodd"/>')
        out.append(f'<g clip-path="url(#{clip})"><path d="{shape}" fill="none" stroke="#cdeccf" '
                   f'stroke-width="{2 * SAFE}" stroke-linejoin="round"/></g>')
        out += [line_el(*f, FOLD, 0.3, "2 1.2") for f in p.folds]
        out.append(f'<path d="{shape}" fill="none" stroke="{CUT}" stroke-width="0.3" fill-rule="evenodd"/>')
        out += [label_el(*l) for l in p.labels]
    else:
        out.append(f'<g id="cut"><path d="{shape}" fill="none" stroke="#000000" stroke-width="0.25"/></g>')
        out.append('<g id="score">' + "".join(line_el(*f, "#0000ff", 0.25) for f in p.folds) + "</g>")
    return out


def svg_doc(w, h, body):
    return (f'<?xml version="1.0" encoding="UTF-8"?>\n'
            f'<svg xmlns="http://www.w3.org/2000/svg" width="{fmt(w)}mm" height="{fmt(h)}mm" '
            f'viewBox="0 0 {fmt(w)} {fmt(h)}">\n<rect width="{fmt(w)}" height="{fmt(h)}" fill="#ffffff"/>\n'
            + "\n".join(body) + "\n</svg>\n")


def group(x, y, body):
    return [f'<g transform="translate({fmt(x)} {fmt(y)})">'] + body + ["</g>"]


def note_el(text, x, y, size=3.0, anchor="start", color="#444444", weight="normal"):
    return (f'<text x="{fmt(x)}" y="{fmt(y)}" font-family="DejaVu Sans, Arial, sans-serif" font-size="{size}" '
            f'font-weight="{weight}" fill="{color}" text-anchor="{anchor}">{text}</text>')


def header(text, length):
    """A short note and a 50 mm ruler (to check the print scale), along a line `length` long."""
    out = [note_el(text, 0, 3, 2.9)]
    x = length - 50
    out.append(f'<rect x="{fmt(x)}" y="0.6" width="50" height="1.6" fill="#222"/>')
    out += [line_el(x + t, 0.6, x + t, 3.4, "#222", 0.25) for t in range(0, 51, 10)]
    out.append(note_el("50 mm \u2192", x - 2, 2.8, 2.6, "end", "#222"))
    return out


def fits(w, h, name):
    pw, ph = PAPERS[name]
    for W, H, orient in ((pw, ph, "landscape"), (ph, pw, "portrait")):
        if w + 2 * PAGE_MARGIN <= W and h + 2 * PAGE_MARGIN <= H:
            return name, orient, W, H
    return None


def print_pages(spec, size_key, box, tray, riser, papers):
    W, H, D = spec["w"], spec["h"], spec["d"]
    pages = []
    size = f"{spec['title']} box \u00b7 {fmt(W)} \u00d7 {fmt(H)} \u00d7 {fmt(D)} mm"

    # page 1: the box, with bleed; the note and ruler above it, or up the side if the page is tight
    bw, bh = box.w + 2 * BLEED, box.h + 2 * BLEED
    for name in papers:
        if (f := fits(bw, bh + 8, name)):
            _, orient, pw, ph = f
            body = group(PAGE_MARGIN, PAGE_MARGIN, header(f"{size} \u00b7 print at 100% (Actual size)", pw - 2 * PAGE_MARGIN))
            x0, y0 = (pw - bw) / 2 + BLEED, PAGE_MARGIN + 8 + BLEED
            break
        if (f := fits(bw + 8, bh, name)):
            _, orient, pw, ph = f
            body = [f'<g transform="translate({fmt(PAGE_MARGIN)} {fmt(ph - PAGE_MARGIN)}) rotate(-90)">']
            body += header(f"{size} \u00b7 print at 100% (Actual size)", ph - 2 * PAGE_MARGIN) + ["</g>"]
            x0, y0 = PAGE_MARGIN + 8 + BLEED, (ph - bh) / 2 + BLEED
            break
    else:
        raise SystemExit(f"the {spec['title']} box doesn't fit on {', '.join(papers)}")
    body += group(x0, y0, piece_svg(box, "print", "pbox"))
    pages.append((pw, ph, body, f"{name} {orient}"))

    # page 2: the tray and the riser, in a row, stacked, or with the riser turned on its side
    gap = 10
    layouts = [("row", tray.w + gap + riser.w, max(tray.h, riser.h)),
               ("stack", max(tray.w, riser.w), tray.h + gap + riser.h),
               ("turned", tray.w + gap + riser.h, max(tray.h, riser.w))] if riser else [("row", tray.w, tray.h)]
    choice = None
    for name in papers:
        for kind, w, h in layouts:
            if (f := fits(max(w, 200), h + 10, name)):
                choice = (f, kind)
                break
        if choice:
            break
    if not choice:
        raise SystemExit(f"the {spec['title']} tray doesn't fit on {', '.join(papers)}")
    (name, orient, pw, ph), kind = choice
    body = group(PAGE_MARGIN, PAGE_MARGIN, header(f"{size} \u00b7 tray{' and riser' if riser else ''}",
                                                  pw - 2 * PAGE_MARGIN))
    x, y = PAGE_MARGIN, PAGE_MARGIN + 10
    body += group(x, y, piece_svg(tray, "print", "ptray"))
    if riser:
        rx, ry = (x + tray.w + gap, y) if kind != "stack" else (x, y + tray.h + gap)
        inner = piece_svg(riser, "print", "priser")
        if kind == "turned":
            body += [f'<g transform="translate({fmt(rx + riser.h)} {fmt(ry)}) rotate(90)">'] + inner + ["</g>"]
        else:
            body += group(rx, ry, inner)
    else:
        body.append(note_el("No riser at this size: the cart sits on the box floor.", PAGE_MARGIN, ph - PAGE_MARGIN, 2.9))
    pages.append((pw, ph, body, f"{name} {orient}"))
    return pages


def dieline_page(spec, box, tray, riser):
    W, H, D = spec["w"], spec["h"], spec["d"]
    pieces = [box, tray] + ([riser] if riser else [])
    gap = 14
    x, y = PAGE_MARGIN + BLEED, PAGE_MARGIN + 14 + BLEED
    body = [note_el(f"Type Designer Pocket — {spec['title']} box, {W} × {H} × {D} mm (outside). "
                    f"Card {CALIPER} mm. All sizes in mm.", PAGE_MARGIN, PAGE_MARGIN + 4, 3.6, weight="bold"),
            note_el("Red: cut · Blue dashed: fold / score · Pink: 3 mm bleed (art runs to here) "
                    "· Green: 3 mm safe zone (keep text inside)", PAGE_MARGIN, PAGE_MARGIN + 9.5, 3.0)]
    body += group(x, y, piece_svg(box, "dieline", "dbox"))
    y2 = y + box.h + BLEED + gap
    x2 = x
    for it in pieces[1:]:
        body.append(note_el(it.name.upper(), x2, y2 - 3, 3.0, color="#555", weight="bold"))
        body += group(x2, y2, piece_svg(it, "dieline", f"d{it.name}"))
        x2 += it.w + gap
    w = max(x + box.w + BLEED, x2 - gap) + PAGE_MARGIN
    h = y2 + max(i.h for i in pieces[1:]) + PAGE_MARGIN
    return w, h, body


def to_pdf(svgs, pdf):
    if not shutil.which("inkscape"):
        print("  (inkscape not found: SVGs only)")
        return False
    with tempfile.TemporaryDirectory() as tmp:
        parts = []
        for i, s in enumerate(svgs):
            src, dst = Path(tmp) / f"p{i}.svg", Path(tmp) / f"p{i}.pdf"
            src.write_text(s, encoding="utf-8")
            subprocess.run(["inkscape", str(src), "--export-type=pdf", f"--export-filename={dst}",
                            "--export-text-to-path"], check=True, capture_output=True)
            parts.append(str(dst))
        if len(parts) == 1:
            shutil.copy(parts[0], pdf)
        else:
            subprocess.run(["pdfunite", *parts, str(pdf)], check=True)
    return True


def check_fit(spec, box, tray, riser):
    W, H, D = spec["w"], spec["h"], spec["d"]
    t = tray.geo
    problems = []
    if t["rim_x"] < 3 or t["rim_y"] < 3:
        problems.append(f"the tray rim around the cart is only {min(t['rim_x'], t['rim_y']):.1f} mm")
    if t["wall"] < CART_T + 0.5:
        problems.append(f"the box is too shallow for a cart ({D} mm)")
    if box.geo["dust"] < 5:
        problems.append("the dust flaps are very short")
    return problems


def build(key, spec):
    W, H, D = spec["w"], spec["h"], spec["d"]
    box, tray, riser = box_piece(W, H, D), tray_piece(W, H, D), riser_piece(W, H, D)
    box.art = box_art(box)
    problems = check_fit(spec, box, tray, riser)
    out = OUT / key
    out.mkdir(parents=True, exist_ok=True)

    for suffix, papers in (("", ["letter", "tabloid"]), ("-a4", ["a4", "a3"])):
        pages = print_pages(spec, key, box, tray, riser, papers)
        to_pdf([svg_doc(w, h, b) for w, h, b, _ in pages], out / f"{key}-print{suffix}.pdf")
        if not suffix:
            us = pages
    dw, dh, dbody = dieline_page(spec, box, tray, riser)
    dsvg = svg_doc(dw, dh, dbody)
    (out / f"{key}-dieline.svg").write_text(dsvg, encoding="utf-8")
    to_pdf([dsvg], out / f"{key}-dieline.pdf")
    for it in (box, tray, riser):
        if it:
            (out / f"{key}-{it.name}-cut.svg").write_text(svg_doc(it.w, it.h, piece_svg(it, "cut", "c")), encoding="utf-8")
    flat = f"{box.w:.0f} × {box.h:.0f}"
    riser_note = f"riser {riser.geo['height']:.1f} mm" if riser else "no riser"
    print(f"{key:9} {W:>3} x {H:>3} x {D:>2} mm  flat box {flat} mm, print on {', '.join(p[3] for p in us)}; "
          f"tray {tray.geo['wp']:.1f} x {tray.geo['hp']:.1f} x {tray.geo['wall']:.1f}, {riser_note}")
    for msg in problems:
        print(f"          warning: {msg}")
    return out


def overview(keys):
    """Every size's box, flat and to scale, with a cart for comparison: out/sizes.svg and .png."""
    gap, x, body, tallest = 16, PAGE_MARGIN + BLEED, [], 0
    for k in keys:
        spec = SIZES[k]
        box = box_piece(spec["w"], spec["h"], spec["d"])
        box.art = box_art(box)
        body.append(note_el(f"{spec['title']} \u00b7 {spec['w']} \u00d7 {spec['h']} \u00d7 {spec['d']} mm",
                            x, PAGE_MARGIN + 6, 5, weight="bold"))
        body += group(x, PAGE_MARGIN + 12 + BLEED, piece_svg(box, "print", f"o{k}"))
        x += box.w + BLEED * 2 + gap
        tallest = max(tallest, box.h)
    cy = PAGE_MARGIN + 12 + tallest + 2 * BLEED + 10
    body.append(note_el("Cart", PAGE_MARGIN, cy + 5, 5, weight="bold"))
    body.append(f'<rect x="{PAGE_MARGIN}" y="{fmt(cy + 9)}" width="{CART_W}" height="{CART_H}" rx="2" '
                f'fill="#9a9a9a" stroke="#555" stroke-width="0.4"/>')
    w, h = x - gap + PAGE_MARGIN, cy + 9 + CART_H + PAGE_MARGIN
    svg = svg_doc(w, h, body)
    (OUT / "sizes.svg").write_text(svg, encoding="utf-8")
    if shutil.which("inkscape"):
        subprocess.run(["inkscape", str(OUT / "sizes.svg"), "--export-type=png", f"--export-filename={OUT / 'sizes.png'}",
                        "--export-dpi=40", "--export-text-to-path"], check=True, capture_output=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("sizes", nargs="*", help=f"any of {', '.join(SIZES)} (default: all)")
    ap.add_argument("--custom", metavar="WxHxD", help="your own outside size in mm, e.g. 80x96x16")
    ap.add_argument("--name", default="custom", help="name for --custom")
    ap.add_argument("--list", action="store_true", help="list the sizes")
    args = ap.parse_args()
    if args.list:
        for k, s in SIZES.items():
            print(f"{k:9} {s['w']:>3} x {s['h']:>3} x {s['d']:>2} mm  {s['note']}")
        return
    todo = {}
    if args.custom:
        w, h, d = (float(v) for v in args.custom.lower().split("x"))
        todo[args.name] = dict(w=w, h=h, d=d, title=args.name, note="custom")
    for k in args.sizes or ([] if args.custom else SIZES):
        if k not in SIZES:
            sys.exit(f"unknown size {k}; try --list")
        todo[k] = SIZES[k]
    for k, s in todo.items():
        build(k, s)
    if not args.sizes and not args.custom:
        overview(list(SIZES))


if __name__ == "__main__":
    main()

# Boxes

Die-lines for a cart box in the style of the old handheld game boxes. `dieline.py` draws three pieces for each size:

- **box**: a tuck-end carton. Both lids hang off the back panel, so the front art isn't broken by a flap. It has a thumb notch at the top and bottom of the front.
- **tray**: a platform that fills the box, with a cart-shaped window and a finger notch to lift the cart out.
- **riser**: a flat tube that sits under the cart, so the cart ends up level with the top of the tray.

The box is printed with test art in the game's own font, Pocket Sans. Swap in real art when you have it.

![The four box sizes, flat and to scale, with a cart](out/sizes.png)

## Sizes

All sizes are outside measurements in mm: width × height × depth.

| Size | W × H × D | What it matches | Box prints on | Tray and riser print on |
| --- | --- | --- | --- | --- |
| `pocket` | 72 × 84 × 14 | Our own: the smallest box that fits a cart in its tray | Letter / A4 | Letter / A4 |
| `jp-small` | 88 × 104 × 19 | Early Japanese Game Boy boxes | Letter / A4 | Letter / A4 |
| `jp-large` | 97 × 123 × 21 | Later Japanese Game Boy and Game Boy Color boxes | Letter / A3 | Letter / A4 |
| `western` | 122 × 122 × 22 | US and European Game Boy boxes | Tabloid (11 × 17) / A3 | Letter / A4 |

**Measure a real box before ordering a print run.** The Japanese and Western sizes come from the measurements that box-protector sellers list. They are not from a Nintendo spec. The cart is taken as 57 × 65.5 × 9 mm. Any other size can be generated:

```bash
python3 packaging/dieline.py --custom 80x96x16 --name mine
```

The script warns when a size leaves too little rim around the cart, or is too shallow for one.

## Files

Running `make boxes` (or `python3 packaging/dieline.py`) writes these files to `packaging/out/<size>/`:

| File | For |
| --- | --- |
| `<size>-print.pdf` | Printing at home and cutting out by hand. Page 1 is the box with the test art; page 2 is the tray and riser. Letter, or Tabloid when the box needs it. |
| `<size>-print-a4.pdf` | The same on A4, or A3 when the box needs it |
| `<size>-dieline.pdf` / `.svg` | A printer, or drawing your own art over it. Red is the cut line, dashed blue is fold or score, pink is the 3 mm bleed (run the art out to it), green is the 3 mm safe zone (keep text inside it). |
| `<size>-box-cut.svg`, `-tray-cut.svg`, `-riser-cut.svg` | A Cricut or Silhouette: the `cut` group in black, the `score` group in blue |

Inkscape turns the pages into PDFs; without it, you get the SVGs only.

## Making one at home

**You need:** 300–350 gsm card (110–130 lb cover) for the box, the same or thicker for the tray, a craft knife, a steel ruler, a cutting mat, a bone folder (a dry ballpoint pen works too), and glue (a glue stick or PVA).

1. **Print at 100% / Actual size.** Each page has a 50 mm ruler at the top: measure it before you cut anything.
2. **Cut on the solid lines**, including the thumb notches and the tray's window. Cut the curves with a knife in short strokes, or with scissors.
3. **Score every dashed line** against the ruler, lightly, on the printed side.
4. **Fold the box** with the print on the outside. Glue the GLUE flap behind the left edge of the front, the edge with the orange band. Square it up and let it dry flat.
5. **Close the bottom:** fold in the two dust flaps, fold the lid over them and push the tuck inside the front. The top works the same way.
6. **Fold the tray:** fold the four walls down and glue each corner tab inside the wall beside it.
7. **Fold the riser** into a flat tube and glue its flap under the first panel. Put it under the tray, below the window.
8. **Put the tray in the box** and the cart in the window.

The Pocket size's riser is under 3 mm thick, so it's fiddly to fold. A few layers of card glued together and cut to 56 × 64.5 mm do the same job.

**With a cutting machine:** import the `-cut.svg` files and set the blue `score` layer to score rather than cut. The Western box is 300 mm wide, so use a 12 × 24 inch mat. Print Then Cut only works up to a maximum print size; check your machine's current limit. Only the Pocket box is likely to fit, so print the others and cut them by hand.

## Having them printed

Send `<size>-dieline.pdf` with your art on a layer above it, or draw the art straight into `<size>-dieline.svg`. Things to ask for:

- **Box:** 350 gsm SBS or C1S board, printed in four colours on the outside, with a matte or soft-touch laminate. It's a straight tuck-end (STE) carton with a glued side seam.
- **Tray:** kraft board or E-flute. It's thicker than the box board, so ask the printer to adjust the tray for its thickness. `CALIPER` at the top of `dieline.py` is the card thickness used for the box and tray; set it to the board's thickness and regenerate.
- **Order a sample or a white mock-up** (an unprinted, cut-and-folded sample) before a full run, and put a real cart in it.

Small runs of custom-size tuck boxes are available from short-run packaging and game printers. Ask for a quote with the die-line attached, because a tray insert usually needs one.

## Art notes

- Keep text 3 mm inside the cut line, inside the green safe zone, and run backgrounds 3 mm past it, out to the pink bleed.
- Leave the glue flap unprinted so the glue holds. The test art does this.
- The panels are laid out flat in the order front, side, back, side, glue. All panels are upright as drawn. The top lid's art is upside down on the sheet so it reads the right way when the box is closed.
- Your own seal and spine band are fine. Don't use Nintendo's logos or its "Official Seal".

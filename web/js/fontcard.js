// A font's card on the website: every glyph, a type test, and the GB Studio and .otf exports.
// Used by the main page (fonts from the game or a .sav) and the SHARE page (fonts from QR codes).
import { drawnCount, drawnExtCount, glyphFor, layout, TEMPLATES, LINE_PX, GLYPHS, UNUSED, FIRST_CODE } from "./save.js";
import { gbStudioZip, slug } from "./gbstudio.js";
import { buildOtf } from "./otf.js";

const $ = (sel, root = document) => root.querySelector(sel);
export const SAMPLE = "The quick brown fox jumps over the lazy dog.";

export function download(blob, filename) {
  const a = document.createElement("a");
  a.href = URL.createObjectURL(blob);
  a.download = filename;
  document.body.append(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(a.href), 10000);
}

/** A new card from the page's #slot-card template, its fields and buttons wired. state: { name, text }. */
export function newCard(state) {
  const card = $("#slot-card").content.firstElementChild.cloneNode(true);
  const fontName = () => $(".name", card).value.trim() || $(".name", card).placeholder || "Font";
  $(".name", card).addEventListener("input", (e) => (state.name = e.target.value));
  $(".sample", card).addEventListener("input", (e) => {
    state.text = e.target.value;
    drawText($(".test", card), card._slot, e.target.value);
  });
  $(".export-gbs", card).addEventListener("click", async () => {
    const name = fontName();
    download(await gbStudioZip(card._slot, name), `${slug(name)}-gbstudio.zip`);
  });
  $(".export-otf", card).addEventListener("click", () => {
    const name = fontName();
    download(new Blob([buildOtf(card._slot, name)], { type: "font/otf" }), `${slug(name)}.otf`);
  });
  return card;
}

/** Show a font on a card. title: when the font has no name; note: added to the line under the title. */
export function fillCard(card, slot, state, { title = "Font", note = "" } = {}) {
  card._slot = slot;
  const fallbackName = slot.name.replace(/\b\w+/g, (w) => w[0] + w.slice(1).toLowerCase());
  $(".slot-title", card).textContent = slot.name || title;
  const ext = drawnExtCount(slot);
  $(".slot-meta", card).textContent =
    `${drawnCount(slot)}/95 drawn${ext ? ` + ${ext} symbols and accents` : ""} · guide: ` +
    `${TEMPLATES[slot.templateId] ?? "?"}${note}`;
  $(".slot-bad", card).hidden = slot.crcOk;
  $(".name", card).placeholder = fallbackName || title;
  $(".name", card).value = state.name;
  $(".sample", card).value = state.text;
  drawGrid($(".grid", card), slot);
  drawText($(".test", card), slot, state.text);
}

export const colour = (name) => getComputedStyle(document.documentElement).getPropertyValue(name).trim();

// glyph grid: all 224 cells in GB Studio's sheet order (codes 32-255, 16 to a row), ink only
export function drawGrid(canvas, slot) {
  const S = 3, ctx = canvas.getContext("2d");
  canvas.width = 16 * 10 * S;
  canvas.height = (GLYPHS / 16) * 10 * S;
  ctx.fillStyle = colour("--paper");
  ctx.fillRect(0, 0, canvas.width, canvas.height);
  const ink = colour("--ink");
  const empty = colour("--faint");
  for (let i = 0; i < GLYPHS; i++) {
    if (i === UNUSED - FIRST_CODE) continue;
    const ox = ((i % 16) * 10 + 1) * S, oy = (Math.floor(i / 16) * 10 + 1) * S;
    const g = slot.glyphs[i];
    if (!g.some((b) => b)) {
      ctx.fillStyle = empty;
      ctx.fillRect(ox + 3 * S, oy + 7 * S, 2 * S, S);   // a small dash marks an undrawn character
      continue;
    }
    ctx.fillStyle = ink;
    for (let y = 0; y < 8; y++) for (let x = 0; x < 8; x++) if ((g[y] >> (7 - x)) & 1) ctx.fillRect(ox + x * S, oy + y * S, S, S);
  }
}

// type test: the same layout and widths as the game and the GB Studio export
export function drawText(canvas, slot, text) {
  const S = 3, LINE_H = 10;
  const lines = layout(slot, text, LINE_PX, 8);
  canvas.width = LINE_PX * S;
  canvas.height = Math.max(1, lines.length) * LINE_H * S;
  const ctx = canvas.getContext("2d");
  ctx.fillStyle = colour("--paper");
  ctx.fillRect(0, 0, canvas.width, canvas.height);
  ctx.fillStyle = colour("--ink");
  lines.forEach((line, k) => {
    let x = 0;
    for (const ch of line) {
      const { ink, width } = glyphFor(slot, ch);
      for (let y = 0; y < 8; y++)
        for (let dx = 0; dx < 8; dx++)
          if (ink[y][dx] && x + dx < LINE_PX) ctx.fillRect((x + dx) * S, (k * LINE_H + 1 + y) * S, S, S);
      x += width;
    }
  });
}

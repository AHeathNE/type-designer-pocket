import { Pocket, resumeAudio } from "./emulator.js";
import { storedSram, storeSram } from "./store.js";
import { Gamepads } from "./gamepad.js";
import { parseSave, NotASave, SAVE_SIZE } from "./save.js";
import { SAMPLE, download, newCard, fillCard } from "./fontcard.js";

const $ = (sel, root = document) => root.querySelector(sel);
const ROM_URL = "type-designer-pocket.gb";
const KEYS = {
  ArrowUp: "up", ArrowDown: "down", ArrowLeft: "left", ArrowRight: "right",
  KeyX: "a", KeyZ: "b", Enter: "start", ShiftLeft: "select", ShiftRight: "select", Backspace: "select",
};

let pocket = null;
const pads = new Gamepads();
let romBuffer = null;
let source = "game";          // where the fonts panel reads from: "game" or "file"
let fileSave = null;          // parsed save from a dropped .sav
const cardState = [];         // per slot: { name, text } the visitor typed

// ---- the game ----

async function startGame(sram) {
  const msg = $("#screen-msg");
  try {
    if (pocket) pocket.stop();
    romBuffer ||= await (await fetch(ROM_URL)).arrayBuffer();
    pocket = await Pocket.start($("#screen"), romBuffer, sram);
    pocket.onFrame = () => pads.poll(pocket);
    let timer = 0;
    pocket.onSramChange = (data) => {
      clearTimeout(timer);
      timer = setTimeout(() => {
        storeSram(data);
        if (source === "game") showFonts(data);
      }, 400);
    };
    msg.hidden = true;
    if (sram && source === "game") showFonts(sram);
  } catch (err) {
    msg.hidden = false;
    msg.textContent = `The game couldn't start: ${err.message}`;
  }
}

function bindControls() {
  const typing = (e) => /^(INPUT|TEXTAREA|SELECT)$/.test(e.target.tagName);
  // browsers only start sound after a key press or tap on the page
  for (const ev of ["keydown", "pointerdown"]) document.addEventListener(ev, resumeAudio, { capture: true });
  document.addEventListener("keydown", (e) => {
    if (typing(e) || !pocket || !(e.code in KEYS) || e.metaKey || e.ctrlKey || e.altKey) return;
    e.preventDefault();
    pocket.set(KEYS[e.code], true);
  });
  document.addEventListener("keyup", (e) => {
    if (pocket && e.code in KEYS) pocket.set(KEYS[e.code], false);
  });
  window.addEventListener("blur", () => pocket && pocket.releaseAll());
  for (const el of document.querySelectorAll("[data-btn]")) {
    const btn = el.dataset.btn;
    const down = (e) => { e.preventDefault(); el.setPointerCapture?.(e.pointerId); el.classList.add("pressed"); pocket?.set(btn, true); };
    const up = () => { el.classList.remove("pressed"); pocket?.set(btn, false); };
    el.addEventListener("pointerdown", down);
    el.addEventListener("pointerup", up);
    el.addEventListener("pointercancel", up);
    el.addEventListener("lostpointercapture", up);
  }

  $("#btn-download-sav").addEventListener("click", () => {
    if (pocket) download(new Blob([pocket.getSram()]), "type-designer-pocket.sav");
  });
  $("#file-load-sav").addEventListener("change", async (e) => {
    const file = e.target.files[0];
    e.target.value = "";
    if (!file) return;
    const data = new Uint8Array(await file.arrayBuffer());
    try {
      parseSave(data);
    } catch (err) {
      flash($("#play-msg"), err instanceof NotASave ? err.message : `Couldn't read ${file.name}.`);
      return;
    }
    if (!confirm("Load this save into the game? The fonts you have in the browser now will be replaced.")) return;
    const sram = new Uint8Array(SAVE_SIZE);
    sram.set(data.subarray(0, SAVE_SIZE));
    storeSram(sram);
    await startGame(sram);
    flash($("#play-msg"), `Loaded ${file.name}.`);
  });
}

function flash(el, text) {
  el.textContent = text;
  el.hidden = false;
  clearTimeout(el._t);
  el._t = setTimeout(() => (el.hidden = true), 5000);
}

// ---- fonts panel ----

function bindSource() {
  for (const r of document.querySelectorAll('input[name="source"]')) {
    r.addEventListener("change", () => {
      source = r.value;
      $("#drop").hidden = source !== "file";
      if (source === "game") showFonts(pocket ? pocket.getSram() : storedSram());
      else if (fileSave) renderSlots(fileSave);
      else renderSlots(null, "Choose or drop a .sav file from an emulator or a cartridge dump.");
    });
  }
  const drop = $("#drop");
  const take = async (file) => {
    if (!file) return;
    try {
      fileSave = parseSave(new Uint8Array(await file.arrayBuffer()));
      renderSlots(fileSave);
    } catch (err) {
      fileSave = null;
      renderSlots(null, err instanceof NotASave ? err.message : `Couldn't read ${file.name}.`);
    }
  };
  $("#file-open-sav").addEventListener("change", (e) => take(e.target.files[0]));
  drop.addEventListener("dragover", (e) => { e.preventDefault(); drop.classList.add("over"); });
  drop.addEventListener("dragleave", () => drop.classList.remove("over"));
  drop.addEventListener("drop", (e) => {
    e.preventDefault();
    drop.classList.remove("over");
    take(e.dataTransfer.files[0]);
  });
}

function showFonts(sram) {
  if (!sram) return renderSlots(null, "Play the game above and your fonts will show up here.");
  try {
    renderSlots(parseSave(sram));
  } catch (err) {
    renderSlots(null, err instanceof NotASave ? "Play the game above and your fonts will show up here." : err.message);
  }
}

function renderSlots(save, message = "") {
  const list = $("#slots");
  $("#fonts-msg").textContent = message;
  $("#fonts-msg").hidden = !message;
  if (!save) {
    list.replaceChildren();
    return;
  }
  save.slots.forEach((slot, i) => {
    const st = (cardState[i] ||= { name: "", text: SAMPLE });
    let card = list.children[i];
    if (!card) {
      card = newCard(st);
      list.append(card);
    }
    fillCard(card, slot, st, { title: `Font ${i + 1}`, note: i === save.active ? " · last opened" : "" });
  });
  while (list.children.length > save.slots.length) list.lastElementChild.remove();
}

// ---- go ----

// For debugging in the browser console (and the site's own checks): window.tdp.pocket is the running game.
window.tdp = { get pocket() { return pocket; }, parseSave };

bindControls();
bindSource();
showFonts(storedSram());
startGame(storedSram());

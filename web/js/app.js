// The website: the game (on-screen buttons, keyboard, game controllers, full screen), its save (in this
// browser, and in Chrome and Edge in a real .sav file on the computer), and the fonts with their exports.
import { Pocket, resumeAudio, audioRunning } from "./emulator.js";
import { storedSram, storeSram, SaveFile, canUseFiles } from "./store.js";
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
let romBuffer = null;
let file = null;              // the linked SaveFile, or null: saving in this browser only
let pending = null;           // the latest save not yet written, while the game is mid-save
let saveTimer = 0;
let source = "game";          // where the fonts panel reads from: "game" or "file"
let fileSave = null;          // parsed save from a dropped .sav
const cardState = [];         // per slot: { name, text } the visitor typed
const pads = new Gamepads(() => showPad());

// ---- the game ----

async function startGame(sram) {
  const msg = $("#screen-msg");
  try {
    if (pocket) pocket.stop();
    romBuffer ||= await (await fetch(ROM_URL)).arrayBuffer();
    pocket = await Pocket.start($("#screen"), romBuffer, sram);
    pocket.onFrame = () => pads.poll(pocket);
    pocket.onSramChange = (data) => {
      // the game writes its save in several pieces: wait until it has finished
      pending = data;
      clearTimeout(saveTimer);
      saveTimer = setTimeout(flush, 400);
    };
    msg.hidden = true;
    if (source === "game") showFonts(sram);
  } catch (err) {
    msg.hidden = false;
    msg.textContent = `The game couldn't start: ${err.message}`;
  }
}

async function flush() {
  clearTimeout(saveTimer);
  if (!pending) return;
  const data = pending;
  pending = null;
  storeSram(data);
  if (source === "game") showFonts(data);
  if (!file) return;
  try {
    await file.write(data);
    showSave(`Last saved ${new Date().toLocaleTimeString()}.`);
  } catch (err) {
    showSave(`Couldn't write ${file.name}: ${err.message}. Your fonts are still kept in this browser.`, true);
  }
}

const toSram = (bytes) => {
  const sram = new Uint8Array(SAVE_SIZE);
  sram.set(bytes.subarray(0, SAVE_SIZE));
  return sram;
};

// ---- the save ----

function showSave(extra = "", warn = false) {
  const status = $("#save-status");
  status.textContent = (file ? `Saving to ${file.name} on your computer.` : "Saving in this browser.") + (extra ? ` ${extra}` : "");
  status.classList.toggle("warn", warn);
  $("#btn-unlink").hidden = !file;
  $("#btn-reconnect").hidden = true;
}

// Start using a file the visitor has granted. An empty file gets the game in progress; a save is loaded and
// the game restarts with it.
async function linkFile(f, { load }) {
  const bytes = await f.read();
  if (bytes.length && load) {
    let save;
    try {
      save = parseSave(bytes);
    } catch (err) {
      showSave(err instanceof NotASave ? `${f.name}: ${err.message}` : `Couldn't read ${f.name}.`, true);
      return false;
    }
    file = f;
    const sram = toSram(bytes);
    storeSram(sram);
    await startGame(sram);
    showSave(save.slots.some((s) => !s.crcOk) ? "One of its fonts failed its checksum, so check it." : "Loaded it.");
  } else {
    file = f;
    pending = pocket ? pocket.getSram() : storedSram() || new Uint8Array(SAVE_SIZE);
    await flush();
    showSave("Wrote the game in progress to it.");
  }
  await f.remember();
  return true;
}

function bindSave() {
  // Chrome and Edge can keep a real file; elsewhere the save stays in the browser, with Load and Download
  for (const id of ["#btn-open-save", "#btn-new-save"]) $(id).hidden = !canUseFiles;
  $("#btn-load-sav").hidden = canUseFiles;
  $("#save-note").textContent = canUseFiles
    ? "Open a .sav (or a handheld's .srm) and the game writes to it every time it saves. The file works in other emulators and on flash carts too."
    : "This browser can't keep a save file on your computer (Chrome and Edge can). Your fonts stay in this browser; Download .sav keeps a copy, and Load a .sav plays one.";
  $("#btn-open-save").addEventListener("click", async () => {
    try {
      const f = await SaveFile.open();
      if (!(await f.permitted(true))) return showSave(`No permission to write ${f.name}.`, true);
      if (storedSram() && !confirm(`Load the fonts in ${f.name}? The game restarts with that save, in place of the one in this browser.`)) return;
      await linkFile(f, { load: true });
    } catch (err) {
      if (err.name !== "AbortError") showSave(`Couldn't open the file: ${err.message}`, true);
    }
  });
  $("#btn-new-save").addEventListener("click", async () => {
    try {
      await linkFile(await SaveFile.create(), { load: false });
    } catch (err) {
      if (err.name !== "AbortError") showSave(`Couldn't create the file: ${err.message}`, true);
    }
  });
  $("#btn-unlink").addEventListener("click", async () => {
    await flush();
    file = null;
    await SaveFile.forget();
    showSave("The file keeps the last save.");
  });
  $("#btn-download-sav").addEventListener("click", () => {
    if (pocket) download(new Blob([pocket.getSram()]), file ? file.name : "type-designer-pocket.sav");
  });
  $("#file-load-sav").addEventListener("change", async (e) => {
    const f = e.target.files[0];
    e.target.value = "";
    if (!f) return;
    const data = new Uint8Array(await f.arrayBuffer());
    try {
      parseSave(data);
    } catch (err) {
      showSave(err instanceof NotASave ? err.message : `Couldn't read ${f.name}.`, true);
      return;
    }
    if (!confirm("Load this save into the game? The fonts you have in the browser now will be replaced.")) return;
    const sram = toSram(data);
    storeSram(sram);
    await startGame(sram);
    showSave(`Loaded ${f.name}.`);
  });
  // don't lose the last save when the tab closes or hides
  document.addEventListener("visibilitychange", () => document.visibilityState === "hidden" && flush());
  window.addEventListener("pagehide", flush);
}

// A file linked on an earlier visit. The browser only lets the page write to it again after a click.
async function reconnectOrStart() {
  const f = canUseFiles ? await SaveFile.remembered() : null;
  if (!f) return startGame(storedSram());
  if (await f.permitted(false)) {
    if (await linkFile(f, { load: true })) return;
    return startGame(storedSram());
  }
  const msg = $("#screen-msg");
  msg.hidden = false;
  msg.replaceChildren();
  const again = Object.assign(document.createElement("button"), { className: "btn primary", textContent: `Use ${f.name}` });
  const skip = Object.assign(document.createElement("button"), { className: "btn", textContent: "Play from this browser" });
  msg.append(again, skip);
  $("#save-status").textContent = `Last time the game saved to ${f.name}. Reconnect it to keep saving there.`;
  const reconnect = $("#btn-reconnect");
  reconnect.textContent = `Reconnect ${f.name}`;
  reconnect.hidden = false;
  const go = async () => {
    if (!(await f.permitted(true))) return showSave(`No permission to write ${f.name}.`, true);
    if (!(await linkFile(f, { load: true }))) await startGame(storedSram());
  };
  again.onclick = reconnect.onclick = go;
  skip.onclick = async () => {
    await startGame(storedSram());
    showSave();
    reconnect.hidden = false;
  };
}

// ---- controls ----

function showPad() {
  const name = pads.name();
  $("#pad-status").textContent = name
    ? `Connected: ${name}.`
    : "No controller yet. Pair it with your computer, then press any button on it.";
}

function toggleFull() {
  if (document.fullscreenElement) document.exitFullscreen();
  else $(".screen-wrap").requestFullscreen?.();
}

function bindControls() {
  const typing = (e) => /^(INPUT|TEXTAREA|SELECT)$/.test(e.target.tagName);
  // browsers only start sound after a key press or tap on the page (a controller doesn't count)
  for (const ev of ["keydown", "pointerdown"]) document.addEventListener(ev, resumeAudio, { capture: true });
  document.addEventListener("keydown", (e) => {
    if (typing(e) || e.metaKey || e.ctrlKey || e.altKey) return;
    if (e.code === "KeyF") return toggleFull();
    if (!pocket || !(e.code in KEYS)) return;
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
  $("#swap-ab").checked = pads.swap;
  $("#swap-ab").addEventListener("change", (e) => pads.setSwap(e.target.checked));
  $("#btn-full").hidden = !document.fullscreenEnabled;   // iPhones only allow it for videos
  $("#btn-full").addEventListener("click", toggleFull);
  setInterval(() => ($("#sound-hint").hidden = audioRunning() || !pocket), 500);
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

// For checks in the browser console: window.tdp.pocket is the running game.
window.tdp = { get pocket() { return pocket; }, get file() { return file; }, parseSave, linkFile, flush, pads };

bindControls();
bindSave();
bindSource();
showSave();
showPad();
showFonts(storedSram());
reconnectOrStart();

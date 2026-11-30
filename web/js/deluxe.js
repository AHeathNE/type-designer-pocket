// The Type Designer Deluxe page: the NES game (two players on the keyboard or game controllers, full screen),
// its save (in this browser, apart from Type Designer Pocket's; download and load a .sav), and the fonts with
// their exports, in colour where they were drawn in colour.
import { Deluxe } from "./nes.js";
import { Gamepads } from "./gamepad.js";
import { parseSave, NotASave, SAVE_SIZE } from "./save.js";
import { SAMPLE, download, newCard, fillCard } from "./fontcard.js";

const $ = (sel, root = document) => root.querySelector(sel);
const ROM_URL = "type-designer-deluxe.nes";
const STORE_KEY = "tdd.sram";
// [player, button] for each key
const KEYS = {
  ArrowUp: [1, "up"], ArrowDown: [1, "down"], ArrowLeft: [1, "left"], ArrowRight: [1, "right"],
  KeyX: [1, "a"], KeyZ: [1, "b"], Enter: [1, "start"], ShiftLeft: [1, "select"], ShiftRight: [1, "select"],
  KeyW: [2, "up"], KeyS: [2, "down"], KeyA: [2, "left"], KeyD: [2, "right"],
  KeyE: [2, "a"], KeyQ: [2, "b"], Digit2: [2, "start"], Digit1: [2, "select"],
};
const PAD_BUTTONS = ["up", "down", "left", "right", "a", "b", "start", "select"];

let game = null;
let romBuffer = null;
let audioCtx = null;
const cardState = [];
const pads = new Gamepads(() => showPads());
const padDown = [{}, {}];   // what each controller last held, so only changes are sent

// ---- the save, in this browser ----

function storedSram() {
  try {
    const b64 = localStorage.getItem(STORE_KEY);
    return b64 ? Uint8Array.from(atob(b64), (c) => c.charCodeAt(0)) : null;
  } catch {
    return null;
  }
}

function storeSram(data) {
  try {
    let s = "";
    for (const b of data) s += String.fromCharCode(b);
    localStorage.setItem(STORE_KEY, btoa(s));
  } catch {
    /* private window or storage blocked: the game still runs, it just won't be remembered */
  }
}

function showSave(extra = "", warn = false) {
  const status = $("#save-status");
  status.textContent = "Saving in this browser." + (extra ? ` ${extra}` : "");
  status.classList.toggle("warn", warn);
}

// ---- the game ----

function audio() {
  audioCtx ||= new (window.AudioContext || window.webkitAudioContext)();
  return audioCtx;
}

function resumeAudio() {
  if (audioCtx && audioCtx.state !== "running") audioCtx.resume();
}

async function startGame(sram) {
  const msg = $("#screen-msg");
  try {
    if (game) game.stop();
    romBuffer ||= await (await fetch(ROM_URL)).arrayBuffer();
    game = new Deluxe(romBuffer, { sram, canvas: $("#screen"), audio: audio() });
    game.onFrame = pollPads;
    game.onSramChange = (data) => {
      storeSram(data);
      showFonts(data);
      showSave(`Last saved ${new Date().toLocaleTimeString()}.`);
    };
    msg.hidden = true;
    showFonts(sram);
  } catch (err) {
    msg.hidden = false;
    msg.textContent = `The game couldn't start: ${err.message}`;
  }
}

const toSram = (bytes) => {
  const sram = new Uint8Array(SAVE_SIZE);
  sram.set(bytes.subarray(0, SAVE_SIZE));
  return sram;
};

function bindSave() {
  $("#btn-download-sav").addEventListener("click", () => {
    if (game) download(new Blob([game.getSram()]), "type-designer-deluxe.sav");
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
  const keep = () => game && storeSram(game.getSram());
  document.addEventListener("visibilitychange", () => document.visibilityState === "hidden" && keep());
  window.addEventListener("pagehide", keep);
}

// ---- controls ----

// the first controller is player 1, the second player 2
function pollPads() {
  const states = pads.states();
  for (const p of [0, 1]) {
    const now = states[p] || {};
    for (const b of PAD_BUTTONS) {
      const down = !!now[b];
      if (down !== !!padDown[p][b]) {
        padDown[p][b] = down;
        game.set(p + 1, b, down);
      }
    }
  }
}

function showPads() {
  const names = pads.names();
  $("#pad-status").textContent = names.length
    ? names.slice(0, 2).map((n, i) => `Player ${i + 1}: ${n}.`).join(" ")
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
    if (!game || !(e.code in KEYS)) return;
    e.preventDefault();
    game.set(...KEYS[e.code], true);
  });
  document.addEventListener("keyup", (e) => {
    if (game && e.code in KEYS) game.set(...KEYS[e.code], false);
  });
  window.addEventListener("blur", () => game && game.releaseAll());
  $("#swap-ab").checked = pads.swap;
  $("#swap-ab").addEventListener("change", (e) => pads.setSwap(e.target.checked));
  $("#btn-full").hidden = !document.fullscreenEnabled;
  $("#btn-full").addEventListener("click", toggleFull);
  setInterval(() => ($("#sound-hint").hidden = !game || (audioCtx && audioCtx.state === "running")), 500);
}

// ---- fonts ----

function showFonts(sram) {
  const msg = $("#fonts-msg"), list = $("#slots");
  let save = null;
  try {
    save = sram && parseSave(sram);
  } catch (err) {
    if (!(err instanceof NotASave)) msg.textContent = err.message;
  }
  msg.hidden = !!save;
  if (!save) {
    msg.textContent ||= "Play the game above and your fonts will show up here.";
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
}

// ---- go ----

// For checks in the browser console: window.tdd.game is the running game.
window.tdd = { get game() { return game; }, parseSave, pads };

bindControls();
bindSave();
showSave();
showPads();
startGame(storedSram());

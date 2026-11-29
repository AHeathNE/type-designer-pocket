// The page a SHARE (QR) code opens (f/#DIGITS): keep each part on this device until the font is whole, then
// show it with the usual exports. Phones' camera apps open every scan as a fresh page load, often in a new
// tab, so the parts wait in localStorage.
import { readPart, joinParts, decodeFont, ShareError } from "./share.js";
import { SAMPLE, newCard, fillCard } from "./fontcard.js";

const $ = (sel) => document.querySelector(sel);
const STORE = "tdp.share";
const KEEP_MS = 7 * 24 * 3600 * 1000;   // forget unfinished fonts after a week

function load() {
  try {
    return JSON.parse(localStorage.getItem(STORE)) || {};
  } catch {
    return {};
  }
}

function save(all) {
  try {
    localStorage.setItem(STORE, JSON.stringify(all));
  } catch {
    /* storage blocked: this page still shows what it has, but can't wait for the other codes */
  }
}

/** Add the code in the URL (if any); return the id of the font it belongs to, or of the latest one. */
function take(all) {
  const digits = location.hash.replace(/^#/, "");
  const now = Date.now();
  for (const id of Object.keys(all)) if (now - all[id].at > KEEP_MS) delete all[id];
  if (!digits) return Object.keys(all).sort((a, b) => all[b].at - all[a].at)[0];
  const part = readPart(digits);   // throws ShareError on a bad link
  const id = part.crc.toString(16).padStart(4, "0");
  const entry = (all[id] ||= { count: part.count, parts: {}, at: now });
  entry.parts[part.index] = digits;
  entry.at = now;
  save(all);
  history.replaceState(null, "", location.pathname);   // the digits are saved; a reload shouldn't repeat them
  return id;
}

function show(all, id) {
  const entry = all[id];
  const status = $("#share-status");
  $("#parts").replaceChildren();
  $("#share-next").hidden = true;
  if (!entry) {
    status.textContent = "No codes yet. On the Game Boy, open SHARE (QR) from the character map's menu and scan the first code.";
    return;
  }
  const have = Object.keys(entry.parts).length;
  const list = $("#parts");
  list.replaceChildren();
  for (let i = 0; i < entry.count; i++) {
    const li = document.createElement("li");
    const got = i in entry.parts;
    li.textContent = `${i + 1}`;
    li.className = got ? "got" : "";
    li.title = got ? `Code ${i + 1}: received` : `Code ${i + 1}: still to scan`;
    list.append(li);
  }
  if (have < entry.count) {
    status.textContent = `Got ${have} of ${entry.count} codes.`;
    $("#share-next").hidden = false;
    return;
  }
  $("#share-next").hidden = true;
  const parts = Array.from({ length: entry.count }, (_, i) => readPart(entry.parts[i]));
  const slot = decodeFont(joinParts(parts), parts[0].crc);
  status.textContent = `Got all ${entry.count} code${entry.count > 1 ? "s" : ""}.`;
  const state = { name: "", text: SAMPLE };
  const card = newCard(state);
  fillCard(card, slot, state, { title: "Shared font" });
  $("#slots").replaceChildren(card);
  $("#font").hidden = false;
}

function fail(err) {
  const msg = $("#share-msg");
  msg.hidden = false;
  msg.textContent = err instanceof ShareError ? err.message : `Something went wrong: ${err.message}`;
}

let all = {};
let id;

// On load, and when a scan lands in a tab that already has this page open (only the #fragment changes).
function run() {
  all = load();
  $("#share-msg").hidden = true;
  try {
    id = take(all);
    show(all, id);
  } catch (err) {
    fail(err);
    if (err instanceof ShareError && id && all[id] && Object.keys(all[id].parts).length === all[id].count) {
      delete all[id];   // a whole font that doesn't decode: drop it so the visitor can scan again
      save(all);
    }
  }
}

window.addEventListener("hashchange", run);
$("#btn-again").addEventListener("click", () => {
  delete all[id];
  save(all);
  $("#font").hidden = true;
  $("#slots").replaceChildren();
  run();
});
run();

// For checks in the browser console and the site's tests.
window.tdpShare = { get all() { return all; }, readPart, joinParts, decodeFont };

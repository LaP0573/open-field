// open-field: the install page's live list of packs, as pure logic. What is on the unit (the door's list and the
// SHA-256 of each file) is held against the listing (catalog.mjs) and the page's own base.pack, a row a pack; the
// owner's ticks become a plan of files to send and packs to take off. No browser object and no Node API in this file:
// validate-packs-live.mjs runs the same code as the page.
//
// The rules the page keeps (the plan of the packs list, decided before it was built):
// 1. A tick means "on the unit after the change". What is on the unit comes ticked, and unticking it marks it to come
//    off. A listed pack that is not on the unit comes unticked, and ticking it adds it.
// 2. An update has its own button and is made only when that is pressed.
// 3. The base and what it needs travel together: when the page brings a new base, every listed pack on the unit moves
//    to the listing's file in the same change, ticked and locked ("comes with the new base"). A pack the listing does
//    not know is kept as it is.
// 4. The base cannot be unticked.
// 5. A pack another needs is ticked with it, and stays ticked while the other does.
// 6. At most the door's most pack files after the change (hello's tail; 32, the loader N1's, when it says none), and a
//    name the loader would not take is never offered.
// 7. The plan: the removals, then the files to send with base.pack last (the unit moves it last as well).
// 8. A pack file the owner picked on the computer (catalog.mjs's checkPickedFile) goes on as it is, under its pack's own
//    name. It takes the place of the unit's file of that name, or of a file whose own header names the same pack, or of a
//    listed pack of that name; the same file already on the unit is not sent again. The listed packs it needs are ticked
//    with it (rule 5), and a pack it needs that nothing brings is a problem. A picked file brings no files for a folder.
// 9. A listed pack's files for its own folders (its entry's `files`, catalog.mjs) go with it: every listed pack on the
//    unit after the change sends each of its files that is missing there or different (hash 02 of its path; the same
//    SHA-256 and size is not sent). They go before the pack files, base.pack last, in the same change and its record.
// 10. A pack on the unit whose file is missing or different says so on its row, and the plan sends it, as a repair: no
//    tick is needed.
// 11. A door that cannot place a file (hello 05 not 84 bytes) while a pack with files comes or is updated: when the
//    page's own base is one whose door places them (PLACE_BASE or later), it comes in the same change, ticked and locked
//    as rule 3 does, and the pack's files are named to go on right after the restart, in a change the page then offers
//    at once. When the page has no newer base, or none whose door places files, it is a problem, said on the pack's row
//    too: a pack with files never goes on without them, and is never offered as if they would follow.
// 12. Taking a pack off never takes its files off: they stay in its folder.
// 13. A pack with a new name (its entry's `formerly`, docs/catalog.md): the file of its old name on the unit (the one
//    whose header names the old pack; with no header read, whose fingerprint is known as it; with neither, named
//    `<formerly>.pack`) is shown as that old name, and while the new pack is on the unit after the change it comes off,
//    before the new file goes on, in the same change: the two never run together, and it is not offered to keep then.
//    A file of the old pack picked on the computer while the new one is on the unit after the change is a problem.
// 14. The door takes so many files and so many removals in one change (hello's maxWaiting and maxRemovals, 32 when it
//    says none; 32 up to base 63, 128 from CAPS_BASE). A plan over them is never refused: it goes in two goes or more.
//    When the removals do not all fit, the first go takes removals only, up to maxRemovals (an old name rule 13 takes off
//    before the others), and no base and no pack file: it never needs more room than the unit holds now. Otherwise it
//    takes them all, base.pack whenever it comes, then the pack files with their own folder files, at most maxWaiting
//    files counting the folder files: rule 3's moves first, then the files picked on the computer (their bytes live only
//    in this page), then the rest in the list's order. A pack never goes apart from its folder files, nor before a pack
//    it needs, nor before its old name comes off; the pack files after the first go are never more than the loader's
//    most. What does not fit is the rest, `plan.next`: shown on the rows and in the bar as going on right after the
//    restart, kept in the change's record by its ids (pending until a later go's record takes its place), ticked again
//    once the page has read the unit after the restart, and sent by itself (the unit asks for T1 again); a rest that
//    does not fit either makes a rest of its own, go after go. The goes are counted with the first go's caps from hello,
//    then the page's own base's caps when it comes in a go (128 from CAPS_BASE, 32 before), else the unit's same caps.
//    The rest is no problem; rule 6 still counts the packs after every go.

import { checkName, N1_LOADER, pathWords } from "./door.mjs";
import { fileName, withNeeds, neededBy, entryForFile, filesOf, changesSince } from "./catalog.mjs";

export const MOST_PACKS = N1_LOADER.packsMost;     // the most pack files when the door does not say (the loader N1's 32)
export const MOST_WAITING = 32;                    // rule 14: the most files of one change when the door does not say (hello's byte 56)
export const MOST_REMOVALS = 32;                   // rule 14: the most removals of one change when the door does not say (hello's byte 60)
export const BASE = "base.pack";
// The first base whose door places files in a pack's folder: the release that brings the door's build 9 (rule 11).
// Change it with that release if it is another.
export const PLACE_BASE = 52;
// Rule 14: the first base whose door takes 128 files and 128 removals in one change (32 before it). Change it with that
// release if it is another.
export const CAPS_BASE = 64;
export function baseCaps(base) {
  const n = base && Number.isInteger(base.version) && base.version >= CAPS_BASE ? 128 : 32;
  return { maxWaiting: n, maxRemovals: n };
}
export const STATE = Object.freeze({ on: "on", update: "update", different: "different", absent: "absent", notListed: "not listed", leftOut: "left out" });
export const ACTION = Object.freeze({ keep: "keep", add: "add", update: "update", remove: "remove", none: "none", picked: "picked" });

const key = (name) => String(name).toLowerCase();

// The unit's files from the door: the list of user/pk and the hashes read, as { name, size, sha256 (or null), isPack, sizeUnknown, nameCut, hashError }.
export function unitFiles(list, hashes = []) {
  const byName = new Map(hashes.map((h) => [h.name, h]));
  return ((list && list.entries) || []).map((e) => {
    const h = byName.get(e.name);
    return { name: e.name, size: e.sizeUnknown ? null : e.size, sha256: h && h.sha256 ? h.sha256.toLowerCase() : null, isPack: !!e.isPack && !e.nameCut, sizeUnknown: !!e.sizeUnknown, nameCut: !!e.nameCut, hashError: h && h.error ? h.error : null,
      // the file's own header, from a door of build 5 or later (protocol section 14): null when not asked or not read
      headerVersion: e.headerRead ? e.version : null, headerName: e.headerRead ? e.packName : null, headerOsId: e.headerRead ? e.osId : null };
  });
}

// The paths under user/pf/ the page reads with hash 02 when it connects (rule 10): the files of each listed pack whose
// file is on the unit. listing: readListing's; files: unitFiles's.
export function pathsToRead(listing, files) {
  const on = new Set((files || []).map((f) => key(f.name)));
  const out = [];
  for (const entry of listing ? listing.offered.values() : []) if (on.has(key(fileName(entry)))) for (const f of filesOf(entry)) out.push(f.to);
  return out;
}

// A listed pack's files as the unit has them: [{ path, to, sha256, bytes, state }], state "on" (the same size, and the
// same SHA-256 when it was read, at its path), "missing", "different", or "unknown" (not read: the door cannot, or it
// couldn't). placed: the door's answers ({ path, size, sha256 } or { path, missing } or { path, error }): the page reads
// the size alone (sizePlaced, sha256 null) when it reads the unit, and the whole SHA-256 before it sends the file.
function filesState(entry, placed) {
  const byPath = new Map((placed || []).map((h) => [key(h.path), h]));
  return filesOf(entry).map((f) => {
    const h = byPath.get(key(f.to));
    let state = "unknown";
    if (h && h.missing) state = "missing";
    else if (h && !h.error && h.sha256) state = h.sha256.toLowerCase() === f.sha256 && h.size === f.bytes ? "on" : "different";
    else if (h && !h.error && Number.isInteger(h.size)) state = h.size === f.bytes ? "on" : "different";
    const checked = !!(h && !h.error && h.sha256);       // "on" by its SHA-256, not by its size alone
    return { path: f.path, to: f.to, sha256: f.sha256, bytes: f.bytes, state, checked };
  });
}

// The rows: { base, listed: [...], others: [...], canPlace }. Each row: { key, kind, name, entry, unit, state, unitVersion, offerVersion }; a
// listed row also its `files` (filesState's); an other row its knownId and knownStatus, and with rule 13 the listed pack
// whose old name it is (`formerOf`, its id) and that old name (`formerId`), else null.
// listing: catalog.mjs's readListing() for the page's firmware. base: the page's own base.pack { sha256, size, version, release }.
// unit: { hello: { baseVersion, release, canPlace }, files: unitFiles(...), placed: hashPlaced's answers }. known: catalog.mjs's knownVersions() (with the page's own records added).
export function readRows({ listing, base, unit, known = new Map() }) {
  const files = new Map((unit.files || []).map((f) => [key(f.name), f]));
  const used = new Set();
  // a file whose own header names another firmware than the unit's: the loader leaves it out (the review of base 25, S-4)
  const unitOs = unit.hello && unit.hello.osId !== undefined && unit.hello.osId !== null ? unit.hello.osId : null;
  const otherFirmware = (f) => !!f && unitOs !== null && f.headerOsId !== null && f.headerOsId !== undefined && f.headerOsId !== unitOs;
  // the base: its version is the unit's own word (hello), its file the page's own
  const baseFile = files.get(BASE) ?? null;
  if (baseFile) used.add(BASE);
  let baseState = STATE.absent;
  if (baseFile) {
    if (base && baseFile.sha256 && baseFile.sha256 === base.sha256) baseState = STATE.on;
    else if (base && unit.hello && base.version > unit.hello.baseVersion) baseState = STATE.update;
    else baseState = STATE.different;
  }
  const baseRow = { key: BASE, kind: "base", name: baseFile ? baseFile.name : BASE, entry: listing ? listing.base : null, unit: baseFile, state: baseState,
    unitVersion: unit.hello ? unit.hello.baseVersion : null, unitRelease: unit.hello ? unit.hello.release : null, offerVersion: base ? base.version : null, offerRelease: base ? base.release : null };
  // the listed packs, in the listing's order (its categories)
  const listed = [];
  for (const category of listing ? listing.categories : []) {
    for (const entry of category.entries) {
      const k = key(fileName(entry));
      const f = files.get(k) ?? null;
      if (f) used.add(k);
      let state = STATE.absent, unitVersion = null;
      if (f) {
        const knownAs = f.sha256 ? known.get(f.sha256) : null;
        if (knownAs && knownAs.id === entry.id) unitVersion = knownAs.version;
        // a file the page does not know by its fingerprint: the version its own header says, when it says the same pack
        else if (f.headerVersion !== null && f.headerVersion !== undefined && f.headerName === entry.id && !otherFirmware(f)) unitVersion = f.headerVersion;
        if (f.sha256 && f.sha256 === entry.sha256 && f.size === entry.bytes) { state = STATE.on; unitVersion = entry.version; }
        else if (unitVersion !== null && unitVersion < entry.version) state = STATE.update;
        else state = STATE.different;
      }
      listed.push({ key: k, kind: "listed", name: f ? f.name : fileName(entry), entry, category: category.key, unit: f, state, unitVersion, offerVersion: entry.version,
        nameProblem: checkName(fileName(entry)), otherFirmware: otherFirmware(f), files: filesState(entry, unit.placed) });
    }
  }
  // rule 13: the listed packs with a new name, by their former id in small letters (formerFor). A file is the old pack
  // by the pack its own header names, as rule 8 reads it; with no header read, by the pack its SHA-256 is known as;
  // and with neither, by its file's name alone.
  const formerOf = (f, knownAs) => {
    if (!f.isPack) return null;
    if (f.headerName) return formerFor(listing, f.headerName);
    if (knownAs) return formerFor(listing, knownAs.id);
    return key(f.name).endsWith(".pack") ? formerFor(listing, f.name.slice(0, -5)) : null;
  };
  // what is on the unit and not in the listing: the examples, a retired pack, the old name of a listed one, a friend's
  // pack, a test build. knownStatus: the status of the entry its fingerprint names (knownVersions'), null when the
  // page knows it by its own records alone.
  const others = [];
  for (const f of unit.files || []) {
    const k = key(f.name);
    if (used.has(k)) continue;
    const knownAs = f.sha256 ? known.get(f.sha256) : null;
    const knownStatus = knownAs ? (knownAs.status ?? null) : null;
    const renamed = formerOf(f, knownAs);
    others.push({ key: k, kind: "other", name: f.name, entry: null, unit: f, state: f.isPack ? STATE.notListed : STATE.leftOut,
      unitVersion: knownAs ? knownAs.version : (f.headerVersion ?? null), knownId: knownAs ? knownAs.id : null, knownStatus, otherFirmware: otherFirmware(f),
      formerOf: renamed ? renamed.id : null, formerId: renamed ? renamed.formerly : null });
  }
  // rule 6's count: the most pack files the unit's door says its loader takes
  const said = (field, none) => (unit.hello && Number.isInteger(unit.hello[field]) && unit.hello[field] > 0 ? unit.hello[field] : none);
  const most = said("packsMost", MOST_PACKS);
  // rule 14: what the door takes in one change; rules 9 to 11: whether it places files of packs' folders (hello 05's 84 bytes)
  return { base: baseRow, listed, others, packsMost: most, maxWaiting: said("maxWaiting", MOST_WAITING), maxRemovals: said("maxRemovals", MOST_REMOVALS),
    canPlace: !!(unit.hello && unit.hello.canPlace) };
}

// The line for a unit whose loader has less room than the one the page offers: its door says generation 1, or its base
// is older than 40 and so says nothing of its loader (N2 came out with base 42 and the page installs them together: such
// a unit is on N1), and the page's loader manifest is of generation 2 (it carries reserve.pack_room). null otherwise.
// hello: door.mjs's parseHello. manifest: the page's loader.json (or the version asked for beside it).
export function roomWords(hello, manifest) {
  const f = roomFacts(hello, manifest);
  return f && "This unit's loader has a room of " + f.mb + " MB for " + f.files + " pack files. Install again for " + f.offerMb + " MB and " + f.offerFiles + ".";
}

// The first base whose door says its loader (hello 04's tail).
export const LOADER_SAYING_BASE = 40;

// The numbers behind roomWords: { mb, files, offerMb, offerFiles }, or null when roomWords gives no line.
function roomFacts(hello, manifest) {
  const room = pageRoom(manifest);
  if (!hello || !room) return null;
  let generation, bytes, files;
  if (hello.loaderSaid === true) ({ loaderGeneration: generation, packRoom: bytes, packsMost: files } = hello);
  else if (Number.isInteger(hello.baseVersion) && hello.baseVersion < LOADER_SAYING_BASE)
    ({ loaderGeneration: generation, packRoom: bytes, packsMost: files } = N1_LOADER);   // a base older than 40: N1
  else return null;
  if (generation !== 1 || (room.bytes <= bytes && room.files <= files)) return null;
  const mb = (n) => Math.round(n / 1048576);
  return { mb: mb(bytes), files, offerMb: mb(room.bytes), offerFiles: room.files };
}

// The page's loader manifest's room for packs (reserve.pack_room, the loader N2 and later), or null.
function pageRoom(manifest) {
  const room = manifest && manifest.reserve ? manifest.reserve.pack_room : null;
  return room && Number.isFinite(room.bytes) && Number.isInteger(room.files) ? room : null;
}

// Whether the page leads with the new loader (the moment "loader", before a base update: the install puts the page's
// base.pack on with the firmware file): exactly when roomWords has a line.
export function loaderOffered(hello, manifest) {
  return roomFacts(hello, manifest) !== null;
}

// The moment "loader"'s line, from the same numbers as roomWords; null when the loader is not offered.
export function loaderLine(hello, manifest) {
  const f = roomFacts(hello, manifest);
  return f && "Install again to get it: room for " + f.offerFiles + " pack files and " + f.offerMb + " MB, and the new base with it. Your pack files stay where they are.";
}

// Rule 13: the listed entry that has the pack `name` as its old name (its `formerly`, any capitals), or null.
export function formerFor(listing, name) {
  for (const entry of listing ? listing.offered.values() : []) {
    if (typeof entry.formerly === "string" && entry.formerly && key(entry.formerly) === key(name)) return entry;
  }
  return null;
}

// The ticks as the page starts: every file on the unit ticked, no update asked.
export function initialChoices(rows) {
  const ticked = new Set();
  for (const r of rows.listed) if (r.unit) ticked.add(r.key);
  for (const r of rows.others) if (r.state === STATE.notListed) ticked.add(r.key);
  return { ticked, updates: new Set() };
}

// Whether a row's update button is offered: an update out, or a file that is not the listing's (the listing's file in its place).
export function updateOffered(row) {
  if (row.kind === "base") return row.state === STATE.update;
  return row.kind === "listed" && (row.state === STATE.update || row.state === STATE.different);
}

// Rule 8: each picked file matched to the row whose place it takes, in three rounds: the unit's file of its name; else a
// file on the unit whose own header names the same pack (one put on in disk mode under another name), any capitals; else
// a listed pack of its name that is not on the unit. { taken: Map row key -> picked, fresh: [picked] }.
function placePicked(rows, picked) {
  const all = [...rows.listed, ...rows.others].filter((r) => r.state !== STATE.leftOut);
  const onUnit = all.filter((r) => r.unit), notOn = all.filter((r) => !r.unit);
  const rounds = [
    [onUnit, (r, p) => r.key === key(p.file)],
    [onUnit, (r, p) => !!r.unit.headerName && key(r.unit.headerName) === key(p.name)],
    [notOn, (r, p) => r.key === key(p.file)],
  ];
  const taken = new Map();
  let rest = picked;
  for (const [among, fits] of rounds) {
    const left = [];
    for (const p of rest) {
      const r = among.find((x) => !taken.has(x.key) && fits(x, p));
      if (r) taken.set(r.key, p); else left.push(p);
    }
    rest = left;
  }
  return { taken, fresh: rest };
}

// The rules applied to the owner's choices: { view: Map key -> { ticked, locked, why, action, picked }, plan, problems, counts, baseComes, placed }.
// A view's `picked` is true where a picked file takes the row's place (its action then "picked", or "keep" when it is the same file).
// plan = { send: [{ key, name, id, version, kind: "add" | "update" | "picked" | "base", entry, bytes, sha256 }], remove: [names] }, base.pack last.
// picked: the files picked on the computer, each checkPickedFile's answer with its bytes as `data`. placed: Map picked ->
// { replaces (the unit's file it takes the place of, or null), same (that file is already this one, so nothing is sent) }.
// plan.place = [{ key, to, path, id, entry, bytes, sha256, replaces, repair }]: the files of packs' folders to send (rules 9
// and 10); plan.later = [{ id, files: [paths] }]: those that go on right after the restart (rule 11). baseFor: the ids
// whose files bring the page's base (rule 11). stuck = [{ id, files: [paths] }]: the files no base can place in this
// change, each a problem (rule 11). Rule 14: send, remove and place are the first go; plan.next = { send, remove, place,
// ids, counts: { added, updated, removed, files } } the rest, right after the restart (empty lists when it all fits), and
// a view of a row in the rest has `next` true. counts are those of the whole change, both goes.
export function resolve(rows, choices, listing, base, picked = []) {
  const first = resolveWith(rows, choices, listing, base, picked, false);
  // rule 11: a pack with files comes while the door can't place them: the page's own base comes too, as rule 3 brings it,
  // when its door places them
  if (first.filesNeedBase && !first.baseComes && updateOffered(rows.base) && basePlaces(base)) return resolveWith(rows, choices, listing, base, picked, true);
  return first;
}

// Whether the page's own base is one whose door places files in a pack's folder (rule 11).
export function basePlaces(base) {
  return !!base && Number.isInteger(base.version) && base.version >= PLACE_BASE;
}

function resolveWith(rows, choices, listing, base, picked, forceBase) {
  const view = new Map();
  const problems = [];
  const baseComes = updateOffered(rows.base) && (choices.updates.has(BASE) || forceBase);
  picked = picked.filter((p) => {
    if (key(p.file) !== BASE) return true;
    problems.push("The base only comes with this page, so " + p.file + " from your computer can't go on.");
    return false;
  });
  const { taken, fresh } = placePicked(rows, picked);
  const pickedNames = new Set(picked.map((p) => key(p.name)));
  // a listed pack not on the unit that a picked file already is (one found on the unit by its header): never added beside it
  const pickedIsIt = (r) => !r.unit && !taken.has(r.key) && pickedNames.has(key(r.entry.id));
  const same = (r) => !!(r.unit && r.unit.sha256 && r.unit.sha256 === taken.get(r.key).sha256);
  // rule 3: a new base brings every listed pack on the unit to the listing's file
  const forced = new Set();
  if (baseComes) for (const r of rows.listed) if (r.unit) forced.add(r.key);
  // the ids the owner ticked (rule 1), the forced ones, and what they need (rule 5)
  const blocked = new Map();
  for (const r of rows.listed) {
    if (r.nameProblem) { blocked.set(r.key, "its name won't do on your OP-1"); continue; }
    const missing = (r.entry.needs ?? []).filter((n) => n !== "base" && !listing.offered.has(n));
    if (missing.length) blocked.set(r.key, "it needs " + missing.join(", ") + ", which the listing doesn't offer");
  }
  const own = rows.listed.filter((r) => !blocked.has(r.key) && !taken.has(r.key) && !pickedIsIt(r) && (choices.ticked.has(r.key) || forced.has(r.key))).map((r) => r.entry.id);
  // rule 8: what a picked file needs from the listing comes with it, unless a picked file is that pack
  const pickedNeeds = picked.flatMap((p) => (p.needs ?? []).filter((n) => n !== "base" && !pickedNames.has(key(n)) && listing.offered.has(n)));
  const wanted = withNeeds(listing, [...own, ...pickedNeeds]).ids;
  const pickedTaken = (r) => (same(r) ? { ticked: true, locked: true, picked: true, why: "the file you picked is this very one", action: ACTION.keep }
    : { ticked: true, locked: true, picked: true, why: "a file you picked on your computer takes its place", action: ACTION.picked });
  for (const r of rows.listed) {
    const id = r.entry.id;
    if (taken.has(r.key)) { view.set(r.key, pickedTaken(r)); continue; }
    if (pickedIsIt(r)) { view.set(r.key, { ticked: false, locked: true, why: "a file you picked is this pack, under another name on your OP-1", action: ACTION.none }); continue; }
    if (blocked.has(r.key) && !r.unit) { view.set(r.key, { ticked: false, locked: true, why: blocked.get(r.key), action: ACTION.none }); continue; }
    const ticked = wanted.has(id) || (blocked.has(r.key) && choices.ticked.has(r.key));
    const needers = [...neededBy(listing, own, id), ...picked.filter((p) => (p.needs ?? []).includes(id)).map((p) => p.name)];
    let locked = false, why = "";
    if (forced.has(r.key)) { locked = true; why = r.state === STATE.on ? "already the one that goes with the new base" : "comes with the new base"; }
    else if (needers.length && ticked) { locked = true; why = needers.join(", ") + " needs it"; }
    let action;
    if (r.unit) action = !ticked ? ACTION.remove : (forced.has(r.key) && r.state !== STATE.on) || (choices.updates.has(r.key) && updateOffered(r)) ? ACTION.update : ACTION.keep;
    else action = ticked ? ACTION.add : ACTION.none;
    view.set(r.key, { ticked, locked, why, action });
  }
  // rule 13: whether the listed pack `id` is on the unit after the change (kept, added, updated, or a picked file of it)
  const comesOn = (id) => pickedNames.has(key(id)) || rows.listed.some((r) => r.entry.id === id && (view.get(r.key).picked || [ACTION.keep, ACTION.add, ACTION.update].includes(view.get(r.key).action)));
  for (const r of rows.others) {
    if (r.state === STATE.leftOut) { view.set(r.key, { ticked: true, locked: true, why: "the loader doesn't take its name, so your OP-1 leaves it out", action: ACTION.keep }); continue; }
    if (taken.has(r.key)) { view.set(r.key, pickedTaken(r)); continue; }
    if (r.formerOf && comesOn(r.formerOf)) { view.set(r.key, { ticked: false, locked: true, why: r.formerOf + " takes its place: it's the pack's new name", action: ACTION.remove }); continue; }
    const ticked = choices.ticked.has(r.key);
    view.set(r.key, { ticked, locked: false, why: "", action: ticked ? ACTION.keep : ACTION.remove });
  }
  // rule 13: a file picked on the computer that is a pack's old name never goes on beside the new one: a problem
  for (const p of picked) {
    const renamed = formerFor(listing, p.name);
    if (renamed && comesOn(renamed.id)) problems.push("The file " + p.file + " you picked is " + p.name + ", the old name of " + renamed.id + ", and the two can't run together. Leave it out, or untick " + renamed.id + ".");
  }
  // rules 9 to 12: the files of each listed pack on the unit after the change (a row a picked file takes brings none, a
  // pack coming off leaves its files where they are)
  const place = [];
  let later = [], stuck = [];
  let filesNeedBase = false;
  for (const r of rows.listed) {
    const v = view.get(r.key);
    if (!r.files || !r.files.length || v.picked || ![ACTION.keep, ACTION.add, ACTION.update].includes(v.action)) continue;
    const coming = v.action !== ACTION.keep;
    // a pack that stays: its files known missing or different (a door that can read them); one that comes: each not known
    // the same by its SHA-256 (one found by its size alone goes on the list, and the change reads its SHA-256 before it
    // sends it: the same file is not sent again)
    const need = r.files.filter((f) => (f.state !== "on" || (coming && f.checked === false)) && (coming || rows.canPlace));
    if (!need.length) continue;
    if (rows.canPlace) {
      for (const f of need) place.push({ key: key(f.to), to: f.to, path: f.path, id: r.entry.id, entry: r.entry, bytes: f.bytes, sha256: f.sha256, replaces: f.state === "different", repair: !coming });
    } else {
      filesNeedBase = true;
      later.push({ id: r.entry.id, files: need.map((f) => f.to) });
    }
  }
  // rule 11: no base in this change whose door places them (none comes, or the page's own can't either): a problem, and
  // nothing named to follow
  if (filesNeedBase && !(baseComes && basePlaces(base))) {
    for (const l of later) problems.push(l.id + " has files for its folder that the open-field on your OP-1 can't put there, and this page has no newer open-field that can. Untick " + l.id + ".");
    stuck = later;
    later = [];
  }
  const baseFor = forceBase ? later.map((l) => l.id) : [];
  view.set(BASE, { ticked: true, locked: true, why: baseFor.length ? "the files of " + baseFor.join(", ") + " need it" : "every pack runs on it", action: baseComes ? ACTION.update : ACTION.keep });
  // the plan
  const send = [], remove = [], placed = new Map(), pickedOf = new Map();
  // a picked file keeps the unit's own name for the file it takes the place of, as an update does
  const sendPicked = (p, r) => {
    const replaces = r && r.unit ? r.unit.name : null;
    placed.set(p, { replaces, same: !!r && same(r) });
    if (r && same(r)) return;
    const s = { key: key(replaces ?? p.file), name: replaces ?? p.file, id: p.name, version: p.version, kind: ACTION.picked, entry: null, bytes: p.size, sha256: p.sha256, from: r && r.unit ? r.unitVersion : null, replaces, data: p.data };
    pickedOf.set(s, p);
    send.push(s);
  };
  for (const r of rows.listed) {
    const v = view.get(r.key);
    if (v.action === ACTION.remove) remove.push(r.unit.name);
    // an update keeps the unit's own name for the file, whatever its capitals, so that it takes the old file's place
    if (v.action === ACTION.add || v.action === ACTION.update) {
      send.push({ key: r.key, name: r.unit ? r.unit.name : fileName(r.entry), id: r.entry.id, version: r.entry.version, kind: v.action, entry: r.entry, bytes: r.entry.bytes, sha256: r.entry.sha256, from: r.unitVersion });
    }
    if (taken.has(r.key)) sendPicked(taken.get(r.key), r);
  }
  for (const r of rows.others) {
    if (view.get(r.key).action === ACTION.remove) remove.push(r.unit.name);
    if (taken.has(r.key)) sendPicked(taken.get(r.key), r);
  }
  for (const p of fresh) sendPicked(p, null);
  // rule 8: every pack a picked file needs runs after the change. What runs then, by pack name: each file on the unit that
  // stays and the loader takes (by its header's name, else its listing id, else its file's name), each listed pack added,
  // and each picked file (a row a picked file takes counts as the picked pack, not as the file it replaces).
  const runs = new Set(picked.map((p) => key(p.name)));
  for (const r of [...rows.listed, ...rows.others]) {
    const v = view.get(r.key);
    if (v.picked || r.state === STATE.leftOut || (r.otherFirmware && v.action !== ACTION.update)) continue;
    if (r.unit ? v.action === ACTION.remove : v.action !== ACTION.add) continue;
    runs.add(key((r.unit && v.action !== ACTION.update && r.unit.headerName) || (r.entry ? r.entry.id : r.name.replace(/\.pack$/i, ""))));
  }
  for (const p of picked) {
    for (const n of p.needs ?? []) {
      if (n !== "base" && !runs.has(key(n))) problems.push(p.name + " needs the pack " + n + ", which isn't on your OP-1, in the list or among the files you picked.");
    }
  }
  if (baseComes) send.push({ key: BASE, name: BASE, id: "base", version: base.version, kind: "base", entry: null, bytes: base.size, sha256: base.sha256, from: rows.base.unitVersion });
  // rule 6: the pack files after the change
  const onUnit = [rows.base, ...rows.listed, ...rows.others].filter((r) => r.unit && r.unit.isPack).map((r) => r.unit.name.toLowerCase());
  const after = new Set(onUnit.filter((n) => !remove.some((x) => x.toLowerCase() === n)));
  for (const s of send) after.add(s.name.toLowerCase());
  const most = rows.packsMost ?? MOST_PACKS;
  if (after.size > most) problems.push("That would leave " + after.size + " packs on your OP-1, and it loads " + most + " at most. Untick a few.");
  const isNew = (s) => s.kind === ACTION.add || (s.kind === ACTION.picked && !s.replaces);
  const counts = {
    added: send.filter(isNew).length,
    updated: send.filter((s) => !isNew(s)).length,
    removed: remove.length,
    files: place.length,
    later: later.reduce((n, l) => n + l.files.length, 0),
    bytes: send.reduce((n, s) => n + (s.bytes || 0), 0) + place.reduce((n, f) => n + (f.bytes || 0), 0),
    packsAfter: after.size,
  };
  // rule 14: the change in the goes the door takes; rule 13's old names, each tied to the pack that takes its place
  const tied = new Map();
  for (const r of rows.others) {
    const v = view.get(r.key);
    if (r.formerOf && v.action === ACTION.remove && v.locked && !v.picked) tied.set(key(r.formerOf), [...(tied.get(key(r.formerOf)) ?? []), r.unit.name]);
  }
  const goes = splitGoes({ rows, listing, send, remove, place, forced, tied, pickedOf, most });
  for (const s of goes.next.send) {
    if (view.has(s.key)) view.get(s.key).next = true;
    if (pickedOf.has(s)) placed.get(pickedOf.get(s)).next = true;
  }
  for (const n of goes.next.remove) if (view.has(key(n))) view.get(key(n)).next = true;
  for (const p of goes.next.place) { const r = rows.listed.find((x) => x.entry.id === p.id); if (r) view.get(r.key).next = true; }
  return { view, plan: { send: goes.first.send, remove: goes.first.remove, place: goes.first.place, later, next: goes.next }, problems, counts, baseComes, placed, baseFor, filesNeedBase, stuck,
    goes: countGoes(rows, goes.first, goes.next, base) };
}

// Rule 14: { first: { send, remove, place }, next: { send, remove, place, ids, counts } }, each list in the plan's own
// order (base.pack last). Removals that do not all fit make a first go of removals alone, the base and every file in the
// rest. Otherwise a group is a pack file with its own folder files, or a listed pack's repairs alone; it goes in the
// first go only whole, after the packs it needs that come in the same change, and after its old name's removal.
function splitGoes({ rows, listing, send, remove, place, forced, tied, pickedOf, most }) {
  const maxWaiting = rows.maxWaiting ?? MOST_WAITING, maxRemovals = rows.maxRemovals ?? MOST_REMOVALS;
  // the removals: rule 13's old names first (their new pack waits for them), then the others
  const tiedNames = new Set([...tied.values()].flat().map(key));
  const byTie = [...remove.filter((n) => tiedNames.has(key(n))), ...remove.filter((n) => !tiedNames.has(key(n)))];
  const removeFirst = new Set(byTie.slice(0, maxRemovals).map(key));
  const removalsOnly = remove.length > maxRemovals;
  // the groups: rule 3's moves, then the picked files, then the listed packs' other files and repairs in the list's order
  const groups = [];
  const needsOf = (s) => (s.entry ? s.entry.needs ?? [] : (pickedOf.get(s) || {}).needs ?? []).filter((n) => n !== "base").map(key);
  for (const r of rows.listed) {
    const s = send.find((x) => x.key === r.key && (x.kind === ACTION.add || x.kind === ACTION.update));
    const own = place.filter((p) => p.id === r.entry.id);
    if (s) groups.push({ id: key(s.id), send: [s], place: own.filter((p) => !p.repair), needs: needsOf(s), tier: s.kind === ACTION.update && forced.has(r.key) ? 1 : 3 });
    const repairs = own.filter((p) => p.repair);
    if (repairs.length) groups.push({ id: null, send: [], place: repairs, needs: [], tier: 3 });
  }
  for (const s of send) if (s.kind === ACTION.picked) groups.push({ id: key(s.id), send: [s], place: [], needs: needsOf(s), tier: 2 });
  const ranked = groups.map((g, i) => ({ g, i })).sort((a, b) => a.g.tier - b.g.tier || a.i - b.i).map((x) => x.g);
  // a pack another needs goes before it, wherever its rank
  const byId = new Map(ranked.filter((g) => g.id).map((g) => [g.id, g]));
  const order = [], seen = new Set();
  const visit = (g) => { if (seen.has(g)) return; seen.add(g); for (const n of g.needs) if (byId.has(n)) visit(byId.get(n)); order.push(g); };
  for (const g of ranked) visit(g);
  // the first go: the base whenever it comes, then each group that fits, the packs after it never above the loader's most;
  // or the removals alone
  const base = removalsOnly ? null : send.find((s) => s.kind === "base");
  let files = base ? 1 : 0;
  const packs = new Set([rows.base, ...rows.listed, ...rows.others].filter((r) => r.unit && r.unit.isPack).map((r) => key(r.unit.name)).filter((n) => !removeFirst.has(n)));
  if (base) packs.add(key(base.name));
  const taken = new Set(), takenIds = new Set();
  const fits = (g) => {
    if ((tied.get(g.id) ?? []).some((n) => !removeFirst.has(key(n)))) return false;
    if (g.needs.some((n) => byId.has(n) && !takenIds.has(n))) return false;
    if (files + g.send.length + g.place.length > maxWaiting) return false;
    const grow = new Set(g.send.map((s) => key(s.name)).filter((n) => !packs.has(n))).size;
    return !grow || packs.size + grow <= most;
  };
  const take = (g) => { taken.add(g); if (g.id) takenIds.add(g.id); files += g.send.length + g.place.length; for (const s of g.send) packs.add(key(s.name)); };
  if (!removalsOnly) for (const g of order) if (fits(g)) take(g);
  // nothing fits at all (a door that says fewer files than one pack has): the first group goes, for the door to refuse
  if (!taken.size && !base && !removeFirst.size && order.length) take(order[0]);
  const sendFirst = new Set([...taken].flatMap((g) => g.send)), placeFirst = new Set([...taken].flatMap((g) => g.place));
  const baseFirst = (s) => s.kind === "base" && !removalsOnly;
  const first = { send: send.filter((s) => baseFirst(s) || sendFirst.has(s)), remove: remove.filter((n) => removeFirst.has(key(n))), place: place.filter((p) => placeFirst.has(p)) };
  const rest = { send: send.filter((s) => !baseFirst(s) && !sendFirst.has(s)), remove: remove.filter((n) => !removeFirst.has(key(n))), place: place.filter((p) => !placeFirst.has(p)) };
  const ids = [...new Set([...rest.send.map((s) => s.id), ...rest.place.map((p) => p.id), ...rest.remove])];
  const isNew = (s) => s.kind === ACTION.add || (s.kind === ACTION.picked && !s.replaces);
  rest.ids = ids;
  rest.counts = { added: rest.send.filter(isNew).length, updated: rest.send.filter((s) => !isNew(s)).length, removed: rest.remove.length, files: rest.place.length };
  return { first, next: rest };
}

// Rule 14: how many goes the whole change takes. The first as split; after it the caps of the door then on the unit: the
// page's own base's once it has come in a go (baseCaps), else the unit's own; a go of removals alone while they don't all
// fit, else the removals left, the base if it waits and the files up to the caps. A count for the words: a pack whose
// folder files don't fit what is left of a go can make one more.
function countGoes(rows, first, rest, base) {
  if (!nextWaits(rest)) return 1;
  let caps = first.send.some((s) => s.kind === "base") ? baseCaps(base) : { maxWaiting: rows.maxWaiting ?? MOST_WAITING, maxRemovals: rows.maxRemovals ?? MOST_REMOVALS };
  let baseWaits = rest.send.some((s) => s.kind === "base");
  let files = rest.send.length + rest.place.length - (baseWaits ? 1 : 0), off = rest.remove.length, goes = 1;
  while (files > 0 || off > 0 || baseWaits) {
    goes++;
    if (off > caps.maxRemovals) { off -= caps.maxRemovals; continue; }
    off = 0;
    const room = caps.maxWaiting - (baseWaits ? 1 : 0);
    files -= Math.min(files, Math.max(0, room));
    if (baseWaits) { baseWaits = false; caps = baseCaps(base); }
  }
  return goes;
}

// Rule 14: "two goes", "three goes", "12 goes".
export function goesName(n) {
  const words = ["one go", "two goes", "three goes", "four goes", "five goes", "six goes", "seven goes", "eight goes", "nine goes", "ten goes"];
  return n >= 1 && n <= 10 ? words[n - 1] : n + " goes";
}

// Rule 14: whether a plan's rest (plan.next, or a record's next) holds anything.
export function nextWaits(next) {
  if (!next || typeof next !== "object") return false;
  return ["send", "remove", "place", "add", "update", "picked", "repair"].some((k) => Array.isArray(next[k]) && next[k].length > 0);
}

// Rule 14: the rest as the change's record keeps it, by ids: { add: [ids], update: [ids, "base" for the page's base],
// picked: [pack names], remove: [file names], repair: [ids] }, or null when it all goes in one.
export function nextRecord(resolved) {
  const n = resolved && resolved.plan && resolved.plan.next;
  if (!nextWaits(n)) return null;
  const ids = (kind) => n.send.filter((s) => s.kind === kind).map((s) => s.id);
  const sentIds = new Set(n.send.map((s) => s.id));
  return { add: ids(ACTION.add), update: [...ids(ACTION.update), ...(n.send.some((s) => s.kind === "base") ? ["base"] : [])], picked: ids(ACTION.picked), remove: n.remove.slice(),
    repair: [...new Set(n.place.filter((p) => p.repair && !sentIds.has(p.id)).map((p) => p.id))] };
}

// Rule 14: the ticks after the restart, the unit read again: as the page starts (initialChoices), with the rest of the
// record ticked again (its adds ticked, its updates asked, the base's too, its removals unticked). A repair needs no tick
// (rule 10), and a picked file comes from the page's own memory.
export function nextChoices(rows, next) {
  const c = initialChoices(rows);
  if (!next) return c;
  const rowOf = (id) => rows.listed.find((r) => r.entry.id === id);
  for (const id of Array.isArray(next.add) ? next.add : []) { const r = rowOf(id); if (r) c.ticked.add(r.key); }
  for (const id of Array.isArray(next.update) ? next.update : []) {
    if (id === "base") { c.updates.add(BASE); continue; }
    const r = rowOf(id);
    if (r) { c.ticked.add(r.key); c.updates.add(r.key); }
  }
  for (const n of Array.isArray(next.remove) ? next.remove : []) c.ticked.delete(key(n));
  return c;
}

// Rule 14: the whole change, both goes, as one plan { send, remove, place } (the room after it, for one).
export function wholePlan(plan) {
  const n = (plan && plan.next) || {};
  return Object.assign({}, plan, { send: [...plan.send, ...(n.send || [])], remove: [...plan.remove, ...(n.remove || [])], place: [...(plan.place || []), ...(n.place || [])] });
}

// Rule 14: the line under a row whose part of the change goes in a later go, or "".
export function nextWords(row, resolved) {
  const v = row && resolved ? resolved.view.get(row.key) : null;
  if (!v || !v.next) return "";
  const when = (resolved.goes ?? 2) > 2 ? " in a later go, right after a restart" : " in a second go, right after the restart";
  if (v.action === ACTION.remove) return "comes off" + when;
  if (v.action === ACTION.add) return "goes on" + when;
  if (v.action === ACTION.update) return "its update goes on" + when;
  if (v.action === ACTION.picked) return "your file goes on" + when;
  return "its files go on" + when;
}

// Rule 14: the words before a change that goes in two goes or more, or "" for one go.
export function goesWords(rows, resolved) {
  const plan = resolved && resolved.plan;
  if (!plan || !nextWaits(plan.next)) return "";
  const n = plan.next, goes = Math.max(2, resolved.goes ?? 2);
  const part = (files, off, withBase) => {
    const f = withBase ? files - 1 : files;
    const bits = [];
    if (withBase) bits.push("the base");
    if (f) bits.push(f + (f === 1 ? " file" : " files"));
    if (off) bits.push(off + (off === 1 ? " pack taken off" : " packs taken off"));
    return bits.length > 1 ? bits.slice(0, -1).join(", ") + " and " + bits[bits.length - 1] : bits[0];
  };
  const rest = part(n.send.length + n.place.length, n.remove.length, n.send.some((s) => s.kind === "base"));
  return "Your OP-1 takes " + rows.maxWaiting + " files and " + rows.maxRemovals + " removals in one change, so this goes in " + goesName(goes) + ": " +
    part(plan.send.length + plan.place.length, plan.remove.length, plan.send.some((s) => s.kind === "base")) + " now, then " +
    (goes === 2 ? rest + " right after it restarts" : rest + " over the next " + goesName(goes - 1) + ", each right after a restart") + ". It asks for T1 each time.";
}

// Rule 14: the words of a later go, sent by itself after the restart: go is its number (the record before it said
// go - 1), and resolved its own plan, whose goes count on from it.
export function restGoWords(go, resolved) {
  const done = Math.max(1, go - 1), total = done + Math.max(1, (resolved && resolved.goes) || 1);
  return (done === 1 ? "The first go is on your OP-1." : "The first " + goesName(done).replace(/ goes?$/, "") + " goes are on your OP-1.") +
    (total === done + 1 ? " Now the rest" : " Now go " + (done + 1) + " of " + total) + ": nothing changes until you press T1 on your OP-1 again.";
}

// Whether a plan changes anything: files to send, packs to take off, or files of packs' folders to place.
export function planWaits(resolved) {
  return !!resolved && !!(resolved.plan.send.length || resolved.plan.remove.length || (resolved.plan.place || []).length);
}

// The line under a listed pack's tile about its files for its folder (rules 10 to 12), or "".
export function filesWords(row, resolved) {
  if (!row || !row.files || !row.files.length || !resolved) return "";
  const v = resolved.view.get(row.key);
  const names = (list) => { const n = list.map((f) => f.to.split("/").pop()); return n.length === 1 ? n[0] : n.slice(0, -1).join(", ") + " and " + n[n.length - 1]; };
  if (v && v.action === ACTION.remove) {
    const on = row.files.filter((f) => f.state === "on" || f.state === "different");
    return on.length ? names(on) + (on.length === 1 ? " stays" : " stay") + " on your OP-1, in its folder" : "";
  }
  const later = (resolved.plan.later || []).find((l) => l.id === row.entry.id);
  if (later) return names(later.files.map((to) => ({ to }))) + (later.files.length === 1 ? " goes" : " go") + " on right after the restart, once the new base is on";
  // rule 11: no base in this change can place them
  const stuck = (resolved.stuck || []).find((l) => l.id === row.entry.id);
  if (stuck) return names(stuck.files.map((to) => ({ to }))) + " can't go in its folder yet: neither the open-field on your OP-1 nor this page's can put " + (stuck.files.length === 1 ? "it" : "them") + " there";
  const mine = (resolved.plan.place || []).filter((p) => p.id === row.entry.id && p.repair);
  const missing = mine.filter((p) => !p.replaces), other = mine.filter((p) => p.replaces);
  const parts = [];
  if (missing.length) parts.push(names(missing) + (missing.length === 1 ? " isn't" : " aren't") + " on your OP-1");
  if (other.length) parts.push(names(other) + " on your OP-1 " + (other.length === 1 ? "isn't" : "aren't") + " the list's");
  return parts.length ? parts.join(", and ") + ": your next send puts " + (mine.length === 1 ? "it" : "them") + " there" : "";
}

// The changes waiting, as short lines for the bar: [{ sign: "+" | "↑" | "−", text }].
export function changeLines(rows, resolved) {
  const out = [];
  const name = (s) => s.replace(/\.pack$/i, "");
  const after = ", right after the restart";
  const sends = (list, tail) => {
    for (const s of list) {
      if (s.kind === "add") out.push({ sign: "+", text: s.id + tail });
      else if (s.kind === ACTION.picked) out.push({ sign: s.replaces ? "↑" : "+", text: s.id + " (your file)" + tail });
      else if (s.kind === "base") out.push({ sign: "↑", text: "base " + (s.from ?? "?") + " → " + s.version + tail });
      else out.push({ sign: "↑", text: s.id + (s.from !== null && s.from !== undefined ? " " + s.from + " → " + s.version : " → v" + s.version) + tail });
    }
  };
  const removals = (list, sentList, tail) => {
    const sent = new Set(sentList.map((s) => s.name.toLowerCase()));
    for (const r of list) if (!sent.has(r.toLowerCase())) out.push({ sign: "−", text: name(r) + tail });
  };
  sends(resolved.plan.send, "");
  // rules 9 to 11: each file of a pack's folder with its folder, and those that go on after the restart
  for (const p of resolved.plan.place || []) out.push({ sign: p.replaces ? "↑" : "+", text: pathWords(p.to) });
  for (const l of resolved.plan.later || []) for (const to of l.files) out.push({ sign: "+", text: pathWords(to) + after });
  removals(resolved.plan.remove, resolved.plan.send, "");
  // rule 14: the rest, in a second go right after the restart
  const n = resolved.plan.next;
  if (nextWaits(n)) {
    sends(n.send, after);
    for (const p of n.place) out.push({ sign: p.replaces ? "↑" : "+", text: pathWords(p.to) + after });
    removals(n.remove, n.send, after);
  }
  return out;
}

// About how long a change takes over USB, in whole seconds: the files at about 250 kB a second, their check on the unit,
// the asking, and a second for each file of a pack's folder (its hash 02 before it goes).
export function secondsFor(bytes, files = 0) { return Math.max(3, Math.round(bytes / 250000 + bytes / 2000000 + 2 + files)); }

// The short words of a row's state, for its tile.
export function stateWords(row, v) {
  if (v && v.action === ACTION.remove) return "coming off";
  if (v && v.action === ACTION.picked) return "your file goes in its place";
  if (row.otherFirmware) return "made for another OS version, so your OP-1 leaves it out";
  switch (row.state) {
    case STATE.on: return "on your OP-1";
    case STATE.update: return (row.unitVersion !== null ? "v" + row.unitVersion + " on your OP-1 · " : "") + "v" + row.offerVersion + " is out";
    case STATE.different:
      // the owner's ask (2026-11-20): when a change is offered, say plainly which version is on the unit and which the list has
      if (row.unitVersion === null || row.unitVersion === undefined) return "a different file on your OP-1 · the list has v" + row.offerVersion;
      if (row.unitVersion < row.offerVersion) return "v" + row.unitVersion + " on your OP-1 · v" + row.offerVersion + " is out";
      if (row.unitVersion > row.offerVersion) return "v" + row.unitVersion + " on your OP-1 · the list has an older v" + row.offerVersion;
      return "v" + row.unitVersion + " on your OP-1, not the list's file";
    case STATE.absent: return "not on it";
    case STATE.notListed: return "on your OP-1, not in the list";
    case STATE.leftOut: return "left out at the start";
    default: return "";
  }
}

// What an other row's file is, for its line among the files also on the unit: a name the loader leaves out; the old
// name of a listed pack (rule 13); a pack whose entry is retired, no longer in the listing; a file it does not know.
// Any other file it knows keeps the words it had before rule 13 (an example's).
export function otherWords(row) {
  if (row.state === STATE.leftOut) return "left out at the start";
  if (row.formerOf) return row.formerId + ", the old name of " + row.formerOf;
  if (!row.knownId) return "not in the listing";
  if (row.knownStatus === "retired") return row.knownId + ", no longer in the listing";
  return row.knownId + ", an example for pack authors";
}

// Where an other row's file comes from, beside otherWords: for the old name of a listed pack, that the new one takes
// its place (it comes off with it), or that it will while it stays; one the owner takes off himself, as any other.
export function otherSource(row, v) {
  if (row.state === STATE.leftOut) return "take it off in disk mode";
  if (row.formerOf && v && v.action === ACTION.remove && v.locked) return row.formerOf + " takes its place";
  if (row.formerOf && !(v && v.action === ACTION.remove)) return "comes off when " + row.formerOf + " goes on";
  return "source unknown to this page";
}

// The colour of a row's dot, by the four knobs: blue on the unit, ochre an update, grey not on it, red coming off.
export function stateColour(row, v) {
  if (v && v.action === ACTION.remove) return "red";
  if (row.state === STATE.update || (v && v.action === ACTION.picked)) return "ochre";
  if (row.state === STATE.absent || row.state === STATE.leftOut || row.otherFirmware) return "grey";
  return "blue";
}

// The base's words for the header: its release on the unit and the page's.
export function baseWords(rows) {
  const b = rows.base;
  if (b.state === STATE.on) return "open-field " + (b.unitRelease || "?") + " on your OP-1";
  if (b.state === STATE.update) return "open-field " + (b.unitRelease || "?") + " on your OP-1 · " + b.offerRelease + " is out";
  if (b.state === STATE.different) return "open-field " + (b.unitRelease || "?") + " on your OP-1, a base this page didn't bring" + (b.offerRelease ? " (this page has " + b.offerRelease + ")" : "");
  return "no base.pack on your OP-1";
}

// What's new: the rows with an update out for a unit whose version is known, the base first, then the listed packs in
// their order: [{ key, kind: "base" | "listed", id, from, to, fromWords, toWords, changes }]. A listed row is one whose
// update is offered and whose version on the unit is a number below the listing's. notes: Map row key -> that row's
// clean notes (catalog.mjs's changesOf or downloadChanges), absent where they are not known; changes are those after
// the unit's version up to the one offered (catalog.mjs's changesSince).
export function newsRows(rows, notes = new Map()) {
  const out = [];
  const one = (r, kind, id, fromWords, toWords) => ({ key: r.key, kind, id, from: r.unitVersion, to: r.offerVersion, fromWords, toWords,
    changes: changesSince(notes.get(r.key) || [], r.unitVersion, r.offerVersion) });
  const b = rows && rows.base;
  if (b && b.state === STATE.update) out.push(one(b, "base", "open-field", b.unitRelease || "?", b.offerRelease));
  for (const r of (rows && rows.listed) || []) {
    if (!updateOffered(r) || typeof r.unitVersion !== "number" || typeof r.offerVersion !== "number" || !(r.unitVersion < r.offerVersion)) continue;
    out.push(one(r, "listed", r.entry.id, "v" + r.unitVersion, "v" + r.offerVersion));
  }
  return out;
}

// The words of what's new's head line: "open-field and 4 packs have updates out", "1 pack has an update out"; "" for none.
export function newsWords(news) {
  const list = news || [];
  const base = list.some((n) => n.kind === "base"), packs = list.filter((n) => n.kind !== "base").length;
  const packWords = packs + (packs === 1 ? " pack" : " packs");
  if (base && packs) return "open-field and " + packWords + " have updates out";
  if (base) return "open-field has an update out";
  if (packs) return packWords + (packs === 1 ? " has an update out" : " have updates out");
  return "";
}

export { entryForFile };

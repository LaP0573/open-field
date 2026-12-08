// Checks packs-live.mjs, the logic of the install page's live list of packs, with no unit:
//
//   node open-field/validate-packs-live.mjs
//
// The unit's files are given as the door gives them (name, size, SHA-256, whether the loader takes the name), with the
// sizes and SHA-256 of real pack files: the page's own base.pack beside this file, read from its header, and our
// packs as the listing names them (the set of OS 1.7.3's first release, and a later set of the same four). Held here:
// every state a row can have; the eight rules (a tick is "on the unit after the change"; an update only when its
// button is pressed; a new base brings every listed pack on the unit to the listing's file, ticked and locked; the base
// never comes off; a pack another needs is ticked with it; 32 packs at most and no name the loader would not take; the
// plan's order, removals first and base.pack last; the way back for one pack is to untick it), and rule 8, the pack
// files picked on the computer with the + tile. Exit 0 when every check passes.
import { readFileSync } from "node:fs";
import { createHash } from "node:crypto";
import { fileURLToPath } from "node:url";
import { dirname, join } from "node:path";
import { readListing, knownVersions } from "./catalog.mjs";
import * as P from "./packs-live.mjs";

const here = dirname(fileURLToPath(import.meta.url));
let passed = 0, failed = 0;
function check(what, ok, more = "") {
  if (ok) passed++;
  else { failed++; console.log("FAIL  " + what + (more ? "  " + more : "")); }
}

// ---------- the page's own base.pack, as the page holds it: base-pack.json and the file it names, its header read ----------

const named = JSON.parse(readFileSync(join(here, "base-pack.json"), "utf8"));
const baseBytes = new Uint8Array(readFileSync(join(here, named.file)));
const view = new DataView(baseBytes.buffer, baseBytes.byteOffset, baseBytes.byteLength);
const magic = String.fromCharCode(...baseBytes.subarray(0, 8));
const packName = String.fromCharCode(...baseBytes.subarray(40, 56)).replace(/\0+$/, "");
const headerVersion = view.getUint32(72, true);
check("the page's base.pack is the file base-pack.json names", baseBytes.length === named.bytes && createHash("sha256").update(baseBytes).digest("hex") === named.sha256);
check("its header: a pack file named base, of the version base-pack.json says", magic === "OP1FPACK" && packName === "base" && headerVersion === named.version, magic + " " + packName + " " + headerVersion);
const OS = "1.7.3";

// ---------- two listings: the first release's set, and a later one of the same four ----------

const REPO = "https://github.com/LaP0573/open-field-packs";
const FIRST = "c7953464dffe065211ee8960f5ab12541fd5e89f", LATER = "0123456789abcdef0123456789abcdef01234567";
const N1 = {
  base: { sha256: "5c9a5ead757e4bc7d21b592a4bb2fe59edc7758d7f9749d462e5b059f43b59d3", bytes: 107492, version: 17, release: "0.3" },
  "8 tracks": { sha256: "dffc324f1cb0a45fd42592418678904686f5cb240f4b135f4804d43f6cd8bf2f", bytes: 99484, version: 7 },
  "fx train": { sha256: "58d07f9f5c69ba25e50b59b4920961da5a861e931dbf9a2e621775e49b5f68f8", bytes: 426794, version: 10 },
  lfo: { sha256: "22f7eafa2f002100ddb5d733a47b2de58b664e5cb2565090c11b72e6871e3363", bytes: 375422, version: 8 },
  sidechain: { sha256: "505570137195cff863a7b794ec35c70b59ad239528ba93c46095cfa16cf689be", bytes: 104062, version: 7 },
  wink: { sha256: "35ff760bd94daf67f20f960d8c3304d3bf533b07c094d6530c942f9df05b5085", bytes: 2130, version: 1 },
  yoyo: { sha256: "e0b949f11b525a880582617c00c6491e3703dd3d9ce1444fafb47fa4aee7ef54", bytes: 4381, version: 1 },
  list: { sha256: "39e1aa2190c646a214d0f95e28de3214372051826104707d7f9555fc24b626d7", bytes: 7281, version: 1 },
};
const R2 = {
  base: { sha256: "06af62738e87d40c539297b24a56f2ff2c77275308698e9885d2f5a1a67dce83", bytes: 120278, version: 21, release: "0.6" },
  "8 tracks": { sha256: "9ba0a800b3cf3a67beb987e538e0ded123fc3259ebe352fe9c28854320f8c03e", bytes: 104352, version: 8 },
  "fx train": { sha256: "de8d669c6200fe97b16c7f6ef8b9092bdc0ad5486c6a6e8c7d780ce0eefa6d68", bytes: 482342, version: 11 },
  lfo: { sha256: "d2215f995b523baa89a771eae030ec50a583fa61361b1393dd20b32be050d664", bytes: 430062, version: 9 },
  sidechain: { sha256: "9c5d031d1da64a85e3adca74ea2c74159e964657186fbb69787a395eb195b02f", bytes: 106150, version: 8 },
};
const CATS = { tape: "tape", effects: "effects", synths: "synths", drums: "drums", modulation: "modulation", sequencing: "sequencing", mixer: "mixer", looks: "screens and looks", tools: "tools", examples: "examples", library: "library" };
const FEATURES = [["8 tracks", "tape"], ["fx train", "effects"], ["lfo", "modulation"], ["sidechain", "mixer"]];

function listingOf(set, commit, extra = [], earlier = null) {
  const packs = [{ id: "base", author: "open-field", status: "bundled", categories: ["library"], description: "the base", path: "builder/base.pack", sha256: set.base.sha256, bytes: set.base.bytes, version: set.base.version, firmware: OS, places: 14, needs: [], folders: [] }];
  for (const [id, cat] of FEATURES) {
    const e = { id, author: "open-field", status: "listed", categories: [cat], description: id, repository: REPO, commit, path: id + ".pack", sha256: set[id].sha256, bytes: set[id].bytes, version: set[id].version, firmware: OS, places: 1, needs: ["base"], folders: [] };
    if (earlier && earlier[id]) e.earlier = earlier[id];
    packs.push(e);
  }
  for (const id of ["wink", "yoyo", "list"]) packs.push({ id, author: "open-field", status: "reserved", categories: ["examples"], description: id, path: id + ".pack", sha256: N1[id].sha256, bytes: N1[id].bytes, version: 1, firmware: OS, places: 0, needs: [], folders: [] });
  return { about: "", categories: CATS, packs: packs.concat(extra) };
}
const unitFile = (name, set, id) => ({ name, size: set[id].bytes, sha256: set[id].sha256, isPack: true, sizeUnknown: false, nameCut: false });
const n1Unit = () => [unitFile("8 tracks.pack", N1, "8 tracks"), unitFile("base.pack", N1, "base"), unitFile("fx train.pack", N1, "fx train"), unitFile("lfo.pack", N1, "lfo"),
  unitFile("list.pack", N1, "list"), unitFile("sidechain.pack", N1, "sidechain"), unitFile("wink.pack", N1, "wink"), unitFile("yoyo.pack", N1, "yoyo")];
const pageBase = (set) => ({ sha256: set.base.sha256, size: set.base.bytes, version: set.base.version, release: set.base.release });
function rowsFor(data, files, hello, base, extraKnown = []) {
  const listing = readListing(data, OS);
  const known = knownVersions(data, OS);
  for (const [sha, v] of extraKnown) known.set(sha, v);
  return { listing, rows: P.readRows({ listing, base, unit: { hello, files }, known }) };
}
const row = (rows, key) => [rows.base, ...rows.listed, ...rows.others].find((r) => r.key === key);

// ---------- 1. a unit with the first release's set, against its own listing: everything on, nothing to do ----------

{
  const { listing, rows } = rowsFor(listingOf(N1, FIRST), n1Unit(), { baseVersion: 17, release: "0.3" }, pageBase(N1));
  check("the base on the unit is the page's own: on", rows.base.state === P.STATE.on);
  check("the four listed packs: on your OP-1, at their listed versions", rows.listed.length === 4 && rows.listed.every((r) => r.state === P.STATE.on && r.unitVersion === r.offerVersion));
  check("the examples are not offered: shown as on the unit and not in the list", rows.others.map((r) => r.key).sort().join(",") === "list.pack,wink.pack,yoyo.pack" && rows.others.every((r) => r.state === P.STATE.notListed && r.knownId));
  check("the examples are never offered to add", !rows.listed.some((r) => ["wink", "yoyo", "list"].includes(r.entry.id)) && !listing.offered.has("wink"));
  const choices = P.initialChoices(rows);
  check("rule 1: what is on the unit comes ticked", [...choices.ticked].sort().join(",") === "8 tracks.pack,fx train.pack,lfo.pack,list.pack,sidechain.pack,wink.pack,yoyo.pack");
  const r = P.resolve(rows, choices, listing, pageBase(N1));
  check("nothing to change at the start", r.plan.send.length === 0 && r.plan.remove.length === 0 && r.problems.length === 0 && r.counts.packsAfter === 8);
  check("no update offered where none is out", !P.updateOffered(rows.base) && rows.listed.every((x) => !P.updateOffered(x)));
  // rule 1 and the way back for one pack: untick it
  choices.ticked.delete("wink.pack");
  choices.ticked.delete("lfo.pack");
  const r2 = P.resolve(rows, choices, listing, pageBase(N1));
  check("rule 1: unticking marks for removal (wink, lfo)", r2.plan.remove.join(",") === "lfo.pack,wink.pack" && r2.plan.send.length === 0);
  check("a row coming off: its words and its dot", P.stateWords(row(rows, "wink.pack"), r2.view.get("wink.pack")) === "coming off" && P.stateColour(row(rows, "wink.pack"), r2.view.get("wink.pack")) === "red");
  check("the bar's lines for two removals", JSON.stringify(P.changeLines(rows, r2)) === JSON.stringify([{ sign: "−", text: "lfo" }, { sign: "−", text: "wink" }]));
  // rule 4: the base can never be unticked, whatever the ticks say
  choices.ticked.delete("base.pack");
  const r3 = P.resolve(rows, choices, listing, pageBase(N1));
  check("rule 4: the base never comes off", !r3.plan.remove.some((n) => n.toLowerCase() === "base.pack") && r3.view.get("base.pack").ticked && r3.view.get("base.pack").locked);
}

// ---------- 2. every state of a row ----------

{
  const data = listingOf(R2, LATER, [], { lfo: [{ version: 8, sha256: N1.lfo.sha256 }] });
  const files = [unitFile("base.pack", N1, "base"), unitFile("lfo.pack", N1, "lfo"),
    { name: "fx train.pack", size: 2130, sha256: N1.wink.sha256, isPack: true },            // a pack of that name, other bytes, no known version
    { name: "8 tracks.pack", size: 104352, sha256: null, isPack: true, hashError: "unreadable" },
    { name: "dub.pack", size: 9000, sha256: "aa".repeat(32), isPack: true },
    { name: "notes.txt", size: 12, sha256: null, isPack: false },
    unitFile("wink.pack", N1, "wink")];
  const { listing, rows } = rowsFor(data, files, { baseVersion: 17, release: "0.3" }, pageBase(R2));
  check("the base: an update is out (base 17 on the unit, 21 beside the page)", rows.base.state === P.STATE.update && P.updateOffered(rows.base));
  check("an older file the listing names as earlier: an update is out", row(rows, "lfo.pack").state === P.STATE.update && row(rows, "lfo.pack").unitVersion === 8 && row(rows, "lfo.pack").offerVersion === 9);
  check("its words", P.stateWords(row(rows, "lfo.pack")) === "v8 on your OP-1 · v9 is out" && P.stateColour(row(rows, "lfo.pack")) === "ochre", P.stateWords(row(rows, "lfo.pack")));
  check("same name, other bytes, no version known: a different file", row(rows, "fx train.pack").state === P.STATE.different && P.stateColour(row(rows, "fx train.pack")) === "blue");
  check("a file whose fingerprint could not be read: a different file", row(rows, "8 tracks.pack").state === P.STATE.different);
  check("listed and not on the unit: not on it, unticked", row(rows, "sidechain.pack").state === P.STATE.absent && !P.initialChoices(rows).ticked.has("sidechain.pack"));
  check("on the unit and not in the listing: kept", row(rows, "dub.pack").state === P.STATE.notListed && P.initialChoices(rows).ticked.has("dub.pack"));
  check("a name the loader does not take: left out at the start, never removed from here", row(rows, "notes.txt").state === P.STATE.leftOut);
  const choices = P.initialChoices(rows);
  choices.ticked.delete("notes.txt");
  const r = P.resolve(rows, choices, listing, pageBase(R2));
  check("left out: locked, kept", r.view.get("notes.txt").locked && r.view.get("notes.txt").action === P.ACTION.keep && !r.plan.remove.includes("notes.txt"));
  check("rule 2: no update made until its button is pressed", r.plan.send.length === 0);
  choices.updates.add("lfo.pack");
  choices.ticked.add("sidechain.pack");
  const r2 = P.resolve(rows, choices, listing, pageBase(R2));
  check("rule 2: the update pressed sends the listing's file under the unit's name", r2.plan.send.some((s) => s.name === "lfo.pack" && s.kind === "update" && s.sha256 === R2.lfo.sha256 && s.version === 9));
  check("rule 1: ticking a listed pack adds it", r2.plan.send.some((s) => s.name === "sidechain.pack" && s.kind === "add"));
  check("the bar's lines", JSON.stringify(P.changeLines(rows, r2)) === JSON.stringify([{ sign: "↑", text: "lfo 8 → 9" }, { sign: "+", text: "sidechain" }]), JSON.stringify(P.changeLines(rows, r2)));
  check("the counts: one new, one updated, the bytes", r2.counts.added === 1 && r2.counts.updated === 1 && r2.counts.bytes === R2.lfo.bytes + R2.sidechain.bytes);
  // the same listing without the earlier versions: the older file is only "a different file", and its button still offers the listing's
  const plain = rowsFor(listingOf(R2, LATER), [unitFile("base.pack", N1, "base"), unitFile("lfo.pack", N1, "lfo")], { baseVersion: 17, release: "0.3" }, pageBase(R2));
  check("without the listing's earlier versions: a different file, its button still offered", row(plain.rows, "lfo.pack").state === P.STATE.different && P.updateOffered(row(plain.rows, "lfo.pack")));
  // the page's own record names the version it sent
  const remembered = rowsFor(listingOf(R2, LATER), [unitFile("base.pack", N1, "base"), unitFile("lfo.pack", N1, "lfo")], { baseVersion: 17, release: "0.3" }, pageBase(R2), [[N1.lfo.sha256, { id: "lfo", version: 8 }]]);
  check("a version the page's own record knows: an update is out", row(remembered.rows, "lfo.pack").state === P.STATE.update);
  // a base on the unit newer than the page's: a different file, no update offered (its way back is the install's)
  const newer = rowsFor(listingOf(N1, FIRST), n1Unit().map((f) => (f.name === "base.pack" ? Object.assign({}, f, { sha256: "bb".repeat(32), size: 181866 }) : f)), { baseVersion: 25, release: "0.7" }, pageBase(N1));
  check("a newer base on the unit: a different file, no update offered", newer.rows.base.state === P.STATE.different && !P.updateOffered(newer.rows.base));
  check("the header's words for each base", P.baseWords(rows).includes("0.6 is out") && P.baseWords(newer.rows).includes("didn't bring"), P.baseWords(rows));
  // the owner's ask (2026-11-20): when a change is offered, the version on the unit and the list's are both said
  check("a different file, its version unknown: the list's version said", P.stateWords(row(plain.rows, "lfo.pack")) === "a different file on your OP-1 · the list has v9", P.stateWords(row(plain.rows, "lfo.pack")));
  const ahead = rowsFor(listingOf(N1, FIRST), [unitFile("base.pack", N1, "base"), unitFile("lfo.pack", R2, "lfo")], { baseVersion: 17, release: "0.3" }, pageBase(N1), [[R2.lfo.sha256, { id: "lfo", version: 9 }]]);
  check("a newer file than the list's: both versions said", row(ahead.rows, "lfo.pack").state === P.STATE.different && P.stateWords(row(ahead.rows, "lfo.pack")) === "v9 on your OP-1 · the list has an older v8", P.stateWords(row(ahead.rows, "lfo.pack")));
  check("a newer base on the unit: the page's own release said too", P.baseWords(newer.rows).includes("(this page has 0.3)"), P.baseWords(newer.rows));
  // a door of build 5 gives each file's own version (the protocol's section 14): used when the fingerprint is unknown
  const withHeader = (f, version, name) => Object.assign(f, { headerVersion: version, headerName: name, headerOsId: 0x1AEB34D1 });
  const told = rowsFor(listingOf(N1, FIRST), [unitFile("base.pack", N1, "base"), withHeader(unitFile("lfo.pack", R2, "lfo"), 9, "lfo"), withHeader(unitFile("8 tracks.pack", R2, "8 tracks"), 6, "8 tracks"), withHeader(unitFile("sidechain.pack", R2, "sidechain"), 8, "wink")], { baseVersion: 17, release: "0.3" }, pageBase(N1));
  check("the header's version, newer than the list's: both said, no update", row(told.rows, "lfo.pack").unitVersion === 9 && P.stateWords(row(told.rows, "lfo.pack")) === "v9 on your OP-1 · the list has an older v8", P.stateWords(row(told.rows, "lfo.pack")));
  check("the header's version, older than the list's: an update is out", row(told.rows, "8 tracks.pack").state === P.STATE.update && P.stateWords(row(told.rows, "8 tracks.pack")) === "v6 on your OP-1 · v7 is out", P.stateWords(row(told.rows, "8 tracks.pack")));
  const other = rowsFor(listingOf(N1, FIRST), [unitFile("base.pack", N1, "base"), Object.assign(unitFile("lfo.pack", R2, "lfo"), { headerVersion: 9, headerName: "lfo", headerOsId: 0xD67577F9 }), Object.assign(unitFile("zap.pack", R2, "lfo"), { headerVersion: 2, headerName: "zap", headerOsId: 0xD67577F9 })], { baseVersion: 17, release: "0.3", osId: 0x1AEB34D1 }, pageBase(N1));
  check("a listed pack made for another OS version: said, grey, its header's version not taken", row(other.rows, "lfo.pack").otherFirmware && row(other.rows, "lfo.pack").unitVersion === null && P.stateWords(row(other.rows, "lfo.pack")).startsWith("made for another OS version") && P.stateColour(row(other.rows, "lfo.pack")) === "grey");
  check("a pack not in the list made for another OS version: said too", row(other.rows, "zap.pack").otherFirmware && P.stateWords(row(other.rows, "zap.pack")).startsWith("made for another OS version"));
  check("the unit's own OS version: nothing said", !row(told.rows, "lfo.pack").otherFirmware);
  check("a header naming another pack: its version not taken", row(told.rows, "sidechain.pack").unitVersion === null && row(told.rows, "sidechain.pack").state === P.STATE.different);
}

// ---------- 3. rule 3: a new base brings the listed packs it needs (the first release's set, a listing of the later set) ----------

{
  const data = listingOf(R2, LATER);
  const { listing, rows } = rowsFor(data, n1Unit(), { baseVersion: 17, release: "0.3" }, pageBase(R2));
  check("every listed pack of the first set: a different file against the later listing", rows.listed.every((r) => r.state === P.STATE.different));
  const choices = P.initialChoices(rows);
  choices.ticked.delete("lfo.pack");                                                       // the owner had unticked one
  choices.updates.add("base.pack");
  const r = P.resolve(rows, choices, listing, pageBase(R2));
  check("rule 3: the new base comes", r.baseComes && r.plan.send.some((s) => s.kind === "base" && s.sha256 === R2.base.sha256));
  check("rule 3: each listed pack on the unit moves to the listing's file, ticked and locked", ["8 tracks.pack", "fx train.pack", "lfo.pack", "sidechain.pack"].every((k) => {
    const v = r.view.get(k);
    return v.ticked && v.locked && v.why === "comes with the new base" && v.action === P.ACTION.update && r.plan.send.some((s) => s.key === k && s.sha256 === R2[s.id].sha256);
  }));
  check("rule 3: the examples, unknown to the listing as files to offer, stay as they are", ["wink.pack", "yoyo.pack", "list.pack"].every((k) => r.view.get(k).action === P.ACTION.keep) && r.plan.remove.length === 0);
  check("rule 7: base.pack last among the files sent", r.plan.send[r.plan.send.length - 1].name === "base.pack" && r.plan.send.length === 5);
  check("the bar's line for the base", P.changeLines(rows, r).some((l) => l.sign === "↑" && l.text === "base 17 → 21"));
  // a listed pack not on the unit is not forced in
  const fewer = rowsFor(data, n1Unit().filter((f) => f.name !== "sidechain.pack"), { baseVersion: 17, release: "0.3" }, pageBase(R2));
  const c2 = P.initialChoices(fewer.rows);
  c2.updates.add("base.pack");
  const r2 = P.resolve(fewer.rows, c2, fewer.listing, pageBase(R2));
  check("rule 3: a listed pack that is not on the unit stays off", !r2.plan.send.some((s) => s.key === "sidechain.pack") && r2.view.get("sidechain.pack").action === P.ACTION.none);
  // the base's update not pressed: nothing forced
  const c3 = P.initialChoices(rows);
  const r3 = P.resolve(rows, c3, listing, pageBase(R2));
  check("rule 3 only with the base's update: nothing forced otherwise", !r3.baseComes && r3.plan.send.length === 0 && [...r3.view.values()].every((v) => v.why !== "comes with the new base"));
}

// ---------- 4. rule 5: a pack another needs; rule 6: 32 at most, no name the loader would not take ----------

{
  const garden = { id: "garden", author: "someone", status: "listed", categories: ["sequencing"], description: "a sequencer", repository: "https://github.com/someone/garden", commit: LATER,
    path: "garden.pack", sha256: "cc".repeat(32), bytes: 50000, version: 2, firmware: OS, places: 0, needs: ["base", "sidechain"], folders: [], level: 5 };
  const orphan = Object.assign({}, garden, { id: "orphan", path: "orphan.pack", sha256: "dd".repeat(32), needs: ["base", "nowhere"] });
  const bad = Object.assign({}, garden, { id: "a/b", path: "ab.pack", sha256: "ee".repeat(32), needs: ["base"] });
  const data = listingOf(N1, FIRST, [garden, orphan, bad]);
  const files = n1Unit().filter((f) => f.name !== "sidechain.pack");
  const { listing, rows } = rowsFor(data, files, { baseVersion: 17, release: "0.3" }, pageBase(N1));
  check("rule 6: a name the loader would not take is never offered (left out of the listing as read)", !listing.offered.has("a/b") && listing.problems.some((p) => p.startsWith("a/b")));
  const choices = P.initialChoices(rows);
  choices.ticked.add("garden.pack");
  const r = P.resolve(rows, choices, listing, pageBase(N1));
  check("rule 5: ticking garden ticks sidechain, which it needs", r.view.get("sidechain.pack").ticked && r.view.get("sidechain.pack").locked && r.view.get("sidechain.pack").why === "garden needs it");
  check("rule 5: both are sent", r.plan.send.map((s) => s.name).sort().join(",") === "garden.pack,sidechain.pack");
  choices.ticked.delete("sidechain.pack");
  const r2 = P.resolve(rows, choices, listing, pageBase(N1));
  check("rule 5: sidechain stays while garden is ticked", r2.view.get("sidechain.pack").ticked && r2.plan.send.some((s) => s.name === "sidechain.pack"));
  check("a pack that needs one the listing does not offer cannot be ticked", r.view.get("orphan.pack").locked && !r.view.get("orphan.pack").ticked && /doesn't offer/.test(r.view.get("orphan.pack").why));
  check("its words in a tile: not on it", P.stateWords(row(rows, "garden.pack")) === "not on it" && P.stateColour(row(rows, "garden.pack")) === "grey");
  // 32 at most: a unit with 31 pack files, two more ticked
  const many = n1Unit();
  for (let i = 0; i < 23; i++) many.push({ name: "extra" + String(i).padStart(2, "0") + ".pack", size: 100, sha256: (i % 10).toString().repeat(64), isPack: true });
  const big = rowsFor(data, many.filter((f) => f.name !== "sidechain.pack"), { baseVersion: 17, release: "0.3" }, pageBase(N1));
  const c4 = P.initialChoices(big.rows);
  check("30 pack files: nothing wrong", P.resolve(big.rows, c4, big.listing, pageBase(N1)).problems.length === 0);
  c4.ticked.add("garden.pack");                                                            // and sidechain with it: 32
  check("32 pack files after the change: allowed", P.resolve(big.rows, c4, big.listing, pageBase(N1)).problems.length === 0);
  many.push({ name: "extra99.pack", size: 1, sha256: "f".repeat(64), isPack: true });
  const bigger = rowsFor(data, many.filter((f) => f.name !== "sidechain.pack"), { baseVersion: 17, release: "0.3" }, pageBase(N1));
  const c5 = P.initialChoices(bigger.rows);
  c5.ticked.add("garden.pack");
  const r5 = P.resolve(bigger.rows, c5, bigger.listing, pageBase(N1));
  check("33 pack files after the change: refused with words", r5.counts.packsAfter === 33 && r5.problems.length === 1 && /32 at most/.test(r5.problems[0]), JSON.stringify(r5.problems));
  c5.ticked.delete("extra00.pack");
  check("one unticked: 32 again", P.resolve(bigger.rows, c5, bigger.listing, pageBase(N1)).problems.length === 0);
  // the door's own most files (hello's tail, door build 7): 32 for a door that says 32 or nothing, 128 for the loader N2
  const said32 = rowsFor(data, many.filter((f) => f.name !== "sidechain.pack"), { baseVersion: 17, release: "0.3", packsMost: 32 }, pageBase(N1));
  const c32 = P.initialChoices(said32.rows); c32.ticked.add("garden.pack");
  const r32 = P.resolve(said32.rows, c32, said32.listing, pageBase(N1));
  check("rule 6 with a door that says 32: 33 refused, 32 named", said32.rows.packsMost === 32 && r32.problems.length === 1 && /loads 32 at most/.test(r32.problems[0]), JSON.stringify(r32.problems));
  const said128 = rowsFor(data, many.filter((f) => f.name !== "sidechain.pack"), { baseVersion: 17, release: "0.3", packsMost: 128 }, pageBase(N1));
  const c128 = P.initialChoices(said128.rows); c128.ticked.add("garden.pack");
  check("rule 6 with a door that says 128: 33 allowed", said128.rows.packsMost === 128 && P.resolve(said128.rows, c128, said128.listing, pageBase(N1)).problems.length === 0);
  const lots = n1Unit().filter((f) => f.name !== "sidechain.pack");
  while (lots.length < 127) lots.push({ name: "more" + String(lots.length).padStart(3, "0") + ".pack", size: 10, sha256: (lots.length % 10).toString().repeat(64), isPack: true });
  const full = rowsFor(data, lots, { baseVersion: 17, release: "0.3", packsMost: 128 }, pageBase(N1));
  const cf = P.initialChoices(full.rows);
  check("rule 6 with 128: 127 pack files, nothing wrong", P.resolve(full.rows, cf, full.listing, pageBase(N1)).problems.length === 0);
  cf.ticked.add("garden.pack");                                                            // and sidechain with it: 129
  const rf = P.resolve(full.rows, cf, full.listing, pageBase(N1));
  check("rule 6 with 128: 129 refused, 128 named", rf.counts.packsAfter === 129 && rf.problems.length === 1 && /leave 129 packs .* loads 128 at most/.test(rf.problems[0]), JSON.stringify(rf.problems));
  cf.ticked.delete("more010.pack");
  check("rule 6 with 128: one unticked, 128 allowed", P.resolve(full.rows, cf, full.listing, pageBase(N1)).problems.length === 0);
  check("MOST_PACKS is still 32, the default", P.MOST_PACKS === 32);
}

// ---------- 4b. the loader's room: the line for a unit on N1 when the page offers N2 ----------

{
  const v1 = { os: "1.7.3", reserve: { module_base: "0x8d2e4234", reserved_bytes: 2097152 } };
  const v2 = { os: "1.7.3", reserve: { module_base: "0x8d2e4234", reserved_bytes: 2097152, pack_room: { base: "0x85000000", bytes: 16777216, files: 128 } } };
  const n1Said = { loaderSaid: true, loaderGeneration: 1, packsMost: 32, packRoom: 2031616 };
  const n1Inferred = { loaderSaid: false, loaderGeneration: 1, packsMost: 32, packRoom: 2031616 };
  const n2 = { loaderSaid: true, loaderGeneration: 2, packsMost: 128, packRoom: 16777216 };
  const LINE = "This unit's loader has a room of 2 MB for 32 pack files. Install again for 16 MB and 128.";
  check("room: N1 said by the door, the page offers N2: the line", P.roomWords(n1Said, v2) === LINE, P.roomWords(n1Said, v2));
  check("room: an older door (N1's numbers taken, the loader not said), the page offers N2: no line, the unit may be on N2", P.roomWords(n1Inferred, v2) === null);
  check("room: a hello with no loader fields at all: no line", P.roomWords({ protocol: 3 }, v2) === null);
  check("room: the page offers N1 (no pack_room): no line", P.roomWords(n1Said, v1) === null && P.roomWords(n1Inferred, v1) === null);
  check("room: the unit on N2 already: no line", P.roomWords(n2, v2) === null);
  check("room: no manifest or no hello: no line", P.roomWords(n1Said, null) === null && P.roomWords(null, v2) === null);
  const v2b = { reserve: { pack_room: { base: "0x85000000", bytes: 33554432, files: 200 } } };
  check("room: the numbers come from the door and the manifest", P.roomWords({ loaderSaid: true, loaderGeneration: 1, packsMost: 40, packRoom: 3 * 1048576 }, v2b) === "This unit's loader has a room of 3 MB for 40 pack files. Install again for 32 MB and 200.");
  // the moment "loader": the page leads with the new loader exactly when roomWords has a line
  check("loader: N1 said by the door, the page offers N2: offered", P.loaderOffered(n1Said, v2) === true);
  check("loader: the unit on N2 already (generation 2): not offered", P.loaderOffered(n2, v2) === false);
  check("loader: a door that says neither its loader nor its base: not offered", P.loaderOffered(n1Inferred, v2) === false && P.loaderOffered({ protocol: 3 }, v2) === false);
  check("loader: a base older than 40 (it cannot say its loader): offered", P.loaderOffered({ loaderSaid: false, baseVersion: 39 }, v2) === true && P.loaderOffered({ baseVersion: 25 }, v2) === true);
  check("loader: base 40 that says nothing of its loader: not offered", P.loaderOffered({ loaderSaid: false, baseVersion: 40 }, v2) === false);
  check("loader: a base older than 40 while the page offers v1 (no pack_room): not offered", P.loaderOffered({ baseVersion: 39 }, v1) === false);
  check("loader: the page offers N1 (no pack_room): not offered", P.loaderOffered(n1Said, v1) === false && P.loaderOffered(n1Said, null) === false && P.loaderOffered(null, v2) === false);
  const PANEL = "Install again to get it: room for 128 pack files and 16 MB, and the new base with it. Your pack files stay where they are.";
  check("loader: the panel's line", P.loaderLine(n1Said, v2) === PANEL, P.loaderLine(n1Said, v2));
  check("loader: the panel's line from the door's and the manifest's numbers", P.loaderLine({ loaderSaid: true, loaderGeneration: 1, packsMost: 40, packRoom: 3 * 1048576 }, v2b) === "Install again to get it: room for 200 pack files and 32 MB, and the new base with it. Your pack files stay where they are.");
  check("loader: no panel line when not offered", P.loaderLine(n2, v2) === null && P.loaderLine(n1Inferred, v2) === null && P.loaderLine(n1Said, v1) === null);
  check("loader: the panel's line for a base older than 40", P.loaderLine({ baseVersion: 39 }, v2) === PANEL, P.loaderLine({ baseVersion: 39 }, v2));
}

// ---------- 5. the plan's order, and the unit's files read from the door ----------

{
  const list = { entries: [{ name: "base.pack", size: 5, isPack: true }, { name: "x.pack", size: 3, isPack: true }, { name: "a very long name of more than thirty-nine", size: 1, isPack: false, nameCut: true }] };
  const files = P.unitFiles(list, [{ name: "base.pack", sha256: "AB".repeat(32) }, { name: "x.pack", error: "unreadable" }]);
  check("the door's files: SHA-256 in small letters, a cut name not a pack's", files[0].sha256 === "ab".repeat(32) && files[1].sha256 === null && files[1].hashError && !files[2].isPack);
  const data = listingOf(N1, FIRST);
  const { listing, rows } = rowsFor(data, n1Unit().filter((f) => f.name !== "lfo.pack"), { baseVersion: 17, release: "0.3" }, pageBase(R2));
  const choices = P.initialChoices(rows);
  choices.ticked.add("lfo.pack");
  choices.ticked.delete("wink.pack");
  choices.ticked.delete("yoyo.pack");
  choices.updates.add("base.pack");
  const r = P.resolve(rows, choices, listing, pageBase(R2));
  check("the plan: the removals, and the files with base.pack last", r.plan.remove.join(",") === "wink.pack,yoyo.pack" && r.plan.send.map((s) => s.name).join(",") === "lfo.pack,base.pack", JSON.stringify(r.plan.send.map((s) => s.name)));
  check("about how long it takes, in words the bar can use", P.secondsFor(r.counts.bytes) >= 3 && P.secondsFor(4000000) > P.secondsFor(400000));
}

// ---------- 6. rule 8: pack files picked on the computer ----------

{
  // as checkPickedFile answers, with the bytes the page read as `data`
  const pick = (name, more = {}) => Object.assign({ name, file: name + ".pack", version: 3, needs: [], level: null, size: 5000, sha256: (name.length % 10).toString().repeat(64), data: new Uint8Array(5000), from: name + "-build.pack" }, more);
  const orphan = { id: "orphan", author: "someone", status: "listed", categories: ["sequencing"], description: "needs what the list lacks", repository: "https://github.com/someone/orphan", commit: LATER,
    path: "orphan.pack", sha256: "dd".repeat(32), bytes: 50000, version: 2, firmware: OS, places: 0, needs: ["base", "nowhere"], folders: [] };
  const data = listingOf(N1, FIRST, [orphan]);
  const files = n1Unit().filter((f) => f.name !== "sidechain.pack").concat([
    { name: "dub.pack", size: 9000, sha256: "aa".repeat(32), isPack: true },
    Object.assign({ name: "Cool v2.pack", size: 700, sha256: "ab".repeat(32), isPack: true }, { headerVersion: 2, headerName: "cool", headerOsId: 0x1AEB34D1 })]);
  const { listing, rows } = rowsFor(data, files, { baseVersion: 17, release: "0.3" }, pageBase(R2));
  const choices = P.initialChoices(rows);
  const zap = pick("zap");
  const r = P.resolve(rows, choices, listing, pageBase(R2), [zap]);
  const zapSend = r.plan.send.find((s) => s.kind === P.ACTION.picked);
  check("a picked file the unit and the list don't know: sent under its pack's name, with its own bytes and SHA-256", r.plan.send.length === 1 && zapSend.name === "zap.pack" && zapSend.id === "zap" &&
    zapSend.version === 3 && zapSend.sha256 === zap.sha256 && zapSend.bytes === 5000 && zapSend.data === zap.data && zapSend.replaces === null && r.plan.remove.length === 0, JSON.stringify(zapSend));
  check("it counts as new, and the bar says it is yours", r.counts.added === 1 && r.counts.updated === 0 && JSON.stringify(P.changeLines(rows, r)) === JSON.stringify([{ sign: "+", text: "zap (your file)" }]), JSON.stringify(P.changeLines(rows, r)));
  check("its place: new, not the same as a file on the unit", JSON.stringify(r.placed.get(zap)) === JSON.stringify({ replaces: null, same: false }));
  check("no picked file: the plan as before", P.resolve(rows, choices, listing, pageBase(R2)).plan.send.length === 0 && P.resolve(rows, choices, listing, pageBase(R2), []).placed.size === 0);
  // in place of a file on the unit: by its name, or by the pack's name in a file's own header
  const dub = pick("dub"), cool = pick("cool");
  choices.ticked.delete("dub.pack");                                                        // unticked before: the picked file wins
  const r2 = P.resolve(rows, choices, listing, pageBase(R2), [dub, cool]);
  check("a picked file of the name of a file on the unit not in the list takes its place, never with a removal", r2.plan.send.some((s) => s.name === "dub.pack" && s.replaces === "dub.pack" && s.kind === P.ACTION.picked) &&
    !r2.plan.remove.includes("dub.pack") && r2.view.get("dub.pack").action === P.ACTION.picked && r2.view.get("dub.pack").locked, JSON.stringify(r2.plan));
  check("a picked file whose pack another file's header names takes that file's place, under the unit's name", r2.plan.send.some((s) => s.name === "Cool v2.pack" && s.id === "cool" && s.replaces === "Cool v2.pack" && s.from === 2) &&
    !r2.plan.send.some((s) => s.name === "cool.pack"), JSON.stringify(r2.plan.send.map((s) => s.name)));
  check("each counts as updated, the bar's sign an arrow", r2.counts.updated === 2 && r2.counts.added === 0 && P.changeLines(rows, r2).every((l) => l.sign === "↑" && l.text.endsWith(" (your file)")), JSON.stringify(P.changeLines(rows, r2)));
  check("its tile's words and dot, where a row shows it", P.stateWords(row(rows, "dub.pack"), r2.view.get("dub.pack")) === "your file goes in its place" && P.stateColour(row(rows, "dub.pack"), r2.view.get("dub.pack")) === "ochre");
  choices.ticked.add("dub.pack");
  // the very same file as the unit's: nothing sent
  const again = pick("dub", { sha256: "aa".repeat(32) });
  const r3 = P.resolve(rows, choices, listing, pageBase(R2), [again]);
  check("the same file as the unit's: nothing sent, said as the same", r3.plan.send.length === 0 && r3.placed.get(again).same && r3.placed.get(again).replaces === "dub.pack" && r3.view.get("dub.pack").action === P.ACTION.keep);
  check("a row a picked file takes is marked so, the same file or not, and no other row is", r2.view.get("dub.pack").picked && r3.view.get("dub.pack").picked && !r2.view.get("wink.pack").picked && !r2.view.get("lfo.pack").picked);
  // in place of a listed pack: on the unit, even when a new base comes; not on the unit
  const lfo = pick("lfo"), side = pick("sidechain");
  choices.updates.add("base.pack");
  const r4 = P.resolve(rows, choices, listing, pageBase(R2), [lfo, side]);
  check("a picked file of a listed pack's name on the unit takes its place, even when a new base brings the list's files", r4.plan.send.filter((s) => s.key === "lfo.pack").length === 1 &&
    r4.plan.send.find((s) => s.key === "lfo.pack").kind === P.ACTION.picked && r4.view.get("lfo.pack").action === P.ACTION.picked, JSON.stringify(r4.plan.send.map((s) => [s.name, s.kind])));
  check("a picked file of a listed pack's name not on the unit goes on instead of the list's file", r4.plan.send.filter((s) => s.key === "sidechain.pack").length === 1 && r4.plan.send.find((s) => s.key === "sidechain.pack").kind === P.ACTION.picked &&
    r4.placed.get(side).replaces === null);
  check("the other listed packs stay held to the new base, and base.pack is still last", ["8 tracks.pack", "fx train.pack"].every((k) => r4.view.get(k).locked && r4.view.get(k).why === "already the one that goes with the new base") &&
    r4.plan.send.map((s) => s.name).join(",") === "lfo.pack,sidechain.pack,base.pack", JSON.stringify(r4.plan.send.map((s) => s.name)));
  check("a listed row a picked file takes: its words", P.stateWords(row(rows, "lfo.pack"), r4.view.get("lfo.pack")) === "your file goes in its place" && /takes its place/.test(r4.view.get("lfo.pack").why));
  choices.updates.delete("base.pack");
  // what a picked file needs: the list's comes with it; a pack nothing brings is a problem
  const needy = pick("needy", { needs: ["sidechain", "base"] });
  const r5 = P.resolve(rows, choices, listing, pageBase(R2), [needy]);
  check("rule 5 for a picked file: the listed pack it needs is ticked with it and locked", r5.plan.send.some((s) => s.name === "sidechain.pack" && s.kind === "add") && r5.view.get("sidechain.pack").locked && r5.view.get("sidechain.pack").why === "needy needs it" && r5.problems.length === 0, JSON.stringify(r5.problems));
  check("a picked file needing another picked file: no problem", P.resolve(rows, choices, listing, pageBase(R2), [pick("needy", { needs: ["zap"] }), zap]).problems.length === 0);
  check("a picked file needing a file on the unit that stays: no problem", P.resolve(rows, choices, listing, pageBase(R2), [pick("needy", { needs: ["dub"] })]).problems.length === 0);
  choices.ticked.delete("dub.pack");
  const r6 = P.resolve(rows, choices, listing, pageBase(R2), [pick("needy", { needs: ["dub", "nowhere"] })]);
  check("a picked file needing a pack nothing brings, or one coming off: refused with words", r6.problems.length === 2 && r6.problems.every((p) => /^needy needs the pack (dub|nowhere), which isn't on your OP-1/.test(p)), JSON.stringify(r6.problems));
  choices.ticked.add("dub.pack");
  // never the base; 32 at most with the picked files counted
  const r7 = P.resolve(rows, choices, listing, pageBase(R2), [pick("base")]);
  check("a picked base.pack is never sent", r7.plan.send.length === 0 && r7.problems.length === 1 && /only comes with this page/.test(r7.problems[0]));
  const many = Array.from({ length: 22 }, (_, i) => pick("mine" + String(i).padStart(2, "0")));
  check("31 pack files after the change with the picked ones: allowed", P.resolve(rows, choices, listing, pageBase(R2), many).counts.packsAfter === 31 && P.resolve(rows, choices, listing, pageBase(R2), many).problems.length === 0);
  const r8 = P.resolve(rows, choices, listing, pageBase(R2), many.concat([pick("mine22"), pick("mine23")]));
  check("33 with the picked ones: refused with words", r8.counts.packsAfter === 33 && r8.problems.some((p) => /32 at most/.test(p)), JSON.stringify(r8.problems));
  // the review of 2026-11-24: the order of the matches, and needs that nothing brings
  const sideTest = Object.assign({ name: "side test.pack", size: 900, sha256: "cd".repeat(32), isPack: true }, { headerVersion: 9, headerName: "sidechain", headerOsId: 0x1AEB34D1 });
  const alt = rowsFor(data, files.concat([sideTest]), { baseVersion: 17, release: "0.3" }, pageBase(R2));
  const altChoices = P.initialChoices(alt.rows);
  altChoices.ticked.add("sidechain.pack");                                                    // the listed pack ticked too
  const side2 = pick("sidechain");
  const r9 = P.resolve(alt.rows, altChoices, alt.listing, pageBase(R2), [side2]);
  check("a file on the unit whose header names the picked pack is matched before a listed pack of that name not on the unit", r9.placed.get(side2).replaces === "side test.pack" &&
    r9.plan.send.map((s) => s.name).join(",") === "side test.pack", JSON.stringify(r9.plan.send.map((s) => s.name)));
  check("that listed pack is then never added beside it, even ticked", r9.view.get("sidechain.pack").action === P.ACTION.none && r9.view.get("sidechain.pack").locked && !r9.view.get("sidechain.pack").picked);
  const r10 = P.resolve(alt.rows, altChoices, alt.listing, pageBase(R2), [pick("sidechain", { sha256: "cd".repeat(32) })]);
  check("and when the picked file is that very file: nothing sent at all", r10.plan.send.length === 0 && r10.problems.length === 0, JSON.stringify(r10.plan.send.map((s) => s.name)));
  check("a header's pack name is matched whatever its capitals", P.resolve(rows, choices, listing, pageBase(R2), [pick("Cool")]).plan.send.map((s) => s.name).join(",") === "Cool v2.pack");
  const r11 = P.resolve(rows, choices, listing, pageBase(R2), [pick("needy", { needs: ["orphan"] })]);
  check("a picked file needing a listed pack that can't go on: refused with words", r11.problems.length === 1 && /^needy needs the pack orphan/.test(r11.problems[0]) && r11.view.get("orphan.pack").action === P.ACTION.none, JSON.stringify(r11.problems));
  const r12 = P.resolve(rows, choices, listing, pageBase(R2), [pick("needy", { needs: ["cool"] }), pick("cool v2")]);
  check("a needed pack whose file another picked file replaces doesn't count as there", r12.problems.length === 1 && /^needy needs the pack cool,/.test(r12.problems[0]), JSON.stringify(r12.problems));
  check("a needed pack whose file stays counts by its header's name", P.resolve(rows, choices, listing, pageBase(R2), [pick("needy", { needs: ["cool"] })]).problems.length === 0);
}

// ---------- 7. rules 9 to 12: a listed pack's files for its own folders ----------

{
  const MSB = "ab".repeat(32);
  const feltEntry = (more = {}) => Object.assign({ id: "felt", author: "someone", status: "listed", categories: ["synths"], description: "a felt piano", repository: "https://github.com/someone/felt", commit: LATER,
    path: "felt.pack", sha256: "ef".repeat(32), bytes: 30000, version: 3, firmware: OS, places: 0, needs: ["base"], folders: [{ name: "felt", place: "felt" }],
    files: [{ path: "felt.msb", sha256: MSB, bytes: 721356, to: "felt/felt.msb" }] }, more);
  const feltFile = { name: "felt.pack", size: 30000, sha256: "ef".repeat(32), isPack: true };
  const place9 = { baseVersion: 17, release: "0.3", canPlace: true };
  const rowsWith = (files, hello, placed, base = pageBase(N1), extra = [feltEntry()]) => {
    const data = listingOf(N1, FIRST, extra);
    const listing = readListing(data, OS);
    return { listing, rows: P.readRows({ listing, base, unit: { hello, files, placed }, known: knownVersions(data, OS) }) };
  };
  // which paths the page reads when it connects
  const { listing: L0 } = rowsWith(n1Unit().concat([feltFile]), place9, []);
  check("the page reads the files of the listed packs on the unit, and no other", JSON.stringify(P.pathsToRead(L0, n1Unit().concat([feltFile]))) === JSON.stringify(["felt/felt.msb"]) && P.pathsToRead(L0, n1Unit()).length === 0);
  // rule 10: missing, the same, different
  const missing = rowsWith(n1Unit().concat([feltFile]), place9, [{ path: "felt/felt.msb", missing: true }]);
  const rm = P.resolve(missing.rows, P.initialChoices(missing.rows), missing.listing, pageBase(N1));
  const fr = row(missing.rows, "felt.pack");
  check("rule 10: a file missing on the unit: the row knows it", fr.state === P.STATE.on && fr.files.length === 1 && fr.files[0].state === "missing");
  check("rule 10: the plan sends it as a repair, with no tick and no pack file", rm.plan.send.length === 0 && rm.plan.remove.length === 0 && rm.plan.place.length === 1 && rm.plan.place[0].to === "felt/felt.msb" && rm.plan.place[0].repair && !rm.plan.place[0].replaces && rm.plan.place[0].sha256 === MSB && P.planWaits(rm) && rm.problems.length === 0);
  check("rule 10: the row says it in plain words", P.filesWords(fr, rm) === "felt.msb isn't on your OP-1: your next send puts it there", P.filesWords(fr, rm));
  check("the plan's words name the file and its folder", JSON.stringify(P.changeLines(missing.rows, rm)) === JSON.stringify([{ sign: "+", text: "felt.msb in the felt folder" }]), JSON.stringify(P.changeLines(missing.rows, rm)));
  check("the sizes and the time count the file", rm.counts.files === 1 && rm.counts.bytes === 721356 && P.secondsFor(rm.counts.bytes, rm.counts.files) > P.secondsFor(rm.counts.bytes) && P.secondsFor(0, 0) === 3);
  const sameOne = rowsWith(n1Unit().concat([feltFile]), place9, [{ path: "felt/felt.msb", size: 721356, sha256: MSB.toUpperCase() }]);
  const rs = P.resolve(sameOne.rows, P.initialChoices(sameOne.rows), sameOne.listing, pageBase(N1));
  check("the same file there (size and SHA-256): nothing to send, nothing said", row(sameOne.rows, "felt.pack").files[0].state === "on" && rs.plan.place.length === 0 && !P.planWaits(rs) && P.filesWords(row(sameOne.rows, "felt.pack"), rs) === "");
  const sizeOff = rowsWith(n1Unit().concat([feltFile]), place9, [{ path: "felt/felt.msb", size: 721355, sha256: MSB }]);
  check("the same SHA-256 with another size: different", row(sizeOff.rows, "felt.pack").files[0].state === "different");
  const other = rowsWith(n1Unit().concat([feltFile]), place9, [{ path: "felt/felt.msb", size: 721356, sha256: "cd".repeat(32) }]);
  const ro = P.resolve(other.rows, P.initialChoices(other.rows), other.listing, pageBase(N1));
  check("a different file there: sent again, replacing it, its sign an arrow", ro.plan.place.length === 1 && ro.plan.place[0].replaces && P.changeLines(other.rows, ro)[0].sign === "↑" &&
    P.filesWords(row(other.rows, "felt.pack"), ro) === "felt.msb on your OP-1 isn't the list's: your next send puts it there", P.filesWords(row(other.rows, "felt.pack"), ro));
  // the page reads a bank's size alone when it reads the unit (sizePlaced: sha256 null), its SHA-256 only before it sends
  const bySize = rowsWith(n1Unit().concat([feltFile]), place9, [{ path: "felt/felt.msb", size: 721356, sha256: null }]);
  const rz = P.resolve(bySize.rows, P.initialChoices(bySize.rows), bySize.listing, pageBase(N1));
  check("size alone, the list's size: on, nothing sent while the pack stays, nothing said", row(bySize.rows, "felt.pack").files[0].state === "on" && row(bySize.rows, "felt.pack").files[0].checked === false && rz.plan.place.length === 0 && !P.planWaits(rz) && P.filesWords(row(bySize.rows, "felt.pack"), rz) === "");
  const bySizeOff = rowsWith(n1Unit().concat([feltFile]), place9, [{ path: "felt/felt.msb", size: 700000, sha256: null }]);
  const rzo = P.resolve(bySizeOff.rows, P.initialChoices(bySizeOff.rows), bySizeOff.listing, pageBase(N1));
  check("size alone, another size: different, sent again as a repair replacing it", row(bySizeOff.rows, "felt.pack").files[0].state === "different" && rzo.plan.place.length === 1 && rzo.plan.place[0].replaces && rzo.plan.place[0].repair);
  const feltOlder = { name: "felt.pack", size: 29000, sha256: "aa".repeat(32), isPack: true };
  const upd = rowsWith(n1Unit().concat([feltOlder]), place9, [{ path: "felt/felt.msb", size: 721356, sha256: null }]);
  const cu = P.initialChoices(upd.rows); cu.updates.add("felt.pack"); cu.ticked.add("felt.pack");
  const ru = P.resolve(upd.rows, cu, upd.listing, pageBase(N1));
  check("a pack sent whose bank was found by its size alone: the bank goes on the list, for the change to read its SHA-256 first", ru.plan.send.some((s) => s.name === "felt.pack") && ru.plan.place.length === 1 && ru.plan.place[0].to === "felt/felt.msb" && !ru.plan.place[0].repair, JSON.stringify(ru.plan));
  const updChecked = rowsWith(n1Unit().concat([feltOlder]), place9, [{ path: "felt/felt.msb", size: 721356, sha256: MSB }]);
  const cc = P.initialChoices(updChecked.rows); cc.updates.add("felt.pack"); cc.ticked.add("felt.pack");
  check("a pack sent whose bank's SHA-256 was read and is the list's: the bank stays off the list", P.resolve(updChecked.rows, cc, updChecked.listing, pageBase(N1)).plan.place.length === 0);
  // rule 9: a pack added brings its files; base.pack still last
  const fresh = rowsWith(n1Unit(), place9, []);
  const cf = P.initialChoices(fresh.rows); cf.ticked.add("felt.pack");
  const ra = P.resolve(fresh.rows, cf, fresh.listing, pageBase(N1));
  check("rule 9: ticking felt sends its file and the pack, not as a repair", ra.plan.send.map((s) => s.name).join() === "felt.pack" && ra.plan.place.length === 1 && !ra.plan.place[0].repair && ra.counts.bytes === 30000 + 721356 && ra.counts.files === 1);
  check("rule 9: the bar names the pack and the file", JSON.stringify(P.changeLines(fresh.rows, ra)) === JSON.stringify([{ sign: "+", text: "felt" }, { sign: "+", text: "felt.msb in the felt folder" }]), JSON.stringify(P.changeLines(fresh.rows, ra)));
  // rule 12: taking a pack off keeps its files
  const off = P.initialChoices(sameOne.rows); off.ticked.delete("felt.pack");
  const rr = P.resolve(sameOne.rows, off, sameOne.listing, pageBase(N1));
  check("rule 12: felt taken off, its file stays: no removal of it, no file sent, said", rr.plan.remove.join() === "felt.pack" && rr.plan.place.length === 0 && rr.plan.later.length === 0 && P.filesWords(row(sameOne.rows, "felt.pack"), rr) === "felt.msb stays on your OP-1, in its folder");
  const offMissing = P.initialChoices(missing.rows); offMissing.ticked.delete("felt.pack");
  check("rule 12: a pack coming off with its file missing: nothing sent for it", P.resolve(missing.rows, offMissing, missing.listing, pageBase(N1)).plan.place.length === 0);
  // rule 8: a picked file in felt's place brings no files
  const pickedFelt = { name: "felt", file: "felt.pack", version: 4, needs: [], level: null, size: 31000, sha256: "12".repeat(32), data: new Uint8Array(1), from: "felt-mine.pack" };
  const rp = P.resolve(missing.rows, P.initialChoices(missing.rows), missing.listing, pageBase(N1), [pickedFelt]);
  check("rule 8: a picked file taking felt's place brings no files for a folder", rp.plan.place.length === 0 && rp.plan.send.some((s) => s.kind === P.ACTION.picked));
  // rule 11: a door that can't place, the page's newer base comes when its door places files (PLACE_BASE or later)
  const oldDoor = { baseVersion: 17, release: "0.3", canPlace: false };
  const placing = Object.assign(pageBase(R2), { version: P.PLACE_BASE }), notPlacing = Object.assign(pageBase(R2), { version: P.PLACE_BASE - 1 });
  check("PLACE_BASE: the first base whose door places files is 52, and only it and later ones do", P.PLACE_BASE === 52 && P.basePlaces(placing) && !P.basePlaces(notPlacing) && !P.basePlaces(null));
  const od = rowsWith(n1Unit(), oldDoor, [], placing, [feltEntry()]);
  const co = P.initialChoices(od.rows); co.ticked.add("felt.pack");
  const rb = P.resolve(od.rows, co, od.listing, placing);
  check("rule 11: felt ticked on a door that can't place: the page's base comes in the same change, base.pack last", rb.baseComes && rb.baseFor.join() === "felt" && rb.plan.send[rb.plan.send.length - 1].name === "base.pack" && rb.problems.length === 0, JSON.stringify(rb.problems));
  check("rule 11: the base ticked and locked for it", rb.view.get("base.pack").locked && rb.view.get("base.pack").action === P.ACTION.update && rb.view.get("base.pack").why === "the files of felt need it");
  check("rule 11: rule 3 holds with it (the listed packs on the unit locked with the new base)", ["8 tracks.pack", "lfo.pack"].every((k) => rb.view.get(k).locked && rb.view.get(k).why === "already the one that goes with the new base"));
  check("rule 11: nothing placed now, felt's file named to go on right after the restart", rb.plan.place.length === 0 && JSON.stringify(rb.plan.later) === JSON.stringify([{ id: "felt", files: ["felt/felt.msb"] }]) && rb.counts.later === 1 &&
    P.changeLines(od.rows, rb).some((l) => l.text === "felt.msb in the felt folder, right after the restart") && P.filesWords(row(od.rows, "felt.pack"), rb) === "felt.msb goes on right after the restart, once the new base is on", P.filesWords(row(od.rows, "felt.pack"), rb));
  const nothing = P.resolve(od.rows, P.initialChoices(od.rows), od.listing, placing);
  check("rule 11: nothing ticked with files: the base doesn't come", !nothing.baseComes && !P.planWaits(nothing));
  const keptOld = rowsWith(n1Unit().concat([feltFile]), oldDoor, [], placing);
  const rk = P.resolve(keptOld.rows, P.initialChoices(keptOld.rows), keptOld.listing, placing);
  check("rule 11: felt on a door that can't read its files: no repair, no base forced", row(keptOld.rows, "felt.pack").files[0].state === "unknown" && !rk.baseComes && !P.planWaits(rk));
  // rule 11: the page's base newer than the unit's but its door can't place either (51, build 8): a problem, no base forced
  const stuckWords = "felt.msb can't go in its folder yet: neither the open-field on your OP-1 nor this page's can put it there";
  const n51 = rowsWith(n1Unit(), oldDoor, [], notPlacing, [feltEntry()]);
  const c51 = P.initialChoices(n51.rows); c51.ticked.add("felt.pack");
  const r51 = P.resolve(n51.rows, c51, n51.listing, notPlacing);
  check("rule 11: a page base of 51 on a door that can't place: offered as an update, yet not forced for felt's file", P.updateOffered(n51.rows.base) && !r51.baseComes && r51.baseFor.length === 0 &&
    r51.view.get("base.pack").action === P.ACTION.keep && r51.view.get("base.pack").why === "every pack runs on it", JSON.stringify(r51.view.get("base.pack")));
  check("rule 11: a page base of 51: felt's file a problem, named on its row, never said to follow", r51.problems.length === 1 && /^felt has files for its folder .* no newer open-field that can\. Untick felt\.$/.test(r51.problems[0]) &&
    r51.plan.later.length === 0 && r51.counts.later === 0 && JSON.stringify(r51.stuck) === JSON.stringify([{ id: "felt", files: ["felt/felt.msb"] }]) && P.filesWords(row(n51.rows, "felt.pack"), r51) === stuckWords &&
    !P.changeLines(n51.rows, r51).some((l) => /after the restart/.test(l.text)), JSON.stringify(r51.problems) + " " + P.filesWords(row(n51.rows, "felt.pack"), r51));
  c51.updates.add("base.pack");
  const r51u = P.resolve(n51.rows, c51, n51.listing, notPlacing);
  check("rule 11: a page base of 51 asked for by its own button: it comes, and felt's file is still a problem, not said to follow", r51u.baseComes && r51u.baseFor.length === 0 && r51u.problems.length === 1 && r51u.plan.later.length === 0 && P.filesWords(row(n51.rows, "felt.pack"), r51u) === stuckWords, JSON.stringify(r51u.problems));
  const sameBase = rowsWith(n1Unit(), oldDoor, [], pageBase(N1));
  const cs = P.initialChoices(sameBase.rows); cs.ticked.add("felt.pack");
  const rn = P.resolve(sameBase.rows, cs, sameBase.listing, pageBase(N1));
  check("rule 11: no newer base on the page: a problem, never felt without its file, nothing said to follow", !rn.baseComes && rn.problems.length === 1 && /^felt has files for its folder .* Untick felt\.$/.test(rn.problems[0]) &&
    rn.plan.later.length === 0 && P.filesWords(row(sameBase.rows, "felt.pack"), rn) === stuckWords, JSON.stringify(rn.problems));
  // entries whose files break the rules: left out and named
  const badOnes = [
    ["outside", { files: [{ path: "a.msb", sha256: MSB, bytes: 10, to: "other/a.msb" }] }],
    ["badto", { files: [{ path: "a.msb", sha256: MSB, bytes: 10, to: "felt/.a" }] }],
    ["oneto", { files: [{ path: "a.msb", sha256: MSB, bytes: 10, to: "felt" }] }],
    ["twice", { files: [{ path: "a.msb", sha256: MSB, bytes: 10, to: "felt/a.msb" }, { path: "b.msb", sha256: MSB, bytes: 10, to: "FELT/A.msb" }] }],
    ["infolder", { files: [{ path: "a.msb", sha256: MSB, bytes: 10, to: "felt/kit" }, { path: "b.wav", sha256: MSB, bytes: 10, to: "felt/kit/a.wav" }] }],
    ["outfolder", { files: [{ path: "b.wav", sha256: MSB, bytes: 10, to: "felt/Kit/a.wav" }, { path: "a.msb", sha256: MSB, bytes: 10, to: "felt/kit" }] }],
    ["hashpath", { files: [{ path: "samples/felt#1.msb", sha256: MSB, bytes: 10, to: "felt/a.msb" }] }],
    ["nine", { files: Array.from({ length: 9 }, (_, i) => ({ path: i + ".msb", sha256: MSB, bytes: 10, to: "felt/" + i + ".msb" })) }],
    ["nohash", { files: [{ path: "a.msb", bytes: 10, to: "felt/a.msb" }] }],
    ["toobig", { files: [{ path: "a.msb", sha256: MSB, bytes: 33554433, to: "felt/a.msb" }] }],
    ["empty", { files: [{ path: "a.msb", sha256: MSB, bytes: 0, to: "felt/a.msb" }] }],
    ["uppath", { files: [{ path: "../a.msb", sha256: MSB, bytes: 10, to: "felt/a.msb" }] }],
    ["extra", { files: [{ path: "a.msb", sha256: MSB, bytes: 10, to: "felt/a.msb", note: "x" }] }],
    ["notalist", { files: { path: "a.msb" } }],
  ].map(([id, more]) => feltEntry(Object.assign({ id, path: id + ".pack", sha256: (id.length % 10).toString().repeat(64) }, more)));
  const followedBad = feltEntry({ id: "fol", path: "fol.pack", follow: "main", commit: undefined, sha256: undefined, bytes: undefined, places: undefined });
  delete followedBad.commit; delete followedBad.sha256; delete followedBad.bytes; delete followedBad.places;
  const goodOnes = [feltEntry({ id: "deep", path: "deep.pack", sha256: "7".repeat(64), files: [{ path: "kits/one.wav", sha256: MSB, bytes: 33554432, to: "felt/kits/one.wav" }] }), feltEntry({ id: "none", path: "none.pack", sha256: "8".repeat(64), files: [] }),
    feltEntry({ id: "near", path: "near.pack", sha256: "9".repeat(64), files: [{ path: "a.msb", sha256: MSB, bytes: 10, to: "felt/kit" }, { path: "b.wav", sha256: MSB, bytes: 10, to: "felt/kit2/a.wav" }] })];
  const LB = readListing(listingOf(N1, FIRST, [...badOnes, ...goodOnes]), OS);
  check("entries whose files break the rules: each left out and named", badOnes.every((e) => !LB.offered.has(e.id) && LB.problems.some((p) => p.startsWith(e.id + ": "))), JSON.stringify(LB.problems));
  check("a file's place that is another's folder, either order, any capitals: named in words", ["infolder", "outfolder"].every((id) => LB.problems.some((p) => p.startsWith(id + ": ") && p.includes("and another inside it, to"))) &&
    LB.problems.some((p) => p.includes('a file goes to "felt/kit" and another inside it, to "felt/Kit/a.wav"')), JSON.stringify(LB.problems.filter((p) => /folder: /.test(p))));
  check("entries whose files keep them: offered (a folder inside, 32 MiB, none at all, a name that only begins the same)", LB.offered.has("deep") && LB.offered.has("none") && LB.offered.has("near"));
  const LF = readListing(listingOf(N1, FIRST, [Object.assign({}, followedBad, { files: [{ path: "a.msb", to: "felt/a.msb", sha256: MSB }] })]), OS);
  check("a followed entry's files name a path and a place only", !LF.offered.has("fol") && LF.problems.some((p) => p.startsWith("fol")), JSON.stringify(LF.problems));
}

// ---------- 8. rule 13: a pack with a new name (made-up entries and fingerprints) ----------

{
  const OLD = "e1".repeat(32), NEW = "e2".repeat(32), GONE = "e3".repeat(32);
  const old = { id: "old name", author: "someone", status: "retired", categories: ["tools"], description: "made up: the old name", path: "old name.pack", sha256: OLD, bytes: 3000, version: 1, firmware: OS, places: 0, needs: [], folders: [] };
  const renamed = { id: "new name", formerly: "old name", author: "someone", status: "listed", categories: ["tools"], description: "made up: the new name", repository: "https://github.com/someone/renamed", commit: LATER,
    path: "new name.pack", sha256: NEW, bytes: 3100, version: 2, firmware: OS, places: 0, needs: [], folders: [] };
  const gone = { ...old, id: "gone", path: "gone.pack", sha256: GONE, description: "made up: retired, no new name" };
  const data = listingOf(R2, LATER, [old, renamed, gone]);
  const hello = { baseVersion: R2.base.version, release: R2.base.release };
  const made = (name, sha, more = {}) => Object.assign({ name, size: 3000, sha256: sha, isPack: true, sizeUnknown: false, nameCut: false }, more);
  const files = [unitFile("base.pack", R2, "base"), made("old name.pack", OLD), made("gone.pack", GONE), unitFile("wink.pack", N1, "wink"), made("mine.pack", "e4".repeat(32))];
  const { listing, rows } = rowsFor(data, files, hello, pageBase(R2));
  const oldRow = row(rows, "old name.pack");
  check("the old name's file is shown as the old name of the new pack", oldRow.kind === "other" && oldRow.formerOf === "new name" && oldRow.formerId === "old name" &&
    P.otherWords(oldRow) === "old name, the old name of new name", P.otherWords(oldRow));
  check("a retired pack's file is no example: no longer in the listing; an example, a file it does not know and a left-out name keep their words",
    P.otherWords(row(rows, "gone.pack")) === "gone, no longer in the listing" && P.otherWords(row(rows, "wink.pack")) === "wink, an example for pack authors" &&
    P.otherWords(row(rows, "mine.pack")) === "not in the listing" && P.otherWords({ state: P.STATE.leftOut }) === "left out at the start",
    [P.otherWords(row(rows, "gone.pack")), P.otherWords(row(rows, "wink.pack")), P.otherWords(row(rows, "mine.pack"))].join(" | "));
  const choices = P.initialChoices(rows);
  const r0 = P.resolve(rows, choices, listing, pageBase(R2));
  check("with the new pack not ticked the old file stays, and may be taken off alone", choices.ticked.has("old name.pack") && r0.view.get("old name.pack").action === P.ACTION.keep &&
    !r0.view.get("old name.pack").locked && !P.planWaits(r0) && P.otherSource(oldRow, r0.view.get("old name.pack")) === "comes off when new name goes on");
  choices.ticked.add("new name.pack");
  const r1 = P.resolve(rows, choices, listing, pageBase(R2));
  const v1 = r1.view.get("old name.pack");
  check("ticking the new pack takes the old file off in the same change, before the new one goes on", r1.plan.remove.join() === "old name.pack" &&
    r1.plan.send.map((s) => s.name).join() === "new name.pack" && v1.action === P.ACTION.remove && v1.locked && !v1.ticked && v1.why === "new name takes its place: it's the pack's new name",
    JSON.stringify(r1.plan.remove) + JSON.stringify(r1.plan.send.map((s) => s.name)));
  check("the old file is not offered to keep then, whatever its tick", choices.ticked.has("old name.pack") && P.otherSource(oldRow, v1) === "new name takes its place" &&
    r1.counts.packsAfter === 5 && JSON.stringify(P.changeLines(rows, r1)) === JSON.stringify([{ sign: "+", text: "new name" }, { sign: "−", text: "old name" }]), JSON.stringify(P.changeLines(rows, r1)));
  choices.ticked.delete("new name.pack");
  check("unticking the new pack again leaves the old file as it was", P.resolve(rows, choices, listing, pageBase(R2)).view.get("old name.pack").action === P.ACTION.keep);
  choices.ticked.delete("old name.pack");
  const own = P.resolve(rows, choices, listing, pageBase(R2)).view.get("old name.pack");
  check("the old file taken off by the owner alone: its own removal, with no word of the new pack", own.action === P.ACTION.remove && !own.locked &&
    P.otherSource(oldRow, own) === "source unknown to this page", P.otherSource(oldRow, own));
  choices.ticked.add("old name.pack");
  // the old pack found by another file name: its name in other capitals, its header's name, or its fingerprint
  for (const [what, f] of [["its name in other capitals", made("Old Name.pack", "e5".repeat(32))], ["its header's name", made("saved.pack", "e6".repeat(32), { headerVersion: 1, headerName: "old name", headerOsId: null })],
    ["its fingerprint", made("renamed by hand.pack", OLD)]]) {
    const seen = rowsFor(data, [unitFile("base.pack", R2, "base"), f], hello, pageBase(R2));
    const c = P.initialChoices(seen.rows);
    c.ticked.add("new name.pack");
    const r = P.resolve(seen.rows, c, seen.listing, pageBase(R2));
    check("the old pack found by " + what + " comes off with the new one", r.plan.remove.join() === f.name && r.plan.send.map((s) => s.name).join() === "new name.pack", JSON.stringify(r.plan.remove));
  }
  // both on the unit: the old one comes off at once, the new one stays
  const both = rowsFor(data, [unitFile("base.pack", R2, "base"), made("old name.pack", OLD), made("new name.pack", NEW, { size: 3100 })], hello, pageBase(R2));
  const rb = P.resolve(both.rows, P.initialChoices(both.rows), both.listing, pageBase(R2));
  check("both on the unit: the old file comes off, nothing is sent", row(both.rows, "new name.pack").state === P.STATE.on && rb.plan.remove.join() === "old name.pack" && rb.plan.send.length === 0 &&
    rb.view.get("old name.pack").locked, JSON.stringify(rb.plan));
  // a file picked on the computer that is the new pack
  const picked = { name: "new name", file: "new name.pack", version: 3, needs: [], level: null, size: 3200, sha256: "e7".repeat(32), data: new Uint8Array(3200), from: "build.pack" };
  const rp = P.resolve(rows, P.initialChoices(rows), listing, pageBase(R2), [picked]);
  check("a picked file of the new pack takes the old file off too", rp.plan.remove.join() === "old name.pack" && rp.plan.send.map((s) => s.name).join() === "new name.pack", JSON.stringify(rp.plan));
  // the file's own header decides, then its known fingerprint; its name only when neither says which pack it is
  for (const [what, f] of [["its header names another pack", made("old name.pack", "e8".repeat(32), { headerVersion: 1, headerName: "mine", headerOsId: null })],
    ["its header names another pack, its fingerprint the old one", made("old name.pack", OLD, { headerVersion: 1, headerName: "mine", headerOsId: null })],
    ["no header, its fingerprint another pack's", made("old name.pack", GONE)]]) {
    const seen = rowsFor(data, [unitFile("base.pack", R2, "base"), f], hello, pageBase(R2));
    const c = P.initialChoices(seen.rows);
    c.ticked.add("new name.pack");
    const r = P.resolve(seen.rows, c, seen.listing, pageBase(R2));
    check("a file named as the old pack is not taken for it when " + what, row(seen.rows, "old name.pack").formerOf === null && r.plan.remove.length === 0 &&
      !r.view.get("old name.pack").locked && r.plan.send.map((s) => s.name).join() === "new name.pack", JSON.stringify(r.plan.remove));
  }
  // a file picked on the computer that is the old pack: never beside the new one
  const oldPicked = { name: "old name", file: "old name.pack", version: 1, needs: [], level: null, size: 3000, sha256: "e9".repeat(32), data: new Uint8Array(3000), from: "old build.pack" };
  const pc = P.initialChoices(rows);
  const alone = P.resolve(rows, pc, listing, pageBase(R2), [oldPicked]);
  check("the old pack picked with the new one not ticked: it takes the old file's place, as any picked file", alone.problems.length === 0 &&
    alone.plan.send.map((s) => s.name + ":" + s.kind).join() === "old name.pack:picked", JSON.stringify(alone.problems) + JSON.stringify(alone.plan.send.map((s) => s.name)));
  pc.ticked.add("new name.pack");
  const withNew = P.resolve(rows, pc, listing, pageBase(R2), [oldPicked]);
  check("the old pack picked with the new one ticked: a problem, so nothing is sent", withNew.problems.includes("The file old name.pack you picked is old name, the old name of new name, and the two can't run together. Leave it out, or untick new name."),
    JSON.stringify(withNew.problems));
  const bothPicked = P.resolve(both.rows, P.initialChoices(both.rows), both.listing, pageBase(R2), [oldPicked]);
  check("the old pack picked with the new one on the unit: a problem too", bothPicked.problems.some((p) => /the old name of new name/.test(p)), JSON.stringify(bothPicked.problems));
  // packs without a new name keep their words: a listed pack's or the base's file under another name is not "no longer in the listing"
  const elsewhere = rowsFor(listingOf(R2, LATER), [unitFile("base.pack", R2, "base"), { ...unitFile("lfo.pack", R2, "lfo"), name: "my lfo.pack" }, { ...unitFile("base.pack", R2, "base"), name: "my base.pack" }],
    hello, pageBase(R2));
  check("a listed pack's or the base's file under another name keeps its words", P.otherWords(row(elsewhere.rows, "my lfo.pack")) === "lfo, an example for pack authors" &&
    P.otherWords(row(elsewhere.rows, "my base.pack")) === "base, an example for pack authors" && row(elsewhere.rows, "my lfo.pack").formerOf === null,
    [P.otherWords(row(elsewhere.rows, "my lfo.pack")), P.otherWords(row(elsewhere.rows, "my base.pack"))].join(" | "));
}

// ---------- what's new: the rows with an update out, their notes, and the head line's words ----------

{
  const data = listingOf(R2, LATER, [], { lfo: [{ version: 8, sha256: N1.lfo.sha256 }] });
  const files = [unitFile("base.pack", N1, "base"), unitFile("lfo.pack", N1, "lfo"), unitFile("sidechain.pack", R2, "sidechain"),
    { name: "fx train.pack", size: 2130, sha256: N1.wink.sha256, isPack: true }];
  const { rows } = rowsFor(data, files, { baseVersion: 17, release: "0.3" }, pageBase(R2));
  const lfoNotes = [{ version: 9, date: "2026-12-02", release: null, items: ["nine"] }, { version: 8, date: null, release: null, items: ["eight"] }, { version: 7, date: null, release: null, items: ["seven"] }];
  const baseNotes = [{ version: 21, date: null, release: "0.6", items: ["b21"] }, { version: 18, date: null, release: null, items: ["b18"] }, { version: 17, date: null, release: "0.3", items: ["b17"] }];
  const news = P.newsRows(rows, new Map([["lfo.pack", lfoNotes], [P.BASE, baseNotes]]));
  check("what's new: the base first, then lfo; not a pack on its version, not a different file of no known version", news.map((n) => n.key).join(",") === "base.pack,lfo.pack", JSON.stringify(news.map((n) => n.key)));
  check("what's new: the base's row in releases, its notes after the unit's base up to the page's",
    JSON.stringify(news[0]) === JSON.stringify({ key: "base.pack", kind: "base", id: "open-field", from: 17, to: 21, fromWords: "0.3", toWords: "0.6", changes: baseNotes.slice(0, 2) }), JSON.stringify(news[0]));
  check("what's new: a pack's row in versions, its notes after the unit's version only",
    JSON.stringify(news[1]) === JSON.stringify({ key: "lfo.pack", kind: "listed", id: "lfo", from: 8, to: 9, fromWords: "v8", toWords: "v9", changes: lfoNotes.slice(0, 1) }), JSON.stringify(news[1]));
  const bare = P.newsRows(rows, new Map());
  check("what's new: notes not known are none, the rows the same", bare.length === 2 && bare.every((n) => Array.isArray(n.changes) && n.changes.length === 0));
  check("what's new: the default map is empty", P.newsRows(rows).length === 2);
  // a base on the unit with no release said: "?"; a different file of a known lower version counts, a higher or equal one not
  const fake = (k, state, unitVersion, offerVersion) => ({ key: k, kind: "listed", entry: { id: k.replace(/\.pack$/, "") }, state, unitVersion, offerVersion });
  const made = { base: { key: P.BASE, kind: "base", state: P.STATE.update, unitVersion: 30, unitRelease: null, offerVersion: 31, offerRelease: "0.9" },
    listed: [fake("a.pack", P.STATE.different, 3, 5), fake("b.pack", P.STATE.different, 6, 5), fake("c.pack", P.STATE.different, 5, 5), fake("d.pack", P.STATE.on, 5, 5),
      fake("e.pack", P.STATE.update, 2, 4), fake("f.pack", P.STATE.absent, null, 4), fake("g.pack", P.STATE.different, null, 4)], others: [] };
  const mn = P.newsRows(made, new Map());
  check("what's new: a different file of a known lower version is in, in the listing's order; higher, equal, on, absent and unknown are not",
    mn.map((n) => n.key).join(",") === "base.pack,a.pack,e.pack", JSON.stringify(mn.map((n) => n.key)));
  check("what's new: a base whose release the unit doesn't say reads ?", mn[0].fromWords === "?" && mn[0].toWords === "0.9");
  check("what's new: no row when the base is on and no pack is behind", P.newsRows({ base: { key: P.BASE, state: P.STATE.on }, listed: [made.listed[3]], others: [] }).length === 0);
  check("what's new: no row when the base's state is different", P.newsRows({ base: { key: P.BASE, state: P.STATE.different, unitVersion: 30, offerVersion: 31 }, listed: [], others: [] }).length === 0);
  const words = (base, packs) => P.newsWords([...(base ? [{ kind: "base" }] : []), ...Array.from({ length: packs }, () => ({ kind: "listed" }))]);
  check("what's new's words: the base and packs", words(true, 4) === "open-field and 4 packs have updates out" && words(true, 1) === "open-field and 1 pack have updates out", words(true, 4) + " / " + words(true, 1));
  check("what's new's words: the base alone, packs alone", words(true, 0) === "open-field has an update out" && words(false, 1) === "1 pack has an update out" && words(false, 3) === "3 packs have updates out");
  check("what's new's words: nothing for none", words(false, 0) === "" && P.newsWords(undefined) === "");
  check("what's new's words: from newsRows", P.newsWords(news) === "open-field and 1 pack have updates out" && P.newsWords(mn) === "open-field and 2 packs have updates out");
}

// ---------- 9. rule 14: a change over the door's caps goes in two goes, never refused (made-up entries) ----------

{
  const shaOf = (id) => createHash("sha256").update("made up " + id).digest("hex");
  const made = (id, more = {}) => Object.assign({ id, author: "someone", status: "listed", categories: ["tools"], description: "made up: " + id, repository: "https://github.com/someone/made-up", commit: LATER,
    path: id + ".pack", sha256: shaOf(id), bytes: 1000, version: 1, firmware: OS, places: 0, needs: ["base"], folders: [] }, more);
  const ids = (n, from = 0) => Array.from({ length: n }, (_, i) => "p" + String(from + i).padStart(2, "0"));
  const onUnit = (name, sha = shaOf(name), size = 1000) => ({ name, size, sha256: sha, isPack: true, sizeUnknown: false, nameCut: false });
  const examples = () => [unitFile("wink.pack", N1, "wink"), unitFile("yoyo.pack", N1, "yoyo"), unitFile("list.pack", N1, "list")];
  const door = (most, more = {}) => Object.assign({ baseVersion: 17, release: "0.3", packsMost: 128, maxWaiting: most, maxRemovals: most }, more);
  // forty packs to add, p05 needing p38, the page's base 21 coming to a unit on 17
  const forty = ids(40).map((id) => made(id, id === "p05" ? { needs: ["base", "p38"] } : {}));
  const data = listingOf(R2, LATER, forty);
  const unit17 = [unitFile("base.pack", N1, "base"), ...examples()];
  const tickAll = (rows) => { const c = P.initialChoices(rows); for (const id of ids(40)) c.ticked.add(id + ".pack"); c.updates.add("base.pack"); return c; };
  const at32 = rowsFor(data, unit17, door(32), pageBase(R2));
  check("rule 14: the door's caps read from hello, 32 when it says none", at32.rows.maxWaiting === 32 && at32.rows.maxRemovals === 32 &&
    rowsFor(data, unit17, { baseVersion: 17, release: "0.3" }, pageBase(R2)).rows.maxWaiting === P.MOST_WAITING && P.MOST_WAITING === 32 && P.MOST_REMOVALS === 32);
  const r = P.resolve(at32.rows, tickAll(at32.rows), at32.listing, pageBase(R2));
  const adds = r.plan.send.filter((s) => s.kind === P.ACTION.add);
  check("rule 14: 40 adds on a door of 32 with the base coming: no problem, the first go the base (last) and 31 files", r.problems.length === 0 && r.baseComes &&
    r.plan.send.length === 32 && adds.length === 31 && r.plan.send[31].name === "base.pack", JSON.stringify(r.problems) + " " + r.plan.send.length);
  check("rule 14: the rest holds 9, in the list's order, p38 in the first go before p05 which needs it", r.plan.next.send.length === 9 && r.plan.next.counts.added === 9 &&
    r.plan.next.ids.join() === [...ids(8, 30), "p39"].join() && adds.some((s) => s.id === "p38") && adds.some((s) => s.id === "p05"), r.plan.next.ids.join());
  check("rule 14: the counts are the whole change's", r.counts.added === 40 && r.counts.packsAfter === 44 && P.wholePlan(r.plan).send.length === 41 && P.nextWaits(r.plan.next));
  check("rule 14: a row of the rest says it goes on right after the restart; one of the first go says nothing", r.view.get("p39.pack").next === true && !r.view.get("p00.pack").next &&
    P.nextWords(row(at32.rows, "p39.pack"), r) === "goes on in a second go, right after the restart" && P.nextWords(row(at32.rows, "p00.pack"), r) === "", P.nextWords(row(at32.rows, "p39.pack"), r));
  const lines = P.changeLines(at32.rows, r);
  check("rule 14: the bar names the rest as right after the restart", lines.length === 41 && lines.filter((l) => l.text.endsWith(", right after the restart")).length === 9 &&
    lines.some((l) => l.sign === "+" && l.text === "p39, right after the restart"), JSON.stringify(lines.slice(-3)));
  check("rule 14: the words before the send", P.goesWords(at32.rows, r) === "Your OP-1 takes 32 files and 32 removals in one change, so this goes in two goes: the base and 31 files now, then 9 files right after it restarts. It asks for T1 each time.",
    P.goesWords(at32.rows, r));
  const rec = P.nextRecord(r);
  check("rule 14: the record keeps the rest by its ids", JSON.stringify(rec) === JSON.stringify({ add: [...ids(8, 30), "p39"], update: [], picked: [], remove: [], repair: [] }), JSON.stringify(rec));
  // after the restart: the unit on the page's base with the first go's files, its door now saying 128
  const back = [unitFile("base.pack", R2, "base"), ...examples(), ...adds.map((s) => onUnit(s.name, s.sha256, s.bytes))];
  const second = rowsFor(data, back, door(128, { baseVersion: R2.base.version, release: R2.base.release }), pageBase(R2));
  const c2 = P.nextChoices(second.rows, rec);
  const r2 = P.resolve(second.rows, c2, second.listing, pageBase(R2));
  check("rule 14: the rest ticked again after the restart is the second go: its 9 adds, no base, nothing left", r2.problems.length === 0 && !r2.baseComes && !P.nextWaits(r2.plan.next) &&
    r2.plan.send.map((s) => s.id).join() === rec.add.join() && r2.plan.remove.length === 0, r2.plan.send.map((s) => s.id).join());
  check("rule 14: nextChoices with no rest is the page's start", [...P.nextChoices(second.rows, null).ticked].join() === [...P.initialChoices(second.rows).ticked].join());
  // the same on a door of 128: one go
  const at128 = rowsFor(data, unit17, door(128), pageBase(R2));
  const one = P.resolve(at128.rows, tickAll(at128.rows), at128.listing, pageBase(R2));
  check("rule 14: the same on a door of 128: one go of 41, no rest, no words, no record of a rest", one.problems.length === 0 && one.plan.send.length === 41 && !P.nextWaits(one.plan.next) &&
    one.plan.next.send.length === 0 && P.goesWords(at128.rows, one) === "" && P.nextRecord(one) === null && !one.view.get("p39.pack").next && P.changeLines(at128.rows, one).length === 41);

  // forty removals on a door of 32 (and an old name, rule 13, among them): a first go of removals alone
  const OLD = shaOf("old name"), NEWN = shaOf("new name");
  const old = made("old name", { status: "retired", sha256: OLD, repository: undefined, commit: undefined }), renamed = made("new name", { formerly: "old name", sha256: NEWN });
  const offData = listingOf(N1, FIRST, [...ids(20).map((id) => made(id)), old, renamed]);
  const crowded = [...n1Unit(), ...Array.from({ length: 39 }, (_, i) => onUnit("x" + String(i).padStart(2, "0") + ".pack")), onUnit("old name.pack", OLD)];
  const off = rowsFor(offData, crowded, door(32, { packsMost: 128 }), pageBase(N1));
  const co = P.initialChoices(off.rows);
  for (let i = 0; i < 39; i++) co.ticked.delete("x" + String(i).padStart(2, "0") + ".pack");
  co.ticked.add("new name.pack");
  const ro = P.resolve(off.rows, co, off.listing, pageBase(N1));
  check("rule 14: 40 removals on a door of 32: no problem, 32 now and 8 right after the restart", ro.problems.length === 0 && ro.plan.remove.length === 32 && ro.plan.next.remove.length === 8 &&
    ro.plan.next.counts.removed === 8 && P.changeLines(off.rows, ro).filter((l) => l.sign === "−" && l.text.endsWith(", right after the restart")).length === 8, JSON.stringify(ro.problems) + " " + ro.plan.remove.length);
  check("rule 14: the removals over the cap: the first go takes them alone, the old name first; its new pack in the rest", ro.plan.remove.includes("old name.pack") && ro.plan.send.length === 0 &&
    ro.plan.place.length === 0 && ro.plan.next.send.map((s) => s.id).join() === "new name" && ro.goes === 2, JSON.stringify(ro.plan.next.remove));
  check("rule 14: a removal of the rest is said on its row", ro.view.get("x38.pack").next === true && P.nextWords(row(off.rows, "x38.pack"), ro) === "comes off in a second go, right after the restart");
  const roRec = P.nextRecord(ro);
  const left = crowded.filter((f) => !ro.plan.remove.includes(f.name));
  const offBack = rowsFor(offData, [...left, ...ro.plan.send.map((s) => onUnit(s.name, s.sha256, s.bytes))], door(32), pageBase(N1));
  const ro2 = P.resolve(offBack.rows, P.nextChoices(offBack.rows, roRec), offBack.listing, pageBase(N1));
  check("rule 14: after the restart the 8 removals and the new pack are the second go, and the last", ro2.problems.length === 0 && ro2.plan.remove.slice().sort().join() === roRec.remove.slice().sort().join() &&
    ro2.plan.send.map((s) => s.id).join() === "new name" && !P.nextWaits(ro2.plan.next) && ro2.goes === 1, JSON.stringify(ro2.plan.remove));
  // forty removals and five adds on a door of 32: the first go is the 32 removals alone, never more room than the unit holds now
  const ca = P.initialChoices(off.rows);
  for (let i = 0; i < 39; i++) ca.ticked.delete("x" + String(i).padStart(2, "0") + ".pack");
  ca.ticked.delete("old name.pack");
  for (const id of ids(5)) ca.ticked.add(id + ".pack");
  const rs = P.resolve(off.rows, ca, off.listing, pageBase(N1));
  check("rule 14: 40 removals and 5 adds on a door of 32: the first go 32 removals only, the rest 8 removals and the 5 adds, two goes", rs.problems.length === 0 &&
    rs.plan.remove.length === 32 && rs.plan.send.length === 0 && rs.plan.place.length === 0 && rs.plan.next.remove.length === 8 && rs.plan.next.send.length === 5 && rs.goes === 2 &&
    P.goesWords(off.rows, rs) === "Your OP-1 takes 32 files and 32 removals in one change, so this goes in two goes: 32 packs taken off now, then 5 files and 8 packs taken off right after it restarts. It asks for T1 each time.",
    rs.goes + " " + P.goesWords(off.rows, rs));
  // the same with the page's base asked for: it waits in the rest, and the record names it to come after the restart
  const withBase = rowsFor(offData, crowded, door(32), pageBase(R2));
  const cb = P.initialChoices(withBase.rows);
  for (let i = 0; i < 39; i++) cb.ticked.delete("x" + String(i).padStart(2, "0") + ".pack");
  cb.updates.add("base.pack");
  const rbs = P.resolve(withBase.rows, cb, withBase.listing, pageBase(R2));
  const rbsRec = P.nextRecord(rbs);
  check("rule 14: removals over the cap with the base: the base in the rest, kept last, named in the record and asked again after the restart",
    rbs.baseComes && rbs.plan.send.length === 0 && rbs.plan.next.send[rbs.plan.next.send.length - 1].name === "base.pack" && rbsRec.update.includes("base") &&
    P.nextChoices(withBase.rows, rbsRec).updates.has("base.pack") && P.changeLines(withBase.rows, rbs).some((l) => l.text === "base 17 → 21, right after the restart"), JSON.stringify(rbsRec));

  // the goes counted: 70 adds on a door of 32, the base's update not pressed: the door stays at 32, three goes
  const seventy = ids(70).map((id) => made(id));
  const data70 = listingOf(N1, FIRST, seventy);
  const r70rows = rowsFor(data70, n1Unit(), door(32), pageBase(N1));
  const c70 = P.initialChoices(r70rows.rows);
  for (const id of ids(70)) c70.ticked.add(id + ".pack");
  const r70 = P.resolve(r70rows.rows, c70, r70rows.listing, pageBase(N1));
  check("rule 14: 70 adds on a door of 32 with no base update: three goes, said so", r70.problems.length === 0 && r70.goes === 3 && r70.plan.send.length === 32 && r70.plan.next.send.length === 38 &&
    P.goesWords(r70rows.rows, r70) === "Your OP-1 takes 32 files and 32 removals in one change, so this goes in three goes: 32 files now, then 38 files over the next two goes, each right after a restart. It asks for T1 each time." &&
    P.nextWords(row(r70rows.rows, "p69.pack"), r70) === "goes on in a later go, right after a restart", P.goesWords(r70rows.rows, r70));
  // after the first go: its record's rest is 38, the door still at 32: this go makes a rest of its own, go 2 of 3
  const after70 = rowsFor(data70, [...n1Unit(), ...r70.plan.send.map((s) => onUnit(s.name, s.sha256, s.bytes))], door(32), pageBase(N1));
  const r70b = P.resolve(after70.rows, P.nextChoices(after70.rows, P.nextRecord(r70)), after70.listing, pageBase(N1));
  check("rule 14: the second of three goes: 32 now, 6 after, its words go 2 of 3; the last one's 'the rest'", r70b.goes === 2 && r70b.plan.send.length === 32 && r70b.plan.next.send.length === 6 &&
    P.restGoWords(2, r70b) === "The first go is on your OP-1. Now go 2 of 3: nothing changes until you press T1 on your OP-1 again." &&
    P.restGoWords(3, { goes: 1 }) === "The first two goes are on your OP-1. Now the rest: nothing changes until you press T1 on your OP-1 again." &&
    P.restGoWords(2, { goes: 1 }) === "The first go is on your OP-1. Now the rest: nothing changes until you press T1 on your OP-1 again.", P.restGoWords(2, r70b));
  // with the base's update, a page base whose door takes 128 (CAPS_BASE): the base and 31 now, the 39 others in one go after it
  const big = Object.assign(pageBase(R2), { version: P.CAPS_BASE });
  const r70u = rowsFor(data70, n1Unit(), door(32), big);
  const c70u = P.initialChoices(r70u.rows);
  for (const id of ids(70)) c70u.ticked.add(id + ".pack");
  c70u.updates.add("base.pack");
  const r70x = P.resolve(r70u.rows, c70u, r70u.listing, big);
  check("rule 14: the same with the base update to a base of CAPS_BASE: two goes", P.CAPS_BASE === 64 && r70x.goes === 2 && r70x.plan.send.length === 32 && r70x.plan.next.send.filter((s) => s.kind === P.ACTION.add).length === 39 &&
    /so this goes in two goes: the base and 31 files now, then /.test(P.goesWords(r70u.rows, r70x)), r70x.goes + " " + P.goesWords(r70u.rows, r70x));
  const r70y = P.resolve(rowsFor(data70, n1Unit(), door(32), pageBase(R2)).rows, c70u, r70u.listing, pageBase(R2));
  check("rule 14: a page base before CAPS_BASE keeps 32 after it: three goes", r70y.goes === 3 && P.baseCaps(pageBase(R2)).maxWaiting === 32 && P.baseCaps(big).maxRemovals === 128, String(r70y.goes));
  check("rule 14: the goes named", P.goesName(2) === "two goes" && P.goesName(3) === "three goes" && P.goesName(12) === "12 goes");

  // a pack with its folder files never goes apart from them: 28 packs, felt with 4 files, then 2 packs, on a door of 32
  const MSB = "ab".repeat(32);
  const felt = made("felt", { folders: [{ name: "felt", place: "felt" }], files: ["a", "b", "c", "d"].map((x) => ({ path: x + ".msb", sha256: MSB, bytes: 10, to: "felt/" + x + ".msb" })) });
  const feltData = listingOf(N1, FIRST, [...ids(28).map((id) => made(id)), felt, ...ids(2, 28).map((id) => made(id))]);
  const fr = rowsFor(feltData, n1Unit(), door(32, { canPlace: true }), pageBase(N1));
  const cf = P.initialChoices(fr.rows);
  for (const id of [...ids(30), "felt"]) cf.ticked.add(id + ".pack");
  const rf = P.resolve(fr.rows, cf, fr.listing, pageBase(N1));
  check("rule 14: felt and its 4 files never split: all in the rest, the two packs after it in the first go", rf.problems.length === 0 && rf.plan.send.length === 30 && rf.plan.place.length === 0 &&
    !rf.plan.send.some((s) => s.id === "felt") && rf.plan.next.send.map((s) => s.id).join() === "felt" && rf.plan.next.place.length === 4 && rf.plan.next.place.every((p) => p.id === "felt") &&
    rf.plan.next.counts.files === 4 && rf.plan.send.some((s) => s.id === "p29"), rf.plan.next.send.map((s) => s.id).join() + " " + rf.plan.place.length);
  const feltLines = P.changeLines(fr.rows, rf).filter((l) => l.text.endsWith(", right after the restart")).map((l) => l.text);
  check("rule 14: felt and its files named as right after the restart", feltLines.join("|") === ["felt", ...["a", "b", "c", "d"].map((x) => x + ".msb in the felt folder")].map((t) => t + ", right after the restart").join("|"), feltLines.join("|"));
  cf.ticked.delete("p00.pack");
  cf.ticked.delete("p01.pack");
  cf.ticked.delete("p02.pack");
  const rf2 = P.resolve(fr.rows, cf, fr.listing, pageBase(N1));
  check("rule 14: three packs fewer (27 and felt's 5 files): felt and its files in the one go", !P.nextWaits(rf2.plan.next) && rf2.plan.send.length === 28 && rf2.plan.place.length === 4);
}

console.log((failed ? "FAILED: " : "OK: ") + passed + " passed, " + failed + " failed");
process.exitCode = failed ? 1 : 0;

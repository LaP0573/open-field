// Checks ble.mjs, the install page's Bluetooth MIDI io for the door, with no unit and no Bluetooth:
//
//   node builder/validate-ble.mjs
//
// Against a simulated navigator.bluetooth (a unit whose characteristic records each write, refuses a write longer than
// its packet size as the browser does, sends notifications, drops its connection and comes back):
// - the packet size found by trying 244, 182, 128, 64, and maxMessage following it;
// - one message a packet, byte for byte as Bluetooth MIDI frames it; a message too long for one packet refused, never split;
//   only the identity request and the door's messages carried;
// - incoming SysEx in one packet and spread over three read whole; MIDI clock (F8) between and inside packets dropped;
// - writes in the order sent, never two at once; a failed write reported;
// - release (notifications stopped, connection closed, the device kept), letGo staying on the page, reconnect to the same
//   device without asking the owner to pick it again, and giving up after its limit;
// - DoorClient over this io: hello unanswered, then the identity request answered: "no door";
// - the install page (index.html): its Bluetooth button and its words, the pick asked inside the click, and its
//   Bluetooth part lifted out of the page and run here: a restart followed on the page to the check after it.
// A clock that jumps to each timer keeps the two-second waits instant. Exit 0 when every check passes.
import { readFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import * as B from "./ble.mjs";
import * as D from "./door.mjs";

const here = dirname(fileURLToPath(import.meta.url));

let passed = 0, failed = 0;
function check(what, ok, more = "") {
  if (ok) passed++;
  else { failed++; console.log("FAIL  " + what + (more ? "  " + more : "")); }
}
const hex = (b) => D.toHex(b);
const same = (a, b) => a.length === b.length && a.every((x, i) => x === b[i]);
const ticks = async (n = 20) => { for (let i = 0; i < n; i++) await Promise.resolve(); };

// A clock that jumps to its next timer a real millisecond after it is set, once every promise before it has settled.
function fastClock(start = 0) {
  const c = { t: start, timers: new Map(), seq: 0, scheduled: false };
  const kick = () => { if (!c.scheduled && c.timers.size) { c.scheduled = true; setTimeout(fire, 1); } };
  function fire() {
    c.scheduled = false;
    let first = null;
    for (const x of c.timers.values()) if (!first || x.due < first.due || (x.due === first.due && x.id < first.id)) first = x;
    if (first) {
      c.timers.delete(first.id);
      if (first.due > c.t) c.t = first.due;
      first.fn();
    }
    kick();
  }
  c.now = () => c.t;
  c.setTimer = (fn, ms) => { const id = ++c.seq; c.timers.set(id, { id, due: c.t + Math.max(0, ms), fn }); kick(); return id; };
  c.clearTimer = (id) => { c.timers.delete(id); };
  return c;
}

function err(name, message) { const e = new Error(message); e.name = name; return e; }

// The simulated navigator.bluetooth with one unit. unit.limit: the longest packet its link carries.
function fakeBluetooth(clock, { limit = 244, answerIdentity = true, hears = null } = {}) {
  const bt = { requests: 0, options: null, writes: [], concurrent: 0, overlaps: 0, failNext: false, characteristics: [] };
  const listeners = new Map();
  const fire = (type) => { for (const f of listeners.get(type) || []) f({ type, target: dev }); };
  const dev = {
    name: "OP-1 field (simulated)", limit, away: false, connects: 0,
    addEventListener(type, f) { if (!listeners.has(type)) listeners.set(type, new Set()); listeners.get(type).add(f); },
    removeEventListener(type, f) { const s = listeners.get(type); if (s) s.delete(f); },
    gatt: {
      connected: false,
      async connect() {
        dev.connects++;
        await ticks(3);
        if (dev.away) throw err("NetworkError", "Connection attempt failed.");
        dev.gatt.connected = true;
        return server;
      },
      disconnect() { if (!dev.gatt.connected) return; dev.gatt.connected = false; if (dev.char) dev.char.notifying = false; queueMicrotask(() => fire("gattserverdisconnected")); },
    },
    char: null,
    // the unit's side: the connection ends (it restarts), and it is away until back() is called
    drop() { dev.away = true; dev.gatt.connected = false; if (dev.char) dev.char.notifying = false; fire("gattserverdisconnected"); },
    back() { dev.away = false; },
    // the unit sends packets as notifications
    notify(packets) { for (const p of packets) dev.char.emit(p); },
  };
  const server = {
    async getPrimaryService(uuid) {
      await ticks(2);
      if (uuid !== B.BLE_MIDI_SERVICE) throw err("NotFoundError", "No Services matching UUID found in Device.");
      return {
        async getCharacteristic(u) {
          await ticks(2);
          if (u !== B.BLE_MIDI_CHARACTERISTIC) throw err("NotFoundError", "No Characteristics matching UUID found.");
          dev.char = makeCharacteristic();
          bt.characteristics.push(dev.char);
          return dev.char;
        },
      };
    },
  };
  function makeCharacteristic() {
    const ls = new Set();
    const c = {
      notifying: false, value: null, properties: { writeWithoutResponse: true, notify: true, read: true },
      addEventListener(type, f) { if (type === "characteristicvaluechanged") ls.add(f); },
      removeEventListener(type, f) { if (type === "characteristicvaluechanged") ls.delete(f); },
      listenerCount: () => ls.size,
      async startNotifications() { await ticks(2); if (!dev.gatt.connected) throw err("NetworkError", "GATT Server is disconnected."); c.notifying = true; return c; },
      async stopNotifications() { await ticks(1); c.notifying = false; return c; },
      async writeValueWithoutResponse(value) {
        const b = Uint8Array.from(value instanceof Uint8Array ? value : new Uint8Array(value.buffer ?? value, value.byteOffset ?? 0, value.byteLength));
        bt.concurrent++;
        if (bt.concurrent > 1) bt.overlaps++;
        try {
          await ticks(1 + Math.floor(Math.random() * 6));
          if (!dev.gatt.connected || dev.char !== c) throw err("NetworkError", "GATT Server is disconnected. Cannot perform GATT operations.");
          if (b.length > dev.limit) throw err("NotSupportedError", "GATT operation failed for unknown reason.");
          if (bt.failNext) { bt.failNext = false; throw err("NetworkError", "GATT operation failed for unknown reason."); }
          bt.writes.push({ bytes: b, char: c });
          unitHears(b);
        } finally {
          bt.concurrent--;
        }
      },
      emit(p) {
        if (!c.notifying) return;
        c.value = new DataView(Uint8Array.from(p).buffer);
        for (const f of ls) f({ type: "characteristicvaluechanged", target: c });
      },
    };
    return c;
  }
  // The unit's firmware in this model: it answers the identity request (one whole packet) and nothing else; hears(p),
  // when given, answers first (a door: section 8), true when it took the packet.
  function unitHears(p) {
    if (hears && hears(p)) return;
    if (!answerIdentity) return;
    const msg = [0xF0, ...p.subarray(3, p.length - 2), 0xF7];
    if (p.length === 9 && same(msg, D.IDENTITY_REQUEST)) {
      const reply = [0xF0, 0x7E, 0x7F, 0x06, 0x02, 0x7D, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0xF7];
      queueMicrotask(() => dev.notify([B.framePacket(reply, clock.now())]));
    }
  }
  bt.requestDevice = async (options) => { bt.requests++; bt.options = options; await ticks(1); return dev; };
  bt.dev = dev;
  return bt;
}

function doorMessage(length, command = D.CMD.data) {
  const m = new Uint8Array(length).fill(0x11);
  m.set(D.HEADER, 0);
  m[4] = command;
  m[5] = 0x01;
  m[length - 1] = 0xF7;
  return m;
}

async function openIo(options = {}) {
  const clock = options.clock ?? fastClock(options.start ?? 0);
  const bt = fakeBluetooth(clock, options);
  const faults = [], drops = [], letGo = [];
  const io = new B.BleDoorIo({ bluetooth: bt, clock, onFault: (f) => faults.push(f.text), onDrop: () => drops.push(clock.now()), onLetGo: (w) => letGo.push(w) });
  await io.open();
  return { clock, bt, io, faults, drops, letGo, dev: bt.dev };
}

const t0 = Date.now();

// ---------- 1. availability, the pick, the connection ----------
{
  check("bluetoothAvailable: an object with requestDevice", B.bluetoothAvailable({ requestDevice() {} }) === true);
  check("bluetoothAvailable: none, null, or no requestDevice", !B.bluetoothAvailable(undefined) && !B.bluetoothAvailable(null) && !B.bluetoothAvailable({}));
  let threw = false;
  try { new B.BleDoorIo({ bluetooth: {}, clock: fastClock() }); } catch (e) { threw = true; }
  check("BleDoorIo refuses an object with no requestDevice", threw);

  const { bt, io, dev } = await openIo();
  const f = bt.options && bt.options.filters;
  check("requestDevice called once", bt.requests === 1);
  check("the pick filters on the Bluetooth MIDI service", Array.isArray(f) && f.some((x) => x.services && x.services.includes(B.BLE_MIDI_SERVICE)) && bt.options.optionalServices.includes(B.BLE_MIDI_SERVICE), JSON.stringify(bt.options));
  check("connected, notifications on", io.connected === true && dev.char.notifying === true && io.device === dev);
  check("packet size 244 to begin with, maxMessage 241, 8 in flight, way bluetooth", io.packetSize === 244 && io.maxMessage === 241 && io.inFlight === 8 && io.way === "bluetooth", io.packetSize + " " + io.maxMessage + " " + io.inFlight);
  let again = false;
  try { await io.open(); } catch (e) { again = true; }
  check("open() a second time refused (reconnect() is for the same unit)", again && bt.requests === 1);
}

// ---------- 2. one message, one packet, byte for byte ----------
{
  const { clock, bt, io } = await openIo({ start: 1234.7 });
  const status = Uint8Array.from([0xF0, 0x7D, 0x4F, 0x46, 0x29, 0x05, 0xF7]);
  await io.send(status);
  // 1234 ms: timestamp 0x4D2, header 0x80 | 0x09, low byte 0x80 | 0x52
  const want = [0x89, 0xD2, 0xF0, 0x7D, 0x4F, 0x46, 0x29, 0x05, 0xD2, 0xF7];
  check("a door message framed as one packet, byte for byte", bt.writes.length === 1 && same(bt.writes[0].bytes, want), bt.writes[0] && hex(bt.writes[0].bytes));
  clock.t = 10000;                     // 10000 & 0x1FFF = 1808 = 0x710: header 0x8E, low byte 0x90
  await io.send(Uint8Array.from(D.IDENTITY_REQUEST));
  check("the identity request framed, the timestamp wrapped at 13 bits", same(bt.writes[1].bytes, [0x8E, 0x90, 0xF0, 0x7E, 0x7F, 0x06, 0x01, 0x90, 0xF7]), hex(bt.writes[1].bytes));
  check("framePacket matches", same(B.framePacket(status, 1234.7), want));

  const r = await io.send(doorMessage(241));
  check("a message of 241 bytes goes in one packet of 244", r.ok && bt.writes.length === 3 && bt.writes[2].bytes.length === 244 && bt.writes[2].bytes[243] === 0xF7);
  let why = "";
  try { io.send(doorMessage(242)); } catch (e) { why = e.message; }
  await ticks(20);
  check("a message of 242 bytes refused, nothing written, never split", /never split/.test(why) && bt.writes.length === 3, why);
  const refusedAll = [
    Uint8Array.from([0x90, 0x3C, 0x7F]),                                   // a note
    Uint8Array.from([0xB0, 0x07, 0x00]),                                   // a control change
    Uint8Array.from([0xF0, 0x7E, 0x7F, 0x06, 0x02, 0xF7]),                 // a SysEx that is not the identity request
    Uint8Array.from([0xF0, 0x00, 0x21, 0x10, 0x01, 0x02, 0xF7]),           // another maker's SysEx
    Uint8Array.from([0xF0, 0x7D, 0x4F, 0x46, 0x29, 0x85, 0xF7]),           // a byte of 0x80 or more inside
    Uint8Array.from([0xF0, 0x7D, 0x4F, 0x46, 0x29, 0x05]),                 // no F7
  ].map((m) => { try { io.send(m); return false; } catch (e) { return true; } });
  await ticks(20);
  check("only the identity request and the door's messages are carried", refusedAll.every(Boolean) && bt.writes.length === 3, JSON.stringify(refusedAll));
}

// ---------- 3. the packet size found by trying ----------
{
  const { bt, io, faults } = await openIo({ limit: 128 });
  const a = await io.send(doorMessage(200));
  check("a link of 128: the 203-byte packet refused, the size steps to 182", !a.ok && io.packetSize === 182 && io.maxMessage === 179 && bt.writes.length === 0, io.packetSize);
  const b = await io.send(doorMessage(179));
  check("then the 182-byte packet refused, the size steps to 128", !b.ok && io.packetSize === 128 && io.maxMessage === 125);
  const c = await io.send(doorMessage(125));
  check("then a message of 125 goes in one packet of 128", c.ok && bt.writes.length === 1 && bt.writes[0].bytes.length === 128);
  let threw = false;
  try { io.send(doorMessage(126)); } catch (e) { threw = true; }
  check("and one of 126 is refused at once", threw && io.packetSize === 128);
  check("each step said through onFault", faults.filter((t) => /packets of (182|128) bytes from now on/.test(t)).length === 2, JSON.stringify(faults));

  const small = await openIo({ limit: 70 });
  await small.io.send(doorMessage(241));
  await small.io.send(doorMessage(179));
  await small.io.send(doorMessage(125));
  const d = await small.io.send(doorMessage(61));
  check("a link of 70: 244, 182, 128 refused, 64 taken", d.ok && small.io.packetSize === 64 && small.io.maxMessage === 61 && small.bt.writes.length === 1);

  const big = await openIo({ limit: 244 });
  await big.io.send(doorMessage(241));
  check("a link of 244: the first size kept", big.io.packetSize === 244 && big.bt.writes.length === 1);

  const queued = await openIo({ limit: 182 });
  const p1 = queued.io.send(doorMessage(241)), p2 = queued.io.send(doorMessage(200)), p3 = queued.io.send(doorMessage(100));
  const [q1, q2, q3] = await Promise.all([p1, p2, p3]);
  check("a long message queued behind a refused one is not tried at the old size; the next short one goes", !q1.ok && !q2.ok && q2.error === "too long" && q3.ok && queued.io.packetSize === 182 && queued.bt.writes.length === 1);
}

// ---------- 4. incoming messages ----------
{
  const { io, dev } = await openIo();
  const answer = Uint8Array.from([0xF0, 0x7D, 0x4F, 0x46, 0x20, 0x01, 0x00, 0x05, 0x10, 0x20, 0xF7]);
  dev.notify([B.framePacket(answer, 50)]);
  const one = await io.next(100);
  check("a SysEx in one packet read whole", one && same(one.data, answer), one && hex(one.data));

  // the same kind of answer of 40 bytes spread over three packets: header, timestamp, F0, data | header, data | header, data, timestamp, F7
  const long = new Uint8Array(40).fill(0x22); long.set(D.HEADER, 0); long[4] = 0x21; long[5] = 0x02; long[39] = 0xF7;
  const body = Array.from(long.subarray(1, 39));
  dev.notify([[0x80, 0x81, 0xF0, ...body.slice(0, 12)], [0x80, ...body.slice(12, 25)], [0x80, ...body.slice(25), 0x82, 0xF7]]);
  const three = await io.next(100);
  check("a SysEx spread over three packets read whole", three && same(three.data, long), three && hex(three.data));

  // MIDI clock: packets of F8 alone, F8 inside a SysEx, F8 between two messages in one packet
  const before = io.counts.realtimeDropped;
  dev.notify([[0x80, 0x81, 0xF8], [0x80, 0x81, 0xF8, 0x82, 0xF8]]);
  dev.notify([[0x80, 0x81, 0xF0, 0x7D, 0x4F, 0x46, 0x83, 0xF8, 0x29, 0x03], [0x80, 0x84, 0xF8, 0x00, 0x00, 0x85, 0xF7, 0x85, 0xF8, 0x86, 0xF0, 0x7D, 0x4F, 0x46, 0x29, 0x04, 0x00, 0x86, 0xF7]]);
  const x = await io.next(100), y = await io.next(100), z = await io.next(10);
  check("F8 inside a SysEx dropped, the SysEx whole", x && same(x.data, [0xF0, 0x7D, 0x4F, 0x46, 0x29, 0x03, 0x00, 0x00, 0xF7]), x && hex(x.data));
  check("F8 between two messages of one packet dropped, the second whole", y && same(y.data, [0xF0, 0x7D, 0x4F, 0x46, 0x29, 0x04, 0x00, 0xF7]), y && hex(y.data));
  check("nothing but the SysEx reaches the queue", z === null);
  check("every F8 counted as dropped (6)", io.counts.realtimeDropped - before === 6, String(io.counts.realtimeDropped - before));
  dev.notify([[0x80, 0x81, 0x90, 0x3C, 0x7F]]);
  check("a note from the unit is not queued", (await io.next(10)) === null && io.counts.otherDropped === 1);
}

// ---------- 5. writes in order, one at a time; a failed write ----------
{
  const { bt, io, faults } = await openIo();
  const sent = [];
  for (let i = 0; i < 30; i++) { const m = doorMessage(7 + (i % 20), D.CMD.data); m[5] = i; sent.push(m); io.send(m); }
  await io.send(Uint8Array.from(D.IDENTITY_REQUEST));
  const got = bt.writes.slice(0, 30).map((w) => w.bytes[7]);
  check("30 writes in the order sent", got.length === 30 && got.every((n, i) => n === i), JSON.stringify(got));
  check("never two writes at once", bt.overlaps === 0, String(bt.overlaps));
  check("every write one packet holding its message", bt.writes.slice(0, 30).every((w, i) => w.bytes.length === sent[i].length + 3));
  const n = bt.writes.length;
  bt.failNext = true;
  const bad = io.send(doorMessage(20));
  const good = io.send(doorMessage(21));
  const [rb, rg] = await Promise.all([bad, good]);
  check("a failed write reported through onFault, the next goes on", !rb.ok && rg.ok && bt.writes.length === n + 1 && faults.some((t) => /write of 23 bytes failed/.test(t)) && io.packetSize === 244, JSON.stringify(faults));
  bt.failNext = true;
  const mid = await io.send(doorMessage(100));
  check("a failed write of a packet shorter than the next size down keeps the size (the link busy, not too small)", !mid.ok && io.packetSize === 244 && io.maxMessage === 241, io.packetSize);
  bt.failNext = true;
  const long = await io.send(doorMessage(200));
  check("a failed write of a longer packet steps one size down, never past it", !long.ok && io.packetSize === 182 && io.maxMessage === 179, io.packetSize);
}

// ---------- 6. release, letGo, reconnect ----------
{
  const { clock, bt, io, dev, faults, drops, letGo } = await openIo();
  const firstChar = dev.char;
  await io.release();
  await ticks(10);
  check("release: notifications stopped, the connection closed", firstChar.notifying === false && dev.gatt.connected === false && io.connected === false && firstChar.listenerCount() === 0);
  check("release: the device kept, no fault and no drop for our own disconnect", io.device === dev && faults.length === 0 && drops.length === 0, JSON.stringify(faults));
  io.letGo("restart");
  check("letGo stays on the page and waits for the unit", io.waiting === "restart" && letGo.length === 1 && letGo[0] === "restart");
  const r = await io.reconnect();
  check("reconnect after release: the same device, no second pick", r.tries === 1 && io.connected && bt.requests === 1 && dev.char !== firstChar && dev.char.notifying && io.waiting === null);

  // the unit's side drops (a restart) and is back after five seconds
  const before = dev.connects;
  dev.drop();
  check("a drop from the unit: not connected, said once", !io.connected && drops.length === 1 && io.waiting === "dropped" && faults.some((t) => /connection ended/.test(t)));
  const sentWhileGone = await io.send(doorMessage(9));
  check("a message while the unit is gone is not written, and said", !sentWhileGone.ok && faults.some((t) => /not connected/.test(t)));
  const start = clock.now();
  clock.setTimer(() => dev.back(), 5000);
  const r2 = await io.reconnect({ everyMs: 1500 });
  check("reconnect: tries every 1.5 s until the unit is back", r2.tries === 5 && r2.ms === 6000 && clock.now() - start === 6000 && dev.connects - before === 5, JSON.stringify(r2));
  check("reconnect: the same device, never requestDevice again", bt.requests === 1 && io.device === dev && io.connected && dev.char.notifying);
  const w = bt.writes.length;
  await io.send(Uint8Array.from(D.IDENTITY_REQUEST));
  const back = await io.next(500);
  check("after reconnect: a write goes to the new characteristic and its answer is read", bt.writes.length === w + 1 && bt.writes[w].char === dev.char && back && D.isIdentityReply(back.data));

  dev.drop();
  const t1 = clock.now();
  let why = "";
  try { await io.reconnect({ everyMs: 1500, limitMs: 6000 }); } catch (e) { why = e.message; }
  check("reconnect gives up after its limit", /did not come back/.test(why) && clock.now() - t1 <= 6000 && bt.requests === 1, why);
  let why2 = "";
  const t2 = clock.now();
  try { await io.reconnect({ tries: 3 }); } catch (e) { why2 = e.message; }
  check("reconnect gives up after its tries", /3 tries/.test(why2) && clock.now() - t2 === 3000, why2);
  dev.back();
  const r3 = await io.reconnect();
  check("and connects when the unit is back", r3.tries === 1 && io.connected);
}

// ---------- 7. DoorClient over this io: no door, the identity request answered ----------
{
  const { bt, io } = await openIo();
  const client = new D.DoorClient(io);
  const r = await client.connect();
  check("DoorClient over Bluetooth: a unit with no door is \"no door\"", r && r.kind === "no door", JSON.stringify(r));
  const id = bt.writes.find((w) => w.bytes.length === 9 && same([0xF0, ...w.bytes.subarray(3, 7), 0xF7], D.IDENTITY_REQUEST));
  check("the identity request F0 7E 7F 06 01 F7 sent in one packet", !!id, bt.writes.map((w) => hex(w.bytes)).join(" | "));
  check("hello sent first, every write one packet of the door's or the identity request",
    bt.writes.length >= 2 && bt.writes[0].bytes[6] === D.CMD.hello && bt.writes.every((w) => B.checkSendable([0xF0, ...w.bytes.subarray(3, w.bytes.length - 2), 0xF7]) === null));
  const none = await openIo({ answerIdentity: false });
  const r2 = await new D.DoorClient(none.io).connect();
  check("and a unit that answers nothing is \"no unit\"", r2 && r2.kind === "no unit", JSON.stringify(r2));
}

// ---------- 8. the install page's Bluetooth way (index.html) ----------
// The page read as text: the button beside connect, hidden with no navigator.bluetooth; the pick asked inside the click;
// the restart over Bluetooth followed on the page (never after.html), USB's still leaving for after.html. Then the
// page's Bluetooth part, lifted out of the page as validate-door.mjs lifts its port functions, run against the simulated
// Bluetooth above with a door that answers hello: a restart followed to the check after it, a hello that answers
// "restarting" waited out, a unit that never comes back, a connection that ends while the page is idle.
{
  const page = readFileSync(join(here, "index.html"), "utf8");
  const scripts = [...page.matchAll(/<script\b[^>]*>([\s\S]*?)<\/script>/gi)].map((m) => m[1]);
  const live = scripts.find((s) => s.includes('import * as D from "./door.mjs";')) || "";
  const part = (head, end = "\n  }\n") => { const at = live.indexOf(head); if (at < 0) return ""; const rest = live.slice(at); const stop = rest.indexOf(end); return stop < 0 ? rest : rest.slice(0, stop + end.length); };
  const line = (head) => { const at = live.indexOf(head); return at < 0 ? "" : live.slice(at, live.indexOf("\n", at)); };
  const HEAD = "  // ---------- Bluetooth: the second way to the door (ble.mjs) ----------";
  const at = live.indexOf(HEAD);
  const section = at < 0 ? "" : live.slice(at, live.indexOf("\n  // ---------- ", at + HEAD.length));
  const backCheckText = part("  async function backCheck(rec) {");
  const keepLine = line("  function keepRecord(w) {");

  check("the page imports ble.mjs", live.includes('import * as B from "./ble.mjs";'));
  check("the Bluetooth button sits beside connect, hidden at first",
    /<button type="button" class="btn" id="connect">connect<\/button><button type="button" class="btn line hidden" id="connectBle">connect over Bluetooth<\/button>/.test(page));
  check("its line before the click, hidden at first: Bluetooth MIDI on, nothing else connected, the browser's list",
    /<p class="hidden" id="bleBefore">[^<]*Bluetooth MIDI[^<]*nothing else is connected[^<]*phone[^<]*Bluetooth settings[^<]*list[^<]*<\/p>/.test(page));
  const click = part("  function connectBleClick() {");
  check("the click asks the pick before any await: open() in the click itself, no await in it",
    click.includes("const opening = io.open();") && !/\bawait\b/.test(click) && click.indexOf("io.open()") < click.indexOf("guarded("));
  check("the Bluetooth part's code never loads after.html", section.length > 0 && !/after\.html|location\.|letGoOfMidi|navigate/.test(section.replace(/\/\/[^\n]*/g, "")));
  check("back after a restart over Bluetooth: the same unit again (bleBack), no USB access asked",
    backCheckText.includes("viaBle ? await bleBack(viaBle, rec)") && backCheckText.indexOf("if (!viaBle) {") < backCheckText.indexOf("await midiAccess()"));
  check("the return over Bluetooth calls reconnect, never a second pick",
    part("  async function bleReachAgain(io, c, options = {}) {").includes("await io.reconnect(") && !/requestDevice|\.open\(\)/.test(part("  async function bleReachAgain(io, c, options = {}) {")));
  const usbLetGo = part("  function letGo(why) {");
  check("over USB a restart still leaves for after.html (letGoOfMidi, the page replaced)",
    usbLetGo.includes("D.letGoOfMidi(") && usbLetGo.includes('navigate: (url) => location.replace("./" + url),') && live.includes("letGo: (why) => letGo(why),") && D.afterPageUrl("restart") === "after.html");
  check("disconnect ends the Bluetooth way too", /\$\("disconnect"\)\.addEventListener\("click", \(\) => \{ stopFlag = true; endBle\(\); releasePorts\(\);/.test(live) && part("  function endBle() {").includes("io.release();"));
  check("connect over Bluetooth: no door and no unit have their own words", part("  async function connectNow() {").includes("BLE_WORDS.noDoor : BLE_WORDS.noUnit"));

  // the page's Bluetooth part, run: every name it reaches outside itself is given here
  const storage = { m: new Map(), getItem(k) { return this.m.has(k) ? this.m.get(k) : null; }, setItem(k, v) { this.m.set(k, String(v)); }, removeItem(k) { this.m.delete(k); } };
  const FW = "1.7.3";
  const helloPayload = () => {
    const p = new Array(44).fill(0);
    const w32 = (o, v) => { p[o] = v & 255; p[o + 1] = (v >> 8) & 255; p[o + 2] = (v >> 16) & 255; p[o + 3] = (v >>> 24) & 255; };
    p[0] = 1; p[2] = 43; w32(24, 252); w32(32, 252); w32(36, 210); p[40] = 8;
    return p;
  };
  const until = async (cond, ms = 4000) => { const end = Date.now() + ms; while (!cond() && Date.now() < end) await new Promise((r) => setTimeout(r, 2)); return cond(); };

  function pageWith({ bluetooth = true, restartingHellos = 0, downMs = 10000, comesBack = true, runGuarded = true } = {}) {
    const clock = fastClock();
    const unit = { restartingHellos, hellos: 0 };
    const tries = [];
    let bt = null;
    const answer = (cmd, number, status, payload) => {
      const a = [...D.HEADER, cmd + 0x40, number, status, ...D.pack(payload), 0xF7];
      queueMicrotask(() => bt.dev.notify([B.framePacket(a, clock.now())]));
    };
    // a door: hello answered, "restarting" (status 10) while unit.restartingHellos lasts, then the unit goes down 1.5 s
    // later and comes back downMs after that
    const hears = (p) => {
      const m = [0xF0, ...p.subarray(3, p.length - 2), 0xF7];
      if (m[1] !== 0x7D || m[4] !== D.CMD.hello) return false;
      unit.hellos++;
      if (unit.restartingHellos > 0) {
        unit.restartingHellos--;
        answer(D.CMD.hello, m[5], D.STATUS.restarting, []);
        clock.setTimer(() => bt.dev.drop(), 1500);
        if (comesBack) clock.setTimer(() => bt.dev.back(), 1500 + downMs);
      } else answer(D.CMD.hello, m[5], D.STATUS.done, helloPayload());
      return true;
    };
    bt = fakeBluetooth(clock, { hears });
    const connect = bt.dev.gatt.connect;
    bt.dev.gatt.connect = function () { tries.push(clock.now()); return connect.call(this); };
    storage.m.clear();
    const els = new Map();
    const $ = (id) => {
      if (!els.has(id)) {
        const e = { id, textContent: "", disabled: false, hidden: false, on: {} };
        e.classList = { toggle(c, on) { if (c === "hidden") e.hidden = !!on; } };
        e.addEventListener = (t, f) => { e.on[t] = f; };
        els.set(id, e);
      }
      return els.get(id);
    };
    const usbClient = { usb: true, hello: null };
    const env = {
      B, D, $, clock, FW, navigator: bluetooth ? { bluetooth: bt } : {}, window: {}, known: new Map(), setTimeout, clearTimeout,
      running: false, ble: null, bleFollow: false, client: usbClient, usbClient, stopFlag: false, leaving: false, resolved: null,
      moments: [], errors: [], said: [], checks: [], verdicts: [], connects: 0, guardedCalls: 0, usbAsked: 0, navigations: [],
      store: () => storage,
      say: (t) => env.said.push(t),
      setMoment: (m) => { if (m === "connect" && env.ble) glue.endBle(); env.moments.push(m); },
      guarded: async (fn) => {
        env.guardedCalls++;
        if (!runGuarded || env.running) return;
        env.running = true;
        try { await fn(); } catch (e) { env.errors.push(e); } finally { env.running = false; }
      },
      refreshButtons() {}, render() {}, card() {}, showStart() {}, readUnit: async () => {},
      forgetUnit: () => { if (env.client) env.client.hello = null; },
      midiAccess: async () => { env.usbAsked++; }, takePorts: () => { env.usbAsked++; return false; },
      connectNow: async () => { env.connects++; },
      showVerdict: (rec, c, r) => env.verdicts.push({ rec, c, r }),
      momentFor: () => "ours",
      location: { replace: (u) => env.navigations.push(u) },
    };
    // eslint-disable-next-line no-new-func
    const glue = new Function("env", "with (env) {\n" + keepLine + "\n" + section + "\n" + backCheckText +
      "\n return { connectBleClick, bleConnect, endBle, bleDropped, bleLetGo, bleBack, bleReachAgain, bleNotBack, whenIdle, backCheck, BLE_WORDS, bleHere }; }")(env);
    return { env, glue, bt, clock, unit, tries, $ };
  }
  // the owner's press, the pick and the connection; then the client's own check after a restart stood in for (door.mjs's
  // tests read it through), each call kept
  async function connected(options) {
    const p = pageWith(options);
    p.glue.connectBleClick();
    await until(() => p.env.connects === 1 || p.env.errors.length > 0);
    const io = p.env.ble;
    if (p.env.client && !p.env.client.usb) {
      p.env.client.checkAfterRestart = async (rec) => { p.env.checks.push(JSON.parse(JSON.stringify(rec))); return { restarting: false, applying: false, status: {}, list: { entries: [] }, hashes: [], verdict: { allGood: true, files: [], removed: [], placed: [] } }; };
    }
    return Object.assign(p, { io });
  }
  const record = (phase = "asking") => ({ version: 1, firmware: FW, sent: [{ name: "x.pack", size: 3, sha256: "00" }], removed: [], phase });

  try {
    // the button: hidden with no navigator.bluetooth, shown with one; the click does nothing without it
    const none = pageWith({ bluetooth: false });
    none.glue.connectBleClick();
    check("no navigator.bluetooth: the button and its line hidden, the click does nothing",
      none.glue.bleHere === false && none.$("connectBle").hidden === true && none.$("bleBefore").hidden === true && none.env.guardedCalls === 0 && none.bt.requests === 0);
    const some = pageWith({ runGuarded: false });
    check("navigator.bluetooth with requestDevice: the button and its line shown, the press wired", some.glue.bleHere === true && some.$("connectBle").hidden === false && some.$("bleBefore").hidden === false && some.$("connectBle").on.click === some.glue.connectBleClick);
    some.glue.connectBleClick();
    check("the click reaches requestDevice at once, before anything is awaited", some.bt.requests === 1 && some.env.guardedCalls === 1);
    check("the owner's words for no door are his", some.glue.BLE_WORDS.noDoor === "Your OP-1 answers over Bluetooth, but its base.pack is older than the one that installs over Bluetooth. Update it once over USB, then come back.");

    // whenIdle waits for the talk under way
    const idle = pageWith({ runGuarded: false });
    idle.env.running = true;
    let idleDone = false;
    idle.glue.whenIdle().then(() => { idleDone = true; });
    await new Promise((r) => setTimeout(r, 30));
    const before = idleDone;
    idle.env.running = false;
    check("the follow waits for the talk under way to end", before === false && (await until(() => idleDone, 1000)));

    // connected: the client over the Bluetooth io, no USB access asked, connect's flow run
    const a = await connected({ restartingHellos: 1, downMs: 10000 });
    check("connect over Bluetooth: a DoorClient over the Bluetooth io, connect's flow run, nothing of USB asked",
      a.io && a.io.connected && a.env.client.io === a.io && a.env.client.bluetooth() && a.env.connects === 1 && a.env.usbAsked === 0 && a.bt.requests === 1, JSON.stringify(a.env.errors.map(String)));

    // a restart: the change's record saved, then hello answered "restarting" (the client lets go: release, letGo)
    D.saveRecord(storage, FW, record("asking"));
    const goneAt = a.clock.now();
    const r0 = await a.env.client.connect();
    check("hello answered \"restarting\": the client released the io and the page shows the restart", r0.kind === "restarting" && !a.io.connected && a.env.moments.includes("back") && a.env.bleFollow === true);
    check("the record kept as over USB: phase restarting", D.loadRecord(storage, FW).phase === "restarting");
    await until(() => a.env.verdicts.length > 0 || a.env.errors.length > 0 || a.env.moments.at(-1) === "connect");
    const again = a.tries.filter((t) => t > goneAt);
    check("the page waits 4 s before it connects again", again.length > 0 && again[0] - goneAt >= 4000, String(again[0] - goneAt));
    check("then connects to the same unit again, a try every 1.5 s until it is back, never a second pick",
      a.bt.requests === 1 && a.io.counts.reconnects === 1 && a.io.connected && a.env.ble === a.io && again.length >= 2 &&
      again.every((t, i) => i === 0 || t - again[i - 1] === 1500) && again.at(-1) - goneAt >= 11500 && a.unit.hellos === 2, JSON.stringify(again.map((t) => t - goneAt)));
    check("then the same check after the restart, with the stored record", a.env.checks.length === 1 && a.env.checks[0].phase === "restarting" && a.env.checks[0].sent[0].name === "x.pack");
    check("its verdict shown, the record checked, the page back on its packs, never after.html",
      a.env.verdicts.length === 1 && D.loadRecord(storage, FW).phase === "checked" && a.env.moments.at(-1) === "ours" && a.env.navigations.length === 0 && a.env.bleFollow === false && a.env.errors.length === 0 && a.env.usbAsked === 0,
      JSON.stringify({ m: a.env.moments, e: a.env.errors.map(String) }));

    // the first hello after connecting again answers "restarting" too: wait, connect again, then the check
    const b = await connected({ restartingHellos: 2, downMs: 6000 });
    D.saveRecord(storage, FW, record("asking"));
    await b.env.client.connect();
    await until(() => b.env.verdicts.length > 0 || b.env.errors.length > 0 || b.env.moments.at(-1) === "connect");
    check("a hello that answers \"restarting\" after connecting again: the page waits and connects again",
      b.unit.hellos === 3 && b.io.counts.reconnects === 2 && b.env.checks.length === 1 && b.env.verdicts.length === 1 && b.bt.requests === 1 && b.env.navigations.length === 0,
      JSON.stringify({ hellos: b.unit.hellos, rc: b.io.counts.reconnects, e: b.env.errors.map(String) }));

    // the unit never comes back: the owner told what to do, connect shown again, the record kept
    const c = await connected({ restartingHellos: 1, comesBack: false });
    D.saveRecord(storage, FW, record("asking"));
    const lostAt = c.clock.now();
    await c.env.client.connect();
    await until(() => c.env.moments.at(-1) === "connect" || c.env.errors.length > 0, 6000);
    check("no unit back within the limit: switch Bluetooth MIDI off and on, connect over Bluetooth again",
      c.$("connectSay").textContent === c.glue.BLE_WORDS.notBack && /Switch Bluetooth MIDI off and on/.test(c.glue.BLE_WORDS.notBack) && /connect over Bluetooth again/.test(c.glue.BLE_WORDS.notBack),
      c.$("connectSay").textContent);
    check("and it gave up after 4 s and the 60 s of tries, the way ended, the record still waiting in storage",
      c.clock.now() - lostAt >= 64000 && c.clock.now() - lostAt < 70000 && c.env.ble === null && c.env.client.usb === true && D.recordPending(D.loadRecord(storage, FW)) && c.bt.requests === 1 && c.env.navigations.length === 0,
      String(c.clock.now() - lostAt));

    // a connection that ends while the page is idle: said, connect shown, nothing tried again
    const d = await connected({});
    const triesBefore = d.tries.length;
    d.bt.dev.drop();
    await until(() => d.env.moments.at(-1) === "connect", 1000);
    await new Promise((r) => setTimeout(r, 20));
    check("a drop while idle: the page says so and shows connect again, and does not connect by itself",
      d.$("connectSay").textContent === d.glue.BLE_WORDS.gone && d.env.ble === null && d.env.client.usb === true && d.tries.length === triesBefore && d.bt.requests === 1);

    // disconnect: the connection closed, the device let go of, the USB client back
    const e = await connected({});
    e.glue.endBle();
    await ticks(10);
    check("ending the Bluetooth way closes the connection and gives the USB client back", !e.io.connected && e.bt.dev.gatt.connected === false && e.env.ble === null && e.env.client.usb === true);
  } catch (e) { check("the page's Bluetooth part runs against the simulated Bluetooth", false, e && e.stack ? e.stack : String(e)); }
}

const ms = Date.now() - t0;
check("every check within 10 seconds", ms < 10000, ms + " ms");
console.log((failed ? "FAILED" : "ok") + "  " + passed + " passed, " + failed + " failed, " + ms + " ms");
process.exit(failed ? 1 : 0);

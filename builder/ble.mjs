// open-field: the install page's second way to the door, Bluetooth MIDI over Web Bluetooth. BleDoorIo is an io for
// DoorClient (door.mjs), as the page's Web MIDI port is: the client calls send(), next(), now(), sleep(), stopped(),
// release() and letGo() on it and never knows which way it talks.
//
// The page frames Bluetooth MIDI's packets itself (the BLE-MIDI specification: a header byte, a timestamp byte before
// each message and before a SysEx's closing F7). Everything here is written against an injected object with the shape
// of navigator.bluetooth and an injected clock, so the same code runs in the page, behind a bridge that gives a browser
// a navigator.bluetooth of its own, and in Node (validate-ble.mjs). No browser object and no Node API in this file.
//
// What this io ever writes: the messages DoorClient hands it, each checked here again (the standard identity request
// F0 7E 7F 06 01 F7, or a SysEx bearing the door's mark F0 7D 4F 46 with every byte between F0 and F7 below 0x80), and
// each whole within ONE Bluetooth MIDI packet: a message reaches the unit over Bluetooth only when it is whole within
// one packet, so a message that does not fit is refused with an error and never split. It never writes anything of its
// own (no filler, no real-time byte, nothing to the unit maker's own service).
//
// The packet size is found by trying: the io starts at the largest size the PC's Bluetooth usually carries and steps
// down through PACKET_SIZES each time the Bluetooth stack refuses a packet as too long (the browser refuses a write
// longer than the link carries, and nothing of it goes out). The message of that write is lost, as a message whose
// answer never comes; maxMessage follows the size found.
//
// Pace: writes go out one at a time, in the order send() was called (each write awaited before the next begins);
// send() does not wait, so a write that fails is reported through onFault.

import { MessageQueue, HEADER, IDENTITY_REQUEST } from "./door.mjs";

export const BLE_MIDI_SERVICE = "03b80e5a-ede8-4b33-a751-6ce34ec4c700";
export const BLE_MIDI_CHARACTERISTIC = "7772e5db-3868-4112-a1a9-f2669d106bf3";
export const PACKET_SIZES = Object.freeze([244, 182, 128, 64]); // tried in this order, the largest first
export const FRAME_BYTES = 3;                       // a SysEx in one packet: header, timestamp, the message, timestamp before F7
export const IN_FLIGHT = 8;                         // the most messages this io lets a client keep in flight
export const RECONNECT_EVERY_MS = 1500;
export const RECONNECT_LIMIT_MS = 60000;

// Whether the page can offer Bluetooth: an object with the shape of navigator.bluetooth was given.
export function bluetoothAvailable(bluetooth) {
  return !!bluetooth && typeof bluetooth.requestDevice === "function";
}

// The longest message, F0 to F7, that fits one packet of packetSize.
export function maxMessageFor(packetSize) {
  return packetSize - FRAME_BYTES;
}

export function bleTimestamp(ms) {
  return Math.floor(ms) & 0x1FFF;
}

function startsWith(bytes, prefix) {
  if (bytes.length < prefix.length) return false;
  for (let i = 0; i < prefix.length; i++) if (bytes[i] !== prefix[i]) return false;
  return true;
}

function errorText(e) {
  if (e && e.name && e.message) return e.name + ": " + e.message;
  if (e && e.message) return e.message;
  return String(e);
}

// Null when the io may carry the message, else why not.
export function checkSendable(bytes) {
  if (!(bytes instanceof Uint8Array) && !Array.isArray(bytes)) return "not a byte array";
  const n = bytes.length;
  for (let i = 0; i < n; i++) {
    const b = bytes[i];
    if (!Number.isInteger(b) || b < 0 || b > 0xFF) return "not a byte at index " + i;
  }
  if (n === IDENTITY_REQUEST.length && startsWith(bytes, IDENTITY_REQUEST)) return null;
  if (n < 7 || bytes[0] !== 0xF0 || bytes[n - 1] !== 0xF7) return "not a whole SysEx of the door's";
  if (!startsWith(bytes, HEADER)) return "neither the identity request nor the door's mark F0 7D 4F 46";
  for (let i = 1; i < n - 1; i++) if (bytes[i] >= 0x80) return "a byte of 0x80 or more inside, at index " + i;
  return null;
}

// One SysEx (F0 ... F7) as ONE Bluetooth MIDI packet: header, timestamp, F0 and the data, timestamp, F7.
export function framePacket(message, ms) {
  const n = message.length;
  if (n < 2 || message[0] !== 0xF0 || message[n - 1] !== 0xF7) throw new Error("not a SysEx");
  const ts = bleTimestamp(ms);
  const p = new Uint8Array(n + FRAME_BYTES);
  p[0] = 0x80 | ((ts >> 7) & 0x3F);
  p[1] = 0x80 | (ts & 0x7F);
  for (let i = 0; i < n - 1; i++) p[2 + i] = message[i];
  p[n + 1] = 0x80 | (ts & 0x7F);
  p[n + 2] = 0xF7;
  return p;
}

const DATA_LENGTH = { 0xF1: 1, 0xF2: 2, 0xF3: 1, 0xF4: 0, 0xF5: 0, 0xF6: 0 };
function channelDataLength(status) {
  const kind = status & 0xF0;
  return kind === 0xC0 || kind === 0xD0 ? 1 : 2;
}

// Turns packets back into MIDI messages. Inside a SysEx a byte of 0x80 or more is a timestamp; the byte after it is F7
// (the end), a real-time byte F8..FF (delivered alone, the SysEx goes on) or another status (the SysEx is dropped).
// A SysEx goes on across packets: a packet that begins with data bytes after its header continues it.
export class BleMidiParser {
  constructor(maxSysex = 4096) {
    this.maxSysex = maxSysex;
    this.inSysex = false;
    this.buf = [];
    this.running = 0;
    this.dropped = 0;
    this.badPackets = 0;
  }
  dropSysex() {
    this.inSysex = false;
    this.buf = [];
    this.dropped++;
  }
  readData(p, i, status, len, out) {
    const data = [];
    while (data.length < len && i < p.length && p[i] < 0x80) data.push(p[i++]);
    if (data.length === len) out.push(Uint8Array.from([status, ...data]));
    return i;
  }
  readStatus(p, i, out) {
    const c = p[i];
    if (c === 0xF0) { this.inSysex = true; this.buf = [0xF0]; return i + 1; }
    if (c >= 0xF8) { out.push(Uint8Array.of(c)); return i + 1; }
    if (c === 0xF7) return i + 1; // an end with no start
    if (c >= 0xF1) { this.running = 0; return this.readData(p, i + 1, c, DATA_LENGTH[c], out); }
    this.running = c;
    return this.readData(p, i + 1, c, channelDataLength(c), out);
  }
  push(packet) {
    const p = packet;
    const out = [];
    if (!p || !p.length || p[0] < 0x80) { this.badPackets++; return out; }
    let i = 1;
    while (i < p.length) {
      const b = p[i];
      if (this.inSysex) {
        if (b < 0x80) {
          if (this.buf.length >= this.maxSysex) this.dropSysex();
          else this.buf.push(b);
          i++;
          continue;
        }
        const next = p[i + 1];
        if (next === undefined) { i++; continue; }
        if (next === 0xF7) { this.buf.push(0xF7); out.push(Uint8Array.from(this.buf)); this.inSysex = false; this.buf = []; i += 2; continue; }
        if (next >= 0xF8) { out.push(Uint8Array.of(next)); i += 2; continue; }
        this.dropSysex();
        if (next >= 0x80) i = this.readStatus(p, i + 1, out);
        else i += 1;
        continue;
      }
      if (b >= 0x80) {
        const next = p[i + 1];
        if (next === undefined) { i++; continue; }
        if (next >= 0x80) i = this.readStatus(p, i + 1, out);
        else if (this.running) i = this.readData(p, i + 1, this.running, channelDataLength(this.running), out);
        else i += 2;
        continue;
      }
      if (this.running) {
        const j = this.readData(p, i, this.running, channelDataLength(this.running), out);
        i = j > i ? j : i + 1;
      } else {
        i++;
      }
    }
    return out;
  }
}

// A packet that holds nothing but real-time bytes, each behind its timestamp (the unit sends MIDI clock about 20 times a second).
export function isLoneRealtime(p) {
  if (!p || p.length < 3 || p.length % 2 === 0 || p[0] < 0x80) return false;
  for (let i = 1; i < p.length; i += 2) if (p[i] < 0x80 || p[i + 1] < 0xF8) return false;
  return true;
}

// ---------- the io ----------
// options = { bluetooth: an object with the shape of navigator.bluetooth, clock: { now(), setTimer(fn, ms) -> handle,
//   clearTimer(handle) }, onFault(text), onDrop(), onLetGo(why) }.
// open() asks the owner to pick the unit (call it from the click itself); reconnect() connects to the same unit again.

export class BleDoorIo {
  constructor(options = {}) {
    if (!bluetoothAvailable(options.bluetooth)) throw new Error("no Bluetooth: the browser gives no navigator.bluetooth");
    const c = options.clock;
    if (!c || typeof c.now !== "function" || typeof c.setTimer !== "function" || typeof c.clearTimer !== "function") throw new Error("a clock { now, setTimer, clearTimer } is needed");
    this.bluetooth = options.bluetooth;
    this.clock = c;
    this.onFault = options.onFault ?? (() => {});
    this.onDrop = options.onDrop ?? (() => {});
    this.onLetGo = options.onLetGo ?? (() => {});
    this.device = null;
    this.characteristic = null;
    this.parser = new BleMidiParser();
    this.queue = new MessageQueue(c);
    this.chain = Promise.resolve();
    this.way = "bluetooth";            // DoorClient tells the two ways apart by this
    this.packetSize = PACKET_SIZES[0];
    this.inFlight = IN_FLIGHT;
    this.released = false;
    this.connecting = false;
    this.waiting = null;               // why the io waits for the unit to come back: "restart", "power", "dropped"; null when not
    this.stopFlag = false;
    this.faults = [];
    this.counts = { messagesOut: 0, packetsOut: 0, writeErrors: 0, refused: 0, packetsIn: 0, sysexIn: 0, realtimeDropped: 0, otherDropped: 0, drops: 0, reconnects: 0 };
    this.onNotify = (e) => this.receive(e);
    this.onGone = () => this.gone();
  }

  get maxMessage() { return maxMessageFor(this.packetSize); }
  get connected() { return !!this.characteristic && !!this.device && !!this.device.gatt && this.device.gatt.connected === true && !this.released; }

  fault(text) {
    const f = { at: this.clock.now(), text };
    this.faults.push(f);
    if (this.faults.length > 100) this.faults.shift();
    try { this.onFault(f); } catch (e) { /* the page's own handler */ }
  }

  // The owner picks the unit in the browser's list; then the connection. requestDevice is called before any await, so
  // the click that called open() still counts as the owner's gesture.
  async open() {
    if (this.device) throw new Error("this io has a unit already: reconnect() connects to it again");
    const picked = this.bluetooth.requestDevice({ filters: [{ services: [BLE_MIDI_SERVICE] }, { namePrefix: "OP-1" }], optionalServices: [BLE_MIDI_SERVICE] });
    const device = await picked;
    if (!device || !device.gatt) throw new Error("no unit was picked");
    this.device = device;
    device.addEventListener("gattserverdisconnected", this.onGone);
    await this.connectOnce();
    return this;
  }

  async connectOnce() {
    const d = this.device;
    this.connecting = true;
    let c = null;
    try {
      const server = await d.gatt.connect();
      const service = await server.getPrimaryService(BLE_MIDI_SERVICE);
      c = await service.getCharacteristic(BLE_MIDI_CHARACTERISTIC);
      c.addEventListener("characteristicvaluechanged", this.onNotify);
      await c.startNotifications();
    } catch (e) {
      if (c) c.removeEventListener("characteristicvaluechanged", this.onNotify);
      throw e;
    } finally {
      this.connecting = false;
    }
    const old = this.characteristic;
    if (old && old !== c) old.removeEventListener("characteristicvaluechanged", this.onNotify);
    this.characteristic = c;
    this.parser = new BleMidiParser();
    this.chain = Promise.resolve();
    this.released = false;
    this.waiting = null;
  }

  dropCharacteristic() {
    const c = this.characteristic;
    this.characteristic = null;
    if (c) c.removeEventListener("characteristicvaluechanged", this.onNotify);
    return c;
  }

  // The connection ended: by release() (said nothing), or from the unit's side (it restarts, or went away).
  gone() {
    if (this.connecting) return;
    const had = this.dropCharacteristic();
    if (this.released || !had) return;
    this.counts.drops++;
    if (!this.waiting) this.waiting = "dropped";
    this.fault("the unit's Bluetooth connection ended");
    try { this.onDrop(); } catch (e) { /* the page's own handler */ }
  }

  receive(e) {
    const v = e && e.target && e.target.value;
    if (!v || e.target !== this.characteristic) return;
    const p = new Uint8Array(v.buffer.slice(v.byteOffset, v.byteOffset + v.byteLength));
    this.counts.packetsIn++;
    if (isLoneRealtime(p)) { this.counts.realtimeDropped += (p.length - 1) / 2; return; }
    for (const m of this.parser.push(p)) {
      if (m[0] === 0xF0) { this.counts.sysexIn++; this.queue.push(m); }
      else if (m.length === 1 && m[0] >= 0xF8) this.counts.realtimeDropped++;
      else this.counts.otherDropped++;
    }
  }

  // ---------- the io contract ----------

  // One whole message in one packet, written after every write before it. Throws when the message may not be carried or
  // does not fit one packet; else gives a promise of { ok, error } that never rejects (a failure goes to onFault).
  send(bytes) {
    const why = checkSendable(bytes);
    if (why) { this.counts.refused++; throw new Error("message refused: " + why); }
    if (bytes.length > this.maxMessage) {
      this.counts.refused++;
      throw new Error("message refused: " + bytes.length + " bytes do not fit one Bluetooth packet of " + this.packetSize + " (at most " + this.maxMessage + "); a message is never split");
    }
    const packet = framePacket(bytes, this.clock.now());
    this.counts.messagesOut++;
    const run = this.chain.then(() => this.writePacket(packet));
    this.chain = run;
    return run;
  }

  async writePacket(packet) {
    const c = this.characteristic;
    if (!c || !this.connected) {
      this.fault("not connected: a message of " + (packet.length - FRAME_BYTES) + " bytes was not sent");
      return { ok: false, error: "not connected" };
    }
    if (packet.length > this.packetSize) {
      this.fault("a message of " + (packet.length - FRAME_BYTES) + " bytes was not sent: longer than the packet size found since, " + this.packetSize);
      return { ok: false, error: "too long" };
    }
    try {
      await c.writeValueWithoutResponse(packet);
      this.counts.packetsOut++;
      return { ok: true };
    } catch (e) {
      this.counts.writeErrors++;
      const error = errorText(e);
      // One size down, and only when this packet was longer than that size: a short packet that fails (the link busy for a
      // moment) says nothing of the size, and the size never jumps past the next one down.
      const smaller = PACKET_SIZES.find((s) => s < this.packetSize);
      if (this.connected && c === this.characteristic && smaller !== undefined && packet.length > smaller) {
        this.packetSize = smaller;
        this.fault("a packet of " + packet.length + " bytes was refused (" + error + "): packets of " + smaller + " bytes from now on, messages of at most " + this.maxMessage);
      } else {
        this.fault("a write of " + packet.length + " bytes failed: " + error);
      }
      return { ok: false, error };
    }
  }

  next(timeoutMs) { return this.queue.next(timeoutMs); }
  now() { return this.clock.now(); }
  sleep(ms) { return new Promise((resolve) => this.clock.setTimer(resolve, Math.max(0, ms))); }
  stopped() { return this.stopFlag; }

  // Stops every wait (the page's Stop, or the page left).
  stop() {
    this.stopFlag = true;
    this.queue.abort();
  }

  // Notifications stopped and the connection closed. The device is kept, for reconnect(). Never throws.
  release() {
    this.released = true;
    const c = this.dropCharacteristic();
    const d = this.device;
    const stopping = c ? Promise.resolve().then(() => c.stopNotifications()).catch(() => {}) : Promise.resolve();
    return stopping.then(() => {
      try { if (d && d.gatt && d.gatt.connected) d.gatt.disconnect(); } catch (e) { /* already gone */ }
    });
  }

  // On USB the page leaves for after.html here; on Bluetooth it stays, keeps the device and waits for the unit to come back.
  letGo(why = "restart") {
    this.waiting = why;
    try { this.onLetGo(why); } catch (e) { /* the page's own handler */ }
  }

  // Connects to the same unit again (never requestDevice): a try every everyMs until limitMs (or tries) has passed.
  // Resolves { tries, ms } when connected; rejects when the unit did not come back, or on stop().
  async reconnect(options = {}) {
    if (!this.device) throw new Error("no unit: open() first");
    const everyMs = options.everyMs ?? RECONNECT_EVERY_MS;
    const limitMs = options.limitMs ?? RECONNECT_LIMIT_MS;
    const tries = options.tries ?? Infinity;
    const t0 = this.clock.now();
    if (this.characteristic) this.dropCharacteristic();
    this.stopFlag = false;
    let last = null;
    for (let k = 1; ; k++) {
      if (this.stopFlag) throw new Error("stopped while waiting for the unit");
      const left = limitMs - (this.clock.now() - t0);
      try {
        await this.withLimit(this.connectOnce(), left);
        this.queue.clear();
        this.counts.reconnects++;
        return { tries: k, ms: this.clock.now() - t0 };
      } catch (e) {
        last = e;
      }
      if (k >= tries || this.clock.now() - t0 + everyMs > limitMs) {
        throw new Error("the unit did not come back over Bluetooth within " + Math.round((this.clock.now() - t0) / 1000) + " s (" + k + " tries; the last: " + errorText(last) + ")");
      }
      await this.sleep(everyMs);
    }
  }

  // A try that has not ended within ms counts as failed; when it ends later, its connection is closed again.
  withLimit(promise, ms) {
    return new Promise((resolve, reject) => {
      let done = false;
      const timer = this.clock.setTimer(() => {
        if (done) return;
        done = true;
        promise.then(() => { this.dropCharacteristic(); try { this.device.gatt.disconnect(); } catch (e) { /* gone */ } }, () => {});
        reject(new Error("no connection within the limit"));
      }, Math.max(0, ms));
      promise.then((v) => { if (done) return; done = true; this.clock.clearTimer(timer); resolve(v); },
        (e) => { if (done) return; done = true; this.clock.clearTimer(timer); reject(e); });
    });
  }
}

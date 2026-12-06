// open-field likes: a small counter for the install page's pack cards, a Cloudflare Worker with a D1 database.
//
//   GET  /counts   {"counts": {"<id>": n}} for every pack with at least one like
//   POST /like     {"id": "<id>", "on": true|false}  ->  {"id", "count", "counted", "why" when not counted}
//
// No sign-in and no cookie. A voter is a network: an IPv4 address, or an IPv6 address cut to its /56 (the block a home
// is often given; an IPv4-mapped IPv6 address is its IPv4 address). A like is stored under the SHA-256 of a secret salt
// (the Worker secret SALT), the pack's id and the network, so that one network's likes of two packs share nothing; the
// hourly limits count, for an hour, the SHA-256 of the salt and the network alone. The address itself is never stored
// nor logged, and a like's time is kept to the day. One like per voter per pack (the table's primary key); at most
// LIMIT_PER_HOUR likes or unlikes per voter per hour, and at most LIMIT_PER_HOUR_WIDE per IPv6 /48 (the block a tunnel
// gives, 256 voters); only packs the published listing (LISTING_URL, the page's packs.json) has as "listed", a renamed
// one under the id it had before (listedIds).
//
// Plain web-standard JavaScript (Request, Response, URL, crypto.subtle): it runs on Cloudflare, and in Node for test.mjs
// and dev.mjs, which give it the in-memory store below.

const HOUR = 3600;              // seconds: the window of the limit on actions
const DAY = 86400;              // seconds: a like's time is rounded down to its day
const LISTING_EVERY = 600;      // the listing is fetched at most every 10 minutes while a good copy is kept,
const LISTING_RETRY = 60;       // and at most every minute while none was ever read
const COUNTS_FOR = 60;          // GET /counts: the answer is kept this long in memory and in browsers
const PRUNE_EVERY = 600;        // every voter's old actions are dropped at most this often (a voter's own at each action)
const MAX_BODY = 1024;          // bytes
const DEFAULT_LIMIT = 30;       // LIMIT_PER_HOUR's default
const DEFAULT_LIMIT_WIDE = 120; // LIMIT_PER_HOUR_WIDE's default
// A pack's id as the listing's check takes it (tools/catalog_check.py, id_in_form): 1 to 15 printable ASCII characters
// (inside the counter's own cap of 64), none of / \ : * ? " < > |, no space or dot at either end. The listed ids are the
// real gate; this only turns away what no listing can hold.
const ID = /^(?![ .])(?!.*[ .]$)(?!.*[\/\\:*?"<>|])[\x20-\x7e]{1,15}$/;

// ---- storage -----------------------------------------------------------------------------------------------------------
//
// A store has six calls, every one asynchronous; times are in whole seconds since 1970.
//   counts()                      Map pack -> number of likes, packs with none left out
//   count(pack)                   the number of likes of one pack
//   act(keys, at, since)          keys: [[key, limit], ...], each key a different string. Records one action at `at`
//                                 under every key unless one key has its `limit` actions at or after `since` already
//                                 (all of them or none, in one transaction); drops the keys' actions before `since`;
//                                 true when recorded
//   like(pack, voter, at)         {changed, count}: changed is true when the voter had not liked it yet
//   unlike(pack, voter)           {changed, count}: changed is true when the voter had liked it
//   prune(before)                 drops every action before `before`

export class D1Store {
  constructor(db) {
    if (!db || typeof db.prepare !== "function") throw new Error("no D1 database is bound as DB");
    this.db = db;
  }
  async counts() {
    const { results } = await this.db.prepare("SELECT pack, COUNT(*) AS n FROM likes GROUP BY pack").all();
    return new Map(results.map((row) => [row.pack, Number(row.n)]));
  }
  async count(pack) {
    return Number(await this.db.prepare("SELECT COUNT(*) AS n FROM likes WHERE pack = ?").bind(pack).first("n")) || 0;
  }
  // One INSERT of every key's row, under the condition that each key is below its limit: SQLite reads the whole SELECT
  // (and its counts, which do not depend on the row) before it writes, so the rows go in together or not at all.
  async act(keys, at, since) {
    const names = keys.map(([key]) => key);
    const rows = keys.map(() => "SELECT ? AS k").join(" UNION ALL ");
    const under = keys.map(() => "(SELECT COUNT(*) FROM actions WHERE voter = ? AND at >= ?) < ?").join(" AND ");
    const [, added] = await this.db.batch([
      this.db.prepare("DELETE FROM actions WHERE voter IN (" + keys.map(() => "?").join(", ") + ") AND at < ?").bind(...names, since),
      this.db.prepare("INSERT INTO actions (voter, at) SELECT k, ? FROM (" + rows + ") WHERE " + under)
        .bind(at, ...names, ...keys.flatMap(([key, limit]) => [key, since, limit])),
    ]);
    return added.meta.changes === keys.length;
  }
  async like(pack, voter, at) {
    const [added, total] = await this.db.batch([
      this.db.prepare("INSERT OR IGNORE INTO likes (pack, voter, at) VALUES (?, ?, ?)").bind(pack, voter, at),
      this.db.prepare("SELECT COUNT(*) AS n FROM likes WHERE pack = ?").bind(pack),
    ]);
    return { changed: added.meta.changes === 1, count: Number(total.results[0].n) };
  }
  async unlike(pack, voter) {
    const [removed, total] = await this.db.batch([
      this.db.prepare("DELETE FROM likes WHERE pack = ? AND voter = ?").bind(pack, voter),
      this.db.prepare("SELECT COUNT(*) AS n FROM likes WHERE pack = ?").bind(pack),
    ]);
    return { changed: removed.meta.changes === 1, count: Number(total.results[0].n) };
  }
  async prune(before) {
    await this.db.prepare("DELETE FROM actions WHERE at < ?").bind(before).run();
  }
}

export class MemoryStore {
  constructor() {
    this.likes = new Map();     // pack -> Map voter -> at
    this.actions = new Map();   // voter -> [at, ...]
  }
  async counts() {
    return new Map([...this.likes].filter(([, voters]) => voters.size > 0).map(([pack, voters]) => [pack, voters.size]));
  }
  async count(pack) {
    return this.likes.get(pack)?.size ?? 0;
  }
  async act(keys, at, since) {
    const kept = keys.map(([key]) => (this.actions.get(key) ?? []).filter((time) => time >= since));
    const recorded = keys.every(([, limit], i) => kept[i].length < limit);
    keys.forEach(([key], i) => {
      if (recorded) kept[i].push(at);
      if (kept[i].length) this.actions.set(key, kept[i]); else this.actions.delete(key);
    });
    return recorded;
  }
  async like(pack, voter, at) {
    let voters = this.likes.get(pack);
    if (!voters) this.likes.set(pack, voters = new Map());
    const changed = !voters.has(voter);
    if (changed) voters.set(voter, at);
    return { changed, count: voters.size };
  }
  async unlike(pack, voter) {
    const voters = this.likes.get(pack);
    const changed = voters ? voters.delete(voter) : false;
    if (voters && voters.size === 0) this.likes.delete(pack);
    return { changed, count: voters ? voters.size : 0 };
  }
  async prune(before) {
    for (const [voter, times] of this.actions) {
      const kept = times.filter((time) => time >= before);
      if (kept.length) this.actions.set(voter, kept); else this.actions.delete(voter);
    }
  }
}

// ---- the voter ---------------------------------------------------------------------------------------------------------

function ipv4(text) {
  const parts = text.split(".");
  if (parts.length !== 4 || !parts.every((part) => /^\d{1,3}$/.test(part) && Number(part) <= 255)) return null;
  return parts.map(Number);
}

// An IPv6 address as its eight 16-bit words, or null. A zone (%eth0) is dropped; an IPv4 tail (::ffff:1.2.3.4) is read.
function ipv6(text) {
  text = text.toLowerCase().replace(/^\[|\]$/g, "").replace(/%.*$/, "");
  if (!/^[0-9a-f:.]+$/.test(text)) return null;
  const halves = text.split("::");
  if (halves.length > 2) return null;
  const head = halves[0] ? halves[0].split(":") : [];
  const tail = halves.length === 2 && halves[1] ? halves[1].split(":") : [];
  const last = halves.length === 2 ? tail : head;
  if (last.length && last[last.length - 1].includes(".")) {
    const four = ipv4(last.pop());
    if (!four) return null;
    last.push(((four[0] << 8) | four[1]).toString(16), ((four[2] << 8) | four[3]).toString(16));
  }
  if (![...head, ...tail].every((group) => /^[0-9a-f]{1,4}$/.test(group))) return null;
  let words;
  if (halves.length === 2) {
    const fill = 8 - head.length - tail.length;
    if (fill < 1) return null;
    words = [...head, ...Array(fill).fill("0"), ...tail];
  } else {
    if (head.length !== 8) return null;
    words = head;
  }
  return words.map((group) => parseInt(group, 16));
}

// The networks of an address, or null: {voter, wide}. For IPv4 (an IPv4-mapped IPv6 address included) both are the
// address, "4 a.b.c.d"; for IPv6 the voter is its /56, "6 w:w:w:w::/56" (the fourth word's low byte cleared), and the
// wide network its /48, "6 w:w:w::/48".
export function networksOf(address) {
  const text = String(address ?? "").trim();
  let four = ipv4(text);
  const words = four ? null : ipv6(text);
  if (!four && !words) return null;
  if (words && words.slice(0, 5).every((word) => word === 0) && words[5] === 0xffff) {
    four = [words[6] >> 8, words[6] & 255, words[7] >> 8, words[7] & 255];
  }
  if (four) {
    const key = "4 " + four.join(".");
    return { voter: key, wide: key };
  }
  const hex = (list) => list.map((word) => word.toString(16)).join(":");
  return { voter: "6 " + hex([...words.slice(0, 3), words[3] & 0xff00]) + "::/56", wide: "6 " + hex(words.slice(0, 3)) + "::/48" };
}

// The voter's network alone, or null.
export function voterKey(address) {
  return networksOf(address)?.voter ?? null;
}

async function sha256Hex(text) {
  const digest = await crypto.subtle.digest("SHA-256", new TextEncoder().encode(text));
  return [...new Uint8Array(digest)].map((byte) => byte.toString(16).padStart(2, "0")).join("");
}

// The voter a like of the pack `id` is stored under: the SHA-256 of the salt, the id and the voter's network, so that
// one network's likes of two packs share nothing. An id holds no line break (ID), nor does a network.
export function likeVoter(salt, id, networks) {
  return sha256Hex(salt + "\n" + id + "\n" + networks.voter);
}

// What the hourly limits count, for an hour: [[key, limit], ...], each key the SHA-256 of the salt and a network alone.
// For IPv6 the voter's /56 and its /48, each with its limit; for IPv4 the address once, held to the lower of the two
// (its wide network is itself).
export async function limitKeys(salt, networks, limit, wide) {
  const voter = await sha256Hex(salt + "\n" + networks.voter);
  if (networks.wide === networks.voter) return [[voter, Math.min(limit, wide)]];
  return [[voter, limit], [await sha256Hex(salt + "\n" + networks.wide), wide]];
}

// ---- the listing -------------------------------------------------------------------------------------------------------

// The ids a like is counted under: for each entry a listing has as "listed", its id, or the id it had before a new name
// when it names one (`formerly`, a retired entry's id: docs/catalog.md), so that a renamed pack keeps its likes and
// its voters, as the page counts them (builder/catalog.mjs, likeKey). A set, or an error when the file is not a listing.
export function listedIds(listing) {
  if (!listing || typeof listing !== "object" || typeof listing.categories !== "object" || !Array.isArray(listing.packs)) {
    throw new Error("not a listing: no categories or no packs");
  }
  const key = (entry) => (typeof entry.formerly === "string" && entry.formerly ? entry.formerly : entry.id);
  return new Set(listing.packs.filter((entry) => entry && entry.status === "listed" && typeof entry.id === "string").map(key));
}

async function fetchListing(url) {
  if (!url) throw new Error("LISTING_URL is not set");
  const response = await fetch(url, { headers: { accept: "application/json" } });
  if (!response.ok) throw new Error("the listing answered " + response.status);
  return response.json();
}

// ---- the requests ------------------------------------------------------------------------------------------------------

function originsOf(env) {
  return new Set(String(env.ALLOWED_ORIGINS ?? "").split(",").map((origin) => origin.trim().replace(/\/+$/, "")).filter(Boolean));
}

function limitOf(env, name, otherwise) {
  const limit = Number(env[name] ?? otherwise);
  return Number.isInteger(limit) && limit > 0 ? limit : otherwise;
}

function answer(status, body, headers = {}) {
  return new Response(body === null ? null : JSON.stringify(body), {
    status,
    headers: { ...(body === null ? {} : { "Content-Type": "application/json; charset=utf-8" }), "Cache-Control": "no-store", ...headers },
  });
}

// The body as text, refused past MAX_BODY bytes whatever the request says of its length.
async function bodyText(request) {
  const said = request.headers.get("Content-Length");
  if (said !== null && Number(said) > MAX_BODY) return null;
  if (!request.body) return "";
  const reader = request.body.getReader();
  const chunks = [];
  let size = 0;
  for (;;) {
    const { done, value } = await reader.read();
    if (done) break;
    size += value.byteLength;
    if (size > MAX_BODY) {
      await reader.cancel().catch(() => {});
      return null;
    }
    chunks.push(value);
  }
  const bytes = new Uint8Array(size);
  let at = 0;
  for (const chunk of chunks) { bytes.set(chunk, at); at += chunk.byteLength; }
  return new TextDecoder("utf-8", { fatal: true }).decode(bytes);
}

// A worker. Its options are for the tests and the dev server: the store for an env (D1 by default), the listing's
// fetch, the clock in milliseconds.
export function makeWorker({ store = (env) => new D1Store(env.DB), listing: readListing = fetchListing, now = () => Date.now() } = {}) {
  const listing = { ids: null, tried: -Infinity, failed: -Infinity };
  const kept = { counts: null, at: -Infinity };
  let pruned = -Infinity;

  // The listed ids: the kept copy while it is fresh; else a new fetch, the last good copy kept when it fails. While a
  // copy is kept, a request that finds it stale fetches and the others go on with the copy.
  async function listed(env, t) {
    const due = listing.ids ? t - listing.tried >= LISTING_EVERY : t - listing.failed >= LISTING_RETRY;
    if (due) {
      listing.tried = t;
      try {
        listing.ids = listedIds(await readListing(env.LISTING_URL));
      } catch (error) {
        listing.failed = t;
        console.error("likes: the listing could not be read (" + (error && error.message) + "), " + (listing.ids ? "the last good copy kept" : "none kept"));
      }
    }
    return listing.ids;
  }

  async function counts(db, t) {
    if (!kept.counts || t - kept.counts.at >= COUNTS_FOR) kept.counts = { map: await db.counts(), at: t };
    return kept.counts.map;
  }
  function note(id, count) {
    if (!kept.counts) return;
    if (count > 0) kept.counts.map.set(id, count); else kept.counts.map.delete(id);
  }

  async function like(request, env, ctx, t, cors) {
    const why = (status, text, more = {}) => answer(status, { ...more, counted: false, why: text }, cors);
    if (!(request.headers.get("Content-Type") ?? "").toLowerCase().startsWith("application/json")) return why(415, "JSON only");
    const text = await bodyText(request).catch(() => undefined);
    if (text === null) return why(413, "body too large");
    let body;
    try { body = JSON.parse(text); } catch { return why(400, "not JSON"); }
    if (!body || typeof body !== "object" || typeof body.id !== "string" || typeof body.on !== "boolean") return why(400, "expects {\"id\": \"<id>\", \"on\": true|false}");
    const id = body.id;
    if (!ID.test(id)) return why(400, "not a pack id");
    if (typeof env.SALT !== "string" || !env.SALT) return why(500, "not set up: no SALT");
    const networks = networksOf(request.headers.get("CF-Connecting-IP"));
    if (!networks) return why(400, "no client address");
    const ids = await listed(env, t);
    if (!ids) return why(503, "the listing cannot be read just now", { id });
    const db = store(env);
    if (!ids.has(id)) return why(404, "not a listed pack", { id, count: await db.count(id) });
    if (t - pruned >= PRUNE_EVERY) {
      pruned = t;
      const pruning = db.prune(t - HOUR).catch((error) => console.error("likes: pruning failed: " + error.message));
      if (ctx && typeof ctx.waitUntil === "function") ctx.waitUntil(pruning); else await pruning;
    }
    const keys = await limitKeys(env.SALT, networks, limitOf(env, "LIMIT_PER_HOUR", DEFAULT_LIMIT), limitOf(env, "LIMIT_PER_HOUR_WIDE", DEFAULT_LIMIT_WIDE));
    if (!(await db.act(keys, t, t - HOUR))) {
      return why(429, "too many likes and unlikes from this network this hour", { id, count: await db.count(id) });
    }
    const voter = await likeVoter(env.SALT, id, networks);
    const done = body.on ? await db.like(id, voter, t - t % DAY) : await db.unlike(id, voter);
    note(id, done.count);
    if (done.changed) return answer(200, { id, count: done.count, counted: true }, cors);
    return why(200, body.on ? "already liked" : "not liked", { id, count: done.count });
  }

  async function handle(request, env, ctx) {
    const url = new URL(request.url);
    const t = Math.floor(now() / 1000);
    const origin = request.headers.get("Origin");
    const allowed = origin !== null && originsOf(env).has(origin);
    const cors = allowed ? { "Access-Control-Allow-Origin": origin, Vary: "Origin" } : { Vary: "Origin" };
    if (url.pathname !== "/counts" && url.pathname !== "/like") return answer(404, { why: "not found" }, cors);
    if (request.method === "OPTIONS") {
      if (!allowed) return answer(403, null, { Vary: "Origin" });
      return answer(204, null, {
        ...cors,
        "Access-Control-Allow-Methods": "GET, POST, OPTIONS",
        "Access-Control-Allow-Headers": "Content-Type",
        "Access-Control-Max-Age": "86400",
      });
    }
    if (url.pathname === "/counts") {
      if (request.method !== "GET" && request.method !== "HEAD") return answer(405, { why: "GET only" }, { ...cors, Allow: "GET, OPTIONS" });
      const map = await counts(store(env), t);
      return answer(200, { counts: Object.fromEntries(map) }, { ...cors, "Cache-Control": "public, max-age=" + COUNTS_FOR });
    }
    if (request.method !== "POST") return answer(405, { why: "POST only" }, { ...cors, Allow: "POST, OPTIONS" });
    if (!allowed) return answer(403, { counted: false, why: "origin not allowed" }, cors);
    return like(request, env, ctx, t, cors);
  }

  return {
    async fetch(request, env = {}, ctx) {
      try {
        return await handle(request, env, ctx);
      } catch (error) {
        console.error("likes: " + (error && error.message));
        return answer(500, { counted: false, why: "storage error" });
      }
    },
  };
}

export default makeWorker();

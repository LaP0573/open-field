// open-field likes: the worker's checks, run as `node likes/test.mjs` (no packages, one process).
//
// Every case runs twice: on the in-memory store, and on the D1 store over Node's own SQLite (node:sqlite) with
// schema.sql, so that the D1 store's statements run too. The listing and the clock are the test's own.

import worker, { makeWorker, MemoryStore, D1Store, voterKey, networksOf } from "./worker.mjs";
import { readFileSync } from "node:fs";

const SCHEMA = readFileSync(new URL("./schema.sql", import.meta.url), "utf8");
const PAGE = "https://lap0573.github.io";
const DAY_START = Date.UTC(2026, 11, 1) / 1000;     // the test clock's day; the clock starts at noon
const LISTING = {
  categories: { tools: "tools" },
  packs: [
    { id: "alpha", status: "listed" },
    { id: "8 tracks", status: "listed" },
    { id: "v1.2+x", status: "listed" },
    { id: "gamma", status: "retired" },
    { id: "delta", status: "reserved" },
    { id: "base", status: "bundled" },
    { id: "old name", status: "retired" },                        // made up: a pack renamed, its likes kept under its old id
    { id: "new name", status: "listed", formerly: "old name" },
    { id: "zeta", status: "retired" },                            // made up: a renamed pack retired in its turn
    { id: "eta", status: "retired", formerly: "zeta" },
  ],
};

let passed = 0;
let failed = 0;
const logged = [];                       // what the worker logs, held here and searched for addresses at the end
console.error = (...parts) => { logged.push(parts.join(" ")); };
function check(name, ok, detail) {
  if (ok) passed += 1;
  else { failed += 1; console.log("FAIL " + name + (detail === undefined ? "" : ": " + JSON.stringify(detail))); }
}

// A D1 binding over node:sqlite: prepare, bind, first, all, run, batch (in one transaction), as the worker uses them.
async function sqliteD1() {
  const { DatabaseSync } = await import("node:sqlite");
  const db = new DatabaseSync(":memory:");
  db.exec(SCHEMA);
  const reads = (sql) => /^\s*SELECT/i.test(sql);
  const execute = ({ sql, args }) => {
    if (reads(sql)) return { results: db.prepare(sql).all(...args), success: true, meta: { changes: 0 } };
    const done = db.prepare(sql).run(...args);
    return { results: [], success: true, meta: { changes: Number(done.changes) } };
  };
  const statement = (sql, args = []) => ({
    sql, args,
    bind: (...values) => statement(sql, values),
    first: async (column) => {
      const row = db.prepare(sql).get(...args);
      return row === undefined ? null : column === undefined ? row : row[column];
    },
    all: async () => execute({ sql, args }),
    run: async () => execute({ sql, args }),
  });
  return {
    sqlite: db,
    prepare: (sql) => statement(sql),
    batch: async (list) => {
      db.exec("BEGIN");
      try { const out = list.map(execute); db.exec("COMMIT"); return out; } catch (error) { db.exec("ROLLBACK"); throw error; }
    },
  };
}

// Each store with what it holds: rows() gives {likes: [{pack, voter, at}], actions: [{voter, at}]}.
const STORES = {
  memory: async () => {
    const store = new MemoryStore();
    const rows = () => ({
      likes: [...store.likes].flatMap(([pack, voters]) => [...voters].map(([voter, at]) => ({ pack, voter, at }))),
      actions: [...store.actions].flatMap(([voter, times]) => times.map((at) => ({ voter, at }))),
    });
    return { store, rows, dump: () => JSON.stringify([[...store.likes].map(([p, v]) => [p, [...v]]), [...store.actions]]) };
  },
  d1: async () => {
    const db = await sqliteD1();
    const rows = () => ({ likes: db.sqlite.prepare("SELECT pack, voter, at FROM likes").all(), actions: db.sqlite.prepare("SELECT voter, at FROM actions").all() });
    return { store: new D1Store(db), rows, dump: () => JSON.stringify([db.sqlite.prepare("SELECT * FROM likes").all(), db.sqlite.prepare("SELECT * FROM actions").all()]) };
  },
};

async function setup(kind, { limit = "30", wide, listing } = {}) {
  const { store, rows, dump } = await STORES[kind]();
  let clock = Date.UTC(2026, 11, 1, 12);
  const fetched = { n: 0 };
  const readListing = listing ?? (async () => { fetched.n += 1; return LISTING; });
  const unit = makeWorker({ store: () => store, listing: readListing, now: () => clock });
  const env = { SALT: "a test salt", ALLOWED_ORIGINS: PAGE + ", http://localhost:8000", LIMIT_PER_HOUR: limit, LISTING_URL: "https://example.invalid/packs.json" };
  if (wide !== undefined) env.LIMIT_PER_HOUR_WIDE = wide;
  const post = async (body, { ip = "203.0.113.5", origin = PAGE, type = "application/json", headers = {} } = {}) => {
    const sent = { "Content-Type": type, "CF-Connecting-IP": ip, ...headers };
    if (origin !== null) sent.Origin = origin;
    const response = await unit.fetch(new Request("https://likes.example/like", { method: "POST", headers: sent, body: typeof body === "string" ? body : JSON.stringify(body) }), env, undefined);
    return { status: response.status, headers: response.headers, json: await response.json().catch(() => null) };
  };
  const like = (id, on = true, ip) => post({ id, on }, { ip });
  const counts = async (origin = PAGE) => {
    const headers = origin === null ? {} : { Origin: origin };
    const response = await unit.fetch(new Request("https://likes.example/counts", { headers }), env, undefined);
    return { status: response.status, headers: response.headers, json: await response.json() };
  };
  return { unit, env, post, like, counts, rows, dump, fetched, advance: (seconds) => { clock += seconds * 1000; } };
}

async function cases(kind) {
  const at = (name) => kind + ": " + name;

  { // counts
    const t = await setup(kind);
    check(at("an empty counter answers no counts"), JSON.stringify((await t.counts()).json) === '{"counts":{}}');
    const one = await t.like("alpha", true, "203.0.113.5");
    check(at("a first like is counted"), one.status === 200 && one.json.counted === true && one.json.count === 1 && one.json.id === "alpha" && !("why" in one.json), one.json);
    await t.like("alpha", true, "198.51.100.7");
    await t.like("8 tracks", true, "198.51.100.7");
    const got = await t.counts();
    check(at("counts gives every liked pack"), JSON.stringify(got.json) === '{"counts":{"alpha":2,"8 tracks":1}}', got.json);
    check(at("counts may be cached a minute"), got.headers.get("Cache-Control") === "public, max-age=60", got.headers.get("Cache-Control"));
    check(at("counts sends the CORS header to the page"), got.headers.get("Access-Control-Allow-Origin") === PAGE);
  }

  { // a second like, and unlike
    const t = await setup(kind);
    await t.like("alpha");
    const again = await t.like("alpha");
    check(at("a second like from the same voter is not counted"), again.status === 200 && again.json.counted === false && again.json.count === 1 && again.json.why === "already liked", again.json);
    const off = await t.like("alpha", false);
    check(at("an unlike takes the like back"), off.json.counted === true && off.json.count === 0, off.json);
    const offAgain = await t.like("alpha", false);
    check(at("an unlike with no like is not counted"), offAgain.json.counted === false && offAgain.json.count === 0 && offAgain.json.why === "not liked", offAgain.json);
    check(at("a pack back at no likes leaves the counts"), JSON.stringify((await t.counts()).json) === '{"counts":{}}');
    const back = await t.like("alpha");
    check(at("a like after an unlike is counted again"), back.json.counted === true && back.json.count === 1, back.json);
  }

  { // one /56 is one voter
    const t = await setup(kind);
    const first = await t.like("alpha", true, "2001:db8:1:200::1");
    const same = await t.like("alpha", true, "2001:DB8:1:2ff:ffff:ffff:ffff:ffff");
    const sameLong = await t.like("alpha", true, "2001:0db8:0001:0234:0000:0000:0000:0009");
    const other = await t.like("alpha", true, "2001:db8:1:300::1");
    check(at("IPv6 addresses in one /56 are one voter, counted once"), first.json.counted && !same.json.counted && !sameLong.json.counted && sameLong.json.count === 1, [first.json, same.json, sameLong.json]);
    check(at("another /56 of the same /48 is another voter"), other.json.counted === true && other.json.count === 2, other.json);
    await t.like("8 tracks", true, "198.51.100.7");
    const mapped = await t.like("8 tracks", true, "::ffff:198.51.100.7");
    check(at("an IPv4-mapped address is its IPv4 voter"), mapped.json.counted === false && mapped.json.count === 1, mapped.json);
    const near = await t.like("8 tracks", true, "198.51.100.8");
    check(at("an IPv4 address next to it is another voter"), near.json.counted === true && near.json.count === 2, near.json);
    const stored = t.dump();
    check(at("no address is stored"), !/\d+\.\d+\.\d+\.\d+|[0-9a-f]:[0-9a-f]|::|\/(48|56|64)/i.test(stored), stored);
  }

  { // what is stored: a like's voter is of its pack, its time is its day; the limits' rows are of the network alone
    const t = await setup(kind);
    await t.like("alpha", true, "203.0.113.5");
    await t.like("8 tracks", true, "203.0.113.5");
    let { likes, actions } = t.rows();
    const voters = likes.map((row) => row.voter);
    check(at("one network's likes of two packs are stored under two voters"), likes.length === 2 && new Set(voters).size === 2 && voters.every((voter) => /^[0-9a-f]{64}$/.test(voter)), likes);
    check(at("an IPv4 action keeps one row, of the network alone"), actions.length === 2 && new Set(actions.map((row) => row.voter)).size === 1 && !voters.includes(actions[0].voter), actions);
    check(at("a like's time is its day"), likes.every((row) => Number(row.at) === DAY_START), likes);
    t.advance(11 * 3600 + 59 * 60);
    await t.like("v1.2+x", true, "2001:db8:7:100::1");
    ({ likes, actions } = t.rows());
    check(at("a like at 23:59 is of its day"), Number(likes.find((row) => row.pack === "v1.2+x").at) === DAY_START, likes);
    const six = actions.filter((row) => Number(row.at) === DAY_START + 12 * 3600 + 11 * 3600 + 59 * 60);
    check(at("an IPv6 action keeps two rows, its /56 and its /48, at its second"), six.length === 2 && six[0].voter !== six[1].voter && !six.some((row) => voters.includes(row.voter)), actions);
  }

  { // the wide limit: one /48 holds 256 /56s
    const t = await setup(kind, { limit: "3", wide: "4" });
    const a = await t.like("alpha", true, "2001:db8:5:100::1"), b = await t.like("alpha", false, "2001:db8:5:100::1"), c = await t.like("alpha", true, "2001:db8:5:100::1");
    const d = await t.like("8 tracks", true, "2001:db8:5:200::1");
    check(at("two /56s of one /48 act up to its limit"), a.json.counted && b.json.counted && c.json.counted && d.json.counted, [a.json, b.json, c.json, d.json]);
    const e = await t.like("v1.2+x", true, "2001:db8:5:300::1");
    check(at("past the /48's limit a /56 with no action of its own is refused"), e.status === 429 && e.json.counted === false && e.json.count === 0, e.json);
    const f = await t.like("v1.2+x", true, "2001:db8:5:200::1");
    check(at("so is one under its own limit"), f.status === 429, f.json);
    const g = await t.like("v1.2+x", true, "2001:db8:6:100::1");
    check(at("another /48 is not held by it"), g.json.counted === true, g.json);
    check(at("a refused action left no row"), t.rows().actions.length === 4 * 2 + 2, t.rows().actions.length);
    t.advance(3600 + 1);
    const later = await t.like("v1.2+x", true, "2001:db8:5:300::1");
    check(at("an hour later the /48 may act again"), later.json.counted === true && later.json.count === 2, later.json);
  }

  { // an IPv4 address is held to the lower limit once
    const t = await setup(kind, { limit: "30", wide: "2" });
    const a = await t.like("alpha"), b = await t.like("8 tracks"), c = await t.like("v1.2+x");
    check(at("an IPv4 address is held to the lower of the two limits"), a.json.counted && b.json.counted && c.status === 429, [a.json, b.json, c.json]);
  }

  { // the hourly limit
    const t = await setup(kind, { limit: "3" });
    const a = await t.like("alpha"), b = await t.like("alpha", false), c = await t.like("alpha");
    const d = await t.like("8 tracks");
    check(at("actions up to the limit pass"), a.json.counted && b.json.counted && c.json.counted, [a.json, b.json, c.json]);
    check(at("an action past the hourly limit is refused"), d.status === 429 && d.json.counted === false && /hour/.test(d.json.why) && d.json.count === 0, d.json);
    const repeat = await t.like("alpha");
    check(at("a refused action changes nothing"), repeat.status === 429 && repeat.json.count === 1, repeat.json);
    const elsewhere = await t.like("8 tracks", true, "192.0.2.44");
    check(at("another voter is not held by it"), elsewhere.json.counted === true, elsewhere.json);
    t.advance(3600 - 1);
    check(at("the limit holds for the hour"), (await t.like("8 tracks")).status === 429);
    t.advance(2);
    const later = await t.like("8 tracks");
    check(at("an hour later the voter may act again"), later.status === 200 && later.json.counted === true, later.json);
  }

  { // ids
    const t = await setup(kind);
    const unknown = await t.like("nosuch");
    check(at("an unknown id is refused"), unknown.status === 404 && unknown.json.counted === false && unknown.json.why === "not a listed pack", unknown.json);
    for (const id of ["gamma", "delta", "base"]) {
      const got = await t.like(id);
      check(at("a " + LISTING.packs.find((entry) => entry.id === id).status + " id is refused"), got.status === 404 && got.json.counted === false, got.json);
    }
    for (const id of ["", "a/b", "../alpha", "a\\b", "a:b", "a*b", "a?b", "a\"b", "a<b", "a>b", "a|b", " alpha", "alpha ", ".alpha", "alpha.",
      "x".repeat(16), "x".repeat(65), "café", "a\tb", "a\nb", "a\x7fb"]) {
      const got = await t.like(id);
      check(at("an id not of the allowed form is refused (" + JSON.stringify(id.slice(0, 10)) + ")"), got.status === 400 && got.json.counted === false, got.json);
    }
    for (const id of ["x".repeat(15), "a.b", "a+b", "a b", "(a)~[b]#{c}!", "@'%&,;=$^`"]) {
      const got = await t.like(id);
      check(at("an id of the listing's form is looked up (" + id + ")"), got.status === 404 && got.json.why === "not a listed pack", got.json);
    }
    const wrong = await t.post({ id: "alpha", on: "yes" });
    check(at("on must be true or false"), wrong.status === 400, wrong.json);
    check(at("refusals counted nothing"), JSON.stringify((await t.counts()).json) === '{"counts":{}}');
    const dotted = await t.like("v1.2+x");
    check(at("a listed id with + and . is counted"), dotted.status === 200 && dotted.json.counted === true && dotted.json.id === "v1.2+x", dotted.json);
  }

  { // a pack with a new name (made up): counted under the id it had before, never under its new one
    const t = await setup(kind);
    const first = await t.like("old name", true, "192.0.2.10");
    check(at("a like of a renamed pack's former id is counted"), first.status === 200 && first.json.counted === true && first.json.id === "old name" && first.json.count === 1, first.json);
    const again = await t.like("old name", true, "192.0.2.10");
    check(at("the same voter cannot like it twice"), again.json.counted === false && again.json.why === "already liked" && again.json.count === 1, again.json);
    const own = await t.like("new name", true, "192.0.2.11");
    check(at("its new id takes no like"), own.status === 404 && own.json.why === "not a listed pack" && own.json.counted === false, own.json);
    for (const id of ["zeta", "eta"]) {
      const got = await t.like(id, true, "192.0.2.12");
      check(at("a retired entry's former id and its own take no like (" + id + ")"), got.status === 404 && got.json.counted === false, got.json);
    }
    check(at("the counts name the former id alone"), JSON.stringify((await t.counts()).json) === '{"counts":{"old name":1}}', (await t.counts()).json);
    const off = await t.like("old name", false, "192.0.2.10");
    check(at("an unlike of the former id still works"), off.json.counted === true && off.json.count === 0, off.json);
  }

  { // the likes of a pack before its new name carry over, voters and all
    let answer = { categories: {}, packs: [{ id: "old name", status: "listed" }] };
    const t = await setup(kind, { listing: async () => answer });
    await t.like("old name", true, "192.0.2.20");
    await t.like("old name", true, "192.0.2.21");
    answer = LISTING;                                               // renamed: the old entry retired, the new one names it
    t.advance(10 * 60);
    const again = await t.like("old name", true, "192.0.2.20");
    check(at("after the rename a voter who liked it cannot like it again"), again.json.counted === false && again.json.why === "already liked" && again.json.count === 2, again.json);
    const off = await t.like("old name", false, "192.0.2.21");
    check(at("after the rename a voter's like can be taken back"), off.json.counted === true && off.json.count === 1, off.json);
    const fresh = await t.like("old name", true, "192.0.2.22");
    check(at("after the rename a new voter's like adds to the old count"), fresh.json.counted === true && fresh.json.count === 2, fresh.json);
  }

  { // origins
    const t = await setup(kind);
    const evil = await t.post({ id: "alpha", on: true }, { origin: "https://evil.example" });
    check(at("a POST from another origin is refused"), evil.status === 403 && evil.json.counted === false && evil.headers.get("Access-Control-Allow-Origin") === null, evil.json);
    const none = await t.post({ id: "alpha", on: true }, { origin: null });
    check(at("a POST with no origin is refused"), none.status === 403 && none.json.counted === false, none.json);
    const local = await t.post({ id: "alpha", on: true }, { origin: "http://localhost:8000" });
    check(at("a POST from the second allowed origin is counted"), local.json.counted === true && local.headers.get("Access-Control-Allow-Origin") === "http://localhost:8000", local.json);
    const counted = await t.counts("https://evil.example");
    check(at("counts answers another origin without the CORS header"), counted.status === 200 && counted.headers.get("Access-Control-Allow-Origin") === null && counted.json.counts.alpha === 1);
    const plain = await t.counts(null);
    check(at("counts answers a request with no origin"), plain.status === 200 && plain.headers.get("Access-Control-Allow-Origin") === null);
  }

  { // the preflight
    const t = await setup(kind);
    const ask = (origin) => t.unit.fetch(new Request("https://likes.example/like", { method: "OPTIONS", headers: { Origin: origin, "Access-Control-Request-Method": "POST", "Access-Control-Request-Headers": "content-type" } }), t.env);
    const good = await ask(PAGE);
    check(at("the preflight is answered for the page"), good.status === 204 && good.headers.get("Access-Control-Allow-Origin") === PAGE
      && /POST/.test(good.headers.get("Access-Control-Allow-Methods")) && /content-type/i.test(good.headers.get("Access-Control-Allow-Headers")), [good.status, [...good.headers]]);
    const bad = await ask("https://evil.example");
    check(at("the preflight is refused to another origin"), bad.status === 403 && bad.headers.get("Access-Control-Allow-Origin") === null, bad.status);
  }

  { // bodies
    const t = await setup(kind);
    const big = await t.post(JSON.stringify({ id: "alpha", on: true, pad: "x".repeat(1100) }));
    check(at("a body over 1 KB is refused"), big.status === 413 && big.json.counted === false, big.json);
    const said = await t.post({ id: "alpha", on: true }, { headers: { "Content-Length": "4096" } });
    check(at("a body said to be over 1 KB is refused"), said.status === 413, said.json);
    const text = await t.post({ id: "alpha", on: true }, { type: "text/plain" });
    check(at("a body not of JSON's type is refused"), text.status === 415, text.json);
    const broken = await t.post("{id: alpha");
    check(at("a body that is not JSON is refused"), broken.status === 400, broken.json);
    const list = await t.post("[1,2]");
    check(at("a body that is not an object is refused"), list.status === 400, list.json);
    check(at("refused bodies counted nothing"), JSON.stringify((await t.counts()).json) === '{"counts":{}}');
    const get = await t.unit.fetch(new Request("https://likes.example/like"), t.env);
    check(at("a GET of /like is refused"), get.status === 405);
    const elsewhere = await t.unit.fetch(new Request("https://likes.example/"), t.env);
    check(at("another path is not found"), elsewhere.status === 404);
  }

  { // the listing: fetched at most every 10 minutes, the last good copy kept when a fetch fails
    let answer = LISTING;
    let n = 0;
    const t = await setup(kind, { listing: async () => { n += 1; if (answer instanceof Error) throw answer; return answer; } });
    await t.like("alpha", true, "192.0.2.1");
    await t.like("alpha", true, "192.0.2.2");
    t.advance(9 * 60);
    await t.like("alpha", true, "192.0.2.3");
    check(at("the listing is fetched once in ten minutes"), n === 1, n);
    answer = new Error("down");
    t.advance(2 * 60);
    const kept = await t.like("alpha", true, "192.0.2.4");
    check(at("a failed fetch keeps the last good copy"), n === 2 && kept.json.counted === true && kept.json.count === 4, [n, kept.json]);
    await t.like("8 tracks", true, "192.0.2.4");
    check(at("a failed fetch is not tried again at once"), n === 2, n);
    answer = { categories: {}, packs: [{ id: "alpha", status: "retired" }, { id: "8 tracks", status: "listed" }] };
    t.advance(10 * 60);
    const retired = await t.like("alpha", true, "192.0.2.5");
    check(at("a new copy replaces the old one"), n === 3 && retired.status === 404, [n, retired.json]);
    answer = { packs: "not a listing" };
    t.advance(10 * 60);
    const still = await t.like("8 tracks", true, "192.0.2.6");
    check(at("a copy that is not a listing keeps the last good one"), n === 4 && still.json.counted === true, [n, still.json]);
  }

  { // no listing ever read
    let n = 0;
    const t = await setup(kind, { listing: async () => { n += 1; throw new Error("down"); } });
    const first = await t.like("alpha");
    check(at("with no copy of the listing a like is refused"), first.status === 503 && first.json.counted === false, first.json);
    await t.like("alpha");
    check(at("with no copy the fetch waits a minute"), n === 1, n);
    t.advance(61);
    await t.like("alpha");
    check(at("with no copy the fetch is tried again after a minute"), n === 2, n);
  }

  { // set up
    const t = await setup(kind);
    delete t.env.SALT;
    const got = await t.like("alpha");
    check(at("with no salt nothing is counted"), got.status === 500 && got.json.counted === false, got.json);
  }
}

check("the default export has a fetch", typeof worker.fetch === "function");
check("an IPv6 voter is its /56", voterKey("2001:db8:a:bcd:1:2:3:4") === "6 2001:db8:a:b00::/56" && voterKey("2001:db8:a:b00::") === voterKey("2001:db8:a:bff:ffff::1")
  && voterKey("2001:db8:a:c00::") !== voterKey("2001:db8:a:bff::"));
check("an IPv6 address's wide network is its /48", JSON.stringify(networksOf("2001:db8:a:bcd::1")) === '{"voter":"6 2001:db8:a:b00::/56","wide":"6 2001:db8:a::/48"}'
  && networksOf("[2001:DB8:A:FF00::1%eth0]").wide === "6 2001:db8:a::/48");
check("an IPv4 voter is its address, its own wide network", voterKey(" 192.0.2.1 ") === "4 192.0.2.1" && voterKey("::ffff:c000:201") === "4 192.0.2.1"
  && JSON.stringify(networksOf("::ffff:192.0.2.1")) === '{"voter":"4 192.0.2.1","wide":"4 192.0.2.1"}');
check("a bad address is no voter", [null, "", "1.2.3", "300.1.1.1", "1::2::3", "1:2:3:4:5:6:7:8:9", "hello"].every((text) => voterKey(text) === null));

await cases("memory");
await cases("d1");
check("the worker logged the failed fetches", logged.some((line) => /the last good copy kept/.test(line)), logged);
check("no address is logged", !logged.some((line) => /\d+\.\d+\.\d+\.\d+|2001|db8/i.test(line)), logged);

console.log((failed ? "FAILED: " : "ok: ") + passed + " checks passed, " + failed + " failed");
process.exitCode = failed ? 1 : 0;

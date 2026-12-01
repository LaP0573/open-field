// open-field likes on this PC, for trying the install page: `node likes/dev.mjs` serves the worker on
// http://localhost:8787 with the in-memory store (the likes are gone when it stops).
//
// The listing is builder/packs.json beside it (`python -I tools/catalog_check.py --join builder/packs.json` writes it),
// or a few made-up ids when that file is missing. The page is expected at http://localhost:8000 (ALLOWED_ORIGINS in the
// environment changes that). The voter is the address the request comes from; add `?as=<address>` to a request to be
// another voter, for example `?as=192.0.2.7` or `?as=2001:db8:1:2::1`.

import { createServer } from "node:http";
import { readFile } from "node:fs/promises";
import { randomBytes } from "node:crypto";
import { makeWorker, MemoryStore } from "./worker.mjs";

const PORT = 8787;
const LISTING_FILE = new URL("../builder/packs.json", import.meta.url);
const MADE_UP = {
  categories: { tools: "tools" },
  packs: [
    { id: "alpha", status: "listed" },
    { id: "beta", status: "listed" },
    { id: "gamma ray", status: "listed" },
    { id: "omega", status: "retired" },
  ],
};
const MAX_READ = 64 * 1024;   // the dev server reads no more of a body; the worker refuses anything past 1 KB anyway

async function readListing() {
  try {
    return JSON.parse(await readFile(LISTING_FILE, "utf8"));
  } catch (error) {
    if (error.code !== "ENOENT") throw error;
    return MADE_UP;
  }
}

const store = new MemoryStore();
const unit = makeWorker({ store: () => store, listing: readListing });
const env = {
  SALT: randomBytes(32).toString("hex"),
  ALLOWED_ORIGINS: process.env.ALLOWED_ORIGINS || "http://localhost:8000",
  LISTING_URL: LISTING_FILE.href,
  LIMIT_PER_HOUR: process.env.LIMIT_PER_HOUR || "30",
};

const server = createServer(async (incoming, outgoing) => {
  try {
    const url = new URL(incoming.url, "http://localhost:" + PORT);
    const as = url.searchParams.get("as");
    url.searchParams.delete("as");
    const chunks = [];
    let size = 0;
    for await (const chunk of incoming) {
      if (size < MAX_READ) chunks.push(chunk);
      size += chunk.length;
    }
    const headers = new Headers();
    for (const [name, value] of Object.entries(incoming.headers)) {
      if (Array.isArray(value)) value.forEach((one) => headers.append(name, one));
      else if (value !== undefined) headers.set(name, value);
    }
    headers.set("CF-Connecting-IP", as ?? incoming.socket.remoteAddress ?? "");
    const hasBody = !["GET", "HEAD"].includes(incoming.method);
    const request = new Request(url, { method: incoming.method, headers, body: hasBody ? Buffer.concat(chunks) : undefined });
    const response = await unit.fetch(request, env);
    outgoing.writeHead(response.status, Object.fromEntries(response.headers));
    outgoing.end(Buffer.from(await response.arrayBuffer()));
    console.log(incoming.method + " " + url.pathname + " " + response.status);
  } catch (error) {
    outgoing.writeHead(500, { "Content-Type": "text/plain" });
    outgoing.end(String(error && error.message));
  }
});

server.listen(PORT, "localhost", async () => {
  const listing = await readListing().catch(() => null);
  const from = listing === MADE_UP ? "made-up ids (" + MADE_UP.packs.filter((entry) => entry.status === "listed").map((entry) => entry.id).join(", ") + "), as builder/packs.json is missing" : "builder/packs.json";
  console.log("likes: http://localhost:" + PORT + " (GET /counts, POST /like), the listing from " + from + ", for the page at " + env.ALLOWED_ORIGINS + "; Ctrl+C stops it");
});

# Likes

A small like counter for the install page's pack cards: one click, no sign-in, one like per network per pack. It is a
Cloudflare Worker (`worker.mjs`) with a D1 database (`schema.sql`), both on Cloudflare's free plan.

- `GET /counts` answers `{"counts": {"<id>": n}}` for every pack with at least one like. Browsers may keep it a minute.
- `POST /like` with `{"id": "<id>", "on": true}` adds a like, `"on": false` takes it back. The answer is
  `{"id", "count", "counted"}`, and `"why"` when nothing was counted (already liked, the hourly limit, not a listed
  pack, and so on).

## What it stores

A voter is a network: an IPv4 address as it is, an IPv6 address cut to its /56 (the block a home is often given). An
IPv4 address written as IPv6 (`::ffff:1.2.3.4`) is its IPv4 address.

For each like: the pack's id, a voter, and the day. The voter is the SHA-256 of a secret salt, the pack's id and the
network, so one network's likes of two packs are stored under two codes that cannot be matched to each other. The time
is rounded down to the day. The address itself is never stored nor logged, and there is no cookie.

For the hourly limits it also keeps, for an hour, one row a like or unlike: the SHA-256 of the salt and the network
alone, and the time to the second. An IPv6 action keeps a second such row, for its /48.

## How the limits work

- One like per voter per pack: the table's key is the pack and the voter, so a second like from the same network
  counts nothing.
- At most `LIMIT_PER_HOUR` likes and unlikes per voter per hour (30 by default), and at most `LIMIT_PER_HOUR_WIDE` per
  IPv6 /48 (120 by default): a free tunnel gives a whole /48, which holds 256 voters. Past either, the worker answers
  429. An IPv4 address has only its own limit (the lower of the two, if the wide one is set lower).
- Only packs the published listing (`LISTING_URL`, the page's `packs.json`) has as `listed`. The worker reads it at most
  every 10 minutes and keeps it in memory; when a read fails, the last good copy is used. A pack with a new name (its
  entry's `formerly`, [docs/catalog.md](../docs/catalog.md#a-new-name)) is counted under the id it had before, as the
  page counts it: its likes and its voters carry over, and its new id takes none.
- Ids as the listing's check takes them (`id_in_form` in `tools/catalog_check.py`): 1 to 15 printable ASCII
  characters, none of `/ \ : * ? " < > |`, no space or dot at either end. Bodies of 1 KB at most, JSON only.
- `POST` only from the origins in `ALLOWED_ORIGINS`: from any other origin, or with none, it is refused.

Anyone who can change networks can like a pack again; the limits make inflating a count slow, not impossible.

## Trying it on this PC

From the repository's top folder:

```bash
node likes/test.mjs      # the checks, no packages needed
node likes/dev.mjs       # the worker on http://localhost:8787, likes kept in memory, for the page at http://localhost:8000
```

`dev.mjs` reads the listing from the joined listing the page reads, packs.json beside it, which the listing's check
writes with `--join` (or a few made-up ids without it); `ALLOWED_ORIGINS` in the environment names another page's
address. Add `?as=<address>` to a request to try it as another network. The page asks it when it is served from this
computer (localhost) and opened with `?likes=http://localhost:8787` at the end of its address; anywhere else it asks
only the counter `LIKES` names (below).

## Deploying it

The maintainer deploys it, with Node installed, from a copy of this folder kept outside the repository, so that the
database's id never lands in this public tree (this `wrangler.toml` keeps its placeholder):

```bash
npx wrangler login --scopes account:read user:read workers:write workers_scripts:write d1:write   # only what it needs
npx wrangler d1 create open-field-likes                                  # put the database_id it prints into the copy's wrangler.toml
npx wrangler d1 execute open-field-likes --remote --file=schema.sql
node -e "process.stdout.write(require('crypto').randomBytes(32).toString('hex'))" | npx wrangler secret put SALT
npx wrangler deploy                                                       # prints the worker's address
npx wrangler logout                                                       # no Cloudflare access left on the computer
```

The salt goes straight from the first command to Cloudflare and is never shown nor written down. Never change it: a
new salt makes every network a new voter.

`LIKES` in `builder/catalog.mjs` names the deployed counter, and the tree's checks (`tools/tests/test_tree.py`,
`builder/validate-install.mjs`) hold it to that one address or to empty: a change that points the page at another
counter fails them. Empty, the page shows no likes and asks nothing.

## The free plan

As Cloudflare states its free plan today (check them again at deploy time, they change): Workers, 100,000 requests a
day and 10 ms of CPU time a request; D1, 5 million rows read a day, 100,000 rows written a day and 5 GB of storage. A
like writes a few rows (its action, the like, and their index entries); a look at the counts reads one row a like, and
the worker keeps its answer a minute.

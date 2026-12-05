// open-field: a pack's manual, as the install page reads it.
//
// A listed entry may name a Markdown file in its own repository, `manual: {path}` (catalog.mjs: manualPath); its author
// changes it without a pull request here. readManual turns that file's text into a tree the page draws with plain text
// alone: a title, a lead, cards, and in them paragraphs, lines of keys, a legend of the knobs, lists, steps, notes, sub
// headings, pictures, tables and mono boxes. Nothing in the file is ever treated as HTML or as code; what the tree does
// not know is kept as the plain text it is. The page draws the tree with textContent only.
//
// Pure: no browser object, no Node API, nothing from another module. It never throws, and it reads a text in time
// linear in its length (no pattern here can backtrack on a long line), so a hostile file costs the page nothing.

export const MANUAL_LARGEST = 64 * 1024;           // the largest manual file the page takes, in bytes
export const MANUAL_CARDS_MOST = 24;               // the most cards; text after the last one's end is left out
export const MANUAL_BLOCKS_MOST = 400;             // the most blocks, lead and cards together; the rest left out
export const MANUAL_PICTURES_MOST = 12;            // the most pictures (distinct paths) a manual shows
export const MANUAL_PICTURE_LARGEST = 300 * 1024;  // the largest picture, in bytes
export const MANUAL_PICTURE_SIDE_MOST = 1600;      // a picture's most width and most height, in pixels
export const MANUAL_TABLE_COLUMNS_MOST = 4;
export const MANUAL_TABLE_ROWS_MOST = 40;

const HEADING_LONGEST = 80, ALT_LONGEST = 160, HREF_LONGEST = 300, PATH_LONGEST = 200;
const PATH_PART = /^[A-Za-z0-9 _.()+-]+$/;
const KNOBS = { blue: "blue", ochre: "ochre", grey: "grey", gray: "grey", orange: "orange", red: "orange" };
const JOINERS = new Set(["then", "or", "and", "hold", "tap", "turn", "press"]);
const PUNCTUATION = "!\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~";

const cut = (text, most) => (text.length > most ? text.slice(0, most) : text);
const wordChar = (c) => c !== undefined && /[A-Za-z0-9]/.test(c);
const space = (c) => c === undefined || c === " ";

// A path of the repository, every part in form and none `.` or `..`, ending in .png, 1 to PATH_LONGEST characters; or
// null.
function picturePath(path) {
  if (typeof path !== "string" || path.length < 1 || path.length > PATH_LONGEST || !/\.png$/i.test(path)) return null;
  return path.split("/").every((part) => part && part !== "." && part !== ".." && PATH_PART.test(part)) ? path : null;
}

// A picture's path as the file writes it, resolved against the manual's folder as GitHub resolves it; null when it
// leaves the repository, names another site or is out of form.
function resolvePicture(folder, written) {
  if (!written || written[0] === "/") return null;
  if (!written.split("/").every((part) => part && part !== "." && part !== ".." && PATH_PART.test(part))) return null;
  return picturePath(folder ? folder + "/" + written : written);
}

// `![alt](path)` or `![alt](path "title")`, the whole of a trimmed line: {alt, written}, or null.
function pictureLine(line) {
  if (!line.startsWith("![") || line[line.length - 1] !== ")") return null;
  let depth = 0, k = 1;
  for (; k < line.length; k++) {
    const c = line[k];
    if (c === "\\") { k++; continue; }
    if (c === "[") depth++;
    else if (c === "]" && --depth === 0) break;
  }
  if (k >= line.length || line[k + 1] !== "(") return null;
  const inside = line.slice(k + 2, -1).trim(), gap = inside.indexOf(" ");
  const written = gap < 0 ? inside : inside.slice(0, gap), said = gap < 0 ? "" : inside.slice(gap + 1).trim();
  if (said && !(said.length >= 2 && ((said[0] === '"' && said.endsWith('"')) || (said[0] === "'" && said.endsWith("'")) || (said[0] === "(" && said.endsWith(")"))))) return null;
  return { alt: line.slice(2, k), written };
}

// The runs of a paragraph, an item, a note or a cell: keys, knobs, bold, italic, links and plain text, adjacent text
// joined and empty text left out. No nesting: the inside of a mark is plain text.
function runsOf(s) {
  const runs = [];
  let text = "";
  const add = (run) => {
    if (text) { runs.push({ t: "text", text }); text = ""; }
    if (run) runs.push(run);
  };
  // each `[` and the `]` that closes it, escaped ones aside: one pass
  const closes = new Int32Array(s.length).fill(-1), open = [];
  for (let k = 0; k < s.length; k++) {
    if (s[k] === "\\") { k++; continue; }
    if (s[k] === "[") open.push(k);
    else if (s[k] === "]" && open.length) closes[open.pop()] = k;
  }
  // the next place of a mark from a place: each search starts past the last one found, so all of them read the text once
  const seen = new Map();
  const next = (mark, from) => {
    const was = seen.get(mark);
    if (was && from >= was.from && (was.at < 0 || was.at >= from)) return was.at;
    const at = s.indexOf(mark, from);
    seen.set(mark, { from, at });
    return at;
  };
  for (let i = 0; i < s.length;) {
    const c = s[i];
    if (c === "\\" && i + 1 < s.length && PUNCTUATION.includes(s[i + 1])) { text += s[i + 1]; i += 2; continue; }
    if (c === "`") {
      const end = next("`", i + 1);
      if (end < 0) { text += c; i++; continue; }
      const inside = s.slice(i + 1, end).trim(), knob = KNOBS[inside.toLowerCase()];
      if (inside) add(knob ? { t: "knob", knob, text: inside } : { t: "key", text: inside });
      i = end + 1;
      continue;
    }
    if (c === "*" || c === "_") {
      const n = s[i + 1] === c ? 2 : 1, mark = c.repeat(n);
      if (!space(s[i + n]) && !(c === "_" && wordChar(s[i - 1]))) {
        const end = next(mark, i + n);
        if (end > i + n && !space(s[end - 1]) && !(c === "_" && wordChar(s[end + n]))) {
          add({ t: n === 2 ? "b" : "i", text: s.slice(i + n, end) });
          i = end + n;
          continue;
        }
      }
      text += mark; i += n;
      continue;
    }
    const picture = c === "!" && s[i + 1] === "[";
    const at = picture ? i + 1 : i;
    if ((c === "[" || picture) && closes[at] >= 0 && s[closes[at] + 1] === "(") {
      const end = closes[at], last = destinationEnd(s, end + 2);
      if (last >= 0) {
        const label = s.slice(at + 1, end), href = s.slice(end + 2, last).trim();
        if (!picture && hrefOk(href)) add({ t: "link", text: label.trim() || href, href });
        else text += label;
        i = last + 1;
        continue;
      }
    }
    text += c; i++;
  }
  add(null);
  return runs;
}

// The `)` that ends a link's address begun at `from`, the parentheses inside it paired; -1 when there is none within
// DESTINATION_LONGEST characters (so a text of many unclosed links is still read once).
const DESTINATION_LONGEST = 2 * HREF_LONGEST;
function destinationEnd(s, from) {
  let depth = 0;
  for (let k = from; k < s.length && k < from + DESTINATION_LONGEST; k++) {
    if (s[k] === "\\") { k++; continue; }
    if (s[k] === "(") depth++;
    else if (s[k] === ")" && depth-- === 0) return k;
  }
  return -1;
}

// A link the page may give: https, no space or control character, at most HREF_LONGEST characters.
function hrefOk(href) {
  return href.length > 8 && href.length <= HREF_LONGEST && /^https:\/\//.test(href) &&!/[\s\x00-\x1f\x7f]/.test(href);
}

// Runs made only of keys or knobs and joiner words (+ , / then or and hold tap turn press), at least one key or knob.
function keysLine(runs) {
  let keys = 0;
  for (const run of runs) {
    if (run.t === "key" || run.t === "knob") { keys++; continue; }
    if (run.t !== "text") return false;
    if (!run.text.toLowerCase().replace(/[+,/]/g, " ").split(" ").every((word) => !word || JOINERS.has(word))) return false;
  }
  return keys > 0;
}

// An item's runs after its knob, with the spaces, `:` and `-` that lead them left out.
function afterKnob(runs) {
  const rest = runs.slice(1);
  if (rest.length && rest[0].t === "text") {
    let k = 0;
    while (k < rest[0].text.length && " :-".includes(rest[0].text[k])) k++;
    if (k === rest[0].text.length) rest.shift();
    else rest[0] = { t: "text", text: rest[0].text.slice(k) };
  }
  return rest;
}

// A table row's cells, the outer bars left out, a bar after a backslash kept in its cell.
function cellsOf(line) {
  let t = line.trim();
  if (t[0] === "|") t = t.slice(1);
  if (t.endsWith("|") && !t.endsWith("\\|")) t = t.slice(0, -1);
  const cells = [];
  let from = 0;
  for (let k = 0; k < t.length; k++) {
    if (t[k] === "\\") { k++; continue; }
    if (t[k] === "|") { cells.push(t.slice(from, k).trim()); from = k + 1; }
  }
  cells.push(t.slice(from).trim());
  return cells;
}

function separatorRow(line) {
  const t = line.trim();
  return t.includes("|") && t.includes("-") && /^[|:\- ]+$/.test(t);
}

// `#` to `###` and the heading's text, its closing `#`s left out; or null.
function headingOf(content) {
  let level = 0;
  while (level < content.length && content[level] === "#") level++;
  if (level < 1 || level > 3 || (level < content.length && content[level] !== " ")) return null;
  let text = content.slice(level).trim(), end = text.length;
  while (end > 0 && text[end - 1] === "#") end--;
  if (end === 0) text = "";
  else if (end < text.length && text[end - 1] === " ") text = text.slice(0, end).trim();
  return { level, text };
}

function ruleLine(content) {
  const t = content.replace(/ /g, "");
  return t.length >= 3 && /^(?:-+|\*+|_+)$/.test(t);
}

// `- `, `* ` (a list) or digits then `.` or `)` (steps), and the item's text; or null.
function itemOf(content) {
  if ((content[0] === "-" || content[0] === "*") && (content.length === 1 || content[1] === " ")) return { kind: "list", text: content.slice(1).trim() };
  let k = 0;
  while (k < content.length && k < 9 && content[k] >= "0" && content[k] <= "9") k++;
  if (k > 0 && (content[k] === "." || content[k] === ")") && (content.length === k + 1 || content[k + 1] === " ")) return { kind: "steps", text: content.slice(k + 1).trim() };
  return null;
}

// The tree of a manual's text: {title, lead, cards: [{title, blocks}], pictures}, `title` a string or null, `pictures`
// the repository paths of the pictures kept, in order, each once. A block is {kind: "p" | "keys" | "note", runs},
// {kind: "knobs", rows: [{knob, runs}]}, {kind: "list" | "steps", items: [runs]}, {kind: "sub", text},
// {kind: "pic", path (null when out of form or past the most), alt}, {kind: "table", head: [runs], rows: [[runs]]} or
// {kind: "code", text}; a run is {t: "text" | "b" | "i" | "key", text}, {t: "knob", knob, text} or {t: "link", text,
// href}, a knob one of blue, ochre, grey, orange. `manualPath` is the file's path in its repository, against whose
// folder the pictures resolve; with none, the repository's top.
export function readManual(text, manualPath) {
  const tree = { title: null, lead: [], cards: [], pictures: [] };
  try { read(typeof text === "string" ? text : "", typeof manualPath === "string" ? manualPath : "", tree); }
  catch { /* a fault of this module's own: what was read is kept */ }
  return tree;
}

function read(text, manualPath, tree) {
  const lines = text.replace(/\r\n?/g, "\n").replace(/\t/g, " ").replace(/[\x00-\x08\x0b-\x1f]/g, "").split("\n");
  const folder = manualPath.lastIndexOf("/") > 0 ? manualPath.slice(0, manualPath.lastIndexOf("/")) : "";
  let into = tree.lead, blocks = 0, open = null, fence = null;
  const put = (block) => { if (blocks < MANUAL_BLOCKS_MOST) { blocks++; into.push(block); } };
  const close = () => {
    const was = open;
    open = null;
    if (!was) return;
    if (was.kind === "p" || was.kind === "note") {
      const runs = runsOf(was.lines.join(" "));
      if (runs.length) put({ kind: was.kind === "p" && keysLine(runs) ? "keys" : was.kind, runs });
      return;
    }
    const items = was.items.map((parts) => runsOf(parts.filter((p) => p).join(" "))).filter((runs) => runs.length);
    if (!items.length) return;
    if (was.kind === "list" && items.every((runs) => runs[0].t === "knob")) put({ kind: "knobs", rows: items.map((runs) => ({ knob: runs[0].knob, runs: afterKnob(runs) })) });
    else put({ kind: was.kind, items });
  };
  const listOpen = () => open && (open.kind === "list" || open.kind === "steps");

  for (let i = 0; i < lines.length; i++) {
    const line = lines[i], content = line.trimStart(), indent = line.length - content.length;
    if (fence) {
      if (content.startsWith("```")) { put({ kind: "code", text: fence.join("\n") }); fence = null; }
      else fence.push(line);
      continue;
    }
    if (!content) { close(); continue; }
    if (content.startsWith("```")) { close(); fence = []; continue; }
    const heading = headingOf(content);
    if (heading && !(heading.level === 1 && tree.title !== null)) {
      close();
      if (heading.level === 1) { if (heading.text) tree.title = cut(heading.text, HEADING_LONGEST); }
      else if (heading.level === 2) {
        if (tree.cards.length >= MANUAL_CARDS_MOST) return;
        const card = { title: cut(heading.text, HEADING_LONGEST), blocks: [] };
        tree.cards.push(card);
        into = card.blocks;
      } else if (heading.text) put({ kind: "sub", text: cut(heading.text, HEADING_LONGEST) });
      continue;
    }
    if (ruleLine(content)) { close(); continue; }
    if (content[0] === ">") {
      if (!open || open.kind !== "note") { close(); open = { kind: "note", lines: [] }; }
      const said = content.slice(1).trim();
      if (said) open.lines.push(said);
      continue;
    }
    const item = itemOf(content);
    if (item) {
      if (!(listOpen() && (indent > 0 || open.kind === item.kind))) { close(); open = { kind: item.kind, items: [] }; }
      open.items.push([item.text]);
      continue;
    }
    if (listOpen() && indent > 0) { open.items[open.items.length - 1].push(content.trim()); continue; }
    const picture = pictureLine(content.trim());
    if (picture) {
      close();
      let path = resolvePicture(folder, picture.written);
      if (path && !tree.pictures.includes(path)) {
        if (tree.pictures.length < MANUAL_PICTURES_MOST) tree.pictures.push(path);
        else path = null;
      }
      put({ kind: "pic", path, alt: cut(picture.alt.trim(), ALT_LONGEST) });
      continue;
    }
    if (line.includes("|") && i + 1 < lines.length && separatorRow(lines[i + 1])) {
      close();
      const head = cellsOf(line).slice(0, MANUAL_TABLE_COLUMNS_MOST), rows = [];
      let j = i + 2;
      for (; j < lines.length && lines[j].includes("|") && lines[j].trim(); j++) {
        if (rows.length >= MANUAL_TABLE_ROWS_MOST) continue;
        const cells = cellsOf(lines[j]).slice(0, head.length);
        while (cells.length < head.length) cells.push("");
        rows.push(cells);
      }
      put({ kind: "table", head: head.map(runsOf), rows: rows.map((cells) => cells.map(runsOf)) });
      i = j - 1;
      continue;
    }
    if (!open || open.kind !== "p") { close(); open = { kind: "p", lines: [] }; }
    open.lines.push(content.trim());
  }
  close();
  if (fence) put({ kind: "code", text: fence.join("\n") });
}

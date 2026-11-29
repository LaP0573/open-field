# Retained framebuffers and partial redraws (bases 33 and 36)

By default, the OP-1 Field clears the framebuffer to black every frame, renders your page's document into it, and lets packs paint on top. Complex pages pay that full rendering cost every frame even when nothing on screen has changed. On hardware, a test page with 510 circles ran at 28 fps when redrawn in full and at 58 fps once it retained its framebuffer.

Two base features let a page skip redundant drawing:

- **Base 33 (`op1f_page_hold`)**: retains the framebuffer across frames. The system skips rendering the page document on the next frame, and your frame callback repaints only what changed. Use this for pages with a static document where you paint dynamic elements directly (readouts, cursors, bars).
- **Base 36 (`op1f_page_parts` / `op1f_page_redraw`)**: retains the framebuffer while listing dirty rectangles and the document nodes inside them. The system redraws only those nodes, clipped to those rectangles. Use this for pages whose moving elements are document nodes (repositioned, shown/hidden, or updated text).

Neither feature increments the card level, which stays at 10. Each has its own marker symbol: `op1f_hold_1` (base 33) and `op1f_parts_1` (base 36). Pages that use neither are redrawn in full as before.

The API declarations are in `module/build_r6e_card.h`, under the "Base 33" and "Base 36" sections. If this document and the header disagree, the header is authoritative.

## What a frame function is handed, from base 33

From base 33 onward, the base passes a 48-byte structure to your frame callback and sets `bytes` accordingly: the 40 bytes from level 4 followed by two extra words. `sizeof(Op1fFrame)` is unchanged, so packs comparing `bytes` against it keep working. Read the two new fields with these helpers, which return `0` on older bases:

| Helper | Return value |
| --- | --- |
| `op1f_frame_held(now)` | `1` when the system skipped drawing the page document this frame — the canvas still holds the framebuffer from two frames ago, including everything painted then. `0` when the page was drawn in full |
| `op1f_frame_picture(now)` | Index (`0` or `1`) of the display framebuffer backing this frame's canvas. Alternates every frame |

**The display is double-buffered.** A held canvas contains the framebuffer from the last frame with the same `picture` index — two frames ago. Anything painted into the other buffer on the intervening frame is not present in this one.

## Holding the picture (base 33)

```cpp
int op1f_page_hold(const Op1fCard* card, unsigned redraw);
```

- **Call it every frame you want to keep holding**, from your card's frame callback, while your page is active (`now->page == card`). Each call applies to the next frame; omitting it causes a full redraw on the following frame.
- **Check `op1f_frame_held(now)` every frame.** When `0`, the page was drawn in full, so repaint all custom elements as on base 32. When `1`, repaint only what changed since the last frame with the same `picture` index; previously painted pixels remain until overwritten.
- **Non-zero `redraw`** forces at least the next two frames to be drawn in full. Use this after changes the base cannot detect (see below).
- Returns `1` when accepted, or `0` if another page is shown or the call came from outside your card's frame callback.

**The base automatically falls back to full redraws for the next three frames** whenever the framebuffer could be out of sync:

- the page comes onto the screen, or a different document is attached underneath it;
- the base modifies the document via `op1f_show` or `op1f_move` (when a node changes), `op1f_text`, `op1f_text_set`, or `op1f_picture`;
- a system popup, a base notice, a base overlay page, or the power popup appears over your page;
- the base draws the ask name on a blank stand-in page;
- your code requested a redraw with a non-zero `redraw` argument.

You do not need to track these cases yourself — just check `op1f_frame_held(now)`. For any document modifications made outside those helpers, pass a non-zero `redraw`.

**Moving graphics leave trails unless you restore the background.** Save the pixels underneath with `op1f_paint_copy` before painting, and restore them with `op1f_paint_block` (`key` = `-1`) on the next frame with the same `picture` index:

```cpp
int op1f_paint_copy(void* canvas, int x, int y, int w, int h, unsigned short* pixels, int stride);
```

`op1f_paint_copy` copies a `w` x `h` region starting at `(x, y)` from the current frame's framebuffer into `pixels`, row by row from top to bottom, with `stride` pixels between row starts — the same layout `op1f_paint_block` expects. Pixels outside the screen bounds are skipped without writing. The standard painting rules apply ([level 4](level-4.md), "Painting"): call only from your own frame callback with the current frame's `canvas`. Does nothing if `w` or `h` is `<= 0` or `> 480`, or if `pixels` is null. Returns `1` if any pixels were copied.

Example of a dot moving across a held page, maintaining a separate saved background per framebuffer:

```cpp
static unsigned short under[2][DOT * DOT];
static int under_x[2], under_y[2], kept[2];

extern "C" void dot_frame(const Op1fFrame* now) {
    if (now->page != &op1f_card_dot) return;
    op1f_page_hold(&op1f_card_dot, 0);                   // request hold on every frame
    unsigned p = op1f_frame_picture(now);
    if (op1f_frame_held(now) && kept[p])                 // dot from two frames ago is in this buffer
        op1f_paint_block(now->canvas, under_x[p], under_y[p], DOT, DOT, under[p], DOT, -1);
    int x = dot_x(now->ms), y = dot_y(now->ms);
    kept[p] = op1f_paint_copy(now->canvas, x, y, DOT, DOT, under[p], DOT);
    under_x[p] = x;
    under_y[p] = y;
    op1f_paint_box(now->canvas, x, y, DOT, DOT, RED);
}
```

On a freshly redrawn canvas there is nothing to restore; just capture the background and draw. For a changing numeric readout, you can simply fill a box with the background color and draw the updated number over it.

**Marker symbol.** A pack that calls `op1f_page_hold` or `op1f_paint_copy` requires base 33. Because those symbols are imported directly, the loader on an older base skips the pack with `nobody offers the name it needs`. Reference `op1f_hold_1` in your code as well (for example, by logging its value) so the loader reports the missing marker symbol instead.

## Redrawing only the parts that changed (base 36)

A page held with `op1f_page_hold` triggers a full redraw whenever its document changes. If your page moves or updates document nodes, call `op1f_page_parts` instead and register each dirty rectangle along with the document nodes inside it using `op1f_page_redraw`.

```cpp
int op1f_page_parts(const Op1fCard* card);
int op1f_page_redraw(const Op1fCard* card, int x, int y, int w, int h, void* const* parts, unsigned count);
```

On the next frame, if the page is held, the system clips rendering to each registered rectangle in turn and renders only the listed nodes — each listed node with its subtree (respecting each child's own visibility) and its ancestor groups. Everything else in the document is excluded from that pass. Outside the rectangles, the framebuffer stays as it was two frames ago, just as with `op1f_page_hold`. If the base falls back to a full redraw for any of the reasons above, the registered rectangles are ignored.

Because the firmware's own renderer draws the nodes, visual fidelity matches a full redraw. Frame cost scales with the listed nodes (roughly the same per-node cost as a full redraw, since clipping itself saves little), plus a small overhead per rectangle. On hardware, a dense page with a few moving elements improved from 29 fps to 55–59 fps.

What to register:

- **Everything that changed since the last frame with the same `picture` index**: both the previous and current bounds of any moved node (spanning two frames, not one).
- **Every node intersecting the rectangle, including its background first.** The base does not clear dirty rectangles, and any omitted node will be missing from that region for the frame.
- **Only nodes from your page's own document**, as returned by `op1f_node` or `op1f_text_node`, with no duplicates in a single rectangle.

Rules:

- `op1f_page_parts` replaces `op1f_page_hold`. Call it from your frame callback on every frame while your page is active. With no rectangles registered, the framebuffer is held as-is. Returns `1` when accepted, `0` otherwise.
- `op1f_page_redraw` registers a `w` x `h` rectangle at `(x, y)` (clipped to the screen) and the `count` nodes to draw inside it. Call it from your frame callback before or after `op1f_page_parts` in the same frame. Returns `1` when accepted, or `0` if rejected: another page is shown, called outside the frame callback, the clipped rectangle is empty, `count` is `0`, any node pointer is null, or the frame exceeds `OP1F_REDRAWS_MOST` (8) rectangles or `OP1F_REDRAW_PARTS_MOST` (160) total node entries across all rectangles. Any rejected call causes a full redraw on the next frame.
- When a page calls `op1f_page_parts`, document edits made from its frame callback (`op1f_show`, `op1f_move`, `op1f_text`, and `op1f_text_set` on the page's document) no longer trigger a full redraw. All other base 33 triggers still force a full redraw, as does a rejected rectangle or registering rectangles on a frame that does not call `op1f_page_parts`.
- **Modify the document only from your frame callback** while using `op1f_page_parts`. Around each rectangle pass, the base temporarily toggles node visibility and restores the original state afterward.
- The base also falls back to a full redraw if it cannot build the hide plan: more than 2,048 nodes to hide across all rectangles in a frame, group nesting deeper than 24 levels, or a document graph where a node is reachable via multiple paths. These fallbacks are counted as `plans failed` in the log.

Example of a rotating dial needle redrawing its background and the union of its previous and current bounds:

```cpp
static void* ground;                                     // op1f_node(document, "dial_ground"), once
static void* needle;                                     // op1f_node(document, "dial_needle"), once
static int box[2][4];                                    // needle bounds for each framebuffer

extern "C" void dial_frame(const Op1fFrame* now) {
    if (now->page != &op1f_card_dial) return;
    unsigned p = op1f_frame_picture(now);
    op1f_move(needle, needle_matrix(angle()));
    int x0, y0, x1, y1;
    union_of(box[p], needle_box(angle()), &x0, &y0, &x1, &y1);   // bounds two frames ago and now
    void* const parts[2] = { ground, needle };
    op1f_page_redraw(&op1f_card_dial, x0, y0, x1 - x0, y1 - y0, parts, 2);
    op1f_page_parts(&op1f_card_dial);
    keep_box(box[p], needle_box(angle()));
}
```

**Marker symbol.** `op1f_parts_1`. Reference it if your pack requires base 36. To remain compatible with older bases, declare `op1f_page_parts` and `op1f_page_redraw` as weak symbols, check that their addresses are non-null before calling, and fall back to `op1f_page_hold` or full redraws otherwise:

```cpp
extern "C" int __attribute__((weak)) op1f_page_parts(const Op1fCard* card) OP1F_NAMED("op1f_page_parts");
extern "C" int __attribute__((weak)) op1f_page_redraw(const Op1fCard* card, int x, int y, int w, int h, void* const* parts,
                                                      unsigned count) OP1F_NAMED("op1f_page_redraw");
```

## The lines the base writes

Log tag: `op1f_cards`.

| Line prefix | Meaning |
| --- | --- |
| `page: '<pack>' holds its picture from frame to frame; <n> time(s) since the start` | A hold started (logged for the first 16 holds per boot) |
| `page: '<pack>' stopped holding its picture: <n> frame(s) held, <n> drawn whole since it began` | A hold ended because the page stopped requesting it, left the screen, or had its document replaced |
| `page: '<pack>' parts, second <n>: <n> frames, <n> held, <n> rectangles drawn, <n> hidden, <n> us in all, <n> most; <n> refused, <n> plans failed` | Base 36 summary logged once per second for the first 30 seconds of a page's active runs (first 16 runs): total frames, held frames, rectangles drawn, nodes hidden, total/max draw time in microseconds, rejected rectangles, and failed plans |

Held frame timings versus full redraws also appear in `frame cost:` ([the base](base.md), "The lines the base writes into the log").

## Limits, in one place

| | |
| --- | --- |
| Calling context | Your card's frame callback, while its page is active |
| Hold lifecycle | Must be requested every frame; after any base 33 reset trigger, three full frames are drawn before holding resumes |
| Held canvas age | Two frames old (previous frame with the same buffer index) |
| Rectangles per frame | 8 (`OP1F_REDRAWS_MOST`) |
| Total nodes per frame | 160 across all rectangles combined (`OP1F_REDRAW_PARTS_MOST`) |
| Marker symbols | `op1f_hold_1` (base 33), `op1f_parts_1` (base 36) |

Both features have been tested on an OP-1 Field with dedicated test pages: base 33 holding with a 510-circle page, a moving square restored via `op1f_paint_copy` and `op1f_paint_block` with no trails, and dynamic text; base 36 partial redraws with a dense page whose held frames matched a full redraw identically. No example pack in this repository uses these APIs yet.

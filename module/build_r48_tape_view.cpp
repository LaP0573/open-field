// Step R48, base 55: the tape view. One record the base holds: where each tape track is drawn on the tape screen now,
// and how tape time maps to columns (module/build_r6e_card.h, "Base 55: the tape view", says the interface and its
// rules). A pack that moves the tracks says so with op1f_tape_view_say from its frame function; a pack that draws on
// them reads op1f_tape_view, and places by op1f_tape_view_column and op1f_tape_view_at.
//
// Base 61, the tape view's second form (the mark op1f_tape_view_2): the stock rows are the tape screen's own four
// bands, the record ends in a fifth band, the time ruler's (64 bytes), a part of its own (OP1F_TAPE_VIEW_RULER, read
// only from a say that names it, with bytes 64 or more), op1f_tape_view_column sets the column also when it answers
// 0, and the stock time is the tape screen's own. For it the unit reads three words of the firmware each frame nobody
// says the time part, and writes none: the tape screen's view, the time at its centre in seconds and the scale drawn
// in pixels a second (two floats; read after the frame is drawn they hold what this frame shows: a time t at x =
// 239.5 + (t - centre) x scale), and the tape's place in 1/64 of a frame. From them: head = the column nearest 239.5 +
// (place - centre) x scale, a half going up and so does up to 1/32 of a column under it (a view settled on the place
// reads 240 however the centre's float rounds), frames256 = 44,100 x 256 / scale, to the nearest. A word that is not
// a number in range (NaN, infinite, negative, a scale outside 1 to 1000 px/s, a centre outside 0 to 400 s), or an
// answer rule 8 would refuse from a say, gives base 55's answer for that frame (head 240, frames256 282240: 40 columns
// a second).
//
// Time. The frame number is the measuring unit's op1f_frame_counter, the one the cards unit hands every frame function
// as Op1fFrame.frame. A part said in frame N holds while the counter is N or N + 1: (now - N) <= 1 in unsigned
// arithmetic, which holds across the counter's wrap. The record's rows_said and time_said hold the frame number, but 0
// means "stock" there, so a part said in frame 0 (once in 2^32 frames) shows 0xffffffff instead; the unit keeps its
// own flag and frame, so the hold is right in that frame too.
//
// Once a frame (op1f_tape_view_tick, called by the cards unit before any frame function, a weak name there) a part
// whose hold ran out falls back to stock, and the time part, when nobody says it, is read from the tape screen again.
// Every function here also lets such a part fall back before it answers, so the answer is right without the frame call.
//
// The log (rule 7), never more than a few lines however a pack says: a card's first say of a part gets one line (the
// unit keeps the cards it has seen, 16 a part, across fall backs); a fall back gets one line only when the part had
// been said in at least RUN_LOGGED frames in a row, and such a line lets the part's next say have its line again. A
// sayer that flickers logs its first say and nothing after.
//
// What is taken (rule 8): only what keeps a reader inside the picture, and every sum of the two helpers inside 32
// bits: the bands inside the screen's 224 rows, the area inside its 480 columns, frames256 256 to 2^23 - 1, the head
// within 4096 columns of the screen's left edge. The stock time is held to the same.
//
// Display thread only: no lock, nothing from the audio thread. Freestanding: no library, no division but by shifting
// and subtracting, no float (the two floats are taken apart by their bits), no 64-bit arithmetic (a product past 32
// bits is kept in two words and divided a bit at a time). Compiled for the PC with OP1F_HOST defined, by a harness
// (tools/tests/host/tape_view_test.cpp) that defines op1f_frame_counter, op1f_log and the three words' stand-ins
// before it takes this file in.

#include "build_r6e_card.h"

typedef unsigned int u32;

#ifdef OP1F_HOST
extern "C" volatile u32 mock_tape_centre, mock_tape_scale, mock_tape_place;     // the stand-ins the harness sets
#define TAPE_CENTRE mock_tape_centre
#define TAPE_SCALE mock_tape_scale
#define TAPE_PLACE mock_tape_place
#else
extern "C" u32 op1f_frame_counter OP1F_NAMED("op1f_frame_counter");      // the measuring unit's count of frames
#define TAPE_CENTRE (*(volatile const u32*)0x84c9fdbcu)   // the tape screen's view: the time at its centre column, s (float)
#define TAPE_SCALE (*(volatile const u32*)0x848d9ce4u)    // the tape screen's view: the scale drawn, pixels a second (float)
#define TAPE_PLACE (*(volatile const u32*)0x11905a18u)    // the tape's place, in 1/64 of a frame
#endif

static const char LOG_FILE[] = "../src/main/op1f_tape_view.cpp";
enum {
    PARTS = 3, SAYERS_MOST = 16, RUN_LOGGED = 60,     // the rows, the time, the ruler
    SCREEN_W = 480, SCREEN_H = 224,                 // the picture a pack paints on (op1f_paint_box's words)
    VIEW_BYTES = 60,                                // base 55's record: a pack built for it hands 60 bytes or more
    VIEW_BYTES_RULER = 64,                          // base 61's: a say of the ruler hands 64 bytes or more
    HEAD_FAR = 4096,                                // the head within this many columns of column 0
    COLUMNS_MOST = 8192,                            // a column further than this from the head is held there
    HEAD_STOCK = 240                                // base 55's head, and the tape screen's centre column
};

// The stock tape screen's bands (rule 5): tracks 1 to 4 and the time ruler, a top row and rows each. The record's
// first value and every fall back take them from here.
enum {
    STOCK_TOP_1 = 187, STOCK_TOP_2 = 195, STOCK_TOP_3 = 203, STOCK_TOP_4 = 211, STOCK_ROWS = 7,
    STOCK_RULER_TOP = 170, STOCK_RULER_ROWS = 11
};

static const u32 FRAMES256_LEAST = 256u, FRAMES256_MOST = 8388607u;      // a column: a frame to 2^23 / 256 frames
static const u32 FRAMES256_STOCK = 282240u;         // base 55's: 40 columns a second
static const u32 FRAMES256_SECOND = 11289600u;      // 44,100 frames a second x 256
static const u32 PLACE_SECOND = 2822400u;           // the place word's units a second: 44,100 x 64
static const u32 PLACE_BIAS = PLACE_SECOND / 32u;   // the head's rounding goes up from 1/32 of a column under a half
// The floats' bits at the edges taken (IEEE-754 single; a positive float's bits order as its value does).
static const u32 FLOAT_1 = 0x3f800000u, FLOAT_400 = 0x43c80000u, FLOAT_1000 = 0x447a0000u, FLOAT_MINUS_0 = 0x80000000u;

extern "C" void op1f_tape_view_tick() OP1F_NAMED("op1f_tape_view_tick");

const char op1f_tape_view_1 = 1;                    // the mark: its address is not 0 on base 55 on
const char op1f_tape_view_2 = 1;                    // the second form's: not 0 on base 61 on

// The record handed to readers; its stock values are written by stock_rows, stock_time and stock_ruler too.
static Op1fTapeView view = {
    (u32)sizeof(Op1fTapeView), 0u, 0u, HEAD_STOCK, 0, SCREEN_W, FRAMES256_STOCK,
    { { STOCK_TOP_1, STOCK_ROWS }, { STOCK_TOP_2, STOCK_ROWS }, { STOCK_TOP_3, STOCK_ROWS }, { STOCK_TOP_4, STOCK_ROWS },
      { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 } },
    { STOCK_RULER_TOP, STOCK_RULER_ROWS }
};

// Per part: said now or not, the frame it was last said in, in how many frames in a row, the card that said it last,
// whether its next say is logged whoever says it, and the cards that have said it (for rule 7's one line per card).
struct Said {
    u32 on, frame, run, armed;
    const Op1fCard* card;
    u32 sayers;
    const Op1fCard* sayer[SAYERS_MOST];
};
static Said said[PARTS];

static const char* const PART_WORDS[PARTS] = { "rows", "time scale", "ruler" };

static void stock_ruler() {
    view.ruler.top = STOCK_RULER_TOP;
    view.ruler.rows = STOCK_RULER_ROWS;
}

static void stock_rows() {
    static const short TOPS[4] = { STOCK_TOP_1, STOCK_TOP_2, STOCK_TOP_3, STOCK_TOP_4 };
    for (u32 t = 0; t < 8u; ++t) {
        view.track[t].top = t < 4u ? TOPS[t] : (short)0;
        view.track[t].rows = t < 4u ? (short)STOCK_ROWS : (short)0;
    }
    view.rows_said = 0;
}

// A number in two words, for the products past 32 bits.
struct Wide { u32 hi, lo; };

// a x b, by 16-bit halves: every partial product and sum inside 32 bits.
static Wide wide_mul(u32 a, u32 b) {
    u32 al = a & 0xffffu, ah = a >> 16, bl = b & 0xffffu, bh = b >> 16;
    u32 ll = al * bl, lh = al * bh, hl = ah * bl, hh = ah * bh;
    u32 mid = (ll >> 16) + (lh & 0xffffu) + (hl & 0xffffu);       // under 3 x 2^16
    Wide w;
    w.lo = (mid << 16) | (ll & 0xffffu);
    w.hi = hh + (lh >> 16) + (hl >> 16) + (mid >> 16);
    return w;
}

// w + b, and w - b for w >= b: the carry and the borrow by hand.
static Wide wide_add(Wide w, u32 b) {
    u32 lo = w.lo + b;
    w.hi += lo < b ? 1u : 0u;
    w.lo = lo;
    return w;
}
static Wide wide_sub(Wide w, u32 b) {
    w.hi -= w.lo < b ? 1u : 0u;
    w.lo -= b;
    return w;
}

// w >> n, rounded down.
static Wide wide_shr(Wide w, u32 n) {
    if (n >= 64u) { w.hi = 0; w.lo = 0; }
    else if (n >= 32u) { w.lo = w.hi >> (n - 32u); w.hi = 0; }
    else if (n > 0u) { w.lo = (w.lo >> n) | (w.hi << (32u - n)); w.hi >>= n; }
    return w;
}

enum { ROUND_DOWN, ROUND_UP, ROUND_NEAREST };

// w / d, d 1 to 2^31 - 1, rounded down, up, or to the nearest (a half up): the high word is the remainder to start
// from, the low word's bits are streamed through it one at a time. 0xffffffff when the quotient does not fit in 32
// bits.
static u32 wide_div(Wide w, u32 d, u32 round) {
    if (d == 0 || w.hi >= d) return 0xffffffffu;
    u32 r = w.hi, q = 0;
    for (int i = 31; i >= 0; --i) {
        r = (r << 1) | ((w.lo >> i) & 1u);                         // under 2d, so under 2^32
        q <<= 1;
        if (r >= d) { r -= d; q |= 1u; }
    }
    u32 up = round == ROUND_UP ? r != 0 : round == ROUND_NEAREST ? r >= d - r : 0;    // r >= d - r: 2r >= d
    if (up && q != 0xffffffffu) ++q;
    return q;
}

// The tape screen's own time (rule 5): head and frames256 from the three words, written into the record when every
// word is in range and rule 8 would take the answer; 0, and the record untouched, otherwise.
static int screen_time() {
    u32 centre = TAPE_CENTRE, scale = TAPE_SCALE, place = TAPE_PLACE;
    if (centre == FLOAT_MINUS_0) centre = 0;
    if (centre > FLOAT_400) return 0;                  // negative (the sign bit), NaN, infinite or past 400 s
    if (scale < FLOAT_1 || scale > FLOAT_1000) return 0;
    // The centre in the place's units, rounded down: its mantissa (24 bits) x 2,822,400 / 2^(150 - exponent); a
    // subnormal centre is 0. Under 400 x 2,822,400, so one word.
    u32 at = 0, ec = centre >> 23;
    if (ec != 0) at = wide_shr(wide_mul((centre & 0x7fffffu) | 0x800000u, PLACE_SECOND), 150u - ec).lo;
    // The scale: its mantissa ms (24 bits) / 2^k pixels a second, k = 150 - exponent, 14 to 23 for 1 to 1000.
    u32 k = 150u - (scale >> 23), ms = (scale & 0x7fffffu) | 0x800000u;
    // The head: floor(239.5 + x + 0.5 + 1/32), x = (place - centre) x scale columns, so 240 + floor(x + 1/32): the
    // column nearest 239.5 + x, a half going up, and also up to 1/32 of a column under a half, so that a view settled
    // on the place reads 240 however the centre's float rounds. With a = |x| x 2,822,400 (the place's distance from
    // the centre x scale, the product's 56 bits shifted by k: under 2^42) and BIAS = 2,822,400 / 32: a place at or
    // after the centre, 240 + (a + BIAS) / 2,822,400 rounded down; before it, 240 when a <= BIAS, else 240 -
    // (a - BIAS) / 2,822,400 rounded up.
    u32 ahead = place >= at, d = ahead ? place - at : at - place;
    Wide a = wide_shr(wide_mul(d, ms), k);
    u32 c = 0;
    if (ahead) c = wide_div(wide_add(a, PLACE_BIAS), PLACE_SECOND, ROUND_DOWN);
    else if (a.hi != 0 || a.lo > PLACE_BIAS) c = wide_div(wide_sub(a, PLACE_BIAS), PLACE_SECOND, ROUND_UP);
    if (ahead ? c > (u32)(HEAD_FAR - HEAD_STOCK) : c > (u32)(HEAD_FAR + HEAD_STOCK)) return 0;
    // frames256: 11,289,600 x 2^k / ms, to the nearest (the dividend's high word under 2^15, the divisor 2^23 or more).
    u32 f = wide_div(wide_mul(FRAMES256_SECOND, 1u << k), ms, ROUND_NEAREST);
    if (f < FRAMES256_LEAST || f > FRAMES256_MOST) return 0;
    view.head = ahead ? HEAD_STOCK + (int)c : HEAD_STOCK - (int)c;
    view.frames256 = f;
    return 1;
}

static void stock_time() {
    if (!screen_time()) {
        view.head = HEAD_STOCK;
        view.frames256 = FRAMES256_STOCK;
    }
    view.left = 0;
    view.right = SCREEN_W;
    view.time_said = 0;
}

static const char* name_of(const Op1fCard* card) {
    return card && card->name[0] ? card->name : "?";
}

// n / d by shifting and subtracting; d 0 gives 0.
static u32 udiv(u32 n, u32 d) {
    if (d == 0) return 0;
    u32 q = 0, r = 0;
    for (int i = 31; i >= 0; --i) {
        r = (r << 1) | ((n >> i) & 1u);
        if (r >= d) { r -= d; q |= 1u << i; }
    }
    return q;
}

// Each part whose hold ran out falls back to stock; a line when it had held RUN_LOGGED frames in a row or more.
static void expire(u32 now) {
    for (u32 p = 0; p < (u32)PARTS; ++p) {
        Said& s = said[p];
        if (!s.on || now - s.frame <= 1u) continue;
        s.on = 0;
        if (p == 0) stock_rows();
        else if (p == 1) stock_time();
        else stock_ruler();
        if (s.run >= (u32)RUN_LOGGED) {
            s.armed = 1;
            op1f_log(3, LOG_FILE, 2, "tape view: the stock tape screen's %s again (said last by '%.16s' in frame %u, %u frames in a row)",
                     PART_WORDS[p], name_of(s.card), s.frame, s.run);
        }
        s.run = 0;
    }
}

// Part p said by `card` in frame `now`: the run counted, and one line for a card's first say or the first say after
// a logged fall back.
static void said_by(u32 p, const Op1fCard* card, u32 now) {
    Said& s = said[p];
    if (!s.on) s.run = 1;
    else if (now != s.frame) s.run = s.run < 0xffffffffu ? s.run + 1u : s.run;
    s.on = 1;
    s.frame = now;
    s.card = card;
    u32 known = 0;
    for (u32 i = 0; i < s.sayers; ++i)
        if (s.sayer[i] == card) { known = 1; break; }
    u32 room = s.sayers < (u32)SAYERS_MOST;
    if (!known && room) s.sayer[s.sayers++] = card;
    if (s.armed || (!known && room)) {
        s.armed = 0;
        op1f_log(3, LOG_FILE, 1, "tape view: '%.16s' says the %s in frame %u", name_of(card), PART_WORDS[p], now);
    }
}

extern "C" void op1f_tape_view_tick() {
    expire(op1f_frame_counter);
    if (!said[1].on) stock_time();                  // the tape screen's own time, read again each frame nobody says it
}

extern "C" const Op1fTapeView* op1f_tape_view(void) {
    expire(op1f_frame_counter);
    return &view;
}

// A band a reader may paint: rows 0 (not shown), or rows above 0 inside the screen's rows.
static int band_taken(const Op1fTapeTrack& b) {
    int top = b.top, rows = b.rows;
    if (rows < 0) return 0;
    return rows == 0 || (top >= 0 && top + rows <= SCREEN_H);
}

extern "C" int op1f_tape_view_say(const Op1fCard* card, unsigned parts, const Op1fTapeView* in) {
    u32 now = op1f_frame_counter;
    expire(now);
    if (card == 0 || in == 0 || in->bytes < (u32)VIEW_BYTES) return -1;
    if (parts == 0 || (parts & ~(u32)(OP1F_TAPE_VIEW_ROWS | OP1F_TAPE_VIEW_TIME | OP1F_TAPE_VIEW_RULER)) != 0) return -1;
    // The ruler only when the say names it, and then from a record that holds it: whatever lies behind a record of
    // base 55's 60 bytes, and whatever bytes says, is never read otherwise.
    if ((parts & OP1F_TAPE_VIEW_RULER) && (in->bytes < (u32)VIEW_BYTES_RULER || !band_taken(in->ruler))) return -1;
    if (parts & OP1F_TAPE_VIEW_TIME) {
        if (in->left < 0 || in->right > SCREEN_W || in->right <= in->left) return -1;
        if (in->frames256 < FRAMES256_LEAST || in->frames256 > FRAMES256_MOST) return -1;
        if (in->head < -HEAD_FAR || in->head > HEAD_FAR) return -1;
    }
    if (parts & OP1F_TAPE_VIEW_ROWS) {
        for (u32 t = 0; t < 8u; ++t)
            if (!band_taken(in->track[t])) return -1;
    }
    u32 shown = now != 0 ? now : 0xffffffffu;       // 0 says "stock" in the record
    if (parts & OP1F_TAPE_VIEW_ROWS) {
        for (u32 t = 0; t < 8u; ++t) view.track[t] = in->track[t];
        view.rows_said = shown;
        said_by(0, card, now);
    }
    if (parts & OP1F_TAPE_VIEW_RULER) {
        view.ruler = in->ruler;
        said_by(2, card, now);
    }
    if (parts & OP1F_TAPE_VIEW_TIME) {
        view.head = in->head;
        view.left = in->left;
        view.right = in->right;
        view.frames256 = in->frames256;
        view.time_said = shown;
        said_by(1, card, now);
    }
    return 0;
}

// head +- round(d x 256 / frames256), d the frames between `frame` and `place`: the whole frames256 in d first, then
// the rest x 256 (under 2^31, frames256 being under 2^23). A distance of 32 x 256 columns or more is held at 8192
// columns from the head. *column is set whether the column lies in left to right - 1 (1) or not (0).
extern "C" int op1f_tape_view_column(unsigned frame, unsigned place, int* column) {
    expire(op1f_frame_counter);
    if (column == 0) return 0;
    u32 d = frame >= place ? frame - place : place - frame;
    u32 f = view.frames256, whole = udiv(d, f), c = (u32)COLUMNS_MOST;
    if (whole < 32u) c = (whole << 8) + udiv(((d - whole * f) << 8) + (f >> 1), f);
    if (c > (u32)COLUMNS_MOST) c = (u32)COLUMNS_MOST;
    int at = frame >= place ? view.head + (int)c : view.head - (int)c;
    *column = at;
    return at >= view.left && at < view.right ? 1 : 0;
}

// place + floor(n x frames256 / 256), n = column - head (held to COLUMNS_MOST either way), by W = frames256 >> 8 and
// F = frames256 & 255 apart (no product past 2^28); 0 for a frame before the tape's start.
extern "C" unsigned op1f_tape_view_at(int column, unsigned place) {
    expire(op1f_frame_counter);
    if (column > 2 * COLUMNS_MOST) column = 2 * COLUMNS_MOST;      // so that no difference below leaves an int
    if (column < -2 * COLUMNS_MOST) column = -2 * COLUMNS_MOST;
    int n = column - view.head;
    u32 a = (u32)(n < 0 ? -n : n);
    if (a > (u32)COLUMNS_MOST) a = (u32)COLUMNS_MOST;
    u32 w = view.frames256 >> 8, f = view.frames256 & 255u;
    if (n >= 0) return place + a * w + ((a * f) >> 8);
    u32 off = a * w + ((a * f + 255u) >> 8);        // the floor of a negative n: the ceiling of its size
    return off > place ? 0u : place - off;
}

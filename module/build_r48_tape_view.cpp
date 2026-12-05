// Step R48, base 55: the tape view. One record the base holds: where each tape track is drawn on the tape screen now,
// and how tape time maps to columns (module/build_r6e_card.h, "Base 55: the tape view", says the interface and its
// rules). A pack that moves the tracks says so with op1f_tape_view_say from its frame function; a pack that draws on
// them reads op1f_tape_view, and places by op1f_tape_view_column and op1f_tape_view_at. Nothing here touches the
// firmware: the unit only keeps the record.
//
// Time. The frame number is the measuring unit's op1f_frame_counter, the one the cards unit hands every frame function
// as Op1fFrame.frame. A part said in frame N holds while the counter is N or N + 1: (now - N) <= 1 in unsigned
// arithmetic, which holds across the counter's wrap. The record's rows_said and time_said hold the frame number, but 0
// means "stock" there, so a part said in frame 0 (once in 2^32 frames) shows 0xffffffff instead; the unit keeps its
// own flag and frame, so the hold is right in that frame too.
//
// Once a frame (op1f_tape_view_tick, called by the cards unit before any frame function, a weak name there) a part
// whose hold ran out falls back to stock. Every function here also lets such a part fall back before it answers, so
// the answer is right without the frame call.
//
// The log (rule 7), never more than a few lines however a pack says: a card's first say of a part gets one line (the
// unit keeps the cards it has seen, 16 a part, across fall backs); a fall back gets one line only when the part had
// been said in at least RUN_LOGGED frames in a row, and such a line lets the part's next say have its line again. A
// sayer that flickers logs its first say and nothing after.
//
// What is taken (rule 8): only what keeps a reader inside the picture, and every sum of the two helpers inside 32
// bits: the bands inside the screen's 224 rows, the area inside its 480 columns, frames256 256 to 2^23 - 1, the head
// within 4096 columns of the screen's left edge.
//
// Display thread only: no lock, nothing from the audio thread. Freestanding: no library, no division but by shifting
// and subtracting (udiv), no float. Compiled for the PC with OP1F_HOST defined, by a harness
// (tools/tests/host/tape_view_test.cpp) that defines op1f_frame_counter and op1f_log before it takes this file in.

#include "build_r6e_card.h"

typedef unsigned int u32;

#ifndef OP1F_HOST
extern "C" u32 op1f_frame_counter OP1F_NAMED("op1f_frame_counter");      // the measuring unit's count of frames
#endif

static const char LOG_FILE[] = "../src/main/op1f_tape_view.cpp";
enum {
    PARTS = 2, SAYERS_MOST = 16, RUN_LOGGED = 60,
    SCREEN_W = 480, SCREEN_H = 224,                 // the picture a pack paints on (op1f_paint_box's words)
    VIEW_BYTES = 60,                                // base 55's record: a pack built for it hands 60 bytes or more
    HEAD_FAR = 4096,                                // the head within this many columns of column 0
    COLUMNS_MOST = 8192                             // a column further than this from the head is held there
};
static const u32 FRAMES256_LEAST = 256u, FRAMES256_MOST = 8388607u;      // a column: a frame to 2^23 / 256 frames

extern "C" void op1f_tape_view_tick() OP1F_NAMED("op1f_tape_view_tick");

const char op1f_tape_view_1 = 1;                    // the mark: its address is not 0 on base 55 on

// The record handed to readers; its stock values are written by stock_rows and stock_time too.
static Op1fTapeView view = {
    (u32)sizeof(Op1fTapeView), 0u, 0u, 240, 0, 480, 282240u,
    { { 166, 5 }, { 173, 5 }, { 180, 5 }, { 187, 5 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 } }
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

static const char* const PART_WORDS[PARTS] = { "rows", "time scale" };

static void stock_rows() {
    static const short TOPS[4] = { 166, 173, 180, 187 };
    for (u32 t = 0; t < 8u; ++t) {
        view.track[t].top = t < 4u ? TOPS[t] : (short)0;
        view.track[t].rows = t < 4u ? (short)5 : (short)0;
    }
    view.rows_said = 0;
}

static void stock_time() {
    view.head = 240;
    view.left = 0;
    view.right = SCREEN_W;
    view.frames256 = 282240u;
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
        else stock_time();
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
}

extern "C" const Op1fTapeView* op1f_tape_view(void) {
    expire(op1f_frame_counter);
    return &view;
}

extern "C" int op1f_tape_view_say(const Op1fCard* card, unsigned parts, const Op1fTapeView* in) {
    u32 now = op1f_frame_counter;
    expire(now);
    if (card == 0 || in == 0 || in->bytes < (u32)VIEW_BYTES) return -1;
    if (parts == 0 || (parts & ~(u32)(OP1F_TAPE_VIEW_ROWS | OP1F_TAPE_VIEW_TIME)) != 0) return -1;
    if (parts & OP1F_TAPE_VIEW_TIME) {
        if (in->left < 0 || in->right > SCREEN_W || in->right <= in->left) return -1;
        if (in->frames256 < FRAMES256_LEAST || in->frames256 > FRAMES256_MOST) return -1;
        if (in->head < -HEAD_FAR || in->head > HEAD_FAR) return -1;
    }
    if (parts & OP1F_TAPE_VIEW_ROWS) {
        for (u32 t = 0; t < 8u; ++t) {
            int top = in->track[t].top, rows = in->track[t].rows;
            if (rows < 0) return -1;
            if (rows > 0 && (top < 0 || top + rows > SCREEN_H)) return -1;
        }
    }
    u32 shown = now != 0 ? now : 0xffffffffu;       // 0 says "stock" in the record
    if (parts & OP1F_TAPE_VIEW_ROWS) {
        for (u32 t = 0; t < 8u; ++t) view.track[t] = in->track[t];
        view.rows_said = shown;
        said_by(0, card, now);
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
// the rest x 256 (under 2^31, frames256 being under 2^23). A distance of 32 x 256 columns or more is off the area.
extern "C" int op1f_tape_view_column(unsigned frame, unsigned place, int* column) {
    expire(op1f_frame_counter);
    if (column == 0) return 0;
    u32 d = frame >= place ? frame - place : place - frame;
    u32 f = view.frames256, whole = udiv(d, f);
    if (whole >= 32u) return 0;
    int c = (int)((whole << 8) + udiv(((d - whole * f) << 8) + (f >> 1), f));
    int at = frame >= place ? view.head + c : view.head - c;
    if (at < view.left || at >= view.right) return 0;
    *column = at;
    return 1;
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

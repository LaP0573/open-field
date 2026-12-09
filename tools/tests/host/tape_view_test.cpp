// Host test of the base's tape view (module/build_r48_tape_view.cpp, base 55 and its second form of base 61): the
// stock answer, a say of one part leaving the others stock, the latest say winning, a say holding in its frame and the
// next and stock in the one after, each refusal at its edge changing nothing, the record's size and places, the ruler
// part (read only when named and with bytes 64; a base 55 pack's 60-byte copy said back leaving it alone; its own
// hold, fall back and lines), the log's lines (a flickering sayer, two cards taking turns, more than 16 cards), the
// two helpers against exact sums, and the stock time read from the tape screen's three words
// against a sum in doubles, base 55's answer for every word out of range. Built for a 32-bit target (the card header
// holds four-byte addresses), once for every case:
//   em++ -std=c++17 -DOP1F_HOST -I module tools/tests/host/tape_view_test.cpp -o <out>.js && node <out>.js
// or Visual Studio's compiler for x86. tools/tests/test_tape_view.py runs it. VERBOSE=1 prints the base's lines.
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

typedef unsigned int u32;
extern "C" u32 op1f_frame_counter;
u32 op1f_frame_counter;
extern "C" volatile u32 mock_tape_centre, mock_tape_scale, mock_tape_place;      // the three words' stand-ins
volatile u32 mock_tape_centre, mock_tape_scale, mock_tape_place;
static int lines;
static bool verbose = getenv("VERBOSE") != 0;
extern "C" void op1f_log(int level, const char*, int, const char* format, ...) {
    ++lines;
    if (!verbose) return;
    va_list a; va_start(a, format); fprintf(stderr, "[%d] ", level); vfprintf(stderr, format, a); fputc('\n', stderr); va_end(a);
}

#include "../../../module/build_r48_tape_view.cpp"

static int failures;
#define CHECK(c) do { if (!(c)) { ++failures; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static Op1fCard card(const char* name) { Op1fCard c; memset(&c, 0, sizeof c); strncpy(c.name, name, 15); return c; }
static void frame(u32 n) { op1f_frame_counter = n; op1f_tape_view_tick(); }
static bool ruler_stock(const Op1fTapeView* v) { return v->ruler.top == STOCK_RULER_TOP && v->ruler.rows == STOCK_RULER_ROWS; }
static bool rows_stock(const Op1fTapeView* v) {          // the unit's own constants: one edit there moves both
    static const short TOPS[4] = { STOCK_TOP_1, STOCK_TOP_2, STOCK_TOP_3, STOCK_TOP_4 };
    for (u32 t = 0; t < 8; ++t)
        if (v->track[t].top != (t < 4 ? TOPS[t] : 0) || v->track[t].rows != (t < 4 ? STOCK_ROWS : 0)) return false;
    return v->rows_said == 0;
}
static u32 bits(float f) { u32 b; memcpy(&b, &f, 4); return b; }
static float value(u32 b) { float f; memcpy(&f, &b, 4); return f; }
static bool time_stock(const Op1fTapeView* v) {
    return v->head == 240 && v->left == 0 && v->right == 480 && v->frames256 == 282240u && v->time_said == 0;
}
static Op1fTapeView tall() {          // eight tracks of 20 rows from row 20, a time scale twice as fine
    Op1fTapeView v; memset(&v, 0, sizeof v); v.bytes = 60;
    for (int t = 0; t < 8; ++t) { v.track[t].top = (short)(20 + 20 * t); v.track[t].rows = 20; }
    v.head = 100; v.left = 10; v.right = 470; v.frames256 = 141120u;
    return v;
}

// The exact sums, in 64 bits: the column of a frame (rounded, a half away from the head) and the frame of a column.
static long long column_exact(long long frame, long long place, long long head, long long f256) {
    long long d = frame - place, a = d < 0 ? -d : d;
    long long c = (a * 256 + f256 / 2) / f256;
    return d < 0 ? head - c : head + c;
}
static long long floor_div(long long n, long long d) { long long q = n / d; if ((n % d != 0) && ((n < 0) != (d < 0))) --q; return q; }
static unsigned at_exact(long long column, long long place, long long head, long long f256) {
    long long fr = place + floor_div((column - head) * f256, 256);
    return fr < 0 ? 0u : (unsigned)fr;
}

static Op1fCard timer = card("timer");
static u32 now_frame = 1000;
// The helpers under a said time scale, against the exact sums.
static void helpers_at(unsigned f256, int head, int left, int right) {
    Op1fTapeView t = tall();
    t.frames256 = f256; t.head = head; t.left = left; t.right = right;
    frame(++now_frame);
    CHECK(op1f_tape_view_say(&timer, OP1F_TAPE_VIEW_TIME, &t) == 0);
    static const unsigned PLACES[] = { 0u, 1u, 44100u, 8000000u, 15999999u, 16000000u };
    for (unsigned place : PLACES) {
        // the frames at the area's two edges and at the tape's two ends, and their neighbours
        const long long cols[] = { left, left + 1, right - 1, right, left - 1, head, head - 1, head + 1 };
        for (long long col : cols) {
            unsigned fr = op1f_tape_view_at((int)col, place);
            if (fr != at_exact(col, place, head, f256)) { ++failures; printf("FAIL at f256 %u head %d col %lld place %u: %u not %u\n", f256, head, col, place, fr, at_exact(col, place, head, f256)); }
        }
        const long long frames[] = { 0, 1, 15999999, 16000000, (long long)op1f_tape_view_at(left, place), (long long)op1f_tape_view_at(right - 1, place),
                                     (long long)op1f_tape_view_at(left, place) - 1, (long long)op1f_tape_view_at(right, place) + 1, place };
        for (long long fr : frames) {
            if (fr < 0) continue;
            long long want = column_exact(fr, place, head, f256);
            bool inside = want >= left && want < right;
            if (want > head + 8192) want = head + 8192;           // base 61: set in both cases, held within 8192
            if (want < head - 8192) want = head - 8192;
            int col = -12345;
            int in = op1f_tape_view_column((unsigned)fr, place, &col);
            if (in != (inside ? 1 : 0) || col != want) {
                ++failures; printf("FAIL column f256 %u head %d frame %lld place %u: %d %d, want %lld\n", f256, head, fr, place, in, col, want);
            }
        }
    }
    int col = 0;
    CHECK(op1f_tape_view_column(5, 5, 0) == 0);
    (void)col;
}

// The stock time read from the three words in one frame, against the sum in doubles: head = floor(x + 0.5 + 1/32),
// x = 239.5 + (place / 64 - centre x 44,100) x scale / 44,100, so head - x from -15/32 to 17/32 of a column (and 1/1000
// for the centre taken to 1/64 frame: well inside one column), frames256 = 44,100 x 256 / scale (within half a unit
// and a hair); base 55's answer (head 240, frames256 282240) for a word out of range or an answer rule 8 would refuse;
// never a said time.
static int screen_cases, base55_cases;
static void stock_case(u32 centre, u32 scale, u32 place) {
    mock_tape_centre = centre; mock_tape_scale = scale; mock_tape_place = place;
    frame(++now_frame);
    const Op1fTapeView* v = op1f_tape_view();
    float c = value(centre), s = value(scale);
    bool words_in = !std::isnan(c) && !std::isnan(s) && centre != 0x80000001u && c >= 0.0f && c <= 400.0f && s >= 1.0f && s <= 1000.0f;
    double x = 239.5 + ((double)place / 64.0 - (double)c * 44100.0) * (double)s / 44100.0;
    double head = x + 0.5 + 1.0 / 32.0;                      // the head is floor(head)
    double f256 = 44100.0 * 256.0 / (double)s;
    bool base55 = v->head == 240 && v->frames256 == 282240u;
    bool near = v->head - x >= -15.0 / 32.0 - 0.001 && v->head - x <= 17.0 / 32.0 + 0.001 &&
                std::fabs((double)v->frames256 - f256) <= 0.5001 && std::fabs(v->head - std::floor(head)) <= 1.0;
    bool must_base55 = !words_in || f256 > 8388608.0 || head > 4097.0 || head < -4097.0;
    bool must_screen = words_in && f256 < 8388606.0 && head < 4095.0 && head > -4095.0;
    bool ok = v->time_said == 0 && v->left == 0 && v->right == 480 &&
              (must_base55 ? base55 : must_screen ? near : (base55 || near));
    if (!ok) {
        ++failures;
        printf("FAIL stock time centre %08x (%g) scale %08x (%g) place %u: head %d frames256 %u, the doubles %.3f %.3f\n",
               centre, c, scale, s, place, v->head, v->frames256, head, f256);
    }
    if (must_screen) ++screen_cases;
    if (must_base55) ++base55_cases;
}

static u32 seed = 12345u;
static u32 next_random() { seed = seed * 1664525u + 1013904223u; return seed; }

int main() {
    // the record's size and places
    CHECK(sizeof(Op1fTapeView) == 64 && sizeof(Op1fTapeTrack) == 4);
    CHECK(OP1F_PLACE_IN(Op1fTapeView, rows_said) == 4 && OP1F_PLACE_IN(Op1fTapeView, time_said) == 8 && OP1F_PLACE_IN(Op1fTapeView, head) == 12);
    CHECK(OP1F_PLACE_IN(Op1fTapeView, left) == 16 && OP1F_PLACE_IN(Op1fTapeView, right) == 20 && OP1F_PLACE_IN(Op1fTapeView, frames256) == 24);
    CHECK(OP1F_PLACE_IN(Op1fTapeView, track) == 28 && OP1F_PLACE_IN(Op1fTapeTrack, rows) == 2 && OP1F_PLACE_IN(Op1fTapeView, ruler) == 60);
    CHECK(&op1f_tape_view_1 != 0 && op1f_tape_view_1 == 1 && &op1f_tape_view_2 != 0 && op1f_tape_view_2 == 1);

    // a reader called before any frame has run: the stock answer (the three words 0: a scale out of range)
    const Op1fTapeView* v = op1f_tape_view();
    CHECK(v != 0 && v->bytes == 64 && rows_stock(v) && time_stock(v) && ruler_stock(v));
    int col = 0;
    CHECK(op1f_tape_view_column(0, 0, &col) == 1 && col == 240);
    CHECK(op1f_tape_view_at(240, 0) == 0 && op1f_tape_view_at(0, 0) == 0);

    // the stock answer
    frame(1);
    v = op1f_tape_view();
    CHECK(v != 0 && v->bytes == 64 && rows_stock(v) && time_stock(v) && ruler_stock(v));
    CHECK(v->track[2].top == STOCK_TOP_3 && v->track[2].rows == STOCK_ROWS && v->track[4].rows == 0);
    CHECK(lines == 0);

    Op1fCard eight = card("8 tracks"), zoom = card("zoom");
    Op1fTapeView mine = tall();

    // a say of rows only leaves time stock; it holds in its frame and the next, and is stock in the one after
    frame(10);
    CHECK(op1f_tape_view_say(&eight, OP1F_TAPE_VIEW_ROWS, &mine) == 0);
    v = op1f_tape_view();
    CHECK(v->rows_said == 10 && v->track[7].top == 160 && v->track[7].rows == 20 && time_stock(v));
    CHECK(lines == 1);
    frame(11);
    v = op1f_tape_view();
    CHECK(v->rows_said == 10 && v->track[0].top == 20);
    frame(12);
    CHECK(rows_stock(op1f_tape_view()) && lines == 1);              // a run of one frame: no fall back line

    // a say of time only leaves rows stock; said 60 frames in a row its fall back has a line
    frame(20);
    CHECK(op1f_tape_view_say(&zoom, OP1F_TAPE_VIEW_TIME, &mine) == 0);
    v = op1f_tape_view();
    CHECK(rows_stock(v) && v->time_said == 20 && v->head == 100 && v->left == 10 && v->right == 470 && v->frames256 == 141120u);
    CHECK(lines == 2);
    for (u32 n = 21; n < 80; ++n) { frame(n); CHECK(op1f_tape_view_say(&zoom, OP1F_TAPE_VIEW_TIME, &mine) == 0); }
    CHECK(lines == 2 && op1f_tape_view()->time_said == 79);
    frame(81);
    CHECK(time_stock(op1f_tape_view()) && lines == 3);
    // the logged fall back re-arms the says line: tape screen, synth, tape screen gives says, falls back, says
    frame(90);
    CHECK(op1f_tape_view_say(&zoom, OP1F_TAPE_VIEW_TIME, &mine) == 0);
    CHECK(lines == 4);
    frame(92);
    CHECK(lines == 4);

    // the every-second-frame sayer: its first say, and nothing after
    Op1fCard blink = card("blink");
    int before = lines;
    for (u32 n = 100; n < 400; n += 2) { frame(n); CHECK(op1f_tape_view_say(&blink, OP1F_TAPE_VIEW_ROWS, &mine) == 0); }
    frame(402);
    CHECK(lines == before + 1);

    // the latest say wins, per part; two cards taking turns over a fall back
    frame(500);
    Op1fTapeView other = tall();
    other.track[0].top = 99; other.head = 7;
    CHECK(op1f_tape_view_say(&eight, OP1F_TAPE_VIEW_ROWS | OP1F_TAPE_VIEW_TIME, &mine) == 0);
    CHECK(op1f_tape_view_say(&zoom, OP1F_TAPE_VIEW_ROWS, &other) == 0);
    v = op1f_tape_view();
    CHECK(v->track[0].top == 99 && v->head == 100 && v->rows_said == 500 && v->time_said == 500);
    before = lines;                                                // eight's time says first: one line
    for (u32 n = 501; n < 600; ++n) {
        frame(n);
        CHECK(op1f_tape_view_say(&eight, OP1F_TAPE_VIEW_ROWS, &mine) == 0);
        CHECK(op1f_tape_view_say(&zoom, OP1F_TAPE_VIEW_ROWS, &other) == 0);
    }
    CHECK(op1f_tape_view()->track[0].top == 99 && time_stock(op1f_tape_view()));
    CHECK(lines == before);                                        // the time part's run was one frame: no line
    frame(601);
    CHECK(rows_stock(op1f_tape_view()) && lines == before + 1);    // 100 frames in a row: its fall back
    frame(610);
    CHECK(op1f_tape_view_say(&zoom, OP1F_TAPE_VIEW_ROWS, &other) == 0);
    CHECK(op1f_tape_view_say(&eight, OP1F_TAPE_VIEW_ROWS, &mine) == 0);
    CHECK(lines == before + 2);                                    // the first say after it, and no more

    // more than 16 cards: each new one up to 16 a line, beyond that none
    static Op1fCard many[20];
    char name[16];
    before = lines;
    frame(700);
    for (int i = 0; i < 20; ++i) { snprintf(name, sizeof name, "c%d", i); many[i] = card(name); }
    for (int i = 0; i < 20; ++i) CHECK(op1f_tape_view_say(&many[i], OP1F_TAPE_VIEW_TIME, &mine) == 0);
    CHECK(lines - before == 14);                                   // 16 a part: eight and zoom took two places
    frame(702);

    // the ruler, a part of its own (rule 9): read only when the say names it, and then from a record of 64 bytes or
    // more; a say of the rows or the time never reads or changes it; held to rule 8 as a track is
    const u32 RL = OP1F_TAPE_VIEW_RULER;
    frame(710);
    Op1fTapeView big[2]; memset(big, 0, sizeof big); big[0] = tall(); big[0].bytes = 64;
    big[0].ruler.top = 150; big[0].ruler.rows = 12;
    before = lines;
    CHECK(op1f_tape_view_say(&eight, RL, &big[0]) == 0);                       // the ruler alone
    v = op1f_tape_view();
    CHECK(v->ruler.top == 150 && v->ruler.rows == 12 && rows_stock(v) && time_stock(v) && lines == before + 1);
    {
        Op1fTapeView r2 = big[0]; r2.ruler.top = 100; r2.ruler.rows = 3;         // the rows alone, another ruler in it
        CHECK(op1f_tape_view_say(&eight, OP1F_TAPE_VIEW_ROWS, &r2) == 0);
        CHECK(op1f_tape_view()->ruler.top == 150 && op1f_tape_view()->rows_said == 710 && op1f_tape_view()->track[0].top == 20);
        CHECK(op1f_tape_view_say(&eight, OP1F_TAPE_VIEW_TIME, &r2) == 0 && op1f_tape_view()->ruler.top == 150);
        // a pack of base 55 copies the record into its own 60 bytes (bytes 64 in them) and says it back, something else
        // behind its object: taken, the ruler as it was; with the ruler named, what lies behind is read and refused
        struct V55 { unsigned w[15]; };
        struct { V55 mine; short behind[2]; } held;
        static_assert(sizeof(V55) == 60, "base 55's record");
        memcpy(&held.mine, op1f_tape_view(), 60);
        held.behind[0] = -7; held.behind[1] = -3;
        const Op1fTapeView* copy = (const Op1fTapeView*)&held.mine;
        CHECK(copy->bytes == 64);
        CHECK(op1f_tape_view_say(&eight, OP1F_TAPE_VIEW_ROWS, copy) == 0);
        CHECK(op1f_tape_view_say(&eight, OP1F_TAPE_VIEW_TIME, copy) == 0);
        CHECK(op1f_tape_view_say(&eight, OP1F_TAPE_VIEW_ROWS | OP1F_TAPE_VIEW_TIME, copy) == 0);
        CHECK(op1f_tape_view()->ruler.top == 150 && op1f_tape_view()->ruler.rows == 12);
        Op1fTapeView keep; memcpy(&keep, op1f_tape_view(), sizeof keep);
        int was = lines;
        CHECK(op1f_tape_view_say(&eight, OP1F_TAPE_VIEW_ROWS | RL, copy) != 0);
        // the ruler named with bytes under 64: refused, the other parts with it
        Op1fTapeView r = big[0]; r.bytes = 60;
        CHECK(op1f_tape_view_say(&zoom, RL, &r) != 0);
        r.bytes = 63;
        CHECK(op1f_tape_view_say(&zoom, OP1F_TAPE_VIEW_ROWS | OP1F_TAPE_VIEW_TIME | RL, &r) != 0);
        // rule 8 on the ruler
        r = big[0]; r.ruler.rows = -1;
        CHECK(op1f_tape_view_say(&zoom, RL, &r) != 0);
        r.ruler.top = -1; r.ruler.rows = 1;
        CHECK(op1f_tape_view_say(&zoom, RL, &r) != 0);
        r.ruler.top = 215; r.ruler.rows = 10;
        CHECK(op1f_tape_view_say(&zoom, OP1F_TAPE_VIEW_ROWS | OP1F_TAPE_VIEW_TIME | RL, &r) != 0);
        CHECK(memcmp(&keep, op1f_tape_view(), sizeof keep) == 0 && lines == was);
        CHECK(op1f_tape_view_say(&eight, OP1F_TAPE_VIEW_ROWS, &r) == 0 && op1f_tape_view()->ruler.top == 150);   // not named: not read
        r.ruler.top = 214;
        CHECK(op1f_tape_view_say(&eight, RL, &r) == 0 && op1f_tape_view()->ruler.top == 214 && op1f_tape_view()->ruler.rows == 10);
        r.ruler.top = -50; r.ruler.rows = 0;                                     // not shown: any top
        CHECK(op1f_tape_view_say(&eight, RL, &r) == 0 && op1f_tape_view()->ruler.rows == 0);
        CHECK(op1f_tape_view_say(&eight, OP1F_TAPE_VIEW_ROWS | OP1F_TAPE_VIEW_TIME | RL, &big[0]) == 0);   // all three at once
        CHECK(op1f_tape_view()->ruler.top == 150 && op1f_tape_view()->rows_said == 710 && op1f_tape_view()->time_said == 710);
    }
    // its own hold: the rows said on in frame 711, the ruler not; the ruler holds in 711, is stock in 712, the rows
    // still said
    frame(711);
    CHECK(op1f_tape_view()->ruler.top == 150);
    CHECK(op1f_tape_view_say(&eight, OP1F_TAPE_VIEW_ROWS, &big[0]) == 0);
    frame(712);
    CHECK(ruler_stock(op1f_tape_view()) && op1f_tape_view()->rows_said == 711 && op1f_tape_view()->track[0].top == 20);
    frame(713);
    CHECK(rows_stock(op1f_tape_view()) && time_stock(op1f_tape_view()) && ruler_stock(op1f_tape_view()));
    // its own log lines: 60 frames in a row, a line at the fall back, the next say has its line again; a new card's
    // first say of the ruler has its line
    before = lines;
    for (u32 n = 800; n < 870; ++n) { frame(n); CHECK(op1f_tape_view_say(&eight, RL, &big[0]) == 0); }
    CHECK(lines == before);                                        // eight said the ruler before
    frame(871);
    CHECK(ruler_stock(op1f_tape_view()) && lines == before + 1);
    frame(880);
    CHECK(op1f_tape_view_say(&eight, RL, &big[0]) == 0 && lines == before + 2);
    CHECK(op1f_tape_view_say(&zoom, RL, &big[0]) == 0 && lines == before + 3);
    frame(890);
    CHECK(ruler_stock(op1f_tape_view()) && lines == before + 3);   // a run of one frame: no line

    // each refused input answers not 0 and changes nothing; just inside is taken
    frame(720);
    CHECK(op1f_tape_view_say(&eight, OP1F_TAPE_VIEW_ROWS | OP1F_TAPE_VIEW_TIME, &mine) == 0);
    Op1fTapeView kept;
    Op1fTapeView bad;
#define REFUSED(parts, change) do { memcpy(&kept, op1f_tape_view(), sizeof kept); int was = lines; bad = mine; change; \
        CHECK(op1f_tape_view_say(&zoom, (parts), &bad) != 0); CHECK(memcmp(&kept, op1f_tape_view(), sizeof kept) == 0 && lines == was); } while (0)
#define TAKEN(parts, change) do { bad = mine; change; CHECK(op1f_tape_view_say(&eight, (parts), &bad) == 0); } while (0)
    const u32 R = OP1F_TAPE_VIEW_ROWS, T = OP1F_TAPE_VIEW_TIME;
    memcpy(&kept, op1f_tape_view(), sizeof kept);
    CHECK(op1f_tape_view_say(0, R, &mine) != 0);
    CHECK(op1f_tape_view_say(&zoom, R, 0) != 0);
    CHECK(memcmp(&kept, op1f_tape_view(), sizeof kept) == 0);
    REFUSED(R, bad.bytes = 59);
    REFUSED(0, (void)0);
    REFUSED(4, (void)0);                                           // the ruler named with bytes 60
    REFUSED(8, (void)0);
    REFUSED(R | 8, (void)0);
    // rows: rows < 0; rows > 0 with top < 0 or top + rows > 224 (rows 0 with any top is taken)
    REFUSED(R, bad.track[5].rows = -1);
    REFUSED(R | T, bad.track[5].rows = -1);
    TAKEN(R, bad.track[5].top = 0; bad.track[5].rows = 1);
    REFUSED(R, bad.track[5].top = -1; bad.track[5].rows = 1);
    TAKEN(R, bad.track[5].top = 214; bad.track[5].rows = 10);
    REFUSED(R, bad.track[5].top = 215; bad.track[5].rows = 10);
    TAKEN(R, bad.track[5].top = -50; bad.track[5].rows = 0);
    // time: left < 0, right > 480, right <= left, frames256 < 256 or >= 2^23, head outside -4096 to 4096
    TAKEN(T, bad.left = 0);
    REFUSED(T, bad.left = -1);
    TAKEN(T, bad.right = 480);
    REFUSED(T, bad.right = 481);
    TAKEN(T, bad.left = 200; bad.right = 201);
    REFUSED(T, bad.left = 200; bad.right = 200);
    REFUSED(R | T, bad.left = 200; bad.right = 199);
    TAKEN(T, bad.frames256 = 256);
    REFUSED(T, bad.frames256 = 255);
    REFUSED(T, bad.frames256 = 0);
    TAKEN(T, bad.frames256 = 8388607);
    REFUSED(T, bad.frames256 = 8388608);
    TAKEN(T, bad.head = -4096);
    REFUSED(T, bad.head = -4097);
    TAKEN(T, bad.head = 4096);
    REFUSED(T, bad.head = 4097);
    frame(730);

    // the counter's wrap: said in frame 0xffffffff, it holds in frame 0, is stock in frame 1; said in frame 0 the
    // record still says a frame not 0
    frame(0xffffffffu);
    CHECK(op1f_tape_view_say(&eight, OP1F_TAPE_VIEW_ROWS, &mine) == 0);
    frame(0);
    CHECK(op1f_tape_view()->rows_said == 0xffffffffu && op1f_tape_view()->track[0].top == 20);
    CHECK(op1f_tape_view_say(&eight, OP1F_TAPE_VIEW_TIME, &mine) == 0);
    CHECK(op1f_tape_view()->time_said != 0);
    frame(1);
    CHECK(rows_stock(op1f_tape_view()) && op1f_tape_view()->time_said != 0);
    frame(2);
    CHECK(time_stock(op1f_tape_view()));

    // the helpers, stock (by the stock record) and under said scales, at both ends of the tape and both edges of the
    // area, a head on the screen and off it
    now_frame = 1000;
    static const unsigned SCALES[] = { 256u, 7000u, 188160u, 282240u, 1000003u, 4600000u, 8388607u };
    for (unsigned f256 : SCALES) {
        helpers_at(f256, 240, 0, 480);
        helpers_at(f256, 0, 0, 480);
        helpers_at(f256, 479, 10, 470);
        helpers_at(f256, -4096, 0, 480);
        helpers_at(f256, 4096, 0, 480);
    }
    frame(now_frame + 5);
    CHECK(time_stock(op1f_tape_view()));
    for (unsigned place : { 0u, 16000000u })
        for (int c : { 0, 239, 240, 241, 479 }) CHECK(op1f_tape_view_at(c, place) == at_exact(c, place, 240, 282240));
    CHECK(op1f_tape_view_column(1000, 0, &col) == 1 && col == column_exact(1000, 0, 240, 282240));
    // base 61: the column set also when it answers 0, held within 8192 of the head
    col = -12345;
    CHECK(op1f_tape_view_column(240u * 1103u, 0, &col) == 0 && col == column_exact(240u * 1103u, 0, 240, 282240));
    CHECK(op1f_tape_view_column(0, 100000000u, &col) == 0 && col == 240 - 8192);
    CHECK(op1f_tape_view_column(100000000u, 0, &col) == 0 && col == 240 + 8192);

    // the stock time from the tape screen's three words: as read on an emulated unit, a view settled on the place at
    // 40 and at 5 pixels a second reads head 240, whichever side of the place the centre's float lies
    now_frame += 10;
    mock_tape_centre = 0x41d00006u;                                  // 26.0 s, as read (26.0000114)
    for (u32 pl : { 73382400u, 73382440u, 73382432u }) {            // exactly 26.0 s (the float a hair after it), after the float, at it
        mock_tape_place = pl;
        for (u32 sc : { 0x42200000u, 0x40a00000u }) {                // 40.0 and 5.0
            mock_tape_scale = sc;
            frame(++now_frame);
            CHECK(op1f_tape_view()->head == 240 && op1f_tape_view()->time_said == 0);
        }
    }
    CHECK(op1f_tape_view()->frames256 == 2257920u);                  // 44,100 x 256 / 5
    mock_tape_centre = bits(26.0f); mock_tape_scale = bits(40.0f);
    frame(++now_frame);
    CHECK(op1f_tape_view()->head == 240 && op1f_tape_view()->frames256 == 282240u);
    // a place a second after the centre at 20 px/s: 20 columns to the right; half a column before it: column 239
    mock_tape_scale = bits(20.0f); mock_tape_place = (u32)(27.0 * 2822400.0);
    frame(++now_frame);
    CHECK(op1f_tape_view()->head == 260 && op1f_tape_view()->frames256 == 564480u);
    mock_tape_place = (u32)(26.0 * 2822400.0) - 2822400u / 40u;      // 1/40 s before: x = 239.5 - 0.5 = 239
    frame(++now_frame);
    CHECK(op1f_tape_view()->head == 239);
    // the 1/32 of a column at 20 px/s is 4,410 place units: 1/32 before the place still 240, a unit more 239; 15/32
    // after it 240; 31/32 after it 241, a unit less 240
    const u32 at26 = (u32)(26.0 * 2822400.0);
    const struct { u32 place; int head; } edges[] = {
        { at26 - 4410u, 240 }, { at26 - 4411u, 239 }, { at26 + 66150u, 240 }, { at26 + 136710u, 241 }, { at26 + 136709u, 240 } };
    for (const auto& e : edges) {
        mock_tape_place = e.place;
        frame(++now_frame);
        if (op1f_tape_view()->head != e.head) { ++failures; printf("FAIL the bias's edge: place %u head %d, want %d\n", e.place, op1f_tape_view()->head, e.head); }
    }
    mock_tape_place = (u32)(26.0 * 2822400.0) + 2822400u / 40u;      // 1/40 s after: x = 240.0, the integer a half up 240
    frame(++now_frame);
    CHECK(op1f_tape_view()->head == 240);
    // the helpers by it: the place at the head, a frame a second later 20 columns on
    {
        u32 place = mock_tape_place >> 6, at_head = 0;
        int c = 0;
        CHECK(op1f_tape_view_column(place, place, &c) == 1 && c == 240);
        CHECK(op1f_tape_view_column(place + 44100u, place, &c) == 1 && c == 260);
        at_head = op1f_tape_view_at(240, place);
        CHECK(at_head == place);
    }
    // a said time wins over the words; after its hold the words again, in the frame of the fall back
    {
        Op1fTapeView t = tall();
        frame(++now_frame);
        CHECK(op1f_tape_view_say(&timer, OP1F_TAPE_VIEW_TIME, &t) == 0 && op1f_tape_view()->head == 100);
        frame(++now_frame);
        CHECK(op1f_tape_view()->head == 100 && op1f_tape_view()->frames256 == 141120u);
        op1f_frame_counter = ++now_frame;                            // no frame call: a reader's call falls back too
        CHECK(op1f_tape_view()->head == 240 && op1f_tape_view()->frames256 == 564480u && op1f_tape_view()->time_said == 0);
    }
    // words out of range: base 55's answer for that frame
    {
        const u32 good_centre = bits(26.0f), good_scale = bits(20.0f), place = (u32)(27.0 * 2822400.0);
        const u32 bad_centres[] = { 0x7fc00000u, 0xffc00000u, 0x7f800000u, 0xff800000u, bits(-1.0f), 0x80000001u, bits(400.01f), bits(1e30f) };
        const u32 bad_scales[] = { 0x7fc00000u, 0x7f800000u, 0xff800000u, bits(-40.0f), 0u, 0x80000000u, bits(0.999f), bits(1000.1f), 1u };
        for (u32 bc : bad_centres) stock_case(bc, good_scale, place);
        for (u32 bs : bad_scales) stock_case(good_centre, bs, place);
        // just inside: centre 0, -0 (taken as 0), 400, a subnormal; scale 1 (frames256 past 2^23: base 55's), 1000
        for (u32 cc : { 0u, 0x80000000u, bits(400.0f), 1u, bits(1e-30f) }) stock_case(cc, good_scale, place & 0xfffffu);
        stock_case(good_centre, bits(1.0f), place);
        stock_case(good_centre, bits(1000.0f), (u32)(26.0 * 2822400.0) + 1000u);
        CHECK(op1f_tape_view()->head != 240 || op1f_tape_view()->frames256 != 282240u);
        mock_tape_centre = bits(-0.0f); mock_tape_scale = bits(40.0f); mock_tape_place = 64u * 44100u;
        frame(++now_frame);
        CHECK(op1f_tape_view()->head == 280);                        // a second after 0 at 40 px/s
        // a head past rule 8's 4096: base 55's answer; just inside: taken
        mock_tape_centre = bits(0.0f); mock_tape_scale = bits(40.0f);
        mock_tape_place = 2822400u / 40u * (4096u - 240u);           // x = 239.5 + 3856: head 4096
        frame(++now_frame);
        CHECK(op1f_tape_view()->head == 4096);
        mock_tape_place += 2822400u / 40u;
        frame(++now_frame);
        CHECK(op1f_tape_view()->head == 240 && op1f_tape_view()->frames256 == 282240u);
        mock_tape_centre = bits(200.0f); mock_tape_place = 200u * 2822400u - 2822400u / 40u * 4336u;   // head -4096
        frame(++now_frame);
        CHECK(op1f_tape_view()->head == -4096);
        mock_tape_place -= 2822400u / 40u;
        frame(++now_frame);
        CHECK(op1f_tape_view()->head == 240 && op1f_tape_view()->frames256 == 282240u);
    }
    // against the sum in doubles: scales from 1 to 1000, a run of 5 x 1.1^n and 40 / 1.1^n among them, odd ones;
    // centres from 0 to 400; places at and around the centre, off the screen and at the word's ends
    {
        float scales[96]; int ns = 0;
        for (float s = 5.0f; s < 45.0f && ns < 40; s *= 1.1f) scales[ns++] = s;
        for (float s = 40.0f; s > 4.5f && ns < 70; s /= 1.1f) scales[ns++] = s;
        for (float s : { 1.0f, 1.0000001f, 1.3457f, 1.3459f, 2.5f, 7.3f, 13.37f, 33.333f, 41.7f, 99.99f, 512.0f, 999.9f, 1000.0f }) scales[ns++] = s;
        const float centres[] = { 0.0f, 1e-30f, 0.25f, 1.0f / 3.0f, 12.345f, 26.0f, 100.0f, 255.99f, 359.99f, 360.0f, 399.99f, 400.0f };
        const double offsets[] = { 0.0, 0.25, 0.5, 0.75, 1.0, -0.25, -0.5, -0.75, -1.0, 1.5, -1.5, 239.5, -239.5, 240.0, -240.0,
                                   1000.3, -1000.3, 3856.2, -4336.2, 4000.0, -4500.0, 1e6, -1e6 };     // columns from the centre
        for (int i = 0; i < ns; ++i)
            for (float c : centres) {
                for (double o : offsets) {
                    double p = ((double)c * 44100.0 + o * 44100.0 / (double)scales[i]) * 64.0;
                    if (p < 0.0) p = 0.0;
                    if (p > 4294967295.0) p = 4294967295.0;
                    stock_case(bits(c), bits(scales[i]), (u32)std::floor(p));
                }
                for (u32 p : { 0u, 1u, 0x80000000u, 0xffffffffu }) stock_case(bits(c), bits(scales[i]), p);
            }
        for (int n = 0; n < 40000; ++n) {                            // any words, then any in range
            u32 cw = next_random(), sw = next_random(), pw = next_random();
            if (n & 1) {
                cw = next_random() % (bits(400.0f) + 1u);
                sw = bits(1.0f) + next_random() % (bits(1000.0f) - bits(1.0f) + 1u);
                double centre = value(cw) * 2822400.0, spread = 300.0 * 2822400.0 / value(sw);
                double p = centre + ((double)(next_random() % 20001u) / 10000.0 - 1.0) * spread;
                pw = p < 0.0 ? 0u : p > 4294967295.0 ? 0xffffffffu : (u32)p;
            }
            stock_case(cw, sw, pw);
        }
        CHECK(screen_cases > 20000 && base55_cases > 2000);
        if (verbose) fprintf(stderr, "stock time: %d cases from the words, %d base 55's\n", screen_cases, base55_cases);
    }

    if (failures) { printf("tape view host test: %d failed\n", failures); return 1; }
    printf("tape view host test: ok\n");
    return 0;
}

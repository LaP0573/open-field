// Host test of the base's tape view (module/build_r48_tape_view.cpp, base 55): the stock answer, a say of one part
// leaving the other stock, the latest say winning, a say holding in its frame and the next and stock in the one after,
// each refusal at its edge changing nothing, the record's size and places, the log's lines (a flickering sayer, two
// cards taking turns, more than 16 cards) and the two helpers against exact sums. Built for a 32-bit target (the card
// header holds four-byte addresses), once for every case:
//   em++ -std=c++17 -DOP1F_HOST -I module tools/tests/host/tape_view_test.cpp -o <out>.js && node <out>.js
// or Visual Studio's compiler for x86. tools/tests/test_tape_view.py runs it. VERBOSE=1 prints the base's lines.
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

typedef unsigned int u32;
extern "C" u32 op1f_frame_counter;
u32 op1f_frame_counter;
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
static bool rows_stock(const Op1fTapeView* v) {
    static const short TOPS[4] = { 166, 173, 180, 187 };
    for (u32 t = 0; t < 8; ++t)
        if (v->track[t].top != (t < 4 ? TOPS[t] : 0) || v->track[t].rows != (t < 4 ? 5 : 0)) return false;
    return v->rows_said == 0;
}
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
            int col = -12345;
            int in = op1f_tape_view_column((unsigned)fr, place, &col);
            bool inside = want >= left && want < right;
            if (in != (inside ? 1 : 0) || (inside && col != want) || (!inside && col != -12345)) {
                ++failures; printf("FAIL column f256 %u head %d frame %lld place %u: %d %d, want %lld\n", f256, head, fr, place, in, col, want);
            }
        }
    }
    int col = 0;
    CHECK(op1f_tape_view_column(5, 5, 0) == 0);
    (void)col;
}

int main() {
    // the record's size and places
    CHECK(sizeof(Op1fTapeView) == 60 && sizeof(Op1fTapeTrack) == 4);
    CHECK(OP1F_PLACE_IN(Op1fTapeView, rows_said) == 4 && OP1F_PLACE_IN(Op1fTapeView, time_said) == 8 && OP1F_PLACE_IN(Op1fTapeView, head) == 12);
    CHECK(OP1F_PLACE_IN(Op1fTapeView, left) == 16 && OP1F_PLACE_IN(Op1fTapeView, right) == 20 && OP1F_PLACE_IN(Op1fTapeView, frames256) == 24);
    CHECK(OP1F_PLACE_IN(Op1fTapeView, track) == 28 && OP1F_PLACE_IN(Op1fTapeTrack, rows) == 2);
    CHECK(&op1f_tape_view_1 != 0 && op1f_tape_view_1 == 1);

    // a reader called before any frame has run: the stock answer
    const Op1fTapeView* v = op1f_tape_view();
    CHECK(v != 0 && v->bytes == 60 && rows_stock(v) && time_stock(v));
    int col = 0;
    CHECK(op1f_tape_view_column(0, 0, &col) == 1 && col == 240);
    CHECK(op1f_tape_view_at(240, 0) == 0 && op1f_tape_view_at(0, 0) == 0);

    // the stock answer
    frame(1);
    v = op1f_tape_view();
    CHECK(v != 0 && v->bytes == 60 && rows_stock(v) && time_stock(v));
    CHECK(v->track[2].top == 180 && v->track[2].rows == 5);       // track 3's band: rows 180 to 184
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

    // a say of bytes 64 is taken; of 59 refused
    frame(710);
    Op1fTapeView big[2]; memset(big, 0, sizeof big); big[0] = tall(); big[0].bytes = 64;
    CHECK(op1f_tape_view_say(&eight, OP1F_TAPE_VIEW_ROWS, &big[0]) == 0);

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
    REFUSED(4, (void)0);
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

    if (failures) { printf("tape view host test: %d failed\n", failures); return 1; }
    printf("tape view host test: ok\n");
    return 0;
}

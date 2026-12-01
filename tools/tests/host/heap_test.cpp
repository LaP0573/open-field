// The PC's test of the heap unit (module/build_r31_heap.cpp), built by tools/tests/test_heap.py with Visual Studio's
// compiler for a 32-bit target, beside dlmalloc 2.8.6 (tools/tests/host/dlmalloc-2.8.6.c, public domain: MSPACES,
// ONLY_MSPACES, FOOTERS 0, USE_LOCKS 0, DEBUG 1, its asserts ending the run) and the paint unit (module/build_r6b_paint.cpp,
// for the notice's words). The unit's internal calls are dlmalloc's mspace_malloc, mspace_memalign and mspace_free; the
// OS heap is a buffer above the reserve's stand-in, so that a top-up must lower least_addr; dlmalloc's own growth is shut
// (its mmap and footprint limit), so that the heap stays one segment, as the firmware's.
//
// It prints its lines and "heap host test: ok", or a failure and exits 1 (3 on a failed dlmalloc check).
#define _CRT_SECURE_NO_WARNINGS
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

extern "C" {
typedef void* mspace;
struct mallinfo { size_t arena, ordblks, smblks, hblks, hblkhd, usmblks, fsmblks, uordblks, fordblks, keepcost; };
mspace create_mspace_with_base(void* base, size_t capacity, int locked);
void* mspace_malloc(mspace msp, size_t bytes);
void* mspace_memalign(mspace msp, size_t alignment, size_t bytes);
void mspace_free(mspace msp, void* mem);
int mspace_track_large_chunks(mspace msp, int enable);
size_t mspace_set_footprint_limit(mspace msp, size_t bytes);
struct mallinfo mspace_mallinfo(mspace msp);
void heap_dlmalloc_abort(int line);
void heap_dlmalloc_abort(int line) {
    printf("FAIL: dlmalloc's check at its line %d\n", line);
    fflush(stdout);
    exit(3);
}
}

static void fail(const char* what, unsigned a = 0, unsigned b = 0) {
    printf("FAIL: %s (%u, 0x%x)\n", what, a, b);
    fflush(stdout);
    exit(1);
}
#define CHECK(c, ...) do { if (!(c)) fail(__VA_ARGS__); } while (0)

// ---------------------------------------------------------------- the unit's stand-ins
static unsigned lock_depth, lock_takes;
static void host_take() { CHECK(lock_depth == 0, "the heap's lock taken while held: it is not recursive", lock_takes); ++lock_depth; ++lock_takes; }
static void host_give() { CHECK(lock_depth == 1, "the heap's lock given while not held", lock_depth); --lock_depth; }
static unsigned char host_made;
static unsigned host_state, host_reserve_from;
static std::vector<std::string> lines, formats;
static void host_log(int level, const char* file, int line, const char* format, ...) {
    char text[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof text, format, args);
    va_end(args);
    lines.push_back(text);
    formats.push_back(format);
    printf("  log %d %s[%d]: %s\n", level, file, line, text);
}
static unsigned redraws, host_now;
extern "C" void op1f_cards_redraw_whole() { ++redraws; }
extern "C" unsigned op1f_ms() { return host_now; }
extern "C" unsigned op1f_cards_calling() { return 0; }   // the paint unit's: no pack's frame function runs
extern "C" void* op1f_cards_canvas() { return 0; }
unsigned int mock_stores;

#define HEAP_MALLOC(state, bytes) mspace_malloc((mspace)(state), (bytes))
#define HEAP_MEMALIGN(state, alignment, bytes) mspace_memalign((mspace)(state), (alignment), (bytes))
#define HEAP_FREE(state, memory) mspace_free((mspace)(state), (memory))
#define LOCK_TAKE() host_take()
#define LOCK_GIVE() host_give()
#define OS_HEAP_MADE host_made
#define OS_HEAP_STATE host_state
#define STOCK_LOG host_log
#define RESERVE_FROM host_reserve_from
#define REDRAW_WHOLE_THERE 1
#include "build_r31_heap.cpp"

// ---------------------------------------------------------------- the world
static const unsigned HEAP_BYTES = 2u << 20;
static unsigned heap_from;
static mspace msp;

// The OS's malloc and memalign as op1_heap_* make them: the lock, our call at the place, the lock given back.
static void* os_malloc(unsigned bytes) {
    host_take();
    void* m = op1f_heap_malloc_call(msp, bytes);
    host_give();
    return m;
}
static void* os_memalign(unsigned alignment, unsigned bytes) {
    host_take();
    void* m = op1f_heap_memalign_call(msp, alignment, bytes);
    host_give();
    return m;
}
static void os_free(void* m) {
    host_take();
    mspace_free(msp, m);
    host_give();
}

static unsigned W(unsigned at) { return *(volatile unsigned*)at; }

// The test's own count of the free memory: every chunk of the segment from its first to top, every chunk of the steps
// given from their first to their fences, the free ones counted; and top.
static Walk own_count() {
    Walk w = {};
    unsigned s = host_state, base = W(s + SEGMENT_BASE), size = W(s + SEGMENT_SIZE), top = W(s + TOP);
    unsigned q = base + ((8u - ((base + 8u) & 7u)) & 7u);             // align_as_chunk
    unsigned guard = 0;
    while (q != top && q - base < size) {
        unsigned head = W(q + 4), bytes = head & ~7u;
        CHECK(bytes >= 16 && ++guard < 10000000, "the test's walk of the segment", q, head);
        if (!(head & 2u)) count(&w, bytes);
        q += bytes;
    }
    CHECK(q == top, "the test's walk reaches top", q, top);
    if (W(s + TOP_SIZE)) count(&w, W(s + TOP_SIZE));
    q = host_reserve_from;
    while (q < host_reserve_from + topped.given) {
        unsigned head = W(q + 4), bytes = head & ~7u;
        if (bytes == 0) {                                              // a fence: the next step begins behind it
            CHECK((head & 2u) != 0, "a fence in use", q, head);
            q += FENCE;
            continue;
        }
        if (!(head & 2u)) count(&w, bytes);
        q += bytes;
    }
    CHECK(q == host_reserve_from + topped.given, "the test's walk of the steps ends at the last fence", q);
    return w;
}

static void hold_walk(const char* where) {
    Walk mine, own = own_count();
    walk(host_state, &mine);
    CHECK(lock_depth == 0, "the walk gives the lock back");
    if (mine.cut != WHOLE || mine.free != own.free || mine.pieces != own.pieces || mine.largest != own.largest) {
        printf("%s: walk %u %u %u cut %u, own %u %u %u\n", where, mine.free, mine.pieces, mine.largest, mine.cut, own.free, own.pieces, own.largest);
        fail("the walk's numbers are the test's own count");
    }
}

static void hold_mallinfo() {
    Walk mine;
    walk(host_state, &mine);
    struct mallinfo mi = mspace_mallinfo(msp);                         // dlmalloc checks the whole state here (DEBUG)
    CHECK(mine.free + 40u == mi.fordblks, "the walk's free memory is mallinfo's, less its 40 bytes at top's end", mine.free, (unsigned)mi.fordblks);
    CHECK(mine.pieces == mi.ordblks, "the walk's pieces are mallinfo's", mine.pieces, (unsigned)mi.ordblks);
}

// Live blocks, each filled with its own byte, held on free.
struct Block { unsigned char* at; unsigned bytes; unsigned char tag; };
static std::vector<Block> live;
static unsigned rng = 31u;
static unsigned next_random() { rng = rng * 1664525u + 1013904223u; return rng >> 8; }

static int in_heap_or_given(unsigned at, unsigned bytes) {
    if (at - heap_from < HEAP_BYTES && bytes <= HEAP_BYTES - (at - heap_from)) return 1;
    return at - host_reserve_from < topped.given && bytes <= topped.given - (at - host_reserve_from);
}

static void keep(void* m, unsigned bytes, unsigned alignment) {
    CHECK(m != 0, "memory answered", bytes, alignment);
    unsigned at = (unsigned)m;
    CHECK((at & 7u) == 0 && (alignment <= 8 || (at & (alignment - 1u)) == 0), "aligned", at, alignment);
    CHECK(in_heap_or_given(at, bytes), "inside the heap or the steps given (no mmap, no other memory)", at, bytes);
    Block b = { (unsigned char*)m, bytes, (unsigned char)(next_random() | 1u) };
    memset(b.at, b.tag, bytes);
    live.push_back(b);
}

static void drop(unsigned i) {
    Block b = live[i];
    for (unsigned k = 0; k < b.bytes; k += 61) CHECK(b.at[k] == b.tag, "a live block kept its bytes (no overlap)", (unsigned)b.at, k);
    CHECK(b.at[b.bytes - 1] == b.tag, "a live block's last byte", (unsigned)b.at);
    os_free(b.at);
    live[i] = live.back();
    live.pop_back();
}

static unsigned live_bytes() {
    unsigned n = 0;
    for (const Block& b : live) n += b.bytes;
    return n;
}

static const unsigned ALIGNMENTS[] = { 4, 8, 16, 32, 64, 0x200, 4096 };

static void random_op(unsigned live_most, unsigned size_most) {
    unsigned r = next_random();
    if (!live.empty() && (live_bytes() > live_most || (r & 3u) == 0)) { drop(next_random() % live.size()); return; }
    unsigned bytes = 1u + next_random() % size_most;
    if ((r & 7u) == 1) bytes = 0x20000;                                   // the firmware's memalign(0x200 or 32, 0x20000)
    if ((r >> 3) & 1u) {
        unsigned alignment = ALIGNMENTS[next_random() % 7];
        keep(os_memalign(alignment, bytes), bytes, alignment);
    } else {
        keep(os_malloc(bytes), bytes, 0);
    }
}

static unsigned short frame[WIDE * 256], before[WIDE * 256];
static unsigned short pixel(const unsigned short* fb, int x, int y) { return fb[(LAST_X - x) * 256 + y]; }

// The widest a line can be: each %u and %08x of its format at the most its value can be, %s at its longest words.
static size_t widest(const std::string& format, const std::vector<const char*>& most) {
    size_t n = 0, k = 0;
    for (size_t i = 0; i < format.size(); ++i) {
        if (format[i] != '%') { ++n; continue; }
        CHECK(k < most.size(), "a maximum for every argument of a line", (unsigned)k);
        n += strlen(most[k++]);
        while (i < format.size() && format[i] != 'u' && format[i] != 'x' && format[i] != 's') ++i;
    }
    CHECK(k == most.size(), "every maximum used", (unsigned)k);
    return n;
}

int main() {
    setvbuf(stdout, 0, _IONBF, 0);

    // The reserve's stand-in below, the heap above it, both filled with a byte that is no zero.
    unsigned char* all = (unsigned char*)malloc(RESERVE_BYTES + HEAP_BYTES + (3u << 20));
    CHECK(all != 0, "the PC's memory");
    host_reserve_from = ((unsigned)all + 0xfffffu) & ~0xfffffu;
    heap_from = host_reserve_from + RESERVE_BYTES + 0x10000u;
    memset((void*)host_reserve_from, 0xcd, RESERVE_BYTES);
    msp = create_mspace_with_base((void*)heap_from, HEAP_BYTES, 0);
    CHECK(msp != 0, "the heap made");
    mspace_track_large_chunks(msp, 1);                                   // no mmap of dlmalloc's own
    mspace_set_footprint_limit(msp, 1);                                  // and no growth: one segment, as the firmware's
    host_state = (unsigned)msp;
    host_made = 1;
    CHECK(W(host_state + LEAST) == heap_from && W(host_state + SEGMENT_BASE) == heap_from && W(host_state + SEGMENT_SIZE) == HEAP_BYTES,
          "the state's layout: least_addr, the segment's base and size", W(host_state + LEAST));
    CHECK(W(host_state + FOOTPRINT) == HEAP_BYTES, "the state's footprint", W(host_state + FOOTPRINT));

    // 1. No top-up while the heap has room: the walk against the test's own count and mallinfo.
    for (unsigned i = 0; i < 3000; ++i) {
        random_op(600u << 10, 3000);
        if (i % 50 == 0) { hold_walk("before"); hold_mallinfo(); }
    }
    CHECK(topped.steps == 0, "no step while the heap has room", topped.steps);
    host_now = 100;
    op1f_heap_frame(frame);
    CHECK(lines.empty() && redraws == 0, "no line and no notice without a step");
    op1f_heap_line();
    printf("before: %s\n", lines.back().c_str());

    // 2. The heap filled with cell blocks (0x808 bytes): a step, least_addr lowered.
    while (topped.steps == 0) keep(os_malloc(0x808), 0x808, 0);
    CHECK(topped.steps == 1 && topped.given == STEP && topped.block == host_reserve_from && topped.request == 0x808 && topped.alignment == 0,
          "one step of 4 MiB at the reserve's first byte for the request", topped.given);
    CHECK(W(host_state + LEAST) == host_reserve_from, "least_addr lowered to the step", W(host_state + LEAST));
    CHECK((unsigned)live.back().at - host_reserve_from < STEP, "the request answered from the step");
    hold_walk("first step");
    // The display thread sees it: its line, and the notice for 5 s.
    for (unsigned i = 0; i < WIDE * 256; ++i) before[i] = frame[i] = (unsigned short)(i * 2654435761u >> 16);
    size_t said = lines.size();
    host_now = 1000;
    op1f_heap_frame(frame);
    CHECK(lines.size() == said + 1 && lines.back().find("os heap topped up: 4096 KiB at ") == 0, "the step's line");
    CHECK(lines.back().find(" for 2056 bytes aligned 0, step 1 (1 new), 4096 of 32768 KiB given; free after ") != std::string::npos, "the step's line says the request and the totals");
    int painted = 0;
    for (int x = 0; x < WIDE; ++x)
        for (int y = 0; y < 256; ++y) {
            int inside = x >= NOTICE_LEFT && x < NOTICE_LEFT + NOTICE_WIDE && y >= NOTICE_TOP && y < NOTICE_TOP + NOTICE_TALL;
            if (!inside) CHECK(pixel(frame, x, y) == pixel(before, x, y), "nothing painted outside the notice", x, y);
            else { CHECK(pixel(frame, x, y) == NOTICE_RED || pixel(frame, x, y) == NOTICE_LIGHT, "the notice red or light", x, y); painted += pixel(frame, x, y) == NOTICE_LIGHT; }
        }
    CHECK(painted > 40, "the words painted", painted);
    host_now = 5999;
    memcpy(frame, before, sizeof frame);
    op1f_heap_frame(frame);
    CHECK(pixel(frame, NOTICE_LEFT, NOTICE_TOP) == NOTICE_RED && redraws == 0 && lines.size() == said + 1, "the notice painted every frame for 5 s");
    host_now = 6000;
    memcpy(frame, before, sizeof frame);
    op1f_heap_frame(frame);
    CHECK(!memcmp(frame, before, sizeof frame) && redraws == 1, "after 5 s nothing painted, the held page drawn whole once", redraws);
    op1f_heap_frame(frame);
    CHECK(redraws == 1 && lines.size() == said + 1, "once");

    // 3. Thousands of random mallocs, memaligns and frees across several steps; one request larger than a step.
    keep(os_malloc(5u << 20), 5u << 20, 0);
    CHECK(topped.step == (6u << 20), "a request larger than a step: a step of it rounded up to a MiB", topped.step);
    unsigned steps_before = topped.steps;
    for (unsigned i = 0; i < 12000; ++i) {
        random_op(17u << 20, (i & 1) ? 70000 : 3000);
        if (i % 400 == 0) hold_walk("random");
        CHECK(lock_depth == 0, "the lock given back");
    }
    CHECK(topped.steps >= steps_before + 2, "several steps in the random run", topped.steps);
    hold_walk("random end");
    printf("random run: %u steps, %u KiB given, %u blocks live, %u KiB\n", topped.steps, topped.given >> 10, (unsigned)live.size(), live_bytes() >> 10);
    host_now = 7000;
    op1f_heap_frame(frame);

    // 4. A walk cut short by a corrupt pointer in a small bin, and by a wrong size in a tree bin; whole again after.
    void* a = os_malloc(400); void* b = os_malloc(40); void* c = os_malloc(400);
    void* d = os_malloc(3000); void* e = os_malloc(400);
    CHECK(a && b && c && d && e, "five blocks");
    os_free(b);
    os_free(d);
    unsigned bp = (unsigned)b - 8u, dp = (unsigned)d - 8u;
    CHECK(W(host_state + SMALLMAP) & (1u << 6), "a chunk of 48 bytes in small bin 6", W(host_state + SMALLMAP));
    hold_walk("bins");
    Walk w;
    unsigned saved = W(bp + FD);
    *(volatile unsigned*)(bp + FD) = saved + 4u;
    walk(host_state, &w);
    CHECK(w.cut == CUT_PLACE, "a pointer not 8-aligned cuts the walk", w.cut);
    *(volatile unsigned*)(bp + FD) = 0x10u;
    walk(host_state, &w);
    CHECK(w.cut == CUT_PLACE, "a pointer outside the heap and the steps cuts the walk", w.cut);
    *(volatile unsigned*)(bp + FD) = bp;                                  // a ring that never comes back to its bin
    walk(host_state, &w);
    CHECK(w.cut == CUT_VISITS && w.visits == VISITS_MOST + 1u, "a ring that loops is cut at 4096 visits", w.visits);
    *(volatile unsigned*)(bp + FD) = saved;
    unsigned head = W(dp + HEAD);
    *(volatile unsigned*)(dp + HEAD) = head + (1u << 16);                // a size of another tree bin
    walk(host_state, &w);
    CHECK(w.cut == CUT_SIZE, "a wrong size in a tree bin cuts the walk", w.cut);
    *(volatile unsigned*)(dp + HEAD) = head;
    hold_walk("mended");
    *(volatile unsigned*)(bp + FD) = saved + 4u;
    size_t before_cut = lines.size();
    op1f_heap_line();
    CHECK(lines.size() == before_cut + 1 && lines.back().find("; walk cut: pointer") != std::string::npos, "the line says the walk was cut", 0);
    printf("cut: %s\n", lines.back().c_str());
    *(volatile unsigned*)(bp + FD) = saved;
    os_free(a); os_free(c); os_free(e);

    // 5. The ceiling: blocks of a MiB kept until nothing is answered.
    unsigned answered = 0;
    for (;;) {
        void* m = os_malloc(1u << 20);
        if (!m) break;
        keep(m, 1u << 20, 0);
        ++answered;
        CHECK(answered < 200, "the ceiling is reached");
    }
    CHECK(RESERVE_BYTES - topped.given < need_of(1u << 20, 0), "nothing answered only when the reserve cannot hold the request", topped.given);
    CHECK(os_malloc(RESERVE_BYTES) == 0 && os_memalign(4096, 0xfffff000u) == 0 && os_malloc(0xffffffffu) == 0, "requests no step can hold: nothing");
    hold_walk("ceiling");
    printf("ceiling: %u KiB of %u given in %u steps\n", topped.given >> 10, RESERVE_BYTES >> 10, topped.steps);
    host_now = 8000;
    op1f_heap_frame(frame);
    op1f_heap_line();
    // Everything given back: the walk sees it all again, and dlmalloc's checks hold on every free.
    while (!live.empty()) drop((unsigned)live.size() - 1u);
    hold_walk("all freed");
    op1f_heap_line();
    printf("after: %s\n", lines.back().c_str());

    // 6. The widest lines, the logger's prefix of 36 included, under 260.
    const char* cut = CUT_WORDS[0];
    for (unsigned k = 0; k < (unsigned)CUTS; ++k) if (strlen(CUT_WORDS[k]) > strlen(cut)) cut = CUT_WORDS[k];
    // line 13: KiB in all, at top, least (a word >> 10), state, top chunk, free KiB, pieces (at most 4098), largest KiB, KiB topped up
    std::vector<const char*> most13 = { "4194303", "4194303", "4194303", "ffffffff", "ffffffff", "4194303", "4098", "4194303", "32768", cut };
    // the step's line: its KiB, its address, the request's bytes and alignment (under 32 MiB), steps and new (at most 32: a
    // step is 4 MiB but the last), KiB given and the reserve's, free KiB, pieces, largest KiB
    std::vector<const char*> most1 = { "32768", "ffffffff", "33554431", "33554431", "32", "32", "32768", "32768", "4194303", "4098", "4194303", cut };
    size_t wide13 = 0, wide1 = 0;
    for (size_t i = 0; i < formats.size(); ++i) {
        if (formats[i].find("os heap: ") == 0) wide13 = widest(formats[i], most13);
        if (formats[i].find("os heap topped up: ") == 0) wide1 = widest(formats[i], most1);
    }
    CHECK(wide13 && wide1, "both lines said");
    printf("widest: line 13 %u + 36, the step's line %u + 36\n", (unsigned)wide13, (unsigned)wide1);
    CHECK(wide13 + 36 < 260 && wide1 + 36 < 260, "the widest lines under 260 with the prefix", (unsigned)wide13, (unsigned)wide1);
    CHECK(lines.size() > 0 && lines[0].find("os heap: ") == 0, "line 13 first said as op1f_heap_line");
    printf("heap host test: ok\n");
    return 0;
}

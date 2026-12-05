// R22: the device pages' data CPLBs made I/O device space, once, at the base's first frame.
//
// The firmware's data CPLBs (its table at 0x8491b6c0, installed at the start) cover three device regions as ordinary
// memory: SMC bank 0 at 0x70000000 (4 KiB, not cacheable), the SPI2 memory-mapped window at 0x40000000 and
// 0x44000000 (two 64 MiB pages, cacheable write-back), and the OTP at 0x38000000 (4 KiB, not cacheable). So a load
// that the core starts on a path it then abandons (a wrong-path, speculative load), through a register that holds a
// data value in one of those ranges, goes out to the device. On this unit such a read can be left without an answer,
// and the core's road to memory then waits for ever: the unit freezes with the last sound repeating. The same
// behaviour is ADI's SC58x anomaly 20000018 ("Speculative Read Accesses May Lead to System Hang"). With these four
// pages marked I/O device space (CPROPS, bits 14:12 of a DCPLB data word, 4), the core never reads them
// speculatively (Blackfin+ Programming Reference 7-30), and the freeze does not come: on the unit, with cedar 10's
// chords, three clean runs of 30 rounds against three freezes of the same set without the change (2026-12-01).
//
// What else changes: a real load from those pages is now uncached and non-interruptible, may not be paired with
// another access in one instruction, and must be aligned. No code of the firmware names these regions by a constant
// (a search of its code for the high halves and the 32-bit immediates of 0x7000xxxx, 0x3800xxxx and 0x4000xxxx to
// 0x47ffxxxx), the panel is written by DMA, which the core's CPLBs do not govern, and the flash on SPI2 is driven
// through its registers. The instruction CPLBs are not touched.
//
// Once, at the base's first frame (op1f_cards_frame, before any card's frame function and before any pack's sound
// is called). A page is found by its start address among the valid entries, never by its index alone (the unit keeps
// stale addresses in unused entries), and changed only when its data word is the firmware's; a word that is already
// I/O device space counts as done; anything else is left alone. Never put back: the base runs for the whole start.
// One log line a page, then one line in all.
//
// Once more, at the first frame 12 s after the base's first one (op1f_device_cplb_again): the four pages read again
// and one line that says how many are I/O device space now. The first lines come about 4 s into the start, and with
// many packs the firmware's log ring goes round before its first write to the disk (about 10 s in), so they can be
// lost from the start's log file; the later line is kept. It also shows a pack that put a page back. Since R32 the
// lines go through the log's room (module/build_r32_logroom.cpp), which holds them while that ring is nearly full.

typedef unsigned int u32;

typedef void (*LogFn)(int level, const char* file, int line, const char* format, ...);
static const char LOG_FILE[] = "../src/main/op1f_cplb.cpp";

extern "C" void op1f_log(int level, const char* file, int line, const char* format, ...) asm("op1f_log");
#define STOCK_LOG op1f_log                             // R32: the log's room (module/build_r32_logroom.cpp) before the firmware's logger
extern "C" void op1f_dcplb_read(u32* out) asm("op1f_dcplb_read");   // module/build_r22_device_cplb.s
extern "C" void op1f_dcplb_write(const u32* job) asm("op1f_dcplb_write");

enum : u32 { DCPLB_DATA0 = 0x1fc00200u, PAGES = 4, CPROPS_MASK = 0x7000u, CPROPS_IO = 0x4000u };
// The four pages in their parts, put together at run time: a page's start address is its top byte, and the data word
// the firmware gives it is its page size (PSIZE, bits 19:16: 1 is 4 KiB, 8 is 64 MiB), its cache properties (CPROPS,
// bits 14:12: 0 not cacheable, 1 cacheable write-back) and the bits all four share (valid, user read and write,
// supervisor write, dirty). Held so, the built base carries no row of the firmware's own data: the four whole
// (address, word) pairs, in this order, stand byte for byte in the firmware image, and no built file may hold them.
enum : u32 { DCPLB_SHARED = 0x9du };
struct Page { unsigned char top, psize, cprops; };
static const Page PAGE[PAGES] = {
    { 0x70, 1, 0 },                                     // SMC bank 0: 4 KiB, not cacheable
    { 0x40, 8, 1 },                                     // SPI2's memory-mapped window, first half: 64 MiB, cacheable write-back
    { 0x44, 8, 1 },                                     // and second half
    { 0x38, 1, 0 },                                     // the OTP: 4 KiB, not cacheable
};
static u32 page_addr(u32 i) { return (u32)PAGE[i].top << 24; }
static u32 page_stock(u32 i) { return (u32)PAGE[i].psize << 16 | (u32)PAGE[i].cprops << 12 | DCPLB_SHARED; }
// 1 changed, 2 already I/O device space, 3 not found, 4 an unexpected word: left alone, 5 found twice: left alone,
// 6 written but it reads back wrong
static const char* const SAYS[] = { "-", "changed", "already I/O device space", "NOT FOUND", "AN UNEXPECTED WORD: LEFT ALONE", "FOUND TWICE: LEFT ALONE", "WRITTEN, BUT IT READS BACK WRONG" };

static u32 settled_good;                                // the settle's count of pages in I/O device space, plus 1; 0 before it ran

extern "C" void op1f_device_cplb_settle() __attribute__((used));
extern "C" void op1f_device_cplb_settle() {
    static u32 done;
    if (done) return;
    done = 1;
    u32 r[33], job[8], k = 0, idx[PAGES], state[PAGES], before[PAGES];
    op1f_dcplb_read(r);
    for (u32 i = 0; i < PAGES; ++i) {
        u32 found = 0;
        idx[i] = 16; before[i] = 0; state[i] = 3;
        for (u32 j = 0; j < 16u; ++j)
            if (r[1 + j] == page_addr(i) && (r[17 + j] & 1u)) { if (!found) idx[i] = j; ++found; }
        if (!found) continue;
        before[i] = r[17 + idx[i]];
        if (found > 1u) state[i] = 5;
        else if (before[i] == page_stock(i)) { job[k] = DCPLB_DATA0 + 4u * idx[i]; job[4 + k] = (page_stock(i) & ~(u32)CPROPS_MASK) | CPROPS_IO; ++k; state[i] = 1; }
        else if (before[i] == ((page_stock(i) & ~(u32)CPROPS_MASK) | CPROPS_IO)) state[i] = 2;
        else state[i] = 4;
    }
    if (k) {
        for (u32 i = k; i < 4u; ++i) { job[i] = job[0]; job[4 + i] = job[4]; }
        op1f_dcplb_write(job);
    }
    op1f_dcplb_read(r);
    u32 good = 0;
    for (u32 i = 0; i < PAGES; ++i) {
        u32 after = idx[i] < 16u ? r[17 + idx[i]] : 0u;
        if (state[i] == 1u && after != ((page_stock(i) & ~(u32)CPROPS_MASK) | CPROPS_IO)) state[i] = 6;
        if (state[i] == 1u || state[i] == 2u) ++good;
        STOCK_LOG(state[i] <= 2u ? 3 : 1, LOG_FILE, 1, "cplb: the page %x (data CPLB %u): %x before, %x now: %s", page_addr(i), idx[i], before[i], after, SAYS[state[i] <= 6u ? state[i] : 0u]);
    }
    settled_good = good + 1;
    STOCK_LOG(good == (u32)PAGES ? 2 : 1, LOG_FILE, 2, "cplb: %u of %u device pages are I/O device space: a core load never reaches them speculatively (the freeze with the sound held)%s",
              good, (u32)PAGES, good == (u32)PAGES ? "" : "; THE OTHERS ARE AS THE FIRMWARE LEFT THEM");
}

// From op1f_cards_frame, every frame, with the base's own count of ms since its first frame: once, at 12 s, the pages
// read again and one line logged.
extern "C" void op1f_device_cplb_again(u32 ms) __attribute__((used));
extern "C" void op1f_device_cplb_again(u32 ms) {
    static u32 done;
    if (done || settled_good == 0 || ms < 12000u) return;
    done = 1;
    u32 r[33], now[PAGES], good = 0;
    op1f_dcplb_read(r);
    for (u32 i = 0; i < PAGES; ++i) {
        now[i] = 0;
        for (u32 j = 0; j < 16u; ++j)
            if (r[1 + j] == page_addr(i) && (r[17 + j] & 1u)) { now[i] = r[17 + j]; break; }
        if (now[i] == ((page_stock(i) & ~(u32)CPROPS_MASK) | CPROPS_IO)) ++good;
    }
    STOCK_LOG(good == (u32)PAGES ? 2 : 1, LOG_FILE, 3, "cplb: again, 12 s after the base's first frame: %u of %u device pages are I/O device space (%u at the first frame; the data words now %x %x %x %x)%s",
              good, (u32)PAGES, settled_good - 1u, now[0], now[1], now[2], now[3], good == (u32)PAGES ? "" : "; THE OTHERS ARE NOT: put back since, or never changed");
}

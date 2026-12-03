// The log's room: the base's and the packs' lines held while the firmware's log ring is nearly full, so that a start's
// first lines reach the log file (OS 1.7.3+0). A unit of its own.
//
// Why. The firmware keeps its log in a ring of 64 KiB in memory and writes the ring into logs/ from its background
// worker, the low-priority task that does its file jobs, only when that task wakes with no other job waiting. At a
// start its queue holds the loads of the eight drum kits and more work, so the first write of the ring comes about 10 s
// in. The ring has no overflow check: what is logged beyond 64 KiB before a write is lost in whole laps of 64 KiB, the
// oldest first, and the file goes on halfway through a line. With many packs a start logs more than that in its first
// 10 s (in the emulator with a unit's timing, 30 packs: 79,268 bytes before the first write at 10.33 s, of which the
// base's own lines 35 KB and the packs' 17 KB), and the file of the start begins 5-12 s in, without the loader's lines.
//
// Where it meets the firmware. The disk log's object: its file's handle at RING_OBJECT (-1 when no file is open), the
// ring after it, and the ring's read and write places, 16 bits each, at RING_OBJECT + 0x10004 and + 0x10008 (the ring's
// writer adds the bytes it wrote to the read place and reads only its low 16 bits; the logger adds each line to the
// write place the same way). So (write - read) & 0xffff is what is in the ring and not yet in the file. This unit only
// reads those three words. How that was found: the yaffs write's one caller in the logger's path (the file writer of
// the disk log) leads to the function that writes the ring out and to the object it takes; its other reads give the
// layout; a build of the emulator that printed every write into logs/ gave the first write's time and size (the size
// is the bytes logged since the file opened, mod 65,536). The formatter, 0x8c061118, is the logger's own: it is called
// by the logger as (buffer, size, format, arguments) and answers the length of the text.
//
//   op1f_log(level, file, line, format, ...)   the packs' log (level 1) and, through STOCK_LOG, the base's own lines.
//     The line is put together here with the logger's formatter into LINE_MOST bytes. When nothing is held and the
//     ring has room for it (what waits in the ring plus the line under ROOM), it goes to the firmware's logger at once,
//     as before. Else it is held in `held`, in order, with its level, file and number.
//   op1f_logroom_frame()   from op1f_on_frame (module/build_r2_measure.cpp), on the display thread: the held lines go
//     to the firmware's logger, the oldest first, as long as the ring has room for each, at most RELEASE_MOST a frame.
//     Once all are out, one line says how many were held, for how long, and how many could not be held.
//
// A line can be held from any thread that logs (the display thread, the key thread, and for the door's lines the main
// task and the Bluetooth MIDI link's thread); the place in `held` is taken with the interrupts masked (its ready word
// cleared), and the text copied there with the interrupts on; the ready word set last. Only the display thread gives
// lines out and makes `held` empty again, so a line being read is never written. When `held` has no room, the line goes to the firmware at once (counted
// as passed). When the object does not look like the disk log's (a handle other than -1 or a small number), or no file
// is open, nothing is held. A line held when the unit switches off before the ring had room is not written.
//
// Nothing is divided (the module links no runtime).

typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;

#ifndef OP1F_NAMED
#ifdef OP1F_HOST
#define OP1F_NAMED(x)
#else
#define OP1F_NAMED(x) asm(x)
#endif
#endif

typedef void (*LogFn)(int level, const char* file, int line, const char* format, ...);
typedef int (*FormatFn)(char* out, u32 size, const char* format, __builtin_va_list arguments);
#define STOCK_LOG ((LogFn)0x8c053a20u)                 // the firmware's logger: (level, file, line, format, ...)
#define STOCK_FORMAT ((FormatFn)0x8c061118u)           // the logger's formatter: (buffer, size, format, arguments) -> length
static const u32 RING_OBJECT = 0x84996f7cu;            // the disk log's object: handle, ring, read and write places

#define MASK_OFF(mask) asm volatile("cli %0;" : "=d"(mask) : : "memory")
#define MASK_ON(mask) asm volatile("sti %0;" : : "d"(mask) : "memory")

extern "C" unsigned op1f_ms() OP1F_NAMED("op1f_ms");

static const char LOG_FILE[] = "../src/main/op1f_logroom.cpp";

enum : u32 {
    RING = 65536,              // the firmware's ring
    ROOM = 40960,              // a line goes into the ring only while what waits there and the line stay under this
    LINE_MOST = 256,           // a line's text (the logger keeps 249 bytes with its own head)
    HELD_BYTES = 65536,        // the held lines: a head of 12 bytes each and the text, 4-aligned
    RELEASE_MOST = 16,         // lines given out in one frame at most
};

struct Held {                  // one held line, then its text and a zero
    const char* file;
    u16 line;
    u8 level;
    u8 length;                 // the text's bytes, without the zero
    volatile u32 ready;        // 0 from the moment the place is taken; 1 once the line is whole
};

static u32 held_words[HELD_BYTES / 4];
static volatile u32 held_end;          // the bytes of held_words taken (moved by any thread, under the mask)
static u32 held_out;                   // the bytes given out (the display thread's)
static volatile u32 held_lines, held_passed, held_first_ms;
static u32 held_total_lines, held_total_bytes;

// What waits in the ring, or RING when the object does not look like the disk log's or no file is open (hold nothing).
static u32 ring_waiting() {
    int handle = *(volatile const int*)RING_OBJECT;
    if (handle < 0 || handle > 255) return RING;
    u32 read = *(volatile const u16*)(RING_OBJECT + 0x10004u);
    u32 write = *(volatile const u16*)(RING_OBJECT + 0x10008u);
    return (write - read) & 0xffffu;
}

static int ring_takes(u32 bytes) {
    u32 waiting = ring_waiting();
    return waiting == RING || waiting + bytes < ROOM;
}

extern "C" void op1f_log(int level, const char* file, int line, const char* format, ...) OP1F_NAMED("op1f_log");
extern "C" void op1f_log(int level, const char* file, int line, const char* format, ...) {
    char text[LINE_MOST];
    __builtin_va_list arguments;
    __builtin_va_start(arguments, format);
    int length = STOCK_FORMAT(text, LINE_MOST, format, arguments);
    __builtin_va_end(arguments);
    if (length < 0) length = 0;
    if (length > (int)LINE_MOST - 1) length = LINE_MOST - 1;
    text[length] = 0;
    // the firmware's line: its head (some 30 bytes), the text and its end
    if (held_end == held_out && ring_takes((u32)length + 32u)) { STOCK_LOG(level, file, line, "%s", text); return; }
    u32 need = (sizeof(Held) + (u32)length + 1u + 3u) & ~3u, at, mask;
    MASK_OFF(mask);
    at = held_end;
    int room = at + need <= HELD_BYTES;
    if (room) {
        ((Held*)((u8*)held_words + at))->ready = 0;
        held_end = at + need;
        if (held_lines == 0) held_first_ms = op1f_ms();
        ++held_lines;
    } else ++held_passed;
    MASK_ON(mask);
    if (!room) { STOCK_LOG(level, file, line, "%s", text); return; }
    Held* h = (Held*)((u8*)held_words + at);
    char* t = (char*)(h + 1);
    for (int i = 0; i <= length; ++i) t[i] = text[i];
    h->file = file;
    h->line = (u16)line;
    h->level = (u8)level;
    h->length = (u8)length;
    asm volatile("" : : : "memory");
    h->ready = 1;               // last: a line not yet whole is not given out
}

extern "C" void op1f_logroom_frame() OP1F_NAMED("op1f_logroom_frame");
extern "C" void op1f_logroom_frame() {
    for (u32 n = 0; n < RELEASE_MOST && held_out != held_end; ++n) {
        Held* h = (Held*)((u8*)held_words + held_out);
        const char* t = (const char*)(h + 1);
        if (!h->ready) break;                             // still being written by another thread
        if (!ring_takes((u32)h->length + 32u)) break;
        STOCK_LOG(h->level, h->file, h->line, "%s", t);
        held_total_bytes += h->length;
        held_out += (sizeof(Held) + (u32)h->length + 1u + 3u) & ~3u;
    }
    if (held_out == 0 || held_out != held_end) return;
    u32 mask, lines, passed, from;
    MASK_OFF(mask);
    int empty = held_out == held_end;
    if (empty) {
        lines = held_lines; passed = held_passed; from = held_first_ms;
        held_end = 0; held_out = 0; held_lines = 0; held_passed = 0;
    }
    MASK_ON(mask);
    if (!empty) return;
    held_total_lines += lines;
    STOCK_LOG(3, LOG_FILE, 1, "log: %u line(s) of the base and the packs held from %u ms to %u ms of the base's clock while "
              "the firmware's log ring was nearly full (%u in all, %u bytes), %u passed at once", lines, from, op1f_ms(),
              held_total_lines, held_total_bytes, passed);
}

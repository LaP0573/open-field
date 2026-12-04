// Base 55: sound files, the load side (level 7, mark op1f_sounds_1). A pack asks for a sound file of one of its
// folders, user/pf/<place>/<name>.json, to be put on a synth or drum slot as the unit's own sound list puts a sound:
// the unit's own load job (the list's poster) reads it, puts it on the slot, loads its recording, and the base applies
// the slot on the key thread so that the engine and page follow on every slot, not only the one shown.
//
// Six places of the firmware (profiles/op1f-1.7.3.json, group base; the stubs in module/build_b55_sounds.s):
//   - the key loop, the last instruction before its call of the consumer of the jobs' apply flag when its queue of
//     events is empty (0x8c0b26f4, the load of the flag word's address): every wake of the key loop passes there
//     before it waits again. Ours calls the consumer, posts the queued loads, applies the slots the base listed in
//     the firmware's own bracket (the active instrument's current slot last) and asks for the screen when it applied
//     the shown slot; then the firmware's load, then its own call of the consumer (a second pass of it, as after
//     any key event: with no flag set it only redraws what it always redraws).
//   - the synth and drum jobs' calls of their apply flag (0x8d4ece6c, 0x8d4ec598): the slot of a job whose path
//     begins with user/pf/ goes into the base's list, then the firmware's flag as before.
//   - the synth and drum jobs' calls of their recording load (0x8d4ecf28, 0x8d4ec522): for a job whose path begins
//     with user/pf/ and ends with .json, the recording is <the same path>.raw; every other job loads as before.
//   - the synth and drum jobs' calls that copy the recording into the slot's own file, after its load (0x8d4ecdce,
//     0x8d4ec42c; the copy 0x8d4ea984 (destination, source) reads its source first): the source of a job of ours is
//     the recording it loaded, the same <path>.raw, so that the slot keeps it through a restart; every other job
//     copies from its own source as before.
//   - the entry of the knob words' read 0x8d514790 (slot), which every synth engine page asks on the display thread
//     for the slot's eight knob words scaled by the row of the slot's type: while the screen the GUI shows is the page
//     of another engine than the slot's type (an apply wrote the type, the screen request has not landed yet), the
//     read hands back its vector as it stands, unfilled, so that a page never draws another engine's words (the
//     sampler page stops the unit on them). It closes the firmware's own gap after a pick from the list too.
//
// The voices: the list's pick (0x8c0d5e78) puts the six synth voices to rest (0x8f009260) right after its post of a
// synth sound, on the key thread, and its apply comes later with no rest; the base does the same after it posts a
// synth sound onto the slot the synth's voices play.
//
// Threads: op1f_sound_load from any of a pack's callbacks that runs on a task (frame: the display thread; input: the
// key thread; changed); the queue's few stores are made with the interrupts masked (cli/sti, as the base's other
// units), so a call on one thread cannot meet one on another half done; the key thread alone takes from it. The
// jobs run on the background worker, one at a time: it alone counts a slot flagged, the key thread alone counts it
// applied, so neither count is written by two threads. The key loop is woken with the firmware's own give of its
// semaphore (0x8c0b2530), as the jobs wake it from the background worker.
//
// Compiled for the PC as it is, with OP1F_HOST defined, by a harness that defines the stand-ins below before it takes
// this file in (tools/tests/host/sound_files_test.cpp).

#include "build_r6e_card.h"

typedef unsigned int u32;
typedef unsigned char u8;
typedef decltype(sizeof(0)) usize;

// The firmware's std::string: 0x1c bytes; the characters inline at +4 while the capacity (+0x18) is under 16, else a
// pointer to them at +4; the size at +0x14 (read in the job's ctor 0x8d4e95f0, and at 0x8d4ece88 in the synth job).
struct FwString {
    u32 head;
    union { char inline_chars[16]; const char* pointer; } chars;
    u32 size, capacity;
};
static_assert(sizeof(FwString) == 0x1c || sizeof(void*) != 4, "the firmware's string");

typedef void (*PostFn)(u32 slot, const FwString* path);
typedef void (*StringCtorFn)(void* string, const char* text);
typedef void (*FreeFn)(void* pointer);
typedef int (*FileSizeFn)(const char* path);
typedef void (*VoidFn)();
typedef void (*SlotFn)(u32 slot);
typedef u32 (*SlotAnswerFn)(u32 slot);
typedef u32 (*TypeAnswerFn)(u32 type);
typedef void (*TwoFn)(u32 a, u32 b);
typedef void (*AddressFn)(u32 address);
typedef void (*DeltaFn)(int delta);

#ifdef OP1F_HOST
// The harness's: STOCK_LOG, STOCK_POST_SYNTH, STOCK_POST_DRUM, STOCK_STRING_CTOR, STOCK_FREE, STOCK_FILE_SIZE,
// STOCK_CONSUMER, STOCK_FLAG_SYNTH, STOCK_FLAG_DRUM, STOCK_WAKE, STOCK_SCREEN, the bracket's STOCK_APPLY_BEGIN,
// STOCK_APPLY_STATE, STOCK_APPLY_MODE, STOCK_SYNTH_VOICES, STOCK_SYNTH_RECORD_APPLY, STOCK_SYNTH_VOICES_MOVE,
// STOCK_SYNTH_VOICES_DONE, STOCK_DRUM_RECORD_APPLY, STOCK_DRUM_DONE, STOCK_APPLY_END, STOCK_VOICES_REST,
// STOCK_SCREEN_OF_TYPE, RD32, RD8, MASK_OFF, MASK_ON, BARRIER, op1f_path.
#else
extern "C" void op1f_log(int level, const char* file, int line, const char* format, ...) asm("op1f_log");
#define STOCK_LOG op1f_log
#define STOCK_POST_SYNTH ((PostFn)0x8d4eb200u)                 // the synth list's poster (slot, path): the job copies the path
#define STOCK_POST_DRUM ((PostFn)0x8d4eb0c8u)                  // the drum list's
#define STOCK_STRING_CTOR ((StringCtorFn)0x8c03e434u)          // a string made from a C text, as the loader makes one
#define STOCK_FREE ((FreeFn)0x8d4e63ccu)
#define STOCK_FILE_SIZE ((FileSizeFn)0x8c051f9cu)              // -1 when there is no file
#define STOCK_CONSUMER ((VoidFn)0x8c0b1ef8u)                   // the key loop's consumer of the jobs' apply flag
#define STOCK_FLAG_SYNTH ((SlotFn)0x8c0b1e4cu)                 // [0x8497c7ec] = slot, B[0x8400dbcc] = 1
#define STOCK_FLAG_DRUM ((SlotFn)0x8c0b1e30u)                  // [0x8497c7ec] = slot, B[0x8400dbcd] = 1
#define STOCK_WAKE ((VoidFn)0x8c0b2530u)                       // the give of the key loop's semaphore [0x8497c7e8]
#define STOCK_SCREEN ((VoidFn)0x8c0b2554u)                     // the key loop's screen request, after a key event
// The consumer's bracket of an apply (0x8c0b1fb4-0x8c0b2002 drum, 0x8c0b202c-0x8c0b20a6 synth).
#define STOCK_APPLY_BEGIN ((VoidFn)0x8d504148u)                // B[0x11902dfc] = 1
#define STOCK_APPLY_STATE ((TwoFn)0x8fca81f0u)                 // (0, 2)
#define STOCK_APPLY_MODE ((SlotFn)0x8fc97720u)                 // (1) before, (0) after
#define STOCK_SYNTH_VOICES ((SlotAnswerFn)0x8f0070a4u)         // (slot), before and after the record's apply
#define STOCK_SYNTH_RECORD_APPLY ((AddressFn)0x8d4f7334u)      // (0x080235dc + 0x34 slot)
#define STOCK_SYNTH_VOICES_MOVE ((DeltaFn)0x8f0090ccu)         // (after - before)
#define STOCK_SYNTH_VOICES_DONE ((VoidFn)0x8f008950u)
#define STOCK_DRUM_RECORD_APPLY ((AddressFn)0x8d4f5608u)       // (0x0802377c + 0x34 slot)
#define STOCK_DRUM_DONE ((VoidFn)0x8f0082dcu)
#define STOCK_APPLY_END ((VoidFn)0x8d504134u)                  // B[0x11902dfc] = 0
#define STOCK_VOICES_REST ((VoidFn)0x8f009260u)                // the six synth voices' envelopes to rest (the pick's)
#define STOCK_SCREEN_OF_TYPE ((TypeAnswerFn)0x8fc274acu)       // a synth type's engine page (the screen picker's map)
#define RD32(a) (*(volatile u32*)(a))
#define RD8(a) (*(volatile u8*)(a))
#define MASK_OFF(mask) asm volatile("cli %0;" : "=d"(mask) : : "memory")
#define MASK_ON(mask) asm volatile("sti %0;" : : "d"(mask) : "memory")
#define BARRIER() asm volatile("" : : : "memory")
#endif

static const char LOG_FILE[] = "op1f/build_b55_sounds.cpp";

static const u32 DISK_OPEN = 0x84d25bccu;              // not 0 while the disk mode is open
static const u32 FLAG_SYNTH = 0x8400dbccu, FLAG_DRUM = 0x8400dbcdu, FLAG_SLOT = 0x8497c7ecu;
static const u32 ACTIVE_A = 0x11902da4u, ACTIVE_B = 0x84d21088u;   // 0 synth, 1 drum: the consumer asks both
static const u32 LIVE_SYNTH = 0x84a01524u, LIVE_DRUM = 0x84a01528u;   // the slot the voices play (0x8d504238, 0x8d504224)
static const u32 SHOWN_SYNTH = 0x11904704u, SHOWN_DRUM = 0x11904708u;
static const u32 RECORDS_SYNTH = 0x080235dcu, RECORDS_DRUM = 0x0802377cu, RECORD_BYTES = 0x34u;
static const u32 JOB_PATH_ROOM = 0x20u, JOB_PATH_CHARS = 0xcu, JOB_PATH_SIZE = 0x1cu;   // the job's string at +8
// The knob words' read (0x8d514790) and the screen picker's map of a synth type to its page (0x8fc274ac).
static const u32 SCREEN_UP = 0x848d2540u;              // the screen the GUI shows (its own loop's checks read it)
static const u32 TYPES_SYNTH = 0x11904714u;            // a synth slot's engine type: the read scales by it, the apply writes it
static const u32 SCREEN_CASES = 0x848d2968u;           // the map's cases, one a type below 16
static const u32 NO_SCREEN = 0x8fc274c8u;              // the map's case of a type with no page (it logs, answers another screen)
static const u32 KNOBS_MADE = 0x84ab3d98u;             // not 0 once the read's static vector is made (its first call makes it)
static const u32 KNOBS = 0x849c14d0u;                  // the read's static vector, which it fills and hands back

enum { SYNTH = 0, DRUM = 1, SLOTS = 8, QUEUE = 16, PATH = 80, NAME_MOST = 34, LINES_SAID = 48, TYPES = 16 };

struct Request { u32 kind, slot; char path[PATH]; };

static struct {
    Request queue[QUEUE];
    volatile u32 in, out;                       // in: written with the interrupts masked; out: the key thread's
    volatile u32 flagged[2][SLOTS];             // the background worker's: a job of ours flagged the slot
    u32 applied[2][SLOTS];                      // the key thread's: the count of flags it has applied
    u32 lines;
    char raw[2][PATH];                          // the background worker's: the recording's path a job loads
    FwString raw_string[2];
    u32 screen_of[TYPES];                       // the display thread's: each type's engine page, 0 for none
    u32 screens_known;
    volatile u32 pages_kept;                    // the display thread's: reads handed back unfilled
    u32 pages_said;                             // the key thread's: of them, the count said on the log
    // The key thread's batch, said in one line: the loads posted and the jobs' flags applied since the last line, the
    // slots of each (a bit a slot, synth and drum), the screen requests made.
    u32 batch_open, batch_posted, batch_applied, batch_screens;
    u32 batch_posted_slots[2], batch_applied_slots[2];
} sounds;

extern "C" const unsigned op1f_sounds_1 = 1;

static int may_say() {
    if (sounds.lines >= (u32)LINES_SAID) return 0;
    ++sounds.lines;
    return 1;
}

// A sound's name: one to thirty-four plain characters (with .json the folders' thirty-nine), no slash, not beginning
// with a dot (module/build_r2_folders.cpp, file_name).
static int sound_name(const char* name) {
    if (name == 0 || name[0] == 0 || name[0] == '.') return 0;
    u32 n = 0;
    for (; name[n]; ++n) {
        if (n == (u32)NAME_MOST) return 0;
        if ((u8)name[n] < 0x20 || (u8)name[n] > 0x7e || name[n] == '/') return 0;
    }
    return 1;
}

extern "C" int op1f_sound_load(const Op1fCard* card, unsigned folder, const char* name, unsigned kind, unsigned slot) {
    if (kind != (unsigned)OP1F_KEEP_SYNTH && kind != (unsigned)OP1F_KEEP_DRUM) return OP1F_BAD_VALUE;
    if (slot >= (unsigned)SLOTS) return OP1F_BAD_VALUE;
    if (!sound_name(name)) return OP1F_BAD_NAME;
    char file[NAME_MOST + 6];
    u32 n = 0;
    for (; name[n]; ++n) file[n] = name[n];
    const char* json = ".json";
    for (u32 i = 0; i < 6u; ++i) file[n + i] = json[i];
    char path[PATH];
    int got = op1f_path(card, folder, file, path, (unsigned)PATH);
    if (got < 0) return got;                                     // OP1F_NO_FOLDER, OP1F_BAD_NAME
    if (RD32(DISK_OPEN)) return 0;
    if (STOCK_FILE_SIZE(path) < 0) return OP1F_NO_FILE;
    u32 mask;
    MASK_OFF(mask);
    u32 at = sounds.in;
    if (at - sounds.out >= (u32)QUEUE) {
        MASK_ON(mask);
        return 0;
    }
    Request* r = &sounds.queue[at & (u32)(QUEUE - 1)];
    r->kind = kind == (unsigned)OP1F_KEEP_DRUM ? (u32)DRUM : (u32)SYNTH;
    r->slot = slot;
    for (u32 i = 0; i <= (u32)got; ++i) r->path[i] = path[i];
    BARRIER();
    sounds.in = at + 1;
    MASK_ON(mask);
    STOCK_WAKE();
    return 1;
}

// The batch's slots in words: "synth 2 5, drum 1", or "none".
static const char* slots_text(char* out, const u32* slots) {
    u32 at = 0;
    for (u32 kind = 0; kind < 2u; ++kind) {
        if (!slots[kind]) continue;
        const char* word = kind == (u32)DRUM ? "drum" : "synth";
        if (at) { out[at++] = ','; out[at++] = ' '; }
        for (u32 i = 0; word[i]; ++i) out[at++] = word[i];
        for (u32 slot = 0; slot < (u32)SLOTS; ++slot)
            if (slots[kind] & (1u << slot)) { out[at++] = ' '; out[at++] = (char)('0' + slot); }
    }
    if (!at) { const char* none = "none"; for (; none[at]; ++at) out[at] = none[at]; }
    out[at] = 0;
    return out;
}

enum { SLOTS_TEXT = 48 };                       // "synth 0 1 2 3 4 5 6 7, drum 0 1 2 3 4 5 6 7" and its end

// The batch said in one line, and closed.
static void batch_say() {
    if (!sounds.batch_open) return;
    sounds.batch_open = 0;
    if (!may_say()) return;
    char posted[SLOTS_TEXT], applied[SLOTS_TEXT];
    STOCK_LOG(3, LOG_FILE, 1, "sounds: %u posted (%s), %u applied (%s), the screen asked: %u", sounds.batch_posted,
              slots_text(posted, sounds.batch_posted_slots), sounds.batch_applied, slots_text(applied, sounds.batch_applied_slots),
              sounds.batch_screens);
}

static void batch_begin() {
    if (sounds.batch_open) return;
    sounds.batch_open = 1;
    sounds.batch_posted = sounds.batch_applied = sounds.batch_screens = 0;
    sounds.batch_posted_slots[0] = sounds.batch_posted_slots[1] = 0;
    sounds.batch_applied_slots[0] = sounds.batch_applied_slots[1] = 0;
}

// A slot's flags applied: `jobs` jobs of ours, by the base or by the firmware's consumer.
static void batch_took(u32 kind, u32 slot, u32 jobs) {
    batch_begin();
    sounds.batch_applied += jobs;
    sounds.batch_applied_slots[kind] |= 1u << slot;
}

// The queued loads posted, oldest first, on the key thread; none while the disk mode is open (they wait). A batch
// holds sixteen posts at most: the seventeenth says it first, so that a job that never flags (a file it could not
// read) cannot hold the line back for good once more loads come.
static void post_queued() {
    while (sounds.out != sounds.in && !RD32(DISK_OPEN)) {
        if (sounds.batch_open && sounds.batch_posted >= (u32)QUEUE) batch_say();
        batch_begin();
        Request* r = &sounds.queue[sounds.out & (u32)(QUEUE - 1)];
        u32 text[7];
        for (u32 i = 0; i < 7u; ++i) text[i] = 0;
        STOCK_STRING_CTOR(text, r->path);
        if (r->kind == (u32)DRUM) STOCK_POST_DRUM(r->slot, (const FwString*)text);
        else STOCK_POST_SYNTH(r->slot, (const FwString*)text);
        if (text[6] >= 16u && text[1]) STOCK_FREE((void*)(usize)text[1]);   // the text was on the heap; the job keeps its copy
        if (r->kind == (u32)SYNTH && r->slot == RD32(LIVE_SYNTH)) STOCK_VOICES_REST();   // as the pick, after its post
        sounds.batch_posted = sounds.batch_posted + 1;
        sounds.batch_posted_slots[r->kind == (u32)DRUM ? DRUM : SYNTH] |= 1u << (r->slot & (u32)(SLOTS - 1));
        BARRIER();
        sounds.out = sounds.out + 1;
    }
}

// A job's path, the characters of its string at +8.
static const char* job_path(const void* job) {
    const u8* j = (const u8*)job;
    u32 room = *(const u32*)(j + JOB_PATH_ROOM);
    return room >= 16u ? *(const char* const*)(j + JOB_PATH_CHARS) : (const char*)(j + JOB_PATH_CHARS);
}

static int ours(const void* job) {
    if (job == 0) return 0;
    const char* p = job_path(job);
    const char* mine = "user/pf/";
    for (u32 i = 0; mine[i]; ++i)
        if (p == 0 || p[i] != mine[i]) return 0;
    return 1;
}

static void flagged(u32 kind, u32 slot, const void* job) {
    if (slot < (u32)SLOTS && ours(job)) {
        sounds.flagged[kind][slot] = sounds.flagged[kind][slot] + 1;   // before the firmware's flag: see the key turn
        BARRIER();
    }
}

// The jobs' flags (the background worker): the slot of a job of ours listed, then the firmware's flag as it was.
extern "C" void op1f_sounds_flag_synth(u32 slot, const void* job) OP1F_NAMED("op1f_sounds_flag_synth");
extern "C" void op1f_sounds_flag_synth(u32 slot, const void* job) {
    flagged(SYNTH, slot, job);
    STOCK_FLAG_SYNTH(slot);
}

extern "C" void op1f_sounds_flag_drum(u32 slot, const void* job) OP1F_NAMED("op1f_sounds_flag_drum");
extern "C" void op1f_sounds_flag_drum(u32 slot, const void* job) {
    flagged(DRUM, slot, job);
    STOCK_FLAG_DRUM(slot);
}

// The jobs' recording loads, and their copies of it into the slot's file after (the background worker): the path to
// load or copy from. For a job of ours whose path ends with .json, the same path ending with .raw, so that each sound
// file's recording sits beside it; else the job's own. The copy asks again after the load and gets the same text; it
// reads the string and never frees it.
static const FwString* raw_path(u32 kind, const void* job, const FwString* stock) {
    if (!ours(job)) return stock;
    const char* p = job_path(job);
    u32 n = 0;
    while (p[n] && n < (u32)PATH) ++n;
    if (n >= (u32)PATH || n < 6u || p[n - 5] != '.' || p[n - 4] != 'j' || p[n - 3] != 's' || p[n - 2] != 'o' || p[n - 1] != 'n') return stock;
    char* out = sounds.raw[kind];
    u32 at = 0;
    for (; at < n - 5; ++at) out[at] = p[at];
    const char* tail = ".raw";
    for (u32 i = 0; i < 5u; ++i) out[at + i] = tail[i];
    FwString* s = &sounds.raw_string[kind];
    s->head = 0;
    s->chars.pointer = out;                    // the pointer form, which a capacity of sixteen or more names
    s->size = at + 4;
    s->capacity = (u32)PATH - 1;               // the room of sounds.raw: a short path (user/pf/p/n.raw) read as a pointer too
    return s;
}

extern "C" const void* op1f_sounds_raw_synth(const void* job, const FwString* stock) OP1F_NAMED("op1f_sounds_raw_synth");
extern "C" const void* op1f_sounds_raw_synth(const void* job, const FwString* stock) { return raw_path(SYNTH, job, stock); }
extern "C" const void* op1f_sounds_raw_drum(const void* job, const FwString* stock) OP1F_NAMED("op1f_sounds_raw_drum");
extern "C" const void* op1f_sounds_raw_drum(const void* job, const FwString* stock) { return raw_path(DRUM, job, stock); }

// One slot applied as the consumer applies the slot of a flag (its bracket, read in 0x8c0b1ef8).
static void apply(u32 kind, u32 slot) {
    STOCK_APPLY_BEGIN();
    STOCK_APPLY_STATE(0, 2);
    STOCK_APPLY_MODE(1);
    if (kind == (u32)DRUM) {
        STOCK_DRUM_RECORD_APPLY(RECORDS_DRUM + RECORD_BYTES * slot);
        STOCK_DRUM_DONE();
    } else {
        u32 before = STOCK_SYNTH_VOICES(slot);
        STOCK_SYNTH_RECORD_APPLY(RECORDS_SYNTH + RECORD_BYTES * slot);
        u32 after = STOCK_SYNTH_VOICES(slot);
        STOCK_SYNTH_VOICES_MOVE((int)(after - before));
        STOCK_SYNTH_VOICES_DONE();
    }
    STOCK_APPLY_MODE(0);
    STOCK_APPLY_END();
}

// The key thread's turn, at every wake of the key loop before it waits again.
extern "C" void op1f_sounds_key_turn() OP1F_NAMED("op1f_sounds_key_turn");
extern "C" void op1f_sounds_key_turn() {
    // What the consumer is about to apply, read as it reads it: a flag set, the active instrument the flag's, and its
    // slot the one the voices play and the one shown. The counts are read after the flag: a job counts before it flags.
    u32 active_a = RD32(ACTIVE_A), active_b = RD32(ACTIVE_B);
    u32 word = RD32(FLAG_SLOT);
    int stock_kind = -1;
    if (RD8(FLAG_SYNTH) && active_a == 0u && active_b == 0u && RD32(LIVE_SYNTH) == word && RD32(SHOWN_SYNTH) == word) stock_kind = SYNTH;
    else if (RD8(FLAG_DRUM) && active_a == 1u && active_b == 1u && RD32(LIVE_DRUM) == word && RD32(SHOWN_DRUM) == word) stock_kind = DRUM;
    u32 seen = stock_kind >= 0 && word < (u32)SLOTS ? sounds.flagged[stock_kind][word] : 0;
    STOCK_CONSUMER();
    if (stock_kind >= 0 && word < (u32)SLOTS) {                // applied by the firmware this pass
        u32 jobs = seen - sounds.applied[stock_kind][word];
        sounds.applied[stock_kind][word] = seen;
        if (jobs) batch_took((u32)stock_kind, word, jobs);
    }

    post_queued();

    // The listed slots: the instrument not active first, then the active one; in each, its playing slot last.
    u32 active = active_a == 1u ? (u32)DRUM : (u32)SYNTH;
    u32 order[2] = { active == (u32)DRUM ? (u32)SYNTH : (u32)DRUM, active };
    int shown_applied = 0;
    for (u32 k = 0; k < 2u; ++k) {
        u32 kind = order[k];
        u32 live = RD32(kind == (u32)DRUM ? LIVE_DRUM : LIVE_SYNTH);
        u32 shown = RD32(kind == (u32)DRUM ? SHOWN_DRUM : SHOWN_SYNTH);
        for (u32 pass = 0; pass < 2u; ++pass) {
            for (u32 slot = 0; slot < (u32)SLOTS; ++slot) {
                if ((slot == live) != (pass == 1u)) continue;
                u32 now = sounds.flagged[kind][slot];
                if (now == sounds.applied[kind][slot]) continue;
                u32 jobs = now - sounds.applied[kind][slot];
                sounds.applied[kind][slot] = now;
                apply(kind, slot);
                batch_took(kind, slot, jobs);
                if (kind == active && slot == shown && active_a == active_b) shown_applied = 1;
            }
        }
    }
    if (shown_applied) {
        STOCK_SCREEN();
        sounds.batch_screens = sounds.batch_screens + 1;
    }
    // One line a batch: said once nothing it posted waits in the queue and every job it posted has been applied (a
    // slot flagged twice before a turn counts its two jobs, applied once).
    if (sounds.batch_open && sounds.out == sounds.in && sounds.batch_applied >= sounds.batch_posted) batch_say();
    u32 kept = sounds.pages_kept;
    if (kept != sounds.pages_said && may_say()) {
        STOCK_LOG(3, LOG_FILE, 3, "sounds: %u draw(s) of an engine page kept its knob words: the slot's engine is not the page's", kept - sounds.pages_said);
        sounds.pages_said = kept;
    }
}

// The knob words' read, at its entry (the display thread): the read's own vector, to be handed back as it stands,
// while the screen the GUI shows is the page of another engine than the slot's type; else 0, and the read fills it
// as before. Never before the read has made its vector, nor for a type with no page, nor for a screen that is no
// engine's page. The map of a type to its page is the firmware's own, asked once for the sixteen types it knows.
extern "C" u32 op1f_sounds_page_kept(u32 slot) OP1F_NAMED("op1f_sounds_page_kept");
extern "C" u32 op1f_sounds_page_kept(u32 slot) {
    if (slot >= (u32)SLOTS || !RD8(KNOBS_MADE)) return 0;
    if (!sounds.screens_known) {
        for (u32 t = 0; t < (u32)TYPES; ++t)
            sounds.screen_of[t] = RD32(SCREEN_CASES + 4u * t) == NO_SCREEN ? 0u : STOCK_SCREEN_OF_TYPE(t);
        sounds.screens_known = 1;
    }
    u32 type = RD32(TYPES_SYNTH + 4u * slot);
    u32 up = RD32(SCREEN_UP);
    if (type >= (u32)TYPES || sounds.screen_of[type] == 0u || sounds.screen_of[type] == up) return 0;
    for (u32 t = 0; t < (u32)TYPES; ++t)
        if (sounds.screen_of[t] != 0u && sounds.screen_of[t] == up) {
            sounds.pages_kept = sounds.pages_kept + 1;
            return KNOBS;
        }
    return 0;
}

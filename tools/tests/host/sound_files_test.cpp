// Host test of base 55's sound files, the load side (module/build_b55_sounds.cpp): the queue of op1f_sound_load, its
// posts on the key thread, the order of the applies, the recording's path of a job, and the guard of the knob words'
// read. Built for a 32-bit target (the firmware's string and a job's path hold four-byte pointers), once, and run once
// for every case: tools/tests/test_sounds.py, with emscripten and node,
//   em++ -std=c++17 -DOP1F_HOST -I module -I tools/tests/host tools/tests/host/sound_files_test.cpp -o <out>.js && node <out>.js
// or Visual Studio's compiler for x86. VERBOSE=1 prints the unit's lines.
//
// Each case is a named check: one line "check ok: <name>" or "check FAIL: <name>" at the end, the Python test holding
// every name. The firmware is modelled by what the unit reads and calls, each stand-in named by the address it stands
// for in the unit: the words and bytes it reads, a disk of file sizes, the list's posters, the jobs' apply flags and
// their consumer (it applies only the active instrument's slot that is both played and shown, then clears the flag),
// the bracket of an apply, the screen request, the voices' rest and the map of a synth type to its page (here a made
// up page per type, two types with none). No byte of the firmware is in this file.
#ifdef _MSC_VER
#define _CRT_SECURE_NO_WARNINGS
#define __attribute__(x)
#endif
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

// ---------------------------------------------------------------- the stand-ins the unit takes in

static std::map<unsigned, unsigned> words;          // the firmware's words the unit reads, by address
static std::map<unsigned, unsigned> bytes;          // its bytes
static unsigned rd32(unsigned a) { auto f = words.find(a); return f == words.end() ? 0u : f->second; }
static unsigned rd8(unsigned a) { auto f = bytes.find(a); return f == bytes.end() ? 0u : f->second; }

static std::vector<std::string> events;             // what the unit called, in order
static std::vector<std::string> lines;              // its log lines
static unsigned wakes, frees, rests, map_asked, map_asked_none;
static std::map<std::string, int> sizes;            // the disk: a file's size by path

static std::string format(const char* f, ...) {
    char text[512];
    va_list a;
    va_start(a, f);
    vsnprintf(text, sizeof text, f, a);
    va_end(a);
    return text;
}

static void stock_log(int level, const char* file, int line, const char* f, ...) {
    char text[1024];
    va_list a;
    va_start(a, f);
    vsnprintf(text, sizeof text, f, a);
    va_end(a);
    // the logger's prefix, as wide as it gets: "[  12345.678] I op1f/build_b55_sounds.cpp:3 "
    lines.push_back(format("[%10u.%03u] %c %s:%d ", 4294967u, 295u, level == 3 ? 'I' : 'E', file, line) + text);
    if (getenv("VERBOSE")) printf("    %s\n", lines.back().c_str());
}

static std::string string_text(const void* s) {
    const unsigned char* p = (const unsigned char*)s;
    unsigned capacity = *(const unsigned*)(p + 0x18);
    return capacity >= 16u ? std::string(*(const char* const*)(p + 4)) : std::string((const char*)(p + 4));
}

static void post_synth(unsigned slot, const void* path) { events.push_back(format("post synth %u %s", slot, string_text(path).c_str())); }
static void post_drum(unsigned slot, const void* path) { events.push_back(format("post drum %u %s", slot, string_text(path).c_str())); }

// The firmware's string from a C text: inline under sixteen characters, else on the heap.
static void string_ctor(void* s, const char* text) {
    unsigned char* p = (unsigned char*)s;
    size_t n = strlen(text);
    memset(p, 0, 0x1c);
    if (n < 16) {
        memcpy(p + 4, text, n + 1);
        *(unsigned*)(p + 0x18) = 15;
    } else {
        char* heap = (char*)malloc(n + 1);
        memcpy(heap, text, n + 1);
        *(char**)(p + 4) = heap;
        *(unsigned*)(p + 0x18) = (unsigned)n;
    }
    *(unsigned*)(p + 0x14) = (unsigned)n;
}
static void stock_free(void* p) { ++frees; free(p); }
static int file_size(const char* path) { auto f = sizes.find(path); return f == sizes.end() ? -1 : f->second; }

// The addresses the unit names, for the stand-ins below.
enum : unsigned {
    A_FLAG_SYNTH = 0x8400dbccu, A_FLAG_DRUM = 0x8400dbcdu, A_FLAG_SLOT = 0x8497c7ecu,
    A_ACTIVE_A = 0x11902da4u, A_ACTIVE_B = 0x84d21088u, A_LIVE_SYNTH = 0x84a01524u, A_LIVE_DRUM = 0x84a01528u,
    A_SHOWN_SYNTH = 0x11904704u, A_SHOWN_DRUM = 0x11904708u, A_DISK = 0x84d25bccu,
    A_SCREEN_UP = 0x848d2540u, A_TYPES = 0x11904714u, A_CASES = 0x848d2968u, A_NO_SCREEN = 0x8fc274c8u,
    A_MADE = 0x84ab3d98u, A_KNOBS = 0x849c14d0u,
    A_RECORDS_SYNTH = 0x080235dcu, A_RECORDS_DRUM = 0x0802377cu,
};

static void flag_synth(unsigned slot) { words[A_FLAG_SLOT] = slot; bytes[A_FLAG_SYNTH] = 1; }
static void flag_drum(unsigned slot) { words[A_FLAG_SLOT] = slot; bytes[A_FLAG_DRUM] = 1; }

// The consumer (0x8c0b1ef8) as the study read it: a flag set applies only the active instrument's slot that is both
// played and shown; the flags are cleared either way.
static void consumer() {
    unsigned slot = rd32(A_FLAG_SLOT), a = rd32(A_ACTIVE_A), b = rd32(A_ACTIVE_B);
    if (rd8(A_FLAG_SYNTH) && a == 0 && b == 0 && rd32(A_LIVE_SYNTH) == slot && rd32(A_SHOWN_SYNTH) == slot)
        events.push_back(format("stock applies synth %u", slot));
    if (rd8(A_FLAG_DRUM) && a == 1 && b == 1 && rd32(A_LIVE_DRUM) == slot && rd32(A_SHOWN_DRUM) == slot)
        events.push_back(format("stock applies drum %u", slot));
    bytes[A_FLAG_SYNTH] = 0;
    bytes[A_FLAG_DRUM] = 0;
}
static void wake() { ++wakes; }
static void screen() { events.push_back("screen"); }
static void apply_begin() { events.push_back("begin"); }
static void apply_state(unsigned a, unsigned b) { events.push_back(format("state %u %u", a, b)); }
static void apply_mode(unsigned m) { events.push_back(format("mode %u", m)); }
static unsigned voices_of[8];
static unsigned synth_voices(unsigned slot) { events.push_back(format("voices %u", slot)); return voices_of[slot & 7]; }
static void synth_record_apply(unsigned address) {
    unsigned slot = (address - A_RECORDS_SYNTH) / 0x34u;
    events.push_back(format("apply synth %u", slot));
    voices_of[slot & 7] += 2;                              // the engine applied plays two voices more
}
static void synth_voices_move(int d) { events.push_back(format("move %d", d)); }
static void synth_voices_done() { events.push_back("voices done"); }
static void drum_record_apply(unsigned address) { events.push_back(format("apply drum %u", (address - A_RECORDS_DRUM) / 0x34u)); }
static void drum_done() { events.push_back("drum done"); }
static void apply_end() { events.push_back("end"); }
static void voices_rest() { ++rests; events.push_back("rest"); }
static unsigned screen_of_type(unsigned type) {
    ++map_asked;
    if (type == 9 || type == 10 || type >= 16) { ++map_asked_none; return 86; }
    return 100 + type;                                    // a made-up page per type
}

#define STOCK_LOG stock_log
#define STOCK_POST_SYNTH post_synth
#define STOCK_POST_DRUM post_drum
#define STOCK_STRING_CTOR string_ctor
#define STOCK_FREE stock_free
#define STOCK_FILE_SIZE file_size
#define STOCK_CONSUMER consumer
#define STOCK_FLAG_SYNTH flag_synth
#define STOCK_FLAG_DRUM flag_drum
#define STOCK_WAKE wake
#define STOCK_SCREEN screen
#define STOCK_APPLY_BEGIN apply_begin
#define STOCK_APPLY_STATE apply_state
#define STOCK_APPLY_MODE apply_mode
#define STOCK_SYNTH_VOICES synth_voices
#define STOCK_SYNTH_RECORD_APPLY synth_record_apply
#define STOCK_SYNTH_VOICES_MOVE synth_voices_move
#define STOCK_SYNTH_VOICES_DONE synth_voices_done
#define STOCK_DRUM_RECORD_APPLY drum_record_apply
#define STOCK_DRUM_DONE drum_done
#define STOCK_APPLY_END apply_end
#define STOCK_VOICES_REST voices_rest
#define STOCK_SCREEN_OF_TYPE screen_of_type
// The save's (base 55): the disk as `sizes`, the calls as events; the slow clock in its ticks (41.9 ms each); the
// keeps unit's answer for the slot's document (below 0: the slots file gave none).
static unsigned cycles, slow, calling = 1, documents_made, documents_freed;
static int document_answer = 2;
static int json_write(const void* path, const void* document) {
    (void)document;
    sizes[string_text(path)] = 120;
    events.push_back(format("json write %s", string_text(path).c_str()));
    return 1;
}
static void json_destroy(void* value) { (void)value; ++documents_freed; }
static int file_rename(const char* from, const char* to) {
    auto f = sizes.find(from);
    if (f == sizes.end()) return 0;
    sizes[to] = f->second;
    sizes.erase(f);
    events.push_back(format("rename %s %s", from, to));
    return 1;
}
static int file_remove(const char* path) { events.push_back(format("remove %s", path)); return sizes.erase(path) ? 0 : -1; }
static int make_folders(const char* path) { (void)path; return 1; }
static void file_copy(const void* to, const void* from) {
    events.push_back(format("copy %s %s", string_text(from).c_str(), string_text(to).c_str()));
    auto f = sizes.find(string_text(from));
    if (f != sizes.end()) sizes[string_text(to)] = f->second;
    cycles += 4000;
}
#define STOCK_JSON_WRITE json_write
#define STOCK_JSON_DESTROY json_destroy
#define STOCK_RENAME file_rename
#define STOCK_FILE_REMOVE file_remove
#define STOCK_MAKE_FOLDERS make_folders
#define STOCK_FILE_COPY file_copy
#define CYCLES_NOW() (cycles)
#define SLOW_NOW() (slow)
#define RD32(a) rd32((unsigned)(a))
#define RD8(a) rd8((unsigned)(a))
#define MASK_OFF(mask) ((void)((mask) = 0))
#define MASK_ON(mask) ((void)(mask))
#define BARRIER() ((void)0)

#include "../../../module/build_b55_sounds.cpp"

// The base's op1f_path: folder 0 of a card is user/pf/tp/, every other one is no folder of the card's.
extern "C" int op1f_path(const Op1fCard* card, unsigned folder, const char* name, char* out, unsigned room) {
    (void)card;
    if (folder != 0) return OP1F_NO_FOLDER;
    std::string p = std::string("user/pf/tp/") + name;
    if (p.size() + 1 > room) return OP1F_TOO_LARGE;
    memcpy(out, p.c_str(), p.size() + 1);
    return (int)p.size();
}

// The base's cards and keeps units, for the save: the card's place 0, its frame function called while `calling` is 1.
extern "C" u32 op1f_cards_calling() { return calling; }
extern "C" int op1f_cards_slot(const Op1fCard* card) { (void)card; return 0; }
extern "C" int op1f_keeps_sound_document(u32 host, u32 slot, void* json) {
    (void)json;
    ++documents_made;
    events.push_back(format("document %u %u", host, slot));
    return document_answer;
}

// ---------------------------------------------------------------- the checks

struct Named { unsigned calls, fails; };
static std::vector<std::string> named_order;
static std::map<std::string, Named> named;
static const char* now_case = "";

static void check(const char* name, bool ok, const std::string& detail = std::string()) {
    if (!named.count(name)) named_order.push_back(name);
    Named& n = named[name];
    ++n.calls;
    if (ok) return;
    ++n.fails;
    printf("  FAIL in %s: %s%s%s\n", now_case, name, detail.empty() ? "" : ": ", detail.c_str());
}

static std::string joined(const std::vector<std::string>& v) {
    std::string out;
    for (const std::string& s : v) out += (out.empty() ? "" : " | ") + s;
    return out;
}

// The events that name an apply or a post, in order.
static std::vector<std::string> picked(const char* head) {
    std::vector<std::string> out;
    size_t n = strlen(head);
    for (const std::string& e : events)
        if (e.compare(0, n, head) == 0) out.push_back(e);
    return out;
}

static void fresh(const char* name) {
    now_case = name;
    memset(&sounds, 0, sizeof sounds);
    words.clear();
    bytes.clear();
    events.clear();
    lines.clear();
    sizes.clear();
    memset(voices_of, 0, sizeof voices_of);
    wakes = frees = rests = map_asked = map_asked_none = 0;
    slow = 1000;
    document_answer = 2;
    for (unsigned t = 0; t < 16; ++t) words[A_CASES + 4 * t] = t == 9 || t == 10 ? (unsigned)A_NO_SCREEN : 0x8fc27500u + 8 * t;
}

static const Op1fCard* const CARD = nullptr;

// A job of the list as the unit reads it: its path's string at +8 (the characters at +0xc, the room at +0x20).
struct Job { unsigned char b[0x40]; std::string heap; };
static void job_make(Job& j, const std::string& path) {
    memset(j.b, 0, sizeof j.b);
    j.heap = path;
    if (path.size() < 16) {
        memcpy(j.b + 0xc, path.c_str(), path.size() + 1);
        *(unsigned*)(j.b + 0x20) = 15;
    } else {
        *(const char**)(j.b + 0xc) = j.heap.c_str();
        *(unsigned*)(j.b + 0x20) = (unsigned)path.size();
    }
}

static void set_active(unsigned drum) { words[A_ACTIVE_A] = drum; words[A_ACTIVE_B] = drum; }

// ---------------------------------------------------------------- the queue

static void queue_cases() {
    fresh("queue");
    sizes["user/pf/tp/pad.json"] = 900;
    sizes["user/pf/tp/kit.json"] = 900;
    int got = op1f_sound_load(CARD, 0, "pad", OP1F_KEEP_SYNTH, 3);
    check("queue: a request answers 1 and wakes the key loop", got == 1 && wakes == 1, format("%d, %u wakes", got, wakes));
    check("queue: nothing posted before the key turn", picked("post").empty(), joined(events));
    unsigned held = 1;
    for (unsigned i = 0; i < 15; ++i) held += op1f_sound_load(CARD, 0, "pad", OP1F_KEEP_SYNTH, i & 7) == 1;
    int seventeenth = op1f_sound_load(CARD, 0, "pad", OP1F_KEEP_SYNTH, 1);
    check("queue: sixteen held, the seventeenth answers 0", held == 16 && seventeenth == 0, format("%u held, %d", held, seventeenth));
    op1f_sounds_key_turn();
    check("queue: the sixteen posted at the key turn, each text freed once", picked("post").size() == 16 && frees == 16,
          format("%zu posts, %u frees", picked("post").size(), frees));
    check("queue: room again once posted", op1f_sound_load(CARD, 0, "pad", OP1F_KEEP_SYNTH, 1) == 1);

    fresh("queue refusals");
    sizes["user/pf/tp/pad.json"] = 900;
    std::string long_name(35, 'a'), longest(34, 'a');
    sizes["user/pf/tp/" + longest + ".json"] = 1;
    bool names = op1f_sound_load(CARD, 0, "", OP1F_KEEP_SYNTH, 0) < 0 && op1f_sound_load(CARD, 0, ".pad", OP1F_KEEP_SYNTH, 0) < 0
        && op1f_sound_load(CARD, 0, "a/b", OP1F_KEEP_SYNTH, 0) < 0 && op1f_sound_load(CARD, 0, "p\x01", OP1F_KEEP_SYNTH, 0) < 0
        && op1f_sound_load(CARD, 0, long_name.c_str(), OP1F_KEEP_SYNTH, 0) < 0 && op1f_sound_load(CARD, 0, nullptr, OP1F_KEEP_SYNTH, 0) < 0;
    check("queue: a bad name refused below 0, thirty-four characters taken",
          names && op1f_sound_load(CARD, 0, longest.c_str(), OP1F_KEEP_SYNTH, 0) == 1);
    check("queue: a bad slot refused below 0", op1f_sound_load(CARD, 0, "pad", OP1F_KEEP_SYNTH, 8) < 0);
    check("queue: a bad kind refused below 0", op1f_sound_load(CARD, 0, "pad", 0, 0) < 0 && op1f_sound_load(CARD, 0, "pad", OP1F_KEEP_TAPE, 0) < 0
          && op1f_sound_load(CARD, 0, "pad", OP1F_KEEP_SYNTH | OP1F_KEEP_DRUM, 0) < 0);
    check("queue: a missing file refused below 0", op1f_sound_load(CARD, 0, "none", OP1F_KEEP_SYNTH, 0) == OP1F_NO_FILE);
    check("queue: a folder not the card's refused below 0", op1f_sound_load(CARD, 4, "pad", OP1F_KEEP_SYNTH, 0) == OP1F_NO_FOLDER);
    unsigned before = sounds.in;
    words[A_DISK] = 1;
    int open = op1f_sound_load(CARD, 0, "pad", OP1F_KEEP_SYNTH, 0);
    check("queue: the disk mode open answers 0, nothing queued", open == 0 && sounds.in == before, format("%d", open));

    fresh("queue posts");
    sizes["user/pf/tp/pad.json"] = 900;
    sizes["user/pf/tp/kit.json"] = 900;
    set_active(0);
    words[A_LIVE_SYNTH] = 2;
    op1f_sound_load(CARD, 0, "pad", OP1F_KEEP_SYNTH, 5);
    op1f_sound_load(CARD, 0, "kit", OP1F_KEEP_DRUM, 1);
    op1f_sound_load(CARD, 0, "pad", OP1F_KEEP_SYNTH, 2);
    words[A_DISK] = 1;
    op1f_sounds_key_turn();
    check("queue: none posted while the disk mode is open", picked("post").empty(), joined(events));
    words[A_DISK] = 0;
    op1f_sounds_key_turn();
    std::vector<std::string> want = { "post synth 5 user/pf/tp/pad.json", "post drum 1 user/pf/tp/kit.json", "post synth 2 user/pf/tp/pad.json" };
    check("queue: posted oldest first, each to its kind's poster with the folder's path", picked("post") == want, joined(picked("post")));
    check("voices: put to rest after a synth post onto the slot the voices play, after no other post",
          rests == 1 && events.size() >= 4 && events[2] == "post synth 2 user/pf/tp/pad.json" && events[3] == "rest", joined(events));
    events.clear();
    op1f_sounds_key_turn();
    check("queue: nothing posted twice", picked("post").empty(), joined(events));
}

// ---------------------------------------------------------------- the applies

static void listed(unsigned kind, unsigned slot, const char* path) {
    Job j;
    job_make(j, path);
    if (kind == DRUM) op1f_sounds_flag_drum(slot, j.b);
    else op1f_sounds_flag_synth(slot, j.b);
}

static void apply_cases() {
    fresh("flags");
    listed(SYNTH, 4, "user/pf/tp/pad.json");
    check("apply: a job of ours lists its slot, the firmware's flag set as before",
          sounds.flagged[SYNTH][4] == 1 && rd8(A_FLAG_SYNTH) == 1 && rd32(A_FLAG_SLOT) == 4);
    listed(DRUM, 6, "user/drum/kit.json");
    listed(SYNTH, 1, "user/synth/x.json");
    check("apply: a job not of ours lists nothing, the firmware's flag set as before",
          sounds.flagged[DRUM][6] == 0 && sounds.flagged[SYNTH][1] == 0 && rd8(A_FLAG_DRUM) == 1 && rd32(A_FLAG_SLOT) == 1);

    fresh("bracket");
    set_active(0);
    words[A_LIVE_SYNTH] = 7;
    words[A_SHOWN_SYNTH] = 7;
    listed(SYNTH, 3, "user/pf/tp/pad.json");
    bytes[A_FLAG_SYNTH] = 0;                                  // the firmware's consumer has had its turn
    listed(DRUM, 2, "user/pf/tp/kit.json");
    bytes[A_FLAG_DRUM] = 0;
    events.clear();
    op1f_sounds_key_turn();
    std::vector<std::string> want = { "begin", "state 0 2", "mode 1", "apply drum 2", "drum done", "mode 0", "end",
                                      "begin", "state 0 2", "mode 1", "voices 3", "apply synth 3", "voices 3", "move 2", "voices done", "mode 0", "end" };
    check("apply: each listed slot applied in the firmware's bracket", events == want, joined(events));
    events.clear();
    op1f_sounds_key_turn();
    check("apply: nothing applied again at the next turn", picked("apply").empty() && picked("begin").empty(), joined(events));

    fresh("order synth active");
    set_active(0);
    words[A_LIVE_SYNTH] = 2;
    words[A_SHOWN_SYNTH] = 6;
    words[A_LIVE_DRUM] = 3;
    words[A_SHOWN_DRUM] = 3;
    listed(SYNTH, 2, "user/pf/tp/a.json");
    listed(SYNTH, 5, "user/pf/tp/b.json");
    listed(DRUM, 3, "user/pf/tp/c.json");
    listed(DRUM, 1, "user/pf/tp/d.json");
    events.clear();
    op1f_sounds_key_turn();
    want = { "apply drum 1", "apply drum 3", "apply synth 5", "apply synth 2" };
    check("apply: the instrument not active first, the active one's playing slot last", picked("apply") == want, joined(picked("apply")));
    check("apply: the screen asked only when the active instrument's shown slot is applied", picked("screen").empty(), joined(events));

    fresh("order drum active");
    set_active(1);
    words[A_LIVE_SYNTH] = 2;
    words[A_LIVE_DRUM] = 0;
    words[A_SHOWN_DRUM] = 4;
    listed(DRUM, 0, "user/pf/tp/a.json");
    listed(DRUM, 4, "user/pf/tp/b.json");
    listed(SYNTH, 2, "user/pf/tp/c.json");
    events.clear();
    op1f_sounds_key_turn();
    want = { "apply synth 2", "apply drum 4", "apply drum 0" };
    check("apply: with the drum active, the synth first and the drum's playing slot last", picked("apply") == want, joined(picked("apply")));
    check("apply: the screen asked once, after the applies, when the shown slot was applied",
          !events.empty() && events.back() == "screen" && picked("screen").size() == 1, joined(events));

    fresh("stock's own");
    set_active(0);
    words[A_LIVE_SYNTH] = 3;
    words[A_SHOWN_SYNTH] = 3;
    listed(SYNTH, 3, "user/pf/tp/pad.json");                 // flag still set: the consumer applies it this pass
    events.clear();
    op1f_sounds_key_turn();
    check("apply: a slot the firmware's consumer applied this pass is skipped",
          picked("stock applies") == std::vector<std::string>{ "stock applies synth 3" } && picked("apply").empty(), joined(events));
    check("apply: the screen left to the firmware when its consumer applied the shown slot", picked("screen").empty(), joined(events));
    listed(SYNTH, 3, "user/pf/tp/pad.json");
    bytes[A_FLAG_SYNTH] = 0;                                  // the next flag lost to another's: the base applies it
    events.clear();
    op1f_sounds_key_turn();
    check("apply: a slot whose flag the consumer lost applied by the base, the screen asked",
          picked("apply") == std::vector<std::string>{ "apply synth 3" } && picked("screen").size() == 1, joined(events));

    fresh("twice");
    set_active(0);
    words[A_LIVE_SYNTH] = 0;
    listed(SYNTH, 6, "user/pf/tp/a.json");
    listed(SYNTH, 6, "user/pf/tp/b.json");
    bytes[A_FLAG_SYNTH] = 0;
    events.clear();
    op1f_sounds_key_turn();
    check("apply: a slot flagged twice before the turn applied once", picked("apply") == std::vector<std::string>{ "apply synth 6" }, joined(events));
    check("apply: its line said", lines.size() == 1 && lines.back().find("sounds: 0 posted (none), 2 applied (synth 6), the screen asked: 0") != std::string::npos,
          joined(lines));
}

// ---------------------------------------------------------------- the batch's line

static void batch_cases() {
    fresh("batch");
    sizes["user/pf/tp/pad.json"] = 900;
    sizes["user/pf/tp/kit.json"] = 900;
    set_active(0);
    words[A_LIVE_SYNTH] = 2;
    words[A_SHOWN_SYNTH] = 2;
    op1f_sound_load(CARD, 0, "pad", OP1F_KEEP_SYNTH, 5);
    op1f_sound_load(CARD, 0, "kit", OP1F_KEEP_DRUM, 1);
    op1f_sounds_key_turn();
    op1f_sound_load(CARD, 0, "pad", OP1F_KEEP_SYNTH, 2);          // a load queued after the first posts joins them
    op1f_sounds_key_turn();
    listed(SYNTH, 5, "user/pf/tp/pad.json");                       // the jobs end one at a time, a turn after each
    op1f_sounds_key_turn();
    listed(DRUM, 1, "user/pf/tp/kit.json");
    op1f_sounds_key_turn();
    check("line: no line while a batch waits on its jobs", lines.empty(), joined(lines));
    listed(SYNTH, 2, "user/pf/tp/pad.json");                       // the shown slot: the firmware's consumer applies it
    op1f_sounds_key_turn();
    op1f_sounds_key_turn();
    check("line: one line a batch, its posts and applies with their slots, the firmware's apply counted",
          lines.size() == 1 && lines[0].find("sounds: 3 posted (synth 2 5, drum 1), 3 applied (synth 2 5, drum 1), the screen asked: 0") != std::string::npos
          && picked("stock applies") == std::vector<std::string>{ "stock applies synth 2" }, joined(lines));

    lines.clear();
    set_active(1);
    words[A_LIVE_DRUM] = 0;
    words[A_SHOWN_DRUM] = 4;
    op1f_sound_load(CARD, 0, "kit", OP1F_KEEP_DRUM, 4);
    op1f_sounds_key_turn();
    listed(DRUM, 4, "user/pf/tp/kit.json");
    op1f_sounds_key_turn();
    check("line: the screen requests of a batch counted", lines.size() == 1
          && lines[0].find("sounds: 1 posted (drum 4), 1 applied (drum 4), the screen asked: 1") != std::string::npos, joined(lines));

    fresh("batch held");
    sizes["user/pf/tp/pad.json"] = 900;
    for (unsigned i = 0; i < 16; ++i) op1f_sound_load(CARD, 0, "pad", OP1F_KEEP_SYNTH, i & 7);
    op1f_sounds_key_turn();                                         // sixteen jobs that never flag (files they could not read)
    op1f_sounds_key_turn();
    bool held = lines.empty();
    op1f_sound_load(CARD, 0, "pad", OP1F_KEEP_SYNTH, 3);
    op1f_sounds_key_turn();
    check("line: a batch whose jobs never ended said as it stands at the seventeenth post", held && lines.size() == 1
          && lines[0].find("sounds: 16 posted (synth 0 1 2 3 4 5 6 7), 0 applied (none), the screen asked: 0") != std::string::npos, joined(lines));
    listed(SYNTH, 3, "user/pf/tp/pad.json");
    bytes[A_FLAG_SYNTH] = 0;
    op1f_sounds_key_turn();
    check("line: the next batch its own line", lines.size() == 2 && lines[1].find("sounds: 1 posted (synth 3), 1 applied (synth 3)") != std::string::npos,
          joined(lines));
}

// ---------------------------------------------------------------- the recording's path

static void raw_cases() {
    fresh("recording");
    unsigned char stock[0x1c] = { 0 };
    Job j;
    job_make(j, "user/pf/tp/a long pad name.json");
    const void* got = op1f_sounds_raw_synth(j.b, (const FwString*)stock);
    check("recording: a job of ours loads <name>.raw beside its file",
          got != stock && string_text(got) == "user/pf/tp/a long pad name.raw" && *(const unsigned*)((const unsigned char*)got + 0x14) == 30,
          got == stock ? std::string("stock's") : string_text(got));
    job_make(j, "user/pf/tp/kit.json");
    got = op1f_sounds_raw_drum(j.b, (const FwString*)stock);
    check("recording: the drum job's too", got != stock && string_text(got) == "user/pf/tp/kit.raw", got == stock ? std::string("stock's") : string_text(got));
    job_make(j, "user/pf/a.json");                                    // under sixteen: the job's string holds it inline
    got = op1f_sounds_raw_synth(j.b, (const FwString*)stock);
    check("recording: a path held inline read as one", got != stock && string_text(got) == "user/pf/a.raw", got == stock ? std::string("stock's") : string_text(got));
    job_make(j, "user/synth/pad/x.json");
    check("recording: stock's path for a job not of ours", op1f_sounds_raw_synth(j.b, (const FwString*)stock) == (const void*)stock);
    job_make(j, "user/drum/kit.json");
    check("recording: stock's path for a drum job not of ours", op1f_sounds_raw_drum(j.b, (const FwString*)stock) == (const void*)stock);
    job_make(j, "user/pf/tp/pad.aif");
    check("recording: stock's path for a job of ours not ending in .json", op1f_sounds_raw_synth(j.b, (const FwString*)stock) == (const void*)stock);
    check("recording: stock's path with no job", op1f_sounds_raw_synth(nullptr, (const FwString*)stock) == (const void*)stock);

    // The copy into the slot's own file, after the load (module/build_b55_sounds.s, CS and CD): the stubs hand the
    // job and the copy's own source string, which still holds the path the job made, to the same functions.
    fresh("copy");
    unsigned char source[0x1c] = { 0 };
    string_ctor(source, "user/synth/tp/a long pad name.aif");
    job_make(j, "user/pf/tp/a long pad name.json");
    const void* loaded = op1f_sounds_raw_synth(j.b, (const FwString*)stock);
    std::string loaded_text = string_text(loaded);
    got = op1f_sounds_raw_synth(j.b, (const FwString*)source);
    check("copy: a job the base posted copies from the recording it loaded, <name>.raw beside its file",
          got != source && string_text(got) == "user/pf/tp/a long pad name.raw" && loaded_text == string_text(got),
          got == source ? std::string("stock's") : string_text(got));
    job_make(j, "user/pf/tp/kit.json");
    got = op1f_sounds_raw_drum(j.b, (const FwString*)source);
    check("copy: the drum job's too", got != source && string_text(got) == "user/pf/tp/kit.raw", got == source ? std::string("stock's") : string_text(got));
    job_make(j, "user/synth/pad/x.json");
    bool synth_stock = op1f_sounds_raw_synth(j.b, (const FwString*)source) == (const void*)source;
    job_make(j, "user/drum/kit.json");
    check("copy: stock's source for every job the base did not post", synth_stock
          && op1f_sounds_raw_drum(j.b, (const FwString*)source) == (const void*)source
          && op1f_sounds_raw_drum(nullptr, (const FwString*)source) == (const void*)source);
    job_make(j, "user/pf/a.json");                                    // a short one: the copy reads +4 by the room at +0x18
    got = op1f_sounds_raw_drum(j.b, (const FwString*)source);
    unsigned room = got == source ? 0u : *(const unsigned*)((const unsigned char*)got + 0x18);
    check("copy: a short path's source read as a pointer by its room", got != source && room >= 16u && string_text(got) == "user/pf/a.raw",
          format("room %u", room));
    free(*(char**)(source + 4));
}

// ---------------------------------------------------------------- the save

static void save_cases() {
    fresh("save");
    calling = 1;
    documents_made = documents_freed = 0;
    sizes["user/audio/synth/synth_3.raw"] = 5000;
    int a = op1f_sound_save(CARD, 0, "pad", OP1F_KEEP_SYNTH, 3, 0);
    check("save: written, answers 1", a == 1, format("%d", a));
    check("save: the json through the temporary file renamed over the pack's",
          sizes.count("user/pf/tp/pad.json") && !sizes.count("tmp/op1f_sound.json") && documents_made == 1 && documents_freed == 1, joined(events));
    check("save: the recording copied whole through its temporary file", sizes["user/pf/tp/pad.raw"] == 5000 && !sizes.count("tmp/op1f_sound.raw"), joined(events));
    events.clear();
    a = op1f_sound_save(CARD, 0, "pad", OP1F_KEEP_SYNTH, 3, OP1F_SOUND_KEEP_RECORDING);
    check("keep: a recording the save wrote is not copied again with the flag", a == 1 && picked("copy").empty(), joined(events));
    sizes["user/audio/synth/synth_3.raw"] = 5002;
    events.clear();
    op1f_sound_save(CARD, 0, "pad", OP1F_KEEP_SYNTH, 3, OP1F_SOUND_KEEP_RECORDING);
    check("keep: another size copies again", picked("copy").size() == 1, joined(events));
    events.clear();
    bytes[0x08023214u + 0xeu + 3u] = 1;
    op1f_sounds_frame();
    check("keep: the recording byte seen set at a frame forgets", !sounds.known[0][3].valid);
    check("not now: the slot's recording byte set answers 0", op1f_sound_save(CARD, 0, "pad", OP1F_KEEP_SYNTH, 3, 0) == 0);
    bytes[0x08023214u + 0xeu + 3u] = 0;
    // A job the base posted: its copy place remembers the pack's file; its flag keeps it; another job's flag forgets.
    Job j;
    job_make(j, "user/pf/tp/pad.json");
    *(unsigned*)(j.b + 4) = 3;
    unsigned char source[0x1c] = { 0 };
    sizes["user/pf/tp/pad.raw"] = 5002;
    op1f_sounds_copy_synth(j.b, (const FwString*)source);
    op1f_sounds_flag_synth(3, j.b);
    check("keep: a job the base posted remembers the file it copied from", sounds.known[0][3].valid && sounds.known[0][3].size == 5002);
    Job other;
    job_make(other, "user/synth/x/y.json");
    op1f_sounds_flag_synth(3, other.b);
    check("keep: any other job on the slot forgets", !sounds.known[0][3].valid);
    // Refusals and not now.
    calling = 0;
    check("refused: not from the pack's frame function", op1f_sound_save(CARD, 0, "pad", OP1F_KEEP_SYNTH, 3, 0) == OP1F_NOT_NOW);
    calling = 1;
    check("refused: a bad name, slot, kind or folder", op1f_sound_save(CARD, 0, "", OP1F_KEEP_SYNTH, 3, 0) == OP1F_BAD_NAME
          && op1f_sound_save(CARD, 0, "pad", OP1F_KEEP_SYNTH, 8, 0) == OP1F_BAD_VALUE && op1f_sound_save(CARD, 0, "pad", 4, 3, 0) == OP1F_BAD_VALUE
          && op1f_sound_save(CARD, 1, "pad", OP1F_KEEP_SYNTH, 3, 0) == OP1F_NO_FOLDER);
    words[A_DISK] = 1;
    check("not now: the disk mode open", op1f_sound_save(CARD, 0, "pad", OP1F_KEEP_SYNTH, 3, 0) == 0);
    words[A_DISK] = 0;
    bytes[0x08022ffcu] = 1;
    check("not now: the list job running", op1f_sound_save(CARD, 0, "pad", OP1F_KEEP_DRUM, 3, 0) == 0);
    bytes[0x08022ffcu] = 0;
    sizes["user/pf/tp/kit.json"] = 10;
    op1f_sound_load(CARD, 0, "kit", OP1F_KEEP_DRUM, 2);
    check("not now: a load of that slot queued", op1f_sound_save(CARD, 0, "kit", OP1F_KEEP_DRUM, 2, 0) == 0);
    op1f_sounds_key_turn();
    check("not now: a load of that slot posted and not applied", op1f_sound_save(CARD, 0, "kit", OP1F_KEEP_DRUM, 2, 0) == 0);
    slow += LOST_TICKS;
    check("save: a post never flagged holds the slot no longer than three seconds", op1f_sound_save(CARD, 0, "kit", OP1F_KEEP_DRUM, 2, 0) == 1);
    // No recording: a stale one of an earlier save removed.
    sizes["user/pf/tp/kit.raw"] = 77;
    op1f_sound_save(CARD, 0, "kit", OP1F_KEEP_DRUM, 2, 0);
    check("save: a stale recording removed when the slot has none", !sizes.count("user/pf/tp/kit.raw"), joined(events));

    // The slots file gave no sound: not now, before anything is written.
    fresh("save document");
    sizes["user/audio/synth/synth_3.raw"] = 5000;
    document_answer = -1;
    a = op1f_sound_save(CARD, 0, "pad", OP1F_KEEP_SYNTH, 3, 0);
    check("not now: the slots file gave no sound, nothing written", a == 0 && picked("copy").empty() && picked("rename").empty()
          && picked("json").empty() && !sizes.count("user/pf/tp/pad.raw"), format("%d: ", a) + joined(events));
    op1f_sound_save(CARD, 0, "pad", OP1F_KEEP_SYNTH, 3, 0);
    check("not now: the slots file's line said once", lines.size() == 1 && lines[0].find("gave no sound for synth 3") != std::string::npos, joined(lines));
    document_answer = 2;
    events.clear();
    a = op1f_sound_save(CARD, 0, "pad", OP1F_KEEP_SYNTH, 3, 0);
    check("save: the document taken before the recording is copied", a == 1 && !events.empty() && events[0] == "document 0 3", joined(events));

    // A write of the slot's element into the slots file running or waiting on the background worker: not now.
    fresh("save slot write");
    const unsigned JOB = 0x0a000100u, OTHER = 0x0a000200u;
    words[JOB] = 0x8401e940u; bytes[JOB + 4] = 0; words[JOB + 8] = 3;
    words[OTHER] = 0x8401e940u; bytes[OTHER + 4] = 1; words[OTHER + 8] = 3;
    words[0x08022788u] = JOB;
    check("not now: a write of the slot's element running", op1f_sound_save(CARD, 0, "pad", OP1F_KEEP_SYNTH, 3, 0) == 0);
    words[0x08022788u] = 0;
    words[0x08023000u + 4 * 126] = OTHER;                              // the ring from 126 round to 1
    words[0x08023000u + 4 * 127] = 0x0a000300u;
    words[0x08023000u + 4 * 0] = JOB;
    words[0x08023200u] = 126;
    words[0x08023204u] = 1;
    check("not now: a write of the slot's element waiting in the worker's ring", op1f_sound_save(CARD, 0, "pad", OP1F_KEEP_SYNTH, 3, 0) == 0);
    words[0x08023204u] = 0;                                            // the slot's job past the next free: not waiting
    check("save: a write of another slot's or kind's element holds nothing", op1f_sound_save(CARD, 0, "pad", OP1F_KEEP_SYNTH, 3, 0) == 1);

    // The busy byte: held while a job runs, taken as left over after three seconds set with no job running.
    fresh("save busy");
    bytes[0x08022ffcu] = 1;
    words[0x08022788u] = 0x0a000400u;
    op1f_sounds_frame();
    slow += LOST_TICKS + 10;
    op1f_sounds_frame();
    check("busy: the busy byte with a job running holds the save past three seconds", op1f_sound_save(CARD, 0, "pad", OP1F_KEEP_SYNTH, 3, 0) == 0);
    words[0x08022788u] = 0;
    op1f_sounds_frame();
    slow += LOST_TICKS - 1;
    op1f_sounds_frame();
    bool held = op1f_sound_save(CARD, 0, "pad", OP1F_KEEP_SYNTH, 3, 0) == 0;
    slow += 1;
    op1f_sounds_frame();
    a = op1f_sound_save(CARD, 0, "pad", OP1F_KEEP_SYNTH, 3, 0);
    op1f_sound_save(CARD, 0, "pad", OP1F_KEEP_SYNTH, 3, 0);
    size_t said = 0;
    for (const std::string& l : lines) said += l.find("busy byte stood set 3 s with no job running") != std::string::npos;
    check("busy: set three seconds with no job running taken as left over, said once", held && a == 1 && said == 1, format("%d %d %zu ", held, a, said) + joined(lines));
    bytes[0x08022ffcu] = 0;
    op1f_sounds_frame();
    bytes[0x08022ffcu] = 1;
    op1f_sounds_frame();
    check("busy: set again, held again", op1f_sound_save(CARD, 0, "pad", OP1F_KEEP_SYNTH, 3, 0) == 0);
}

// ---------------------------------------------------------------- a post whose job never flagged

static void stopped_cases() {
    fresh("stopped");
    sizes["user/pf/tp/kit.json"] = 10;
    sizes["user/pf/tp/pad.json"] = 10;
    set_active(0);
    op1f_sound_load(CARD, 0, "kit", OP1F_KEEP_DRUM, 3);
    op1f_sound_load(CARD, 0, "pad", OP1F_KEEP_SYNTH, 5);
    op1f_sounds_key_turn();                                          // both posted
    listed(SYNTH, 5, "user/pf/tp/pad.json");                         // the synth's job flags; the drum's was stopped
    bytes[A_FLAG_SYNTH] = 0;
    op1f_sounds_key_turn();
    op1f_sounds_frame();
    slow += LOST_TICKS;
    words[0x08022788u] = 0x0a000500u;                                // a job of the unit's own runs
    op1f_sounds_frame();
    op1f_sounds_key_turn();
    check("stopped: none given up while the worker runs a job", lines.empty() && sounds.gone[DRUM][3] == 0, joined(lines));
    words[0x08022788u] = 0;
    unsigned woke = wakes;
    op1f_sounds_frame();
    slow += IDLE_TICKS;
    op1f_sounds_frame();
    op1f_sounds_frame();
    check("stopped: the frame wakes the key loop once for a stall", wakes == woke + 1, format("%u", wakes - woke));
    op1f_sounds_key_turn();
    check("stopped: a post never flagged given up once nothing moved three seconds with the worker idle, said in the batch's line",
          lines.size() == 1 && lines[0].find("sounds: 2 posted (synth 5, drum 3), 1 applied (synth 5), 1 stopped (drum 3), the screen asked: 0") != std::string::npos,
          joined(lines));
    op1f_sounds_key_turn();
    check("stopped: given up once", lines.size() == 1 && sounds.gone[DRUM][3] == 1, joined(lines));
    sizes["user/audio/drum/drum_3.raw"] = 0;
    check("stopped: a post given up holds no save", op1f_sound_save(CARD, 0, "kit", OP1F_KEEP_DRUM, 3, 0) == 1, joined(events));
    listed(DRUM, 3, "user/pf/tp/kit.json");                          // its flag after all
    bytes[A_FLAG_DRUM] = 0;
    op1f_sounds_key_turn();
    check("stopped: a flag after the give-up applied, the count mended", sounds.gone[DRUM][3] == 0 && picked("apply drum").size() == 1, joined(events));

    fresh("stopped quiet");
    sizes["user/pf/tp/kit.json"] = 10;
    op1f_sound_load(CARD, 0, "kit", OP1F_KEEP_DRUM, 3);
    op1f_sounds_key_turn();
    op1f_sounds_frame();
    slow += LOST_TICKS - 1;
    op1f_sounds_frame();
    op1f_sounds_key_turn();
    check("stopped: none given up before three seconds", lines.empty() && sounds.gone[DRUM][3] == 0, joined(lines));
}

// ---------------------------------------------------------------- the guard of the knob words' read

static void guard_cases() {
    fresh("guard");
    bytes[A_MADE] = 1;
    words[A_TYPES + 4 * 3] = 7;
    words[A_SCREEN_UP] = 107;                                         // the page of type 7
    check("guard: the read fills as before when the page up is the slot's engine's", op1f_sounds_page_kept(3) == 0);
    check("guard: the map asked once for each type with a page, never for one without", map_asked == 14 && map_asked_none == 0,
          format("%u asked, %u without", map_asked, map_asked_none));
    words[A_TYPES + 4 * 3] = 2;                                       // an apply wrote another engine's type
    check("guard: the vector handed back as it stands while the page up is another engine's", op1f_sounds_page_kept(3) == A_KNOBS);
    check("guard: the map not asked again", map_asked == 14, format("%u", map_asked));
    words[A_SCREEN_UP] = 102;                                         // the screen request landed
    check("guard: the read fills again once the page up is the slot's engine's", op1f_sounds_page_kept(3) == 0);
    words[A_SCREEN_UP] = 77;                                          // a screen that is no engine's page
    check("guard: the read fills as before under a screen that is no engine's page", op1f_sounds_page_kept(3) == 0);
    words[A_SCREEN_UP] = 0;
    check("guard: the read fills as before under screen 0", op1f_sounds_page_kept(3) == 0);
    words[A_SCREEN_UP] = 107;
    words[A_TYPES + 4 * 3] = 9;                                       // a type with no page
    bool none = op1f_sounds_page_kept(3) == 0;
    words[A_TYPES + 4 * 3] = 40;                                      // a type the map does not know
    check("guard: the read fills as before for a type with no page or unknown", none && op1f_sounds_page_kept(3) == 0 && map_asked_none == 0);
    words[A_TYPES + 4 * 3] = 2;
    check("guard: the read fills as before for a slot past the eighth", op1f_sounds_page_kept(8) == 0 && op1f_sounds_page_kept(0xffffffffu) == 0);
    bytes[A_MADE] = 0;
    check("guard: the read fills as before until it has made its vector", op1f_sounds_page_kept(3) == 0);
    bytes[A_MADE] = 1;
    unsigned kept = sounds.pages_kept;
    op1f_sounds_page_kept(3);
    op1f_sounds_page_kept(3);
    lines.clear();
    op1f_sounds_key_turn();
    op1f_sounds_key_turn();
    check("guard: the draws it kept said once on the key thread's log", lines.size() == 1 && kept == 1
          && lines[0].find("sounds: 3 draw(s) of an engine page kept its knob words") != std::string::npos, joined(lines));
}

// ---------------------------------------------------------------- the line

static void line_cases() {
    fresh("line");
    size_t widest = 0;
    set_active(0);
    for (unsigned i = 0; i < 16; ++i) {
        std::string name(34, (char)('a' + i));
        sizes["user/pf/tp/" + name + ".json"] = 1;
        op1f_sound_load(CARD, 0, name.c_str(), i < 8 ? OP1F_KEEP_SYNTH : OP1F_KEEP_DRUM, i & 7);   // every slot of both
    }
    for (unsigned k = 0; k < 2; ++k)
        for (unsigned s = 0; s < 8; ++s) listed(k, s, "user/pf/tp/x.json");
    bytes[A_FLAG_SYNTH] = bytes[A_FLAG_DRUM] = 0;
    bytes[A_MADE] = 1;
    words[A_TYPES] = 2;
    words[A_SCREEN_UP] = 107;
    for (unsigned i = 0; i < 1000; ++i) op1f_sounds_page_kept(0);
    op1f_sounds_key_turn();
    // The widest a batch's line can be: every slot posted, applied and stopped, two-digit counts.
    sounds.batch_open = 1;
    sounds.batch_posted = sounds.batch_applied = sounds.batch_stopped = sounds.batch_screens = 16;
    for (unsigned k = 0; k < 2; ++k) sounds.batch_posted_slots[k] = sounds.batch_applied_slots[k] = sounds.batch_stopped_slots[k] = 0xff;
    batch_say();
    for (const std::string& l : lines) widest = l.size() > widest ? l.size() : widest;
    check("line: the widest under 260 with the logger's prefix", widest > 0 && widest < 260, format("%zu", widest));
    for (unsigned i = 0; i < 100; ++i) {
        sounds.pages_kept = sounds.pages_kept + 1;
        op1f_sounds_key_turn();
    }
    check("line: no more than forty-eight lines said a start", lines.size() == 48, format("%zu", lines.size()));
}

int main() {
    queue_cases();
    apply_cases();
    batch_cases();
    raw_cases();
    save_cases();
    stopped_cases();
    guard_cases();
    line_cases();
    unsigned failed = 0;
    for (const std::string& name : named_order) {
        const Named& n = named[name];
        printf("check %s: %s\n", n.fails ? "FAIL" : "ok", name.c_str());
        failed += n.fails ? 1 : 0;
    }
    if (failed) {
        printf("sound files host test: %u check(s) failed\n", failed);
        return 1;
    }
    printf("sound files host test: ok\n");
    return 0;
}

// Base 55: a sound file of a pack's folder (a job the base posted, its path beginning with user/pf/) keeps its own
// original_folder. The list job sets the member to the last folder of the path it read, after its read and before its
// put (the job's order, read in 0x8d4ecb04 and 0x8d4ec194); the text the file holds is taken at the read (L1, L3:
// list_folder_take) and put back right before the put (L2, L4: list_folder_put). A file with none, a member that is
// not a text, a text of 64 characters or more, a read that failed or a path not of a pack's folder keeps the job's.
// The background worker's alone.
//
// Base 58: a set (a list of sounds, shaped as the unit's own slots file) read by a job of a pack's folder: its element
// [the job's slot] is the document the job goes on with (list_set_take); the slot and the binding of the job for its
// recording are the sounds unit's (op1f_sounds_set_read, module/build_b55_sounds.cpp).
//
// Taken in by module/build_r6b_keeps.cpp (the list jobs' read and put) and by the PC's test of the sound files
// (tools/tests/host/sound_files_test.cpp), each defining before it: u32, kind_of(value), KIND_NULL, KIND_LIST,
// KIND_OBJECT, KIND_STRING and STOCK_JSON_HAS, STOCK_JSON_MEMBER, STOCK_JSON_CSTRING, STOCK_JSON_PLACE, STOCK_JSON_TEXT,
// STOCK_JSON_ASSIGN, STOCK_JSON_DESTROY, STOCK_JSON_MAKE, STOCK_JSON_SIZE, STOCK_JSON_ELEMENT (a value of the firmware's
// JSON library is 12 bytes, 16 kept for it here).
#ifndef OP1F_BUILD_B55_FOLDER_H
#define OP1F_BUILD_B55_FOLDER_H

enum { FOLDER_HOSTS = 2, FOLDER_TEXT = 64 };

extern "C" int op1f_sounds_set_read(u32 host, const char* path, int set) OP1F_NAMED("op1f_sounds_set_read");

// At a list job's read (host 0 the synth's, 1 the drum's), right after the plain reader: a file of a pack's folder read
// whole that is a list is a set. Its element [slot], the slot of the job the sounds unit finds running, becomes the
// document; answers `ok`. A set whose job or element is not found (no such slot, not an object) leaves a null document
// and answers 0, as a read that failed, so the job puts nothing on the slot. Any other read is left as it is; every read
// tells the sounds unit, which unbinds the job before.
static int list_set_take(u32 host, const char* path, int ok, void* json) {
    int set = host < (u32)FOLDER_HOSTS && ok && json != 0 && kind_of(json) == (u32)KIND_LIST && path != 0;
    const char* mine = "user/pf/";
    for (u32 i = 0; set && mine[i]; ++i)
        if (path[i] != mine[i]) set = 0;
    int slot = op1f_sounds_set_read(host, path, set);
    if (!set) return ok;
    const void* element = slot >= 0 && STOCK_JSON_SIZE(json) > (u32)slot ? STOCK_JSON_ELEMENT(json, (u32)slot) : 0;
    int found = element != 0 && kind_of(element) == (u32)KIND_OBJECT;
    u32 one[4];
    STOCK_JSON_MAKE(one, KIND_NULL);
    if (found) STOCK_JSON_ASSIGN(one, element);
    STOCK_JSON_ASSIGN(json, one);                                // the element (a copy: the list it was in goes), or null
    STOCK_JSON_DESTROY(one);
    return found ? ok : 0;
}
static char list_folder[FOLDER_HOSTS][FOLDER_TEXT];
static u32 list_folder_has[FOLDER_HOSTS];

// At a list job's read (host 0 the synth's, 1 the drum's): the file's own text kept when the path is a pack's folder's.
static void list_folder_take(u32 host, const char* path, int ok, const void* json) {
    if (host >= (u32)FOLDER_HOSTS) return;
    list_folder_has[host] = 0;
    const char* mine = "user/pf/";
    for (u32 i = 0; mine[i]; ++i)
        if (path == 0 || path[i] != mine[i]) return;
    if (!ok || json == 0 || kind_of(json) != (u32)KIND_OBJECT || !STOCK_JSON_HAS(json, "original_folder")) return;
    const void* v = STOCK_JSON_MEMBER(json, "original_folder");
    if (v == 0 || kind_of(v) != (u32)KIND_STRING) return;
    const char* t = STOCK_JSON_CSTRING(v);
    if (t == 0) return;
    u32 n = 0;
    while (t[n] && n < (u32)FOLDER_TEXT - 1u) { list_folder[host][n] = t[n]; ++n; }
    if (t[n]) return;                                                               // longer than the room: the job's stays
    list_folder[host][n] = 0;
    list_folder_has[host] = 1;
}

// At the same job's put, before the firmware's put: the kept text assigned again to the document's member; then
// nothing is kept, so that a put with no read of ours before it assigns nothing.
static void list_folder_put(u32 host, void* json) {
    if (host >= (u32)FOLDER_HOSTS) return;
    if (list_folder_has[host] && json != 0 && kind_of(json) == (u32)KIND_OBJECT) {
        void* place = STOCK_JSON_PLACE(json, "original_folder");
        if (place) {
            u32 text[4];
            STOCK_JSON_TEXT(text, list_folder[host]);
            STOCK_JSON_ASSIGN(place, text);
            STOCK_JSON_DESTROY(text);
        }
    }
    list_folder_has[host] = 0;
}

#endif

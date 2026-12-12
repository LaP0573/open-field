// Base 74: a sound copied onto the unit's disk keeps the members of the base and of packs. When the unit takes in a
// synth sound or a drum kit put on its disk over the disk mode or MTP (an .aif file), it hands the sound's document to
// its check (0x8d4f89cc: the document, then 0 for a synth sound or 1 for a drum kit), which answers 0 when it takes the
// sound and then leaves the document holding only the members the unit's own files use. So op1f_engine, op1f_effect,
// op1f_lfo, op1f_more and every value a pack keeps with the sound were lost on the way in (open-field issue 186). The
// import's two calls of the check (one in the synth sound's import, one in the drum kit's) become calls of
// op1f_keeps_import_check: for a document that is an object, a whole copy of it is made, the firmware's check is called
// with the three words as they came, and only when it answers 0 and the document is still an object, every member at
// the top of the copy that the document no longer has and whose name is not one of the unit's own files'
// (name_of_the_unit) is put back, its value as it came; the copy is destroyed and the check's answer goes back
// unchanged. Anything that is not an object goes to the check alone. No list of names is asked: a member of a pack
// that is away is kept as one of a pack that runs. Nothing of the keeps unit's state is touched but two counters, said
// in one line by its frame (import_frame).
//
// And the walk of an object's members that from_value (module/build_r6b_keeps.cpp) makes, the one walk both use.
//
// Taken in by module/build_r6b_keeps.cpp and by the PC's test of it (tools/tests/host/import_keep_test.cpp), each
// defining or declaring before it: u32, u8, kind_of(value), KIND_NULL, KIND_OBJECT, name_of_the_unit(name), LOG_FILE,
// op1f_log, OP1F_NAMED and STOCK_JSON_HAS, STOCK_JSON_PLACE, STOCK_JSON_ASSIGN, STOCK_JSON_MAKE, STOCK_JSON_DESTROY and
// STOCK_SOUND_CHECK (a value of the firmware's JSON library is 12 bytes, 16 kept for it here). Built for a 32-bit target
// only: the walk reads the library's pointers as words.
#ifndef OP1F_BUILD_B74_IMPORT_H
#define OP1F_BUILD_B74_IMPORT_H

// The walk of an object's members, as the library lays them out: the object's word -> its tree; the tree's head at +4;
// a node's left +0, parent +4, right +8, its name's characters at +0xc, its value at +0x14, its "is the head" byte at
// +0x21. A walk takes at most MEMBERS_MOST steps: a tree that does not end is never made by the library.
enum { TREE_HEAD = 4, NODE_LEFT = 0, NODE_PARENT = 4, NODE_RIGHT = 8, NODE_NAME = 0xc, NODE_VALUE = 0x14, NODE_IS_HEAD = 0x21,
       MEMBERS_MOST = 0x10000, IMPORT_LINE = 18 };

// The head of an object's tree, 0 when it has none.
static u32 members_head(const void* object) {
    u32 tree = *(const volatile u32*)object;
    return tree ? *(const volatile u32*)(tree + (u32)TREE_HEAD) : 0u;
}

// The node of the first member in the order of the names; the head itself when there is none.
static u32 members_first(u32 head) {
    return *(const volatile u32*)(head + (u32)NODE_LEFT);
}

// The node after `node` in the order of the names; the head after the last.
static u32 members_next(u32 node) {
    u32 right = *(const volatile u32*)(node + (u32)NODE_RIGHT);
    if (*(const volatile u8*)(right + (u32)NODE_IS_HEAD) == 0) {                    // down the right, then all the way left
        node = right;
        for (;;) {
            u32 left = *(const volatile u32*)(node + (u32)NODE_LEFT);
            if (*(const volatile u8*)(left + (u32)NODE_IS_HEAD) != 0) return node;
            node = left;
        }
    }
    u32 parent = *(const volatile u32*)(node + (u32)NODE_PARENT);                   // up while the node is its parent's right
    while (*(const volatile u8*)(parent + (u32)NODE_IS_HEAD) == 0 && *(const volatile u32*)(parent + (u32)NODE_RIGHT) == node) {
        node = parent;
        parent = *(const volatile u32*)(node + (u32)NODE_PARENT);
    }
    return parent;
}

static const char* member_name(u32 node) {
    return *(const char* const volatile*)(node + (u32)NODE_NAME);
}

static const void* member_value(u32 node) {
    return (const void*)(node + (u32)NODE_VALUE);
}

// The sounds the check took (its answer 0, the document an object after it), and the members put back in them. Moved
// by the thread that takes the file in, plain words, `kept` before `taken`; read by the display thread, `taken` first.
static volatile u32 import_taken, import_kept;
static u32 import_taken_said, import_kept_said;                                     // the display thread's

extern "C" int op1f_keeps_import_check(void* json, int kind, int word) OP1F_NAMED("op1f_keeps_import_check");
extern "C" int op1f_keeps_import_check(void* json, int kind, int word) {
    if (json == 0 || kind_of(json) != (u32)KIND_OBJECT) return STOCK_SOUND_CHECK(json, kind, word);
    u32 copy[4];
    STOCK_JSON_MAKE(copy, KIND_NULL);
    STOCK_JSON_ASSIGN(copy, json);                                                  // the document whole, as it came
    int answer = STOCK_SOUND_CHECK(json, kind, word);
    if (answer == 0 && kind_of(json) == (u32)KIND_OBJECT) {
        u32 kept = 0;
        u32 head = members_head(copy);
        if (head) {
            u32 steps = 0;
            for (u32 node = members_first(head); node != head && ++steps <= (u32)MEMBERS_MOST; node = members_next(node)) {
                const char* name = member_name(node);
                if (name == 0 || name_of_the_unit(name) || STOCK_JSON_HAS(json, name)) continue;
                void* place = STOCK_JSON_PLACE(json, name);
                if (place == 0) continue;
                STOCK_JSON_ASSIGN(place, member_value(node));
                ++kept;
            }
        }
        import_kept += kept;
        import_taken += 1u;
    }
    STOCK_JSON_DESTROY(copy);
    return answer;
}

// From the keeps unit's frame (the display thread): one line when sounds were taken in since the last.
static void import_frame() {
    u32 taken = import_taken;
    if (taken == import_taken_said) return;
    u32 kept = import_kept;
    op1f_log(3, LOG_FILE, IMPORT_LINE, "keeps: %u sound(s) taken in kept %u member(s) the unit's check leaves out", taken - import_taken_said,
             kept - import_kept_said);
    import_taken_said = taken;
    import_kept_said = kept;
}

#endif

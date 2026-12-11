// Host test of base 74 (module/build_b74_import.h): a sound copied onto the unit's disk keeps the members of the base
// and of packs through the check the unit's import makes. op1f_keeps_import_check is called as the import calls the
// firmware's check, with a document laid out as the firmware's JSON library lays out an object (its word -> a tree
// whose head is at +4; a node's left +0, parent +4, right +8, its name at +0xc, its value of 12 bytes at +0x14, its
// "is the head" byte at +0x21), and a stand-in check that, when it takes the sound, rebuilds the document from the
// names it knows (STOCK_NAMES), may change one, and may refuse. Each value of the stand-in library is a deep copy, so a
// member put back that pointed into the copy, or a copy left alive, shows. Built for a 32-bit target (the walk reads
// the library's pointers as words), once for every case:
//   em++ -std=c++17 -DOP1F_HOST -I module tools/tests/host/import_keep_test.cpp -o <out>.js && node <out>.js
// or Visual Studio's compiler for x86. tools/tests/test_import_keep.py runs it and holds every check's name.
// VERBOSE=1 prints the unit's lines. No byte of the firmware is in this file.
#ifdef _MSC_VER
#define _CRT_SECURE_NO_WARNINGS
#endif
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

typedef unsigned int u32;
typedef unsigned char u8;
static_assert(sizeof(void*) == 4, "built for a 32-bit target: the walk reads the library's pointers as words");

#define OP1F_NAMED(name)
static const char LOG_FILE[] = "../src/main/op1f_keeps.cpp";

static std::vector<std::string> lines;              // the unit's log lines, "<level> <line>: <text>"
static void op1f_log(int level, const char* file, int line, const char* format, ...) {
    (void)file;
    char text[512];
    va_list a;
    va_start(a, format);
    vsnprintf(text, sizeof text, format, a);
    va_end(a);
    char head[32];
    snprintf(head, sizeof head, "%d %d: ", level, line);
    lines.push_back(std::string(head) + text);
    if (getenv("VERBOSE")) printf("    %s\n", lines.back().c_str());
}

// ---------------------------------------------------------------- the library's stand-in

// A value: 12 bytes the library's, 16 kept by a caller; its word at +0 (an object's tree, a list's elements, a text's
// characters, a number), its kind byte at +4.
enum { KIND_NULL = 0, KIND_INT = 1, KIND_STRING = 4, KIND_BOOL = 5, KIND_LIST = 6, KIND_OBJECT = 7, VALUE = 12, NODE_BYTES = 0x24 };
static u32 kind_of(const void* value) { return ((const u8*)value)[4]; }
static u32& word_of(void* value) { return *(u32*)value; }

static std::map<u32, std::map<std::string, u32>> trees;    // a tree's address -> its members' nodes by name
static std::map<u32, std::vector<u32>> lists;              // a list's elements (each a 16-byte value of its own)
static long live_nodes, live_trees, live_texts, live_lists;
static unsigned lib_calls;                                  // the library's calls made by the unit

static u32 tree_head(u32 tree) { return ((u32*)tree)[1]; }
static u8* node_at(u32 node) { return (u8*)node; }

// The tree laid out again, balanced, from its members in the order of their names: the nodes stay where they are, as
// the library's do; the head's left is the first, its right the last, its parent the root.
static u32 link(const std::vector<u32>& v, int lo, int hi, u32 parent, u32 head) {
    if (lo > hi) return head;
    int mid = (lo + hi) / 2;
    u32 n = v[mid];
    ((u32*)n)[1] = parent;
    ((u32*)n)[0] = link(v, lo, mid - 1, n, head);
    ((u32*)n)[2] = link(v, mid + 1, hi, n, head);
    return n;
}
static void relink(u32 tree) {
    u32 head = tree_head(tree);
    std::vector<u32> v;
    for (const auto& m : trees[tree]) v.push_back(m.second);
    u32 root = link(v, 0, (int)v.size() - 1, head, head);
    ((u32*)head)[1] = v.empty() ? head : root;
    ((u32*)head)[0] = v.empty() ? head : v.front();
    ((u32*)head)[2] = v.empty() ? head : v.back();
}

static u32 new_node(const char* name, bool head) {
    u8* n = (u8*)calloc(1, NODE_BYTES);
    if (name) {
        char* s = (char*)malloc(strlen(name) + 1);
        strcpy(s, name);
        *(char**)(n + 0xc) = s;
    }
    n[0x21] = head ? 1 : 0;
    ++live_nodes;
    return (u32)(size_t)n;
}
static void free_node(u32 node) {
    u8* n = node_at(node);
    free(*(char**)(n + 0xc));
    memset(n, 0xdd, NODE_BYTES);                            // a member still pointing here reads nonsense
    free(n);
    --live_nodes;
}

static void value_make(void* v, int kind) {
    memset(v, 0, VALUE);
    ((u8*)v)[4] = (u8)kind;
    if (kind == KIND_OBJECT) {
        u32* tree = (u32*)calloc(2, sizeof(u32));
        tree[1] = new_node(nullptr, true);
        word_of(v) = (u32)(size_t)tree;
        trees[word_of(v)];
        relink(word_of(v));
        ++live_trees;
    } else if (kind == KIND_LIST) {
        u32* list = (u32*)calloc(1, sizeof(u32));
        word_of(v) = (u32)(size_t)list;
        lists[word_of(v)];
        ++live_lists;
    }
}
static void value_destroy(void* v) {
    u32 kind = kind_of(v);
    if (kind == KIND_OBJECT) {
        u32 tree = word_of(v);
        for (const auto& m : trees[tree]) {
            value_destroy(node_at(m.second) + 0x14);
            free_node(m.second);
        }
        free_node(tree_head(tree));
        trees.erase(tree);
        free((void*)(size_t)tree);
        --live_trees;
    } else if (kind == KIND_LIST) {
        u32 list = word_of(v);
        for (u32 e : lists[list]) {
            value_destroy((void*)(size_t)e);
            free((void*)(size_t)e);
        }
        lists.erase(list);
        free((void*)(size_t)list);
        --live_lists;
    } else if (kind == KIND_STRING) {
        free((void*)(size_t)word_of(v));
        --live_texts;
    }
    memset(v, 0xdd, VALUE);
    ((u8*)v)[4] = 0xee;                                     // a kind no value has
}
static void value_copy(void* to, const void* from);
static void* object_place(void* v, const char* name) {
    u32 tree = word_of(v);
    std::map<std::string, u32>& m = trees[tree];
    if (!m.count(name)) {
        u32 n = new_node(name, false);
        value_make(node_at(n) + 0x14, KIND_NULL);
        m[name] = n;
        relink(tree);
    }
    return node_at(m[name]) + 0x14;
}
// `to` made a deep copy of `from`; `to` holds nothing before.
static void value_copy(void* to, const void* from) {
    u32 kind = kind_of(from);
    if (kind == KIND_OBJECT) {
        value_make(to, KIND_OBJECT);
        for (const auto& m : trees[word_of((void*)from)]) value_copy(object_place(to, m.first.c_str()), node_at(m.second) + 0x14);
    } else if (kind == KIND_LIST) {
        value_make(to, KIND_LIST);
        for (u32 e : lists[word_of((void*)from)]) {
            u32* element = (u32*)calloc(4, sizeof(u32));
            value_copy(element, (void*)(size_t)e);
            lists[word_of(to)].push_back((u32)(size_t)element);
        }
    } else if (kind == KIND_STRING) {
        value_make(to, KIND_STRING);
        const char* text = (const char*)(size_t)word_of((void*)from);
        char* s = (char*)malloc(strlen(text) + 1);
        strcpy(s, text);
        word_of(to) = (u32)(size_t)s;
        ++live_texts;
    } else {
        memcpy(to, from, VALUE);
    }
}

// The library's calls the unit makes, each counted.
static void json_make(void* v, int kind) { ++lib_calls; value_make(v, kind); }
static void json_destroy(void* v) { ++lib_calls; value_destroy(v); }
static u32 json_assign(void* to, const void* from) {
    ++lib_calls;
    if (to == from) return 0;
    u32 made[4];
    value_copy(made, from);
    value_destroy(to);
    memcpy(to, made, VALUE);
    return 0;
}
static int json_has(const void* v, const char* name) {
    ++lib_calls;
    return kind_of(v) == (u32)KIND_OBJECT && trees[word_of((void*)v)].count(name) ? 1 : 0;
}
static void* json_place(void* v, const char* name) {
    ++lib_calls;
    if (kind_of(v) == (u32)KIND_NULL) value_make(v, KIND_OBJECT);
    if (kind_of(v) != (u32)KIND_OBJECT) return nullptr;
    return object_place(v, name);
}
#define STOCK_JSON_MAKE json_make
#define STOCK_JSON_DESTROY json_destroy
#define STOCK_JSON_ASSIGN json_assign
#define STOCK_JSON_HAS json_has
#define STOCK_JSON_PLACE json_place

// The harness's own makers of values, not counted.
static void make_text(void* v, const char* text) {
    value_make(v, KIND_STRING);
    char* s = (char*)malloc(strlen(text) + 1);
    strcpy(s, text);
    word_of(v) = (u32)(size_t)s;
    ++live_texts;
}
static void make_int(void* v, int n) { value_make(v, KIND_INT); word_of(v) = (u32)n; }
static void* member(void* object, const char* name) {
    auto t = trees.find(word_of(object));
    if (kind_of(object) != (u32)KIND_OBJECT || t == trees.end() || !t->second.count(name)) return nullptr;
    return node_at(t->second[name]) + 0x14;
}
static void put_text(void* object, const char* name, const char* text) {
    void* at = object_place(object, name);
    value_destroy(at);
    make_text(at, text);
}
static void put_int(void* object, const char* name, int n) {
    void* at = object_place(object, name);
    value_destroy(at);
    make_int(at, n);
}

// A value as text, members in the order of their names.
static std::string text_of(const void* v) {
    switch (kind_of(v)) {
    case KIND_NULL: return "null";
    case KIND_INT: return std::to_string((int)word_of((void*)v));
    case KIND_BOOL: return word_of((void*)v) ? "true" : "false";
    case KIND_STRING: return std::string("\"") + (const char*)(size_t)word_of((void*)v) + "\"";
    case KIND_LIST: {
        std::string out = "[";
        for (u32 e : lists[word_of((void*)v)]) out += (out.size() > 1 ? "," : "") + text_of((void*)(size_t)e);
        return out + "]";
    }
    case KIND_OBJECT: {
        std::string out = "{";
        for (const auto& m : trees[word_of((void*)v)])
            out += (out.size() > 1 ? "," : "") + ("\"" + m.first + "\":") + text_of(node_at(m.second) + 0x14);
        return out + "}";
    }
    }
    return "?";
}

// ---------------------------------------------------------------- the unit's own names, and the firmware's check

// Names of the unit's own files (a part of the keeps unit's NAMES_OF_THE_UNIT: the Python test holds them to it).
static const char* const UNIT_NAMES[] = {"adsr", "fx_params", "fx_type", "knobs", "lfo_params", "lfo_type", "mtime", "name",
                                         "octave", "original_folder", "pan_ab", "synth_version", "drum_version", "type", nullptr};
static int name_of_the_unit(const char* name) {
    for (u32 i = 0; UNIT_NAMES[i]; ++i)
        if (strcmp(UNIT_NAMES[i], name) == 0) return 1;
    return 0;
}

// The names the stand-in check copies over when it takes a sound (the unit's own, less "mtime", "original_folder"
// and "pan_ab", which it drops).
static const char* const STOCK_NAMES[] = {"adsr", "fx_params", "fx_type", "knobs", "lfo_params", "lfo_type", "name", "octave",
                                          "synth_version", "drum_version", "type", nullptr};
struct CheckCall { void* json; int kind, word; };
static std::vector<CheckCall> check_calls;
static int check_answer;                                    // what the check answers; not 0 a refusal, the document untouched
static bool check_renames;                                  // the check sets "name" to "renamed"
static bool check_keeps_engine;                             // and keeps op1f_engine, set to "changed"
static bool check_unmakes;                                  // the check answers 0 and leaves the document null

static int stock_check(void* json, int kind, int word) {
    check_calls.push_back({json, kind, word});
    if (check_answer != 0 || json == nullptr || kind_of(json) != (u32)KIND_OBJECT) return check_answer;
    if (check_unmakes) {
        value_destroy(json);
        value_make(json, KIND_NULL);
        return 0;
    }
    u32 fresh[4];
    value_make(fresh, KIND_OBJECT);
    for (u32 i = 0; STOCK_NAMES[i]; ++i)
        if (void* m = member(json, STOCK_NAMES[i])) value_copy(object_place(fresh, STOCK_NAMES[i]), m);
    if (check_renames) put_text(fresh, "name", "renamed");
    if (check_keeps_engine && member(json, "op1f_engine")) put_text(fresh, "op1f_engine", "changed");
    value_destroy(json);
    memcpy(json, fresh, VALUE);
    return 0;
}
#define STOCK_SOUND_CHECK stock_check

#include "build_b74_import.h"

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

static void reset(const char* name) {
    now_case = name;
    check_calls.clear();
    check_answer = 0;
    check_renames = check_keeps_engine = check_unmakes = false;
    lib_calls = 0;
}
static bool nothing_left() { return live_nodes == 0 && live_trees == 0 && live_texts == 0 && live_lists == 0; }
static std::string counts() {
    char t[96];
    snprintf(t, sizeof t, "nodes %ld trees %ld texts %ld lists %ld", live_nodes, live_trees, live_texts, live_lists);
    return t;
}

// A synth sound as the import parses it: the unit's members, the base's, a pack's.
static void synth_sound(u32* doc) {
    value_make(doc, KIND_OBJECT);
    put_text(doc, "name", "sound one");
    put_text(doc, "type", "dsynth");
    put_int(doc, "octave", 1);
    void* knobs = object_place(doc, "knobs");
    value_make(knobs, KIND_LIST);
    for (int k = 0; k < 3; ++k) {
        u32* e = (u32*)calloc(4, sizeof(u32));
        make_int(e, 1000 * (k + 1));
        lists[word_of(knobs)].push_back((u32)(size_t)e);
    }
    put_text(doc, "op1f_engine", "spring");
    void* effect = object_place(doc, "op1f_effect");
    value_make(effect, KIND_OBJECT);
    put_text(effect, "name", "train");
    put_int(effect, "on", 1);
    void* inner = object_place(effect, "params");
    value_make(inner, KIND_OBJECT);
    put_int(inner, "mix", 70);
    put_text(doc, "dub_echo", "4/4");                       // a pack's key
}

static void synth_case() {
    reset("a synth sound");
    u32 doc[4];
    synth_sound(doc);
    std::string engine = text_of(member(doc, "op1f_engine")), effect = text_of(member(doc, "op1f_effect")),
                pack = text_of(member(doc, "dub_echo"));
    std::string knobs = text_of(member(doc, "knobs"));
    int answer = op1f_keeps_import_check(doc, 0, 0x1234);
    check("synth: op1f_engine, op1f_effect (an object) and a pack's key put back, each equal to what came",
          member(doc, "op1f_engine") && member(doc, "op1f_effect") && member(doc, "dub_echo") &&
              text_of(member(doc, "op1f_engine")) == engine && text_of(member(doc, "op1f_effect")) == effect &&
              text_of(member(doc, "dub_echo")) == pack,
          text_of(doc));
    check("synth: the stock members as the check left them",
          member(doc, "name") && text_of(member(doc, "name")) == "\"sound one\"" && text_of(member(doc, "type")) == "\"dsynth\"" &&
              text_of(member(doc, "octave")) == "1" && text_of(member(doc, "knobs")) == knobs,
          text_of(doc));
    check("synth: nothing else in the document",
          text_of(doc) == "{\"dub_echo\":\"4/4\",\"knobs\":[1000,2000,3000],\"name\":\"sound one\",\"octave\":1,"
                          "\"op1f_effect\":{\"name\":\"train\",\"on\":1,\"params\":{\"mix\":70}},\"op1f_engine\":\"spring\","
                          "\"type\":\"dsynth\"}",
          text_of(doc));
    check("synth: the check called once, with the document, kind 0 and the third word as they came",
          check_calls.size() == 1 && check_calls[0].json == doc && check_calls[0].kind == 0 && check_calls[0].word == 0x1234);
    check("synth: the check's answer 0 passed through", answer == 0);
    value_destroy(doc);
    check("synth: the copy destroyed, nothing left behind", nothing_left(), counts());
}

static void refusal_case() {
    reset("a refusal");
    u32 doc[4];
    synth_sound(doc);
    std::string before = text_of(doc);
    check_answer = 7;
    int answer = op1f_keeps_import_check(doc, 0, 0);
    check("refusal: the document as the check left it, nothing put back", text_of(doc) == before && check_calls.size() == 1, text_of(doc));
    check("refusal: the check's answer passed through", answer == 7);
    check_answer = -1;
    check("refusal: a negative answer passed through", op1f_keeps_import_check(doc, 1, 0) == -1);
    value_destroy(doc);
    check("refusal: the copy destroyed, nothing left behind", nothing_left(), counts());
}

static void unit_names_case() {
    reset("the unit's own names");
    u32 doc[4];
    synth_sound(doc);
    put_text(doc, "pan_ab", "x");
    put_int(doc, "mtime", 99);
    put_text(doc, "original_folder", "user/synth");
    op1f_keeps_import_check(doc, 0, 0);
    check("unit's own: a name of the unit's own files the check dropped stays dropped",
          !member(doc, "pan_ab") && !member(doc, "mtime") && !member(doc, "original_folder"), text_of(doc));
    check("unit's own: the base's and the pack's members put back beside them",
          member(doc, "op1f_engine") && member(doc, "op1f_effect") && member(doc, "dub_echo"), text_of(doc));
    value_destroy(doc);
    check("unit's own: nothing left behind", nothing_left(), counts());
}

static void changed_case() {
    reset("a member the check changed");
    u32 doc[4];
    synth_sound(doc);
    check_renames = true;
    check_keeps_engine = true;
    op1f_keeps_import_check(doc, 0, 0);
    check("changed: a member the check changed stays changed, a stock name and one of ours alike",
          text_of(member(doc, "name")) == "\"renamed\"" && text_of(member(doc, "op1f_engine")) == "\"changed\"", text_of(doc));
    check("changed: the members it left out put back", member(doc, "op1f_effect") && member(doc, "dub_echo"), text_of(doc));
    value_destroy(doc);
    check("changed: nothing left behind", nothing_left(), counts());
}

static void not_object_case() {
    reset("not an object");
    u32 doc[4];
    value_make(doc, KIND_NULL);
    check_answer = 5;
    int answer = op1f_keeps_import_check(doc, 0, 3);
    check("not an object: a null document goes to the check alone, its answer passed through",
          answer == 5 && check_calls.size() == 1 && check_calls[0].json == doc && check_calls[0].word == 3 && lib_calls == 0 &&
              kind_of(doc) == (u32)KIND_NULL);
    check_answer = 0;
    check_calls.clear();
    answer = op1f_keeps_import_check(doc, 1, 4);
    check("not an object: a null document taken (answer 0): the check alone, nothing made",
          answer == 0 && check_calls.size() == 1 && check_calls[0].kind == 1 && lib_calls == 0 && kind_of(doc) == (u32)KIND_NULL);
    value_make(doc, KIND_LIST);
    check_calls.clear();
    answer = op1f_keeps_import_check(doc, 0, 0);
    check("not an object: a list goes to the check alone", answer == 0 && check_calls.size() == 1 && lib_calls == 0);
    value_destroy(doc);
    check_calls.clear();
    check_answer = 9;
    answer = op1f_keeps_import_check(nullptr, 1, 6);
    check("not an object: no document (0) goes to the check alone",
          answer == 9 && check_calls.size() == 1 && check_calls[0].json == nullptr && check_calls[0].kind == 1 && check_calls[0].word == 6 &&
              lib_calls == 0);
    check("not an object: nothing left behind", nothing_left(), counts());
}

static void drum_case() {
    reset("a drum kit");
    u32 doc[4];
    value_make(doc, KIND_OBJECT);
    put_text(doc, "type", "drum");
    put_int(doc, "drum_version", 2);
    put_text(doc, "op1f_engine", "kit");
    void* lfo = object_place(doc, "op1f_lfo");
    value_make(lfo, KIND_OBJECT);
    put_text(lfo, "name", "ufo");
    put_text(doc, "op1f_more", "a=1;b=2");
    int answer = op1f_keeps_import_check(doc, 1, (int)0x8badf00du);
    check("drum: kind 1 and the third word passed through",
          check_calls.size() == 1 && check_calls[0].kind == 1 && check_calls[0].word == (int)0x8badf00du && answer == 0);
    check("drum: op1f_engine, op1f_lfo and op1f_more put back",
          text_of(doc) == "{\"drum_version\":2,\"op1f_engine\":\"kit\",\"op1f_lfo\":{\"name\":\"ufo\"},\"op1f_more\":\"a=1;b=2\",\"type\":\"drum\"}",
          text_of(doc));
    value_destroy(doc);
    check("drum: nothing left behind", nothing_left(), counts());
}

static void odd_case() {
    reset("odd documents");
    u32 doc[4];
    synth_sound(doc);
    check_unmakes = true;
    int answer = op1f_keeps_import_check(doc, 0, 0);
    check("left not an object: a check that answers 0 and leaves the document null gets nothing put back",
          answer == 0 && kind_of(doc) == (u32)KIND_NULL);
    value_destroy(doc);
    check("left not an object: the copy destroyed, nothing left behind", nothing_left(), counts());
    reset("an empty sound");
    value_make(doc, KIND_OBJECT);
    answer = op1f_keeps_import_check(doc, 0, 0);
    check("empty: a document with no members taken, nothing put back", answer == 0 && text_of(doc) == "{}", text_of(doc));
    value_destroy(doc);
    check("empty: nothing left behind", nothing_left(), counts());
}

// Many members, so that the walk goes down the right and all the way left, and up more than one step.
static void many_case() {
    reset("many members");
    u32 doc[4];
    synth_sound(doc);
    std::string want = "";
    for (int i = 0; i < 61; ++i) {
        char name[32];
        snprintf(name, sizeof name, "op1f_pk%02d", (i * 37) % 61);   // put in out of order
        put_int(doc, name, (i * 37) % 61);
    }
    for (int i = 0; i < 61; ++i) {
        char t[48];
        snprintf(t, sizeof t, "\"op1f_pk%02d\":%d,", i, i);
        want += t;
    }
    u32 head = members_head(doc), steps = 0;
    std::string walked;
    for (u32 node = members_first(head); node != head && steps < 1000; node = members_next(node), ++steps)
        walked += std::string(member_name(node)) + ",";
    check("walk: every member once, in the order of the names", steps == 68 &&
          walked.find("dub_echo,knobs,name,octave,op1f_effect,op1f_engine,op1f_pk00,op1f_pk01,") == 0 &&
          walked.find("op1f_pk59,op1f_pk60,type,") != std::string::npos, walked);
    op1f_keeps_import_check(doc, 0, 0);
    std::string got = text_of(doc);
    check("many: sixty-one members of packs put back with the base's, each with its value", got.find(want) != std::string::npos &&
          member(doc, "op1f_effect") && member(doc, "op1f_engine") && member(doc, "dub_echo"), got);
    u32 none[4];
    value_make(none, KIND_OBJECT);
    check("walk: an object with no members: the head first", members_first(members_head(none)) == members_head(none));
    value_destroy(none);
    value_destroy(doc);
    check("many: nothing left behind", nothing_left(), counts());
}

// The counters and their line, said from the keeps unit's frame. Every case above moved them: the line says them all.
static void line_case() {
    now_case = "the line";
    lines.clear();
    import_frame();
    // taken: synth 1, unit names 1, changed 1, drum 1, left not an object 0, empty 1, many 1 = 6; kept: synth 3,
    // unit names 3, changed 2, drum 3, empty 0, many 61 + 3 = 64: 75
    check("line: one line at level 3 for the sounds taken since the last, with the members kept",
          lines.size() == 1 && lines[0] == "3 18: keeps: 6 sound(s) taken in kept 75 member(s) the unit's check leaves out",
          lines.empty() ? "" : lines[0]);
    import_frame();
    check("line: none when no sound was taken since", lines.size() == 1);
    u32 doc[4];
    synth_sound(doc);
    check_answer = 1;
    op1f_keeps_import_check(doc, 0, 0);                    // a refusal counts nothing
    check_answer = 0;
    import_frame();
    check("counters: a refusal counts nothing", lines.size() == 1);
    op1f_keeps_import_check(doc, 0, 0);
    import_frame();
    check("line: the next sound's own line", lines.size() == 2 && lines[1] == "3 18: keeps: 1 sound(s) taken in kept 3 member(s) the unit's check leaves out",
          lines.size() < 2 ? "" : lines[1]);
    value_destroy(doc);
}

int main() {
    synth_case();
    refusal_case();
    unit_names_case();
    changed_case();
    not_object_case();
    drum_case();
    odd_case();
    many_case();
    line_case();
    unsigned failed = 0;
    for (const std::string& name : named_order) {
        const Named& n = named[name];
        printf("check %s: %s\n", n.fails ? "FAIL" : "ok", name.c_str());
        failed += n.fails ? 1 : 0;
    }
    if (failed) {
        printf("import keep host test: %u check(s) failed\n", failed);
        return 1;
    }
    printf("import keep host test: ok\n");
    return 0;
}

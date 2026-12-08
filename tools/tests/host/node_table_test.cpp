// Host test of the base's table of a pack picture's named parts (module/build_b64_nodes.h, base 64), against a model
// of the firmware's lookup by name as the table's comment states it (the document's own id first, then each child in
// turn, deep first; the first node whose id has the same length and bytes). Pictures are trees of nodes laid out as
// the header reads them (an id in the node under 16 bytes of room, else through a pointer; its length; a list of
// children), with nested and repeated ids, ids of 15 and 16 bytes, prefixes, the root's id repeated, empty ids. For
// every id and for missing names the table answers as the model: on a picture made by hand, after a text replaced a
// part with parts inside it (the part and its insides deleted, a label with an empty id in its place, the table told),
// after a replacement the table was not told of (it says stale, is made again), after a part was added (a miss asked
// of the model, which finds it, and the table made again), and on random pictures with random replacements. Every
// table made holds the document's elements in the walk's order with their ends, groups and places, and a part told of
// makes nothing again. Names that share their place and their hash's top bits (found by trying), one the other's
// prefix, are told apart by the whole compare. Also the walk's limits. Built for a 32-bit target (the header reads
// four-byte pointers), once:
//   em++ -std=c++17 -I module tools/tests/host/node_table_test.cpp -o <out>.js && node <out>.js
// or Visual Studio's compiler for x86. tools/tests/test_node_table.py runs it.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../../../module/build_b64_nodes.h"

typedef unsigned int u32;
typedef unsigned char u8;

static int failures, checks;
#define CHECK(c) do { ++checks; if (!(c)) { ++failures; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

enum { NODE_BYTES = 0x60 };

// A node of the picture: a block laid out as the firmware's, its children's list a block of pointers of its own.
static u32 word(const u8* n, u32 at) { u32 w; memcpy(&w, n + at, 4); return w; }
static void set_word(u8* n, u32 at, u32 w) { memcpy(n + at, &w, 4); }

static std::vector<u8*> made_nodes;

static u8* node(const char* id) {
    u8* n = (u8*)calloc(1, NODE_BYTES);
    u32 length = (u32)strlen(id);
    if (length < 16) {                                   // in the node, as a short id is held: room 15
        memcpy(n + OP1F_NODE_ID, id, length);
        set_word(n, OP1F_NODE_ID_ROOM, 15);
    } else {                                             // through a pointer, room at least the length
        char* text = (char*)malloc(length + 1);
        memcpy(text, id, length + 1);
        set_word(n, OP1F_NODE_ID, (u32)text);
        set_word(n, OP1F_NODE_ID_ROOM, length | 16u);
    }
    set_word(n, OP1F_NODE_ID_LENGTH, length);
    made_nodes.push_back(n);
    return n;
}

static void add(u8* group, u8* child) {
    u32 begin = word(group, OP1F_NODE_CHILDREN), end = word(group, OP1F_NODE_CHILDREN_END);
    u32 count = begin ? (end - begin) / 4u : 0u;
    u8** list = (u8**)malloc((count + 1) * sizeof(u8*));
    if (count) memcpy(list, (void*)begin, count * sizeof(u8*));
    list[count] = child;
    set_word(group, OP1F_NODE_CHILDREN, (u32)list);
    set_word(group, OP1F_NODE_CHILDREN_END, (u32)(list + count + 1));
}

static u32 children(const u8* n, u8*** list) {
    u32 begin = word(n, OP1F_NODE_CHILDREN), end = word(n, OP1F_NODE_CHILDREN_END);
    *list = (u8**)begin;
    return begin ? (end - begin) / 4u : 0u;
}

static std::string id_of(const u8* n) {
    u32 length = word(n, OP1F_NODE_ID_LENGTH);
    const char* text = word(n, OP1F_NODE_ID_ROOM) < 16 ? (const char*)(n + OP1F_NODE_ID) : (const char*)word(n, OP1F_NODE_ID);
    return std::string(text, length);
}

// The model of the firmware's lookup.
static const u8* model(const u8* n, const char* name) {
    if (id_of(n) == name) return n;
    u8** list;
    u32 count = children(n, &list);
    for (u32 i = 0; i < count; ++i) {
        const u8* found = model(list[i], name);
        if (found) return found;
    }
    return 0;
}

// The label maker's replacement as the table's comment states it: the part's place among its group's children takes
// the label, and the part with everything inside it is deleted. Deleted nodes are not freed here but overwritten, so
// a table that read one would answer wrong or stop.
static void poison(u8* n) {
    u8** list;
    u32 count = children(n, &list);
    for (u32 i = 0; i < count; ++i) poison(list[i]);
    if (list) memset(list, 0xdd, count * sizeof(u8*));
    memset(n, 0xdd, NODE_BYTES);
}

static int replace(u8* group, u8* part, u8* label) {
    u8** list;
    u32 count = children(group, &list);
    for (u32 i = 0; i < count; ++i) {
        if (list[i] == part) {
            list[i] = label;
            poison(part);
            return 1;
        }
        if (replace(list[i], part, label)) return 1;
    }
    return 0;
}

// The caller's side, as the cards unit has it: a table made in memory of its own, made again when stale. `slack`: the
// entries made beyond the elements (the cards unit's 16; 0 for the smallest table, sixteen places).
struct Table {
    Op1fNodeTable t;
    void* memory;
    u32 made, stale, missed, slack;
    Table() : t(), memory(0), made(0), stale(0), missed(0), slack(16) {}
};

// The walk's order and each element's end, parent and place, by the model's own recursion.
struct Placed { const u8* node; u32 end, parent, place; };
static void preorder(const u8* n, u32 parent, u32 place, std::vector<Placed>* out) {
    u32 at = (u32)out->size();
    Placed p = { n, 0, parent, place };
    out->push_back(p);
    u8** list;
    u32 count = children(n, &list);
    for (u32 i = 0; i < count; ++i) preorder(list[i], at, i, out);
    (*out)[at].end = (u32)out->size();
}

// A table just made holds every element of the document in the walk's order, each with its end, its group and its place.
static void same_contents(const Table* k, int line) {
    std::vector<Placed> order;
    preorder((const u8*)k->t.document, 0, 0, &order);
    bool same = order.size() == k->t.count;
    for (u32 i = 0; same && i < k->t.count; ++i) {
        const Op1fNodeEntry* e = &k->t.entry[i];
        same = e->node == order[i].node && e->end == order[i].end && e->parent == order[i].parent && e->place == order[i].place;
    }
    ++checks;
    if (!same) {
        ++failures;
        printf("FAIL line %d: the table's elements are not the document's, in the walk's order with their ends and places\n", line);
    }
}

static bool make(Table* k, const void* document) {
    u32 count = 0, named = 0;
    if (op1f_nodes_walk(document, 0, 0, &count, &named) != (u32)OP1F_NODES_MADE) return false;
    if (k->memory == 0 || count > k->t.room) {
        free(k->memory);
        u32 room = count + k->slack;
        k->memory = malloc(op1f_nodes_bytes(room));
        k->t.entry = (Op1fNodeEntry*)k->memory;
        k->t.room = room;
        k->t.first = (unsigned short*)(k->t.entry + room);
        k->t.mask = op1f_nodes_places(room) - 1u;
    }
    k->t.document = document;
    u32 again = op1f_nodes_walk(document, k->t.entry, k->t.room, &k->t.count, &k->t.named);
    if (again != (u32)OP1F_NODES_MADE) return false;
    op1f_nodes_index(&k->t);
    ++k->made;
    k->stale = 0;
    same_contents(k, __LINE__);
    return true;
}

// The caller's answer, as op1f_node gives it: from the table when it holds the name; else the firmware's lookup (here
// the model), and a part found there has the table made again at the next lookup.
static void* answer(Table* k, const char* name) {
    if (k->stale && !make(k, k->t.document)) return (void*)1;   // never: the pictures here are within the limits
    void* found = 0;
    int r = op1f_nodes_find(&k->t, name, &found);
    if (r == OP1F_NODES_STALE) {
        if (!make(k, k->t.document)) return (void*)1;
        r = op1f_nodes_find(&k->t, name, &found);
        if (r == OP1F_NODES_STALE) return (void*)2;
    }
    if (r == OP1F_NODES_NOT_THERE) {
        ++k->missed;
        found = (void*)model((const u8*)k->t.document, name);
        if (found) k->stale = 1;
    }
    return found;
}

static void same_as_model(Table* k, const u8* document, const std::vector<std::string>& names, int line) {
    for (size_t i = 0; i < names.size(); ++i) {
        if (names[i].empty()) continue;                  // never asked of the table (op1f_node passes an empty name on)
        const void* want = model(document, names[i].c_str());
        const void* got = answer(k, names[i].c_str());
        ++checks;
        if (want != got) {
            ++failures;
            printf("FAIL line %d: '%s': the table answers %p, the model %p\n", line, names[i].c_str(), got, want);
        }
    }
}

static void ids_below(const u8* n, std::vector<std::string>* out) {
    out->push_back(id_of(n));
    u8** list;
    u32 count = children(n, &list);
    for (u32 i = 0; i < count; ++i) ids_below(list[i], out);
}

static u32 rng = 12345u;
static u32 next_random(u32 below) {
    rng = rng * 1103515245u + 12345u;
    return (rng >> 8) % below;
}

static void by_hand() {
    // page
    //   a                                  (the first "dot", deep inside, comes before the top-level one)
    //     x
    //       dot                            first "dot"
    //       deep0 > deep1 > ... > deep9
    //     label1                           the part made a text, with parts inside it
    //       inner                          first "inner"
    //       dot                            a "dot" inside it, not the first
    //       only_inside
    //         only_inside_child
    //       ""
    //   dot
    //   ""  > page                         the root's id again, inside an element with no id
    //   inner                              the second "inner"
    //   abcdefghijklmno                    15 bytes, in the node
    //   abcdefghijklmnop                   16 bytes, through a pointer
    //   a_long_identifier_over_sixteen_bytes
    //   do, dot1                           a prefix of "dot", and "dot" a prefix of it
    //   only_inside_child                  repeated after the part: the answer once the part is gone
    u8* page = node("page");
    u8* a = node("a");
    u8* x = node("x");
    u8* dot_first = node("dot");
    add(page, a);
    add(a, x);
    add(x, dot_first);
    u8* deep = x;
    for (int i = 0; i < 10; ++i) {
        char name[16];
        snprintf(name, sizeof name, "deep%d", i);
        u8* d = node(name);
        add(deep, d);
        deep = d;
    }
    u8* label1 = node("label1");
    add(a, label1);
    u8* inner_first = node("inner");
    add(label1, inner_first);
    add(label1, node("dot"));
    u8* only = node("only_inside");
    add(label1, only);
    add(only, node("only_inside_child"));
    add(label1, node(""));
    add(page, node("dot"));
    u8* unnamed = node("");
    add(page, unnamed);
    add(unnamed, node("page"));
    u8* inner_second = node("inner");
    add(page, inner_second);
    add(page, node("abcdefghijklmno"));
    add(page, node("abcdefghijklmnop"));
    add(page, node("a_long_identifier_over_sixteen_bytes"));
    add(page, node("do"));
    add(page, node("dot1"));
    u8* child_second = node("only_inside_child");
    add(page, child_second);

    std::vector<std::string> names;
    ids_below(page, &names);
    const char* missing[] = { "nothere", "dot2", "d", "abcdefghijklmn", "abcdefghijklmnopq", "page ", "Dot", "deep10", "label" };
    for (const char* m : missing) names.push_back(m);

    Table k = {};
    CHECK(make(&k, page));
    CHECK(k.t.count == 30u);
    CHECK(k.t.named == 28u);                             // two elements without an id
    same_as_model(&k, page, names, __LINE__);
    CHECK(answer(&k, "dot") == dot_first);               // the deep one, first in the order
    CHECK(answer(&k, "page") == page);                   // the document's own id, before the one inside
    CHECK(answer(&k, "inner") == inner_first);
    CHECK(answer(&k, "nothere") == 0);
    void* none = 0;
    CHECK(op1f_nodes_find(&k.t, "", &none) == OP1F_NODES_NOT_THERE && none == 0);   // an empty name is never the table's
    CHECK(op1f_nodes_find(&k.t, "nothere", &none) == OP1F_NODES_NOT_THERE);         // a miss is the firmware's to answer
    CHECK(answer(&k, "deep9") != 0);
    CHECK(k.made == 1u && k.stale == 0u);                // misses the model does not find either: nothing made again

    // The text: label1 replaced by a label with an empty id, the table told.
    u8* label = node("");
    CHECK(replace(page, label1, label) == 1);
    CHECK(op1f_nodes_forget(&k.t, label1) == 1);
    u32 made = k.made;
    same_as_model(&k, page, names, __LINE__);
    CHECK(k.made == made);                               // answered as it stands: nothing made again
    CHECK(answer(&k, "label1") == 0);
    CHECK(answer(&k, "only_inside") == 0);
    CHECK(answer(&k, "inner") == inner_second);          // the next one of that id
    CHECK(answer(&k, "only_inside_child") == child_second);
    CHECK(answer(&k, "dot") == dot_first);               // one outside the part stays
    CHECK(op1f_nodes_forget(&k.t, page) == 2);           // the document is never taken out
    CHECK(op1f_nodes_forget(&k.t, (void*)0x1234) == 0);  // not held: the caller makes the table again
    CHECK(op1f_nodes_forget(&k.t, 0) == 0);

    // A replacement the table is not told of: x (with the first "dot" and the deep chain inside) replaced.
    CHECK(replace(page, x, node("")) == 1);
    same_as_model(&k, page, names, __LINE__);
    CHECK(k.made == made + 1u);                          // said stale once, made again
    CHECK(answer(&k, "deep3") == 0);
    CHECK(answer(&k, "dot") == model(page, "dot"));
    CHECK(answer(&k, "dot") != 0);

    // A part added after the table was made (by other code): a miss in the table, found by the firmware's lookup, and
    // the table made again at the next lookup, which then holds it.
    made = k.made;
    u8* added = node("added");
    add(inner_second, added);
    CHECK(answer(&k, "added") == added);
    CHECK(k.stale == 1u && k.made == made);
    CHECK(answer(&k, "inner") == inner_second);
    CHECK(k.made == made + 1u && k.stale == 0u);
    CHECK(op1f_nodes_find(&k.t, "added", &none) == OP1F_NODES_FOUND && none == added);
    same_as_model(&k, page, names, __LINE__);
}

// Names that share their place and their hash's top 16 bits in a table of sixteen places: only the whole compare
// tells them apart. `base` and base + a suffix found by trying, so one is the other's prefix.
static std::string colliding(const std::string& base, u32 mask) {
    u32 hb = op1f_nodes_hash((const u8*)base.data(), (u32)base.size());
    for (u32 i = 0; i < (1u << 26); ++i) {
        char suffix[12];
        u32 n = 0, v = i;
        suffix[n++] = '_';
        do { suffix[n++] = (char)('a' + v % 26u); v /= 26u; } while (v);
        u32 h = hb;                                      // FNV-1a goes on from the base's hash over the suffix
        for (u32 c = 0; c < n; ++c) { h ^= (u8)suffix[c]; h *= 16777619u; }
        if ((h & mask) == (hb & mask) && (h >> 16) == (hb >> 16)) return base + std::string(suffix, n);
    }
    return std::string();
}

static void collisions() {
    const u32 MASK = 15;                                 // three elements and no slack: sixteen places
    std::string longer = colliding("dot", MASK);
    CHECK(!longer.empty());
    if (longer.empty()) return;
    u32 hb = op1f_nodes_hash((const u8*)"dot", 3), hl = op1f_nodes_hash((const u8*)longer.data(), (u32)longer.size());
    CHECK((hb & MASK) == (hl & MASK) && (hb >> 16) == (hl >> 16));
    for (int order = 0; order < 2; ++order) {            // both in the table, the prefix first and then last
        u8* page = node("q");
        u8* shorter_node = node("dot");
        u8* longer_node = node(longer.c_str());
        add(page, order ? longer_node : shorter_node);
        add(page, order ? shorter_node : longer_node);
        Table k;
        k.slack = 0;
        CHECK(make(&k, page));
        CHECK(k.t.mask == MASK);
        void* found = 0;
        CHECK(op1f_nodes_find(&k.t, "dot", &found) == OP1F_NODES_FOUND && found == shorter_node);
        CHECK(op1f_nodes_find(&k.t, longer.c_str(), &found) == OP1F_NODES_FOUND && found == longer_node);
        std::string other = longer.substr(0, longer.size() - 1) + "#";   // the same length, its last byte another
        CHECK(op1f_nodes_find(&k.t, other.c_str(), &found) == OP1F_NODES_NOT_THERE);
    }
    for (int which = 0; which < 2; ++which) {            // one of the two alone: the other, its prefix or its longer form, is not there
        u8* page = node("q");
        add(page, node(which ? longer.c_str() : "dot"));
        Table k;
        k.slack = 0;
        CHECK(make(&k, page));
        void* found = (void*)1;
        CHECK(op1f_nodes_find(&k.t, which ? "dot" : longer.c_str(), &found) == OP1F_NODES_NOT_THERE && found == 0);
        CHECK(answer(&k, which ? "dot" : longer.c_str()) == 0 && k.stale == 0u);
    }
}

// A random picture: ids from a small pool (repeats at every depth), some empty, groups up to eight deep.
static u8* grow(u32 depth, u32* left, const std::vector<std::string>& pool) {
    u8* n = node(pool[next_random((u32)pool.size())].c_str());
    if (*left > 0) --*left;
    if (depth < 8) {
        u32 kids = next_random(depth < 2 ? 12u : 6u);
        for (u32 i = 0; i < kids && *left > 0; ++i) add(n, grow(depth + 1, left, pool));
    }
    return n;
}

static void collect(u8* n, std::vector<u8*>* out) {
    out->push_back(n);
    u8** list;
    u32 count = children(n, &list);
    for (u32 i = 0; i < count; ++i) collect(list[i], out);
}

static void random_pictures() {
    std::vector<std::string> pool;
    for (int i = 0; i < 60; ++i) {
        char name[48];
        if (i % 7 == 0) name[0] = 0;
        else if (i % 5 == 0) snprintf(name, sizeof name, "a_long_part_name_of_the_picture_%d", i);
        else snprintf(name, sizeof name, "p%d", i);
        pool.push_back(name);
    }
    std::vector<std::string> names = pool;
    names.push_back("missing");
    names.push_back("p");
    names.push_back("p600");
    for (int round = 0; round < 12; ++round) {
        u32 left = 1500 + next_random(1500);
        u8* page = node("page");
        while (left > 0) add(page, grow(1, &left, pool));
        Table k = {};
        CHECK(make(&k, page));
        same_as_model(&k, page, names, __LINE__);
        CHECK(k.made == 1u);
        for (int r = 0; r < 6; ++r) {                    // parts made texts, the table told for most of them
            std::vector<u8*> all;
            collect(page, &all);
            u8* part = all[1 + next_random((u32)all.size() - 1)];
            CHECK(replace(page, part, node("")) == 1);
            u32 made = k.made;
            bool told = r % 3 != 2;
            if (told) CHECK(op1f_nodes_forget(&k.t, part) == 1);
            same_as_model(&k, page, names, __LINE__);
            if (told) CHECK(k.made == made && k.stale == 0u);   // a part told of is taken out exactly: nothing made again
        }
        free(k.memory);
    }
}

static void limits() {
    Table k = {};
    u32 count = 0, named = 0;
    u8* wide = node("wide");                             // one more element than a table holds
    for (u32 i = 0; i < (u32)OP1F_NODES_MOST; ++i) add(wide, node(""));
    CHECK(op1f_nodes_walk(wide, 0, 0, &count, &named) == (u32)OP1F_NODES_MANY);
    CHECK(count == (u32)OP1F_NODES_MOST && named == 1u);  // what it met, for the line that says so
    u8* fits = node("fits");
    for (u32 i = 0; i + 1u < (u32)OP1F_NODES_MOST; ++i) add(fits, node(i % 2 ? "even" : "odd"));
    CHECK(op1f_nodes_walk(fits, 0, 0, &count, &named) == (u32)OP1F_NODES_MADE);
    CHECK(count == (u32)OP1F_NODES_MOST);
    CHECK(make(&k, fits));
    CHECK(answer(&k, "odd") == model(fits, "odd"));
    CHECK(answer(&k, "even") == model(fits, "even"));
    u8* deep = node("deep");                             // groups one deeper than the walk follows
    u8* at = deep;
    for (u32 i = 0; i < (u32)OP1F_NODES_DEPTH + 1u; ++i) {
        u8* d = node("d");
        add(at, d);
        at = d;
    }
    CHECK(op1f_nodes_walk(deep, 0, 0, &count, &named) == (u32)OP1F_NODES_DEEP);
    u8* hole = node("hole");                             // a child that is 0
    add(hole, node("a"));
    add(hole, 0);
    CHECK(op1f_nodes_walk(hole, 0, 0, &count, &named) == (u32)OP1F_NODES_HOLE);
    CHECK(sizeof(Op1fNodeEntry) == 16u);
    CHECK(op1f_nodes_bytes(1798u) == 1798u * 16u + 4096u * 2u);   // maestro's picture of 1,782 elements and the slack
}

int main() {
    by_hand();
    collisions();
    random_pictures();
    limits();
    if (failures) {
        printf("node table host test: %d of %d checks failed\n", failures, checks);
        return 1;
    }
    printf("node table host test: ok (%d checks)\n", checks);
    return 0;
}

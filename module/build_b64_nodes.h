// Base 64: the table of a pack picture's named parts, for op1f_node (the cards unit, module/build_r6d_cards.cpp,
// includes this file; tools/tests/host/node_table_test.cpp tests it on the PC).
//
// The firmware's lookup by name, which op1f_node calls for a document (0x8fc25cc0), compares the name with the
// document's own id, then looks inside each child in turn, deep first, and answers the first node whose id is the
// name: the same length and the same bytes. Each call starts again from the top, so a pack's picture of 1,800 elements
// looked up 1,100 times is about a million nodes compared. The table is one walk of the document in that same order,
// made at the first lookup: every element with where it stands (its group, its place among the group's children, the
// end of what it holds in the walk's order) and, for each id, the first element that has it and the next ones after
// it, found by the id's hash. A name the table holds is then answered from it, compared by the id's text; a name it
// does not hold is the caller's to ask of the firmware's lookup (op1f_node does, so the firmware's line for a name it
// cannot find stays, and a part added since the table was made is found there and has the table made again). An empty
// name is never asked of the table (op1f_node hands it to the firmware's lookup), so elements with an empty id are kept
// for where they stand only. A part with an id added by other code before an element of the same id the table holds
// is not seen: the table answers the one it holds.
//
// A document changes after its table is made when one of its parts is replaced: the firmware's label maker
// (0x8fc25abc, which the base's text unit calls) puts a new label in the part's place among its group's children and
// deletes the part with everything inside it; the label's id is empty. op1f_nodes_forget takes that part and everything
// inside it out of the table, so a name is then answered by the next element of the same id in the walk's order, or 0,
// as the firmware's lookup then answers. Every answer is also held to the document as it is: from the document down to
// the answer, each element must still stand at its place among its group's children. One that does not (a part some
// other code replaced) answers OP1F_NODES_STALE, and the caller makes the table again. That check reads only elements
// it found in place, from the document down, so it never reads a part that was deleted.
//
// Plain integer code: nothing called, nothing divided, no recursion (the walk keeps its own stack). The memory is the
// caller's. Elements are compared and kept as pointers of this target's own, so it is built for a 32-bit target only
// (the module, and the PC's tests).

#ifndef OP1F_BUILD_B64_NODES_H
#define OP1F_BUILD_B64_NODES_H

typedef char op1f_nodes_on_32_bits[sizeof(void*) == 4 ? 1 : -1];

// A node as the firmware's lookup by name reads it (found by reading that lookup, which 0x8fc25cc0 calls on the
// document, and the node constructor, which leaves a new node's id empty and its children none): its id's text at
// +0x2c, in the node while the word at +0x40 (the text's room) is under 16, else a pointer to it stored at +0x2c; the
// id's length at +0x3c; its children, a list of node pointers from the word at +0x48 to the word at +0x4c.
enum { OP1F_NODE_ID = 0x2c, OP1F_NODE_ID_LENGTH = 0x3c, OP1F_NODE_ID_ROOM = 0x40, OP1F_NODE_ID_INSIDE = 16,
       OP1F_NODE_CHILDREN = 0x48, OP1F_NODE_CHILDREN_END = 0x4c };

typedef const unsigned char* Op1fNodeAt;

static inline unsigned op1f_node_id_length(Op1fNodeAt n) { return *(const unsigned*)(n + OP1F_NODE_ID_LENGTH); }
static inline Op1fNodeAt op1f_node_id(Op1fNodeAt n) {
    return *(const unsigned*)(n + OP1F_NODE_ID_ROOM) < (unsigned)OP1F_NODE_ID_INSIDE ? n + OP1F_NODE_ID : *(const Op1fNodeAt*)(n + OP1F_NODE_ID);
}
static inline const Op1fNodeAt* op1f_node_children(Op1fNodeAt n) { return *(const Op1fNodeAt* const*)(n + OP1F_NODE_CHILDREN); }
static inline const Op1fNodeAt* op1f_node_children_end(Op1fNodeAt n) { return *(const Op1fNodeAt* const*)(n + OP1F_NODE_CHILDREN_END); }

// The limits: the elements of one table (a larger document keeps the firmware's lookup); the groups on the walk's
// stack, the document the first (a deeper one keeps the firmware's lookup too); the mark of no element.
enum { OP1F_NODES_MOST = 8192, OP1F_NODES_DEPTH = 64, OP1F_NODES_NONE = 0xffff };

// What a walk answers: the table is made, or why not (more than OP1F_NODES_MOST elements, groups deeper than
// OP1F_NODES_DEPTH, a child that is 0, which the firmware's lookup would stop on).
enum { OP1F_NODES_MADE = 0, OP1F_NODES_MANY = 1, OP1F_NODES_DEEP = 2, OP1F_NODES_HOLE = 3 };

// What a lookup answers: none of that name, the element found, or an answer that no longer stands where the table has it.
enum { OP1F_NODES_NOT_THERE = 0, OP1F_NODES_FOUND = 1, OP1F_NODES_STALE = -1 };

// One element, by its order in the walk (the document is 0). 16 bytes.
//   node    the element; 0 once taken out (op1f_nodes_forget)
//   parent  the order of its group (the document's own: 0)
//   place   its place among its group's children
//   end     the order after everything inside it
//   next    the order of the next element with the same id, OP1F_NODES_NONE for none
//   hash    the top 16 bits of its id's hash
//   named   1 when its id is not empty: it is found by its id
struct Op1fNodeEntry {
    Op1fNodeAt node;
    unsigned short parent, place, end, next, hash, named;
};

// A table: the document; `room` entries and `mask` + 1 places of the hash (a power of two, at least twice the room),
// both in the caller's memory; `count` elements walked, `named` of them with an id. A place holds the order + 1 of the
// first element of an id, 0 for none.
struct Op1fNodeTable {
    const void* document;
    Op1fNodeEntry* entry;
    unsigned short* first;
    unsigned room, mask, count, named;
};

// The bytes of a table for `room` elements, and its places: the least power of two from 16 that is at least twice the room.
static inline unsigned op1f_nodes_places(unsigned room) {
    unsigned places = 16;
    while (places < 2u * room) places <<= 1;
    return places;
}
static inline unsigned op1f_nodes_bytes(unsigned room) {
    return room * (unsigned)sizeof(Op1fNodeEntry) + op1f_nodes_places(room) * (unsigned)sizeof(unsigned short);
}

// FNV-1a, 32 bits: the low bits pick the place, the top 16 are kept with the element.
static inline unsigned op1f_nodes_hash(Op1fNodeAt text, unsigned length) {
    unsigned h = 2166136261u;
    for (unsigned i = 0; i < length; ++i) {
        h ^= text[i];
        h *= 16777619u;
    }
    return h;
}

// Whether a node's id is the text of `length` bytes.
static inline int op1f_nodes_same(Op1fNodeAt node, Op1fNodeAt text, unsigned length) {
    if (op1f_node_id_length(node) != length) return 0;
    Op1fNodeAt id = op1f_node_id(node);
    for (unsigned i = 0; i < length; ++i) {
        if (id[i] != text[i]) return 0;
    }
    return 1;
}

// A group on the walk's stack: its next child, its first, its end, its order.
struct Op1fNodesFrame {
    const Op1fNodeAt* at;
    const Op1fNodeAt* begin;
    const Op1fNodeAt* end;
    unsigned order;
};

// The walk, in the firmware's lookup's order: the document, then each child in turn with everything inside it. With
// `entry` 0 it only counts (`room` unread); else it writes each element's entry, at most `room`. Answers
// OP1F_NODES_MADE, or why not; the elements and those with an id it met either way.
static inline unsigned op1f_nodes_walk(const void* document, Op1fNodeEntry* entry, unsigned room, unsigned* count, unsigned* named) {
    Op1fNodesFrame frame[OP1F_NODES_DEPTH];
    unsigned depth = 0, n = 0, ids = 0, parent = 0, place = 0, why = OP1F_NODES_MADE;
    Op1fNodeAt node = (Op1fNodeAt)document;
    for (;;) {
        if (n >= (unsigned)OP1F_NODES_MOST || (entry != 0 && n >= room)) {
            why = OP1F_NODES_MANY;
            break;
        }
        unsigned has_id = op1f_node_id_length(node) != 0 ? 1u : 0u;
        ids += has_id;
        if (entry != 0) {
            Op1fNodeEntry* e = &entry[n];
            e->node = node;
            e->parent = (unsigned short)parent;
            e->place = (unsigned short)place;
            e->end = (unsigned short)(n + 1u);
            e->next = (unsigned short)OP1F_NODES_NONE;
            e->hash = 0;
            e->named = (unsigned short)has_id;
        }
        const Op1fNodeAt* begin = op1f_node_children(node);
        const Op1fNodeAt* end = op1f_node_children_end(node);
        unsigned order = n++;
        if (begin < end) {
            if (depth >= (unsigned)OP1F_NODES_DEPTH) {
                why = OP1F_NODES_DEEP;
                break;
            }
            frame[depth].at = begin;
            frame[depth].begin = begin;
            frame[depth].end = end;
            frame[depth].order = order;
            ++depth;
        }
        while (depth != 0) {                            // the next element: the next child of the deepest group with one left
            Op1fNodesFrame* f = &frame[depth - 1u];
            if (f->at < f->end) {
                place = (unsigned)(f->at - f->begin);
                parent = f->order;
                node = *f->at++;
                break;
            }
            if (entry != 0) entry[f->order].end = (unsigned short)n;
            --depth;
        }
        if (depth == 0) break;                          // the document's last group done
        if (node == 0) {
            why = OP1F_NODES_HOLE;
            break;
        }
    }
    *count = n;
    *named = ids;
    return why;
}

// The ids found by their hash, after a walk wrote the entries: each id's elements chained in the walk's order, its
// place holding the first. Walked from the last element back, so that each one is put before those already chained.
static inline void op1f_nodes_index(Op1fNodeTable* t) {
    for (unsigned s = 0; s <= t->mask; ++s) t->first[s] = 0;
    for (unsigned i = t->count; i-- > 0;) {
        Op1fNodeEntry* e = &t->entry[i];
        if (!e->named) continue;
        Op1fNodeAt id = op1f_node_id(e->node);
        unsigned length = op1f_node_id_length(e->node);
        unsigned h = op1f_nodes_hash(id, length);
        e->hash = (unsigned short)(h >> 16);
        for (unsigned s = h & t->mask;; s = (s + 1u) & t->mask) {
            unsigned f = t->first[s];
            if (f != 0) {
                const Op1fNodeEntry* g = &t->entry[f - 1u];
                if (g->hash != e->hash || !op1f_nodes_same(g->node, id, length)) continue;
                e->next = (unsigned short)(f - 1u);
            }
            t->first[s] = (unsigned short)(i + 1u);
            break;
        }
    }
}

// Whether an element still stands where the walk found it: from the document down, each element on its way at its
// place among its group's children. Reads only elements found in place.
static inline int op1f_nodes_in_place(const Op1fNodeTable* t, unsigned order) {
    unsigned path[OP1F_NODES_DEPTH + 1];
    unsigned depth = 0;
    while (order != 0) {
        if (depth > (unsigned)OP1F_NODES_DEPTH) return 0;
        path[depth++] = order;
        order = t->entry[order].parent;
    }
    Op1fNodeAt group = (Op1fNodeAt)t->document;
    while (depth-- > 0) {
        const Op1fNodeEntry* e = &t->entry[path[depth]];
        const Op1fNodeAt* begin = op1f_node_children(group);
        const Op1fNodeAt* end = op1f_node_children_end(group);
        if (e->node == 0 || begin + e->place >= end || begin[e->place] != e->node) return 0;
        group = e->node;
    }
    return 1;
}

// The element whose id is `name`, the first in the walk's order the table still holds: OP1F_NODES_FOUND with it in
// `found`, OP1F_NODES_NOT_THERE (also for an empty name, never asked), or OP1F_NODES_STALE when an answer no longer
// stands where the table has it.
static inline int op1f_nodes_find(const Op1fNodeTable* t, const char* name, void** found) {
    *found = 0;
    unsigned length = 0;
    while (name[length]) ++length;
    if (length == 0) return OP1F_NODES_NOT_THERE;
    Op1fNodeAt text = (Op1fNodeAt)name;
    unsigned h = op1f_nodes_hash(text, length);
    unsigned short top = (unsigned short)(h >> 16);
    for (unsigned s = h & t->mask;; s = (s + 1u) & t->mask) {
        unsigned f = t->first[s];
        if (f == 0) return OP1F_NODES_NOT_THERE;
        const Op1fNodeEntry* e = &t->entry[f - 1u];
        if (e->hash != top) continue;
        while (e->node == 0 && e->next != (unsigned short)OP1F_NODES_NONE) e = &t->entry[e->next];
        if (e->node == 0) continue;                     // every element of that id taken out: none to compare, none to answer
        if (!op1f_nodes_in_place(t, (unsigned)(e - t->entry))) return OP1F_NODES_STALE;
        if (!op1f_nodes_same(e->node, text, length)) continue;
        *found = (void*)e->node;
        return OP1F_NODES_FOUND;
    }
}

// A part replaced in the document: it and everything inside it taken out of the table. Answers 1; 2 for the document
// itself, which a replacement never takes out (the label maker looks for the part among the document's children and
// below); 0 for a part the table does not hold, or 0 (the caller makes the table again).
static inline int op1f_nodes_forget(Op1fNodeTable* t, const void* part) {
    if (part == 0) return 0;
    for (unsigned i = 0; i < t->count; ++i) {
        if (t->entry[i].node != (Op1fNodeAt)part) continue;
        if (i == 0) return 2;
        for (unsigned k = i; k < t->entry[i].end; ++k) t->entry[k].node = 0;
        return 1;
    }
    return 0;
}

#endif

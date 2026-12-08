// Host test of the base's op1f_read_part (module/build_b63_read_part.cpp, base 63): a part read from an offset, fewer
// bytes at the file's end and none past it, the frame's allowance of OP1F_READ_PART_FRAME bytes a pack summed over its
// calls and renewed at the next frame, two packs' allowances apart, the refusals (not the pack's frame, the disk mode,
// too large, no buffer, no file, a bad name), a failed seek or read said and answered OP1F_FAILED, every open closed.
//   em++ -std=c++17 -DOP1F_HOST -I module tools/tests/host/read_part_test.cpp -o <out>.js && node <out>.js
// tools/tests/test_read_part.py runs it.
#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "build_r6e_card.h"

typedef unsigned int u32;
static int lines;
extern "C" void op1f_log(int, const char*, int, const char* format, ...) { ++lines; (void)format; }

// The disk: one file of 600,000 bytes, byte i = i * 7 + 3.
static unsigned char file_bytes[600000];
static const char FILE_PATH[] = "user/pf/kits/bank.p00";
static int opens, closes, pos, fail_seek, fail_read;
static volatile unsigned mock_disk_open;
static int mock_file_size(const char* path) { return strcmp(path, FILE_PATH) == 0 ? (int)sizeof file_bytes : -1; }
static int mock_file_open(const char* path, const char*) { if (strcmp(path, FILE_PATH)) return -1; ++opens; pos = 0; return 5; }
static int mock_file_close(int d) { if (d == 5) ++closes; return 0; }
static int mock_file_seek(int d, u32 lo, u32 hi, int from) { if (d != 5 || hi || from) return -1; pos = fail_seek ? 0 : (int)lo; return pos; }
static int mock_file_read(void* b, int size, int count, int d) {
    if (d != 5 || size != 1) return 0;
    int n = count;
    if (pos + n > (int)sizeof file_bytes) n = (int)sizeof file_bytes - pos;
    if (fail_read) n /= 2;
    memcpy(b, file_bytes + pos, (size_t)n);
    pos += n;
    return n;
}

// The cards unit and op1f_path: two packs in slots 0 and 1, folder 0 "kits"; the frame the clock says.
static Op1fCard card_a, card_b;
static u32 calling, now_ms;
extern "C" int op1f_cards_slot(const Op1fCard* c) { return c == &card_a ? 0 : c == &card_b ? 1 : -1; }
extern "C" u32 op1f_cards_calling() { return calling; }
extern "C" unsigned op1f_ms() { return now_ms; }
extern "C" int op1f_path(const Op1fCard*, unsigned folder, const char* name, char* out, unsigned room) {
    if (folder != 0) return OP1F_NO_FOLDER;
    if (name && (!*name || strchr(name, '/'))) return OP1F_BAD_NAME;
    int n = name ? snprintf(out, room, "user/pf/kits/%s", name) : snprintf(out, room, "user/pf/kits");   // no name: the folder's own path, as the base's does
    return n < (int)room ? n : OP1F_TOO_LARGE;
}

#include "../../../module/build_b63_read_part.cpp"

static int failures;
#define CHECK(c) do { if (!(c)) { ++failures; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
static unsigned char buf[OP1F_READ_PART_FRAME + 16];
static bool same(u32 offset, u32 n) { for (u32 i = 0; i < n; ++i) if (buf[i] != file_bytes[offset + i]) return false; return true; }

int main() {
    for (u32 i = 0; i < sizeof file_bytes; ++i) file_bytes[i] = (unsigned char)(i * 7u + 3u);
    calling = 1; now_ms = 100;
    // A part from an offset.
    CHECK(op1f_read_part(&card_a, 0, "bank.p00", 1000, buf, 4096) == 4096 && same(1000, 4096));
    // The frame's allowance: 256 KiB a pack a frame, all calls together.
    CHECK(op1f_read_part(&card_a, 0, "bank.p00", 0, buf, OP1F_READ_PART_FRAME - 4096) == OP1F_READ_PART_FRAME - 4096 && same(0, OP1F_READ_PART_FRAME - 4096));
    CHECK(op1f_read_part(&card_a, 0, "bank.p00", 0, buf, 1) == OP1F_NOT_NOW);
    int before = opens;
    now_ms = 117;                                                   // the next frame
    CHECK(op1f_read_part(&card_a, 0, "bank.p00", 300000, buf, OP1F_READ_PART_FRAME) == OP1F_READ_PART_FRAME && same(300000, OP1F_READ_PART_FRAME));
    CHECK(opens == before + 1);
    // Another pack's allowance is its own.
    calling = 2;
    CHECK(op1f_read_part(&card_b, 0, "bank.p00", 0, buf, 1000) == 1000);
    calling = 1;
    // The file's end: fewer, then none.
    now_ms = 134;
    CHECK(op1f_read_part(&card_a, 0, "bank.p00", 599000, buf, 4096) == 1000 && same(599000, 1000));
    CHECK(op1f_read_part(&card_a, 0, "bank.p00", 600000, buf, 4096) == 0);
    CHECK(op1f_read_part(&card_a, 0, "bank.p00", 700000, buf, 4096) == 0);
    // Refusals.
    CHECK(op1f_read_part(&card_a, 0, "bank.p00", 0, buf, OP1F_READ_PART_FRAME + 1) == OP1F_TOO_LARGE);
    CHECK(op1f_read_part(&card_a, 0, "bank.p00", 0, 0, 16) == OP1F_TOO_LARGE);
    CHECK(op1f_read_part(&card_a, 0, "none.p00", 0, buf, 16) == OP1F_NO_FILE);
    CHECK(op1f_read_part(&card_a, 0, "a/b", 0, buf, 16) == OP1F_BAD_NAME);
    CHECK(op1f_read_part(&card_a, 0, 0, 0, buf, 16) == OP1F_BAD_NAME);            // no name: never the folder itself
    CHECK(op1f_read_part(&card_a, 3, "bank.p00", 0, buf, 16) == OP1F_NO_FOLDER);
    CHECK(op1f_read_part(0, 0, "bank.p00", 0, buf, 16) == OP1F_NO_FOLDER);
    calling = 2;
    CHECK(op1f_read_part(&card_a, 0, "bank.p00", 0, buf, 16) == OP1F_NOT_NOW);   // not pack a's frame
    calling = 1;
    mock_disk_open = 1;
    CHECK(op1f_read_part(&card_a, 0, "bank.p00", 0, buf, 16) == OP1F_NOT_NOW);
    mock_disk_open = 0;
    // A seek or read that fails: said, OP1F_FAILED, the file closed.
    now_ms = 150;
    lines = 0;
    fail_seek = 1;
    CHECK(op1f_read_part(&card_a, 0, "bank.p00", 5000, buf, 16) == OP1F_FAILED && lines == 1);
    fail_seek = 0; fail_read = 1;
    CHECK(op1f_read_part(&card_a, 0, "bank.p00", 5000, buf, 16) == OP1F_FAILED && lines == 2);
    fail_read = 0;
    CHECK(opens == closes);
    printf(failures ? "%d failure(s)\n" : "all read part cases passed\n", failures);
    return failures ? 1 : 0;
}

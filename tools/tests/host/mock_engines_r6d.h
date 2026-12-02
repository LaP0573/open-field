// Base 48: the PC's stand-ins for the engines unit (module/build_r6d_engines.cpp), included by the unit itself when it
// is compiled with OP1F_HOST, in place of the firmware's addresses. The harness tools/tests/host/engines_room_test.cpp
// defines them: the firmware's memory as the few words and bytes the room of the engines' sounds reads (the two
// counting bytes, the two totals, the first eight bytes of the check before a user sound is added), the masks as a
// count, the firmware's count of the user sounds, its look for content/op1.classic, the check itself, and a file size
// that finds no file. Every other function of the firmware's stops the run when it is called: the harness runs the
// unit's room alone. Nothing here holds a byte of the firmware.
#ifndef OP1F_MOCK_ENGINES_R6D_H
#define OP1F_MOCK_ENGINES_R6D_H

unsigned int mock_rd32(unsigned int address);
unsigned int mock_rd16(unsigned int address);
unsigned int mock_rd8(unsigned int address);
void mock_wr32(unsigned int address, unsigned int value);
unsigned int mock_cycles();
unsigned int mock_mask();
void mock_unmask(unsigned int was);

#ifdef OP1F_ENGINES_R6_UNIT
void mock_room_pick(unsigned id, unsigned slot);
void mock_knob_set(unsigned record, const unsigned* words);
unsigned mock_engine_screen(unsigned type);
unsigned mock_engine_cursor(unsigned slot, unsigned char* found);
const void* mock_json_member(const void* value, const char* key);
unsigned mock_json_size(const void* value);
const void* mock_json_element(const void* value, unsigned index);
void mock_json_make(void* value, int kind);
void* mock_json_place(void* value, const char* key);
void* mock_json_append(void* array, const void* value);
void* mock_json_assign(void* to, const void* from);
void mock_json_destroy(void* value);
void mock_json_text(void* value, const char* text);
void mock_json_number(void* value, int number);
int mock_json_int(const void* value);
int mock_file_size(const char* path);
int mock_is_folder(const char* path);
int mock_make_folders(const char* path);
int mock_open(const char* path, const char* mode);
int mock_read(void* buffer, unsigned size, unsigned count, int handle);
int mock_write(const void* data, unsigned size, unsigned count, int handle);
void mock_close(int handle);
int mock_rename(const char* from, const char* to);
void* mock_dir_open(const char* path);               // R36
void* mock_dir_next(void* handle);
int mock_dir_close(void* handle);
int mock_user_sounds();
unsigned int mock_classic();
unsigned int mock_may_add();

#define RD32(a) mock_rd32((unsigned int)(a))
#define RD16(a) mock_rd16((unsigned int)(a))
#define RD8(a) mock_rd8((unsigned int)(a))
#define WR32(a, v) mock_wr32((unsigned int)(a), (unsigned int)(v))
#define MASK_OFF(mask) ((void)((mask) = mock_mask()))
#define MASK_ON(mask) mock_unmask(mask)
#define BARRIER() ((void)0)
static inline unsigned int cycles_now() { return mock_cycles(); }

#define STOCK_KNOB_SET mock_knob_set
#define STOCK_ENGINE_SCREEN mock_engine_screen
#define STOCK_ENGINE_CURSOR mock_engine_cursor
#define STOCK_JSON_MEMBER mock_json_member
#define STOCK_JSON_SIZE mock_json_size
#define STOCK_JSON_ELEMENT mock_json_element
#define STOCK_JSON_MAKE mock_json_make
#define STOCK_JSON_PLACE mock_json_place
#define STOCK_JSON_APPEND mock_json_append
#define STOCK_JSON_ASSIGN mock_json_assign
#define STOCK_JSON_DESTROY mock_json_destroy
#define STOCK_JSON_TEXT mock_json_text
#define STOCK_JSON_NUMBER mock_json_number
#define STOCK_JSON_INT mock_json_int
#define STOCK_FILE_SIZE mock_file_size
#define STOCK_IS_FOLDER mock_is_folder
#define STOCK_MAKE_FOLDERS mock_make_folders
#define STOCK_OPEN mock_open
#define STOCK_READ mock_read
#define STOCK_WRITE mock_write
#define STOCK_CLOSE mock_close
#define STOCK_RENAME mock_rename
#define STOCK_DIR_OPEN mock_dir_open
#define STOCK_DIR_NEXT mock_dir_next
#define STOCK_DIR_CLOSE mock_dir_close
#define STOCK_USER_SOUNDS mock_user_sounds
#define STOCK_CLASSIC mock_classic
#define STOCK_MAY_ADD mock_may_add
#define ROOM_PICK mock_room_pick
#endif

#endif

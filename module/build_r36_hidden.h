// Step R36: the sounds' folder of an engine pack taken off, left out of the sound list. What the engines unit
// (module/build_r6d_engines.cpp, which writes an engine's sounds and their record) and the hidden-folders unit
// (module/build_r36_hidden.cpp, which reads the records when the unit walks its sound folders) share. Included after a
// card header, which defines OP1F_NAMED.
//
// The record user/pf/.sounds-<engine>: the sounds the base wrote into user/synth_presets/<engine>/, a folder the base
// made (its line in user/pf/.engines holds MADE 1). Written whole by the engines unit, from the display thread, once
// every sound of the pack's version is in the folder; read by the hidden-folders unit while that engine is not
// registered, so that the folder is left out of the sound list only while every sound in it is one the base wrote.
// The store user/pf/.engines keeps its format: an older base reads it as before and never reads a record. Text:
//   the first line  the pack's version the record was made at, in hexadecimal, as the store's lines hold it
//   every other     SIZE CRC NAME: the file's size in bytes (decimal), the CRC-32 of its bytes (zlib's, eight lowercase
//                   hexadecimal digits), and its name without ".json" (1 to 23 characters)
// At most OP1F_RECORD_LINES lines after the first, each ending in a newline. A record that does not read whole is taken
// as no record: its folder stays in the sound list.
#ifndef OP1F_R36_HIDDEN_H
#define OP1F_R36_HIDDEN_H

#ifndef OP1F_NAMED
#error "include a card header before build_r36_hidden.h"
#endif

#define OP1F_RECORD_PREFIX "user/pf/.sounds-"
enum { OP1F_RECORD_LINES = 64, OP1F_RECORD_NAME = 24 };

// zlib's CRC-32, a piece at a time: crc = 0xffffffff, then crc = op1f_crc32_add(crc, bytes, n) for each piece, and the
// value is crc ^ 0xffffffff (op1f_sample_crc8 of module/build_r17_sample.h is the same for eight bytes).
static inline unsigned op1f_crc32_add(unsigned crc, const unsigned char* bytes, unsigned n) {
    for (unsigned i = 0; i < n; ++i) {
        crc ^= bytes[i];
        for (unsigned k = 0; k < 8u; ++k) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    return crc;
}

// From the engines unit, for any thread: 1 once this start's first read of the unit's catalog has looked for the packs'
// engines (and registered them, or found none); 1 when an engine of that name is registered at this start. Both read
// words the catalog read sets before the start's walk of the sound folders, and never changes after.
extern "C" int op1f_engines_known() OP1F_NAMED("op1f_engines_known");
extern "C" int op1f_engines_is_registered(const char* name) OP1F_NAMED("op1f_engines_is_registered");

#endif

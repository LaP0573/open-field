// The crumb: which call into a pack was running when the unit last stopped answering.
//
// A freeze leaves no line in the log. So a few words are kept in a place nothing of the firmware or the base writes:
// the last 64 KiB block of the OS heap's reserve (module/build_r31_heap.cpp gives that block up). Each word is stored
// with its complement behind it, so a word half kept after the power switch is told from a whole one. Two stores a
// word, no mask, any thread: each word has one writer (the display thread, the audio thread, or the calls' record).
// At the first frame of the next start the cards unit says what it finds (crumb lines) and makes the place new.
// Whether the memory keeps its contents across the owner's restart is for the unit to show: a start with no valid
// crumb says so too.
#pragma once
enum {
    CRUMB_MAGIC, CRUMB_FRAME, CRUMB_MS, CRUMB_SCREEN,
    CRUMB_FRAME_CALL,                   // the display thread: slot + 1 while a card's frame function runs, 0 between
    CRUMB_AUDIO,                        // the audio thread: CRUMB_AUDIO_... << 16 | slot + 1 inside a stage, effect or engine
    CRUMB_CALL_IN, CRUMB_CALL_OUT,      // tick, key, run, octave, input, listen, shown: (kind + 1) << 16 | slot + 1, the last begun and the last ended
    CRUMB_EVENT, CRUMB_EVENT_FRAME,     // the base's own last step: CRUMB_PAGE_... << 16 | slot + 1, and its frame
    CRUMB_WORDS
};
enum { CRUMB_MAGIC_WORD = 0x43524d42, CRUMB_AUDIO_STAGE = 1, CRUMB_AUDIO_EFFECT = 2, CRUMB_AUDIO_ENGINE = 3,
       CRUMB_PAGE_OPENED = 1, CRUMB_PAGE_CLOSED = 2 };
// op1f_crumb_on: 0 from the start until the cards unit has read what the run before left (its first frame): until then
// nothing is stored, so that this run's first calls do not write over it.
#if defined(__bfin__) || defined(__BFIN__) || defined(__ADSPBLACKFIN__)
#define CRUMB_AT ((volatile unsigned*)0x8bff0000u)
extern "C" volatile unsigned op1f_crumb_on asm("op1f_crumb_on");   // the cards unit's (module/build_r6d_cards.cpp)
#else
static unsigned crumb_host[2 * CRUMB_WORDS];                // the PC's tests: a place of the file's own
#define CRUMB_AT ((volatile unsigned*)crumb_host)
static volatile unsigned op1f_crumb_on = 1;
#endif
static inline __attribute__((always_inline)) void crumb_put(unsigned word, unsigned value) {
    volatile unsigned* p = CRUMB_AT + 2u * word;
    p[0] = value;
    p[1] = ~value;
}
static inline __attribute__((always_inline)) void crumb_set(unsigned word, unsigned value) {
    if (op1f_crumb_on) crumb_put(word, value);
}
// 1 and the word when it is whole
static inline int crumb_get(unsigned word, unsigned* value) {
    volatile unsigned* p = CRUMB_AT + 2u * word;
    unsigned v = p[0];
    *value = v;
    return p[1] == ~v;
}

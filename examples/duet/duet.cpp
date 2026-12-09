// The example pack `duet`: the base's extra sounds (base 59, mark op1f_extra_1; module/build_r6e_card.h, the part
// "extra sounds"), played from the notes heard (level 5). It changes no place of the firmware and names no address of it.
//
// What the owner meets:
//   while the unit is on the synth, every note played sounds three times: on the sound the unit is on, as always;
//     an octave lower on the next synth sound (sound 3 when the unit is on sound 2; sound 1 after sound 8); and as
//     a hit of the drum's first sound, its first key (note 53). When the key comes up, both extras end too, and
//     when the unit changes sound while the key is held (its own note ends then), they end with it;
//   on the drum, nothing changes: duet leaves the drum's notes alone;
//   no page, no keys, no folder: it is on while it is installed.
//
// What it shows of the interface:
//   - the names of the part declared as weak names, so that the pack runs on an older base too: there the mark
//     op1f_extra_1 is 0, and duet writes one line and plays nothing;
//   - joining from the frame function, every frame until the base answers 1;
//   - op1f_extra_note_on and op1f_extra_note_off called from the notes heard, which may come on the audio thread;
//   - a note off sent where its note on went, even when the unit changed sound in between;
//   - the doubles of a note begun on a sound the unit has left ended by the frame function, for the notes heard tell
//     no end of it, or one with another number;
//   - the lost notes read back (op1f_extra_lost) and told on the log in plain words;
//   - what is free (op1f_extra_state) read as single words.
//
// The threads. duet_note comes on whatever thread asks for the note, the audio thread among them: it calls only
// op1f_extra_note_on and op1f_extra_note_off, reads single words of the state record and writes single bytes of its
// own table. It writes no line and waits for nothing. duet_frame comes on the display thread: it joins, ends the
// doubles of the notes begun on a sound the unit has left, reads the lost notes and writes every line.
//
// A sound is one number for the base: 0 to 7 the synth's sounds 1 to 8, 8 to 15 the drum's sounds 1 to 8.

#include "build_r6e_card.h"

typedef unsigned int u32;
typedef unsigned char u8;

// The part's names again, as weak names: on a base without the part each one's address is 0. Nothing of the part is
// called before the frame function has seen the mark and every name it uses.
extern "C" const char op1f_extra_1 OP1F_NAMED("op1f_extra_1") __attribute__((weak));
extern "C" int op1f_extra_join(const Op1fCard* card) OP1F_NAMED("op1f_extra_join") __attribute__((weak));
extern "C" int op1f_extra_note_on(const Op1fCard* card, unsigned sound, unsigned note, unsigned velocity) OP1F_NAMED("op1f_extra_note_on") __attribute__((weak));
extern "C" int op1f_extra_note_off(const Op1fCard* card, unsigned sound, unsigned note) OP1F_NAMED("op1f_extra_note_off") __attribute__((weak));
extern "C" int op1f_extra_lost(const Op1fCard* card, Op1fExtraLost* out) OP1F_NAMED("op1f_extra_lost") __attribute__((weak));
extern "C" const volatile Op1fExtraState* op1f_extra_state(void) OP1F_NAMED("op1f_extra_state") __attribute__((weak));

// The pack's own card, written by tools/pack_build.py from its recipe.
extern "C" const Op1fCard op1f_card_duet OP1F_NAMED("op1f_card_duet");

enum { SYNTH = 0, SYNTH_SOUNDS = 8, DRUM_FIRST = 8, DRUM_KEY = 53, OCTAVE = 12, NOTES = 128 };
enum { FRAME_LEVEL_4 = 40, NOTE_LEVEL_5 = 24, LOST_READS = 16, SAY_MS = 1000 };
enum { DOUBLED = 0x0f, DRUM = 0x10, BEGUN = 5 };         // a byte of the table: the doubled note's sound + 1, the drum's hit, and
                                                         // from bit BEGUN the synth sound the unit was on when the note began

static const char LOG_FILE[] = "op1f/duet.cpp";          // the log shows "duet"

// The reasons a note was lost (Op1fExtraLost.why), in words. A table of text, not of pointers: the pack holds no
// table of addresses.
static const char WHY[13][48] = {
    "for no reason given",
    "the base's list of waiting notes was full",
    "that sound plays no notes",
    "that sound's pack engine already plays",
    "the unit is on that sound",
    "that extra holds 32 notes",
    "the unit has no memory left for that sound",
    "that sound's pack engine is gone or has no room",
    "the extras' memory was not there yet",
    "the sound block had no room for it",
    "every extra is taken",
    "packs are being installed",
    "that sound was loaded or changed",
};

// Written by the frame function only, read by duet_note as single words.
static volatile u32 joined;                              // op1f_extra_join answered 1: the extras may be played
static const volatile Op1fExtraState* volatile extras;   // the base's record of what is free

// By note number: where its doubles went, so that the note off goes where the note on went, and the sound the unit was
// on. Written by duet_note a byte at a time, and cleared by the frame function inside a section of op1f_mask.
static volatile u8 sent[NOTES];
static volatile u8 drum_velocity = 100;                  // the last hit's velocity, for a hit begun again

// The frame function's own.
static struct {
    u32 started, silent;
    u32 free_said, said_ms, free_known;
} state;

// ---------------------------------------------------------------- the notes heard (any thread)

// Notes come on more than one thread: the keys of the keyboard (the audio thread among them), MIDI, and the
// sequencers' threads. One of them may stop another anywhere inside duet_note, so the drum's hit, which every note
// held shares, follows two orders:
//   - a note marks itself in `sent` as a holder of the hit BEFORE it sends the hit's note on, so that a note ending on
//     another thread meanwhile sees a holder and leaves the hit on;
//   - a note that ends and finds no other holder sends the hit's note off, and THEN looks once more: a note that
//     marked itself in between may have sent its note on before this note off, so the hit is begun again for it.
// A note that marks itself after that second look sends its note on after the note off: the hit sounds.

// Whether any note holds the drum's hit.
static u32 drum_held() {
    for (u32 i = 0; i < (u32)NOTES; ++i) {
        if (sent[i] & DRUM) return 1;
    }
    return 0;
}

// The drum's hit ended when no note holds it, and begun again when one took it meanwhile (see the orders above).
static void drum_let_go() {
    if (drum_held()) return;                              // another note still holds the hit
    (void)op1f_extra_note_off(&op1f_card_duet, DRUM_FIRST, DRUM_KEY);
    if (drum_held()) (void)op1f_extra_note_on(&op1f_card_duet, DRUM_FIRST, DRUM_KEY, drum_velocity);
}

// The doubles of one note ended: its octave on the sound it went to, and the drum's hit once no other note holds it.
static void end_doubles(u32 note) {
    u32 was = sent[note];
    if (!was) return;
    sent[note] = 0;
    if (was & DOUBLED) (void)op1f_extra_note_off(&op1f_card_duet, (was & DOUBLED) - 1u, note - OCTAVE);
    if (was & DRUM) drum_let_go();
}

// Every note the instrument is asked for, before it plays. A note that ends ends the doubles it began, whatever the
// unit is on now. A note that begins while the unit is on the synth begins its two doubles (a note begun again before
// it ended, a MIDI note twice, ends its old doubles first); one that begins while the unit is on the drum, or on
// neither, is left alone: it starts nothing and ends nothing. A note begun on a sound the unit has left is ended by
// the frame function (end_elsewhere).
extern "C" void duet_note(const Op1fNote* e) OP1F_NAMED("duet_note");
extern "C" void duet_note(const Op1fNote* e) {
    if (e->bytes < (u32)NOTE_LEVEL_5 || e->note >= (u32)NOTES || !joined) return;
    u32 note = e->note;
    if (e->what != (u32)OP1F_NOTE_BEGINS) {
        end_doubles(note);
        return;
    }
    if (e->host != (u32)SYNTH) return;
    end_doubles(note);
    const volatile Op1fExtraState* s = extras;
    int live = s->live;
    if (live < 0 || live >= SYNTH_SOUNDS) return;         // the base sees the unit elsewhere: nothing doubled
    u32 next = ((u32)live + 1u) & (SYNTH_SOUNDS - 1);     // the next synth sound, sound 8 wrapping to sound 1
    u32 octave = note >= (u32)OCTAVE ? next + 1u : 0u;
    drum_velocity = (u8)e->velocity;
    u32 mark = octave | DRUM | ((u32)live << BEGUN);
    sent[note] = (u8)mark;                                // marked first: the orders above
    if (octave && !op1f_extra_note_on(&op1f_card_duet, next, note - OCTAVE, e->velocity)) {
        mark &= ~(u32)DOUBLED;
        sent[note] = (u8)(sent[note] & ~(u32)DOUBLED);    // refused: no octave to end
    }
    if (!op1f_extra_note_on(&op1f_card_duet, DRUM_FIRST, DRUM_KEY, e->velocity)) {
        mark &= ~(u32)DRUM;
        sent[note] = (u8)(sent[note] & ~(u32)DRUM);       // refused: this note holds no hit, and the hit is let go if
        // another note's end passed it by meanwhile. With no note of duet's holding it, the note off may end a hit another
        // pack shares on that key: the example accepts it, for a refused hit is rare and a hit cut short is all it costs.
        drum_let_go();
    }
    // The second look: the frame function (end_elsewhere, the unit gone to another sound) or this note's end on another
    // thread may have taken the mark and sent the note offs before these note ons. Then they are sent again, after them.
    unsigned masked = op1f_mask();
    u32 still = sent[note];
    op1f_unmask(masked);
    if (still == mark) return;
    if (mark & DOUBLED) (void)op1f_extra_note_off(&op1f_card_duet, next, note - OCTAVE);
    if (mark & DRUM) drum_let_go();
}

// ---------------------------------------------------------------- the frame function (the display thread)

// A sound's words: "synth sound 2", "drum sound 1".
static const char* instrument(u32 sound) { return sound < (u32)SYNTH_SOUNDS ? "synth" : "drum"; }
static u32 number(u32 sound) { return (sound & (SYNTH_SOUNDS - 1)) + 1u; }

// The doubles of every note begun while the unit was on another sound than `live`, ended. The unit's own note ends
// when the unit changes sound, and the notes heard do not say so: a key held meanwhile comes up with no note at all on
// the drum, and on another synth sound with that sound's own octave in its number, which finds nothing in the table.
// Each byte is read and cleared inside a section of op1f_mask, so that no note of duet's comes between; the note offs
// follow, outside it.
static void end_elsewhere(int live) {
    for (u32 i = 0; i < (u32)NOTES; ++i) {
        u32 was = sent[i];
        if (!was || (was >> BEGUN) == (u32)live) continue;
        unsigned masked = op1f_mask();
        was = sent[i];
        if (was && (was >> BEGUN) != (u32)live) sent[i] = 0;
        else was = 0;
        op1f_unmask(masked);
        if (was & DOUBLED) (void)op1f_extra_note_off(&op1f_card_duet, (was & DOUBLED) - 1u, i - OCTAVE);
        if (was & DRUM) drum_let_go();
    }
}

// Every lost note the base told, a line each.
static void say_lost() {
    Op1fExtraLost r;
    for (u32 i = 0; i < (u32)LOST_READS; ++i) {
        if (!op1f_extra_lost(&op1f_card_duet, &r)) return;
        u32 why = r.why < 13u ? r.why : 0u;
        if (r.how == (u32)OP1F_EXTRA_MISSED)
            op1f_log(2, LOG_FILE, 3, "duet: some lost notes were not told in time: every note of duet's on the extras counts as ended");
        else
            op1f_log(3, LOG_FILE, 4, "duet: note %u on %s sound %u was %s: %s", (u32)r.note, instrument(r.sound), number(r.sound),
                     r.how == (u32)OP1F_EXTRA_REFUSED ? "refused" : "let go", WHY[why]);
    }
}

// Once a frame.
extern "C" void duet_frame(const Op1fFrame* now) OP1F_NAMED("duet_frame");
extern "C" void duet_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4 || state.silent) return;
    if (!state.started) {                                 // the first frame: is the part there?
        state.started = 1;
        if (&op1f_extra_1 == 0 || &op1f_extra_join == 0 || &op1f_extra_note_on == 0 || &op1f_extra_note_off == 0
            || &op1f_extra_lost == 0 || &op1f_extra_state == 0) {
            state.silent = 1;
            op1f_log(2, LOG_FILE, 1, "duet: this base has no extra sounds (base 59 on): duet stays silent");
            return;
        }
        extras = op1f_extra_state();                      // the same address always: asked once
    }
    if (!joined) {                                        // every frame until the base takes it
        if (op1f_extra_join(&op1f_card_duet) != 1) return;
        joined = 1;
        op1f_log(3, LOG_FILE, 2, "duet: on: each synth note doubled an octave lower on the next synth sound, with drum sound 1");
    }
    end_elsewhere(extras->live);
    say_lost();
    u32 free = extras->free;                             // how many extras are free: a line when it changed, one a second at most
    if ((!state.free_known || free != state.free_said) && now->ms - state.said_ms >= (u32)SAY_MS) {
        state.free_known = 1;
        state.free_said = free;
        state.said_ms = now->ms;
        op1f_log(3, LOG_FILE, 5, "duet: %u of %u extras free", free, extras->most);
    }
}

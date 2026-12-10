// The example pack thump: a drum engine that sounds (base 63, docs/drum-engine.md, "A drum engine that sounds"). It
// names no address of the unit's and changes no place of the firmware.
//
// What the owner meets: `thump` in the drum's engine list (shift and T1 on a drum sound playing the drum sampler).
// Picked, the 24 keys play three synthesized drums, eight keys each, lower to higher: a kick whose pitch falls fast,
// a snare (a tone under noise), a hat (bright noise). Harder notes are louder. The drum sound's play mode (and its
// chokes), effect, level, LFOs and the sequencers work on it as on the drum sampler. T1 shows the base's blank page
// with the engine's name: the pack has no page of its own.
//
// How it plays. The base hands `render` one voice's block at a time on the audio thread: the key struck, the note's
// velocity, its pitch step (the drum sound's tuning, 2^27 its own speed), what happened since the last block (begun,
// let go, cut, handed over fresh) and 64 bytes of this voice's memory. A note begun sets the voice's drum up from its
// key; each block then renders 128 frames of one channel (the base puts them on both sides) and answers whether the
// voice still sounds: 0 once its envelope has died away, which frees the voice. A cut (the play mode's choke) fades
// the voice out within a block or two. Nothing is divided; no call, no line on the log.

#include "build_r6e_card.h"

typedef unsigned int u32;

enum { FRAMES = 128, KEYS = 24 };
enum { KICK = 0, SNARE = 1, HAT = 2 };

// A voice's memory: 64 bytes, laid out by the pack.
struct Voice { u32 phase, step, sweep, kind, env, fall, seed, last, amplitude, cutting, spare[6]; };
static_assert(sizeof(Voice) == 64, "the memory the recipe declares a voice");

// Pitch steps a frame at 88,200 frames a second, a whole cycle 2^32 (folded by the compiler: no float at run time).
#define STEP(hz) ((u32)((hz) * 4294967296.0 / 88200.0))
static const u32 KICK_STEPS[8] = {STEP(42), STEP(46), STEP(50), STEP(55), STEP(60), STEP(66), STEP(72), STEP(80)};
static const u32 SNARE_STEPS[8] = {STEP(150), STEP(165), STEP(180), STEP(195), STEP(210), STEP(230), STEP(250), STEP(270)};

// A sine of the phase, a whole cycle being 2^32: a parabola, -32768 to 32767.
static int sine(u32 phase) {
    int x = (int)phase >> 16;
    int a = x < 0 ? -x : x;
    int y = (x * (32768 - a)) >> 13;
    return y > 32767 ? 32767 : y;
}

static int noise(Voice* v) {                              // a 32-bit xorshift: -32768 to 32767
    u32 s = v->seed;
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    v->seed = s;
    return (int)s >> 16;
}

static void begin(Voice* v, u32 key, int velocity, u32 tune) {
    u32 k = key < (u32)KEYS ? key : (u32)KEYS - 1u, which = k & 7u;
    v->kind = k >> 3;
    v->phase = 0;
    v->seed = 0x9e3779b9u ^ (k * 0x85ebca6bu);
    v->last = 0;
    v->cutting = 0;
    v->env = 0x7fff0000u;                                 // Q31, full
    int level = velocity >> 16;                           // 0 to about 32,000
    if (level <= 0 || level > 32767) level = 32767;
    v->amplitude = (u32)level;
    u32 base = v->kind == (u32)KICK ? KICK_STEPS[which] : SNARE_STEPS[which];
    v->step = (base >> 8) * (tune >> 19);                 // the sound's tuning: 2^27 leaves the pitch as it is
    v->sweep = v->kind == (u32)KICK ? 1u : 0u;            // the kick's pitch falls with its envelope (below)
    v->fall = v->kind == (u32)KICK ? 13u + (which >> 2) : v->kind == (u32)SNARE ? 12u : 10u + (which >> 2);  // the envelope falls by 2^-fall a frame
}

extern "C" unsigned thump_render(const Op1fDrumVoiceBlock* now) OP1F_NAMED("thump_render");
extern "C" unsigned thump_render(const Op1fDrumVoiceBlock* now) {
    int* out = now->out;
    Voice* v = (Voice*)now->state;
    if (v == 0 || now->bytes < sizeof(Op1fDrumVoiceBlock)) {
        for (u32 k = 0; k < (u32)FRAMES; ++k) out[k] = 0;
        return 0;
    }
    if (now->events & (u32)OP1F_VOICE_FRESH) v->env = 0;  // handed over: nothing sounds until a note begins
    if (now->events & (u32)OP1F_VOICE_BEGINS) begin(v, now->key, now->velocity, now->step ? now->step : 1u << 27);
    if (now->events & (u32)OP1F_VOICE_CUT) v->cutting = 1;
    u32 fall = v->cutting ? 5u : v->fall;
    for (u32 k = 0; k < (u32)FRAMES; ++k) {
        int s;
        if (v->kind == (u32)KICK) {
            u32 bend = v->sweep ? (v->env >> 27) : 0u;    // 0 to 15: up to 15/16 above the key's pitch at the start
            s = sine(v->phase);
            v->phase += v->step + (v->step >> 4) * bend;
        } else if (v->kind == (u32)SNARE) {
            s = (sine(v->phase) >> 1) + (noise(v) >> 1);
            v->phase += v->step;
        } else {
            int n = noise(v);
            s = (n - (int)v->last) >> 1;                  // a first difference: the high end of the noise
            v->last = (u32)n;
        }
        int e = (int)(v->env >> 16);                      // Q15
        int y = (s * e) >> 15;
        y = (y * (int)v->amplitude) >> 15;
        out[k] = (int)((u32)y << 15);                     // half of full scale at most: room for the effect
        v->env -= v->env >> fall;
    }
    return v->env > 0x00080000u ? 1u : 0u;                // about -72 dB: the voice is free
}

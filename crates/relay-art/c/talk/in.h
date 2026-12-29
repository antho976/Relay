// What the files of this part share among themselves.
#pragma once
#include "talk/talk.h"

uint32_t star_in_letter(const char **p, const char *end);
bool is_alpha(uint32_t c), is_numeric(uint32_t c), is_space(uint32_t c);           // star/text.c
Ids talk_letters(Mem *m, Text t);
Ids talk_small(Mem *m, Ids t);                               // all in small letters, as Rust's `to_lowercase` has it
bool talk_large(uint32_t c);

/// The mouths of speech. M_TH is said as M_TDN on a face of few shapes, whose tongue does not come out.
enum { M_REST, M_AA, M_EH, M_IH, M_OH, M_OO, M_ER, M_MBP, M_FV, M_L, M_TDN, M_SZ, M_SH, M_KG, MOUTHS, M_TH = MOUTHS, NO_MOUTH };
/// A sound that is said: from and to, which mouth, how hard.
typedef struct { double from, to; int m; float hard; } Said;
LIST(Said, Saids);
static inline float quick(float x) { x = withinf(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
static inline double at_frame(const Clip *c, size_t i) { return (double)i / (double)c->fps; }
static inline void raise_to(Clip *c, size_t i, size_t shape, float much) { if (i < c->morphs.n && shape < c->morphs.p[i].n) { float *x = &c->morphs.p[i].p[shape]; *x = mostf(*x, withinf(much, 0.f, 1.f)); } }

// face.c
size_t talk_bone(Mem *m, const Figure *f, const char *name);
Saids talk_said(Mem *m, Text text, double from, const double *to);      // a text's sounds in time, from .05 s after `from`; `to`: when it has ended, or NULL
void talk_blink(const Clip *c, Ats lids, double at, float much);
bool talk_aim(NearAsk near, Mem *m, const Figure *f, Clip *c, const RSpot *at, double from, double to, double fade, float much, uint64_t seed, const char **why);
const char *talk_none(Mem *m, const Figure *f, const char *want);

// close.c: a face with the 52 shapes of face capture
bool talk_close(const Figure *f);
Ats talk_also(Mem *m, const Figure *f, const char *name);    // one of the nine old shapes, as those of such a face
size_t talk_less(Mem *m, const Figure *f, const char *name, float *by);       // the old shape nearest to one of the 52, and how much of it; NO_BONE: none
/// A feeling by its place in talk_FEELINGS, on a face of the 52, or one of the later eighteen on any.
bool talk_mood(Mem *m, const Figure *f, Clip *c, size_t which, float much, double from, double to, double fade, uint64_t seed);
void talk_speak(Mem *m, const Figure *f, Clip *c, Saids said, float much);
/// The look of one eye by its shapes, and what is left for its bone to turn: to its body's left and up, in degrees.
Quat talk_look(Clip *c, const Figure *f, size_t frame, bool left, float yaw, float up);
bool talk_hears(NearAsk near, Mem *m, const Figure *f, Clip *c, const RFaceAct *a, const char **why);

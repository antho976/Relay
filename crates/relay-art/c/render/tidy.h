// What the files of a film's cleaning have among themselves (render/clean.c, tidy_many.h).
#pragma once
#include "render/shoot.h"

/// A film's numbers each in a list of its own, so that many pixels beside each other are worked out at once: rows of `stride`, the picture TIDY_EDGE in from the left, nothing round it.
/// TIDY_IS: all ones, as bits, where a pixel of the picture is; TIDY_THERE: where it has something in it too, a thing or light. TIDY_LEAN: its normal, and half of how dull it is.
/// TIDY_LIGHT: light with its colour divided out, how much is clear, and the noise of the light. TIDY_SHADE: how much of the floor's light gets there, and the noise of that; TIDY_FLOOR: all ones
/// where there is a floor. TIDY_NEAR: the noise of both as those round a pixel have it. TIDY_STRAY: how far
/// a pixel's colour leads astray (tidy_steps.h). TIDY_NEXT: what a step makes of the colour, or of the light and the shade.
enum { TIDY_IS, TIDY_THERE, TIDY_COLOR, TIDY_LEAN = TIDY_COLOR + 3, TIDY_UNSURE = TIDY_LEAN + 4, TIDY_HAIR = TIDY_UNSURE + 3, TIDY_CLEAR = TIDY_HAIR + 2, TIDY_BASE, TIDY_LUM = TIDY_BASE + 3, TIDY_LIGHT,
    TIDY_SHADE = TIDY_LIGHT + 5, TIDY_NEAR = TIDY_SHADE + 2, TIDY_FLOOR = TIDY_NEAR + 2, TIDY_WORK, TIDY_OVER = TIDY_WORK + 3, TIDY_STRAY = TIDY_OVER + 2, TIDY_NEXT, TIDY_LISTS = TIDY_NEXT + 7 };
/// As far as any pixel looks to its side, and as many more as go together.
enum { TIDY_EDGE = 32 + 16 };
/// `at`: where each list begins in `all`. `sparks`: of each row whether a speck is brought down in it. `hairs`: whether there is any hair. `step`, `level`: how far apart those looked at are.
typedef struct { const Film *f; int w, h; size_t stride; Floats all; size_t at[TIDY_LISTS]; Flags sparks; bool hairs; int step, level; int rest[60][2]; } Tidy;
static inline float *tidy_at(const Tidy *s, int list, int x, int y) { return s->all.p + SPOT(s->at, list) + (size_t)y * s->stride + (size_t)(TIDY_EDGE + x); }
/// The way hair goes at a pixel that is mostly hair of one way.
bool tidy_strand(const Tidy *s, int x, int y, float way[2]);
/// One pixel by itself, where it goes otherwise than those beside it: a speck brought down, and hair evened out along itself.
void tidy_speck(const Tidy *s, int x, int y);
void tidy_along(const Tidy *s, int x, int y, const float way[2]);

typedef enum { TIDY_UNSURES, TIDY_SETTLES, TIDY_BEGINS, TIDY_STRAYS, TIDY_SPECKS, TIDY_SHARES, TIDY_WORKS, TIDY_NEARS, TIDY_EVENS } TidyStep;
/// A step of it, rows `from` to `to`: eight pixels at a time by any processor, eight by one with AVX2 and FMA, sixteen by one with AVX-512. The same bits from all three.
typedef void (*TidyRows)(const Tidy *s, TidyStep step, int from, int to);
void tidy_rows_plain(const Tidy *s, TidyStep step, int from, int to);
void tidy_rows_wide(const Tidy *s, TidyStep step, int from, int to);
void tidy_rows_broad(const Tidy *s, TidyStep step, int from, int to);
/// `expf` of numbers not over 0, as each of them works it out, to hold against the system's own.
void tidy_exp_wide(const float *from, float *to, size_t n);
void tidy_exp_broad(const float *from, float *to, size_t n);
/// The widest this processor has whose `expf` says what the system's does.
TidyRows tidy_rows(void);
/// `shoot_cleaned` by one of them.
void tidy_film(Mem *out, const Film *f, TidyRows by, unsigned threads, V3s *light, Floats *clear, V2s *shade);

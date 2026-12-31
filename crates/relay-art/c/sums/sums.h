// The sums that every maker's own code is full of, on arrays of places as numpy has them: noise, cells, distances to strokes, outlines and ellipsoids, and
// two fields that flow into one. relay_art.py loads this part by itself, as a small library (art/build.sh makes it, `relay-art door sums` writes it out),
// so that millions of places go through no file and no socket. It runs within the maker's own Python: it asks for no memory, prints nothing and never stops
// the program. What it cannot do it answers with a number, and relay_art.py has looked at all else before.
//
// What a place is answered depends on that place alone: not on the others asked with it, on their order, or on how many threads there are. To the bit: a
// skin (ra.surface) is open where a field says two things of one place. So nothing here may be fused, reordered or worked out from the middle of a lot.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef SUMS_ALONE
#define SUMS __attribute__((visibility("default")))
#else
#define SUMS
#endif
/// Raised when a call below changes: a relay_art.py of another day then says so instead of handing over the wrong things. The same number is in relay_art.py.
enum { SUMS_IS = 2 };
/// Farther than this no place may lie, nor may anything be larger.
#define SUMS_FAR 1e9

/// Places: `n` of `wide` numbers each, 2 or 3, floats or (`fine`) doubles.
typedef struct { const void *p; size_t n; uint32_t wide, fine, threads; } SumsAt;

SUMS uint32_t sums_is(void);
// Each answers -1, or the first place that is no number or lies too far.
SUMS int64_t sums_noise(const SumsAt *at, const double size[3], uint32_t octaves, double rough, uint32_t seed, uint32_t ridge, float *out);
SUMS int64_t sums_cells(const SumsAt *at, const double size[3], uint32_t seed, double jitter, float *near, float *next, float *which);

/// How many bytes of `room` the three below need for so many pieces, all threads together; whatever is in it. It begins at a whole 64 bytes.
SUMS size_t sums_room(size_t pieces, uint32_t threads);
/// Lines one behind another: `points` of three doubles each with a radius, line i from first[i] to first[i + 1]; melt: one a line. `room` is for as many
/// pieces as there are points. which, along, wide: all or none. up: NULL, or three a point, 1 long, not along the line: which way is over; the radius is then three a point, all
/// over 0: half of it across, over and under, and wide is the first of them.
SUMS int64_t sums_strokes(const SumsAt *at, const double *points, const double *radius, const double *up, const uint32_t *first, uint32_t lines, const float *melt, void *room, float *out, int32_t *which, float *along, float *wide);
/// Closed lines of two doubles a point; inside is what an odd number of them go round.
SUMS int64_t sums_outline(const SumsAt *at, const double *points, const uint32_t *first, uint32_t lines, void *room, float *out);
/// Middles, half axes, and turn, nine a ball: its columns are the ball's own axes; NULL: none is turned.
SUMS int64_t sums_balls(const SumsAt *at, const double *middle, const double *radius, const double *turn, uint32_t balls, const float *melt, void *room, float *out, int32_t *which);
/// The lesser of two, flowing into one (by their numbers alone: it swells by r / 6 where both are the same skin, which strokes and balls do not) where they are nearer than r. each: whether a, b and r have one a place (1) or one for all (0). -1, or the first that is no number.
SUMS int64_t sums_melt(const float *a, const float *b, const float *r, const uint32_t each[3], size_t n, uint32_t threads, float *out);

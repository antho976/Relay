// The sums that every maker's own code is full of, on arrays of places as numpy has them: noise, cells, distances to strokes, outlines and ellipsoids,
// two fields that flow into one, a smooth skin through points, and relief that is drawn on a form. relay_art.py loads this part by itself, as a small library (art/build.sh makes it, `relay-art door sums` writes it out),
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
enum { SUMS_IS = 8 };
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

/// The smoothest field that says what it is to say at `many` points, three doubles each: share of each times its distance cubed, summed, and even[0] + even[1..3] by the place.
/// What the shares are is worked out by who asks (numpy solves for them).
SUMS int64_t sums_through(const SumsAt *at, const double *point, const double *share, size_t many, const double even[4], float *out);

/// Relief: strokes that are drawn on a form, raised or cut, one after another. Lines as in sums_strokes, each at least two points and no two in a row in one place.
typedef struct {
    const double *points, *up;              // up: which way is out of the form, 1 long; NULL where places are flat
    const float *of;                        // five a point: half as wide, how high (below 0: cut), how high it lies on what is under it, how far it reaches into the form and out of it
    const uint32_t *first; uint32_t lines;
    const uint8_t *way;                     // one a line: a SUMS_WAY
    const uint32_t *flow;                   // one a line, for SUMS_FLOW alone: those of one number, over 0 and one behind another, run into each other where they meet
    const float *foot;                      // one a line: how wide and deep the groove along a raised one is; 0: none
    /// Sections: line i has rows[i] rows of columns[i] heights from from[i] on, from its left to its right and, row by row, from its beginning to its end.
    const float *section; const uint32_t *from, *rows, *columns;
} SumsRelief;
/// LAID covers what is under it and has a clean edge; ON and CUT add to it, cuts that cross no deeper than the deepest. FLOW adds too, and has hollows and crests in one section: where several of
/// one `flow` cross, hollows are as deep as the deepest and crests as high as the highest, or a little more where they are alike, so a fold goes on through the crest of another.
enum { SUMS_LAID, SUMS_ON, SUMS_CUT, SUMS_FLOW };
/// How far each place stands out. below: NULL, or one a place: only lines before that one are looked at. which (-1: none), along (from its beginning), side (-1 its left, 1 its right):
/// of the last stroke that is there; all or none. `room` is for as many pieces as there are points.
SUMS int64_t sums_relief(const SumsAt *at, const SumsRelief *of, const uint32_t *below, void *room, float *out, int32_t *which, float *along, float *side);

/// The nearest of `n` points, three doubles each, at least one and fewer than 2^31: laid out once in `tree`, sums_tree_room(n) bytes beginning at a whole 8, which has all of them in it and is asked as
/// often as one likes. which: its number, the lowest of those alike near; far: how far. -1, or the first place that is no number.
SUMS size_t sums_tree_room(size_t n);
SUMS void sums_tree(const double *points, size_t n, void *tree);
SUMS int64_t sums_nearest(const SumsAt *at, const void *tree, size_t n, int32_t *which, float *far);

/// A grid of numbers, many[0] of them in a row, rows many[1], layers many[2], `cell` metres from one to the next; no more than 2^31 in all.
typedef struct { uint32_t many[3], threads; double cell; } SumsGrid;
/// A skin drawn over what a grid holds, `in`, below 0 inside: where no ball of `ball` metres (one a place if `each`, else one for all) comes between two things, it goes straight over from
/// one to the other, hollow as that ball is round; what stands out stays as it is, nothing swells. out: about metres from the skin. The same on one thread and on many.
/// -1, or the first place that is no number, or whose ball is below 0 or over SUMS_BALL cells.
enum { SUMS_BALL = 24 };
SUMS size_t sums_skin_room(const SumsGrid *g, double most);
SUMS int64_t sums_skin(const SumsGrid *g, const float *in, const float *ball, uint32_t each, double most, void *room, float *out);
/// A grid evened: each number the mean of those round it, near ones more, `wide` cells to either side having most of it (over 0, no more than SUMS_BALL / 3.). What lies beyond the grid is as its edge.
/// All are held within -far and far first, so that what is far off says no more than that. room: as many floats as out. -1, or the first that is no number.
SUMS int64_t sums_evened(const SumsGrid *g, const float *in, double wide, float far, float *room, float *out);
/// What a grid says at places, smooth from one to the next: that of the 27 round each. from: where its first number stands. Places outside of it, less than one and a half cells within: untouched.
SUMS int64_t sums_within(const SumsAt *at, const SumsGrid *g, const double from[3], const float *in, float *out);
/// Cracks as door/cracks.c answers them: bit (bits, 9), two ends and the way out of the skin there; site (sites, 3): places that say what lies where no crack is near. deep: metres, about what
/// lies between two cracks; apart: no site is farther than that from the next. much: by bit, what it counts for in `loose`; half: how wide it is to each side, or NULL.
typedef struct { const float *bit, *much; size_t bits; const float *site; size_t sites; double deep, apart; const float *half; } SumsCracks;
SUMS size_t sums_cracks_room(size_t bits, size_t sites);
/// seen: the number of the one whose edge is nearest (half), so that a wide one is not cut into where a thin one comes to it; far: metres from the middle of that on that side of the skin, as far as six `deep`, and no more than that said; which: twice the number of the one whose middle is nearest, and one more where the place lies to the right of it; -1:
/// none so near, and then site: the nearest of those, -1 for none. normal: the way out of the skin at each place, or NULL: a thin wall has the cracks of both its sides.
/// loose: how free the layer is there: 1 on a long crack alone, more where two meet, less farther from it and 0 one `deep` off, with no crease where the nearest changes; what is lifted goes by that.
SUMS int64_t sums_cracks(const SumsAt *at, const float *normal, const SumsCracks *of, void *room, float *far, int32_t *which, int32_t *site, float *loose, int32_t *seen);

// What an animal carries: a rider's saddle, a pack, each made to the back it lies on. The back is measured by who knows the animal
// (beast/back.c); here nothing is known of it but that.
#pragma once
#include "recipe/recipe.h"
#include "mesh/mesh.h"

enum { TACK_LONG = 72, TACK_ROUND = 48, TACK_PARTS = 9, TACK_KINDS = 3 };
/// Its trunk from the front of the shoulders back to the hips, in metres: cut across at y0, y0 + step ..; how high the middle of a cut is, how
/// far out the skin is from there at each angle from straight up (0) to straight down (the last), and how high the floor is under it (0).
/// `behind`: how far back a girth lies clear of its elbows; `legs`: where its hind legs begin; `high`: at its withers.
typedef struct { float y0, step, mid[TACK_LONG], r[TACK_LONG][TACK_ROUND + 1], behind, legs, high; } TackBack;
/// Of a saddle: where one sits, where each foot is, all in metres; its middle along the back; how large it is beside a grown rider's.
typedef struct { V3 seat, foot[2]; float at, size; bool has_feet; } TackSpots;
extern const char *const TACK_KIND[TACK_KINDS], *const TACK_MATS[TACK_PARTS];
/// Whether a kind has such a part at all, and whether that part goes with the skin under it or stays stiff.
bool tack_has(const RSaddle *s, uint8_t part), tack_soft(uint8_t part);
/// Why it cannot lie there, in words; NULL: it can.
const char *tack_fits(Mem *m, const RSaddle *s, const TackBack *b, TackSpots *out);
/// Where a coat lies flat under it: `out` is what `tack_covers` asks, 1 under blanket, bags and girths and 0 off them. In metres.
const char *tack_lies(Mem *m, const RSaddle *s, const TackBack *b, const void **out);
float tack_covers(const void *of, V3 p);
/// The saddle a shape is a part of; NULL: it is none.
const RSaddle *tack_of_shape(const RShape *s);
const char *tack_make(Mem *m, const RSaddle *s, const TackBack *b, unsigned threads, Mesh *out);

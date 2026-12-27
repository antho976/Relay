// Closed bodies cut and joined: a mesh goes in, is worked, and comes out with each triangle wearing what it wore where it came from.
// A failure is an answer, never a stop. A shop holds all its bodies and what they came from; they go with `shop_close`, and a body is
// only a number in it. Bodies there are may be read and worked from several threads at once (each new one is told by its own number).
#pragma once
#include "solid/solid.h"

typedef struct Shop Shop;
typedef struct { uint32_t i; } Body;
LIST(Body, Bodies);
typedef enum { BODY_JOIN, BODY_CUT, BODY_KEEP } BodyOp;

Shop *shop_open(Mem *mem, unsigned threads);
void shop_close(Shop *s);                                                        // before its `mem` is
/// A closed mesh as a body, told by `what` where it is none. `cutter`: the faces it leaves on others are inside faces.
Why shop_body(Shop *s, const Mesh *m, bool cutter, const char *what, Body *out);
/// The mesh a body is now, in `mem`: "uv", "wear", "inner".
Why shop_mesh(Shop *s, Mem *mem, Body b, Mesh *out);

Body shop_mix(Shop *s, Body a, Body b, BodyOp op);                                // cut: a less b
Body shop_mix_all(Shop *s, const Body *of, size_t n, BodyOp op);
Body shop_trim(Shop *s, Body b, D3 way, double at);                               // what lies past the plane, on the side `way` points to
void shop_split(Shop *s, Body b, D3 way, double at, Body out[2]);                 // past the plane, and before it
Bodies shop_apart(Shop *s, Mem *mem, Body b);                                     // its pieces that do not touch
Body shop_hull(Shop *s, Body b);
bool shop_empty(Shop *s, Body b);
double shop_volume(Shop *s, Body b);
void shop_box(Shop *s, Body b, D3 *lo, D3 *hi);
void shop_drop(Shop *s, Body b);                                                  // done with: its memory goes, and it is not to be asked for again
V3s shop_points(Shop *s, Mem *mem, Body b);
/// The outlines a body has at each of `n` heights, as they are found along its faces: not joined, so one may lie on another.
void shop_slices(Shop *s, Mem *mem, Body b, const double *z, size_t n, Flats *out);

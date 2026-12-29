// For the files of this folder alone: what a fish is put together with.
#pragma once
#include "fish/fish.h"

#define FPI 3.14159265358979323846f
#define FTAU 6.28318530717958647693f
#define COUNT(a) (sizeof(a) / sizeof *(a))
#define X(v) ((v).c[0])
#define Y(v) ((v).c[1])
#define Z(v) ((v).c[2])
static inline float to(float a, float b, float t) { return a + (b - a) * t; }
/// 0 at a, 1 at b, smooth between; a may be the larger.
static inline float ease_(float a, float b, float x) { float t = withinf((x - a) / (b - a), 0.f, 1.f); return t * t * (3.f - 2.f * t); }

/// What a place is, for its paint: each 0 to 1, in the order of SeaMark.
typedef struct { float c[SEA_MARKS]; } Told;
/// One under way: `m` is what it is made in; fine: 1 the usual; at: where its root is, from the snout, and how high.
typedef struct { Mem *m; const RFish *r; const FishKind *k; FishBuilt *b; float fine; float at; bool plain; } Fish;     // plain: one of a shoal, with nothing on it that a hand's breadth would not show

uint32_t part_point(Fish *f, FishStuff s, V3 at, Told told, const Hang *h);         // in lengths from the snout, y to its tail; the number of the point
void part_face(Fish *f, FishStuff s, uint32_t a, uint32_t b, uint32_t c);
void part_four(Fish *f, FishStuff s, uint32_t a, uint32_t b, uint32_t c, uint32_t d);
size_t part_bone(Fish *f, const char *name, const char *parent, V3 at);              // the number of the bone
size_t part_named(const Fish *f, const char *name);
Hang part_hung(const size_t *bones, const float *by, size_t n);                      // the four that weigh most, adding up to 1
Hang part_mixed(const Hang *a, const Hang *b, float t);
Hang part_chain(const size_t *bones, const float *starts, size_t n, float t);         // bones one after another along a line, each from its start
size_t part_many(const Fish *f, float n, size_t low);                                // so many of something at this fineness

/// A grid of places made a thin body with both its faces and its rim. thick: half as thick, at each place; `n` rows on from the first and `m` across.
typedef struct { V3 at; float thick; Told told; Hang on; } Leaf;
LIST(Leaf, Leaves);
void part_shell(Fish *f, FishStuff s, const Leaves *g, size_t n, size_t m);
/// A round bar through places, its ends shut; `r` at each; what it is there is asked of `is`.
typedef struct { V3 at; float r; Hang on; } Knot;
LIST(Knot, Knots);
void part_tube(Fish *f, FishStuff s, const Knots *l, size_t sides, V3 up, float flat, Told (*is)(const void *of, float along, float round_), const void *of);
/// An eye that looks along `way`: the front of a ball round `at`, seen as far as `most_` off its middle (radians), where the lids are.
void part_eye(Fish *f, V3 at, V3 way, float r, float most_, const Hang *on);

/// The lids and the mound that such an eye stands in, on a flat side; `into`: the way into the body, as long as the mound is steep.
void part_dome(Fish *f, V3 at, V3 way, float r, V3 into, const Hang *on, Told told);

FishNode body_section(const Fish *f, float t);                                       // with this one's sliders
V3 body_skin(const Fish *f, float t, float degrees, V3 *out);                        // a place on it, `degrees` up from its side, and the way out there
Hang body_held(const Fish *f, float t);                                              // by the bones of its back
size_t body_other(const Fish *f, size_t j);                                           // of a bone on the left the one on the right
Hang body_mirrored(const Fish *f, Hang h);
void body_finned(Fish *f), body_disc(Fish *f), body_armed(Fish *f), body_bell(Fish *f);
const FishBuilt *body_plain(Mem *m, const RFish *r);                                 // one of a shoal
float moves_beats(const FishKind *k, float size, bool crawl);                        // how often a second it swings when it takes its time
RLayers coat_plain(Mem *m, const RFish *r);                                          // the paint of one of a shoal, all in one

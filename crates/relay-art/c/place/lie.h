// Between the files that lay a place: lay.c, strew.c, about.c, sound.c.
#pragma once
#include "place/in.h"
#include "place/lay.h"
#include "render/cover.h"
#include "world/course.h"

#define TURN 6.28318530717958647692f
/// An asset's triangles as they were made, read where the asset has them: `many`, of which `which` says each one's number there if some are
/// left out; its tree, a ball round it.
typedef struct { const Mesh *mesh; size_t many; Ids which; Wide tree; V3 mid; float far; } Own;
static inline Tri3 own_tri(const Own *o, size_t i) {
    size_t t = (o->which.n ? AT(o->which, i) : i) * 3; const Mesh *of = o->mesh;
    return (Tri3){{AT(of->at, AT(of->corners, t)), AT(of->at, AT(of->corners, t + 1)), AT(of->at, AT(of->corners, t + 2))}};
}
/// One that is there, and where it stands. Many of one share theirs.
typedef struct { Text mesh; const Own *own; Xf xf; } Stood;
LIST(Stood, Stoods);
typedef struct { V3 at; float r; } Ball;
LIST(Ball, Balls_);
LIST(Xf, Xfs);
/// Things by the squares, or cubes, of the map they are in.
typedef struct { int32_t c[3]; } Cell;
LIST(Cell, Cells);
typedef struct { Ids heads, next; Cells at; } Squares;
void stead_net_put(Mem *m, Squares *n, Cell at);                          // the next one lies there
uint32_t stead_net_first(const Squares *n, Cell at);                      // UINT32_MAX: none
uint32_t stead_net_next(const Squares *n, uint32_t i);
static inline int32_t int32_of(float x) { int64_t v = whole((double)x); return v > INT32_MAX ? INT32_MAX : v < INT32_MIN ? INT32_MIN : (int32_t)v; }
/// Copies that were strewn, to be looked for by place.
typedef struct { const Own *own; Xfs xfs; Balls_ balls; Squares net; float cell; } Many;
typedef struct { Text name; Many many; } Named;
LIST(Named, Nameds);
/// The land's own water and ways: how far off they are at a place of its map.
typedef struct { bool is; size_t n; float step, at[2]; Floats water, path; } Waters;
bool stead_wets(const Waters *w, bool water, V3 p, double *out);
/// The turf under a strewing, and of each of its things: how wide and high it is, whether it is of that turf, how high a stone, whether a
/// skin of moss, from which height on it dwindles, whether a tree.
typedef struct { float wide, high, stone, line; bool lawn, bed, skin, lined, tree; } Lie;
LIST(Lie, LieList);
LIST(Twins, TwinRows);
typedef struct {
    Mem *m;
    const RPlace *place;
    const RRecipe *recipe;
    const PlaceNeeds *needs;
    PlaceLaid *out;
    PlaceWrong *wrong;
    Stoods there;                           // the land first
    Stoods owns;                            // each asset once
    RTexts wet;
    Waters waters;
} Laying;

bool stead_bad(Laying *l, const RSpan *at, const char *fix, const char *how, ...) __attribute__((format(printf, 4, 5)));    // false
const Own *stead_own(Laying *l, Text mesh, const PlaceBuilt *b);
bool stead_need(Laying *l, Text mesh, const RSpan *at, PlaceBuilt *out);
double stead_scale(const Xf *x);
bool stead_first(const Stood *s, V3 o, V3 d, float far, Met *out);
bool stead_top(const Stood *s, double x, double y, float *z, V3 *way);          // `way` may be NULL
Tri3 stead_tri(const Stood *s, size_t i);
bool stead_near(const Stood *s, V3 p, float d);                   // whether anything of it is within `d`
bool stead_inside(const Stood *s, V3 p);
bool stead_many_near(const Many *m, V3 p, float d);
typedef struct { V3 r[3]; } Turned;
Turned stead_turn_to(V3 n, float t);                                  // takes straight up to a part `t` of the way to `n`
Turned stead_turn_both(Turned a, Turned b);
static inline Turned turn_round(float a) { float s = sinf(a), c = cosf(a); return (Turned){{v3(c, -s, 0.f), v3(s, c, 0.f), v3(0.f, 0.f, 1.f)}}; }
Put34 stead_turn_put(Turned r, V3 at, float scale);
Rgba stead_tint(const RCover *turf, V3 p, float light, float warm);
/// Numbers from 0 to 1 for the `i`th of something, the same for ever.
static inline float luck(size_t i, int32_t k, uint32_t seed) { int32_t j = (int32_t)(uint32_t)i; return noise_unit(noise_hash(j, k, j >> 31, seed ^ 0x57e3u)); }
static inline Xf xf_of(const Put34 *p) { Xf x; for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) x.m[r][c] = (double)p->m[r][c]; return x; }
static inline float rise32(float a, float b, float x) { float t = withinf((x - a) / (b - a), 0.f, 1.f); return t * t * (3.f - 2.f * t); }
static inline V3 side_of(const Tri3 *t) { return cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0])); }
static inline float noise_at(V3 p, uint32_t seed) { return noise_smooth(p, seed, (Wrap){0}); }
/// The way an eye looks over the map, the way to its right, how far off a place is when it is seen or nearly.
typedef struct { D2 f, r; } LookWays;
static inline LookWays look_ways(const RPlaceEye *e) { double x = e->look.c[0] - e->at.c[0], y = e->look.c[1] - e->at.c[1], l = most(hypot(x, y), 1e-9); return (LookWays){{{x / l, y / l}}, {{y / l, -(x / l)}}}; }
bool stead_sees(const RPlaceEye *e, double x, double y, double *far);
RPlaceEyes stead_eyes(const RPlace *p);
/// What a place holds under a name in its list; NULL when it is not there.
static inline bool lie_in(const RTexts *t, Text n) { for (size_t i = 0; i < t->n; i++) if (recipe_alike(t->p[i], n)) return true; return false; }

#define BEDDED 0.33f                        // how much of a stone's height is in the ground it lies on
bool stead_strew(Laying *l, const RStrew *s, const Nameds *copies, const RCover *turf, const LieList *things, size_t left, TwinRows *out);
void stead_about(Laying *l, const RStrew *s, const Stoods *feet, const RCover *turf, const LieList *things, TwinRows *out);
void stead_told(Laying *l);                   // sound.rs `told`

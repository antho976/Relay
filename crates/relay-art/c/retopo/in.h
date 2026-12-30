// What the files of retopo/ share.
#pragma once
#include <float.h>
#include "retopo/retopo.h"
#include "solid/in.h"

enum { NONE_ = 0xffffffffu, PIECE = 512 };
#define NONE UINT32_MAX
LIST(Ids, IdLists);
static inline uint64_t pair_of(uint32_t a, uint32_t b) { return a < b ? two(a, b) : two(b, a); }
static inline uint32_t risingf(float x) { return (uint32_t)rank(x) ^ 0x80000000u; }

static inline V3 any_across(V3 n) { return unit(fabsf(n.c[0]) < .6f ? cross(n, v3(1.f, 0.f, 0.f)) : cross(n, v3(0.f, 1.f, 0.f))); }

/// The body as it came, or one half (quarter) of it, and what is asked of it.
typedef struct {
    Mem *mem;
    unsigned threads;
    V3s p;
    Tris tris;
    Floats much;                // by point, or none
    Bvh tree;
    float size;                 // its longest way through
    double area;
    size_t parts;               // how many bodies it is of that hang together nowhere
    int halves;                 // which of its middles it was cut at
    float mid[3];               // and where they lie
    bool hollow;                // some of its skin looks inward by itself, a room shut in, or it is open: which side is in cannot be said
    bool leans;                 // both halves are nearly alike and not quite: the clean mesh is alike, its points go to where each half has them
} RetopoForm;

/// A net whose triangles are changed one at a time. A triangle that is gone has NONE for its first point, a point that is gone no triangles.
typedef struct {
    Mem *mem;
    unsigned threads;
    V3s p;
    Tris tris;
    IdLists of;                 // the triangles round each point
    IdLists line;               // the points it hangs together with along a line that is kept: a crease, a rim, the middle
    Flags held;                 // 1: a point that stays where it is, such as a corner
    Floats size;                // how long an edge is to be there
} RetopoWeave;

// ---- form.c
/// `all`: the body whole, where a half of it is `out`.
Why retopo_form(Mem *mem, const Mesh *m, const RetopoAsk *ask, RetopoForm *out, RetopoForm *all);
/// The skin nearest to `q` on the side that looks as `up` does: a thin ear has another close behind. False: there is none within `far`.
bool retopo_on_skin(const RetopoForm *f, V3 q, V3 up, float far, Near *out);
bool retopo_on_middle(const RetopoForm *f, V3 p, int axis);
int retopo_middles(const RetopoForm *f, const RetopoWeave *w, size_t i);
// ---- weave.c
void retopo_index(RetopoWeave *w);
/// The body's skin with an edge about as long as `size` says at each point times `part`, its creases and rims as lines.
RetopoWeave retopo_weave(Mem *mem, const RetopoForm *f, const RetopoAsk *ask, float edge, float part);
/// The same net made finer or coarser, to its own `size` times `part`.
void retopo_even(RetopoWeave *w, const RetopoForm *f, float part, int turns);
bool retopo_lined(const RetopoWeave *w, uint32_t a, uint32_t b);
size_t retopo_beside(const RetopoWeave *w, uint32_t a, uint32_t b, uint32_t out[2]);
void retopo_round(const RetopoWeave *w, uint32_t v, Ids *out);
/// Draws `from` into `to`, two ends of an edge; false, and nothing done, where the skin would pinch or a line would go.
bool retopo_draw(RetopoWeave *w, uint32_t from, uint32_t to, Ids *a, Ids *b);
bool retopo_may_go(const RetopoWeave *w, uint32_t from, uint32_t to);
/// Turns the edge a-b of its two triangles; false where it cannot be.
bool retopo_turn(RetopoWeave *w, uint32_t a, uint32_t b);
V3s retopo_ways(Mem *mem, const RetopoWeave *w);
static inline bool retopo_there(const RetopoWeave *w, size_t t) { return AT(w->tris, t).v[0] != NONE; }
static inline V3 retopo_way(const RetopoWeave *w, Tri t) { V3 a = AT(w->p, t.v[0]); return cross(sub(AT(w->p, t.v[1]), a), sub(AT(w->p, t.v[2]), a)); }
// ---- field.c
/// What rows of faces are to do at each point of a net: which way they go (`q`, and across it), and where in them the point lies (`o`: the corner of the
/// rows nearest to it).
typedef struct { V3s n, q, o; Floats size; } RetopoField;
/// How long an edge is to be at each point of the net, for `quads` faces of four in all, by how round the skin is there and what was asked; and which way it
/// bends most, as long as that counts.
void retopo_sizes(Mem *mem, const RetopoForm *f, const RetopoWeave *w, const RetopoAsk *ask, double quads, Floats *size, V3s *bends);
/// How wide a face is to be at a place, as a share of what it would be without rings and marks.
float retopo_finer(const RetopoForm *f, const RetopoAsk *ask, V3 p);
RetopoField retopo_field(Mem *mem, const RetopoForm *f, const RetopoWeave *w, const RetopoAsk *ask, Floats size, V3s bends);
/// `q` turned by quarters so that it goes most as `like` does; `n` is its skin's.
static inline V3 retopo_turned(V3 q, V3 n, V3 like) {
    const V3 t = cross(n, q);
    const float a = dot(q, like), b = dot(t, like);
    return fabsf(a) >= fabsf(b) ? (a < 0.f ? mul(q, -1.f) : q) : (b < 0.f ? mul(t, -1.f) : t);
}
// ---- rows.c
/// A face of three (the last is NONE) or four points; one that is gone has NONE for its first.
typedef struct { uint32_t v[4]; } RetopoFace;
LIST(RetopoFace, RetopoFaces);
typedef struct {
    Mem *mem;
    unsigned threads;
    V3s p, n, up;               // places, which way the faces look there, and which way the skin does over some width
    Floats size;
    RetopoFaces faces;
    IdLists of, line;           // as in a net
    Flags held, middle;         // `middle`: which middles of the body it lies on, a bit each, and stays on
    Bvh rails;                  // the lines as they were, for points to stay on
} RetopoRows;
RetopoRows retopo_rows(Mem *mem, const RetopoForm *f, const RetopoWeave *w, const RetopoField *field);
static inline int retopo_sides(RetopoFace f) { return f.v[3] == NONE ? 3 : 4; }
static inline size_t retopo_count(const RetopoRows *r) { size_t n = 0; for (size_t i = 0; i < r->faces.n; i++) if (r->faces.p[i].v[0] != NONE) n += retopo_sides(r->faces.p[i]) == 4 ? 2 : 1; return n; }
/// Faces taken out one at a time, those that are missed least first, until there are `most` triangles.
void retopo_fewer(RetopoRows *r, size_t most);
/// Closes one face of four across its shorter way, where that can be.
bool retopo_close(RetopoRows *r, uint32_t f);
/// Whether an edge has a face on one side alone.
bool retopo_rim(const RetopoRows *r, uint32_t a, uint32_t b);
/// How many faces lie with a corner turned over. Those go first.
size_t retopo_folds(const RetopoRows *r);
/// An edge within the skin whose two ends lie on one middle gets a point between, or the other half would have the same edge.
void retopo_unbridged(RetopoRows *r);
// ---- strips.c
/// Whole rows of faces taken out, those that are missed least first, while there are more than `most` triangles.
void retopo_strips(RetopoRows *r, const RetopoForm *f, const RetopoAsk *ask, size_t most);
// ---- settle.c
/// Points of a middle put back on it to the last bit.
void retopo_snap(RetopoRows *r, const RetopoForm *f);
/// The points moved to where faces are even and the skin lies nearest.
void retopo_settle(RetopoRows *r, const RetopoForm *f);
/// Faces that still lie turned over closed, `most` of them at most.
void retopo_untangle(RetopoRows *r, const RetopoForm *f, size_t most);
/// Only the last of it: each point to where the skin lies nearest to the faces round it.
void retopo_refit(RetopoRows *r, const RetopoForm *f);
/// A face of four as two triangles: whether it is cut from its first point to its third, or from its second to its fourth.
bool retopo_cut_first(const RetopoRows *r, const RetopoForm *f, RetopoFace q);

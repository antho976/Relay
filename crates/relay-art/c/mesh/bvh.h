// Trees over triangles for rays, nearest points and crossings: src/bvh.rs of crates/relay-mesh and the two beside it, in C, the same
// nodes in the same order. `Bvh` has two branches a node, `Wide` four, `Boxes` holds boxes in place of triangles, `Moving` triangles
// that go about. All are read from as many threads as like to once they are made.
#pragma once
#include "base/vec.h"

typedef struct {
    V3 lo, hi;
    uint32_t first;      // a leaf's first triangle, a place in `order`; else the left child
    uint32_t count;      // triangles in a leaf, 0 when it is none
    uint32_t right;
} BvhNode;
LIST(BvhNode, BvhNodes);
typedef struct { BvhNodes nodes; Ids order; Tri3s tris; } Bvh;

typedef struct { float t; uint32_t tri; } Hit;                 // where a ray meets a triangle
typedef struct { float t, u, v; uint32_t tri; } Met;           // and where on it: u to its second corner, v to its third
typedef struct { float d; V3 at; uint32_t tri; } Near;

enum { WIDE_PASS = 65536 };          // more triangles than this and one pass over them is shared out

/// Triangles where they lie, so that no list of them need be made for a tree: `n` of them one after another at `at`, each three points; or, where
/// `corner` is, points `at_step` bytes apart, and for each triangle the numbers of its three, `corner_step` apart. `which`: only these of them,
/// NULL for all.
typedef struct { size_t n; const void *at, *corner; size_t at_step, corner_step; const uint32_t *which; } TriPlaces;
static inline Tri3 tri_place(const TriPlaces *t, size_t i) {
    if (t->which) i = t->which[i];
    if (!t->corner) return ((const Tri3 *)t->at)[i];
    const uint32_t *c = (const uint32_t *)(const void *)((const char *)t->corner + i * t->corner_step);
    Tri3 o;
    for (int k = 0; k < 3; k++) o.p[k] = *(const V3 *)(const void *)((const char *)t->at + (size_t)c[k] * t->at_step);
    return o;
}
static inline TriPlaces tri_places(Tri3s tris) { return (TriPlaces){.n = tris.n, .at = tris.p}; }
static inline TriPlaces mesh_places(V3s at, Ids corners) { return (TriPlaces){.n = corners.n / 3, .at = at.p, .corner = corners.p, .at_step = sizeof(V3), .corner_step = 12}; }
Tri3s mesh_tri3s(Mem *mem, V3s at, Ids corners);               // each three corners as points
Bvh bvh_new(Mem *mem, Tri3s tris, unsigned threads);           // copies them
Bvh bvh_on(Mem *mem, Tri3s tris, unsigned threads);            // looks at them where they lie: they are to stay as long as it does
void bvh_moved(Bvh *b, Tri3s to);                              // the same triangles elsewhere: branches stay, boxes are made again
Box3 bvh_box(const Bvh *b);
bool bvh_ray(const Bvh *b, V3 o, V3 d, float far, Hit *out);
bool bvh_meets(const Bvh *b, V3 o, V3 d, float far);
bool bvh_between(const Bvh *b, V3 from, V3 to, Hit *out);      // anything on the way from one to the other
/// The nearest triangle past `past`, for one that goes through one face after another: always from the ray's own beginning. One that begins anew a
/// hair behind each face stands still where the numbers are coarser than the hair, hundreds of metres from the middle, or meets that face again.
bool bvh_next(const Bvh *b, V3 o, V3 d, float past, float far, Hit *out);
bool bvh_nearest(const Bvh *b, V3 p, float far, Near *out);
V3 nearest_on(V3 p, const Tri3 *t);
size_t bvh_bytes(const Bvh *b);

// ---- four at a time
typedef struct { float c[4]; } Lanes;
/// Four boxes, each number of all four together. A child is a node, or a leaf (LEAF_BIT; how many triangles in the three bits
/// below it; which leaf in the rest), or NO_CHILD.
typedef struct { _Alignas(16) Lanes lo[3], hi[3]; uint32_t child[4]; } Node4;
typedef struct { _Alignas(16) Lanes corner[3], edges[2][3]; uint32_t ids[4]; } Leaf4;
LIST(Node4, Node4s);
LIST(Leaf4, Leaf4s);
typedef struct { Node4s nodes; Leaf4s leaves; } Wide;
#define LEAF_BIT 0x80000000u
#define NO_CHILD UINT32_MAX
#define WHICH_LEAF 0x0fffffffu
enum { FAN = 16 };

/// Asked about a triangle on a ray's way: does it count.
typedef bool (*Sees)(void *of, const Met *m);

Wide bvh_wide(Mem *mem, const Bvh *b, unsigned threads);
Wide bvh_wide_over(Mem *mem, Tri3s tris, unsigned threads);    // and of the tree it is made of nothing stays
Wide bvh_wide_of(Mem *mem, TriPlaces tris, unsigned threads);  // the same of triangles where they lie
bool wide_ray(const Wide *w, V3 o, V3 d, float far, Hit *out);
/// The nearest that `sees` says yes to, in what hangs under node `under` (0: all).
bool wide_first(const Wide *w, uint32_t under, V3 o, V3 d, float far, Sees sees, void *of, Met *out);
/// The same, of a tree whose nodes are looked at no more than `left` times, which goes down: none are left where a hundred thousand faces lie in one place.
bool wide_first_of(const Wide *w, V3 o, V3 d, float far, Sees sees, void *of, size_t *left, Met *out);
/// Whether a ray gets that far: `lets` is asked about each on the way, in no order, until it says no.
bool wide_passes(const Wide *w, uint32_t under, V3 o, V3 d, float far, Sees lets, void *of);
/// The nodes under one, with their boxes, up to four; -1 where a leaf hangs there too, or there is no such node.
int wide_under(const Wide *w, uint32_t node, uint32_t out[4], Box3 box[4]);
bool wide_box(const Wide *w, Box3 *out);
/// The nearest hit of each of up to FAN rays from `o` into the half above `up`, FLT_MAX where none; false when more than `most`
/// triangles lie that near, and one ray after another costs less. `near` is room kept between calls, of `mem`.
bool wide_fan(Mem *mem, const Wide *w, V3 o, V3 up, const V3 *dirs, size_t n, float reach, size_t most, Ids *near, float out[FAN]);
/// Up to FAN rays from one point, their ways of length one, all together: what `wide_ray` says of each, FLT_MAX for none. BUNCH_FAR: only how far;
/// BUNCH_WHICH: of which triangle too; BUNCH_ANY: whether there is one, at 0.
typedef enum { BUNCH_FAR, BUNCH_WHICH, BUNCH_ANY } BunchHow;
void wide_bunch(const Wide *w, V3 o, const V3 *dirs, size_t n, float reach, BunchHow how, Hit out[FAN]);
/// The same of rays that each have their own point, `o` as many as `dirs`: worth it when they lie near one another and go much the same way.
void wide_near(const Wide *w, const V3 *o, const V3 *dirs, size_t n, float reach, BunchHow how, Hit out[FAN]);
/// All that each of up to FAN such rays meets before its own `far`, in no order: what `wide_passes` asks about, by the same sums.
typedef void (*MeetsAt)(void *of, size_t ray, float t, uint32_t tri);
void wide_all(const Wide *w, const V3 *o, const V3 *dirs, const float *far, size_t n, MeetsAt met, void *of);
size_t wide_bytes(const Wide *w);
/// All triangles that come within `reach` of a place, side by side, for many short rays there; false: they are more than COVE, and it holds nothing.
enum { COVE = 128 };
typedef struct { size_t n; V3 mid; float reach; uint32_t ids[COVE]; float corner[3][COVE], edges[2][3][COVE]; } Cove;
bool wide_cove(const Wide *w, V3 mid, float reach, Cove *out);
/// Whether a ray stays where all there is lies in it.
bool cove_holds(const Cove *a, V3 o, V3 d, float far);
/// `wide_first` of such a ray, 1 or 0, by the same sums; -1 where two are as near as each other, and `wide_first` is to say which it is.
int cove_first(const Cove *a, V3 o, V3 d, float far, Sees sees, void *of, Met *out);

// ---- boxes
typedef struct { Node4s nodes; } Boxes;
/// Told of a box on the way and the limit as it is; answers a new limit, below 0 to end it.
typedef float (*Reached)(void *of, uint32_t box, float limit);
Boxes boxes_new(Mem *mem, Box3s of, unsigned threads);
void boxes_walk(const Boxes *b, V3 o, V3 d, float far, Reached met, void *of);

// ---- triangles that go about: at `many` moments, evenly apart and straight from each to the next
typedef struct { Lanes lo[3], hi[3]; } Four3;
typedef struct { Lanes at[3][3]; } Corners4;           // corner, axis, lane
typedef struct { uint32_t v[4]; } Four;
LIST(Four3, Four3s);
LIST(Corners4, Corners4s);
LIST(Four, Fours);
typedef struct { size_t steps; Fours child; Four3s boxes; Corners4s leaves; Fours ids; Ids place; } Moving;
/// `at`: n triangles at the first moment, the same n at the next, and so on. False for fewer than two moments.
bool moving_new(Mem *mem, Tri3s at, size_t many, unsigned threads, Moving *out);
Tri3 moving_tri(const Moving *m, uint32_t tri, float when);
bool moving_first(const Moving *m, V3 o, V3 d, float far, float when, Sees sees, void *of, Met *out);
bool moving_passes(const Moving *m, V3 o, V3 d, float far, float when, Sees lets, void *of);
bool moving_box(const Moving *m, Box3 *out);
size_t moving_bytes(const Moving *m);

// ---- inside mesh/
/// A list for one walk that is written before it is read: the builds in use set all else to nothing first, 1,500 bytes for each ray.
#define UNMADE __attribute__((uninitialized))
// A tree by boxes and middles, of bvh.c for boxes.
typedef struct { _Alignas(16) Lanes lo, hi; } Bx;
/// What a tree is made by: the box of a triangle and its middle, nine numbers side by side. They are read four at a time, so behind the last lies one more.
typedef struct { float lo[3], hi[3], mid[3]; } TreeBox;
LIST(TreeBox, TreeBoxes);
/// A list of `n` of them, and the one behind.
static inline void tree_boxes(Mem *mem, TreeBoxes *o, size_t n) { SIZED(mem, *o, n + 1); memset(&o->p[n], 0, sizeof *o->p); o->n = n; }
/// `boxes` lie in `its`, and go as soon as the branches are found: before all of them are laid in one list.
BvhNodes tree_over(Mem *mem, Mem *its, TreeBoxes *boxes, Ids *order, unsigned threads);
/// The branches over triangles where they lie; `order` gets which of them each leaf has.
BvhNodes tree_places(Mem *mem, const TriPlaces *tris, Ids *order, unsigned threads);
/// Up to four nodes that cover inner node `i`, the largest opened first; how many.
size_t tree_kids(const BvhNodes *nodes, uint32_t i, uint32_t out[4]);
static inline float box_area(V3 lo, V3 hi) { V3 d = sub(hi, lo); return d.c[0] < 0.f ? 0.f : 2.f * (d.c[0] * d.c[1] + d.c[1] * d.c[2] + d.c[2] * d.c[0]); }
static inline float turned(float x, float least_, float most_) { return fabsf(x) > least_ ? 1.f / x : copysignf(most_, x); }

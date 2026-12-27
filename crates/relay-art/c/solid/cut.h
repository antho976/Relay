// The working of closed bodies: what crates `solid.rs`, `hull.rs` and `model` reach of manifold-rust 0.19.10 (the port of the C++
// library Manifold, Apache 2.0), in the same steps and the same order of sums, so the same triangles come out to the last bit.
// Left out is what is not reached: properties at vertices, tangents, normals carried along, cancelling, the robust engine.
#pragma once
#include <setjmp.h>
#include <stdatomic.h>
#include "base/sort.h"
#include "solid/in.h"

/// A place that is not in a list ends the working of this one body, as a panic does in the Rust, and not the program: `cut_try` gives
/// a false back. So every list here is read with G, by a `w` there is.
typedef struct { Mem *mem; atomic_uint *ids; jmp_buf out; } Cut;
_Noreturn void cut_fell(Cut *w);
bool cut_try(Cut *w, void (*what)(Cut *w, void *of), void *of);
#define G(list, i) (*({ __auto_type l_ = &(list); size_t i_ = (size_t)(i); if (__builtin_expect(i_ >= l_->n, 0)) cut_fell(w); &l_->p[i_]; }))

typedef struct { int32_t from, to, pair; } Half;                    // -1 -1 -1: taken away
typedef struct { int32_t mesh, first, face, flat; } Whence;         // mesh_id, original_id, face_id, coplanar_id
typedef struct { int32_t mesh, first; } Origin;
typedef struct { D3 lo, hi; } Room;
typedef struct { int32_t v[2]; } Pair;
LIST(Half, Halves);
LIST(Whence, Whences);
LIST(Origin, Origins);
LIST(Room, Rooms);
LIST(Pair, Pairs);
LIST(int32_t, Ints);
LIST(size_t, Sizes);
typedef struct { Rooms box; Ints up; Pairs down; } Forks;           // the tree over the faces: even a leaf, odd a fork
typedef enum { CUT_FINE, CUT_NOT_FINITE, CUT_NOT_MANIFOLD, CUT_TOO_LARGE, CUT_NOT_CLOSED, CUT_FELL } CutEnd;
const char *cut_name(CutEnd e);

typedef struct {
    Room box;
    double eps, tol;
    CutEnd end;
    bool soup;
    int32_t first;                  // the mesh it is itself, or -1
    D3s at, normal, flat;           // points, and the normals of points and of faces
    Halves half;                    // three to a face
    Whences whence;                 // one to a face
    Origins origins;                // by `mesh`, upward
    Forks tree;
} Solid3;

static inline int32_t next_of(int32_t h) { int32_t n = h + 1; return n % 3 == 0 ? n - 3 : n; }
static inline bool ahead(Half h) { return h.from < h.to; }
static inline D3 dper(D3 a, double k) { return d3(a.c[0] / k, a.c[1] / k, a.c[2] / k); }
static inline D3 dneg(D3 a) { return d3(-a.c[0], -a.c[1], -a.c[2]); }
static inline double dsize2(D3 a) { return ddot(a, a); }
static inline D3 dunit(D3 a) { return dper(a, dlen(a)); }
static const Room NO_ROOM = {{{INFINITY, INFINITY, INFINITY}}, {{-INFINITY, -INFINITY, -INFINITY}}};
static inline void room_add(Room *r, D3 p) { for (int k = 0; k < 3; k++) { r->lo.c[k] = least(r->lo.c[k], p.c[k]); r->hi.c[k] = most(r->hi.c[k], p.c[k]); } }
static inline Room room_two(D3 a, D3 b) { Room r; for (int k = 0; k < 3; k++) { r.lo.c[k] = least(a.c[k], b.c[k]); r.hi.c[k] = most(a.c[k], b.c[k]); } return r; }
static inline bool room_meets(const Room *a, const Room *b) {
    return a->lo.c[0] <= b->hi.c[0] && a->lo.c[1] <= b->hi.c[1] && a->lo.c[2] <= b->hi.c[2] && a->hi.c[0] >= b->lo.c[0] && a->hi.c[1] >= b->lo.c[1] && a->hi.c[2] >= b->lo.c[2];
}
static inline bool same_face(Whence a, Whence b) { return a.mesh == b.mesh && a.flat == b.flat && a.face == b.face; }
static inline size_t tris_of(const Solid3 *s) { return s->half.n / 3; }
static inline bool triple_ok(D3 a) { return isfinite(a.c[0]) && isfinite(a.c[1]) && isfinite(a.c[2]); }

// ---- cut.c: a body and its order
Solid3 cut_none(CutEnd e);
Solid3 cut_copy(Mem *mem, const Solid3 *s);
int32_t cut_ids(Cut *w, uint32_t n);
void cut_edges(Cut *w, Solid3 *s, const Tri *tri, size_t n);         // create_halfedges
void cut_emptied(Solid3 *s, CutEnd e);                                // make_empty
void cut_box(Solid3 *s);
void cut_eps(Solid3 *s, double least_eps);
bool cut_whole(const Solid3 *s);                                     // is_manifold
bool cut_strict(Cut *w, const Solid3 *s);                            // is_2_manifold
void cut_flat(Cut *w, Solid3 *s);                                    // set_normals_and_coplanar
void cut_normals(Cut *w, Solid3 *s);
void cut_sort(Cut *w, Solid3 *s);
void cut_unused(Cut *w, Solid3 *s);
void cut_named(Cut *w, Solid3 *s);                                   // initialize_original
void cut_renamed(Cut *w, Solid3 *s);                                 // increment_mesh_ids
Solid3 cut_moved(Cut *w, const Solid3 *s, const D3 t[4]);            // three columns and a move
Solid3 cut_cube(Cut *w, const D3 t[4]);
double cut_volume(const Solid3 *s);
double cut_acos(double x);
/// Every leaf whose box meets `q`, in the tree's order.
void cut_seek(Cut *w, const Forks *t, const Room *q, void (*met)(Cut *w, void *of, size_t leaf), void *of);
/// Which of a set belong together.
typedef struct { uint64_t *p; size_t n, cap; } Sets;
Sets cut_sets(Mem *mem, size_t n);
uint32_t cut_root(Cut *w, Sets *s, uint32_t i);
void cut_unite(Cut *w, Sets *s, uint32_t a, uint32_t b);
uint32_t cut_groups(Cut *w, Sets *s, Ints *of);

// ---- tidy.c: edges taken away, turned and split
void cut_split(Cut *w, Solid3 *s);                                   // cleanup_topology
void cut_short(Cut *w, Solid3 *s, int32_t first_new);
void cut_tidy(Cut *w, Solid3 *s, int32_t first_new);                 // simplify_topology
void cut_clean(Cut *w, Solid3 *s, int32_t first_new);                // remove_degenerates

// ---- clip.c: faces of any number of sides to triangles
typedef struct { D3 row[2]; } Seen2;                                 // a view along an axis
Seen2 cut_view(D3 normal);
static inline D2 seen(const Seen2 *v, D3 p) { return (D2){{ddot(v->row[0], p), ddot(v->row[1], p)}}; }
static inline int cut_turn(D2 a, D2 b, D2 c, double tol) {           // ccw
    double x1 = b.c[0] - a.c[0], y1 = b.c[1] - a.c[1], x2 = c.c[0] - a.c[0], y2 = c.c[1] - a.c[1];
    double area = x1 * y2 - y1 * x2, base2 = most(x1 * x1 + y1 * y1, x2 * x2 + y2 * y2);
    return area * area * 4. <= base2 * tol * tol ? 0 : area > 0. ? 1 : -1;
}
void cut_faces(Cut *w, Solid3 *s, const Ints *ends, const Whences *whence);       // face2tri and reorder_halfedges

// ---- meet.c: two bodies
Solid3 cut_two(Cut *w, const Solid3 *a, const Solid3 *b, BodyOp op);

// ---- quick.c: the hull about points, and signs that are exact
Solid3 cut_hull(Cut *w, D3s at);
/// Which side of the plane through a, b, c a point is on: the exact sign.
int cut_side(D3 a, D3 b, D3 c, D3 d);
bool cut_on_line(D3 a, D3 b, D3 c);

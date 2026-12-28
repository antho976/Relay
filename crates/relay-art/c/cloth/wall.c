// What cloth lies on: src/cloth/hit.rs in C. A point's memory of the place it was near is in the fall (cloth.c); here is only the look.
#include <stdatomic.h>
#include "cloth/in.h"

/// How deep the nearest face is taken at its word, metres.
static const double SINKS = 0.004;

typedef struct { V3 n[7]; } Ways;                     // a triangle's face, its edges ab, bc, ca and its corners a, b, c: the way out at each
LIST(Ways, WayList);
struct ClothWall {
    Mem *mem;
    Bvh tree;
    WayList ways;
    bool closed;
    Tri3s all;                                        // all of it, when the tree has only the part in reach
    bool parted;
    ClothRings ends;
    pthread_mutex_t lock;
    _Atomic(Winding *) whole;                         // whether a place is in it by all of it, made when it is first asked
};

static Mesh joined(Mem *m, const Mesh *mesh, unsigned threads) { Mesh w = mesh_weld(m, mesh, 1e-6f, threads); return mesh_triangulate(m, &w); }

bool cloth_shut(Mem *mem, const Mesh *mesh, unsigned threads) {
    Mesh m = joined(mem, mesh, threads);
    Tris tris = {0};
    for (size_t c = 0; c + 2 < m.corners.n; c += 3) PUSH(mem, tris, (Tri){{AT(m.corners, c), AT(m.corners, c + 1), AT(m.corners, c + 2)}});
    SideList s = cloth_sides_of(mem, tris);
    size_t open = 0;
    for (size_t e = 0; e < s.ends.n; e++) open += AT(s.from, e + 1) - AT(s.from, e) == 1;
    return open * 10 < s.ends.n;
}

static V3 or_else(V3 v, V3 n) { return dot(v, v) > 1e-20f ? unit(v) : n; }

ClothWall *cloth_wall(Mem *mem, const Mesh *mesh, unsigned threads) {
    ClothWall *w = ONE(mem, ClothWall);
    w->mem = mem;
    if (pthread_mutex_init(&w->lock, NULL)) give_up("no lock to be had");
    Mesh m = joined(mem, mesh, threads);
    size_t n = m.corners.n / 3;
    Tris tris = {0};
    SIZED(mem, tris, n);
    V3s face = {0}, corner = {0}, about = {0}, along = {0};
    SIZED(mem, face, n);
    ZEROED(mem, corner, m.at.n);
    ZEROED(mem, about, m.at.n);
    Flags thin = {0};
    ZEROED(mem, thin, n);
    // A sliver that a skin wrapped round a crease left facing in, against the faces round it, has no say in which side is out: else a
    // point by it is told it is inside when it is not.
    for (size_t t = 0; t < n; t++) {
        Tri f = {{AT(m.corners, t * 3), AT(m.corners, t * 3 + 1), AT(m.corners, t * 3 + 2)}};
        AT(tris, t) = f;
        AT(face, t) = unit(face_way(&m, t));
        V3 a = AT(m.at, f.v[0]), b = AT(m.at, f.v[1]), c = AT(m.at, f.v[2]), e[3] = {sub(b, a), sub(c, b), sub(a, c)};
        float long_ = 0.f;
        for (int k = 0; k < 3; k++) long_ = mostf(long_, dot(e[k], e[k]));
        AT(thin, t) = len(cross(sub(b, a), sub(c, a))) < long_ * 0.02f;
        if (!AT(thin, t)) for (int k = 0; k < 3; k++) AT(about, f.v[k]) = add(AT(about, f.v[k]), AT(face, t));
    }
    // Clearly against them: along a smooth handle all its faces are slivers and those round them its ends, square to them.
    for (size_t t = 0; t < n; t++) {
        V3 by = v3(0.f, 0.f, 0.f);
        for (int k = 0; k < 3; k++) by = add(by, AT(about, AT(tris, t).v[k]));
        AT(thin, t) = AT(thin, t) && dot(AT(face, t), by) < -0.1f * len(by);
    }
    SideList s = cloth_sides_of(mem, tris);
    ZEROED(mem, along, s.ends.n);
    for (size_t t = 0; t < n; t++) for (int k = 0; k < 3; k++) {
        uint32_t a = AT(tris, t).v[k];
        V3 p = AT(m.at, a), q = AT(m.at, AT(tris, t).v[(k + 1) % 3]), r = AT(m.at, AT(tris, t).v[(k + 2) % 3]);
        float turn = AT(thin, t) ? 0.f : acosf(withinf(dot(unit(sub(q, p)), unit(sub(r, p))), -1.f, 1.f));
        AT(corner, a) = add(AT(corner, a), mul(AT(face, t), turn));
    }
    // An edge's faces come in the order of the triangles, as they were to be added up.
    for (size_t e = 0; e < s.ends.n; e++) for (uint32_t i = AT(s.from, e); i < AT(s.from, e + 1); i++) {
        uint32_t t = AT(s.faces, i);
        if (!AT(thin, t)) AT(along, e) = add(AT(along, e), AT(face, t));
    }
    // Closed but for slivers: a body with a pinhole still has an inside.
    size_t open = 0;
    for (size_t e = 0; e < s.ends.n; e++) open += AT(s.from, e + 1) - AT(s.from, e) == 1;
    w->closed = open * 10 < s.ends.n;
    Ids edge_of = {0};
    SIZED(mem, edge_of, n * 3);
    for (size_t e = 0; e < s.ends.n; e++) for (uint32_t i = AT(s.from, e); i < AT(s.from, e + 1); i++) {
        uint32_t t = AT(s.faces, i);
        for (int k = 0; k < 3; k++) if (side_key(AT(tris, t).v[k], AT(tris, t).v[(k + 1) % 3]) == side_key(AT(s.ends, e).v[0], AT(s.ends, e).v[1])) AT(edge_of, t * 3 + (uint32_t)k) = (uint32_t)e;
    }
    SIZED(mem, w->ways, n);
    for (size_t t = 0; t < n; t++) {
        Tri f = AT(tris, t);
        V3 own = AT(face, t), by = own;
        // A sliver goes by the corners round it.
        if (AT(thin, t)) {
            V3 sum = v3(0.f, 0.f, 0.f);
            for (int k = 0; k < 3; k++) sum = add(sum, AT(about, f.v[k]));
            by = or_else(sum, own);
        }
        Ways o;
        o.n[0] = by;
        for (int k = 0; k < 3; k++) {
            o.n[1 + k] = or_else(AT(along, AT(edge_of, t * 3 + (size_t)k)), by);
            o.n[4 + k] = or_else(AT(corner, f.v[k]), own);
        }
        AT(w->ways, t) = o;
    }
    w->tree = bvh_new(mem, mesh_tri3s(mem, m.at, m.corners), threads);
    return w;
}

ClothWall *cloth_wall_part(Mem *mem, const Mesh *near, const Mesh *mesh, unsigned threads) {
    ClothWall *w = cloth_wall(mem, near, threads);
    w->closed = cloth_shut(mem, mesh, threads);
    if (w->closed) {
        Mesh t = joined(mem, mesh, threads);
        w->all = mesh_tri3s(mem, t.at, t.corners);
        w->parted = true;
    }
    return w;
}

bool cloth_wall_closed(const ClothWall *w) { return w->closed; }
Tri3s cloth_wall_tris(const ClothWall *w) { return w->tree.tris; }
Box3 cloth_wall_box(const ClothWall *w) { return bvh_box(&w->tree); }
ClothRings *cloth_wall_ends(ClothWall *w) { return &w->ends; }
bool cloth_wall_ray(const ClothWall *w, D3 p, D3 d, double far, double *t, D3 *way) {
    Hit h;
    if (!bvh_ray(&w->tree, narrow(p), narrow(d), (float)far, &h)) return false;
    *t = (double)h.t;
    *way = wide(AT(w->ways, h.tri).n[0]);
    return true;
}
bool cloth_wall_between(const ClothWall *w, D3 a, D3 b) { Hit h; return bvh_between(&w->tree, narrow(a), narrow(b), &h); }

/// Which of a triangle's ways out tells the side at `q` on it.
static int feature(const Tri3 *t, V3 q) {
    V3 a = t->p[0], b = t->p[1], c = t->p[2];
    float whole_ = mostf(len(cross(sub(b, a), sub(c, a))), 1e-20f);
    bool x = len(cross(sub(b, q), sub(c, q))) / whole_ < 1e-4f, y = len(cross(sub(c, q), sub(a, q))) / whole_ < 1e-4f, z = len(cross(sub(a, q), sub(b, q))) / whole_ < 1e-4f;
    if (!x && y && z) return 4;
    if (x && !y && z) return 5;
    if (x && y && !z) return 6;
    if (!x && !y && z) return 1;
    if (x && !y && !z) return 2;
    if (!x && y && !z) return 3;
    return 0;
}

static bool in_all(const ClothWall *as, V3 p) {
    ClothWall *w = (ClothWall *)(uintptr_t)as;        // only what is made once and kept is written, under its lock
    Winding *all = atomic_load_explicit(&w->whole, memory_order_acquire);
    if (!all) {
        pthread_mutex_lock(&w->lock);
        all = atomic_load_explicit(&w->whole, memory_order_relaxed);
        if (!all) {
            all = ONE(w->mem, Winding);
            *all = winding_new(w->mem, w->parted ? w->all : w->tree.tris, 1);
            atomic_store_explicit(&w->whole, all, memory_order_release);
        }
        pthread_mutex_unlock(&w->lock);
    }
    return winding_inside(all, p);
}

bool cloth_wall_look(const ClothWall *w, D3 p, float far, double *d, D3 *at, D3 *way) {
    Near near;
    if (!bvh_nearest(&w->tree, narrow(p), far, &near)) return false;
    D3 q = wide(near.at), off = dsub(p, q);
    double l = dlen(off);
    D3 n = wide(AT(w->ways, near.tri).n[feature(&AT(w->tree.tris, near.tri), narrow(q))]);
    // By the nearest face alone a place beside a hole, as in the skin left out under armour, or out over a face that a skin wrapped round the hem
    // of a mail shirt has folded over there, may be told it is deep inside where there is only air: further in than cloth sinks as it falls, all of
    // it must go round the place.
    bool inside = w->closed && ddot(off, n) < 0. && (l < SINKS || in_all(w, narrow(p)));
    *way = l > 1e-6 ? dmul(off, (inside ? -1. : 1.) / l) : n;
    *d = inside ? -l : l;
    *at = q;
    return true;
}

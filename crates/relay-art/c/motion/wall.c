#include <pthread.h>
#include "motion/move.h"

// ---- which side of a surface a place is on
typedef struct { uint32_t a, b, n; V3 way; } Fold;                          // an edge between two faces; n 0: a place for one
LIST(Fold, Folds);
static Fold *fold(Folds *t, uint32_t a, uint32_t b) {
    if (a > b) { uint32_t c = a; a = b; b = c; }
    size_t at = (size_t)(((uint64_t)a * 0x9e3779b97f4a7c15u) ^ ((uint64_t)b * 0xc2b2ae3d27d4eb4fu));
    for (at = (at ^ at >> 31) & (t->n - 1); t->p[at].n && (t->p[at].a != a || t->p[at].b != b);) at = (at + 1) & (t->n - 1);
    t->p[at].a = a;
    t->p[at].b = b;
    return &t->p[at];
}
static V3 or_else(V3 v, V3 n) { return dot(v, v) > 1e-20f ? unit(v) : n; }

Wall wall_new(Mem *mem, const Mesh *mesh) {
    Mem own;
    mem_open(&own);
    Mesh w = mesh_weld(&own, mesh, 1e-6f, 1), m = mesh_triangulate(&own, &w);
    size_t n = faces_of(&m), room = 16, edges = 0, open = 0;
    Wall o = {.tree = bvh_new(mem, mesh_tri3s(&own, m.at, m.corners), 1)};
    V3s face = {0}, corner = {0}, round = {0};
    Flags thin = {0};
    SIZED(&own, face, n);
    SIZED(&own, thin, n);
    SIZED(&own, corner, m.at.n);
    SIZED(&own, round, m.at.n);
    // A sliver that a skin wrapped round a crease left facing in, against the faces round it, has no say in which side is out: else a point
    // by it is told it is inside when it is not.
    for (size_t t = 0; t < n; t++) {
        const uint32_t *v = SPAN(m.corners, t * 3, 3);
        V3 a = AT(m.at, v[0]), b = AT(m.at, v[1]), c = AT(m.at, v[2]), e[3] = {sub(b, a), sub(c, b), sub(a, c)};
        float long_ = 0.f;
        for (int k = 0; k < 3; k++) long_ = mostf(long_, dot(e[k], e[k]));
        face.p[t] = unit(face_way(&m, t));
        thin.p[t] = len(cross(e[0], sub(c, a))) < long_ * 0.02f;
        if (!thin.p[t]) for (int k = 0; k < 3; k++) round.p[v[k]] = add(round.p[v[k]], face.p[t]);
    }
    while (room < n * 6) room *= 2;
    Folds folds = {0};
    SIZED(&own, folds, room);
    for (size_t t = 0; t < n; t++) {
        const uint32_t *v = SPAN(m.corners, t * 3, 3);
        // Clearly against them: along a smooth handle all its faces are slivers and those round them its ends, square to them.
        V3 by = v3(0.f, 0.f, 0.f), f = face.p[t];
        for (int k = 0; k < 3; k++) by = add(by, round.p[v[k]]);
        thin.p[t] = thin.p[t] && dot(f, by) < -0.1f * len(by);
        for (int k = 0; k < 3; k++) {
            uint32_t a = v[k], b = v[(k + 1) % 3], c = v[(k + 2) % 3];
            V3 p = AT(m.at, a);
            float turn = thin.p[t] ? 0.f : acosf(withinf(dot(unit(sub(AT(m.at, b), p)), unit(sub(AT(m.at, c), p))), -1.f, 1.f));
            corner.p[a] = add(corner.p[a], mul(f, turn));
            Fold *e = fold(&folds, a, b);
            if (!e->n++) edges++;
            if (!thin.p[t]) e->way = add(e->way, f);
        }
    }
    // Closed but for slivers: a body with a pinhole still has an inside.
    for (size_t i = 0; i < folds.n; i++) open += folds.p[i].n == 1;
    o.closed = open * 10 < edges;
    SIZED(mem, o.ways, n);
    for (size_t t = 0; t < n; t++) {
        const uint32_t *v = SPAN(m.corners, t * 3, 3);
        V3 f = face.p[t], by = v3(0.f, 0.f, 0.f);
        // A sliver goes by the corners round it.
        for (int k = 0; k < 3; k++) by = add(by, round.p[v[k]]);
        V3 way = thin.p[t] ? or_else(by, f) : f;
        o.ways.p[t].c[0] = way;
        for (int k = 0; k < 3; k++) {
            o.ways.p[t].c[1 + k] = or_else(fold(&folds, v[k], v[(k + 1) % 3])->way, way);
            o.ways.p[t].c[4 + k] = or_else(corner.p[v[k]], f);
        }
    }
    if (o.closed) {
        size_t cap = 0;
        o.whole = mem_grow(mem, NULL, &cap, 1, sizeof *o.whole);
        *o.whole = winding_new(mem, o.tree.tris, 1);
    }
    mem_close(&own);
    return o;
}

/// Which of a triangle's normals tells the side at `q` on it.
static int feature(const V3 *t, V3 q) {
    float all = mostf(len(cross(sub(t[1], t[0]), sub(t[2], t[0]))), 1e-20f);
    int off = 0;
    for (int k = 0; k < 3; k++) if (len(cross(sub(t[(k + 1) % 3], q), sub(t[(k + 2) % 3], q))) / all < 1e-4f) off |= 1 << k;
    static const int IS[8] = {0, 2, 3, 6, 1, 5, 4, 0};
    return IS[off];
}
static V3 narrowed(D3 p) { return v3((float)p.c[0], (float)p.c[1], (float)p.c[2]); }
bool wall_look(const Wall *w, D3 p, float far, double *dist, D3 *at, D3 *way) {
    Near near;
    if (!bvh_nearest(&w->tree, narrowed(p), far, &near)) return false;
    D3 q = wide(near.at), d = dsub(p, q), n = wide(AT(w->ways, near.tri).c[feature(AT(w->tree.tris, near.tri).p, near.at)]);
    double l = dlen(d);
    // By the nearest face alone a place beside a hole may be told it is deep inside where there is only air: that far in, all of it must go
    // round the place.
    bool inside = w->closed && ddot(d, n) < 0. && (l < 0.02 || winding_inside(w->whole, narrowed(p)));
    *dist = inside ? -l : l;
    *at = q;
    *way = l > 1e-6 ? dmul(d, (inside ? -1. : 1.) / l) : n;
    return true;
}

// ---- what stands round a body
const Stage stage_NONE = {.floored = true};

static const StageThing *thing(Mem *m, const char *name, const Mesh *mesh, bool made) {
    Box3 box;
    if (!mesh_box(mesh, &box)) return NULL;
    size_t cap = 0;
    StageThing *t = mem_grow(m, NULL, &cap, 1, sizeof *t);
    // Its walls, rays and pictures are all of triangles; a box comes with four corners a face.
    *t = (StageThing){.name = name, .mesh = mesh_triangulate(m, mesh), .made = made, .lo = box.lo, .hi = box.hi};
    t->wall = wall_new(m, &t->mesh);
    t->tree = bvh_new(m, mesh_tri3s(m, t->mesh.at, t->mesh.corners), 1);
    return t;
}
static const StageThing *moved(Mem *m, const StageThing *t, Elsewhere to, bool over) {
    Mesh k = mesh_copy(m, &t->mesh);
    for (size_t i = 0; i < k.at.n; i++) k.at.p[i] = to.to(to.of, k.at.p[i]);
    if (over) mesh_flip(m, &k);
    return thing(m, t->name, &k, t->made);
}
void stage_put(Mem *m, Stage *s, const char *name, const Mesh *mesh, bool made) {
    const StageThing *t = thing(m, name, mesh, made);
    if (t) PUSH(m, s->things, t);
}
void stage_moved(Mem *m, Stage *s, Elsewhere to, bool over) {
    for (size_t i = 0; i < s->things.n; i++) { const StageThing *t = moved(m, s->things.p[i], to, over); if (t) s->things.p[i] = t; }
}
void stage_cut(Mem *m, Stage *s, V3 at, Elsewhere to) {
    for (size_t i = 0; i < s->things.n; i++) {
        float z;
        if (!s->things.p[i]->made || !stage_under(s, i + 1, v3(at.c[0], at.c[1], at.c[2] + 0.05f), &z) || fabsf(z - at.c[2]) > 2e-3f) continue;
        const StageThing *t = moved(m, s->things.p[i], to, false);
        if (t) s->things.p[i] = t;
    }
}
Stage stage_copy(Mem *m, const Stage *s) {
    Stage o = {.floored = s->floored, .floor = s->floor};
    for (size_t i = 0; i < s->things.n; i++) PUSH(m, o.things, s->things.p[i]);
    for (size_t i = 0; i < s->loose.n; i++) PUSH(m, o.loose, s->loose.p[i]);
    return o;
}
void stage_give(Mem *m, Clip *c, const Stage *s) {
    size_t cap = 0;
    Stage *own = mem_grow(m, NULL, &cap, 1, sizeof *own);
    *own = *s;
    c->stage = own;
    c->things = s->things.n;
}
const char *stage_name(const Stage *s, size_t of) { return of == 0 ? "the floor" : of <= s->things.n ? s->things.p[of - 1]->name : ""; }
bool stage_from(const Stage *s, size_t of, V3 p, float most, Off *out) {
    if (of == 0) {
        if (!s->floored) return false;
        *out = (Off){p.c[2] - s->floor, ZWAY, 0};
        return out->far <= most;
    }
    for (size_t i = 0; i < s->loose.n; i++) if (s->loose.p[i] == of) return false;
    if (of > s->things.n) return false;
    const StageThing *t = s->things.p[of - 1];
    for (int k = 0; k < 3; k++) if (p.c[k] < t->lo.c[k] - most || p.c[k] > t->hi.c[k] + most) return false;
    double d;
    D3 at, n;
    if (!wall_look(&t->wall, wide(p), mostf(most, 0.5f), &d, &at, &n)) return false;
    *out = (Off){(float)d, narrowed(n), of};
    return (float)d <= most;
}
bool stage_under(const Stage *s, size_t of, V3 p, float *high) {
    if (of == 0 || of > s->things.n) return false;
    const StageThing *t = s->things.p[of - 1];
    for (int k = 0; k < 2; k++) if (p.c[k] < t->lo.c[k] || p.c[k] > t->hi.c[k]) return false;
    Hit h;
    if (!bvh_ray(&t->tree, p, v3(0.f, 0.f, -1.f), 100.f, &h)) return false;
    *high = p.c[2] - h.t;
    return true;
}
bool stage_off(const Stage *s, V3 p, float most, Off *out) {
    bool any = false;
    for (size_t k = 0; k <= s->things.n; k++) {
        Off o;
        if (!stage_from(s, k, p, most, &o) || (any && rank(o.far) >= rank(out->far))) continue;
        *out = o;
        any = true;
    }
    return any;
}

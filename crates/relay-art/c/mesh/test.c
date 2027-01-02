// The meshes and trees by themselves, with no Rust round them, for the tools that find memory errors and threads that clash (check.sh).
//   test true         what must hold of a ball, and of any soup when each triangle is asked in turn; one thread and eight the same
//   test fuzz <n>     n meshes spoilt at random: each is refused, or gone through whole
//   test cut <n>      n outlines, holes and places for holes that make no sense among them
//   test race <n>     n threads at once, each with a large mesh of its own and all asking one tree
// run: true
// run: fuzz 1500
// run: cut 4000
// threads: race 4
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "mesh/bvh.h"
#include "mesh/sights.h"
#include "mesh/close.h"
#include "mesh/winding.h"

static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float real(uint32_t *s) { return (float)next(s) / 16777216.f; }
static V3 some(uint32_t *s, float size) { V3 p; for (int k = 0; k < 3; k++) p.c[k] = (real(s) - 0.5f) * size; return p; }

/// All that came out, as one number: the same from both compilers and on any number of threads. A NaN is a NaN, whichever.
typedef struct { uint64_t h; } Sum;
static void take(Sum *s, uint64_t x) { s->h = (s->h ^ x) * 0x100000001B3u; s->h ^= s->h >> 29; }
static void take_f(Sum *s, float x) { uint32_t b = 1; if (x == x) memcpy(&b, &x, 4); take(s, b); }
static void take_v(Sum *s, V3 v) { for (int k = 0; k < 3; k++) take_f(s, v.c[k]); }
static void take_ids(Sum *s, Ids l) { take(s, l.n); for (size_t i = 0; i < l.n; i++) take(s, AT(l, i)); }
static void take_mesh(Sum *s, const Mesh *m) {
    for (size_t v = 0; v < m->at.n; v++) take_v(s, AT(m->at, v));
    take_ids(s, m->from); take_ids(s, m->corners);
    for (size_t l = 0; l < m->layers.n; l++) {
        const Layer *y = &AT(m->layers, l);
        take(s, y->by); take(s, strlen(y->name)); take(s, data_len(&y->data));
        if (y->data.kind == OF_U32) take_ids(s, y->data.u32);
        if (y->data.kind == OF_V3) for (size_t i = 0; i < y->data.v3.n; i++) take_v(s, AT(y->data.v3, i));
    }
}

static void dress(Mem *mem, Mesh *m) {
    uint32_t s = 5;
    Data part = {.kind = OF_U32}, normal = {.kind = OF_V3}, colour = {.kind = OF_RGBA8};
    memset(&part.u32, 0, sizeof part.u32); memset(&normal.v3, 0, sizeof normal.v3); memset(&colour.rgba, 0, sizeof colour.rgba);
    for (size_t f = 0; f < faces_of(m); f++) PUSH(mem, part.u32, (uint32_t)f);
    for (size_t c = 0; c < m->corners.n; c++) { V3 v = some(&s, 2.f); PUSH(mem, normal.v3, v); }
    for (size_t v = 0; v < m->at.n; v++) PUSH(mem, colour.rgba, ((Rgba){{(uint8_t)v, 2, 3, 4}}));
    if (!mesh_set(mem, m, "part", BY_FACE, &part) || !mesh_set(mem, m, "normal", BY_CORNER, &normal) || !mesh_set(mem, m, "color", BY_POINT, &colour)) give_up("a layer that fits was not taken");
    if (mesh_set(mem, m, "part", BY_POINT, &normal) && m->at.n != m->corners.n) give_up("a layer that does not fit was taken");
}

static Mesh ball(Mem *mem, uint32_t n, float r) {
    V3s at = {0};
    Ids from = {0}, corners = {0};
    PUSH(mem, at, v3(0.f, 0.f, r));
    for (uint32_t j = 1; j < n; j++) for (uint32_t i = 0; i < 2 * n; i++) {
        double a = (double)i / n * 3.141592653589793, e = (double)j / n * 3.141592653589793;
        PUSH(mem, at, v3(r * (float)(sin(e) * cos(a)), r * (float)(sin(e) * sin(a)), r * (float)cos(e)));
    }
    PUSH(mem, at, v3(0.f, 0.f, -r));
    uint32_t w = 2 * n, last = (uint32_t)at.n - 1;
    PUSH(mem, from, 0);
    for (uint32_t j = 0; j < n; j++) for (uint32_t i = 0; i < w; i++) {
        uint32_t k = (i + 1) % w, a = 1 + (j - 1) * w + i, b = 1 + (j - 1) * w + k, c = 1 + j * w + i, d = 1 + j * w + k;
        if (j == 0) { PUSH(mem, corners, 0); PUSH(mem, corners, c); PUSH(mem, corners, d); }
        else if (j == n - 1) { PUSH(mem, corners, a); PUSH(mem, corners, last); PUSH(mem, corners, b); }
        else { PUSH(mem, corners, a); PUSH(mem, corners, c); PUSH(mem, corners, d); PUSH(mem, corners, b); }
        PUSH(mem, from, (uint32_t)corners.n);
    }
    Mesh m = mesh_of_faces(mem, at, from, corners);
    dress(mem, &m);
    return m;
}
/// Faces of one to nine corners over points taken at random.
static Mesh soup(Mem *mem, uint32_t *s, size_t points, size_t faces) {
    V3s at = {0};
    Ids from = {0}, corners = {0};
    for (size_t v = 0; v < points; v++) { V3 p = some(s, 2.f); PUSH(mem, at, p); }
    PUSH(mem, from, 0);
    for (size_t f = 0; f < faces && points; f++) {
        for (uint32_t k = next(s) % 4 ? 3 : 1 + next(s) % 9; k; k--) PUSH(mem, corners, next(s) % (uint32_t)points);
        PUSH(mem, from, (uint32_t)corners.n);
    }
    Mesh m = mesh_of_faces(mem, at, from, corners);
    dress(mem, &m);
    return m;
}

static bool every_third(void *of, const Met *m) { take_f(of, m->t); take(of, m->tri); return m->tri % 3 == 0; }
static float boxes_met(void *of, uint32_t box, float far) { take(of, box); return far * 0.9f; }

/// Everything there is, done to one mesh.
static uint64_t whole_of(const Mesh *m, float dist, size_t asks, unsigned threads, uint32_t s) {
    Mem mem;
    mem_open(&mem);
    Sum o = {1469598103934665603u};
    Mesh w = mesh_weld(&mem, m, dist, threads), c = mesh_compact(&mem, &w), t = mesh_triangulate(&mem, m);
    take_mesh(&o, &w); take_mesh(&o, &c); take_mesh(&o, &t);
    // Without what lies on it a mesh is sewn up the same: its points, its corners and the layer that was asked for.
    const Mesh bare = mesh_bare(&mem, m, m->layers.n ? m->layers.p[0].name : NULL), sewn = mesh_weld(&mem, &bare, dist, threads);
    Mesh one = w;
    if (one.layers.n) one.layers.n = 1;
    Sum its = {1}, all_ = {1};
    take_mesh(&its, &sewn);
    take_mesh(&all_, &one);
    if (its.h != all_.h) give_up("a bare mesh is sewn up another way");
    // A mesh that goes while it is cut comes to the same one, and nothing of it is left.
    Mem gone;
    mem_open(&gone);
    Mesh last = mesh_copy(&gone, m);
    const Mesh cut_ = mesh_triangulate_last(&mem, &gone, &last);
    Sum whole_ = {1}, listed = {1};
    take_mesh(&whole_, &t);
    take_mesh(&listed, &cut_);
    if (whole_.h != listed.h || last.at.n || last.layers.n) give_up("a mesh cut list by list is another one");
    mem_close(&gone);
    Flags keep = {0};
    for (size_t f = 0; f < faces_of(m); f++) PUSH(&mem, keep, f % 5 != 2);
    Mesh k = mesh_keep(&mem, m, keep);
    Xf by = xf_at(d3(1., 2., 3.), d3(10., 20., 30.)), half = xf_scale(d3(-0.5, 1., 1.));
    by = xf_after(&by, &half);
    mesh_move(&mem, &k, &by);
    mesh_add(&mem, &k, &w);
    mesh_add(&mem, &k, &k);
    if (mesh_wrong(&k) || mesh_wrong(&c) || mesh_wrong(&t)) give_up("a mesh made of a good one is not good");
    take_mesh(&o, &k); take(&o, mesh_bytes(&k));
    EdgeMap e = edges_of(&mem, m, threads);
    Report r = mesh_report(m, threads), q = mesh_report_with(m, &e, threads);
    if (r.open != q.open || r.flipped != q.flipped || r.crowded != q.crowded || r.shells != q.shells) give_up("two counts of the same edges differ");
    take(&o, r.open); take(&o, r.shells); take(&o, r.flat); take_f(&o, (float)r.volume); take_v(&o, r.leak); take_ids(&o, e.corners);
    for (size_t i = 0; i < e.ends.n; i++) { uint32_t two[2] = {0, 0}; take(&o, edge_twins(&e, i, two)); take(&o, two[1]); }
    // Trees.
    Tri3s tris = mesh_tri3s(&mem, t.at, t.corners);
    Bvh b = bvh_new(&mem, tris, threads);
    Box3s boxes = {0};
    for (size_t i = 0; i < tris.n; i++) { const Tri3 *x = &AT(tris, i); PUSH(&mem, boxes, ((Box3){lower(lower(x->p[0], x->p[1]), x->p[2]), upper(upper(x->p[0], x->p[1]), x->p[2])})); }
    Boxes bx = boxes_new(&mem, boxes, threads);
    Tri3s twice = {0};
    for (int at = 0; at < 2; at++) for (size_t i = 0; i < tris.n; i++) { Tri3 x = AT(tris, i); for (int p = 0; p < 3; p++) x.p[p].c[0] += (float)at * 0.1f; PUSH(&mem, twice, x); }
    Moving mv;
    if (!moving_new(&mem, twice, 2, threads, &mv)) give_up("two moments are enough");
    Winding in = winding_of(&mem, m, threads);
    Ids near = {0};
    for (int turn = 0; turn < 2; turn++) {
        Wide wd = bvh_wide(&mem, &b, threads);
        for (size_t i = 0; i < asks; i++) {
            V3 p = some(&s, 3.f), d = some(&s, 2.f);
            if (i % 5 == 0 && tris.n) p = AT(tris, next(&s) % tris.n).p[0];
            if (i % 7 == 0) d.c[i % 3] = 0.f;
            if (i % 97 == 0) p.c[i % 3] = NAN;
            if (i % 89 == 0) d.c[i % 3] = INFINITY;
            float far = i % 3 ? FLT_MAX : 1.f;
            Hit h; Near n; Met x; Box3 four[4]; uint32_t kids[4]; float fan[FAN];
            bool a = bvh_ray(&b, p, d, far, &h);
            if (a) { take_f(&o, h.t); take(&o, h.tri); }
            if (a != bvh_meets(&b, p, d, far)) give_up("a ray that meets something meets nothing");
            if (wide_ray(&wd, p, d, far, &h)) take(&o, h.tri);
            if (bvh_between(&b, p, d, &h)) take(&o, h.tri);
            if (bvh_nearest(&b, p, 1e9f, &n)) { take_f(&o, n.d); take_v(&o, n.at); take(&o, n.tri); }
            if (wide_first(&wd, 0, p, d, far, every_third, &o, &x)) take_f(&o, x.u);
            take(&o, wide_passes(&wd, 0, p, d, far, every_third, &o));
            take(&o, (uint64_t)(int64_t)wide_under(&wd, next(&s) % 64, kids, four));
            if (wide_fan(&mem, &wd, p, unit(d), &d, 1, 0.5f, 200, &near, fan)) take_f(&o, fan[0]);
            boxes_walk(&bx, p, d, 3.f, boxes_met, &o);
            float when = i % 11 ? real(&s) : NAN;
            if (moving_first(&mv, p, d, far, when, every_third, &o, &x)) take_f(&o, x.v);
            take(&o, moving_passes(&mv, p, d, far, when, every_third, &o));
            if (tris.n) take_v(&o, moving_tri(&mv, next(&s) % (uint32_t)tris.n, when).p[2]);
            take_f(&o, winding_at(&in, p));
        }
        Box3 box;
        if (wide_box(&wd, &box)) take_v(&o, box.hi);
        if (moving_box(&mv, &box)) take_v(&o, box.lo);
        bvh_moved(&b, (Tri3s){twice.p ? twice.p + tris.n : NULL, tris.n, tris.n});
    }
    take(&o, bvh_bytes(&b) + winding_bytes(&in) + moving_bytes(&mv));
    mem_close(&mem);
    return o.h;
}

/// A lattice at once against each of its places by itself: the same bits, or it says that it does not know.
static int lattices(Mem *mem, uint32_t *s, const Mesh *of, size_t *odds) {
    enum { N = 7 };
    const Mesh t = mesh_triangulate(mem, of);
    const Bvh b = bvh_new(mem, mesh_tri3s(mem, t.at, t.corners), 4);
    CloseLeafs leaves = {0}; Ids leaf = {0}; CloseRoom room = {0};
    close_of(mem, &b, &leaves, &leaf);
    for (int i = 0; i < 60; i++) {
        float at[3][N];
        const V3 from = some(s, 3.f);
        const float step = 0.002f + 0.2f * real(s), far = i % 3 ? 0.05f + real(s) : 9.f;
        const size_t nx = 1 + next(s) % N, ny = 1 + next(s) % N, nz = 1 + next(s) % N;
        for (int k = 0; k < 3; k++) for (int j = 0; j < N; j++) at[k][j] = from.c[k] + step * (float)j;
        close_find(mem, &b, &leaf, from, v3(at[0][nx - 1], at[1][ny - 1], at[2][nz - 1]), far, &room.near);
        close_lattice(mem, leaves, (CloseAt){at[0], at[1], at[2], nx, ny, nz}, far, CLOSE_ON, &room);
        for (size_t at_ = 0; at_ < nx * ny * nz; at_++) {
            Near n;
            const bool is = bvh_nearest(&b, v3(at[0][at_ % nx], at[1][at_ / nx % ny], at[2][at_ / nx / ny]), far, &n);
            if (AT(room.odd, at_)) { ++*odds; continue; }
            const float d = AT(room.out, at_);
            if (is ? sqrtf(d) != n.d : d < far * far) return printf("of a lattice %a, by itself %a\n", (double)sqrtf(d), is ? (double)n.d : -1.), 1;
        }
    }
    return 0;
}
/// Rays from one place against each down the tree, from far off, from near by and from in a face, where it is seen from its edge.
static int arounds(Mem *mem, uint32_t *s, const Mesh *of) {
    const Mesh t = mesh_triangulate(mem, of);
    const Bvh b = bvh_new(mem, mesh_tri3s(mem, t.at, t.corners), 4);
    for (int i = 0; i < 40; i++) {
        const V3 o = i % 4 == 1 ? AT(t.at, next(s) % t.at.n) : some(s, i % 4 == 2 ? 0.3f : 2.5f);
        const Sights a = sights_new(mem, &b, o);
        for (int k = 0; k < 1500; k++) {
            V3 d = k % 5 == 0 ? unit(sub(AT(t.at, next(s) % t.at.n), o)) : k % 5 == 1 ? (V3){{(float)(k % 3 == 0), (float)(k % 3 == 1), k % 3 == 2 ? -1.f : 0.f}} : unit(some(s, 2.f));
            if (k % 50 == 7) d = mul(d, 1e-4f);
            const float reach = k % 11 ? 0.05f + 3.f * real(s) : HUGE_VALF;
            Hit h = {0}, g = {0};
            const bool is = bvh_ray(&b, o, d, reach, &h);
            if (sights_ray(&a, d, reach, &g) != is || g.t != h.t || g.tri != h.tri) return printf("ray %d of %d from one place %a, by itself %a\n", k, i, (double)g.t, (double)h.t), 1;
        }
    }
    return 0;
}
/// Rays from one point together against each by itself.
static int bunches(Mem *mem, uint32_t *s, const Mesh *of) {
    const Mesh t = mesh_triangulate(mem, of);
    const Bvh b = bvh_new(mem, mesh_tri3s(mem, t.at, t.corners), 4);
    const Wide w = bvh_wide(mem, &b, 4);
    for (int i = 0; i < 3000; i++) {
        const V3 o = i % 5 ? some(s, 2.5f) : AT(t.at, next(s) % t.at.n);
        const float reach = i % 3 ? 0.05f + 2.f * real(s) : 9.f;
        const size_t n = 1 + next(s) % FAN;
        V3 d[FAN], from[FAN];
        Hit far[FAN], which[FAN], any[FAN];
        for (size_t k = 0; k < n; k++) d[k] = i % 7 ? unit(some(s, 2.f)) : (V3){{(float)(k % 3 == 0), (float)(k % 3 == 1), k % 3 == 2 ? -1.f : 0.f}};
        wide_bunch(&w, o, d, n, reach, BUNCH_FAR, far);
        wide_bunch(&w, o, d, n, reach, BUNCH_WHICH, which);
        wide_bunch(&w, o, d, n, reach, BUNCH_ANY, any);
        for (size_t k = 0; k < n; k++) {
            Hit h = {0};
            if (!wide_ray(&w, o, d[k], reach, &h)) h = (Hit){FLT_MAX, 0};
            if (far[k].t != h.t || which[k].t != h.t || (h.t < FLT_MAX && which[k].tri != h.tri) || (any[k].t < FLT_MAX) != (h.t < FLT_MAX)) return printf("ray %zu of %d together %a, by itself %a\n", k, i, (double)far[k].t, (double)h.t), 1;
        }
        for (size_t k = 0; k < n; k++) { from[k] = add(o, some(s, 0.1f)); if (i % 2) d[k] = unit(add(d[0], some(s, 0.3f))); }
        wide_near(&w, from, d, n, reach, BUNCH_WHICH, which);
        for (size_t k = 0; k < n; k++) {
            Hit h = {0};
            if (!wide_ray(&w, from[k], d[k], reach, &h)) h = (Hit){FLT_MAX, 0};
            if (which[k].t != h.t || (h.t < FLT_MAX && which[k].tri != h.tri)) return printf("ray %zu of %d beside others %a, by itself %a\n", k, i, (double)which[k].t, (double)h.t), 1;
        }
    }
    return 0;
}
/// All that each of some rays beside each other meets, against each asked by itself: the same triangles at the same place to the last bit.
typedef struct { size_t n; struct { float t; uint32_t tri; } at[4096]; } Way;
static bool on_way(void *of, const Met *m) { Way *w = of; if (w->n < 4096) { w->at[w->n].t = m->t; w->at[w->n++].tri = m->tri; } return true; }
static void on_ways(void *of, size_t ray, float t, uint32_t tri) { const Met m = {.t = t, .tri = tri}; (void)on_way((Way *)of + ray, &m); }
static int by_way(const void *a, const void *b) { return memcmp(a, b, sizeof(float) + sizeof(uint32_t)); }
static int alls(Mem *mem, uint32_t *s, const Mesh *of) {
    const Mesh t = mesh_triangulate(mem, of);
    const Wide w = bvh_wide_over(mem, mesh_tri3s(mem, t.at, t.corners), 2);
    Way *all = calloc(FAN, sizeof *all), *one = calloc(1, sizeof *one);
    size_t met = 0;
    int bad = !all || !one;
    for (int i = 0; i < 2000 && !bad; i++) {
        const size_t n = 1 + next(s) % FAN;
        V3 o[FAN], d[FAN];
        float far[FAN];
        const V3 at = i % 5 ? some(s, 2.5f) : AT(t.at, next(s) % t.at.n), way = i % 7 ? unit(some(s, 2.f)) : v3(0.f, 0.f, i % 2 ? 1.f : -1.f);
        for (size_t k = 0; k < n; k++) { o[k] = i % 11 ? add(at, some(s, .1f)) : at; d[k] = i % 3 ? way : unit(add(way, some(s, 1.5f))); far[k] = k % 5 ? 3.f * real(s) : 9.f; all[k].n = 0; }
        wide_all(&w, o, d, far, n, on_ways, all);
        for (size_t k = 0; k < n && !bad; k++) {
            one->n = 0;
            (void)wide_passes(&w, 0, o[k], d[k], far[k], on_way, one);
            qsort(one->at, one->n, sizeof one->at[0], by_way);
            qsort(all[k].at, all[k].n, sizeof one->at[0], by_way);
            met += one->n;
            bad = one->n != all[k].n || memcmp(one->at, all[k].at, one->n * sizeof one->at[0]);
            if (bad) printf("ray %zu of %zu, asking %d, meets %zu together and %zu by itself\n", k, n, i, all[k].n, one->n);
        }
    }
    if (!bad && t.corners.n && met < 20) { printf("only %zu met by rays together\n", met); bad = 1; }
    free(all); free(one);
    return bad;
}
static bool all_ones(void *of, const Met *m) { (void)of; (void)m; return true; }
static bool even_ones(void *of, const Met *m) { (void)of; return m->tri % 2 == 0; }
/// The few triangles round a place answer a short ray as the whole tree does, or say that they cannot.
static int nooks(Mem *mem, uint32_t *s) {
    const Mesh m = ball(mem, 40, 1.f), t = mesh_triangulate(mem, &m);
    const Wide w = bvh_wide_over(mem, mesh_tri3s(mem, t.at, t.corners), 2);
    size_t asked = 0, met = 0, lost = 0;
    for (int i = 0; i < 4000; i++) {
        const V3 on = unit(some(s, 2.f)), by = some(s, .1f), at = add(on, by);
        const float reach = i % 9 ? .02f + .1f * real(s) : 3.f;
        Cove a;
        if (!wide_cove(&w, at, reach, &a)) { if (a.reach > 0.f) return printf("a nook that is too full holds something\n"), 1; continue; }
        for (int k = 0; k < 20; k++) {
            const V3 o = add(at, some(s, reach)), d = unit(some(s, 2.f));
            const float far = reach * real(s);
            Met x = {0}, y = {0};
            if (!cove_holds(&a, o, d, far)) continue;
            const int is = cove_first(&a, o, d, far, i % 2 ? even_ones : all_ones, NULL, &x);
            if (is < 0) { lost++; continue; }
            const bool as = wide_first(&w, 0, o, d, far, i % 2 ? even_ones : all_ones, NULL, &y);
            asked++; met += as;
            if (is != as || (as && memcmp(&x, &y, sizeof x))) return printf("a ray in a nook %d %a, by the whole tree %d %a\n", is, (double)x.t, as, (double)y.t), 1;
        }
    }
    return asked < 20000 || met < 4000 || lost > 40 ? printf("%zu rays asked in nooks, %zu of them met something and %zu did not know\n", asked, met, lost), 1 : 0;
}
static double clock_(void) { struct timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return (double)t.tv_sec + (double)t.tv_nsec * 1e-9; }
/// A ray that may go on for ever and meets nothing costs what one with an end costs: it does not go through the whole tree.
static int endless(Mem *mem, uint32_t *s) {
    const Mesh m = ball(mem, 90, 1.f), t = mesh_triangulate(mem, &m);
    const Bvh b = bvh_new(mem, mesh_tri3s(mem, t.at, t.corners), 4);
    static const float FAR[4] = {1e6f, FLT_MAX, INFINITY, 1e6f};
    double took[4] = {0.};
    for (int k = 0; k < 4; k++) for (int i = 0; i < 40; i++) {
        V3 p = add(mul(unit(some(s, 2.f)), 1.5f), v3(0.f, 0.f, 3.f)), d = add(some(s, 1.f), v3(0.f, 0.f, 1.f));
        Hit h;
        const double from = clock_();
        const bool met = bvh_ray(&b, p, d, FAR[k], &h) || bvh_meets(&b, p, d, FAR[k]);
        took[k] += clock_() - from;
        if (met) return puts("a ray away from a ball meets it"), 1;
    }
    for (int k = 1; k < 3; k++) if (took[k] > (took[0] + took[3]) * 20. + 1e-3) return printf("a ray without an end that meets nothing: %.1f us, one with an end %.1f us\n", took[k] / 80. * 1e6, took[0] / 80. * 1e6), 1;
    return 0;
}
static int truths(void) {
    Mem mem;
    mem_open(&mem);
    uint32_t s = 11;
    // A ball: closed, of one piece, right side out, and its middle inside it.
    Mesh m = ball(&mem, 24, 1.f);
    Report r = mesh_report(&m, 4);
    if (!r.closed || r.genus || r.shells != 1 || r.inside_out || fabs(r.volume - 4.1887902) > 0.05) return printf("the ball is none: volume %f\n", r.volume), 1;
    mesh_flip(&mem, &m);
    if (mesh_report(&m, 1).inside_out != 1) return puts("turned over it is not inside out"), 1;
    mesh_flip(&mem, &m);
    // A small ball in a large one is shut in, the large one is not, nor is one beside it.
    for (int k = 0; k < 2; k++) {
        const Mesh round_[] = {ball(&mem, 24, 1.f), ball(&mem, 24, .4f)}, of[] = {mesh_triangulate(&mem, &round_[0]), mesh_triangulate(&mem, &round_[1])};
        V3s at = {0};
        Tris tris = {0};
        Ids piece = {0};
        for (uint32_t b = 0; b < 2; b++) {
            const uint32_t from = (uint32_t)at.n;
            for (size_t i = 0; i < of[b].at.n; i++) PUSH(&mem, at, add(of[b].at.p[i], v3(b && k ? 1.2f : 0.f, 0.f, 0.f)));
            for (size_t f = 0; f < faces_of(&of[b]); f++) { const uint32_t *c = SPAN(of[b].corners, f * 3, 3); PUSH(&mem, tris, ((Tri){{c[0] + from, c[1] + from, c[2] + from}})); PUSH(&mem, piece, b); }
        }
        const Mesh two = mesh_of_tris(&mem, at, tris);
        if (mesh_shut_in(&two, piece, 1) != !k || mesh_shut_in(&two, piece, 0)) return printf("a ball %s another is taken wrongly\n", k ? "beside" : "in"), 1;
    }
    Winding in = winding_of(&mem, &m, 4);
    for (int i = 0; i < 2000; i++) { V3 p = some(&s, 3.f); float l = len(p); if (l < 0.95f || l > 1.05f) if (winding_inside(&in, p) != (l < 1.f)) return puts("inside is outside"), 1; }
    // Each triangle asked in turn, against the trees.
    Mesh t = soup(&mem, &s, 300, 500);
    t = mesh_triangulate(&mem, &t);
    Tri3s tris = mesh_tri3s(&mem, t.at, t.corners);
    Bvh b = bvh_new(&mem, tris, 4);
    Wide w = bvh_wide(&mem, &b, 4);
    size_t met = 0;
    for (int i = 0; i < 3000; i++) {
        V3 p = some(&s, 3.f), d = some(&s, 2.f);
        float best = FLT_MAX;
        for (size_t k = 0; k < tris.n; k++) best = leastf(best, len(sub(nearest_on(p, &AT(tris, k)), p)));
        Near n;
        if (!bvh_nearest(&b, p, 100.f, &n) || fabsf(n.d - best) > 1e-6f) return printf("nearest %g, not %g\n", (double)n.d, (double)best), 1;
        Hit x = {0}, y = {0};
        bool a = bvh_ray(&b, p, d, FLT_MAX, &x), c = wide_ray(&w, p, d, FLT_MAX, &y);
        if (a != c || (a && fabsf(x.t - y.t) > 1e-3f * (1.f + x.t))) return printf("two trees, two answers: %g and %g\n", (double)x.t, (double)y.t), 1;
        met += a;
    }
    // Of triangles where they lie, corners shared or wide apart, some of them only: the same tree as of a list of them.
    typedef struct { uint32_t salt; V3 at; } Apart;
    typedef struct { uint32_t c[3], salt; } Named;
    LIST(Apart, Aparts);
    LIST(Named, Nameds);
    Aparts wide_ = {0};
    Nameds named = {0};
    Ids odd_ = {0};
    Tri3s half = {0};
    for (size_t v = 0; v < t.at.n; v++) PUSH(&mem, wide_, ((Apart){7, AT(t.at, v)}));
    for (size_t k = 0; k < tris.n; k++) PUSH(&mem, named, ((Named){{AT(t.corners, k * 3), AT(t.corners, k * 3 + 1), AT(t.corners, k * 3 + 2)}, 9}));
    for (size_t k = 1; k < tris.n; k += 2) { PUSH(&mem, odd_, (uint32_t)k); PUSH(&mem, half, AT(tris, k)); }
    TriPlaces some_ = mesh_places(t.at, t.corners);
    some_.which = odd_.p;
    some_.n = odd_.n;
    const TriPlaces lies[3] = {mesh_places(t.at, t.corners), {.n = named.n, .at = &wide_.p->at, .corner = named.p, .at_step = sizeof(Apart), .corner_step = sizeof(Named)}, some_};
    const Wide alone[2] = {bvh_wide_over(&mem, tris, 3), bvh_wide_over(&mem, half, 1)};
    for (int kind = 0; kind < 3; kind++) for (unsigned threads = 1; threads < 6; threads += 4) {
        const Wide *is = &alone[kind == 2], by = bvh_wide_of(&mem, lies[kind], threads);
        for (int i = 0; i < 1000; i++) {
            const V3 p = some(&s, 3.f), d = some(&s, 2.f);
            Hit x = {0}, y = {0};
            const bool one = wide_ray(is, p, d, FLT_MAX, &x), other = wide_ray(&by, p, d, FLT_MAX, &y);
            if (one != other || (one && (x.t != y.t || x.tri != y.tri))) return puts("a tree over triangles where they lie is another one"), 1;
        }
    }
    if (endless(&mem, &s)) return 1;
    size_t odds = 0;
    const Mesh round = ball(&mem, 40, 1.f), few = soup(&mem, &s, 5, 3);
    if (lattices(&mem, &s, &round, &odds) || lattices(&mem, &s, &t, &odds) || lattices(&mem, &s, &few, &odds)) return 1;
    if (nooks(&mem, &s)) return 1;
    if (bunches(&mem, &s, &round) || bunches(&mem, &s, &t) || bunches(&mem, &s, &few)) return 1;
    if (alls(&mem, &s, &round) || alls(&mem, &s, &t) || alls(&mem, &s, &few)) return 1;
    if (arounds(&mem, &s, &round) || arounds(&mem, &s, &t) || arounds(&mem, &s, &few)) return 1;
    printf("a ball, and 3000 questions, %zu rays met, %zu places of lattices left open; ", met, odds);
    // One thread and eight.
    uint64_t all = 0;
    for (int kind = 0; kind < 4; kind++) {
        Mesh k = kind == 0 ? ball(&mem, 9, 1.f) : kind == 1 ? ball(&mem, 60, 1.f) : kind == 2 ? soup(&mem, &s, 0, 0) : soup(&mem, &s, 40000, 70000);
        uint64_t one = whole_of(&k, 0.01f, 150, 1, 3), eight = whole_of(&k, 0.01f, 150, 8, 3);
        if (one != eight) return printf("mesh %d is not the same on eight threads\n", kind), 1;
        all = all * 31 + one;
    }
    printf("one thread and eight the same, %016llx\n", (unsigned long long)all);
    mem_close(&mem);
    return 0;
}

static float odd(uint32_t *s) {
    static const float O[] = {0.f, -0.f, 1e38f, -1e38f, 1e-40f, 1e9f, NAN, INFINITY, -INFINITY, 0.5f};
    return O[next(s) % 10];
}
static int fuzz(unsigned n) {
    unsigned refused = 0, whole_ = 0;
    uint64_t all = 0;
    for (unsigned i = 0; i < n; i++) {
        uint32_t s = i * 2654435761u + 5;
        Mem mem;
        mem_open(&mem);
        size_t points = 1 + next(&s) % 60, faces = next(&s) % 90;
        Mesh m = next(&s) % 4 ? soup(&mem, &s, points, faces) : ball(&mem, 3 + (uint32_t)points % 8, 1.f);
        float dist = next(&s) % 4 ? 0.05f : odd(&s);
        for (uint32_t k = next(&s) % 5; k; k--) {
            uint32_t at = next(&s);
            size_t c = m.corners.n ? at % m.corners.n : 0;
            switch (next(&s) % 10) {
                case 0: case 1: AT(m.at, at % m.at.n).c[at % 3] = odd(&s); break;
                case 2: if (m.corners.n) AT(m.corners, c) = next(&s) % 2 ? next(&s) : next(&s) % (uint32_t)m.at.n; break;
                case 3: AT(m.from, at % m.from.n) = next(&s) % 2 ? UINT32_MAX : next(&s) % 40; break;
                case 4: if (m.corners.n) m.corners.n = c; break;
                case 5: m.from.n = at % (m.from.n + 1); break;
                case 6: m.at.n = 1 + at % m.at.n; break;
                case 7: for (size_t v = 0; v < m.at.n; v++) AT(m.at, v).c[at % 3] = 0.f; break;
                case 8: { Data *d = &AT(m.layers, at % m.layers.n).data; if (next(&s) % 2) d->kind = OF_U32 + 1 + at % 9; else if (d->kind == OF_V3) d->v3.n /= 2; break; }
                case 9: if (m.from.n > 2) AT(m.from, at % (m.from.n - 1)) = AT(m.from, at % (m.from.n - 1) + 1); break;
            }
        }
        if (mesh_wrong(&m)) refused++; else { unsigned threads = 1 + next(&s) % 4; all = all * 31 + whole_of(&m, dist, 12, threads, s); whole_++; }
        mem_close(&mem);
    }
    printf("%u spoilt meshes: %u refused, %u gone through, %016llx\n", n, refused, whole_, (unsigned long long)all);
    return 0;
}

/// Squares on their points in rows, as a grating has them: the triangles cover the plate without its holes, none lies over another.
static bool rows(unsigned i) {
    uint32_t s = i * 2654435761u + 5;
    Mem mem;
    mem_open(&mem);
    const double w = 0.1 + 0.4 * (double)real(&s) * 0.5, h = 0.1 + 0.4 * fabs((double)real(&s)) * 0.5, cell = 0.03 + 0.02 * fabs((double)real(&s)), r = cell * 0.41 * sqrt(2.), step = cell * sqrt(2.) / 2.;
    D2s at = {0};
    Ids holes = {0};
    for (int k = 0; k < 4; k++) PUSH(&mem, at, (D2){{k == 0 || k == 3 ? -fabs(w) : fabs(w), k < 2 ? -h : h}});
    double want = 8. * fabs(w) * h, got = 0.;
    for (int y = -30; y <= 30; y++) for (int x = -30; x <= 30; x++) {
        const double cx = x * step, cy = y * step;
        if ((x + y) % 2 || fabs(cx) + r > fabs(w) - cell * 0.2 || fabs(cy) + r > h - cell * 0.2) continue;
        PUSH(&mem, holes, (uint32_t)at.n);
        for (int k = 0; k < 4; k++) { const double a = 6.283185307179586 * k / 4.; PUSH(&mem, at, (D2){{cx + r * cos(a), cy + r * sin(a)}}); }
        want -= 4. * r * r;
    }
    const Tris t = mesh_polygon(&mem, at, holes);
    for (size_t k = 0; k < t.n; k++) {
        const D2 a = AT(at, AT(t, k).v[0]), b = AT(at, AT(t, k).v[1]), c = AT(at, AT(t, k).v[2]);
        got += fabs((b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (c.c[0] - a.c[0]) * (b.c[1] - a.c[1]));
    }
    mem_close(&mem);
    return fabs(got - want) <= want * 1e-6;
}
static int cut(unsigned n) {
    for (unsigned i = 0; i < 200; i++) if (!rows(i)) return printf("grating %u: its triangles don't cover it as it is\n", i), 1;
    size_t tris = 0, none = 0;
    for (unsigned i = 0; i < n; i++) {
        uint32_t s = i * 2654435761u + 9;
        Mem mem;
        mem_open(&mem);
        D2s at = {0};
        Ids holes = {0};
        uint32_t points = next(&s) % 130, grid = next(&s) % 2;
        for (uint32_t k = 0; k < points; k++) {
            double a = k * 6.283185307179586 / points, r = 1. + (double)real(&s);
            D2 p = {{r * cos(a), r * sin(a)}};
            if (grid) p = (D2){{floor(p.c[0] * 4.), floor(p.c[1] * 4.)}};
            if (next(&s) % 300 == 0) p.c[k % 2] = (double)odd(&s);
            PUSH(&mem, at, p);
        }
        for (uint32_t k = next(&s) % 4; k; k--) { uint32_t h = next(&s) % (points + 3); PUSH(&mem, holes, h); }
        Tris t = mesh_polygon(&mem, at, holes);
        for (size_t k = 0; k < t.n; k++) for (int c = 0; c < 3; c++) if (AT(t, k).v[c] >= at.n) return puts("a corner that is not of the outline"), 1;
        tris += t.n; none += !t.n;
        mem_close(&mem);
    }
    printf("%u outlines: %zu triangles, %zu could not be cut\n", n, tris, none);
    return 0;
}

typedef struct { const Bvh *b; uint64_t out; } Racer;
static void *racer(void *of) {
    Racer *r = of;
    Mem mem;
    mem_open(&mem);
    uint32_t s = 4;
    Mesh m = soup(&mem, &s, 30000, 70000);
    r->out = whole_of(&m, 0.01f, 20, 4, 3);
    Sum o = {1};
    for (int i = 0; i < 2000; i++) { Near n; if (bvh_nearest(r->b, some(&s, 2.f), 9.f, &n)) take(&o, n.tri); }
    r->out += o.h;
    mem_close(&mem);
    return NULL;
}
static int race(unsigned n) {
    pthread_t t[16];
    Racer r[16];
    if (n > 16) n = 16;
    Mem mem;
    mem_open(&mem);
    Mesh m = ball(&mem, 40, 1.f), w = mesh_triangulate(&mem, &m);
    Bvh b = bvh_new(&mem, mesh_tri3s(&mem, w.at, w.corners), 4);
    for (unsigned i = 0; i < n; i++) { r[i] = (Racer){&b, 0}; if (pthread_create(&t[i], NULL, racer, &r[i])) return 1; }
    for (unsigned i = 0; i < n; i++) pthread_join(t[i], NULL);
    bool same = true;
    for (unsigned i = 1; i < n; i++) same &= r[i].out == r[0].out;
    mem_close(&mem);
    printf("%u at once: %s\n", n, same ? "all the same" : "NOT THE SAME");
    return !same;
}

int main(int n, char **arg) {
    if (n > 1 && !strcmp(arg[1], "true")) return truths();
    if (n > 2 && !strcmp(arg[1], "fuzz")) return fuzz((unsigned)atoi(arg[2]));
    if (n > 2 && !strcmp(arg[1], "cut")) return cut((unsigned)atoi(arg[2]));
    if (n > 2 && !strcmp(arg[1], "race")) return race((unsigned)atoi(arg[2]));
    return 2;
}

// Things broken and dented by themselves, for the checkers:
//   test apart <threads>    a box, a wall, a plank, a pane, a pot, a chair of ten boxes, each broken as every stuff: closed, all of it there, broken faces told
//   test dents <threads>    the same hit in two places as every stuff
//   test bad <n>            n of all that spoilt: numbers that are none, meshes open or of nothing
// run: apart 1
// run: dents 1
// run: bad 60
// threads: apart 8
// threads: dents 8
#include <stdio.h>
#include <stdlib.h>
#include "crack/in.h"

static uint64_t sum = 14695981039346656037u;
static void put(const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) sum = (sum ^ b[i]) * 1099511628211u; }
static void box(Mem *m, V3s *at, Tris *t, D3 lo, D3 hi) {
    static const uint32_t SIDE[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}}; const uint32_t o = (uint32_t)at->n;
    for (int i = 0; i < 8; i++) PUSH(m, *at, v3((float)(i & 1 ? hi : lo).c[0], (float)(i & 2 ? hi : lo).c[1], (float)(i & 4 ? hi : lo).c[2]));
    for (int i = 0; i < 6; i++) for (int k = 1; k < 3; k++) PUSH(m, *t, ((Tri){{o + SIDE[i][0], o + SIDE[i][k], o + SIDE[i][k + 1]}}));
}
/// Turned about z, from the axis to the axis, outside anticlockwise.
static void lathed(Mem *m, V3s *at, Tris *t, const double (*rz)[2], uint32_t n, uint32_t sides) {
    const uint32_t o = (uint32_t)at->n;
    PUSH(m, *at, v3(0.f, 0.f, (float)rz[0][1]));
    for (uint32_t i = 1; i + 1 < n; i++) for (uint32_t k = 0; k < sides; k++) { const double a = (double)k / sides * TAU_; PUSH(m, *at, v3((float)(cos(a) * rz[i][0]), (float)(sin(a) * rz[i][0]), (float)rz[i][1])); }
    PUSH(m, *at, v3(0.f, 0.f, (float)rz[n - 1][1]));
    const uint32_t last = (uint32_t)at->n - 1;
    for (uint32_t k = 0; k < sides; k++) {
        const uint32_t j = (k + 1) % sides;
        PUSH(m, *t, ((Tri){{o, o + 1 + j, o + 1 + k}})); PUSH(m, *t, ((Tri){{last, last - sides + k, last - sides + j}}));
        for (uint32_t i = 0; i + 3 < n; i++) { const uint32_t p = o + 1 + i * sides + k, q = o + 1 + i * sides + j; PUSH(m, *t, ((Tri){{p, q, q + sides}})); PUSH(m, *t, ((Tri){{p, q + sides, p + sides}})); }
    }
}
enum { THINGS = 6 };
static Mesh thing(Mem *m, int k) {
    static const double POT[][2] = {{0., 0.}, {.05, 0.}, {.09, .1}, {.085, .23}, {.045, .28}, {.06, .33}, {.055, .332}, {.039, .28}, {.079, .228}, {.084, .102}, {.045, .012}, {0., .012}};
    V3s at = {0}; Tris t = {0};
    if (k == 0) box(m, &at, &t, d3(-.2, -.2, 0.), d3(.2, .2, .4));
    if (k == 1) box(m, &at, &t, d3(-1., -.12, 0.), d3(1., .12, 1.6));
    if (k == 2) box(m, &at, &t, d3(-.6, -.07, 0.), d3(.6, .07, .025));
    if (k == 3) box(m, &at, &t, d3(-.3, -.003, 0.), d3(.3, .003, .8));
    if (k == 4) lathed(m, &at, &t, POT, (uint32_t)(sizeof POT / sizeof *POT), 24);
    if (k == 5) {
        box(m, &at, &t, d3(-.2, -.2, .43), d3(.2, .2, .46));
        for (int i = 0; i < 4; i++) { const double x = i & 1 ? .18 : -.18, y = i & 2 ? .18 : -.18; box(m, &at, &t, d3(x - .02, y - .02, 0.), d3(x + .02, y + .02, .43)); }
        for (int i = 0; i < 2; i++) { const double x = i ? .18 : -.18; box(m, &at, &t, d3(x - .02, .16, .46), d3(x + .02, .2, .95)); box(m, &at, &t, d3(-.16, .17, .6 + i * .2), d3(.16, .19, .68 + i * .2)); }
    }
    Mesh o = mesh_of_tris(m, at, t); Ids mat = {0};
    for (size_t i = 0; i < t.n; i++) PUSH(m, mat, 2);
    set_u32(m, &o, "mat", BY_FACE, mat);
    solid_box_uv(m, &o, 3, 1., (D2){{0., 0.}});
    return o;
}
static double holds(const Mesh *of) {
    Mem own; mem_open(&own); const Mesh t = mesh_triangulate(&own, of); double v = 0.;
    for (size_t f = 0; f < faces_of(&t); f++) { const Tri3 x = tri3_at(&t, f); v += ddot(wide(x.p[0]), dcross(wide(x.p[1]), wide(x.p[2]))) / 6.; }
    mem_close(&own);
    return v;
}
static bool bad_(const char *what, int k, int of) { printf("%s: thing %d as %s\n", what, k, crack_stuffs[of]); return false; }
static bool shut_(const Mesh *of) { const Report r = mesh_report(of, 1); return !r.open; }
static bool apart_all(unsigned threads) {
    for (int k = 0; k < THINGS; k++) for (int s = 0; s < CRACK_STUFFS; s++) {
        Mem own, *m = &own; mem_open(m);
        const Mesh whole_ = thing(m, k), *parts[1] = {&whole_}; const D3 hit = k == 3 ? d3(.05, 0., .5) : d3(.1, -.1, .2);
        const Crack how = {.of = (CrackStuff)s, .n = 11, .seed = (uint64_t)k + 3, .along = d3(1., 1., 1.), .hit = k % 2 ? &hit : NULL}; Meshes out = {0}; V3s mid = {0};
        const Why why = crack_pieces(m, parts, 1, &how, 7, threads, &out, &mid);
        if (why) { printf("%s\n", why); return bad_("refused", k, s); }
        double all = 0.; size_t shown = 0;
        for (size_t i = 0; i < out.n; i++) {
            const Mesh *p = &out.p[i]; const Ids *mat = u32s(p, "mat");
            all += holds(p);
            if (!shut_(p)) return bad_("a piece is open", k, s);
            for (size_t f = 0; mat && f < mat->n; f++) { if (mat->p[f] != 7 && mat->p[f] != 2) return bad_("a face of no material", k, s); shown += mat->p[f] == 7; }
            put(p->at.p, p->at.n * sizeof *p->at.p); put(p->corners.p, p->corners.n * sizeof *p->corners.p); put(&mid.p[i], sizeof mid.p[i]);
        }
        // The chair's boxes and all else are there still, but for crumbs; sheet that is bent holds what it holds.
        const double was = holds(&whole_);
        if (s != CRACK_SHEET && fabs(all - was) > .012 * was) { printf("%g of %g\n", all, was); return bad_("some of it is gone", k, s); }
        if (out.n < 2 || !shown) return bad_("not broken", k, s);
        // Bricks are as large as they are, and a wall of glue is a wall.
        if (k < 5 && s != CRACK_BRICK && s != CRACK_PLASTER && (out.n < 9 || out.n > 14)) { printf("%zu pieces\n", out.n); return bad_("not as many as were asked for", k, s); }
        mem_close(m);
    }
    return true;
}
static bool dents_all(unsigned threads) {
    for (int k = 0; k < THINGS; k++) for (int s = 0; s < CRACK_STUFFS; s++) {
        Mem own, *m = &own; mem_open(m);
        const Mesh whole_ = thing(m, k); Dented how = {.of = s, .seed = 5, .r = k == 2 || k == 4 ? .03 : k == 3 ? .05 : 0.}; Mesh out;
        PUSH(m, how.at, d3(.1, -.1, .2)); PUSH(m, how.at, d3(-.1, .1, .4));
        const Why why = crack_dent(m, &whole_, &how, threads, &out);
        if (why) { printf("%s\n", why); return bad_("refused", k, s); }
        const double was = holds(&whole_), is = holds(&out);
        if (!shut_(&out)) return bad_("open where it was hit", k, s);
        if (!(is < was * 1.01) || is < was * .55) { printf("%g of %g\n", is, was); return bad_("too much of it", k, s); }
        put(out.at.p, out.at.n * sizeof *out.at.p); put(out.corners.p, out.corners.n * sizeof *out.corners.p);
        mem_close(m);
    }
    return true;
}
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static void spoilt(uint32_t s) {
    static const double BAD[8] = {0., -1., 1e30, -1e30, NAN, INFINITY, -INFINITY, 1e-30};
    Mem own, *m = &own; mem_open(m);
    Mesh it = thing(m, (int)(next(&s) % THINGS)); const Mesh *parts[2] = {&it, &it};
    for (int i = 0; i < 3; i++) if (next(&s) % 3 == 0) { const size_t at = next(&s) % it.at.n; it.at.p[at].c[next(&s) % 3] = (float)BAD[next(&s) % 8]; }
    if (next(&s) % 4 == 0) { it.from.n -= 2; it.corners.n -= 6; for (size_t i = 0; i < it.layers.n; i++) { Layer *l = &it.layers.p[i]; if (l->by == BY_FACE) l->data.u32.n -= 2; else if (l->by == BY_CORNER) l->data.v2.n -= 6; } }
    D3 hit = d3(.1, 0., .1); hit.c[next(&s) % 3] = BAD[next(&s) % 8];
    const Crack how = {.of = (CrackStuff)(next(&s) % CRACK_STUFFS), .n = next(&s) % 14, .seed = s, .along = d3(BAD[next(&s) % 8], 1., 1.), .hit = next(&s) % 2 ? &hit : NULL, .size = next(&s) % 3 ? 0. : BAD[next(&s) % 8]}; Meshes out = {0}; V3s mid = {0};
    const Why a = crack_pieces(m, parts, 1 + next(&s) % 2, &how, 3, 1, &out, &mid);
    Dented hurt = {.of = (int)(next(&s) % CRACK_STUFFS), .seed = s, .way = d3(0., BAD[next(&s) % 8], 0.), .r = next(&s) % 2 ? 0. : BAD[next(&s) % 8], .deep = next(&s) % 2 ? 0. : BAD[next(&s) % 8]}; Mesh o = {0};
    PUSH(m, hurt.at, hit);
    const Why b = crack_dent(m, &it, &hurt, 1, &o);
    const uint8_t told[2] = {a != NULL, b != NULL}; put(told, 2);
    mem_close(m);
}
int main(int n, char **a) {
    if (n < 3) return 1;
    const unsigned threads = (unsigned)atoi(a[2]);
    if (!strcmp(a[1], "apart")) { if (!apart_all(threads)) return 1; }
    else if (!strcmp(a[1], "dents")) { if (!dents_all(threads)) return 1; }
    else if (!strcmp(a[1], "bad")) for (unsigned i = 0; i < threads; i++) spoilt(1000 + i * 7);
    else return 1;
    printf("%s: %016llx\n", a[1], (unsigned long long)sum);
    return 0;
}

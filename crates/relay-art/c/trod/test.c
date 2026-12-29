// Soft ground by itself, for the tools that find memory errors and threads that clash (check.sh).
//   test pressed       what is pressed away and what lies beside it agree by the stuff's rule, the model has one clean edge all round and lies even
//                      there, its water is under what is about it; one thread and three make the same
//   test spoilt <n>    n of them of odd numbers: refused with a reason, or made
//   test race <n>      n threads at once, of one that is kept
// run: pressed
// run: spoilt 60
// threads: race 3
#include <stdio.h>
#include <stdlib.h>
#include "trod/in.h"

static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static uint64_t more(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 0x100000001B3u; return h ^ h >> 29; }
/// Whatever is asked for is a box, 0.4 by 0.25 and 0.3 high, 0.1 of it in the ground.
static Why a_box(void *of, Mem *m, const RShape *s, size_t most_, Mesh *out) {
    V3s at = {0}; Tris t = {0}; static const uint32_t F[12][3] = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4}, {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}};
    (void)of; (void)s; (void)most_;
    for (int i = 0; i < 8; i++) PUSH(m, at, v3(i & 1 ? 0.5f : 0.1f, i & 2 ? 0.4f : 0.15f, i & 4 ? 0.2f : -0.1f));
    for (int i = 0; i < 12; i++) PUSH(m, t, (Tri){{F[i][0], F[i][1], F[i][2]}});
    *out = mesh_of_tris(m, at, t);
    return NULL;
}
static RGround usual(Mem *m, int kind, double wet) {
    RGround g = {.kind = recipe_words(trod_kinds[kind]), .size = {{1.3, 1.}}, .seed = 5, .wet = wet, .tris = 12000}; RTread t = {.kind = T("boot"), .size = 1., .deep = 1.}, c = {.kind = T("cart"), .size = 1., .deep = 1.}, d = {.kind = T("dog"), .size = 1., .deep = 1.}, b = {.kind = T("solid"), .size = 1., .deep = 1.};
    PUSH(m, t.line, ((D2){{-0.5, -0.32}})); PUSH(m, t.line, ((D2){{0.5, -0.27}}));
    PUSH(m, c.line, ((D2){{-0.9, 0.05}})); PUSH(m, c.line, ((D2){{0., 0.}})); PUSH(m, c.line, ((D2){{0.9, 0.04}}));
    PUSH(m, d.feet, d3(-0.4, 0.3, 30.)); PUSH(m, d.feet, d3(-0.2, 0.34, 10.));
    PUSH(m, b.of, ((RShape){0}));
    PUSH(m, g.pressed, c); PUSH(m, g.pressed, t); PUSH(m, g.pressed, d); PUSH(m, g.pressed, b);
    return g;
}
static uint64_t sum_mesh(uint64_t h, const Mesh *m) {
    const char *wrong = mesh_wrong(m);
    if (wrong) give_up(wrong);
    for (size_t i = 0; i < m->at.n; i++) for (int k = 0; k < 3; k++) { const float x = m->at.p[i].c[k]; if (!isfinite(x)) give_up("a point that is nowhere"); h = more(h, &x, 4); }
    return more(h, m->corners.p, m->corners.n * 4);
}
static uint64_t made(Mem *m, const RGround *g, unsigned threads, uint8_t level, Mesh out[2]) {
    static WorldKept own; wild_keep(&own); WorldNeeds needs = {NULL, threads, &own, a_box}; uint64_t h = 1; RGrown w = {.what = {.is = GROWN_KIND_GROUND, .ground = (RGround *)(uintptr_t)g}, .level = level};
    for (uint8_t i = 0; i < 2; i++) { w.part = i; Why why = trod_grow(m, &w, &needs, &out[i]); if (why) { h = more(h, why, strlen(why)); break; } h = sum_mesh(h, &out[i]); }
    wild_forget(&own);
    return h;
}
static void pressed(void) {
    uint64_t h = 1; size_t pools = 0;
    for (int k = 0; k < TROD_KINDS; k++) for (int w = 0; w < 2; w++) {
        Mem m; mem_open(&m);
        RGround g = usual(&m, k, 0.2 + 0.65 * w); WorldNeeds needs = {NULL, 3, NULL, a_box}; TrodSum s; Mesh a[2], b[2], low[2];
        if (trod_weigh(&m, &g, &needs, &s)) give_up("a usual one is refused");
        // It does not vanish: what the whole is less by is what was packed.
        if (!(s.pressed > 0.) || !(s.beside > 0.) || !(s.beside < s.pressed)) give_up("nothing was pressed away, or more lies beside than was");
        if (fabs(s.change - (s.beside - s.pressed)) > 0.03 * s.pressed) { fprintf(stderr, "%s %g: pressed %g beside %g change %g\n", trod_kinds[k], 0.2 + 0.65 * w, s.pressed, s.beside, s.change); give_up("the hole and its rim do not agree"); }
        const uint64_t one = made(&m, &g, 1, 0, a), three = made(&m, &g, 3, 0, b);
        if (one != three) give_up("one thread and three do not make the same");
        made(&m, &g, 2, 2, low);
        if (faces_of(&a[0]) > g.tris || faces_of(&low[0]) > g.tris / 8) give_up("more triangles than were asked for");
        h = more(h, &one, 8);
        // Without what sticks to things it is one sheet, whose edge is its four sides and even.
        g.pressed.n = 3;
        made(&m, &g, 2, 0, a);
        const EdgeMap e = edges_of(&m, &a[0], 1);
        for (size_t i = 0; i < e.ends.n; i++) {
            const EdgeKind is = edge_kind(&e, &a[0], i);
            if (is == EDGE_WHOLE) continue;
            if (is != EDGE_OPEN) give_up("an edge that is no edge");
            const V3 p = AT(a[0].at, e.ends.p[i].v[0]), q = AT(a[0].at, e.ends.p[i].v[1]);
            const bool x = fabsf(fabsf(p.c[0]) - 0.65f) < 1e-4f && fabsf(p.c[0] - q.c[0]) < 1e-4f, y = fabsf(fabsf(p.c[1]) - 0.5f) < 1e-4f && fabsf(p.c[1] - q.c[1]) < 1e-4f;
            if (!x && !y) give_up("a hole in the ground");
            if (fabsf(p.c[2]) > 1e-6f || fabsf(q.c[2]) > 1e-6f) give_up("its edge is not even");
        }
        // Water is even in each pool, and all round it the ground stands over it.
        const EdgeMap f = edges_of(&m, &a[1], 1);
        for (size_t i = 0; i < faces_of(&a[1]); i++) { const uint32_t *c = &AT(a[1].corners, 3 * i); if (a[1].at.p[c[0]].c[2] != a[1].at.p[c[1]].c[2] || a[1].at.p[c[0]].c[2] != a[1].at.p[c[2]].c[2]) give_up("water that leans"); }
        Bed on = {.nx = 417, .ny = 321, .dx = 1.3f / 416.f, .dy = 1.f / 320.f, .lo = {-0.65f, -0.5f}};
        const Floats top = lies_under(&m, &on, (Zone){0, 0, on.nx, on.ny}, &a[0], true);
        for (size_t i = 0; i < f.ends.n; i++) if (edge_kind(&f, &a[1], i) == EDGE_OPEN) for (int c = 0; c < 2; c++) {
            const V3 p = AT(a[1].at, f.ends.p[i].v[c]); const size_t x = place((double)((p.c[0] + 0.65f) / on.dx + 0.5f)), y = place((double)((p.c[1] + 0.5f) / on.dy + 0.5f));
            float high = -BIG;
            for (size_t v = y ? y - 1 : 0; v <= lower_n(y + 1, on.ny - 1); v++) for (size_t u = x ? x - 1 : 0; u <= lower_n(x + 1, on.nx - 1); u++) high = mostf(high, AT(top, v * on.nx + u));
            if (high < p.c[2] - 0.002f) { fprintf(stderr, "%s %g: water at %g over ground at %g\n", trod_kinds[k], 0.2 + 0.65 * w, (double)p.c[2], (double)high); give_up("water stands over its rim"); }
        }
        pools += faces_of(&a[1]) > 0;
        mem_close(&m);
    }
    if (!pools) give_up("no water stands anywhere");
    printf("%d kinds, %zu with water: %016llx\n", TROD_KINDS * 2, pools, (unsigned long long)h);
}
static void spoilt(int n) {
    uint64_t h = 1; static const double ODD[] = {0., -1., 1e-9, 1e9, 0.3, 60., 1e300, -1e300};
    for (int i = 0; i < n; i++) {
        uint32_t s = (uint32_t)i * 2654435761u + 5; Mem m; mem_open(&m);
        const int kind = (int)(next(&s) % TROD_KINDS); const float wet = noise_unit(next(&s) << 8); RGround g = usual(&m, kind, wet); Mesh a[2];
        g.size.c[0] = 0.4 + 0.1 * (next(&s) % 10); g.size.c[1] = 0.4 + 0.1 * (next(&s) % 10);
        g.tris = 200 + next(&s) % 20000;
        for (uint32_t k = 1 + next(&s) % 3; k; k--) { const double odd = ODD[next(&s) % COUNT(ODD)]; const uint32_t one = next(&s); switch (next(&s) % 9) {
            case 0: g.size.c[one % 2] = odd; break;
            case 1: g.wet = odd; break;
            case 2: g.water = (RRealOpt){true, odd}; break;
            case 3: AT(g.pressed, 1).stride = odd; break;
            case 4: AT(g.pressed, 1).size = odd; break;
            case 5: AT(g.pressed, one % 2).deep = odd; break;
            case 6: AT(AT(g.pressed, 0).line, 1).c[0] = odd; break;
            case 7: AT(g.pressed, 2).kind = recipe_words(trod_feet[one % TROD_FEET]); break;
            default: AT(g.pressed, 0).kind = recipe_words(trod_wheels[one % TROD_WHEELS]); break;
        } }
        const unsigned threads = 1 + next(&s) % 3; const uint8_t level = (uint8_t)(next(&s) % 4); const uint64_t one = made(&m, &g, threads, level, a);
        h = more(h, &one, 8);
        mem_close(&m);
    }
    printf("%d spoilt: %016llx\n", n, (unsigned long long)h);
}
static WorldKept kept;
static void *run(void *of) {
    Mem m; mem_open(&m);
    RGround g = usual(&m, 0, 0.8); WorldNeeds needs = {NULL, 2, &kept, a_box}; RGrown w = {.what = {.is = GROWN_KIND_GROUND, .ground = &g}}; uint64_t h = 1;
    for (uint8_t i = 0; i < 2; i++) { Mesh o; w.part = i; if (trod_grow(&m, &w, &needs, &o)) give_up("a usual one is refused"); h = sum_mesh(h, &o); }
    *(uint64_t *)of = h;
    mem_close(&m);
    return NULL;
}
static void race(int n) {
    pthread_t t[16]; uint64_t h[16];
    wild_keep(&kept);
    n = n > 16 ? 16 : n;
    for (int i = 0; i < n; i++) if (pthread_create(&t[i], NULL, run, &h[i])) give_up("no thread");
    for (int i = 0; i < n; i++) pthread_join(t[i], NULL);
    for (int i = 1; i < n; i++) if (h[i] != h[0]) give_up("two threads did not get the same");
    wild_forget(&kept);
    printf("%d threads the same\n", n);
}
int main(int argc, char **argv) {
    const char *what = argc > 1 ? argv[1] : "pressed"; const int n = argc > 2 ? atoi(argv[2]) : 3;
    if (!strcmp(what, "spoilt")) spoilt(n); else if (!strcmp(what, "race")) race(n); else pressed();
    return 0;
}

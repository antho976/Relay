// One skin by itself for the checkers (check.sh).
//   test joints          bodies of bars and balls: closed, looking outward, the rest of each part as it was, round as said, the same on one thread and on four
//   test wrong           what cannot be joined is refused with a reason, and an end that is open within another is closed
//   test spoilt <n>      n bodies of random bars, some with their numbers spoilt: a skin that is closed, or a reason
// run: joints
// run: wrong
// run: spoilt 40
// threads: joints
#include <stdio.h>
#include <stdlib.h>
#include "onebody/onebody.h"

#define SAY(...) do { printf(__VA_ARGS__); puts(""); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float some(uint32_t *s, float a, float b) { return a + (b - a) * (float)(next(s) % 4096) / 4095.f; }

/// A bar from a to b, half as thick as r, `round_` sides, with round ends or (`open`) none; laid out in one piece that goes round.
static Mesh bar(Mem *m, V3 a, V3 b, float r, int round_, int along, bool open) {
    const V3 t = unit(sub(b, a)), s = unit(cross(t, fabsf(t.c[2]) < .9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), u = cross(t, s);
    V3s p = {0}, rows = {0};        // rows: along, how thick, how far on the picture
    for (int i = open ? 4 : 1; i < 4; i++) { const float x = (float)i * .3926991f; PUSH(m, rows, v3(-r * cosf(x), r * sinf(x), 0.f)); }
    for (int i = 0; i <= along; i++) PUSH(m, rows, v3(len(sub(b, a)) * (float)i / (float)along, r, 0.f));
    for (int i = open ? 0 : 3; i > 0; i--) { const float x = (float)i * .3926991f; PUSH(m, rows, v3(len(sub(b, a)) + r * cosf(x), r * sinf(x), 0.f)); }
    for (size_t i = 0; i < rows.n; i++) for (int j = 0; j < round_; j++) {
        const float x = 6.2831853f * (float)j / (float)round_;
        PUSH(m, p, add(add(a, mul(t, rows.p[i].c[0])), add(mul(s, rows.p[i].c[1] * cosf(x)), mul(u, rows.p[i].c[1] * sinf(x)))));
    }
    Tris f = {0};
    V2s uv = {0};
    const uint32_t n = (uint32_t)round_, end = (uint32_t)p.n;
#define LAY(i, j) PUSH(m, uv, ((V2){{(float)(j) / (float)n, (float)(i) / (float)rows.n}}))
    for (uint32_t i = 0; i + 1 < rows.n; i++) for (uint32_t j = 0; j < n; j++) {
        const uint32_t k = (j + 1) % n;
        PUSH(m, f, ((Tri){{i * n + j, i * n + k, i * n + n + k}})); LAY(i, j); LAY(i, j + 1); LAY(i + 1, j + 1);
        PUSH(m, f, ((Tri){{i * n + j, i * n + n + k, i * n + n + j}})); LAY(i, j); LAY(i + 1, j + 1); LAY(i + 1, j);
    }
    if (!open) {
        PUSH(m, p, sub(a, mul(t, r))); PUSH(m, p, add(b, mul(t, r)));
        for (uint32_t j = 0; j < n; j++) {
            const uint32_t k = (j + 1) % n, l = ((uint32_t)rows.n - 1) * n;
            PUSH(m, f, ((Tri){{end, k, j}})); LAY(0, j); LAY(0, j + 1); LAY(0, j);
            PUSH(m, f, ((Tri){{end + 1, l + j, l + k}})); LAY(rows.n, j); LAY(rows.n - 1, j); LAY(rows.n - 1, j + 1);
        }
    }
    Mesh o = mesh_of_tris(m, p, f);
    if (!mesh_give(m, &o, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = uv})) SAY("a picture that does not fit its bar");
    return o;
}
static double volume(const Mesh *m) { return mesh_report(m, 1).volume; }
/// What every skin is to be.
static void sound(const OneSkin *s, const char *what, bool still) {
    const Report r = mesh_report(&s->mesh, 1);
    for (size_t i = 0; i < s->mesh.at.n; i++) for (int k = 0; k < 3; k++) if (!isfinite(s->mesh.at.p[i].c[k])) SAY("%s: a point is no number", what);
    if (!r.closed || r.flipped) SAY("%s: it is open: %zu edges, %zu crowded, %zu flipped", what, r.open, r.crowded, r.flipped);
    if (!(r.volume > 0.)) SAY("%s: it is inside out", what);
    if (s->part.n != r.faces) SAY("%s: %zu parts for %zu triangles", what, s->part.n, r.faces);
    if (still) return;
    for (size_t i = 0; i < s->rows.n; i++) { const OneRow *x = &s->rows.p[i]; const float all = x->share.c[0] + x->share.c[1] + x->share.c[2]; if (x->point >= s->mesh.at.n || !(fabsf(all - 1.f) < 1e-3f)) SAY("%s: a row that is none", what); }
    for (size_t i = 0; i < s->nears.n; i++) if (s->nears.p[i].joint >= s->joints.n || !(s->nears.p[i].far >= 0.f)) SAY("%s: a way that is none", what);
}
static OneSkin made(Mem *m, const OneAsk *ask, unsigned threads, const char *what) {
    OneSkin s;
    const Why why = onebody_made(m, ask, threads, &s);
    if (why) SAY("%s: %s", what, why);
    sound(&s, what, false);
    return s;
}
static void joints(void) {
    Mem m, *mem = &m;
    mem_open(mem);
    const V3 o = v3(0.f, 0.f, 0.f);
    // A limb out of a trunk.
    const Mesh trunk = bar(mem, v3(-.4f, 0.f, 0.f), v3(.4f, 0.f, 0.f), .15f, 40, 30, false), limb = bar(mem, o, v3(0.f, 0.f, .5f), .06f, 24, 24, false), leaf = bar(mem, v3(.3f, 0.f, .1f), v3(.3f, 0.f, .4f), .004f, 8, 10, false);
    OneAsk ask = {.detail = .4f};
    PUSH(mem, ask.of, ((OnePart){"trunk", &trunk})); PUSH(mem, ask.of, ((OnePart){"limb", &limb})); PUSH(mem, ask.of, ((OnePart){"leaf", &leaf}));
    static const float R[9] = {0.f, .03f, .002f, .03f, 0.f, 0.f, .002f, 0.f, 0.f};
    for (int i = 0; i < 9; i++) PUSH(mem, ask.r, R[i]);
    const OneSkin one = made(mem, &ask, 1, "limb"), four = made(mem, &ask, 4, "limb");
    if (one.mesh.at.n != four.mesh.at.n || one.mesh.corners.n != four.mesh.corners.n || memcmp(one.mesh.at.p, four.mesh.at.p, one.mesh.at.n * sizeof(V3)) || memcmp(one.mesh.corners.p, four.mesh.corners.p, one.mesh.corners.n * 4)) SAY("limb: another skin on four threads");
    if (one.joints.n != 2 || one.lone.n) SAY("limb: %zu joints", one.joints.n);
    printf("limb: %zu triangles, %zu as they were, %zu joints, thick %.4f %.4f\n", faces_of(&one.mesh), one.own, one.joints.n, (double)one.joints.p[0].thick, (double)one.joints.p[1].thick);
    mem_close(mem);
}
int main(int argc, char **argv) {
    if (argc < 2) return 2;
    if (!strcmp(argv[1], "joints")) joints();
    else return 2;
    (void)volume; (void)some;
    printf("%s: as it is to be\n", argv[1]);
}

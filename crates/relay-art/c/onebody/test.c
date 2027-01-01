// One skin by itself for the checkers (check.sh).
//   test joints          bodies of bars and balls: closed, looking outward, the rest of each part as it was, round as said, the same on one thread and on four
//   test hollow          an end that comes out again in a hollow is left out and told, one that comes out into the open stays; folds near a joint stay folds
//   test wrong           what cannot be joined is refused with a reason, and an end that is open within another is closed
//   test spoilt <n>      n bodies of random bars, some with their numbers spoilt: a skin that is closed, or a reason
// run: joints
// run: hollow
// run: wrong
// run: spoilt 40
// threads: joints
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include "tree/tree.h"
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
    // What was far from every joint is the parts' own: each such corner lies on a point of theirs to the bit.
    size_t same = 0;
    for (size_t t = 0; t < one.own * 3; t++) {
        const V3 p = one.mesh.at.p[one.mesh.corners.p[t]];
        bool there = false;
        for (size_t i = 0; i < ask.of.n && !there; i++) for (size_t v = 0; v < ask.of.p[i].mesh->at.n && !there; v++) there = !memcmp(&ask.of.p[i].mesh->at.p[v], &p, sizeof p);
        same += there;
    }
    if (one.own < 500 || same < one.own * 3) SAY("limb: %zu of %zu corners far from a joint are where they were", same, one.own * 3);
    // More round is more filled, a crease takes some away, and an edge leaves the parts as they are.
    double got[4];
    static const float SAID[4][2] = {{0.f, 0.f}, {.02f, 0.f}, {.05f, 0.f}, {.02f, .012f}};
    for (int k = 0; k < 4; k++) {
        OneAsk two = {.detail = .4f};
        PUSH(mem, two.of, ((OnePart){"trunk", &trunk})); PUSH(mem, two.of, ((OnePart){"limb", &limb}));
        PUSH(mem, two.r, SAID[k][0]); PUSH(mem, two.fold, SAID[k][1]);
        for (int i = 0; i < 3; i++) { PUSH(mem, two.r, SAID[k][0]); PUSH(mem, two.fold, SAID[k][1]); }
        const OneSkin s = made(mem, &two, 1, "round");
        got[k] = volume(&s.mesh);
    }
    if (!(got[0] < got[1] && got[1] < got[2] && got[3] < got[1])) SAY("round: %.6f %.6f %.6f, creased %.6f", got[0], got[1], got[2], got[3]);
    mem_close(mem);
}
/// A line (along x, off it) turned round x.
static Mesh lathed(Mem *m, const V2s *l, uint32_t n) {
    V3s p = {0};
    Tris f = {0};
    for (size_t i = 0; i < l->n; i++) for (uint32_t j = 0; j < n; j++) { const float w = 6.2831853f * (float)j / (float)n; PUSH(m, p, v3(l->p[i].c[0], l->p[i].c[1] * cosf(w), l->p[i].c[1] * sinf(w))); }
    for (uint32_t i = 0; i + 1 < l->n; i++) for (uint32_t j = 0; j < n; j++) { const uint32_t k = (j + 1) % n; PUSH(m, f, ((Tri){{i * n + j, i * n + k, i * n + n + k}})); PUSH(m, f, ((Tri){{i * n + j, i * n + n + k, i * n + n + j}})); }
    const uint32_t a = (uint32_t)p.n, last = (uint32_t)(l->n - 1) * n;
    PUSH(m, p, v3(l->p[0].c[0], 0.f, 0.f)); PUSH(m, p, v3(l->p[l->n - 1].c[0], 0.f, 0.f));
    for (uint32_t j = 0; j < n; j++) { const uint32_t k = (j + 1) % n; PUSH(m, f, ((Tri){{a, k, j}})); PUSH(m, f, ((Tri){{a + 1, last + j, last + k}})); }
    return mesh_of_tris(m, p, f);
}
static void hollow(void) {
    Mem m, *mem = &m;
    mem_open(mem);
    // A head that is open in front and hollow, round as a ball; a neck whose end comes into the hollow.
    V2s l = {0}, folds = {0};
    for (int i = 1; i <= 40; i++) { const float w = 2.5f * (float)i / 40.f; PUSH(mem, l, ((V2){{-.2f * cosf(w), .2f * sinf(w)}})); }
    for (int i = 40; i >= 1; i--) { const float w = 2.5f * (float)i / 40.f; PUSH(mem, l, ((V2){{-.14f * cosf(w), .14f * sinf(w)}})); }
    const Mesh head = lathed(mem, &l, 48), into = bar(mem, v3(-.5f, .01f, 0.f), v3(-.12f, .01f, 0.f), .05f, 32, 30, false), within = bar(mem, v3(-.5f, .01f, 0.f), v3(-.21f, .01f, 0.f), .05f, 32, 24, false);
    double got[2];
    for (int k = 0; k < 2; k++) {
        OneAsk ask = {.detail = .4f};
        PUSH(mem, ask.of, ((OnePart){"head", &head})); PUSH(mem, ask.of, ((OnePart){"neck", k ? &within : &into}));
        for (int i = 0; i < 4; i++) PUSH(mem, ask.r, .02f);
        const OneSkin s = made(mem, &ask, 1 + (unsigned)k * 3, "hollow");
        got[k] = volume(&s.mesh);
        if (s.joints.n != 1 || s.joints.p[0].rings != 1) SAY("hollow: %zu joints", s.joints.n);
        if (k ? s.ends.n != 0 : s.ends.n != 1 || !s.ends.p[0].left_out || s.ends.p[0].of[0] != 1 || !(fabsf(s.ends.p[0].far - .07f) < .02f)) SAY("hollow: %zu ends, as far as %.4f", s.ends.n, s.ends.n ? (double)s.ends.p[0].far : 0.);
    }
    if (!(fabs(got[0] - got[1]) < .01 * got[1])) SAY("hollow: %.6f where the neck went through, %.6f where it did not", got[0], got[1]);
    // Out of the other side, into the open: a form of its own.
    const Mesh trunk = bar(mem, v3(-.4f, 0.f, 0.f), v3(.4f, 0.f, 0.f), .15f, 40, 30, false), pin = bar(mem, v3(0.f, 0.f, -.17f), v3(0.f, 0.f, .6f), .05f, 24, 24, false);
    OneAsk ask = {.detail = .4f};
    PUSH(mem, ask.of, ((OnePart){"trunk", &trunk})); PUSH(mem, ask.of, ((OnePart){"pin", &pin}));
    for (int i = 0; i < 4; i++) PUSH(mem, ask.r, .02f);
    const OneSkin out = made(mem, &ask, 1, "pin");
    if (out.ends.n || out.joints.p[0].rings != 2) SAY("pin: %zu ends", out.ends.n);
    // Rings on a trunk, 4 mm high, beside a limb whose joint is wide: each is there afterwards.
    for (int i = 0; i <= 500; i++) { const float x = -.3f + .6f * (float)i / 500.f; PUSH(mem, folds, ((V2){{x, .1f + .004f * sinf(x * 400.f)}})); }
    const Mesh ringed = lathed(mem, &folds, 300), limb = bar(mem, v3(0.f, 0.f, 0.f), v3(0.f, 0.f, .4f), .06f, 48, 48, false);
    ask.of.n = ask.r.n = 0;
    PUSH(mem, ask.of, ((OnePart){"ringed", &ringed})); PUSH(mem, ask.of, ((OnePart){"limb", &limb}));
    for (int i = 0; i < 4; i++) PUSH(mem, ask.r, .04f);
    const OneSkin s = made(mem, &ask, 4, "rings");
    Tri3s tris = {0};
    for (size_t t = 0; t < faces_of(&s.mesh); t++) { Tri3 x; for (size_t k = 0; k < 3; k++) x.p[k] = s.mesh.at.p[s.mesh.corners.p[t * 3 + k]]; PUSH(mem, tris, x); }
    const Bvh tree = bvh_new(mem, tris, 1);
    float worst = 0.f;
    for (size_t i = 0; i < ringed.at.n; i++) {
        const V3 p = ringed.at.p[i];
        Near n;
        if (p.c[2] > 0.f || !(hypotf(p.c[0], p.c[1]) < .2f) || fabsf(p.c[0]) > .28f || !bvh_nearest(&tree, p, FLT_MAX, &n)) continue;
        worst = mostf(worst, n.d);
    }
    if (worst > .0015f) SAY("rings: one is %.2f mm off", (double)worst * 1e3);
    printf("hollow: %.6f and %.6f; rings off by %.3f mm\n", got[0], got[1], (double)worst * 1e3);
    mem_close(mem);
}
static void refused(const OneAsk *ask, const char *part_of, const char *what) {
    Mem m;
    mem_open(&m);
    OneSkin s;
    const Why why = onebody_made(&m, ask, 1, &s);
    if (!why || !strstr(why, part_of)) SAY("%s: %s", what, why ? why : "it was taken");
    printf("%s: %s\n", what, why);
    mem_close(&m);
}
static void faulty(void) {
    Mem m, *mem = &m;
    mem_open(mem);
    const Mesh trunk = bar(mem, v3(-.4f, 0.f, 0.f), v3(.4f, 0.f, 0.f), .15f, 24, 16, false), within = bar(mem, v3(0.f, 0.f, 0.f), v3(0.f, 0.f, .5f), .06f, 16, 16, true), out = bar(mem, v3(0.f, 0.f, .1f), v3(0.f, 0.f, .5f), .06f, 16, 16, false);
    OneAsk ask = {.detail = .4f};
    PUSH(mem, ask.of, ((OnePart){"trunk", &trunk})); PUSH(mem, ask.of, ((OnePart){"limb", &within}));
    refused(&ask, "limb is open", "an end in the air");
    // The same limb with a hand on its end.
    const Mesh hand = bar(mem, v3(0.f, 0.f, .5f), v3(0.f, 0.f, .55f), .08f, 16, 4, false);
    PUSH(mem, ask.of, ((OnePart){"hand", &hand}));
    const OneSkin s = made(mem, &ask, 1, "open within");
    if (s.joints.n != 2) SAY("open within: %zu joints", s.joints.n);
    ask.of.n = 0; PUSH(mem, ask.of, ((OnePart){"trunk", &trunk})); PUSH(mem, ask.of, ((OnePart){"limb", &out}));
    ask.detail = 0.f; refused(&ask, "detail", "no detail");
    ask.detail = nanf(""); refused(&ask, "detail", "a detail that is no number");
    ask.detail = .4f;
    ask.of.p[1].mesh = &(Mesh){0}; refused(&ask, "limb", "a part of nothing");
    mem_close(mem);
}
static void spoilt(int many) {
    int good = 0, bad = 0;
    for (int i = 0; i < many; i++) {
        Mem m, *mem = &m;
        mem_open(mem);
        uint32_t d = 7919u * (uint32_t)i + 3u;
        Mesh of[4];
        OneAsk ask = {.detail = some(&d, .2f, 1.f)};
        const int n = 2 + (int)(next(&d) % 3);
        for (int k = 0; k < n; k++) {
            float c[6];
            for (int j = 0; j < 6; j++) c[j] = some(&d, -.2f, .2f);
            const float r = some(&d, .01f, .1f);
            // One draw a line: gcc and clang take those of one call in another order.
            const int sides = 5 + (int)(next(&d) % 16);
            const int along = 2 + (int)(next(&d) % 12);
            const bool open = next(&d) % 6 == 0;
            of[k] = bar(mem, v3(c[0], c[1], c[2]), v3(c[3], c[4], c[5] + .3f), r, sides, along, open);
            if (next(&d) % 6 == 0) { static const float BAD[4] = {NAN, INFINITY, 1e30f, 0.f}; const size_t v = next(&d) % of[k].at.n; const uint32_t which = next(&d) % 4; of[k].at.p[v].c[next(&d) % 3] = BAD[which]; }
            PUSH(mem, ask.of, ((OnePart){"bar", &of[k]}));
        }
        for (int k = 0; k < n * n; k++) { const float r = some(&d, -.05f, .1f); const float fold = some(&d, -.05f, .03f); PUSH(mem, ask.r, r); PUSH(mem, ask.fold, fold); }
        OneSkin s;
        const Why why = onebody_made(mem, &ask, 1 + (unsigned)(i % 2) * 3, &s);
        if (why) bad++;
        else if (s.mesh.at.n) { good++; sound(&s, jot_fmt(mem, "body %d", i), false); }
        mem_close(mem);
    }
    printf("%d skins, %d reasons\n", good, bad);
    if (good < many / 3) SAY("too few came out");
}
int main(int argc, char **argv) {
    if (argc < 2) return 2;
    if (!strcmp(argv[1], "joints")) joints();
    else if (!strcmp(argv[1], "hollow")) hollow();
    else if (!strcmp(argv[1], "wrong")) faulty();
    else if (!strcmp(argv[1], "spoilt") && argc > 2) spoilt(atoi(argv[2]));
    else return 2;
    printf("%s: as it is to be\n", argv[1]);
}

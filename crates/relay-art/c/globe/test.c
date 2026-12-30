// One eye by itself: its shape against what was measured of a man's, its paint, its tears, and numbers that are none.
//   test kinds         each kind stands, at its size, its ball and its clear skin whole, the one within the other everywhere
//   test man           a man's: where his iris seems to lie and how large, his cornea's bend and how far it stands out, as published
//   test marks         a place told by two marks is that place
//   test wet           a lid that lies on it has a rim of tears all along it, one that is far off has none
//   test odd <n>       n eyes of any numbers: refused with a reason, or made of points that are numbers
// run: kinds
// run: man
// run: marks
// run: wet
// run: odd 400
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "globe/wet.h"

#define SAY(...) do { printf(__VA_ARGS__); fflush(stdout); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float part(uint32_t *s) { return (float)next(s) / 16777216.f; }
static void sound(const char *who, const GlobeMesh *g) {
    if (g->uv.n != g->at.n || !g->tris.n) SAY("%s: %zu points and %zu places\n", who, g->at.n, g->uv.n);
    for (size_t i = 0; i < g->at.n; i++) for (int k = 0; k < 3; k++) if (!isfinite(g->at.p[i].c[k])) SAY("%s: a point is no number\n", who);
    for (size_t i = 0; i < g->uv.n; i++) for (int k = 0; k < 2; k++) if (!(g->uv.p[i].c[k] >= 0.f && g->uv.p[i].c[k] <= 1.f)) SAY("%s: a place off its picture\n", who);
    for (size_t i = 0; i < g->tris.n; i++) for (int k = 0; k < 3; k++) if (g->tris.p[i].v[k] >= g->at.n) SAY("%s: a corner past the end\n", who);
}
static int kinds(void) {
    for (size_t i = 0; i < GLOBE_KINDS; i++) {
        const char *name = globe_kinds[i].name;
        Mem m;
        GlobeEye e;
        mem_open(&m);
        if (!globe_kind(name, &e) || globe_wrong_with(&e)) SAY("%s cannot be\n", name);
        if (fabsf(e.r * 1000.f - globe_kinds[i].ball) > .01f) SAY("%s is %g m\n", name, (double)e.r);
        for (uint32_t round = 8; round <= 64; round += 8) {
            const GlobeMesh ball = globe_ball(&m, &e, round), clear = globe_clear(&m, &e, round);
            sound(name, &ball); sound(name, &clear);
            const Mesh whole = mesh_of_tris(&m, ball.at, ball.tris), one = mesh_weld(&m, &whole, 1e-8f, 1);
            const Report r = mesh_report(&one, 1);
            if (!r.closed || r.flipped || !(r.volume > 0.)) SAY("%s of %u: its ball is open or turned\n", name, round);
        }
        // The iris under its cornea, and the clear skin over the white, all the way round.
        for (int t = 0; t < 32; t++) for (int k = 0; k <= 40; k++) {
            const float turn = (float)t * .19634954f, edge = globe_edge(&e, turn), a = (float)k / 40.f * edge * 1.3f, out = globe_out(&e, a, turn);
            if (!(out > 1.f)) SAY("%s: its clear skin is in its white at %g\n", name, (double)a);
            if (a < edge * .98f && !(globe_iris(&e, (float)k / 40.f * 1.3f, turn) < out * cosf(a))) SAY("%s: its iris is out before its cornea\n", name);
        }
        mem_close(&m);
    }
    GlobeEye e;
    if (globe_kind("nothing", &e) || strcmp(globe_beast("boar", .8f, &e), "pig") || strcmp(globe_beast("cat", .3f, &e), "cat") || strcmp(globe_beast("cat", .8f, &e), "lion")) SAY("a name is taken for another\n");
    printf("%d kinds of eyes stand\n", GLOBE_KINDS);
    return 0;
}
static void near(const char *what, float is, float want, float off) { if (!(fabsf(is - want) <= off)) SAY("%s is %.3f, and was measured as %.3f\n", what, (double)is, (double)want); }
static int man(void) {
    GlobeEye e;
    float deep, larger;
    globe_kind("human", &e);
    const float mm = e.r * 1000.f;
    near("his eye across", 2.f * mm, 24.f, .3f);
    near("his iris across", 2.f * e.wide * mm, 11.7f, .3f);
    near("the bend of his cornea", e.curve * mm, 7.8f, .3f);
    near("his iris under the top of his cornea", e.deep * mm, 3.6f, .15f);
    // Seen from ahead it seems nearer and larger than it is: 3.05 mm deep and 1.13 times.
    globe_seems(&e, GLOBE_IOR, &deep, &larger);
    near("where his iris seems to lie", deep * mm, 3.05f, .12f);
    near("how much larger it seems", larger, 1.13f, .02f);
    printf("a man's eye is as it was measured\n");
    return 0;
}
static int marks(void) {
    GlobeEye e;
    globe_kind("goat", &e);
    for (int i = 0; i < 400; i++) {
        const float a = (float)i / 400.f * 1.55f, t = (float)i * 2.4f;
        const V3 p = v3(sinf(a) * cosf(t), sinf(a) * sinf(t), cosf(a));
        const V2 at = globe_mark(p);
        const V3 q = globe_marked(at.c[0], at.c[1]);
        if (len(sub(p, q)) > 2e-3f || !(at.c[0] >= 0.f && at.c[0] <= 1.f && at.c[1] >= 0.f && at.c[1] <= 1.f)) SAY("%g round is told as another place\n", (double)a);
    }
    const V3 mid = globe_marked(.5f, .5f);
    if (globe_look(&e, mid).pupil < .5f || globe_look(&e, v3(0.f, 0.f, -1.f)).pupil > .5f) SAY("its pupil is not in its middle\n");
    printf("a place told by its marks is that place\n");
    return 0;
}
/// A lid: a ring round the way it looks, whose edge stands `off` radii from the ball at the opening and which goes out from there.
static Mesh lid(Mem *m, const GlobeEye *e, float off) {
    V3s at = {0};
    Tris tris = {0};
    for (uint32_t k = 0; k < 48; k++) {
        const float t = (float)k / 48.f * 6.2831853f;
        for (int j = 0; j < 3; j++) { const float a = 1.05f + (j > 1 ? .2f : 0.f), r = (globe_out(e, a, t) + off + (j ? .12f : 0.f)) * e->r; PUSH(m, at, v3(sinf(a) * cosf(t) * r, sinf(a) * sinf(t) * r, cosf(a) * r)); }
        const uint32_t x = k * 3, y = (k + 1) % 48 * 3;
        for (uint32_t j = 0; j < 2; j++) { PUSH(m, tris, ((Tri){{x + j, x + j + 1, y + j + 1}})); PUSH(m, tris, ((Tri){{x + j, y + j + 1, y + j}})); }
    }
    return mesh_of_tris(m, at, tris);
}
static int wet(void) {
    static const float OFF[5] = {-.05f, 0.f, .02f, .05f, .3f};
    for (int i = 0; i < 5; i++) for (int turned = 0; turned < 2; turned++) {
        Mem m;
        GlobeEye e;
        mem_open(&m);
        globe_kind("human", &e);
        const GlobeStand s = globe_stand(v3(0.f, 0.f, 0.f), v3(0.f, 0.f, 1.f), v3(0.f, 1.f, 0.f), 0.f);
        const GlobeMesh g = globe_clear(&m, &e, 32);
        Mesh clear = mesh_of_tris(&m, g.at, g.tris), one = lid(&m, &e, OFF[i]);
        if (turned) mesh_flip(&m, &one);
        const Mesh *round[1] = {&one};
        const size_t had = faces_of(&clear), more = globe_wet(&m, &e, &s, 1, round, 1, &clear);
        if (faces_of(&clear) != had + more || mesh_wrong(&clear)) SAY("the skin with its tears is no mesh\n");
        if (!turned && i < 4 && more != 48 * 2 * 6) SAY("a lid %g off has %zu triangles of tears, not all round it\n", (double)OFF[i], more);
        if (i == 4 && more) SAY("a lid far off has tears\n");
        for (size_t k = g.at.n; k < clear.at.n; k++) { const float r = len(clear.at.p[k]) / e.r; if (!(r > .99f && r < 1.25f)) SAY("tears %g radii out\n", (double)r); }
        mem_close(&m);
    }
    printf("tears lie along the lids\n");
    return 0;
}
static int odd(int n) {
    uint32_t s = 7;
    int made = 0;
    for (int i = 0; i < n; i++) {
        Mem m;
        GlobeEye e;
        mem_open(&m);
        globe_kind(globe_kinds[next(&s) % GLOBE_KINDS].name, &e);
        float *of[] = {&e.r, &e.apex, &e.curve, &e.wide, &e.high, &e.deep, &e.open, &e.narrow, &e.ring, &e.veins};
        for (int k = 0; k < 3; k++) { float *x = of[next(&s) % 10]; const uint32_t how = next(&s) % 12; *x = how == 0 ? NAN : how == 1 ? INFINITY : how == 2 ? -*x : how == 3 ? 0.f : how == 4 ? 1e9f : *x * (.6f + .9f * part(&s)); }
        if (!globe_wrong_with(&e) && e.r > 1e-6f && e.r < 1e3f) {
            made++;
            const uint32_t round = 8 + next(&s) % 16 * 4;
            const GlobeMesh a = globe_ball(&m, &e, round), b = globe_clear(&m, &e, round);
            sound("an odd ball", &a); sound("an odd skin", &b);
            for (int k = 0; k < 20; k++) { const GlobeLook l = globe_look(&e, unit(v3(part(&s) - .5f, part(&s) - .5f, part(&s) - .3f))); for (int c = 0; c < 3; c++) if (!(l.color.c[c] >= 0.f && l.color.c[c] <= 1.5f)) SAY("a colour of %g\n", (double)l.color.c[c]); }
        }
        mem_close(&m);
    }
    if (made < n / 8) SAY("only %d of %d were made\n", made, n);
    printf("%d odd eyes, %d of them made\n", n, made);
    return 0;
}
int main(int n, char **v) {
    const char *is = n > 1 ? v[1] : "";
    if (!strcmp(is, "kinds")) return kinds();
    if (!strcmp(is, "man")) return man();
    if (!strcmp(is, "marks")) return marks();
    if (!strcmp(is, "wet")) return wet();
    if (!strcmp(is, "odd") && n > 2) return odd(atoi(v[2]));
    printf("see the head of test.c\n");
    return 2;
}

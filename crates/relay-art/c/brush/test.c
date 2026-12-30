// Strokes, dabs and drips on a board with a wall on it, for the tools that find memory errors and threads that clash (check.sh).
//   test all           where each kind lies and where not, the same on one thread and on eight; what is between places; what is near another part
//   test spoilt <n>    n strokes, places and models made at random, broken numbers among them: laid or left, and no memory touched but their own
//   test race <n>      n threads that lay strokes of their own on one model
//   test speed         milliseconds for a board of dabs
// run: all
// run: spoilt 400
// threads: race 4
#include "brush/brush.h"
#include "paint/paint.h"
#include "stuff/coats.h"
#include "stuff/stuff.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static double real(uint32_t *s) { return (double)next(s) / 16777216.; }
static bool amiss(bool is, const char *what) { if (is) printf("%s\n", what); return is; }

/// A floor 20 cm wide at 5 mm a square, 2.5 cm high at its front a step, and a wall 10 cm high along its back at y = .1, looking at -Y.
enum { WIDE = 41, HIGH = 21, WALL = WIDE * WIDE };
typedef struct { Mesh mesh; V3s at, up; } Hall;
static Hall hall_of(Mem *m) {
    Hall o = {0};
    Tris tris = {0};
    Ids part = {0};
    for (int y = 0; y < WIDE; y++) for (int x = 0; x < WIDE; x++) { PUSH(m, o.at, v3((float)(x - 20) * .005f, (float)(y - 20) * .005f, 0.f)); PUSH(m, o.up, v3(0.f, 0.f, 1.f)); }
    for (int z = 0; z < HIGH; z++) for (int x = 0; x < WIDE; x++) { PUSH(m, o.at, v3((float)(x - 20) * .005f, .0999f, (float)z * .005f)); PUSH(m, o.up, v3(0.f, -1.f, 0.f)); }
    for (int wall = 0; wall < 2; wall++) for (uint32_t y = 0; y + 1 < (wall ? HIGH : WIDE); y++) for (uint32_t x = 0; x + 1 < WIDE; x++) {
        const uint32_t a = (wall ? WALL : 0) + y * WIDE + x;
        PUSH(m, tris, ((Tri){{a, a + 1, a + WIDE + 1}})); PUSH(m, tris, ((Tri){{a, a + WIDE + 1, a + WIDE}}));
        PUSH(m, part, (uint32_t)wall); PUSH(m, part, (uint32_t)wall);
    }
    o.mesh = mesh_of_tris(m, o.at, tris);
    Data d = {.kind = OF_U32, .u32 = part};
    mesh_set(m, &o.mesh, "part", BY_FACE, &d);
    return o;
}
static Floats asked(Mem *m, const Hall *r, const RField *f, unsigned threads) {
    StuffKit kit = {0};
    const Stuffs ways = stuff_ways(&kit);
    const Field is = stuff_field(m, f, &kit), *of[1] = {&is};
    Floats out = {0};
    paint_numbers(m, &r->mesh, (Marks){0}, r->up, of, 1, .0005f, &ways, threads, &out);
    return out;
}
static Floats laid(Mem *m, const Hall *r, RStrokes *s, RStrokesIs is) { const RField f = {.is = FIELD_STROKES, .strokes = {s, is}}; return asked(m, r, &f, 1); }
/// On the floor at x and y, or on the wall at x and z, both of a grid of 5 mm.
static float floor_at(const Floats *f, double x, double y) { return AT(*f, (size_t)(lround(y / .005) + 20) * WIDE + (size_t)(lround(x / .005) + 20)); }
static float wall_at(const Floats *f, double x, double z) { return AT(*f, WALL + (size_t)lround(z / .005) * WIDE + (size_t)(lround(x / .005) + 20)); }
static RLineOn near_(double x, double y, double z) { return (RLineOn){.is = LINE_ON_NEAR, .near = {{x, y, z}}}; }
static RStrokes plain(Mem *m, RStrokesHow how, double wide) { RStrokes s = {.how = how, .load = 1., .much = 1., .soft = .05, .seed = 3}; PUSH(m, s.wide, wide); return s; }
static float all_of(const Floats *f, size_t from, size_t to) { double o = 0.; for (size_t i = from; i < to; i++) o += (double)AT(*f, i); return (float)o; }

static int drawn(void) {
    Mem mem, *m = &mem;
    mem_open(m);
    const Hall r = hall_of(m);
    int bad = 0;
    // A line along X, 2 cm wide.
    RStrokes s = plain(m, STROKES_DRAWN, .02);
    RLineOns line = {0};
    PUSH(m, line, near_(-.06, 0., .002)); PUSH(m, line, near_(.06, 0., .002));
    PUSH(m, s.along.a, line);
    Floats v = laid(m, &r, &s, STROKES_IS_PAINT);
    bad |= amiss(!(floor_at(&v, 0., 0.) > .99f && floor_at(&v, .05, .005) > .99f && floor_at(&v, -.06, 0.) > .99f), "a stroke does not cover what it is drawn over");
    bad |= amiss(floor_at(&v, 0., .015) != 0.f || floor_at(&v, .075, 0.) != 0.f || floor_at(&v, -.065, .01) != 0.f, "a stroke covers what is beside it, or its ends are not round");
    bad |= amiss(all_of(&v, WALL, v.n) != 0.f, "a stroke on the floor is on the wall too");
    v = laid(m, &r, &s, STROKES_IS_ALONG);
    bad |= amiss(!(fabsf(floor_at(&v, 0., 0.) - .5f) < .01f && fabsf(floor_at(&v, .03, 0.) - .75f) < .01f), "how far along a stroke a place is");
    // Its breadth goes from one number to the next.
    PUSH(m, s.wide, .06);
    v = laid(m, &r, &s, STROKES_IS_PAINT);
    bad |= amiss(!(floor_at(&v, .05, .02) > .99f) || floor_at(&v, -.05, .02) != 0.f, "a stroke that grows broader");
    PUSH(m, s.wide, .02);
    v = laid(m, &r, &s, STROKES_IS_PAINT);
    bad |= amiss(!(floor_at(&v, 0., .025) > .99f && floor_at(&v, .06, 0.) > .99f) || floor_at(&v, .055, .02) != 0.f || floor_at(&v, -.055, .02) != 0.f, "a stroke broad in its middle");
    s.wide.n = 1;
    // Dry before its end, its first half as it was; and as thick as ever where it is wet.
    s.load = .5; s.hair = 1.;
    v = laid(m, &r, &s, STROKES_IS_PAINT);
    const float wet = floor_at(&v, -.05, 0.) + floor_at(&v, -.04, 0.) + floor_at(&v, -.03, 0.), dry = floor_at(&v, .05, 0.) + floor_at(&v, .055, 0.) + floor_at(&v, .06, 0.);
    bad |= amiss(!(wet > 2.4f && dry < 1.6f), "a brush that runs dry");
    s.load = 1.; s.hair = 0.;
    // Two that cross: the later one lies over the first.
    RLineOns other = {0};
    PUSH(m, other, near_(0., -.06, 0.)); PUSH(m, other, near_(0., .06, 0.));
    PUSH(m, s.along.a, other);
    v = laid(m, &r, &s, STROKES_IS_EACH);
    bad |= amiss(floor_at(&v, .05, 0.) == floor_at(&v, 0., .05) || floor_at(&v, 0., 0.) != floor_at(&v, 0., .05) || floor_at(&v, .05, 0.) != floor_at(&v, -.05, 0.), "which of two strokes is above");
    // From the floor up the wall it goes on round the corner.
    s.along.a.n = 1;
    RLineOns up = {0};
    PUSH(m, up, near_(.05, .05, 0.)); PUSH(m, up, near_(.05, .1, 0.)); PUSH(m, up, near_(.05, .1, .05));
    s.along.a.p[0] = up;
    v = laid(m, &r, &s, STROKES_IS_PAINT);
    bad |= amiss(!(floor_at(&v, .05, .07) > .99f && wall_at(&v, .05, .03) > .99f) || wall_at(&v, .05, .08) != 0.f, "a stroke round a corner");
    mem_close(m);
    return bad;
}
static int dabbed(void) {
    Mem mem, *m = &mem;
    mem_open(m);
    const Hall r = hall_of(m);
    int bad = 0;
    RField ball = {.is = FIELD_BALL, .ball = {.at = {{.04, 0., 0.}}, .r = {{.04, .04, .04}}}}, in = {.is = FIELD_STEP, .step = {&ball, 1.01, 1.}};
    RStrokes s = plain(m, STROKES_DABS, .01);
    s.long_ = .02; s.every = .006; s.uneven = .4; s.on = &in; s.hair = .3;
    const RField f = {.is = FIELD_STROKES, .strokes = {&s, STROKES_IS_EACH}};
    const Floats v = asked(m, &r, &f, 1), w = asked(m, &r, &f, 8);
    bad |= amiss(memcmp(v.p, w.p, v.n * 4) != 0, "others on eight threads");
    size_t bare = 0, off = 0, kinds = 0;
    Floats seen = {0};
    for (size_t i = 0; i < WALL; i++) {
        const float far = len(sub(r.at.p[i], v3(.04f, 0.f, 0.f)));
        bare += far < .032f && v.p[i] <= 0.f; off += far > .056f && v.p[i] > 0.f;
        bool had = v.p[i] <= 0.f;
        for (size_t j = 0; j < seen.n && !had; j++) had = seen.p[j] == v.p[i];
        if (!had) { PUSH(m, seen, v.p[i]); kinds++; }
    }
    if (amiss(bare || off || kinds < 25, "dabs do not cover what they are for, or more")) { printf("%zu bare, %zu off, %zu unlike\n", bare, off, kinds); bad = 1; }
    // One dab as long as is said, the way it is said to lie.
    RStrokes one = plain(m, STROKES_DABS, .02);
    one.long_ = .08; one.dir = (RD3Opt){true, {{0., 1., 0.}}};
    PUSH(m, one.at, near_(-.04, 0., 0.));
    Floats o = laid(m, &r, &one, STROKES_IS_PAINT);
    bad |= amiss(!(floor_at(&o, -.04, .03) > .99f && floor_at(&o, -.04, -.03) > .99f) || floor_at(&o, -.04, .045) != 0.f || floor_at(&o, -.025, 0.) != 0.f, "a dab as long and as broad as said");
    one.long_ = .02;
    o = laid(m, &r, &one, STROKES_IS_PAINT);
    bad |= amiss(!(floor_at(&o, -.04, .005) > .99f) || floor_at(&o, -.04, .015) != 0.f, "a round dab");
    mem_close(m);
    return bad;
}
static int dripped(void) {
    Mem mem, *m = &mem;
    mem_open(m);
    const Hall r = hall_of(m);
    int bad = 0;
    RStrokes s = plain(m, STROKES_RUNS, .012);
    s.long_ = .04;
    PUSH(m, s.at, near_(0., .1, .08));
    Floats v = laid(m, &r, &s, STROKES_IS_PAINT);
    bad |= amiss(!(wall_at(&v, 0., .06) > .9f && wall_at(&v, 0., .045) > .9f) || wall_at(&v, 0., .09) != 0.f || wall_at(&v, 0., .02) != 0.f || wall_at(&v, .015, .06) != 0.f, "a drip runs down so far");
    // Another way than down.
    s.dir = (RD3Opt){true, {{1., 0., 0.}}};
    v = laid(m, &r, &s, STROKES_IS_PAINT);
    bad |= amiss(!(wall_at(&v, .025, .08) > .9f) || wall_at(&v, 0., .06) != 0.f, "a drip blown aside");
    s.dir.is = false;
    // Rain from the open side of the wall, and none where a roof is over it.
    s.sky = .01; s.long_ = .04;
    v = laid(m, &r, &s, STROKES_IS_PAINT);
    bad |= amiss(!(wall_at(&v, 0., .06) > .9f), "rain on a wall under the sky");
    Hall roofed = r;
    Tris over = {0};
    for (size_t f = 0; f < faces_of(&r.mesh); f++) { Tri t; for (uint32_t j = 0; j < 3; j++) t.v[j] = AT(r.mesh.corners, AT(r.mesh.from, f) + j); PUSH(m, over, t); }
    roofed.at = (V3s){0};
    for (size_t i = 0; i < r.at.n; i++) { V3 p = r.at.p[i]; if (i < WALL) p.c[2] = .12f; PUSH(m, roofed.at, p); }
    roofed.mesh = mesh_of_tris(m, roofed.at, over);
    v = laid(m, &roofed, &s, STROKES_IS_PAINT);
    bad |= amiss(all_of(&v, 0, v.n) != 0.f, "rain under a roof");
    s.sky = 0.;
    // A shelf over the floor: from its rim it falls to the floor.
    Hall high = r;
    high.at = (V3s){0};
    for (size_t i = 0; i < r.at.n; i++) { V3 p = r.at.p[i]; if (i >= WALL) p = v3(p.c[0], 0.f, .05f + p.c[2]); PUSH(m, high.at, p); }
    Tris tris = {0};
    for (size_t f = 0; f < faces_of(&r.mesh); f++) { Tri t; for (uint32_t k = 0; k < 3; k++) t.v[k] = AT(r.mesh.corners, AT(r.mesh.from, f) + k); PUSH(m, tris, t); }
    high.mesh = mesh_of_tris(m, high.at, tris);
    s.long_ = .1; s.at.p[0] = near_(0., 0., .1);
    v = laid(m, &high, &s, STROKES_IS_PAINT);
    bad |= amiss(!(wall_at(&v, 0., .03) > .9f) || !(all_of(&v, 0, WALL) > .5f), "a drip that falls from an edge goes on below");
    mem_close(m);
    return bad;
}
static int between(void) {
    Mem mem, *m = &mem;
    mem_open(m);
    const Hall r = hall_of(m);
    int bad = 0;
    RField f = {.is = FIELD_BETWEEN, .between = {.sharp = 3.}};
    PUSH(m, f.between.at, d3(-.1, 0., 0.)); PUSH(m, f.between.at, d3(.1, 0., 0.));
    PUSH(m, f.between.is_, 2.); PUSH(m, f.between.is_, 6.);
    Floats v = asked(m, &r, &f, 1);
    bad |= amiss(fabsf(floor_at(&v, -.1, 0.) - 2.f) > 1e-4f || fabsf(floor_at(&v, .1, 0.) - 6.f) > 1e-4f || fabsf(floor_at(&v, 0., .05) - 4.f) > 1e-4f || !(floor_at(&v, .05, 0.) > 5.f), "what lies between two places");
    // Near another part: a place is of the part it says it is of.
    const BrushParts parts = brush_parts(m, &r.mesh, 1);
    Batch b;
    batch_open(&b);
    static const float AT_[6][4] = {{0.f, .0999f, 0.f, 0.f}, {0.f, .0899f, 0.f, 0.f}, {0.f, .075f, 0.f, 0.f}, {0.f, .0999f, 0.f, 1.f}, {0.f, .0999f, .01f, 1.f}, {0.f, .0999f, .05f, 1.f}};
    static const float WANT[6] = {1.f, .5f, 0.f, 1.f, .5f, 0.f};
    for (int i = 0; i < 6; i++) { PUSH(&b.mem, b.p, v3(AT_[i][0], AT_[i][1], AT_[i][2])); PUSH(&b.mem, b.part, (uint32_t)AT_[i][3]); }
    SIZED(m, v, 6);
    brush_joint(&parts, .02f, &b, v);
    for (int i = 0; i < 6; i++) bad |= amiss(fabsf(AT(v, i) - WANT[i]) > .01f, "what is near another part");
    batch_close(&b);
    // Of colours: each stroke has that of the place its middle is nearest to.
    D3s at = {0}, two = {0};
    PUSH(m, at, d3(-.05, 0., 0.)); PUSH(m, at, d3(.05, 0., 0.));
    PUSH(m, two, d3(1., 0., 0.)); PUSH(m, two, d3(0., 0., 1.));
    V3 c;
    brush_between(&at, two.p->c, two.n, 3, 3., (V3s){&(V3){{-.05f, 0.f, 0.f}}, 1, 1}, c.c);
    bad |= amiss(fabsf(c.c[0] - 1.f) > 1e-4f || fabsf(c.c[2]) > 1e-4f, "the colour at a place");
    c = brush_tone(&two, .25f);
    bad |= amiss(fabsf(c.c[0] - .75f) > 1e-6f || fabsf(c.c[2] - .25f) > 1e-6f, "a colour between two");
    mem_close(m);
    return bad;
}

/// Numbers as a broken recipe has them.
static double some(uint32_t *s) {
    const uint32_t k = next(s) % 24;
    const double x = real(s), sign = next(s) % 4 ? 1. : -1.;
    return k == 0 ? 0. : k == 1 ? (double)NAN : k == 2 ? (double)INFINITY : k == 3 ? 1e30 : k == 4 ? 1e-30 : k == 5 ? sign * 10. * x : sign * .2 * x;
}
static RLineOn a_place(uint32_t *s) { double c[3]; for (int k = 0; k < 3; k++) c[k] = next(s) % 12 ? (real(s) - .5) * .2 : some(s); return near_(c[0], c[1], next(s) % 4 ? c[2] * .1 : c[2]); }
static uint64_t spoilt(unsigned n, uint32_t seed) {
    uint64_t sum = 0;
    for (unsigned i = 0; i < n; i++) {
        uint32_t own = seed + i * 977u, *s = &own;
        next(s);
        Mem mem, *m = &mem;
        mem_open(m);
        Hall r = hall_of(m);
        if (!(next(s) % 8)) for (int k = 0; k < 5; k++) { const size_t at = next(s) % r.at.n; const uint32_t of = next(s) % 3; r.mesh.at.p[at].c[of] = next(s) % 3 ? (float)some(s) * .02f : (float)NAN; }
        RStrokes o = {.how = (RStrokesHow)(next(s) % 3)};
        o.seed = next(s);
        const uint32_t wides = next(s) % 4;
        for (uint32_t k = 0; k < wides; k++) { const double w = fabs(some(s)); PUSH(m, o.wide, next(s) % 8 ? .002 + .05 * real(s) : w); }
        double *const EACH[] = {&o.hair, &o.soft, &o.load, &o.much, &o.uneven, &o.turn};
        for (size_t k = 0; k < sizeof EACH / sizeof *EACH; k++) *EACH[k] = next(s) % 10 ? real(s) : some(s);
        o.long_ = next(s) % 8 ? .1 * real(s) : some(s);
        o.every = next(s) % 8 ? .004 + .03 * real(s) : some(s);
        // As fine as nobody waits for: what a recipe may ask is bounded where it is read.
        if (o.every > 0. && o.every < .01) o.every = .01;
        if (next(s) % 3 == 0) { o.dir.is = true; for (int k = 0; k < 3; k++) o.dir.v.c[k] = some(s); }
        RField on = {.is = FIELD_NOISE, .noise = {.kind = PATTERN_KIND_FBM, .size = .05, .stretch = {{1., 1., 1.}}, .rough = .5, .seed = 4, .share = .5}};
        if (o.how == STROKES_DRAWN || next(s) % 4 == 0) {
            const uint32_t lines = next(s) % 4;
            for (uint32_t k = 0; k < lines; k++) { RLineOns l = {0}; const uint32_t many = 1 + next(s) % 5; for (uint32_t j = 0; j < many; j++) PUSH(m, l, a_place(s)); PUSH(m, o.along.a, l); }
        }
        if (o.how != STROKES_DRAWN) { if (next(s) % 2) o.on = &on; else { const uint32_t many = next(s) % 6; for (uint32_t k = 0; k < many; k++) PUSH(m, o.at, a_place(s)); } }
        if (next(s) % 3 == 0) o.tone = &on;
        const RField f = {.is = FIELD_STROKES, .strokes = {&o, (RStrokesIs)(next(s) % 4)}};
        const Floats a = asked(m, &r, &f, 1), b = asked(m, &r, &f, 3);
        if (a.n != b.n || memcmp(a.p, b.p, a.n * 4)) give_up("spoilt strokes are others on three threads");
        for (size_t k = 0; k < a.n; k++) sum += a.p[k] > .5f;
        RField q = {.is = FIELD_BETWEEN, .between = {.sharp = some(s)}};
        const uint32_t many = next(s) % 5;
        for (uint32_t k = 0; k < many; k++) { D3 at; for (int j = 0; j < 3; j++) at.c[j] = some(s); PUSH(m, q.between.at, at); if (next(s) % 9) { const double x = some(s); PUSH(m, q.between.is_, x); } }
        asked(m, &r, &q, 1);
        q = (RField){.is = FIELD_JOINT, .joint = some(s)};
        asked(m, &r, &q, 1);
        mem_close(m);
    }
    return sum;
}
static void *racer(void *of) { *(uint64_t *)of = spoilt(12, 5); return NULL; }
static int race(unsigned n) {
    pthread_t t[16];
    uint64_t sum[16];
    if (n > 16) n = 16;
    for (unsigned i = 0; i < n; i++) if (pthread_create(&t[i], NULL, racer, &sum[i])) return 1;
    for (unsigned i = 0; i < n; i++) pthread_join(t[i], NULL);
    for (unsigned i = 1; i < n; i++) if (sum[i] != sum[0]) return amiss(true, "one thread laid others than the next");
    printf("%u at once, all alike\n", n);
    return 0;
}
int main(int n, char **arg) {
    if (n > 1 && !strcmp(arg[1], "all")) { const int a = drawn(), b = dabbed(), c = dripped(), d = between(); if (!(a | b | c | d)) printf("strokes, dabs, drips and what is between lie where they should\n"); return a | b | c | d; }
    if (n > 2 && !strcmp(arg[1], "spoilt")) { printf("%llu places covered by broken strokes\n", (unsigned long long)spoilt((unsigned)atoi(arg[2]), 1)); return 0; }
    if (n > 2 && !strcmp(arg[1], "race")) return race((unsigned)atoi(arg[2]));
    if (n > 1 && !strcmp(arg[1], "speed")) {
        Mem mem, *m = &mem;
        mem_open(m);
        const Hall r = hall_of(m);
        RField on = {.is = FIELD_NUM, .num = 1.};
        RStrokes s = plain(m, STROKES_DABS, .002);
        s.long_ = .006; s.every = .001; s.on = &on; s.hair = .5;
        struct timespec a, b;
        clock_gettime(CLOCK_MONOTONIC, &a);
        laid(m, &r, &s, STROKES_IS_PAINT);
        clock_gettime(CLOCK_MONOTONIC, &b);
        printf("%.0f ms\n", (double)(b.tv_sec - a.tv_sec) * 1e3 + (double)(b.tv_nsec - a.tv_nsec) * 1e-6);
        mem_close(m);
        return 0;
    }
    return 2;
}

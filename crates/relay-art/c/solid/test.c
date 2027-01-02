// The C by itself, with no Rust round it, for the tools that find memory errors and threads that clash (check.sh).
//   test made <n>     n made up shapes, bodies cut and joined, hulls and what broke, on one thread and on several: the same to the last
//                     bit; it prints a number of what came out, which has to be the same for every compiler
//   test fuzz <n>     the same with numbers that are none, endless, nothing or huge: made or refused with a reason, and no memory
//                     touched that is not its own
//   test finer 1      a ball thinned with a mark on a part of it: that part has about four times the triangles for its size; and by numbers a point, four and sixteen times
//   test pinch 1      a thin wavy sheet thinned: its two sides come to share no edge, and its picture goes with it
//   test dense 1      a bevelled board split fine: no edge is too long, none is open, and its thin bevels are not split as often as its length
//   test sharp 1      a moulding with square steps and a knife's edge thinned: every sharp line stays where it was; a body whose sides lie on
//                     each other along an edge comes down to its number too
//   test far 1        a sculpted ball whose picture is of many small pieces: a smaller version comes to its number
//   test folded 1     an outline with a side shorter than its bevel takes off (two round corners that all but meet) is shut and cuts
//   test spare 1      several parts brought to one number: a rim keeps its round and a flat face pays, thin walls stay apart, seams and stuffs stay lines,
//                     a part that is held is untouched, on one thread as on many
//   test race <n>     n threads that each make shapes, and work bodies of one shop, at once
//   test brushes 1    every brush on a ball, a box and a thin pot, as a dab, a line, several lines, mirrored, strewn and over all: the skin stays
//                     shut, what goes up is more and what goes in is less, a horn gets to its end, and on six threads it is the same
//   test crowd <n>    a brush over the tip of a cone of n sides, all of whose faces meet in one point: shut, larger, the same on six threads
//   test halved 1     the edges of faces that lie over one another are halved to an end, and a building's walls no finer than there is memory for
//   test strokes <n>  n made up strokes, a third with numbers that are none, endless or huge
// run: made 300
// run: fuzz 150
// run: fuzz 300 150
// run: fuzz 450 300
// run: finer 1
// run: pinch 1
// run: dense 1
// run: sharp 1
// run: far 1
// run: kinds 2
// run: folded 1
// run: worn 12
// run: spare 1
// threads: spare 8
// run: brushes 1
// run: crowd 400
// run: halved 1
// run: strokes 60
// threads: race 4
// threads: strokes 24
#include <stdio.h>
#include <stdlib.h>
#include "solid/body.h"
#include "solid/hull.h"
#include "solid/sculpt.h"
#include "solid/in.h"

typedef struct { uint32_t s; bool odd; Mem *mem; } Luck;
static uint32_t next(Luck *g) { g->s = g->s * 1664525u + 1013904223u; return g->s >> 8; }
static double from(Luck *g, double a, double b) {
    static const double ODD[] = {0., -0., (double)NAN, (double)INFINITY, -(double)INFINITY, 1e30, -1e30, 1e-30, 1e-9, -1., 1e6, 1e300};
    double x = (double)next(g) / 16777216.;
    if (g->odd && next(g) % 40 == 0) return ODD[next(g) % (sizeof ODD / sizeof *ODD)];
    return a + (b - a) * x;
}
static uint32_t count(Luck *g, uint32_t a, uint32_t b) {
    static const uint32_t ODD[] = {0, 1, 2, 3, 200};
    uint32_t x = next(g);
    if (g->odd && next(g) % 20 == 0) return ODD[next(g) % 5];
    return a + x % (b - a + 1);
}
static D3 from3(Luck *g, double a, double b) { D3 d; for (int k = 0; k < 3; k++) d.c[k] = from(g, a, b); return d; }
static Maybe maybe(Luck *g, double a, double b) { Maybe m = {next(g) % 2, 0.}; m.x = from(g, a, b); return m; }
static uint64_t hashed(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; return h; }
/// What is no number is written in more ways than one.
static uint64_t floats(uint64_t h, const float *p, size_t n) { for (size_t i = 0; i < n; i++) { float x = p[i] != p[i] ? NAN : p[i]; uint32_t b; memcpy(&b, &x, 4); b = p[i] != p[i] ? 1u : b; h = hashed(h, &b, 4); } return h; }
static uint64_t meshed(uint64_t h, const Mesh *m) {
    const char *bad = mesh_wrong(m);
    if (bad) { printf("a mesh that is none: %s\n", bad); exit(1); }
    h = floats(h, m->at.n ? m->at.p[0].c : NULL, m->at.n * 3);
    h = hashed(hashed(h, m->from.p, m->from.n * 4), m->corners.p, m->corners.n * 4);
    for (size_t l = 0; l < m->layers.n; l++) {
        const Layer *y = &m->layers.p[l];
        h = hashed(h, y->name, strlen(y->name));
        if (y->data.kind == OF_F32) h = floats(h, y->data.f32.p, y->data.f32.n);
        if (y->data.kind == OF_V2) h = floats(h, y->data.v2.n ? y->data.v2.p[0].c : NULL, y->data.v2.n * 2);
        if (y->data.kind == OF_U32) h = hashed(h, y->data.u32.p, y->data.u32.n * 4);
    }
    return h;
}

// ---- made up shapes
static Shape *put(Luck *g, Shape s) { Shapes one = {0}; PUSH(g->mem, one, s); return one.p; }
static D2s ring(Luck *g, double r, uint32_t n) {
    D2s o = {0};
    for (uint32_t k = 0; k < n; k++) { double a = (double)k * 6.283185307179586 / (double)n, l = r * from(g, 0.6, 1.); PUSH(g->mem, o, (D2){{l * cos(a), l * sin(a)}}); }
    return o;
}
static Shape simple(Luck *g) {
    Shape s = {.is = SHAPE_BOX};
    switch (next(g) % 6) {
        case 0: s.is = SHAPE_SHEET; s.sheet.outer = ring(g, 0.5, count(g, 3, 12)); if (next(g) % 2) { D2s hole = ring(g, 0.2, 5); PUSH(g->mem, s.sheet.holes, hole); } s.sheet.t = from(g, 0., 0.2); s.sheet.bev = from(g, 0., 0.02); s.sheet.seg = count(g, 1, 3); break;
        case 1: s.is = SHAPE_LATHE; for (uint32_t k = count(g, 2, 7), i = 0; i < k; i++) { double r = i && i + 1 < k ? from(g, 0.1, 0.5) : 0., z = (double)i * 0.1; PUSH(g->mem, s.lathe.prof, (D2){{r, z}}); } s.lathe.seg = count(g, 3, 24); break;
        case 2: s.is = SHAPE_TUBE; for (uint32_t k = count(g, 2, 6); k; k--) { D3 p = from3(g, -0.5, 0.5); double r = from(g, 0.02, 0.1); PUSH(g->mem, s.tube.pts, p); PUSH(g->mem, s.tube.radii, r); } s.tube.seg = count(g, 3, 12); s.tube.cap = next(g) % 2; s.tube.closed = next(g) % 4 == 0; break;
        case 3: {
            uint32_t n = count(g, 3, 9), k = count(g, 2, 5);
            s.is = SHAPE_LOFT;
            for (uint32_t l = 0; l < k; l++) { D3s o = {0}; D2s r = ring(g, 0.4, n); double z = (double)l * 0.2; for (size_t i = 0; i < r.n; i++) PUSH(g->mem, o, d3(r.p[i].c[0], r.p[i].c[1], z)); if (g->odd && next(g) % 20 == 0 && o.n) o.n--; PUSH(g->mem, s.loft.loops, o); }
            s.loft.cap[0] = s.loft.cap[1] = next(g) % 4;
            break;
        }
        default: s.box.size = from3(g, 0.2, 1.); s.box.bev = from(g, 0., 0.05); s.box.seg = count(g, 1, 3); break;
    }
    return s;
}
static Shape shape(Luck *g, int deep);
static Shape sculpted(Luck *g, int deep) {
    typedef struct { Sculpt *p; size_t n, cap; } One;
    static const int A_FIELD = 0;
    static const char *const NAME[] = {"moss", "broken", "low", "edge"};
    One one = {0};
    Sculpt x = {.share = 1 + next(g) % 300};
    double fine = from(g, 0.03, 0.08);
    x.fine = (Maybe){true, fine > 0.01 && fine < 1e6 ? fine : 0.05};      // finer than this it is only slower
    for (uint32_t k = 1 + next(g) % 3; k; k--) {
        Step s = {.is = (StepIs)(next(g) % (STEP_WEATHER + 1))};
        s.seed = next(g);
        s.by = (const struct Field *)&A_FIELD;
        s.name = NAME[next(g) % 4];
        for (uint32_t m = s.is == STEP_PUSH ? next(g) % 3 : 0; m; m--) PUSH(g->mem, s.marks, (StepMark){NAME[m], s.by});
        s.r = maybe(g, 0.01, 0.1); s.size = maybe(g, 0.02, 0.2); s.deep = maybe(g, 0.001, 0.03); s.wide = maybe(g, 0.02, 0.2); s.rough = maybe(g, 0.001, 0.03);
        s.uneven = from(g, 0., 1.); s.share = from(g, 0., 1.); s.length = from(g, 0., 1.2); s.pool = next(g) % 2 ? 0. : from(g, 0.02, 0.2); s.age = from(g, 0., 1.); s.scale = from(g, 0.5, 2.);
        s.has_n = next(g) % 2; s.n = count(g, 0, 20); s.has_grain = next(g) % 2; s.grain = count(g, 0, 2);
        s.at = from3(g, -0.2, 0.2); s.way = from3(g, -1., 1.); s.what = (WeatherOf)(next(g) % 4);
        PUSH(g->mem, x.steps, s);
    }
    PUSH(g->mem, one, x);
    bool was = g->odd;
    g->odd = was && next(g) % 8 == 0;
    Shape in = shape(g, deep - 1), s = {.is = SHAPE_SCULPT, .of = put(g, in)};
    g->odd = was;
    s.sculpt = one.p;
    return s;
}
static Shape shape(Luck *g, int deep) {
    if (!deep || next(g) % 5 == 0) return simple(g);
    ShapeIs is = (ShapeIs)(SHAPE_MIX + next(g) % (SHAPE_MODEL - SHAPE_MIX + 1));
    if (is >= SHAPE_FILE) is = next(g) % 6 ? SHAPE_MIX : is;
    if (is == SHAPE_SCULPT) return sculpted(g, deep);
    Shape s = {.is = is};
    // Many triangles each as large as the whole, as an endless number makes them, would be cut into millions before they are blown up.
    if (is <= SHAPE_BURST) { Shape in = is == SHAPE_BURST && g->odd ? simple(g) : shape(g, deep - 1); s.of = put(g, in); }
    switch (is) {
        case SHAPE_MIX: s.mix.how = (MixHow)(next(g) % 3); for (uint32_t k = 1 + next(g) % 2; k; k--) { Shape in = shape(g, deep - 1); PUSH(g->mem, s.mix.with, in); } break;
        case SHAPE_MOVED: for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) s.moved.m[r][c] = from(g, -1., 1.) + (r == c); break;
        case SHAPE_BEVEL: s.bevel.r = from(g, 0.001, 0.05); s.bevel.seg = count(g, 1, 3); s.bevel.sharp = from(g, 10., 60.); s.bevel.boxed = next(g) % 3 == 0; s.bevel.lo = from3(g, -0.5, 0.); s.bevel.hi = from3(g, 0., 0.5); break;
        case SHAPE_THICKEN: s.thicken = from(g, -0.05, 0.05); break;
        case SHAPE_SMOOTH: s.smooth.steps = next(g) % 3; s.smooth.sharp = from(g, 10., 60.); break;
        case SHAPE_FEWER: s.fewer.tris = count(g, 0, 300); s.fewer.error = from(g, 0., 0.02); break;
        case SHAPE_DENSE: { double e = from(g, 0.1, 0.4); s.dense = e < 0.05 && e > 0. ? 0.05 : e; break; }
        case SHAPE_WARP: s.warp.how = (WarpHow)(next(g) % 3); s.warp.amount = from(g, -90., 90.); s.warp.axis = next(g) % 3; s.warp.has_from = next(g) % 2; s.warp.has_to = next(g) % 2; s.warp.from = from(g, -0.5, 0.); s.warp.to = from(g, 0., 0.5); break;
        case SHAPE_ROUGH: s.rough.amount = from(g, 0., 0.03); s.rough.size = from(g, 0.05, 0.5); s.rough.seed = next(g); break;
        case SHAPE_STRUCK:
            s.struck.of = (int)(next(g) % 6); s.struck.seed = next(g); s.struck.way = from3(g, -1., 1.); s.struck.grain = from3(g, -1., 1.);
            s.struck.r = next(g) % 3 ? from(g, 0.02, 0.3) : 0.; s.struck.deep = next(g) % 3 ? 0. : from(g, 0.005, 0.1);
            for (uint32_t i = 0, n = 1 + next(g) % 2; i < n; i++) PUSH(g->mem, s.struck.at, from3(g, -0.4, 0.4));
            break;
        case SHAPE_BURST: s.burst.open = from(g, 10., 100.); s.burst.petals = next(g) % 10; s.burst.start = from(g, 0.2, 0.8); s.burst.seed = next(g); s.burst.piece = next(g) % 4; break;
        case SHAPE_SPILL: { Shape in = shape(g, deep - 1); PUSH(g->mem, s.spill.on, in); s.spill.how.at = from3(g, -0.3, 0.8); s.spill.how.runs = count(g, 1, 6); s.spill.how.wide = from(g, 0.02, 0.08); s.spill.how.length = from(g, 0.1, 1.); s.spill.how.pool = from(g, 0., 0.3); s.spill.how.seed = next(g); break; }
        case SHAPE_FILE: s.file.path = "none.glb"; break;
        default: break;
    }
    return s;
}

// ---- what the parts above would answer
static Why numbers(void *of, Mem *mem, const Net *n, V3s normals, const struct Field *const *fields, size_t many, float cell, unsigned threads, Floats *out) {
    (void)of; (void)fields; (void)threads;
    for (size_t k = 0; k < many; k++) {
        SIZED(mem, out[k], n->p.n);
        for (size_t i = 0; i < n->p.n; i++) out[k].p[i] = AT(normals, i).c[k % 3] * cell * 6.f * (AT(n->p, i).c[0] > 0.f ? 1.f : 0.2f);
    }
    return NULL;
}
static const struct SculptNeeds NEEDS = {NULL, numbers};
static uint64_t made(uint32_t s, bool odd, unsigned threads, bool *well) {
    Mem mem;
    mem_open(&mem);
    Luck g = {s, odd, &mem};
    Makers by = {.threads = threads, .sculpt = &NEEDS};
    Shape x = shape(&g, 3);
    Mesh m = {0};
    Why bad = shape_mesh(&mem, &x, &by, &m);
    uint64_t h = 14695981039346656037u;
    *well = !bad;
    if (bad) { h = hashed(h, bad, strlen(bad)); mem_close(&mem); return h; }
    h = meshed(h, &m);
    // What is asked of it further.
    Mesh thin = {0};
    size_t aim = next(&g) % 400;
    if (!(bad = solid_fewer(&mem, &m, aim, 0.f, &thin))) h = meshed(h, &thin);
    if (net_marked(&m)) { thin = net_thin(&mem, &m, aim + 20, aim % 2, threads); h = meshed(h, &thin); }
    if (m.at.n < 700) {
        Hull u;
        if (hull_plain(&mem, m.at, &u)) h = floats(h, u.at.p[0].c, u.at.n * 3);
        if (hull_game(&mem, m.at, &u)) h = floats(h, u.at.p[0].c, u.at.n * 3);
    }
    if (faces_of(&m) < 3000) {
        const Mesh *part = &m;
        size_t many = 2 + next(&g) % 5;
        Meshes pieces = {0};
        V3s middles = {0};
        if (!solid_shatter(&mem, &part, 1, many, next(&g), d3(1., 1., 1.), many % 2 ? &(D3){{.1, 0., .2}} : NULL, 3, threads, &pieces, &middles)) for (size_t i = 0; i < pieces.n; i++) h = meshed(h, &pieces.p[i]);
        Mesh t = mesh_triangulate(&mem, &m);
        size_t n;
        const Mesh *p = hull_pieces(&mem, &t, threads, &n);
        for (size_t i = 0; i < n; i++) h = meshed(h, &p[i]);
    }
    Placing at = {.xf = {{{1., 0., 0., 0.5}, {0., -1., 0., 0.}, {0., 0., 1., 0.2}}}, .uvscale = 1., .wear_all = 0.3, .offset = true};
    at.grain = next(&g) % 3;
    at.box_uv = next(&g) % 2;
    solid_placed(&mem, &m, &at, "a thing", 3, 1, 2);
    h = meshed(h, &m);
    mem_close(&mem);
    return h;
}

/// Numbers `from` to `n`: under the checkers all in one took too long.
static int several(unsigned from, unsigned n, bool odd) {
    uint64_t all = 1;
    unsigned well = 0;
    for (unsigned i = from; i < n; i++) {
        bool a, b;
        uint32_t s = i * 2654435761u + (odd ? 5 : 1);
        uint64_t x = made(s, odd, 1, &a);
        if (!odd || i % 8 == 0) { uint64_t y = made(s, odd, 6, &b); if (x != y) return printf("%u: not the same on six threads\n", i), 1; }
        all = all * 31 + x;
        well += a;
    }
    // Of numbers that are none a processor's answers are its own affair: only that it goes well is told.
    printf("%u shapes: %u made, %u refused, %016llx\n", n - from, well, n - from - well, odd ? 0ull : (unsigned long long)all);
    return n <= from;
}

typedef struct { Shop *shop; Body a, b; uint32_t s; uint64_t shapes; double out; } Racer;
static void *racer(void *of) {
    Racer *r = of;
    bool well;
    for (uint32_t i = 0; i < 12; i++) r->shapes = r->shapes * 31 + made(i * 77 + 1, false, 2, &well);
    for (int i = 0; i < 30; i++) {
        Body c = shop_mix(r->shop, r->a, r->b, (BodyOp)(i % 3)), half[2];
        shop_split(r->shop, c, d3(0., 0., 1.), 0.1, half);
        r->out += shop_volume(r->shop, half[0]) * (i + 1) + shop_volume(r->shop, half[1]);
        shop_drop(r->shop, c);
    }
    return NULL;
}
static int race(unsigned n) {
    pthread_t t[16];
    Racer r[16];
    if (n > 16) n = 16;
    Mem mem;
    mem_open(&mem);
    Makers by = {.threads = 1};
    Shape x[2] = {{.is = SHAPE_BOX, .box = {{{1., 1., 1.}}, 0.1, 3}}, {.is = SHAPE_BOX, .box = {{{0.4, 0.5, 3.}}, 0.05, 2}}};
    Mesh m[2] = {0};
    Shop *shop = shop_open(&mem, 2);
    Body b[2];
    for (int k = 0; k < 2; k++) if (shape_mesh(&mem, &x[k], &by, &m[k]) || shop_body(shop, &m[k], k, "a box", &b[k])) return puts("no body"), 1;
    for (unsigned i = 0; i < n; i++) { r[i] = (Racer){shop, b[0], b[1], i, 0, 0.}; if (pthread_create(&t[i], NULL, racer, &r[i])) return 1; }
    for (unsigned i = 0; i < n; i++) pthread_join(t[i], NULL);
    bool same = true;
    for (unsigned i = 1; i < n; i++) same &= r[i].shapes == r[0].shapes && r[i].out == r[0].out;
    shop_close(shop);
    mem_close(&mem);
    printf("%u at once: %s\n", n, same ? "all the same" : "NOT THE SAME");
    return !same;
}

static int dense(void) {
    Mem m;
    mem_open(&m);
    // A long box with a thin strip along each long side: the strips are a fortieth as wide as the box.
    const float X[2] = {-1.f, 1.f}, Y[4] = {-.2f, -.19f, .19f, .2f};
    V3s at = {0};
    Tris tris = {0};
    for (int z = 0; z < 2; z++) for (int j = 0; j < 4; j++) for (int i = 0; i < 2; i++) PUSH(&m, at, v3(X[i], Y[j], z ? .05f : 0.f));
#define FOUR(A, B, C, D) do { PUSH(&m, tris, ((Tri){{A, B, C}})); PUSH(&m, tris, ((Tri){{A, C, D}})); } while (0)
    for (uint32_t j = 0; j < 3; j++) {
        const uint32_t a = j * 2;
        FOUR(a, a + 2, a + 3, a + 1);
        FOUR(a + 8, a + 9, a + 11, a + 10);
        FOUR(a, a + 8, a + 10, a + 2);
        FOUR(a + 1, a + 3, a + 11, a + 9);
    }
    FOUR(0, 1, 9, 8);
    FOUR(6, 14, 15, 7);
#undef FOUR
    const Mesh board = mesh_of_tris(&m, at, tris);
    Mesh fine;
    const Why why = solid_densed(&m, &board, .03f, 2, &fine);
    if (why) { printf("%s\n", why); return 1; }
    const EdgeMap e = edges_of(&m, &fine, 2);
    float most_ = 0.f;
    double area = 0.;
    for (size_t i = 0; i < e.ends.n; i++) most_ = mostf(most_, len(sub(AT(fine.at, e.ends.p[i].v[0]), AT(fine.at, e.ends.p[i].v[1]))));
    for (size_t f = 0; f < faces_of(&fine); f++) { const Tri3 t = tri3_at(&fine, f); area += .5 * (double)len(cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0]))); }
    // Closed: each edge has two triangles, so there are three edges to two of them.
    const bool shut = e.ends.n * 2 == faces_of(&fine) * 3;
    const bool good = most_ <= .03f && shut && fabs(area - 1.84) < 1e-3 && faces_of(&fine) < 60000;       // 458752 when every triangle went in four
    printf("a board split: %zu triangles, the longest edge %.4f, %.4f m2, %s\n", faces_of(&fine), (double)most_, area, shut ? "shut" : "OPEN");
    mem_close(&m);
    return !good;
}
static int finer(void) {
    enum { ROUND = 200, HIGH = 100 };
    Mem m;
    mem_open(&m);
    V3s at = {0};
    Tris tris = {0};
    Floats is = {0};
    for (int j = 0; j <= HIGH; j++) for (int i = 0; i < (j % HIGH ? ROUND : 1); i++) {
        const float a = (float)i * TAU32 / (float)ROUND, b = (float)j * TAU32 / 2.f / (float)HIGH;
        PUSH(&m, at, v3(sinf(b) * cosf(a), sinf(b) * sinf(a), cosf(b)));
        PUSH(&m, is, j < 25 ? 1.f : 0.f);
    }
    for (uint32_t j = 0; j < HIGH; j++) for (uint32_t i = 0; i < ROUND; i++) {
        const uint32_t top = j ? 1 + (j - 1) * ROUND : 0, low = 1 + j * ROUND, k = (i + 1) % ROUND;
        if (j < HIGH - 1) PUSH(&m, tris, (Tri){{j ? top + i : 0, low + i, low + k}});
        if (j) PUSH(&m, tris, (Tri){{top + i, j < HIGH - 1 ? low + k : low, top + k}});
    }
    Mesh ball = mesh_of_tris(&m, at, tris);
    const Data mark = {.kind = OF_F32, .f32 = is};
    (void)mesh_set(&m, &ball, "mark:fine", BY_POINT, &mark);
    bool bad = false;
    // By its mark, about four times; then by numbers of the caller's, four and sixteen times.
    for (int way = 0; way < 3; way++) {
        Mesh thin;
        Floats much = {0};
        for (size_t i = 0; i < is.n; i++) PUSH(&m, much, is.p[i] > 0.f ? way == 1 ? 2.f : 8.f : .5f);
        if (!way) thin = net_thin(&m, &ball, 2000, true, 2);
        else if (solid_fewer_finer(&m, &ball, 2000, &much, &thin)) { mem_close(&m); return 1; }
        double area[2] = {0., 0.}, many[2] = {0., 0.};
        for (size_t t = 0; t < faces_of(&thin); t++) {
            const Tri v = tri_at(&thin, t);
            const int side = (AT(thin.at, v.v[0]).c[2] + AT(thin.at, v.v[1]).c[2] + AT(thin.at, v.v[2]).c[2]) / 3.f > .7071f;
            area[side] += (double)len(face_way(&thin, t)) / 2.;
            many[side] += 1.;
        }
        const double by = many[1] / area[1] / (many[0] / area[0]), want = way == 2 ? 16. : 4.;
        const Report r = mesh_report(&thin, 2);
        const size_t all = faces_of(&thin);
        printf("%zu triangles, %.1f times as many where it is fine\n", all, by);
        bad |= all < 1800 || all > 2100 || by < want * .7 || by > want * 1.75 || r.open || r.crowded;
    }
    mem_close(&m);
    return bad;
}
/// A wavy sheet with two sides `thick` apart.
static Mesh sheet_of(Mem *m, float thick) {
    enum { N = 161 };
    V3s at = {0};
    Tris tris = {0};
    for (uint32_t side = 0; side < 2; side++) for (uint32_t i = 0; i < N; i++) for (uint32_t j = 0; j < N; j++) {
        const float u = (float)i / (N - 1), v = (float)j / (N - 1);
        PUSH(m, at, v3(u * .3f, v * .3f, .01f * sinf(u * 40.f) * sinf(v * 37.f) + .004f * sinf(u * 90.f + v * 70.f) - thick * (float)side));
    }
    for (uint32_t i = 0; i < N - 1; i++) for (uint32_t j = 0; j < N - 1; j++) {
        const uint32_t a = i * N + j, b = a + N, c = b + 1, d = a + 1, u = N * N;
        PUSH(m, tris, (Tri){{a, b, c}}); PUSH(m, tris, (Tri){{a, c, d}});
        PUSH(m, tris, (Tri){{a + u, c + u, b + u}}); PUSH(m, tris, (Tri){{a + u, d + u, c + u}});
    }
    for (uint32_t k = 0; k < N - 1; k++) {
        const uint32_t u = N * N, rim[4][2] = {{k * N + N, k * N}, {k * N + N - 1, k * N + 2 * N - 1}, {k, k + 1}, {(N - 1) * N + k + 1, (N - 1) * N + k}};
        for (int s = 0; s < 4; s++) { PUSH(m, tris, (Tri){{rim[s][0], rim[s][1], rim[s][1] + u}}); PUSH(m, tris, (Tri){{rim[s][0], rim[s][1] + u, rim[s][0] + u}}); }
    }
    return mesh_of_tris(m, at, tris);
}
/// .fewer() had the two sides of a sheet share edges. Its uv is its place in x and y. One of so few triangles that it folds onto itself does not go.
static int folded(void) {
    static const double SHORT[] = {0., 1e-9, 1e-6, 1.8e-5, 1e-4, 2e-4, 1e-3, 4e-3}, BEV[] = {0., .0015, .004};
    int bad = 0;
    for (size_t i = 0; i < sizeof SHORT / sizeof *SHORT; i++) for (size_t b = 0; b < sizeof BEV / sizeof *BEV; b++) {
        Mem m;
        mem_open(&m);
        Shop *shop = shop_open(&m, 2);
        // A slot with round ends of eight steps a quarter, whose straight end is only so long.
        D2s l = {0};
        for (int k = 0; k < 4; k++) for (int j = 0; j <= 8; j++) {
            const double a = (k + j / 8.) * 1.5707963267948966, x = k == 0 || k == 3 ? .03 : -.03, y = (k < 2 ? .5 : -.5) * SHORT[i];
            PUSH(&m, l, ((D2){{x + .02 * cos(a), y + .02 * sin(a)}}));
        }
        const Shape s = {.is = SHAPE_SHEET, .sheet = {.outer = l, .t = .02, .bev = BEV[b], .seg = 2}};
        Mesh of;
        Body body;
        const char *why = shape_mesh(&m, &s, &(Makers){0}, &of);
        if (!why) why = shop_body(shop, &of, true, "the slot", &body);
        const Mesh flat = why ? (Mesh){0} : solid_plain(&m, &of, 2);
        const Report r = why ? (Report){0} : mesh_report(&flat, 2);
        if (why || r.open || r.crowded || r.flipped) { printf("an end %g long, %g off its edge: %s, %zu open\n", SHORT[i], BEV[b], why ? why : "made", (size_t)r.open); bad = 1; }
        shop_close(shop);
        mem_close(&m);
    }
    // One so thin for its size that its two sides fall together is refused in words that say so.
    Mem m;
    mem_open(&m);
    Shop *shop = shop_open(&m, 2);
    D2s l = {0};
    for (int k = 0; k < 4; k++) PUSH(&m, l, ((D2){{k == 1 || k == 2 ? 1e9 : 0., k > 1 ? 1e9 : 0.}}));
    const Shape s = {.is = SHAPE_SHEET, .sheet = {.outer = l, .t = 1e-6}};
    Mesh of;
    Body body;
    const char *why = shape_mesh(&m, &s, &(Makers){0}, &of);
    if (!why) why = shop_body(shop, &of, true, "the sheet", &body);
    if (!why || !strstr(why, "so thin for its size")) { printf("a sheet of a million km by a thousandth of a mm: %s\n", why ? why : "made"); bad = 1; }
    shop_close(shop);
    mem_close(&m);
    if (!bad) printf("each is shut\n");
    return bad;
}
static int pinch(void) {
    enum { TIMES = 5 };
    static const size_t AIMS[TIMES] = {900, 1500, 3000, 4000, 6000};
    Mem m;
    mem_open(&m);
    Mesh sheet = sheet_of(&m, .0008f);
    V2s uv = {0};
    for (size_t c = 0; c < sheet.corners.n; c++) { const V3 p = corner_at(&sheet, c); PUSH(&m, uv, ((V2){{p.c[0], p.c[1]}})); }
    const Data pic = {.kind = OF_V2, .v2 = uv};
    (void)mesh_set(&m, &sheet, "uv", BY_CORNER, &pic);
    Report r = mesh_report(&sheet, 2);
    if (r.open || r.crowded || r.flipped) { printf("the sheet itself is not whole: %zu %zu %zu\n", r.open, r.crowded, r.flipped); return 1; }
    size_t bad = 0;
    for (size_t k = 0; k < TIMES; k++) {
        Mesh thin;
        if (solid_fewer(&m, &sheet, AIMS[k], 0.f, &thin)) return 1;
        r = mesh_report(&thin, 2);
        const V2s *of = v2s(&thin, "uv");
        float off = 0.f;
        for (size_t c = 0; of && c < of->n; c++) for (int x = 0; x < 2; x++) off = mostf(off, fabsf(AT(*of, c).c[x] - corner_at(&thin, c).c[x]));
        printf("%zu: %zu triangles, %zu open, %zu crowded, %zu turned, its picture off by %.2g\n", AIMS[k], r.tris, r.open, r.crowded, r.flipped, (double)off);
        bad += r.open + r.crowded + r.flipped + (r.tris > AIMS[k]) + (r.tris < AIMS[k] * 9 / 10) + !of + (off > 1e-3f);
    }
    const Mesh foil = sheet_of(&m, .003f);
    Mesh flat;
    if (solid_fewer(&m, &foil, 12, 0.f, &flat)) return 1;
    const double is = mesh_report(&flat, 2).area, was = mesh_report(&foil, 2).area;
    printf("one of 12 triangles keeps %.3f of its area\n", is / was);
    bad += is < was * .12;
    mem_close(&m);
    return bad != 0;
}
/// What is turned about z: `line` from the axis below to the axis above, cut `step` fine. The points of its corners are in `sharp`.
static Mesh lathe(Mem *m, const float (*line)[2], size_t many, float step, V3s *sharp) {
    enum { ROUND = 480 };
    V3s at = {0};
    Tris tris = {0};
    PUSH(m, at, v3(0.f, 0.f, line[0][1]));
    for (size_t l = 0; l + 1 < many; l++) {
        const float r = line[l][0], z = line[l][1], dr = line[l + 1][0] - r, dz = line[l + 1][1] - z;
        const int cuts = (int)ceilf(sqrtf(dr * dr + dz * dz) / step);
        for (int c = l ? 0 : 1; c < cuts; c++) for (int i = 0; i < ROUND; i++) {
            const float a = (float)i * TAU32 / (float)ROUND, t = (float)c / (float)cuts;
            const V3 p = v3((r + dr * t) * cosf(a), (r + dr * t) * sinf(a), z + dz * t);
            PUSH(m, at, p);
            if (!c) PUSH(m, *sharp, p);
        }
    }
    const uint32_t rows = (uint32_t)((at.n - 1) / ROUND), top = (uint32_t)at.n;
    PUSH(m, at, v3(0.f, 0.f, line[many - 1][1]));
    for (uint32_t j = 0; j <= rows; j++) for (uint32_t i = 0; i < ROUND; i++) {
        const uint32_t k = (i + 1) % ROUND, low = 1 + (j - 1) * ROUND, up = 1 + j * ROUND;
        if (!j) PUSH(m, tris, (Tri){{0, up + k, up + i}});
        else if (j == rows) PUSH(m, tris, (Tri){{low + i, low + k, top}});
        else { PUSH(m, tris, (Tri){{low + i, low + k, up + k}}); PUSH(m, tris, (Tri){{low + i, up + k, up + i}}); }
    }
    return mesh_of_tris(m, at, tris);
}
/// How far the worst of some places is from the skin of `t`.
static float farthest(Mem *m, const Mesh *t, V3s of) {
    const Bvh tree = bvh_new(m, mesh_tri3s(m, t->at, t->corners), 2);
    float worst = 0.f;
    for (size_t i = 0; i < of.n; i++) { Near n; worst = mostf(worst, bvh_nearest(&tree, of.p[i], 1e9f, &n) ? len(sub(n.at, of.p[i])) : 1e9f); }
    return worst;
}
static int sharp(void) {
    static const float STEPS[][2] = {{0.f, 0.f}, {.1f, 0.f}, {.1f, .008f}, {.094f, .008f}, {.094f, .012f}, {.088f, .012f}, {.088f, .016f}, {.08f, .016f}, {.08f, .03f}, {0.f, .03f}},
        KNIFE[][2] = {{0.f, -.006f}, {.1f, 0.f}, {0.f, .006f}};
    static const struct { const char *name; const float (*line)[2]; size_t many, tris; float most; } ALL[] = {
        {"steps", STEPS, sizeof STEPS / sizeof *STEPS, 4000, 1.5e-4f}, {"knife", KNIFE, 3, 1000, 2e-4f}};
    int bad = 0;
    for (size_t k = 0; k < 2; k++) {
        Mem m;
        mem_open(&m);
        V3s lines = {0};
        const Mesh dense = lathe(&m, ALL[k].line, ALL[k].many, .0006f, &lines), thin = net_thin(&m, &dense, ALL[k].tris, true, 2);
        const Report was = mesh_report(&dense, 2), r = mesh_report(&thin, 2);
        const float off = farthest(&m, &thin, lines), all = farthest(&m, &thin, dense.at);
        printf("%s: %zu triangles made %zu, its sharp lines off by %.3f mm at most, all of it by %.3f\n", ALL[k].name, was.tris, r.tris, (double)(off * 1e3f), (double)(all * 1e3f));
        bad += was.open || was.crowded || was.flipped || r.open || r.crowded || r.flipped || r.tris > ALL[k].tris || r.tris < ALL[k].tris * 9 / 10 || off > ALL[k].most || all > ALL[k].most * 2.f;
        mem_close(&m);
    }
    // Two blocks that have one edge in common: four faces along all of it.
    Mem m;
    mem_open(&m);
    enum { N = 40 };
    V3s at = {0};
    Tris tris = {0};
    for (int b = 0; b < 2; b++) for (int side = 0; side < 6; side++) for (int i = 0; i < N; i++) for (int j = 0; j < N; j++) {
        uint32_t q[4];
        for (int c = 0; c < 4; c++) {
            const int u = i + (c == 1 || c == 2), v = j + (c > 1), x = side / 2, up = side % 2;
            V3 p;
            p.c[x] = up ? (float)N : 0.f; p.c[(x + 1) % 3] = (float)(up ? u : v); p.c[(x + 2) % 3] = (float)(up ? v : u);
            for (int d = 0; d < 2; d++) p.c[d] += (float)(b * N);
            q[c] = 0;
            while (q[c] < at.n && len(sub(at.p[q[c]], p)) > .1f) q[c]++;
            if (q[c] == at.n) PUSH(&m, at, p);
        }
        PUSH(&m, tris, (Tri){{q[0], q[1], q[2]}}); PUSH(&m, tris, (Tri){{q[0], q[2], q[3]}});
    }
    const Mesh two_ = mesh_of_tris(&m, at, tris), thin = net_thin(&m, &two_, 100, true, 2);
    const Report was = mesh_report(&two_, 2), r = mesh_report(&thin, 2);
    printf("two blocks on one edge, %zu triangles with %zu crowded, made %zu: %zu open, volume %.3f of what it was\n", was.tris, was.crowded, r.tris, r.open, r.volume / was.volume);
    bad += was.crowded != N || r.tris > 100 || r.tris < 24 || r.open || fabs(r.volume / was.volume - 1.) > .01;
    mem_close(&m);
    return bad != 0;
}
/// A sculpted ball whose picture is of many small pieces: its smaller versions come to their number, and stay whole.
static bool far_off(unsigned threads) {
    enum { N = 96, M = 48, AIM = 300 };
    Mem m;
    mem_open(&m);
    V3s at = {0};
    Tris tris = {0};
    V2s uv = {0};
    for (int j = 0; j <= M; j++) for (int i = 0; i < (j % M ? N : 1); i++) {
        const float a = (float)i * 6.2831853f / (float)N, b = (float)j * 3.1415927f / (float)M;
        PUSH(&m, at, v3(.2f * sinf(b) * cosf(a), .2f * sinf(b) * sinf(a), .2f * cosf(b)));
    }
    for (uint32_t j = 0; j < M; j++) for (uint32_t i = 0; i < N; i++) {
        const uint32_t k = (i + 1) % N, up = j ? 1 + (j - 1) * N : 0, low = 1 + j * N;
        const Tri two[2] = {{{j ? up + i : 0, j < M - 1 ? low + i : low, j < M - 1 ? low + k : low}}, {{up + i, j < M - 1 ? low + k : low, up + k}}};
        const float x[2][3] = {{0.f, 0.f, 1.f}, {0.f, 1.f, 1.f}}, y[2][3] = {{0.f, 1.f, 1.f}, {0.f, 1.f, 0.f}};
        for (int q = 0; q < 2; q++) {
            if (q ? !j : j == M - 1) continue;
            PUSH(&m, tris, two[q]);
            // Each four by four has its own piece, a little off from the next.
            for (int c = 0; c < 3; c++) PUSH(&m, uv, (V2){{((float)i + x[q][c]) / 120.f + (float)(i / 4) * .001f, ((float)j + y[q][c]) / 60.f + (float)(j / 4) * .002f}});
        }
    }
    Mesh ball = mesh_of_tris(&m, at, tris), low[3];
    Floats mark = {0};
    for (size_t i = 0; i < at.n; i++) PUSH(&m, mark, at.p[i].c[2] > 0.f ? 1.f : 0.f);
    set_f32(&m, &ball, "mark:edge", BY_POINT, mark);
    set_v2(&m, &ball, "uv", BY_CORNER, uv);
    const char *why = solid_fewer(&m, &ball, AIM, 0.f, &low[0]);
    if (!why) why = solid_fewer_far(&m, &ball, AIM, &low[1]);
    if (!why) why = solid_fewer_over(&m, &ball, AIM / 3, &low[2]);
    const Report r = why ? (Report){0} : mesh_report(&low[1], threads), over = why ? (Report){0} : mesh_report(&low[2], threads);
    // Over its seams, and each triangle has its picture from one piece of it: none shows what lies between two.
    bool one_each = !why;
    const Layer *y = why ? NULL : mesh_layer(&low[2], "uv");
    for (size_t f = 0; y && f < faces_of(&low[2]); f++) for (size_t k = 0; k < 3; k++) {
        const V2 p = AT(y->data.v2, f * 3 + k), q = AT(y->data.v2, f * 3 + (k + 1) % 3);
        one_each &= fabsf(p.c[0] - q.c[0]) < 4.01f / 120.f && fabsf(p.c[1] - q.c[1]) < 4.01f / 60.f;
    }
    const bool good = y && one_each && faces_of(&low[0]) > AIM * 5 / 4 && faces_of(&low[1]) <= AIM * 5 / 4 && r.volume > .9 * 4.18879 * .008
        && faces_of(&low[2]) <= AIM / 3 * 5 / 4 && over.volume > .85 * 4.18879 * .008;
    printf("a ball in many pieces, asked for %d: %zu, and as a smaller version %zu%s\n", AIM, why ? 0 : faces_of(&low[0]), why ? 0 : faces_of(&low[1]), good ? "" : "  WRONG");
    mem_close(&m);
    return good;
}
/// Edges worn round some layers at a time come out as they do with all layers at once (which many threads take them), and hold less.
static int worn(unsigned n) {
    for (unsigned i = 0; i < n; i++) {
        Mem mem;
        mem_open(&mem);
        const size_t many[3] = {9 + i * 3, 14 + i, i % 3 ? 70 + i * 9 : 3 + i};
        const float cell = 0.01f, r = cell * (i % 4 == 3 ? 400.f : 0.6f + 1.7f * (float)i);
        Grid at[3];
        for (int k = 0; k < 3; k++) {
            Floats d = {0};
            SIZED(&mem, d, many[0] * many[1] * many[2]);
            for (size_t c = 0; c < d.n; c++) {
                const V3 p = v3((float)(c % many[0]) - (float)many[0] * .5f, (float)(c / many[0] % many[1]) - (float)many[1] * .5f, (float)(c / many[0] / many[1]) - (float)many[2] * .5f);
                d.p[c] = (mostf(mostf(fabsf(p.c[0]) - (float)many[0] * .3f, fabsf(p.c[1]) - (float)many[1] * .3f), fabsf(p.c[2]) - (float)many[2] * .4f) + .5f * sinf(p.c[2])) * cell;
            }
            at[k] = grid_filled(many, v3(0.f, 0.f, 0.f), cell, d);
        }
        const size_t before = mem_held(&mem);
        mem_most();
        grid_worn(&mem, &at[0], r, .4f, i, 1);
        const size_t some = mem_most() - before;
        mem_most();
        grid_worn(&mem, &at[1], r, .4f, i, 64);
        const size_t all = mem_most() - before;
        grid_worn(&mem, &at[2], r, .4f, i, 3);
        size_t less = 0;
        for (int k = 1; k < 3; k++) if (memcmp(at[0].d.p, at[k].d.p, at[0].d.n * 4) || memcmp(at[0].marks.p[0].v.p, at[k].marks.p[0].v.p, at[0].d.n)) return printf("worn %u is another one %d layers at a time\n", i, k), 1;
        for (size_t c = 0; c < at[0].d.n; c++) less += at[0].marks.p[0].v.p[c] > 0;
        if (i > 2 && i % 3 && i % 4 != 3 && !less) return printf("worn %u: nothing was\n", i), 1;
        if (i == n - 1 && some > all) return printf("worn %u: %zu bytes some layers at a time, %zu all at once\n", i, some, all), 1;
        mem_close(&mem);
    }
    return puts("worn some layers at a time as all at once"), 0;
}
// ---- one number for all of an asset
typedef struct { V3s at, way; Tris tris; Ids mat; } Raw;
static V2 way_of(float a) { return (V2){{cosf(a), sinf(a)}}; }
static uint32_t raw_at(Mem *m, Raw *r, V3 p) { PUSH(m, r->at, p); return (uint32_t)r->at.n - 1; }
static void raw_tri(Mem *m, Raw *r, uint32_t a, uint32_t b, uint32_t c, V3 x, V3 y, V3 z, uint32_t mat) { PUSH(m, r->tris, ((Tri){{a, b, c}})); PUSH(m, r->way, x); PUSH(m, r->way, y); PUSH(m, r->way, z); PUSH(m, r->mat, mat); }
static Mesh raw_mesh(Mem *m, const Raw *r) { Mesh o = mesh_of_tris(m, r->at, r->tris); set_v3(m, &o, "normal", BY_CORNER, r->way); set_u32(m, &o, "mat", BY_FACE, r->mat); return o; }
/// A ball's skin, looking out or in.
static void raw_ball(Mem *m, Raw *r, float wide_, uint32_t n, bool in) {
    const uint32_t from = (uint32_t)r->at.n;
    for (uint32_t i = 0; i <= n; i++) for (uint32_t k = 0; k < (i % n ? 2 * n : 1); k++) { const V2 a = way_of(PI32 * (float)i / (float)n), b = way_of(PI32 * (float)k / (float)n); raw_at(m, r, i % n ? mul(v3(a.c[1] * b.c[0], a.c[1] * b.c[1], a.c[0]), wide_) : v3(0.f, 0.f, i ? -wide_ : wide_)); }
#define ON(i, k) (from + ((i) == 0 ? 0 : (i) == n ? 1 + (n - 1) * 2 * n : 1 + ((i) - 1) * 2 * n + (k) % (2 * n)))
    for (uint32_t i = 0; i < n; i++) for (uint32_t k = 0; k < 2 * n; k++) {
        const uint32_t q[4] = {ON(i, k), ON(i + 1, k), ON(i + 1, k + 1), ON(i, k + 1)};
        for (int t = 0; t < 2; t++) {
            uint32_t a = q[0], b = q[t + 1], c = q[t + 2];
            if (a == b || b == c || c == a) continue;
            if (in) { const uint32_t x = b; b = c; c = x; }
            const float to = in ? -1.f : 1.f;
            raw_tri(m, r, a, b, c, mul(unit(AT(r->at, a)), to), mul(unit(AT(r->at, b)), to), mul(unit(AT(r->at, c)), to), 0);
        }
    }
#undef ON
}
static int spare(unsigned threads) {
    Mem m;
    mem_open(&m);
    // A flat plate far too fine, of two stuffs that meet at x = 0; a badge with a round rim; a hollow ball with a wall of two millimetres; and a ball that is held.
    enum { SIDE = 60, RIM = 128 };
    Raw plate = {0}, badge = {0}, shell = {0}, held = {0};
    for (uint32_t i = 0; i <= SIDE; i++) for (uint32_t k = 0; k <= SIDE; k++) raw_at(&m, &plate, v3((float)i / (float)SIDE - .5f, (float)k / (float)SIDE - .5f, -.3f));
    const V3 up = v3(0.f, 0.f, 1.f);
    for (uint32_t i = 0; i < SIDE; i++) for (uint32_t k = 0; k < SIDE; k++) { const uint32_t a = i * (SIDE + 1) + k, b = a + SIDE + 1; raw_tri(&m, &plate, a, b, b + 1, up, up, up, i < SIDE / 2); raw_tri(&m, &plate, a, b + 1, a + 1, up, up, up, i < SIDE / 2); }
    const float R = .03f;
    for (uint32_t i = 0; i < RIM; i++) { const V2 a = way_of(2.f * PI32 * (float)i / (float)RIM); raw_at(&m, &badge, v3(a.c[0] * R, a.c[1] * R, .3f)); raw_at(&m, &badge, v3(a.c[0] * R, a.c[1] * R, .302f)); }
    const uint32_t low = raw_at(&m, &badge, v3(0.f, 0.f, .3f)), high = raw_at(&m, &badge, v3(0.f, 0.f, .302f));
    for (uint32_t i = 0; i < RIM; i++) {
        const uint32_t a = i * 2, b = (i + 1) % RIM * 2;
        const V3 x = unit(v3(AT(badge.at, a).c[0], AT(badge.at, a).c[1], 0.f)), y = unit(v3(AT(badge.at, b).c[0], AT(badge.at, b).c[1], 0.f)), down = mul(up, -1.f);
        raw_tri(&m, &badge, a, b, b + 1, x, y, y, 0); raw_tri(&m, &badge, a, b + 1, a + 1, x, y, x, 0);
        raw_tri(&m, &badge, a + 1, b + 1, high, up, up, up, 0); raw_tri(&m, &badge, b, a, low, down, down, down, 0);
    }
    raw_ball(&m, &shell, .1f, 40, false); raw_ball(&m, &shell, .098f, 40, true);
    raw_ball(&m, &held, .02f, 16, false);
    const Mesh is[4] = {raw_mesh(&m, &plate), raw_mesh(&m, &badge), raw_mesh(&m, &shell), raw_mesh(&m, &held)};
    uint64_t first = 0;
    for (int turn = 0; turn < 3; turn++) {
        const size_t want = turn == 2 ? 10 : 3600;
        SparePart parts[4];
        for (int i = 0; i < 4; i++) parts[i] = (SparePart){.mesh = &is[i], .much = 1.f, .held = i == 3};
        Mesh out[4];
        SpareTold told;
        const size_t n = solid_spare(&m, parts, 4, want, turn == 1 ? 1 : threads, out, &told);
        size_t sum = faces_of(&is[3]);
        uint64_t h = 14695981039346656037u;
        for (int i = 0; i < 3; i++) { h = meshed(h, &out[i]); sum += faces_of(&out[i]); const Report r = mesh_report(&out[i], 1); if (r.crowded || r.flipped || (i && r.open)) { printf("part %d is torn: %zu open, %zu crowded, %zu flipped\n", i, r.open, r.crowded, r.flipped); return 1; } }
        if (faces_of(&out[3]) || sum != n) { puts("the one held was touched, or the sum is another"); return 1; }
        if (turn == 2) { if (n <= want || n > faces_of(&is[3]) + 90 || !faces_of(&out[0]) || !faces_of(&out[1]) || !faces_of(&out[2])) { printf("asked for 10, %zu are left: plate %zu, badge %zu, shell %zu, held %zu\n", n, faces_of(&out[0]), faces_of(&out[1]), faces_of(&out[2]), faces_of(&is[3])); return 1; } continue; }
        if (turn == 1 && h != first) { puts("one thread and many come to different ones"); return 1; }
        first = h;
        if (n > want || n + 2 < want) { printf("%zu are not %zu\n", n, want); return 1; }
        // The flat one gives all it has, and its stuffs still meet on that line.
        double half[2] = {0., 0.};
        for (size_t f = 0; f < faces_of(&out[0]); f++) half[AT(*u32s(&out[0], "mat"), f)] += (double)len(face_way(&out[0], f));
        if (faces_of(&out[0]) > 24 || fabs(half[0] - .5) > 1e-5 || fabs(half[1] - .5) > 1e-5) { printf("a flat plate of %zu, its halves %g and %g\n", faces_of(&out[0]), half[0], half[1]); return 1; }
        float least_ = R;
        for (size_t f = 0; f < faces_of(&out[1]); f++) for (int k = 0; k < 3; k++) { const Tri3 t = tri3_at(&out[1], f); const V3 a = t.p[k], b = t.p[(k + 1) % 3]; if (a.c[2] == b.c[2] && len(v3(a.c[0], a.c[1], 0.f)) > R * .9f && len(v3(b.c[0], b.c[1], 0.f)) > R * .9f && fabsf(dot(unit(cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0]))), up)) < .5f) { const V3 c = lerp(a, b, .5f); least_ = leastf(least_, len(v3(c.c[0], c.c[1], 0.f))); } }
        if (R - least_ > .0004f) { printf("the rim is %.2f mm off its round; off %.3f mm, tight %zu, badge %zu, shell %zu\n", (double)(R - least_) * 1e3, (double)told.off * 1e3, told.tight, faces_of(&out[1]), faces_of(&out[2])); return 1; }
        // Its two skins stay apart: the outer's faces all lie outside every point of the inner.
        float outer = 1.f, inner = 0.f;
        for (size_t f = 0; f < faces_of(&out[2]); f++) { const Tri3 t = tri3_at(&out[2], f); const V3 z = cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0])); if (dot(z, t.p[0]) > 0.f) for (int k = 0; k < 3; k++) outer = leastf(outer, leastf(len(lerp(t.p[k], t.p[(k + 1) % 3], .5f)), len(mul(add(add(t.p[0], t.p[1]), t.p[2]), 1.f / 3.f)))); else for (int k = 0; k < 3; k++) inner = mostf(inner, len(t.p[k])); }
        if (outer <= inner) { printf("a wall of 2 mm crosses itself: %g and %g\n", (double)outer, (double)inner); return 1; }
        printf("%zu: plate %zu, badge %zu, shell %zu; off %.3f mm, tight %zu, rim %.3f mm, wall %.2f mm\n", n, faces_of(&out[0]), faces_of(&out[1]), faces_of(&out[2]), (double)told.off * 1e3, told.tight, (double)(R - least_) * 1e3, (double)(outer - inner) * 1e3);
    }
    mem_close(&m);
    return 0;
}
// ---- a sculptor's brushes
static void line_of(Mem *m, Brush *b, const V3 *at, size_t n) { for (size_t i = 0; i < n; i++) { PUSH(m, b->at, at[i]); PUSH(m, b->flat, 0); } PUSH(m, b->ends, (uint32_t)b->at.n); }
static Why stroked(Mem *m, const Shape *of, const Brush *b, size_t n, unsigned threads, Mesh *out) {
    typedef struct { Sculpt *p; size_t n, cap; } One;
    One one = {0};
    Sculpt x = {.fine = {true, .02}, .share = 1};
    for (size_t i = 0; i < n; i++) PUSH(m, x.steps, (Step){.is = STEP_BRUSH, .brush = &b[i]});
    PUSH(m, one, x);
    const Shape s = {.is = SHAPE_SCULPT, .of = of, .sculpt = one.p};
    const Makers by = {.threads = threads, .sculpt = &NEEDS};
    return shape_mesh(m, &s, &by, out);
}
/// 0 ball of .2 m, 1 box, 2 a pot with a wall of 6 mm.
static Shape start_of(Mem *m, int which) {
    if (which == 0) {
        Shape s = {.is = SHAPE_LATHE, .lathe = {.seg = 48}};
        for (int i = 0; i <= 24; i++) { const double a = 3.14159265358979 * i / 24.; PUSH(m, s.lathe.prof, (D2){{i % 24 ? .2 * sin(a) : 0., -.2 * cos(a)}}); }
        return s;
    }
    if (which == 1) return (Shape){.is = SHAPE_BOX, .box = {{{.4, .4, .4}}, 0., 1}};
    static const double WALL[][2] = {{0., 0.}, {.17, 0.}, {.2, .03}, {.2, .4}, {.194, .4}, {.194, .036}, {.166, .006}, {0., .006}};
    Shape s = {.is = SHAPE_LATHE, .lathe = {.seg = 48}};
    for (size_t i = 0; i < sizeof WALL / sizeof *WALL; i++) PUSH(m, s.lathe.prof, (D2){{WALL[i][0], WALL[i][1]}});
    return s;
}
/// How many edges the skin is folded back on itself at.
static size_t folds_of(Mem *m, const Mesh *of) {
    const Mesh t = mesh_triangulate(m, of);
    const EdgeMap e = edges_of(m, &t, 2);
    V3s n = {0};
    for (size_t f = 0; f < faces_of(&t); f++) { const uint32_t *c = &t.corners.p[f * 3]; const V3 a = AT(t.at, c[0]); PUSH(m, n, unit(cross(sub(AT(t.at, c[1]), a), sub(AT(t.at, c[2]), a)))); }
    size_t many = 0;
    for (size_t i = 0; i < e.ends.n; i++) { uint32_t two[2]; if (edge_twins(&e, i, two) && dot(AT(n, two[0]), AT(n, two[1])) < -.7f) many++; }
    return many;
}
static int brushes(void) {
    static const char *const NAME[] = {"build", "layer", "inflate", "crease", "pinch", "flat", "trim", "smooth", "polish", "move", "hook", "twist", "stamp"}, *const ON[] = {"ball", "box", "pot"};
    static const int A_FIELD = 0;
    int bad = 0;
    uint64_t all = 1;
    for (int which = 0; which < 3; which++) for (int is = SCULPT_BUILD; is <= SCULPT_STAMP; is++) for (int how = 0; how < 7; how++) for (int in = 0; in < 2; in++) {
        const bool raises = is <= SCULPT_CREASE || is == SCULPT_STAMP, places = is >= SCULPT_MOVE && is <= SCULPT_HOOK, everywhere = is == SCULPT_LAYER || is == SCULPT_INFLATE || is == SCULPT_SMOOTH || is == SCULPT_POLISH;
        if ((in && !raises) || (how == 5 && places) || (how == 6 && !everywhere)) continue;
        static const float BY[] = {.02f, .01f, .015f, -.015f, .5f, 1.f, .012f, 1.f, .5f, 0.f, 0.f, 40.f, .01f};
        Mem m;
        mem_open(&m);
        const Shape of = start_of(&m, which);
        const float y = which == 2 ? .2f : 0.f;
        Brush b = {.is = (SculptIs)is, .r = {.06f, .06f}, .by = in ? -BY[is] : BY[is], .times = 1};
        b.fall = is == SCULPT_LAYER || is == SCULPT_STAMP ? .8f : is == SCULPT_CREASE ? -1.f : 0.f;
        b.taper = raises ? .3f : 0.f;
        b.seed = 7;
        if (is == SCULPT_STAMP) b.relief = (const struct Field *)&A_FIELD;
        if (how == 4) { b.where = (const struct Field *)&A_FIELD; b.mark = "it"; }
        // A dab, a line, lines side by side, one that is mirrored, all with a mask, strewn, over all.
        const float aside = how == 3 && (places || is == SCULPT_TWIST) ? .1f : .02f;
        const V3 a = v3(aside, -.2f, y), c = v3(aside + .07f, -.2f, y + .07f), out = v3(aside + .01f, -.33f, y + .05f);
        if (places) { const V3 two[] = {a, out}; line_of(&m, &b, two, 2); if (is == SCULPT_HOOK) b.r[1] = .02f; }
        else if (how < 5) { const V3 two[] = {a, c}; line_of(&m, &b, two, how ? 2 : 1); }
        if (how == 2) { const V3 two[] = {places || is == SCULPT_TWIST ? v3(-.13f, -.19f, y) : v3(-.04f, -.21f, y), places ? v3(-.17f, -.27f, y + .05f) : is == SCULPT_TWIST ? v3(-.13f, -.19f, y + .09f) : v3(.03f, -.21f, y + .09f)}; line_of(&m, &b, two, 2); }
        if (how == 3) { b.mirror = true; b.mirror_way = v3(1.f, 0.f, 0.f); }
        if (how == 5) { b.n = 6; b.r[0] = b.r[1] = .04f; if (raises && is != SCULPT_CREASE) b.by *= .6f; }
        // Finer than this it is only slower.
        if (is == SCULPT_STAMP || is == SCULPT_POLISH) b.fine = .006f;
        Mesh was = {0}, one = {0}, six = {0};
        Why why = stroked(&m, &of, NULL, 0, 2, &was);
        if (!why) why = stroked(&m, &of, &b, 1, 1, &one);
        const bool twice = how == 2 || how == 5;
        if (!why && twice) why = stroked(&m, &of, &b, 1, 6, &six);
        const Report r = why ? (Report){0} : mesh_report(&one, 2), r0 = why ? r : mesh_report(&was, 2);
        const double grew = why ? 0. : r.volume / r0.volume - 1.;
        const uint64_t h = why ? 0 : meshed(1, &one);
        const char *wrong = why ? why : r.open ? "open" : r.crowded ? "crowded" : twice && h != meshed(1, &six) ? "not the same on six threads" : NULL;
        // With a mask of any numbers all may stay as it is.
        const bool up = raises && which < 2 && b.by > 0.f, down = which < 2 && ((raises && b.by < 0.f) || is == SCULPT_TRIM);
        if (!wrong && how != 4 && is != SCULPT_STAMP && up && !(grew > 1e-5)) wrong = "no larger";
        if (!wrong && how != 4 && is != SCULPT_STAMP && down && !(grew < -1e-5)) wrong = "no smaller";
        if (!wrong && how < 6 && which < 2 && !(fabs(grew) < .5)) wrong = "far too large or small";
        // A wall pushed in goes along on its other side: it is as thick as it was.
        if (!wrong && how < 4 && which == 2 && in && is <= SCULPT_CREASE && !(fabs(grew) < .05)) wrong = "not as thick as it was";
        const size_t folds = wrong ? 0 : folds_of(&m, &one);
        // A sharp crease's sides may meet, and flat dabs that lie across one another leave a few.
        if (!wrong && folds > (is == SCULPT_CREASE ? 4 : (size_t)r.tris / 4000)) { printf("%zu of %zu ", folds, (size_t)r.tris); wrong = "folded"; }
        if (!wrong && how == 6 && is >= SCULPT_SMOOTH && !(fabs(grew) < (which == 2 ? .35 : .15))) wrong = "far too large or small";
        if (!wrong && places && how != 4) {
            float near_ = 1e9f;
            for (size_t i = 0; i < one.at.n; i++) near_ = leastf(near_, len(sub(one.at.p[i], out)));
            if (is == SCULPT_HOOK && near_ > .02f) wrong = "did not get to its end";
        }
        if (wrong) { bad++; printf("WRONG %s on a %s, way %d%s: %s (grew %.4f, %zu open, %zu crowded)\n", NAME[is], ON[which], how, in ? ", inwards" : "", wrong, grew, (size_t)r.open, (size_t)r.crowded); }
        all = all * 31 + h;
        mem_close(&m);
    }
    printf("brushes: %d wrong, %016llx\n", bad, (unsigned long long)all);
    return bad != 0;
}
/// More faces round one point than are put in order one by one (solid/brushes.c, CROWD).
static int crowd(unsigned n) {
    Mem m;
    mem_open(&m);
    Shape cone = {.is = SHAPE_LATHE, .lathe = {.seg = n}};
    static const double LINE[][2] = {{0., 0.}, {.3, 0.}, {0., .3}};
    for (size_t i = 0; i < 3; i++) PUSH(&m, cone.lathe.prof, (D2){{LINE[i][0], LINE[i][1]}});
    Brush b = {.is = SCULPT_BUILD, .r = {.06f, .06f}, .by = .01f, .times = 1};
    const V3 two[] = {v3(0.f, 0.f, .3f), v3(.03f, 0.f, .27f)};
    line_of(&m, &b, two, 2);
    Mesh was = {0}, one = {0}, six = {0};
    Why why = stroked(&m, &cone, NULL, 0, 2, &was);
    if (!why) why = stroked(&m, &cone, &b, 1, 1, &one);
    if (!why) why = stroked(&m, &cone, &b, 1, 6, &six);
    const Report r = why ? (Report){0} : mesh_report(&one, 2), r0 = why ? r : mesh_report(&was, 2);
    const char *wrong = why ? why : r.open ? "open" : r.crowded ? "crowded" : meshed(1, &one) != meshed(1, &six) ? "not the same on six threads" : !(r.volume > r0.volume) ? "no larger" : NULL;
    printf("crowd: %u sides, %zu triangles, %s\n", n, (size_t)r.tris, wrong ? wrong : "ok");
    mem_close(&m);
    return wrong != NULL;
}
static int halved(void) {
    Mem m;
    mem_open(&m);
    // A tent with a wall that is there twice, as a model from outside had it: this went on until no memory was left.
    static const V3 AT_[] = {{{0.f, 0.f, 0.f}}, {{1.f, 0.f, 0.f}}, {{1.f, -1.f, .2f}}, {{0.f, -1.f, 0.f}}, {{.5f, -.5f, .6f}}};
    static const Tri OF[] = {{{0, 1, 4}}, {{1, 2, 4}}, {{2, 3, 4}}, {{0, 1, 4}}, {{2, 3, 0}}};
    int bad = 0;
    for (int turned = 0; turned < 2; turned++) {
        Net n = {0};
        for (size_t i = 0; i < 5; i++) { PUSH(&m, n.p, AT_[i]); }
        for (size_t i = 0; i < 5; i++) {
            Tri t = OF[i];
            if (turned) { const uint32_t x = t.v[1]; t.v[1] = t.v[2]; t.v[2] = x; }
            PUSH(&m, n.tris, t);
        }
        net_split(&m, &n, .095f, 2);
        float most_ = 0.f;
        for (size_t f = 0; f < n.tris.n; f++) for (int k = 0; k < 3; k++) most_ = mostf(most_, len(sub(AT(n.p, n.tris.p[f].v[k]), AT(n.p, n.tris.p[f].v[(k + 1) % 3]))));
        if (n.tris.n > 20000 || !(most_ <= .0951f)) bad = 1;
        printf("halved: %zu faces, the longest edge %.4f\n", n.tris.n, (double)most_);
    }
    // Two thousand walls: as fine as asked while that is few, and then no finer than some millions.
    Net walls = {0};
    for (uint32_t i = 0; i < 2000; i++) {
        const float z = (float)i * .01f;
        const V3 c[3] = {v3(0.f, 0.f, z), v3(30.f, 0.f, z), v3(0.f, 30.f, z)};
        for (int k = 0; k < 3; k++) PUSH(&m, walls.p, c[k]);
        const Tri t = {{i * 3, i * 3 + 1, i * 3 + 2}};
        PUSH(&m, walls.tris, t);
    }
    const float same = net_split_fits(&walls, 2.f), longer = net_split_fits(&walls, .1f);
    const double come = 2000. * 450. / (.4331 * (double)longer * (double)longer);
    if (same != 2.f || !(longer > .1f) || !(come < 2.1e6 && come > 1e6)) bad = 1;
    // A grid has so many places and no more, of a block, a plate and a needle: a plate had seventeen times as many, of a file of 4,655 bytes seven gigabytes.
    static const V3 WIDE[] = {{{1.f, 1.f, 1.f}}, {{1.f, 1.f, 0.f}}, {{1.f, 0.f, 0.f}}, {{1.f, 1e-4f, 1.f}}, {{1.f, 1e-3f, 1e-5f}}};
    for (size_t i = 0; i < sizeof WIDE / sizeof *WIDE; i++) for (float cell = .1f; cell > 1e-9f; cell *= .3f) {
        const float is = grid_cell_for(v3(0.f, 0.f, 0.f), WIDE[i], v3(0.f, 0.f, 0.f), cell);
        double places = 1., first = 1.;
        for (int k = 0; k < 3; k++) { places *= (double)(WIDE[i].c[k] / is) + 8.; first *= (double)(WIDE[i].c[k] / cell) + 8.; }
        if (!(places < 4.5e8) || is < cell || (first <= 1.1e8 && is != cell)) { printf("a grid of %.3g places for a cell of %g\n", places, (double)cell); bad = 1; }
    }
    printf("halved: asked for .1 it is %.3f, some %.0f faces, %s\n", (double)longer, come, bad ? "WRONG" : "ok");
    mem_close(&m);
    return bad;
}
/// Made up strokes, three to a body, on one thread and on several.
static uint64_t strokes_made(uint32_t seed, bool odd, unsigned threads, bool *well) {
    static const int A_FIELD = 0;
    Mem m;
    mem_open(&m);
    Luck g = {seed, odd, &m};
    const Shape of = start_of(&m, (int)(next(&g) % 3));
    typedef struct { Brush *p; size_t n, cap; } Brushes;
    Brushes all = {0};
    for (uint32_t k = 1 + next(&g) % 3; k; k--) {
        Brush b = {.is = (SculptIs)(next(&g) % (SCULPT_STAMP + 1)), .times = 1 + next(&g) % 2, .seed = next(&g)};
        #define SOME(a, b) (float)from(&g, a, b)
        b.r[0] = SOME(.02, .12);
        b.r[1] = next(&g) % 2 ? b.r[0] : SOME(.02, .1);
        const float most_ = isfinite(b.r[0]) ? b.r[0] : 1.f;
        b.by = b.is == SCULPT_TWIST ? SOME(-200., 200.) : b.is >= SCULPT_PINCH && b.is <= SCULPT_POLISH ? SOME(0., 1.) : SOME(-1.2, 1.2) * most_;
        const uint32_t f = next(&g) % 4;
        b.fall = f == 0 ? SOME(0., 1.) : f == 1 ? -1.f : f == 2 ? -2.f : 0.f;
        b.taper = SOME(0., .5);
        if (next(&g) % 4 == 0) b.every = SOME(.02, .1);
        b.turn = SOME(-180., 180.);
        if (next(&g) % 4 == 0) { b.has_way = true; for (int c = 0; c < 3; c++) b.way.c[c] = SOME(-1., 1.); }
        if (next(&g) % 4 == 0) { b.mirror = true; b.mirror_way = v3(1.f, 0.f, 0.f); }
        if (next(&g) % 4 == 0) b.where = (const struct Field *)&A_FIELD;
        if (next(&g) % 4 == 0) b.mark = "it";
        b.relief = (const struct Field *)&A_FIELD;
        b.fine = SOME(.01, .02);        // finer it is only slower
        if (!(b.fine > .01f)) b.fine = .012f;
        b.to = v3(0.f, 1.f, 0.f);
        const uint32_t kind = next(&g) % 6;
        if (kind == 0 && b.is != SCULPT_MOVE && b.is != SCULPT_HOOK) b.n = 1 + next(&g) % 20;
        else if (kind != 1 || b.is == SCULPT_MOVE || b.is == SCULPT_HOOK) for (uint32_t l = 1 + next(&g) % 4; l; l--) {
            V3 p = v3(0.f, 0.f, 0.f);
            for (uint32_t many = 2 + next(&g) % 3, i = 0; i < many; i++) {
                for (int c = 0; c < 3; c++) p.c[c] = i ? p.c[c] + SOME(-.08, .08) : SOME(-.2, .25);
                PUSH(&m, b.at, p);
                PUSH(&m, b.flat, next(&g) % 4 == 0);
            }
            PUSH(&m, b.ends, (uint32_t)b.at.n);
        }
        #undef SOME
        PUSH(&m, all, b);
    }
    Mesh out = {0};
    const Why why = stroked(&m, &of, all.p, all.n, threads, &out);
    const uint64_t h = why ? hashed(1, why, strlen(why)) : meshed(1, &out);
    *well = !why;
    if (!why && !odd) { const Report r = mesh_report(&out, 1); if (r.open || r.crowded) { printf("strokes %u: %zu open, %zu crowded\n", seed, (size_t)r.open, (size_t)r.crowded); *well = false; mem_close(&m); return 0; } }
    mem_close(&m);
    return h;
}
static int strokes(unsigned n) {
    unsigned well = 0;
    uint64_t all = 1;
    for (unsigned i = 0; i < n; i++) {
        const bool odd = i % 3 == 2;
        bool a, b;
        const uint64_t x = strokes_made(i * 2654435761u + 9, odd, 1, &a), y = strokes_made(i * 2654435761u + 9, odd, 4, &b);
        if (x != y) return printf("%u: not the same on four threads\n", i), 1;
        if (!x) return 1;
        if (!odd) all = all * 31 + x;
        well += a;
    }
    printf("%u strokes: %u made, %u refused, %016llx\n", n, well, n - well, (unsigned long long)all);
    return 0;
}
static Why thin_far(void *of, Mem *mem, const Mesh *m, size_t tris, Mesh *out) { (void)of; return solid_fewer_far(mem, m, tris, out); }
static double skin_of(const Mesh *t, const Ids *kind, uint32_t which) {
    double sum = 0.;
    for (size_t f = 0; f < faces_of(t); f++) { const Tri3 v = tri3_at(t, f); if (AT(*kind, f) == which) sum += (double)len(cross(sub(v.p[1], v.p[0]), sub(v.p[2], v.p[0]))) * .5; }
    return sum;
}
/// A ball full of spines, each of four triangles: sparser versions keep both, where thinning alone took all of the one; and what is not there any more is found.
static bool kept_kinds(unsigned threads) {
    enum { N = 80, M = 40, SPINES = 1500, AIM = 1200 };
    Mem m;
    mem_open(&m);
    V3s at = {0};
    Tris tris = {0};
    Ids kind = {0};
    for (int j = 0; j <= M; j++) for (int i = 0; i < (j % M ? N : 1); i++) {
        const float a = (float)i * 6.2831853f / (float)N, b = (float)j * 3.1415927f / (float)M;
        PUSH(&m, at, v3(.5f * sinf(b) * cosf(a), .5f * sinf(b) * sinf(a), .5f * cosf(b)));
    }
    for (uint32_t j = 0; j < M; j++) for (uint32_t i = 0; i < N; i++) {
        const uint32_t k = (i + 1) % N, up = j ? 1 + (j - 1) * N : 0, low = 1 + j * N;
        if (j < M - 1) { PUSH(&m, tris, ((Tri){{j ? up + i : 0, low + i, low + k}})); PUSH(&m, kind, 0); }
        if (j) { PUSH(&m, tris, ((Tri){{up + i, j < M - 1 ? low + k : low, up + k}})); PUSH(&m, kind, 0); }
    }
    for (uint32_t i = 0; i < SPINES; i++) {
        const float z = 1.f - 2.f * ((float)i + .5f) / (float)SPINES, r = sqrtf(1.f - z * z), a = (float)i * 2.3999632f;
        const V3 way = v3(r * cosf(a), r * sinf(a), z), x = unit(cross(way, v3(.3f, .5f, .81f))), y = cross(way, x);
        const uint32_t from = (uint32_t)at.n;
        for (int k = 0; k < 3; k++) PUSH(&m, at, add(mul(way, .5f), add(mul(x, .004f * cosf((float)k * 2.0943951f)), mul(y, .004f * sinf((float)k * 2.0943951f)))));
        PUSH(&m, at, mul(way, .66f));
        static const uint32_t C[4][3] = {{0, 1, 3}, {1, 2, 3}, {2, 0, 3}, {2, 1, 0}};
        for (int k = 0; k < 4; k++) { PUSH(&m, tris, ((Tri){{from + C[k][0], from + C[k][1], from + C[k][2]}})); PUSH(&m, kind, 1); }
    }
    Mesh whole = mesh_of_tris(&m, at, tris), low[2];
    set_u32(&m, &whole, "kind", BY_FACE, kind);
    bool fair = false;
    const char *why = solid_fewer_far(&m, &whole, AIM, &low[0]);
    if (!why) why = solid_sparser(&m, &whole, AIM, thin_far, NULL, kind, &fair, &low[1]);
    if (why) { printf("kinds: %s  WRONG\n", why); mem_close(&m); return false; }
    double share[2][2];
    size_t told[2] = {0, 0};
    for (int q = 0; q < 2; q++) {
        const Layer *l = mesh_layer(&low[q], "kind");
        for (uint32_t k = 0; k < 2; k++) share[q][k] = l ? skin_of(&low[q], &l->data.u32, k) / skin_of(&whole, &kind, k) : 0.;
        const SolidGones gone = solid_gone(&m, &whole, &low[q], kind, threads);
        for (size_t k = 0; k < gone.n; k++) told[q] += gone.p[k].share > .5;
    }
    // What nobody gave a number for is mended where a kind was lost, and is the very same where none was.
    Mesh cured = low[0], left = low[1];
    const bool whole_ = solid_sound(&m, &whole, AIM, faces_of(&whole), thin_far, NULL, kind, threads, &cured) && solid_sound(&m, &whole, AIM, faces_of(&whole), thin_far, NULL, kind, threads, &left);
    const SolidGones still = solid_gone(&m, &whole, &cured, kind, threads);
    bool sound = whole_ && left.corners.p == low[1].corners.p && cured.corners.p != low[0].corners.p;
    for (size_t k = 0; k < still.n; k++) sound &= still.p[k].share < SOLID_LOST;
    if (!sound) printf("kinds: a version that lost one is not mended, or a sound one is made anew  WRONG\n");
    // Of a wall of planks every third is gone, then nearly all of one half: only the second has places with next to nothing.
    Tris some[3] = {{0}, {0}, {0}};
    V3s wall = {0};
    for (uint32_t i = 0; i < 60; i++) for (uint32_t j = 0; j < 20; j++) {
        const uint32_t from = (uint32_t)wall.n;
        const float x = (float)i * .05f, z = (float)j * .15f;
        PUSH(&m, wall, v3(x, 0.f, z)); PUSH(&m, wall, v3(x + .04f, 0.f, z)); PUSH(&m, wall, v3(x + .04f, 0.f, z + .15f)); PUSH(&m, wall, v3(x, 0.f, z + .15f));
        for (int q = 0; q < 3; q++) {
            if ((q == 1 && i % 3 == 1) || (q == 2 && i > 30 && i % 5)) continue;
            PUSH(&m, some[q], ((Tri){{from, from + 1, from + 2}})); PUSH(&m, some[q], ((Tri){{from, from + 2, from + 3}}));
        }
    }
    const Mesh full = mesh_of_tris(&m, wall, some[0]), half = mesh_of_tris(&m, wall, some[1]), few = mesh_of_tris(&m, wall, some[2]);
    V3 where = v3(0.f, 0.f, 0.f);
    const double bare[3] = {solid_bare(&full, &full, &where), solid_bare(&full, &half, &where), solid_bare(&full, &few, &where)};
    const bool good = sound && fair && share[1][0] > .8 && share[1][1] > .15 && share[0][1] < .02 && told[0] == 1 && !told[1] && faces_of(&low[1]) < AIM * 5 / 4
        && bare[0] == 0. && bare[1] < .1 && bare[2] > .4 && bare[2] < .6 && where.c[0] > 1.5f;
    printf("a ball with %d spines made %d triangles: thinned alone it keeps %.2f of the ball and %.2f of the spines (%zu told gone), by kinds %.2f and %.2f (%zu) in %zu; planks gone at %.2f, %.2f, %.2f of the wall%s\n", SPINES, AIM,
        share[0][0], share[0][1], told[0], share[1][0], share[1][1], told[1], faces_of(&low[1]), bare[0], bare[1], bare[2], good ? "" : "  WRONG");
    mem_close(&m);
    return good;
}
int main(int n, char **arg) {
    if (n > 2 && !strcmp(arg[1], "worn")) return worn((unsigned)atoi(arg[2]));
    if (n > 2 && !strcmp(arg[1], "spare")) return spare((unsigned)atoi(arg[2]) > 1 ? 8 : 4);
    if (n > 2 && !strcmp(arg[1], "brushes")) return brushes();
    if (n > 2 && !strcmp(arg[1], "crowd")) return crowd((unsigned)atoi(arg[2]));
    if (n > 2 && !strcmp(arg[1], "halved")) return halved();
    if (n > 2 && !strcmp(arg[1], "strokes")) return strokes((unsigned)atoi(arg[2]));
    if (n > 2 && !strcmp(arg[1], "pinch")) return pinch();
    if (n > 2 && !strcmp(arg[1], "folded")) return folded();
    if (n > 2 && !strcmp(arg[1], "finer")) return finer();
    if (n > 2 && !strcmp(arg[1], "dense")) return dense();
    if (n > 2 && !strcmp(arg[1], "sharp")) return sharp();
    if (n > 2 && !strcmp(arg[1], "far")) return !far_off(2);
    if (n > 2 && !strcmp(arg[1], "kinds")) return !kept_kinds((unsigned)atoi(arg[2]));
    if (n > 2 && !strcmp(arg[1], "made")) return several(0, (unsigned)atoi(arg[2]), false);
    if (n > 2 && !strcmp(arg[1], "fuzz")) return several(n > 3 ? (unsigned)atoi(arg[3]) : 0, (unsigned)atoi(arg[2]), true);
    if (n > 2 && !strcmp(arg[1], "race")) return race((unsigned)atoi(arg[2]));
    return 2;
}

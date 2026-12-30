// The C by itself, with no Rust round it, for the tools that find memory errors and threads that clash (check.sh).
//   test made <n>     n made up shapes, bodies cut and joined, hulls and what broke, on one thread and on several: the same to the last
//                     bit; it prints a number of what came out, which has to be the same for every compiler
//   test fuzz <n>     the same with numbers that are none, endless, nothing or huge: made or refused with a reason, and no memory
//                     touched that is not its own
//   test finer 1      a ball thinned with a mark on a part of it: that part has about four times the triangles for its size
//   test pinch 1      a thin wavy sheet thinned: its two sides come to share no edge, and its picture goes with it
//   test dense 1      a bevelled board split fine: no edge is too long, none is open, and its thin bevels are not split as often as its length
//   test sharp 1      a moulding with square steps and a knife's edge thinned: every sharp line stays where it was; a body whose sides lie on
//                     each other along an edge comes down to its number too
//   test far 1        a sculpted ball whose picture is of many small pieces: a smaller version comes to its number
//   test folded 1     an outline with a side shorter than its bevel takes off (two round corners that all but meet) is shut and cuts
//   test race <n>     n threads that each make shapes, and work bodies of one shop, at once
// run: made 300
// run: fuzz 450
// run: finer 1
// run: pinch 1
// run: dense 1
// run: sharp 1
// run: far 1
// run: kinds 2
// run: hatch 2
// run: folded 1
// threads: race 4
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

static int several(unsigned n, bool odd) {
    uint64_t all = 1;
    unsigned well = 0;
    for (unsigned i = 0; i < n; i++) {
        bool a, b;
        uint32_t s = i * 2654435761u + (odd ? 5 : 1);
        uint64_t x = made(s, odd, 1, &a);
        if (!odd || i % 8 == 0) { uint64_t y = made(s, odd, 6, &b); if (x != y) return printf("%u: not the same on six threads\n", i), 1; }
        all = all * 31 + x;
        well += a;
    }
    // Of numbers that are none a processor's answers are its own affair: only that it goes well is told.
    printf("%u shapes: %u made, %u refused, %016llx\n", n, well, n - well, odd ? 0ull : (unsigned long long)all);
    return 0;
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
    const Mesh thin = net_thin(&m, &ball, 2000, true, 2);
    double area[2] = {0., 0.}, many[2] = {0., 0.};
    for (size_t t = 0; t < faces_of(&thin); t++) {
        const Tri v = tri_at(&thin, t);
        const int side = (AT(thin.at, v.v[0]).c[2] + AT(thin.at, v.v[1]).c[2] + AT(thin.at, v.v[2]).c[2]) / 3.f > .7071f;
        area[side] += (double)len(face_way(&thin, t)) / 2.;
        many[side] += 1.;
    }
    const double by = many[1] / area[1] / (many[0] / area[0]);
    const Report r = mesh_report(&thin, 2);
    const size_t all = faces_of(&thin);
    printf("%zu triangles, %.1f times as many where it is fine\n", all, by);
    mem_close(&m);
    return all < 1800 || all > 2100 || by < 3. || by > 7. || r.open || r.crowded;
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
    Mesh ball = mesh_of_tris(&m, at, tris), low[2];
    Floats mark = {0};
    for (size_t i = 0; i < at.n; i++) PUSH(&m, mark, at.p[i].c[2] > 0.f ? 1.f : 0.f);
    set_f32(&m, &ball, "mark:edge", BY_POINT, mark);
    set_v2(&m, &ball, "uv", BY_CORNER, uv);
    const char *why = solid_fewer(&m, &ball, AIM, 0.f, &low[0]);
    if (!why) why = solid_fewer_far(&m, &ball, AIM, &low[1]);
    const Report r = why ? (Report){0} : mesh_report(&low[1], threads);
    const bool good = !why && faces_of(&low[0]) > AIM * 5 / 4 && faces_of(&low[1]) <= AIM * 5 / 4 && r.volume > .9 * 4.18879 * .008;
    printf("a ball in many pieces, asked for %d: %zu, and as a smaller version %zu%s\n", AIM, why ? 0 : faces_of(&low[0]), why ? 0 : faces_of(&low[1]), good ? "" : "  WRONG");
    mem_close(&m);
    return good;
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
    const bool good = fair && share[1][0] > .8 && share[1][1] > .15 && share[0][1] < .02 && told[0] == 1 && !told[1] && faces_of(&low[1]) < AIM * 5 / 4
        && bare[0] == 0. && bare[1] < .1 && bare[2] > .4 && bare[2] < .6 && where.c[0] > 1.5f;
    printf("a ball with %d spines made %d triangles: thinned alone it keeps %.2f of the ball and %.2f of the spines (%zu told gone), by kinds %.2f and %.2f (%zu) in %zu; planks gone at %.2f, %.2f, %.2f of the wall%s\n", SPINES, AIM,
        share[0][0], share[0][1], told[0], share[1][0], share[1][1], told[1], faces_of(&low[1]), bare[0], bare[1], bare[2], good ? "" : "  WRONG");
    mem_close(&m);
    return good;
}
/// A ring round `at`, `wide_` from its middle to the middle of its band and `thick` either way; with `square`, a plate with a round hole instead.
static void ring_of(Mem *m, V3 at, float wide_, float thick, bool square, V3s *pts, Tris *tris) {
    enum { N = 48, R = 8 };
    const uint32_t from = (uint32_t)pts->n, r = square ? 4 : R;
    for (uint32_t i = 0; i < N; i++) {
        const float a = (float)i * 6.2831853f / (float)N, c = cosf(a), s = sinf(a), out = square ? wide_ * 3.f / mostf(fabsf(c), fabsf(s)) : 0.f;
        for (uint32_t k = 0; k < r; k++) {
            const float b = (float)k * 6.2831853f / (float)r, w = square ? (k == 0 || k == 3 ? out : wide_) : wide_ + cosf(b) * thick, z = square ? (k < 2 ? thick : -thick) : sinf(b) * thick;
            PUSH(m, *pts, add(at, v3(w * c, w * s, z)));
        }
    }
    for (uint32_t i = 0; i < N; i++) for (uint32_t k = 0; k < r; k++) {
        const uint32_t j = (i + 1) % N, l = (k + 1) % r, p[4] = {from + i * r + k, from + j * r + k, from + j * r + l, from + i * r + l};
        PUSH(m, *tris, (Tri){{p[0], p[1], p[2]}});
        PUSH(m, *tris, (Tri){{p[0], p[2], p[3]}});
    }
}
static bool stopped(const Mesh *all, size_t n, V3 p) {
    for (size_t i = 0; i < n; i++) {
        bool in = true;
        for (size_t f = 0; in && f < faces_of(&all[i]); f++) {
            const V3 a = AT(all[i].at, AT(all[i].corners, f * 3)), b = AT(all[i].at, AT(all[i].corners, f * 3 + 1)), c = AT(all[i].at, AT(all[i].corners, f * 3 + 2));
            in = dot(sub(p, a), cross(sub(b, a), sub(c, a))) <= 0.f;
        }
        if (in) return true;
    }
    return false;
}
/// What is hollow stays open and what is there stops one: rings, which had no hull at all, a plate with a round hatch, which was shut, and a chain of many links.
static bool hatch(unsigned threads) {
    Mem m;
    mem_open(&m);
    const char *why = NULL;
    size_t told[3] = {0};
    for (int what = 0; what < 3 && !why; what++) {
        const size_t many = what == 0 ? 4 : what == 1 ? 1 : 40;
        V3s pts = {0};
        Tris tris = {0};
        for (size_t i = 0; i < many; i++) ring_of(&m, v3((float)i * 1.1f, 0.f, .2f), .4f, .05f, what == 1, &pts, &tris);
        Mesh made = mesh_of_tris(&m, pts, tris);
        Data part = {.kind = OF_U32};
        SIZED(&m, part.u32, tris.n);
        for (size_t i = 0; i < tris.n; i++) part.u32.p[i] = (uint32_t)(i / (tris.n / many));
        if (!mesh_set(&m, &made, "part", BY_FACE, &part)) why = "no part for each triangle";
        size_t n = 0, one = 0;
        const Mesh *all = hull_pieces(&m, &made, threads, &n), *again = hull_pieces(&m, &made, 1, &one);
        told[what] = n;
        if (n != one) why = "not the same on one thread";
        for (size_t i = 0; i < n && !why; i++) if (all[i].at.n != again[i].at.n || memcmp(all[i].at.p, again[i].at.p, all[i].at.n * sizeof(V3))) why = "not the same on one thread";
        if (!n || n > (what < 2 ? 48 : 320)) why = "no hull, or more than an engine wants";
        for (size_t i = 0; i < many && !why; i++) {
            const V3 middle = v3((float)i * 1.1f, 0.f, .2f);
            if (stopped(all, n, middle)) why = "the opening is shut";
            size_t held = 0;
            for (int k = 0; k < 40; k++) { const float a = (float)k * .15707963f + .01f, r = what == 1 ? .8f : .4f; held += stopped(all, n, add(middle, v3(r * cosf(a), r * sinf(a), 0.f))); }
            if (held < 38 && !why) why = "one falls through what is there";
        }
    }
    // A thin plate's hull is all of it, not a wedge between corners of its two sides.
    V3s slab = {0};
    for (int i = 0; i < 60; i++) for (int s = 0; s < 2; s++) if (i % 20 || (i / 20 + s) % 2) PUSH(&m, slab, v3((float)(i % 20) * .15f, (float)(i / 20) * 1.4f, (float)s * .1f));
    Hull h;
    if (!why && (!hull_game(&m, slab, &h) || hull_room(&h) < .8 * 2.85 * 2.8 * .1)) why = "a plate's hull is a wedge of it";
    printf("four rings %zu hulls, a plate with a hatch %zu, a chain of 40 %zu: open where they are and whole%s%s\n", told[0], told[1], told[2], why ? ": WRONG, " : "", why ? why : "");
    mem_close(&m);
    return !why;
}

int main(int n, char **arg) {
    if (n > 2 && !strcmp(arg[1], "pinch")) return pinch();
    if (n > 2 && !strcmp(arg[1], "folded")) return folded();
    if (n > 2 && !strcmp(arg[1], "finer")) return finer();
    if (n > 2 && !strcmp(arg[1], "dense")) return dense();
    if (n > 2 && !strcmp(arg[1], "sharp")) return sharp();
    if (n > 2 && !strcmp(arg[1], "far")) return !far_off(2);
    if (n > 2 && !strcmp(arg[1], "hatch")) return !hatch((unsigned)atoi(arg[2]));
    if (n > 2 && !strcmp(arg[1], "kinds")) return !kept_kinds((unsigned)atoi(arg[2]));
    if (n > 2 && !strcmp(arg[1], "made")) return several((unsigned)atoi(arg[2]), false);
    if (n > 2 && !strcmp(arg[1], "fuzz")) return several((unsigned)atoi(arg[2]), true);
    if (n > 2 && !strcmp(arg[1], "race")) return race((unsigned)atoi(arg[2]));
    return 2;
}

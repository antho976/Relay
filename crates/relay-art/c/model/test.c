// The models by themselves, with no Rust round them, for the tools that find memory errors and threads that clash (check.sh).
//   test steps <n> [from]  n steps of numbers that make sense, on small bodies, each finished with tangents; one thread and four the same;
//                     `from`: those before it are left to another run
//   test spoilt <n>   n steps of numbers that make none: refused, or made
//   test files <n>    n .glb, .stl, fonts and texts with a byte or some wrong
//   test odd          .glb files made elsewhere, one for each odd thing they say (probe/odd.h)
//   test room <n>     a hilly sheet of n by n is finished in no more memory than its triangles want
//   test race <n>     n threads at once, each finishing assets with one memory of what is shut in
//   test npz 1        numpy's arrays read: of two kinds of numbers, packed and not, the same body with and without colours
// run: npz 1
// run: steps 150
// run: steps 260 150
// run: spoilt 400
// run: files 400
// run: odd
// run: room 240
// threads: steps 42
// threads: race 4
#include <stdio.h>
#include <stdlib.h>
#include "model/model.h"
#include "model/npz.h"
#include "probe/odd.h"

static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
/// Throws that change nothing, each place in this file its own: several may stand in one list, whose things C makes in any order.
/// `next` goes on to other ones.
static uint32_t throw_(const uint32_t *s, int place_) { uint32_t x = (*s ^ (uint32_t)place_ * 2654435761u) * 1664525u; x = (x ^ x >> 15) * 2246822519u; return (x ^ x >> 13) >> 8; }
static double real_(uint32_t x, double a, double b) { return a + (b - a) * ((double)x / 16777216.); }
#define THROW(s) throw_(s, __COUNTER__)
#define real(s, a, b) real_(THROW(s), a, b)
#define one(s, n) (THROW(s) % (n) == 0)
static uint64_t more(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 0x100000001B3u; return h ^ h >> 29; }
static uint64_t sum_mesh(uint64_t h, const Mesh *m) {
    const char *wrong = mesh_wrong(m);
    if (wrong) give_up(wrong);
    for (size_t i = 0; i < m->at.n; i++) for (int k = 0; k < 3; k++) { float x = AT(m->at, i).c[k]; if (x != x) x = 0.f; h = more(h, &x, 4); }
    h = more(more(h, m->from.p, m->from.n * 4), m->corners.p, m->corners.n * 4);
    for (size_t i = 0; i < m->layers.n; i++) h = more(h, AT(m->layers, i).name, strlen(AT(m->layers, i).name));
    return h;
}

// ---- outlines, as if nothing of them crossed
static Flats clean(void *of, Mem *mem, Flats a) { (void)of; Flats o = {0}; for (size_t i = 0; i < a.n; i++) if (AT(a, i).n > 2) PUSH(mem, o, AT(a, i)); return o; }
static Flats grown(void *of, Mem *mem, Flats a, double by, bool r, double miter) {
    (void)of; (void)r; (void)miter;
    Flats o = {0};
    for (size_t i = 0; i < a.n; i++) { D2s l = {0}; for (size_t k = 0; k < AT(a, i).n; k++) { D2 p = AT(AT(a, i), k); double d = hypot(p.c[0], p.c[1]), f = d > 0. ? 1. + by / d : 1.; PUSH(mem, l, ((D2){{p.c[0] * f, p.c[1] * f}})); } PUSH(mem, o, l); }
    return o;
}
static Flats plain(void *of, Mem *mem, Flats a, double near) { (void)near; return clean(of, mem, a); }
static Flats less(void *of, Mem *mem, Flats a, Flats b) { Flats o = clean(of, mem, a); for (size_t i = 0; i < b.n; i++) if (i % 2) PUSH(mem, o, AT(b, i)); return o; }
static Regions apart(void *of, Mem *mem, Flats a) { (void)of; Regions o = {0}; for (size_t i = 0; i < a.n; i++) { Flats one_ = {0}; PUSH(mem, one_, AT(a, i)); PUSH(mem, o, one_); } return o; }
static Why slices(void *of, Mem *mem, const Mesh *m, const double *at, size_t n, Flats *out) {
    (void)of; (void)at;
    Box3 b;
    for (size_t i = 0; i < n; i++) {
        out[i] = (Flats){0};
        if (!mesh_box(m, &b)) continue;
        D2s l = {0};
        for (int k = 0; k < 4; k++) PUSH(mem, l, ((D2){{(double)(k == 1 || k == 2 ? b.hi : b.lo).c[0], (double)(k > 1 ? b.hi : b.lo).c[1]}}));
        PUSH(mem, out[i], l);
    }
    return NULL;
}
static const Flatwork FLAT = {NULL, clean, grown, plain, less, apart, slices};
static Why other(void *of, Mem *mem, const Op *op, const Makers *by, Mesh *out) { (void)of; (void)mem; (void)op; (void)by; (void)out; return "nobody makes that here"; }
static const ModelNeeds NEEDS = {&FLAT, NULL, other};
static Why make(void *of, Mem *mem, const Shape *s, const Makers *by, Mesh *out) { (void)of; return s->is == SHAPE_MODEL ? model_work(mem, s->other, &NEEDS, by, out) : "not here"; }
static bool fine(void *of, const Shape *s) { (void)of; return s->is == SHAPE_MODEL && model_is_fine(s); }
static uint32_t usual(void *of, const Shape *s) { (void)of; return s->is == SHAPE_MODEL ? model_usual(s) : 0; }
static const Mesh *no_file(void *of, const char *path, const char *const **mats, size_t *n) { (void)of; (void)path; (void)mats; *n = 0; return NULL; }
static bool on(void *of) { (void)of; return true; }
static Makers makers(unsigned threads) { return (Makers){.threads = threads, .go_on = on, .make = make, .fine = fine, .usual = usual, .file = no_file}; }

// ---- shapes and steps of any numbers
static bool wild;
/// A number, or, where it is `wild`, now and then one that is none.
static double num_(const uint32_t *s, int k, double a, double b) {
    uint32_t odd = throw_(s, k + 5000), x = throw_(s, k);
    static const double ODD[] = {0., -0., -1., 1e-300, 1e30, -1e30, 1e300, NAN, INFINITY, -INFINITY, 1e-7, 65536.};
    return wild && odd % 7 == 0 ? ODD[x % 12] : real_(x, a, b);
}
#define num(s, a, b) num_(s, __COUNTER__, a, b)
static uint32_t many_(const uint32_t *s, int k, uint32_t a, uint32_t b) { uint32_t x = throw_(s, k); return wild && throw_(s, k + 5000) % 9 == 0 ? x % 3 : a + x % (b - a); }
#define many(s, a, b) many_(s, __COUNTER__, a, b)
static D3 spot_(const uint32_t *s, int k, double r) { return (D3){{num_(s, k + 6000, -r, r), num_(s, k + 7000, -r, r), num_(s, k + 8000, -r, r)}}; }
#define spot(s, r) spot_(s, __COUNTER__, r)
static D3s path(Mem *mem, uint32_t *s) {
    D3s p = {0};
    D3 at = {{0., 0., 0.}};
    for (uint32_t i = 0, n = many(s, 2, 9); i < n; i++) { next(s); PUSH(mem, p, at); D3 by = spot(s, 0.3); for (int k = 0; k < 3; k++) at.c[k] += by.c[k]; at.c[0] += 0.3; }
    return p;
}
static const Shape *body(Mem *mem, uint32_t *s) {
    next(s);
    LIST(Shape, Room_);
    Room_ r = {0};
    Shape o = {.is = SHAPE_BOX, .box = {{{num(s, 0.1, 1.), num(s, 0.1, 1.), num(s, 0.1, 1.)}}, one(s, 2) ? num(s, 0.005, 0.04) : 0., many(s, 1, 4)}};
    if (one(s, 3)) {
        o = (Shape){.is = SHAPE_LATHE, .lathe = {.seg = many(s, 5, 24)}};
        double z = 0.;
        for (uint32_t i = 0, n = 2 + THROW(s) % 4; i < n; i++) { next(s); PUSH(mem, o.lathe.prof, ((D2){{i && i + 1 < n ? num(s, 0.1, 0.5) : 0., z}})); z += num(s, 0.05, 0.4); }
    }
    PUSH(mem, r, o);
    return &AT(r, 0);
}
static Xf placed(uint32_t *s) { next(s); double a = num(s, 0., 6.); return (Xf){{{cos(a), -sin(a), 0., num(s, -1., 1.)}, {sin(a), cos(a), 0., num(s, -1., 1.)}, {0., 0., num(s, 0.5, 1.5), num(s, -1., 1.)}}}; }
static FaceSide side(const uint32_t *s) { FaceSide f; (void)place_side(PLACE_SIDES[THROW(s) % 12], &f); return f; }
static In in(const uint32_t *s) { return (In){one(s, 4), spot(s, 1.), spot(s, 1.)}; }
static Maybe maybe_(const uint32_t *s, int k, double a, double b) { return (Maybe){throw_(s, k + 9000) % 2 == 0, num_(s, k, a, b)}; }
#define maybe(s, a, b) maybe_(s, __COUNTER__, a, b)
static Op step(Mem *mem, uint32_t *s, OpIs is) {
    Op o = {.is = is};
    o.of = body(mem, s);
    o.on = body(mem, s);
    for (uint32_t k = 1 + THROW(s) % 2; k; k--) { const Shape *one_ = body(mem, s); PUSH(mem, o.many, *one_); }
    next(s);
    D3s way = path(mem, s);
    switch (is) {
        case OP_COPIES: for (uint32_t k = many(s, 1, 9); k; k--) { Xf at = placed(s); PUSH(mem, o.copies, ((Put){THROW(s) % (uint32_t)o.many.n, at})); }; break;
        case OP_SCATTER: o.scatter = (Scatter){maybe(s, 1., 60.), maybe(s, 0.02, 0.2), one(s, 2), many(s, 1, 40), NULL, THROW(s), num(s, 0., 1.), num(s, 0., 360.), num(s, 0., 30.), {num(s, 0.02, 0.1), num(s, 0.05, 0.2)}, num(s, 0., 0.02), {0., num(s, 20., 180.)}, one(s, 2)}; break;
        case OP_STUDS: o.studs = (Studs){side(s), num(s, 0.08, 0.4), num(s, 0., 0.06), one(s, 2), one(s, 2), in(s)}; break;
        case OP_SWEEP: {
            o.sweep = (Sweep){.path = way, .closed = one(s, 4), .cap = {one(s, 2), one(s, 2)}, .has_up = one(s, 3), .up = spot(s, 1.)};
            size_t n = one(s, 3) ? o.sweep.path.n : 1;
            for (size_t i = 0; i < n; i++, next(s)) PUSH(mem, o.sweep.sections, curve_section(mem, CURVE_SECTIONS[4], num(s, 0.02, 0.1), num(s, 0.02, 0.1), 8));
            if (one(s, 2)) PUSH(mem, o.sweep.scale, ((D2){{num(s, 0.5, 2.), num(s, 0.5, 2.)}}));
            if (one(s, 2)) for (size_t i = 0; i < o.sweep.path.n; i++, next(s)) PUSH(mem, o.sweep.twist, num(s, -90., 90.));
            break;
        }
        case OP_ROPE: o.rope = (Rope){way, num(s, 0.01, 0.05), many(s, 2, 5), (RopeHow)(THROW(s) % 3), num(s, 0.1, 0.4), one(s, 4), many(s, 4, 8), one(s, 2)}; break;
        case OP_CHAIN: o.chain = (Chain){way, num(s, 0.005, 0.02), {num(s, 0.06, 0.15), num(s, 0.04, 0.08)}, (LinkHow)(THROW(s) % 4), num(s, 0., 90.), one(s, 4), many(s, 4, 9)}; break;
        case OP_THREAD: o.thread = (Thread){num(s, 0.02, 0.1), num(s, 0.05, 0.2), num(s, 0.01, 0.04), num(s, 0.002, 0.01), many(s, 6, 24), one(s, 3)}; break;
        case OP_LATTICE: for (int k = 0; k < 3; k++) { next(s); o.lattice.n[k] = many(s, 2, 4); } for (uint32_t i = 0; i < o.lattice.n[0] * o.lattice.n[1] * o.lattice.n[2]; i++) { next(s); D3 p = spot(s, 0.1); PUSH(mem, o.lattice.push, ((V3){{(float)p.c[0], (float)p.c[1], (float)p.c[2]}})); } break;
        case OP_FOLLOW: o.follow = (Follow){way, THROW(s) % 3, one(s, 4), one(s, 3), one(s, 2), spot(s, 1.)}; break;
        case OP_WRAP: o.wrap = (Wrap){one(s, 2), {{0.f, 0.f, -1.f}}, num(s, 0., 0.05)}; break;
        case OP_PANEL: o.panel = (SetIn){side(s), num(s, 0.01, 0.1), num(s, -0.05, 0.05), num(s, 0., 0.01), in(s)}; break;
        case OP_GROOVES: o.grooves = (Grooves){.axis = THROW(s) % 3, .every = maybe(s, 0.05, 0.3), .w = num(s, 0.005, 0.03), .deep = num(s, 0.005, 0.03)}; PUSH(mem, o.grooves.at, num(s, -0.3, 0.3)); break;
        case OP_GREEBLE: o.greeble = (Greeble){side(s), num(s, 0.06, 0.2), num(s, 0.01, 0.05), num(s, 0., 0.05), num(s, 0.3, 1.), THROW(s), in(s)}; break;
        case OP_FUSE: o.fuse = (Fuse){num(s, 0.01, 0.1), num(s, 0., 0.02), {true, num(s, 0.04, 0.1)}, one(s, 2), many(s, 100, 900)}; break;
        case OP_HALVES: o.halves.axis = THROW(s) % 3; o.halves.above = one(s, 2); break;
        case OP_REMESH: o.remesh.edge = num(s, 0.05, 0.3); o.remesh.sharp = num(s, 10., 90.); break;
        case OP_MEND: o.mend = (Mend){num(s, 0., 0.01), num(s, 0., 0.5), one(s, 2)}; break;
        case OP_FIT: { static const char *const P[] = {"base", "centre", "keep", "no"}, *const U[] = {"z", "y", "x", "-y"}; o.fit = (Fit){maybe(s, 0.1, 2.), maybe(s, 0.1, 2.), P[THROW(s) % 4], U[THROW(s) % 4]}; break; }
        case OP_TRIM: o.trim = (Trim){{num(s, 0., 0.4), num(s, 0.4, 1.)}, THROW(s) % 3}; break;
        case OP_FLAT: case OP_OTHER: case OP_KINDS: break;
    }
    return o;
}
static uint64_t finished(Mem *mem, const Mesh *m, uint32_t kind, Hollows *kept, unsigned threads, uint64_t h) {
    Done d = {(Collide)(kind % 8), 1 + kind % 5, kind % 7 ? 0.4 : 0., 30.};
    HullBox b = {{{1., 2., 3.}}, {{{1., 0., 0., 1.}, {0., 1., 0., 2.}, {0., 0., 1., 3.}}}};
    Finished f = finish_asset(mem, "SM_A", m, &d, &b, 1, kept, threads);
    // One nobody wants any more, let go of on the way, comes to the same.
    Mem its;
    mem_open(&its);
    const Mesh last = mesh_copy(&its, m);
    const Finished g = finish_last(mem, "SM_A", &last, &its, &d, &b, 1, kept, threads);
    if (sum_mesh(1, &f.mesh) != sum_mesh(1, &g.mesh) || f.collision.n != g.collision.n) give_up("an asset finished from a mesh that goes is another one");
    h = sum_mesh(h, &f.mesh);
    const Layer *c = mesh_layer(&f.mesh, "color");
    h = more(h, c->data.rgba.p, c->data.rgba.n * 4);
    for (size_t i = 0; i < f.collision.n; i++) h = sum_mesh(h, &AT(f.collision, i));
    V2s uv = {0};
    for (size_t i = 0; i < f.mesh.corners.n; i++) { V3 p = AT(f.mesh.at, AT(f.mesh.corners, i)); PUSH(mem, uv, ((V2){{p.c[0] + p.c[2], p.c[1]}})); }
    Tangents t = finish_tangents(mem, &f.mesh, uv);
    for (size_t i = 0; i < t.n; i++) for (int k = 0; k < 4; k++) { float x = AT(t, i).c[k]; if (x != x) x = 0.f; h = more(h, &x, 4); }
    return h;
}
static uint64_t steps(uint32_t from, uint32_t n, unsigned threads, bool finish) {
    uint64_t h = 7;
    size_t made = 0, refused = 0;
    for (uint32_t i = from; i < from + n; i++) {
        Mem mem; mem_open(&mem);
        uint32_t s = i * 2654435761u | 1;
        OpIs is = (OpIs)(i % OP_KINDS);
        if (wild && is == OP_FUSE && i > 100 && n > 1) continue;         // on a body past all measure it fills the largest grid there may be: seconds
        Op o = step(&mem, &s, is);
        Shape shape = model_shape(&o);
        Makers by = makers(threads);
        Mesh m;
        if (n == 1) printf("kind %d: thread %g %g %g %g %u, remesh %g %g on a box %g %g %g\n", (int)is, o.thread.r, o.thread.h, o.thread.pitch, o.thread.deep, o.thread.seg, o.remesh.edge, o.remesh.sharp, o.of->box.size.c[0], o.of->box.size.c[1], o.of->box.size.c[2]);
        Why why = shape_mesh(&mem, &shape, &by, &m);
        if (n == 1) { printf("%s, %zu faces\n", why ? why : "made", why ? 0 : faces_of(&m)); fflush(stdout); }
        if (why) { refused++; h = more(h, why, strlen(why)); }
        else { made++; h = sum_mesh(h, &m); if (finish && m.corners.n < 60000) h = finished(&mem, &m, i / OP_KINDS + i, NULL, threads, h); }
        mem_close(&mem);
    }
    printf("%zu made, %zu refused, sum %016llx\n", made, refused, (unsigned long long)h);
    return h;
}

// ---- files
static void u32(Mem *mem, Flags *b, uint32_t x) { for (int i = 0; i < 4; i++) PUSH(mem, *b, (uint8_t)(x >> 8 * i)); }
static void f32(Mem *mem, Flags *b, float x) { uint32_t u; memcpy(&u, &x, 4); u32(mem, b, u); }
static void text(Mem *mem, Flags *b, const char *t) { for (; *t; t++) PUSH(mem, *b, (uint8_t)*t); }
/// A .glb of a square, and of a collision that is a triangle of it.
static Flags glb(Mem *mem) {
    static const char J[] = "{\"asset\":{\"version\":\"2.0\"},\"meshes\":[{\"name\":\"SM_A\",\"primitives\":[{\"attributes\":{\"POSITION\":0,\"NORMAL\":1,\"TEXCOORD_0\":2,\"COLOR_0\":3},\"indices\":4,\"material\":0}]},"
        "{\"name\":\"UCX_SM_A\",\"primitives\":[{\"attributes\":{\"POSITION\":0}}]}],\"materials\":[{\"name\":\"Oak\",\"extras\":{\"relay\":{}}},{\"name\":\"Tin\"}],"
        "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":4,\"type\":\"VEC3\"},{\"bufferView\":0,\"componentType\":5126,\"count\":4,\"type\":\"VEC3\"},{\"bufferView\":0,\"byteOffset\":8,\"componentType\":5126,\"count\":4,\"type\":\"VEC2\"},"
        "{\"bufferView\":1,\"componentType\":5121,\"normalized\":true,\"count\":4,\"type\":\"VEC4\"},{\"bufferView\":2,\"componentType\":5123,\"count\":6,\"type\":\"SCALAR\"}],"
        "\"bufferViews\":[{\"byteOffset\":0,\"byteLength\":48,\"byteStride\":12},{\"byteOffset\":48,\"byteLength\":16},{\"byteOffset\":64,\"byteLength\":12}]}  ";
    Flags b = {0};
    text(mem, &b, "glTF"); u32(mem, &b, 2); u32(mem, &b, 0); u32(mem, &b, (uint32_t)strlen(J)); text(mem, &b, "JSON"); text(mem, &b, J);
    u32(mem, &b, 76); text(mem, &b, "BIN"); PUSH(mem, b, 0);
    for (int i = 0; i < 4; i++) { f32(mem, &b, (float)(i & 1)); f32(mem, &b, (float)(i >> 1)); f32(mem, &b, 0.f); }
    for (int i = 0; i < 16; i++) PUSH(mem, b, (uint8_t)(i * 16));
    for (int i = 0; i < 6; i++) { PUSH(mem, b, "\0\1\2\2\1\3"[i]); PUSH(mem, b, 0); }
    return b;
}
static Flags stl(Mem *mem, uint32_t *s, bool words) {
    Flags b = {0};
    char line[96];
    if (words) text(mem, &b, "solid a\n"); else { for (int i = 0; i < 80; i++) PUSH(mem, b, ' '); u32(mem, &b, 12); }
    for (int f = 0; f < 12; f++) {
        if (!words) for (int i = 0; i < 12; i++) PUSH(mem, b, 0);
        for (int k = 0; k < 3; k++) { float p[3]; for (int j = 0; j < 3; j++) p[j] = (float)(next(s) % 3); if (words) { snprintf(line, sizeof line, "vertex %g %.3e %.2f\n", (double)p[0], (double)p[1], (double)p[2]); text(mem, &b, line); } else for (int j = 0; j < 3; j++) f32(mem, &b, p[j]); }
        if (!words) { PUSH(mem, b, 0); PUSH(mem, b, 0); }
    }
    return b;
}
static Flags whole_file(Mem *mem, const char *path_) {
    FILE *f = fopen(path_, "rb");
    if (!f) give_up("a font of assets/fonts is not to be read");
    Flags b = {0};
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    rewind(f);
    SIZED(mem, b, (size_t)n);
    if (fread(b.p, 1, b.n, f) != b.n) give_up("a font of assets/fonts is not to be read");
    fclose(f);
    return b;
}
/// The bytes in a block of their own length, so that a read past their end is seen.
static uint8_t *spoil(Mem *mem, const Flags *b, uint32_t *s, size_t *n) {
    Flags o = {0};
    next(s);
    *n = one(s, 5) ? THROW(s) % (b->n + 1) : b->n;
    if (*n) SIZED(mem, o, *n);
    if (*n) memcpy(o.p, b->p, *n);
    for (uint32_t k = next(s) % 4; k && *n; k--) { next(s); size_t at = (one(s, 3) ? THROW(s) % 400 : THROW(s) * 7u) % *n; AT(o, at) = one(s, 2) ? (uint8_t)THROW(s) : (uint8_t)('0' + THROW(s) % 10); }
    uint8_t *exact = malloc(*n + !*n);
    if (!exact) give_up("no memory");
    if (*n) memcpy(exact, o.p, *n);
    return exact;
}
/// Three million places, all of them one, named by sixty surfaces: more numbers than so small a file may ask for.
static void shared(void) {
    Mem mem; mem_open(&mem);
    Flags j = {0}, b = {0};
    Imported im;
    text(&mem, &j, "{\"meshes\":[{\"primitives\":[");
    for (int i = 0; i < 60; i++) text(&mem, &j, i ? ",{\"attributes\":{\"POSITION\":0,\"NORMAL\":1}}" : "{\"attributes\":{\"POSITION\":0,\"NORMAL\":1}}");
    text(&mem, &j, "]}],\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":0,\"type\":\"VEC3\"},{\"bufferView\":0,\"componentType\":5121,\"count\":3000000,\"type\":\"VEC3\"}],\"bufferViews\":[{\"byteStride\":0}]}");
    text(&mem, &b, "glTF"); u32(&mem, &b, 2); u32(&mem, &b, 0); u32(&mem, &b, (uint32_t)j.n); text(&mem, &b, "JSON");
    for (size_t i = 0; i < j.n; i++) PUSH(&mem, b, j.p[i]);
    u32(&mem, &b, 3000008); text(&mem, &b, "BIN"); PUSH(&mem, b, 0);
    SIZED(&mem, b, b.n + 3000008);
    Why why = import_glb(&mem, b.p, b.n, (Named){"given", 5}, &im);
    if (!why || strcmp(why, "too many points")) give_up("one list of points in sixty surfaces was read sixty times");
    mem_close(&mem);
}
static void npz(void) {
    // As fuzz/seeds.py writes them: a body of four corners, by threes and by fours, in either order of rows.
    static const struct { const char *path; size_t tris; int color; } IS[] = {{"0000", 4, -1}, {"0001", 6, 200}, {"0002", 4, 128}, {"0003", 4, -1}, {"0004", 6, 200}, {"0005", 4, 128}};
    for (size_t i = 0; i < sizeof IS / sizeof *IS; i++) {
        Mem mem; mem_open(&mem);
        char path[64];
        snprintf(path, sizeof path, "../tests/fuzz/npz/%s", IS[i].path);
        const Flags f = whole_file(&mem, path);
        Bytes b;
        bool colored = false;
        Imported im;
        Why why = import_npz(&mem, f.p, f.n, &colored, &b);
        if (!why) why = import_glb(&mem, b.p, b.n, (Named){"given", 5}, &im);
        if (why) give_up(why);
        const Layer *c = mesh_layer(&im.mesh, "color");
        Box3 box;
        const V3 far = AT(im.mesh.at, 3);
        if (faces_of(&im.mesh) != IS[i].tris || colored != (IS[i].color >= 0) || !mesh_box(&im.mesh, &box) || box.lo.c[2] != 0.f || box.hi.c[1] != 1.f || far.c[2] != 1.f) give_up("numpy's arrays became another body");
        if (colored && (!c || AT(c->data.rgba, 0).c[1] != IS[i].color)) give_up("its colours are others");
        // For looking at: the same faces, a normal on each corner that stands off its face by no more than an edge may, and the light's share of a screen's colour.
        Bytes seen = {0};
        bytes_put(&mem, &seen, f.p, f.n);
        if ((why = import_over(&mem, &seen)) || (why = import_glb(&mem, seen.p, seen.n, (Named){"given", 5}, &im))) give_up(why);
        const Layer *n = mesh_layer(&im.mesh, "normal");
        c = mesh_layer(&im.mesh, "color");
        if (faces_of(&im.mesh) != IS[i].tris || !n || !mesh_box(&im.mesh, &box) || box.lo.c[2] != 0.f || box.hi.c[1] != 1.f) give_up("another body to look at");
        if (colored && (!c || AT(c->data.rgba, 0).c[1] != (IS[i].color == 200 ? 147 : 55))) give_up("a screen's colours are taken for the light's");
        const Bytes same = seen;
        if (import_over(&mem, &seen) || seen.p != same.p || seen.n != same.n) give_up("a .glb does not stay");
        mem_close(&mem);
    }
    puts("six files of numpy's");
}
/// What an agent's own arrays are wrong in, each told with what mends it.
static void npz_no(void) {
    static const float V[4][3] = {{0.f, 0.f, 0.f}, {1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}}, NO[4][3] = {{0.f, 0.f, 0.f}, {1.f, NAN, 0.f}, {0.f, 1.f, 0.f}, {INFINITY, 0.f, 1.f}}, ONE_[4][3] = {{1.f, 1.f, 1.f}, {1.f, 1.f, 1.f}, {1.f, 1.f, 1.f}, {1.f, 1.f, 1.f}};
    static const float LIES[3][5] = {{0.f, 1.f, 0.f, 0.f, 1.f}, {0.f, 0.f, 1.f, 0.f, 1.f}, {0.f, 0.f, 0.f, 1.f, 1.f}};
    static const int32_t F[4][3] = {{0, 2, 1}, {0, 1, 3}, {0, 3, 2}, {1, 2, 3}}, FROM_1[4][3] = {{1, 3, 2}, {1, 2, 4}, {1, 4, 3}, {2, 3, 4}}, PAST[4][3] = {{0, 2, 1}, {0, 1, 9}, {0, 3, 2}, {1, 2, 3}}, UNDER[4][3] = {{0, 2, 1}, {0, 1, -1}, {0, 3, 2}, {1, 2, 3}};
    #define V_(a, r, e) {.name = "v", .p = (const uint8_t *)(a), .rows = r, .deep = e, .each = 1, .kind = 'f', .size = 4}
    #define F_(a) {.name = "f", .p = (const uint8_t *)(a), .rows = 4, .deep = 3, .each = 1, .kind = 'i', .size = 4}
    const struct { ImportArray of[2]; size_t n; const char *says; } ALL[] = {
        {{V_(V, 4, 3), F_(F)}, 2, NULL}, {{V_(NO, 4, 3), F_(F)}, 2, "its point 1 is at (1, nan, 0), which is no place"}, {{V_(ONE_, 4, 3), F_(F)}, 2, "its 4 points all lie in one place"},
        {{V_(LIES, 3, 5), F_(F)}, 2, "turn it, v.T is (5, 3)"}, {{V_(V, 4, 3), F_(FROM_1)}, 2, "it counts from 1; f - 1 is right"}, {{V_(V, 4, 3), F_(PAST)}, 2, "has the point 9, and there are points 0 to 3"},
        {{V_(V, 4, 3), F_(UNDER)}, 2, "has the point -1, and there are points 0 to 3"}, {{V_(V, 4, 3)}, 1, "it has no array for its triangles, f, only v"},
    };
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) {
        Mem mem; mem_open(&mem);
        bool colored = false;
        Bytes b;
        const Bytes z = import_npz_of(&mem, ALL[i].of, ALL[i].n);
        const Why why = import_npz(&mem, z.p, z.n, &colored, &b);
        if (!why != !ALL[i].says || (why && !strstr(why, ALL[i].says))) { printf("arrays %zu: %s\n  should say: %s\n", i, why ? why : "read", ALL[i].says ? ALL[i].says : "nothing"); exit(1); }
        mem_close(&mem);
    }
    // Cut short: how much of it is there.
    Mem mem; mem_open(&mem);
    OddWant want;
    Imported im = {0};
    const Bytes b = odd_file(&mem, 0, &want);
    const Why why = import_glb(&mem, b.p, b.n - b.n / 3, (Named){"given", 5}, &im);
    if (!why || !strstr(why, "cut short")) { printf("a .glb cut short: %s\n", why ? why : "read"); exit(1); }
    mem_close(&mem);
}
/// A ball so fine that each face turns by less than a flat one may be off: it is round all the same, and a box cut as fine is flat with hard edges.
static void fine_(void) {
    enum { ROUND = 720, ROWS = 360, CUT = 40 };
    for (int box = 0; box < 2; box++) {
        Mem mem;
        mem_open(&mem);
        V3s at = {0};
        Tris tris = {0};
        const uint32_t wide = box ? CUT * 4 : ROUND, rows = box ? CUT : ROWS;
        for (uint32_t j = 0; j <= rows; j++) for (uint32_t i = 0; i < wide; i++) {
            const float a = (float)i / (float)wide * 6.2831853f, b = ((float)j + .5f) / ((float)rows + 1.f) * 3.1415927f, s = (float)(i % CUT) / (float)CUT * 2.f - 1.f, z = (float)j / (float)rows;
            const uint32_t side = i / CUT;
            PUSH(&mem, at, !box ? v3(sinf(b) * cosf(a), sinf(b) * sinf(a), -cosf(b)) : side == 0 ? v3(s, -1.f, z) : side == 1 ? v3(1.f, s, z) : side == 2 ? v3(-s, 1.f, z) : v3(-1.f, -s, z));
        }
        for (uint32_t j = 0; j < rows; j++) for (uint32_t i = 0; i < wide; i++) {
            const uint32_t a = j * wide + i, b = j * wide + (i + 1) % wide;
            PUSH(&mem, tris, ((Tri){{a, b, b + wide}}));
            PUSH(&mem, tris, ((Tri){{a, b + wide, a + wide}}));
        }
        const Mesh is = mesh_of_tris(&mem, at, tris), o = finish_form(&mem, &is, 40., 2);
        const Layer *l = mesh_layer(&o, "normal");
        if (!l || l->data.v3.n != o.corners.n) give_up("a form without its ways");
        float worst = 1.f;
        for (size_t c = 0; c < o.corners.n; c++) {
            const V3 to = box ? unit(face_way(&o, c / 3)) : unit(AT(o.at, AT(o.corners, c)));
            worst = leastf(worst, dot(to, unit(AT(l->data.v3, c))));
        }
        if (worst < .9995f) { printf("BAD  a fine %s faces %.1f degrees otherwise than it lies\n", box ? "box" : "ball", acos((double)worst) * 57.29578); exit(1); }
        mem_close(&mem);
    }
}
/// Each where its nodes put it, all of its meshes, or refused; and with bytes wrong.
static void odd(void) {
    fine_();
    unsigned bad = 0;
    for (size_t i = 0; i < ODD_MANY; i++) {
        Mem mem; mem_open(&mem);
        OddWant want;
        Imported im = {0};
        const Bytes b = odd_file(&mem, i, &want);
        const Why why = import_glb(&mem, b.p, b.n, (Named){"given", 5}, &im);
        if (why) { printf("%s: refused, %s\n", want.name, why); if (!want.why || !strstr(why, want.why)) { bad++; printf("BAD  it is to be read\n"); } }
        else {
            const char *wrong = mesh_wrong(&im.mesh);
            if (wrong) give_up(wrong);
            const Mesh cut = mesh_triangulate(&mem, &im.mesh);
            Tris t = {0};
            for (size_t f = 0; f < cut.corners.n / 3; f++) PUSH(&mem, t, ((Tri){{cut.corners.p[f * 3], cut.corners.p[f * 3 + 1], cut.corners.p[f * 3 + 2]}}));
            const OddWant is = odd_seen(cut.at.p, t.p, t.n);
            printf("%s: %s\n", want.name, odd_said(&mem, &is));
            if (want.why || !odd_same(&is, &want)) { bad++; printf("BAD  not %s\n", want.why ? "refused" : odd_said(&mem, &want)); }
        }
        // The same with bytes wrong: refused, or read as a mesh that holds together.
        for (uint32_t k = 0; k < 12 && i != 31; k++) {
            uint32_t s = (uint32_t)(i * 64 + k) * 2654435761u | 1;
            size_t n;
            Flags all = {b.p, b.n, b.n};
            uint8_t *x = spoil(&mem, &all, &s, &n);
            Imported o = {0};
            if (!import_glb(&mem, x, n, (Named){"given", 5}, &o) && mesh_wrong(&o.mesh)) give_up(mesh_wrong(&o.mesh));
            free(x);
        }
        mem_close(&mem);
    }
    if (bad) { printf("%u wrong\n", bad); exit(1); }
}
static void files(uint32_t n) {
    shared();
    Mem fonts; mem_open(&fonts);
    Flags serif = whole_file(&fonts, "../assets/fonts/serif.ttf"), sans = whole_file(&fonts, "../assets/fonts/sans.ttf");
    size_t read_ = 0, refused = 0;
    for (uint32_t i = 0; i < n; i++) {
        Mem mem; mem_open(&mem);
        uint32_t s = i * 2654435761u | 1;
        size_t k, k2;
        Flags g = glb(&mem), t = stl(&mem, &s, i % 2);
        uint8_t *a = spoil(&mem, &g, &s, &k);
        Imported im;
        if (import_glb(&mem, a, k, (Named){"given", 5}, &im)) refused++; else { read_++; if (mesh_wrong(&im.mesh)) give_up(mesh_wrong(&im.mesh)); }
        uint8_t *b = spoil(&mem, &t, &s, &k2);
        V3s at = {0}; Facings way = {0};
        if (import_stl(&mem, b, k2, &at, &way)) refused++; else { read_++; if (at.n != way.n) give_up("a corner with no way it faces"); }
        free(a); free(b);
        // Letters by a spoilt font, and texts that are none.
        uint8_t *x = spoil(&mem, &serif, &s, &k), *y = spoil(&mem, &sans, &s, &k2);
        next(&s);
        Fonts both = {{x, k}, {y, k2}};
        static const char *const SAID[] = {"The Inn", "\xC3\x96l & Wein\r\nseit", "\xC3", "", "fi\xEF\xBF\xBF", "\xF0\x9F\x98\x80q", "\xED\xA0\x80"};
        Letters l;
        if (letter_written(&mem, SAID[THROW(&s) % 7], real(&s, 0.01, 2.), LETTER_FONTS[THROW(&s) % 3], 1., 0.5, 0.1, &both, &FLAT, &l)) refused++; else read_++;
        char d[40];
        for (size_t c = 0; c + 1 < sizeof d; c++) d[c] = "MmLlHhVvCcSsQqTtAaZz0123456789.,-+e  "[next(&s) % 37];
        d[0] = 'M'; d[sizeof d - 1] = 0;
        Maybe size = {i % 2, 0.3};
        Flats f;
        if (letter_svg(&mem, d, &size, &f)) refused++; else read_++;
        free(x); free(y);
        mem_close(&mem);
    }
    mem_close(&fonts);
    printf("%zu read, %zu refused\n", read_, refused);
}

// ---- one memory, many threads
static Hollows *kept;
static void *racing(void *of) {
    uint64_t *h = of;
    *h = 7;
    for (uint32_t i = 0; i < 6; i++) {
        Mem mem; mem_open(&mem);
        // Enough points to be remembered; each is asked by every thread.
        Shape ball = {.is = SHAPE_LATHE, .lathe = {.seg = 80}};
        for (int k = 0; k <= 60; k++) { double a = k * M_PI / 60.; PUSH(&mem, ball.lathe.prof, ((D2){{k % 60 ? sin(a) * (0.5 + 0.1 * (k % 2) + 0.05 * (i % 3)) : 0., -cos(a)}})); }
        Makers by = makers(1);
        Mesh m;
        Why why = shape_mesh(&mem, &ball, &by, &m);
        if (why) give_up(why);
        *h = finished(&mem, &m, 3, kept, 1, *h);
        mem_close(&mem);
    }
    return NULL;
}
static void room(uint32_t n) {
    Mem mem; mem_open(&mem);
    V3s at = {0}; Tris t = {0};
    for (uint32_t i = 0; i <= n; i++) for (uint32_t j = 0; j <= n; j++) PUSH(&mem, at, v3((float)i * 0.1f, (float)j * 0.1f, sinf((float)i * 0.9f) * cosf((float)j * 0.7f) * 0.2f));
    for (uint32_t i = 0; i < n; i++) for (uint32_t j = 0; j < n; j++) { uint32_t a = i * (n + 1) + j; PUSH(&mem, t, (Tri){{a, a + n + 1, a + 1}}); PUSH(&mem, t, (Tri){{a + 1, a + n + 1, a + n + 2}}); }
    Mesh m = mesh_of_tris(&mem, at, t);
    const Done d = {COLLIDE_NO, 1, 0.4, 30.};
    mem_most();
    const size_t before = mem_held(&mem);
    finish_asset(&mem, "SM_A", &m, &d, NULL, 0, NULL, 4);
    const size_t each = (mem_most() - before) / t.n;
    printf("%zu triangles, %zu bytes each while they were finished\n", t.n, each); fflush(stdout);
    if (each > 700) give_up("what an asset is finished with is kept longer than it is wanted");
    mem_close(&mem);
}
static void race(int n) {
    Mem home; mem_open(&home);
    pthread_t t[16];
    uint64_t h[17];
    racing(&h[16]);             // without a memory
    kept = hollow_open(&home);
    if (n > 16) n = 16;
    for (int i = 0; i < n; i++) if (pthread_create(&t[i], NULL, racing, &h[i])) give_up("no thread");
    for (int i = 0; i < n; i++) { pthread_join(t[i], NULL); if (h[i] != h[16]) give_up("threads that share what they know do not say the same"); }
    hollow_close(kept);
    mem_close(&home);
    printf("%d threads the same\n", n);
}

int main(int argc, char **argv) {
    const char *what = argc > 1 ? argv[1] : "steps";
    int n = argc > 2 ? atoi(argv[2]) : 40;
    if (!strcmp(what, "race")) race(n);
    else if (!strcmp(what, "npz")) { npz(); npz_no(); }
    else if (!strcmp(what, "files")) files((uint32_t)n);
    else if (!strcmp(what, "odd")) odd();
    else if (!strcmp(what, "room")) room((uint32_t)n);
    else if (!strcmp(what, "one")) { wild = argc > 3; steps((uint32_t)n, 1, 1, true); }
    else {
        wild = !strcmp(what, "spoilt");
        const uint32_t from = argc > 3 ? (uint32_t)lower_n((size_t)atoi(argv[3]), (size_t)n) : 0, many = (uint32_t)n - from;
        uint64_t a = steps(from, many, 1, true);
        if (!wild && a != steps(from, many, 4, true)) give_up("one thread and four do not say the same");
    }
    return 0;
}

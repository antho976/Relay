// The C by itself, with no Rust round it, for the tools that find memory errors and threads that clash (check.sh).
//   test all          every pattern, field and block of a few pictures, on one thread and on eight, by the wide way and the plain one: the
//                     same to the last bit; it prints a number of what came out, which has to be the same for every compiler
//   test fuzz <n>     n fields, scenes, batches, coats and pictures spoilt at random: worked out or refused with a reason, and no memory touched that is not its own
//   test race <n>     n threads that paint one scene with one store of what was worked out, and pack and tone on threads of their own
// run: all
// run: fuzz 6000
// threads: race 4
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tex/bc.h"
#include "tex/tone.h"

static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float real(uint32_t *s) { return (float)next(s) / 16777216.f; }
/// One after another: in which order a call's arguments are worked out is not told, and compilers differ.
static V3 real3(uint32_t *s) { V3 v; for (int k = 0; k < 3; k++) v.c[k] = real(s); return v; }
static uint64_t hashed(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; return h; }

void noise_rich_plain(V3s p, Rich r, Wrap w, Floats out);
void noise_fbm_plain(V3s p, uint32_t octaves, uint32_t seed, Wrap w, Floats out);
void noise_grit_plain(V3s p, float share, float px, uint32_t seed, Wrap w, Floats out);
void noise_cells_plain(V3s p, uint32_t seed, Wrap w, Floats out, Floats second, Numbers own);
void noise_strokes_plain(V3s p, V3s n, Floats layers, uint32_t seed, Wrap w, Floats out);
void bc7_on_plain(const Block4 *px, Packed *done);
void bc5_on_plain(const Block4 *px, Packed *done);

// ---- a scene, and what the parts above would answer of it
static void up_run(void *of, const void *what, Batch *b, const Scene *s, Floats out) { (void)of; (void)s; for (size_t i = 0; i < out.n; i++) AT(out, i) = AT(b->p, i).c[0] * *(const float *)what; }
static const int LINE = 0, NO_LINE = 0;
static size_t up_line(void *of, const void *line) { (void)of; return line == &LINE ? 1 : SIZE_MAX; }
static void up_off(void *of, size_t line, const Batch *b, Offs out) { (void)of; (void)line; for (size_t i = 0; i < out.n; i++) { V3 p = AT(b->p, i); AT(out, i) = (Off){fabsf(p.c[1]), p.c[0], p.c[1] < 0.f ? -1.f : 1.f}; } }
static bool up_boards(void *of, const Batch *b, double wide, Boards out) { (void)of; for (size_t i = 0; i < out.n; i++) { V3 p = AT(b->p, i); float k = floorf(p.c[1] / (float)wide); AT(out, i) = (Board){p, k > 0.f, 0.001f}; } return true; }
static bool up_ends(void *of, const Batch *b, Floats out) { (void)of; (void)b; FILL(out, 0.25f); return true; }
static bool up_course(void *of, const Batch *b, float length, float high, V2s out) { (void)of; (void)b; for (size_t i = 0; i < out.n; i++) AT(out, i).c[0] += length * high; return true; }
static const float TWICE_AS_FAR = 2.f;

typedef struct { Mem mem; Scene s; Worked *w; Pattern kept; } Set;
static Stamp disc = {.up = {{0., 1., 0.}}, .size = {{0.2, 0.1}}, .soft = 0.002, .deep = 0.1}, star = {.up = {{0., 1., 0.}}, .size = {{0.2, 0.1}}, .soft = 0.002, .deep = 0.1, .ring = 0.01};
static D2 corner[5] = {{{-1., -1.}}, {{1., -0.8}}, {{0.4, 0.1}}, {{0.9, 1.}}, {{-0.7, 0.8}}};
static D2s loops[1] = {{corner, 5, 5}};

static void set_up(Set *t, bool tiled, unsigned threads) {
    memset(t, 0, sizeof *t);
    mem_open(&t->mem);
    Mem *m = &t->mem;
    uint32_t s = 9;
    star.loops = (Loops){loops, 1, 1};
    for (int k = 0; k < 3; k++) PUSH(m, t->s.frames, (Frame){.at = v3(0.1f * (float)k, 0.f, 0.f), .axes = {v3(0.f, 0.f, 1.f), v3(1.f, 0.f, 0.f), v3(0.f, 1.f, 0.f)}, .seed = (uint32_t)k * 77 + 1, .ends = {-0.5f, 0.5f}});
    for (int is = F_AO; is <= F_BESIDE; is++) {
        Probe p = {.f = {.is = (FieldIs)is, .a = 0.1}, .small = {.side = 16}};
        for (int i = 0; i < 256; i++) PUSH(m, p.small.v, real(&s));
        PUSH(m, t->s.probes, p);
    }
    PUSH(m, t->s.stamps, (Put){.f = {.is = F_STAMP, .stamp = &disc}, .ways = {v3(1.f, 0.f, 0.f), v3(0.f, 1.f, 0.f), v3(0.f, 0.f, 1.f)}});
    PUSH(m, t->s.stamps, (Put){.f = {.is = F_STAMP, .stamp = &star}, .ways = {v3(1.f, 0.f, 0.f), v3(0.f, 1.f, 0.f), v3(0.f, 0.f, 1.f)}});
    Mark mark = {.name = "edge"};
    for (int i = 0; i < 50; i++) PUSH(m, mark.v, real(&s));
    PUSH(m, t->s.marks, mark);
    Floats over = {0};
    for (int i = 0; i < 128 * 128; i++) PUSH(m, over, real(&s) * 0.01f - 0.005f);
    PUSH(m, t->s.relief, (Over){0.05, relief_new(m, over, threads)});
    t->kept = pattern_new(P_FBM, 0.03);
    t->kept.octaves = 0;
    t->w = worked_new(m, 128);
    PUSH(m, t->s.worked, (Kept){t->kept, t->w});
    t->s.tiled = tiled;
    t->s.tile = 1.f;
    t->s.above = (Above){NULL, up_run, up_line, up_off, up_boards, up_ends, up_course, NULL};
}
static void set_down(Set *t) { worked_done(t->w); mem_close(&t->mem); }

/// `n` places of a picture 128 wide from pixel `first` on.
static void lay(Batch *b, size_t n, uint32_t first, float px) {
    batch_clear(b);
    b->px = px;
    b->turned = first % 3 == 0;
    b->turn[0] = 0.8f; b->turn[1] = 0.6f; b->turn[2] = 3.f;
    Mem *m = &b->mem;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t at = first + i, x = at % 128, y = at / 128;
        float a = (float)at * 0.01f;
        PUSH(m, b->p, v3((float)x * px - 0.05f, (float)y * px - 0.05f, (float)(at / 50) * 0.001f));
        PUSH(m, b->n, v3(sinf(a), 0.f, cosf(a)));
        PUSH(m, b->flat, (V2){{(float)x * px, (float)y * px}});
        PUSH(m, b->uv, (V2){{(float)x / 128.f, (float)y / 128.f}});
        PUSH(m, b->part, at / 40 % 4);
        PUSH(m, b->at, at);
        PUSH(m, b->of, (Round){{at % 50, at % 7, at % 31}, {0.5f, 0.25f, 0.25f}});
    }
}

/// A field of kind `is`, with others in it; `s` decides the rest.
static Field some_field(Mem *m, FieldIs is, uint32_t *s, int deep) {
    static const float R[] = {0.f, 0.1f, 0.5f, 0.05f};
    Field f = {.is = is, .a = 0.1, .b = 0.002, .p = {{0.01, 0.02, 0.}}, .q = {{0.1, 0.2, 0.3}}, .what = &TWICE_AS_FAR};
    f.stamp = next(s) % 2 ? &disc : &star;
    f.line = next(s) % 4 ? &LINE : &NO_LINE;
    f.name = next(s) % 4 ? "edge" : "use";
    f.stitch = (Stitch){0.02, 0.007, 0.004, 0.};
    if (is == F_RAISED || is == F_SUNK) f.a = 0.05;
    if (is == F_AXIS || is == F_LINE) f.k = next(s) % 3;
    if (is == F_THERE) { f.k = next(s) % 5; f.q = d3(20., 30. * (double)real(s), 50.); }
    if (is == F_FLAT) f.k = next(s) % 2;
    if (is == F_NOISE) {
        f.noise = pattern_new((PatternKind)(next(s) % P_KINDS), 0.);
        f.noise.size = 0.002 + 0.05 * (double)real(s);
        f.noise.octaves = next(s) % 9;
        f.noise.rough = next(s) % 2 ? 0.5 : 0.7;
        f.noise.warp = (double)R[next(s) % 4];
        f.noise.wide = 0.4;
        f.noise.boards = next(s) % 3 ? 0. : 0.03;
        f.noise.laid = (Lie)(next(s) % (pattern_led(f.noise.kind) ? 6 : 3));
        if (f.noise.laid == LIE_WAY) f.noise.way = (D3){{0.2, 0., (double)real(s)}};
        f.noise.seed = next(s);
    }
    if (is == F_NEAR) for (int i = 0; i < 3; i++) PUSH(m, f.points, (D3){{0.1 * i, 0., 0.}});
    if (is == F_CURVE) for (int i = 0; i < 3; i++) PUSH(m, f.curve, (D2){{0.3 * i, (double)real(s)}});
    if (is == F_OP || is == F_STEP || is == F_CURVE || is == F_WAVE || is == F_POW) {
        uint32_t many = is == F_OP ? 1 + next(s) % 3 : 1;
        f.k = is == F_OP ? next(s) % 5 : 0;
        for (uint32_t i = 0; i < many; i++) {
            FieldIs in = (FieldIs)(next(s) % (deep > 0 ? F_KINDS : F_OP));
            PUSH(m, f.of, some_field(m, in, s, deep - 1));
        }
    }
    return f;
}

/// What is no number may be another one for another compiler, or another way: here they are all one.
static void one_none(float *x, size_t n) { for (size_t i = 0; i < n; i++) if (x[i] != x[i]) x[i] = 7.f; }
static bool agree(const char *what, const void *a, const void *b, size_t n) {
    if (!memcmp(a, b, n)) return true;
    printf("%s: the plain way and the wide one do not say the same\n", what);
    return false;
}
static bool numbers_agree(const char *what, float *a, float *b, size_t n) { one_none(a, n); one_none(b, n); return agree(what, a, b, n * sizeof *a); }
/// Hundreds of stamps, each found by where it lies and left out where a lot of places is far from it, say what they say when each is looked for among all.
static int stamps(void) {
    enum { MANY = 300 };
    static Stamp all[MANY];
    uint32_t s = 21;
    Mem m;
    mem_open(&m);
    Scene sc = {0};
    Field f = {.is = F_OP, .k = 0};
    for (int i = 0; i < MANY; i++) {
        const V3 r = real3(&s);
        all[i] = (Stamp){.at = {{(double)r.c[0] * 4. - 2., (double)r.c[1] * 4. - 2., 0.}}, .up = {{0., 1., 0.}}, .size = {{0.02 + (double)r.c[2] * 0.2, 0.05}}, .soft = i % 3 ? 0.002 : 0.05, .deep = 0.1, .ring = i % 4 ? 0. : 0.01};
        if (i % 2) all[i].loops = star.loops;
        // Each twice, as a mask and as a height say the same stamp; the second lies elsewhere and is the first all the same.
        const Field one = {.is = F_STAMP, .stamp = &all[i % 7 ? i : 0]};
        PUSH(&m, sc.stamps, (Put){.f = one, .ways = {v3(1.f, 0.f, 0.f), v3(0.f, 1.f, 0.f), v3(0.f, 0.f, 1.f)}});
        PUSH(&m, f.of, one);
    }
    Scene known = sc;
    field_known(&m, &known, &f);
    field_knows(&known);
    int bad = 0;
    for (int k = 0; k < 200 && !bad; k++) {
        Batch b;
        batch_open(&b);
        const V3 mid = real3(&s);
        const float wide = k % 4 ? 0.05f : 3.f;
        for (int i = 0; i < 257; i++) { const V3 r = real3(&s); PUSH(&b.mem, b.p, v3(mid.c[0] * 5.f - 2.5f + r.c[0] * wide, mid.c[1] * 5.f - 2.5f + r.c[1] * wide, (r.c[2] - .5f) * 0.3f)); PUSH(&b.mem, b.n, v3(0.f, 0.f, k % 5 ? 1.f : -1.f)); }
        b.px = 0.001f;
        Floats x = {0}, y = {0};
        SIZED(&m, x, 257); SIZED(&m, y, 257);
        for (int i = 0; i < 40 && !bad; i++) {
            const Field *one = &f.of.p[next(&s) % MANY];
            field_run(one, &b, &sc, x);
            field_run(one, &b, &known, y);
            bad = !numbers_agree("a stamp that is known", x.p, y.p, 257);
        }
        batch_close(&b);
    }
    mem_close(&m);
    return bad;
}
static int plain(void) {
    enum { N = 1021 };
    static V3 p[N], face[N];
    static float a[N], b[N];
    uint32_t s = 3;
    for (int i = 0; i < N; i++) { V3 r = real3(&s); p[i] = v3(r.c[0] * 40.f - 20.f, r.c[1] * 40.f - 20.f, i % 9 ? r.c[2] : 3e9f); face[i] = v3(0.f, 0.6f, 0.8f); }
    V3s at = {p, N, N}, n = {face, N, N};
    Floats x = {a, N, N}, y = {b, N, N}, none = {0};
    float strong[3] = {1.f, 0.5f, 0.2f};
    Floats layers = {strong, 3, 3};
    static const Wrap W[2] = {{{0, 0, 0}}, {{4, 7, 0}}};
    for (int w = 0; w < 2; w++) {
        Rich r = {NOISE_MOST, 0.7f, 0.5f, 5, 0.001f};
        noise_rich(at, r, W[w], x); noise_rich_plain(at, r, W[w], y);
        if (!numbers_agree("rich", a, b, N)) return 1;
        noise_fbm(at, 5, 7, W[w], x); noise_fbm_plain(at, 5, 7, W[w], y);
        if (!numbers_agree("fbm", a, b, N)) return 1;
        noise_grit(at, 0.5f, 0.01f, 7, W[w], x); noise_grit_plain(at, 0.5f, 0.01f, 7, W[w], y);
        if (!numbers_agree("grit", a, b, N)) return 1;
        noise_cells(at, 7, W[w], x, none, (Numbers){0}); noise_cells_plain(at, 7, W[w], y, none, (Numbers){0});
        if (!numbers_agree("cells", a, b, N)) return 1;
        noise_strokes(at, n, layers, 7, W[w], x); noise_strokes_plain(at, n, layers, 7, W[w], y);
        if (!numbers_agree("strokes", a, b, N)) return 1;
    }
    // Those that keep what a cell holds from one place to the next, asked in order and each by itself; and a picture looked up by the many.
    static float c[N];
    static V3 row[N];
    static V2 flat[N];
    static uint32_t own[N];
    for (int i = 0; i < N; i++) { row[i] = i % 97 ? v3((float)i * 0.013f, (float)(i / 50) * 0.3f, 0.2f) : p[i]; flat[i] = (V2){{row[i].c[0], row[i].c[1]}}; }
    for (int w = 0; w < 2; w++) for (int kind = 0; kind < 5; kind++) {
        for (int one = 0; one < 2; one++) for (size_t i = 0; i < N; i += one ? 1 : N) {
            const size_t many = one ? 1 : N;
            const V3s q = {row + i, many, many};
            const Floats to = {(one ? b : a) + i, many, many}, next_ = {c + i, many, many};
            if (kind == 0) noise_cells(q, 7, W[w], to, next_, (Numbers){own + i, many, many});
            else if (kind == 1) noise_crystals(q, 0.02f, 7, W[w], to);
            else if (kind == 2) noise_facets(q, 7, W[w], to);
            else if (kind == 3) noise_spots(q, 0.5f, 7, W[w], to);
            else noise_scratches((V2s){flat + i, many, many}, 0.03f, 0.001f, 0.6f, 7, W[w], to);
        }
        if (!numbers_agree("a cell at a time", a, b, N)) return 1;
    }
    Small small = {.side = 13};
    static float in[169];
    for (int i = 0; i < 169; i++) in[i] = real(&s);
    small.v = (Floats){in, 169, 169};
    for (int i = 0; i < N; i++) { flat[i] = (V2){{real(&s) * 1.4f - 0.2f, i % 31 ? real(&s) : NAN}}; b[i] = small_at(&small, flat[i].c[0], flat[i].c[1]); }
    small_row(&small, (V2s){flat, N, N}, x);
    if (!numbers_agree("a picture looked up", a, b, N)) return 1;
    for (int i = 0; i < 4000; i++) {
        Block4 px;
        for (int k = 0; k < 3; k++) for (int j = 0; j < 16; j++) px.c[k][j] = i % 3 ? real(&s) * 255.f : (j + i) % 5 < 2 ? 30.f * (float)k : 200.f + real(&s) * 9.f;
        Packed q = bc_7(&px), r;
        bc7_on_plain(&px, &r);
        if (!agree("BC7", &q, &r, 16)) return 1;
        q = bc_5(&px);
        bc5_on_plain(&px, &r);
        if (!agree("BC5", &q, &r, 16)) return 1;
    }
    printf("the plain way and the wide one say the same\n");
    return 0;
}

/// Three ways to pack a picture, on one thread and on `threads`.
static int packs(size_t side, unsigned threads, uint64_t *h) {
    Mem m;
    mem_open(&m);
    V3s px = {0};
    uint32_t s = 5;
    for (size_t i = 0; i < side * side; i++) PUSH(&m, px, v3((float)(i % side) * 255.f / (float)side, real(&s) * 255.f, i % 7 < 3 ? 20.f : 230.f));
    int bad = 0;
    for (int of = OF_COLOR; of <= OF_NORMAL; of++) {
        Bytes a = {0}, b = {0};
        if (!bc_dds(&m, px, side, (PictureOf)of, 1, &a) || !bc_dds(&m, px, side, (PictureOf)of, threads, &b) || a.n != b.n || memcmp(a.p, b.p, a.n)) bad = 1;
        *h = hashed(*h, a.p, a.n);
    }
    mem_close(&m);
    return bad;
}
static int tones(const Set *t, size_t n, unsigned threads, uint64_t *h) {
    Mem m;
    mem_open(&m);
    uint32_t s = 21;
    Field mask = some_field(&m, F_STEP, &s, 2), tone = some_field(&m, F_WAVE, &s, 2);
    D3 colours[3] = {{{0.1, 0.2, 0.3}}, {{0.6, 0.5, 0.4}}, {{0.9, 0.1, 0.}}};
    Coats mat = {0};
    PUSH(&m, mat, (Coat){.color = {.is = PAINT_ONE, .one = {{0.3, 0.3, 0.2}}}});
    PUSH(&m, mat, (Coat){.color = {.is = PAINT_RAMP, .field = tone, .colours = {colours, 3, 3}}, .mask = &mask});
    PUSH(&m, mat, (Coat){.color = {.is = PAINT_SCAN}, .multiply = true});
    V3s p = {0}, face = {0}, a = {0}, b = {0};
    for (size_t i = 0; i < n; i++) { PUSH(&m, p, real3(&s)); PUSH(&m, face, v3(0.f, 1.f, 0.f)); }
    SIZED(&m, a, n);
    SIZED(&m, b, n);
    const char *why = tone_at(mat, t->s.frames, &t->s.above, NULL, 1, p, face, 1, a), *also = tone_at(mat, t->s.frames, &t->s.above, NULL, 1, p, face, threads, b);
    int bad = why || also || memcmp(a.p, b.p, n * sizeof(V3));
    if (why) printf("%s\n", why);
    *h = hashed(*h, a.p, n * sizeof(V3));
    mem_close(&m);
    return bad;
}

/// A pattern told to run some way changes less along it than across, on every side of the thing; and round a pole it goes round.
static int leads(void) {
    enum { MANY = 200 };
    static const Lie HOW[3] = {LIE_WAY, LIE_LONG, LIE_ROUND};
    Scene s = {0};
    Mem m;
    mem_open(&m);
    // A pole along y, off the middle.
    PUSH(&m, s.frames, (Frame){.at = v3(1.f, 2.f, 3.f), .axes = {v3(0.f, 1.f, 0.f), v3(1.f, 0.f, 0.f), v3(0.f, 0.f, -1.f)}, .seed = 5, .axle = v3(0.f, 1.f, 0.f), .turned = true});
    for (int k = 0; k < 3; k++) for (int side = 0; side < 8; side++) {
        double turn[2] = {0.};
        for (int across = 0; across < 2; across++) {
            Batch b;
            batch_open(&b);
            b.px = .001f;
            const float a0 = (float)side * .785f;
            for (int i = 0; i < MANY; i++) {
                const float d = (float)i * .002f, a = a0 + (across ? d / .2f : 0.f), y = across ? 0.f : d;
                PUSH(&b.mem, b.p, v3(1.f + .2f * cosf(a), 2.f + y, 3.f + .2f * sinf(a)));
                PUSH(&b.mem, b.n, v3(cosf(a), 0.f, sinf(a)));
                PUSH(&b.mem, b.flat, (V2){{0.f, 0.f}}); PUSH(&b.mem, b.uv, (V2){{0.f, 0.f}});
                PUSH(&b.mem, b.part, 0); PUSH(&b.mem, b.at, (uint32_t)i);
            }
            Field f = {.is = F_NOISE, .noise = pattern_new(P_FBM, .02)};
            f.noise.laid = HOW[k]; f.noise.stretch[0] = 15.; f.noise.way = (D3){{0., 3., 0.}};
            Floats out = {0};
            SIZED(&m, out, MANY);
            const char *why = field_wrong(&f, &b, &s);
            if (why) { printf("led %d: %s\n", k, why); return 1; }
            field_run(&f, &b, &s, out);
            for (int i = 1; i < MANY; i++) turn[across] += fabs((double)(out.p[i] - out.p[i - 1]));
            batch_close(&b);
        }
        const double along = turn[k == 2], over = turn[k != 2];
        if (!(along * 2.5 < over)) { printf("told to run its way %d, side %d, it changes %g along and %g across\n", k, side, along, over); return 1; }
    }
    mem_close(&m);
    return 0;
}
static int all(void) {
    if (plain() || leads() || stamps()) return 1;
    uint64_t h = 14695981039346656037u;
    size_t fields = 0;
    for (int tiled = 0; tiled < 2; tiled++) {
        Set t;
        set_up(&t, tiled, 1 + 7 * (unsigned)tiled);
        Batch b;
        batch_open(&b);
        uint32_t s = 77;
        for (int is = 0; is < F_KINDS; is++) for (int again = 0; again < (is == F_NOISE ? 120 : 12); again++) {
            Mem m;
            mem_open(&m);
            Field f = some_field(&m, (FieldIs)is, &s, 3);
            uint32_t first = next(&s) % (128 * 100);
            lay(&b, 257, first, again % 2 ? 0.001f : 0.0002f);
            Floats out = {0};
            SIZED(&m, out, 257);
            const char *why = field_wrong(&f, &b, &t.s);
            if (why) { printf("a field of kind %d is refused: %s\n", is, why); return 1; }
            field_run(&f, &b, &t.s, out);
            one_none(out.p, out.n);
            if (getenv("EACH")) printf("%zu %d %d %016llx\n", fields, is, (int)f.noise.kind, (unsigned long long)hashed(1, out.p, out.n * sizeof(float)));
            h = hashed(h, out.p, out.n * sizeof(float));
            fields++;
            mem_close(&m);
        }
        batch_close(&b);
        if (tones(&t, 1000, 8, &h)) { printf("tones on one thread and eight: NOT THE SAME\n"); return 1; }
        set_down(&t);
    }
    static const size_t SIDES[] = {1, 2, 5, 16, 100, 128};
    for (int i = 0; i < 6; i++) if (packs(SIDES[i], 8, &h)) { printf("a picture of %zu on one thread and eight: NOT THE SAME\n", SIDES[i]); return 1; }
    printf("%zu fields, tones and 18 files, one thread and eight the same: %016llx\n", fields, (unsigned long long)h);
    return 0;
}

static double odd(uint32_t *s) {
    static const double O[] = {0., -1., 1e300, -1e300, 1e-300, 1e9, NAN, INFINITY, -INFINITY, 0.5, 4e9, -3e9};
    return O[next(s) % 12];
}
/// One thing of a field, or of one in it, made another.
static void spoil(Field *f, uint32_t *s) {
    while (f->of.n && next(s) % 3) f = &AT(f->of, next(s) % (uint32_t)f->of.n);
    uint32_t v = next(s) % 2 ? next(s) << 8 : next(s) % 40;
    double x = odd(s);
    switch (next(s) % 22) {
        case 0: f->is = (FieldIs)v; break;
        case 1: f->k = v; break;
        case 2: f->a = x; break;
        case 3: f->b = x; break;
        case 4: f->p.c[v % 3] = x; break;
        case 5: f->q.c[v % 3] = x; break;
        case 6: f->noise.kind = (PatternKind)v; break;
        case 7: f->noise.size = x; break;
        case 8: f->noise.stretch[v % 3] = x; break;
        case 9: f->noise.octaves = v; break;
        case 10: f->noise.rough = x; break;
        case 11: f->noise.warp = x; break;
        case 12: f->noise.wide = x; break;
        case 13: f->noise.boards = x; break;
        case 14: f->noise.laid = (Lie)v; break;
        case 15: f->noise.shift = x; break;
        case 16: f->stitch.length = x; f->stitch.gap = -x; break;
        case 17: f->stamp = NULL; break;
        case 18: f->name = NULL; break;
        case 19: f->of.n = 0; break;
        case 20: f->curve.n = 0; break;
        case 21: if (f->points.n) f->points.p[v % f->points.n].c[0] = x; break;
    }
}
static int fuzz(unsigned n) {
    unsigned ran = 0, refused = 0, packed = 0, not_packed = 0, toned = 0, not_toned = 0;
    for (unsigned i = 0; i < n; i++) {
        uint32_t s = i * 2654435761u + 5;
        Set t;
        bool tiled = next(&s) % 3 == 0;
        set_up(&t, tiled, 1);
        Mem *m = &t.mem;
        Batch b;
        batch_open(&b);
        size_t many = next(&s) % 40;
        uint32_t first = next(&s) % (128 * 127);
        lay(&b, many, first, 0.001f);
        FieldIs is = (FieldIs)(next(&s) % F_KINDS);
        Field f = some_field(m, is, &s, 3);
        for (uint32_t k = next(&s) % 4; k; k--) spoil(&f, &s);
        for (uint32_t k = next(&s) % 3; k; k--) {
            uint32_t at = next(&s);
            float x = (float)odd(&s);
            switch (next(&s) % 18) {
                case 0: if (b.p.n) AT(b.p, at % b.p.n).c[at % 3] = x; break;
                case 1: if (b.n.n) AT(b.n, at % b.n.n).c[at % 3] = x; break;
                case 2: if (b.flat.n) AT(b.flat, at % b.flat.n).c[at % 2] = x; break;
                case 3: if (b.uv.n) AT(b.uv, at % b.uv.n).c[at % 2] = x; break;
                case 4: if (b.part.n) AT(b.part, at % b.part.n) = at << 8; break;
                case 5: if (b.at.n) AT(b.at, at % b.at.n) = at << 8; break;
                case 6: if (b.of.n) AT(b.of, at % b.of.n).v[at % 3] = at; break;
                case 7: b.n.n = 0; break;
                case 8: b.flat.n = 0; break;
                case 9: b.part.n = 0; break;
                case 10: b.of.n = 0; break;
                case 11: b.uv.n /= 2; break;
                case 12: b.at.n = 0; break;
                case 13: b.px = x; break;
                case 14: t.s.tile = x; break;
                case 15: AT(t.s.probes, at % 6).small.side = at; break;
                case 16: t.s.above = (Above){0}; break;
                case 17: t.s.frames.n = 0; t.s.marks.p[0].v.n = at % 50; break;
            }
        }
        Floats out = {0};
        SIZED(m, out, b.p.n);
        if (field_wrong(&f, &b, &t.s)) refused++; else { field_run(&f, &b, &t.s, out); ran++; }
        batch_close(&b);
        // A coat of it, on a few places.
        D3 colours[2] = {{{0., 0.5, 1.}}, {{odd(&s), 0., 1.}}};
        Coat coat = {.color = {.is = (PaintIs)(next(&s) % 5), .field = f, .colours = {colours, 0, 2}}};
        coat.color.colours.n = next(&s) % 3;
        if (next(&s) % 2) coat.mask = &f;
        V3 here[3] = {{{0.f, 0.f, 0.f}}, {{(float)odd(&s), 1.f, 0.f}}, {{0.1f, 0.2f, 0.3f}}}, to[3];
        V3s p = {here, 3, 3}, o = {to, next(&s) % 9 ? 3 : 2, 3};
        uint32_t on = next(&s) % 5;
        if (tone_at((Coats){&coat, 1, 1}, t.s.frames, &t.s.above, NULL, on, p, p, 1, o)) not_toned++; else toned++;
        // And a picture that is not as it says, or of numbers that are none.
        V3s px = {0};
        size_t side = next(&s) % 12, says = next(&s) % 4 ? side : (size_t)1 << (next(&s) % 60);
        for (size_t k = 0; k < side * side; k++) {
            V3 r = real3(&s);
            float x = (float)odd(&s);
            PUSH(m, px, v3(r.c[0] * 255.f, r.c[1] < 0.8f ? 9.f : x, r.c[2] * 400.f - 90.f));
        }
        Bytes file = {0};
        PictureOf as = (PictureOf)(next(&s) % 3);
        if (bc_dds(m, px, says, as, 1, &file)) packed++; else not_packed++;
        set_down(&t);
    }
    printf("%u spoilt fields: %u worked out, %u refused; coats %u and %u; pictures %u and %u\n", n, ran, refused, toned, not_toned, packed, not_packed);
    return !(ran && refused && toned && not_toned && packed && not_packed);
}

typedef struct { const Set *t; uint64_t h; int bad; } Painter;
/// Plates: numbers from 0 to 1 whatever is asked, the same on a sheet that is laid again, and cracks that take as much room as was said.
static int plates(void) {
    Mem m;
    mem_open(&m);
    enum { MANY = 40000 };
    V3s p = {0}, q = {0};
    Floats own = {0}, crack = {0}, again = {0}, none = {0};
    uint32_t s = 5;
    for (int i = 0; i < MANY; i++) {
        const V3 at = v3(real(&s) * 8.f, real(&s) * 8.f, 0.f);
        PUSH(&m, p, at);
        PUSH(&m, q, add(at, v3(8.f, 0.f, 0.f)));
    }
    SIZED(&m, own, MANY); SIZED(&m, crack, MANY); SIZED(&m, again, MANY); SIZED(&m, none, MANY);
    const Brittle r = {.levels = 1, .seed = 3, .by = {1.f, 1.f, 1.f}, .size = 1.f, .wide = .05f, .share = 1.f, .px = .001f};
    const Wrap tile = {{8, 8, 0}};
    noise_plates(p, r, tile, own, crack);
    noise_plates(q, r, tile, again, none);
    double all = 0.;
    for (int i = 0; i < MANY; i++) {
        if (!(AT(own, i) >= 0.f && AT(own, i) <= 1.f && AT(crack, i) >= 0.f && AT(crack, i) <= 1.f)) { printf("BAD plates: %g and %g\n", (double)AT(own, i), (double)AT(crack, i)); return 1; }
        if (fabsf(AT(own, i) - AT(again, i)) > .02f && AT(crack, i) == 0.f && AT(none, i) == 0.f) { printf("BAD plates: a tile's other end is another\n"); return 1; }
        all += (double)AT(crack, i) / (double)MANY;
    }
    if (!(all > .01 && all < .3)) { printf("BAD plates: %g of all is crack\n", all); return 1; }
    Brittle whole = r;
    whole.share = 0.f;
    noise_plates(p, whole, tile, own, none);
    for (int i = 0; i < MANY; i++) if (AT(none, i) > 0.f) { printf("BAD plates: cracks where none were asked\n"); return 1; }
    mem_close(&m);
    return 0;
}
static void *paint(void *of) {
    Painter *p = of;
    Mem m;
    mem_open(&m);
    Batch b;
    batch_open(&b);
    uint32_t s = 5;
    Field f = field_op(&m, ADD, (Field){.is = F_NOISE, .noise = p->t->kept}, some_field(&m, F_WAVE, &s, 2));
    Floats out = {0};
    SIZED(&m, out, 128);
    for (int again = 0; again < 2; again++) for (uint32_t row = 0; row < 128; row++) { lay(&b, 128, row * 128, 0.001f); field_run(&f, &b, &p->t->s, out); p->h = hashed(p->h, out.p, out.n * sizeof(float)); }
    p->bad = packs(64, 4, &p->h) || tones(p->t, 2000, 4, &p->h);
    batch_close(&b);
    mem_close(&m);
    return NULL;
}
static int race(unsigned n) {
    Painter p[16] = {0};
    pthread_t t[16];
    Set set;
    if (n > 16) n = 16;
    set_up(&set, false, 4);
    for (unsigned i = 0; i < n; i++) { p[i].t = &set; if (pthread_create(&t[i], NULL, paint, &p[i])) return 1; }
    for (unsigned i = 0; i < n; i++) pthread_join(t[i], NULL);
    bool same = worked_bytes(set.w) == 128 * (128 * 4 + 24 + 48);
    for (unsigned i = 0; i < n; i++) same &= !p[i].bad && p[i].h == p[0].h;
    set_down(&set);
    printf("%u painters at once: %s\n", n, same ? "all the same" : "NOT THE SAME");
    return !same;
}

/// Wet paint mixes as pigments do, and none of it as light does.
/// Numbers of a place as it was before what it is on was turned and moved.
static int there(void) {
    Set t;
    set_up(&t, false, 1);
    Batch b;
    batch_open(&b);
    lay(&b, 5, 0, .001f);
    const D3 at = d3(.4, -.3, 1.), rot = d3(20., 35., -50.);
    const Xf put = xf_at(at, rot);
    Floats out = {0};
    int bad = 0;
    for (size_t i = 0; i < b.p.n; i++) { const float a = -2.f + (float)i; b.p.p[i] = xf_point(&put, v3(.1f * cosf(a), .1f * sinf(a), .2f)); }
    for (uint32_t k = 0; k < 5; k++) {
        const Field f = {.is = F_THERE, .k = k, .p = at, .q = rot};
        SIZED(&t.mem, out, b.p.n);
        bad |= field_wrong(&f, &b, &t.s) != NULL;
        field_run(&f, &b, &t.s, out);
        for (size_t i = 0; i < out.n; i++) {
            const float a = -2.f + (float)i, is[5] = {.1f * cosf(a), .1f * sinf(a), .2f, .1f, a * 57.29578f};
            if (fabsf(out.p[i] - SPOT(is, k)) > (k == 4 ? 1e-2f : 1e-5f)) { printf("number %u of a turned place: %g, not %g\n", k, (double)out.p[i], (double)SPOT(is, k)); bad = 1; }
        }
    }
    batch_close(&b);
    set_down(&t);
    return bad;
}
static int wet(void) {
    const V3 yellow = v3(.8f, .6f, .03f), blue = v3(.03f, .1f, .6f), dry = coat_wet(yellow, blue, .5f, 0.f), is = coat_wet(yellow, blue, .5f, .5f), none = coat_wet(yellow, blue, 0.f, 1.f), same = coat_wet(blue, blue, .7f, .6f);
    int bad = 0;
    for (int k = 0; k < 3; k++) {
        bad |= fabsf(dry.c[k] - (yellow.c[k] + blue.c[k]) * .5f) > 1e-6f || none.c[k] != yellow.c[k] || fabsf(same.c[k] - blue.c[k]) > 1e-5f;
        for (int i = 0; i < 40; i++) { const V3 at = coat_wet(yellow, blue, (float)(i % 8) / 7.f, (float)(i / 8) / 4.f); bad |= !(at.c[k] >= 0.f && at.c[k] <= 1.f); }
    }
    // Blue into yellow is green, not gray.
    bad |= !(is.c[1] > is.c[0] * 1.3f && is.c[1] > is.c[2] * 1.3f) || dry.c[1] > dry.c[0];
    if (bad) printf("paint does not mix as paint: %g %g %g\n", (double)is.c[0], (double)is.c[1], (double)is.c[2]);
    return bad;
}
int main(int n, char **arg) {
    if (n > 1 && !strcmp(arg[1], "all")) return plates() || wet() || there() || all();
    if (n > 2 && !strcmp(arg[1], "fuzz")) return fuzz((unsigned)atoi(arg[2]));
    if (n > 2 && !strcmp(arg[1], "race")) return race((unsigned)atoi(arg[2]));
    return 2;
}

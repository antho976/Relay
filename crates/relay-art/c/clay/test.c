// Clay by itself.
//   test made <n>    n made up clays, on one thread and on several: the same to the last bit, closed, its points on the distance asked for, marks
//                    from 0 to 1; it prints a number of what came out, the same for every compiler
//   test known       what is known beforehand: a ball's size, a limb's, a cut, a mirror image, a groove as deep as asked, a pull that goes where it was told
//   test shaped 1    broad forms laid on: as high as asked, gone at their rim, a step whose higher side is the one named, a thin leaf whole; a bulge without a cone
//   test looks 1     made for a look alone, whole and close up: coarse, cut to the frame, and the same form
//   test fuzz <n>    the same with numbers that are none, endless, nothing or huge: made or refused with a reason
//   test race <n>    n threads that each make clay at once
//   test time        one with thirty thousand strokes, the processor time each part of it takes
// run: made 24
// run: known
// run: shaped 1
// run: looks 1
// run: fuzz 100
// threads: race 3
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "clay/clay.h"
#include "solid/in.h"
#include "tex/field.h"

typedef struct { uint32_t s; bool odd; Mem *mem; } Luck;
static uint32_t next(Luck *g) { g->s = g->s * 1664525u + 1013904223u; return g->s >> 8; }
static float from(Luck *g, float a, float b) {
    static const float ODD[] = {0.f, -0.f, NAN, INFINITY, -INFINITY, 1e30f, -1e30f, 1e-30f, -1.f, 1e6f};
    float x = (float)next(g) / 16777216.f;
    if (g->odd && next(g) % 24 == 0) return ODD[next(g) % 10];
    return a + (b - a) * x;
}
/// Numbers drawn one after another: as arguments of one call each compiler has an order of its own.
static V3 among(Luck *g, const float (*r)[2]) { V3 p; for (int k = 0; k < 3; k++) p.c[k] = from(g, r[k][0], r[k][1]); return p; }
static V3 spot(Luck *g, float r) { V3 p; for (int k = 0; k < 3; k++) p.c[k] = from(g, -r, r); return p; }
static void plain(ClayStep *s) { for (int k = 0; k < 3; k++) { s->ways[k] = v3(0.f, 0.f, 0.f); s->ways[k].c[k] = 1.f; } }
static Why numbers(void *of, Mem *mem, const Net *n, V3s normals, const struct Field *const *fields, size_t many, float cell, unsigned threads, Floats *out) {
    (void)of; (void)normals; (void)fields; (void)many; (void)cell; (void)threads;
    SIZED(mem, out[0], n->p.n);
    for (size_t i = 0; i < n->p.n; i++) out[0].p[i] = n->p.p[i].c[2] > 0.f ? 1.f : 0.f;
    return NULL;
}
static const struct SculptNeeds NEEDS = {.numbers = numbers};
static ClayStep step(Luck *g, int kind) {
    static const char *const NAMES[] = {NULL, "ear", "fur", "groove"};
    static const Field ANY_;
    ClayStep s = {.join = next(g) % 3 ? -1.f : from(g, 0.f, 0.03f)};
    s.mark = NAMES[next(g) % 4];
    s.seed = next(g);
    plain(&s);
    s.how = next(g) % 5 ? CLAY_JOIN : CLAY_CUT;
    switch (kind) {
        case 0: s.is = CLAY_BALL; { V3 p = spot(g, 0.08f); PUSH(g->mem, s.at, p); V3 r = among(g, (const float[3][2]){{0.02f, 0.06f}, {0.02f, 0.06f}, {0.02f, 0.06f}}); PUSH(g->mem, s.by, r); } break;
        case 1: {
            s.is = CLAY_LIMB;
            for (uint32_t i = 0, n = 2 + next(g) % 4; i < n; i++) { V3 p = spot(g, 0.1f); PUSH(g->mem, s.at, p); V3 r = among(g, (const float[3][2]){{0.008f, 0.03f}, {0.008f, 0.03f}, {-40.f, 40.f}}); PUSH(g->mem, s.by, r); }
            if (next(g) % 3 == 0) { s.strands = 3 + next(g) % 6; s.deep = 0.002f; }
            break;
        }
        case 2: {
            s.is = CLAY_FLAP; s.thick = from(g, 0.006f, 0.012f); s.how = CLAY_JOIN;
            V3 c = spot(g, 0.05f);
            for (int i = 0; i < 7; i++) { float a = (float)i * 0.8976f, r = from(g, 0.03f, 0.05f); V3 p = add(c, v3(cosf(a) * r, sinf(a) * r, from(g, -0.01f, 0.01f))); PUSH(g->mem, s.at, p); }
            if (next(g) % 2) { V3 p = add(c, v3(0.f, 0.f, 0.015f)); PUSH(g->mem, s.more, p); }
            break;
        }
        case 3: s.is = CLAY_LINE; s.cast = next(g) % 2; s.taper = 0.3f; s.wide = (ClaySpan){0.003f, 0.004f}; { float h = from(g, -0.002f, 0.002f); s.high = (ClaySpan){h, h}; } for (int i = 0; i < 4; i++) { V3 p = spot(g, 0.03f); PUSH(g->mem, s.at, p); } break;
        case 4: case 5:
            s.is = kind == 4 ? CLAY_STROKES : CLAY_LOCKS; s.n = 40; s.wide = (ClaySpan){0.002f, 0.004f}; s.length = (ClaySpan){next(g) % 4 ? 0.01f : 0.f, 0.02f}; s.lift = 0.2f; s.spread = 30.f; s.patchy = from(g, 0.f, 0.5f);
            s.high = kind == 5 ? (ClaySpan){0.0015f, 0.002f} : (ClaySpan){-0.0015f, 0.001f}; s.curl = from(g, 0.f, 20.f);
            if (next(g) % 2) { V3 p = spot(g, 0.1f), w = spot(g, 1.f); PUSH(g->mem, s.at, p); PUSH(g->mem, s.by, w); }
            if (next(g) % 3 == 0) s.where = &ANY_;
            break;
        case 8: s.is = CLAY_SWELL; s.cast = next(g) % 2; s.taper = from(g, 0.f, 0.5f); s.wide.lo = s.wide.hi = from(g, 0.01f, 0.03f); s.high.lo = s.high.hi = from(g, -0.006f, 0.006f); for (uint32_t i = 0, n = 1 + next(g) % 4; i < n; i++) { V3 p = spot(g, 0.03f); PUSH(g->mem, s.at, p); } if (next(g) % 2) { V3 p = spot(g, 0.06f); PUSH(g->mem, s.more, p); } break;
        case 6: s.is = CLAY_SOFTEN; { V3 p = spot(g, 0.08f), r = among(g, (const float[3][2]){{0.02f, 0.05f}, {0.001f, 0.004f}, {0.f, 0.f}}); PUSH(g->mem, s.at, p); PUSH(g->mem, s.by, r); } break;
        default: s.is = CLAY_PULL; s.reach = next(g) % 2 ? from(g, 0.05f, 0.1f) : 0.f; for (int i = 0; i < 3; i++) { V3 p = spot(g, 0.1f), q = add(p, spot(g, 0.01f)); PUSH(g->mem, s.at, p); PUSH(g->mem, s.by, q); } break;
    }
    return s;
}
static Clay made_up(Luck *g) {
    Clay c = {.fine = g->odd && next(g) % 6 == 0 ? from(g, 0.001f, 0.004f) : next(g) % 2 ? 0.0021f : 0.003f};
    PUSH(g->mem, c.steps, step(g, 0));
    c.steps.p[0].how = CLAY_JOIN;
    bool open = false;
    for (uint32_t i = 0, n = 2 + next(g) % 6; i < n; i++) {
        if (next(g) % 6 == 0 && !open) { PUSH(g->mem, c.steps, (ClayStep){.is = CLAY_OPEN}); open = true; ClayStep in = step(g, (int)(next(g) % 2)); in.how = CLAY_JOIN; PUSH(g->mem, c.steps, in); }
        else if (open && next(g) % 2) { ClayStep end = {.is = CLAY_CLOSE, .how = next(g) % 3 ? CLAY_JOIN : CLAY_CUT}; end.join = from(g, 0.f, 0.01f); PUSH(g->mem, c.steps, end); open = false; }
        ClayStep s = step(g, (int)(next(g) % 9));
        PUSH(g->mem, c.steps, s);
    }
    if (open) PUSH(g->mem, c.steps, (ClayStep){.is = CLAY_CLOSE});
    return c;
}
static uint64_t told(const Mesh *m) {
    uint64_t h = 1469598103934665603u;
    #define ON(list) for (size_t b = 0; b < (list).n * sizeof *(list).p; b++) h = (h ^ ((const uint8_t *)(list).p)[b]) * 1099511628211u
    ON(m->at); ON(m->corners);
    for (size_t l = 0; l < m->layers.n; l++) if (m->layers.p[l].data.kind == OF_F32) ON(m->layers.p[l].data.f32);
    #undef ON
    return h;
}
static void stop(const char *what, uint32_t which) { printf("%s, at %u\n", what, which); exit(1); }
static void sound(Mem *mem, const Mesh *m, uint32_t which) {
    for (size_t i = 0; i < m->at.n; i++) for (int k = 0; k < 3; k++) if (!isfinite(m->at.p[i].c[k])) stop("a point that is nowhere", which);
    Net n = net_bare(mem, m);
    V3 where;
    if (!net_closed(&n, 1, &where)) stop("it has a hole", which);
    // Each side goes one way along an edge and once: no two sheets on one.
    Seen s;
    seen_open(&s, mem, n.tris.n * 3);
    for (size_t f = 0; f < n.tris.n; f++) for (int e = 0; e < 3; e++) { uint32_t a = n.tris.p[f].v[e], b = n.tris.p[f].v[(e + 1) % 3]; uint32_t *at = solid_seen(&s, (uint64_t)a << 32 | b); if (*at != UINT32_MAX) stop("an edge two faces go along", which); *at = 1; }
    for (size_t l = 0; l < m->layers.n; l++) if (m->layers.p[l].data.kind == OF_F32 && !strncmp(m->layers.p[l].name, "mark:", 5)) for (size_t i = 0; i < m->layers.p[l].data.f32.n; i++) { float v = m->layers.p[l].data.f32.p[i]; if (!(v >= 0.f && v <= 1.f)) stop("a mark past 1", which); }
}
static uint64_t one(uint32_t seed, bool odd, bool twice) {
    Mem mem;
    mem_open(&mem);
    Luck g = {.s = seed * 7919u + 13u, .odd = odd, .mem = &mem};
    Clay c = made_up(&g);
    Makers by = {.threads = 1, .sculpt = &NEEDS};
    Mesh a = {0}, b = {0};
    Why why = clay_made(&mem, &c, &by, &a);
    uint64_t h = why ? strlen(why) : told(&a);
    if (why && !odd && strcmp(why, "nothing is left of it") && !strstr(why, "meets nothing") && !strstr(why, "find no skin") && !strstr(why, "lies on the line") && !strstr(why, "off the form")) stop(why, seed);
    if (!why && !odd) sound(&mem, &a, seed);
    if (twice) { by.threads = 5; Why again = clay_made(&mem, &c, &by, &b); if (!why != !again || (!why && told(&b) != h)) stop("several threads made another", seed); }
    mem_close(&mem);
    return h;
}
static Mesh sure(Mem *mem, const Clay *c) { Makers by = {.threads = 4, .sculpt = &NEEDS}; Mesh m = {0}; Why why = clay_made(mem, c, &by, &m); if (why) stop(why, 0); sound(mem, &m, 0); return m; }
static void near_(const char *what, float is, float want, float by) { if (!(fabsf(is - want) <= by)) { printf("%s is %.6f, not %.6f\n", what, (double)is, (double)want); exit(1); } }
static ClayStep round_(Mem *mem, V3 at, V3 r) { ClayStep s = {.is = CLAY_BALL, .join = 0.f}; plain(&s); PUSH(mem, s.at, at); PUSH(mem, s.by, r); return s; }
static float reach_(const Mesh *m, V3 way) { float far = -1e9f; for (size_t i = 0; i < m->at.n; i++) far = mostf(far, dot(m->at.p[i], way)); return far; }
/// The most two faces beside each other turn, in degrees.
static float turns(Mem *mem, const Mesh *m) {
    Net n = net_bare(mem, m);
    Around a = net_round(mem, &n);
    V3s ways = net_normals(mem, &n, &a, 1);
    float most_ = 0.f;
    for (size_t f = 0; f < n.tris.n; f++) for (int k = 0; k < 3; k++) most_ = mostf(most_, 1.f - dot(ways.p[n.tris.p[f].v[k]], ways.p[n.tris.p[f].v[(k + 1) % 3]]));
    return acosf(1.f - most_) * 57.29578f;
}
/// Rings on a limb that bends and grows thinner; ridges across a line drawn deep on it, round a bend, its ends and where strokes lie over it: each was
/// there once. And a body with needles for triangles, whose edges came out in dashes.
static void level(Mem *mem) {
    Clay c = {.fine = 0.0004f};
    ClayStep limb = {.is = CLAY_LIMB, .join = -1.f}, line = {.is = CLAY_LINE, .cast = true, .taper = 0.5f, .wide = {0.012f, 0.012f}, .high = {-0.002f, -0.002f}};
    plain(&limb);
    plain(&line);
    static const float AT_[4][4] = {{-0.07f, -0.05f, 0.016f, 0.018f}, {-0.03f, -0.015f, 0.031f, 0.027f}, {0.034f, 0.004f, 0.037f, 0.03f}, {0.082f, 0.014f, 0.028f, 0.02f}}, ON[5][2] = {{0.008f, 0.026f}, {-0.002f, 0.015f}, {-0.01f, 0.003f}, {-0.017f, -0.008f}, {-0.0175f, -0.018f}};
    for (int i = 0; i < 4; i++) { PUSH(mem, limb.at, v3(AT_[i][0], AT_[i][1], 0.f)); PUSH(mem, limb.by, v3(AT_[i][2], AT_[i][3], 0.f)); }
    for (int i = 0; i < 5; i++) PUSH(mem, line.at, v3(ON[i][0], ON[i][1], 0.f));
    PUSH(mem, c.steps, limb);
    Mesh m = sure(mem, &c);
    if (turns(mem, &m) > 4.f) stop("a limb is not smooth", (int)turns(mem, &m));
    PUSH(mem, c.steps, line);
    m = sure(mem, &c);
    if (turns(mem, &m) > 6.f) stop("a line drawn is not smooth", (int)turns(mem, &m));
    // One that turns back within its own width, and one that crosses itself: a slit between the arms, a step where they met.
    static const float BACK[2][5][2] = {{{-0.05f, 0.03f}, {0.04f, 0.015f}, {-0.04f, 0.f}, {0.04f, -0.015f}, {-0.05f, -0.03f}}, {{-0.05f, 0.05f}, {0.05f, -0.05f}, {0.06f, 0.f}, {0.05f, 0.05f}, {-0.05f, -0.05f}}};
    for (int k = 0; k < 2; k++) {
        Clay g = {.fine = 0.0008f};
        ClayStep on = line;
        on.at = (V3s){0};
        on.wide = (ClaySpan){0.014f, 0.014f};
        on.high = k ? (ClaySpan){-0.003f, -0.003f} : (ClaySpan){0.004f, 0.004f};
        for (int i = 0; i < 5; i++) PUSH(mem, on.at, v3(BACK[k][i][0], BACK[k][i][1], 0.f));
        PUSH(mem, g.steps, round_(mem, v3(0.f, 0.f, 0.f), v3(0.1f, 0.1f, 0.04f)));
        PUSH(mem, g.steps, on);
        m = sure(mem, &g);
        if (turns(mem, &m) > 20.f) stop("a line that comes near itself is not smooth", (int)turns(mem, &m));
    }
    // A bar of twelve sides, long and cut in needles.
    V3s p = {0};
    Tris t = {0};
    enum { SIDES = 12 };
    for (int e = 0; e < 2; e++) for (int i = 0; i < SIDES; i++) { float a = (float)i * TAU32 / (float)SIDES + 0.1f; PUSH(mem, p, v3(cosf(a) * 0.01f, e ? 0.15f : -0.15f, sinf(a) * 0.01f)); }
    PUSH(mem, p, v3(0.f, -0.15f, 0.f));
    PUSH(mem, p, v3(0.f, 0.15f, 0.f));
    for (uint32_t i = 0; i < SIDES; i++) {
        uint32_t j = (i + 1) % SIDES;
        PUSH(mem, t, ((Tri){{i, i + SIDES, j}})); PUSH(mem, t, ((Tri){{j, i + SIDES, j + SIDES}})); PUSH(mem, t, ((Tri){{2 * SIDES, i, j}})); PUSH(mem, t, ((Tri){{2 * SIDES + 1, j + SIDES, i + SIDES}}));
    }
    Mesh bar = mesh_of_tris(mem, p, t);
    Clay b = {.fine = 0.0005f};
    PUSH(mem, b.steps, ((ClayStep){.is = CLAY_BODY, .body = &bar}));
    m = sure(mem, &b);
    for (size_t i = 0; i < m.at.n; i++) {
        V3 q = m.at.p[i];
        float far = -1.f;
        for (int k = 0; k < SIDES; k++) { float a = ((float)k + 0.5f) * TAU32 / (float)SIDES + 0.1f; far = mostf(far, q.c[0] * cosf(a) + q.c[2] * sinf(a)); }
        if (fabsf(q.c[1]) < 0.148f) near_("a point on a bar's sides", far, 0.01f * cosf(TAU32 / 24.f), 5e-5f);
    }
}
static void known(void) {
    Mem mem;
    mem_open(&mem);
    Clay c = {.fine = 0.001f};
    PUSH(&mem, c.steps, round_(&mem, v3(0.f, 0.f, 0.f), v3(0.05f, 0.05f, 0.05f)));
    Mesh m = sure(&mem, &c);
    for (size_t i = 0; i < m.at.n; i++) near_("a ball's point from its middle", len(m.at.p[i]), 0.05f, 1e-4f);
    Net n = net_bare(&mem, &m);
    near_("a ball's volume", net_volume(&n, 1) / (4.18879f * 0.05f * 0.05f * 0.05f), 1.f, 0.002f);
    // A groove round it, a millimetre deep at its middle; and a ridge.
    for (int up = 0; up < 2; up++) {
        Clay g = {.fine = 0.0004f};
        PUSH(&mem, g.steps, c.steps.p[0]);
        ClayStep s = {.is = CLAY_LINE, .cast = true, .wide = {0.003f, 0.003f}, .high = up ? (ClaySpan){0.001f, 0.001f} : (ClaySpan){-0.001f, -0.001f}, .mark = "line"};
        plain(&s);
        for (int i = -2; i <= 2; i++) PUSH(&mem, s.at, v3((float)i * 0.01f, 0.f, 0.f));
        PUSH(&mem, g.steps, s);
        m = sure(&mem, &g);
        float deep = 0.05f, seen = 0.f, before = 0.f;
        const Layer *l = mesh_layer(&m, "mark:line");
        if (!l) stop("no mark was left", 0);
        for (size_t i = 0; i < m.at.n; i++) if (fabsf(m.at.p[i].c[1]) < 0.0003f && fabsf(m.at.p[i].c[0]) < 0.01f && m.at.p[i].c[2] > 0.f) { deep = up ? mostf(deep, len(m.at.p[i])) : leastf(deep, len(m.at.p[i])); seen = mostf(seen, l->data.f32.p[i]); }
        for (size_t i = 0; i < m.at.n; i++) if (m.at.p[i].c[2] < -0.01f) before = mostf(before, l->data.f32.p[i]);
        near_("how far a line goes in", deep, up ? 0.0509f : 0.0491f, 0.00015f);
        if (!(seen > 0.7f)) stop("a line is not where it was marked", 0);
        near_("its mark on the other side", before, 0.f, 0.f);
    }
    // Along x a limb of two radii; the thinner of them towards ways[2].
    Clay l = {.fine = 0.001f};
    ClayStep s = {.is = CLAY_LIMB};
    plain(&s);
    PUSH(&mem, s.at, v3(-0.05f, 0.f, 0.f)); PUSH(&mem, s.at, v3(0.05f, 0.f, 0.f)); PUSH(&mem, s.by, v3(0.02f, 0.01f, 0.f)); PUSH(&mem, s.by, v3(0.02f, 0.01f, 0.f));
    PUSH(&mem, l.steps, s);
    m = sure(&mem, &l);
    near_("a limb across", reach_(&m, v3(0.f, 1.f, 0.f)), 0.02f, 2e-4f);
    near_("a limb through", reach_(&m, v3(0.f, 0.f, 1.f)), 0.01f, 2e-4f);
    near_("a limb's end", reach_(&m, v3(1.f, 0.f, 0.f)), 0.065f, 3e-4f);
    level(&mem);
    // Cut, and a pull of one end that leaves the other.
    ClayStep cut = round_(&mem, v3(0.06f, 0.f, 0.f), v3(0.02f, 0.03f, 0.03f));
    cut.how = CLAY_CUT;
    PUSH(&mem, l.steps, cut);
    m = sure(&mem, &l);
    near_("what a cut leaves", reach_(&m, v3(1.f, 0.f, 0.f)), 0.0435f, 0.002f);
    ClayStep pull = {.is = CLAY_PULL};
    PUSH(&mem, pull.at, v3(-0.065f, 0.f, 0.f)); PUSH(&mem, pull.by, v3(-0.08f, 0.f, 0.f)); PUSH(&mem, pull.at, v3(0.04f, 0.f, 0.f)); PUSH(&mem, pull.by, v3(0.04f, 0.f, 0.f));
    PUSH(&mem, l.steps, pull);
    m = sure(&mem, &l);
    near_("where a pull goes", -reach_(&m, v3(-1.f, 0.f, 0.f)), -0.08f, 6e-4f);
    // What was pulled takes strokes and is melted into as before.
    PUSH(&mem, l.steps, round_(&mem, v3(0.f, 0.f, 0.03f), v3(0.02f, 0.02f, 0.02f)));
    m = sure(&mem, &l);
    near_("a ball on what was pulled", reach_(&m, v3(0.f, 0.f, 1.f)), 0.05f, 2e-4f);
    near_("and that is still pulled", -reach_(&m, v3(-1.f, 0.f, 0.f)), -0.08f, 8e-4f);
    mem_close(&mem);
}
static ClayStep drawn_(Mem *mem, ClayIs is, float wide, float high, const float (*at)[2], int n) {
    ClayStep s = {.is = is, .cast = true, .taper = 0.35f, .wide = {wide, wide}, .high = {high, high}};
    plain(&s);
    for (int i = 0; i < n; i++) PUSH(mem, s.at, v3(at[i][0], at[i][1], 0.f));
    return s;
}
/// How far the skin stands out of a ball of 50 mm over the place (x, y).
static float stands(const Mesh *m, float x, float y) {
    float near = 1e9f, out = 0.f;
    for (size_t i = 0; i < m->at.n; i++) { const V3 p = m->at.p[i]; const float d = hypotf(p.c[0] - x, p.c[1] - y); if (p.c[2] > 0.f && d < near) { near = d; out = len(p) - 0.05f; } }
    return out;
}
static const char *refused_(Mem *mem, const Clay *c) { Makers by = {.threads = 2, .sculpt = &NEEDS}; Mesh m; Why why = clay_made(mem, c, &by, &m); return why ? why : "made"; }
static void shaped(void) {
    Mem mem;
    mem_open(&mem);
    Clay ball_ = {.fine = 0.0006f};
    PUSH(&mem, ball_.steps, round_(&mem, v3(0.f, 0.f, 0.f), v3(0.05f, 0.05f, 0.05f)));
    static const float ONE[1][2] = {{0.f, 0.f}}, LINE[3][2] = {{-0.02f, 0.f}, {0.f, 0.f}, {0.02f, 0.f}}, BACK[3][2] = {{0.02f, 0.f}, {0.f, 0.f}, {-0.02f, 0.f}};
    // One place: a hill, or a hollow, as high as asked, all gone where it is said to be, and without a rim.
    for (int up = 0; up < 2; up++) {
        Clay c = {.fine = ball_.fine};
        PUSH(&mem, c.steps, ball_.steps.p[0]);
        const float high = up ? 0.004f : -0.004f;
        PUSH(&mem, c.steps, drawn_(&mem, CLAY_SWELL, 0.02f, high, ONE, 1));
        Mesh m = sure(&mem, &c);
        near_("a hill's top", stands(&m, 0.f, 0.f), high, 2e-4f);
        near_("beside it", stands(&m, 0.021f, 0.f), 0.f, 1e-4f);
        if (turns(&mem, &m) > 4.f) stop("a hill has a rim", (int)turns(&mem, &m));
    }
    // Along places: high in the middle, run out at both ends.
    Clay l = {.fine = ball_.fine};
    PUSH(&mem, l.steps, ball_.steps.p[0]);
    PUSH(&mem, l.steps, drawn_(&mem, CLAY_SWELL, 0.012f, 0.003f, LINE, 3));
    Mesh m = sure(&mem, &l);
    near_("a swelling's middle", stands(&m, 0.f, 0.f), 0.003f, 2e-4f);
    if (!(stands(&m, 0.02f, 0.f) < 0.0015f)) stop("a swelling does not run out at its end", 0);
    if (turns(&mem, &m) > 8.f) stop("a swelling is not smooth", (int)turns(&mem, &m));
    // A step: the side that was named stands up, the other does not, whichever way the line is written.
    for (int k = 0; k < 4; k++) {
        const float side = k & 1 ? -1.f : 1.f;
        Clay c = {.fine = ball_.fine};
        PUSH(&mem, c.steps, ball_.steps.p[0]);
        ClayStep s = drawn_(&mem, CLAY_SWELL, 0.016f, 0.003f, k & 2 ? BACK : LINE, 3);
        PUSH(&mem, s.more, v3(0.f, side * 0.015f, 0.f));
        PUSH(&mem, c.steps, s);
        m = sure(&mem, &c);
        float most_ = 0.f;
        for (int i = 3; i < 12; i++) most_ = mostf(most_, stands(&m, 0.f, side * 0.001f * (float)i));
        near_("a step", most_, 0.003f, 3.5e-4f);
        if (!(stands(&m, 0.f, side * 0.006f) > 0.002f)) stop("a step's higher side is not higher", (uint32_t)k);
        if (!(stands(&m, 0.f, side * -0.005f) < 1e-4f)) stop("a step's lower side is not lower", (uint32_t)k);
    }
    // A leaf 3 mm thick: a hollow of 2 mm goes in on the side it is drawn on, not through, and the other side stays.
    Clay leaf = {.fine = 0.0005f};
    PUSH(&mem, leaf.steps, round_(&mem, v3(0.f, 0.f, 0.f), v3(0.06f, 0.06f, 0.0015f)));
    const float flat = -reach_(&(Mesh){.at = sure(&mem, &leaf).at}, v3(0.f, 0.f, -1.f));
    PUSH(&mem, leaf.steps, drawn_(&mem, CLAY_SWELL, 0.02f, -0.002f, LINE, 3));
    m = sure(&mem, &leaf);
    near_("a leaf's other side", -reach_(&m, v3(0.f, 0.f, -1.f)), flat, 1e-4f);
    float in = 1.f, under = 1e9f;
    for (size_t i = 0; i < m.at.n; i++) if (hypotf(m.at.p[i].c[0], m.at.p[i].c[1]) < 0.001f) { if (m.at.p[i].c[2] > -0.0012f) in = leastf(in, m.at.p[i].c[2]); under = leastf(under, m.at.p[i].c[2]); }
    if (!(in < 0.0002f) || !(under < -0.0013f)) stop("a leaf was cut through, or not at all", 0);
    // A flap raised in its middle is a dome there, not a cone.
    Clay ear = {.fine = 0.0006f};
    ClayStep f = {.is = CLAY_FLAP, .thick = 0.006f};
    plain(&f);
    for (int i = 0; i < 10; i++) PUSH(&mem, f.at, v3(0.04f * cosf((float)i * TAU32 / 10.f), 0.04f * sinf((float)i * TAU32 / 10.f), 0.f));
    PUSH(&mem, f.more, v3(0.f, 0.f, 0.012f));
    PUSH(&mem, ear.steps, f);
    m = sure(&mem, &ear);
    float top = -1.f, by = -1.f;
    for (size_t i = 0; i < m.at.n; i++) { const float d = hypotf(m.at.p[i].c[0], m.at.p[i].c[1]); if (d < 0.0008f) top = mostf(top, m.at.p[i].c[2]); if (fabsf(d - 0.004f) < 0.0004f) by = mostf(by, m.at.p[i].c[2]); }
    near_("a bulge's top", top, 0.015f, 3e-4f);
    if (!(top - by < 0.0004f)) stop("a bulge comes to a point", (int)((top - by) * 1e6f));
    // One place drawn is a dot, and what lies far off all there is, or behind nothing, is told by its number.
    Clay dot_ = {.fine = 0.0004f};
    PUSH(&mem, dot_.steps, ball_.steps.p[0]);
    PUSH(&mem, dot_.steps, drawn_(&mem, CLAY_LINE, 0.004f, 0.002f, ONE, 1));
    m = sure(&mem, &dot_);
    near_("a dot", stands(&m, 0.f, 0.f), 0.002f, 2e-4f);
    static const float OFF[2][2] = {{0.3f, 0.f}, {0.32f, 0.f}};
    for (int k = 0; k < 4; k++) {
        Clay c = {.fine = 0.001f};
        PUSH(&mem, c.steps, ball_.steps.p[0]);
        ClayStep s = drawn_(&mem, k & 1 ? CLAY_SWELL : CLAY_LINE, 0.01f, 0.002f, OFF, 2);
        s.cast = k & 2;
        s.n = 7;
        PUSH(&mem, c.steps, s);
        const char *why = refused_(&mem, &c);
        if (!strstr(why, " 7, from (0.300") || !strstr(why, k & 2 ? "meets nothing" : "off the form")) stop(why, (uint32_t)k);
    }
    // Pulled as it is seen, and its image in a mirror with it: both ends alike.
    Clay two = {.fine = 0.001f};
    PUSH(&mem, two.steps, round_(&mem, v3(0.f, 0.f, 0.f), v3(0.03f, 0.03f, 0.06f)));
    ClayStep pull = {.is = CLAY_PULL, .cast = true, .boxed = true, .reach = 0.05f, .within = {v3(0.f, 0.f, 0.f), v3(0.f, 0.f, 1.f)}};
    plain(&pull);
    PUSH(&mem, pull.at, v3(0.01f, 0.f, 0.f)); PUSH(&mem, pull.by, v3(0.01f, 0.012f, 0.f)); PUSH(&mem, pull.more, v3(1.f, 0.f, 0.f));
    PUSH(&mem, pull.at, v3(0.01f, 0.f, 0.f)); PUSH(&mem, pull.by, v3(0.01f, 0.012f, 0.f)); PUSH(&mem, pull.more, v3(2.f, 0.f, 0.f));
    PUSH(&mem, two.steps, pull);
    m = sure(&mem, &two);
    float most_[2] = {0.f, 0.f};
    for (size_t i = 0; i < m.at.n; i++) if (fabsf(m.at.p[i].c[2]) > 0.05f) { const int e = m.at.p[i].c[2] < 0.f; most_[e] = mostf(most_[e], m.at.p[i].c[1]); }
    near_("what is pulled in a mirror", most_[1], most_[0], 5e-4f);
    if (!(most_[0] > 0.02f)) stop("a pull seen on a picture moved nothing", (int)(most_[0] * 1e6f));
    // Evened where it is seen: a dot there grows lower, on the skin in front and not at the depth it was written.
    ClayStep even = {.is = CLAY_SOFTEN, .cast = true};
    plain(&even);
    PUSH(&mem, even.at, v3(0.f, 0.f, 0.f)); PUSH(&mem, even.by, v3(0.012f, 0.004f, 0.f)); PUSH(&mem, even.more, v3(1.f, 0.f, 0.f));
    PUSH(&mem, dot_.steps, even);
    m = sure(&mem, &dot_);
    if (!(stands(&m, 0.f, 0.f) < 0.0012f)) stop("what was evened as it is seen stands as before", (int)(stands(&m, 0.f, 0.f) * 1e6f));
    mem_close(&mem);
}
/// A part in ways of its own laid on the skin: at its place, turned as the skin and its front are, as large as said, wherever that is; and a body of
/// its own that runs far into another, without an edge where it is felt no more.
static void laid_(void) {
    Mem mem;
    mem_open(&mem);
    static const float WHERE[3][3] = {{0.f, 0.f, 0.06f}, {0.04f, 0.f, 0.03f}, {-0.02f, 0.03f, -0.05f}};
    for (int k = 0; k < 3; k++) for (int large = 1; large < 3; large++) {
        const V3 out = unit(v3(WHERE[k][0], WHERE[k][1], WHERE[k][2])), side = unit(cross(v3(0.f, 1.f, 0.f), out)), at = mul(out, 0.05f);
        const float size = 0.01f * (float)large;
        Clay c = {.fine = 0.0006f};
        PUSH(&mem, c.steps, round_(&mem, v3(0.f, 0.f, 0.f), v3(0.05f, 0.05f, 0.05f)));
        ClayStep lay = {.is = CLAY_LAY, .thick = size, .spread = 0.4f, .n = 1};
        plain(&lay);
        PUSH(&mem, lay.at, mul(out, 0.055f)); PUSH(&mem, lay.more, add(at, mul(side, 0.02f))); PUSH(&mem, lay.by, v3(0.f, 1.f, 0.f));
        PUSH(&mem, c.steps, lay);
        PUSH(&mem, c.steps, round_(&mem, v3(1.f, 0.f, 0.f), v3(0.4f, 0.4f, 0.5f)));      // ahead of its place, half as high as it is large
        // The step after it is no part of it.
        PUSH(&mem, c.steps, round_(&mem, mul(out, -0.05f), v3(0.01f, 0.01f, 0.01f)));
        Mesh m = sure(&mem, &c);
        const V3 mid = add(at, mul(side, size));
        float most_ = 0.f, far = 0.f;
        for (size_t i = 0; i < m.at.n; i++) { const V3 p = m.at.p[i]; if (len(p) > 0.0503f && dot(p, out) > 0.f) { most_ = mostf(most_, dot(sub(p, at), out)); far = mostf(far, len(sub(p, mid))); } }
        near_("a laid part's height", most_, 0.5f * size, 4e-4f);
        if (!(far < 0.56f * size)) stop("a laid part lies elsewhere", (uint32_t)k);
        near_("what comes after a laid part", reach_(&m, mul(out, -1.f)), 0.06f, 2e-4f);
    }
    Clay c = {.fine = 0.0008f};
    PUSH(&mem, c.steps, round_(&mem, v3(0.f, 0.f, 0.f), v3(0.05f, 0.05f, 0.05f)));
    PUSH(&mem, c.steps, (ClayStep){.is = CLAY_OPEN});
    ClayStep s = {.is = CLAY_LIMB, .join = 0.002f};
    plain(&s);
    for (int i = 0; i < 4; i++) { PUSH(&mem, s.at, v3(0.f, 0.f, 0.03f + 0.02f * (float)i)); PUSH(&mem, s.by, v3(0.015f, 0.015f, 0.f)); }
    PUSH(&mem, c.steps, s);
    PUSH(&mem, c.steps, ((ClayStep){.is = CLAY_CLOSE, .join = 0.025f, .spread = 1.f}));
    Mesh m = sure(&mem, &c);
    if (turns(&mem, &m) > 8.f) stop("a part that runs into a body has a rim", (int)turns(&mem, &m));
    mem_close(&mem);
}
/// For a look alone: coarse and yet the same form; and of a close look only what its frame sees, as high as the whole has it, with strokes, an evened place and a body among it.
static void looks(void) {
    Mem mem;
    mem_open(&mem);
    static const float ONE[1][2] = {{0.f, 0.f}}, TWO[1][2] = {{0.024f, 0.f}};
    Clay c = {.fine = 0.0005f};
    PUSH(&mem, c.steps, round_(&mem, v3(0.f, 0.f, 0.f), v3(0.05f, 0.05f, 0.05f)));
    ClayStep s = drawn_(&mem, CLAY_SWELL, 0.012f, 0.004f, ONE, 1);
    PUSH(&mem, c.steps, s);
    ClayStep even = {.is = CLAY_SOFTEN};
    plain(&even);
    PUSH(&mem, even.at, v3(0.f, 0.f, 0.054f)); PUSH(&mem, even.by, v3(0.01f, 0.003f, 0.f));
    PUSH(&mem, c.steps, even);
    PUSH(&mem, c.steps, drawn_(&mem, CLAY_SWELL, 0.008f, 0.002f, TWO, 1));
    ClayStep pull = {.is = CLAY_PULL, .reach = 0.03f};
    plain(&pull);
    PUSH(&mem, pull.at, v3(-0.05f, 0.f, 0.f)); PUSH(&mem, pull.by, v3(-0.06f, 0.f, 0.f));
    PUSH(&mem, c.steps, pull);
    PUSH(&mem, c.steps, round_(&mem, v3(0.f, 0.04f, 0.02f), v3(0.02f, 0.02f, 0.02f)));
    const Mesh whole = sure(&mem, &c);
    // A frame of 24 mm round the swelling, looked at from above.
    SolidFrame frame = {.n = {{{1.f, 0.f, 0.f}}, {{-1.f, 0.f, 0.f}}, {{0.f, 1.f, 0.f}}, {{0.f, -1.f, 0.f}}}, .d = {-0.012f, -0.012f, -0.012f, -0.012f}};
    const SolidClose close = {.p = &frame, .n = 1, .fine = 0.0006f};
    uint64_t first = 0;
    for (int k = 0; k < 6; k++) {
        const bool near = k > 2;
        Makers by = {.threads = k % 3 == 1 ? 1 : 4, .sculpt = &NEEDS, .look = k % 3 == 2 ? -1.f / 100.f : 0.001f, .close = near ? &close : NULL};
        Mesh m = {0};
        const Why why = clay_made(&mem, &c, &by, &m);
        if (why) stop(why, k);
        if (!m.corners.n || (!near && m.corners.n * 2 > whole.corners.n)) stop("a look is no coarser than the clay itself", (int)m.corners.n);
        for (int i = -4; i <= 4; i++) { const float x = 0.002f * (float)i, a = stands(&m, x, 0.f), b = stands(&whole, x, 0.f); if (fabsf(a - b) > 6e-4f) { printf("%g m from the middle: %g and %g\n", (double)x, (double)a, (double)b); stop("a look shows another form", k); } }
        for (size_t i = 0; near && i < m.at.n; i++) if (fabsf(m.at.p[i].c[0]) > 0.0135f || fabsf(m.at.p[i].c[1]) > 0.0135f) stop("a close look goes on beyond its frame", (int)i);
        uint64_t h = 1;
        for (size_t i = 0; i < m.at.n; i++) for (int d = 0; d < 3; d++) { uint32_t u; memcpy(&u, &m.at.p[i].c[d], 4); h = h * 31 + u; }
        if (k % 3 == 0) first = h; else if (k % 3 == 1 && h != first) stop("a look by one thread is another", k);
    }
    // A body of its own set into a broad one and felt as far as it runs into that: a look has the same soft way over, not an edge where it is felt no more.
    Clay b = {.fine = 0.0008f}, set = {.fine = 0.0008f};
    PUSH(&mem, b.steps, round_(&mem, v3(0.f, 0.f, 0.045f), v3(0.012f, 0.012f, 0.012f)));
    const Mesh knob = sure(&mem, &b);
    PUSH(&mem, set.steps, round_(&mem, v3(0.f, 0.f, 0.f), v3(0.12f, 0.12f, 0.05f)));
    PUSH(&mem, set.steps, (ClayStep){.is = CLAY_OPEN});
    PUSH(&mem, set.steps, ((ClayStep){.is = CLAY_BODY, .body = &knob}));
    PUSH(&mem, set.steps, ((ClayStep){.is = CLAY_CLOSE, .join = 0.08f, .spread = 1.f}));
    const Mesh full = sure(&mem, &set);
    for (int k = 0; k < 2; k++) {
        Makers by = {.threads = 2, .sculpt = &NEEDS, .look = 0.001f, .close = k ? &close : NULL};
        Mesh m = {0};
        const Why why = clay_made(&mem, &set, &by, &m);
        if (why) stop(why, k);
        for (int i = -16; i <= 16; i++) {
            const float x = (k ? 0.0006f : 0.005f) * (float)i, at = stands(&m, x, 0.f), is = stands(&full, x, 0.f);
            if (fabsf(at - is) > 6e-4f) { printf("%g m from the middle: %g and %g\n", (double)x, (double)at, (double)is); stop("a look of what is set in shows another form", k); }
        }
    }
    // Where nothing is, that is said.
    for (int i = 0; i < 4; i++) frame.d[i] = i ? -0.012f : 0.4f;
    frame.d[1] = -0.5f;
    Makers by = {.threads = 2, .sculpt = &NEEDS, .look = 0.001f, .close = &close};
    Mesh m = {0};
    if (!clay_made(&mem, &c, &by, &m)) stop("a close look beside the clay sees something", (int)m.at.n);
    mem_close(&mem);
}
static double now(void) { struct timespec t; clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t); return (double)t.tv_sec + (double)t.tv_nsec * 1e-9; }
static void timed(void) {
    Mem mem;
    mem_open(&mem);
    Clay c = {0};
    PUSH(&mem, c.steps, round_(&mem, v3(0.f, 0.f, 0.1f), v3(0.06f, 0.1f, 0.06f)));
    for (int i = 0; i < 4; i++) {
        ClayStep s = {.is = CLAY_LIMB, .join = 0.02f};
        plain(&s);
        float x = i & 1 ? 0.03f : -0.03f, y = i & 2 ? 0.06f : -0.06f;
        PUSH(&mem, s.at, v3(x, y, 0.08f)); PUSH(&mem, s.at, v3(x, y, 0.04f)); PUSH(&mem, s.at, v3(x, y, 0.f)); PUSH(&mem, s.by, v3(0.02f, 0.02f, 0.f)); PUSH(&mem, s.by, v3(0.013f, 0.013f, 0.f)); PUSH(&mem, s.by, v3(0.012f, 0.012f, 0.f));
        PUSH(&mem, c.steps, s);
    }
    Makers by = {.threads = 6, .sculpt = &NEEDS};
    Mesh m;
    double t = now();
    Why why = clay_made(&mem, &c, &by, &m);
    printf("forms alone: %.2f s of processor time, %zu triangles%s\n", now() - t, m.corners.n / 3, why ? why : "");
    ClayStep s = {.is = CLAY_STROKES, .n = 30000, .wide = {0.0008f, 0.0012f}, .high = {-0.0007f, -0.0004f}, .length = {0.008f, 0.014f}, .spread = 20.f, .mark = "fur"};
    PUSH(&mem, s.at, v3(0.f, 0.f, 0.1f)); PUSH(&mem, s.by, v3(0.f, 1.f, -0.3f));
    PUSH(&mem, c.steps, s);
    t = now(); why = clay_made(&mem, &c, &by, &m);
    printf("and 30000 strokes: %.2f s of processor time, %zu triangles%s\n", now() - t, m.corners.n / 3, why ? why : "");
    s.is = CLAY_LOCKS; s.n = 2000; s.wide = (ClaySpan){0.003f, 0.004f}; s.high = (ClaySpan){0.0015f, 0.002f}; s.length = (ClaySpan){0.02f, 0.03f}; s.lift = 0.2f; s.strands = 5;
    PUSH(&mem, c.steps, s);
    t = now(); why = clay_made(&mem, &c, &by, &m);
    printf("and 2000 tufts: %.2f s of processor time, %zu triangles%s\n", now() - t, m.corners.n / 3, why ? why : "");
    mem_close(&mem);
}
static void *racing(void *of) { for (uint32_t i = 0; i < 2; i++) one(*(uint32_t *)of * 2 + i, false, false); return NULL; }
/// What strokes and tufts spare is not run over by any, wherever they begin.
static float over_eye(Mem *mem, ClayIs is, bool spare) {
    static const char *const EYE[] = {"eye"};
    Clay c = {.fine = 0.002f};
    PUSH(mem, c.steps, round_(mem, v3(0.f, 0.f, 0.f), v3(0.1f, 0.1f, 0.1f)));
    ClayStep eye = round_(mem, v3(0.f, 0.f, 0.09f), v3(0.025f, 0.025f, 0.025f)), s = {.is = is, .n = 1500, .seed = 3, .wide = {0.003f, 0.004f}, .high = {0.002f, 0.002f}, .length = {0.04f, 0.05f}, .lift = 0.1f, .spread = 30.f, .mark = "hair"};
    eye.mark = "eye";
    PUSH(mem, c.steps, eye);
    plain(&s);
    if (spare) { s.spare = EYE; s.spares = 1; }
    PUSH(mem, c.steps, s);
    const Mesh m = sure(mem, &c);
    const Floats *hair = NULL, *on = NULL;
    for (size_t l = 0; l < m.layers.n; l++) { if (!strcmp(m.layers.p[l].name, "mark:hair")) hair = &m.layers.p[l].data.f32; if (!strcmp(m.layers.p[l].name, "mark:eye")) on = &m.layers.p[l].data.f32; }
    if (!hair || !on) stop("no marks of hair and eye", 0);
    float most_ = 0.f, all = 0.f;
    for (size_t i = 0; i < m.at.n; i++) { if (m.at.p[i].c[2] > 0.105f) most_ = mostf(most_, hair->p[i]); all += hair->p[i]; }
    if (all < 1000.f) stop("sparing the eye left the rest bare", 0);
    return most_;
}
static void spares(void) {
    Mem mem;
    mem_open(&mem);
    for (int is = CLAY_STROKES; is <= CLAY_LOCKS; is++) {
        if (over_eye(&mem, (ClayIs)is, false) < 0.5f) stop("the eye was never in their way", (uint32_t)is);
        near_("hair on a spared eye", over_eye(&mem, (ClayIs)is, true), 0.f, 0.02f);
    }
    mem_close(&mem);
}
int main(int n, char **a) {
    const char *what = n > 1 ? a[1] : "made";
    uint32_t many = n > 2 ? (uint32_t)atoi(a[2]) : 10;
    if (!strcmp(what, "known")) { known(); puts("as known"); return 0; }
    if (!strcmp(what, "shaped")) { shaped(); laid_(); spares(); puts("as shaped"); return 0; }
    if (!strcmp(what, "looks")) { looks(); puts("as looked at"); return 0; }
    if (!strcmp(what, "time")) { timed(); return 0; }
    if (!strcmp(what, "race")) {
        pthread_t t[16]; uint32_t of[16];
        if (many > 16) many = 16;
        for (uint32_t i = 0; i < many; i++) { of[i] = i; if (pthread_create(&t[i], NULL, racing, &of[i])) return 1; }
        for (uint32_t i = 0; i < many; i++) pthread_join(t[i], NULL);
        puts("raced");
        return 0;
    }
    bool odd = !strcmp(what, "fuzz");
    uint64_t all = 0;
    for (uint32_t i = 0; i < many; i++) all = all * 31 + one(i + (odd ? 1000 : 0), odd, !odd && i % 3 == 0);
    if (odd) printf("%u made or refused\n", many); else printf("%u made: %016llx\n", many, (unsigned long long)all);
    return 0;
}

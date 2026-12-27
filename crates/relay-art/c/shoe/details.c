// What is put on an upper once it is made: laces and their tongue, straps, a cuff, a tab to pull it on by. Each lies on the last's surface as high as
// what is under it stands. The C of src/rig/shoe/details.rs.
#include "shoe/in.h"

FittedWay shoe_front(Mem *m, const Last *l, float to) {
    Mem own;
    mem_open(&own);
    const V3s p = shoe_profile(&own, l, false, to);
    FittedSpots at = {0};
    for (size_t i = 0; i < p.n; i += 2) PUSH(m, at, ((FittedSpot){AT(p, i), shoe_on(l, AT(p, i)).out}));
    mem_close(&own);
    return fitted_way(m, at);
}
/// How far along a way it gets past a place `y` along the foot, going back; and how far it is as high as `z`.
static float past(const FittedWay *w, float y) {
    const float long_ = fitted_way_long(w), step = long_ / 400.f;
    float s = 0.f;
    while (s < long_ && fitted_way_at(w, s).at.c[1] > y) s += step;
    return s;
}
static float high_at(const FittedWay *w, float z) {
    const float long_ = fitted_way_long(w), step = long_ / 400.f;
    float s = 0.f;
    while (s < long_ && fitted_way_at(w, s).at.c[2] < z) s += step;
    return s;
}
float shoe_up(const Last *l, float share_, float further) {
    Mem own;
    mem_open(&own);
    const FittedWay w = shoe_front(&own, l, l->foot.knee.c[2]);
    const float z = fitted_way_at(&w, past(&w, l->y0 + (l->y1 - l->y0) * share_) + further).at.c[2];
    mem_close(&own);
    return z;
}
float shoe_gap(const Last *l, V3 p) { const float k = l->foot.k; return 0.0075f * k + 0.05f * withinf(p.c[2] - l->foot.ankle.c[2], 0.f, 0.12f * k); }

typedef struct { Mem *m; FittedBits *o; const Last *l; const FittedWay *w; float k, s0, s1, h, r; size_t rows; } Lacing;
static FittedSpot hole(const Lacing *c, size_t j, float side) {
    const V3 p = fitted_way_at(c->w, c->s0 + (c->s1 - c->s0) * (float)j / (float)c->rows).at;
    const float x = side * (shoe_gap(c->l, p) + 0.0070f * c->k);
    const V3 q = shoe_on(c->l, add(p, v3(x, 0.f, 0.f))).at;
    return shoe_on(c->l, v3(p.c[0] + x, q.c[1], q.c[2]));
}
static void over(const Lacing *c, V3 a, V3 b, float up) {
    enum { N = 8 };
    V3 at[N + 1];
    for (int i = 0; i <= N; i++) {
        const float t = (float)i / (float)N;
        const FittedSpot s = shoe_on(c->l, lerp(a, b, t));
        const float x = (t - 0.5f) / 0.22f;
        // Down into its holes, and one over the other where they cross.
        const float ends = ease(leastf(t, 1.f - t) / 0.12f);
        at[i] = add(s.at, mul(s.out, c->h + c->r * (0.1f + 0.9f * ends) + up * expf(-x * x)));
    }
    fitted_cord(c->m, c->o, (V3s){at, N + 1, N + 1}, c->r, 5, FIT_LACE, NULL);
}
typedef struct { const Last *l; V3 c, side, up; float k, h; } Lay;
static V3 lay(const Lay *w, float x, float y, float z) {
    const FittedSpot s = shoe_on(w->l, add(w->c, add(mul(w->side, x * w->k), mul(w->up, y * w->k))));
    return add(s.at, mul(s.out, w->h + z * w->k));
}
/// A bow where the laces end: a knot, two loops and two ends that hang.
static void bow(Mem *m, FittedBits *o, const Last *l, const FittedWay *way, float s, float h, float r) {
    const float k = l->foot.k;
    const FittedSpot c = fitted_way_at(way, s);
    Lay w = {.l = l, .c = c.at, .k = k, .h = h};
    w.up = unit(sub(fitted_way_at(way, s + 0.004f * k).at, fitted_way_at(way, s - 0.004f * k).at));
    w.side = unit(cross(w.up, c.out));
    V3 knot[4] = {lay(&w, -0.0045f, 0.0005f, 0.0010f), lay(&w, -0.002f, 0.f, 0.0028f), lay(&w, 0.002f, 0.f, 0.0028f), lay(&w, 0.0045f, 0.0005f, 0.0010f)};
    fitted_cord(m, o, (V3s){knot, 4, 4}, r * 1.55f, 6, FIT_LACE, &c.at);
    for (int e = 0; e < 2; e++) {
        // Not quite alike, as nobody ties them.
        const float a = e ? -1.f : 1.f, long_ = e ? 0.030f : 0.033f, fall = e ? 0.66f : 0.50f, wide = e ? 0.0062f : 0.0068f;
        const float dx = a * cosf(fall), dy = -sinf(fall);
        V3 at[15];
        for (int i = 0; i <= 14; i++) {
            const float t = (float)i / 14.f, out = long_ * powf(mostf(sinf(PI_ * t), 0.f), 0.8f), off = wide * sinf(TAU_ * t) * a;
            at[i] = lay(&w, dx * out - dy * off, dy * out + dx * off, 0.0012f + 0.0040f * sinf(PI_ * t));
        }
        fitted_cord(m, o, (V3s){at, 15, 15}, r * 0.92f, 5, FIT_LACE, NULL);
        const float end = e ? 0.044f : 0.050f, lean = e ? 0.42f : 0.30f;
        for (int i = 0; i <= 8; i++) { const float t = (float)i / 8.f; at[i] = lay(&w, a * (0.003f + end * t * lean + 0.0025f * sinf(3.4f * t)), -end * t * (1.f - lean * 0.2f), 0.0016f * (1.f - t) + 0.0004f); }
        fitted_cord(m, o, (V3s){at, 9, 9}, r * 0.92f, 5, FIT_LACE, NULL);
        V3 tip[3] = {lerp(at[7], at[8], 0.55f), at[8], add(at[8], sub(at[8], at[7]))};
        fitted_cord(m, o, (V3s){tip, 3, 3}, r * 1.02f, 5, FIT_SOLE, NULL);
    }
}
typedef struct { const Last *l; const FittedWay *w; float base, long_; } Tongue;
static FittedLeaf tongue(const void *of, float u, float v) {
    const Tongue *t = of;
    const float k = t->l->foot.k;
    const V3 p = fitted_way_at(t->w, t->base + t->long_ * v * (1.f - 0.10f * u * u)).at;
    const float half = (shoe_gap(t->l, p) + 0.011f * k) * (1.f - 0.16f * ease((v - 0.6f) / 0.4f));
    const V3 q = shoe_on(t->l, add(p, v3(u * half, 0.f, 0.f))).at;
    const FittedSpot s = shoe_on(t->l, v3(p.c[0] + u * half, q.c[1], q.c[2]));
    return (FittedLeaf){add(s.at, mul(s.out, (-0.0020f + 0.0045f * v * v) * k)), s.out, s.at};
}
/// Laces from the throat at `y` to the top, through eyelets in facings `h` high.
void shoe_laces(Mem *m, FittedBits *o, const Last *l, Top top, float y, float h) {
    const float k = l->foot.k;
    Mem own;
    mem_open(&own);
    const FittedWay w = shoe_front(&own, l, top.front + 0.05f * k);
    Lacing c = {.m = m, .o = o, .l = l, .w = &w, .k = k, .h = h, .r = 0.0019f * k};
    c.s0 = past(&w, y) + 0.010f * k;
    c.s1 = high_at(&w, top.front) - 0.009f * k;
    if (c.s1 - c.s0 < 0.012f * k) { mem_close(&own); return; }
    c.rows = between(place((double)roundf((c.s1 - c.s0) / (0.0185f * k + 0.05f * mostf(c.s1 - c.s0 - 0.05f * k, 0.f)))), 2, 12);
    for (size_t j = 0; j <= c.rows; j++) for (int z = 0; z < 2; z++) { const FittedSpot s = hole(&c, j, z ? -1.f : 1.f); fitted_eyelet(m, o, add(s.at, mul(s.out, h)), s.out, 0.0034f * k); }
    over(&c, hole(&c, 0, 1.f).at, hole(&c, 0, -1.f).at, 0.f);
    for (size_t j = 0; j < c.rows; j++) {
        over(&c, hole(&c, j, 1.f).at, hole(&c, j + 1, -1.f).at, 0.f);
        over(&c, hole(&c, j, -1.f).at, hole(&c, j + 1, 1.f).at, 1.5f * c.r);
    }
    bow(m, o, l, &w, c.s1 + 0.001f * k, h + c.r, c.r);
    // The tongue, from inside up over the edge.
    const Tongue t = {l, &w, high_at(&w, top.front) - 0.016f * k, 0.036f * k};
    fitted_leaf(m, o, (FittedLeafOn){&t, tongue}, 8, 7, 0.0030f * k, FIT_UPPER);
    mem_close(&own);
}

// ---- a ring round the last through a place in front and one behind, by the angle from the front to its outer side
typedef struct { const Last *l; V3 mid, ahead, up; V2s even; bool ring; } Ring;
static FittedSpot ring_at(const Ring *r, float a) {
    const V3 d = add(mul(v3(1.f, 0.f, 0.f), sinf(a)), mul(r->ahead, cosf(a))), p = shoe_meet(r->l, r->mid, d, NULL, 0.19f * r->l->foot.k);
    return (FittedSpot){p, shoe_on(r->l, p).out};
}
static FittedSpot ring_on(const void *of, float u, float x) {
    const Ring *r = of;
    u = r->ring ? remf(u, 1.f) : withinf(u, 0.f, 1.f);
    return shoe_on(r->l, add(ring_at(r, fitted_turn(r->even, u)).at, mul(r->up, x)));
}
void shoe_strapped(Mem *m, FittedBits *o, const Last *l, V3 front, V3 back, const float part[2], float wide, float high, bool stitch) {
    enum { N = 72 };
    const V3 ahead = unit(sub(front, back));
    Ring r = {.l = l, .mid = lerp(front, back, 0.5f), .ahead = unit(v3(0.f, ahead.c[1], ahead.c[2])), .up = unit(v3(0.f, -ahead.c[2], ahead.c[1])), .ring = !part};
    // Angles evenly far apart along it, from `a` to `b`.
    const float a = part ? part[0] : 0.f, b = part ? part[1] : TAU_;
    V2 e[N + 1];
    e[0] = (V2){{0.f, a}};
    V3 was = ring_at(&r, a).at;
    for (int i = 1; i <= N; i++) { const float x = a + (b - a) * (float)i / (float)N; const V3 p = ring_at(&r, x).at; e[i] = (V2){{e[i - 1].c[0] + len(sub(p, was)), x}}; was = p; }
    r.even = (V2s){e, N + 1, N + 1};
    const float own = withinf(1.25f, a + 0.25f, b - 0.1f), long_ = e[N].c[0];
    float shut = 0.5f;
    for (int i = 0; i <= N; i++) if (e[i].c[1] >= own) { shut = e[i].c[0] / long_; break; }
    fitted_strap(m, o, l->foot.k, &(FittedTrack){.on = {&r, ring_on}, .length = long_, .ring = r.ring, .shut = shut}, wide, high, true, stitch);
}

/// Its top folded over and down by `long_`, standing off as leather does.
void shoe_cuff(Mem *m, FittedBits *o, const Last *l, Top top, const float ends[2], float long_, float base, bool stitch) {
    enum { N = 64 };
    typedef struct { V3 at, d, by; } Col;
    LIST(Col, Cols);
    const float k = l->foot.k, t = 0.0028f * k;
    const size_t down = place((double)mostf(ceilf(long_ / (0.009f * k)), 3.f)), rows = down + 3;
    Mem own;
    mem_open(&own);
    Cols cols = {0};
    SIZED(&own, cols, N * rows);
#define ON(z) ({ V3 c_ = shoe_foot_axis(&l->foot, z); c_.c[2] = (z); shoe_meet(l, c_, d, NULL, 0.16f * k); })
    for (size_t i = 0; i < N; i++) {
        const float a = (float)i / 64.f * TAU_;
        const V3 d = v3(sinf(a), cosf(a), 0.f), edge = ON(top.front);
        const float z0 = shoe_top_at(&top, (edge.c[1] - ends[0]) / mostf(ends[1] - ends[0], 1e-4f));
        // Longer at the back and in front than at the sides, a little.
        const float own_long = long_ * (1.f + 0.08f * cosf(2.f * a));
        float wide = 0.f;
        for (size_t j = 0; j < rows; j++) {
            const float v = j == 0 ? 0.f * k : j == 1 ? -0.0032f * k : j == 2 ? -0.0030f * k : own_long * (float)(j - 2) / (float)down, h = j == 0 ? 0.2f : j == 1 ? 0.55f : 1.f;
            const float z = z0 - mostf(v, 0.f);
            const V3 q = ON(z), c = shoe_foot_axis(&l->foot, q.c[2]);
            const float far = hypotf(q.c[0] - c.c[0], q.c[1] - c.c[1]);
            // Never narrower than it was above: what is folded over was wider still.
            wide = mostf(wide, far);
            const float s = withinf(v / own_long, 0.f, 1.f);
            const float off = wide - far + base * h + (0.0035f + 0.0050f * s * s) * k * h * (j > 1 ? 1.f : 0.f);
            AT(cols, i * rows + j) = (Col){add(v3(q.c[0], q.c[1], z0 - v), mul(d, off)), d, q};
        }
    }
    const uint32_t first = (uint32_t)o->at.n;
    for (size_t j = 0; j < rows; j++) for (size_t i = 0; i < N; i++) { const Col c = AT(cols, i * rows + j); fitted_point(m, o, c.at, c.by, 0.f); }
    // Round its lower edge and up again behind.
    static const float UNDER[4][2] = {{-0.35f, 0.25f}, {-0.35f, 0.75f}, {0.f, 1.f}, {5.f, 1.15f}};
    for (int j = 0; j < 4; j++) for (size_t i = 0; i < N; i++) { const Col c = AT(cols, i * rows + rows - 1); fitted_point(m, o, add(add(c.at, mul(c.d, -t * UNDER[j][1])), v3(0.f, 0.f, UNDER[j][0] * t)), c.by, 0.f); }
    for (size_t j = 0; j + 1 < rows + 4; j++) for (size_t i = 0; i < N; i++) {
        const uint32_t a = first + (uint32_t)(j * N + i), b = first + (uint32_t)(j * N + (i + 1) % N), c = a + N, d = b + N;
        fitted_tri(m, o, (Tri){{a, b, d}}, FIT_TRIM, false);
        fitted_tri(m, o, (Tri){{a, d, c}}, FIT_TRIM, false);
    }
    if (stitch) for (int z = 0; z < 2; z++) {
        const float s = z ? 0.0068f : 0.0035f;
        FittedSpots way = {0};
        for (size_t i = 0; i <= N; i++) {
            const Col a = AT(cols, i % N * rows + rows - 1), b = AT(cols, i % N * rows + rows - 2);
            PUSH(&own, way, ((FittedSpot){add(lerp(a.at, b.at, s * k / mostf(len(sub(a.at, b.at)), 1e-5f)), mul(a.d, 0.0001f)), a.d}));
        }
        fitted_stitches(m, o, way, 0.0034f * k, 0.0016f * k, 0.0005f * k, 0.f);
    }
    mem_close(&own);
}

typedef struct { const Last *l; float z0, h; bool ahead; } Pull;
static FittedLeaf pull(const void *of, float u, float v) {
    const Pull *t = of;
    const Last *l = t->l;
    const float k = l->foot.k, z = t->z0 + (-0.026f + 0.040f * v) * k;
    const V3 c = shoe_foot_axis(&l->foot, z);
    V3 q = shoe_meet(l, c, v3(0.f, t->ahead ? 1.f : -1.f, 0.f), NULL, 0.16f * k);
    q = shoe_on(l, v3(q.c[0] + u * 0.0085f * k, q.c[1], q.c[2])).at;
    const V3 n = shoe_on(l, q).out;
    return (FittedLeaf){add(q, mul(n, t->h + (0.0008f + 0.002f * ease((v - 0.6f) / 0.4f)) * k)), n, v3(q.c[0], q.c[1], leastf(z, t->z0))};
}
/// A tab to pull a boot on by, up the back or the front of its top.
void shoe_tab(Mem *m, FittedBits *o, const Last *l, Top top, bool ahead, float h) {
    const Pull t = {l, ahead ? top.front : top.back, h, ahead};
    fitted_leaf(m, o, (FittedLeafOn){&t, pull}, 4, 8, 0.0026f * l->foot.k, FIT_TRIM);
}

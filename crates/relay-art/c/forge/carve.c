// src/forge/carve.rs in C: carving in wood. Acanthus, scrolls, a shell, cut in relief out of the board they are on: one skin of heights over
// a plane, with a rim that stands steep and is drawn in under its edge, so a shadow lies all round it. Nothing of it is stuck on, and
// nothing ends in a blade. It looks to -Y from a board at y = 0, its middle at the origin.
#include "forge/in.h"

static const float LARGEST = 3.40282346638528859812e38f;
static V2 off(V2 a, V2 b) { return v2(X(a) - X(b), Y(a) - Y(b)); }
static float on(V2 a, V2 b) { return X(a) * X(b) + Y(a) * Y(b); }
static float step(float a, float b, float x) { float t = withinf((x - a) / (b - a), 0.f, 1.f); return t * t * (3.f - 2.f * t); }
static float bell(float x, float w) { return expf(-(x / w) * (x / w)); }
static float arch(float x) { return sqrtf(mostf(1.f - x, 0.f)); }

/// A line drawn smoothly through places, close enough that its corners are none.
static V2s smooth_line(Mem *m, V2s p) { return EACH_OF(V2s, q, loft_curve(m, EACH_OF(V3s, q, p, v3(X(q), Y(q), 0.f)), 14), v2(X(q), Y(q))); }

/// One thing of it. Sizes are shares of its breadth, heights of its relief. A leaf along a line: half as wide, so many lobes a side, how high
/// at its foot and toward its tip. A stem or a scroll: half-round between two fine lines, from one half breadth to another. A round one:
/// petals round a boss, or with none a plain bead.
typedef enum { A_LEAF, A_STEM, A_ROUND } Is;
typedef struct { Is is; V2s way; float wide, lobes; V2 high, r; float petals, turn; V2 lo, hi; } Of;
LIST(Of, Ofs);

/// Where on a line a place is nearest: how far along (0 to 1), and how far to its left.
static V2 near(V2s way, V2 p) {
    float best = LARGEST, along = 0.f, left = 0.f, far = 0.f;
    for (size_t i = 1; i < way.n; i++) {
        V2 a = way.p[i - 1], d = off(way.p[i], a), q = off(p, a); float l2 = mostf(on(d, d), 1e-12f), t = withinf(on(q, d) / l2, 0.f, 1.f); V2 o = v2(X(q) - X(d) * t, Y(q) - Y(d) * t);
        float l = sqrtf(l2), k = sqrtf(on(o, o));
        if (k < best) { best = k; along = far + t * l; left = X(d) * Y(q) - Y(d) * X(q) < 0.f ? -k : k; }
        far += l;
    }
    return v2(along / mostf(far, 1e-9f), left);
}

/// How far inside its outline a place is (below zero: outside), and how high it stands there.
static V2 of_at(const Of *o, V2 p) {
    if (o->is == A_LEAF) {
        V2 st = near(o->way, p); float s = X(st), side = fabsf(Y(st));
        // Broadest a little below its middle, drawn to a round tip.
        float w = o->wide * powf(mostf(1.f - s, 0.f), 0.55f) * (0.42f + 1.05f * s) * 1.16f, u = side / mostf(w, 1e-5f);
        // Its lobes lie forward, each a round one that hides the foot of the next.
        float f = o->lobes * (s + 0.02f - 0.16f * leastf(u, 1.4f)) + 0.35f;
        f = f - floorf(f);
        float g = powf(f, 0.78f), lobe = arch(sq(2.f * g - 1.f)), edge = 0.56f + 0.44f * lobe, c = leastf(u / edge, 1.f);
        // Up from its foot, over, and rolled forward at its tip.
        float along = X(o->high) + (Y(o->high) - X(o->high)) * step(0.f, 0.7f, s) + 0.22f * bell(s - 0.86f, 0.09f), hollow = 0.10f * bell(u - 0.30f, 0.16f), round = 0.40f + 0.60f * (1.f - c * c * c);
        float flute = 0.17f * lobe * step(0.12f, 0.65f, u) * (1.f - 0.5f * c), toes = 0.035f * cosf(FTAU * 3.f * g) * step(0.35f, 0.9f, u), rib = 0.13f * bell(u, 0.085f) - 0.12f * bell(u - 0.17f, 0.05f);
        float vein = -0.07f * bell(g - 0.5f, 0.055f) * step(0.22f, 0.4f, u) * (1.f - step(0.72f, 0.98f, c));
        // The hole a gouge is turned in, where two lobes part.
        float eye = -0.34f * bell(leastf(f, 1.f - f), 0.075f) * bell(u - 0.50f, 0.10f);
        return v2(w * edge - side, along * mostf(round - hollow + flute + toes + (rib + vein) * (1.f - step(0.86f, 1.f, s)) + eye, 0.16f));
    }
    if (o->is == A_STEM) {
        V2 st = near(o->way, p); float s = X(st), t = fabsf(Y(st)), w = X(o->r) + (Y(o->r) - X(o->r)) * s, u = leastf(t / w, 1.2f), c = leastf(u, 1.f);
        return v2(w - t, (X(o->high) + (Y(o->high) - X(o->high)) * s) * mostf(0.34f + 0.66f * arch(c * c) - 0.16f * bell(u - 0.62f, 0.07f), 0.2f));
    }
    V2 q = off(p, o->way.p[0]); float r = o->wide, high = X(o->high), l = sqrtf(on(q, q)), k = l / r;
    if (o->petals < 1.f) { float c = leastf(k, 1.f); return v2(r - l, high * (0.30f + 0.70f * arch(c * c))); }
    float a = (atan2f(Y(q), X(q)) / FTAU + 1.f + o->turn) * o->petals, f = a - floorf(a), lobe = arch(sq(2.f * f - 1.f)), edge = 0.74f + 0.26f * lobe, c = leastf(k / edge, 1.f);
    // Cupped petals, and a seeded boss in a ring.
    float cup = 0.34f + 0.40f * step(0.30f, 0.78f, k) * (1.f - step(0.86f, 1.f, c) * 0.75f) + 0.20f * lobe * step(0.25f, 0.6f, k) - 0.10f * bell(f - 0.5f, 0.05f) * step(0.35f, 0.5f, k);
    float boss = k < 0.30f ? 0.42f + 0.62f * arch(sq(k / 0.30f)) : 0.f;
    return v2(r * edge - l, high * mostf(cup, boss) - high * 0.26f * bell(k - 0.33f, 0.03f));
}

static Of leaf(Mem *m, V2s p, float wide, float lobes, float a, float b) { return (Of){.is = A_LEAF, .way = smooth_line(m, p), .wide = wide, .lobes = lobes, .high = v2(a, b)}; }
static Of stem(V2s way, float r0, float r1, float h0, float h1) { return (Of){.is = A_STEM, .way = way, .r = v2(r0, r1), .high = v2(h0, h1)}; }
static Of rose(Mem *m, float x, float y, float r, float petals, float turn, float high) { return (Of){.is = A_ROUND, .way = V2S(v2(x, y)), .wide = r, .petals = petals, .turn = turn, .high = v2(high, 0.f)}; }
#define LEAF(wide, lobes, a, b, ...) leaf(m, V2S(__VA_ARGS__), wide, lobes, a, b)
#define BALL(x, y, r, high) rose(m, x, y, r, 0.f, 0.f, high)

/// A line that winds in on itself, after another whose last place it takes: from `at` with `r` about it, `turns` round, to its eye.
static V2s volute(Mem *m, V2s l, V2 at, float r, float from, float turns) {
    size_t n = spot(fabsf(turns) * 40.f);
    l.n--;
    for (size_t i = 0; i <= n; i++) { float t = (float)i / (float)n, a = from + turns * FTAU * t, s = sinf(a), c = cosf(a), k = r * (1.f - 0.80f * t); PUSH(m, l, v2(X(at) + c * k, Y(at) + s * k)); }
    return l;
}
/// All so far once more on the other side.
static void both(Mem *m, Ofs *l) {
    size_t n = l->n;
    for (size_t i = 0; i < n; i++) { Of o = l->p[i]; o.way = EACH_OF(V2s, p, o.way, v2(-X(p), Y(p))); PUSH(m, *l, o); }
}

static Ofs drawn(Mem *m, Text kind) {
    Ofs l = {0};
    #define DO(...) FOR(Of, o, __VA_ARGS__) PUSH(m, l, o)
    #define P(x, y) v2(x, y)
    switch (WHICH(kind, "panel", "crest", "rosette", "drop", "frieze", "corner")) {
    // A flower in its heart, on each side a scroll with leaves that grow off it, a leaf up and a leaf down.
    case 0: {
        V2s scroll = volute(m, smooth_line(m, V2S(P(0.02f, -0.04f), P(0.10f, -0.095f), P(0.20f, -0.09f), P(0.275f, -0.03f))), P(0.205f, 0.015f), 0.082f, -0.55f, 1.45f);
        DO(stem(scroll, 0.017f, 0.010f, 0.50f, 0.62f), BALL(0.207f, 0.017f, 0.021f, 0.78f),
            LEAF(0.066f, 6.f, 0.45f, 0.88f, P(0.06f, -0.075f), P(0.19f, -0.125f), P(0.33f, -0.10f), P(0.44f, -0.01f), P(0.455f, 0.085f), P(0.40f, 0.125f)),
            LEAF(0.042f, 4.f, 0.36f, 0.66f, P(0.09f, -0.09f), P(0.17f, -0.165f), P(0.27f, -0.195f), P(0.36f, -0.175f)),
            LEAF(0.045f, 4.f, 0.42f, 0.78f, P(0.03f, 0.0f), P(0.085f, 0.07f), P(0.10f, 0.145f), P(0.15f, 0.185f), P(0.205f, 0.165f)));
        both(m, &l);
        DO(LEAF(0.060f, 4.f, 0.5f, 0.86f, P(0.f, 0.02f), P(0.f, 0.12f), P(0.f, 0.235f)), LEAF(0.052f, 4.f, 0.5f, 0.74f, P(0.f, -0.05f), P(0.f, -0.14f), P(0.f, -0.255f)), rose(m, 0.f, -0.01f, 0.062f, 6.f, 0.25f, 1.f));
        break;
    }
    // For the top of a thing: flat below, a shell in its middle, a scroll and a leaf falling to each side.
    case 1: {
        V2s arm = volute(m, smooth_line(m, V2S(P(0.045f, 0.045f), P(0.12f, 0.125f), P(0.22f, 0.13f), P(0.315f, 0.075f))), P(0.375f, 0.062f), 0.060f, 2.9f, -1.4f);
        DO(stem(arm, 0.020f, 0.011f, 0.55f, 0.60f), BALL(0.374f, 0.062f, 0.018f, 0.74f),
            LEAF(0.046f, 5.f, 0.42f, 0.72f, P(0.07f, 0.10f), P(0.15f, 0.185f), P(0.25f, 0.185f), P(0.33f, 0.135f), P(0.40f, 0.14f)),
            LEAF(0.038f, 4.f, 0.40f, 0.55f, P(0.02f, 0.03f), P(0.14f, 0.038f), P(0.27f, 0.030f), P(0.33f, 0.022f)),
            LEAF(0.026f, 3.f, 0.40f, 0.55f, P(0.40f, 0.022f), P(0.45f, 0.024f), P(0.495f, 0.045f)));
        both(m, &l);
        FOR(V2, a, v2(62.f, 0.200f), v2(46.f, 0.155f)) FOR(float, s, 1.f, -1.f) {
            float y = sinf(rad(X(a))), x = cosf(rad(X(a))), length = Y(a);
            PUSH(m, l, LEAF(0.034f, 2.6f, 0.5f, 0.80f - X(a) * 0.001f, P(s * 0.012f, 0.055f), P(s * x * length * 0.55f, 0.05f + y * length * 0.6f), P(s * x * length * 1.08f, 0.05f + y * length)));
        }
        DO(LEAF(0.046f, 4.f, 0.55f, 0.95f, P(0.f, 0.05f), P(0.f, 0.16f), P(0.f, 0.285f)), rose(m, 0.f, 0.058f, 0.050f, 5.f, 0.45f, 1.f), stem(V2S(P(-0.42f, 0.010f), P(0.42f, 0.010f)), 0.014f, 0.014f, 0.42f, 0.42f));
        break;
    }
    case 2:
        for (int i = 0; i < 8; i++) { float a = ((float)i + 0.5f) * FTAU / 8.f, s = sinf(a), c = cosf(a); PUSH(m, l, LEAF(0.115f, 2.7f, 0.34f, 0.60f, P(c * 0.12f, s * 0.12f), P(c * 0.30f, s * 0.30f), P(c * 0.49f, s * 0.49f))); }
        PUSH(m, l, rose(m, 0.f, 0.f, 0.335f, 8.f, 0.f, 1.f));
        break;
    // Husks hung one from another, each smaller than the one above.
    case 3: {
        float y = 0.86f;
        for (int i = 0; i < 4; i++) {
            float k = powi(0.80f, i);
            FOR(float, s, 1.f, -1.f) PUSH(m, l, LEAF(0.15f * k, 2.6f, 0.45f, 0.66f, P(s * 0.05f * k, y), P(s * 0.26f * k, y - 0.17f * k), P(s * 0.40f * k, y - 0.40f * k)));
            PUSH(m, l, LEAF(0.17f * k, 3.4f, 0.5f, 0.92f, P(0.f, y + 0.04f * k), P(0.f, y - 0.24f * k), P(0.f, y - 0.54f * k)));
            PUSH(m, l, BALL(0.f, y + 0.06f * k, 0.075f * k, 0.86f));
            y -= 0.58f * k;
        }
        break;
    }
    // A stem that waves from end to end, a leaf over each bend.
    case 4: {
        float w = 1.f / 5.f;
        PUSH(m, l, stem(LINE2(201, i, ({ float x = (float)i / 200.f - 0.5f; v2(x * 0.985f, 0.034f * sinf(x * 5.f * FPI + FPI / 2.f)); })), 0.0085f, 0.0085f, 0.5f, 0.5f));
        for (int i = 0; i < 5; i++) {
            float x = ((float)i + 0.5f) * w - 0.5f, s = i % 2 ? -1.f : 1.f;
            PUSH(m, l, LEAF(0.026f, 5.f, 0.42f, 0.9f, P(x - w * 0.46f, s * 0.012f), P(x - w * 0.16f, s * -0.012f), P(x + w * 0.16f, s * -0.018f), P(x + w * 0.26f, s * 0.006f), P(x + w * 0.12f, s * 0.018f)));
            PUSH(m, l, BALL(x + w * 0.40f, s * 0.030f, 0.0125f, 0.8f));
        }
        break;
    }
    case 5:
        for (int t = 0; t < 2; t++) {
            #define M(...) EACH_OF(V2s, p, V2S(__VA_ARGS__), ({ V2 q = t ? v2(Y(p), X(p)) : p; v2(X(q) - 0.5f, Y(q) - 0.5f); }))
            V2s one = M(P(0.12f, 0.10f), P(0.38f, 0.055f), P(0.66f, 0.09f), P(0.86f, 0.16f), P(0.95f, 0.10f)), two = M(P(0.16f, 0.18f), P(0.36f, 0.24f), P(0.52f, 0.22f), P(0.58f, 0.31f));
            #undef M
            DO(leaf(m, one, 0.085f, 6.f, 0.45f, 0.86f), leaf(m, two, 0.065f, 4.f, 0.42f, 0.72f));
        }
        DO(LEAF(0.085f, 4.f, 0.5f, 0.9f, P(-0.40f, -0.40f), P(-0.22f, -0.22f), P(0.02f, 0.02f)), rose(m, -0.385f, -0.385f, 0.105f, 6.f, 0.1f, 1.f));
        break;
    default: PUSH(m, l, LEAF(0.44f, 6.f, 0.40f, 0.95f, P(0.f, -0.95f), P(0.02f, -0.35f), P(-0.02f, 0.25f), P(0.f, 0.85f)));
    }
    #undef P
    #undef DO
    // How far each reaches.
    for (size_t i = 0; i < l.n; i++) {
        Of *o = &l.p[i]; float w = o->is == A_LEAF ? o->wide * 1.3f : o->is == A_STEM ? mostf(X(o->r), Y(o->r)) : o->wide;
        for (int k = 0; k < 2; k++) {
            float lo = LARGEST, hi = -LARGEST;
            for (size_t j = 0; j < o->way.n; j++) { lo = leastf(lo, o->way.p[j].c[k]); hi = mostf(hi, o->way.p[j].c[k]); }
            o->lo.c[k] = lo - w; o->hi.c[k] = hi + w;
        }
    }
    return l;
}

/// How far out it stands when nothing is said.
double carve_usual(Text kind, double size) { static const double OF[] = {0.20, 0.24, 0.24, 0.13, 0.022}; int i = WHICH(kind, "rosette", "drop", "leaf", "corner", "frieze"); return size * (i < 0 ? 0.095 : OF[i]); }

typedef struct { Ofs all; float cell; V2 lo; size_t nx, ny; V2s grid, was; } Field;     // in the grid: how far inside, how high
static V2 place_of(const Field *f, size_t i) { return v2(X(f->lo) + (float)(i % f->nx) * f->cell, Y(f->lo) + (float)(i / f->nx) * f->cell); }
/// What stands highest at a place; the thing it is deepest in says how far its edge is.
static V2 read_at(const Field *f, V2 p) {
    V2 out = v2(-1.f, 0.f); float top = -1.f, by = f->cell * 2.f;
    for (size_t i = 0; i < f->all.n; i++) {
        const Of *o = &f->all.p[i];
        if (X(p) < X(o->lo) - by || X(p) > X(o->hi) + by || Y(p) < Y(o->lo) - by || Y(p) > Y(o->hi) + by) continue;
        V2 q = of_at(o, p);
        if (X(q) >= 0.f) { if (Y(q) > top) top = Y(q); if (X(q) > X(out)) out.c[0] = X(q); } else if (X(q) > X(out)) out = q;
    }
    if (top >= 0.f) out.c[1] = top;
    return out;
}
static void reading(void *of, size_t a, size_t b) { Field *f = of; for (size_t i = a * f->nx; i < b * f->nx; i++) f->grid.p[i] = read_at(f, place_of(f, i)); }
static void easing(void *of, size_t a, size_t b) {
    Field *f = of; int64_t nx = (int64_t)f->nx; const struct { int64_t o; float w; } NEXT[8] = {{1, 2.f}, {-1, 2.f}, {nx, 2.f}, {-nx, 2.f}, {nx + 1, 1.f}, {nx - 1, 1.f}, {1 - nx, 1.f}, {-1 - nx, 1.f}};
    for (size_t i = a * f->nx; i < b * f->nx; i++) {
        if (!(X(f->grid.p[i]) >= 0.f)) continue;
        float sum = Y(f->was.p[i]) * 4.f, all = 4.f;
        for (int k = 0; k < 8; k++) { int64_t j = (int64_t)i + NEXT[k].o; if (j < 0 || (size_t)j >= f->was.n || !(X(f->was.p[j]) >= 0.f)) continue; sum += Y(f->was.p[j]) * NEXT[k].w; all += NEXT[k].w; }
        f->grid.p[i].c[1] = sum / all;
    }
}

/// The points on the squares' corners inside, and on their sides where the outline goes through: each made when it is first asked for.
typedef struct { Mem *m; const Field *f; float size, high; V3s pts; Ids known; } Points;
static uint32_t point(Points *k, size_t a, size_t b) {
    const Field *f = k->f; size_t lo = least_of(a, b), hi = most_of(a, b), by = hi - lo, side = by == 0 ? 0 : by == 1 ? 1 : by == f->nx ? 2 : by == f->nx + 1 ? 3 : 4;
    uint32_t *is = &AT(k->known, lo * 5 + side);
    if (*is != UINT32_MAX) return *is;
    V2 p = place_of(f, a); float h = Y(f->grid.p[a]);
    if (a != b) {
        size_t in = X(f->grid.p[a]) >= 0.f ? a : b, out = in == a ? b : a; V2 gi = f->grid.p[in], go = f->grid.p[out], q = place_of(f, out);
        // Never right at a corner: a side that short is no side.
        float t = withinf(X(gi) / mostf(X(gi) - X(go), 1e-9f), 0.06f, 0.94f);
        p = place_of(f, in);
        p = v2(X(p) + (X(q) - X(p)) * t, Y(p) + (Y(q) - Y(p)) * t);
        h = Y(gi) + (leastf(Y(go), Y(gi)) - Y(gi)) * t;
    }
    PUSH(k->m, k->pts, v3(X(p) * k->size, -h * k->high, Y(p) * k->size));
    return *is = (uint32_t)(k->pts.n - 1);
}

enum { FEET = 5 };                                  // rows of its side, and one more that is its foot
typedef struct { Mem *m; const V3s *pts; V2s push; float back; V3s low; Ids at; } Side;
static uint32_t foot(Side *s, uint32_t v, size_t k) {
    static const float ROW[FEET][2] = {{0.f, 1.f}, {-0.10f, 0.62f}, {-0.13f, 0.30f}, {-0.06f, 0.06f}, {0.02f, -0.02f}};
    uint32_t *is = &AT(s->at, (size_t)v * (FEET + 1) + k);
    if (*is != UINT32_MAX) return *is;
    V3 p = AT(*s->pts, v); V2 n = AT(s->push, v); float l = mostf(sqrtf(on(n, n)), 1e-6f), tall = -Y(p), y = k == FEET ? s->back : -tall * ROW[k][1], out = k == FEET ? 0.02f * tall : ROW[k][0] * tall;
    PUSH(s->m, s->low, v3(X(p) + X(n) / l * out, y, Z(p) + Y(n) / l * out));
    return *is = (uint32_t)(s->low.n - 1);
}

void carve_skin(const RCarving *c, unsigned threads, Loft *skin) {
    Mem *m = skin->m; Field f = {.all = drawn(m, c->kind)}; float size = (float)c->size, high = (float)c->high, back = (float)c->back;
    // Small enough for the least vein, no matter how large it is seen.
    static const float CELL[] = {0.0014f, 0.0062f, 0.0062f, 0.0042f}; int is = WHICH(c->kind, "frieze", "drop", "leaf", "rosette");
    f.cell = (is < 0 ? 0.0029f : CELL[is]) / (float)c->fine;
    V2 hi;
    for (int k = 0; k < 2; k++) {
        float lo = LARGEST, up = -LARGEST;
        for (size_t i = 0; i < f.all.n; i++) { lo = leastf(lo, f.all.p[i].lo.c[k]); up = mostf(up, f.all.p[i].hi.c[k]); }
        f.lo.c[k] = lo - f.cell * 1.5f; hi.c[k] = up + f.cell * 1.5f;
    }
    size_t nx = f.nx = spot(ceilf((X(hi) - X(f.lo)) / f.cell)) + 1, ny = f.ny = spot(ceilf((Y(hi) - Y(f.lo)) / f.cell)) + 1;
    f.grid = LINE2(nx * ny, i, v2(0.f, 0.f)); f.was = AGAIN(f.grid);
    share(ny, 1, threads, reading, &f);
    // Where one leaf lies over another a gouge leaves a steep side, not a step from square to square.
    for (int q = 0; q < 3; q++) { copy(f.was.p, f.grid.p, f.grid.n * sizeof *f.grid.p); share(ny, 4, threads, easing, &f); }
    Points at = {.m = m, .f = &f, .size = size, .high = high, .known = MANY_OF(Ids, nx * ny * 5, i, UINT32_MAX)};
    Tris tris = {0}, side = {0}; Edges rim = {0};
    for (size_t j = 0; j + 1 < ny; j++) for (size_t i = 0; i + 1 < nx; i++) {
        size_t q = j * nx + i, s[4] = {q, q + 1, q + nx + 1, q + nx};
        #define IN(k) (X(f.grid.p[k]) >= 0.f)
        if (X(f.grid.p[s[0]]) < 0.f && X(f.grid.p[s[1]]) < 0.f && X(f.grid.p[s[2]]) < 0.f && X(f.grid.p[s[3]]) < 0.f) continue;
        static const uint8_t CUT[2][2][3] = {{{0, 1, 2}, {0, 2, 3}}, {{0, 1, 3}, {1, 2, 3}}};
        for (int h = 0; h < 2; h++) {
            const uint8_t *cut = CUT[(i + j) % 2][h]; size_t t[3] = {s[cut[0]], s[cut[1]], s[cut[2]]}; int n = IN(t[0]) + IN(t[1]) + IN(t[2]), k = 0;
            if (!n) continue;
            if (n == 3) { uint32_t x = point(&at, t[0], t[0]), y = point(&at, t[1], t[1]), z = point(&at, t[2], t[2]); PUSH(m, tris, (Tri){{x, y, z}}); continue; }
            // Turned so that the one that is unlike the others is the first.
            while (k < 2 && IN(t[k]) != (n == 1)) k++;
            size_t a = t[k], b = t[(k + 1) % 3], d = t[(k + 2) % 3]; uint32_t p = point(&at, a, b), r = point(&at, a, d);
            if (n == 1) { uint32_t x = point(&at, a, a); PUSH(m, tris, (Tri){{x, p, r}}); PUSH(m, rim, (Edge){{p, r}}); }
            else { uint32_t x = point(&at, b, b), y = point(&at, d, d); PUSH(m, tris, (Tri){{p, x, y}}); PUSH(m, tris, (Tri){{p, y, r}}); PUSH(m, rim, (Edge){{r, p}}); }
        }
        #undef IN
    }
    V3s pts = at.pts;
    #define FLAT(list) EACH_OF(V2s, p, list, v2(X(p), Z(p)))
    loft_laid(skin, pts, FLAT(pts), tris, SMOOTH);
    // Its side: down and in under the edge, then back out where it goes over into the wood it is cut from, and into that.
    Side s = {.m = m, .pts = &pts, .push = LINE2(pts.n, i, v2(0.f, 0.f)), .back = back, .at = MANY_OF(Ids, pts.n * (FEET + 1), i, UINT32_MAX)};
    for (size_t i = 0; i < rim.n; i++) {
        const uint32_t *e = rim.p[i].v; V2 d = off(v2(X(pts.p[e[1]]), Z(pts.p[e[1]])), v2(X(pts.p[e[0]]), Z(pts.p[e[0]]))); float l = mostf(sqrtf(on(d, d)), 1e-9f);
        for (int k = 0; k < 2; k++) { s.push.p[e[k]].c[0] += Y(d) / l; s.push.p[e[k]].c[1] -= X(d) / l; }
    }
    for (size_t i = 0; i < rim.n; i++) for (size_t k = 0; k < FEET; k++) {
        const uint32_t *e = rim.p[i].v; uint32_t p = foot(&s, e[0], k), q = foot(&s, e[1], k), r = foot(&s, e[0], k + 1), t = foot(&s, e[1], k + 1);
        PUSH(m, side, (Tri){{p, r, t}}); PUSH(m, side, (Tri){{p, t, q}});
    }
    // Shut behind, flat on the board or in it.
    V3s behind = {0}; Ids from = MANY_OF(Ids, pts.n, i, UINT32_MAX);
    Tris shut = EACH_OF(Tris, t, tris, ({
        for (int k = 0; k < 3; k++) { uint32_t v = t.v[k]; if (from.p[v] == UINT32_MAX) { uint32_t end = s.at.p[(size_t)v * (FEET + 1) + FEET]; PUSH(m, behind, end != UINT32_MAX ? AT(s.low, end) : v3(X(pts.p[v]), back, Z(pts.p[v]))); from.p[v] = (uint32_t)(behind.n - 1); } }
        (Tri){{from.p[t.v[0]], from.p[t.v[2]], from.p[t.v[1]]}}; }));
    loft_laid(skin, s.low, FLAT(s.low), side, PLAIN);
    loft_laid(skin, behind, FLAT(behind), shut, PLAIN);
    #undef FLAT
}

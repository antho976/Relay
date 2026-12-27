// src/forge/horned.rs in C: metal that sweeps out of what it is on. Horns, thorns, leaves, flames and wings, each a blade with a keel, a
// raised rim and a sharp edge drawn along a line that bends; and the crests, clasps and wings such blades are put together into, round a
// gem. Its own axes: x right, y up, z out of what it is mounted on.
#include "forge/in.h"

const char *const THORN_MATS[2] = {"Metal", "Gem"};
enum { HORN, THORN, SPIKE, LEAF, FLAME, SICKLE, FEATHER };
static int kind_of(Text k) { return WHICH(k, "horn", "thorn", "spike", "leaf", "flame", "sickle", "feather"); }
static float held(float x) { return withinf(x, 0.f, 1.f); }

/// How broad each kind is along its way, 0 its root and 1 its tip.
static float broad(int kind, float t) {
    switch (kind) {
    case HORN: return powf(mostf(1.f - t, 0.f), 0.72f);
    case THORN: return powf(mostf(1.f - t, 0.f), 1.05f);
    case SPIKE: return leastf(0.62f + 0.9f * t, 1.f) * powf(held((1.f - t) / 0.72f), 0.9f);
    case LEAF: return (0.34f + 0.66f * powf(held(t / 0.36f), 0.8f)) * powf(held((1.f - t) / 0.64f), 0.85f);
    case FLAME: return (0.4f + 0.6f * held(t / 0.3f)) * powf(held((1.f - t) / 0.7f), 0.8f);
    case SICKLE: return (0.6f + 0.4f * held(t / 0.45f)) * mostf(1.f - powf(mostf((t - 0.45f) / 0.55f, 0.f), 1.7f), 0.f);
    case FEATHER: return (0.5f + 0.5f * held(t / 0.3f)) * powf(mostf(1.f - powf(mostf((t - 0.6f) / 0.4f, 0.f), 2.6f), 0.f), 0.6f);
    default: return powf(mostf(sinf(t * FPI), 0.f), 0.8f);
    }
}

/// What a kind is when nothing else is said: how broad and how high for its length, how far it bends, how it lifts, and how much of its
/// breadth is before its keel.
typedef struct { double wide, high, bend; D2 lift; float fore; } Usual;
static Usual usual(int kind) {
    switch (kind) {
    case HORN: return (Usual){0.24, 0.1, 55., {{10., 45.}}, 0.5f};
    case THORN: return (Usual){0.26, 0.11, 12., {{15., 30.}}, 0.5f};
    case SPIKE: return (Usual){0.17, 0.07, 0., {{8., 14.}}, 0.5f};
    case LEAF: return (Usual){0.34, 0.075, 18., {{14., 34.}}, 0.5f};
    case FLAME: return (Usual){0.28, 0.08, 46., {{12., 36.}}, 0.5f};
    case SICKLE: return (Usual){0.2, 0.055, 42., {{12., 34.}}, 0.36f};
    case FEATHER: return (Usual){0.19, 0.03, 16., {{8., 16.}}, 0.38f};
    default: return (Usual){0.13, 0.05, 250., {{0., 0.}}, 0.5f};
    }
}
RHornBlade thorn_new(Text kind, double length) {
    Usual u = usual(kind_of(kind));
    return (RHornBlade){.kind = kind, .long_ = length, .wide = u.wide * length, .high = u.high * length, .bend = u.bend, .lift = u.lift, .fine = 1.};
}

static V3 thin(D3 p) { return v3((float)p.c[0], (float)p.c[1], (float)p.c[2]); }
static size_t before(size_t i) { return i ? i - 1 : 0; }

/// Its line with the way out at each place, evenly spaced: from its root to its tip.
static Outs line_of(Mem *m, const RHornBlade *b, size_t n) {
    V3 at = thin(b->at);
    if (b->spine.n > 1) {
        V3s p = loft_even(m, loft_curve(m, EACH_OF(V3s, x, b->spine, thin(x)), 12), n);
        return MANY_OF(Outs, n, i, ({ V3 w = unit(sub(AT(p, least_of(i + 1, n - 1)), AT(p, before(i)))); (Out){add(at, p.p[i]), unit(sub(AXIS_Z, mul(w, Z(w))))}; }));
    }
    float step = (float)b->long_ / (float)(n - 1); V3 p = at; int kind = kind_of(b->kind); bool crescent = IS(b->kind, "crescent");
    return MANY_OF(Outs, n, i, ({
        float t = (float)i / (float)(n - 1);
        // A flame turns the one way and then the other; the others more and more towards their tips.
        float turned = kind == FLAME ? sinf(t * 5.4f) * 0.75f + t * 0.35f : crescent ? t - 0.5f : t * 0.55f + t * t * 0.45f;
        float a = (float)drad(b->turn + b->bend * (double)turned), e = (float)drad(b->lift.c[0] + (b->lift.c[1] - b->lift.c[0]) * (double)t);
        V3 flat = v3(sinf(a), cosf(a), 0.f), w = add(mul(flat, cosf(e)), v3(0.f, 0.f, sinf(e))), out = add(mul(flat, -sinf(e)), v3(0.f, 0.f, cosf(e))), here = p;
        p = add(p, mul(w, step));
        (Out){here, out}; }));
}

/// Half its breadth to either side of its keel at each of its places: left of the way it goes, and right.
static V2s sides_of(Mem *m, const RHornBlade *b, Floats ts, Outs line) {
    if (b->outline.n > 2) {
        V2s o = EACH_OF(V2s, p, b->outline, v2((float)p.c[0], (float)p.c[1])); size_t n = line.n;
        return LINE2(n, i, ({
            V3 p = line.p[i].p, w = unit(sub(line.p[least_of(i + 1, n - 1)].p, line.p[before(i)].p)); float l = mostf(hypotf(X(w), Y(w)), 1e-6f); V2 s = v2(Y(w) / l, -X(w) / l), to;
            for (int side = 0; side < 2; side++) {
                float k = side ? 1.f : -1.f, best = 0.f; bool any = false;
                for (size_t j = 0; j < o.n; j++) {
                    V2 a = o.p[j], c = o.p[(j + 1) % o.n], d = v2(X(s) * k, Y(s) * k), e = v2(X(c) - X(a), Y(c) - Y(a)); float den = X(d) * Y(e) - Y(d) * X(e);
                    if (fabsf(den) < 1e-9f) continue;
                    V2 r = v2(X(a) - X(p), Y(a) - Y(p)); float t = (X(r) * Y(e) - Y(r) * X(e)) / den, u = (X(r) * Y(d) - Y(r) * X(d)) / den;
                    if (t > 0.f && u >= 0.f && u <= 1.f) { best = any ? leastf(best, t) : t; any = true; }
                }
                to.c[side] = best;
            }
            to; }));
    }
    int kind = kind_of(b->kind); float fore = usual(kind).fore;
    return EACH_OF(V2s, t, ts, ({ float w = broad(kind, t) * (float)b->wide; v2(w * (1.f - fore), w * fore); }));
}

/// Where along it its places are: closer together where its outline turns, at a round tip, at the shoulder of a leaf.
enum { FINE = 160 };
static Floats places(Mem *m, const RHornBlade *b, Outs dense, size_t n) {
    bool drawn = b->outline.n > 2; int kind = kind_of(b->kind); float far[FINE + 1] = {0.f};
    for (int i = 0; i < FINE; i++) { float a = drawn ? 0.f : broad(kind, (float)i / (float)FINE), c = drawn ? 0.f : broad(kind, (float)(i + 1) / (float)FINE); far[i + 1] = far[i] + 1.f / (float)FINE + 0.55f * fabsf(c - a); }
    Floats ts = FLOATS(n, i, ({
        float x = far[FINE] * (float)i / (float)(n - 1); size_t k = few(PARTED((size_t)FINE + 1, y, far[y] < x), 1, FINE);
        ((float)(k - 1) + held((x - far[k - 1]) / (far[k] - far[k - 1]))) / (float)FINE; }));
    if (!drawn) return ts;
    // A corner somebody drew is a corner: a place just before it and one just after, for it may be a step.
    for (size_t j = 0; j < b->outline.n; j++) {
        V2 q = v2((float)b->outline.p[j].c[0], (float)b->outline.p[j].c[1]); float best = 0.f, near = 0.f;
        for (size_t i = 0; i < FINE; i++) {
            V3 a = AT(dense, i).p, c = AT(dense, i + 1).p; V2 d = v2(X(c) - X(a), Y(c) - Y(a));
            float k = held(((X(q) - X(a)) * X(d) + (Y(q) - Y(a)) * Y(d)) / mostf(X(d) * X(d) + Y(d) * Y(d), 1e-12f)), off = hypotf(X(a) + X(d) * k - X(q), Y(a) + Y(d) * k - Y(q));
            if (!i || rank(off) < rank(best)) { best = off; near = ((float)i + k) / (float)FINE; }
        }
        FOR(float, t, near - 0.002f, near + 0.002f) if (t >= 0.002f && t < 0.998f) PUSH(m, ts, t);
    }
    loft_sort(ts);
    size_t kept = 0;
    for (size_t i = 0; i < ts.n; i++) if (!i || !(ts.p[i] - ts.p[kept - 1] < 1e-3f)) ts.p[kept++] = ts.p[i];
    ts.n = kept;
    return ts;
}

static void drawn_to(const RHornBlade *b, Loft *to) {
    Mem *m = to->m;
    float bent = (float)(fabs(b->bend) + fabs(b->lift.c[1] - b->lift.c[0]) + fabs(b->twist));
    size_t n = few(spot(roundf((12.f + bent / 9.f) * (float)b->fine)), 6, 96) + (b->outline.n > 2 ? b->outline.n * 6 : 0);
    Outs dense = line_of(m, b, FINE + 1); Floats ts = places(m, b, dense, n);
    n = ts.n;
    Outs line = EACH_OF(Outs, t, ts, ({ float x = t * (float)FINE; size_t i = least_of(spot(x), FINE - 1); Out a = dense.p[i], c = dense.p[i + 1]; float k = x - (float)i; (Out){add(mul(a.p, 1.f - k), mul(c.p, k)), unit(add(mul(a.n, 1.f - k), mul(c.n, k)))}; }));
    V2s sides = sides_of(m, b, ts, line); float most_ = 1e-6f, high = (float)b->high;
    for (size_t i = 0; i < sides.n; i++) most_ = mostf(most_, X(sides.p[i]) + Y(sides.p[i]));
    // Its rim is as broad all along, but where it runs out into the tip.
    float rim = leastf(most_ * 0.11f, (float)b->long_ * 0.03f), lip = IS(b->kind, "feather") ? 0.16f : 0.3f; bool rooted = b->spine.n > 1 || IS(b->kind, "crescent");
    Rows rings = ROWS(n, i, ({
        V3 p = line.p[i].p, u0 = line.p[i].n, w = unit(sub(line.p[least_of(i + 1, n - 1)].p, line.p[before(i)].p)), s0 = cross(u0, w);
        float an = rad((float)b->twist * ts.p[i] + (float)b->roll), sn = sinf(an), cs = cosf(an), r = X(sides.p[i]), l = Y(sides.p[i]);
        V3 u = add(mul(u0, cs), mul(s0, sn)), s = sub(mul(s0, cs), mul(u0, sn));
        // The root is rounded off: it goes into what it stands on.
        float share = leastf((r + l) / most_, 1.f), root = rooted ? 1.f : sqrtf(leastf(ts.p[i] / 0.06f, 1.f)), h = high * powf(share, 0.75f) * root;
        V3 half[2][7];
        for (int q = 0; q < 2; q++) {
            float side = q ? -1.f : 1.f, wd = q ? l : r, edge = leastf(leastf(rim, wd * 0.4f) / mostf(wd, 1e-6f), 0.4f);
            V2 on[7] = {v2(0.f, 0.03f), v2(edge * 0.42f, lip), v2(edge, lip * 1.02f), v2(edge * 1.4f, lip * 0.55f)};
            FOR(V2, x, v2(0.3f, 0.13f), v2(0.62f, 0.36f), v2(0.86f, 0.7f)) on[4 + x_i] = v2(edge * 1.4f + (1.f - edge * 1.4f) * X(x), lip * 0.55f + (1.f - lip * 0.55f) * Y(x));
            for (int j = 0; j < 7; j++) half[q][j] = add(p, add(mul(s, side * wd * root * (1.f - X(on[j]))), mul(u, h * Y(on[j]))));
        }
        V3s ring = {0};
        for (int j = 0; j < 7; j++) PUSH(m, ring, half[0][j]);
        PUSH(m, ring, add(p, mul(u, h)));
        for (int j = 7; j-- > 0;) PUSH(m, ring, half[1][j]);
        // Its back is a shallow bow.
        FOR(float, x, -0.86f, -0.4f, 0.4f, 0.86f) PUSH(m, ring, add(p, sub(mul(s, x * root * (x < 0.f ? l : r)), mul(u, h * 0.22f * mostf(1.f - x * x, 0.f) + h * 0.04f))));
        ring; }));
    // Shut behind its root, whatever way it goes.
    V3s first = AT(rings, 0); V3 mid = NO_AXIS; Rows all = {0};
    for (size_t i = 0; i < first.n; i++) mid = add(mid, first.p[i]);
    mid = mul(mid, 1.f / (float)first.n);
    PUSH(m, all, LINE(first.n, i, mid));
    APPEND(all, rings);
    V3s end = LAST(all);
    for (size_t i = 0; i < end.n; i++) end.p[i] = LAST(line).p;
    loft_rings(to, all, true, false, PLAIN);
    for (uint32_t k = 0; k < b->barbs; k++) {
        // Thorns out of its outer edge, each lying along it and turning away: the side it bends away from.
        float t = 0.24f + 0.5f * ((float)k + 0.5f) / (float)b->barbs; size_t i = spot(t * (float)(n - 1));
        V3 p = AT(line, i).p, out = line.p[i].n, w = unit(sub(AT(line, i + 1).p, p)), s = cross(out, w);
        float side = b->bend >= 0. ? -1.f : 1.f, length = (float)b->long_ * 0.24f * (1.f - 0.45f * t);
        V3 from = add(p, mul(s, side * 0.45f * (side > 0.f ? X(sides.p[i]) : Y(sides.p[i])))), toward = unit(add(w, mul(s, side * 0.55f)));
        RHornBlade one = *b;
        one.spine = MANY_OF(D3s, 5, j, ({ float x = (float)j / 4.f; wide(add(from, add(mul(toward, length * x), add(mul(s, side * length * 0.32f * x * x), mul(out, length * 0.12f * x))))); }));
        one.wide = (double)length * 0.34; one.high = b->high * 0.55; one.barbs = 0; one.kind = W("thorn"); one.long_ = (double)length; one.mirror = false; one.outline = (D2s){0}; one.twist = 0.; one.at = d3(0., 0., 0.);
        drawn_to(&one, to);
    }
}

/// Its skin put into `to`, its mirror image too if it has one.
void thorn_onto(const RHornBlade *b, Loft *to) {
    Loft one = loft_new(to->m);
    one.rub = to->rub;
    drawn_to(b, &one);
    loft_add(to, &one, loft_places(&one));
    if (b->mirror) { Loft o = FLIPPED(&one, p, v3(-X(p), Y(p), Z(p))); loft_add(to, &o, loft_places(&o)); }
}

/// A stone in its bezel.
void thorn_gem(Text kind, float r, V3 at, Loft *metal, Loft *stone, float fine) {
    Mem *m = metal->m; size_t n = few(spot(22.f * fine), 12, 64); int is = WHICH(kind, "round", "drop", "kite");
    #define RING(k_, z_) ({ float k = (k_), z = (z_); LINE(n, i, ({ \
        float a = ((float)i + 0.5f) / (float)n * FTAU, s = sinf(a), c = cosf(a); V2 p; \
        if (is == 0) p = v2(c * r * k, s * r * k); \
        /* A drop points up, a kite up and down. */ \
        else if (is == 1) { float q = powi(mostf(s, 0.f), 4); p = v2(c * r * 0.78f * k * (1.f - 0.45f * q), s * r * k * (1.f + 0.42f * q)); } \
        else if (is == 2) { float l = 1.f / (fabsf(c) / 0.68f + fabsf(s) / 1.35f), round = 0.86f, q = l * round + (1.f - round); p = v2(c * r * k * q, s * r * k * q); } \
        else p = v2(c * r * 0.76f * k, s * r * 1.12f * k); \
        add(at, v3(X(p), Y(p), z * r)); })); })
    // The bezel: up its outside, over a rolled lip, down to the stone.
    loft_rings(metal, KEPT(Rows, RING(1.42f, -0.12f), RING(1.4f, 0.1f), RING(1.27f, 0.2f), RING(1.24f, 0.34f), RING(1.17f, 0.43f), RING(1.06f, 0.42f), RING(0.99f, 0.3f), RING(0.97f, 0.12f)), true, false, PLAIN);
    // The stone: a girdle, a crown of facets, a table that bows a little.
    loft_rings(stone, KEPT(Rows, RING(1.f, 0.12f), RING(0.985f, 0.36f), RING(0.9f, 0.52f), RING(0.76f, 0.64f), RING(0.58f, 0.74f), RING(0.38f, 0.8f), RING(0.18f, 0.83f)), true, false, SMOOTH);
    loft_cap(stone, RING(0.18f, 0.83f), AXIS_Z, SMOOTH);
    #undef RING
}

LIST(RHornBlade, Blades);
/// Its blades, from the hindmost to the foremost, all of a size of 1.
static Blades blades_of(Mem *m, const RHornCluster *c) {
    Blades all = {0};
    #define MANY(usual) (c->many > 0 ? c->many : (usual))
    #define PUT(kind_, long__, turn_, bend_, x_, y_, z_, ...) do { \
        double way = (turn_); D3 where = d3(x_, y_, z_); RHornBlade b = thorn_new(kind_, long__); \
        b.turn = way; b.bend = (bend_); b.at = where; b.mirror = fabs(where.c[0]) > 1e-9 || (fabs(way) > 1e-9 && fabs(way - 180.) > 1e-9); \
        __VA_ARGS__; PUSH(m, all, b); } while (0)
    #define LIFT(lo, hi) b.lift = (D2){{lo, hi}}
    int kind = WHICH(c->kind, "crest", "wings", "wing", "horns", "pauldron", "clasp", "thorns", "flames", "crescent");
    uint32_t n;
    switch (kind) {
    case 0:
        n = MANY(4);
        for (uint32_t i = n; i-- > 0;) { double x = ((double)i + 1.) / (double)n; PUT(i % 2 ? W("horn") : W("sickle"), 0.74 - 0.34 * x, 14. + 72. * x, -34. - 18. * x, 0.03 + 0.07 * x, 0.02 - 0.05 * x, 0.02 * (1. - x), b.wide *= 1.15; if (!(i % 2)) b.barbs = 1); }
        PUT(W("leaf"), 0.3, 148., 40., 0.03, -0.04, 0.012, );
        PUT(W("leaf"), 0.36, 180., 0., 0., -0.03, 0.02, );
        PUT(W("spike"), 0.92, 0., 0., 0., 0., 0.03, LIFT(4., 10.); b.wide = 0.15);
        break;
    case 1: case 2:
        n = MANY(6);
        for (uint32_t row = 0; row < 2; row++) {
            uint32_t k = row ? (n + 1) / 2 + 1 : n;
            for (uint32_t i = k; i-- > 0;) {
                double x = (double)i / (double)((k > 2 ? k : 2) - 1), length = (row ? 0.34 : 0.62) * (0.62 + 0.38 * fabs(sin(x * 2.6 + 0.35)));
                PUT(W("sickle"), length, 34. + 82. * x, -38. + 10. * x, 0.05 + 0.05 * (1. - x), 0.05 - 0.12 * x, 0.012 + 0.016 * (double)row + 0.012 * (1. - x), b.wide *= 1.12; LIFT(10., 26. + 10. * (1. - x)));
            }
        }
        PUT(W("horn"), 0.7, 26., -46., 0.05, 0.05, 0.036, b.wide *= 0.72; b.high *= 1.2);
        if (kind == 1) { PUT(W("leaf"), 0.42, 180., 0., 0., -0.03, 0.03, ); PUT(W("thorn"), 0.2, 152., 24., 0.03, -0.05, 0.02, ); }
        break;
    case 3:
        PUT(W("sickle"), 0.4, 98., -40., 0.06, 0., 0.008, );
        PUT(W("horn"), 0.86, 62., -118., 0.05, 0.02, 0.02, b.wide *= 0.86; LIFT(14., 34.); b.barbs = MANY(3) < 6 ? MANY(3) : 6);
        PUT(W("thorn"), 0.24, 24., -20., 0.04, 0.06, 0.03, );
        PUT(W("leaf"), 0.26, 140., 34., 0.04, -0.04, 0.02, );
        PUT(W("leaf"), 0.4, 180., 0., 0., -0.03, 0.03, );
        break;
    case 4:
        n = MANY(5);
        for (uint32_t i = n; i-- > 0;) { double x = (double)i / (double)((n > 2 ? n : 2) - 1); PUT(W("sickle"), 0.78 - 0.3 * x, 38. + 96. * x, -40. - 14. * x, 0.02, 0.04 - 0.1 * x, 0.012 + 0.02 * (1. - x), b.wide *= 1.3; LIFT(16., 44.); if (!(i % 2)) b.barbs = 1); }
        PUT(W("horn"), 0.56, 8., 40., -0.02, 0.06, 0.034, LIFT(22., 60.));
        PUT(W("leaf"), 0.3, -100., 30., -0.05, -0.02, 0.02, );
        PUT(W("leaf"), 0.36, 186., 14., 0., -0.05, 0.026, );
        break;
    case 5:
        n = MANY(3);
        for (uint32_t i = n; i-- > 0;) { double x = (double)i / (double)((n > 2 ? n : 2) - 1); PUT(W("sickle"), 0.5 - 0.12 * x, 72. + 40. * x, i % 2 ? 40. : -44., 0.05, 0.03 - 0.06 * x, 0.012 + 0.012 * (1. - x), b.wide *= 1.2); }
        PUT(W("flame"), 0.3, 24., -30., 0.03, 0.05, 0.03, );
        PUT(W("leaf"), 0.32, 152., 26., 0.04, -0.05, 0.022, );
        PUT(W("spike"), 0.62, 180., 0., 0., -0.04, 0.03, b.wide = 0.14);
        PUT(W("spike"), 0.3, 0., 0., 0., 0.04, 0.034, b.wide = 0.1);
        break;
    case 6:
        n = MANY(5);
        for (uint32_t i = 0; i < n; i++) { double x = (double)i / (double)((n > 2 ? n : 2) - 1); PUT(W("thorn"), 0.5 - 0.2 * fabs(sin(x * 7.)), 18. + 150. * x, i % 2 ? 24. : -40., 0.05, 0.05 - 0.1 * x, 0.01 + 0.006 * (double)(i % 2), LIFT(18., 46.)); }
        PUT(W("spike"), 0.56, 0., 0., 0., 0.03, 0.02, );
        PUT(W("spike"), 0.44, 180., 0., 0., -0.03, 0.02, );
        break;
    case 7:
        n = MANY(4);
        for (uint32_t i = n; i-- > 0;) { double x = ((double)i + 0.5) / (double)n; PUT(W("flame"), 0.66 - 0.28 * x, 10. + 104. * x, i % 2 ? 44. : -52., 0.04, 0.03 - 0.08 * x, 0.02 * (1. - x), ); }
        PUT(W("flame"), 0.8, 0., 0., 0., 0.02, 0.03, b.bend = 26.);
        PUT(W("leaf"), 0.3, 180., 0., 0., -0.03, 0.02, );
        break;
    case 8:
        PUT(W("crescent"), 1.35, 90., 236., -0.36, -0.12, 0., b.wide = 0.15; b.high = 0.05; b.mirror = false);
        PUT(W("spike"), 0.4, 0., 0., 0., 0.02, 0.02, );
        PUT(W("spike"), 0.4, 180., 0., 0., -0.02, 0.02, );
        PUT(W("spike"), 0.3, 90., 0., 0.02, 0., 0.02, );
        break;
    default:
        n = MANY(8) > 3 ? MANY(8) : 3;
        for (uint32_t i = 0; i < n; i++) { double length = i % 2 ? 0.3 : 0.5; PUT(W("spike"), length, 360. * (double)i / (double)n, 0., 0., 0., 0.004 * (double)((i + 1) % 2), b.wide = 0.36 * length; b.mirror = false; LIFT(4., 6.)); }
    }
    #undef LIFT
    #undef PUT
    #undef MANY
    if (kind == 2 || kind == 4) for (size_t i = 0; i < all.n; i++) all.p[i].mirror = false;
    return all;
}

void thorn_cluster(const RHornCluster *c, Loft o[2]) {
    Mem *m = o->m; double k = c->size; bool crescent = IS(c->kind, "crescent"), has = !IS(c->gem, "none") && !crescent;
    EACH(RHornBlade, b, blades_of(m, c)) {
        b.long_ *= k; b.wide *= k; b.high *= k * c->high;
        b.at = dmul(b.at, k);
        b.lift.c[1] += c->lift;
        b.fine = c->fine;
        thorn_onto(&b, &o[0]);
    }
    // What they all come out of.
    float r = 0.075f * (float)k; size_t n = few(place(20. * c->fine), 12, 64);
    V2s boss = V2S(v2(1.75f, -0.1f), v2(1.7f, 0.2f), v2(1.45f, 0.46f), v2(1.1f, 0.6f), v2(0.7f, 0.72f), v2(0.3f, 0.8f), v2(0.f, 0.82f));
    if (has) boss.n = 4;
    for (size_t i = 0; i < boss.n; i++) boss.p[i] = v2(X(boss.p[i]) * r, Y(boss.p[i]) * r);
    if (!crescent && !IS(c->kind, "star")) loft_turned(&o[0], NO_AXIS, AXIS_Z, AXIS_X, boss, n, 1.12f, PLAIN);
    if (has) thorn_gem(c->gem, r * 1.02f, v3(0.f, 0.f, r * 0.5f), &o[0], &o[1], (float)c->fine);
}

static double mix(double a, double b, double t) { return a + (b - a) * t; }

/// A wing, feather by feather: the long ones off its arm in a fan, shorter rows over their roots.
void thorn_wing(const RHornWing *w, Loft *out) {
    static const double LONG[4] = {1., 0.52, 0.32, 0.22}, WIDE[4] = {1., 0.86, 0.72, 0.6};
    Mem *m = out->m; Loft one = loft_new(m); double k = w->long_ / 1.08, o = w->open, n = (double)w->many;
    // Up from its root to the wrist, and out along the hand; folded, the wrist is high and the hand hangs.
    D3s arm = KEPT(D3s, d3(0., 0., 0.), d3(mix(0.1, 0.2, o), mix(0.24, 0.17, o), 0.03), d3(mix(0.2, 0.42, o), mix(0.36, 0.3, o), 0.035), d3(mix(0.25, 0.56, o), mix(0.2, 0.33, o), 0.015));
    for (size_t i = 0; i < arm.n; i++) arm.p[i] = dmul(arm.p[i], k);
    V3s line = loft_even(m, loft_curve(m, EACH_OF(V3s, p, arm, thin(p)), 12), 65);
    for (uint32_t row = 0; row < w->rows; row++) {
        uint32_t count = w->many, q = row < 3 ? row : 3;
        if (row) { count = (uint32_t)place(n * (0.92 - 0.1 * (double)row)); if (count < 3) count = 3; }
        for (uint32_t i = 0; i < count; i++) {
            // 0 by the body, 1 the outermost.
            double x = (double)i / (double)(count - 1 > 1 ? count - 1 : 1), s = 0.06 + 0.9 * pow(x, 0.92), hand = most((x - 0.45) / 0.55, 0.);
            double length = (0.34 + 0.34 * pow(least(x * 1.35, 1.), 1.4) - 0.06 * hand * hand) * LONG[q];
            D3 p = wide(AT(line, place(round(s * 64.)))); double z = 0.006 * (double)row + 0.004 * (1. - x); bool feather = IS(w->of, "feather");
            RHornBlade b = thorn_new(w->of, length * k);
            b.turn = mix(188. - 22. * x, 172. - 34. * least(x / 0.45, 1.) - 72. * pow(hand, 0.9), o);
            b.bend = feather ? mix(6., 16., hand) : 30.;
            b.lift = (D2){{4. + 3. * (double)row, -4. + 2. * (double)row}};
            b.roll = -9.;
            b.at = d3(p.c[0], p.c[1] - 0.004 * k, p.c[2] + z * k);
            b.fine = w->fine * (row > 1 ? 0.6 : 0.8);
            b.wide = k * 0.115 * WIDE[q] * within(8. / n, 0.45, 1.25);
            b.high = k * 0.013 * w->high;
            thorn_onto(&b, &one);
        }
    }
    // The arm they stand on.
    RHornBlade b = thorn_new(W("horn"), k * 0.7);
    b.spine = arm; b.wide = k * 0.075; b.high = k * 0.034 * w->high; b.fine = w->fine; b.at = d3(0., 0., 0.02 * k);
    thorn_onto(&b, &one);
    if (w->pair) { Loft o2 = FLIPPED(&one, p, v3(-X(p), Y(p), Z(p))); loft_add(&one, &o2, loft_places(&o2)); }
    loft_add(out, &one, loft_places(&one));
}

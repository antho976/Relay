// src/forge/carry.rs in C: what else hangs from a belt: a pouch, a flask, a quiver of arrows. As a scabbard does, each has the belt
// behind the origin, hangs below it and looks to -Y, and its straps go over the belt.
#include "forge/in.h"
#include "orn/orn.h"

/// A sheet of leather along a path of (out, up), `wide` across it; `side` is 1 when its outer side is on the left of the way it goes,
/// seen from its right, -1 for the other. `cut`: how far along the path it goes grows less toward its sides.
typedef struct { V3s path; float wide, thick, side; bool cut; } Flap;

static float cut_at(const Flap *f, float u) { return f->cut ? 1.f - 0.26f * (1.f - sqrtf(1.f - powi(leastf(fabsf(u), 1.f), 4))) : 1.f; }

/// Where on it, its place across and along, `h` up from its under side, and the way out there.
static Out flap_at(const Flap *f, float u, float v, float h) {
    size_t n = f->path.n - 1; const V3 *p = f->path.p;
    float x = withinf(v * cut_at(f, u), 0.f, 1.f) * (float)n;
    size_t k = least_of(spot(x), n - 1);
    #define GOES(k) unit(sub(p[least_of((k) + 1, n)], p[(k) ? (k) - 1 : 0]))
    float t = x - (float)k;
    V3 w = unit(add(mul(GOES(k), 1.f - t), mul(GOES(k + 1), t))), out = cross(v3(f->side, 0.f, 0.f), w);
    #undef GOES
    return (Out){add(add(mul(p[k], 1.f - t), mul(p[k + 1], t)), add(v3(u * f->side * f->wide / 2.f, 0.f, 0.f), mul(out, h))), out};
}

static void flap_draw(const Flap *f, Loft *k) {
    Mem *m = k->m;
    enum { N = 28, ROWS_ = 40 };
    float t = f->thick, e = t * 0.32f;
    Floats us = FLOATS(N + 1, i, ({ float x = (float)i / (float)N * 2.f - 1.f; signum(x) * (1.f - powf(1.f - fabsf(x), 1.25f)); }));
    Rows rings = ROWS(ROWS_ + 1, j, ({
        float v = (float)j / (float)ROWS_; V3s r = {0};
        for (size_t i = 0; i <= N; i++) PUSH(m, r, flap_at(f, us.p[i], v, t).p);
        // Round the edge and back along the under side.
        PUSH(m, r, add(flap_at(f, 1.f, v, t * 0.5f).p, v3(e * f->side, 0.f, 0.f)));
        for (size_t i = N + 1; i-- > 0;) PUSH(m, r, flap_at(f, us.p[i], v, 0.f).p);
        PUSH(m, r, add(flap_at(f, -1.f, v, t * 0.5f).p, v3(-e * f->side, 0.f, 0.f)));
        r; }));
    loft_rings(k, rings, true, false, PLAIN);
    // Its two cut ends: from the outer line to the inner, by its own thickness.
    for (int j = 0; j < 2; j++) {
        V3s r = rings.p[j ? ROWS_ : 0], a = LINE(N + 1, i, r.p[i]), b = LINE(N + 1, i, r.p[2 * N + 2 - i]);
        loft_rings(k, j ? THE(Rows, a, b) : THE(Rows, b, a), false, false, PLAIN);
    }
}

/// A line of it a little in from its edge, round from one side to the other, and the ways out.
static Outs hem(Mem *m, const Flap *f, float inset, float from) {
    float k = 1.f - inset / (f->wide / 2.f), all = -0.f; Outs l = {0};
    for (size_t i = 1; i < f->path.n; i++) all += len(sub(f->path.p[i], f->path.p[i - 1]));
    #define V(i) from + (1.f - inset / all - from) * (float)(i) / 30.f
    for (int i = 0; i <= 30; i++) PUSH(m, l, flap_at(f, k, V(i), f->thick));
    for (int i = 1; i < 60; i++) PUSH(m, l, flap_at(f, k * (1.f - (float)i / 30.f), 1.f - inset / all, f->thick));
    for (int i = 30; i >= 0; i--) PUSH(m, l, flap_at(f, -k, V(i), f->thick));
    #undef V
    return l;
}
static V3s places_of(Mem *m, Outs l) { return LINE(l.n, i, l.p[i].p); }
static V3s ways_of(Mem *m, Outs l) { return LINE(l.n, i, l.p[i].n); }
static V3s same_way(Mem *m, size_t n, V3 up) { return LINE(n, i, up); }

/// A loop from a thing's back up before the belt, over it and down behind.
static void over(Loft *hide, Loft *metal, Loft *thread, float x, float low, float belt, float wide, float y) {
    Mem *m = hide->m;
    float t = 0.0026f;
    Flap f = {loft_curve(m, V3S(v3(x, y, low), v3(x, y - 0.0005f, low * 0.4f - belt * 0.3f), v3(x, -0.0012f, 0.f), v3(x, -0.0010f, belt / 2.f - 0.001f), v3(x, 0.0028f, belt / 2.f + 0.0036f), v3(x, 0.0072f, belt / 2.f - 0.001f), v3(x, 0.0074f, 0.f), v3(x, 0.0074f, -belt / 2.f - 0.012f)), 8), wide, t, 1.f, false};
    flap_draw(&f, hide);
    SIDES(s) {
        Outs l = MANY_OF(Outs, 28, i, flap_at(&f, s * (1.f - 0.0028f / (wide / 2.f)), (float)(i + 2) / 60.f, t));
        join_stitches(thread, places_of(m, l), ways_of(m, l), 0.0042f, 0.00045f);
    }
    Out p = flap_at(&f, 0.f, 0.06f, t);
    join_rivet(metal, p.p, p.n, wide * 0.13f, true);
}

size_t carry_mats(const RCarry *c, const char *const **out) {
    static const char *const ALL[] = {"Leather", "Brass", "Thread", "Wood", "Feather"};
    *out = ALL;
    return c->is == CARRY_POUCH ? 3 : c->is == CARRY_FLASK ? 4 : 5;
}

/// A pouch's body: flat at its back, full in front and lower down, its corners round.
typedef struct { float w, h, d, top; } Pouch;
static V3s body(Mem *m, const Pouch *o, float v) {
    // From its foot, 0, to its mouth, 1.
    float foot = sqrtf(1.f - sq(1.f - leastf(v / 0.16f, 1.f))), full = 0.80f + 0.20f * sinf(FPI * (v * 0.86f + 0.06f));
    float a = o->w / 2.f * (0.90f + 0.10f * foot) * (1.f - 0.05f * v) + 0.f, b = o->d * full * (0.30f + 0.70f * foot) * (1.f - 0.22f * v * v);
    return LINE(56, i, ({
        float t = (float)i / 56.f * FTAU, s = sinf(t), c = cosf(t);
        // -1 in front to 1 at its back.
        float y = s < 0.f ? -b * powf(fabsf(s), 0.62f) : 0.0015f * s;
        add(v3(a * signum(c) * powf(fabsf(c), s < 0.f ? 0.50f : 0.34f), y - 0.002f, o->top - o->h * (1.f - v)), v3(0.f, -0.f, 0.f)); }));
}
static float front(Mem *m, const Pouch *o, float z) {
    V3s r = body(m, o, withinf(1.f - (o->top - z) / o->h, 0.f, 1.f)); float y = 3.40282346638528859812e38f;
    for (size_t i = 0; i < r.n; i++) y = leastf(y, Y(r.p[i]));
    return y;
}

static void pouch(Loft o[3], const RCarryPouch *c) {
    Mem *m = o->m; Loft *hide = &o[0], *brass = &o[1], *thread = &o[2];
    float w = (float)c->wide, h = (float)c->tall, belt = (float)c->belt, top = -belt / 2.f - 0.006f; Pouch q = {w, h, (float)c->deep, top};
    Rows rings = EACH_OF(Rows, v, THE(Floats, 0.f, 0.012f, 0.03f, 0.06f, 0.10f, 0.16f, 0.24f, 0.34f, 0.45f, 0.56f, 0.67f, 0.78f, 0.88f, 0.95f, 1.f), body(m, &q, v));
    loft_rings(hide, rings, true, false, SMOOTH);
    loft_cap(hide, rings.p[0], v3(0.f, 0.f, -1.f), SMOOTH);
    loft_cap(hide, LAST(rings), AXIS_Z, PLAIN);
    // The piping where its front is sewn to its side, and the stitches beside it.
    SIDES(s) {
        V3s line = LINE(25, i, body(m, &q, (float)(i + 2) / 27.f).p[s > 0.f ? 52 : 32]);
        BAR(hide, line, 8, k, 0.0013f);
        join_stitches(thread, MOVED(p, line, add(p, v3(-s * 0.0042f, -0.0012f, 0.f))), same_way(m, line.n, unit(v3(s * 0.45f, -1.f, 0.f))), 0.0042f, 0.0005f);
    }
    // The flap: from its back over its mouth and down before it, its lower corners round.
    float reach = h * 0.62f, lip = front(m, &q, top);
    V3s path = V3S(v3(0.f, 0.0002f, top - h * 0.10f), v3(0.f, 0.0006f, top - 0.001f), v3(0.f, -0.003f, top + 0.0035f), v3(0.f, lip * 0.5f, top + 0.0045f), v3(0.f, lip - 0.0004f, top + 0.0016f));
    for (int i = 1; i <= 6; i++) { float z = top - reach * (float)i / 6.f; PUSH(m, path, v3(0.f, front(m, &q, z) - 0.0012f, z)); }
    Flap f = {loft_curve(m, path, 6), w + 0.005f, 0.0028f, -1.f, true};
    loft_touched(hide, 0.35f);
    flap_draw(&f, hide);
    loft_touched(hide, 0.f);
    Outs l = hem(m, &f, 0.0045f, 0.30f);
    join_stitches(thread, places_of(m, l), ways_of(m, l), 0.0044f, 0.0005f);
    // What shuts it.
    Out at = flap_at(&f, 0.f, 0.90f, 0.0028f);
    if (IS(c->shut, "buckle")) {
        float low = top - h * 0.93f;
        V3s line = loft_curve(m, V3S(flap_at(&f, 0.f, 0.52f, 0.0028f).p, flap_at(&f, 0.f, 0.70f, 0.0030f).p, flap_at(&f, 0.f, 0.86f, 0.0032f).p, add(flap_at(&f, 0.f, 1.f, 0.0032f).p, v3(0.f, -0.0004f, -0.002f)), v3(0.f, front(m, &q, top - h * 0.80f) - 0.0022f, top - h * 0.80f), v3(0.f, front(m, &q, low) - 0.0014f, low)), 8);
        V3s up = LINE(line.n, i, cross(v3(-1.f, 0.f, 0.f), unit(sub(line.p[least_of(i + 1, line.n - 1)], line.p[i ? i - 1 : 0]))));
        loft_touched(hide, 0.5f);
        join_strap(&(Strap){.line = line, .up = up, .wide = withinf(w * 0.15f, 0.010f, 0.024f), .thick = 0.0022f, .has_buckle = true, .buckle = 0.62f, .rivets = true}, hide, brass, thread);
        loft_touched(hide, 0.f);
    } else if (IS(c->shut, "button")) { loft_touched(brass, 0.6f); join_rivet(brass, at.p, at.n, withinf(w * 0.055f, 0.004f, 0.009f), true); loft_touched(brass, 0.f); }
    SIDES(s) over(hide, brass, thread, s * w * 0.27f, top - h * 0.16f, belt, withinf(w * 0.17f, 0.014f, 0.032f), 0.0012f);
}

static void flask(Loft o[4], const RCarryFlask *f) {
    Mem *m = o->m; Loft *hide = &o[0], *brass = &o[1], *thread = &o[2], *wood = &o[3];
    float r = (float)f->r, h = (float)f->tall, belt = (float)f->belt, drop = belt / 2.f + r * 0.55f, neck = -drop, foot = neck - h;
    #define C(z) v3(0.f, -r * 0.74f, z)
    // Boiled leather, a pear pressed flat, sewn up both sides.
    V2s shape = loft_flat_of(m, loft_curve(m, V3S(v3(0.f, 0.f, 0.f), v3(r * 0.42f, 0.001f, 0.f), v3(r * 0.78f, h * 0.05f, 0.f), v3(r, h * 0.27f, 0.f), v3(r * 0.92f, h * 0.48f, 0.f), v3(r * 0.60f, h * 0.70f, 0.f), v3(r * 0.34f, h * 0.82f, 0.f), v3(r * 0.27f, h * 0.93f, 0.f), v3(r * 0.29f, h, 0.f)), 6));
    loft_turned(hide, C(foot), AXIS_Z, AXIS_X, shape, 56, 0.70f, SMOOTH);
    SIDES(s) {
        V3s line = LINE(shape.n - 9, i, ({ V2 p = shape.p[i + 5]; add(C(foot + Y(p)), v3(s * (X(p) + 0.0006f), 0.f, 0.f)); }));
        BAR(hide, line, 8, k, 0.0024f * (0.5f + 0.5f * sqrtf(mostf(sinf(FPI * k), 0.f))));
        join_stitches(thread, MOVED(p, line, add(p, v3(-s * 0.0040f, -r * 0.055f, 0.f))), same_way(m, line.n, TO_US), 0.0052f, 0.0006f);
    }
    // A brass mouth, and a stopper on a cord.
    loft_touched(brass, 0.4f);
    float q = r * 0.29f;
    loft_turned(brass, C(neck - 0.012f), AXIS_Z, AXIS_X, THE(V2s, v2(q * 0.98f, 0.f), v2(q * 1.16f, 0.001f), v2(q * 1.16f, 0.004f), v2(q * 1.05f, 0.006f), v2(q * 1.05f, 0.014f), v2(q * 1.20f, 0.016f), v2(q * 1.24f, 0.018f), v2(q * 1.18f, 0.0205f), v2(q * 0.8f, 0.0205f)), 40, 0.86f, PLAIN);
    loft_touched(wood, 0.7f);
    V2s knob = V2S(v2(q * 0.80f, 0.f), v2(q * 0.92f, 0.010f));
    APPEND(knob, loft_flat_of(m, loft_curve(m, V3S(v3(q * 0.62f, 0.012f, 0.f), v3(q * 0.56f, 0.016f, 0.f), v3(q * 0.90f, 0.0205f, 0.f), v3(q * 1.10f, 0.027f, 0.f), v3(q * 0.92f, 0.0335f, 0.f), v3(q * 0.46f, 0.0372f, 0.f), v3(0.f, 0.038f, 0.f)), 5)));
    loft_turned(wood, C(neck + 0.004f), AXIS_Z, AXIS_X, knob, 40, 1.f, PLAIN);
    // A strap round its shoulders that goes up to the belt.
    float z = foot + h * 0.60f, y = z - foot; size_t i1 = few(PARTED(shape.n, e, Y(shape.p[e]) < y), 1, shape.n - 1); V2 a0 = shape.p[i1 - 1], b0 = shape.p[i1];
    float rr = X(a0) + (X(b0) - X(a0)) * withinf((y - Y(a0)) / mostf(Y(b0) - Y(a0), 1e-6f), 0.f, 1.f);
    #define ROUND(a, k) ({ float a_ = (a), s_ = sinf(a_), c_ = cosf(a_); add(C(z), v3(c_ * (rr + (k)), s_ * (rr + (k)) * 0.70f, 0.f)); })
    loft_hoop(hide, LINE(64, i, ROUND((float)i / 64.f * FTAU, 0.0003f)), AXIS_Z, THE(V2s, v2(0.f, -0.007f), v2(0.0022f, -0.0066f), v2(0.0026f, -0.005f), v2(0.0026f, 0.005f), v2(0.0022f, 0.0066f), v2(0.f, 0.007f)), PLAIN);
    FOR(float, a, -FPI / 2.f - 0.6f, -FPI / 2.f + 0.6f) join_rivet(brass, ROUND(a, 0.0026f), unit(v3(cosf(a), sinf(a) * 1.4f, 0.f)), 0.0028f, false);
    #undef ROUND
    #undef C
    over(hide, brass, thread, 0.f, z, belt, 0.022f, -0.0016f);
}

/// A quiver's own axis goes down from its mouth; worn, it leans back.
typedef struct { float all, r, st, ct, drop; } Quiver;
static V3 worn(const Quiver *q, V3 p) { float x = X(p), z = Z(p); return v3(x * q->ct + z * q->st, Y(p) - q->r * 0.80f - 0.006f, z * q->ct - x * q->st - q->drop); }
static V3s ring(Mem *m, const Quiver *o, float z, float k) {
    float t = withinf(z / o->all, 0.f, 1.f), q = o->r * (1.f - 0.24f * t) + k;
    return LINE(48, i, ({ float a = (float)i / 48.f * FTAU, s = sinf(a), c = cosf(a); worn(o, v3(c * q, s * q * 0.78f, o->r * 0.5f - z)); }));
}
static void band(Loft *k, const Quiver *o, V3 axis, float z, float w, float t) { loft_hoop(k, ring(k->m, o, z, 0.f), axis, THE(V2s, v2(-0.0004f, -w / 2.f), v2(t * 0.8f, -w / 2.f), v2(t, -w / 2.f + t * 0.5f), v2(t, w / 2.f - t * 0.5f), v2(t * 0.8f, w / 2.f), v2(-0.0004f, w / 2.f)), PLAIN); }

static void arrow(Loft o[5], const Quiver *q, uint32_t i, uint32_t many, Dice *dice) {
    Mem *m = o->m; Loft *thread = &o[2], *wood = &o[3], *feather = &o[4];
    // Spread as seeds are in a flower.
    float far = sqrtf(((float)i + 0.5f) / (float)many) * q->r * 0.70f, a = (float)i * 2.399963f, s = sinf(a), c = cosf(a), shaft = 0.0040f;
    float j0 = dice_from(dice, -0.004f, 0.004f);
    float high = 0.155f + dice_from(dice, -0.022f, 0.022f);
    float j1 = dice_from(dice, -0.006f, 0.006f);
    float j2 = dice_from(dice, -0.005f, 0.005f);
    V3 foot = v3(c * far * 0.62f + j0, s * far * 0.45f, q->r * 0.5f - q->all * 0.96f), head = v3(c * far * 1.05f + j1, s * far * 0.80f + j2, q->r * 0.5f + high), way = unit(sub(head, foot));
    #define E(z) sub(head, mul(way, z))
    BAR(wood, V3S(worn(q, foot), worn(q, E(0.09f)), worn(q, E(0.012f)), worn(q, E(0.f))), 12, k, shaft);
    // A nock cut across its end: two horns.
    float turn = dice_from(dice, 0.f, FTAU);
    V3 side = unit(cross(way, v3(cosf(turn), sinf(turn), 0.31f))), third = cross(way, side);
    SIDES(k) BAR(wood, V3S(worn(q, add(E(0.001f), mul(side, k * shaft * 0.62f))), worn(q, add(E(-0.007f), mul(side, k * shaft * 0.66f)))), 8, u, shaft * 0.42f);
    // Three vanes, bound on below.
    static const float EDGE[7][2] = {{0.100f, 0.f}, {0.088f, 0.0040f}, {0.066f, 0.0085f}, {0.044f, 0.0115f}, {0.028f, 0.0125f}, {0.022f, 0.0105f}, {0.020f, 0.f}};
    for (int v = 0; v < 3; v++) {
        float b = (float)v * FTAU / 3.f + FPI / 6.f, sb = sinf(b), cb = cosf(b);
        V3 out = add(mul(side, cb), mul(third, sb)), flat = cross(way, out);
        float bend = dice_from(dice, -0.0012f, 0.0012f);
        for (int back = 0; back < 2; back++) {
            float t = back ? -0.00025f : 0.00025f;
            Rows rows = ROWS(19, j, ({
                size_t w = j / 3; float f = (float)(j % 3) / 3.f, z, h;
                if (j == 18) { z = EDGE[6][0]; h = EDGE[6][1]; } else { z = EDGE[w][0] + (EDGE[w + 1][0] - EDGE[w][0]) * f; h = EDGE[w][1] + (EDGE[w + 1][1] - EDGE[w][1]) * f; }
                LINE(3, i, ({ float k = (float)i * 0.5f; worn(q, add(E(z + 0.003f * k), add(mul(out, shaft * 0.9f + h * k), mul(flat, t + bend * eased(k))))); })); }));
            if (!back) ROUND_AGAIN(rows);
            loft_rings(feather, rows, false, false, SMOOTH);
        }
    }
    FOR(float, z, 0.0185f, 0.1005f) loft_turned(thread, worn(q, E(z)), mul(unit(sub(worn(q, way), worn(q, NO_AXIS))), 1.f), AXIS_X, THE(V2s, v2(shaft * 0.9f, -0.0032f), v2(shaft * 1.12f, -0.0026f), v2(shaft * 1.12f, 0.0026f), v2(shaft * 0.9f, 0.0032f)), 12, 1.f, SMOOTH);
    #undef E
}

static void quiver(Loft o[5], const RCarryQuiver *c) {
    Mem *m = o->m; Loft *hide = &o[0], *brass = &o[1], *thread = &o[2];
    float all = (float)c->long_, belt = (float)c->belt, tilt = rad((float)c->tilt); Quiver q = {all, (float)c->r, sinf(tilt), cosf(tilt), belt / 2.f + 0.035f};
    // Down its outside, over its foot, up its inside a hand deep.
    Rows body = KEPT(Rows, ring(m, &q, all, -q.r * 0.60f), ring(m, &q, all, -q.r * 0.10f), ring(m, &q, all - 0.004f, 0.f));
    for (int i = 19; i >= 0; i--) PUSH(m, body, ring(m, &q, all * (float)i / 20.f, 0.f));
    PUSH(m, body, ring(m, &q, 0.001f, -0.0024f)); PUSH(m, body, ring(m, &q, 0.03f, -0.0026f)); PUSH(m, body, ring(m, &q, 0.12f, -0.0028f));
    loft_rings(hide, body, true, false, PLAIN);
    V3 axis = unit(sub(worn(&q, AXIS_Z), worn(&q, NO_AXIS)));
    loft_cap(hide, body.p[0], unit(sub(worn(&q, v3(0.f, 0.f, -1.f)), worn(&q, NO_AXIS))), PLAIN);
    loft_cap(hide, LAST(body), axis, PLAIN);
    // Bands of metal at its mouth and foot, one of leather between.
    loft_touched(brass, 0.45f);
    band(brass, &q, axis, 0.010f, 0.020f, 0.0013f);
    band(brass, &q, axis, all - 0.014f, 0.024f, 0.0013f);
    band(hide, &q, axis, all * 0.42f, 0.024f, 0.0022f);
    V3s seam = LINE(19, i, ring(m, &q, all * (float)(i + 1) / 20.f, 0.0002f).p[36]);
    SIDES(s) join_stitches(thread, MOVED(p, seam, add(p, v3(s * 0.0035f, 0.f, 0.f))), same_way(m, seam.n, TO_US), 0.0055f, 0.0006f);
    // The arrows, each its own way in it, their nocks up.
    Dice dice = dice_new(c->seed + 17);
    for (uint32_t i = 0; i < c->arrows; i++) arrow(o, &q, i, c->arrows, &dice);
    // Two straps of its own up to the belt.
    FOR(V2, s, v2(0.045f, 0.f), v2(all * 0.42f, -0.075f)) {
        V3 p = ring(m, &q, X(s), 0.0024f).p[36], end = v3(X(p) * 0.6f + Y(s) * 0.6f, -0.0014f, belt / 2.f - 0.001f); float x = X(end);
        V3s line = loft_curve(m, V3S(p, add(mul(add(p, end), 0.5f), v3(0.f, -0.004f, 0.f)), v3(x, -0.0022f, 0.f), end, v3(x, 0.0030f, belt / 2.f + 0.0040f), v3(x, 0.0076f, belt / 2.f - 0.002f), v3(x, 0.0076f, -belt / 2.f - 0.010f)), 9);
        V3s up = LINE(line.n, i, ({ V3 w = unit(sub(line.p[least_of(i + 1, line.n - 1)], line.p[i ? i - 1 : 0])); cross(unit(cross(w, v3(0.f, -1.f, 0.001f))), w); }));
        join_strap(&(Strap){.line = line, .up = up, .wide = 0.017f, .thick = 0.0024f, .rivets = true}, hide, brass, thread);
        size_t k = line.n / 4;
        join_buckle(brass, add(line.p[k], mul(up.p[k], 0.0026f)), unit(sub(line.p[k + 1], line.p[k])), up.p[k], 0.017f);
    }
}

void carry_parts(const RCarry *c, Loft o[5]) {
    if (c->is == CARRY_POUCH) pouch(o, &c->pouch); else if (c->is == CARRY_FLASK) flask(o, &c->flask); else quiver(o, &c->quiver);
}

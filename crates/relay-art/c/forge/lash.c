// src/forge/lash.rs in C: a strap from one thing to another, its ends folded round a ring and sewn, or riveted down.
#include "forge/in.h"

/// The way out all along it.
V3s girth_ways(Mem *m, const RLash *s, V3s p) {
    size_t n = p.n;
    V3 a = AT(p, 0), b = LAST(p), chord = sub(b, a), mid = mul(add(b, a), 0.5f);
    // What it turns about: the plane its line lies in, else the level.
    V3 area = NO_AXIS, out; float all = -0.f;
    for (size_t i = 1; i < n; i++) { area = add(area, cross(sub(p.p[i - 1], mid), sub(p.p[i], mid))); all += len(sub(p.p[i], p.p[i - 1])); }
    bool bows = len(area) > all * all * 0.004f;
    if (s->out.is) { D3 o = s->out.v; out = unit(v3((float)o.c[0], (float)o.c[1], (float)o.c[2])); }
    else if (bows) { V3 c = NO_AXIS; for (size_t i = 0; i < n; i++) c = add(c, p.p[i]); out = sub(mul(c, 1.f / (float)n), mid); }
    else out = fabsf(Z(unit(chord))) < 0.8f ? AXIS_Z : TO_US;
    V3 side = bows && !s->out.is ? unit(area) : unit(cross(out, chord));
    V3s one = LINE(n, i, unit(cross(unit(sub(p.p[least_of(i + 1, n - 1)], p.p[i ? i - 1 : 0])), side)));
    V3 sum = NO_AXIS;
    for (size_t i = 0; i < n; i++) sum = add(sum, one.p[i]);
    if (dot(sum, out) < 0.f) for (size_t i = 0; i < n; i++) one.p[i] = neg(one.p[i]);
    return one;
}

static float long_of(V3s l) { float s = -0.f; for (size_t i = 1; i < l.n; i++) s += len(sub(l.p[i], l.p[i - 1])); return s; }
/// So far along a line that has its ways out.
static Out along(V3s l, V3s u, float left) {
    for (size_t k = 1; k < l.n; k++) {
        V3 way = sub(l.p[k], l.p[k - 1]); float d = len(way);
        if (left <= d || k + 1 == l.n) { float f = leastf(left / mostf(d, 1e-9f), 1.f); return (Out){add(l.p[k - 1], mul(way, f)), unit(add(mul(AT(u, k - 1), 1.f - f), mul(AT(u, k), f)))}; }
        left -= d;
    }
    return (Out){AT(l, 0), AT(u, 0)};
}

void girth_parts(const RLash *s, Loft o[3]) {
    Mem *m = o->m; Loft *hide = &o[0], *metal = &o[1], *thread = &o[2];
    hide->woven = s->web;
    V3s p = LINE(s->pts.n, i, ({ D3 q = s->pts.p[i]; v3((float)q.c[0], (float)q.c[1], (float)q.c[2]); }));
    float wide = (float)s->wide, t = (float)s->thick; bool loops = IS(s->ends, "loops"), rivets = IS(s->ends, "rivets");
    float bar = loops ? (float)s->ring : 0.f;
    V3s up = girth_ways(m, s, p), line = LINE(p.n, i, add(p.p[i], mul(up.p[i], bar)));
    // Its two ends round the rings: all of it one piece.
    Outs on[2] = {{0}, {0}};
    float all = long_of(line);
    if (loops) {
        float back = leastf(mostf(wide * 1.3f, bar * 6.f), all * 0.3f);
        for (int end = 0; end < 2; end++) {
            // From this end inward, whichever it is.
            V3s l = AGAIN(line), u = AGAIN(up);
            if (end) { ROUND_AGAIN(l); ROUND_AGAIN(u); }
            V3 q0 = AT(u, 0), away = unit(sub(AT(l, 0), AT(l, 1))), heart = sub(l.p[0], mul(q0, bar));
            float r = bar + t / 2.f, lies = t * 0.5f + 0.0002f;
            // Round the ring, and back along the strap's own under side.
            for (int i = 1; i <= 14; i++) { float a = FPI * (float)i / 14.f, n = sinf(a), c = cosf(a); V3 w = add(mul(q0, c), mul(away, n)); PUSH(m, on[end], (Out){add(heart, mul(w, r)), w}); }
            // Straight off the ring, then up to lie against it.
            for (int i = 1; i <= 16; i++) {
                float k = (float)i / 16.f, e = leastf(k / 0.62f, 1.f), down = lies + mostf(2.f * bar + t * 0.5f - lies, 0.f) * (1.f - e * e * (3.f - 2.f * e));
                Out q = along(l, u, back * k);
                PUSH(m, on[end], (Out){sub(q.p, mul(q.n, down)), neg(q.n)});
            }
            // Sewn through both, across: seen on its outer side and on the end that comes back.
            FOR(float, k, 0.5f, 0.88f) {
                Out q = along(l, u, back * k), q1 = along(l, u, back * k + 0.001f);
                V3 across = cross(q.n, unit(sub(q1.p, q.p)));
                for (int j = 0; j < 2; j++) {
                    float h = j ? -lies - t * 0.5f : t; V3 v = j ? neg(q.n) : q.n;
                    V3s row = LINE(7, i, add(add(q.p, mul(q.n, h)), mul(across, wide * ((float)i / 6.f - 0.5f) * 0.84f)));
                    join_stitches(thread, row, LINE(7, i, v), withinf(wide * 0.12f, 0.0024f, 0.0042f), 0.0004f);
                }
            }
        }
    }
    Strap one = {.line = line, .up = up, .wide = wide, .thick = t, .has_buckle = s->buckle.is, .buckle = (float)s->buckle.v, .rivets = rivets, .sewn = s->sewn, .on = {on[0], on[1]}};
    join_strap(&one, hide, metal, thread);
    if ((s->web && !loops) || IS(s->ends, "sewn")) {
        // Cut webbing frays, and what goes into a seam is held there: its ends are turned under and sewn down, two rows across and a cross between.
        float deep = leastf(wide * 0.8f, all * 0.2f);
        for (int end = 0; end < 2; end++) {
            V3s l = AGAIN(line), u = AGAIN(up);
            if (end) { ROUND_AGAIN(l); ROUND_AGAIN(u); }
            // On the side that is seen: an end that only got thicker underneath would look cut off.
            Outs fold = MANY_OF(Outs, 9, i, ({ Out q = along(l, u, deep * (float)i / 8.f); (Out){add(q.p, mul(q.n, t * (i == 8 ? 1.18f : 1.45f))), q.n}; }));
            BAND(hide, LINE(9, i, fold.p[i].p), LINE(9, i, fold.p[i].n), t * 0.9f, true, k, wide * 0.985f);
            static const float SEWN[6][4] = {{0.14f, -0.42f, 0.14f, 0.42f}, {0.86f, -0.42f, 0.86f, 0.42f}, {0.14f, -0.42f, 0.86f, 0.42f}, {0.14f, 0.42f, 0.86f, -0.42f}, {0.14f, -0.42f, 0.86f, -0.42f}, {0.14f, 0.42f, 0.86f, 0.42f}};
            for (int j = 0; j < 6; j++) {
                const float *a = SEWN[j], *b = a + 2;
                Outs row = MANY_OF(Outs, 9, i, ({
                    float k = (float)i / 8.f, x = a[0] + (b[0] - a[0]) * k, y = a[1] + (b[1] - a[1]) * k;
                    Out q = along(l, u, deep * x), q1 = along(l, u, deep * x + 0.002f);
                    (Out){add(add(q.p, mul(q.n, t * 1.9f)), mul(unit(cross(q.n, sub(q1.p, q.p))), wide * y)), q.n}; }));
                join_stitches(thread, LINE(9, i, row.p[i].p), LINE(9, i, row.p[i].n), withinf(wide * 0.11f, 0.0022f, 0.0040f), 0.0004f);
            }
        }
    }
    if (rivets && !s->buckle.is && wide > 0.03f) for (int e = 0; e < 2; e++) {
        // A broad one is held at both its corners.
        size_t i = e ? line.n - 1 : 0, j = e ? line.n - 2 : 1;
        V3 w = unit(sub(AT(line, j), line.p[i])), across = cross(up.p[i], w);
        SIDES(k) join_rivet(metal, add(add(line.p[i], mul(w, wide * 0.38f)), add(mul(across, k * wide * 0.3f), mul(up.p[i], s->web ? t * 1.9f : t))), up.p[i], withinf(wide * 0.09f, 0.0014f, 0.0032f), true);
    }
}

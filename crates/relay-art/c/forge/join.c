// src/forge/join.rs in C: what holds one part to another.
#include "forge/in.h"

V2s join_wire(Mem *m, float r, size_t n) { return LINE2(n, i, ({ float a = (float)i / (float)n * FTAU, s = sinf(a), c = cosf(a); v2(c * r, s * r); })); }

void join_ring(Loft *k, V3 at, V3 up, float r, float thick) {
    Mem *m = k->m;
    V3 x = unit(cross(up, fabsf(Z(up)) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), y = cross(up, x);
    loft_hoop(k, LINE(36, i, ({ float a = (float)i / 36.f * FTAU, s = sinf(a), c = cosf(a); add(at, add(mul(x, c * r), mul(y, s * r))); })), up, join_wire(m, thick, 10), SMOOTH);
}

void join_rivet(Loft *k, V3 at, V3 up, float r, bool washer) {
    V3 side = unit(cross(up, fabsf(Z(up)) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f)));
    if (washer) loft_turned(k, at, up, side, THE(V2s, v2(r * 1.7f, -r * 0.3f), v2(r * 1.7f, r * 0.12f), v2(r * 1.55f, r * 0.22f), v2(r * 0.8f, r * 0.22f)), 20, 1.f, PLAIN);
    float z = washer ? r * 0.2f : 0.f;
    loft_turned(k, at, up, side, THE(V2s, v2(r, z - r * 0.2f), v2(r, z + r * 0.12f), v2(r * 0.93f, z + r * 0.34f), v2(r * 0.74f, z + r * 0.56f), v2(r * 0.46f, z + r * 0.72f), v2(r * 0.18f, z + r * 0.79f), v2(0.f, z + r * 0.8f)), 16, 1.f, PLAIN);
}

static float long_of(V3s l) { float s = -0.f; for (size_t i = 1; i < l.n; i++) s += len(sub(l.p[i], l.p[i - 1])); return s; }
static Floats far_of(Mem *m, V3s l) { Floats f = {0}; float a = 0.f; PUSH(m, f, 0.f); for (size_t i = 1; i < l.n; i++) { a += len(sub(l.p[i], l.p[i - 1])); PUSH(m, f, a); } return f; }
/// The place before which `x` lies, and its share of the way from there.
static size_t before(Floats far, size_t n, float x, float *u) {
    size_t k = 0; while (k < far.n && far.p[k] <= x) k++;
    k = few(k, 1, n - 1);
    *u = withinf((x - far.p[k - 1]) / mostf(AT(far, k) - far.p[k - 1], 1e-9f), 0.f, 1.f);
    return k;
}

void join_stitches(Loft *t, V3s line, V3s up, float every, float r) {
    Mem *m = t->m;
    float all = long_of(line);
    size_t n = spot(floorf(all / every));
    if (n < 1 || line.n < 2) return;
    Floats far = far_of(m, line);
    #define ON(x) ({ float u_; size_t k_ = before(far, line.n, x, &u_); (Out){lerp(line.p[k_ - 1], line.p[k_], u_), unit(lerp(AT(up, k_ - 1), AT(up, k_), u_))}; })
    for (size_t i = 0; i < n; i++) {
        float a = ((float)i + 0.16f) * all / (float)n, b = ((float)i + 0.84f) * all / (float)n;
        loft_rings(t, ROWS(4, j, ({
            float u = (float)j / 3.f;
            Out o = ON(a + (b - a) * u);
            V3 q = ON(leastf(a + (b - a) * u + 0.0005f, all)).p, p0 = ON(mostf(a + (b - a) * u - 0.0005f, 0.f)).p;
            V3 s = cross(o.n, unit(sub(q, p0))), c = add(o.p, mul(o.n, r * (1.6f * sinf(FPI * u) - 0.75f)));
            LINE(4, k, ({ float w = (float)k / 4.f * FTAU, s0 = sinf(w), c0 = cosf(w); add(c, add(mul(s, c0 * r), mul(o.n, s0 * r))); })); })), true, false, SMOOTH);
    }
    #undef ON
}

void join_dashes(Loft *t, V3s line, V3s up, float every, float r, size_t most) {
    Mem *m = t->m;
    const float all = long_of(line);
    const size_t n = least_of(spot(floorf(all / every)), most);
    if (n < 1 || line.n < 2) return;
    const Floats far = far_of(m, line);
    for (size_t i = 0; i < n; i++) {
        // As long as the thread is taken to be, however far apart they are.
        const float mid = ((float)i + 0.5f) * all / (float)n, half = leastf(0.34f * all / (float)n, 1.2f * every);
        loft_rings(t, ROWS(3, j, ({
            const float x = withinf(mid + half * ((float)j - 1.f), 0.f, all);
            float u, v;
            const size_t a = before(far, line.n, x, &u), b = before(far, line.n, withinf(x + 0.0008f, 0.f, all), &v);
            const V3 p = lerp(line.p[a - 1], line.p[a], u), o = unit(lerp(AT(up, a - 1), AT(up, a), u)), w = sub(lerp(line.p[b - 1], line.p[b], v), p);
            const V3 s = unit(cross(o, len(w) > 1e-7f ? w : sub(line.p[a], line.p[a - 1]))), c = add(p, mul(o, j == 1 ? 0.75f * r : -0.6f * r));
            LINE(3, k, ({ const float q = FPI * (0.5f + 2.f * (float)k / 3.f); add(c, add(mul(s, cosf(q) * r), mul(o, sinf(q) * r))); })); })), true, false, SMOOTH);
    }
}

void join_buckle(Loft *k, V3 at, V3 along, V3 up, float wide) {
    Mem *m = k->m;
    V3 side = cross(up, along);
    float w = wide / 2.f + wide * 0.13f, h = wide * 0.52f, r = withinf(wide * 0.075f, 0.0011f, 0.0036f), c = h * 0.55f;
    #define PUT(x, y, z) add(at, add(mul(side, x), add(mul(along, y), mul(up, z))))
    V3s line = {0};
    FOR(V3, q, v3(w - c, h - c, 0.f), v3(-w + c, h - c, FPI / 2.f), v3(-w + c, -h + c, FPI), v3(w - c, -h + c, FPI * 1.5f))
        for (int i = 0; i <= 7; i++) { float a = Z(q) + FPI / 2.f * (float)i / 7.f; PUSH(m, line, PUT(X(q) + c * told_cos(a), Y(q) + c * told_sin(a), r * 0.9f)); }
    // Flat below, round above.
    loft_hoop(k, line, up, THE(V2s, v2(-r, -r * 0.7f), v2(-r * 0.6f, -r * 0.95f), v2(r * 0.6f, -r * 0.95f), v2(r, -r * 0.7f), v2(r, r * 0.1f), v2(r * 0.72f, r * 0.66f), v2(r * 0.25f, r * 0.95f), v2(-r * 0.25f, r * 0.95f), v2(-r * 0.72f, r * 0.66f), v2(-r, r * 0.1f)), SMOOTH);
    BAR(k, V3S(PUT(-w + r * 0.4f, 0.f, r * 0.4f), PUT(0.f, 0.f, r * 0.4f), PUT(w - r * 0.4f, 0.f, r * 0.4f)), 10, u, r * 0.72f);
    // The tongue: an eye round the bar, then out over the frame.
    float t = r * 0.62f;
    BAR(k, loft_curve(m, V3S(PUT(0.f, r * 0.2f, -r * 0.45f), PUT(0.f, -r * 0.95f, r * 0.2f), PUT(0.f, -r * 0.2f, r * 1.35f), PUT(0.f, h * 0.3f, r * 1.2f), PUT(0.f, h * 0.72f, r * 1.75f), PUT(0.f, h + r * 0.45f, r * 1.95f)), 5), 9, u, t * (1.12f - 0.3f * u));
    #undef PUT
}

static void sew(const Strap *s, Loft *thread, V3s l, V3s u) {
    Mem *m = thread->m;
    SIDES(side) {
        V3s e = LINE(l.n, i, ({ V3 w = unit(sub(l.p[least_of(i + 1, l.n - 1)], l.p[i ? i - 1 : 0]));
            add(l.p[i], add(mul(cross(AT(u, i), w), side * (s->wide / 2.f - withinf(s->wide * 0.12f, 0.0016f, 0.003f))), mul(AT(u, i), s->thick / 2.f))); }));
        if (s->every > 0.f) join_dashes(thread, e, u, 0.0095f, 0.0008f, 90);
        else join_stitches(thread, e, u, withinf(s->wide * 0.18f, 0.0028f, 0.0048f), 0.00036f);
    }
}

/// The same piece with what goes on past its ends, `up`: their ways out and not their places.
static V3s whole_of(Mem *m, const Strap *s, V3s mid, bool up, bool before_, bool after) {
    V3s l = {0};
    if (before_) for (size_t i = s->on[0].n; i-- > 0;) PUSH(m, l, up ? s->on[0].p[i].n : s->on[0].p[i].p);
    APPEND(l, mid);
    if (after) for (size_t i = 0; i < s->on[1].n; i++) PUSH(m, l, up ? s->on[1].p[i].n : s->on[1].p[i].p);
    return l;
}

void join_strap(const Strap *s, Loft *hide, Loft *metal, Loft *thread) {
    Mem *m = hide->m;
    float all = long_of(s->line), wide = s->wide, t = s->thick;
    if (all < wide * 0.8f) return;
    size_t n = few(spot(ceilf(all / (s->every > 0.f ? s->every : withinf(wide * 0.22f, 0.002f, 0.006f)))), 6, 260);
    V3s line = loft_even(m, s->line, n);
    Floats far = far_of(m, s->line);
    V3s up = LINE(n, i, ({ float u; size_t k = before(far, s->line.n, all * (float)i / (float)(n - 1), &u); unit(lerp(AT(s->up, k - 1), AT(s->up, k), u)); }));
    #define LIFT(i, h) ({ size_t q_ = (i); add(AT(line, q_), mul(AT(up, q_), h)); })
    #define STOP(k) least_of(spot(roundf((k) * (float)(n - 1))), n - 1)
    #define GOES(i) ({ size_t q_ = (i); unit(sub(line.p[least_of(q_ + 1, n - 1)], line.p[q_ ? q_ - 1 : 0])); })
    float step = all / (float)(n - 1);
    if (!s->has_buckle) {
        V3s l = LINE(n, i, LIFT(i, t / 2.f));
        BAND(hide, whole_of(m, s, l, false, true, true), whole_of(m, s, up, true, true, true), t, true, k, wide);
        if (s->sewn) sew(s, thread, l, up);
    } else {
        // From the one end to the buckle's bar; from the other through its frame and on, over the first.
        size_t b = STOP(withinf(s->buckle, 0.12f, 0.88f));
        float h = wide * 0.52f;
        V3s l = LINE(b + 1, i, LIFT(i, t / 2.f)), u = PART(up, 0, b + 1);
        BAND(hide, whole_of(m, s, l, false, true, false), whole_of(m, s, u, true, true, false), t, true, k, wide);
        if (s->sewn) sew(s, thread, PART(l, 0, l.n - 1), PART(u, 0, l.n - 1));
        size_t over = least_of(spot(wide * 2.1f / step), b ? b - 1 : 0), end = b - over;
        // It rises over the bar, lies on the first half and comes down past the buckle.
        #define HIGH(i) ({ float d_ = ((float)(i) - (float)b) * step; \
            d_ <= 0.f ? t * 1.55f + (wide * 0.05f) * (1.f - leastf(-d_ / (h * 0.9f), 1.f)) : t / 2.f + (t * 1.1f + wide * 0.05f) * sq(1.f - leastf(d_ / (h * 1.5f), 1.f)); })
        l = LINE(n - end, i, LIFT(end + i, HIGH(end + i))); u = PART(up, end, n);
        V3s a = whole_of(m, s, l, false, false, true);
        float whole = long_of(a);
        // Its free end cut to a blunt point.
        BAND(hide, a, whole_of(m, s, u, true, false, true), t, true, k, wide * 0.94f * (0.30f + 0.70f * powf(leastf(k * whole / (wide * 0.55f), 1.f), 0.7f)));
        if (s->sewn) { size_t from = spot(ceilf(wide * 0.6f / step)); if (l.n > from + 3) sew(s, thread, PART(l, from, l.n), PART(u, from, u.n)); }
        // Its tongue points away from where the long end comes in.
        join_buckle(metal, LIFT(b, t * 0.9f), neg(GOES(b)), up.p[b], wide);
        // The keeper that holds the end down, then the holes that are not in use.
        size_t back = spot(wide * 1.25f / step), kp = most_of(b > back ? b - back : 0, end + 1);
        V3 c = LIFT(kp, HIGH(kp) - t * 0.45f), w = GOES(kp), o = up.p[kp], side = cross(o, w);
        float x = wide / 2.f + t * 0.55f, y = t * 1.45f, kw = wide * 0.22f;
        V2s round = THE(V2s, v2(-x, -y), v2(-x * 0.5f, -y), v2(x * 0.5f, -y), v2(x, -y), v2(x + t * 0.3f, -y * 0.3f), v2(x + t * 0.3f, y * 0.4f), v2(x, y), v2(x * 0.5f, y + t * 0.25f), v2(-x * 0.5f, y + t * 0.25f), v2(-x, y), v2(-x - t * 0.3f, y * 0.4f), v2(-x - t * 0.3f, -y * 0.3f));
        loft_hoop(hide, MOVED(q, round, add(c, add(mul(side, q.c[0]), mul(o, q.c[1])))), w, THE(V2s, v2(-t * 0.4f, -kw / 2.f), v2(t * 0.4f, -kw / 2.f), v2(t * 0.4f, kw / 2.f), v2(-t * 0.4f, kw / 2.f)), PLAIN);
        FOR(int, j, -1, 1, 2) {
            int64_t i = (int64_t)b - intf(h * 0.95f / step) + (int64_t)j * intf(mostf(wide * 0.62f / step, 1.f));
            if (i <= (int64_t)end + 1 || i >= (int64_t)n - 2) continue;
            V3 p = LIFT((size_t)i, HIGH(i) + t / 2.f - 0.0002f), g = GOES((size_t)i), f = cross(AT(up, i), g);
            float r = withinf(wide * 0.06f, 0.0009f, 0.002f);
            // An eyelet: a ring pressed round the hole, dark in its middle by its depth.
            loft_hoop(metal, LINE(14, k, ({ float q = (float)k / 14.f * FTAU, s1 = sinf(q), c1 = cosf(q); add(p, add(mul(f, c1 * r), mul(g, s1 * r))); })), AT(up, i), join_wire(m, r * 0.36f, 6), SMOOTH);
        }
        #undef HIGH
    }
    if (s->rivets) {
        float r = withinf(wide * 0.13f, 0.0014f, 0.0032f), in = leastf(wide * 0.38f / all, 0.2f);
        FOR(size_t, i, STOP(in), STOP(1.f - in)) join_rivet(metal, LIFT(i, hide->woven ? t * 1.9f : t), up.p[i], r, true);
    }
    #undef LIFT
    #undef STOP
    #undef GOES
}

void join_belt(Loft *hide, float x, float high, float deep, float wide, float thick) {
    Mem *m = hide->m;
    float z = high / 2.f + 0.0015f, t = thick / 2.f;
    V3s l = loft_curve(m, V3S(v3(x, -t, -z - 0.008f), v3(x, -t, -z * 0.5f), v3(x, -t, z * 0.5f), v3(x, deep * 0.35f, z + thick), v3(x, deep * 0.65f, z + thick), v3(x, deep + t, z * 0.5f), v3(x, deep + t, -z * 0.5f), v3(x, deep * 0.6f, -z - thick), v3(x, 0.0004f + t, -z - 0.006f)), 4);
    V3s up = LINE(l.n, i, ({ V3 w = unit(sub(l.p[least_of(i + 1, l.n - 1)], l.p[i ? i - 1 : 0])), o = cross(v3(1.f, 0.f, 0.f), w); dot(o, v3(0.f, -1.f, 0.f)) >= 0.f || i > 8 ? o : neg(o); }));
    BAND(hide, l, up, thick, true, k, wide);
}

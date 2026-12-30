// The way a strap or a cord takes over what lies there when it is drawn taut, and a strap made of it: true thickness, its ends sewn, folded
// round what holds them or hanging, and the hardware it runs through.
#include "forge/belay.h"
#include <float.h>

/// How a place of a line is held: by a finger until it is taut, by a bar, or by rubbing: along its way it may move, and not slip aside.
enum { LOOSE, FINGER, BAR_, RUBS };
static V3 side_of(const Bvh *g, uint32_t t) { Tri3 q = AT(g->tris, t); return unit(cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0]))); }
static V3 flat_to(V3 v, V3 way) { return unit(sub(v, mul(way, dot(v, way)))); }
static V3 any_side(V3 n) { return unit(cross(n, fabsf(Z(n)) < 0.9f ? AXIS_Z : AXIS_X)); }
static float long_of(V3s l) { float s = 0.f; for (size_t i = 1; i < l.n; i++) s += len(sub(l.p[i], l.p[i - 1])); return s; }

bool belay_foot(const Bvh *g, V3 at, float far, float about, V3 *on, V3 *out, float *off) {
    Near q;
    if (!g || !bvh_nearest(g, at, far, &q)) return false;
    V3 n = side_of(g, q.tri), x = any_side(n), y = cross(n, x), sum = n;
    for (int i = 0; i < 8; i++) {
        float a = (float)i / 8.f * FTAU; Hit h;
        if (bvh_ray(g, add(add(q.at, mul(n, about)), add(mul(x, cosf(a) * about), mul(y, sinf(a) * about))), neg(n), about * 2.5f, &h)) { V3 o = side_of(g, h.tri); if (dot(o, n) > 0.2f) sum = add(sum, o); }
    }
    *on = q.at; *out = unit(sum); *off = q.d;
    return true;
}

/// The same for a place on something that has thin things lying on it: out is where the open is, all round.
static bool put_on(const Bvh *g, V3 at, float far, float about, V3 *on, V3 *out, float *off) {
    V3 open = NO_AXIS; int n = 0; Hit h; Near q;
    if (!g || !bvh_nearest(g, at, far, &q)) return false;
    if (q.d < about * 3.f) for (int i = 0; i < 48; i++) {
        const float z = 1.f - 2.f * ((float)i + 0.5f) / 48.f, r = sqrtf(1.f - z * z), a = (float)i * 2.39996f; const V3 d = v3(cosf(a) * r, sinf(a) * r, z);
        if (bvh_ray(g, mad(at, d, about * 6.f), neg(d), about * 24.f, &h) && dot(side_of(g, h.tri), d) < 0.f) continue;
        open = add(open, d); n++;
    }
    if (n && len(open) > (float)n * 0.3f) {
        const V3 o = unit(open);
        if (bvh_ray(g, mad(at, o, about * 6.f), neg(o), about * 12.f, &h) && dot(side_of(g, h.tri), o) > 0.3f) { *on = mad(at, o, about * 6.f - h.t); V3 near; float gap; *out = o; if (belay_foot(g, mad(*on, o, about * 0.05f), about, about, &near, &open, &gap) && dot(open, o) > 0.5f) *out = open; *off = q.d; return true; }
    }
    return belay_foot(g, at, far, about, on, out, off);
}

/// How far a place has to go out along `n` to be over the skin; less than 0 where it is over it already, -FLT_MAX where there is nothing.
/// `skin`, where it is asked for, has the ways out of all that is met added to it.
static float rise(const Bvh *g, V3 q, V3 n, V3 side, float wide, float from, V3 *skin) {
    static const float AT_[5] = {0.f, -0.48f, 0.48f, -0.24f, 0.24f};
    float most_ = -FLT_MAX;
    for (size_t i = 0; i < (wide > 0.f ? COUNT(AT_) : 1); i++) {
        Hit h;
        if (!bvh_ray(g, add(add(q, mul(side, AT_[i] * wide)), mul(n, from)), neg(n), from * 2.f, &h)) continue;
        V3 o = side_of(g, h.tri);
        // Met from within: the place it was asked from is in the thing too.
        if (dot(o, n) < 0.f) { most_ = mostf(most_, from); continue; }
        most_ = mostf(most_, from - h.t);
        if (skin && from - h.t > -0.0015f) *skin = add(*skin, o);
    }
    return most_;
}

float belay_high(const Taut *t, V3 a, V3 b, V3 out, float wide) {
    float most_ = 0.f; V3 side = unit(cross(out, sub(b, a)));
    if (!t->g) return 0.f;
    for (int i = 0; i <= 8; i++) { float up = rise(t->g, lerp(a, b, (float)i / 8.f), out, side, wide, mostf(len(sub(b, a)), wide), NULL); most_ = mostf(most_, up); }
    return most_;
}

// ---- drawn taut
#define BEFORE(i) ((i) ? (i) - 1 : l->closed ? n - 1 : 0)
#define AFTER(i) ((i) + 1 < n ? (i) + 1 : l->closed ? 0 : n - 1)

/// The same line with its places evenly apart between those that are held.
static void spread(Mem *m, Laid *l, float step) {
    Laid o = {.closed = l->closed}; size_t n = l->p.n, from = 0;
    if (l->closed) for (size_t i = 0; i < n; i++) if (AT(l->held, i)) { from = i; break; }
    #define ROUND(i) (l->closed ? ((i) + from) % n : (i))
    const size_t ends = l->closed ? n : n - 1;
    for (size_t i = 0; i < ends;) {
        size_t j = i + 1; float all = len(sub(AT(l->p, ROUND(j)), AT(l->p, ROUND(i))));
        while (j < ends && !AT(l->held, ROUND(j))) { all += len(sub(AT(l->p, ROUND(j + 1)), AT(l->p, ROUND(j)))); j++; }
        const size_t cuts = few(spot(ceilf(all / step)), 1, 600); size_t k = i; float gone = 0.f, next = len(sub(l->p.p[ROUND(i + 1)], l->p.p[ROUND(i)]));
        for (size_t c = 0; c < cuts; c++) {
            const float x = all * (float)c / (float)cuts;
            while (k + 1 < j && gone + next < x) { gone += next; k++; next = len(sub(l->p.p[ROUND(k + 1)], l->p.p[ROUND(k)])); }
            const float u = withinf((x - gone) / mostf(next, 1e-9f), 0.f, 1.f);
            PUSH(m, o.p, c ? lerp(l->p.p[ROUND(k)], l->p.p[ROUND(k + 1)], u) : l->p.p[ROUND(i)]);
            PUSH(m, o.n, c ? unit(lerp(AT(l->n, ROUND(k)), AT(l->n, ROUND(k + 1)), u)) : l->n.p[ROUND(i)]);
            PUSH(m, o.held, c ? 0 : l->held.p[ROUND(i)]);
        }
        i = j;
    }
    if (!l->closed) { PUSH(m, o.p, LAST(l->p)); PUSH(m, o.n, LAST(l->n)); PUSH(m, o.held, LAST(l->held)); }
    #undef ROUND
    *l = o;
}

static V3 goes(const Laid *l, size_t i) { const size_t n = l->p.n; return unit(sub(l->p.p[AFTER(i)], l->p.p[BEFORE(i)])); }

/// The ways out: of the skin where it lies on it, out of its own bend where it goes round an edge, and evened between.
static void faced(const Taut *t, Laid *l, float step, int evened) {
    Mem *m = t->m; const size_t n = l->p.n; V3s own = LINE(n, i, NO_AXIS);
    for (size_t i = 0; i < n; i++) {
        const V3 w = goes(l, i), u = flat_to(l->n.p[i], w), a = l->p.p[BEFORE(i)], b = l->p.p[AFTER(i)]; V3 skin = NO_AXIS;
        if (t->g) rise(t->g, l->p.p[i], u, cross(u, w), t->wide * 0.8f, mostf(step, 0.004f), &skin);
        if (dot(skin, u) > 0.f) own.p[i] = unit(skin);
        const V3 bend = sub(mul(l->p.p[i], 2.f), add(a, b)); const float how = len(bend) / mostf(len(sub(b, a)), 1e-9f);
        if (dot(bend, u) > 0.f && how > 0.05f) own.p[i] = add(own.p[i], mul(unit(bend), leastf(how * 3.f, 2.f)));
        if (l->held.p[i] == BAR_) own.p[i] = mul(l->n.p[i], 8.f);
    }
    for (int k = 0; k < evened; k++) {
        const V3s was = AGAIN(l->n);
        for (size_t i = 0; i < n; i++) { const V3 s = add(mul(own.p[i], 0.35f), add(add(was.p[BEFORE(i)], was.p[AFTER(i)]), was.p[i])); l->n.p[i] = flat_to(len(s) > 0.2f ? s : was.p[i], goes(l, i)); }
    }
}

static void pulled(const Taut *t, Laid *l, float step, int rounds) {
    const size_t n = l->p.n;
    Mem *m = t->m; Floats far = {0}; float all = 0.f;
    PUSH(m, far, 0.f);
    for (size_t i = 1; i < n; i++) { all += len(sub(l->p.p[i], l->p.p[i - 1])); PUSH(m, far, all); }
    const float from = mostf(mostf(step * 1.5f, t->wide * 0.35f), 0.005f);
    for (int r = 0; r < rounds; r++) {
        const float much = r + 8 < rounds ? 1.55f : 1.f;
        for (size_t k = 0; k < n; k++) {
            const size_t i = r % 2 ? n - 1 - k : k, a = BEFORE(i), b = AFTER(i);
            const V3 w = unit(sub(l->p.p[b], l->p.p[a])), u = flat_to(l->n.p[i], w), side = cross(u, w);
            if (!l->held.p[i]) l->p.p[i] = lerp(l->p.p[i], mul(add(l->p.p[a], l->p.p[b]), 0.5f), much);
            else if (l->held.p[i] == RUBS) { const V3 by = mul(sub(mul(add(l->p.p[a], l->p.p[b]), 0.5f), l->p.p[i]), much); l->p.p[i] = add(l->p.p[i], sub(by, mul(side, dot(by, side)))); }
            if (!t->g || l->held.p[i] == BAR_) continue;
            float up = t->gap;
            for (int e = 0; e < 2 && t->over > 0.f; e++) if (t->twice[e] > 0.f) up += t->over * (1.f - eased(((e ? all - far.p[i] : far.p[i]) - t->twice[e]) / (t->over * 3.f)));
            const float need = rise(t->g, l->p.p[i], u, side, t->wide, from, NULL) + up;
            if (need > 0.f) l->p.p[i] = add(l->p.p[i], mul(u, need));
            // Halfway to the next too, so that it does not cut through an edge there.
            if (b == i || l->held.p[b] == BAR_) continue;
            const float mid = rise(t->g, mul(add(l->p.p[i], l->p.p[b]), 0.5f), u, side, t->wide, from, NULL) + up;
            if (mid > 0.f) { if (!(l->held.p[i] & 1) || l->held.p[i] == RUBS) l->p.p[i] = add(l->p.p[i], mul(u, mid)); if (!(l->held.p[b] & 1) || l->held.p[b] == RUBS) l->p.p[b] = add(l->p.p[b], mul(u, mid)); }
        }
    }
}

void belay_drawn(const Taut *t, Laid *l, float step) {
    float all = long_of(l->p); if (l->closed && l->p.n) all += len(sub(l->p.p[0], LAST(l->p)));
    step = mostf(step, all / 500.f);
    int levels = 0; float at = step;
    while (at * 20.f < all && levels < 6) { at *= 2.f; levels++; }
    for (; levels >= 0; levels--, at *= 0.5f) {
        spread(t->m, l, at);
        faced(t, l, at, 6);
        pulled(t, l, at, 24); faced(t, l, at, 6); pulled(t, l, at, 24);
        if (levels) continue;
        // Where it was only laid through it gives a little: no kink where a finger held it, and yet it stays where it was put.
        for (size_t i = l->closed ? 0 : 1; i + (l->closed ? 0 : 1) < l->p.n; i++) if (l->held.p[i] == FINGER) l->held.p[i] = RUBS;
        pulled(t, l, at, 10);
        faced(t, l, at, 10);
    }
}

Why belay_first(const Taut *t, V3s places, const V3 *out, bool closed, Laid *to) {
    Mem *m = t->m; Laid l = {.closed = closed}; V3s at = {0}, ways = {0}; const float reach = mostf(0.03f, t->wide * 1.5f);
    for (size_t i = 0; i < places.n; i++) {
        V3 on, n; float off;
        const bool lies = put_on(t->g, places.p[i], 10.f, mostf(t->wide * 0.4f, 0.003f), &on, &n, &off);
        PUSH(m, at, lies && off < reach ? add(on, mul(n, t->gap)) : places.p[i]);
        PUSH(m, ways, out ? *out : lies ? n : NO_AXIS);
    }
    // In the air one way for all of it: up, but where it goes up itself.
    { const V3 goes_ = sub(LAST(at), at.p[0]), up = closed || len(goes_) < 1e-6f || fabsf(Z(goes_)) > 0.9f * len(goes_) ? AXIS_Y : AXIS_Z; for (size_t i = 0; i < ways.n; i++) if (len(ways.p[i]) < 0.5f) ways.p[i] = up; }
    const size_t spans = closed ? at.n : at.n - 1;
    for (size_t i = 0; i < spans; i++) {
        const size_t j = (i + 1) % at.n; const V3 a = at.p[i], b = at.p[j], u = ways.p[i], v = ways.p[j]; const float far = len(sub(b, a));
        // The two sides of a thing with nothing said of which way round: the shortest, where one is.
        V3 by = NO_AXIS; Hit h;
        if (t->g && dot(u, v) < -0.5f && !out && bvh_ray(t->g, add(a, mul(u, 0.001f)), sub(b, a), 1.f, &h)) {
            float best = FLT_MAX; const V3 w = unit(sub(b, a)), x = any_side(w), y = cross(w, x); V3 all[16]; float high[16];
            for (int q = 0; q < 16; q++) { const float r = (float)q / 16.f * FTAU; all[q] = add(mul(x, cosf(r)), mul(y, sinf(r))); high[q] = belay_high(t, a, b, all[q], 0.f); if (high[q] < best) { best = high[q]; by = all[q]; } }
            // As far one way as another: over the top.
            for (int q = 0; q < 16; q++) if (high[q] < best + far * 0.05f && Z(all[q]) > Z(by) + 0.01f) by = all[q];
        }
        const bool round_it = len(by) > 0.5f;
        const size_t cuts = 16;
        for (size_t c = 0; c < cuts; c++) {
            const float k = (float)c / (float)cuts; V3 p = lerp(a, b, k), n = unit(round_it ? k < 0.5f ? lerp(u, by, k * 2.f) : lerp(by, v, k * 2.f - 1.f) : lerp(u, v, k));
            if (len(n) < 0.5f) n = u;
            if (c && t->g) { const float high = far * 0.8f + t->wide; if (bvh_ray(t->g, add(p, mul(n, high)), neg(n), high, &h)) p = add(p, mul(n, high - h.t + t->gap)); }
            PUSH(m, l.p, p); PUSH(m, l.n, n); PUSH(m, l.held, c ? LOOSE : FINGER);
        }
    }
    if (!closed) { PUSH(m, l.p, LAST(at)); PUSH(m, l.n, LAST(ways)); PUSH(m, l.held, FINGER); }
    *to = l;
    return NULL;
}

// ---- by its weight
static void out_of(const Taut *t, V3 *p, V3 was) {
    if (!t->g) return;
    const V3 d = sub(*p, was); const float far = len(d); Hit h; Near q;
    if (far > 1e-6f && bvh_ray(t->g, was, d, 1.f, &h)) { V3 n = side_of(t->g, h.tri); if (dot(n, d) < 0.f) { *p = add(add(was, mul(d, h.t)), mul(n, t->gap)); return; } }
    if (!bvh_nearest(t->g, *p, mostf(t->gap * 3.f, 0.012f), &q)) return;
    const V3 n = side_of(t->g, q.tri); const float over = dot(sub(*p, q.at), n);
    if (over < t->gap) *p = add(*p, mul(n, t->gap - over));
}
/// `last`: its end is held as well.
static void weighed(const Taut *t, V3s p, size_t first, bool last, float stiff) {
    Mem *m = t->m; const size_t n = p.n; if (n < first + 2) return;
    V3s was = AGAIN(p); Floats far = FLOATS(n - 1, i, len(sub(p.p[i + 1], p.p[i])));
    const float each = LAST(far); const size_t to = last ? n - 1 : n; const float bend = withinf(stiff / mostf(each * 6.f, 1e-6f), 0.f, 0.95f);
    for (int r = 0; r < 500; r++) {
        for (size_t i = first; i < to; i++) { const V3 now = p.p[i]; p.p[i] = add(add(now, mul(sub(now, was.p[i]), 0.94f)), v3(0.f, 0.f, -each * 0.004f)); was.p[i] = now; }
        for (int k = 0; k < 10; k++) {
            for (size_t i = 0; i + 1 < n; i++) {
                const V3 d = sub(p.p[i + 1], p.p[i]); const float l = len(d), off = (l - far.p[i]) / mostf(l, 1e-9f); const bool a = i >= first, b = i + 1 < to && i + 1 >= first;
                if (!a && !b) continue;
                const float half = a && b ? 0.5f : 1.f;
                if (a) p.p[i] = add(p.p[i], mul(d, off * half));
                if (b) p.p[i + 1] = sub(p.p[i + 1], mul(d, off * half));
            }
            // What is stiff would go on straight.
            for (size_t i = 0; i + 2 < n; i++) {
                const V3 want = sub(mul(p.p[i + 1], 2.f), p.p[i]);
                if (i + 2 >= first && i + 2 < to) p.p[i + 2] = lerp(p.p[i + 2], want, bend * 0.25f);
            }
        }
        for (size_t i = first; i < to; i++) out_of(t, &p.p[i], was.p[i]);
    }
}
Laid belay_hung(const Taut *t, V3 at, V3 way, V3 out, float long_, float stiff) {
    Mem *m = t->m; Laid l = {0}; const size_t n = few(spot(ceilf(long_ / 0.008f)), 6, 28); way = unit(way); V3 side = unit(cross(out, way));
    l.p = LINE(n + 1, i, add(at, mul(way, long_ * (float)i / (float)n)));
    weighed(t, l.p, 2, false, stiff);
    for (size_t i = 0; i <= n; i++) { side = flat_to(side, goes(&l, i)); PUSH(m, l.n, cross(goes(&l, i), side)); PUSH(m, l.held, 0); }
    return l;
}
void belay_sunk(const Taut *t, V3s p, float stiff) { weighed(t, p, 1, true, stiff); }

// ---- a strap made of it
static Outs mids(Mem *m, const Laid *l, float t) { return MANY_OF(Outs, l->p.n, i, (Out){add(l->p.p[i], mul(l->n.p[i], t / 2.f)), l->n.p[i]}); }
static float along_of(Outs o) { float s = 0.f; for (size_t i = 1; i < o.n; i++) s += len(sub(o.p[i].p, o.p[i - 1].p)); return s; }
static Out along(Outs o, float far) {
    for (size_t i = 1; i < o.n; i++) {
        const V3 d = sub(o.p[i].p, o.p[i - 1].p); const float l = len(d);
        if (far <= l || i + 1 == o.n) { const float k = leastf(far / mostf(l, 1e-9f), 1.f); return (Out){add(o.p[i - 1].p, mul(d, k)), unit(lerp(o.p[i - 1].n, o.p[i].n, k))}; }
        far -= l;
    }
    return AT(o, 0);
}
static Outs back_to_front(Mem *m, Outs o) { Outs b = AGAIN(o); ROUND_AGAIN(b); return b; }

/// Only the places it needs: a line that goes straight has none, a bend as many as an eye wants.
static Outs fewer(Mem *m, Outs o, float most_) {
    Outs out = {0}; if (o.n < 3) return o;
    PUSH(m, out, o.p[0]);
    for (size_t i = 0; i + 1 < o.n;) {
        size_t best = i + 1;
        for (size_t j = i + 2; j < o.n; j++) {
            const V3 a = o.p[i].p, d = sub(o.p[j].p, a); const float l = len(d); bool fits = l < most_ && dot(o.p[i].n, o.p[j].n) > 0.93f;
            for (size_t k = i + 1; fits && k < j; k++) { const V3 q = sub(o.p[k].p, a); const float x = withinf(dot(q, d) / mostf(l * l, 1e-12f), 0.f, 1.f); fits = len(sub(q, mul(d, x))) < 0.00012f && dot(unit(lerp(o.p[i].n, o.p[j].n, x)), o.p[k].n) > 0.9986f; }
            if (!fits) break;
            best = j;
        }
        PUSH(m, out, o.p[best]); i = best;
    }
    return out;
}

/// Where the strap turns back round a bar of radius `r` at its first place, and lies along itself for `back`: under it, or over it.
static Outs folded(Mem *m, Outs from, float r, float t, float back, bool under) {
    Outs o = {0}; const float s = under ? 1.f : -1.f, round = r + t / 2.f, lies = t * 1.04f; const V3 n = from.p[0].n, away = flat_to(sub(from.p[0].p, along(from, mostf(t, 0.002f)).p), n), heart = sub(from.p[0].p, mul(n, s * round));
    for (int i = 1; i <= 12; i++) { const float a = FPI * (float)i / 12.f; const V3 w = add(mul(n, s * cosf(a)), mul(away, sinf(a))); PUSH(m, o, ((Out){add(heart, mul(w, round)), mul(w, s)})); }
    const int cuts = (int)few(spot(ceilf(back / 0.004f)), 8, 60);
    for (int i = 1; i <= cuts; i++) {
        const float x = back * (float)i / (float)cuts; const Out q = along(from, x);
        const float off = lies + (2.f * round - lies) * (1.f - eased(x / leastf(back * 0.62f, mostf(r * 9.f, t * 3.f))));
        PUSH(m, o, ((Out){sub(q.p, mul(q.n, s * off)), neg(q.n)}));
    }
    return o;
}

/// Rows of thread on the upper side, from `a` to `b` metres along: a box with a cross in it, or only across.
static void boxed(Loft *thread, Outs on, float a, float b, float wide, float up, float every, bool cross_) {
    Mem *m = thread->m; const float y = wide / 2.f - mostf(wide * 0.12f, 0.0022f);
    const float ROWS_[6][4] = {{a, -y, b, -y}, {a, y, b, y}, {a, -y, a, y}, {b, -y, b, y}, {a, -y, b, y}, {a, y, b, -y}};
    if (b - a < every * 1.5f) return;
    for (int r = 0; r < (cross_ ? 6 : 4); r++) {
        const float *q = ROWS_[r]; V3s l = {0}, u = {0};
        for (int i = 0; i <= 10; i++) {
            const float k = 0.006f * (float)(r + 2) + (1.f - 0.012f * (float)(r + 2)) * (float)i / 10.f, x = q[0] + (q[2] - q[0]) * k, z = q[1] + (q[3] - q[1]) * k; const Out o = along(on, x), p = along(on, x + 0.002f), w = along(on, mostf(x - 0.002f, 0.f));
            PUSH(m, l, add(add(o.p, mul(o.n, up)), mul(unit(cross(o.n, sub(p.p, w.p))), z))); PUSH(m, u, o.n);
        }
        join_dashes(thread, l, u, every, 0.00042f, 200);
    }
}

/// A loop of the strap's own stuff round both of its layers.
static void keeper(Loft *k, Outs on, float x, float wide, float low, float high) {
    Mem *m = k->m; const Out c = along(on, x); const V3 w = unit(sub(along(on, x + 0.004f).p, along(on, mostf(x - 0.004f, 0.f)).p)), side = cross(c.n, w); const float h = wide / 2.f + 0.0012f, t = 0.0008f, half = withinf(wide * 0.17f, 0.003f, 0.009f), r = leastf((high - low) / 2.f, h * 0.4f);
    V3s line = {0};
    FOR(V3, q, v3(h - r, high - r, 0.f), v3(-h + r, high - r, 1.f), v3(-h + r, low + r, 2.f), v3(h - r, low + r, 3.f)) for (int i = 0; i <= 5; i++) { const float a = FPI / 2.f * (Z(q) + (float)i / 5.f); PUSH(m, line, add(c.p, add(mul(side, X(q) + r * cosf(a)), mul(c.n, Y(q) + r * sinf(a))))); }
    loft_hoop(k, line, w, THE(V2s, v2(-t, -half), v2(t * 0.5f, -half), v2(t, -half * 0.8f), v2(t * 0.8f, -half * 0.5f), v2(t * 0.8f, half * 0.5f), v2(t, half * 0.8f), v2(t * 0.5f, half), v2(-t, half)), PLAIN);
}

void belay_names(const RBelay *b, const char *out[4]) {
    const bool web = IS(b->of, "webbing"); bool metal = false, plastic = false, thread = false;
    for (int i = 0; i < 4; i++) out[i] = NULL;
    if (b->cord) {
        out[0] = "Cord";
        FOR(RBelayEnd, e, b->first, b->last) if (!b->closed || !IS(b->tie, "none")) thread = thread || IS(e.how, "whipped");
        if (thread) out[2] = "Thread";
        return;
    }
    out[0] = web ? "Webbing" : "Strap";
    for (size_t i = 0; i < b->buckles.n; i++) { Latch l; if (latch_of(b->buckles.p[i].kind, (float)b->wide, (float)b->thick, &l) && l.plastic) plastic = true; else metal = true; thread = true; }
    if (!b->closed) FOR(RBelayEnd, e, b->first, b->last) { if (IS(e.how, "ring") || IS(e.how, "hook") || IS(e.how, "rivets")) metal = true; if (!IS(e.how, "plain") && !IS(e.how, "rivets")) thread = true; }
    if (metal) out[1] = web ? "Steel" : "Brass";
    if (thread || b->sewn) out[2] = "Thread";
    if (plastic) out[3] = "Plastic";
}

/// Where a piece of hardware sits: its middle, the way of the strap and across it.
typedef struct { Lie at; Latch of; float x; Text kind; } Set;

static Lie seat_of(const Taut *t, const Laid *l, float x, const Latch *of) {
    Mem *m = t->m; Outs o = mids(m, l, 0.f);
    // Round and round the first place has a strap on both of its sides.
    if (l->closed) { const Outs one = AGAIN(o); x += along_of(o) + len(sub(o.p[0].p, LAST(o).p)); for (int k = 0; k < 2; k++) for (size_t i = 0; i < one.n; i++) PUSH(m, o, one.p[i]); }
    const Out a = along(o, mostf(x - of->half, 0.f)), b = along(o, x + of->half), c = along(o, x);
    const V3 w = unit(sub(b.p, a.p)), n = flat_to(add(c.n, mul(add(a.n, b.n), 0.5f)), w); V3 mid = mul(add(a.p, b.p), 0.5f);
    const V3 reach = mul(w, of->half);
    return (Lie){add(mid, mul(n, belay_high(t, sub(mid, reach), add(mid, reach), n, of->broad) + 0.0004f)), w, cross(n, w)};
}

/// From `a` to `b` metres of a line, its new ends where `from` and `to` are.
static Laid piece_of(Mem *m, const Laid *l, float a, float b, const Out *from, const Out *to) {
    Laid o = {0}; float far = 0.f;
    if (from) { PUSH(m, o.p, from->p); PUSH(m, o.n, from->n); PUSH(m, o.held, BAR_); }
    for (size_t i = 0; i < l->p.n + (l->closed ? 1 : 0); i++) {
        const size_t k = i % l->p.n; if (i) far += len(sub(l->p.p[k], l->p.p[i - 1]));
        if (far < a || far > b) continue;
        PUSH(m, o.p, l->p.p[k]); PUSH(m, o.n, l->n.p[k]); PUSH(m, o.held, l->held.p[k] == RUBS ? RUBS : LOOSE);
    }
    if (to) { PUSH(m, o.p, to->p); PUSH(m, o.n, to->n); PUSH(m, o.held, BAR_); }
    if (o.held.n && !from) o.held.p[0] = FINGER;
    if (o.held.n && !to) o.held.p[o.held.n - 1] = FINGER;
    return o;
}

/// From a bar it goes on straight, and bends into the way it came by over `far`: no strap is folded askew round its buckle, none has a corner beside it.
static void led(const Taut *t, Laid *l, bool last, V3 way, float far) {
    const size_t n = l->p.n; const V3 at = last ? LAST(l->p) : l->p.p[0], up = last ? LAST(l->n) : l->n.p[0]; float gone = 0.f;
    V3 was = at; far = leastf(far, long_of(l->p) * 0.45f);
    for (size_t i = 1; i + 1 < n; i++) {
        const size_t k = last ? n - 1 - i : i; const V3 p = l->p.p[k]; gone += len(sub(p, was)); was = p; if (gone >= far) break;
        const float to = 1.f - eased(gone / far); const V3 across = unit(cross(up, way));
        V3 q = sub(p, mul(across, dot(sub(p, at), across) * to)); const V3 u = l->n.p[k];
        if (t->g) { const float need = rise(t->g, q, u, unit(cross(u, way)), t->wide, 0.006f, NULL) + t->gap; q = mad(q, u, mostf(need, 0.f)); }
        l->p.p[k] = q;
    }
}

/// A belt's right half goes under the far side of its frame: held there as well.
static void under_side(Mem *m, Laid *l, const Lie *at, const Latch *q) {
    Laid o = {0};
    for (size_t i = 0; i < l->p.n; i++) { PUSH(m, o.p, l->p.p[i]); PUSH(m, o.n, l->n.p[i]); PUSH(m, o.held, l->held.p[i]); if (!i) { PUSH(m, o.p, lie_put(at, v2(-q->left, 0.f), 0.0002f)); PUSH(m, o.n, lie_out(at)); PUSH(m, o.held, BAR_); } }
    *l = o;
}

/// What one end of a piece does.
typedef struct { Text how; float tail, bar; bool latch, loose, belt, own; Outs on; } Ending;       // `belt`: on over what `on` is, or over the other end of itself

/// One piece of strap from end to end, its ends as they are said.
static void piece(Loft o[4], const RBelay *b, const Taut *t, const Laid *l, const Ending ends[2]) {
    Mem *m = o->m; const float wide = (float)b->wide, thick = (float)b->thick, every = (float)b->stitch; const bool web = IS(b->of, "webbing");
    Outs main = mids(m, l, thick), on[2] = {{0}, {0}}; const float all = along_of(main), box = leastf(wide * 0.95f, all * 0.3f);
    // Where its woven face is: a selvedge stands over it.
    const float face = web ? thick * 0.31f : thick * 0.5f;
    for (int e = 0; e < 2; e++) {
        const Ending *q = &ends[e]; Outs in = e ? back_to_front(m, main) : main;
        if (q->belt) {
            // On over the other half, through two loops, its end cut to a point; holes, one of them on the tongue.
            const Outs under = q->own ? (e ? main : back_to_front(m, main)) : q->on; const Out first = in.p[0], base = along(under, 0.f); const float high = dot(sub(first.p, base.p), base.n) - thick * 1.06f, tail = leastf(q->tail, along_of(under) * 0.9f);
            const int cuts = (int)few(spot(ceilf(tail / 0.004f)), 6, 90);
            for (int i = 1; i <= cuts; i++) { const float x = tail * (float)i / (float)cuts; const Out p = along(under, x); PUSH(m, on[e], ((Out){add(p.p, mul(p.n, thick * 1.06f + high * (1.f - eased(x / (wide * 0.9f))))), p.n})); }
            FOR(float, x, wide * 0.62f, leastf(wide * 2.1f, tail - wide * 0.7f)) if (x > wide * 0.5f && (x_i == 0 || x > wide * 1.3f)) keeper(&o[0], under, x, wide, -thick * 0.58f, thick * 1.65f + high * (1.f - eased(x / (wide * 0.9f))));
            Outs seen = back_to_front(m, on[e]); const float over = along_of(seen); APPEND(seen, in);
            for (int i = -4; i <= 3; i++) {
                const float x = over + wide * 0.30f + (float)i * wide * 0.72f; if (!i || x < wide * 0.55f || x > along_of(seen) - wide) continue;
                bool hid = false; FOR(float, k, wide * 0.62f, wide * 2.1f) hid = hid || fabsf(over - k - x) < wide * 0.24f;
                if (hid) continue;
                const Out p = along(seen, x), z = along(seen, x + 0.002f); const V3 a = unit(sub(z.p, p.p)), c = cross(p.n, a); const float r = withinf(wide * 0.06f, 0.0012f, 0.003f);
                loft_hoop(&o[1], LINE(18, j, ({ const float w = (float)j / 18.f * FTAU; add(mad(p.p, p.n, face), add(mul(a, cosf(w) * r), mul(c, sinf(w) * r))); })), p.n, join_wire(m, r * 0.36f, 8), SMOOTH);
            }
            if (web) { const Outs tip = back_to_front(m, on[e]); const float hem = leastf(0.012f, tail * 0.3f); Outs fold = folded(m, tip, 0.0001f, thick, hem, true); APPEND(on[e], fold); boxed(&o[2], tip, 0.0025f, hem - 0.001f, wide, face, every, false); }
        } else if (q->latch && q->loose) {
            // Drawn through and over the bar: its free end.
            const float lies = leastf(q->tail, mostf(wide * 0.9f, q->bar * 8.f)); const Out far = along(in, lies + 0.004f), near = along(in, lies);
            Outs over = folded(m, in, q->bar, thick, lies, false); const V3 way = unit(sub(far.p, near.p));
            const bool hangs = Z(way) < -0.45f || b->hang; const float rest = q->tail - lies;
            if (rest > 0.012f) {
                if (hangs) {
                    Taut air = *t; air.gap = thick * 2.2f;
                    const Out last = LAST(over); const Laid free_ = belay_hung(&air, last.p, way, last.n, rest, web ? 0.05f : 0.10f);
                    for (size_t i = 1; i < free_.p.n; i++) PUSH(m, over, ((Out){free_.p.p[i], free_.n.p[i]}));
                } else {
                    const int cuts = (int)few(spot(ceilf(rest / 0.006f)), 3, 90);
                    for (int i = 1; i <= cuts; i++) { const float x = lies + rest * (float)i / (float)cuts; const Out p = along(in, x); PUSH(m, over, ((Out){add(p.p, mul(p.n, thick * 1.06f + 0.0012f * eased(((float)i / (float)cuts - 0.7f) / 0.3f))), neg(p.n)})); }
                    keeper(&o[0], in, lies + rest * 0.72f, wide, -thick * 0.55f, thick * 1.62f + 0.0004f);
                }
            }
            // Turned over and sewn down at its very end, so that it does not slip out again.
            const Outs tip = back_to_front(m, over); const float hem = leastf(0.012f, q->tail * 0.3f);
            Outs fold = folded(m, tip, 0.0001f, thick, hem, false); APPEND(over, fold);
            Outs seen = EACH_OF(Outs, p, tip, (Out){p.p, neg(p.n)});
            boxed(&o[2], seen, 0.0025f, hem - 0.001f, wide, face + thick * 0.02f, every, false);
            on[e] = over;
        } else if (q->latch) {
            on[e] = folded(m, in, q->bar, thick, box * 1.12f + q->bar * 6.f, true);
            boxed(&o[2], in, q->bar * 6.f + box * 0.1f, q->bar * 6.f + box, wide, face, every, true);
        } else if (IS(q->how, "sewn")) {
            if (web) on[e] = folded(m, in, 0.0001f, thick, box, true);
            boxed(&o[2], in, 0.0028f, box - 0.0022f, wide, face, every, true);
        } else if (IS(q->how, "lap")) boxed(&o[2], in, 0.0028f, box - 0.0022f, wide, face, every, true);
        else if (IS(q->how, "seam")) {
            // Into a seam: a bar of thread where it goes in.
            const V3 way = unit(sub(in.p[0].p, along(in, 0.004f).p)), n = in.p[0].n;
            for (int i = 1; i <= 4; i++) { const float k = (float)i / 4.f; PUSH(m, on[e], ((Out){add(in.p[0].p, add(mul(way, 0.006f * k), mul(n, -thick * 2.6f * k * k))), flat_to(n, unit(sub(mul(way, 0.006f), mul(n, thick * 5.f * k))))})); }
            boxed(&o[2], in, 0.0012f, 0.0062f, wide, face, every * 0.7f, false);
        } else if (IS(q->how, "tail")) {
            const V3 way = unit(sub(in.p[0].p, along(in, 0.006f).p)); Taut air = *t; air.gap = thick * 0.6f;
            const Laid free_ = belay_hung(&air, in.p[0].p, way, in.p[0].n, q->tail, web ? 0.05f : 0.10f);
            for (size_t i = 1; i < free_.p.n; i++) PUSH(m, on[e], ((Out){free_.p.p[i], free_.n.p[i]}));
            if (web && on[e].n) { const Outs tip = back_to_front(m, on[e]); const float hem = leastf(0.012f, q->tail * 0.3f); Outs fold = folded(m, tip, 0.0001f, thick, hem, true); APPEND(on[e], fold); boxed(&o[2], tip, 0.0025f, hem - 0.001f, wide, face, every, false); }
        } else if (IS(q->how, "rivets")) {
            const float r = withinf(wide * 0.13f, 0.0018f, 0.0045f); const Out p = along(in, mostf(wide * 0.36f, r * 2.2f)); const V3 side = unit(cross(p.n, sub(in.p[1].p, in.p[0].p)));
            if (wide > 0.03f) SIDES(s) join_rivet(&o[1], add(add(p.p, mul(p.n, face)), mul(side, s * wide * 0.27f)), p.n, r, true); else join_rivet(&o[1], add(p.p, mul(p.n, face)), p.n, r, true);
        }
    }
    Outs whole = back_to_front(m, on[0]); APPEND(whole, main); APPEND(whole, on[1]);
    whole = fewer(m, whole, mostf(wide * 2.f, 0.05f));
    // Leather is cut to a blunt point where it hangs free.
    bool tip[2]; for (int e = 0; e < 2; e++) tip[e] = !web && (IS(ends[e].how, "tail") || ends[e].loose);
    const V3s line = EACH_OF(V3s, q, whole, q.p); const float so_far = long_of(line);
    if (tip[0] || tip[1]) {
        // Its places by the tip are where the point turns.
        Floats far = FLOATS(whole.n, i, 0.f); for (size_t i = 1; i < whole.n; i++) far.p[i] = far.p[i - 1] + len(sub(whole.p[i].p, whole.p[i - 1].p));
        FOR(float, q, 0.03f, 0.08f, 0.16f, 0.28f, 0.42f, 0.52f) for (int e = 0; e < 2; e++) if (tip[e]) PUSH(m, far, e ? so_far - q * wide : q * wide);
        loft_sort(far);
        Outs fine = {0}; for (size_t i = 0; i < far.n; i++) if (!i || far.p[i] - far.p[i - 1] > 1e-5f) PUSH(m, fine, along(whole, far.p[i]));
        BAND(&o[0], EACH_OF(V3s, q, fine, q.p), EACH_OF(V3s, q, fine, q.n), thick, true, k, wide * (0.30f + 0.70f * powf(leastf(leastf(tip[0] ? k * so_far : 1.f, tip[1] ? (1.f - k) * so_far : 1.f) / (wide * 0.5f), 1.f), 0.55f)));
    } else BAND(&o[0], line, EACH_OF(V3s, q, whole, q.n), thick, true, k, wide);
    if (b->sewn) SIDES(s) {
        V3s l1 = {0}, u1 = {0}; const float a = mostf(ends[0].latch ? 0.004f : 0.002f, 0.f), z = all - a; const int cuts = (int)few(spot(all / 0.006f), 4, 400);
        for (int i = 0; i <= cuts; i++) { const Out p = along(main, a + (z - a) * (float)i / (float)cuts), q = along(main, a + (z - a) * (float)i / (float)cuts + 0.002f), w = along(main, mostf(a + (z - a) * (float)i / (float)cuts - 0.002f, 0.f)); PUSH(m, l1, add(add(p.p, mul(p.n, face)), mul(unit(cross(p.n, sub(q.p, w.p))), s * (wide / 2.f - withinf(wide * 0.11f, 0.0016f, 0.004f))))); PUSH(m, u1, p.n); }
        join_dashes(&o[2], l1, u1, every, 0.00042f, 1200);
    }
}

/// One that stands out by itself at an end: a ring or a hook past the last place.
static void ended(Loft o[4], const RBelay *b, const Taut *t, Laid *l, Ending ends[2]) {
    Mem *m = o->m;
    for (int e = 0; e < 2; e++) {
        const bool ring = IS(ends[e].how, "ring"), hook = IS(ends[e].how, "hook"); Latch of; const Text kind = ring ? W("d-ring") : W("hook");
        if ((!ring && !hook) || !latch_of(kind, (float)b->wide, (float)b->thick, &of)) continue;
        // The bar where the line ends; all else of it beyond.
        const size_t i = e ? l->p.n - 1 : 0, j = e ? l->p.n - 2 : 1; const V3 w = unit(sub(l->p.p[i], AT(l->p, j))), n = flat_to(l->n.p[i], w);
        Lie at = {sub(add(l->p.p[i], mul(n, 0.0004f)), mul(w, of.left)), w, cross(n, w)};
        at.at = add(at.at, mul(n, belay_high(t, l->p.p[i], add(l->p.p[i], mul(w, of.half * 2.f)), n, of.broad)));
        latch_make(&o[1], kind, &at, (float)b->wide, (float)b->thick);
        l->p.p[i] = lie_put(&at, v2(of.left, 0.f), of.high + of.r); l->n.p[i] = n; l->held.p[i] = BAR_;
        ends[e] = (Ending){.how = ends[e].how, .latch = true, .bar = of.r};
    }
    (void)m;
}

Why belay_strap(Loft o[4], const RBelay *b, const Bvh *g) {
    Mem *m = o->m; const float wide = (float)b->wide, thick = (float)b->thick, step = withinf(wide * 0.16f, 0.0015f, 0.008f);
    o[0].woven = IS(b->of, "webbing");
    const V3s places = EACH_OF(V3s, p, b->pts, v3((float)p.c[0], (float)p.c[1], (float)p.c[2]));
    Taut t = {.m = m, .g = g, .wide = wide, .gap = 0.0003f}; const V3 out = v3((float)b->out.v.c[0], (float)b->out.v.c[1], (float)b->out.v.c[2]), way = unit(out);
    Laid whole; Why why = belay_first(&t, places, b->out.is ? &way : NULL, b->closed, &whole);
    if (why) return why;
    belay_drawn(&t, &whole, step);
    // Round and round it has no place of its own to begin: it begins at the first one given.
    float all = long_of(whole.p); if (b->closed) all += len(sub(whole.p.p[0], LAST(whole.p)));
    Set sets[16]; size_t n = 0;
    for (size_t i = 0; i < b->buckles.n && n < COUNT(sets); i++) {
        Set s = {.kind = b->buckles.p[i].kind, .x = (float)b->buckles.p[i].at * all};
        if (!latch_of(s.kind, wide, thick, &s.of)) return "there is no buckle of that name";
        size_t k = n++; while (k && sets[k - 1].x > s.x) { sets[k] = sets[k - 1]; k--; }
        sets[k] = s;
    }
    float before = b->closed ? -1.f : 0.f;
    for (size_t i = 0; i < n; i++) {
        const float room = sets[i].of.half + wide * 0.6f;
        if ((before >= 0.f && sets[i].x - room < before) || (!b->closed && sets[i].x + room > all)) return solid_why(m, "the %.*s at %.2f of the strap has no room: it is %.0f mm long and %.0f mm of strap lie on either side of it; the strap is %.0f mm", (int)sets[i].kind.n, sets[i].kind.p, (double)(sets[i].x / all), (double)(sets[i].of.half * 2000.f), (double)(wide * 600.f), (double)(all * 1000.f));
        before = sets[i].x + sets[i].of.half;
    }
    if (b->closed && n) {
        // Opened at the first thing that parts it.
        size_t cut = 0; while (cut < n && sets[cut].of.whole) cut++;
        if (cut < n) {
            const float x = sets[cut].x, half = sets[cut].of.half + 0.001f; float far = 0.f; Laid open = {0};
            const size_t many = whole.p.n; size_t from = 0;
            for (size_t i = 0; i < many; i++) { if (far >= x + half) { from = i; break; } far += len(sub(whole.p.p[(i + 1) % many], whole.p.p[i])); }
            for (size_t i = 0; i < many; i++) { PUSH(m, open.p, whole.p.p[(from + i) % many]); PUSH(m, open.n, whole.n.p[(from + i) % many]); PUSH(m, open.held, whole.held.p[(from + i) % many]); }
            // Where the others are on what is left, and this one at both of its ends.
            Set was[16]; copy(was, sets, n * sizeof *was); size_t k = 0;
            for (size_t i = 0; i < n; i++) { const Set *s = &was[(cut + 1 + i) % n]; if (i + 1 < n) { sets[k] = *s; sets[k].x = euclid(s->x - far, all); k++; } }
            const Set lock = was[cut]; const Lie at = seat_of(&t, &whole, x, &lock.of);
            latch_make(&o[lock.of.plastic ? 3 : 1], lock.kind, &at, wide, thick);
            // It goes on to the right of it, and comes in from its left.
            const Latch *q = &lock.of; const float r = q->right_r; const V3 up = lie_out(&at);
            const Out right = {lie_put(&at, v2(q->right, 0.f), q->belt ? q->high + r + thick * 1.06f : q->loose ? q->high - r - thick : q->high + r), up}, left = {lie_put(&at, v2(q->left, 0.f), q->high + q->r), up};
            whole = piece_of(m, &open, 0.f, all - 2.f * half, &right, &left); n = k;
            if (q->belt) under_side(m, &whole, &at, q);
            all = long_of(whole.p);
            Ending ends[2] = {{.latch = true, .loose = q->loose, .belt = q->belt, .own = true, .bar = r, .tail = (float)b->tail}, {.latch = true, .bar = q->r}};
            if (n) return "a strap that goes round and has several buckles is laid as several straps, each from one buckle to the next";
            t.twice[0] = q->loose ? 0.f : wide; t.twice[1] = wide; t.over = thick * 1.05f;
            belay_drawn(&t, &whole, step);
            led(&t, &whole, false, at.x, wide * 4.f); led(&t, &whole, true, neg(at.x), wide * 4.f); faced(&t, &whole, step, 10);
            piece(o, b, &t, &whole, ends);
            return NULL;
        }
    }
    bool lies = false;
    if (b->closed) {
        // Round and sewn on itself, one end over the other.
        Laid open = {0}; const float lap = wide * 1.3f; float far = 0.f; const size_t many = whole.p.n;
        for (size_t i = 0; i < many * 2 && far < all + lap; i++) {
            const size_t k = i % many; if (i) far += len(sub(whole.p.p[k], whole.p.p[(i - 1) % many]));
            PUSH(m, open.p, mad(whole.p.p[k], whole.n.p[k], thick * 1.04f * eased((far - all + wide * 0.4f) / (wide * 0.4f)))); PUSH(m, open.n, whole.n.p[k]); PUSH(m, open.held, 0);
        }
        whole = open; lies = true;
    }
    Ending ends[2] = {{.how = b->first.how, .tail = (float)b->first.tail}, {.how = b->last.how, .tail = (float)b->last.tail}};
    if (b->closed) { ends[0] = (Ending){.how = W("plain")}; ends[1] = (Ending){.how = W("lap")}; }
    if (!b->closed) ended(o, b, &t, &whole, ends);
    float from = 0.f; Out held = {0}; bool has = false; Ending now = ends[0]; Lie was = {0}; Latch had = {0};
    for (size_t i = 0; i <= n; i++) {
        if (i < n && sets[i].of.whole) continue;
        Lie at = {0}; Out left = {0}; const Set *s = i < n ? &sets[i] : NULL;
        if (s) { at = seat_of(&t, &whole, s->x, &s->of); latch_make(&o[s->of.plastic ? 3 : 1], s->kind, &at, wide, thick); left = (Out){lie_put(&at, v2(s->of.left, 0.f), s->of.high + s->of.r), lie_out(&at)}; }
        Laid l = has || s ? piece_of(m, &whole, from, s ? s->x - s->of.half - 0.001f : FLT_MAX, has ? &held : NULL, s ? &left : NULL) : whole;
        if (has && had.belt) under_side(m, &l, &was, &had);
        if (l.p.n < 2) return "a buckle has no strap beside it";
        Ending two[2] = {now, s ? (Ending){.latch = true, .bar = s->of.r} : ends[1]};
        // The first and the last of a line that ends at a ring keep that.
        if (!has && ends[0].latch) l.held.p[0] = BAR_;
        if (!s && ends[1].latch) l.held.p[l.held.n - 1] = BAR_;
        for (int e = 0; e < 2; e++) t.twice[e] = (two[e].latch && !two[e].loose) || (o[0].woven && IS(two[e].how, "sewn")) ? wide : 0.f;
        t.over = thick * 1.05f;
        // What it runs through without a cut lifts it over a bar, once it lies.
        if (!lies) belay_drawn(&t, &l, step);
        if (has) led(&t, &l, false, was.x, wide * 4.f);
        if (s) led(&t, &l, true, neg(at.x), wide * 4.f);
        if (has || s) faced(&t, &l, step, 10);
        float begun = has ? from : 0.f;
        for (size_t k = 0; k < n; k++) {
            const Set *q = &sets[k]; if (!q->of.whole || q->x < begun || (s && q->x > s->x)) continue;
            spread(m, &l, 0.0012f);
            const float x = q->x - begun; const Lie seat = seat_of(&t, &l, x, &q->of); Lie put = seat; put.at = mad(seat.at, lie_out(&seat), thick * 0.96f);
            latch_make(&o[q->of.plastic ? 3 : 1], q->kind, &put, wide, thick);
            for (size_t j = 0; j < l.p.n; j++) {
                const V3 d = sub(l.p.p[j], seat.at); const float off = fabsf(dot(d, seat.x)); if (len(d) > q->of.half * 2.f + wide) continue;
                const float flat = 1.f - eased((off - q->of.half) / (wide * 0.7f)), over = 1.f - eased((off - q->of.r * 1.1f) / (q->of.half * 0.62f - q->of.r * 1.1f));
                const float level = dot(d, lie_out(&seat)); l.p.p[j] = mad(l.p.p[j], lie_out(&seat), -level * flat + over * (q->of.high + q->of.r + thick));
            }
        }
        piece(o, b, &t, &l, two);
        if (s) { from = s->x + s->of.half + 0.001f; held = (Out){lie_put(&at, v2(s->of.right, 0.f), s->of.belt ? s->of.high + s->of.right_r + thick * 1.06f : s->of.loose ? s->of.high - s->of.right_r - thick : s->of.high + s->of.right_r), lie_out(&at)}; has = true; now = (Ending){.latch = true, .loose = s->of.loose, .belt = s->of.belt, .on = back_to_front(m, mids(m, &l, thick)), .bar = s->of.right_r, .tail = (float)b->tail}; was = at; had = s->of; }
    }
    return NULL;
}

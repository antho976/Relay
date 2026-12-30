#include "motion/move.h"

// How near it may come to the one above, and how far it gives, metres; how dear a turn is to it: as if every place were this far off its
// middle; how far it tips at most, radians; how far its rolled edge goes past the places kept of it; how far it stays in under the one above.
#define GAP 0.0006f
#define MOST 0.05f
#define ARM 0.09f
#define TIPS 0.16f
#define EDGE 0.004f
#define TUCKED 0.008f

typedef struct { V3 by, tip, about; } Give;
static bool none(const Give *g) { return len(g->by) + len(g->tip) * ARM < 5e-5f; }

/// A share of it, for a bone that stood at `from` before any.
static void put(const Give *v, Trs *g, float k, const Trs *from) {
    Quat q = quat_axis(unit(v->tip), len(v->tip) * k), r = quat_norm(quat_mul(q, g->r));
    // No further round than it tips at all.
    Quat gone = quat_norm(quat_mul(r, quat_inv(from->r)));
    float far = 2.f * acosf(leastf(fabsf(gone.c[3]), 1.f));
    if (!(len(v->tip) > 1e-7f && far <= TIPS)) q = STILL;
    V3 t = add(v->about, add(quat_turn(q, sub(g->t, v->about)), mul(v->by, k))), d = sub(t, from->t);
    g->t = add(from->t, mul(d, leastf(MOST / mostf(len(d), 1e-9f), 1.f)));
    g->r = quat_norm(quat_mul(q, g->r));
}

static size_t inner(size_t i, size_t most) { return (i < 1 ? 1 : i > most ? most : i) - 1; }
/// The faces between the places kept of a lame's inner side, and `past` those at its edges.
static Tri3s sheet(Mem *m, V3s over, float past) {
    enum { W = OVER_W + 2, H = OVER_H + 2 };
    V3 at[W * H];
    for (size_t k = 0; k < W * H; k++) {
        size_t x = k % W, y = k / W, i = inner(x, W - 2), j = inner(y, H - 2);
        V3 q = AT(over, j * OVER_W + i), e = v3(0.f, 0.f, 0.f), g = e;
        if (x == 0 || x == W - 1) e = mul(unit(sub(q, AT(over, j * OVER_W + (x == 0 ? 1 : OVER_W - 2)))), past);
        if (y == 0 || y == H - 1) g = mul(unit(sub(q, AT(over, (y == 0 ? 1 : OVER_H - 2) * OVER_W + i))), past);
        SPOT(at, k) = add(q, add(e, g));
    }
    Tri3s o = {0};
    for (size_t k = 0; k < (W - 1) * (H - 1); k++) {
        size_t i = k / (W - 1) * W + k % (W - 1);
        PUSH(m, o, (Tri3){{SPOT(at, i), SPOT(at, i + 1), SPOT(at, i + W + 1)}});
        PUSH(m, o, (Tri3){{SPOT(at, i), SPOT(at, i + W + 1), SPOT(at, i + W)}});
    }
    return o;
}

/// How much room a place has under it, and which way is out there; false where it does not go so far.
static bool room(const LapUnder *u, V3 p, float *high, V3 *out) {
    V3 d = sub(p, u->about);
    float l = len(d);
    if (l < 1e-4f) return false;
    d = mul(d, 1.f / l);
    Hit h;
    if (!sights_ray(&u->seen, d, l * 2.f + 0.1f, &h)) return false;
    const V3 *t = AT(u->seen.of->tris, h.tri).p;
    V3 n = unit(cross(sub(t[1], t[0]), sub(t[2], t[0])));
    if (dot(n, d) < 0.f) n = mul(n, -1.f);
    *high = (h.t - l) * dot(d, n);
    *out = n;
    return true;
}

bool slip_new(Mem *m, const Lap *lap, V3 about, LapUnder *out) {
    if (lap->over.n != OVER_W * OVER_H || !lap->pts.n) return false;
    LapUnder u = {.lap = lap, .about = lap->has_from ? lap->from : about, .gap = GAP};
    Bvh *tree = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *tree);
    *tree = bvh_new(m, sheet(m, lap->over, EDGE), 1);
    // Every place under it is asked after some hundred times a frame.
    u.seen = sights_new(m, tree, u.about);
    // What is close at rest may stay as close.
    float low = 3.40282347e+38f, r;
    V3 n;
    for (size_t i = 0; i < lap->pts.n; i++) if (room(&u, lap->pts.p[i], &r, &n)) low = leastf(low, r);
    if (!(low >= -0.004f && low < 1.f)) return false;
    u.gap = leastf(GAP, low);
    if (!lap->has_from && lap->pts.n >= UNDER_W) for (size_t i = 0; i < UNDER_W; i++) {
        V3 p = lap->pts.p[i];
        if (!room(&u, p, &r, &n)) continue;
        size_t c = 0;
        const V3 *last = &AT(lap->over, (OVER_H - 1) * OVER_W), *before = &AT(lap->over, (OVER_H - 2) * OVER_W);
        for (size_t k = 1; k < OVER_W; k++) if (rank(len(sub(last[k], p))) < rank(len(sub(last[c], p)))) c = k;
        V3 down = unit(sub(last[c], before[c]));
        float far = dot(sub(last[c], p), down);
        if (far > 0.002f) PUSH(m, u.tucked, (Tucked){i, last[c], down, leastf(far, TUCKED)});
    }
    *out = u;
    return true;
}
V3s slip_beneath(Mem *m, V3s over, V3 from, V3s places) {
    V3s all = {0}, o = {0};
    if (over.n != OVER_W * OVER_H) return o;
    const Bvh tree = bvh_new(m, sheet(m, over, 0.f), 1);
    const LapUnder u = {.seen = sights_new(m, &tree, from), .about = from, .gap = GAP};
    float r;
    V3 n;
    for (size_t i = 0; i < places.n; i++) if (room(&u, places.p[i], &r, &n) && r >= -0.003f && r < 0.03f) PUSH(m, all, places.p[i]);
    size_t step = (all.n + 159) / 160;
    for (size_t i = 0; i < all.n; i += step) PUSH(m, o, all.p[i]);
    return o;
}

/// The two moves that take a place of the lower one, as it was made, to where it is as the upper one was made.
static void moves(const Trs *now, const Trs *above, const Trs *low, const Trs *up, Trs *go, Trs *back) {
    Trs here = TRS_HERE, a = trs_from(&here, low), b = trs_from(&here, above);
    *go = trs_then(now, &a);
    *back = trs_then(up, &b);
}
float slip_lacks(const LapUnder *u, const Trs *now, const Trs *above, const Trs *rest_low, const Trs *rest_up) {
    Trs go, back;
    moves(now, above, rest_low, rest_up, &go, &back);
    float most = 0.f, r;
    V3 n;
    for (size_t i = 0; i < u->lap->pts.n; i++) if (room(u, trs_point(&back, trs_point(&go, u->lap->pts.p[i])), &r, &n)) most = mostf(most, u->gap - r);
    return most;
}

typedef struct { float d; V3 n, m; } Lack;
LIST(Lack, Lacks);
/// The way the lower one would give, in the figure's axes.
static Give slip(Mem *own, const LapUnder *u, const Trs *now, const Trs *above, const Trs *low, const Trs *up, V3s *pts, Lacks *lack) {
    Trs go, back;
    moves(now, above, low, up, &go, &back);
    SIZED(own, *pts, u->lap->pts.n);
    V3 mid = v3(0.f, 0.f, 0.f), x = mid, w = mid;
    for (size_t i = 0; i < pts->n; i++) { pts->p[i] = trs_point(&back, trs_point(&go, u->lap->pts.p[i])); mid = add(mid, pts->p[i]); }
    mid = mul(mid, 1.f / (float)(pts->n ? pts->n : 1));
    for (int round = 0; round < 12; round++) {
        Quat q = quat_axis(unit(w), len(w));
        lack->n = 0;
        for (size_t i = 0; i < pts->n; i++) {
            V3 r = quat_turn(q, sub(pts->p[i], mid)), n;
            float d;
            if (!room(u, add(add(mid, r), x), &d, &n) || !(u->gap - d > 1e-5f)) continue;
            PUSH(own, *lack, (Lack){u->gap - d, n, cross(r, n)});
        }
        for (size_t i = 0; i < u->tucked.n; i++) {
            const Tucked *t = &u->tucked.p[i];
            V3 r = quat_turn(q, sub(AT(*pts, t->i), mid));
            float d = t->far - dot(sub(t->low, add(add(mid, r), x)), t->down);
            if (d > 1e-5f) PUSH(own, *lack, (Lack){d, t->down, cross(r, t->down)});
        }
        if (!lack->n) break;
        // The least that gives every one of them room, near enough.
        V3 y = v3(0.f, 0.f, 0.f), z = y;
        for (int again = 0; again < 60; again++) {
            float most = 0.f;
            for (size_t i = 0; i < lack->n; i++) {
                const Lack *l = &lack->p[i];
                float more = l->d + dot(l->n, y) + dot(l->m, z);
                if (more <= 0.f) continue;
                float k = more / (1.f + dot(l->m, l->m) / (ARM * ARM));
                y = sub(y, mul(l->n, k));
                z = sub(z, mul(l->m, k / (ARM * ARM)));
                most = mostf(most, more);
            }
            if (most < 2e-5f) break;
        }
        x = add(x, y);
        w = add(w, z);
    }
    if (len(x) > MOST) x = mul(x, MOST / len(x));
    if (len(w) > TIPS) w = mul(w, TIPS / len(w));
    Trs here = TRS_HERE, un = trs_from(&here, up), out = trs_then(above, &un);
    Quat to = quat_mul(above->r, quat_inv(up->r));
    return (Give){quat_turn(to, x), quat_turn(to, w), trs_point(&out, mid)};
}

void slip_settle(LapUnders laps, Pose g, Pose rest) {
    Mem own;
    mem_open(&own);
    V3s pts = {0};
    Lacks lack = {0};
    Pose from = {0};                        // two a lap: the upper bone and the lower
    // With both its ends held, what one gives the next one takes away again: a few times over.
    int rounds = 1;
    for (size_t i = 0; i < laps.n; i++) {
        const Lap *l = laps.p[i].lap;
        if (l->give[0] > 0.f) rounds = 24;
        PUSH(&own, from, AT(g, l->up));
        PUSH(&own, from, AT(g, l->low));
    }
    for (int round = 0; round < rounds; round++) {
        bool still = true;
        for (size_t i = 0; i < laps.n; i++) {
            const Lap *l = laps.p[i].lap;
            Give x = slip(&own, &laps.p[i], &AT(g, l->low), &AT(g, l->up), &AT(rest, l->low), &AT(rest, l->up), &pts, &lack);
            if (none(&x)) continue;
            still = false;
            if (-l->give[0] != 0.f) put(&x, &AT(g, l->up), -l->give[0], &AT(from, 2 * i));
            if (l->give[1] != 0.f) put(&x, &AT(g, l->low), l->give[1], &AT(from, 2 * i + 1));
        }
        if (still) break;
    }
    // A plate whose last lame is free gives what is left of it to that: from the top down, each lies under the one above it.
    size_t n = 0;
    while (n < laps.n && !laps.p[n].lap->has_from) n++;
    if (n && laps.p[n - 1].lap->give[1] != 0.f) for (size_t i = 0; i < n; i++) {
        const Lap *l = laps.p[i].lap;
        if (!(l->give[1] > 0.f)) continue;
        for (int again = 0; again < 8; again++) {
            Give x = slip(&own, &laps.p[i], &AT(g, l->low), &AT(g, l->up), &AT(rest, l->low), &AT(rest, l->up), &pts, &lack);
            if (none(&x)) break;
            put(&x, &AT(g, l->low), 1.f, &AT(from, 2 * i + 1));
        }
    }
    mem_close(&own);
}

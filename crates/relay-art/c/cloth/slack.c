// Where a garment has more cloth than the body it is on needs just now: src/cloth/slack.rs in C, where it is told why.
#include "cloth/in.h"
#include "tex/noise.h"

#define TRUNK SIZE_MAX

typedef struct { Mem *m; ClothSlack *to; uint32_t n; bool apron; } Laying;
/// -1 to 1, the same always.
static double any(Laying *l) {
    l->n = l->n * 1664525u + 1013904223u;
    uint32_t x = l->n ^ l->n >> 15;
    return (double)(x * 0x2c1b3c6du >> 8) / (double)(1u << 23) - 1.;
}

/// One wide fold, and beside it narrow ones that run nearly as it does.
static void lay(Laying *a, size_t on, double k, double fx, double fy, double wx, double wy, double long_, double bend, double w0, double w1, double high, bool grows) {
    double deg = any(a) * 0.14, s = sin(deg), c = cos(deg), l = hypot(wx, wy);
    double way[2] = {(wx * c - wy * s) / l, (wx * s + wy * c) / l};
    double from[2];
    from[0] = (fx + any(a) * 0.012) * k;
    from[1] = fy + any(a) * 0.010 * k;
    // Of a trunk the cloth is wide and free, and has more to spare than round a leg.
    bool free_ = on == TRUNK && !grows && !a->apron;
    long_ = long_ * k * (1. + any(a) * 0.22) * (free_ ? 1.25 : 1.);
    high = high * k * (1. + any(a) * 0.3) * (free_ ? 1.75 : grows || a->apron ? 1.5 : 2.2);
    double lean = any(a) > 0. ? 1. : -1.;
    PUSH(a->m, a->to->creases, (Crease){.on = on, .from = {from[0], from[1]}, .way = {way[0], way[1]}, .long_ = long_, .bend = bend + any(a) * 0.05, .wide = {w0 * k, w1 * k}, .high = high, .lean = lean, .grows = grows});
    for (int i = 0; i < 3; i++) {
        double t = any(a) * 0.45, si = sin(t), co = cos(t), off = (any(a) * 1.3 + ((double)i - 1.) * 1.1) * w1 * k;
        Crease o = {.on = on, .lean = lean, .fine = true};
        o.from[0] = from[0] - way[1] * off + way[0] * long_ * 0.25 * (1. + any(a));
        o.from[1] = from[1] + way[0] * off + way[1] * long_ * 0.25 * (1. + any(a));
        o.way[0] = way[0] * co - way[1] * si;
        o.way[1] = way[0] * si + way[1] * co;
        o.long_ = long_ * (0.55 + 0.25 * any(a));
        o.bend = any(a) * 0.09;
        o.wide[0] = 0.0075 * k;
        o.wide[1] = 0.0105 * k;
        o.high = 0.0019 * k * (1. + 0.45 * any(a));
        PUSH(a->m, a->to->creases, o);
    }
}

/// Where folds start: under the arms, over the waist, between the shoulder blades and from the hips down; at the fork, the seat, the knee
/// and over the shoe; in the elbow and over the cuff. Of an apron: from its upper corners, and across where who wears it bends and sits.
static void creases(Mem *m, ClothSlack *o) {
    Laying of = {m, o, o->seed * 0x9e3779b9u, o->apron}, *a = &of;
    static const double SIDES[2] = {1., -1.};
    if (o->has_trunk && o->apron) {
        double w = o->trunk[0], top = o->trunk[1], k = top / 1.45;
        for (int i = 0; i < 2; i++) {
            double s = SIDES[i];
            lay(a, TRUNK, k, s * 0.095, top - 0.10 * k, -s * 0.75, -1., 0.17, 0.05, 0.012, 0.024, 0.0070, false);
            lay(a, TRUNK, k, s * 0.150, w + 0.075 * k, -s, -0.22, 0.14, 0.09, 0.012, 0.019, 0.0065, false);
            lay(a, TRUNK, k, s * 0.165, w - 0.045 * k, -s, -0.75, 0.20, 0.07, 0.014, 0.026, 0.0080, false);
            lay(a, TRUNK, k, s * 0.190, w - 0.120 * k, -s, -0.35, 0.21, 0.08, 0.014, 0.024, 0.0075, false);
        }
        lay(a, TRUNK, k, -0.10, w + 0.035 * k, 1., 0.05, 0.18, -0.08, 0.012, 0.018, 0.0065, false);
        static const double DOWN[4][2] = {{-0.17, 0.10}, {-0.05, 0.16}, {0.07, 0.09}, {0.18, 0.14}};
        for (int i = 0; i < 4; i++) lay(a, TRUNK, k, DOWN[i][0], w - DOWN[i][1] * k, 0.05, -1., 0.42, 0.03, 0.018, 0.040, 0.018, true);
        return;
    }
    if (o->has_trunk) {
        double w = o->trunk[0], top = o->trunk[1], k = top / 1.45, side = HALF_PI * 0.17;
        for (int i = 0; i < 2; i++) {
            double s = SIDES[i];
#define ARM(r, down) s * (side + (r)), top - (down) * k
            // From under each arm over the chest and the back.
            lay(a, TRUNK, k, ARM(-0.035, 0.125), -s, 0.12, 0.13, -0.05, 0.013, 0.024, 0.0080, false);
            lay(a, TRUNK, k, ARM(-0.030, 0.155), -s, -0.55, 0.19, 0.06, 0.013, 0.028, 0.0105, false);
            lay(a, TRUNK, k, ARM(-0.020, 0.185), -s * 0.7, -1., 0.22, 0.05, 0.014, 0.030, 0.0095, false);
            lay(a, TRUNK, k, ARM(0.035, 0.130), s, -0.15, 0.15, 0.05, 0.013, 0.026, 0.0090, false);
            lay(a, TRUNK, k, ARM(0.030, 0.165), s, -0.8, 0.24, -0.06, 0.014, 0.032, 0.0110, false);
            lay(a, TRUNK, k, ARM(0.005, 0.200), s * 0.12, -1., 0.18, 0.04, 0.013, 0.026, 0.0085, false);
#undef ARM
            // Where the side sinks on itself over the waist, each lower at its front end.
            lay(a, TRUNK, k, s * (side + 0.045), w + 0.085 * k, -s, -0.30, 0.15, 0.10, 0.013, 0.018, 0.0085, false);
            lay(a, TRUNK, k, s * (side + 0.070), w + 0.035 * k, -s, -0.12, 0.19, 0.09, 0.014, 0.019, 0.0100, false);
            // The lowest lies over the hips, where a shirt ends and has less to sink.
            bool low = o->ends[1] > 0.3;
            lay(a, TRUNK, k, s * (side + 0.020), w + (low ? -0.010 : 0.005) * k, -s, 0.18, 0.14, 0.08, 0.013, 0.018, low ? 0.0080 : 0.0055, false);
            // In the small of the back.
            lay(a, TRUNK, k, s * (side * 2. - 0.02), w + 0.060 * k, -s, 0.22, 0.15, -0.10, 0.013, 0.020, 0.0085, false);
        }
        lay(a, TRUNK, k, side * 2. - 0.07, w + 0.020 * k, 1., 0.05, 0.15, -0.12, 0.014, 0.020, 0.0090, false);
        // From the hips it hangs in waves, deeper and wider to its hem; what ends there, as a shirt does, hardly.
        double hangs = 0.10 + 0.90 * eased(o->ends[1] / 0.4);
        for (int i = 0; i < 12; i++) lay(a, TRUNK, k, ((double)i + 0.5) / 12. * 4. * side - 2. * side, w - 0.07 * k, 0., -1., 0.60, 0.02, 0.020, 0.042, 0.022 * hangs, true);
    }
    for (size_t i = 0; i < o->limbs.n; i++) {
        SlackLimb l = AT(o->limbs, i);
        double up = dlen(dsub(l.at[1], l.at[0])), all = up + dlen(dsub(l.at[2], l.at[1])), k = all / (l.leg ? 0.85 : 0.55), q = HALF_PI * (l.leg ? 0.081 : 0.047);
        if (l.leg) {
            // From the fork they run out over the thigh, and under the seat to its back.
            lay(a, i, k, -q * 0.85, 0.075 * k, 1., -0.45, 0.13, 0.05, 0.010, 0.019, 0.0070, false);
            lay(a, i, k, -q * 0.90, 0.095 * k, 1., 0.10, 0.15, 0.06, 0.010, 0.021, 0.0085, false);
            lay(a, i, k, -q * 0.90, 0.120 * k, 1., 0.75, 0.16, 0.05, 0.010, 0.022, 0.0075, false);
            lay(a, i, k, -q * 1.15, 0.115 * k, -1., -0.15, 0.14, -0.07, 0.011, 0.020, 0.0050, false);
            lay(a, i, k, -q * 1.15, 0.150 * k, -1., 0.45, 0.15, -0.05, 0.011, 0.022, 0.0050, false);
            lay(a, i, k, q * 0.9, 0.120 * k, -0.55, 1., 0.24, 0.05, 0.014, 0.026, 0.0055, false);
            // Behind the knee they lie across, and from its sides they are drawn to its front.
            static const double KNEE[3][2] = {{-0.045, 0.0075}, {-0.005, 0.0105}, {0.035, 0.0085}};
            for (int j = 0; j < 3; j++) lay(a, i, k, q * 1.25, up + KNEE[j][0] * k, 1., 0.12, 0.155, 0.10, 0.011, 0.015, KNEE[j][1], false);
            lay(a, i, k, q * 1.1, up + 0.030 * k, -1., 0.40, 0.13, 0.08, 0.011, 0.018, 0.0075, false);
            lay(a, i, k, -q * 1.1, up + 0.045 * k, 1., 0.30, 0.12, 0.08, 0.011, 0.018, 0.0070, false);
            lay(a, i, k, q * 1.1, up - 0.030 * k, -1., -0.75, 0.13, 0.05, 0.011, 0.019, 0.0060, false);
            // Down the thigh and the shin it is drawn from one side to the other, long and shallow, as the limb turns in it.
            lay(a, i, k, q * 0.75, 0.190 * k, -0.42, 1., 0.21, 0.05, 0.015, 0.027, 0.0085, false);
            lay(a, i, k, -q * 0.35, 0.170 * k, 0.30, 1., 0.19, -0.05, 0.014, 0.025, 0.0075, false);
            lay(a, i, k, q * 1.55, 0.170 * k, -0.15, 1., 0.22, 0.04, 0.015, 0.027, 0.0085, false);
            lay(a, i, k, -q * 1.55, 0.200 * k, 0.12, 1., 0.20, 0.04, 0.014, 0.025, 0.0075, false);
            lay(a, i, k, q * 0.55, up + 0.080 * k, -0.32, 1., 0.25, 0.05, 0.014, 0.027, 0.0095, false);
            lay(a, i, k, -q * 0.60, up + 0.100 * k, 0.34, 1., 0.23, 0.06, 0.014, 0.025, 0.0085, false);
            lay(a, i, k, -q * 1.50, up + 0.090 * k, -0.25, 1., 0.23, -0.05, 0.014, 0.027, 0.0085, false);
            lay(a, i, k, q * 1.4, up + 0.110 * k, 0.25, 1., 0.20, 0.06, 0.013, 0.022, 0.0060, false);
        } else {
            static const double ELBOW[3] = {-0.03, 0., 0.03}, PIT[3] = {0.03, 0.06, 0.10};
            for (int j = 0; j < 3; j++) lay(a, i, k, -q * 0.4, up + ELBOW[j] * k, 1., 0.25, 0.10, 0.10, 0.010, 0.014, 0.0060, false);
            for (int j = 0; j < 3; j++) lay(a, i, k, -q, PIT[j] * k, 0.7, 1., 0.10, 0.05, 0.010, 0.016, 0.0060, false);
        }
        // Over the shoe and over the cuff it is a stack.
        static const double STACK[5] = {0.015, 0.045, 0.080, 0.120, 0.165};
        if (o->ends[l.leg] > 0.8) for (int j = 0; j < 5; j++) {
            double s = j % 2 == 0 ? 1. : -1.;
            lay(a, i, k, q * (1.3 * (double)j - 1.9), all - STACK[j] * k, s, 0.22 * s, 0.17, 0.08, 0.011, 0.016, 0.0095 * (1. - STACK[j] * 2.6), false);
        }
    }
}

double cloth_heavy(double bend) { return within(pow(bend / 4e-5, 1. / 6.), 0.7, 1.4); }
static double bump(double t, double at, double wide_) { double x = (t - at) / wide_; return exp(-x * x); }
/// -1 to 1, slowly from place to place.
static double noise(D3 p, double size, uint32_t seed) {
    return (double)noise_smooth(v3((float)(p.c[0] / size), (float)(p.c[1] / size), (float)(p.c[2] / size)), seed, (Wrap){{0, 0, 0}});
}

ClothSlack *cloth_slack(Mem *m, const SlackLimbs *limbs, const double ends[2], const double *trunk, double folds, uint32_t seed, bool apron) {
    ClothSlack *s = ONE(m, ClothSlack);
    s->limbs = COPY_OF(m, *limbs);
    s->ends[0] = ends[0]; s->ends[1] = ends[1];
    s->has_trunk = trunk != NULL;
    if (trunk) { s->trunk[0] = trunk[0]; s->trunk[1] = trunk[1]; }
    s->folds = folds; s->seed = seed; s->apron = apron;
    creases(m, s);
    return s;
}

typedef struct { double off, t; D3 q; size_t i; } OnLimb;
/// The limb nearest a place, of those that are legs, arms, or both.
static bool on_limb(const ClothSlack *s, D3 p, bool arms, bool legs, OnLimb *out) {
    bool any_ = false;
    for (size_t i = 0; i < s->limbs.n; i++) {
        const SlackLimb *l = &AT(s->limbs, i);
        if (l->leg ? !legs : !arms) continue;
        OnLimb o = {.i = i};
        o.t = cloth_along(l->at, p, &o.q);
        o.off = dlen(dsub(p, o.q));
        if (!any_ || order64(o.off, out->off) < 0) *out = o;
        any_ = true;
    }
    return any_;
}

D3 cloth_slack_pull(const ClothSlack *s, D3 p, bool arm) {
    D3 down = d3(0., 0., -1.);
    OnLimb o;
    if (!arm || !on_limb(s, p, true, false, &o)) return down;
    const D3 *l = AT(s->limbs, o.i).at;
    double k = within((o.t - 0.42) / 0.2, 0., 1.), a = within(o.t / 0.16, 0., 1.);
    D3 axis = dadd(dmul(dunit(dsub(l[1], l[0])), 1. - k), dmul(dunit(dsub(l[2], l[1])), k));
    return dunit(dadd(dmul(down, 1. - a), dmul(axis, a)));
}

static double round_top(double x) { double y = 1. - x * x; return y > 0. ? y * y : 0.; }

double cloth_slack_stands(const ClothSlack *s, D3 p, double heavy, bool arm, bool fine) {
    if (s->folds <= 0. || (arm && !fine && !cloth_slack_short(s))) return 0.;
    double ends = 1., at[2], r;
    size_t on = TRUNK;
    bool trunk = s->has_trunk && !arm;
    for (size_t i = 0; trunk && i < s->limbs.n; i++) trunk = !(AT(s->limbs, i).leg && p.c[2] < AT(s->limbs, i).at[0].c[2] - 0.08);
    if (trunk) {
        r = 0.17 * s->trunk[1] / 1.45;
        at[0] = atan2(p.c[0] / 1.35, -p.c[1]) * r;
        at[1] = p.c[2];
    } else {
        OnLimb o;
        if (!on_limb(s, p, arm, !arm, &o)) return 0.;
        const SlackLimb *l = &AT(s->limbs, o.i);
        double end = s->ends[l->leg], free_ = end < 0.8 ? eased((end - 0.06 - o.t) / 0.12) : 1.;
        if (free_ <= 0.) return 0.;
        D3 v = dsub(p, o.q);
        double long_ = dlen(dsub(l->at[1], l->at[0])) + dlen(dsub(l->at[2], l->at[1]));
        r = long_ * (l->leg ? 0.095 : 0.085);
        // 0 is in front and more is outward, on either side. An arm is held off, so its outer side is its upper.
        double out = l->leg ? v.c[0] * signum(l->at[1].c[0]) : v.c[2];
        // Over the hips other cloth lies on it, and in an armpit the arm that comes down has no room for a wide one.
        ends = free_ * (l->leg ? eased((o.t * long_ / r * 0.081 - 0.02) / 0.10) : !fine ? eased((o.t - 0.32) / 0.12) : 1.);
        on = o.i;
        at[0] = atan2(out, -v.c[1]) * r;
        at[1] = o.t * long_;
    }
    double whole_ = TAU * r, up = 0., down = 0.;
    for (size_t i = 0; i < s->creases.n; i++) {
        const Crease *c = &AT(s->creases, i);
        // Thick cloth has fewer of them.
        if (c->on != on || c->fine != fine || (heavy > 1.12 && i / 4 % 5 == 3)) continue;
        double v[2] = {at[0] - c->from[0], at[1] - c->from[1]};
        if (v[0] > whole_ / 2.) v[0] -= whole_; else if (v[0] < -whole_ / 2.) v[0] += whole_;
        double a = (v[0] * c->way[0] + v[1] * c->way[1]) / c->long_;
        if (!(a >= 0. && a < 1.6) || (a > 1. && !c->grows)) continue;
        double wide_ = (c->wide[0] + (c->wide[1] - c->wide[0]) * a) * heavy;
        double x = (v[1] * c->way[0] - v[0] * c->way[1] - c->bend * c->long_ * 4. * a * most(1. - a, -0.2)) / wide_ * c->lean;
        if (fabs(x) > 2.2) continue;
        // An open front hangs straight by its edges.
        double much = c->high * (c->grows ? a * least(2. - a, 1.1) * eased((fabs(at[0]) - 0.035) / 0.07) : eased(a / 0.22) * eased((1. - a) / 0.65));
        // Steep on the one side, where it lies over a hollow, and long on the other.
        double y = much * round_top(x < 0. ? x / 0.55 : x / 1.25);
        up += y * y * y;
        down = most(down, much * 0.4 * round_top((x + 0.95) / 0.7));
    }
    double much = s->has_trunk && on == TRUNK ? eased((s->trunk[1] - 0.035 * s->trunk[1] / 1.45 - p.c[2]) / (0.06 * s->trunk[1] / 1.45)) : 1.;     // a collar lies on what is under it
    return (cbrt(up) - down) * much * ends * sqrt(least(s->folds, 1.4)) * sqrt(heavy);
}

static double more_of(const D3 *p, double size, uint32_t seed) { return most(0.7 + 0.9 * noise(*p, size, seed), 0.15); }
static double lean_of(const D3 *p, double size, uint32_t seed) { return within(noise(*p, size, seed) * 2.6, -1., 1.); }
static D3 slant(D3 axis, D3 ring, double degrees) { double r = dto_radians(degrees); return dadd(dmul(axis, cos(r)), dmul(ring, sin(r))); }

double cloth_slack_side(const ClothSlack *s, D3 a, D3 b, bool arm) {
    D3 e = dsub(b, a), p = dmul(dadd(a, b), 0.5);
    double l = most(dlen(e), 1e-12), much[5] = {0};
    D3 way[5] = {0};
    int ways = 5;                                     // what is left over is 0 long, and adds nothing but a sum's sign
    OnLimb o;
    if (on_limb(s, p, arm, true, &o)) {
        const SlackLimb *n = &AT(s->limbs, o.i);
        const D3 *at = n->at;
        D3 up = dsub(at[1], at[0]), low = dsub(at[2], at[1]);
        double knee = dlen(up) / (dlen(up) + dlen(low)), t = o.t;
        D3 axis = dunit(t < knee ? up : low), ring = dunit(dcross(axis, dsub(p, o.q)));
        uint32_t own = s->seed + (at[1].c[0] > 0. ? 40 : 80);
        double mirror = at[1].c[0] > 0. ? 1. : -1.;
        // Folds lie on what holds them up. A short sleeve ends in the air, and hangs smooth.
        double end = s->ends[n->leg], free_ = end > 0.8 ? 1. : within((end - t) / 0.2, 0., 1.) * least(end * 1.2, 1.);
        if (n->leg) {
            // From the fork they run out over the thigh.
            D3 far = dsub(p, dadd(at[0], d3(-at[0].c[0] * 0.8, 0., -0.07)));
            way[0] = axis; much[0] = 0.02;
            way[1] = dunit(dcross(dsub(p, o.q), far)); much[1] = 0.22 * bump(dlen(far), 0.06, 0.12) * more_of(&p, 0.10, own + 1);
            way[2] = slant(axis, ring, 38. * lean_of(&p, 0.09, own + 2)); much[2] = 0.12 * bump(t, knee + 0.01, 0.08) * more_of(&p, 0.10, own + 3);
            way[3] = slant(axis, ring, 24. * lean_of(&p, 0.10, own + 4)); much[3] = 0.05 * bump(t, 0.90, 0.10) * more_of(&p, 0.10, own + 5);
            way[4] = slant(axis, ring, -55. * mirror); much[4] = 0.10 * bump(t, 0.28, 0.16) * more_of(&p, 0.10, own + 6);
        } else {
            way[0] = axis; much[0] = 0.03;
            way[1] = slant(axis, ring, 40. * mirror); much[1] = 0.20 * bump(t, 0.2, 0.15) * more_of(&p, 0.10, own + 1);
            way[2] = slant(axis, ring, 40. * lean_of(&p, 0.08, own + 2)); much[2] = 0.20 * bump(t, knee, 0.10) * more_of(&p, 0.10, own + 3);
            way[3] = slant(axis, ring, 24. * lean_of(&p, 0.09, own + 4)); much[3] = 0.17 * bump(t, 0.95, 0.12) * more_of(&p, 0.10, own + 5);
            way[4] = ring; much[4] = 0.02;
        }
        for (int i = 0; i < 5; i++) much[i] *= free_;
    } else {
        if (!s->has_trunk) return 1.;
        double waist = s->trunk[0], top = s->trunk[1], t = (p.c[2] - waist) / most(top - waist, 0.1);
        D3 out = d3(p.c[0], p.c[1], 0.), ring = dunit(dcross(d3(0., 0., 1.), out));
        // From under the arms they run to the waist; over that the cloth stands in folds that go up from it.
        D3 far = dsub(p, d3(signum(p.c[0]) * 0.19 * (top / 1.45), p.c[1] * 0.5, top - 0.14));
        double drawn = s->ends[0] > 0.8 ? 1. : 0.5;
        way[0] = dunit(dcross(out, far)); much[0] = 0.28 * drawn * bump(dlen(far), 0.08, 0.13) * more_of(&p, 0.13, s->seed + 1);
        way[1] = ring; much[1] = 0.18 * bump(t, 0.02, 0.22) * more_of(&p, 0.13, s->seed + 2);
        way[2] = d3(0., 0., 1.); much[2] = 0.13 * bump(t, 0.05, 0.22) * more_of(&p, 0.13, s->seed + 3);
    }
    double grown = -0.;
    for (int i = 0; i < ways; i++) { double x = ddot(e, way[i]), k = 1. + much[i] * s->folds; grown += (k * k - 1.) * x * x; }
    return sqrt(most(l * l + grown, l * l * 0.25)) / l;
}

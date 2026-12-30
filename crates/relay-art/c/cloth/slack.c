// Where a garment has more cloth than the body it is on needs just now: src/cloth/slack.rs in C, where it is told why.
#include "cloth/in.h"
#include "tex/noise.h"

static double bump(double t, double at, double wide_) { double x = (t - at) / wide_; return exp(-x * x); }
/// -1 to 1, slowly from place to place.
static double noise(D3 p, double size, uint32_t seed) {
    return (double)noise_smooth(v3((float)(p.c[0] / size), (float)(p.c[1] / size), (float)(p.c[2] / size)), seed, (Wrap){{0, 0, 0}});
}

ClothSlack *cloth_slack(Mem *m, const SlackLimbs *limbs, const double ends[2], const double *trunk, double folds, uint32_t seed) {
    ClothSlack *s = ONE(m, ClothSlack);
    s->limbs = COPY_OF(m, *limbs);
    s->ends[0] = ends[0]; s->ends[1] = ends[1];
    s->has_trunk = trunk != NULL;
    if (trunk) { s->trunk[0] = trunk[0]; s->trunk[1] = trunk[1]; }
    s->folds = folds; s->seed = seed;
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
            // Few and long, with quiet cloth between shoulder, elbow and wrist: spare everywhere, leaning otherwise every hand's width, lay in worms.
            way[0] = axis; much[0] = 0.03;
            way[1] = slant(axis, ring, 40. * mirror); much[1] = 0.15 * bump(t, 0.16, 0.12) * more_of(&p, 0.14, own + 1);
            way[2] = slant(axis, ring, 40. * lean_of(&p, 0.20, own + 2)); much[2] = 0.15 * bump(t, knee, 0.09) * more_of(&p, 0.14, own + 3);
            way[3] = slant(axis, ring, 24. * lean_of(&p, 0.20, own + 4)); much[3] = 0.14 * bump(t, 0.96, 0.10) * more_of(&p, 0.14, own + 5);
            way[4] = ring; much[4] = 0.02;
        }
        // A leg stands in heavier stuff than an arm hangs in, and shows less of what is to spare.
        for (int i = 0; i < 5; i++) much[i] *= free_ * (n->leg ? 1.4 : 1.);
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

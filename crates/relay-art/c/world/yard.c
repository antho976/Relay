// What stands about where people work: a sack and a hand cart. The C of src/world/yard.rs (its heaps of goods are c/call/house.c's).
#include "world/props.h"

/// A sack of something, tied at its neck: it stands, and its weight has gone to its foot.
typedef struct { uint32_t seed; double x, y, h, lean[2]; D2s line; } Sack;
#define TIE 0.88
/// Out from its middle at a share of its height: a belly, a neck drawn together, and the cloth that stands over the string.
static double belly(double t) {
    double u = t / TIE;
    if (t < TIE) return most(1. - pow(fabs(2. * u - 0.62), 2.6) * 0.30, 0.) * (1. - square(most(u - 0.70, 0.) / 0.30) * 0.72);
    return 0.17 + sqrt((t - TIE) / (1. - TIE)) * 0.26;
}
static D3 sack_at(const void *of, D3 p) { const Sack *q = of; double t = within(p.c[2] / q->h, 0., 1.); return d3(p.c[0] * q->x / 2. + q->lean[0] * t * t, p.c[1] * q->y / 2. + q->lean[1] * t * t, p.c[2]); }
static double sack_out(const void *of, double a, size_t i) {
    const Sack *q = of; double t = AT(q->line, i).c[1] / q->h, c = cos(a), s = sin(a);
#define N(x, y, z, k) noise3(x, y, z, q->seed ^ (k))
    // Folds run down from the string and die out in the belly; what is in it pushes out here and there. Cloth drawn together by a string
    // lies in sharp pleats, deep at the string and each as far down as it likes; over it they stand open.
    double ways = a * 11. + 2.6 * N(c * 1.3, s * 1.3, 0., 1) + 0.8 * N(c * 2., s * 2., t * 3., 8), down = 0.42 + 0.30 * N(c * 1.7, s * 1.7, 3., 9);
    double fold = (t < TIE ? pow(within(1. - (TIE - t) / down, 0., 1.), 1.4) * 0.24 : 0.30) * (1. - 2. * pow(fabs(sin(ways * 0.5)), 0.6));
    // And it is creased all over, finer than it is folded.
    double crease = 0.045 * (0.35 - fabs(N(c * 5., s * 5., t * 7., 11) * 2.4)) + 0.022 * (0.35 - fabs(N(c * 11., s * 11., t * 15., 12) * 2.4));
    // It has sat down on itself: rolls of slack cloth go part of the way round it, sharp above and round below, most of them low.
    double e = rest64(t * 5.2 + 1.5 * N(c * 1.1, s * 1.1, 0., 5), 1.), slack = within(0.55 + 0.9 * N(c * 1.9, s * 1.9, t * 2., 6), 0., 1.) * most(1. - square(t / TIE), 0.) * least(t * 9., 1.);
    double roll = 0.075 * slack * ((e < 0.72 ? sin(e / 0.72 * PI64 * 0.5) : 1. - (e - 0.72) / 0.28) - 0.5);
    return 1. + fold + roll + crease * least(t * 12., 1.) + 0.15 * N(c * 1.5, s * 1.5, t * 2.4, 2) + 0.05 * N(c * 4., s * 4., t * 6., 3);
}
void yard_sack(Works *w, const RProp *s) {
    Mem *m = w->m; size_t lv = lower_n(w->level, 3), seg = (size_t[]){96, 28, 14, 8}[lv], rows = (size_t[]){72, 15, 8, 5}[lv]; double h = s->size.c[2], r = 0.215; Sack q = {.seed = (uint32_t)s->seed, .x = s->size.c[0], .y = s->size.c[1], .h = h};
    q.lean[0] = FROM(w->d, -0.10, 0.10) * h;
    q.lean[1] = FROM(w->d, -0.10, 0.10) * h;
    PUSH(m, q.line, d2(0., 0.012 * h));
    for (size_t j = 0; j <= rows; j++) { double t = (double)j / (double)rows; PUSH(m, q.line, d2(most(belly(t), 0.05), t * h)); }
    PUSH(m, q.line, d2(0., h * 0.95));
    mason_part(w, 0)->soft = true;
    mason_turned(w, 0, q.line, seg << w->level, (Swell){sack_out, &q}, (Map){sack_at, &q});
    mason_part(w, 0)->soft = false;
    mason_turned(w, 1, D2S(d2(r - 0.02, h * TIE - 0.012), d2(r + 0.03, h * TIE - 0.010), d2(r + 0.03, h * TIE + 0.010), d2(r - 0.02, h * TIE + 0.012)), 16, (Swell){0}, (Map){sack_at, &q});
}

/// It lies on its shafts' ends: turned about its axle till they touch the ground. A wheel stands at `x`, turned by `turn`.
typedef struct { double sn, cs, r, x, turn, spoke; } Cart;
static D3 cart_at(const void *of, D3 p) { const Cart *q = of; return d3(p.c[0], p.c[1] * q->cs + p.c[2] * q->sn, q->r - -p.c[1] * q->sn + p.c[2] * q->cs); }
static D3 wheel_at(const void *of, D3 p) { const Cart *q = of; double s = sin(q->turn), c = cos(q->turn); return d3(q->x + p.c[2], p.c[0] * c - p.c[1] * s, q->r + p.c[0] * s + p.c[1] * c); }
static D3 spoke_at(const void *of, D3 p) { const Cart *q = of; double s = sin(q->spoke), c = cos(q->spoke); return wheel_at(q, d3(p.c[2] * c - p.c[0] * s, p.c[2] * s + p.c[0] * c, p.c[1])); }
/// A hand cart with two wheels, let down on its shafts.
void yard_cart(Works *w, const RProp *s) {
    Mem *m = w->m; double wide_ = s->size.c[0], long_ = s->size.c[1], high = s->size.c[2], r = high * 0.46, bed = long_ * 0.56, front = long_ - bed * 0.45, tilt = atan((r + 0.06) / front), half = wide_ / 2. - 0.12; Cut old = cut_knock(BOARD, 0.05 + 0.2 * s->age), run = cut_grain(old, 1), up_ = cut_grain(old, 2), bar = CUT(0.003, 0.001, 0., 0, 0.); Cart q = {.sn = sin(tilt), .cs = cos(tilt), .r = r}; const Map at = {cart_at, &q}; size_t n = many_of(most(round(bed / 0.16), 3.)); static const double Z[2] = {0.17, 0.31}; const Swell NO = {0};
    // Along -y are its shafts. The boards of its bed lie across two beams that go on as shafts.
    for (int e = 0; e < 2; e++) { double x = e ? half - 0.07 : -half + 0.07; mason_block(w, 0, d3(x - 0.032, -front, 0.02), d3(x + 0.032, bed * 0.55, 0.085), &run, at); }
    for (size_t i = 0; i < n; i++) { double a = -bed * 0.45 + bed * (double)i / (double)n, b = -bed * 0.45 + bed * (double)(i + 1) / (double)n, up = FROM(w->d, 0., 0.004); mason_block(w, 0, d3(-half, a + 0.003, 0.085), d3(half, b - 0.003, 0.108 + up), &old, at); }
    for (int e = -1; e < 2; e += 2) {
        for (int i = 0; i < 2; i++) mason_block(w, 0, d3(e * half - 0.012, -bed * 0.45, Z[i]), d3(e * half + 0.012, bed * 0.55, Z[i] + 0.10), &run, at);
        for (int k = 0; k < 4; k++) { double y = -bed * 0.42 + bed * 0.94 * k / 3.; mason_block(w, 0, d3(e * (half - 0.032) - 0.018, y - 0.022, 0.09), d3(e * (half - 0.032) + 0.018, y + 0.022, 0.43), &up_, at); }
    }
    for (int i = 0; i < 2; i++) mason_block(w, 0, d3(-half, bed * 0.55 - 0.024, Z[i]), d3(half, bed * 0.55, Z[i] + 0.10), &old, at);
    mason_block(w, 1, d3(-wide_ / 2. + 0.01, -0.016, -0.016), d3(wide_ / 2. - 0.01, 0.016, 0.016), &bar, at);
    for (int e = -1; e < 2; e += 2) {
        q.x = e * (wide_ / 2. - 0.06);
        q.turn = FROM(w->d, 0., TAU64);
        // Its wheel, round the axle: a rim in an iron tyre, spokes into a hub.
        const Map side = {wheel_at, &q};
        mason_turned(w, 0, D2S(d2(r - 0.085, -0.024), d2(r - 0.012, -0.027), d2(r - 0.012, 0.027), d2(r - 0.085, 0.024), d2(r - 0.085, -0.024)), 40, NO, side);
        mason_turned(w, 1, D2S(d2(r - 0.013, -0.029), d2(r - 0.001, -0.029), d2(r - 0.001, 0.029), d2(r - 0.013, 0.029)), 40, NO, side);
        mason_turned(w, 0, D2S(d2(0., -0.085), d2(0.045, -0.085), d2(0.066, -0.03), d2(0.066, 0.03), d2(0.045, 0.085), d2(0., 0.085)), 14, NO, side);
        mason_turned(w, 1, D2S(d2(0.050, -0.070), d2(0.056, -0.068), d2(0.056, -0.050), d2(0.050, -0.048)), 14, NO, side);
        for (int i = 0; i < 10; i++) { q.spoke = TAU64 * i / 10.; mason_block(w, 0, d3(-0.017, -0.013, 0.05), d3(0.017, 0.013, r - 0.07), &up_, (Map){spoke_at, &q}); }
    }
}

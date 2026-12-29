// Barrels, crates, chests, buckets, books, bottles, pots, ladders and street lamps. A seed makes the next of the family: no two barrels
// in a cellar are the same. The C of src/world/prop.rs.
#include "world/props.h"

/// How far out a barrel's or a bucket's wall is at a height.
typedef struct { bool barrel; double big, belly, h; } Hull;
static double hull_at(const Hull *q, double z) {
    return q->barrel ? q->big * (1. - (1. - q->belly) * pow(fabs(2. * z / q->h - 1.), 2.1)) : q->big * (0.80 + 0.20 * least(z / q->h, 1.05));
}
/// Staves round a middle, each as thick as `t`; in rows so that they bend.
static void staves(Works *w, size_t n, double z0, double z1, double t, const Hull *q, double age) {
    Mem *m = w->m; size_t rows = (size_t[]){8, 5, 3, 2}[lower_n(w->level, 3)];
    if (w->level > 1) {
        // From afar one wall, hollow.
        D2s prof = D2S(d2(0., z0));
        for (size_t j = 0; j <= rows; j++) { double z = z0 + (z1 - z0) * (double)j / (double)rows; PUSH(m, prof, d2(hull_at(q, z), z)); }
        PUSH(m, prof, d2(hull_at(q, z1) - t, z1)); PUSH(m, prof, d2(hull_at(q, z0) - t, z0 + t)); PUSH(m, prof, d2(0., z0 + t));
        mason_turned(w, 0, prof, 64, (Swell){0}, FLAT_);
        return;
    }
    for (size_t i = 0; i < n; i++) {
        double a = TAU64 * (double)i / (double)n, b = TAU64 * (double)(i + 1) / (double)n, out = FROM(w->d, -0.001, 0.001) * (1. + 2. * age), top = FROM(w->d, -0.002, 0.002) * (0.5 + 5. * age), gap = 0.0003 + 0.0016 * age, bevel = t * 0.16, wide_ = (b - a) * hull_at(q, (z0 + z1) / 2.); V3Rows rings = {0}; Floats us = {0}, vs = {0};
        static const double V[8] = {0., 1., 1.15, 1.25, 1.65, 2.05, 2.15, 2.3};
        double v0 = (double)i * wide_ + NEXT(w->cut);
        for (int j = 0; j < 8; j++) PUSH(m, vs, (float)(v0 + V[j] * wide_));
        double u0 = NEXT(w->cut);
        for (size_t j = 0; j <= rows; j++) {
            // Across it, from its left edge outside round to its left edge inside.
            double z = z0 + (z1 + top - z0) * (double)j / (double)rows, r = hull_at(q, z) + out, g = gap / r, e = bevel / r; V3s ring = v3s_of(m, 7);
            const double P[7][2] = {{a + g, r - t}, {b - g, r - t}, {b - g, r - bevel}, {b - g - e, r}, {(a + b) / 2., r + bevel * 0.25}, {a + g + e, r}, {a + g, r - bevel}};
            for (int c = 0; c < 7; c++) ring.p[c] = small(d3(P[c][1] * cos(P[c][0]), P[c][1] * sin(P[c][0]), z));
            PUSH(m, rings, ring);
            PUSH(m, us, (float)(u0 + z));
        }
        // Closed at both ends.
        for (int e = 0; e < 2; e++) { V3s r = AT(rings, e ? rows : 0); D2s flat = {0}; for (size_t c = 0; c < r.n; c++) PUSH(m, flat, d2((double)r.p[c].c[1], (double)r.p[c].c[0])); skin_cap(m, mason_part(w, 0), r, flat, e); }
        skin_rings(m, mason_part(w, 0), rings.p, rings.n, us, vs, false);
        mason_one(w, 0);
    }
}

typedef struct { D3 at, x, y, way; } Set;
static D3 set_at(const void *of, D3 p) { const Set *s = of; D3 o; for (int k = 0; k < 3; k++) o.c[k] = s->at.c[k] + s->x.c[k] * p.c[0] + s->y.c[k] * p.c[1] + s->way.c[k] * p.c[2]; return o; }
void wares_nail(Works *w, size_t part, D3 at, D3 way, double r) {
    Mem *m = w->m; D3 y = frame_upright(way); Set s = {at, dcross(y, way), y, way};
    if (w->level > 0) return;
    mason_turned(w, part, D2S(d2(r, -r * 0.1), d2(r * 0.85, r * 0.3), d2(r * 0.4, r * 0.55), d2(0., r * 0.62)), 8, (Swell){0}, (Map){set_at, &s});
}
/// An iron band round it at a height.
static void hoop(Works *w, double z, double high, double t, const Hull *q, double age) {
    // Over the stave that stands out the farthest, its straight sides too; from afar they are the wall's own.
    Mem *m = w->m; size_t seg = 64; double a = z - high / 2., b = z + high / 2., e = t * 0.3, flat = w->level > 1 ? 1. : 1. / cos(PI64 / (double)(seg >> w->level));
#define OUT(z) ((hull_at(q, z) + 0.0012 + 0.002 * age) * flat)
    mason_turned(w, 1, D2S(d2(OUT(a) - t, a), d2(OUT(a) + t - e, a), d2(OUT(a) + t, a + e), d2(OUT(b) + t, b - e), d2(OUT(b) + t - e, b), d2(OUT(b) - t, b)), seg, (Swell){0}, FLAT_);
    if (w->level) return;
    // Where its ends are riveted.
    double at = FROM(w->cut, 0., TAU64);
    for (int d = -1; d < 2; d += 2) { double x = at + d * high * 0.35 / OUT(z), r = OUT(z) + t; wares_nail(w, 1, d3(r * cos(x), r * sin(x), z), d3(cos(x), sin(x), 0.), high * 0.13); }
}
static D3 head_at(const void *of, D3 p) { return d3(p.c[2], p.c[0], p.c[1] + *(const double *)of); }
/// Boards that fill a round, side by side.
static void head(Works *w, double r, double z0, double z1, size_t n) {
    Mem *m = w->m; size_t seg = upper_n(12u >> lower_n(w->level, 31), 3);
    for (size_t i = 0; i < n; i++) {
        double a = -r + 2. * r * (double)i / (double)n + 0.001, b = -r + 2. * r * (double)(i + 1) / (double)n - 0.001, p = acos(within(a / r, -1., 1.)), q = acos(within(b / r, -1., 1.)); D2s v = {0};
        for (int side = 0; side < 2; side++) for (size_t j = 0; j <= seg; j++) {
            double from = side ? p : q, to = side ? q : p, t = from + (to - from) * (double)j / (double)seg; D2 at = d2(r * cos(t), (side ? -1. : 1.) * r * sin(t));
            if (!v.n || !(fabs(at.c[0] - LAST(v).c[0]) + fabs(at.c[1] - LAST(v).c[1]) < 1e-7)) PUSH(m, v, at);
        }
        if (v.n > 2 && fabs(v.p[0].c[0] - LAST(v).c[0]) + fabs(v.p[0].c[1] - LAST(v).c[1]) < 1e-7) v.n--;
        double z = FROM(w->d, -0.0015, 0.0015);
        mason_slab(w, 0, &v, 1, z0, z1, (Map){head_at, &z});
    }
}

static D3 bung_at(const void *of, D3 p) { const double *x = of; return d3(x[0] + p.c[2], p.c[0], x[1] / 2. + p.c[1]); }
static void barrel(Works *w, const RProp *s) {
    Mem *m = w->m; double d = s->size.c[0], h = s->size.c[2], belly = FROM(w->d, 0.80, 0.87), big = d / 2. - 0.004, t = within(d * 0.035, 0.008, 0.03), deep = h * 0.045, band = within(h * 0.045, 0.012, 0.05); Hull q = {.barrel = true, .big = big, .belly = belly, .h = h};
    staves(w, within_n(many_of(round(TAU64 * big / 0.085)), 10, 30), 0., h, t, &q, s->age);
    head(w, hull_at(&q, deep) - t * 0.98, deep, deep + t, 5);
    head(w, hull_at(&q, h - deep - t) - t * 0.98, h - deep - t, h - deep, 5);
    static const double AT_[3] = {0.035, 0.17, 0.33};
    for (int i = 0; i < 3; i++) for (int k = 0; k < 2; k++) if (NEXT(w->d) >= (s->age - 0.6) * 0.5) hoop(w, k ? h - h * AT_[i] - band / 2. : h * AT_[i] + band / 2., band, most(d * 0.004, 0.0015), &q, s->age);
    if (w->level >= 2) return;
    // Its bung, in its fattest stave.
    double r = d * 0.035;
    mason_turned(w, 0, D2S(d2(r, -r * 0.2), d2(r * 0.95, r * 0.35), d2(r * 0.8, r * 0.45), d2(0., r * 0.45)), 16, (Swell){0}, MAP(bung_at, (double[]){hull_at(&q, h / 2.), h}));
}

void wares_cord(Works *w, size_t part, D3s p, double (*r)(const void *of, double t), const void *of, size_t seg, bool run) {
    Mem *m = w->m; Frames f = curve_frames(m, p, false, NULL); Bars own = {0}; Reals rs = {0}; Floats us = {0};
    if (f.n < 2) return;
    for (size_t i = 0; i < f.n; i++) {
        PUSH(m, own, ((Bar){f.p[i].at, f.p[i].x, f.p[i].y}));
        PUSH(m, rs, r(of, (double)i / (double)(f.n - 1)));
        PUSH(m, us, !run ? (float)i * 0.02f : i ? LAST(us) + (float)dlen(dsub(f.p[i].at, f.p[i - 1].at)) : 0.f);
    }
    Skin *k = mason_part(w, part);
    k->soft = true;
    curve_bar(m, k, own.p, rs.p, f.n, seg, us, 0.f, true, false);
    k->soft = false;
    mason_one(w, part);
}
static double same_r(const void *of, double t) { (void)t; return *(const double *)of; }
static void bucket(Works *w, const RProp *s) {
    Mem *m = w->m; double d = s->size.c[0], h = s->size.c[2], r = d / 2. - 0.003, body = h * 0.80, t = within(d * 0.04, 0.006, 0.02); Hull q = {.big = r, .h = body};
    staves(w, within_n(many_of(round(TAU64 * r / 0.07)), 8, 24), 0., body, t, &q, s->age);
    head(w, hull_at(&q, 0.) - t * 0.95, body * 0.06, body * 0.06 + t, 3);
    for (int i = 0; i < 2; i++) hoop(w, body * (i ? 0.80 : 0.14), h * 0.07, most(d * 0.004, 0.0012), &q, s->age);
    if (w->level >= 2) return;
    // Its handle, swung to one side.
    double tilt = FROM(w->d, 0.2, 0.9), z = body * 0.92, rr = r * 1.02, thick = d * 0.012; D3s p = {0};
    for (int i = 0; i <= 18; i++) { double a = PI64 * i / 18., up = sin(a) * rr * 0.98; PUSH(m, p, d3(rr * cos(a), up * sin(tilt), z + up * cos(tilt))); }
    wares_cord(w, 1, p, same_r, &thick, 8, false);
    for (int x = -1; x < 2; x += 2) wares_nail(w, 1, d3(x * (rr + 0.002), 0., z), d3(x, 0., 0.), d * 0.03);
}

/// Side by side along `across`.
static void boards(Works *w, size_t n, D3 lo, D3 hi, int across, Cut c) {
    double wide_ = (hi.c[across] - lo.c[across]) / (double)n;
    for (size_t i = 0; i < n; i++) {
        D3 a = lo, b = hi;
        a.c[across] = lo.c[across] + wide_ * (double)i + (i > 0 ? 0.0015 : 0.);
        b.c[across] = lo.c[across] + wide_ * (double)(i + 1) - (i + 1 < n ? 0.0015 : 0.);
        mason_block(w, 0, a, b, &c, FLAT_);
    }
}

typedef struct { Works *w; double z, age; Cut old; } Crate;
static D3 crate_at(const void *of, D3 p) { return d3(p.c[0], p.c[1], p.c[2] + ((const Crate *)of)->z); }
static void crate_put(const Crate *q, D3 lo, D3 hi, int grain) { Cut c = cut_grain(q->old, grain); mason_block(q->w, 0, lo, hi, &c, (Map){crate_at, q}); }
static void crate_row(const Crate *q, D3 lo, D3 hi, int across, int grain, double long_) {
    size_t n = many_of(within(round(long_ / 0.14), 2., 9.)); double wide_ = (hi.c[across] - lo.c[across]) / (double)n;
    for (size_t i = 0; i < n; i++) {
        D3 a = lo, b = hi;
        a.c[across] = lo.c[across] + wide_ * (double)i + 0.0015;
        b.c[across] = lo.c[across] + wide_ * (double)(i + 1) - 0.0015;
        if (NEXT(q->w->d) >= (q->age - 0.55) * 0.3) crate_put(q, a, b, grain);
    }
}
/// The strip `f` wide at one end of what runs from -x to x, `in` short of that end.
static D2 strip(double x, double f, double in, int side) { return side < 0 ? d2(-x + in, -x + f) : d2(x - f, x - in); }
static void crate(Works *w, const RProp *s) {
    const double *v = s->size.c; double x = v[0] / 2., y = v[1] / 2., z = v[2] / 2., t = within(least(least(least(1.7976931348623157e308, v[0]), v[1]), v[2]) * 0.035, 0.006, 0.03), f = within(most(most(most(0., v[0]), v[1]), v[2]) * 0.10, 0.02, 0.14), i = t;
    Crate q = {w, z, s->age, CUT(t * 0.18, t * 0.08, 0., 0, 0.04 + 0.3 * s->age)}; q.old.grain = BOARD.grain; q.old.bulge = BOARD.bulge;
    // Its boxes of boards, then a frame on every side.
    crate_row(&q, d3(-x + i, -y + i, -z + i), d3(x - i, -y + 2. * i, z - i), 2, 0, 2. * z);
    crate_row(&q, d3(-x + i, y - 2. * i, -z + i), d3(x - i, y - i, z - i), 2, 0, 2. * z);
    crate_row(&q, d3(-x + i, -y + 2. * i, -z + i), d3(-x + 2. * i, y - 2. * i, z - i), 2, 1, 2. * z);
    crate_row(&q, d3(x - 2. * i, -y + 2. * i, -z + i), d3(x - i, y - 2. * i, z - i), 2, 1, 2. * z);
    crate_row(&q, d3(-x + 2. * i, -y + 2. * i, -z + i), d3(x - 2. * i, y - 2. * i, -z + 2. * i), 1, 0, 2. * y);
    crate_row(&q, d3(-x + 2. * i, -y + 2. * i, z - 2. * i), d3(x - 2. * i, y - 2. * i, z - i), 1, 0, 2. * y);
    if (w->level >= 2) return;
    for (int sy = -1; sy < 2; sy += 2) {
        double a = sy < 0 ? -y : y - t, b = sy < 0 ? -y + t : y;
        for (int sx = -1; sx < 2; sx += 2) { D2 p = strip(x, f, 0., sx); if (sx < 0) p.c[0] = -x; else p.c[1] = x; crate_put(&q, d3(p.c[0], a, -z), d3(p.c[1], b, z), 2); }
        for (int sz = -1; sz < 2; sz += 2) { D2 p = strip(z, f, 0., sz); crate_put(&q, d3(-x + f + 0.001, a, p.c[0]), d3(x - f - 0.001, b, p.c[1]), 0); }
        // A wide one has a board up its middle.
        if (x > 0.24) crate_put(&q, d3(-f * 0.42, a + t * 0.1, -z + f + 0.001), d3(f * 0.42, b - t * 0.1, z - f - 0.001), 2);
    }
    for (int sx = -1; sx < 2; sx += 2) {
        double a = sx < 0 ? -x : x - t, b = sx < 0 ? -x + t : x;
        for (int sy = -1; sy < 2; sy += 2) { double p = sy < 0 ? -y + t + 0.001 : y - f, r = sy < 0 ? -y + f : y - t - 0.001; crate_put(&q, d3(a, p, -z), d3(b, r, z), 2); }
        for (int sz = -1; sz < 2; sz += 2) { D2 p = strip(z, f, 0., sz); crate_put(&q, d3(a, -y + f + 0.001, p.c[0]), d3(b, y - f - 0.001, p.c[1]), 1); }
    }
    for (int sz = -1; sz < 2; sz += 2) {
        double a = sz < 0 ? -z : z - t, b = sz < 0 ? -z + t : z;
        for (int sx = -1; sx < 2; sx += 2) { double p = sx < 0 ? -x + t + 0.001 : x - f, r = sx < 0 ? -x + f : x - t - 0.001; crate_put(&q, d3(p, -y + t + 0.001, a), d3(r, y - t - 0.001, b), 1); }
    }
    static const double D[4][2] = {{0.3, 0.3}, {0.7, 0.3}, {0.3, 0.7}, {0.7, 0.7}};
    for (int k = 0; k < 32; k++) { double sy = k & 16 ? 1. : -1., sx = k & 8 ? 1. : -1., sz = k & 4 ? 1. : -1.; const double *e = D[k & 3]; wares_nail(w, 1, d3(sx * (x - f * e[0]), sy * y, sz * (z - f * e[1]) + z), d3(0., sy, 0.), most(t * 0.22, 0.0022)); }
}

/// The arc a chest's lid follows.
typedef struct { double y, body, rise, a, turn, l, inner, t; } Lid;
static D2 lid_arc(const Lid *q, double a, double r) { double y = q->y; return d2(-(y - (1. - r) * y) * cos(a), q->body + (q->rise - (1. - r) * y) * sin(a)); }
static D3 lid_at(const void *of, D3 p) { const Lid *q = of; double g = 0.0012 / q->y; D2 o = lid_arc(q, q->a + g + (q->turn - 2. * g) * p.c[1] / q->l, q->inner + (1. - q->inner) * p.c[2] / q->t); return d3(p.c[0], o.c[0], o.c[1]); }
static D3 swapped(const void *of, D3 p) { (void)of; return d3(p.c[1], p.c[0], p.c[2]); }
static void chest(Works *w, const RProp *s) {
    Mem *m = w->m; double x = s->size.c[0] / 2., y = s->size.c[1] / 2., h = s->size.c[2], t = within(s->size.c[1] * 0.05, 0.008, 0.035), rise = least(y * 0.72, h * 0.4), body = h - rise, gap = 0.004; Cut old = BOARD, thin = CUT(t * 0.14, 0., 0., 0, 0.); size_t n = many_of(within(round(body / 0.13), 2., 6.)), staves_ = (size_t[]){9, 6, 4, 3}[lower_n(w->level, 3)];
    old.bevel = t * 0.14; old.rough = t * 0.05; old.knock = 0.04 + 0.2 * s->age;
    boards(w, n, d3(-x, -y, 0.), d3(x, -y + t, body - gap), 2, old);
    boards(w, n, d3(-x, y - t, 0.), d3(x, y, body - gap), 2, old);
    for (int sx = -1; sx < 2; sx += 2) boards(w, n, d3(sx < 0 ? -x + 0.003 : x - t, -y + t, 0.), d3(sx < 0 ? -x + t : x - 0.003, y - t, body - gap), 2, cut_grain(old, 1));
    boards(w, 3, d3(-x + t, -y + t, 0.01), d3(x - t, y - t, 0.01 + t), 1, old);
    // Its lid: staves over an arc, closed at its ends.
    Lid q = {.y = y, .body = body, .rise = rise, .inner = 1. - t / y, .t = t};
    for (size_t i = 0; i < staves_; i++) {
        double b = PI64 * (double)(i + 1) / (double)staves_;
        q.a = PI64 * (double)i / (double)staves_;
        q.turn = b - q.a;
        q.l = (y + rise) / 2. * (b - q.a);
        mason_block(w, 0, d3(-x, 0., 0.), d3(x, q.l, t), &thin, (Map){lid_at, &q});
    }
    for (int sx = -1; sx < 2; sx += 2) {
        D2s v = {0};
        for (int i = 0; i <= 16; i++) PUSH(m, v, lid_arc(&q, PI64 * i / 16., q.inner * 0.999));
        mason_slab(w, 0, &v, 1, sx < 0 ? -x + 0.004 : x - t, sx < 0 ? -x + t : x - 0.004, (Map){swapped, NULL});
    }
    // Iron: straps over it all, corners, a lock.
    double e = most(t * 0.12, 0.0015), wide_ = within(x * 0.09, 0.012, 0.06); Cut iron = CUT(e * 0.4, 0., 0., 2, 0.);
    const double CX[4] = {-x + wide_ * 0.5 + 0.001, -x * 0.42, x * 0.42, x - wide_ * 0.5 - 0.001}; static const double Z[3] = {0.12, 0.5, 0.86};
    for (int c = 0; c < 4; c++) {
        double cx = CX[c]; Sections at = {0}; Reals us = {0}; size_t k = (size_t[]){16, 8, 6, 4}[lower_n(w->level, 3)];
        mason_block(w, 1, d3(cx - wide_ / 2., -y - e, 0.004), d3(cx + wide_ / 2., -y, body - gap), &iron, FLAT_);
        mason_block(w, 1, d3(cx - wide_ / 2., y, 0.004), d3(cx + wide_ / 2., y + e, body - gap), &iron, FLAT_);
        for (size_t i = 0; i <= k; i++) {
            Section o; const double P[4][2] = {{-1., -e * 0.5}, {1., -e * 0.5}, {1., e}, {-1., e}};
            for (int j = 0; j < 4; j++) { D2 p = lid_arc(&q, PI64 * (double)i / (double)k, 1. + P[j][1] / y); o.p[j] = d3(cx + P[j][0] * wide_ / 2., p.c[0], p.c[1]); }
            PUSH(m, at, o);
            PUSH(m, us, (y + rise) / 2. * PI64 * (double)i / (double)k);
        }
        mason_strap(w, 1, at, us);
        for (int i = 0; i < 3; i++) for (int sy = -1; sy < 2; sy += 2) wares_nail(w, 1, d3(cx, sy * (y + e), body * Z[i]), d3(0., sy, 0.), wide_ * 0.17);
    }
    double lw = x * 0.13, lh = body * 0.17;
    iron = CUT(e, 0., 0., 0, 0.);
    mason_block(w, 1, d3(-lw, -y - e * 2.2, body - lh * 2.), d3(lw, -y, body - gap), &iron, FLAT_);
    mason_block(w, 1, d3(-lw * 0.45, -y - e * 5., body - lh * 1.25), d3(lw * 0.45, -y - e * 1.2, body + rise * 0.16), &iron, FLAT_);
    for (int i = 0; i < 4; i++) wares_nail(w, 1, d3((i & 1 ? 1. : -1.) * lw * 0.75, -y - e * 2.2, body - gap - lh + (i & 2 ? 1. : -1.) * lh * 0.72), d3(0., -1., 0.), lw * 0.10);
}

typedef struct { double x, r; } Leafed;
static D3 leafed_at(const void *of, D3 p) { const Leafed *b = of; double q = (p.c[2] - b->r) / b->r; return d3(p.c[0] + (p.c[0] > b->x * 0.5 ? -(1. - q * q) * b->r * 0.22 : -sqrt(most(1. - q * q, 0.)) * b->r * 0.30), p.c[1], p.c[2]); }
/// Lying on its back cover, its spine along x = 0.
static void book(Works *w, const RProp *s) {
    Mem *m = w->m; double x = s->size.c[0], y = s->size.c[1], h = s->size.c[2], t = within(h * 0.10, 0.0015, 0.006), lip = within(x * 0.025, 0.002, 0.006), r = h / 2.; Cut c = CUT(t * 0.35, t * 0.08, 0., 1, 0.25 * s->age); size_t seg = (size_t[]){10, 6, 4, 3}[lower_n(w->level, 3)], layers = (size_t[]){7, 3, 1, 1}[lower_n(w->level, 3)];
    mason_block(w, 0, d3(r * 0.42, 0., 0.), d3(x, y, t), &c, FLAT_);
    mason_block(w, 0, d3(r * 0.42, 0., h - t), d3(x, y, h), &c, FLAT_);
    // The spine: a round back with bands across it.
    D2s ys = D2S(d2(0., -t * 0.3), d2(t * 0.5, 0.)); V3Rows rings = {0}; Floats us = {0}, vs = {0}; double around = PI64 * r * 2.;
    if (w->level < 2) for (int i = 0; i < 5; i++) { double at = y * (0.14 + 0.72 * i / 4.), e = most(y * 0.012, 0.0015); PUSH(m, ys, d2(at - e * 1.6, 0.)); PUSH(m, ys, d2(at - e, t * 0.55)); PUSH(m, ys, d2(at + e, t * 0.55)); PUSH(m, ys, d2(at + e * 1.6, 0.)); }
    PUSH(m, ys, d2(y - t * 0.5, 0.)); PUSH(m, ys, d2(y, -t * 0.3));
    for (size_t j = 0; j < ys.n; j++) {
        size_t all = 2 * (seg + 1); V3s v = v3s_of(m, all); double yy = ys.p[j].c[0], out = ys.p[j].c[1];
        for (size_t i = 0; i <= seg; i++) {
            double a = -HALF_PI + PI64 * (double)i / (double)seg;
            v.p[all - 1 - i] = small(d3(r * 0.46 - (r * 0.46 + out) * cos(a), yy, r + (r + out * 0.3 * cos(a)) * sin(a)));
            v.p[i] = small(d3(r * 0.46 - (r * 0.46 - t) * cos(a), yy, r + (r - t) * sin(a)));
        }
        PUSH(m, rings, v);
        PUSH(m, us, (float)yy);
    }
    size_t round_ = AT(rings, 0).n; Skin *k = mason_part(w, 0);
    for (size_t j = 0; j <= round_; j++) PUSH(m, vs, (float)(around * (double)j / (double)round_));
    k->soft = true;
    skin_rings(m, k, rings.p, rings.n, us, vs, false);
    k->soft = false;
    for (int e = 0; e < 2; e++) { V3s v = e ? LAST(rings) : rings.p[0]; D2s flat = {0}; for (size_t i = 0; i < v.n; i++) PUSH(m, flat, d2((double)v.p[i].c[0], (double)v.p[i].c[2])); skin_cap(m, k, v, flat, e); }
    mason_one(w, 0);
    // Its leaves: hollow at the front as the back is round, thinner layers toward where it was opened.
    c = CUT(0.0003, 0., 0., 1, 0.);
    for (size_t i = 0; i < layers; i++) {
        double a = t + (h - 2. * t) * (double)i / (double)layers, b = t + (h - 2. * t) * (double)(i + 1) / (double)layers, j = FROM(w->d, -0.0009, 0.0009) * (1. + 2. * s->age);
        mason_block(w, 1, d3(r * 0.42, lip + j, a), d3(x - lip + j, y - lip + j, b), &c, MAP(leafed_at, (Leafed){x, r}));
    }
}

static D2s round_of(Mem *m, D2s v, size_t each) {
    D3s p = {0}; D2s o = {0};
    for (size_t i = 0; i < v.n; i++) PUSH(m, p, d3(v.p[i].c[0], v.p[i].c[1], 0.));
    p = curve_spline(m, p, false, each);
    for (size_t i = 0; i < p.n; i++) PUSH(m, o, d2(most(p.p[i].c[0], 0.), p.p[i].c[1]));
    return o;
}
/// Neighbours that are one but for a millionth.
static D2s joined(D2s l) { size_t n = 0; for (size_t i = 0; i < l.n; i++) if (!n || !(fabs(l.p[i].c[0] - l.p[n - 1].c[0]) + fabs(l.p[i].c[1] - l.p[n - 1].c[1]) < 1e-6)) l.p[n++] = l.p[i]; l.n = n; return l; }
static double handle_r(const void *of, double t) { return *(const double *)of * (1. + 0.35 * raised(2. * t - 1., 4)); }
static void handle(Works *w, D3s p, double r) { wares_cord(w, 0, curve_spline(w->m, p, false, 6), handle_r, &r, w->level == 0 ? 10 : 5, false); }

static void bottle(Works *w, const RProp *s) {
    Mem *m = w->m; double r = s->size.c[0] / 2., h = s->size.c[2], lip = 0.36, v = FROM(w->d, 0.94, 1.06); D2s pts; bool jug = IS(s->kind, "jug");
    // Outside, from the middle of its foot to its lip, as shares of its width and height.
    if (IS(s->kind, "potion")) pts = D2S(d2(0.45, 0.0), d2(0.62, 0.02), d2(0.92, 0.16), d2(1., 0.33), d2(0.86, 0.52), d2(0.52, 0.65), d2(0.30 * v, 0.72), d2(0.27, 0.86), d2(0.28, 0.93));
    else if (IS(s->kind, "flask")) pts = D2S(d2(0.86, 0.0), d2(0.98, 0.02), d2(0.98, 0.06), d2(0.66, 0.36), d2(0.38, 0.60), d2(0.27 * v, 0.70), d2(0.25, 0.85), d2(0.26, 0.94));
    else if (jug) pts = D2S(d2(0.72, 0.0), d2(0.80, 0.015), d2(0.97, 0.18), d2(1., 0.40), d2(0.93, 0.56), d2(0.62, 0.72), d2(0.34 * v, 0.79), d2(0.27, 0.86), d2(0.27, 0.94));
    else { pts = D2S(d2(0.90, 0.0), d2(0.99, 0.02), d2(1., 0.10), d2(1., 0.40), d2(0.99 * v, 0.56), d2(0.84, 0.66), d2(0.52, 0.735), d2(0.37, 0.79), d2(0.335, 0.90), d2(0.33, 0.955)); lip = 0.42; }
    D2 top = LAST(pts); double t = within(r * 0.07, 0.0012, 0.006), dent = h * 0.03, foot = pts.p[0].c[0] * r; D2s out = round_of(m, pts, w->level == 0 ? 5 : 3), in = round_of(m, pts, 3), prof = D2S(d2(0., dent), d2(foot * 0.55, dent * 0.7), d2(foot * 0.92, 0.));
    for (size_t i = 0; i < out.n; i++) PUSH(m, prof, d2(out.p[i].c[0] * r, out.p[i].c[1] * h));
    // The lip.
    PUSH(m, prof, d2(lip * r, top.c[1] * h + h * 0.004)); PUSH(m, prof, d2(lip * r * 1.03, top.c[1] * h + h * 0.018)); PUSH(m, prof, d2(lip * r, h - h * 0.006)); PUSH(m, prof, d2(lip * r * 0.9, h));
    // And inside, down again, over the dent in its foot.
    PUSH(m, prof, d2(most(top.c[0] * r - t, r * 0.12), h - h * 0.004));
    for (size_t i = in.n; i-- > 0;) PUSH(m, prof, d2(most(in.p[i].c[0] * r - t, r * 0.12), most(in.p[i].c[1] * h, t * 1.6)));
    PUSH(m, prof, d2(foot * 0.5, dent + t)); PUSH(m, prof, d2(0., dent + t));
    mason_turned(w, 0, joined(prof), 56, (Swell){0}, FLAT_);
    if (jug && w->level < 2) handle(w, D3S(d3(0.28 * r, 0., 0.88 * h), d3(0.62 * r, 0., 0.93 * h), d3(0.95 * r, 0., 0.80 * h), d3(0.90 * r, 0., 0.60 * h)), r * 0.085);
    // Its cork.
    double c = most(top.c[0] * r - t, r * 0.12) * 0.98;
    mason_turned(w, 1, D2S(d2(0., h * 0.90), d2(c * 0.94, h * 0.90), d2(c, h), d2(c * 1.05, h * 1.02), d2(c * 1.04, h * 1.035), d2(c * 0.96, h * 1.04), d2(0., h * 1.04)), 24, (Swell){0}, FLAT_);
}

typedef struct { uint32_t seed; double by; } Thrown;
/// Never quite round: a hand threw it.
static double thrown(const void *of, double a, size_t i) { const Thrown *q = of; return 1. + q->by * (double)noise_smooth(v3((float)(cos(a) * 0.9), (float)(sin(a) * 0.9), (float)i * 0.05f), q->seed, (Wrap){0}); }
static void pot(Works *w, const RProp *s) {
    Mem *m = w->m; double r = s->size.c[0] / 2., h = s->size.c[2], v = FROM(w->d, 0.93, 1.07), t = within(r * 0.06, 0.002, 0.02); D2s pts; bool amphora = IS(s->kind, "amphora"), urn = IS(s->kind, "urn");
    if (amphora) pts = D2S(d2(0.20, 0.0), d2(0.24, 0.02), d2(0.22, 0.05), d2(0.55, 0.22), d2(0.96, 0.46), d2(1., 0.56), d2(0.84, 0.68), d2(0.40 * v, 0.76), d2(0.33, 0.86), d2(0.42, 0.97));
    else if (IS(s->kind, "bowl")) pts = D2S(d2(0.40, 0.0), d2(0.43, 0.03), d2(0.40, 0.10), d2(0.68, 0.30), d2(0.90 * v, 0.62), d2(0.99, 0.95));
    else if (IS(s->kind, "vase")) pts = D2S(d2(0.42, 0.0), d2(0.46, 0.02), d2(0.60, 0.14), d2(0.96, 0.44), d2(1., 0.56), d2(0.80, 0.74), d2(0.42 * v, 0.86), d2(0.44, 0.92), d2(0.62, 0.98));
    else if (urn) pts = D2S(d2(0.52, 0.0), d2(0.55, 0.03), d2(0.36, 0.08), d2(0.30, 0.13), d2(0.62, 0.26), d2(0.95, 0.52), d2(1., 0.66), d2(0.80, 0.80), d2(0.60 * v, 0.85), d2(0.66, 0.96));
    else pts = D2S(d2(0.58, 0.0), d2(0.62, 0.02), d2(0.80, 0.16), d2(1., 0.46), d2(0.97, 0.62), d2(0.74, 0.80), d2(0.60 * v, 0.87), d2(0.62, 0.96));
    double foot = pts.p[0].c[0]; D2s own = round_of(m, pts, w->level == 0 ? 5 : 3), prof = D2S(d2(0., t * 0.4), d2(foot * r * 0.85, t * 0.4), d2(foot * r * 0.9, 0.));
    for (size_t i = 0; i < own.n; i++) { own.p[i] = d2(own.p[i].c[0] * r, own.p[i].c[1] * h); PUSH(m, prof, own.p[i]); }
    D2 top = LAST(own);
    // A rolled lip.
    for (int i = 0; i <= 5; i++) { double a = -HALF_PI * 0.4 + (PI64 * 0.95) * i / 5.; PUSH(m, prof, d2(top.c[0] + t * 0.45 * cos(a), h - t * 0.7 + t * 0.7 * sin(a))); }
    for (size_t i = own.n; i-- > 0;) PUSH(m, prof, d2(most(own.p[i].c[0] - t, 0.), most(own.p[i].c[1], t * 1.4)));
    PUSH(m, prof, d2(0., t * 1.4));
    Thrown q = {(uint32_t)s->seed, 0.006 + 0.014 * s->age};
    mason_turned(w, 0, joined(prof), 64, (Swell){thrown, &q}, FLAT_);
    if ((amphora || urn) && w->level < 2) for (int x = -1; x < 2; x += 2)
        handle(w, amphora ? D3S(d3(x * 0.34 * r, 0., 0.88 * h), d3(x * 0.62 * r, 0., 0.91 * h), d3(x * 0.88 * r, 0., 0.80 * h), d3(x * 0.84 * r, 0., 0.66 * h)) : D3S(d3(x * 0.94 * r, 0., 0.70 * h), d3(x * 1.22 * r, 0., 0.74 * h), d3(x * 1.24 * r, 0., 0.56 * h), d3(x * 0.94 * r, 0., 0.50 * h)), r * 0.075);
}

typedef struct { double x, z, bow; } Rung;
static D3 rung_at(const void *of, D3 p) { const Rung *q = of; return d3(p.c[2], p.c[0], q->z + p.c[1] + q->bow * (1. - square(2. * p.c[2] / q->x))); }
static void ladder(Works *w, const RProp *s) {
    Mem *m = w->m; double x = s->size.c[0], y = s->size.c[1], h = s->size.c[2], t = within(x * 0.11, 0.02, 0.07), r = least(y * 0.24, t * 0.5); size_t n = many_of(most(round(h / 0.28), 2.)); Cut old = BOARD;
    old.bevel = t * 0.18; old.rough = t * 0.05; old.knock = 0.05 + 0.2 * s->age; old.grain = 2;
    mason_block(w, 0, d3(-x / 2., -y / 2., 0.), d3(-x / 2. + t, y / 2., h), &old, FLAT_);
    mason_block(w, 0, d3(x / 2. - t, -y / 2., 0.), d3(x / 2., y / 2., h), &old, FLAT_);
    for (size_t i = 0; i < n; i++) {
        if (NEXT(w->d) < (s->age - 0.5) * 0.4) continue;
        Rung q = {.x = x, .z = h * ((double)i + 0.6) / (double)n};
        q.bow = FROM(w->d, -0.006, 0.006);
        // Turned rungs, thicker in their middle, through both rails.
        mason_turned(w, 0, D2S(d2(0., -x / 2. - 0.012), d2(r * 0.8, -x / 2. - 0.012), d2(r * 0.85, -x / 2. + t), d2(r, 0.), d2(r * 0.85, x / 2. - t), d2(r * 0.8, x / 2. + 0.012), d2(0., x / 2. + 0.012)), 12, (Swell){0}, (Map){rung_at, &q});
    }
}

static double fluted(const void *of, double a, size_t i) { (void)of; return i >= 1 && i <= 4 ? 1. - 0.10 * pow(0.5 + 0.5 * cos(a * 12.), 0.6) : 1.; }
static D3 across_at(const void *of, D3 p) { return d3(p.c[2], p.c[0], *(const double *)of + p.c[1]); }
/// The lantern: at each corner a bar, between them a pane that sits in the bars and does not cross them.
typedef struct { double r0, r1, lo, hi, a, b; D3 p; double e[2], mid; } Lantern;
static D3 lantern_out(const Lantern *q, double a, double z, double off) { double r = q->r0 + (q->r1 - q->r0) * (z - q->lo) / (q->hi - q->lo) + off; return d3(r * cos(a), r * sin(a), z); }
static D3 lantern_bar(const void *of, D3 p) { const Lantern *l = of; D3 q = lantern_out(l, l->a, l->lo + p.c[2], 0.); double sn = sin(l->a), cs = cos(l->a); return d3(q.c[0] + cs * p.c[0] - sn * p.c[1], q.c[1] + sn * p.c[0] + cs * p.c[1], q.c[2]); }
static D3 lantern_pane(const void *of, D3 v) { const Lantern *l = of; double u = 0.03 + 0.94 * v.c[0], z = l->lo + (l->hi - l->lo) * v.c[2]; D3 p = lantern_out(l, l->a, z, -0.004), q = lantern_out(l, l->b, z, -0.004); return d3(p.c[0] + (q.c[0] - p.c[0]) * u, p.c[1] + (q.c[1] - p.c[1]) * u, z); }
static D3 lantern_bow(const void *of, D3 v) { const Lantern *l = of; return d3(l->p.c[0] + l->e[0] * v.c[0] - l->e[1] * v.c[1], l->p.c[1] + l->e[1] * v.c[0] + l->e[0] * v.c[1], l->mid + v.c[2]); }
/// A lamp on a post, as streets have: cast iron, fluted, a lantern of six panes that widens upward, and in it a small flame over its burner.
static void lamp(Works *w, const RProp *s) {
    Mem *m = w->m; double d = s->size.c[0], h = s->size.c[2], k = d / 0.46, high = 0.86 * k, z0 = h - high; const Swell NO = {0};
    // The foot, stepped; the shaft with flutes in it, thinner to its top; rings where one casting ends in the next.
    mason_turned(w, 0, D2S(d2(0., 0.), d2(d * 0.44, 0.), d2(d * 0.44, 0.09 * k), d2(d * 0.40, 0.11 * k), d2(d * 0.36, 0.12 * k), d2(d * 0.35, 0.15 * k), d2(d * 0.27, 0.21 * k), d2(d * 0.245, 0.26 * k), d2(d * 0.24, 0.62 * k), d2(d * 0.27, 0.64 * k), d2(d * 0.27, 0.68 * k), d2(d * 0.19, 0.74 * k), d2(d * 0.155, 0.80 * k)), 48, NO, FLAT_);
    mason_turned(w, 0, D2S(d2(d * 0.155, 0.79 * k), d2(d * 0.150, 0.81 * k), d2(d * 0.128, z0 * 0.45), d2(d * 0.108, z0 * 0.80), d2(d * 0.100, z0 - 0.13 * k), d2(d * 0.105, z0 - 0.12 * k)), 96, (Swell){fluted, NULL}, FLAT_);
    mason_turned(w, 0, D2S(d2(d * 0.10, z0 - 0.13 * k), d2(d * 0.14, z0 - 0.115 * k), d2(d * 0.14, z0 - 0.09 * k), d2(d * 0.09, z0 - 0.07 * k), d2(d * 0.085, z0 - 0.04 * k), d2(d * 0.16, z0 - 0.01 * k), d2(d * 0.24, z0 + 0.005 * k), d2(d * 0.25, z0 + 0.025 * k), d2(0., z0 + 0.03 * k)), 32, NO, FLAT_);
    // The bar a ladder leans on.
    double zb = z0 - 0.28 * k;
    mason_turned(w, 0, D2S(d2(0., -0.34 * k), d2(0.020 * k, -0.335 * k), d2(0.022 * k, -0.31 * k), d2(0.011 * k, -0.29 * k), d2(0.011 * k, 0.29 * k), d2(0.022 * k, 0.31 * k), d2(0.020 * k, 0.335 * k), d2(0., 0.34 * k)), 12, NO, (Map){across_at, &zb});
    double lo = z0 + 0.03 * k, hi = z0 + 0.50 * k, r1 = d * 0.43; Cut bar = CUT(0.002, 0., 0., 0, 0.);
    for (int i = 0; i < 6; i++) {
        Lantern l = {.r0 = d * 0.24, .r1 = r1, .lo = lo, .hi = hi, .a = TAU64 * i / 6., .b = TAU64 * (i + 1) / 6.};
        mason_block(w, 0, d3(-0.009 * k, -0.009 * k, -0.012 * k), d3(0.009 * k, 0.009 * k, hi - lo + 0.012 * k), &bar, (Map){lantern_bar, &l});
        mason_pane(w, 1, d2(0., 0.), d2(1., 1.), 0., (Map){lantern_pane, &l});
        // A bow of iron half way up, as the panes are two.
        if (w->level >= 2) continue;
        l.mid = lo + (hi - lo) * 0.66;
        l.p = lantern_out(&l, l.a, l.mid, 0.);
        D3 q = lantern_out(&l, l.b, l.mid, 0.); double far = hypot(q.c[0] - l.p.c[0], q.c[1] - l.p.c[1]);
        for (int c = 0; c < 2; c++) l.e[c] = (q.c[c] - l.p.c[c]) / far;
        mason_block(w, 0, d3(0., -0.005 * k, -0.005 * k), d3(far, 0.005 * k, 0.005 * k), &bar, (Map){lantern_bow, &l});
    }
    // Its roof, six sides as the lantern has, with a vent on it and a knob.
    mason_turned(w, 0, D2S(d2(0., hi - 0.004 * k), d2(r1 * 1.10, hi - 0.004 * k), d2(r1 * 1.16, hi + 0.012 * k), d2(r1 * 1.10, hi + 0.030 * k), d2(r1 * 0.80, hi + 0.10 * k), d2(r1 * 0.42, hi + 0.175 * k), d2(r1 * 0.40, hi + 0.19 * k)), 6, NO, FLAT_);
    mason_turned(w, 0, D2S(d2(r1 * 0.36, hi + 0.17 * k), d2(r1 * 0.36, hi + 0.225 * k), d2(r1 * 0.46, hi + 0.235 * k), d2(r1 * 0.40, hi + 0.265 * k), d2(r1 * 0.12, hi + 0.29 * k), d2(r1 * 0.08, hi + 0.30 * k), d2(r1 * 0.13, hi + 0.32 * k), d2(r1 * 0.08, hi + 0.335 * k), d2(0., high - 0.50 * k + hi)), 24, NO, FLAT_);
    // The burner, and over it the mantle: narrow at its foot, round, open at the top. It is the only thing that glows.
    mason_turned(w, 0, D2S(d2(0.014 * k, lo - 0.002), d2(0.012 * k, lo + 0.09 * k), d2(0.026 * k, lo + 0.10 * k), d2(0.026 * k, lo + 0.115 * k), d2(0., lo + 0.118 * k)), 16, NO, FLAT_);
    mason_turned(w, 2, D2S(d2(0., lo + 0.121 * k), d2(0.016 * k, lo + 0.122 * k), d2(0.028 * k, lo + 0.145 * k), d2(0.030 * k, lo + 0.17 * k), d2(0.022 * k, lo + 0.215 * k), d2(0.010 * k, lo + 0.245 * k), d2(0., lo + 0.25 * k)), 20, NO, FLAT_);
}

static const struct { const char *what; size_t parts; void (*make)(Works *w, const RProp *s); } ALL[] = {{"barrel", 2, barrel}, {"bucket", 2, bucket}, {"crate", 2, crate}, {"chest", 2, chest}, {"book", 2, book}, {"bottle", 2, bottle}, {"pot", 1, pot}, {"sack", 2, yard_sack}, {"cart", 2, yard_cart}, {"tent", 3, tent_pitch}, {"lamp", 3, lamp}, {"sign", 3, sign_hang}, {"signpost", 2, sign_post}, {"ladder", 1, ladder}};
static size_t which(Text what) { for (size_t i = 0; i < COUNT(ALL); i++) if (IS(what, ALL[i].what)) return i; return COUNT(ALL); }
size_t wares_parts(Text what) { size_t i = which(what); return i < COUNT(ALL) ? ALL[i].parts : 2; }
Mesh wares_mesh(Mem *m, const RProp *s, uint8_t part, uint8_t level) {
    Works w = mason_new(m, s->seed, 0x920B, level, wares_parts(s->what)); size_t i = which(s->what);
    if (i < COUNT(ALL)) ALL[i].make(&w, s);
    else ladder(&w, s);
    return mason_lent(&w, part);
}

// A roof of any style: rows of slates, tiles or shingles that go on over every cell, cut to a slope, its eaves, its ends, a hip or a valley.
//
// A piece stands at the corner of its cell and rises along +y. The boards lie so far over the walls' top at their inner face (`slope_lift`) that they
// clear the outer edge; what is open between is shut by the eaves' and the ends' own pieces, so a wall is as high under a roof as anywhere.
#include "kit/in.h"
#include "world/props.h"

typedef struct { double g, cos_, sin_, lift, end, side; size_t rows, across; } Lie;        // g: how much it rises a metre; end, side: how far out it goes
static Lie lie_of(const Bench *b, const Slope *s) {
    Lie o = {.g = b->rise / b->c, .lift = slope_lift(b)}; double l = hypot(1., o.g), row = s->kind == 1 ? 0.33 : s->kind == 2 ? 0.20 : 0.235, wide = s->kind == 1 ? 0.25 : s->kind == 2 ? 0.20 : 0.30;
    o.cos_ = 1. / l; o.sin_ = o.g / l;
    o.rows = upper_n(many_of(round(b->c * l / row / 2.)), 1) * 2; o.across = upper_n(many_of(round(b->c / wide)), 2);
    double by = b->c / (double)o.rows;
    o.end = -by * ceil((b->t + s->over) / by - 0.25); o.side = -slope_side(b);
    return o;
}
double slope_lift(const Bench *b) { return b->t * b->rise / b->c + 0.075; }

double slope_side(const Bench *b) { return b->t + 0.21; }

/// On the slope: x across, y up it from the wall's inner face, z off it. `tilt`: how much higher what lies there is at its lower end.
typedef struct { const Lie *l; double from, long_, tilt; } On;
static D3 on(const void *of, D3 p) { const On *o = of; double n = p.c[2] + (o->long_ > 0. ? o->tilt * (1. - (p.c[1] - o->from) / o->long_) : 0.); return d3(p.c[0], p.c[1] * o->l->cos_ - n * o->l->sin_, o->l->lift + p.c[1] * o->l->sin_ + n * o->l->cos_); }

/// One tile: `k` its row, `j` its place in it; what it is like depends on both alone, counted round a cell.
static void tile(Bench *b, const Slope *s, const Lie *l, long k, long j) {
    Works *w = &b->w; long rows = (long)l->rows, many = (long)l->across; double wide = b->c / (double)many, row = b->c / (double)rows / l->cos_, half = s->kind != 1 && k & 1 ? 0.5 : 0.; long at = ((j % many) + many) % many;
    // The other way round it is the same: a hip has half its slope mirrored.
    long back = half > 0. ? (many - at) % many : many - 1 - at, r = ((k % rows) + rows) % rows;
    // Whatever lies across a cell's rim, or ends there, is the same in all of them. What is amid it is the piece's own, or one sees the cells; but two eaves meet amid theirs.
    bool rim = (b->is >= P_EAVE && b->is <= P_EAVE_RIGHT) || !at || !back || !r || r == rows - 1; if (rim && back < at) at = back;
    snap_seed(b, 0x10000 + (uint64_t)r * 512 + (uint64_t)at, rim ? SHARED : ITS_OWN);
    double off = FROM(w->d, 0., s->kind == 2 ? 0.006 : 0.004), down = s->kind == 1 ? 0. : FROM(w->d, -0.012, 0.012), x0 = wide * ((double)j - half), y0 = row * (double)k + down, long_ = row * 1.12 - down; On o = {l, y0, long_, s->kind == 1 ? 0.030 : s->kind == 2 ? 0.026 : 0.017};
    if (s->kind != 1) {
        double t = s->kind == 2 ? 0.013 : 0.009;
        snap_block(b, s->tile, d3(x0 + 0.002, y0, off), d3(x0 + wide - 0.002, y0 + long_, off + t), (Hew){.bare = Z0 | Y1, .along = 1}, MAP(on, o));
        return;
    }
    // A round one over each joint, and the hollow of the next between: one skin, its lower rim shut.
    enum { N = 8 };
    Mem *m = w->m; Skin *q = mason_part(w, s->tile); size_t from = q->tris.n; uint32_t id[3][N + 1]; double high = 0.062; float su = (float)(NEXT(w->cut) * 7.), sv = (float)(NEXT(w->cut) * 7.);
    for (int i = 0; i <= N; i++) {
        double u = (double)i / (double)N, z = high * (0.5 - 0.5 * cos(TAU64 * u)); z = high * pow(z / high, 0.72);
        for (int e = 0; e < 3; e++) id[e][i] = skin_point(m, q, small(on(&o, d3(x0 + wide * u, e == 2 ? y0 + long_ : y0, z + off + (e ? 0.014 : -0.018)))));
    }
    for (int i = 0; i < N; i++) {
        float u0 = su + (float)(wide * i / (double)N), u1 = su + (float)(wide * (i + 1) / (double)N);
        skin_quad(m, q, (uint32_t[]){id[0][i], id[0][i + 1], id[1][i + 1], id[1][i]}, (V2[]){uv2(u0, sv - 0.02f), uv2(u1, sv - 0.02f), uv2(u1, sv), uv2(u0, sv)});
        for (size_t t = q->tris.n - 2; t < q->tris.n; t++) q->wear.p[t] = 1.f;
        skin_quad(m, q, (uint32_t[]){id[1][i], id[1][i + 1], id[2][i + 1], id[2][i]}, (V2[]){uv2(u0, sv), uv2(u1, sv), uv2(u1, sv + (float)long_), uv2(u0, sv + (float)long_)});
    }
    mason_settle(w, s->tile, from, d3(x0, y0, 0.), MAP(on, o));
    if (y0 * l->cos_ > l->end + 0.02) return;
    // The lowest has nothing under its hollows: a board cut to them shuts those, for the birds.
    Skin *c = mason_part(w, s->wood); from = c->tris.n;
    for (int i = 0; i <= N; i++) { double u = (double)i / (double)N, z = high * pow(0.5 - 0.5 * cos(TAU64 * u), 0.72); for (int e = 0; e < 2; e++) id[e][i] = skin_point(m, c, small(on(&o, d3(x0 + wide * u, y0 + 0.004, e ? z + off + 0.0135 : -0.034)))); }
    for (int i = 0; i < N; i++) { float u0 = su + (float)(wide * i / (double)N), u1 = su + (float)(wide * (i + 1) / (double)N); skin_quad(m, c, (uint32_t[]){id[0][i], id[0][i + 1], id[1][i + 1], id[1][i]}, (V2[]){uv2(u0, sv), uv2(u1, sv), uv2(u1, sv + 0.06f), uv2(u0, sv + 0.06f)}); }
    mason_settle(w, s->wood, from, d3(x0, y0, 0.), MAP(on, o));
}
/// All that lies on, in and under the slope between those places.
static void field(Bench *b, const Slope *s, const Lie *l, double x0, double x1, double y0, double y1) {
    const Mark from = snap_mark(b); double wide = b->c / (double)l->across, row = b->c / (double)l->rows; On flat = {l, 0., 0., 0.}; Works *w = &b->w;
    long k0 = lround(floor(y0 / row + 1e-6)), k1 = lround(ceil(y1 / row - 1e-6)), j0 = lround(floor(x0 / wide + 1e-6)), j1 = lround(ceil(x1 / wide - 1e-6));
    double s0 = y0 / l->cos_, s1 = y1 / l->cos_;
    if (w->level >= 2) {
        snap_seed(b, 1, SHARED);
        snap_block(b, s->tile, d3(x0, s0, -0.03), d3(x1, s1, 0.02), (Hew){.bare = Z0 | X0 | X1 | Y1}, MAP(on, flat));
        snap_block(b, s->wood, d3(x0, s0, -0.03), d3(x1, s1, -0.02), (Hew){.bare = Z1 | X0 | X1 | Y0 | Y1}, MAP(on, flat));
        snap_between(b, &from, 0, x0, x1); snap_between(b, &from, 1, y0, y1);
        return;
    }
    // Rows below reach up under these.
    for (long k = k0 - 1; k < k1 + (s->kind == 1); k++) {
        if (w->level == 1) {
            On o = {l, row / l->cos_ * (double)k, row / l->cos_ * 1.05, 0.03};
            snap_seed(b, 0x20000 + (uint64_t)(((k % (long)l->rows) + (long)l->rows) % (long)l->rows), SHARED);
            snap_block(b, s->tile, d3(x0 - 0.01, o.from, s->kind == 1 ? 0.03 : 0.), d3(x1 + 0.01, o.from + o.long_, s->kind == 1 ? 0.045 : 0.012), (Hew){.bare = Z0 | Y1 | X0 | X1}, MAP(on, o));
            continue;
        }
        for (long j = j0; j < j1 + 1; j++) tile(b, s, l, k, j);
    }
    // Boards, seen from below, and the rafters that carry them.
    const Mark wood = snap_mark(b); size_t n = upper_n(many_of(round(b->c / l->cos_ / 0.24)), 1); double by = b->c / l->cos_ / (double)n;
    for (long i = lround(floor(s0 / by)); (double)i * by < s1; i++) { snap_seed(b, 0x300 + (uint64_t)(((i % (long)n) + (long)n) % (long)n), SHARED); snap_block(b, s->wood, d3(x0 - 0.01, by * (double)i + 0.003, -0.028), d3(x1 + 0.01, by * (double)(i + 1) - 0.003, -0.002), (Hew){.bare = Z1 | X0 | X1, .along = 0}, MAP(on, flat)); }
    snap_seed(b, 0x2ff, SHARED);
    snap_block(b, s->wood, d3(x0 - 0.01, s0 - 0.05, -0.012), d3(x1 + 0.01, s1 + 0.05, -0.004), (Hew){.bare = X0 | X1 | Y0 | Y1, .along = 0}, MAP(on, flat));     // no light between them, and what one sees through a joint of the slates
    if (y0 < l->end + 1e-6) snap_cut(b, &wood, d3(0., -1., 0.), -(y0 + 0.032));               // they end within the board at the foot
    size_t r = upper_n(many_of(round(b->c / 0.8)), 1);
    for (long i = lround(floor(x0 / b->c * (double)r)); i < lround(ceil(x1 / b->c * (double)r)); i++) {
        double x = b->c * ((double)i + 0.5) / (double)r;
        snap_seed(b, 0x380 + (uint64_t)(((i % (long)r) + (long)r) % (long)r), SHARED);
        snap_block(b, s->wood, d3(x - 0.05, (l->end + 0.09) / l->cos_, -0.17), d3(x + 0.05, 2. * b->c / l->cos_, -0.025), (Hew){0.006, 0., 0., 1, Z1 | Y1, 1}, MAP(on, flat));
    }
    snap_between(b, &from, 0, x0, x1); snap_between(b, &from, 1, y0, y1);
}

/// What shuts the way between the wall's top and the boards, over x.
static void band(Bench *b, const Slope *s, const Lie *l, double x0, double x1) {
    Mem *m = b->w.m; double t = b->t, top = l->lift - 0.035 / l->cos_;
    snap_seed(b, 0x30, SHARED);
    snap_draw(b, s->wall, D2S(d2(-t + 0.004, -0.004), d2(-0.004, -0.004), d2(-0.004, top), d2(-t + 0.004, top - t * l->g)), x0, x1, true, FLAT_);
}
/// The same up a gable: from the line its wall ends at to the boards.
static void raked(Bench *b, const Slope *s, const Lie *l, double x0, double x1, double y0, double y1) {
    Mem *m = b->w.m; double top = l->lift - 0.035 / l->cos_; size_t n = upper_n(many_of(round((y1 - y0) / 0.75)), 1);
    for (size_t i = 0; i < n; i++) {
        double a = y0 + (y1 - y0) * (double)i / (double)n + (i ? 0.003 : 0.), e = y0 + (y1 - y0) * (double)(i + 1) / (double)n - (i + 1 < n ? 0.003 : 0.);
        snap_seed(b, 0x38 + i, SHARED);
        snap_draw(b, s->wall, D2S(d2(a, most(a, 0.) * l->g - 0.004), d2(e, most(e, 0.) * l->g - 0.004), d2(e, e * l->g + top), d2(a, a * l->g + top)), x0, x1, true, FLAT_);
    }
}
/// The board along the slope's open side, and the one along its foot.
static void barge(Bench *b, const Slope *s, const Lie *l, double x, double y0, double y1) {
    On flat = {l, 0., 0., 0.}; const Mark from = snap_mark(b);
    snap_seed(b, 0x31, SHARED);
    snap_block(b, s->wood, d3(x - 0.032, (y0 < 0. ? y0 - 0.02 : -b->c) / l->cos_, -0.20), d3(x + 0.004, 2. * b->c / l->cos_, s->kind == 1 ? 0.085 : 0.045), (Hew){0.005, 0., 0., 1, 0, 1}, MAP(on, flat));
    snap_between(b, &from, 1, y0 < 0. ? y0 - 0.3 : y0, y1);
}
static void foot(Bench *b, const Slope *s, const Lie *l, double x0, double x1) {
    On flat = {l, 0., 0., 0.}; const Mark from = snap_mark(b); Mem *m = b->w.m;
    snap_seed(b, 0x32, SHARED);
    snap_block(b, s->wood, d3(x0 - b->c * 0.25, l->end / l->cos_ + 0.018, -0.085), d3(x1 + b->c * 0.25, l->end / l->cos_ + 0.044, -0.004), (Hew){0.003, 0., 0., 1, 0, 0}, MAP(on, flat));
    if (s->kind == 1 && b->w.level < 2) {
        // A gutter: half a pipe.
        double r = 0.062, y = l->end - 0.045, z = l->lift + l->end * l->g - 0.035; D2s v = {0}; size_t n = b->w.level ? 4 : 8;
        for (size_t i = 0; i <= n; i++) { double a = PI64 * (double)i / (double)n; PUSH(m, v, d2(y - r * cos(a), z - r * sin(a))); }
        for (size_t i = n + 1; i-- > 0;) { double a = PI64 * (double)i / (double)n; PUSH(m, v, d2(y - (r - 0.006) * cos(a), z - (r - 0.006) * sin(a))); }
        snap_seed(b, 0x33, SHARED);
        snap_draw(b, s->metal, v, x0 - 0.1, x1 + 0.1, true, FLAT_);
    }
    snap_between(b, &from, 0, x0, x1);
}

static double cap_wide(const Slope *s) { return s->kind == 1 ? 0.135 : 0.115; }
static double cap_off(const Slope *s) { return s->kind == 1 ? 0.060 : 0.020; }
static const double ROOT = 0.70710678118654752;
/// Half round caps along a line, each over the foot of the next; the same number to a cell. `ends`: cut upright where the line's ends are.
/// `on_by`: how far the last goes on under what comes after it.
static void capped(Bench *b, const Slope *s, D3 a, D3 e, double wide, uint64_t id, double on_by) {
    Works *w = &b->w; Mem *m = w->m; D3 way = dsub(e, a); double far = dlen(way); D3 t = dmul(way, 1. / far), x = dway(dcross(t, d3(0., 0., 1.))), up = dcross(x, t); size_t n = upper_n(many_of(round(far / 0.38)), 1), seg = w->level ? 4 : 9;
    // Its sides go down to the slates, however steep those are.
    double fall = b->rise / b->c * (fabs(way.c[2]) > 1e-6 ? ROOT : 1.) * 1.06, over = cap_off(s);
    if (w->level >= 2) n = 1;
    for (size_t i = 0; i < n; i++) {
        double p = far * (double)i / (double)n, q = far * (double)(i + 1) / (double)n + (i + 1 < n ? 0.03 : on_by); Skin *k = mason_part(w, s->tile); size_t from = k->tris.n;
        snap_seed(b, id + i, SHARED);
        uint32_t ring[4][10]; float su = (float)(NEXT(w->cut) * 7.), sv = (float)(NEXT(w->cut) * 7.);
        for (int r = 0; r < 4; r++) for (size_t j = 0; j <= seg; j++) {
            bool foot = j == 0 || j == seg; double an = PI64 * (double)(j ? j - 1 : 0) / (double)(seg - 2), big = wide * (r < 2 ? 1.07 : 0.96) - (r == 0 || r == 3 ? 0.016 : 0.); D3 at = dadd(a, dmul(t, r < 2 ? p : q));
            if (j == seg) an = PI64;
            at = dadd(at, dadd(dmul(x, big * cos(an)), dmul(up, foot ? -big * fall - over + 0.016 : big * 0.82 * sin(an) - 0.004)));
            ring[r][j] = skin_point(m, k, small(at));
        }
        for (int r = 0; r < 3; r++) for (size_t j = 0; j < seg; j++) {
            float u0 = su + (r == 0 ? -0.02f : r == 1 ? 0.f : (float)(q - p)), u1 = su + (r == 0 ? 0.f : r == 1 ? (float)(q - p) : (float)(q - p) + 0.02f), v0 = sv + (float)(wide * PI64 * (double)j / (double)seg), v1 = sv + (float)(wide * PI64 * (double)(j + 1) / (double)seg);
            skin_quad(m, k, (uint32_t[]){ring[r][j], ring[r + 1][j], ring[r + 1][j + 1], ring[r][j + 1]}, (V2[]){uv2(u0, v0), uv2(u1, v0), uv2(u1, v1), uv2(u0, v1)});
        }
        // Right side out: x, then up, then along must turn as a screw does.
        D3 mid = dadd(a, dmul(t, (p + q) / 2.)); V3 v0_ = k->p.p[ring[1][seg / 2]], v1_ = k->p.p[ring[2][seg / 2]], v2_ = k->p.p[ring[2][seg / 2 + 1]]; V3 nn = cross(sub(v1_, v0_), sub(v2_, v0_));
        if (dot(nn, sub(v0_, small(mid))) < 0.f) for (size_t f = from; f < k->tris.n; f++) { uint32_t v = k->tris.p[f].v[1]; k->tris.p[f].v[1] = k->tris.p[f].v[2]; k->tris.p[f].v[2] = v; V2 u = k->uv.p[f * 3 + 1]; k->uv.p[f * 3 + 1] = k->uv.p[f * 3 + 2]; k->uv.p[f * 3 + 2] = u; }
        mason_one(w, s->tile);
    }
}
/// Both slopes of a corner: each up to the line between them. `out`: a hip, else a valley.
static void corner(Bench *b, const Slope *s, const Lie *l, double from, double to, bool out, bool shut) {
    for (int e = 0; e < 2; e++) {
        const Mark a = snap_mark(b);
        field(b, s, l, from, to, from, to);
        if (shut) { band(b, s, l, -b->t + 0.004, 0.); foot(b, s, l, from - 0.03, to); }
        snap_cut(b, &a, out ? d3(-ROOT, ROOT, 0.) : d3(ROOT, -ROOT, 0.), 0.);
        if (e) snap_swap(b, &a);
    }
}
static D3 round_about(const void *of, D3 p) { double c = *(const double *)of; return d3(c - p.c[0], c - p.c[1], p.c[2]); }
static void to_far_side(Bench *b, const Mark *from) { snap_move(b, from, round_about, &b->c); }

/// A quarter of a pointed round roof about the origin.
static void cone(Bench *b, const Slope *s) {
    Works *w = &b->w; Mem *m = w->m; double big = b->c + b->t + s->over * 0.8, high = b->c * 1.55 * big / b->c, low = -s->over * 0.55, slant = hypot(big, high), row = s->kind == 1 ? 0.33 : 0.235, wide = s->kind == 1 ? 0.25 : 0.30; size_t rows = upper_n(many_of(round(slant / row)), 3), seg = (size_t[]){16, 10, 6, 4}[lower_n(w->level, 3)];
    if (w->level >= 1) rows = w->level == 1 ? rows / 3 : 1;
    const Mark all = snap_mark(b);
#define CONE_(f, off, an) d3((big * (1. - (f)) + (off) * high / slant) * sin(an), (big * (1. - (f)) + (off) * high / slant) * cos(an), low + high * (f) + (off) * big / slant)
    for (size_t k = 0; k < rows; k++) {
        double f0 = (double)k / (double)rows, f1 = least(((double)k + 1.12) / (double)rows, 1.); size_t n = w->level ? seg : upper_n(many_of(round(big * (1. - f0) * HALF_PI / wide)), 1); bool odd = w->level == 0 && k % 2;
        for (size_t j = 0; j < n + odd; j++) {
            double a0 = HALF_PI * ((double)j - (odd ? 0.5 : 0.)) / (double)n, a1 = HALF_PI * ((double)j + (odd ? 0.5 : 1.)) / (double)n; Skin *q = mason_part(w, s->tile); size_t from = q->tris.n;
            snap_seed(b, 0x40000 + k * 256 + (odd && j == n ? 0 : j), SHARED);
            double off = FROM(w->d, 0., 0.005), gap = w->level ? 0. : 0.002 / most(big * (1. - f0), 0.05), t = s->kind == 1 ? 0.018 : 0.010, tilt = 0.022; size_t steps = w->level ? 1 : upper_n(many_of(round((a1 - a0) / 0.10)), 1);
            float su = (float)(NEXT(w->cut) * 7.), sv = (float)(NEXT(w->cut) * 7.);
            for (size_t i = 0; i < steps; i++) {
                double p = a0 + gap + (a1 - a0 - 2. * gap) * (double)i / (double)steps, r = a0 + gap + (a1 - a0 - 2. * gap) * (double)(i + 1) / (double)steps; uint32_t id[6]; float u0 = su + (float)(p * big * (1. - f0)), u1 = su + (float)(r * big * (1. - f0)), v1 = sv + (float)((f1 - f0) * slant);
                const D3 at[6] = {CONE_(f0, off + tilt - t, p), CONE_(f0, off + tilt - t, r), CONE_(f0, off + tilt, p), CONE_(f0, off + tilt, r), CONE_(f1, off, p), CONE_(f1, off, r)};
                for (int c = 0; c < 6; c++) id[c] = skin_point(m, q, small(at[c]));
                skin_quad(m, q, (uint32_t[]){id[0], id[2], id[3], id[1]}, (V2[]){uv2(u0, sv - 0.02f), uv2(u0, sv), uv2(u1, sv), uv2(u1, sv - 0.02f)});
                skin_quad(m, q, (uint32_t[]){id[2], id[4], id[5], id[3]}, (V2[]){uv2(u0, sv), uv2(u0, v1), uv2(u1, v1), uv2(u1, sv)});
            }
            (void)from;
            mason_one(w, s->tile);
        }
    }
    // Under it: boards, and what shuts it to the wall.
    snap_seed(b, 3, SHARED);
    Skin *q = mason_part(w, s->wood);
    for (size_t i = 0; i < seg; i++) for (int k = 0; k < 4; k++) {
        double p = HALF_PI * (double)i / (double)seg, r = HALF_PI * (double)(i + 1) / (double)seg, f0 = 0.004 + 0.24 * k, f1 = 0.004 + 0.24 * (k + 1); const D3 at[4] = {CONE_(f0, -0.004, p), CONE_(f0, -0.004, r), CONE_(f1, -0.004, r), CONE_(f1, -0.004, p)}; uint32_t id[4];
        for (int c = 0; c < 4; c++) id[c] = skin_point(m, q, small(at[c]));
        skin_quad(m, q, id, (V2[]){uv2((float)(f0 * slant), (float)(p * big)), uv2((float)(f0 * slant), (float)(r * big)), uv2((float)(f1 * slant), (float)(r * big * 0.8)), uv2((float)(f1 * slant), (float)(p * big * 0.8))});
        mason_one(w, s->wood);
    }
    const Mark ring = snap_mark(b); double arc = snap_arc(b), in = b->c, out = b->c + b->t, z_in = low + high * (1. - in / big) - 0.012, z_out = low + high * (1. - out / big) - 0.012;
    snap_seed(b, 4, SHARED);
    snap_draw(b, s->wall, D2S(d2(0.004, -0.004), d2(b->t - 0.004, -0.004), d2(b->t - 0.004, z_out), d2(0.004, z_in)), 0., arc, false, FLAT_);
    snap_round(b, &ring);
    // A knob and a spike, a quarter of each.
    const Mark tip = snap_mark(b); double top = low + high;
    snap_seed(b, 5, SHARED);
    mason_turned(w, s->metal, D2S(d2(0.13, top - 0.16), d2(0.10, top - 0.02), d2(0.045, top + 0.05), d2(0.05, top + 0.16), d2(0.10, top + 0.22), d2(0.115, top + 0.30), d2(0.09, top + 0.38), d2(0.03, top + 0.43), d2(0.022, top + 0.62), d2(0., top + 1.05)), 16, (Swell){0}, FLAT_);
    snap_cut(b, &tip, d3(-1., 0., 0.), 0.); snap_cut(b, &tip, d3(0., -1., 0.), 0.);
    snap_cut(b, &all, d3(-1., 0., 0.), 0.); snap_cut(b, &all, d3(0., -1., 0.), 0.);
}

/// Its end, at the left: `far` is up to where it goes, a cell or half of one.
static void ended(Bench *b, const Slope *s, const Lie *l, double x0, double x1, double y0, double y1) {
    bool left = x0 < 0.; double rim = y0 < 0. ? -0.004 : 0.034, wall0 = left ? -b->t - rim : b->c - rim, wall1 = left ? rim : b->c + b->t + rim;
    field(b, s, l, x0, x1, y0, y1);
    if (y0 < 0.) { band(b, s, l, wall0, wall1); foot(b, s, l, x0, x1); } else raked(b, s, l, wall0, wall1, y0, y1);
    if (left) barge(b, s, l, x0, y0, y1); else { const Mark a = snap_mark(b); barge(b, s, l, x1 + 0.028, y0, y1); (void)a; }
}
static void finial(Bench *b, const Slope *s, double x, double y, double z) {
    D3 by = d3(x, y, z); const Mark a = snap_mark(b); Mem *m = b->w.m;
    if (b->w.level >= 2) return;
    snap_seed(b, 0x35, SHARED);
    mason_turned(&b->w, s->metal, D2S(d2(0.07, -0.05), d2(0.075, 0.04), d2(0.035, 0.08), d2(0.04, 0.16), d2(0.07, 0.21), d2(0.07, 0.27), d2(0.02, 0.33), d2(0., 0.55)), 12, (Swell){0}, FLAT_);
    snap_shift(b, &a, by);
}
/// One more cap, a little larger, over the place where a ridge meets its end: it is the same from both sides.
static void collar(Bench *b, const Slope *s, D3 at, double wide) { capped(b, s, at, dadd(at, d3(0.22, 0., 0.)), wide * 1.13, 0x50400, 0.); }
/// Where hips meet: a quarter of a round head over all their ends, each its own.
static void boss(Bench *b, const Slope *s, D3 at, double wide) {
    if (b->w.level >= 2) return;
    double r = wide * 1.32; const Mark a = snap_mark(b); Mem *m = b->w.m; D2s v = {0};
    for (int i = 0; i <= 5; i++) { double t = HALF_PI * i / 5.; PUSH(m, v, d2(r * cos(t), r * 0.86 * sin(t) - 0.03)); }
    snap_seed(b, 0x50500, SHARED);
    mason_turned(&b->w, s->tile, D2S(d2(r, -r * b->rise / b->c - 0.03), v.p[0], v.p[1], v.p[2], v.p[3], v.p[4], d2(0., v.p[5].c[1])), 16, (Swell){0}, FLAT_);
    snap_cut(b, &a, d3(1., 0., 0.), 0.); snap_cut(b, &a, d3(0., 1., 0.), 0.);
    snap_shift(b, &a, at);
}
bool slope_make(Bench *b, const Slope *s) {
    if (b->rise <= 0.) return false;
    const Lie l = lie_of(b, s); double c = b->c, r = b->rise, wide = cap_wide(s), off = cap_off(s), k = l.g / hypot(l.g, 1.);
    switch (b->is) {
        case P_ROOF: field(b, s, &l, 0., c, 0., c); return true;
        case P_EAVE: field(b, s, &l, 0., c, l.end, 0.); band(b, s, &l, 0., c); foot(b, s, &l, 0., c); return true;
        case P_EAVE_IN_LEFT: case P_EAVE_IN_RIGHT: case P_EAVE_IN_BOTH:
            field(b, s, &l, 0., c, l.end, 0.); band(b, s, &l, 0., c); foot(b, s, &l, 0., c);
            if (b->is != P_EAVE_IN_RIGHT) snap_cut(b, NULL, d3(-ROOT, -ROOT, 0.), 0.);
            if (b->is != P_EAVE_IN_LEFT) snap_cut(b, NULL, d3(ROOT, -ROOT, 0.), c * ROOT);
            return true;
        case P_VERGE_LEFT: ended(b, s, &l, l.side, 0., 0., c); return true;
        case P_VERGE_RIGHT: ended(b, s, &l, c, c - l.side, 0., c); return true;
        case P_EAVE_LEFT: ended(b, s, &l, l.side, 0., l.end, 0.); return true;
        case P_EAVE_RIGHT: ended(b, s, &l, c, c - l.side, l.end, 0.); return true;
        case P_RIDGE: capped(b, s, d3(0., c, l.lift + r + off), d3(c, c, l.lift + r + off), wide, 0x50000, 0.07); return true;
        case P_RIDGE_END: capped(b, s, d3(l.side - 0.04, c, l.lift + r + off), d3(0., c, l.lift + r + off), wide, 0x50100, 0.); collar(b, s, d3(-0.11, c, l.lift + r + off), wide); finial(b, s, l.side + 0.06, c, l.lift + r + off + wide * 0.7); return true;
        case P_ROOF_PEAK: case P_VERGE_PEAK: {
            bool end = b->is == P_VERGE_PEAK; double x0 = end ? l.side : 0., x1 = end ? 0. : c;
            for (int e = 0; e < 2; e++) {
                const Mark a = snap_mark(b);
                // The other slope looks back: its left end is this one's right.
                if (!end) field(b, s, &l, 0., c, 0., c / 2.); else ended(b, s, &l, e ? c : x0, e ? c - l.side : x1, 0., c / 2.);
                if (e) to_far_side(b, &a);
            }
            capped(b, s, d3(end ? x0 - 0.04 : 0., c / 2., l.lift + r / 2. + off), d3(x1, c / 2., l.lift + r / 2. + off), wide, end ? 0x50100 : 0x50000, end ? 0. : 0.07);
            if (end) collar(b, s, d3(-0.11, c / 2., l.lift + r / 2. + off), wide);
            if (end) finial(b, s, l.side + 0.06, c / 2., l.lift + r / 2. + off + wide * 0.7);
            return true;
        }
        case P_ROOF_HIP: case P_EAVE_HIP: {
            bool eave = b->is == P_EAVE_HIP; double from = eave ? l.end : 0., to = eave ? 0. : c;
            corner(b, s, &l, from, to, true, eave);
            double lift = off + 0.012;
            capped(b, s, d3(from - (eave ? 0.04 : 0.), from - (eave ? 0.04 : 0.), l.lift + (from - (eave ? 0.04 : 0.)) * l.g + lift), d3(to, to, l.lift + to * l.g + lift), wide, eave ? 0x50200 : 0x50300, eave ? 0.05 : 0.);
            if (!eave) boss(b, s, d3(c, c, l.lift + c * l.g + lift), wide);
            (void)k;
            return true;
        }
        case P_ROOF_VALLEY: {
            corner(b, s, &l, 0., c, false, false);
            // A strip of lead down the middle.
            Skin *q = mason_part(&b->w, s->metal); double half = 0.16; Mem *m = b->w.m; uint32_t id[6]; double up = 0.034;
            for (int e = 0; e < 2; e++) { double at = e ? c : 0.; const D3 p[3] = {d3(at - half * ROOT, at + half * ROOT, l.lift + (at + half * ROOT) * l.g + up), d3(at, at, l.lift + at * l.g + up), d3(at + half * ROOT, at - half * ROOT, l.lift + (at + half * ROOT) * l.g + up)}; for (int j = 0; j < 3; j++) id[e * 3 + j] = skin_point(m, q, small(p[j])); }
            const Mark a = {{0}, {0}}; (void)a;
            for (int j = 0; j < 2; j++) skin_quad(m, q, (uint32_t[]){id[j + 1], id[j + 4], id[j + 3], id[j]}, (V2[]){uv2((float)(half * (j + 1)), 0.f), uv2((float)(half * (j + 1)), (float)(c / ROOT)), uv2((float)(half * j), (float)(c / ROOT)), uv2((float)(half * j), 0.f)});
            snap_seed(b, 6, SHARED);
            mason_one(&b->w, s->metal);
            return true;
        }
        case P_GABLE: s->gable(b, r, 0); return true;
        case P_GABLE_LEFT: case P_GABLE_RIGHT: { bool up = b->is == P_GABLE_LEFT; s->gable(b, r, up ? -1 : 1); double n = hypot(l.g, 1.); snap_cut(b, NULL, d3(up ? -l.g / n : l.g / n, 0., 1. / n), up ? 0. : r / n); return true; }
        case P_GABLE_PEAK: { s->gable(b, r / 2., 2); double n = hypot(l.g, 1.); snap_cut(b, NULL, d3(-l.g / n, 0., 1. / n), 0.); snap_cut(b, NULL, d3(l.g / n, 0., 1. / n), r / n); return true; }
        case P_CONE: cone(b, s); return true;
        default: return false;
    }
}

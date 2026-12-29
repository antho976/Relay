// The C of src/world/room/shop.rs, but for what is soft (stuffed.c).
#include <stdarg.h>
#include <stdio.h>
#include "room/shop.h"

enum { HEAPS = 9 };

Text joiner_say(Mem *m, const char *how, ...) {
    char out[128]; va_list a; size_t cap = 0;
    va_start(a, how);
    int n = vsnprintf(out, sizeof out, how, a);
    va_end(a);
    if (n < 0 || (size_t)n >= sizeof out) give_up("a name too long for a piece of furniture");
    char *p = mem_grow(m, NULL, &cap, (size_t)n + 1, 1);
    copy(p, out, (size_t)n + 1);
    return (Text){p, (size_t)n};
}
Text joiner_with(RTexts with, size_t i, const char *usual) { return i < with.n ? with.p[i] : recipe_words(usual); }

D3 joiner_go(const void *of, D3 p) { const Xf *x = of; D3 o; for (int k = 0; k < 3; k++) o.c[k] = x->m[k][0] * p.c[0] + x->m[k][1] * p.c[1] + x->m[k][2] * p.c[2] + x->m[k][3]; return o; }

Xf joiner_about(D3 at, D3 axis, double degrees) {
    double l = most(sqrt(axis.c[0] * axis.c[0] + axis.c[1] * axis.c[1] + axis.c[2] * axis.c[2]), 1e-12), x = axis.c[0] / l, y = axis.c[1] / l, z = axis.c[2] / l;
    double a = radians(degrees), s = sin(a), c = cos(a), t = 1. - c;
    const double m[3][3] = {{t * x * x + c, t * x * y - s * z, t * x * z + s * y}, {t * x * y + s * z, t * y * y + c, t * y * z - s * x}, {t * x * z - s * y, t * y * z + s * x, t * z * z + c}};
    Xf o;
    for (int k = 0; k < 3; k++) {
        double sum = -0.;
        for (int j = 0; j < 3; j++) { o.m[k][j] = m[k][j]; sum += m[k][j] * at.c[j]; }
        o.m[k][3] = at.c[k] - sum;
    }
    return o;
}

static bool one_of(const char *mat, const char *const *all, size_t n) { for (size_t i = 0; i < n; i++) if (SAYS(mat, all[i])) return true; return false; }
/// Stuffs with a grain: each board of them is a part of its own, so that it runs along the board.
static bool grained(const char *mat) { static const char *const ALL[] = {"Wood", "Trim", "Painted", "Books", "Floor"}; return one_of(mat, ALL, COUNT(ALL)); }
/// Stuffs whose pieces differ in tone.
static bool several(const char *mat) { static const char *const ALL[] = {"Rock", "Brick", "Flag", "Ceil"}; return one_of(mat, ALL, COUNT(ALL)); }

D2s joiner_rr(Mem *m, double w, double d, double r, size_t seg) {
    double x = w / 2., y = d / 2.;
    r = least(least(r, x * 0.999), y * 0.999);
    if (r < 1e-5 || seg == 0) return OWN2(m, d2(-x, -y), d2(x, -y), d2(x, y), d2(-x, y));
    const D3 of[] = {d3(x - r, -y + r, -HALF_PI), d3(x - r, y - r, 0.), d3(-x + r, y - r, HALF_PI), d3(-x + r, -y + r, PI64)};
    D2s o = {0};
    for (int k = 0; k < 4; k++) for (size_t i = 0; i <= seg; i++) { double a = of[k].c[2] + HALF_PI * (double)i / (double)seg; PUSH(m, o, d2(of[k].c[0] + r * cos(a), of[k].c[1] + r * sin(a))); }
    return o;
}
D2s joiner_disc(Mem *m, double r, size_t seg) { D2s o = {0}; for (size_t i = 0; i < seg; i++) { double a = TAU64 * (double)i / (double)seg; PUSH(m, o, d2(r * cos(a), r * sin(a))); } return o; }
D2s joiner_cut8(Mem *m, double w, double d, double c) { double x = w / 2., y = d / 2.; return OWN2(m, d2(-x + c, -y), d2(x - c, -y), d2(x, -y + c), d2(x, y - c), d2(x - c, y), d2(-x + c, y), d2(-x, y - c), d2(-x, -y + c)); }

static D2 dir(D2 a, D2 b) { double x = b.c[0] - a.c[0], y = b.c[1] - a.c[1], l = most(hypot(x, y), 1e-12); return d2(x / l, y / l); }
/// An outline drawn in by `by`, its corners kept.
static D2s inset(Mem *m, D2s o, double by) {
    size_t n = o.n; D2s out = {0};
    for (size_t i = 0; i < n; i++) {
        D2 p = dir(o.p[(i + n - 1) % n], o.p[i]), q = dir(o.p[i], o.p[(i + 1) % n]), k = d2(-(p.c[1] + q.c[1]), p.c[0] + q.c[0]);
        double l = most(hypot(k.c[0], k.c[1]), 1e-9);
        k = d2(k.c[0] / l, k.c[1] / l);
        double far = by / most(k.c[0] * -q.c[1] + k.c[1] * q.c[0], 0.35);
        PUSH(m, out, d2(o.p[i].c[0] + k.c[0] * far, o.p[i].c[1] + k.c[1] * far));
    }
    return out;
}

Shop joiner_new(Mem *m, uint64_t seed, uint8_t level, RShopOnly only, double open, double apart) {
    Shop s = {.w = mason_new(m, seed, 0x4007, level, SHOP_MOST), .now = -1, .only = only, .open = open, .xf = xf_none(), .cut = BOARD};
    s.w.apart = apart;
    return s;
}
Xf joiner_on(Shop *s, Xf x) { Xf was = s->xf; s->xf = xf_after(&was, &x); return was; }
int joiner_moves(Shop *s, ShopMover m) { int was = s->now; PUSH(s->w.m, s->movers, m); s->now = (int)s->movers.n - 1; return was; }

static Xf pose(const Shop *s) {
    if (s->now < 0) return s->xf;
    const ShopMover *m = &AT(s->movers, s->now); double far = m->most * s->open;
    Xf p = s->only.is == SHOP_ONLY_MOVER ? xf_move(d3(-m->at.c[0], -m->at.c[1], -m->at.c[2])) : m->slides ? xf_move(dmul(m->axis, far)) : joiner_about(m->at, m->axis, far);
    return xf_after(&p, &s->xf);
}
static size_t group(Shop *s, const char *mat) {
    if (s->one) return s->one - 1;
    if (several(mat)) {
        // Stones are of a few tones: each goes to the next of as many heaps.
        Counts mine = {0};
        for (size_t i = 0; i < s->groups.n; i++) if (s->groups.p[i].mover == s->now && SAYS(s->groups.p[i].mat, mat)) PUSH(s->w.m, mine, i);
        s->turn++;
        if (mine.n >= HEAPS) return mine.p[(s->turn * 7 + s->turn / 5) % HEAPS];
        if (s->groups.n + 8 > SHOP_MOST && mine.n) return mine.p[0];
    } else if (!grained(mat) || s->groups.n + 24 > SHOP_MOST) {
        // No room for parts of their own: books, whose colours those are, go among the ones there are.
        if (SAYS(mat, "Books")) {
            Counts mine = {0};
            for (size_t i = 0; i < s->groups.n && i < SHOP_MOST; i++) if (s->groups.p[i].mover == s->now && SAYS(s->groups.p[i].mat, mat)) PUSH(s->w.m, mine, i);
            if (mine.n) { s->turn++; return mine.p[(s->turn * 7 + s->turn / 5) % mine.n]; }
        }
        for (size_t i = 0; i < s->held.n; i++) if (s->held.p[i].mover == s->now && SAYS(s->held.p[i].mat, mat)) return s->held.p[i].at;
    }
    PUSH(s->w.m, s->groups, (ShopGroup){mat, s->now, 0});
    size_t g = lower_n(s->groups.n - 1, SHOP_MOST - 1);
    for (size_t i = 0; i < s->held.n; i++) if (s->held.p[i].mover == s->now && SAYS(s->held.p[i].mat, mat)) return g;
    PUSH(s->w.m, s->held, (ShopGroup){mat, s->now, g});
    return g;
}

size_t joiner_part(Shop *s, const char *mat) { return group(s, mat); }
Sheet cloths_new(Shop *s, const char *mat) { size_t g = group(s, mat); Skin *k = mason_part(&s->w, g); return (Sheet){k, g, k->tris.n, pose(s)}; }
void cloths_end(Shop *s, const Sheet *h, bool turn) {
    Skin *k = h->k;
    if (turn) {
        V3 mid = h->from < k->tris.n ? AT(k->p, k->tris.p[h->from].v[0]) : v3(0.f, 0.f, 0.f); double vol = -0.;
        for (size_t t = h->from; t < k->tris.n; t++) {
            D3 q[3];
            for (int i = 0; i < 3; i++) q[i] = wide(sub(AT(k->p, k->tris.p[t].v[i]), mid));
            const double *a = q[0].c, *b = q[1].c, *c = q[2].c;
            vol += a[0] * (b[1] * c[2] - b[2] * c[1]) + a[1] * (b[2] * c[0] - b[0] * c[2]) + a[2] * (b[0] * c[1] - b[1] * c[0]);
        }
        if (vol < 0.) for (size_t t = h->from; t < k->tris.n; t++) {
            uint32_t *v = k->tris.p[t].v, i = v[1]; V2 u = AT(k->uv, t * 3 + 1);
            v[1] = v[2];
            v[2] = i;
            k->uv.p[t * 3 + 1] = AT(k->uv, t * 3 + 2);
            k->uv.p[t * 3 + 2] = u;
        }
    }
    mason_one(&s->w, h->part);
}

/// The axis it is longest along, the last of those alike; `but`: not that one.
static int longest(D3 lo, D3 hi, int but) { int at = -1; for (int k = 0; k < 3; k++) if (k != but && (at < 0 || !before64(hi.c[k] - lo.c[k], hi.c[at] - lo.c[at]))) at = k; return at; }
void joiner_block(Shop *s, const char *mat, D3 lo, D3 hi, Cut c) {
    size_t g = group(s, mat); Xf x = pose(s);
    c.grain = longest(lo, hi, -1);
    mason_block(&s->w, g, lo, hi, &c, (Map){joiner_go, &x});
}
void joiner_board(Shop *s, const char *mat, D3 lo, D3 hi) { joiner_block(s, mat, lo, hi, s->cut); }
void joiner_boards(Shop *s, const char *mat, D3 lo, D3 hi, size_t across, size_t n, double gap, double off) {
    int along = longest(lo, hi, (int)across); Reals edge = {0};
    // No two of one width.
    PUSH(s->w.m, edge, 0.);
    for (size_t i = 0; i < n; i++) { double by = FROM(s->w.d, 0.85, 1.15); PUSH(s->w.m, edge, edge.p[i] + by); }
    double all = edge.p[n], wide_ = hi.c[across] - lo.c[across];
    for (size_t i = 0; i < n; i++) {
        D3 a = lo, b = hi;
        a.c[across] = lo.c[across] + wide_ * edge.p[i] / all + (i > 0 ? gap / 2. : 0.);
        b.c[across] = lo.c[across] + wide_ * edge.p[i + 1] / all - (i + 1 < n ? gap / 2. : 0.);
        a.c[along] += FROM(s->w.d, 0., off);
        b.c[along] -= FROM(s->w.d, 0., off);
        joiner_board(s, mat, a, b);
    }
}

static void step(Mem *m, D2s *at, double r, double z, double up, size_t seg, bool back) {
    if (seg == 0 || r < 1e-5) { PUSH(m, *at, d2(0., z)); return; }
    for (size_t i = 0; i <= seg; i++) { size_t j = back ? seg - i : i; double a = HALF_PI * (double)j / (double)seg; PUSH(m, *at, d2(r * (1. - sin(a)), z + up * r * (1. - cos(a)))); }
}
static Floats round_it(Mem *m, D2s o) { Floats vs = {0}; PUSH(m, vs, 0.f); for (size_t i = 0; i < o.n; i++) { D2 a = o.p[i], b = o.p[(i + 1) % o.n]; float v = LAST(vs) + (float)hypot(b.c[0] - a.c[0], b.c[1] - a.c[1]); PUSH(m, vs, v); } return vs; }
void joiner_plate(Shop *s, const char *mat, D2s o, double z0, double z1, double r, double under) {
    Mem *m = s->w.m; double area = -0., half = (z1 - z0) / 2.;
    // Drawn the other way round it would be inside out at its ends.
    for (size_t i = 0; i < o.n; i++) { D2 a = o.p[i], b = o.p[(i + 1) % o.n]; area += a.c[0] * b.c[1] - b.c[0] * a.c[1]; }
    if (area < 0.) { D2s t = {0}; for (size_t i = o.n; i-- > 0; ) PUSH(m, t, o.p[i]); o = t; }
    r = least(r, half * 0.98);
    under = least(under, half * 0.98);
    double x = most(r, under); size_t fine = x < 0.0025 ? 1 : x < 0.012 ? 2 : x < 0.03 ? 4 : 6, seg = s->w.level > 1 ? 0 : fine >> s->w.level;
    D2s at = {0}; D2Rows flat = {0}; Floats us = {0};
    step(m, &at, under, z0, 1., seg, false);
    step(m, &at, r, z1, -1., seg, true);
    for (size_t i = 0; i < at.n; i++) PUSH(m, flat, at.p[i].c[0] > 1e-6 ? inset(m, o, at.p[i].c[0]) : o);
    PUSH(m, us, 0.f);
    for (size_t i = 0; i + 1 < at.n; i++) { float u = us.p[i] + (float)hypot(at.p[i + 1].c[0] - at.p[i].c[0], at.p[i + 1].c[1] - at.p[i].c[1]); PUSH(m, us, u); }
    Floats vs = round_it(m, o); Sheet h = cloths_new(s, mat); V3Rows rings = {0};
    for (size_t i = 0; i < flat.n; i++) {
        V3s ring = v3s_of(m, flat.p[i].n);
        for (size_t j = 0; j < ring.n; j++) ring.p[j] = sheet_at(&h, d3(flat.p[i].p[j].c[0], flat.p[i].p[j].c[1], at.p[i].c[1]));
        PUSH(m, rings, ring);
    }
    skin_rings(m, h.k, rings.p, rings.n, us, vs, false);
    skin_cap(m, h.k, rings.p[0], flat.p[0], false);
    skin_cap(m, h.k, LAST(rings), LAST(flat), true);
    // The rim is what hands and cloth rub.
    if (r > 1e-4) for (size_t i = h.from; i < h.k->wear.n; i++) h.k->wear.p[i] = 0.35f;
    cloths_end(s, &h, true);
}

void joiner_soft_box(Shop *s, const char *mat, D3 lo, D3 hi, double corner, double r) {
    size_t n = shop_seg(s, corner < 0.012 ? 2 : corner < 0.05 ? 5 : 9); D2s o = joiner_rr(s->w.m, hi.c[0] - lo.c[0], hi.c[1] - lo.c[1], corner, n);
    ON(s, xf_move(d3((lo.c[0] + hi.c[0]) / 2., (lo.c[1] + hi.c[1]) / 2., 0.))) joiner_plate(s, mat, o, lo.c[2], hi.c[2], r, r);
}
void joiner_front(Shop *s, const char *mat, D2 lo, D2 hi, double y, double t, double corner, double r) {
    size_t n = shop_seg(s, corner < 0.012 ? 2 : 5); D2s o = joiner_rr(s->w.m, hi.c[0] - lo.c[0], hi.c[1] - lo.c[1], corner, n);
    ON(s, xf_at(d3((lo.c[0] + hi.c[0]) / 2., y, (lo.c[1] + hi.c[1]) / 2.), d3(90., 0., 0.))) joiner_plate(s, mat, o, -t, 0., r, r * 0.4);
}
void joiner_framed(Shop *s, const char *mat, D2 lo, D2 hi, double y, double t, double w) {
    joiner_board(s, mat, d3(lo.c[0], y, lo.c[1]), d3(lo.c[0] + w, y + t, hi.c[1]));
    joiner_board(s, mat, d3(hi.c[0] - w, y, lo.c[1]), d3(hi.c[0], y + t, hi.c[1]));
    joiner_board(s, mat, d3(lo.c[0] + w, y, lo.c[1]), d3(hi.c[0] - w, y + t, lo.c[1] + w));
    joiner_board(s, mat, d3(lo.c[0] + w, y, hi.c[1] - w), d3(hi.c[0] - w, y + t, hi.c[1]));
}
void joiner_turned(Shop *s, const char *mat, D2s prof, size_t seg) {
    Mem *m = s->w.m; size_t g = group(s, mat); Xf x = pose(s); D2s p = {0}; D2 a = AT(prof, 0), b = LAST(prof);
    mason_part(&s->w, g)->soft = false;
    // Closed at both its ends.
    if (a.c[0] > 1e-6) PUSH(m, p, d2(0., a.c[1]));
    for (size_t i = 0; i < prof.n; i++) PUSH(m, p, prof.p[i]);
    if (b.c[0] > 1e-6) PUSH(m, p, d2(0., b.c[1]));
    mason_turned(&s->w, g, p, seg, (Swell){0}, (Map){joiner_go, &x});
}

static double same(const void *of, double t) { (void)t; return *(const double *)of; }
void joiner_bar(Shop *s, const char *mat, D3s pts, double r, size_t seg) { joiner_taper(s, mat, pts, (Curve){same, &r}, seg); }
static void put_on(const Sheet *h, size_t first) { for (size_t i = first; i < h->k->p.n; i++) h->k->p.p[i] = sheet_at(h, wide(h->k->p.p[i])); }
void joiner_taper(Shop *s, const char *mat, D3s pts, Curve r, size_t seg) {
    Mem *m = s->w.m; Frames f = curve_frames(m, pts, false, NULL);
    seg = shop_seg(s, seg);
    if (f.n < 2) return;
    double all = most(LAST(f).run, 1e-9);
    Sheet h = cloths_new(s, mat);
    // Its ends a little round.
    Frame a = f.p[0], b = LAST(f); double r0 = r.f(r.of, 0.), r1 = r.f(r.of, 1.); Bars at = {0}; Reals rs = {0}; Floats us = {0};
#define ROUND_(where, thick, along) do { PUSH(m, at, where); PUSH(m, rs, thick); PUSH(m, us, (float)(along)); } while (0)
    ROUND_(((Bar){a.at, a.x, a.y}), r0 * 0.7, 0.);
    ROUND_(((Bar){dadd(a.at, dmul(a.t, r0 * 0.3)), a.x, a.y}), r0, r0 * 0.4);
    for (size_t i = 1; i + 1 < f.n; i++) ROUND_(((Bar){f.p[i].at, f.p[i].x, f.p[i].y}), r.f(r.of, f.p[i].run / all), f.p[i].run);
    ROUND_(((Bar){dadd(b.at, dmul(b.t, -r1 * 0.3)), b.x, b.y}), r1, all - r1 * 0.3);
    ROUND_(((Bar){b.at, b.x, b.y}), r1 * 0.7, all);
#undef ROUND_
    size_t first = h.k->p.n;
    curve_bar(m, h.k, at.p, rs.p, at.n, seg, us, 0.f, true, false);
    put_on(&h, first);
    cloths_end(s, &h, true);
}
void joiner_hoop(Shop *s, const char *mat, D3s pts, double r, size_t seg) {
    Mem *m = s->w.m; Frames f = curve_frames(m, pts, true, NULL); Bars at = {0}; Reals rs = {0}; Floats us = {0};
    if (!f.n) return;                                                           // a ring of no size, as of a lamp that is too narrow for one
    seg = shop_seg(s, seg);
    Sheet h = cloths_new(s, mat);
    for (size_t i = 0; i < f.n; i++) { PUSH(m, at, (Bar){f.p[i].at, f.p[i].x, f.p[i].y}); PUSH(m, rs, r); PUSH(m, us, (float)f.p[i].run); }
    PUSH(m, us, (float)LAST(f).run + 0.05f);
    size_t first = h.k->p.n;
    curve_bar(m, h.k, at.p, rs.p, at.n, seg, us, 0.f, false, true);
    put_on(&h, first);
    cloths_end(s, &h, true);
}

/// A section of a limb while it is led along: its rings, and the outline of each.
typedef struct { Mem *m; const Sheet *h; V3Rows rings; D2Rows ends; Floats us; double round; size_t corner; } Led;
static void led(Led *l, const Frame *q, D2 s, double by, double along) {
    D2s o = joiner_rr(l->m, most(s.c[0] - by, 1e-4), most(s.c[1] - by, 1e-4), most(least(s.c[0], s.c[1]) / 2. * l->round, l->corner > 0 ? 2e-4 : 0.), l->corner); V3s ring = v3s_of(l->m, o.n);
    for (size_t i = 0; i < o.n; i++) ring.p[i] = sheet_at(l->h, dadd(frame_put(q, o.p[i].c[0], o.p[i].c[1]), dmul(q->t, along)));
    PUSH(l->m, l->rings, ring);
    PUSH(l->m, l->us, (float)(q->run + along));
    PUSH(l->m, l->ends, o);
}
void joiner_limb(Shop *s, const char *mat, D3s pts, D2s size, double round, D3 up) {
    Mem *m = s->w.m; uint8_t level = s->w.level; bool straight = pts.n == 2;
    D3s line = straight ? pts : curve_spline(m, pts, false, level > 1 ? 3 : 8);
    size_t n = straight ? upper_n(size.n, 2) : within_n(line.n, 4, 40) >> lower_n(level, 2);
    Frames f = curve_frames(m, curve_even(m, line, upper_n(n, 2), false), false, &up);
    if (f.n < 2) return;
    double all = LAST(f).run;
    Sheet h = cloths_new(s, mat); Led l = {.m = m, .h = &h, .round = round, .corner = (level > 1 ? 0u : round > 0.6 ? 4u : 2u) >> level};
    for (size_t i = 0; i < f.n; i++) {
        double q = f.p[i].run / most(all, 1e-9) * (double)(size.n - 1); size_t at = lower_n(many_of(q), size.n > 2 ? size.n - 2 : 0); double t = q - (double)at;
        D2 a = AT(size, at), b = AT(size, lower_n(at + 1, size.n - 1)), k = d2(a.c[0] + (b.c[0] - a.c[0]) * t, a.c[1] + (b.c[1] - a.c[1]) * t);
        double e = least(least(k.c[0], k.c[1]) * 0.12, 0.004);
        if (i == 0) { led(&l, &f.p[i], k, e * 2., 0.); led(&l, &f.p[i], k, 0., e); }
        else if (i + 1 == f.n) { led(&l, &f.p[i], k, 0., -e); led(&l, &f.p[i], k, e * 2., 0.); }
        else led(&l, &f.p[i], k, 0., 0.);
    }
    skin_rings(m, h.k, l.rings.p, l.rings.n, l.us, round_it(m, l.ends.p[l.ends.n / 2]), false);
    skin_cap(m, h.k, l.rings.p[0], l.ends.p[0], false);
    skin_cap(m, h.k, LAST(l.rings), LAST(l.ends), true);
    cloths_end(s, &h, true);
}

static float far_(D3 a, D3 b) { return (float)sqrt(square(a.c[0] - b.c[0]) + square(a.c[1] - b.c[1]) + square(a.c[2] - b.c[2])); }
static Floats round3(Mem *m, D3s l) { Floats vs = {0}; PUSH(m, vs, 0.f); for (size_t i = 0; i < l.n; i++) { float v = vs.p[i] + far_(l.p[i], l.p[(i + 1) % l.n]); PUSH(m, vs, v); } return vs; }
static V3Rows laid(Mem *m, const Sheet *h, D3Rows lines) { V3Rows o = {0}; for (size_t i = 0; i < lines.n; i++) { V3s r = v3s_of(m, lines.p[i].n); for (size_t j = 0; j < r.n; j++) r.p[j] = sheet_at(h, lines.p[i].p[j]); PUSH(m, o, r); } return o; }
static double breadth(D3s q, int c) { double hi = -1.7976931348623157e308, lo = 1.7976931348623157e308; for (size_t i = 0; i < q.n; i++) { hi = most(hi, q.p[i].c[c]); lo = least(lo, q.p[i].c[c]); } return hi - lo; }
void joiner_shell(Shop *s, const char *mat, D3Rows lines) {
    Mem *m = s->w.m; Sheet h = cloths_new(s, mat); size_t n = AT(lines, 0).n; Floats us = {0};
    PUSH(m, us, 0.f);
    for (size_t i = 0; i + 1 < lines.n; i++) { float u = us.p[i] + far_(AT(lines.p[i], 0), AT(lines.p[i + 1], 0)); PUSH(m, us, u); }
    V3Rows rings = laid(m, &h, lines);
    skin_rings(m, h.k, rings.p, rings.n, us, round3(m, lines.p[0]), false);
    for (int end = 0; end < 2; end++) {
        // Flat on the two ways it is widest.
        size_t l = end ? lines.n - 1 : 0; D3s q = lines.p[l]; int thin = 0; double area = -0.; D2s flat = {0};
        for (int k = 1; k < 3; k++) if (before64(breadth(q, k), breadth(q, thin))) thin = k;
        for (size_t i = 0; i < q.n; i++) PUSH(m, flat, d2(q.p[i].c[(thin + 1) % 3], q.p[i].c[(thin + 2) % 3]));
        for (size_t i = 0; i < n; i++) { D2 a = AT(flat, i), b = AT(flat, (i + 1) % n); area += a.c[0] * b.c[1] - b.c[0] * a.c[1]; }
        // Wound with the skin whichever way its line goes.
        if (area < 0.) for (size_t i = 0; i < flat.n; i++) flat.p[i].c[0] = -flat.p[i].c[0];
        skin_cap(m, h.k, rings.p[l], flat, end);
    }
    cloths_end(s, &h, true);
}
void joiner_tube_of(Shop *s, const char *mat, D3Rows lines) {
    Mem *m = s->w.m; Sheet h = cloths_new(s, mat); Floats us = {0};
    PUSH(m, us, 0.f);
    for (size_t i = 0; i < lines.n; i++) { float u = us.p[i] + far_(AT(lines.p[i], 0), AT(lines.p[(i + 1) % lines.n], 0)); PUSH(m, us, u); }
    V3Rows rings = laid(m, &h, lines);
    skin_rings(m, h.k, rings.p, rings.n, us, round3(m, lines.p[0]), true);
    cloths_end(s, &h, true);
}
static D3s level_(Mem *m, D2s of, double z) { D3s o = {0}; for (size_t i = 0; i < of.n; i++) PUSH(m, o, d3(of.p[i].c[0], of.p[i].c[1], z)); return o; }
void joiner_ring_of(Shop *s, const char *mat, double r0, double r1, double z0, double z1) {
    Mem *m = s->w.m; size_t n = shop_seg(s, 48); D2s in = joiner_disc(m, r0, n), out = joiner_disc(m, r1, n);
    joiner_tube_of(s, mat, ROWS3(level_(m, in, z0), level_(m, out, z0), level_(m, out, z1), level_(m, in, z1)));
}
void joiner_shines(Shop *s, D3 p, double watts, bool flame) { if (s->lit) { Xf x = pose(s); D3 at = joiner_go(&x, p); PUSH(s->w.m, s->lights, (RoomLight){at, watts, flame}); } }

/// The outline lies on x and y here, where a wall's is over x and z.
static D3 lain(const void *of, D3 p) { return joiner_go(of, d3(p.c[0], p.c[2], -p.c[1])); }
void joiner_holed(Shop *s, const char *mat, D2s outer, D2Rows holes, double z0, double z1) {
    size_t g = group(s, mat); Xf x = pose(s); D2Rows loops = {0};
    PUSH(s->w.m, loops, outer);
    for (size_t i = 0; i < holes.n; i++) PUSH(s->w.m, loops, holes.p[i]);
    mason_slab(&s->w, g, loops.p, loops.n, -z1, -z0, (Map){lain, &x});
}
void joiner_basin(Shop *s, const char *mat, double w, double d, double z0, double z1, double t, double deep, double r) {
    Mem *m = s->w.m; size_t n = shop_seg(s, 6); double e = least(t * 0.35, 0.012), f = z1 - deep; D3Rows lines = {0};
    const D3 at[] = {d3(e * 0.6, r, z0), d3(0., r, z0 + e * 0.6), d3(0., r, z1 - e), d3(e * 0.3, r, z1 - e * 0.3), d3(e, r, z1), d3(t - e, r * 0.9, z1), d3(t - e * 0.3, r * 0.9, z1 - e * 0.3), d3(t, r * 0.9, z1 - e), d3(t + 0.006, r * 1.2, f + 0.03), d3(t + 0.012, r * 1.4, f + 0.012), d3(t + 0.030, r * 1.4, f)};
    for (size_t i = 0; i < COUNT(at); i++) PUSH(m, lines, level_(m, joiner_rr(m, w - 2. * at[i].c[0], d - 2. * at[i].c[0], most(at[i].c[1], 0.004), n), at[i].c[2]));
    joiner_shell(s, mat, lines);
}
void joiner_chain(Shop *s, const char *mat, D3 a, D3 b, double r, double long_) {
    double l = dlen(dsub(b, a));
    if (s->w.level > 1) { joiner_bar(s, mat, ALL3(a, dbetween(a, b, 0.5), b), r, 6); return; }
    size_t n = many_of(most(round(l / (long_ - 2.6 * r)), 1.)), many = s->w.level > 0 ? 8 : 14; D3 t = dway(dsub(b, a)), y = frame_upright(t), x = dcross(y, t);
    for (size_t k = 0; k < n; k++) {
        D3 c = dbetween(a, b, ((double)k + 0.5) / (double)n), side = k % 2 == 0 ? x : y; double half = long_ / 2. - r * 1.7; D3s pts = {0};
        for (size_t i = 0; i < many; i++) {
            double q = TAU64 * ((double)i + 0.5) / (double)many, sn = sin(q), cs = cos(q); D3 p;
            for (int j = 0; j < 3; j++) p.c[j] = c.c[j] + t.c[j] * (copysign(1., cs) * half + r * 1.7 * cs) + side.c[j] * r * 1.8 * sn;
            PUSH(s->w.m, pts, p);
        }
        joiner_hoop(s, mat, pts, r, 6);
    }
}

bool joiner_has(const Shop *s, size_t i) {
    if (i >= SHOP_MOST || i >= s->groups.n || !s->w.parts[i].tris.n) return false;
    return s->only.is == SHOP_ONLY_ALL || (s->only.is == SHOP_ONLY_STILL ? s->groups.p[i].mover < 0 : s->groups.p[i].mover == (int)s->only.mover);
}

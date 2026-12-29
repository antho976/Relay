// Laid stone: courses that run on through every piece of the kit, with a stone across each joint between two of them.
#include "kit/in.h"

static const double DEEP = 0.13, JOINT = 0.0045;                                 // how far a facing stone goes in, and half of what is between two

/// The heights a wall's courses lie at, from 0 up to `high`: the same for each piece as high.
Reals stone_courses(Bench *b, const Laid *l, double high) {
    Mem *m = b->w.m; Reals z = {0}; size_t n = within_n(many_of(round(high / l->course)), 1, 64); Rolls d = rolls_new(b->set, 0x51 + (uint64_t)round(high * 1000.) * 64);
    PUSH(m, z, 0.);
    for (size_t i = 0; i < n; i++) { double by = l->rubble ? FROM(d, 0.72, 1.28) : FROM(d, 0.88, 1.12); PUSH(m, z, LAST(z) + by); }
    double by = high / LAST(z);
    for (size_t i = 0; i <= n; i++) z.p[i] *= by;
    z.p[n] = high;
    return z;
}
static double nearest(Reals z, double x) { double o = z.p[0]; for (size_t i = 1; i < z.n; i++) if (fabs(z.p[i] - x) < fabs(o - x)) o = z.p[i]; return o; }
/// How far the stone across a joint goes to its left and to its right: long and short by turns, so that a corner's stones bond.
static void across(Bench *b, size_t j, int face, double *left, double *right) {
    Rolls d = rolls_new(b->set, 0x2000 + j * 8 + (size_t)face); double small_ = b->t * FROM(d, 0.17, 0.25), large = b->t * FROM(d, 0.46, 0.60);
    bool odd = (j + (size_t)face) % 2; *left = odd ? large : small_; *right = odd ? small_ : large;
}
static Hew hew(const Bench *b, const Laid *l, unsigned bare) {
    double a = b->age;
    return l->rubble ? (Hew){0.020 + 0.012 * a, 0.007 + 0.006 * a, 0.018, 3, bare, 0} : (Hew){0.010 + 0.010 * a, 0.0035 + 0.005 * a, 0.007 + 0.006 * a, 3, bare, 0};
}
typedef enum { INSIDE, OUTSIDE } Face;
/// One stone of a wall's face.
static void faced(Bench *b, const Laid *l, Face f, double x0, double x1, double z0, double z1, Map at) {
    double by = l->rubble ? 0.016 : 0.006, more = FROM(b->w.d, -by, by); bool in = f == INSIDE;
    snap_block(b, l->stone, d3(x0 + JOINT, in ? -more : b->t - DEEP, z0 + JOINT), d3(x1 - JOINT, in ? DEEP : b->t + more, z1 - JOINT), hew(b, l, in ? Y1 : Y0), at);
}
/// The stone across the joint at x: the same wherever it is drawn.
static void astride(Bench *b, const Laid *l, Face f, size_t j, double x, double z0, double z1, Map at) {
    double left, right;
    across(b, j, f, &left, &right);
    snap_seed(b, 0x3000 + j * 4 + f, SHARED);
    faced(b, l, f, x - left, x + right, z0, z1, at);
}

typedef struct { double thick, high; } Lean;
/// What fills a wall is a little lower than it, and more so to the outside: where two lie in each other at an inner corner their tops only cross.
static D3 leant(const void *of, D3 p) { const Lean *l = of; if (p.c[2] > l->high - 0.02) p.c[2] -= 0.03 * p.c[1] / l->thick; return p; }

/// What a hole with what goes round it takes of a course from z0 to z1.
static double ring_of(const Bench *b, const Hole *o) { return within(0.16 + o->w * 0.09, 0.14, least(0.36, b->t * 0.8)); }
static double jamb_of(const Bench *b, size_t j) { return b->t * (j % 2 ? 0.55 : 0.33); }
static bool takes(const Bench *b, const Hole *o, size_t j, double z0, double z1, D2 *out) {
    double half = o->w / 2., spring = o->arch ? o->z + o->h - half : o->z + o->h, ring = ring_of(b, o);
    if (z1 <= o->z + 1e-6 || z0 >= o->z + o->h + ring - 0.03) return false;
    if (z0 < spring - 1e-6) { double w = half + jamb_of(b, j); *out = d2(o->x - w, o->x + w); return true; }
    if (!o->arch) { *out = d2(o->x - half - b->t * 0.33, o->x + half + b->t * 0.33); return true; }
    double big = half + ring - 0.02, in = half + 0.05, a = z1 - spring, c = z0 - spring, w = most(a < big ? sqrt(big * big - a * a) : 0., c < in ? sqrt(in * in - c * c) : 0.);
    if (w < 0.02) return false;
    *out = d2(o->x - w, o->x + w);
    return true;
}
static D2s hole_line(Mem *m, const Hole *o, double more, size_t seg) {
    double a = o->x - o->w / 2. - more, c = o->x + o->w / 2. + more, top = o->z + o->h + more;
    if (!o->arch) return D2S(d2(a, o->z), d2(c, o->z), d2(c, top), d2(a, top));
    D2s v = D2S(d2(a, o->z), d2(c, o->z)); double r = o->w / 2. + more, s = o->z + o->h - o->w / 2.;
    for (size_t i = 0; i <= seg; i++) { double t = PI64 * (double)i / (double)seg; PUSH(m, v, d2(o->x + r * cos(t), s + r * sin(t))); }
    return v;
}
static double in_two(Rolls *d, double a, double b) { return a + (b - a) * FROM(*d, 0.4, 0.6); }

/// A hole as it is made: it stands on a course, and its arch or lintel lies on one.
Hole stone_hole(Bench *b, const Laid *l, Hole h, double high) {
    Reals z = stone_courses(b, l, high); double top = h.arch ? h.z + h.h - h.w / 2. : h.z + h.h;
    h.z = h.z > 0.02 ? nearest(z, h.z) : 0.;
    top = nearest(z, top);
    h.h = top - h.z + (h.arch ? h.w / 2. : 0.);
    return h;
}
static Holes on_courses(Bench *b, const Laid *l, const Stretch *s) { Holes o = {0}; for (size_t i = 0; i < s->holes.n; i++) PUSH(b->w.m, o, stone_hole(b, l, s->holes.p[i], s->high)); return o; }
void stone_wall(Bench *b, const Laid *l, const Stretch *s) {
    Works *w = &b->w; Mem *m = w->m; Reals z = stone_courses(b, l, s->high); Holes holes = on_courses(b, l, s); const Mark from = snap_mark(b);
    bool bare = w->level >= 2; double back = bare ? 0. : 0.013; size_t seg = (size_t[]){16, 10, 6, 4}[lower_n(w->level, 3)];
    // What is behind the stones; all there is from afar.
    D2s foot = D2S(d2(s->x0 - 0.3, -0.0)); RD2sList loops = {0}; Holes doors = {0};
    PUSH(m, loops, foot);
    for (size_t i = 0; i < holes.n; i++) if (holes.p[i].z < 0.02) PUSH(m, doors, holes.p[i]); else PUSH(m, loops, hole_line(m, &holes.p[i], back, seg));
    for (size_t i = 1; i < doors.n; i++) for (size_t j = i; j && doors.p[j].x < doors.p[j - 1].x; j--) { Hole x = doors.p[j]; doors.p[j] = doors.p[j - 1]; doors.p[j - 1] = x; }
    for (size_t i = 0; i < doors.n; i++) { D2s v = hole_line(m, &doors.p[i], back, seg); PUSH(m, foot, v.p[0]); for (size_t j = v.n; j-- > 2;) PUSH(m, foot, v.p[j]); PUSH(m, foot, v.p[1]); }
    PUSH(m, foot, d2(s->x1 + 0.3, 0.)); PUSH(m, foot, d2(s->x1 + 0.3, s->high - 0.004)); PUSH(m, foot, d2(s->x0 - 0.3, s->high - 0.004));
    loops.p[0] = foot;
    snap_seed(b, 1, ITS_OWN);
    Lean lean = {b->t, s->high};
    mason_slab(w, bare ? l->stone : l->mortar, loops.p, loops.n, back, b->t - back, MAP(leant, lean));
    Reals last = {0};
    for (int f = 0; f < 2 && !bare; f++) {
        if (!(f ? s->outside : s->inside)) continue;
        last.n = 0;
        for (size_t j = 0; j + 1 < z.n; j++) {
            double z0 = z.p[j], z1 = z.p[j + 1], left, right;
            across(b, j, f, &left, &right);
            astride(b, l, (Face)f, j, s->x0, z0, z1, FLAT_);
            astride(b, l, (Face)f, j, s->x1, z0, z1, FLAT_);
            // The joints between, none over one of the course below.
            Rolls d = rolls_new(b->own, 0x100 + j * 2 + (size_t)f); double x = s->x0 + right, end = s->x1 - left; Reals at = {0};
            for (;;) {
                double by = l->longest * FROM(d, 0.52, 1.), left_ = end - x;
                if (left_ < l->longest * 1.05) { if (left_ > l->longest * 0.8) PUSH(m, at, in_two(&d, x, end)); break; }
                if (left_ - by < l->longest * 0.4) by = left_ * 0.5;
                for (size_t i = 0; i < last.n; i++) if (fabs(last.p[i] - x - by) < 0.07) { by += by > l->longest * 0.75 ? -0.13 : 0.13; break; }
                x += by;
                PUSH(m, at, x);
            }
            D2s runs = D2S(d2(s->x0 + right, end));
            for (size_t i = 0; i < holes.n; i++) { D2 gone; if (takes(b, &holes.p[i], j, z0, z1, &gone)) runs = wild_split(m, runs, gone.c[0], gone.c[1], l->rubble ? 0.09 : 0.05); }
            size_t n = 0;
            for (size_t r = 0; r < runs.n; r++) {
                double a = runs.p[r].c[0], e = runs.p[r].c[1], u = a;
                for (size_t i = 0; i <= at.n; i++) {
                    double v = i < at.n ? at.p[i] : e;
                    if (i < at.n && (v < u + (l->rubble ? 0.19 : 0.15) || v > e - (l->rubble ? 0.19 : 0.15))) continue;
                    snap_seed(b, 0x4000 + j * 256 + n * 4 + (size_t)f, ITS_OWN); n++;
                    faced(b, l, (Face)f, u, v, z0, z1, FLAT_);
                    u = v;
                }
            }
            last = at;
        }
    }
    for (size_t i = 0; i < holes.n; i++) stone_frame(b, l, &holes.p[i], s->high);
    // Its plinth inside: long stones that stand out a hand over the floor.
    if (l->skirt > 0. && s->inside && w->level < 2) {
        Hew k = {0.012, 0.002, 0., 2, Y1 | Z0, 0};
        double a = s->x0 + 0.42, e = s->x1 - 0.42; size_t n = upper_n(many_of(round((e - a) / 1.1)), 1); D2s runs = {0};
        for (size_t i = 0; i < n; i++) PUSH(m, runs, d2(a + (e - a) * (double)i / (double)n, a + (e - a) * (double)(i + 1) / (double)n));
        for (size_t i = 0; i < doors.n; i++) runs = wild_split(m, runs, doors.p[i].x - doors.p[i].w / 2. - 0.02, doors.p[i].x + doors.p[i].w / 2. + 0.02, 0.03);
        for (int e2 = 0; e2 < 2; e2++) { double x = e2 ? s->x1 : s->x0; snap_seed(b, 0x60, SHARED); snap_block(b, l->stone, d3(x - 0.42 + 0.003, -0.045, -0.006), d3(x + 0.42 - 0.003, 0.03, l->skirt), k, FLAT_); }
        for (size_t i = 0; i < runs.n; i++) { snap_seed(b, 0x70 + i, ITS_OWN); snap_block(b, l->stone, d3(runs.p[i].c[0] + 0.003, -0.045, -0.006), d3(runs.p[i].c[1] - 0.003, 0.03, l->skirt), k, FLAT_); }
    }
    snap_between(b, &from, 0, s->x0, s->x1);
}

/// Round over a door: along x the way round it, z from its middle out.
typedef struct { double x, s, at; } Bow;
static D3 bowed(const void *of, D3 p) { const Bow *r = of; double t = p.c[0] / r->at; return d3(r->x - p.c[2] * cos(t), p.c[1], r->s + p.c[2] * sin(t)); }
void stone_frame(Bench *b, const Laid *l, const Hole *o, double high) {
    Works *w = &b->w; double half = o->w / 2., spring = o->arch ? o->z + o->h - half : o->z + o->h, ring = ring_of(b, o), y0 = -0.022, y1 = b->t + 0.022; Hew h = {0.014, 0.003, 0., 2, 0, -1};
    Reals z = stone_courses(b, l, high);
    if (w->level >= 3) return;
    for (size_t j = 0; j + 1 < z.n; j++) {
        double z0 = most(z.p[j], o->z), z1 = least(z.p[j + 1], spring);
        if (z1 - z0 < 0.03) continue;
        for (int e = 0; e < 2; e++) {
            double out = jamb_of(b, j) + 0.004;
            snap_seed(b, 0x8000 + j * 2 + (size_t)e + (uint64_t)round(o->x * 100.) * 4096, ITS_OWN);
            h.along = 1;
            snap_block(b, l->stone, d3(e ? o->x + half : o->x - half - out, y0, z0 + 0.003), d3(e ? o->x + half + out : o->x - half, y1, z1 - 0.003), h, FLAT_);
        }
    }
    snap_seed(b, 0x9000 + (uint64_t)round(o->x * 100.) * 64, ITS_OWN);
    if (o->arch) {
        size_t many = upper_n(many_of(round(PI64 * (half + ring / 2.) / 0.30)) | 1, 5); Bow at = {o->x, spring, half + ring / 2.};
        for (size_t i = 0; i < many; i++) {
            bool key = i == many / 2; double a = PI64 * (double)i / (double)many * at.at, e = PI64 * (double)(i + 1) / (double)many * at.at, more = key ? 0.05 : FROM(w->d, 0., 0.018);
            h.along = 1; h.steps = 1;
            snap_block(b, l->stone, d3(a + 0.003, y0 - more * 0.4, half), d3(e - 0.003, y1 + more * 0.4, half + ring + more), h, MAP(bowed, at));
        }
    } else { h.along = 0; snap_block(b, l->stone, d3(o->x - half - b->t * 0.33 - 0.004, y0, spring), d3(o->x + half + b->t * 0.33 + 0.004, y1, least(spring + ring + 0.04, high - 0.004)), h, FLAT_); }
    h.along = 0; h.steps = 2;
    if (o->z >= 0.02) snap_block(b, l->stone, d3(o->x - half - 0.10, y0 - 0.045, o->z - 0.12), d3(o->x + half + 0.10, y1 + 0.045, o->z), h, FLAT_);
    else snap_block(b, l->stone, d3(o->x - half - 0.01, y0 - 0.030, -0.14), d3(o->x + half + 0.01, y1 + 0.030, 0.013), h, FLAT_);
}

static D3 to_east(const void *of, D3 p) { (void)of; return d3(p.c[1], -p.c[0], p.c[2]); }
static void core(Bench *b, const Laid *l, D3 lo, D3 hi) { snap_seed(b, 2, ITS_OWN); snap_block(b, b->w.level >= 2 ? l->stone : l->mortar, lo, hi, (Hew){.bare = Z0}, FLAT_); }
/// The post outside a corner: x and y from 0 to the walls' thickness, a wall's right end at x = 0 and the next one's left end at y = 0.
void stone_out(Bench *b, const Laid *l, double high) {
    Reals z = stone_courses(b, l, high); double t = b->t, in = b->w.level >= 2 ? 0. : 0.013;
    const Mark fill = snap_mark(b); core(b, l, d3(0.004, 0.004, 0.), d3(t - in, t - in, high - 0.03)); snap_lean(b, &fill, true);
    if (b->w.level >= 2) return;
    for (size_t j = 0; j + 1 < z.n; j++) {
        double left, right; const Mark a = snap_mark(b);
        across(b, j, OUTSIDE, &left, &right);
        astride(b, l, OUTSIDE, j, 0., z.p[j], z.p[j + 1], FLAT_);
        snap_cut(b, &a, d3(-1., 0., 0.), 0.);
        const Mark c = snap_mark(b);
        astride(b, l, OUTSIDE, j, 0., z.p[j], z.p[j + 1], (Map){to_east, NULL});
        snap_cut(b, &c, d3(0., -1., 0.), 0.);
        snap_seed(b, 0x5000 + j, ITS_OWN);
        Hew h = hew(b, l, X0 | Y0); h.pillow = 0.; h.bevel *= 1.3;
        snap_block(b, l->stone, d3(right + JOINT, left + JOINT, z.p[j] + JOINT), d3(t + 0.014, t + 0.014, z.p[j + 1] - JOINT), h, FLAT_);
    }
}
/// The stones on the edge where two walls turn into a room: it stands at the origin, the walls go off along +x and +y.
void stone_in(Bench *b, const Laid *l, double high) {
    Reals z = stone_courses(b, l, high); Hew h = {0.012 + 0.008 * b->age, 0.003, 0., 1, 0, 2};
    if (b->w.level >= 2) { core(b, l, d3(-0.03, -0.03, 0.), d3(b->t * 0.4, b->t * 0.4, high - 0.004)); return; }
    core(b, l, d3(-0.018, -0.018, 0.), d3(b->t * 0.36, b->t * 0.36, high - 0.006));
    for (size_t j = 0; j + 1 < z.n; j++) {
        double a = b->t * (j % 2 ? 0.60 : 0.38), c = b->t * (j % 2 ? 0.38 : 0.60);
        snap_seed(b, 0x5000 + j, ITS_OWN);
        snap_block(b, l->stone, d3(-0.030, -0.030, z.p[j] + JOINT), d3(a, c, z.p[j + 1] - JOINT), h, FLAT_);
    }
    if (l->skirt > 0.) { snap_seed(b, 3, ITS_OWN); snap_block(b, l->stone, d3(-0.062, -0.062, -0.006), d3(b->t * 0.66, b->t * 0.66, l->skirt + 0.015), h, FLAT_); }
}
/// What shuts a wall that ends in the open: beyond its right end, x from 0 on; beyond its left one, x from 0 back.
void stone_end(Bench *b, const Laid *l, bool left) {
    Reals z = stone_courses(b, l, b->h); double t = b->t, e = most(t * 0.86, 0.3), in = b->w.level >= 2 ? 0. : 0.013, s = left ? -1. : 1.;
    double lo = least(s * 0.004, s * (e - in)), hi = most(s * 0.004, s * (e - in));
    const Mark fill = snap_mark(b); core(b, l, d3(lo, in, 0.), d3(hi, t - in, b->h - 0.03)); snap_lean(b, &fill, false);
    if (b->w.level >= 2) return;
    for (size_t j = 0; j + 1 < z.n; j++) {
        double reach = 0.;
        for (int f = 0; f < 2; f++) {
            double l_, r_; const Mark a = snap_mark(b);
            across(b, j, f, &l_, &r_);
            astride(b, l, (Face)f, j, 0., z.p[j], z.p[j + 1], FLAT_);
            snap_cut(b, &a, d3(-s, 0., 0.), 0.);
            reach = most(reach, left ? l_ : r_);
            // To where the stone that goes through begins.
            double to = left ? l_ : r_, wide = b->t * 0.63;
            if (wide - to > 0.05) { snap_seed(b, 0x5800 + j * 2 + (size_t)f, ITS_OWN); double p = least(s * to, s * wide), q = most(s * to, s * wide); faced(b, l, (Face)f, p, q, z.p[j], z.p[j + 1], FLAT_); }
        }
        snap_seed(b, 0x5000 + j, ITS_OWN);
        double p = least(s * b->t * 0.63, s * (e + 0.014)), q = most(s * b->t * 0.63, s * (e + 0.014));
        Hew h = hew(b, l, 0); h.pillow = 0.; h.along = 1;
        snap_block(b, l->stone, d3(p + (left ? 0. : JOINT), -0.014, z.p[j] + JOINT), d3(q - (left ? JOINT : 0.), t + 0.014, z.p[j + 1] - JOINT), h, FLAT_);
    }
    if (l->skirt > 0.) {
        const Mark a = snap_mark(b); Hew k = {0.012, 0.002, 0., 2, Y1 | Z0, 0};
        snap_seed(b, 0x60, SHARED);
        snap_block(b, l->stone, d3(-0.42 + 0.003, -0.045, -0.006), d3(0.42 - 0.003, 0.03, l->skirt), k, FLAT_);
        snap_cut(b, &a, d3(-s, 0., 0.), 0.); snap_cut(b, &a, d3(s, 0., 0.), e - 0.05);
        double p2 = least(s * (e - 0.05), s * (e + 0.045)), q2 = most(s * (e - 0.05), s * (e + 0.045));
        k.bare = Z0; k.along = 1;
        snap_block(b, l->stone, d3(p2, -0.045, -0.006), d3(q2, t + 0.045, l->skirt), k, FLAT_);
    }
}

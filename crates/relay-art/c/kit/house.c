// An old town house: stone below, a frame of oak filled with plaster above, tiles on the roof.
#include "kit/in.h"
#include "world/props.h"

enum { PLASTER, BEAM, STONE, MORTAR, TILE, WOOD, PAINT, GLASS, IRON };
static const Laid BASE = {.stone = STONE, .mortar = MORTAR, .course = 0.235, .longest = 0.56, .skirt = 0.13, .rubble = true};
static Hew oak(const Bench *b, int along, unsigned bare) { return (Hew){0.010 + 0.006 * b->age, 0.0025 + 0.004 * b->age, 0., 4, bare, along}; }
/// What runs on into the next piece is even all along.
static Hew through(const Bench *b, unsigned bare) { return (Hew){0.012 + 0.004 * b->age, 0., 0., 1, bare, 0}; }

typedef struct { double x, w, z, h; bool arch; } Gap;
static bool gap_of(Bench *b, Gap *o) {
    double c = b->c, h = b->h;
    switch (b->is) {
        case P_WINDOW: case P_PANE: *o = (Gap){c / 2., least(1.02, c * 0.52), h * 0.315, h * 0.45, false}; return true;
        case P_WINDOW2: case P_PANE2: *o = (Gap){c / 2., least(0.76, c * 0.38), h * 0.315, h * 0.45, false}; return true;
        case P_DOOR: *o = (Gap){c / 2., least(0.96, c * 0.5), 0., least(2.08, h * 0.76), false}; return true;
        case P_ARCH: *o = (Gap){c / 2., least(c * 0.76, c - 2. * b->t - 0.16), 0., h * 0.84, false}; return true;
        case P_BASE_WINDOW: case P_BASE_PANE: { Hole q = stone_hole(b, &BASE, (Hole){c / 2., c * 0.70, h * 0.23, h * 0.55, false}, h); *o = (Gap){q.x, q.w, q.z, q.h, false}; return true; }
        case P_BASE_DOOR: { Hole q = stone_hole(b, &BASE, (Hole){c / 2., least(1.10, c * 0.55), 0., least(2.45, h * 0.875), true}, h); *o = (Gap){q.x, q.w, q.z, q.h, true}; return true; }
        default: return false;
    }
}
bool snap_house_hole(Bench *b, Hole *o) { Gap g; if (!gap_of(b, &g)) return false; *o = (Hole){g.x, g.w, g.z, g.h, g.arch}; return true; }
bool snap_house_hinge(Bench *b, D3 *at) { Bench d = *b; Gap g; d.is = P_DOOR; gap_of(&d, &g); *at = d3(g.x - g.w / 2. + 0.036, b->t * 0.40, 0.012); return true; }

static double wide_(const Bench *b) { return within(b->h * 0.066, 0.13, 0.24); }                 // of a beam
static D3 leant(const void *of, D3 p) { const double *l = of; if (p.c[2] > l[0] - 0.02) p.c[2] -= 0.03 * p.c[1] / l[1]; return p; }
/// A beam from one place on the wall's outer face to another, `w` wide, cut square: a brace.
typedef struct { double x, z, ux, uz; } Slant;
static D3 slanted(const void *of, D3 p) { const Slant *s = of; return d3(s->x + s->ux * p.c[0] - s->uz * p.c[2], p.c[1], s->z + s->uz * p.c[0] + s->ux * p.c[2]); }
static void brace(Bench *b, D2 a, D2 e, double w, uint64_t id) {
    double l = hypot(e.c[0] - a.c[0], e.c[1] - a.c[1]); Slant s = {a.c[0], a.c[1], (e.c[0] - a.c[0]) / l, (e.c[1] - a.c[1]) / l};
    snap_seed(b, id, ITS_OWN);
    snap_block(b, BEAM, d3(-0.05, b->t - 0.10, -w / 2.), d3(l + 0.05, b->t - 0.006, w / 2.), oak(b, 0, Y0), MAP(slanted, s));
}
static void post(Bench *b, double x, double w, double z0, double z1, uint64_t id, bool shared) { snap_seed(b, id, shared); double off = FROM(b->w.d, -0.004, 0.004); snap_block(b, BEAM, d3(x - w / 2., b->t - 0.12, z0), d3(x + w / 2., b->t + off, z1), oak(b, 2, Y0 | Z0 | Z1), FLAT_); }
static void pegs(Bench *b, double x, double z) { if (!b->w.level) wares_nail(&b->w, WOOD, d3(x, b->t + 0.004, z), d3(0., 1., 0.), 0.011); }

/// What a wall of oak and plaster is like, `high` high.
static void timbered(Bench *b, double high, const Gap *g, int way) {
    Works *w = &b->w; Mem *m = w->m; double c = b->c, t = b->t, k = wide_(b), rail = high * 0.45; bool far = w->level >= 2; const Mark from = snap_mark(b);
    D2s foot = D2S(d2(-0.3, 0.)); RD2sList loops = {0};
    PUSH(m, loops, foot);
    if (g) {
        double a = g->x - g->w / 2., e = g->x + g->w / 2., z = g->z + g->h;
        if (g->z > 0.02) { D2s q = D2S(d2(a, g->z), d2(e, g->z), d2(e, z), d2(a, z)); PUSH(m, loops, q); } else { PUSH(m, foot, d2(a, 0.)); PUSH(m, foot, d2(a, z)); PUSH(m, foot, d2(e, z)); PUSH(m, foot, d2(e, 0.)); }
    }
    PUSH(m, foot, d2(c + 0.3, 0.)); PUSH(m, foot, d2(c + 0.3, high - 0.004)); PUSH(m, foot, d2(-0.3, high - 0.004));
    loops.p[0] = foot;
    const double lean[2] = {high, t};
    snap_seed(b, 1, SHARED);
    mason_slab(w, PLASTER, loops.p, loops.n, 0., t - (far ? 0.004 : 0.032), (Map){leant, lean});
    if (far) { snap_between(b, &from, 0, 0., c); return; }
    // Sill and head go right through; the sill stops at a door.
    D2s runs = D2S(d2(-0.3, c + 0.3));
    if (g && g->z < 0.02) runs = wild_split(m, runs, g->x - g->w / 2., g->x + g->w / 2., 0.03);
    for (size_t i = 0; i < runs.n; i++) { snap_seed(b, 0x10, SHARED); snap_block(b, BEAM, d3(runs.p[i].c[0], t - 0.12, 0.002), d3(runs.p[i].c[1], t + 0.012, k), through(b, Y0 | Z0), FLAT_); }
    snap_seed(b, 0x11, SHARED); snap_block(b, BEAM, d3(-0.3, t - 0.12, high - k), d3(c + 0.3, t + 0.012, high - 0.012), through(b, Y0), FLAT_);
    double lo = k * 0.95, hi = high - k * 0.95;
    post(b, 0., k, lo, hi, 0x12, SHARED); post(b, c, k, lo, hi, 0x12, SHARED);
    pegs(b, k * 0.25, k * 0.5); pegs(b, c - k * 0.25, k * 0.5); pegs(b, k * 0.25, high - k * 0.5); pegs(b, c - k * 0.25, high - k * 0.5);
    double s = k * 0.86, a = k / 2., e = c - k / 2.;
    if (g) {
        double p = g->x - g->w / 2. - s / 2., q = g->x + g->w / 2. + s / 2., top = g->z + g->h;
        post(b, p, s, lo, hi, 0x20, ITS_OWN); post(b, q, s, lo, hi, 0x21, ITS_OWN);
        snap_seed(b, 0x22, ITS_OWN); snap_block(b, BEAM, d3(p + s / 2. - 0.01, t - 0.12, top), d3(q - s / 2. + 0.01, t + 0.004, top + s), oak(b, 0, Y0 | X0 | X1), FLAT_);
        if (g->z > 0.02) {
            snap_seed(b, 0x23, ITS_OWN); snap_block(b, BEAM, d3(p + s / 2. - 0.01, t - 0.12, g->z - s), d3(q - s / 2. + 0.01, t + 0.004, g->z), oak(b, 0, Y0 | X0 | X1), FLAT_);
            brace(b, d2(p + s / 2., k), d2(g->x - s * 0.35, g->z - s), s * 0.8, 0x24); brace(b, d2(q - s / 2., k), d2(g->x + s * 0.35, g->z - s), s * 0.8, 0x25);
        }
        if (p - s / 2. - a > 0.16) for (int i = 0; i < 2; i++) { snap_seed(b, 0x26 + (uint64_t)i, ITS_OWN); double u = i ? q + s / 2. : a, v = i ? e : p - s / 2.; snap_block(b, BEAM, d3(u - 0.01, t - 0.12, rail - s / 2.), d3(v + 0.01, t - 0.001, rail + s / 2.), oak(b, 0, Y0 | X0 | X1), FLAT_); }
    } else {
        double mid = c / 2.;
        snap_seed(b, 0x30, ITS_OWN); snap_block(b, BEAM, d3(a - 0.01, t - 0.12, rail - s / 2.), d3(e + 0.01, t - 0.003, rail + s / 2.), oak(b, 0, Y0 | X0 | X1), FLAT_);
        if (way == 0) {                                                                                                     // the wild man: a post with an arm and a leg to each side
            post(b, mid, s, lo, hi, 0x31, ITS_OWN);
            for (int i = -1; i < 2; i += 2) { brace(b, d2(mid + i * (mid - a), k), d2(mid + i * s * 0.4, rail - s * 0.3), s * 0.85, 0x32 + (uint64_t)(i + 1)); brace(b, d2(mid + i * s * 0.4, rail + s * 1.2), d2(mid + i * (mid - a) * 0.72, high - k), s * 0.8, 0x36 + (uint64_t)(i + 1)); }
        } else {                                                                                                            // two studs above, a cross below
            for (int i = 0; i < 2; i++) post(b, a + (e - a) * (i ? 0.667 : 0.333), s * 0.9, rail + s * 0.45, hi, 0x31 + (uint64_t)i, ITS_OWN);
            brace(b, d2(a, k), d2(e, rail - s / 2.), s * 0.82, 0x34);
            snap_seed(b, 0x35, ITS_OWN); double l = hypot(e - a, rail - s / 2. - k); Slant q = {e, k, -(e - a) / l, (rail - s / 2. - k) / l};
            snap_block(b, BEAM, d3(-0.05, t - 0.10, -s * 0.41), d3(l + 0.05, t - 0.013, s * 0.41), oak(b, 0, Y0), MAP(slanted, q));
        }
    }
    // Inside: a board along the floor.
    runs = D2S(d2(-0.3, c + 0.3));
    if (g && g->z < 0.02) runs = wild_split(m, runs, g->x - g->w / 2. - 0.09, g->x + g->w / 2. + 0.09, 0.03);
    for (size_t i = 0; i < runs.n && high >= b->h - 1e-9; i++) { snap_seed(b, 0x40, SHARED); snap_draw(b, WOOD, D2S(d2(0.02, 0.13), d2(-0.010, 0.13), d2(-0.022, 0.105), d2(-0.022, -0.004), d2(0.02, -0.004)), runs.p[i].c[0], runs.p[i].c[1], true, FLAT_); }
    snap_between(b, &from, 0, 0., c);
}

// ---- doors and windows
/// Boards round an opening on the inner face, and its reveal.
static void cased(Bench *b, const Gap *g, size_t mat) {
    double a = g->x - g->w / 2., e = g->x + g->w / 2., z = g->z + g->h, t = b->t; Hew h = {0.005, 0.001, 0., 1, 0, -1}; bool down = g->z < 0.02;
    snap_seed(b, 0x50, ITS_OWN);
    for (int i = 0; i < 2; i++) { double p = i ? e : a - 0.085, q = i ? e + 0.085 : a; snap_block(b, mat, d3(p, -0.022, down ? -0.004 : g->z - 0.02), d3(q, 0.02, z + 0.085), h, FLAT_); snap_block(b, mat, d3(i ? e - 0.024 : a - 0.004, -0.016, g->z), d3(i ? e + 0.004 : a + 0.024, t - 0.03, z), h, FLAT_); }
    snap_block(b, mat, d3(a - 0.10, -0.027, z), d3(e + 0.10, 0.02, z + 0.10), h, FLAT_);
    snap_block(b, mat, d3(a, -0.016, z - 0.024), d3(e, t - 0.03, z + 0.004), h, FLAT_);
    if (!down) snap_block(b, mat, d3(a - 0.12, -0.075, g->z - 0.045), d3(e + 0.12, t - 0.03, g->z), h, FLAT_);
    else snap_block(b, mat, d3(a - 0.01, -0.02, -0.10), d3(e + 0.01, t + 0.02, 0.008), h, FLAT_);
}
/// Two casements with their bars, and what is before them.
static void window(Bench *b, const Gap *g, size_t across, size_t down, double y) {
    double a = g->x - g->w / 2. + 0.024, e = g->x + g->w / 2. - 0.024, z0 = g->z + 0.004, z1 = g->z + g->h - 0.024, f = 0.048, r = 0.011; Hew h = {0.005, 0., 0., 1, 0, -1};
    snap_seed(b, 0x60, ITS_OWN);
    size_t wings = g->w > 1.2 ? 3 : 2;
    for (size_t i = 0; i < wings; i++) {
        double p = a + (e - a) * (double)i / (double)wings + 0.0015, q = a + (e - a) * (double)(i + 1) / (double)wings - 0.0015;
        snap_block(b, PAINT, d3(p, y - 0.022, z0), d3(p + f, y + 0.022, z1), h, FLAT_); snap_block(b, PAINT, d3(q - f, y - 0.022, z0), d3(q, y + 0.022, z1), h, FLAT_);
        snap_block(b, PAINT, d3(p + f, y - 0.021, z0), d3(q - f, y + 0.021, z0 + f * 1.3), h, FLAT_); snap_block(b, PAINT, d3(p + f, y - 0.021, z1 - f), d3(q - f, y + 0.021, z1), h, FLAT_);
        for (size_t k = 1; k < across; k++) { double x = p + f + (q - p - 2. * f) * (double)k / (double)across; snap_block(b, PAINT, d3(x - r, y - 0.014, z0 + f), d3(x + r, y + 0.014, z1 - f), (Hew){0.004, 0., 0., 1, Z0 | Z1, 2}, FLAT_); }
        for (size_t k = 1; k < down; k++) { double z = z0 + (z1 - z0) * (double)k / (double)down; snap_block(b, PAINT, d3(p + f, y - 0.013, z - r), d3(q - f, y + 0.013, z + r), (Hew){0.004, 0., 0., 1, X0 | X1, 0}, FLAT_); }
    }
}
static void ledge(Bench *b, const Gap *g) { double a = g->x - g->w / 2., e = g->x + g->w / 2.; Mem *m = b->w.m; snap_seed(b, 0x70, ITS_OWN); snap_draw(b, BEAM, D2S(d2(b->t - 0.10, g->z - 0.05), d2(b->t + 0.075, g->z - 0.05), d2(b->t + 0.080, g->z - 0.012), d2(b->t - 0.10, g->z + 0.018)), a - 0.07, e + 0.07, true, FLAT_); }
/// A shutter laid open against the wall.
static void shutter(Bench *b, double x0, double x1, double z0, double z1) {
    double y = b->t + 0.014; size_t n = b->w.level ? 1 : 13; Hew h = {0.005, 0., 0., 1, 0, -1}; double f = 0.055;
    snap_seed(b, 0x80 + (uint64_t)round(x0 * 100.), ITS_OWN);
    snap_block(b, PAINT, d3(x0, y, z0), d3(x0 + f, y + 0.034, z1), h, FLAT_); snap_block(b, PAINT, d3(x1 - f, y, z0), d3(x1, y + 0.034, z1), h, FLAT_);
    double mid = (z0 + z1) / 2.; const double Z[3] = {z0, mid - f / 2., z1 - f * 1.2};
    for (int i = 0; i < 3; i++) snap_block(b, PAINT, d3(x0 + f, y + 0.001, Z[i]), d3(x1 - f, y + 0.033, Z[i] + f * 1.2), h, FLAT_);
    for (int i = 0; i < 2; i++) {
        double p = Z[i] + f * 1.2, q = Z[i + 1];
        for (size_t k = 0; k < n; k++) { double z = p + (q - p) * ((double)k + 0.5) / (double)n, half = (q - p) / (double)n * 0.62; Mem *m = b->w.m; if (n == 1) snap_block(b, PAINT, d3(x0 + f, y + 0.010, p), d3(x1 - f, y + 0.026, q), h, FLAT_); else snap_draw(b, PAINT, D2S(d2(y + 0.006, z + half), d2(y + 0.026, z - half), d2(y + 0.031, z - half + 0.004), d2(y + 0.011, z + half + 0.004)), x0 + f, x1 - f, false, FLAT_); }
    }
    for (int i = 0; i < 2; i++) { double z = i ? z1 - 0.16 : z0 + 0.13, in = x0 > b->c / 2. ? x0 : x1; snap_block(b, IRON, d3(least(in, in + (x0 > b->c / 2. ? 0.20 : -0.20)), y + 0.032, z - 0.013), d3(most(in, in + (x0 > b->c / 2. ? 0.20 : -0.20)), y + 0.039, z + 0.013), (Hew){0.002, 0., 0., 1, Y0, 0}, FLAT_); }
}
static void leaf(Bench *b) {
    Works *w = &b->w; Mem *m = w->m; Bench d = *b; Gap g; d.is = P_DOOR; gap_of(&d, &g); double wide = g.w - 0.072, high = g.h - 0.046, t = 0.048; Hew h = {0.005, 0.0008, 0., 1, 0, -1}; (void)m;
    snap_seed(b, 1, ITS_OWN);
    // A frame with panels in it, two below and two above.
    double f = 0.105, mid = high * 0.42;
    snap_block(b, PAINT, d3(0., 0., 0.), d3(f, t, high), h, FLAT_); snap_block(b, PAINT, d3(wide - f, 0., 0.), d3(wide, t, high), h, FLAT_);
    const double Z[3][2] = {{0., 0.20}, {mid - f / 2., mid + f / 2.}, {high - f * 1.1, high}};
    for (int i = 0; i < 3; i++) snap_block(b, PAINT, d3(f, 0.0005, Z[i][0]), d3(wide - f, t - 0.0005, Z[i][1]), h, FLAT_);
    snap_block(b, PAINT, d3(wide / 2. - f * 0.4, 0.001, 0.20), d3(wide / 2. + f * 0.4, t - 0.001, high - f), h, FLAT_);
    for (int i = 0; i < 2; i++) for (int k = 0; k < 2; k++) {
        double x0 = k ? wide / 2. + f * 0.4 : f, x1 = k ? wide - f : wide / 2. - f * 0.4, z0 = i ? mid + f / 2. : 0.20, z1 = i ? high - f * 1.1 : mid - f / 2.;
        snap_block(b, PAINT, d3(x0 - 0.01, t * 0.32, z0 - 0.01), d3(x1 + 0.01, t * 0.68, z1 + 0.01), (Hew){.along = 2}, FLAT_);
        if (w->level < 2) snap_block(b, PAINT, d3(x0 + 0.035, t * 0.12, z0 + 0.035), d3(x1 - 0.035, t * 0.88, z1 - 0.035), (Hew){0.012, 0., 0., 1, 0, 2}, FLAT_);
    }
    if (w->level < 2) for (int s = 0; s < 2; s++) {
        double y = s ? t : 0., o = s ? 1. : -1.; D3s l = {0};
        snap_block(b, IRON, d3(wide - 0.075, least(y, y + o * 0.004), 0.95), d3(wide - 0.030, most(y, y + o * 0.004), 1.16), (Hew){0.001, 0., 0., 1, 0, 2}, FLAT_);
        PUSH(m, l, d3(wide - 0.052, y, 1.08)); PUSH(m, l, d3(wide - 0.052, y + o * 0.045, 1.08)); PUSH(m, l, d3(wide - 0.075, y + o * 0.052, 1.08)); PUSH(m, l, d3(wide - 0.165, y + o * 0.048, 1.072));
        snap_bar(b, IRON, l, 0.0085, 8);
    }
}

// ---- posts, floors, stairs
static void corner_out(Bench *b) {
    double t = b->t, k = wide_(b), h = b->h; Hew w = oak(b, 2, Z0);
    snap_seed(b, 1, ITS_OWN); snap_block(b, PLASTER, d3(0.004, 0.004, 0.), d3(t - 0.05, t - 0.05, h - 0.03), (Hew){.along = 2}, FLAT_); snap_lean(b, NULL, true);
    snap_seed(b, 2, ITS_OWN); snap_block(b, BEAM, d3(0.003, 0.003, k * 0.9), d3(t + 0.016, t + 0.016, h - k * 0.9), w, FLAT_);
    // The beams that lie under and over it, halved over each other: one stands out past the other.
    for (int i = 0; i < 2; i++) for (int e = 0; e < 2; e++) {
        double z0 = i ? h - k : 0.002, z1 = i ? h - 0.012 : k, out = (i + e) % 2 ? 0.012 : 0.055; const Mark a = snap_mark(b);
        snap_seed(b, 0x10 + (uint64_t)i, SHARED);
        snap_block(b, BEAM, d3(-0.3, t - 0.12, z0 + (e ? 0.0011 : 0.)), d3(t + out, t + 0.012, z1 - (e ? 0.0011 : 0.)), through(b, 0), FLAT_);
        snap_cut(b, &a, d3(-1., 0., 0.), 0.);
        if (e) snap_swap(b, &a);
    }
}
static void corner_in(Bench *b, double foot) {
    double w = 0.085; Hew h = oak(b, 2, Z0);
    snap_seed(b, 1, ITS_OWN);
    snap_block(b, BEAM, d3(-0.018, -0.018, -0.004), d3(w, w, b->h - 0.004), h, FLAT_);
    if (foot > 0. && b->w.level < 2) snap_block(b, WOOD, d3(-0.032, -0.032, -0.006), d3(w * 0.9, w * 0.9, foot), (Hew){0.006, 0., 0., 1, Z0, 2}, FLAT_);
}
static void end(Bench *b, bool left) {
    double e = most(b->t * 0.86, 0.3), t = b->t, h = b->h, a = left ? -e : 0.002, c = left ? -0.002 : e, k = wide_(b), p = left ? -e - 0.012 : e - k, q = left ? -e + k : e + 0.012;
    snap_seed(b, 1, ITS_OWN); snap_block(b, PLASTER, d3(least(a, c) + (left ? 0.02 : 0.), 0., 0.), d3(most(a, c) - (left ? 0. : 0.02), t - 0.032, h - 0.03), (Hew){.along = 2}, FLAT_); snap_lean(b, NULL, false);
    snap_seed(b, 2, ITS_OWN); snap_block(b, BEAM, d3(p, -0.012, 0.), d3(q, t + 0.010, h - 0.012), oak(b, 2, Z0), FLAT_);
    for (int i = 0; i < 2; i++) { snap_seed(b, 0x10 + (uint64_t)i, SHARED); snap_block(b, BEAM, d3(least(a, c), t - 0.12, i ? h - k : 0.002), d3(most(a, c), t + 0.012, i ? h - 0.012 : k), through(b, Y0 | (left ? X1 : X0)), FLAT_); }
    // The other half of the post that stands across the wall's end.
    if (b->w.level < 2) { const Mark from = snap_mark(b); post(b, 0., k, k * 0.95, h - k * 0.95, 0x12, SHARED); snap_cut(b, &from, d3(left ? 1. : -1., 0., 0.), 0.); }
    if (b->w.level < 2) { Mem *m = b->w.m; snap_seed(b, 0x40, SHARED); snap_draw(b, WOOD, D2S(d2(0.02, 0.13), d2(-0.010, 0.13), d2(-0.022, 0.105), d2(-0.022, -0.004), d2(0.02, -0.004)), least(a, c) + (left ? k * 0.7 : -0.002), most(a, c) - (left ? -0.002 : k * 0.7), true, FLAT_); snap_block(b, BEAM, d3(0. - (left ? e * 0.55 : -e * 0.45), t - 0.10, k), d3(0. - (left ? e * 0.45 : -e * 0.55), t - 0.004, h - k), oak(b, 2, Y0 | Z0 | Z1), FLAT_); }
}
static void floored(Bench *b) {
    const Mark from = snap_mark(b); double d = snap_deep(b->s), c = b->c;
    if (b->w.level >= 2) { snap_slab(b, WOOD, -d, 0.); return; }
    snap_boards(b, WOOD, 0, upper_n(many_of(round(c / 0.185)), 1), -0.030, 0., 0.004, 2.2, (Hew){0.0025, 0.0010 + 0.001 * b->age, 0., 1, Z0, 0}, 0x40);
    snap_slab(b, WOOD, -0.062, -0.020);
    snap_beams(b, BEAM, 1, upper_n(many_of(round(c / 0.66)), 1), 0.145, -d, -0.055, (Hew){0.012, 0., 0., 1, Z1, 0}, 0x42);
    snap_between(b, &from, 0, 0., c); snap_between(b, &from, 1, 0., c);
}
static D3 up_(const void *of, D3 p) { return d3(p.c[0], p.c[1], p.c[2] + p.c[1] * *(const double *)of); }
static void baluster(Bench *b, double r, double h) {
    Mem *m = b->w.m;
    if (b->w.level >= 2) snap_block(b, WOOD, d3(-r * 0.7, -r * 0.7, 0.), d3(r * 0.7, r * 0.7, h), (Hew){.bare = Z0 | Z1, .along = 2}, FLAT_);
    else mason_turned(&b->w, WOOD, D2S(d2(r, 0.), d2(r, h * 0.14), d2(r * 0.62, h * 0.17), d2(r * 0.95, h * 0.32), d2(r * 0.6, h * 0.62), d2(r * 0.6, h * 0.80), d2(r, h * 0.84), d2(r, h)), 8, (Swell){0}, FLAT_);
}
static void stairs(Bench *b) {
    Works *w = &b->w; Mem *m = w->m; size_t n = snap_steps(b->s); double run = (double)snap_run(b->s) * b->c, tread = run / (double)n, rise = b->h / (double)n, g = rise / tread, x0 = 0.09, x1 = b->c - 0.09;
    for (int e = 0; e < 2; e++) {
        double p = e ? x1 : 0.025, q = e ? b->c - 0.025 : x0, x = (p + q) / 2.;
        snap_seed(b, 1 + (uint64_t)e, ITS_OWN);
        snap_draw(b, BEAM, D2S(d2(0.02, 0.), d2(0.26 / g, 0.), d2(run, b->h - 0.26), d2(run, b->h - 0.002), d2(run - 0.03, b->h + 0.04), d2(run - tread, b->h + 0.04), d2(0.02, rise + 0.04 + 0.02 * g)), p, q, true, FLAT_);
        // Posts, a rail, and turned balusters, two to a step.
        for (int k = 0; k < 2; k++) { double y = k ? run - 0.075 : 0.075, z = k ? b->h - 0.35 : -0.004, top = (k ? b->h : 0.) + 1.12; snap_block(b, BEAM, d3(x - 0.048, y - 0.048, z), d3(x + 0.048, y + 0.048, top), (Hew){0.007, 0.001, 0., 2, 0, 2}, FLAT_); snap_hipped(b, BEAM, d2(x - 0.062, y - 0.062), d2(x + 0.062, y + 0.062), top, 0.03, 0.075); }
        snap_block(b, WOOD, d3(x - 0.036, 0.12, 0.88), d3(x + 0.036, run - 0.12, 0.945), (Hew){0.012, 0., 0., 1, Y0 | Y1, 1}, MAP(up_, g));
        size_t many = w->level ? n / 2 : n * 2 - 2;
        for (size_t i = 0; i < many; i++) {
            double y = 0.17 + (run - 0.34) * ((double)i + 0.5) / (double)many, z0 = y * g + rise * 0.8, z1 = y * g + 0.90, h = z1 - z0; const Mark a = snap_mark(b); D3 by = d3(x, y, z0); double r = 0.021;
            snap_seed(b, 0x200 + i + (uint64_t)e * 256, ITS_OWN);
            baluster(b, r, h);
            snap_shift(b, &a, by);
        }
    }
    for (size_t i = 0; i < n; i++) {
        double y = tread * (double)i, z = rise * (double)(i + 1);
        snap_seed(b, 0x10 + i, ITS_OWN);
        snap_block(b, WOOD, d3(x0 - 0.01, y - 0.028, z - 0.036), d3(x1 + 0.01, y + tread + (i + 1 < n ? 0.012 : -0.002), z), (Hew){0.007, 0.001, 0., 3, X0 | X1, 0}, FLAT_);
        snap_block(b, WOOD, d3(x0 - 0.01, y, z - rise - 0.002), d3(x1 + 0.01, y + 0.020, z - 0.034), (Hew){.bare = X0 | X1, .along = 0}, FLAT_);
    }
    snap_fascia(b, WOOD, run, b->h, true);
}
static const double RAIL_AT = -0.13;
static void railing(Bench *b, double x0, double x1) {
    Mem *m = b->w.m; double y = RAIL_AT;
    snap_seed(b, 1, SHARED);
    snap_draw(b, WOOD, D2S(d2(y - 0.045, -0.004), d2(y + 0.045, -0.004), d2(y + 0.045, 0.045), d2(y, 0.058), d2(y - 0.045, 0.045)), x0, x1, true, FLAT_);
    snap_draw(b, WOOD, D2S(d2(y - 0.028, 0.905), d2(y + 0.028, 0.905), d2(y + 0.044, 0.935), d2(y + 0.036, 0.968), d2(y, 0.980), d2(y - 0.036, 0.968), d2(y - 0.044, 0.935)), x0, x1, true, FLAT_);
}
static void rail_post(Bench *b) {
    double a = RAIL_AT;
    for (int e = 0; e < 2; e++) { const Mark from = snap_mark(b); railing(b, a, 0.003); if (e) snap_swap(b, &from); }
    snap_seed(b, 2, ITS_OWN);
    snap_block(b, BEAM, d3(a - 0.048, a - 0.048, -0.004), d3(a + 0.048, a + 0.048, 1.08), (Hew){0.007, 0.001, 0., 2, 0, 2}, FLAT_);
    snap_hipped(b, BEAM, d2(a - 0.062, a - 0.062), d2(a + 0.062, a + 0.062), 1.08, 0.03, 0.075);
}
static void rail(Bench *b) {
    Works *w = &b->w; double y = RAIL_AT, c = b->c; size_t n = upper_n(many_of(round(c / 0.145)), 1);
    railing(b, 0., c);
    if (w->level) n = upper_n(n / 2, 1);
    for (size_t i = 0; i < n; i++) {
        double x = c * ((double)i + 0.5) / (double)n, z0 = 0.045, h = 0.865, r = 0.022; const Mark a = snap_mark(b); D3 by = d3(x, y, z0);
        snap_seed(b, 0x20 + i, ITS_OWN);
        baluster(b, r, h);
        snap_shift(b, &a, by);
    }
    snap_fascia(b, WOOD, 0., 0., false);
}
static void pillar(Bench *b) {
    double r = most(b->t * 0.42, 0.09), h = b->h; Hew k = oak(b, 2, Z0);
    snap_seed(b, 1, ITS_OWN);
    snap_block(b, STONE, d3(-r * 1.45, -r * 1.45, -0.01), d3(r * 1.45, r * 1.45, 0.34), (Hew){0.018, 0.004, 0., 2, Z0, 2}, FLAT_);
    snap_block(b, BEAM, d3(-r, -r, 0.33), d3(r, r, h - 0.17), k, FLAT_);
    snap_block(b, BEAM, d3(-r * 3.4, -r * 0.94, h - 0.18), d3(r * 3.4, r * 0.94, h - 0.004), oak(b, 0, 0), FLAT_);
    for (int e = -1; e < 2; e += 2) { double l = r * 3.1; Slant s = {e * r * 0.75, h - 0.18 - l * 0.86, e * 0.7071, 0.7071}; double w = r * 0.55; snap_block(b, BEAM, d3(0., -r * 0.62, -w / 2.), d3(l * 1.22, r * 0.62, w / 2.), oak(b, 0, 0), MAP(slanted, s)); }
}
static D3 about_(const void *of, D3 p) { const D3 *mid = of; return d3(2. * mid->c[0] - p.c[0], -p.c[1], p.c[2]); }
/// What a square leaf hangs in under a round arch: two posts, a head, and boards up to the arch.
static void framed(Bench *b, const Gap *hole) {
    Mem *m = b->w.m; Bench d = *b; Gap g; d.is = P_DOOR; gap_of(&d, &g); double y = b->t * 0.40, half = g.w / 2. - 0.024, top = g.h - 0.024, r = hole->w / 2. + 0.012, s = hole->h - hole->w / 2.; Hew h = {0.006, 0.001, 0., 1, 0, -1};
    snap_seed(b, 0xA0, ITS_OWN);
    for (int e = -1; e < 2; e += 2) { double p = hole->x + e * half, q = hole->x + e * r; snap_block(b, PAINT, d3(least(p, q), y - 0.035, 0.), d3(most(p, q), y + 0.075, top - 0.06), h, FLAT_); }
    snap_block(b, PAINT, d3(hole->x - r * 0.985, y - 0.037, top), d3(hole->x + r * 0.985, y + 0.077, top + 0.07), h, FLAT_);
    // Boards from the middle out, each up to the arch.
    for (int i = -3; i < 3; i++) {
        double p = hole->x + r * i / 3., q = hole->x + r * (i + 1) / 3. - 0.004, u = p - hole->x, v = q - hole->x, zu = s + sqrt(most(r * r - u * u, 0.)), zv = s + sqrt(most(r * r - v * v, 0.)); D2s o = {0};
        if (most(zu, zv) < top + 0.05) continue;
        PUSH(m, o, d2(p, top + 0.03)); PUSH(m, o, d2(q, top + 0.03)); if (zv > top + 0.04) PUSH(m, o, d2(q, zv));
        PUSH(m, o, d2((p + q) / 2., s + sqrt(r * r - (u + v) * (u + v) / 4.))); if (zu > top + 0.04) PUSH(m, o, d2(p, zu));
        for (int f = 0; f < 2; f++) { const Mark a = snap_mark(b); snap_plate(b, PAINT, o, f ? -y - 0.03 : y + 0.01, 0.018, 0.005, FLAT_); if (f) { D3 mid = d3(hole->x, 0., 0.); snap_move(b, &a, about_, &mid); } }
    }
}
/// A moulded beam between two storeys.
static D2s string(Bench *b) { Mem *m = b->w.m; double t = b->t; return D2S(d2(t - 0.03, -0.01), d2(t + 0.030, 0.), d2(t + 0.036, 0.045), d2(t + 0.062, 0.070), d2(t + 0.074, 0.115), d2(t + 0.112, 0.130), d2(t + 0.112, 0.165), d2(t - 0.03, 0.205)); }

static void arched(Bench *b, const Gap *g) {
    double k = wide_(b), a = g->x - g->w / 2., e = g->x + g->w / 2., z = g->h;
    for (int i = 0; i < 2; i++) { snap_seed(b, 0x90 + (uint64_t)i, ITS_OWN); double x = i ? e : a, s = i ? -1. : 1., l = 0.52; Slant q = {x - s * 0.03, z - l * 0.76, s * 0.7071, 0.7071}; snap_block(b, BEAM, d3(0., 0.05, -k * 0.36), d3(l * 1.12, b->t - 0.05, k * 0.36), oak(b, 0, 0), MAP(slanted, q)); }
    cased(b, g, BEAM);
}
static void gable(Bench *b, double high, int side) { timbered(b, high, NULL, side == 0 ? 1 : 0); }
static const Slope ROOF = {.tile = TILE, .wood = WOOD, .wall = BEAM, .metal = IRON, .kind = 1, .over = 0.36, .gable = gable};

bool snap_house_make(Bench *b) {
    Gap g; bool open = gap_of(b, &g); Works *w = &b->w; double y = b->t * 0.62;
    switch (b->is) {
        case P_WALL: timbered(b, b->h, NULL, 0); return true;
        case P_WALL2: timbered(b, b->h, NULL, 1); return true;
        case P_WINDOW: case P_WINDOW2:
            timbered(b, b->h, &g, 0);
            if (w->level >= 2) return open;
            cased(b, &g, PAINT); window(b, &g, 2, b->is == P_WINDOW ? 4 : 3, y); ledge(b, &g);
            if (b->is == P_WINDOW2) for (int i = 0; i < 2; i++) { double x = g.w / 2., s = i ? 1. : -1., p = g.x + s * (x + 0.012), q = g.x + s * (x + 0.012 + x * 0.98); shutter(b, least(p, q), most(p, q), g.z + 0.012, g.z + g.h + 0.01); }
            return true;
        case P_DOOR: timbered(b, b->h, &g, 0); if (w->level < 2) cased(b, &g, PAINT); return true;
        case P_ARCH: timbered(b, b->h, &g, 0); if (w->level < 2) arched(b, &g); return true;
        case P_CORNER_OUT: corner_out(b); return true;
        case P_CORNER_IN: corner_in(b, 0.145); return true;
        case P_END_LEFT: case P_END_RIGHT: end(b, b->is == P_END_LEFT); return true;
        case P_PILLAR: pillar(b); return true;
        case P_BASE: case P_BASE_WINDOW: case P_BASE_DOOR: {
            Stretch s = {0., b->c, b->h, {0}, true, true}; if (b->is != P_BASE) PUSH(w->m, s.holes, ((Hole){g.x, g.w, g.z, g.h, g.arch}));
            stone_wall(b, &BASE, &s);
            if (b->is == P_BASE_DOOR && w->level < 2) framed(b, &g);
            if (b->is == P_BASE_WINDOW && w->level < 2) { window(b, &g, 1, 3, y); Hew h = {0.006, 0.001, 0., 1, 0, -1}; snap_seed(b, 0x51, ITS_OWN); double a = g.x - g.w / 2., e = g.x + g.w / 2., z = g.z + g.h; for (int i = 0; i < 2; i++) snap_block(b, PAINT, d3(i ? e - 0.03 : a - 0.002, y - 0.05, g.z), d3(i ? e + 0.002 : a + 0.03, y + 0.05, z), h, FLAT_); snap_block(b, PAINT, d3(a, y - 0.05, z - 0.03), d3(e, y + 0.05, z + 0.002), h, FLAT_); }
            return true;
        }
        case P_BASE_OUT: stone_out(b, &BASE, b->h); return true;
        case P_BASE_IN: stone_in(b, &BASE, b->h); return true;
        case P_FLOOR: case P_FLOOR2: floored(b); return true;
        case P_STAIRS: stairs(b); return true;
        case P_RAIL: rail(b); return true;
        case P_RAIL_POST: rail_post(b); return true;
        case P_TRIM: { const Mark a = snap_mark(b); snap_seed(b, 1, SHARED); snap_draw(b, BEAM, string(b), -0.1, b->c + 0.1, false, FLAT_); snap_between(b, &a, 0, 0., b->c); return true; }
        case P_TRIM_OUT: for (int e = 0; e < 2; e++) { const Mark a = snap_mark(b); snap_seed(b, 1, SHARED); snap_draw(b, BEAM, string(b), 0., b->t + 0.13, false, FLAT_); snap_cut(b, &a, d3(0.70710678118654752, -0.70710678118654752, 0.), 0.); if (e) snap_swap(b, &a); } return true;
        case P_LEAF: leaf(b); return true;
        case P_PANE: case P_PANE2: case P_BASE_PANE: { Mem *m = w->m; D2s o = D2S(d2(g.x - g.w / 2. + 0.05, g.z + 0.04), d2(g.x + g.w / 2. - 0.05, g.z + 0.04), d2(g.x + g.w / 2. - 0.05, g.z + g.h - 0.05), d2(g.x - g.w / 2. + 0.05, g.z + g.h - 0.05)); snap_seed(b, 1, ITS_OWN); mason_slab(w, GLASS, &o, 1, y - 0.002, y + 0.002, FLAT_); return true; }
        default: return slope_make(b, &ROOF);
    }
}

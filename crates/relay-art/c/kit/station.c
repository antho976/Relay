// A station in space, a bunker, a laboratory: ribs, bevelled plates, light in slots, pipes that run from wall to wall.
#include "kit/in.h"
#include "world/props.h"

enum { HULL, FRAME, DECK, ACCENT, LIGHT, GLASS, STEEL };
/// Heights are given for a wall of four metres.
static double up(const Bench *b, double z) { return z * b->h / 4.; }
static D3 behind(const void *of, D3 p) { return d3(p.c[0], *(const double *)of - p.c[1], p.c[2]); }
#define OUTSIDE_(b) ((Map){behind, &(b)->t})

typedef struct { double x, z0, z1, w, cut; bool round; } Port;                      // what opens in a wall: an oblong with its corners off, or round
static Port port_of(const Bench *b) {
    double c = b->c / 2.;
    switch (b->is) {
        case P_WINDOW: case P_PANE: return (Port){c, up(b, 0.98), up(b, 2.62), b->c - 1.10, 0.22, false};
        case P_WINDOW2: case P_PANE2: return (Port){c, up(b, 1.72) - 0.46, up(b, 1.72) + 0.46, 0.92, 0.27, true};
        case P_DOOR: return (Port){c, 0., up(b, 2.55), least(1.80, b->c - 1.3), 0.26, false};
        case P_ARCH: return (Port){c, 0., up(b, 3.25), least(b->c - 1.0, b->c - 2. * b->t - 0.30), 0.45, false};
        default: return (Port){0};
    }
}
bool snug_station_hole(Bench *b, Hole *o) { Port p = port_of(b); if (!(p.w > 0.)) return false; *o = (Hole){p.x, p.w, p.z0, p.z1 - p.z0, false}; return true; }
bool snug_station_hinge(Bench *b, D3 *at) { Bench d = *b; d.is = P_DOOR; Port p = port_of(&d); *at = d3(p.x - p.w / 2., b->t / 2., 0.012); return true; }
static D2s port_line(Mem *m, const Port *p, double more, size_t seg) {
    if (p->round) { D2s v = {0}; double r = p->w / 2. + more, z = (p->z0 + p->z1) / 2.; for (size_t i = 0; i < seg; i++) { double a = TAU64 * (double)i / (double)seg; PUSH(m, v, d2(p->x + r * cos(a), z + r * sin(a))); } return v; }
    double x0 = p->x - p->w / 2. - more, x1 = p->x + p->w / 2. + more, z0 = p->z0 > 0.02 ? p->z0 - more : p->z0, z1 = p->z1 + more, c = p->cut + more * 0.41;
    if (p->z0 > 0.02) return D2S(d2(x0 + c, z0), d2(x1 - c, z0), d2(x1, z0 + c), d2(x1, z1 - c), d2(x1 - c, z1), d2(x0 + c, z1), d2(x0, z1 - c), d2(x0, z0 + c));
    return D2S(d2(x0, z0), d2(x1, z0), d2(x1, z1 - c), d2(x1 - c, z1), d2(x0 + c, z1), d2(x0, z1 - c));
}
/// A frame between two lines of as many points, from y0 to y1, its front edge bevelled.
static void framed(Bench *b, size_t mat, D2s in, D2s out, double y0, double y1, double bevel, bool shut, Map at) {
    Works *w = &b->w; Mem *m = w->m; Skin *k = mason_part(w, mat); size_t from = k->tris.n, n = in.n; float s = (float)(NEXT(w->cut) * 7.);
    if (w->level) bevel = 0.;
    enum { ROWS = 5 };
    // Round the section: inner edge back to front, over the front, outer edge back.
    const double t[ROWS + 1] = {0., 0., bevel, 1., 1., 1.}, y[ROWS + 1] = {y1, y0 + bevel, y0, y0, y0 + bevel, y1};
    uint32_t id[ROWS + 1][40];
    if (n > 40) give_up("a frame of too many sides");
    for (int r = 0; r <= ROWS; r++) for (size_t i = 0; i < n; i++) {
        double far = hypot(out.p[i].c[0] - in.p[i].c[0], out.p[i].c[1] - in.p[i].c[1]), f = r == 2 ? least(t[r] / far, 0.4) : r == 3 ? most(1. - bevel / far, 0.6) : t[r];
        id[r][i] = skin_point(m, k, small(map_at(at, d3(in.p[i].c[0] + (out.p[i].c[0] - in.p[i].c[0]) * f, y[r], in.p[i].c[1] + (out.p[i].c[1] - in.p[i].c[1]) * f))));
    }
    double run = 0.;
    for (size_t i = 0; i < n; i++) {
        size_t j = (i + 1) % n; double far = hypot(out.p[j].c[0] - out.p[i].c[0], out.p[j].c[1] - out.p[i].c[1]);
        if (shut || i) for (int r = 0; r < ROWS; r++) {
            float u0 = s + (float)run, u1 = s + (float)(run + far), v0 = s + (float)r * 0.08f, v1 = v0 + 0.08f;
            skin_quad(m, k, (uint32_t[]){id[r][i], id[r][j], id[r + 1][j], id[r + 1][i]}, (V2[]){uv2(u0, v0), uv2(u1, v0), uv2(u1, v1), uv2(u0, v1)});
            if (r == 1 || r == 3) for (size_t f = k->tris.n - 2; f < k->tris.n; f++) k->wear.p[f] = 1.f;
        }
        run += far;
    }
    // Which way round it came out is asked of its front.
    V3 a = k->p.p[id[2][0]], c = k->p.p[id[2][1]], e = k->p.p[id[3][0]], nn = cross(sub(c, a), sub(e, a)), q = small(dsub(map_at(at, d3(0., -1., 0.)), map_at(at, d3(0., 0., 0.))));
    (void)nn; (void)q;
    size_t first = from + 4; Tri t0 = AT(k->tris, first); V3 g = cross(sub(k->p.p[t0.v[1]], k->p.p[t0.v[0]]), sub(k->p.p[t0.v[2]], k->p.p[t0.v[0]]));
    if (dot(g, q) < 0.f) for (size_t f = from; f < k->tris.n; f++) { uint32_t v = k->tris.p[f].v[1]; k->tris.p[f].v[1] = k->tris.p[f].v[2]; k->tris.p[f].v[2] = v; V2 u = k->uv.p[f * 3 + 1]; k->uv.p[f * 3 + 1] = k->uv.p[f * 3 + 2]; k->uv.p[f * 3 + 2] = u; }
    mason_one(w, mat);
}
static D3 leant(const void *of, D3 p) { const Bench *b = of; if (p.c[2] > b->h - 0.02) p.c[2] -= 0.03 * p.c[1] / b->t; return p; }
/// The plates from x0 to x1 that a port leaves: whole, or left and right of it.
static D2s clear_of(Mem *m, const Port *p, double x0, double x1, double z0, double z1) {
    D2s o = D2S(d2(x0, x1));
    if (p->w > 0. && z1 > p->z0 - 0.10 && z0 < p->z1 + 0.10) o = wild_split(m, o, p->x - p->w / 2. - 0.17, p->x + p->w / 2. + 0.17, 0.09);
    return o;
}
static void plates(Bench *b, const Port *p, size_t mat, double x0, double x1, double z0, double z1, double y, double deep, double cut, size_t n, Map at) {
    Mem *m = b->w.m;
    for (size_t i = 0; i < n; i++) {
        double a = x0 + (x1 - x0) * (double)i / (double)n + 0.006, e = x0 + (x1 - x0) * (double)(i + 1) / (double)n - 0.006; D2s left = clear_of(m, p, a, e, z0, z1);
        for (size_t k = 0; k < left.n; k++) snug_plate(b, mat, snug_oct(m, left.p[k].c[0], left.p[k].c[1], z0, z1, cut), y, deep, 0.010, at);
    }
}
/// A bar of light in a slot.
static void lit(Bench *b, double x0, double x1, double z, double high, double y, Map at) {
    Mem *m = b->w.m;
    snug_plate(b, LIGHT, snug_oct(m, x0 + 0.02, x1 - 0.02, z - high / 2., z + high / 2., 0.), y + 0.012, 0.03, 0.004, at);
}
static void pipes(Bench *b, double x0, double x1) {
    Mem *m = b->w.m;
    static const struct { double y, z, r; size_t mat; } P[] = {{-0.030, 3.66, 0.036, STEEL}, {-0.022, 3.77, 0.024, STEEL}, {-0.022, 3.835, 0.024, ACCENT}};
    for (size_t i = 0; i < COUNT(P); i++) { D2s v = {0}; size_t n = b->w.level ? 6 : 12; for (size_t k = 0; k < n; k++) { double a = -TAU64 * (double)k / (double)n; PUSH(m, v, d2(P[i].y + P[i].r * cos(a), up(b, P[i].z) + P[i].r * sin(a))); } snug_seed(b, 0x40 + i, SHARED); snug_draw(b, P[i].mat, v, x0, x1, true, FLAT_); }
}
static void walled(Bench *b, double long_) {
    Works *w = &b->w; Mem *m = w->m; const Port p = port_of(b); const Mark from = snug_mark(b); double t = b->t, h = b->h; bool second = b->is == P_WALL2, far = w->level >= 2;
    size_t bays = upper_n(many_of(round(long_ / 4.)), 1); double bay = long_ / (double)bays;
    // Its frame, as thick as the wall less what lies on it.
    D2s foot = D2S(d2(-0.3, 0.)); RD2sList loops = {0};
    PUSH(m, loops, foot);
    if (p.w > 0.) { D2s o = port_line(m, &p, 0.02, 24); if (p.z0 > 0.02) PUSH(m, loops, o); else { PUSH(m, foot, o.p[0]); for (size_t i = o.n; i-- > 2;) PUSH(m, foot, o.p[i]); PUSH(m, foot, o.p[1]); } }
    PUSH(m, foot, d2(long_ + 0.3, 0.)); PUSH(m, foot, d2(long_ + 0.3, h - 0.004)); PUSH(m, foot, d2(-0.3, h - 0.004));
    loops.p[0] = foot;
    snug_seed(b, 1, SHARED);
    mason_slab(w, far ? HULL : FRAME, loops.p, loops.n, far ? 0. : 0.045, t - (far ? 0. : 0.045), (Map){leant, b});
    if (far) { snug_between(b, &from, 0, 0., long_); return; }
    // The foot: it stands out over the floor, all along, but where one walks through.
    D2s runs = D2S(d2(-0.3, long_ + 0.3));
    if (p.w > 0. && p.z0 < 0.02) runs = wild_split(m, runs, p.x - p.w / 2. - 0.12, p.x + p.w / 2. + 0.12, 0.05);
    for (size_t i = 0; i < runs.n; i++) { snug_seed(b, 0x10, SHARED); snug_draw(b, FRAME, D2S(d2(0.06, 0.16), d2(-0.012, 0.16), d2(-0.045, 0.125), d2(-0.045, -0.006), d2(0.06, -0.006)), runs.p[i].c[0], runs.p[i].c[1], true, FLAT_); }
    for (size_t k = 0; k < bays; k++) {
        double x0 = bay * (double)k + 0.17, x1 = bay * (double)(k + 1) - 0.17, mid = (x0 + x1) / 2.;
        snug_seed(b, 0x100 + k, ITS_OWN);
        plates(b, &p, HULL, x0, x1, up(b, 0.19), up(b, 0.93), 0.004, 0.05, 0.05, 3, FLAT_);
        if (!(p.w > 0.)) {
            if (second) {
                // A grille and a hatch.
                double g0 = mid + 0.06, g1 = x1 - 0.05;
                plates(b, &p, HULL, x0, mid, up(b, 0.97), up(b, 2.52), 0., 0.05, 0.09, 1, FLAT_);
                snug_plate(b, HULL, snug_oct(m, x0 + 0.32, mid - 0.32, up(b, 1.25), up(b, 2.12), 0.07), -0.022, 0.03, 0.010, FLAT_);
                snug_plate(b, ACCENT, snug_oct(m, x0 + 0.40, mid - 0.40, up(b, 1.98), up(b, 2.03), 0.), -0.027, 0.02, 0.002, FLAT_);
                for (int i = 0; i < 2; i++) snug_block(b, STEEL, d3(mid - 0.42, -0.055, up(b, i ? 1.75 : 1.45)), d3(mid - 0.36, -0.015, up(b, i ? 1.90 : 1.60)), (Hew){0.006, 0., 0., 1, Y1, 2}, FLAT_);
                framed(b, FRAME, snug_oct(m, g0 + 0.09, g1 - 0.09, up(b, 1.15), up(b, 2.34), 0.08), snug_oct(m, g0, g1, up(b, 0.98), up(b, 2.51), 0.12), -0.012, 0.045, 0.012, true, FLAT_);
                for (int i = 0; i < 11; i++) { double z = up(b, 1.19) + (up(b, 2.30) - up(b, 1.19)) * i / 10.; snug_draw(b, STEEL, D2S(d2(-0.002, z - 0.028), d2(0.004, z - 0.032), d2(0.040, z + 0.024), d2(0.034, z + 0.028)), g0 + 0.09, g1 - 0.09, true, FLAT_); }
            } else plates(b, &p, HULL, x0, x1, up(b, 0.97), up(b, 2.52), 0., 0.05, 0.10, 2, FLAT_);
        } else plates(b, &p, HULL, x0, x1, up(b, 0.97), up(b, 2.52), 0., 0.05, 0.06, 1, FLAT_);
        if (p.z1 < up(b, 2.52) || p.z0 > up(b, 2.7)) lit(b, x0, x1, up(b, 2.60), 0.05, 0., FLAT_);
        plates(b, &p, HULL, x0, x1, up(b, 2.68), up(b, 3.50), 0.004, 0.05, 0.07, 2, FLAT_);
        // Screws, where a hand would look for them.
        if (!w->level && !(p.w > 0.)) for (int i = 0; i < 8; i++) wares_nail(w, STEEL, d3(i % 2 ? x1 - 0.045 : x0 + 0.045, 0.004, up(b, (const double[]){0.26, 0.86, 2.75, 3.43}[i / 2])), d3(0., -1., 0.), 0.011);
        // Clips that hold the pipes.
        for (int i = 0; i < 2; i++) { double x = x0 + (x1 - x0) * (i ? 0.78 : 0.22); snug_block(b, FRAME, d3(x - 0.022, -0.075, up(b, 3.60)), d3(x + 0.022, 0.05, up(b, 3.88)), (Hew){0.008, 0., 0., 1, Y1, 2}, FLAT_); }
    }
    pipes(b, -0.3, long_ + 0.3);
    // Ribs, one across each joint.
    for (size_t k = 0; k <= bays; k++) {
        double x = bay * (double)k; snug_seed(b, 0x20, SHARED);
        snug_block(b, FRAME, d3(x - 0.155, -0.060, 0.), d3(x + 0.155, 0.06, up(b, 3.56)), (Hew){0.030, 0., 0., 1, Y1 | Z0, 2}, FLAT_);
        snug_plate(b, HULL, snug_oct(m, x - 0.105, x + 0.105, up(b, 0.30), up(b, 2.45), 0.04), -0.082, 0.03, 0.010, FLAT_);
        snug_plate(b, ACCENT, snug_oct(m, x - 0.105, x + 0.105, up(b, 2.55), up(b, 2.65), 0.015), -0.080, 0.03, 0.006, FLAT_);
        snug_block(b, FRAME, d3(x - 0.155, -0.10, up(b, 3.90)), d3(x + 0.155, 0.06, h - 0.012), (Hew){0.020, 0., 0., 1, Y1, 0}, FLAT_);
    }
    // Outside: the hull's plates, their joints elsewhere in each row, one of them across the joint between two walls.
    static const double ROW[4] = {0., 1.34, 2.72, 4.}; const Map out = OUTSIDE_(b);
    for (int r = 0; r < 3; r++) {
        Rolls d = rolls_new(b->set, 0x700 + (uint64_t)r); double z0 = up(b, ROW[r]) + 0.007, z1 = r == 2 ? h - 0.016 : up(b, ROW[r + 1]) - 0.007, left = r % 2 ? 0.42 : 0.86, right = r % 2 ? 0.88 : 0.46; (void)d;
        for (int e = 0; e < 2; e++) { double x = e ? long_ : 0.; snug_seed(b, 0x710 + (uint64_t)r, SHARED); snug_plate(b, HULL, snug_oct(m, x - left + 0.007, x + right - 0.007, z0, z1, 0.035), 0., 0.05, 0.011, out); }
        size_t n = upper_n(many_of(round((long_ - left - right) / 1.35)), 1); Rolls o = rolls_new(b->own, 0x720 + (uint64_t)r);
        for (size_t i = 0; i < n; i++) {
            double a = right + (long_ - left - right) * (double)i / (double)n + 0.007, e = right + (long_ - left - right) * (double)(i + 1) / (double)n - 0.007, lift = FROM(o, -0.006, 0.010); D2s free_ = clear_of(m, &p, a, e, z0, z1);
            snug_seed(b, 0x730 + (uint64_t)r * 16 + i, ITS_OWN);
            for (size_t q = 0; q < free_.n; q++) snug_plate(b, HULL, snug_oct(m, free_.p[q].c[0], free_.p[q].c[1], z0, z1, 0.035), lift, 0.06, 0.011, out);
            if (p.w > 0. || w->level) continue;
            // Here and there something bolted on.
            double x = a + (e - a) * FROM(o, 0.3, 0.7), z = z0 + (z1 - z0) * FROM(o, 0.3, 0.7), what = NEXT(o);
            if (what < 0.30) { snug_plate(b, FRAME, snug_oct(m, x - 0.20, x + 0.20, z - 0.13, z + 0.13, 0.04), -0.045, 0.05, 0.012, out); for (int j = 0; j < 4; j++) snug_block(b, STEEL, d3(x - 0.15, -0.056, z - 0.09 + 0.05 * j), d3(x + 0.15, -0.04, z - 0.065 + 0.05 * j), (Hew){0.003, 0., 0., 1, Y1, 0}, out); }
            else if (what < 0.52) { D3s g = {0}; double y = t + 0.075; PUSH(m, g, d3(x - 0.26, t - 0.01, z)); PUSH(m, g, d3(x - 0.26, y, z)); PUSH(m, g, d3(x + 0.26, y, z)); PUSH(m, g, d3(x + 0.26, t - 0.01, z)); snug_bar(b, ACCENT, g, 0.015, 8); }
        }
    }
    if (p.w > 0.) {
        D2s in = port_line(m, &p, 0., 24), rim = port_line(m, &p, p.round ? 0.115 : 0.14, 24); bool shut = p.z0 > 0.02;
        for (int f = 0; f < 2; f++) { snug_seed(b, 0x800 + (uint64_t)f, ITS_OWN); framed(b, FRAME, in, rim, -0.052, t / 2., 0.022, shut, f ? out : FLAT_); }
        if (b->is == P_DOOR || b->is == P_ARCH) {
            Port wide = p; double z = p.z1 - p.cut - 0.05;
            for (int f = 0; f < 2; f++) for (int e = 0; e < 2; e++) {
                double x = e ? wide.x + wide.w / 2. + 0.07 : wide.x - wide.w / 2. - 0.07;
                snug_plate(b, LIGHT, snug_oct(m, x - 0.018, x + 0.018, 0.35, z - 0.25, 0.), -0.058, 0.02, 0.003, f ? out : FLAT_);
                snug_plate(b, ACCENT, snug_oct(m, x - 0.055, x + 0.055, 0.12, 0.28, 0.02), -0.060, 0.02, 0.004, f ? out : FLAT_);
            }
            snug_block(b, FRAME, d3(p.x - p.w / 2. - 0.10, -0.05, -0.12), d3(p.x + p.w / 2. + 0.10, t + 0.05, 0.007), (Hew){0.006, 0., 0., 1, Z0, 0}, FLAT_);
            for (int i = 0; i < 2; i++) snug_block(b, STEEL, d3(p.x - p.w / 2., t * (i ? 0.72 : 0.22), -0.01), d3(p.x + p.w / 2., t * (i ? 0.78 : 0.28), 0.012), (Hew){0.003, 0., 0., 1, Z0, 0}, FLAT_);
        }
    }
    snug_between(b, &from, 0, 0., long_);
}

// ---- corners, ends, pillars
static D2s chamfered(Mem *m, double lo, double hi, double cut) { return D2S(d2(lo, lo), d2(hi, lo), d2(hi, hi - cut), d2(hi - cut, hi), d2(lo, hi)); }
static void corner_out(Bench *b) {
    static const double ROW[4] = {0., 1.34, 2.72, 4.}; Mem *m = b->w.m; double t = b->t, cut = t * 0.42;
    snug_seed(b, 1, ITS_OWN);
    snug_prism(b, FRAME, chamfered(m, 0.004, t - 0.045, cut - 0.026), 0., b->h - 0.03, 0.); snug_lean(b, NULL, true);
    if (b->w.level >= 2) return;
    for (int r = 0; r < 3; r++) {
        // As the walls' own plates are cut off here, so do these begin: one skin round the corner, bevelled above and below.
        double z0 = up(b, ROW[r]) + 0.007, z1 = r == 2 ? b->h - 0.016 : up(b, ROW[r + 1]) - 0.007, e = 0.011; D2s line = {0}; const Mark a = snug_mark(b); Skin *k = mason_part(&b->w, HULL); size_t from = k->tris.n;
        PUSH(m, line, d2(0., t)); PUSH(m, line, d2(t - cut, t)); PUSH(m, line, d2(t, t - cut)); PUSH(m, line, d2(t, 0.));
        const double z[4] = {z0, z0 + e, z1 - e, z1}, in[4] = {e, 0., 0., e}; uint32_t id[4][4]; double run = 0.; static const double NX[4] = {0., 0.4142, 1., 1.}, NY[4] = {1., 1., 0.4142, 0.};
        snug_seed(b, 0x710 + (uint64_t)r, SHARED);
        float s = (float)(NEXT(b->w.cut) * 7.);
        for (int i = 0; i < 4; i++) for (int q = 0; q < 4; q++) id[i][q] = skin_point(m, k, small(d3(line.p[i].c[0] - NX[i] * in[q], line.p[i].c[1] - NY[i] * in[q], z[q])));
        for (int i = 0; i < 3; i++) { double far = hypot(line.p[i + 1].c[0] - line.p[i].c[0], line.p[i + 1].c[1] - line.p[i].c[1]); for (int q = 0; q < 3; q++) { skin_quad(m, k, (uint32_t[]){id[i + 1][q], id[i][q], id[i][q + 1], id[i + 1][q + 1]}, (V2[]){uv2(s + (float)(run + far), (float)z[q]), uv2(s + (float)run, (float)z[q]), uv2(s + (float)run, (float)z[q + 1]), uv2(s + (float)(run + far), (float)z[q + 1])}); if (q != 1) for (size_t f = k->tris.n - 2; f < k->tris.n; f++) k->wear.p[f] = 1.f; } run += far; }
        (void)a; (void)from;
        mason_one(&b->w, HULL);
    }
}
static void corner_in(Bench *b) {
    Mem *m = b->w.m; double r = 0.172, h = b->h; D2s o = D2S(d2(-0.098, -0.04), d2(-0.04, -0.098), d2(r, -0.098), d2(r, r), d2(-0.098, r));
    snug_seed(b, 1, ITS_OWN);
    snug_prism(b, FRAME, o, 0., h - 0.012, 0.);
    if (b->w.level >= 2) return;
    snug_prism(b, HULL, D2S(d2(-0.121, -0.058), d2(-0.058, -0.121), d2(r * 0.72, -0.121), d2(r * 0.72, r * 0.72), d2(-0.121, r * 0.72)), up(b, 0.30), up(b, 2.45), 0.010);
    snug_prism(b, ACCENT, D2S(d2(-0.119, -0.050), d2(-0.056, -0.119), d2(r * 0.72, -0.119), d2(r * 0.72, r * 0.72), d2(-0.119, r * 0.72)), up(b, 2.55), up(b, 2.65), 0.006);
    snug_prism(b, FRAME, D2S(d2(-0.142, -0.068), d2(-0.068, -0.142), d2(r, -0.142), d2(r, r), d2(-0.142, r)), -0.006, 0.17, 0.02);
    snug_prism(b, FRAME, D2S(d2(-0.142, -0.068), d2(-0.068, -0.142), d2(r, -0.142), d2(r, r), d2(-0.142, r)), up(b, 3.56), h - 0.008, 0.02);
}
static void end(Bench *b, bool left) {
    Mem *m = b->w.m; double e = 0.30, t = b->t, a = left ? -e : 0.004, c = left ? -0.004 : e, cut = 0.08;
    D2s o = left ? D2S(d2(a, -0.06 + cut), d2(a + cut, -0.06), d2(c, -0.06), d2(c, t + 0.02), d2(a + cut, t + 0.02), d2(a, t + 0.02 - cut)) : D2S(d2(a, -0.06), d2(c - cut, -0.06), d2(c, -0.06 + cut), d2(c, t + 0.02 - cut), d2(c - cut, t + 0.02), d2(a, t + 0.02));
    snug_seed(b, 1, ITS_OWN);
    snug_prism(b, FRAME, o, -0.006, b->h - 0.02, 0.); snug_lean(b, NULL, false);
    if (b->w.level >= 2) return;
    D2s p = {0};
    for (size_t i = 0; i < o.n; i++) PUSH(m, p, d2(o.p[i].c[0] + (left ? (o.p[i].c[0] < c - 0.01 ? -0.022 : 0.) : o.p[i].c[0] > a + 0.01 ? 0.022 : 0.), o.p[i].c[1] + (o.p[i].c[1] < t / 2. ? -0.022 : 0.022)));
    snug_prism(b, HULL, p, up(b, 0.30), up(b, 2.45), 0.010);
    snug_prism(b, ACCENT, p, up(b, 2.55), up(b, 2.65), 0.006);
}
static D2s eight(Mem *m, double r) { D2s o = {0}; for (int i = 0; i < 8; i++) { double a = TAU64 * (i + 0.5) / 8.; PUSH(m, o, d2(r / cos(PI64 / 8.) * cos(a), r / cos(PI64 / 8.) * sin(a))); } return o; }
static void pillar(Bench *b) {
    Mem *m = b->w.m; double r = most(b->t * 0.55, 0.2), h = b->h;
    snug_seed(b, 1, ITS_OWN);
    snug_prism(b, FRAME, eight(m, r * 0.86), 0., h, 0.);
    if (b->w.level >= 2) return;
    snug_prism(b, FRAME, eight(m, r * 1.35), -0.006, 0.16, 0.03);
    snug_prism(b, STEEL, eight(m, r * 1.12), 0.15, 0.24, 0.02);
    snug_prism(b, FRAME, eight(m, r * 1.35), h - 0.22, h - 0.002, 0.);
    snug_prism(b, STEEL, eight(m, r * 1.12), h - 0.30, h - 0.21, 0.);
    for (int i = 0; i < 8; i++) {
        double a = 45. * i, half = r * 0.36; Xf x = xf_at(d3(0., 0., 0.), d3(0., 0., a)); const Mark from = snug_mark(b); bool light = i % 2;
        if (light) lit(b, -0.030, 0.030, h * 0.5, h * 0.62, -r * 0.86 - 0.022, FLAT_);
        else { snug_plate(b, HULL, snug_oct(m, -half, half, up(b, 0.34), up(b, 2.45), 0.05), -r, r * 0.16, 0.012, FLAT_); snug_plate(b, HULL, snug_oct(m, -half, half, up(b, 2.68), up(b, 3.60), 0.05), -r, r * 0.16, 0.012, FLAT_); snug_plate(b, ACCENT, snug_oct(m, -half, half, up(b, 2.51), up(b, 2.62), 0.02), -r + 0.006, r * 0.15, 0.006, FLAT_); }
        snug_move(b, &from, snug_by_xf, &x);
    }
}

// ---- level things
static void decked(Bench *b, bool second) {
    Works *w = &b->w; Mem *m = w->m; double c = b->c, d = snug_deep(b->s); size_t n = upper_n(many_of(round(c / 2.)), 1); double wide = c / (double)n;
    snug_seed(b, 1, ITS_OWN);
    if (w->level >= 2) { snug_slab(b, DECK, -d * 0.5, 0.); snug_slab(b, HULL, -d, -d * 0.5 - 0.002); return; }
    snug_slab(b, FRAME, -d + 0.055, -0.045);
    const Port none = {0}; (void)none;
    for (size_t i = 0; i < n; i++) for (size_t j = 0; j < n; j++) {
        double x0 = wide * (double)i + 0.005, x1 = wide * (double)(i + 1) - 0.005, y0 = wide * (double)j + 0.005, y1 = wide * (double)(j + 1) - 0.005;
        snug_seed(b, 0x10 + i * 16 + j, ITS_OWN);
        if (second && (i + j) % 2 == 0) {
            // A grating over the pipes below.
            double rim = 0.13;
            framed(b, FRAME, snug_oct(m, x0 + rim, x1 - rim, y0 + rim, y1 - rim, 0.07), snug_oct(m, x0, x1, y0, y1, 0.09), 0., 0.05, 0.007, true, (Map){snug_lying, NULL});
            size_t bars = w->level ? 8 : 22;
            for (size_t k = 0; k < bars; k++) { double y = y0 + rim + (y1 - y0 - 2. * rim) * ((double)k + 0.5) / (double)bars; snug_block(b, STEEL, d3(x0 + rim - 0.01, y - 0.007, -0.04), d3(x1 - rim + 0.01, y + 0.007, -0.006), (Hew){0., 0., 0., 1, X0 | X1 | Z0, 0}, FLAT_); }
            for (int k = 0; k < 4; k++) { double x = x0 + rim + (x1 - x0 - 2. * rim) * (k + 0.5) / 4.; snug_block(b, STEEL, d3(x - 0.007, y0 + rim - 0.01, -0.043), d3(x + 0.007, y1 - rim + 0.01, -0.010), (Hew){0., 0., 0., 1, Y0 | Y1 | Z0, 1}, FLAT_); }
            continue;
        }
        snug_prism(b, DECK, snug_oct(m, x0, x1, y0, y1, 0.09), -0.05, 0., 0.007);
        for (int k = 0; k < 4 && !w->level; k++) wares_nail(w, STEEL, d3(k % 2 ? x1 - 0.12 : x0 + 0.12, k / 2 ? y1 - 0.12 : y0 + 0.12, -0.002), d3(0., 0., 1.), 0.016);
    }
    // Seen from below it is a ceiling: plates about a field of light.
    const Mark from = snug_mark(b); double z = 0.;
    snug_seed(b, 0x300, ITS_OWN);
    double g = c * 0.30, q = c * 0.70;
    const double R[4][4] = {{0.006, c - 0.006, 0.006, g - 0.006}, {0.006, c - 0.006, q + 0.006, c - 0.006}, {0.006, g - 0.006, g + 0.006, q - 0.006}, {q + 0.006, c - 0.006, g + 0.006, q - 0.006}};
    for (int i = 0; i < 4; i++) snug_prism(b, HULL, snug_oct(m, R[i][0], R[i][1], R[i][2], R[i][3], 0.05), z, z + 0.058, 0.010);
    framed(b, FRAME, snug_oct(m, g + 0.11, q - 0.11, g + 0.11, q - 0.11, 0.08), snug_oct(m, g + 0.01, q - 0.01, g + 0.01, q - 0.01, 0.11), -0.064, 0.02, 0.012, true, (Map){snug_lying, NULL});
    snug_prism(b, LIGHT, snug_oct(m, g + 0.10, q - 0.10, g + 0.10, q - 0.10, 0.08), 0., 0.030, 0.004);
    snug_under(b, &from, -d + 0.058);
}
/// The hull over a cell, seen from outside; its underside is a ceiling.
static void roofed(Bench *b) {
    Works *w = &b->w; Mem *m = w->m; double c = b->c;
    decked(b, false);
    if (w->level >= 2) return;
    w->parts[DECK] = (Skin){0}; w->own[DECK] = (Floats){0};
    size_t n = upper_n(many_of(round(c / 1.34)), 2);
    for (size_t i = 0; i < n; i++) {
        double y0 = c * (double)i / (double)n + 0.007, y1 = c * (double)(i + 1) / (double)n - 0.007, left = i % 2 ? 0.44 : 0.90, right = i % 2 ? 0.86 : 0.48;
        const Mark a = snug_mark(b);
        for (int e = 0; e < 2; e++) { double x = e ? c : 0.; snug_seed(b, 0x410 + i, SHARED); snug_prism(b, HULL, snug_oct(m, x - left + 0.007, x + right - 0.007, y0, y1, 0.035), -0.06, 0., 0.011); }
        size_t many = upper_n(many_of(round((c - left - right) / 1.3)), 1);
        for (size_t k = 0; k < many; k++) { snug_seed(b, 0x420 + i * 8 + k, ITS_OWN); double p = right + (c - left - right) * (double)k / (double)many + 0.007, q = right + (c - left - right) * (double)(k + 1) / (double)many - 0.007, lift = FROM(w->d, -0.004, 0.012); snug_prism(b, HULL, snug_oct(m, p, q, y0, y1, 0.035), -0.06, lift, 0.011); if (NEXT(w->d) < 0.4) snug_prism(b, FRAME, snug_oct(m, p + (q - p) * 0.3, q - (q - p) * 0.3, y0 + 0.4, y1 - 0.35, 0.06), lift - 0.01, lift + 0.09, 0.02); }
        snug_between(b, &a, 0, 0., c);
    }
}
static void stairs(Bench *b) {
    Works *w = &b->w; Mem *m = w->m; size_t n = snug_steps(b->s); double run = (double)snug_run(b->s) * b->c, tread = run / (double)n, rise = b->h / (double)n, g = rise / tread, x0 = 0.10, x1 = b->c - 0.10;
    for (int e = 0; e < 2; e++) {
        double p = e ? x1 : 0.02, q = e ? b->c - 0.02 : x0;
        snug_seed(b, 1 + (uint64_t)e, ITS_OWN);
        snug_draw(b, FRAME, D2S(d2(0.02, 0.), d2(0.30 / g, 0.), d2(run, b->h - 0.30), d2(run, b->h - 0.004), d2(run - 0.04, b->h + 0.05), d2(run - tread, b->h + 0.05), d2(0.02, rise + 0.05 + 0.02 * g)), p, q, true, FLAT_);
        double x = (p + q) / 2.;
        for (int k = 0; k < 2; k++) { double z = k ? 0.55 : 1.02, r = k ? 0.014 : 0.024; D3s l = {0}; PUSH(m, l, d3(x, 0.10, z * 0.15 + 0.2)); PUSH(m, l, d3(x, 0.10, z + 0.10 * g)); PUSH(m, l, d3(x, run - 0.10, z + (run - 0.10) * g)); PUSH(m, l, d3(x, run - 0.10, b->h - 0.02)); snug_bar(b, k ? STEEL : ACCENT, l, r, 10); }
        size_t posts = upper_n(many_of(round(run / 1.3)), 1);
        for (size_t i = 1; i < posts; i++) { double y = 0.10 + (run - 0.20) * (double)i / (double)posts; D3s l = {0}; PUSH(m, l, d3(x, y, y * g)); PUSH(m, l, d3(x, y, y * g + 1.01)); snug_bar(b, STEEL, l, 0.016, 8); }
    }
    for (size_t i = 0; i < n; i++) {
        double y = tread * (double)i, z = rise * (double)(i + 1);
        snug_seed(b, 0x10 + i, ITS_OWN);
        snug_block(b, DECK, d3(x0 - 0.01, y - 0.02, z - 0.045), d3(x1 + 0.01, y + tread - (i + 1 < n ? 0. : 0.002), z), (Hew){0.008, 0., 0., 1, X0 | X1, 0}, FLAT_);
        if (w->level < 1) snug_block(b, ACCENT, d3(x0 + 0.05, y - 0.023, z - 0.030), d3(x1 - 0.05, y - 0.018, z - 0.012), (Hew){0., 0., 0., 1, Y1, 0}, FLAT_);
    }
    snug_fascia(b, FRAME, run, b->h, true);
}
static const double RAIL_AT = -0.14;
static void railing(Bench *b, double x0, double x1) {
    Mem *m = b->w.m; double y = RAIL_AT;
    snug_seed(b, 1, SHARED);
    snug_draw(b, FRAME, D2S(d2(y - 0.06, -0.004), d2(y + 0.06, -0.004), d2(y + 0.035, 0.07), d2(y, 0.085), d2(y - 0.035, 0.07)), x0, x1, true, FLAT_);
    for (int k = 0; k < 4; k++) { double z = (const double[]){1.04, 0.76, 0.50, 0.26}[k], r = k ? 0.012 : 0.026; D2s v = {0}; size_t s = b->w.level ? 6 : 12; for (size_t i = 0; i < s; i++) { double a = -TAU64 * (double)i / (double)s; PUSH(m, v, d2(y + r * cos(a), z + r * sin(a))); } snug_draw(b, k ? STEEL : ACCENT, v, x0, x1, true, FLAT_); }
}
static void rail_post(Bench *b) {
    double a = RAIL_AT;
    for (int e = 0; e < 2; e++) { const Mark from = snug_mark(b); railing(b, a, 0.003); if (e) snug_swap(b, &from); }
    snug_seed(b, 2, ITS_OWN);
    snug_block(b, FRAME, d3(a - 0.040, a - 0.040, 0.02), d3(a + 0.040, a + 0.040, 1.075), (Hew){0.010, 0., 0., 1, Z0, 2}, FLAT_);
    snug_block(b, STEEL, d3(a - 0.07, a - 0.07, -0.004), d3(a + 0.07, a + 0.07, 0.10), (Hew){0.012, 0., 0., 1, Z0, 0}, FLAT_);
}
static void rail(Bench *b) {
    double y = RAIL_AT, c = b->c; size_t n = upper_n(many_of(round(c)), 1);
    railing(b, 0., c);
    for (size_t i = 0; i < n; i++) { double x = c * ((double)i + 0.5) / (double)n; snug_seed(b, 0x10 + i, ITS_OWN); snug_block(b, FRAME, d3(x - 0.035, y - 0.022, 0.02), d3(x + 0.035, y + 0.022, 1.02), (Hew){0.010, 0., 0., 1, Z0, 2}, FLAT_); snug_block(b, STEEL, d3(x - 0.07, y - 0.055, -0.004), d3(x + 0.07, y + 0.055, 0.10), (Hew){0.012, 0., 0., 1, Z0, 0}, FLAT_); }
    snug_fascia(b, FRAME, 0., 0., false);
}
// ---- what runs along the outside
static D2s band_(Bench *b) { Mem *m = b->w.m; double t = b->t; return D2S(d2(t - 0.03, 0.01), d2(t + 0.05, 0.), d2(t + 0.09, 0.05), d2(t + 0.088, 0.16), d2(t + 0.05, 0.215), d2(t - 0.03, 0.225)); }
static D2s edge_(Bench *b) { Mem *m = b->w.m; double t = b->t; return D2S(d2(-0.002, -0.05), d2(t + 0.012, -0.05), d2(t + 0.055, 0.), d2(t + 0.05, 0.17), d2(t * 0.62, 0.34), d2(t * 0.22, 0.33), d2(-0.002, 0.10)); }
static void along(Bench *b, double long_, bool top) {
    Mem *m = b->w.m; const Mark a = snug_mark(b); double t = b->t;
    snug_seed(b, 0x50, SHARED);
    snug_draw(b, top ? HULL : FRAME, top ? edge_(b) : band_(b), -0.1, long_ + 0.1, true, FLAT_);
    size_t n = upper_n(many_of(round(long_ / 1.)), 1);
    for (size_t i = 0; i < n && b->w.level < 2; i++) {
        double x = long_ * ((double)i + 0.5) / (double)n; snug_seed(b, 0x60 + i, ITS_OWN);
        if (top) { snug_draw(b, FRAME, D2S(d2(0.02, 0.05), d2(t + 0.066, -0.02), d2(t + 0.062, 0.178), d2(t * 0.63, 0.352), d2(t * 0.21, 0.342), d2(-0.004, 0.10)), x - 0.05, x + 0.05, true, FLAT_); }
        else { snug_plate(b, LIGHT, snug_oct(m, x - 0.22, x + 0.22, 0.085, 0.125, 0.), -0.094, 0.02, 0.003, OUTSIDE_(b)); snug_draw(b, HULL, D2S(d2(t - 0.03, 0.), d2(t + 0.055, -0.01), d2(t + 0.10, 0.045), d2(t + 0.098, 0.165), d2(t + 0.055, 0.225), d2(t - 0.03, 0.235)), x + 0.30, x + 0.38, true, FLAT_); }
    }
    snug_between(b, &a, 0, 0., long_);
}
static void round_corner(Bench *b, bool top) {
    double far = b->t + 0.12;
    for (int e = 0; e < 2; e++) { const Mark a = snug_mark(b); snug_seed(b, 0x50, SHARED); snug_draw(b, top ? HULL : FRAME, top ? edge_(b) : band_(b), 0., far, false, FLAT_); snug_cut(b, &a, d3(0.70710678118654752, -0.70710678118654752, 0.), 0.); if (e) snug_swap(b, &a); }
}
static void leaf(Bench *b) {
    Mem *m = b->w.m; Bench d = *b; d.is = P_DOOR; Port p = port_of(&d); double wide = p.w / 2. - 0.004, high = p.z1 - 0.024, t = 0.10, cut = p.cut; D2s o = D2S(d2(0.005, 0.), d2(wide, 0.), d2(wide, high), d2(cut, high), d2(0.005, high - cut));
    // One half of it: the other is the same, turned about.
    for (int f = 0; f < 2; f++) {
        double back = 0.; Map at = f ? (Map){behind, &back} : FLAT_;
        snug_seed(b, 1 + (uint64_t)f, ITS_OWN);
        snug_plate(b, FRAME, o, -t / 2., t / 2., 0.012, at);
        if (b->w.level >= 2) continue;
        snug_plate(b, HULL, D2S(d2(0.07, 0.10), d2(wide - 0.06, 0.10), d2(wide - 0.06, high * 0.44), d2(wide - 0.16, high * 0.48), d2(0.07, high * 0.48)), -t / 2. - 0.016, 0.03, 0.010, at);
        snug_plate(b, HULL, D2S(d2(0.07, high * 0.52), d2(wide - 0.16, high * 0.52), d2(wide - 0.06, high * 0.56), d2(wide - 0.06, high - 0.09), d2(cut + 0.03, high - 0.09), d2(0.07, high - cut - 0.03)), -t / 2. - 0.016, 0.03, 0.010, at);
        snug_plate(b, ACCENT, snug_oct(m, wide - 0.035, wide - 0.012, 0.12, high - 0.12, 0.), -t / 2. - 0.006, 0.02, 0.003, at);
        snug_plate(b, LIGHT, snug_oct(m, 0.18, 0.42, high * 0.495, high * 0.505, 0.), -t / 2. - 0.006, 0.02, 0.002, at);
    }
}
bool snug_station_make(Bench *b) {
    double arc = snug_arc(b);
    switch (b->is) {
        case P_WALL: case P_WALL2: case P_WINDOW: case P_WINDOW2: case P_DOOR: case P_ARCH: walled(b, b->c); return true;
        case P_ROUND: { const Mark a = snug_mark(b); walled(b, arc); snug_aslant(b); snug_round(b, &a); return true; }
        case P_CORNER_OUT: corner_out(b); return true;
        case P_CORNER_IN: corner_in(b); return true;
        case P_END_LEFT: case P_END_RIGHT: end(b, b->is == P_END_LEFT); return true;
        case P_PILLAR: pillar(b); return true;
        case P_FLOOR: case P_FLOOR2: decked(b, b->is == P_FLOOR2); return true;
        case P_FLOOR_ROUND: case P_FLOOR_ROUND_E: case P_FLOOR_ROUND_S: case P_FLOOR_ROUND_W: decked(b, false); snug_quarter(b, NULL); return true;
        case P_ROOF: roofed(b); return true;
        case P_STAIRS: stairs(b); return true;
        case P_RAIL: rail(b); return true;
        case P_RAIL_POST: rail_post(b); return true;
        case P_TRIM: along(b, b->c, false); return true;
        case P_TRIM_ROUND: { const Mark a = snug_mark(b); along(b, arc, false); snug_round(b, &a); return true; }
        case P_TRIM_OUT: round_corner(b, false); return true;
        case P_TOP: along(b, b->c, true); return true;
        case P_TOP_ROUND: { const Mark a = snug_mark(b); along(b, arc, true); snug_round(b, &a); return true; }
        case P_TOP_OUT: round_corner(b, true); return true;
        case P_TOP_IN: { Mem *m = b->w.m; double t = b->t; snug_seed(b, 1, ITS_OWN); snug_prism(b, FRAME, snug_oct(m, -0.055, t + 0.10, -0.055, t + 0.10, 0.035), -0.06, 0.40, 0.03); return true; }
        case P_LEAF: leaf(b); return true;
        case P_PANE: case P_PANE2: { Port p = port_of(b); D2s o = port_line(b->w.m, &p, 0.005, 24); snug_seed(b, 1, ITS_OWN); mason_slab(&b->w, GLASS, &o, 1, b->t / 2. - 0.01, b->t / 2. + 0.01, FLAT_); return true; }
        default: return false;
    }
}

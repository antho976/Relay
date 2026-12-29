// Rails that bend, on their sleepers in their bed: `forge.rails`. z = 0 of the line it is given is the top of the rails.
#include "vehicle/railway.h"
#include "vehicle/roll.h"

/// Where the line is, x to the right of the way it goes, z up.
static Stand stood(const Railway *k, double s) {
    D3 a = railway_at(k, s - 0.15), b = railway_at(k, s + 0.15);
    if (!k->round && s < 0.15) a = railway_at(k, 0.);
    if (!k->round && s > k->all - 0.15) b = railway_at(k, k->all);
    D3 y = dunit(dsub(b, a)), x = dunit(dcross(y, d3(0., 0., 1.)));
    return (Stand){railway_at(k, s), x, y, dcross(x, y)};
}
static double chance(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return (double)(*s >> 8) / 16777216.; }

typedef enum { RAILS_OLD, RAILS_NEW, RAILS_MINE } RailsKind;
typedef struct { double gauge, high, head, foot, web, every, bed, wide, slope, stone; } Track0;
static const Track0 OF[] = {[RAILS_OLD] = {RAIL_GAUGE, 0.148, 0.070, 0.130, 0.017, 0.65, 0.36, 1.62, 0.80, 0.045}, [RAILS_NEW] = {RAIL_GAUGE, 0.172, 0.073, 0.150, 0.0165, 0.60, 0.42, 1.75, 0.85, 0.042},
    [RAILS_MINE] = {0.60, 0.075, 0.032, 0.066, 0.008, 0.62, 0.11, 0.56, 0.18, 0.026}};

/// What became of them: a stretch where they were blown up or washed out. How far the ground sank there, 0 to 1.
typedef struct { bool wrecked; double at, half; } Ruin;
static double sunk(const Ruin *k, double s) { return k->wrecked ? ease(1., 0.15, fabs(s - k->at) / k->half) : 0.; }
/// Where a rail lies: in its place, or in a wreck bent up and out of it.
static D3 lies(const Railway *way, const Ruin *k, double side, double x, double z, double s) {
    Stand f = stood(way, s);
    double t = k->wrecked ? ease(1., 0., fabs(s - k->at - side * k->half * 0.22) / (k->half * 0.9)) : 0.;
    double up = side > 0. ? 0.42 * t : 0.05 * t, out = side > 0. ? 0.34 * t : -0.16 * t;
    return stand_of(f, d3(x + out, 0., z + up));
}

/// Half a rail's cross cut, from the middle of its running top down to the middle of its foot; the other half is its mirror image.
static D2s profile(Mem *mem, const Track0 *t) {
    double h = t->head / 2., w = t->web / 2., f = t->foot / 2., g = t->high;
    return KEPT(mem, D2s, {{h * 0.72, 0.}}, {{h * 0.95, -g * 0.030}}, {{h, -g * 0.075}}, {{h, -g * 0.225}}, {{w + (h - w) * 0.12, -g * 0.295}}, {{w, -g * 0.36}}, {{w, -g * 0.79}}, {{w + (f - w) * 0.16, -g * 0.88}}, {{f, -g * 0.935}}, {{f, -g}});
}
static void rail(Craft *b, const Railway *way, const Ruin *ruin, const Track0 *t, double side) {
    Mem *mem = b->mem;
    D2s half = profile(mem, t);
    double x = side * (t->gauge / 2. + t->head / 2.), step = within(sqrt(8. * most(way->tight, 5.) * 0.0012), 0.35, 1.5) * b->coarse;
    size_t n = place(ceil(way->all / (ruin->wrecked ? 0.3 : step)));
    Rings body = {0}, top = {0};
    for (size_t i = 0; i <= n; i++) {
        double s = way->all * (double)i / (double)n;
        D3s o = {0}, r = {0};
        for (size_t j = half.n; j--;) PUSH(mem, o, lies(way, ruin, side, x - AT(half, j).c[0], AT(half, j).c[1], s));
        EACH(D2, q, half) PUSH(mem, o, lies(way, ruin, side, x + q.c[0], q.c[1], s));
        PUSH(mem, body, o);
        // The strip that wheels run on, bright.
        FOR(D2, q, {{-0.71, -0.0004}}, {{-0.70, 0.0004}}, {{0.70, 0.0004}}, {{0.71, -0.0004}}) PUSH(mem, r, lies(way, ruin, side, x + q.c[0] * t->head / 2., q.c[1], s));
        PUSH(mem, top, r);
    }
    shell_loft(craft_on(b, "root", STEEL), body, true, !way->round, !way->round);
    shell_loft(craft_on(b, "root", METAL), top, true, !way->round, !way->round);
}

static void sleeper(Craft *b, Stand f, RailsKind kind, const Track0 *t, uint32_t *dice) {
    Mem *mem = b->mem;
    double z = -t->high - (kind == RAILS_MINE ? 0.004 : 0.016);
    double turn = kind == RAILS_NEW ? 0. : (chance(dice) - 0.5) * 2.4;
    double along = kind == RAILS_NEW ? 0. : (chance(dice) - 0.5) * 0.05;
    double long_ = kind == RAILS_NEW ? 1.30 : kind == RAILS_OLD ? 1.27 : 0.50;
    long_ += kind == RAILS_NEW ? 0. : (chance(dice) - 0.5) * (kind == RAILS_OLD ? 0.05 : 0.09);
    f = stand_turn(stand_move(f, d3(0., along, 0.)), 2, turn);
    if (kind == RAILS_NEW) {
        // Of concrete: thick under the rails, waisted between.
        Rings r = {0};
        FOR(D3, q, {{-1.30, 0.125, -0.02}}, {{-1.28, 0.135, 0.}}, {{-0.48, 0.135, 0.}}, {{-0.34, 0.110, -0.035}}, {{0.34, 0.110, -0.035}}, {{0.48, 0.135, 0.}}, {{1.28, 0.135, 0.}}, {{1.30, 0.125, -0.02}}) {
            double w = q.c[1], h = z + q.c[2];
            PUSH(mem, r, KEPT(mem, D3s, stand_of(f, d3(q.c[0], -w, z - 0.20)), stand_of(f, d3(q.c[0], w, z - 0.20)), stand_of(f, d3(q.c[0], w * 0.80, h - 0.018)), stand_of(f, d3(q.c[0], w * 0.68, h)), stand_of(f, d3(q.c[0], -w * 0.68, h)), stand_of(f, d3(q.c[0], -w * 0.80, h - 0.018))));
        }
        shell_loft(craft_on(b, "root", SECOND), r, true, true, true);
    } else if (kind == RAILS_OLD) {
        double w = 0.125 + 0.012 * chance(dice);
        shell_block(craft_on(b, "root", WOOD), f, d3(-long_, -w, z - 0.15), d3(long_, w, z), 0.012);
    } else {
        // Half a trunk, its flat side up.
        Rings r = {0};
        double w = 0.070 + 0.02 * chance(dice);
        FOR(double, x, -long_, -long_ * 0.3, long_ * 0.35, long_) {
            double k = w * (0.92 + 0.16 * chance(dice));
            D3s o = {0};
            for (int i = 0; i <= 6; i++) { double a = PI * (1. + i / 6.); PUSH(mem, o, stand_of(f, d3(x, k * cos(a), z + 0.75 * k * sin(a)))); }
            PUSH(mem, r, o);
        }
        shell_loft(craft_on(b, "root", WOOD), r, true, true, true);
    }
    // What holds the rail down on it, both sides of each.
    FOR(double, side, -1., 1.) {
        double x = side * (t->gauge / 2. + t->head / 2.), foot = t->foot / 2.;
        Stand g = stand_move(f, d3(x, 0., z));
        if (kind == RAILS_MINE) {
            FOR(double, e, -1., 1.) { double y = e * 0.028; shell_block(craft_on(b, "root", TRIM), stand_move(g, d3(e * (foot + 0.006), y, 0.)), d3(-0.007, -0.007, -0.02), d3(0.007, 0.007, 0.016), 0.); shell_block(craft_on(b, "root", TRIM), stand_move(g, d3(e * (foot + 0.001), y, 0.016)), d3(-0.013, -0.010, -0.005), d3(0.013, 0.010, 0.006), 0.003); }
            continue;
        }
        bool new = kind == RAILS_NEW;
        shell_block(craft_on(b, "root", new ? RUBBER : TRIM), g, d3(-foot - (new ? 0.005 : 0.085), new ? -0.075 : -0.080, -0.004), d3(foot + (new ? 0.005 : 0.085), new ? 0.075 : 0.080, 0.0155), new ? 0. : 0.004);
        FOR(double, e, -1., 1.) {
            if (new) {
                // A clip of sprung bar in its shoulder.
                shell_block(craft_on(b, "root", TRIM), stand_move(g, d3(e * (foot + 0.040), 0., 0.)), d3(-0.020, -0.040, -0.01), d3(0.020, 0.040, 0.034), 0.008);
                D3s bar = {0};
                FOR(D3, q, {{0.058, 0.050, 0.030}}, {{0.045, -0.050, 0.040}}, {{0.010, -0.045, 0.046}}, {{-0.012, -0.010, 0.030}}, {{0.004, 0.035, 0.042}}, {{0.038, 0.045, 0.050}}) PUSH(mem, bar, stand_of(g, d3(e * (foot + q.c[0]), q.c[1], q.c[2])));
                shell_tube(craft_on(b, "root", TRIM), drawn_curve(mem, bar, craft_sides(b, 3, 1)), 0.0075, craft_sides(b, 6, 2));
            } else {
                FOR(double, y, -0.045, 0.045) {
                    shell_block(craft_on(b, "root", TRIM), stand_move(g, d3(e * (foot + 0.018), y, 0.015)), d3(-0.030, -0.019, 0.), d3(0.022, 0.019, 0.016), 0.004);
                    shell_stud(craft_on(b, "root", TRIM), stand_of(g, d3(e * (foot + 0.028), y, 0.030)), g.z, 0.015, 6);
                }
            }
        }
    }
}

// ---- the bed: broken stone, high between the sleepers, falling away at both sides
typedef struct { const Railway *way; const Ruin *ruin; const Track0 *t; Reals up; size_t nu, nv; } Bed;
static D3 bed_at(const void *of, D2 q) {
    const Bed *k = of;
    const Track0 *t = k->t;
    double u = within(q.c[0], 0., 1.), v = within(q.c[1], 0., 1.);
    size_t i = place(round(u * (double)k->nu)), j = place(round(v * (double)k->nv));
    if (k->way->round && j == k->nv) j = 0;
    double all = t->wide + t->slope, x = (2. * u - 1.) * all, a = fabs(x), top = -t->high - (t->gauge < 1. ? 0.020 : 0.050), s = v * k->way->all;
    double z = a < t->wide ? top : mix(top, -t->bed - t->high, (a - t->wide) / t->slope);
    // Its foot goes under the ground, so that no gap shows where the two meet.
    bool rim = !i || i == k->nu;
    double low = sunk(k->ruin, s) * ease(all * 1.1, all * 0.2, a);
    return stand_of(stood(k->way, s), d3(x, 0., rim ? z - 0.05 : z + AT(k->up, j * (k->nu + 1) + i) - low * t->bed * 1.1));
}
static void bed(Craft *b, const Railway *way, const Ruin *ruin, const Track0 *t, uint32_t seed) {
    Mem *mem = b->mem;
    double all = t->wide + t->slope, cell = t->stone * 3.4 * b->coarse;
    Bed k = {.way = way, .ruin = ruin, .t = t, .nu = place(most(round(all * 2. / cell), 8.)), .nv = place(most(round(way->all / cell), 4.))};
    uint32_t dice = seed;
    for (size_t i = 0; i < (k.nu + 1) * (k.nv + 1); i++) PUSH(mem, k.up, (chance(&dice) - 0.5) * t->stone * 0.9);
    shell_grid(craft_on(b, "root", STONE), (Surf){bed_at, &k}, k.nu, k.nv, false);
    // Stones that lie on it by themselves.
    // No more than a picture has room for: each is six little islands in it.
    size_t many = place(least(way->all * all * 2. * (t->gauge < 1. ? 44. : 27.), 1400.) / (b->coarse * b->coarse));
    for (size_t i = 0; i < many; i++) {
        double u = chance(&dice), v = chance(&dice), size = t->stone;
        size *= 0.45 + 0.35 * chance(&dice);
        D3 at = bed_at(&k, d2(mix(0.03, 0.97, u), v));
        double turn[3];
        for (int j = 0; j < 3; j++) turn[j] = chance(&dice) * 180.;
        double w = 0.65 + 0.4 * chance(&dice);
        double h = 0.55 + 0.3 * chance(&dice);
        Stand f = stand_turn(stand_turn(stand_turn(stand_at(dadd(at, d3(0., 0., size * 0.15))), 2, turn[0]), 0, turn[1]), 1, turn[2]);
        // Eight corners knocked about: a stone with six sides and none alike.
        Rings r = {0};
        FOR(double, z, -1., 1.) {
            D3s o = {0};
            for (int j = 0; j < 4; j++) { double a = PI / 2. * j + PI / 4., q = size * (0.85 + 0.5 * chance(&dice)); double e = size * h * z * (0.7 + 0.6 * chance(&dice)); PUSH(mem, o, stand_of(f, d3(q * cos(a), q * w * sin(a), e))); }
            PUSH(mem, r, o);
        }
        shell_loft(craft_on(b, "root", STONE), r, true, true, true);
    }
}

bool rails_kind(Text kind, int *which) {
    static const char *const NAMES[] = {[RAILS_OLD] = "rails", [RAILS_NEW] = "rails_new", [RAILS_MINE] = "rails_mine"};
    for (int i = 0; i < 3; i++) if (recipe_is(kind, NAMES[i])) { *which = i; return true; }
    return false;
}
void rails_whole(Craft *b, int which, const D3 *line, size_t n, bool wrecked, uint64_t seed) {
    size_t cap = 0;
    Railway *way = mem_grow(b->mem, NULL, &cap, 1, sizeof *way);
    const Track0 *t = &OF[which];
    craft_bone(b, "root", "", d3(0., 0., 0.), d3(0., 0., 1.));
    if (!railway_laid(line, n, way)) return;
    uint32_t dice = (uint32_t)seed * 2654435761u + 17u;
    Ruin ruin = {wrecked, way->all * 0.5, least(way->all * 0.35, 3.2)};
    FOR(double, side, 1., -1.) rail(b, way, &ruin, t, side);
    size_t many = place(most(round(way->all / t->every), 1.));
    for (size_t i = 0; i < many; i++) {
        double s = way->all * ((double)i + 0.5) / (double)many, low = sunk(&ruin, s), lost = chance(&dice);
        Stand f = stood(way, s);
        if (wrecked && low > 0.25 && lost < 0.55) continue;
        if (low > 0.) { double a = chance(&dice) - 0.5; double c = chance(&dice) - 0.5; f = stand_turn(stand_turn(stand_move(f, d3(low * 0.3 * a, 0., -low * t->bed * 0.7)), 2, 60. * low * a), 1, 26. * low * c); }
        sleeper(b, f, (RailsKind)which, t, &dice);
    }
    // Lengths of rail joined by plates with bolts, where they are not welded.
    if (which != RAILS_NEW) for (double s = which == RAILS_OLD ? 6.17 : 2.3; s < way->all - 0.4; s += which == RAILS_OLD ? 12.35 : 4.6) FOR(double, side, -1., 1.) FOR(double, e, -1., 1.) {
        double x = side * (t->gauge / 2. + t->head / 2.) + e * (t->web / 2. + t->head * 0.12), l = t->high * 1.75;
        if (sunk(&ruin, s) > 0.01) continue;
        Stand f = stand_move(stood(way, s), d3(x, 0., -t->high * 0.575));
        shell_block(craft_on(b, "root", TRIM), f, d3(-t->head * 0.12, -l, -t->high * 0.20), d3(t->head * 0.12, l, t->high * 0.20), 0.003);
        FOR(double, y, -0.72, -0.26, 0.26, 0.72) shell_stud(craft_on(b, "root", TRIM), stand_of(f, d3(e * t->head * 0.12, y * l, 0.)), dmul(f.x, e), t->high * 0.075, 6);
    }
    bed(b, way, &ruin, t, dice);
}

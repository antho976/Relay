#include "stuff/nature.h"
#include "stuff/made.h"
#include "stuff/scans.h"

const char *const nature_names[NATURE_KINDS] = {"oak bark", "pine bark", "hewn", "cobbles", "crag", "turf", "scree", "shingle", "sand", "mud", "snowfield", "masonry", "dripstone", "litter", "bare mud", "bare sand", "fresh snow", "bare earth", "asphalt", "setts", "slabs", "kerbs"};

static D3 by(D3 c, double k) { return d3(least(c.c[0] * k, 0.95), least(c.c[1] * k, 0.95), least(c.c[2] * k, 0.95)); }

static RField noise(const NatureLook *l, RPatternKind kind, double size, double rough, double warp, uint32_t k) {
    RPattern p = made_pattern(kind, size * l->scale);
    if (kind == PATTERN_KIND_FBM || kind == PATTERN_KIND_RIDGE) p.octaves = 0;
    p.seed = l->seed * 97 + k;
    p.rough = rough;
    p.warp = warp;
    return made_noise(p);
}
#define FBM(size, rough, warp, k) noise(l, PATTERN_KIND_FBM, size, rough, warp, k)

/// Fields added up round their middles.
typedef struct { RField f; double k; } Part;
static RField sum(Mem *m, const Part *of, size_t n) {
    double mid = -0.;
    for (size_t i = 0; i < n; i++) mid += of[i].k * 0.5;
    RField f = {.is = FIELD_OP, .op = {.how = FIELD_HOW_ADD}};
    PUSH(m, f.op.of, made_num(0.5 - mid));
    for (size_t i = 0; i < n; i++) PUSH(m, f.op.of, BY(of[i].f, of[i].k));
    return f;
}
#define SUM(...) ({ const Part parts_[] = {__VA_ARGS__}; sum(m, parts_, sizeof parts_ / sizeof *parts_); })
#define STAIN(c, on) COAT(.color = ONE(c), .mask = MAYBE(on), .multiply = true)
#define SUNK(w, b) ((RField){.is = FIELD_SUNK, .sunk = {w, b}})

/// Real ones, scanned: what they are of is seen at arm's length. By the word a scan has, and its usual colour.
typedef struct { const char *name, *of, *usual, *earth; } Scanned;
static const Scanned scanned[] = {
    {"litter", "litter", "#7d5c3b", NULL}, {"shingle", "shingle", "#857d72", NULL}, {"scree", "scree", "#847c6e", NULL}, {"mud", "mud", "#4c3e2b", NULL},
    {"crag", "crag", "#827b70", NULL}, {"cobbles", "cobbles", "#6f6a63", NULL}, {"hewn", "hewn", "#9c9280", NULL}, {"oak bark", "bark", "#7a6d5e", NULL},
    {"pine bark", "pine bark", "#6b5546", NULL},
    // Its blades take the colour of the grass, and the earth between them its own.
    {"turf", "turf", "#66702c", "#46361f"},
};

bool nature_layers(Mem *m, Text name, const NatureLook *l, RLayers *out) {
#define OWN(c) (l->color.is ? l->color.v : made_hex(c))
#define ROUGH(x) (l->rough.is ? l->rough.v : (x))
    double age = within(l->age, 0., 1.);
    for (size_t i = 0; i < sizeof scanned / sizeof *scanned; i++) if (recipe_is(name, scanned[i].name)) {
        const Scanned *s = &scanned[i];
        Text of = recipe_words(s->of);
        RScanTint tint = {.to = {true, OWN(s->usual)}};
        if (s->earth) tint.earth = (RD3Opt){true, made_hex(s->earth)};
        RPaint p = {.is = PAINT_SCAN, .scan = {of, tint, l->scale}};
#define FIELD_OF(what) ((RField){.is = FIELD_SCAN, .scan = {of, what, l->scale}})
        COAT(.color = made_copy(m, &p, 1, sizeof p), .rough = MAYBE(PLUS(FIELD_OF(SCAN_IS_ROUGH), NUM(l->rough.is ? l->rough.v - scan_rough(scan_number(s->of)) : 0.))), .metal = MAYBE(NUM(0.)), .height = MAYBE(FIELD_OF(SCAN_IS_HEIGHT)));
        return true;
    }
    if (recipe_is(name, "sand")) {
        D3 c = OWN("#b39a72");
        RField big = FBM(0.9, 0.55, 0.5, 51), ripple = WAVES(PLUS(((RField){.is = FIELD_AXIS, .axis = 0}), BY(FBM(0.7, 0.55, 0.4, 52), 0.35)), l->scale * 0.125), fine = FBM(0.011, 0.6, 0., 53);
        // Grains lie loose, each of its own colour; steep lumps would be rock, or crumpled paper.
        RField grain = noise(l, PATTERN_KIND_CRYSTALS, 0.0013, 0.5, 0.2, 54), bits = noise(l, PATTERN_KIND_GRIT, 0.0055, 0.5, 0., 55);
        COAT(.grain = made_grain("sandstone", l->scale), .color = RAMP(SUM({big, 0.42}, {fine, 0.24}, {ripple, 0.15}, {grain, 0.42}), by(c, 0.60), by(c, 0.84), c, by(c, 1.18), by(c, 1.36)),
            .rough = MAYBE(PLUS(NUM(ROUGH(0.94) - 0.04), BY(fine, 0.08))), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(PLUS(PLUS(BY(big, 0.03), BY(ripple, 0.010)), BY(fine, 0.0007)), BY(grain, 0.00022))));
        // Coarser ones the wind left on top: dark rock, broken shell.
        COAT(.color = ONE(by(made_to(c, made_hex("#5a4a3a"), 0.7), 0.7)), .height = MAYBE(NUM(0.0003)), .mask = MAYBE(BY(STEPS(bits, 0.30, 0.16), 0.75)));
        COAT(.color = ONE(made_to(by(c, 1.4), made_hex("#e6dcc8"), 0.5)), .height = MAYBE(NUM(0.0003)), .mask = MAYBE(BY(STEPS(bits, 0.74, 0.88), 0.7)));
    } else if (recipe_is(name, "masonry")) {
        // Hewn blocks in courses, each its own tone and a little in or out, their edges gone and their joints washed out.
        D3 c = OWN("#9c9280");
        RPattern wall = made_pattern(PATTERN_KIND_BRICK, 0.42 * l->scale);
        wall.stretch = d3(1.95, 1., 1.);
        wall.shift = 0.5;
        wall.seed = l->seed;
        // Not warped: that would draw the finest of it out into tufts.
        RField one = made_noise(wall), big = FBM(0.7, 0.5, 0.2, 81), mid = FBM(0.16, 0.62, 0., 82), fine = FBM(0.03, 0.76, 0., 83);
        wall.kind = PATTERN_KIND_BRICKS;
        // How far in from the joint, ragged as edges are that lost their corners.
        RField edge = LESS(made_noise(wall), BY(PLUS(mid, NUM(-0.35)), 0.045));
        RField pits = TIMES(STEPS(noise(l, PATTERN_KIND_SPOTS, 0.045, 0.5, 0.5, 84), 0.25, 0.6), STEPS(FBM(0.35, 0.6, 0.3, 85), 0.42, 0.65));
        // What is under a few millimetres is its tile's: painted as steep as it is there, it looks like fur.
        RField sand = FBM(0.006, 0.7, 0., 88), blow = noise(l, PATTERN_KIND_CELLS, 0.030, 0.5, 0.35, 89), shell = noise(l, PATTERN_KIND_GRIT, 0.012, 0.5, 0., 90);
        COAT(.grain = made_grain("concrete", l->scale), .color = RAMP(PLUS(BY(mid, 0.6), BY(sand, 0.4)), made_hex("#5a5246"), made_hex("#776d5c"), made_hex("#948a77")), .rough = MAYBE(NUM(0.97)), .metal = MAYBE(NUM(0.)),
            .height = MAYBE(PLUS(BY(fine, 0.0022), BY(sand, 0.0006))));
        // Dressed with a pointed tool: shallow bowls that run into each other, the ridges between them broken off.
        COAT(.grain = made_grain("limestone", l->scale), .color = RAMP(SUM({one, 0.50}, {big, 0.24}, {mid, 0.34}, {fine, 0.20}, {sand, 0.16}), by(c, 0.50), by(c, 0.76), c, by(c, 1.24), by(made_to(c, made_hex("#d8cfba"), 0.4), 1.32)),
            .rough = MAYBE(PLUS(PLUS(BY(mid, 0.12), BY(sand, 0.05)), NUM(ROUGH(0.88) - 0.085))),
            .height = MAYBE(PLUS(PLUS(PLUS(PLUS(PLUS(BY(STEPS(edge, 0.004, 0.034), 0.020), BY(one, 0.010)), BY(mid, 0.008)), BY(POWER(blow, 2.), 0.0030)), BY(fine, 0.0016)), BY(sand, 0.0004))),
            .mask = MAYBE(STEPS(edge, 0.003, 0.011)), .fill = 1.);
        // Bits of shell, paler, and grains of iron.
        COAT(.color = ONE(by(made_to(c, made_hex("#d8cfba"), 0.5), 1.15)), .mask = MAYBE(BY(TIMES(STEPS(shell, 0.60, 0.80), STEPS(edge, 0.008, 0.012)), 0.45)));
        COAT(.color = ONE(by(made_to(c, made_hex("#6d4a2c"), 0.6), 0.6)), .mask = MAYBE(BY(TIMES(STEPS(shell, 0.30, 0.14), STEPS(edge, 0.008, 0.012)), 0.5)));
        COAT(.color = ONE(by(c, 0.42)), .height = MAYBE(NUM(-0.006)), .mask = MAYBE(BY(pits, 0.8)));
        STAIN(made_hex("#5a5144"), BY(SUNK(0.10, 0.012), 0.85));
        STAIN(made_hex("#8c7350"), BY(STEPS(FBM(0.8, 0.68, 0.5, 86), 0.56, 0.85), 0.35 + 0.4 * age));
        STAIN(made_hex("#61666a"), BY(STEPS(FBM(0.6, 0.68, 0.5, 87), 0.55, 0.8), 0.30 + 0.5 * age));
    } else if (recipe_is(name, "dripstone")) {
        // What water left where it ran down: ribs beside ribs, each beaded, pale and shining where it still runs, brown and dull where it dried.
        D3 c = OWN("#d3c3a2");
        // Down is y on what faces up, as a sheet that repeats does, and z on the sides of a thing.
        RField flat = STEPS(((RField){.is = FIELD_FACING, .facing = {{0., 0., 1.}}}), 0.60, 0.72);
#define ONE_WAY(what, size_, x_, y_, z_, k) ({ RPattern p_ = made_pattern(what, (size_) * l->scale); p_.stretch = d3(x_, y_, z_); p_.seed = l->seed * 97 + (k); p_.octaves = 3; made_noise(p_); })
#define RUN(what, size_, long_, k) PLUS(TIMES(flat, ONE_WAY(what, size_, 1., long_, 1., k)), TIMES(TURNED(flat), ONE_WAY(what, size_, 1., 1., long_, k)))
        RField wide_ = RUN(PATTERN_KIND_SMOOTH, 0.17, 7., 91), rib = RUN(PATTERN_KIND_RIDGE, 0.055, 9., 92), thin = RUN(PATTERN_KIND_SMOOTH, 0.018, 14., 93);
        RField bead = TURNED(noise(l, PATTERN_KIND_CELLS, 0.028, 0.5, 0.4, 94)), big = FBM(0.7, 0.55, 0.2, 95), fine = FBM(0.006, 0.66, 0., 96);
        // Film on film: rims finer than a finger all across the run, each a year's.
        RField rim = ONE_WAY(PATTERN_KIND_FBM, 0.0055, 7., 1., 1., 100), side = ONE_WAY(PATTERN_KIND_FBM, 0.0055, 7., 7., 1., 100), year = PLUS(TIMES(flat, rim), TIMES(TURNED(flat), side));
        RField wet = STEPS(PLUS(PLUS(BY(rib, 0.45), BY(wide_, 0.35)), BY(big, 0.35)), 0.46, 0.72);
        COAT(.grain = made_grain("marble", l->scale), .color = RAMP(SUM({rib, 0.36}, {wide_, 0.50}, {thin, 0.26}, {year, 0.11}, {fine, 0.18}, {bead, 0.20}), by(c, 0.58), by(c, 0.78), c, by(c, 1.14), by(made_to(c, made_hex("#efe8d8"), 0.6), 1.18)),
            .rough = MAYBE(PLUS(PLUS(NUM(ROUGH(0.72) - 0.04), BY(wet, -0.48)), BY(fine, 0.12))), .metal = MAYBE(NUM(0.)),
            .height = MAYBE(PLUS(PLUS(PLUS(PLUS(PLUS(BY(wide_, 0.030), BY(rib, 0.022)), BY(thin, 0.005)), BY(bead, 0.005)), BY(year, 0.0011)), BY(fine, 0.0003))));
        // Iron and earth the water brought: bands as long as the run, with soft sides, one ochre and one nearly grey.
        STAIN(made_hex("#b8926a"), BY(TIMES(STEPS(RUN(PATTERN_KIND_SMOOTH, 0.23, 8., 97), 0.46, 0.86), STEPS(PLUS(big, BY(PLUS(thin, NUM(-0.5)), 0.3)), 0.40, 0.74)), 0.60));
        STAIN(made_hex("#8f8a72"), BY(TIMES(STEPS(RUN(PATTERN_KIND_SMOOTH, 0.12, 9., 98), 0.56, 0.90), STEPS(FBM(0.9, 0.55, 0.2, 99), 0.46, 0.72)), 0.55));
        STAIN(made_hex("#7d6646"), BY(SUNK(0.05, 0.010), 0.55));
#undef RUN
#undef ONE_WAY
    } else if (recipe_is(name, "asphalt")) {
        // Stones no larger than a nail in tar, polished pale where wheels go; mended in one place and cracked in the next.
        D3 c = OWN("#4b4a49");
        RField big = FBM(1.3, 0.55, 0.4, 111), mid = FBM(0.19, 0.6, 0.2, 112), stones = noise(l, PATTERN_KIND_CRYSTALS, 0.0075, 0.5, 0.35, 113), bits = noise(l, PATTERN_KIND_GRIT, 0.011, 0.5, 0., 114), fine = FBM(0.004, 0.7, 0., 115);
        RField crack = noise(l, PATTERN_KIND_CRACKS, 0.62, 0.5, 0.55, 116), where = STEPS(FBM(0.9, 0.5, 0.3, 117), 0.50, 0.70), line = TIMES(STEPS(crack, 0.028, 0.006), where);
        COAT(.grain = made_grain("concrete", l->scale), .color = RAMP(SUM({stones, 0.46}, {big, 0.30}, {mid, 0.26}, {fine, 0.20}), by(c, 0.55), by(c, 0.78), c, by(c, 1.22), by(made_to(c, made_hex("#8d8a84"), 0.5), 1.30)),
            .rough = MAYBE(PLUS(NUM(ROUGH(0.88) - 0.06), BY(mid, 0.12))), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(PLUS(BY(stones, 0.0021), BY(big, 0.003)), BY(fine, 0.0004))));
        COAT(.color = ONE(by(made_to(c, made_hex("#b5afa4"), 0.7), 1.1)), .mask = MAYBE(BY(STEPS(bits, 0.70, 0.86), 0.50)));
        COAT(.color = ONE(by(c, 0.30)), .height = MAYBE(NUM(-0.004)), .mask = MAYBE(BY(line, 0.9)));
        STAIN(made_hex("#6e6a63"), BY(STEPS(FBM(0.55, 0.6, 0.5, 118), 0.55, 0.85), 0.35 + 0.4 * age));
    } else if (recipe_is(name, "setts") || recipe_is(name, "slabs") || recipe_is(name, "kerbs")) {
        // Laid by hand in rows across: hewn granite the size of a loaf, slabs one walks on, or the long stones along a street.
        const bool setts = recipe_is(name, "setts"), slabs = recipe_is(name, "slabs"); D3 c = OWN(setts ? "#74706a" : slabs ? "#98938a" : "#8b8883");
        const double size = setts ? 0.125 : slabs ? 0.45 : 1., joint = setts ? 0.0075 : slabs ? 0.0045 : 0.004, round_ = setts ? 0.026 : slabs ? 0.008 : 0.006;
        RPattern wall = made_pattern(PATTERN_KIND_BRICK, size * l->scale);
        wall.stretch = d3(setts ? 1.45 : slabs ? 1.45 : 0.95, 1., 1.);
        wall.shift = 0.5;
        wall.seed = l->seed;
        RField one = made_noise(wall), big = FBM(0.8, 0.5, 0.2, 121), mid = FBM(0.10, 0.62, 0., 122), fine = FBM(0.02, 0.72, 0., 123), sand = noise(l, PATTERN_KIND_CRYSTALS, 0.0045, 0.5, 0.2, 124);
        wall.kind = PATTERN_KIND_BRICKS;
        RField edge = LESS(made_noise(wall), BY(PLUS(mid, NUM(-0.35)), setts ? 0.012 : 0.006)), on = STEPS(edge, joint * 0.5, joint * 1.5);
        COAT(.grain = made_grain("earth", l->scale), .color = RAMP(PLUS(BY(mid, 0.6), BY(sand, 0.4)), made_hex("#3a342b"), made_hex("#564d40"), made_hex("#6f6555")), .rough = MAYBE(NUM(0.96)), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(fine, 0.0016), BY(sand, 0.0006))));
        COAT(.grain = made_grain(slabs ? "sandstone" : "granite", l->scale), .color = RAMP(SUM({one, setts ? 0.62 : 0.42}, {big, 0.20}, {mid, 0.24}, {fine, 0.18}, {sand, 0.24}), by(c, 0.52), by(c, 0.78), c, by(c, 1.18), by(made_to(c, made_hex("#c9c3b6"), 0.5), 1.18)),
            .rough = MAYBE(PLUS(NUM(ROUGH(setts ? 0.70 : 0.82) - 0.06), BY(mid, 0.14))),
            .height = MAYBE(PLUS(PLUS(PLUS(BY(STEPS(edge, joint * 0.5, round_ + joint), setts ? 0.013 : 0.005), BY(one, setts ? 0.005 : 0.0025)), BY(mid, setts ? 0.004 : 0.002)), BY(sand, 0.0003))), .mask = MAYBE(on), .fill = 1.);
        STAIN(made_hex("#5d574c"), BY(SUNK(0.05, 0.004), 0.7));
        STAIN(made_hex("#76706a"), BY(STEPS(FBM(0.7, 0.65, 0.5, 125), 0.55, 0.85), 0.35 + 0.4 * age));
        // Where many have trodden out what they chewed.
        if (slabs) COAT(.color = ONE(by(c, 0.55)), .mask = MAYBE(BY(TIMES(STEPS(noise(l, PATTERN_KIND_SPOTS, 0.11, 0.5, 0., 126), 0.10, 0.06), on), 0.35)));
    } else if (recipe_is(name, "snowfield")) {
        D3 c = OWN("#dfe6ec");
        RField big = FBM(1.2, 0.55, 0.5, 71), fine = FBM(0.03, 0.7, 0., 72);
        COAT(.color = RAMP(SUM({big, 0.6}, {fine, 0.4}), by(c, 0.8), c, d3(0.88, 0.9, 0.92)), .rough = MAYBE(PLUS(NUM(ROUGH(0.6) - 0.08), BY(big, 0.16))), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(big, 0.05), BY(fine, 0.004))));
    } else if (recipe_is(name, "bare mud") || recipe_is(name, "bare earth")) {
        // With nothing lying on it and nothing modelled into it: what is trodden is a mesh, and its own stuff only its grain (c/trod).
        const bool earth = recipe_is(name, "bare earth"); const double crumbs = earth ? 1.8 : 1.; D3 c = OWN(earth ? "#5f4a34" : "#4d3b29");
        RField big = FBM(0.55, 0.55, 0.4, 111), mid = FBM(0.075, 0.62, 0.3, 112), fine = FBM(0.014, 0.72, 0.2, 113), crumb = noise(l, PATTERN_KIND_CELLS, 0.011, 0.5, 0.35, 114), bits = noise(l, PATTERN_KIND_GRIT, 0.016, 0.5, 0., 115), pits = noise(l, PATTERN_KIND_SPOTS, 0.020, 0.5, 0.4, 116);
        RField film = STEPS(PLUS(BY(mid, 0.6), BY(big, 0.4)), 0.52, 0.36);
        COAT(.grain = made_grain("concrete", l->scale), .color = RAMP(SUM({big, 0.40}, {mid, 0.34}, {fine, 0.34}, {crumb, 0.10}), by(c, 0.58), by(c, 0.82), c, by(c, 1.16), by(made_to(c, made_hex("#8d7a5f"), 0.35), 1.25)),
            .rough = MAYBE(PLUS(PLUS(NUM(ROUGH(earth ? 0.95 : 0.80) - 0.04), BY(film, earth ? 0. : -0.22)), BY(fine, 0.08))), .metal = MAYBE(NUM(0.)),
            .height = MAYBE(PLUS(PLUS(PLUS(BY(mid, 0.0035), BY(fine, 0.0016 * crumbs)), BY(crumb, -0.0011 * crumbs)), BY(STEPS(pits, 0.45, 0.), -0.0012))));
        // Small stones, a few, and bits of straw and root gone dark.
        COAT(.color = ONE(made_to(by(c, 1.5), made_hex("#8f8779"), 0.6)), .mask = MAYBE(BY(STEPS(bits, 0.84, 0.94), 0.6)));
        COAT(.color = ONE(by(c, 0.55)), .mask = MAYBE(BY(STEPS(bits, 0.16, 0.06), 0.6)));
    } else if (recipe_is(name, "bare sand")) {
        D3 c = OWN("#b39a72");
        RField big = FBM(0.8, 0.55, 0.4, 121), fine = FBM(0.018, 0.65, 0., 122), grain = noise(l, PATTERN_KIND_CRYSTALS, 0.0026, 0.5, 0.2, 123), bits = noise(l, PATTERN_KIND_GRIT, 0.0065, 0.5, 0., 124);
        COAT(.grain = made_grain("sandstone", l->scale), .color = RAMP(SUM({big, 0.34}, {fine, 0.30}, {grain, 0.42}), by(c, 0.62), by(c, 0.85), c, by(c, 1.16), by(c, 1.32)), .rough = MAYBE(PLUS(NUM(ROUGH(0.94) - 0.04), BY(fine, 0.08))), .metal = MAYBE(NUM(0.)),
            .height = MAYBE(PLUS(BY(fine, 0.0012), BY(grain, 0.00035))));
        COAT(.color = ONE(by(made_to(c, made_hex("#5a4a3a"), 0.7), 0.7)), .height = MAYBE(NUM(0.0003)), .mask = MAYBE(BY(STEPS(bits, 0.24, 0.12), 0.7)));
        COAT(.color = ONE(made_to(by(c, 1.4), made_hex("#e6dcc8"), 0.5)), .height = MAYBE(NUM(0.0003)), .mask = MAYBE(BY(STEPS(bits, 0.80, 0.90), 0.7)));
    } else if (recipe_is(name, "fresh snow")) {
        D3 c = OWN("#e4eaf0");
        RField big = FBM(1.0, 0.55, 0.4, 131), fine = FBM(0.020, 0.75, 0., 132), grain = noise(l, PATTERN_KIND_CRYSTALS, 0.0034, 0.5, 0.2, 133);
        COAT(.color = RAMP(SUM({big, 0.4}, {fine, 0.35}, {grain, 0.25}), by(c, 0.90), c, d3(0.90, 0.92, 0.94)), .rough = MAYBE(PLUS(NUM(ROUGH(0.62) - 0.08), BY(grain, 0.16))), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(fine, 0.0016), BY(grain, 0.0006))));
    } else return false;
    return true;
}

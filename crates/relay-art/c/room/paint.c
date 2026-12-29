// What furniture is painted with. The C of src/world/room/paint.rs.
#include "room/coats.h"
#include "stuff/stuff.h"

static const RStuff NOTHING = {0};
#define SOME(x) ((RRealOpt){true, x})
#define COL(r, g, b) ((RD3Opt){true, {{r, g, b}}})
bool room_stuff(Mem *m, Text name, const RoomLooks *l, RStuff *out) {
    (void)m;
    RStuff s = NOTHING;
    if (IS(name, "Glass")) { s.color = COL(0.965, 0.985, 0.975); s.rough = SOME(0.02); s.glass = 1.; s.ior = SOME(1.5); s.depth = SOME(0.); }
    else if (IS(name, "Liquid")) {
        D3 c = l->glow.is ? l->glow.v : d3(0.16, 0.85, 0.55);
        s.color = COL(0.25 + 0.75 * c.c[0], 0.25 + 0.75 * c.c[1], 0.25 + 0.75 * c.c[2]);
        s.rough = SOME(0.02); s.glass = 1.; s.ior = SOME(1.33); s.depth = SOME(IS(l->kind, "tank") ? 0.9 : 0.05);
    }
    else if (IS(name, "Ink")) { s.color = COL(0.030, 0.028, 0.034); s.rough = SOME(0.7); s.metal = SOME(0.); }
    else if (IS(name, "Straw")) { s.color = COL(0.40, 0.29, 0.12); s.rough = SOME(0.8); s.metal = SOME(0.); }
    else if (IS(name, "Bubble")) { s.color = COL(1., 1., 1.); s.rough = SOME(0.); s.glass = 1.; s.ior = SOME(1.02); }
    else if (IS(name, "Bottle")) {
        static const D3 OF[] = {D(0.30, 0.42, 0.18), D(0.42, 0.25, 0.10), D(0.24, 0.36, 0.30)};
        s.color = (RD3Opt){true, OF[l->seed % 3]}; s.rough = SOME(0.05); s.glass = 1.; s.ior = SOME(1.5); s.depth = SOME(0.012);
    }
    else if (IS(name, "Water")) { s.color = COL(0.30, 0.34, 0.30); s.rough = SOME(0.03); s.metal = SOME(0.); }
    else if (IS(name, "Wax")) { if (!stuff_like(recipe_words("wax"), &s)) return false; s.color = COL(0.72, 0.62, 0.44); }
    else if (IS(name, "Flame")) { s.color = COL(0., 0., 0.); s.rough = SOME(1.); s.glow = COL(1., 0.50, 0.16); s.power = SOME(3.5); }
    else if (IS(name, "Bulb")) { s.color = COL(1., 1., 1.); s.rough = SOME(0.4); s.glow = COL(1., 0.72, 0.42); s.power = SOME(4.5); }
    else if (IS(name, "Frosted")) { s.color = COL(0.86, 0.88, 0.82); s.rough = SOME(0.38); s.glass = 1.; s.ior = SOME(1.45); s.depth = SOME(0.); }
    else if (IS(name, "Glow")) { s.color = COL(0.1, 0.1, 0.1); s.rough = SOME(0.4); s.glow = l->glow.is ? l->glow : IS(l->style, "scifi") ? COL(0.30, 0.82, 1.) : COL(1., 0.78, 0.52); s.power = SOME(7.); }
    else return false;
    s.name = name;
    *out = s;
    return true;
}
bool room_sheen(Text name, RStuff *out) {
    RStuff s = NOTHING;
    s.name = name;
    if (IS(name, "Drape")) { s.through = 0.35; s.two_sided = (RBoolOpt){true, true}; }
    else if (IS(name, "Paperback")) { s.through = 0.2; s.two_sided = (RBoolOpt){true, true}; }
    else if (IS(name, "Cobweb")) { s.through = 0.5; s.two_sided = (RBoolOpt){true, true}; }
    else if (IS(name, "Shade")) { s.through = 0.6; s.two_sided = (RBoolOpt){true, true}; }
    else if (IS(name, "Rug") || IS(name, "Hide")) s.sheen = 0.10;
    else if (IS(name, "Blanket") || IS(name, "Accent") || IS(name, "Banner")) s.sheen = 0.35;
    else if (IS(name, "Fire")) { s.power = SOME(1.7); s.two_sided = (RBoolOpt){true, false}; }
    else if (IS(name, "Ember")) { s.power = SOME(1.6); s.two_sided = (RBoolOpt){true, false}; }
    else if (IS(name, "Crystal")) { s.power = SOME(2.); s.two_sided = (RBoolOpt){true, false}; }
    else if (IS(name, "Lacquer")) { s.coat = 0.25; s.coat_rough = SOME(0.22); }
    else return false;
    *out = s;
    return true;
}

// ---- what is done to a ready one
/// A painting: hills under a sky for the old, plain shapes for the new.
static RLayers canvas(Mem *m, const RoomLooks *l) {
    RLayers v = READY("cloth", mats_usual(), COLOR(C("#b9ab8c")) ROUGH(0.6) k.scale = 0.6; k.seed = l->seed;);
    RField x = AXIS(0), z = AXIS(2), strokes = NOISE(FBM, 0.035, 5 + l->seed, LONG(5., 1., 1.), p_.rough = 0.65, p_.warp = 0.4);
    if (IS(l->style, "modern") || IS(l->style, "scifi")) {
        static const struct { const char *c; double x, z, r; } BALLS[] = {{"#b5613a", -0.10, 0.36, 0.155}, {"#2f3f44", 0.13, 0.27, 0.115}, {"#d2a25a", 0.05, 0.44, 0.055}};
        PUT(.color = ONE(C("#ddd4c3")), .mask = MAYBE(NUM(1.)));
        for (int i = 0; i < 3; i++) PUT(.color = ONE(C(BALLS[i].c)), .rough = MAYBE(NUM(0.55)), .mask = MAYBE(BY(STEPS(PLUS(BALL(d3(BALLS[i].x, 0., BALLS[i].z), d3(BALLS[i].r, 9., BALLS[i].r)), OFF(strokes, 0.05)), 1., 0.985), 0.95)));
        PUT(.color = ONE(C("#2a2826")), .mask = MAYBE(BY(CURVE(PLUS(PLUS(PLUS(BY(x, 0.55), z), NUM(-0.24)), OFF(strokes, 0.02)), P(-0.004, 0.), P(-0.002, 1.), P(0.002, 1.), P(0.004, 0.)), 0.9)));
        return v;
    }
    PUT(.color = RAMP(PLUS(BY(CURVE(z, P(0.1, 0.), P(0.62, 1.)), 0.75), BY(strokes, 0.35)), C("#c79a5a"), C("#a08a6a"), C("#5b6468"), C("#38444c")), .rough = MAYBE(NUM(0.42)), .mask = MAYBE(NUM(1.)), .height = MAYBE(BY(strokes, 4e-4)));
    static const struct { double at, size; const char *c; uint32_t seed; } HILLS[] = {{0.20, 0.50, "#4d5650", 3}, {0.12, 0.35, "#39402c", 9}, {0.03, 0.22, "#231f14", 15}};
    for (int i = 0; i < 3; i++) {
        D3 c = C(HILLS[i].c); RField hill = STEPS(LESS(PLUS(BY(NOISE(FBM, HILLS[i].size, HILLS[i].seed + l->seed, LONG(1., 1., 40.), p_.octaves = 3, p_.rough = 0.5), 0.30), NUM(HILLS[i].at)), z), -0.004, 0.004);
        PUT(.color = RAMP(strokes, DIM(c, 0.6), c, DIM(c, 1.7)), .rough = MAYBE(NUM(0.40)), .mask = MAYBE(hill));
    }
    PUT(.color = ONE(d3(0.62, 0.50, 0.32)), .mask = MAYBE(NUM(0.55)), .multiply = true);
    return v;
}
/// Steel rubbed one way with grit, wiped every day.
static RLayers brushed(Mem *m, D3 c, double rough) {
    RLayers v = {0}; RField hair = NOISE(FBM, 0.0035, 421, LONG(60., 1., 1.), p_.rough = 0.7), hand = CLOUD(0.16, 0.6, 422);
    PUT(.color = RAMP(hair, DIM(c, 0.82), c, LIT(c, 1.12)), .rough = MAYBE(PLUS(PLUS(BY(hair, 0.12), BY(hand, 0.08)), NUM(rough - 0.10))), .metal = MAYBE(NUM(1.)), .height = MAYBE(BY(hair, 0.00003)));
    PUT(.color = ONE(d3(0.45, 0.43, 0.41)), .rough = MAYBE(NUM(0.6)), .mask = MAYBE(BY(STEPS(CAVITY(0.02), 0.4, 1.), 0.45)), .multiply = true);
    return v;
}
/// Stone that water stands behind: dark and green low down, runs of lime from the joints, soot high up.
static RLayers damp(Mem *m, RLayers v, double a, uint32_t seed) {
    RField low = STEPS(PLUS(BY(AXIS(2), -1.), BY(CLOUD(0.7, 0.6, 401 + seed), 1.9)), 0.15, 1.05);
    PUT(.color = ONE(d3(0.46, 0.45, 0.40)), .rough = MAYBE(PLUS(BY(CLOUD(0.2, 0.6, 402), 0.3), NUM(0.42))), .mask = MAYBE(BY(low, 0.55 + 0.35 * a)), .multiply = true);
    PUT(.color = RAMP(CLOUD(0.012, 0.75, 403), C("#23291a"), C("#3b4527"), C("#5a6236")), .rough = MAYBE(NUM(0.95)), .height = MAYBE(BY(CLOUD(0.006, 0.7, 404), 0.0012)),
        .mask = MAYBE(BY(STEPS(PLUS(PLUS(CLOUD(0.16, 0.72, 405 + seed), BY(CAVITY(0.04), 0.18)), BY(low, 0.16)), 0.72, 0.84), 0.85)));
    RField run = TIMES(STEPS(NOISE(FBM, 0.07, 406 + seed, LONG(1., 1., 14.), p_.rough = 0.65, p_.warp = 0.2), 0.60, 0.80), STEPS(CLOUD(0.9, 0.5, 407 + seed), 0.48, 0.70));
    PUT(.color = ONE(C("#a9a596")), .rough = MAYBE(NUM(0.8)), .mask = MAYBE(BY(run, 0.42)));
    PUT(.color = ONE(d3(0.60, 0.57, 0.53)), .mask = MAYBE(BY(STEPS(CLOUD(1.1, 0.55, 408 + seed), 0.45, 0.75), 0.6)), .multiply = true);
    return v;
}
/// What a tree leaves in its boards: dark lines along them, no two boards of one tone, their edges rubbed pale and dirt where nobody wipes.
/// What is as large as a wall is coarser: its picture holds nothing finer.
static RLayers sawn(Mem *m, RLayers v, double much, const RoomLooks *l) {
    uint32_t seed = l->seed; bool big = IS(l->kind, "wall") || IS(l->kind, "floor") || IS(l->kind, "ceiling") || IS(l->kind, "corner"); double wide = big ? 2.1 : 1.;
    if (big) much *= 1.35;
#define ALONG(size, long_, s) NOISE(FIBRES, (size) * wide, (s) + seed, LONG(long_, 1., 1.), p_.warp = 0.35, p_.rough = 0.62)
    RField line = STEPS(ALONG(0.0060, 26., 301), 0.52, 0.68), pore = STEPS(ALONG(0.0030, 30., 304), 0.54, 0.68), broad = ALONG(0.032, 9., 302);
    PUT(.color = RAMP(PART, D(0.70, 0.68, 0.66), D(1., 0.98, 0.95), D(0.82, 0.76, 0.70), D(1.12, 1.06, 0.98), D(0.86, 0.86, 0.86)), .mask = MAYBE(NUM(0.9)), .multiply = true);
    PUT(.color = ONE(d3(0.42, 0.36, 0.32)), .height = MAYBE(NUM(big ? -0.0007 : -0.00025)), .mask = MAYBE(BY(TIMES(line, STEPS(broad, 0.30, 0.60)), least(0.70 * much, 1.))), .multiply = true);
    PUT(.color = ONE(d3(0.58, 0.52, 0.47)), .mask = MAYBE(BY(pore, least(0.60 * much, 1.))), .multiply = true);
    PUT(.color = ONE(d3(0.62, 0.57, 0.53)), .mask = MAYBE(BY(STEPS(broad, 0.52, 0.78), least(0.55 * much, 1.))), .multiply = true);
    PUT(.color = ONE(d3(1.55, 1.48, 1.38)), .mask = MAYBE(BY(TIMES(STEPS(EDGE(0.007), 0.25, 0.8), STEPS(CLOUD(0.03, 0.66, 303 + seed), 0.30, 0.62)), least(0.62 * much, 1.))), .multiply = true);
    PUT(.color = ONE(d3(0.34, 0.29, 0.25)), .rough = MAYBE(NUM(0.85)), .mask = MAYBE(BY(STEPS(CAVITY(0.03), 0.25, 0.9), least(0.75 * much, 0.9))), .multiply = true);
    return v;
}
/// Paint laid on boards with a brush: the wood's lines show through it, and it has split along them here and there. Each line is what stands out
/// of the grain on one side only: where a picture is too coarse to show the grain, none is drawn, not all of it.
static RLayers brushed_on(Mem *m, D3 c, double a, uint32_t seed) {
    RLayers v = {0}; RField grain = NOISE(FIBRES, 0.006, 321, LONG(24., 1., 1.), p_.warp = 0.3, p_.rough = 0.65), tone = CLOUD(0.28, 0.6, 322 + seed), hand = CLOUD(0.05, 0.65, 323);
    PUT(.color = RAMP(PLUS(BY(tone, 0.6), BY(grain, 0.4)), DIM(c, 0.74), DIM(c, 0.90), c, LIT(c, 1.06), LIT(c, 1.14)), .rough = MAYBE(PLUS(BY(hand, 0.22), NUM(0.41))), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(grain, 0.00012)));
    RField split = TIMES(STEPS(NOISE(FIBRES, 0.0075, 324 + seed, LONG(22., 1., 1.), p_.warp = 0.3, p_.rough = 0.55), 0.66, 0.70), STEPS(CLOUD(0.11, 0.6, 325 + seed), 0.62 - 0.22 * a, 0.72 - 0.22 * a));
    PUT(.color = ONE(DIM(c, 0.30)), .rough = MAYBE(NUM(0.85)), .height = MAYBE(NUM(-0.0002)), .mask = MAYBE(BY(split, 0.35 + 0.45 * a)));
    // Chalked where light and rain come from above.
    PUT(.color = ONE(LIT(c, 1.45)), .rough = MAYBE(NUM(0.78)), .mask = MAYBE(BY(TIMES(STEPS(FACING(0., 0., 1.), 0.2, 1.), STEPS(CLOUD(0.07, 0.72, 326 + seed), 0.40, 0.80)), 0.35 * a)));
    return v;
}
/// Old paint: off in flakes down to grey wood at its edges and low down, a second coat under the first, grime round what is held.
static RLayers flaked(Mem *m, RLayers v, double a, uint32_t seed) {
    RField chips = PLUS(CLOUD(0.055, 0.72, 311 + seed), BY(CLOUD(0.010, 0.7, 312), 0.16));
    RField where = PLUS(BY(STEPS(EDGE(0.018), 0.15, 0.95), 0.24), BY(STEPS(CLOUD(0.55, 0.5, 313 + seed), 0.45, 0.75), 0.11)), off = PLUS(chips, where);
    double cut = 0.93 - 0.08 * a;
    RField grain = NOISE(FIBRES, 0.006, 314, LONG(22., 1., 1.), p_.warp = 0.3, p_.rough = 0.65);
    PUT(.color = RAMP(CLOUD(0.02, 0.7, 315), C("#b9b49c"), C("#cfc9b2")), .rough = MAYBE(NUM(0.62)), .height = MAYBE(NUM(-0.0002)), .mask = MAYBE(STEPS(off, cut - 0.050, cut - 0.042)));
    PUT(.color = RAMP(grain, C("#3b2c20"), C("#6b5139"), C("#8f7456"), C("#a48c6f")), .rough = MAYBE(NUM(0.85)), .height = MAYBE(PLUS(BY(grain, 0.0003), NUM(-0.0006))), .mask = MAYBE(STEPS(off, cut, cut + 0.008)));
    PUT(.color = ONE(d3(0.55, 0.49, 0.40)), .rough = MAYBE(NUM(0.75)), .mask = MAYBE(BY(PLUS(BY(STEPS(CAVITY(0.035), 0.2, 0.9), 0.8), BY(STEPS(CLOUD(0.35, 0.6, 316 + seed), 0.55, 0.85), 0.30)), 0.4 + 0.6 * a)), .multiply = true);
    return v;
}
#define ABS(f) CURVE(f, P(-9., 9.), P(0., 0.), P(9., 9.))
/// A field of one colour with a border and a device of rings and a cross in the middle.
static RLayers banner(Mem *m, const RoomLooks *l) {
    Text st = l->style; D3 c = l->cloth.is ? l->cloth.v : C(IS(st, "medieval") ? "#6a1a18" : IS(st, "modern") ? "#2f4a52" : IS(st, "worn") ? "#4f4a3a" : "#22303c"), gold = C(IS(st, "scifi") ? "#d8dde0" : "#b98d3e");
    RLayers v = READY("cloth", mats_usual(), COLOR(c) WOVEN("twill") k.scale = 1.4; k.wear = 0.15 + 0.4 * l->age; k.dirt = 0.2 + 0.4 * l->age; k.age = 0.4 * l->age; k.seed = l->seed;);
    double half = l->half.c[0], mid = 1.02;
    RField x = AXIS(0), z = AXIS(2), ax = ABS(x), thread = STEPS(CLOUD(0.004, 0.6, 5), 0.12, 0.35);
#define GILT(f) PUT(.color = ONE(gold), .rough = MAYBE(NUM(0.55)), .height = MAYBE(NUM(0.0004)), .mask = MAYBE(BY(TIMES(f, thread), 0.92)))
    GILT(CURVE(ax, P(half * 0.80, 0.), P(half * 0.805, 1.), P(half * 0.87, 1.), P(half * 0.875, 0.)));
    // The tails' border keeps to their edge.
    RField low = PLUS(PLUS(z, BY(ax, 0.24 / half)), NUM(-0.24));
    GILT(TIMES(CURVE(low, P(0.045, 0.), P(0.047, 1.), P(0.070, 1.), P(0.072, 0.)), STEPS(ax, half * 0.81, half * 0.80)));
    RField r = BALL(d3(0., 0., mid), d3(half * 0.52, 9., half * 0.52));
    GILT(CURVE(r, P(0.90, 0.), P(0.91, 1.), P(1., 1.), P(1.01, 0.)));
    RField up = ABS(PLUS(z, NUM(-mid))), arm = MOST(STEPS(LESS(ax, BY(up, 0.32)), half * 0.055, half * 0.05), STEPS(LESS(up, BY(ax, 0.32)), half * 0.055, half * 0.05));
    GILT(TIMES(arm, STEPS(r, 0.78, 0.76)));
    GILT(STEPS(r, 0.15, 0.13));
    return v;
}
/// Each piece of it a little lighter, darker, warmer than the next.
static RLayers toned(Mem *m, RLayers v) {
    PUT(.color = RAMP(PART, D(0.66, 0.64, 0.62), D(0.95, 0.90, 0.82), D(0.78, 0.80, 0.82), D(1., 0.97, 0.92), D(0.72, 0.66, 0.58)), .mask = MAYBE(NUM(0.85)), .multiply = true);
    return v;
}
/// Glazed tiles with their joints, no two quite of one tone.
static RLayers tiled(Mem *m, RLayers v, double size, uint32_t seed) {
#define LAID_(kind_) NOISE(kind_, size, seed, p_.octaves = 5)
    RField inside = PLUS(LAID_(BRICKS), OFF(CLOUD(0.02, 0.6, 5), 0.0010));
    PUT(.color = RAMP(LAID_(BRICK), D(0.88, 0.89, 0.88), D(1., 1., 1.), D(0.94, 0.93, 0.90)), .mask = MAYBE(NUM(1.)), .multiply = true);
    PUT(.height = MAYBE(CURVE(inside, P(0.0012, -0.0014), P(0.0030, 0.))), .color = RAMP(CLOUD(0.05, 0.7, 6), C("#5e5a50"), C("#8f8a7e")), .rough = MAYBE(NUM(0.9)), .mask = MAYBE(STEPS(inside, 0.0024, 0.0018)));
    return v;
}
/// Leather and cloth backs of all colours, a gilt line and a label on some.
static RLayers books(Mem *m, const RoomLooks *l) {
    static const char *const NEW[] = {"#23303f", "#8b2f25", "#cfc6b0", "#3f5a4a", "#c08a2e", "#20201f", "#6f7f8c", "#a9502c", "#e0d9c8", "#4a3658"}, *const OLD[] = {"#5a2a1a", "#37402c", "#6d4a24", "#2a2a33", "#7a5c36", "#4a1c18", "#2f3a3c", "#80683f", "#3b2618", "#5c4a30"};
    RLayers v = READY("leather", mats_usual(), COLOR(C("#6a3b24")) k.wear = 0.5; k.dirt = 0.3; k.age = 0.4; k.seed = l->seed;); D3 ramp[20];
    for (int i = 0; i < 20; i++) ramp[i] = C((IS(l->style, "modern") ? NEW : OLD)[i / 2]);
    PUT(.color = made_ramp(m, PART, ramp, 20), .mask = MAYBE(NUM(0.86)), .rough = MAYBE(PLUS(BY(CLOUD(0.03, 0.6, 8), 0.25), NUM(0.42))));
    // Two gilt lines across its back.
    RField back = STEPS(FACING(0., -1., 0.), 0.35, 0.6), line = STEPS(WAVES(((RField){.is = FIELD_FLAT, .flat = 1}), 0.061), 0.992, 0.999);
    PUT(.color = ONE(C("#b08a45")), .metal = MAYBE(NUM(0.85)), .rough = MAYBE(NUM(0.4)), .mask = MAYBE(BY(TIMES(TIMES(TIMES(back, line), STEPS(PART, 0.35, 0.36)), STEPS(CLOUD(0.01, 0.7, 6), 0.35, 0.5)), 0.8)));
    return v;
}
#define DARK_GLASS PUT(.color = ONE(d3(0.006, 0.010, 0.014)), .rough = MAYBE(PLUS(BY(CLOUD(0.09, 0.6, 3), 0.08), NUM(0.10))), .metal = MAYBE(NUM(0.)), .height = MAYBE(NUM(0.)))
/// Dark glass with fields of writing, graphs and tables in a grid, a line round each.
static RLayers screen(Mem *m, const RoomLooks *l) {
    D3 c = l->glow.is ? l->glow.v : d3(0.30, 0.82, 1.); RLayers v = {0}; double high = 0.085; uint32_t seed = l->seed;
    RField x = {.is = FIELD_FLAT, .flat = 0}, y = {.is = FIELD_FLAT, .flat = 1};
    RField inside = NOISE(BRICKS, high, 7 + seed, LONG(1.75, 1., 1.), p_.shift = 0.5, p_.octaves = 5), id = NOISE(BRICK, high, 7 + seed, LONG(1.75, 1., 1.), p_.shift = 0.5, p_.octaves = 5);
#define BETWEEN_(a, b) TIMES(STEPS(id, (a) - 0.001, (a) + 0.001), STEPS(id, (b) + 0.001, (b) - 0.001))
    RField within_ = STEPS(inside, 0.0075, 0.0080);
    // Writing: rows of words of many lengths.
    RField row = STEPS(WAVES(y, 0.0098), 0.60, 0.68), word = STEPS(NOISE(FBM, 0.009, 11 + seed, p_.octaves = 2, p_.rough = 0.5, LONG(2., 0.6, 1.)), 0.455, 0.475), text = TIMES(row, word);
    // A graph: a line that wanders, and what is under it.
    RField level = NOISE(FBM, 0.035, 21 + seed, p_.octaves = 3, p_.rough = 0.6, LONG(1., 400., 400.)), local = WAVES(y, high * 2.), over = PLUS(LESS(local, BY(level, 0.9)), NUM(-0.05));
    RField graph = MOST(CURVE(over, P(-0.020, 0.), P(-0.008, 1.), P(0.008, 1.), P(0.020, 0.)), BY(TIMES(STEPS(over, 0., -0.02), STEPS(WAVES(x, 0.0042), 0.4, 0.6)), 0.22));
    // A table of cells, some lit.
#define SMALL_(kind_) NOISE(kind_, 0.0115, 31 + seed, LONG(2.2, 1., 1.), p_.octaves = 5)
    RField table = TIMES(STEPS(SMALL_(BRICKS), 0.0011, 0.0014), CURVE(SMALL_(BRICK), P(0., 0.06), P(0.60, 0.10), P(0.62, 0.45), P(0.85, 0.50), P(0.87, 1.)));
    RField edge = CURVE(inside, P(0.0028, 0.), P(0.0032, 1.), P(0.0040, 1.), P(0.0044, 0.));
    RField show = TIMES(ALL_MOST(BY(TIMES(text, BETWEEN_(0., 0.42)), 0.85), TIMES(graph, BETWEEN_(0.42, 0.68)), BY(TIMES(table, BETWEEN_(0.68, 1.)), 0.8)), within_);
    DARK_GLASS;
    PUT(.glow = ONE(DIM(c, 0.035)), .mask = MAYBE(NUM(1.)));
    PUT(.glow = ONE(DIM(c, 0.40)), .mask = MAYBE(edge));
    PUT(.glow = ONE(LIT(c, 1.1)), .mask = MAYBE(show));
    // One field in a colour that warns.
    PUT(.glow = ONE(d3(1., 0.46, 0.12)), .mask = MAYBE(TIMES(show, BETWEEN_(0.36, 0.45))));
    return v;
}
static RField near_(Mem *m, RField f, double w) { return CURVE(f, P(-w * 1.5, 0.), P(-w, 1.), P(w, 1.), P(w * 1.5, 0.)); }
static RField heights(Mem *m, RField land, double from, double by, int n, double w) {
    RField o = NUM(0.);
    for (int k = 0; k < n; k++) { RField f = near_(m, PLUS(land, NUM(-from - by * (double)k)), w); o = k ? MOST(o, f) : f; }
    return o;
}
static RField grid(Mem *m, double p, double lo) { double hi = lo + (1. - lo) * 0.5; return MOST(STEPS(WAVES(AXIS(0), p), lo, hi), STEPS(WAVES(AXIS(1), p), lo, hi)); }
static RField round_(double x, double y, double r) { return BALL(d3(x, y, 0.), d3(r, r, 99.)); }
static RField ring(Mem *m, double x, double y, double r, double w) { return near_(m, PLUS(round_(x, y, r), NUM(-1.)), w / r); }
/// A map on dark glass: lines of height, a grid, rings round the middle, a route and what is marked.
static RLayers map(Mem *m, const RoomLooks *l) {
    static const D2 MARKS[] = {P(-0.46, 0.22), P(0.38, -0.30), P(0.58, 0.36)};
    D3 c = l->glow.is ? l->glow.v : d3(0.30, 0.82, 1.); RLayers v = {0}; RField x = AXIS(0), y = AXIS(1), land = NOISE(FBM, 0.62, 401 + l->seed, LONG(1., 1., 400.), p_.octaves = 5, p_.rough = 0.55, p_.warp = 0.25);
    RField route = TIMES(near_(m, PLUS(PLUS(y, BY(x, -0.22)), OFF(NOISE(FBM, 0.42, 411, LONG(1., 400., 400.), p_.octaves = 2), 0.34)), 0.0030), STEPS(WAVES(x, 0.030), 0.30, 0.40));
    RField seas = STEPS(land, 0.44, 0.43), marked = NUM(0.);
    for (int i = 0; i < 3; i++) { double u = MARKS[i].c[0] * l->half.c[0], w = MARKS[i].c[1] * l->half.c[1]; RField f = MOST(ring(m, u, w, 0.022, 0.0022), STEPS(round_(u, w, 0.0075), 1., 0.9)); marked = i ? MOST(marked, f) : f; }
    DARK_GLASS;
    PUT(.glow = RAMP(CURVE(land, P(0.40, 0.), P(0.75, 1.)), DIM(c, 0.02), DIM(c, 0.05), DIM(c, 0.12), DIM(c, 0.24)), .mask = MAYBE(NUM(1.)));
    PUT(.glow = ONE(DIM(c, 0.16)), .mask = MAYBE(MOST(grid(m, 0.10, 0.9985), BY(TIMES(seas, grid(m, 0.02, 0.985)), 0.5))));
    PUT(.glow = ONE(DIM(c, 0.42)), .mask = MAYBE(heights(m, land, 0.44, 0.022, 14, 0.0011)));
    PUT(.glow = ONE(LIT(c, 0.95)), .mask = MAYBE(MOST(ALL_MOST(heights(m, land, 0.44, 0.088, 4, 0.0022), ring(m, 0., 0., 0.16, 0.0014), ring(m, 0., 0., 0.30, 0.0014)), ring(m, 0., 0., 0.31, 0.0008))));
    PUT(.glow = ONE(d3(1., 0.46, 0.12)), .mask = MAYBE(MOST(route, marked)));
    return v;
}
/// What burns shows its own colour: yellow at its root, red where it goes out, in streaks.
static RLayers fire(Mem *m) {
    RLayers v = {0}; RField streak = NOISE(FBM, 0.030, 81, LONG(1., 1., 4.), p_.rough = 0.6, p_.warp = 0.4), up = PLUS(BY(PLUS(AXIS(2), NUM(-0.60)), 2.5), OFF(streak, 0.95));
    PUT(.color = ONE(d3(0.01, 0.004, 0.002)), .rough = MAYBE(NUM(1.)), .metal = MAYBE(NUM(0.)), .height = MAYBE(NUM(0.)));
    PUT(.glow = RAMP(CURVE(up, P(0., 0.), P(1., 1.)), D(1., 0.66, 0.22), D(1., 0.48, 0.09), D(1., 0.30, 0.03), D(0.85, 0.16, 0.012), D(0.66, 0.09, 0.006), D(0.30, 0.03, 0.003)), .mask = MAYBE(NUM(1.)));
    return v;
}
/// Light from within: strongest along its edges and in its veins, so that its faces are told apart.
static RLayers crystal(Mem *m, const RoomLooks *l) {
    D3 c = l->glow.is ? l->glow.v : d3(0.16, 0.85, 0.72); RLayers v = {0};
    RField vein = NOISE(RIDGE, 0.09, 85 + l->seed, LONG(1., 1., 3.), p_.rough = 0.6, p_.warp = 0.6), face = STEPS(FACING(0.55, -0.45, 0.70), -0.4, 1.), edge = STEPS(EDGE(0.010), 0.2, 0.9);
    PUT(.color = ONE(d3(0.05 + 0.25 * c.c[0], 0.05 + 0.25 * c.c[1], 0.05 + 0.25 * c.c[2])), .rough = MAYBE(NUM(0.10)), .metal = MAYBE(NUM(0.)), .height = MAYBE(NUM(0.)));
    PUT(.glow = RAMP(CURVE(PLUS(PLUS(BY(face, 0.55), BY(STEPS(vein, 0.55, 0.95), 0.40)), BY(CLOUD(0.10, 0.6, 86), 0.25)), P(0.1, 0.), P(1., 1.)), DIM(c, 0.05), DIM(c, 0.22), DIM(c, 0.60), LIT(c, 1.15)), .mask = MAYBE(NUM(1.)));
    PUT(.glow = ONE(d3(least(0.35 + 0.75 * c.c[0], 1.), least(0.35 + 0.75 * c.c[1], 1.), least(0.35 + 0.75 * c.c[2], 1.))), .mask = MAYBE(BY(edge, 0.85)));
    return v;
}
static RLayers ember(Mem *m) {
    RLayers v = {0}; RField hot = CLOUD(0.020, 0.68, 83);
    PUT(.color = RAMP(hot, C("#4a4440"), C("#15100e"), C("#120a06")), .rough = MAYBE(NUM(0.95)), .metal = MAYBE(NUM(0.)), .height = MAYBE(NUM(0.)));
    PUT(.glow = RAMP(CURVE(hot, P(0.36, 0.), P(0.74, 1.)), D(0., 0., 0.), D(0.20, 0.018, 0.002), D(0.75, 0.12, 0.008), D(1., 0.34, 0.04), D(1., 0.62, 0.18)), .mask = MAYBE(NUM(1.)));
    return v;
}
/// Sprayed on in a shop: whole, a skin like an orange's in it, until years take chips out of it.
static RLayers sprayed(Mem *m, const RoomLooks *l, D3 c, double a) {
    RLayers v = {0};
    PUT(.color = RAMP(CLOUD(0.5, 0.5, 95), DIM(c, 0.95), c, LIT(c, 1.05)), .rough = MAYBE(PLUS(PLUS(BY(CLOUD(0.03, 0.6, 96), 0.08), BY(CLOUD(0.25, 0.6, 97 + l->seed), 0.10)), NUM(0.26))), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(CLOUD(0.0035, 0.5, 98), 0.00008)));
    PUT(.color = ONE(d3(1.35, 1.35, 1.32)), .mask = MAYBE(BY(TIMES(STEPS(EDGE(0.0025), 0.3, 0.9), STEPS(CLOUD(0.02, 0.6, 99), 0.45, 0.7)), 0.35 + a)), .multiply = true);
    PUT(.color = ONE(d3(0.62, 0.60, 0.56)), .rough = MAYBE(NUM(0.55)), .mask = MAYBE(BY(STEPS(CAVITY(0.03), 0.3, 1.), 0.25 + a)), .multiply = true);
    return v;
}
/// Glaze over clay: even, a little deeper where it ran, dull where nobody scrubs.
static RLayers glazed(Mem *m, const RoomLooks *l, double a, bool tiles) {
    D3 c = l->color.is ? l->color.v : C("#c9cdc6"); RLayers v = {0};
    PUT(.color = RAMP(CLOUD(0.09, 0.5, 88), DIM(c, 0.95), c, LIT(c, 1.03)), .rough = MAYBE(PLUS(BY(CLOUD(0.05, 0.6, 89), 0.10), NUM(0.09 + 0.12 * a))), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(CLOUD(0.06, 0.4, 90), 0.0004)));
    PUT(.color = ONE(d3(0.70, 0.67, 0.60)), .rough = MAYBE(NUM(0.5)), .mask = MAYBE(MOST(BY(STEPS(CAVITY(0.05), 0.3, 1.), 0.5), BY(STEPS(CLOUD(0.5, 0.6, 91 + l->seed), 0.62, 0.90), 0.20 + 0.5 * a))), .multiply = true);
    return tiles ? tiled(m, v, IS(l->kind, "floor") ? 0.25 : 0.125, l->seed) : v;
}

static MatsLook aged(const RoomLooks *l, double wear, double dirt, double age) {
    double a = within(l->age, 0., 1.); MatsLook k = mats_usual();
    k.wear = least(wear + 0.45 * a, 1.); k.dirt = least(dirt + 0.45 * a, 1.); k.age = least(age + 0.5 * a, 1.); k.seed = l->seed;
    return k;
}
#define AGED(w, d, g) aged(l, w, d, g)
#define TINT(usual) COLOR(l->color.is ? l->color.v : C(usual))
#define WEFT(usual) COLOR(l->cloth.is ? l->cloth.v : C(usual))
static RLayers plaster(Mem *m, const RoomLooks *l, double a) {
    if (IS(l->style, "medieval")) return READY("plaster", AGED(0.25, 0.22, 0.30), TINT("#b8a888"));
    if (IS(l->style, "worn")) {
        RLayers v = READY("plaster", AGED(0.35, 0.45, 0.35), TINT("#a9a58c") ROUGH(0.80));
        if (IS(l->kind, "wall")) {
            // Oil paint up to the hand's height, a line over it, peeling where damp got behind.
            RField z = AXIS(2), low = STEPS(PLUS(z, OFF(CLOUD(0.3, 0.5, 61), 0.004)), 1.302, 1.300), left = STEPS(PLUS(CLOUD(0.16, 0.66, 62 + l->seed), BY(EDGE(0.03), -0.4)), 0.33, 0.36);
            PUT(.color = RAMP(CLOUD(0.4, 0.6, 63), C("#3f5247"), C("#4b6053")), .rough = MAYBE(PLUS(BY(CLOUD(0.1, 0.6, 64), 0.2), NUM(0.34))), .height = MAYBE(NUM(0.0004)), .mask = MAYBE(TIMES(low, left)));
            PUT(.color = ONE(C("#2a2f2a")), .rough = MAYBE(NUM(0.45)), .mask = MAYBE(TIMES(CURVE(z, P(1.302, 0.), P(1.304, 1.), P(1.326, 1.), P(1.328, 0.)), left)));
        }
        // Water that ran down it.
        PUT(.color = ONE(d3(0.52, 0.42, 0.28)), .mask = MAYBE(BY(TIMES(STEPS(NOISE(FBM, 0.16, 65 + l->seed, LONG(1., 1., 9.), p_.rough = 0.6), 0.52, 0.80), STEPS(CLOUD(0.8, 0.5, 66 + l->seed), 0.45, 0.65)), 0.5 * a + 0.1)), .multiply = true);
        return v;
    }
    // Rolled on in two coats: next to nothing to see but the nap of the roller.
    D3 c = l->color.is ? l->color.v : C("#c4bfb4"); RField tone = CLOUD(1.3, 0.5, 71 + l->seed), nap = CLOUD(0.004, 0.6, 72); RLayers v = {0};
    PUT(.color = RAMP(tone, DIM(c, 0.94), c, LIT(c, 1.04)), .rough = MAYBE(PLUS(BY(nap, 0.10), NUM(0.72))), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(nap, 0.00022)));
    PUT(.color = ONE(d3(0.80, 0.78, 0.75)), .mask = MAYBE(BY(STEPS(CAVITY(0.05), 0.35, 1.), 0.35)), .multiply = true);
    return v;
}
static RLayers blanket(Mem *m, const RoomLooks *l) {
    bool old = IS(l->style, "medieval"), modern = IS(l->style, "modern"), worn = IS(l->style, "worn");
    RLayers v = READY("cloth", AGED(0.1, 0.2, 0.2), WEFT(old ? "#4a3a26" : modern ? "#9a5f3c" : worn ? "#5a5f6b" : "#5b6a78") WOVEN(modern ? "knit" : "twill") k.scale = old ? 1.6 : 1.;);
    if (!worn && !old) return v;
    // Bands woven in near its ends.
#define BAND_(at, w) CURVE(PLUS(AXIS(1), NUM(-(at))), P(-(w), 0.), P(-(w) * 0.92, 1.), P((w) * 0.92, 1.), P(w, 0.))
    PUT(.color = ONE(C(old ? "#8c6a35" : "#a38f6a")), .mask = MAYBE(BY(TIMES(ALL_MOST(BAND_(-0.72, 0.045), BAND_(-0.60, 0.012), BAND_(-0.84, 0.012)), STEPS(CLOUD(0.006, 0.6, 9), 0.15, 0.4)), 0.85)));
    return v;
}
static RLayers with(Mem *m, RLayers v, RLayer x) { PUSH(m, v, x); return v; }

/// The white inside of a fridge: clean, then stained; when it was left with the food in it, black and green spots that spread out of the corners.
static RLayers lining(Mem *m, const RoomLooks *l, double a) {
    uint32_t seed = l->seed;
    RLayers v = READY("plastic", AGED(0.10, 0.10, 0.05), COLOR(C("#d9d8d0")) ROUGH(0.34));
    if (a > 0.3) PUT(.color = ONE(d3(0.86, 0.74, 0.50)), .mask = MAYBE(BY(STEPS(PLUS(CLOUD(0.20, 0.65, 501 + seed), BY(CAVITY(0.05), 0.25)), 0.50, 0.85), 0.9 * a)), .multiply = true);
    if (a > 0.55) {
        double k = (a - 0.55) / 0.45;
        RField at = PLUS(PLUS(CLOUD(0.16, 0.70, 502 + seed), BY(CLOUD(0.018, 0.75, 503), 0.35)), BY(CAVITY(0.07), 0.22));
        PUT(.color = RAMP(CLOUD(0.012, 0.75, 504), C("#141812"), C("#2f3a24"), C("#5f6d48")), .rough = MAYBE(NUM(0.95)), .height = MAYBE(BY(CLOUD(0.005, 0.75, 505), 0.0010)), .mask = MAYBE(BY(STEPS(at, 0.90 - 0.14 * k, 0.99 - 0.14 * k), 0.92)));
    }
    return v;
}
/// Old web: grey threads across each other that are gone here and there, dust in what is left.
static RLayers tattered(Mem *m, double a, uint32_t seed) {
    RLayers v = {0};
#define STRANDS_(x, y, z, s) NOISE(FBM, 0.0045, (s) + seed, LONG(x, y, z), p_.warp = 0.5, p_.rough = 0.6)
    RField all = MOST(MOST(STRANDS_(12., 12., 1., 521), STRANDS_(12., 1., 9., 522)), STRANDS_(1., 12., 9., 523)), dust = CLOUD(0.05, 0.7, 524 + seed), hole = CLOUD(0.11, 0.62, 525 + seed);
    PUT(.color = RAMP(dust, C("#8a8374"), C("#b3ac9b"), C("#d8d3c6")), .rough = MAYBE(NUM(0.95)), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(all, 0.0004)),
        .alpha = MAYBE(STEPS(PLUS(PLUS(all, BY(hole, 0.5)), BY(dust, 0.05 + 0.12 * a)), 1.01, 1.04)));
    return v;
}
/// Printed paper in lengths of half a metre: medallions, each row between those of the last, a stripe between them. Its joins go dark, water
/// stains it, it wears through and comes off.
static RLayers papered(Mem *m, const RoomLooks *l, double a) {
    static const char *const OF[][2] = {{"medieval", "#6d2f2a"}, {"worn", "#7f8a72"}, {"modern", "#c3b9a4"}, {"scifi", "#8f9aa0"}};
    D3 c = C("#7f8a72"); uint32_t seed = l->seed; RLayers v = {0};
    for (size_t i = 0; i < 4; i++) if (IS(l->style, OF[i][0])) c = C(OF[i][1]);
    if (l->color.is) c = l->color.v;
    RField x = AXIS(0), z = AXIS(2), nap = CLOUD(0.003, 0.6, 541);
#define PEAK_(f, by, off) WAVES(PLUS(f, NUM(off)), by)
#define FLOWER_(ox, oz) TIMES(PEAK_(x, 0.265, ox), PEAK_(z, 0.38, oz))
    RField one = MOST(FLOWER_(0., 0.), FLOWER_(0.1325, 0.19)), petal = MOST(TIMES(PEAK_(x, 0.0884, 0.), PEAK_(z, 0.095, 0.)), TIMES(PEAK_(x, 0.0884, 0.0442), PEAK_(z, 0.095, 0.0475)));
    RField shape = PLUS(one, OFF(petal, 0.45));
    PUT(.color = ONE(c), .rough = MAYBE(PLUS(BY(nap, 0.12), NUM(0.74))), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(nap, 0.00006)));
    PUT(.color = ONE(DIM(c, 0.80)), .mask = MAYBE(BY(STEPS(PEAK_(x, 0.1325, 0.06625), 0.93, 0.95), 0.8)));
    PUT(.color = ONE(LIT(c, 1.32)), .rough = MAYBE(NUM(0.52)), .height = MAYBE(NUM(0.00008)), .mask = MAYBE(BY(STEPS(shape, 0.56, 0.575), 0.9)));
    PUT(.color = ONE(DIM(c, 0.62)), .rough = MAYBE(NUM(0.6)), .mask = MAYBE(BY(CURVE(shape, P(0.70, 0.), P(0.715, 1.), P(0.80, 1.), P(0.815, 0.)), 0.85)));
    // Joins, and the brown that time gives it.
    PUT(.color = ONE(d3(0.62, 0.55, 0.45)), .mask = MAYBE(BY(STEPS(PEAK_(x, 0.53, 0.), 0.9994, 0.9999), 0.25 + 0.6 * a)), .multiply = true);
    if (a > 0.05) PUT(.color = RAMP(CLOUD(0.7, 0.6, 542 + seed), D(1., 0.97, 0.9), D(0.86, 0.76, 0.58)), .mask = MAYBE(NUM(least(0.2 + a, 1.))), .multiply = true);
    if (a > 0.25) {
        RField run = TIMES(STEPS(NOISE(FBM, 0.13, 543 + seed, LONG(1., 1., 8.), p_.rough = 0.6), 0.46, 0.70), STEPS(CLOUD(0.9, 0.5, 544 + seed), 0.42, 0.62)), ring = CLOUD(0.55, 0.55, 545 + seed);
        PUT(.color = ONE(d3(0.58, 0.44, 0.27)), .mask = MAYBE(BY(run, 0.75 * a)), .multiply = true);
        PUT(.color = ONE(d3(0.52, 0.39, 0.24)), .mask = MAYBE(BY(CURVE(ring, P(0.60, 0.), P(0.625, 1.), P(0.64, 0.25), P(0.9, 0.35)), 0.8 * a)), .multiply = true);
    }
    if (a > 0.35) {
        // Worn through and torn off: first the white of the paper, then the wall.
        RField torn = PLUS(PLUS(CLOUD(0.34, 0.60, 546 + seed), BY(CLOUD(0.035, 0.7, 547), 0.16)), BY(STEPS(PEAK_(x, 0.53, 0.), 0.97, 1.), 0.07)); const double cut = 0.90 - 0.17 * (a - 0.35);
        PUT(.color = ONE(C("#b9ab8c")), .rough = MAYBE(NUM(0.9)), .mask = MAYBE(STEPS(torn, cut - 0.016, cut - 0.013)));
        PUT(.color = RAMP(CLOUD(0.06, 0.7, 548), C("#7c7362"), C("#968c78"), C("#a79d88")), .rough = MAYBE(NUM(0.95)), .height = MAYBE(PLUS(BY(CLOUD(0.012, 0.7, 549), 0.0008), NUM(-0.0010))), .mask = MAYBE(STEPS(torn, cut, cut + 0.003)));
    }
    if (a > 0.6) {
        RField damp_ = PLUS(BY(STEPS(z, 0.9, 0.), 0.16), BY(STEPS(z, 2.2, 3.), 0.12)), at = PLUS(PLUS(CLOUD(0.20, 0.72, 551 + seed), BY(CLOUD(0.014, 0.75, 552), 0.30)), damp_);
        PUT(.color = RAMP(CLOUD(0.010, 0.75, 553), C("#12150f"), C("#262d1d"), C("#4b553a")), .rough = MAYBE(NUM(0.95)), .mask = MAYBE(BY(STEPS(at, 0.93 - 0.14 * (a - 0.6), 1.04 - 0.14 * (a - 0.6)), 0.85)));
    }
    return v;
}
/// What the food turned to: grey fur with green in it and black where it is wet.
static RLayers rotten(Mem *m, uint32_t seed) {
    RLayers v = {0}; RField fur = CLOUD(0.0035, 0.8, 511), at = CLOUD(0.030, 0.65, 512 + seed);
    PUT(.color = RAMP(at, C("#16120c"), C("#3a3220"), C("#4e5c3a"), C("#8f9a86"), C("#c2c4b4")), .rough = MAYBE(PLUS(BY(STEPS(at, 0.35, 0.5), 0.6), NUM(0.35))), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(fur, 0.0012), BY(at, 0.004))));
    return v;
}
/// None: no list at all, for what nothing paints.
static bool coats_of(Mem *m, Text n, const RoomLooks *l, RLayers *out) {
    Text st = l->style; double a = within(l->age, 0., 1.); bool old = IS(st, "medieval"), modern = IS(st, "modern"), worn = IS(st, "worn"), scifi = IS(st, "scifi");
#define NAMED(word, ...) if (IS(n, word)) { *out = __VA_ARGS__; return true; }
    if (IS(n, "Wood")) {
        *out = old ? sawn(m, READY("wood", AGED(0.45, 0.40, 0.25), KIND("oak") TINT("#5b4028") ROUGH(0.60)), 0.8 + a * 0.4, l)
            : modern ? sawn(m, READY("wood", AGED(0.06, 0.03, 0.), KIND("walnut") TINT("#6a4a34") ROUGH(0.42)), 0.85, l)
            : worn ? sawn(m, READY("wood", AGED(0., 0.10, 0.), KIND("mahogany") TINT("#5a3826") ROUGH(0.50) k.wear = 0.14 + 0.16 * a; k.age = 0.05;), 1., l)
            : sawn(m, READY("wood", AGED(0.1, 0.1, 0.), KIND("ash") TINT("#8a7156")), 0.4, l);
        return true;
    }
    NAMED("Trim", sawn(m, READY("wood", AGED(0.3, 0.3, 0.2), KIND(modern ? "ash" : "pine") COLOR(C(old ? "#8a6238" : "#a88557"))), 0.8, l))
    NAMED("Painted", flaked(m, brushed_on(m, l->color.is ? l->color.v : C("#748a80"), a, l->seed), a, l->seed))
    if (IS(n, "Lacquer")) {
        const char *usual = scifi ? "#b0521f" : "#2f3d37";
        *out = a < 0.3 ? sprayed(m, l, l->color.is ? l->color.v : C(usual), a) : READY("paint", AGED(0., 0.03, 0.), TINT(usual) UNDER("wood") ROUGH(0.38) k.wear = most(0.45 * a - 0.10, 0.); k.age = most(0.5 * a - 0.10, 0.););
        return true;
    }
    NAMED("Panel", READY("paint", AGED(0.12, 0.08, 0.02), TINT("#b9bdc0") UNDER("steel") ROUGH(0.40)))
    NAMED("Tin", READY("paint", AGED(0.55, 0.45, 0.45), TINT("#5c6f62") UNDER("steel") ROUGH(0.46) RUST(0.35)))
    NAMED("Enamel", READY("paint", AGED(0.30, 0., 0.10), COLOR(C("#d8d2c2")) UNDER("iron") ROUGH(0.22) RUST(0.35)))
    NAMED("Silk", READY("cloth", AGED(0., 0., 0.), COLOR(C(a > 0.5 ? "#a39d90" : "#d6d6d2")) ROUGH(0.55)))
    NAMED("Spider", READY("leather", AGED(0., 0., 0.), COLOR(C("#1a1310")) ROUGH(0.42) k.scale = 0.1;))
    NAMED("Cobweb", tattered(m, a, l->seed))
    NAMED("Wallpaper", papered(m, l, a))
    NAMED("Bare", READY("plaster", AGED(0.3, 0.5, 0.4), COLOR(C("#a0957f")) ROUGH(0.95)))
    NAMED("Paperback", READY("cloth", AGED(0.05, 0.4, 0.35), COLOR(C("#b5a582")) ROUGH(0.92) k.scale = 0.3;))
    NAMED("Liner", lining(m, l, a))
    NAMED("Rot", rotten(m, l->seed))
    NAMED("Dark", READY("plastic", AGED(0.22, 0.20, 0.05), COLOR(C("#1b1d20")) ROUGH(0.48)))
    NAMED("Gloss", READY("plastic", AGED(0., 0.05, 0.), COLOR(C("#0d0e10")) ROUGH(0.07)))
    NAMED("Rubber", READY("rubber", AGED(0.3, 0.3, 0.1),))
    NAMED("Iron", READY("iron", AGED(0.45, 0.45, 0.3), COLOR(C(old ? "#3a3633" : "#45423f")) RUST(worn ? 0.42 : 0.10)))
    NAMED("Steel", modern || scifi ? brushed(m, C("#a9abad"), 0.30) : READY("steel", AGED(0.15, 0.15, 0.05), ROUGH(worn ? 0.42 : 0.30) RUST(worn ? 0.25 : 0.)))
    NAMED("Brass", READY("brass", AGED(0.3, modern ? 0.05 : 0.4, modern ? 0. : 0.4), RUST(modern ? 0. : 0.18) ROUGH(modern ? 0.26 : 0.36)))
    NAMED("Pewter", READY("steel", AGED(0.4, 0.4, 0.4), COLOR(C("#8e8f8c")) ROUGH(0.40)))
    NAMED("Cloth", READY("cloth", AGED(0.12, old || worn ? 0.3 : 0.03, worn ? 0.5 : 0.05), WEFT(old ? "#5e1d19" : modern ? "#a39a88" : worn ? "#6b6a4e" : "#2c3138") WOVEN(old ? "plain" : modern ? "knit" : "twill")))
    NAMED("Drape", READY("cloth", AGED(0.02, worn ? 0.45 : 0.02, worn ? 0.4 : 0.), WEFT(old ? "#5a2a20" : modern ? "#c9bda6" : worn ? "#7d7355" : "#5a646e") k.scale = 1.3;))
    NAMED("Accent", READY("cloth", AGED(0.05, 0.03, 0.), COLOR(C("#a4552c")) WOVEN("twill")))
    NAMED("Leather", READY("leather", AGED(worn ? 0.75 : 0.25, worn ? 0.55 : 0.15, worn ? 0.65 : 0.1), WEFT(old ? "#5a2718" : modern ? "#8a4f2a" : worn ? "#5b3320" : "#2a2422") ROUGH(modern ? 0.46 : 0.50)))
    NAMED("Linen", READY("cloth", AGED(0.05, worn ? 0.4 : 0.05, worn ? 0.4 : 0.05), COLOR(C(modern || scifi ? "#d5d0c6" : "#b9ab8e"))))
    NAMED("Sacking", READY("cloth", AGED(0.3, 0.45, 0.4), COLOR(C("#8a7248")) k.scale = 2.2;))
    if (IS(n, "Ticking")) {
        // Its stripes run to the head.
#define STRIPE_(off, lo) STEPS(WAVES(PLUS(AXIS(0), NUM(off)), 0.060), lo, (lo) + 0.02)
        *out = with(m, READY("cloth", AGED(0.1, 0.35, 0.4), COLOR(C("#b7ab93"))), (RLayer){.color = ONE(C("#46505f")), .mask = MAYBE(BY(ALL_MOST(STRIPE_(0., 0.90), STRIPE_(0.013, 0.988), STRIPE_(-0.013, 0.988)), 0.82))});
        return true;
    }
    NAMED("Blanket", blanket(m, l))
    NAMED("Shade", READY("cloth", AGED(0.05, worn ? 0.5 : 0.03, worn ? 0.6 : 0.), WEFT(worn ? "#a8916a" : "#cbbfa6")))
    NAMED("Foam", READY("rubber", AGED(0.5, 0.6, 0.6), COLOR(C("#a5864c")) ROUGH(0.95)))
    NAMED("Stone", READY(scifi ? "slate" : "marble", AGED(0.05, 0.03, 0.), COLOR(C("#cfcac0")) ROUGH(0.22)))
    if (IS(n, "Rock")) { *out = toned(m, READY("limestone", AGED(0.45, 0.5, 0.4), TINT("#7d7260") k.moss = FLOAT_OF(0.);)); if (IS(l->kind, "wall")) *out = damp(m, *out, a, l->seed); return true; }
    NAMED("Mortar", READY("plaster", AGED(0.3, 0.7, 0.5), COLOR(C("#6f6554"))))
    NAMED("Plaster", plaster(m, l, a))
    NAMED("Flag", toned(m, READY("slate", AGED(0.5, 0.55, 0.4), COLOR(C("#6a6358")) ROUGH(0.62) k.moss = FLOAT_OF(0.);)))
    NAMED("Brick", toned(m, READY("clay", AGED(0.35, 0.45, 0.4), COLOR(C("#7d4632")) ROUGH(0.88))))
    NAMED("Lead", READY("steel", AGED(0.2, 0.5, 0.5), COLOR(C("#4c4e50")) ROUGH(0.55)))
    if (IS(n, "Floor")) {
        *out = modern ? sawn(m, READY("wood", AGED(0.05, 0.04, 0.), KIND("oak") TINT("#a98a66") ROUGH(0.42)), 0.45, l)
            : worn ? sawn(m, READY("wood", AGED(0., 0.40, 0.), KIND("pine") TINT("#6a4a2f") ROUGH(0.55) k.wear = 0.12 + 0.16 * a; k.age = 0.06;), 1.1, l)
            : sawn(m, READY("wood", AGED(0.35, 0.40, 0.30), KIND("oak") TINT("#5f452f") ROUGH(0.62)), 1.0, l);
        return true;
    }
    NAMED("Concrete", READY("concrete", AGED(0.3, 0.5, 0.3), ROUGH(0.6)))
    NAMED("Panelfloor", READY("paint", AGED(0.45, 0.30, 0.05), COLOR(C("#4a4f54")) UNDER("steel") ROUGH(0.46)))
    NAMED("Skirt", READY("paint", AGED(worn ? 0.5 : 0.03, worn ? 0.5 : 0.04, worn ? 0.5 : 0.), COLOR(C(worn ? "#8d8a78" : "#dcdad4")) UNDER("wood") ROUGH(0.36)))
    NAMED("Tile", glazed(m, l, a, true))
    NAMED("Trimtile", glazed(m, l, a, false))
    NAMED("Ceil", toned(m, READY("plaster", AGED(0.1, 0.35, 0.3), COLOR(C("#c9c5b8")) ROUGH(0.95))))
    NAMED("Soot", READY("limestone", AGED(0.2, 0.7, 0.4), COLOR(C("#2b2622")) k.moss = FLOAT_OF(0.);))
    NAMED("Clay", READY("clay", AGED(0.3, 0.3, 0.3), COLOR(C(l->seed % 3 == 0 ? "#8a5638" : l->seed % 3 == 1 ? "#6f7568" : "#a08a68"))))
    NAMED("Ceramic", READY("ceramic", AGED(0.05, 0.05, 0.), TINT("#38564e") ROUGH(0.18)))
    NAMED("Paper", READY("cloth", AGED(0.05, 0.2, 0.3), COLOR(C("#c3b290")) ROUGH(0.92) k.scale = 0.4;))
    NAMED("Charred", with(m, READY("wood", AGED(0.3, 0.4, 0.6), KIND("oak") COLOR(C("#1d1613")) ROUGH(0.9)), (RLayer){.color = ONE(C("#6e6862")), .rough = MAYBE(NUM(0.97)), .mask = MAYBE(BY(TIMES(STEPS(CLOUD(0.03, 0.7, 4), 0.55, 0.75), STEPS(FACING(0., 0., 1.), -0.2, 0.8)), 0.8))}))
    NAMED("Ash", READY("earth", AGED(0., 0.1, 0.), COLOR(C("#77716a"))))
    NAMED("Broth", READY("ceramic", AGED(0., 0., 0.), COLOR(C("#5a3a1a")) ROUGH(0.12)))
    NAMED("Wick", READY("cloth", AGED(0., 0., 0.), COLOR(C("#120e0c"))))
    NAMED("Fringe", READY("rope", AGED(0., worn ? 0.5 : 0.2, 0.2), COLOR(C("#b7a685")) k.scale = 0.5;))
    NAMED("Screen", IS(l->kind, "dining") || IS(l->kind, "round") || IS(l->kind, "coffee") ? map(m, l) : screen(m, l))
    NAMED("Crust", with(m, READY("clay", AGED(0.6, 0.2, 0.4), COLOR(C("#9a6230")) ROUGH(0.8)), (RLayer){.color = ONE(C("#d2a566")), .mask = MAYBE(BY(STEPS(CLOUD(0.05, 0.6, 4), 0.5, 0.75), 0.7))}))
    NAMED("Print", READY("cloth", AGED(0., 0.1, 0.1), COLOR(C("#cfc6b0")) ROUGH(0.9) k.scale = 0.3;))
    if (IS(n, "Leaf")) {
        RLayers v = {0};
        PUT(.color = RAMP(NOISE(FBM, 0.05, 3, LONG(0.25, 1., 1.), p_.warp = 0.5, p_.rough = 0.6), C("#1f3d22"), C("#2f5a30"), C("#6d8a55")), .rough = MAYBE(NUM(0.38)), .metal = MAYBE(NUM(0.)), .height = MAYBE(NUM(0.)));
        PUT(.color = ONE(C("#b3b56a")), .mask = MAYBE(BY(STEPS(EDGE(0.006), 0.35, 0.75), 0.8)));
        *out = v;
        return true;
    }
    NAMED("Fire", fire(m))
    NAMED("Crystal", crystal(m, l))
    NAMED("Ember", ember(m))
    NAMED("Soil", READY("earth", AGED(0., 0.3, 0.), COLOR(C("#3a2c20"))))
    NAMED("Brassleaf", READY("gold", AGED(0.5, 0.6, 0.5), COLOR(C("#a8843f")) ROUGH(0.42)))
    NAMED("Beige", READY("plastic", AGED(0.3, 0.4, 0.4), COLOR(C("#b3a88c")) ROUGH(0.5)))
    NAMED("Keys", READY("plastic", AGED(0.3, 0.3, 0.1), COLOR(C(worn ? "#8f8874" : "#33363a")) ROUGH(0.5)))
    NAMED("Canvas", canvas(m, l))
    NAMED("Books", books(m, l))
    NAMED("Banner", banner(m, l))
    NAMED("Rug", room_rug(m, l))
    NAMED("Hide", room_hide(m, l))
    return false;
}
bool room_coats(Mem *m, Text name, const RoomLooks *l, RLayers *out) {
    RLayers v = {0};
    if (!coats_of(m, name, l, &v)) return false;
    for (size_t i = 0; i < v.n; i++) PUSH(m, *out, v.p[i]);
    return true;
}

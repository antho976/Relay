// What world.terrain(roads=[..]) is told, and world.roads(land): the model of it.
#include "road/road.h"
#undef COUNT
#include "call/road.h"

static const char *const STYLES[] = {"old", "grid", "village"}, *const SQUARES[] = {"old", "straight", "round"};
/// As road_kinds has them, and a town, which is many of them.
static const char *const *kinds(Star *s, size_t *n) {
    const char **all = star_room(s, (ROAD_KINDS + 1) * sizeof *all);
    for (int i = 0; i < ROAD_KINDS; i++) all[i] = road_kinds[i].name;
    all[ROAD_KINDS] = "town";
    *n = ROAD_KINDS + 1;
    return all;
}
static bool in(Text t, const char *const *all, size_t n) { for (size_t i = 0; i < n; i++) if (recipe_is(t, all[i])) return true; return false; }
static Text word(Star *s, Val v, const char *what, const char *key, const char *const *all, size_t n) {
    if (is_text(v) && in(said(v), all, n)) return said(v);
    star_fail(s, "%s \"%s\" is one of %t, not %v", what, key, call_listed(s, all, n), v);
    return (Text){0};
}
static bool pair_of(Star *s, Val v) { const Val *p; size_t n = 0; if (BAD) return false; if (star_a_list(s, v, "", &p, &n)) return n == 2 && numeric(p[0]) && numeric(p[1]); star_forgive(s); return false; }
static D2s places(Star *s, Val v, const char *what) {
    D2s o = {0}; const Val *p; size_t n = 0;
    if (pair_of(s, v)) ADD(o, vec2(s, v, what));
    else if (star_a_list(s, v, what, &p, &n)) for (size_t i = 0; i < n && !BAD; i++) ADD(o, vec2(s, p[i], what));
    for (size_t i = 0; i < o.n && !BAD; i++) if (!isfinite(o.p[i].c[0]) || !isfinite(o.p[i].c[1])) star_fail(s, "%s: places on the map, in metres", what);
    return o;
}
static double number(Star *s, Val v, const char *what, const char *key, double lo, double hi) {
    const double x = num(s, v, call_say(s, "%s \"%s\"", what, key));
    if (!BAD && !among(x, lo, hi)) star_fail(s, "%s \"%s\" is metres, %g to %g, not %g", what, key, lo, hi, x);
    return x;
}
static RRoad one_road(Star *s, Val v, const char *what, double step, bool water) {
    static const char *const KEYS[] = {"at", "kind", "width", "size", "walk", "bridge", "find", "plots", "high", "turn", "style", "seed"};
    size_t many, n = 0; const char *const *all = kinds(s, &many); const Val *p; RRoad o = {.kind = recipe_words("gravel")}; Val given_[12] = {{0}}; bool is[12] = {0};
    if (v.kind != V_DICT) { given_[0] = v; is[0] = true; }
    else if (star_items(s, v, &p, &n)) for (size_t i = 0; i < n && !BAD; i++) {
        const Text k = said(p[i]); size_t j = 0;
        while (j < COUNT(KEYS) && !recipe_is(k, KEYS[j])) j++;
        if (j == COUNT(KEYS)) { star_fail(s, "%s has no %q; it takes %t", what, k, call_listed(s, KEYS, COUNT(KEYS))); return o; }
        SPOT(given_, j) = star_get(s, v, p[i]); SPOT(is, j) = true;
    }
    if (BAD) return o;
    if (!is[0]) { star_fail(s, "%s is a list, each of it {\"at\": [(x, y), (x, y), ..], \"kind\": \"asphalt\"}, or {\"at\": (x, y), \"kind\": \"town\", \"size\": 120}", what); return o; }
    if (is[1]) o.kind = word(s, given_[1], what, "kind", all, many);
    if (BAD) return o;                                              // places() asks of each what it is, and forgives what went wrong
    o.at = places(s, given_[0], what);
    if (BAD) return o;
    const bool town = recipe_is(o.kind, "town"), square_ = recipe_is(o.kind, "square"), place_ = town || square_; const uint32_t at = town ? ROAD_STREET : road_kind(o.kind); const RoadKind *k = &SPOT(road_kinds, at); const bool line = !town && road_line(at);
    if (place_ && o.at.n != 1) { star_fail(s, "%s: a %t is at one place, \"at\": (x, y)", what, o.kind); return o; }
    if (!place_ && o.at.n < 2) { star_fail(s, "%s: a %t goes through two places or more, \"at\": [(x, y), (x, y)]", what, o.kind); return o; }
    static const struct { size_t key; const char *of; } ONLY[] = {{3, "a square or a town"}, {9, "a square or a town"}, {10, "a square or a town"}, {4, "a road"}, {5, "a road"}, {6, "a road"}, {8, "a wall, a fence or a bank"}};
    for (size_t i = 0; i < COUNT(ONLY) && !BAD; i++) if (is[ONLY[i].key] && !(i < 3 ? place_ : i < 6 ? !place_ && !line : line)) star_fail(s, "%s \"%s\" is of %s, not of a %t", what, KEYS[ONLY[i].key], ONLY[i].of, o.kind);
    if (is[2] && place_) star_fail(s, "%s: how large a %t is, is its \"size\"", what, o.kind);
    if (BAD) return o;
    o.width = is[2] ? number(s, given_[2], what, "width", line ? 0.05 : 0.6, line ? 6. : 60.) : line ? k->width : most(k->width, step * 2.);
    if (place_) {
        o.width = town ? 130. : k->width;
        if (is[3]) { D2 z = d2(0., 0.); if (numeric(given_[3])) z.c[0] = num(s, given_[3], what); else z = vec2(s, given_[3], call_say(s, "%s \"size\"", what)); o.width = z.c[0]; o.long_ = town ? 0. : z.c[1]; if (!BAD && (!among(o.width, town ? 50. : 5., town ? 900. : 200.) || !among(o.long_, 0., 200.))) star_fail(s, "%s \"size\" of a %t is metres across, %g to %g", what, o.kind, town ? 50. : 5., town ? 900. : 200.); }
        o.style = is[10] ? word(s, given_[10], what, "style", town ? STYLES : SQUARES, 3) : recipe_words(town ? "old" : "straight");
        o.turn = is[9] ? num(s, given_[9], what) : 0.;
        if (!isfinite(o.turn)) star_fail(s, "%s \"turn\" is degrees", what);
    }
    const bool street = town || at == ROAD_STREET || at == ROAD_COBBLE;
    o.walk = is[4] ? number(s, given_[4], what, "walk", 0., 12.) : street || k->walk > 0. ? k->walk : 0.;
    if (is[4] && !(at <= ROAD_LANE)) star_fail(s, "%s: a %t has no pavement beside it (\"walk\")", what, o.kind);
    o.plots = is[7] ? number(s, given_[7], what, "plots", 0., 60.) : town ? 14. : 0.;
    if (is[7] && line) star_fail(s, "%s: nobody builds along a %t (\"plots\")", what, o.kind);
    o.high = is[8] ? number(s, given_[8], what, "high", 0.2, 8.) : k->high;
    // Land with no water needs no bridge unless one is said: then it crosses what is too deep to fill.
    o.bridge = is[5] ? word(s, given_[5], what, "bridge", road_bridges, ROAD_BRIDGES) : recipe_words(water ? road_bridges[k->bridge] : "none");
    if (is[6]) { if (given_[6].kind != V_BOOL) star_fail(s, "%s \"find\" is True or False", what); else o.find = star_true(given_[6]); }
    if (is[11]) { const double x = num(s, given_[11], what); if (!BAD && !(x >= 0. && x <= 4294967295. && x == trunc(x))) star_fail(s, "%s \"seed\" is a whole number", what); o.seed = BAD ? 0 : (uint64_t)x; }
    return o;
}
RRoads call_roads(Bound *b, double step, bool water) {
    Star *s = b->s; const char *what = call_what(b, "roads"); Val v = got(b, "roads"); RRoads o = {0}; const Val *p; size_t n = 0;
    if (!given(v) || BAD) return o;
    if (v.kind == V_DICT) { ADD(o, one_road(s, v, what, step, water)); return o; }
    if (!star_a_list(s, v, what, &p, &n)) return o;
    // One alone need not be in a list.
    if (n && pair_of(s, p[0])) { ADD(o, one_road(s, v, what, step, water)); return o; }
    if (n > 400) { star_fail(s, "%s: at most 400, not %i", what, (int64_t)n); return o; }
    for (size_t i = 0; i < n && !BAD; i++) ADD(o, one_road(s, p[i], what, step, water));
    return o;
}

// ---- its model
/// Which of its materials there may be: what lies on it, and what its bridges are of.
static void uses(const RRoads *all, bool to[R_MATS]) {
    static const uint32_t OF[ROAD_KINDS] = {
        [ROAD_ASPHALT] = 1u << R_ASPHALT | 1u << R_PAINT | 1u << R_GRAVEL, [ROAD_STREET] = 1u << R_ASPHALT | 1u << R_PAINT | 1u << R_KERB | 1u << R_SLABS, [ROAD_COBBLE] = 1u << R_SETTS | 1u << R_KERB | 1u << R_SLABS, [ROAD_LANE] = 1u << R_SETTS,
        [ROAD_GRAVEL] = 1u << R_GRAVEL, [ROAD_TRACK] = 1u << R_EARTH, [ROAD_PATH] = 1u << R_EARTH, [ROAD_RAIL] = 1u << R_BALLAST | 1u << R_SLEEPER | 1u << R_STEEL, [ROAD_WALL] = 1u << R_STONE, [ROAD_FENCE] = 1u << R_WOOD, [ROAD_BANK] = 1u << R_STONE | 1u << R_MASONRY, [ROAD_SQUARE] = 1u << R_SETTS | 1u << R_KERB | 1u << R_SLABS};
    static const uint32_t OVER[ROAD_BRIDGES] = {0, 1u << R_STONE | 1u << R_MASONRY, 1u << R_WOOD, 1u << R_CONCRETE | 1u << R_IRON, 1u << R_CONCRETE | 1u << R_IRON};
    uint32_t is = 0;
    for (size_t i = 0; i < all->n; i++) {
        const RRoad *r = &all->p[i]; const uint32_t k = road_kind(r->kind);
        if (k < ROAD_KINDS) is |= SPOT(OF, k);
        else is |= OF[ROAD_COBBLE] | (recipe_is(r->style, "grid") ? OF[ROAD_STREET] : 0) | (recipe_is(r->style, "village") ? OF[ROAD_STREET] | OF[ROAD_GRAVEL] : 0);
        for (size_t b = 0; b < ROAD_BRIDGES; b++) if (recipe_is(r->bridge, road_bridges[b])) is |= OVER[b];
    }
    for (uint32_t i = 0; i < R_MATS; i++) to[i] = is >> i & 1;
}
Val call_roadwork(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "world.roads", 1, "land", "seed");
    const RShape on = call_shape(s, got(&b, "land"), call_what(&b, "land")); CallKit k = {0}; bool is[R_MATS];
    if (BAD) return WRONG_;
    const RGrown *g = recipe_grown(&on);
    if (!g || g->what.is != GROWN_KIND_LAND) STOP("%s is what world.terrain(roads=[..]) gave, before it is in an asset", call_what(&b, "land"));
    if (!g->what.land.marks.roads.n) STOP("world.roads(): that land has none; world.terrain(roads=[{\"at\": [(x, y), (x, y)], \"kind\": \"asphalt\"}]) lays some");
    const RRoadwork w = {.of = g->what.land, .seed = call_seeded(&b)};
    if (BAD) return WRONG_;
    uses(&w.of.marks.roads, is);
    const RGrownKind what = {.is = GROWN_KIND_ROAD, .road = NEW(RRoadwork, w)};
    for (uint8_t i = 0; i < R_MATS; i++) if (is[i]) ADD(k.parts, (CallPart){recipe_words(recipe_road_parts[i]), solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_GROWN, .grown = {.what = what, .part = i}})})});
    return call_kit(s, k);
}

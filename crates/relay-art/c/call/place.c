// `world.place()`: a whole place from parts, as it is said. src/star_place.rs. What it comes to is worked out by c/place.
#include <math.h>
#include "call/in.h"

double call_eye_ahead(const RPlaceEye *e) { return atan2(e->look.c[0] - e->at.c[0], e->look.c[1] - e->at.c[1]) * (180. / 3.14159265358979323846264338327950288); }
D2 call_eye_across(const RPlaceEye *e, double x, double far) {
    double dx = e->look.c[0] - e->at.c[0], dy = e->look.c[1] - e->at.c[1], l = most(hypot(dx, dy), 1e-9), fx = dx / l, fy = dy / l;
    double s = (x * 2. - 1.) * (18. / e->lens), k = far / hypot(1., s);
    return (D2){{e->at.c[0] + (fx + fy * s) * k, e->at.c[1] + (fy + -fx * s) * k}};
}

static RPlace *there(Star *s) { RPlace *p = store(s)->recipe.place; if (!p) give_up("a call of a place where there is none"); return p; }
static double ranged(Bound *b, double v, double from, double to, const char *name, const char *what) {
    if (!star_failed(b->s) && !among(v, from, to)) star_fail(b->s, "%s is %s, %g to %g, not %g", call_what(b, name), what, from, to, v);
    return v;
}
static double read_(Bound *b, const char *name, double usual, double from, double to, const char *what) { return ranged(b, real(b, name, usual), from, to, name, what); }
static RRealOpt above(Bound *b, const char *name, const char *what) {
    if (!has(b, name)) return (RRealOpt){0};
    return (RRealOpt){true, ranged(b, num(b->s, got(b, name), call_what(b, name)), 0., 1e5, name, what)};
}
static Text asset(Star *s, Val v, const char *what) { if (!given(v)) v = star_none(); return BAD ? (Text){0} : call_named(s, v, what); }
/// A number, or from and to.
static RD2Opt span(Bound *b, const char *name, const char *what) {
    Star *s = b->s;
    if (!has(b, name)) return (RD2Opt){0};
    Val v = got(b, name);
    D2 o = vec2(s, v, call_what(b, name));
    if (!BAD && (!isfinite(o.c[0]) || !isfinite(o.c[1]) || o.c[0] > o.c[1])) star_fail(s, "%s is %s, (from, to), not %v", call_what(b, name), what, v);
    return (RD2Opt){true, o};
}
RTexts call_assets(Bound *b, const char *name) {
    Star *s = b->s;
    RTexts o = {0};
    Val v = got(b, name);
    if (!given(v)) return o;
    if (v.kind != V_LIST && v.kind != V_TUPLE) { ADD(o, asset(s, v, call_what(b, name))); return o; }
    const Val *p; size_t n = 0;
    if (!star_a_list(s, v, call_what(b, name), &p, &n)) return o;
    for (size_t i = 0; i < n && !BAD; i++) ADD(o, asset(s, p[i], call_what(b, name)));
    return o;
}
static bool two(Star *s, Val v, Val out[2]) {
    const Val *p; size_t n = 0;
    if (v.kind != V_TUPLE || !star_items(s, v, &p, &n) || n != 2) return false;
    out[0] = p[0]; out[1] = p[1];
    return true;
}
/// What it is near to or kept off, each within so many metres: `"water"`, an asset, a list of them, or a dict with the metres.
RTextReals call_reaches(Bound *b, const char *name, double usual) {
    static const char METRES[] = "metres, by what they are from";
    Star *s = b->s;
    RTextReals o = {0};
    Val v = got(b, name), one[2];
    if (!given(v)) return o;
    if (two(s, v, one) && numeric(one[1])) {
        Text k = asset(s, one[0], call_what(b, name));
        double m = ranged(b, num(s, one[1], call_what(b, name)), 0., 1e4, name, METRES);
        ADD(o, (RTextReal){k, m});
        return o;
    }
    if (v.kind != V_DICT) {
        RTexts all = call_assets(b, name);
        for (size_t i = 0; i < all.n; i++) ADD(o, (RTextReal){all.p[i], usual});
        return o;
    }
    const Val *p; size_t n = 0;
    if (!star_items(s, v, &p, &n)) return o;
    for (size_t i = 0; i < n && !BAD; i++) {
        Text k = asset(s, p[i], call_what(b, name));
        double m = ranged(b, num(s, star_get(s, v, p[i]), call_what(b, name)), 0., 1e4, name, METRES);
        ADD(o, (RTextReal){k, m});
    }
    return o;
}
static bool one_of(const char *n, const char *const *all, size_t many) { for (size_t i = 0; i < many; i++) if (!strcmp(n, all[i])) return true; return false; }
static const RAssetRecipe *called(Star *s, Text n) { const RAssetRecipes *l = &store(s)->recipe.assets; for (size_t i = 0; i < l->n; i++) if (recipe_alike(l->p[i].name, n)) return &l->p[i]; return NULL; }
static Json object(Star *s, JsonOut *o) {
    Json j = {0}; JsonWrong w;
    json_close(o, '}');
    if (!json_read(store(s)->m, o->to.p, o->to.n, &j, &w)) star_fail(s, "%s", call_say(s, "%s", w.why));
    return j;
}

/// Stands something on the ground: `at` on the map, or `x` across the picture (0 left, 1 right) and `far` metres off.
CALL(place_put) {
    UNUSED_;
    static const char *const OWN[] = {"mesh", "at", "x", "far", "z", "on", "sink", "yaw", "rot", "lean", "kind", "same", "into"}, *const NEAR[] = {"sink", "lean", "yaw", "far", "scale"};
    // Anything else is for the game, as put() has it.
    Val own = star_dict(s); const Val *keys; size_t n = 0;
    if (!star_items(s, a[1], &keys, &n)) return WRONG_;
    JsonOut out = json_out(store(s)->m, false);
    bool any = false;
#define OWN_KEY(i) one_of(call_say(s, "%.*s", (int)said(keys[i]).n, said(keys[i]).p), OWN, COUNT(OWN))
    for (size_t i = 0; i < n; i++) {
        if (OWN_KEY(i)) { star_put(s, own, keys[i], star_get(s, a[1], keys[i])); continue; }
        any = true;
    }
    for (size_t i = 0; i < n; i++) if (!OWN_KEY(i)) {
        if (call_no_prop(s, "p.put()", "mesh, at, x, far, z, on, sink, yaw, rot, lean, kind, same, into", said(keys[i]))) return WRONG_;
        const char *near = star_nearest(s, said(keys[i]), NEAR, COUNT(NEAR));
        if (!near) continue;
        if (!strcmp(near, "scale") || recipe_is(said(keys[i]), "size")) STOP("p.put() has no `%t`: make the asset as large as it is to be, or strew it with scale=", said(keys[i]));
        STOP("p.put() has no option `%t`; did you mean `%s`?", said(keys[i]), near);
    }
    BOUND(b);
    if (!star_bind(s, &b, "p.put", OWN, COUNT(OWN), 1, a[0], own)) return WRONG_;
    RPlacePut p = {0};
    p.mesh = asset(s, got(&b, "mesh"), "p.put() `mesh`");
    if (BAD) return WRONG_;
    p.span = here(s);
    RPlace *to = there(s);
    bool at = has(&b, "at"), seen = has(&b, "x") || has(&b, "far");
    if (at && seen) STOP("p.put() takes at=(x, y) on the map, or x= and far= in the picture, not both");
    if (at) p.at = vec2(s, got(&b, "at"), "p.put() `at`, (x, y) on the map (its height is the ground's; z= says another),");
    if (seen) {
        if (!to->eye) STOP("p.put() x= and far= are by the picture, and the place has no eye: world.place(land, eye=(x, y), look=(x, y))");
        double x = read_(&b, "x", 0.5, -3., 4., "how far across the picture, 0 its left side and 1 its right");
        double far = read_(&b, "far", 20., 0.01, 1e5, "metres from the eye");
        p.at = call_eye_across(to->eye, x, far);
    }
    if (BAD) return WRONG_;
    static const char *const BESIDE[] = {"x", "far", "z", "on", "sink", "lean"}, *const NOT_IN[] = {"x", "far", "z", "on", "lean", "same"};
    bool same = has(&b, "same"), into = has(&b, "into"), with = false;
    Text other = same ? asset(s, got(&b, "same"), "p.put() `same`") : (Text){0};
    if (same) for (size_t i = 0; i < COUNT(BESIDE); i++) with |= has(&b, BESIDE[i]);
    if (with) STOP("p.put() same= is where another stands, turned as it is; besides it only at= (so many metres from there) and yaw=");
    size_t nth = 0;
    if (into) {
        Val v = got(&b, "into"), one[2];
        bool pair = two(s, v, one);
        Text rock = asset(s, pair ? one[0] : v, "p.put() `into`");
        if (pair) nth = place(ranged(&b, num(s, one[1], "p.put() `into`, (rock, which of its hollows)"), 0., 99., "into", "a rock, or (rock, which of its hollows),"));
        for (size_t i = 0; i < COUNT(NOT_IN); i++) with |= has(&b, NOT_IN[i]);
        if (with) STOP("p.put() into= is in the hollow of a rock, looking out of it; besides it only at= (so many metres from there), yaw= and sink=");
        if (!same) other = rock;
    }
    // Water and roads that are a land's lie where the land does.
    bool lands = false;
    if (!at && !seen && !has(&b, "z") && !same && !into) {
        const RAssetRecipe *r = called(s, p.mesh);
        if (r) for (size_t i = 0; i < r->parts.n; i++) { const RGrown *g = recipe_grown(&r->parts.p[i].shape); lands |= g && ((g->what.is == GROWN_KIND_WATER && g->what.water->is == GROWN_WATER_OF) || g->what.is == GROWN_KIND_ROAD); }
    }
    // Soft ground was pressed into one spot of its land, and lies there.
    const RAssetRecipe *soft = same || into ? NULL : called(s, p.mesh);
    for (size_t i = 0; soft && i < soft->parts.n && !BAD; i++) {
        const RGrown *g = recipe_grown(&soft->parts.p[i].shape);
        if (!g || g->what.is != GROWN_KIND_GROUND) continue;
        if (g->what.ground->on) { if (at || seen || has(&b, "z")) STOP("p.put(): %q was made for its spot, world.ground(on=, at=): leave out where", p.mesh); lands = true; p.at = g->what.ground->at; }
        else if (!has(&b, "z")) STOP("p.put(): the land would show through %q: make it for a spot of that, world.ground(.., on=land, at=(x, y)), and p.put it without at=", p.mesh);
    }
    for (int k = 0; k < 2; k++) if (!BAD && !(fabs(p.at.c[k]) <= 1e5)) STOP("p.put() `at` %t is no place", show(s, recipe_way_D2(), &p.at));
    static const char INTO[] = "metres into the ground";
    if (lands) p.high = (RPlaceHigh){.is = PLACE_HIGH_AT, .at = 0.};
    else if (same) p.high = (RPlaceHigh){.is = PLACE_HIGH_SAME, .same = other};
    else if (into) p.high = (RPlaceHigh){.is = PLACE_HIGH_INTO, .into = {.of = other, .nth = nth, .sink = read_(&b, "sink", 0., -1e4, 1e4, INTO)}};
    else if (has(&b, "z")) {
        if (has(&b, "sink") || has(&b, "on")) STOP("p.put() z= is an exact height; leave out sink= and on=");
        p.high = (RPlaceHigh){.is = PLACE_HIGH_AT, .at = ranged(&b, num(s, got(&b, "z"), "p.put() `z`"), -1e5, 1e5, "z", "a height in metres")};
    } else {
        double sink = read_(&b, "sink", 0., -1e4, 1e4, INTO);
        p.high = (RPlaceHigh){.is = PLACE_HIGH_ON, .on = {sink, call_assets(&b, "on")}};
    }
    if (BAD) return WRONG_;
    if (has(&b, "rot") && has(&b, "yaw")) STOP("p.put() takes rot= or yaw=, not both");
    if (has(&b, "rot")) p.rot = vec3(s, got(&b, "rot"), "p.put() `rot`"); else p.rot = d3(0., 0., real(&b, "yaw", 0.));
    for (int k = 0; k < 3; k++) if (!BAD && !isfinite(p.rot.c[k])) STOP("p.put() `rot` %t is no turn", show(s, recipe_way_D3(), &p.rot));
    if (BAD) return WRONG_;
    json_open(&out, '{');
    for (size_t i = 0; i < n; i++) if (!OWN_KEY(i)) {
        Json v = call_json(s, star_get(s, a[1], keys[i]));
        if (BAD) return star_fail_in(s, "p.put() `%t` cannot be written out: ", said(keys[i]));
        json_key_n(&out, said(keys[i]).p, said(keys[i]).n);
        json_put(&out, &v);
    }
    p.props = any ? object(s, &out) : (Json){.kind = JSON_OBJECT};
    p.lean = read_(&b, "lean", 0., 0., 1., "how much it leans as the ground does");
    p.kind = text(&b, "kind", "Static");
    if (BAD) return WRONG_;
    ADD(to->items, (RPlaceItem){.is = PLACE_ITEM_PUT, .put = p});
    return star_none();
}

/// It has rained: what lies under the sky is wet, and past the half water stands in joints, hollows and puddles.
CALL(place_rain) {
    UNUSED_;
    OPTIONS(b, "p.rain", 0, "much");
    double much = read_(&b, "much", 0.8, 0., 1., "how much, .4 wet and 1 puddles");
    if (BAD) return WRONG_;
    there(s)->rain = (RRealOpt){true, much};
    return star_none();
}

/// Side by side along a line on the map, their fronts to it: houses along a street (`wide` from front to front), lamps, a fence. No two
/// alike stand beside each other where there are several kinds.
CALL(place_row) {
    UNUSED_;
    OPTIONS(b, "p.row", 2, "things", "line", "wide", "gap", "every", "side", "sink", "kind", "seed", "bend");
    RPlaceRow r = {0};
    Val v = got(&b, "things"); const Val *p; size_t n = 0;
    if (v.kind == V_LIST) {
        if (!star_a_list(s, v, "p.row() `things`", &p, &n)) return WRONG_;
        for (size_t i = 0; i < n && !BAD; i++) ADD(r.things, asset(s, p[i], "p.row() `things`"));
    } else ADD(r.things, asset(s, v, "p.row() `things`, an asset or a list of them,"));
    if (BAD) return WRONG_;
    if (!r.things.n) STOP("p.row() `things` is empty");
    Val l = got(&b, "line");
    if (!star_a_list(s, given(l) ? l : star_none(), "p.row() `line`, places (x, y) on the map,", &p, &n)) return WRONG_;
    bool good = true;
    for (size_t i = 0; i < n; i++) {
        D2 q = vec2(s, p[i], "p.row() `line`: each place is (x, y);");
        if (BAD) return WRONG_;
        if (r.line.n && hypot(q.c[0] - r.line.p[r.line.n - 1].c[0], q.c[1] - r.line.p[r.line.n - 1].c[1]) < 1e-6) continue;
        good &= fabs(q.c[0]) <= 1e5 && fabs(q.c[1]) <= 1e5;
        ADD(r.line, q);
    }
    if (r.line.n < 2 || !good) STOP("p.row() `line` needs two places on the map or more, [(x, y), (x, y)]");
    Text side = text(&b, "side", "both");
    if (BAD) return WRONG_;
    if (recipe_is(side, "both")) r.sides = (RBool2){{true, true}};
    else if (recipe_is(side, "left")) r.sides = (RBool2){{true, false}};
    else if (recipe_is(side, "right")) r.sides = (RBool2){{false, true}};
    else STOP("p.row() `side` is \"both\", \"left\" or \"right\" of the way the line goes, not %q", side);
    r.wide = read_(&b, "wide", 0., 0., 1000., "metres from front to front over the line, 0 on it");
    if (BAD) return WRONG_;
    r.span = here(s);
    if (r.wide <= 0.) r.sides = (RBool2){{true, false}};
    if (has(&b, "every")) r.every = (RRealOpt){true, ranged(&b, num(s, got(&b, "every"), "p.row() `every`"), 0.05, 1e4, "every", "metres from one to the next")};
    r.gap = read_(&b, "gap", 0., -50., 1e4, "metres between two");
    r.sink = read_(&b, "sink", 0., -100., 100., "metres into the ground");
    r.seed = count(&b, "seed", 1, 0);
    r.kind = text(&b, "kind", "Static");
    if (has(&b, "bend")) r.bend = (RRealOpt){true, ranged(&b, num(s, got(&b, "bend"), "p.row() `bend`"), -80., 80., "bend", "degrees to the left")};
    if (BAD) return WRONG_;
    ADD(there(s)->items, (RPlaceItem){.is = PLACE_ITEM_ROW, .row = r});
    return star_none();
}

/// Along the streets of the land's own roads: houses that face them, lamps, trees and signs.
CALL(place_town) {
    UNUSED_;
    OPTIONS(b, "p.town", 1, "houses", "lamps", "trees", "signs", "every", "gap", "seed", "kind");
    RPlaceTown t = {.houses = call_assets(&b, "houses"), .lamps = call_assets(&b, "lamps"), .trees = call_assets(&b, "trees"), .signs = call_assets(&b, "signs")};
    t.every = read_(&b, "every", 24., 4., 1000., "metres from one lamp to the next"); t.gap = read_(&b, "gap", 0.15, -50., 200., "metres between two houses");
    t.seed = count(&b, "seed", 1, 0); t.kind = text(&b, "kind", "Static"); t.span = here(s);
    if (BAD) return WRONG_;
    ADD(there(s)->items, (RPlaceItem){.is = PLACE_ITEM_TOWN, .town = t});
    return star_none();
}

/// Mist that hangs at a place, `r` metres round: at the foot of a fall, in a hollow. Falls of water have their own.
CALL(place_mist) {
    UNUSED_;
    OPTIONS(b, "p.mist", 2, "at", "r", "much", "z");
    RMist m = {0};
    Val at = got(&b, "at");
    m.at = vec2(s, given(at) ? at : star_none(), "p.mist() `at`, (x, y) on the map,");
    m.r = read_(&b, "r", 10., 0.1, 1e4, "metres round");
    m.much = read_(&b, "much", 0.6, 0., 5., "how thick, .3 a breath, 1 a wall");
    if (has(&b, "z")) m.z = (RRealOpt){true, num(s, got(&b, "z"), "p.mist() `z`")};
    if (BAD) return WRONG_;
    ADD(there(s)->items, (RPlaceItem){.is = PLACE_ITEM_MIST, .mist = m});
    return star_none();
}

/// The sky over it, the light that gives and the air in between.
CALL(place_sky) {
    UNUSED_;
    OPTIONS(b, "p.sky", 0, "kind", "sun", "clouds", "size", "high", "seed", "wind", "warm", "power", "stars", "hazy", "air", "hold", "ranges");
    JsonOut o = json_out(store(s)->m, false);
    json_open(&o, '{');
    for (size_t i = 0; i < COUNT(b_names); i++) if (has(&b, b_names[i])) {
        Json v = call_json(s, got(&b, b_names[i]));
        if (BAD) return star_fail_in(s, "p.sky() `%s`: ", b_names[i]);
        json_key(&o, b_names[i]);
        json_put(&o, &v);
    }
    // Among mountains there are more of them where the land ends.
    RPlace *place = there(s);
    const RAssetRecipes *all = &store(s)->recipe.assets;
    bool ranges = false;
    for (size_t i = 0; i < all->n; i++) if (recipe_alike(all->p[i].name, place->land)) for (size_t k = 0; k < all->p[i].parts.n; k++) {
        const RGrown *g = recipe_grown(&all->p[i].parts.p[k].shape);
        ranges |= g && g->what.is == GROWN_KIND_LAND && g->what.land.high > 120. && (recipe_is(g->what.land.kind, "valley") || recipe_is(g->what.land.kind, "mountains") || recipe_is(g->what.land.kind, "canyon"));
    }
    if (ranges && !has(&b, "ranges")) { json_key(&o, "ranges"); json_real(&o, 1.); }
    if (place->eye) { json_key(&o, "ahead"); json_real(&o, call_eye_ahead(place->eye)); }
    Json v = object(s, &o);
    if (BAD) return WRONG_;
    if (!store(s)->help->sky) return call_later(s, "p.sky");
    if (!store(s)->help->sky(s, &v)) return star_fail_in(s, "p.sky(): ");
    place->sky = (RJsonOpt){true, v};
    return star_none();
}

/// Strews copies of something over the ground by rule.
CALL(place_strew) {
    UNUSED_;
    OPTIONS(b, "p.strew", 1, "things", "n", "per_m2", "slope", "height", "near", "off", "sight", "clump", "patch", "keep", "scale", "tilt", "sink", "far", "thin", "on", "tint", "tumble", "seed");
    RStrew t = {0};
    Val v = got(&b, "things");
    if (v.kind == V_DICT) {
        const Val *p; size_t n = 0;
        if (!star_items(s, v, &p, &n)) return WRONG_;
        for (size_t i = 0; i < n && !BAD; i++) {
            Text k = asset(s, p[i], "p.strew() `things`");
            double x = ranged(&b, num(s, star_get(s, v, p[i]), "a share"), 0., 1e6, "things", "shares by asset, each");
            ADD(t.things, (RTextReal){k, x});
        }
    } else {
        RTexts all = call_assets(&b, "things");
        for (size_t i = 0; i < all.n; i++) ADD(t.things, (RTextReal){all.p[i], 1.});
    }
    if (BAD) return WRONG_;
    double shares = -0.;
    for (size_t i = 0; i < t.things.n; i++) shares += t.things.p[i].b;
    if (shares <= 0.) STOP("p.strew() needs an asset, a list of them, or {asset: share}");
    bool many = has(&b, "n");
    double n = many ? num(s, got(&b, "n"), "p.strew() `n`") : 0.;
    if (BAD) return WRONG_;
    if (many == has(&b, "per_m2")) STOP("p.strew() takes n= how many in all, or per_m2= how many on a square metre: one of them");
    if (many && (n != trunc(n) || !among(n, 1., (double)CALL_PLACE_MOST))) STOP("p.strew() `n` is how many copies, 1 to %i million, not %g", (int64_t)(CALL_PLACE_MOST / 1000000), n);
    RD2Opt o;
    Val slope = got(&b, "slope");
    if (given(slope) && numeric(slope)) t.slope = (D2){{0., num(s, slope, call_what(&b, "slope"))}};
    else { o = span(&b, "slope", "degrees from level"); t.slope = o.is ? o.v : (D2){{0., 40.}}; }
    if (BAD) return WRONG_;
    if (t.slope.c[0] < 0. || t.slope.c[1] > 180.) STOP("p.strew() `slope` is degrees from level, 0 to 180 (90 a wall, past it an overhang), not %t", show(s, recipe_way_D2(), &t.slope));
    Val far = got(&b, "far"), scale = got(&b, "scale");
    if (given(far) && numeric(far)) t.far = (RD2Opt){true, {{0., num(s, far, call_what(&b, "far"))}}}; else t.far = span(&b, "far", "metres from the eye");
    if (BAD) return WRONG_;
    if (given(scale) && numeric(scale)) { double x = num(s, scale, call_what(&b, "scale")); t.scale = (D2){{x, x}}; }
    else { o = span(&b, "scale", "how large each is, times its own size"); t.scale = o.is ? o.v : (D2){{0.8, 1.2}}; }
    if (BAD) return WRONG_;
    if (t.scale.c[0] <= 0. || t.scale.c[1] > 1000.) STOP("p.strew() `scale` is times its own size, above 0, not %t", show(s, recipe_way_D2(), &t.scale));
    t.n = (RU32Opt){many, (uint32_t)n};
    t.per = above(&b, "per_m2", "how many on a square metre").v;
    t.on = call_assets(&b, "on");
    t.height = span(&b, "height", "metres");
    t.near = call_reaches(&b, "near", 3.);
    t.off = call_reaches(&b, "off", 1.);
    t.sight = call_assets(&b, "sight");
    t.clump = read_(&b, "clump", 0., 0., 1., "how much they stand in groups");
    t.patch = above(&b, "patch", "how wide a group is, in metres");
    if (!(t.patch.v > 0.)) t.patch = (RRealOpt){0};
    t.keep = above(&b, "keep", "metres between two");
    t.tilt = read_(&b, "tilt", 0., 0., 1., "how much each leans as the ground does");
    t.sink = read_(&b, "sink", 0., -1e3, 1e3, "metres into the ground");
    t.tumble = flag(&b, "tumble", false);
    t.tint = read_(&b, "tint", 0.15, 0., 1., "how much one differs from the next");
    t.thin = above(&b, "thin", "metres from the eye");
    if (!(t.thin.v > 0.)) t.thin = (RRealOpt){0};
    t.seed = count(&b, "seed", 1, 0);
    if (BAD) return WRONG_;
    t.span = here(s);
    if (!there(s)->eye && (t.far.is || t.thin.is)) STOP("p.strew() far= and thin= are metres from the eye, and the place has none: world.place(land, eye=(x, y), look=(x, y))");
    ADD(there(s)->items, (RPlaceItem){.is = PLACE_ITEM_STREW, .strew = t});
    return star_none();
}

static Text show_place(Star *s, Val v) { (void)s; (void)v; return T("world.place(..)"); }
static const Native ON_PLACE[] = {TAKES("put", place_put), TAKES("rain", place_rain), TAKES("row", place_row), TAKES("town", place_town), TAKES("mist", place_mist), TAKES("sky", place_sky), TAKES("strew", place_strew)};
static const HostType PLACE = {.name = "place", .methods = ON_PLACE, .n = COUNT(ON_PLACE), .show = show_place};

static bool spot(Bound *b, const char *name, D2 *at, RRealOpt *z) {
    Star *s = b->s;
    if (BAD || !has(b, name)) return false;
    const Val *p; size_t n = 0; double x[3] = {0}; bool good = true;
    if (!star_a_list(s, got(b, name), call_what(b, name), &p, &n)) return false;
    for (size_t i = 0; i < n; i++) { double v = num(s, p[i], call_what(b, name)); if (BAD) return false; good &= fabs(v) <= 1e5; if (i < 3) SPOT(x, i) = v; }
    if (n < 2 || n > 3 || !good) { star_fail(s, "%s is (x, y) on the ground, or (x, y, z)", call_what(b, name)); return false; }
    *at = (D2){{x[0], x[1]}};
    *z = (RRealOpt){n == 3, x[2]};
    return true;
}
/// A place to put things in: `land` its ground, `eye` where it is looked at from and `look` towards what.
CALL(world_place) {
    UNUSED_;
    OPTIONS(b, "world.place", 1, "land", "eye", "look", "up", "lens", "wild");
    RPlace p = {0}; RPlaceEye e = {0};
    p.land = asset(s, got(&b, "land"), "world.place() `land`");
    e.lens = read_(&b, "lens", 28., 5., 1200., "millimetres: 18 very wide, 28 a landscape, 85 from afar;");
    p.wild = read_(&b, "wild", 1., 0., 5., "how much grows and lies before the eye by itself: 0 none, 1 as it is in the wild");
    e.up = read_(&b, "up", 1.8, 0., 1e4, "metres over the ground");
    bool eye = spot(&b, "eye", &e.at, &e.z), look = spot(&b, "look", &e.look, &e.look_z);
    if (BAD) return WRONG_;
    if (eye != look) STOP("world.place() takes eye= and look= together: where it is looked at from, and towards where");
    if (eye && hypot(e.at.c[0] - e.look.c[0], e.at.c[1] - e.look.c[1]) < 1e-3) STOP("world.place() `look` is where its `eye` is: say another place to look towards");
    p.span = here(s);
    if (eye) p.eye = NEW(RPlaceEye, e);
    const RPlace *was = store(s)->recipe.place;
    if (was) STOP("the recipe has a place already, at %t:%i:%i: one recipe makes one", was->span.file, (int64_t)was->span.line, (int64_t)was->span.col);
    store(s)->recipe.place = NEW(RPlace, p);
    return star_host(s, &PLACE, NULL);
}
const Native call_PLACES[] = {TAKES("place", world_place)};
const size_t call_N_PLACES = COUNT(call_PLACES);

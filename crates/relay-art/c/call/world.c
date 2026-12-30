// src/star_world.rs: what grows and what is built, and kits, which are of more than one stuff.
#include "call/in.h"
#include "call/house.h"
#include "call/road.h"

#define ONE_OF(b, name, or, list) call_one_of(b, name, or, list, COUNT(list))
#define ENDED(...) ((const char *const[]){__VA_ARGS__, NULL})
static double above(Bound *b, const char *n, double usual) { return call_above(b, n, usual); }
static double ranged(Bound *b, const char *n, double usual, double lo, double hi, const char *is) {
    double v = real(b, n, usual);
    if (!among(v, lo, hi)) star_fail(b->s, "%s is %s %g to %g, not %g", call_what(b, n), is, lo, hi, v);
    return v;
}
static uint32_t counted(Bound *b, const char *n, uint32_t usual, uint32_t from, uint32_t to) {
    double v = real(b, n, usual);
    if (v != trunc(v) || !among(v, from, to)) { star_fail(b->s, "%s is a whole number from %i to %i, not %g", call_what(b, n), (int64_t)from, (int64_t)to, v); return from; }
    return (uint32_t)v;
}
static bool finite3(D3 v) { return isfinite(v.c[0]) && isfinite(v.c[1]) && isfinite(v.c[2]); }
static bool sides(D3 v, double lo, double hi) { return among(v.c[0], lo, hi) && among(v.c[1], lo, hi) && among(v.c[2], lo, hi); }
static Text shown3(Star *s, D3 v) { return show(s, recipe_way_D3(), &v); }

// ---- kits
Text call_kit_names(Star *s, const CallKit *k) {
    Bytes b = {0};
    for (size_t i = 0; i < k->parts.n; i++) { if (i) bytes_put(store(s)->m, &b, ", ", 2); bytes_put(store(s)->m, &b, k->parts.p[i].name.p, k->parts.p[i].name.n); }
    return (Text){(const char *)b.p, b.n};
}
static Text show_kit(Star *s, Val v) { Text n = call_kit_names(s, v.host->of); const char *t = call_say(s, "kit(%.*s)", (int)n.n, n.p); return recipe_words(t); }
Val call_kit(Star *s, CallKit k) {
    for (size_t i = 0; i < k.parts.n; i++) call_bearable(s, recipe_way_RShape(), &k.parts.p[i].shape);
    return BAD ? WRONG_ : star_host(s, &call_KIT, NEW(CallKit, k));
}
static RShape grown_of(Star *s, const RGrownKind *what, uint8_t part) { return solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_GROWN, .grown = {.what = *what, .part = part}})}); }
/// Its parts in order, each of the material named.
static CallKit parts_of(Star *s, RGrownKind what, const char *const *names) {
    CallKit k = {0};
    for (uint8_t i = 0; names[i]; i++) ADD(k.parts, (CallPart){recipe_words(names[i]), grown_of(s, &what, i)});
    return k;
}
RShape call_grown(Star *s, const RGrownKind *what, uint32_t part, uint32_t level) { return solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_GROWN, .grown = {.what = *what, .part = (uint8_t)part, .level = (uint8_t)level}})}); }
static Val kit(Star *s, RGrownKind what, const char *const *names) { return BAD ? WRONG_ : call_kit(s, parts_of(s, what, names)); }
static Val one(Star *s, RGrownKind what) { return BAD ? WRONG_ : call_solid(s, grown_of(s, &what, 0)); }
void call_lot(Star *s, CallLots *all, Text name, RShape shape) {
    size_t i = 0;
    while (i < all->n && !recipe_alike(all->p[i].name, name)) i++;
    if (i == all->n) ADD(*all, (CallLot){.name = name});
    ADD(AT(*all, i).of, shape);
}
CallKit call_joined(Star *s, const CallLots *all) {
    CallKit k = {0};
    for (size_t i = 0; i < all->n; i++) {
        const RShapes *of = &all->p[i].of; RU32Xfs at = {0};
        if (of->n == 1) { ADD(k.parts, (CallPart){all->p[i].name, of->p[0]}); continue; }
        for (size_t j = 0; j < of->n; j++) ADD(at, (RU32Xf){(uint32_t)j, xf_none()});
        ADD(k.parts, (CallPart){all->p[i].name, solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_COPIES, .copies = {*of, at}})})});
    }
    return k;
}
static const CallPart *part_named(const CallKit *k, Text name) { for (size_t i = 0; i < k->parts.n; i++) if (recipe_alike(k->parts.p[i].name, name)) return &k->parts.p[i]; return NULL; }
CALL(kit_solid) {
    UNUSED_;
    // All it has of that stuff: a chest has thirty parts named Wood.
    const CallKit *k = self.host->of; CallLots one = {0};
    for (size_t i = 0; i < k->parts.n; i++) if (recipe_alike(k->parts.p[i].name, said(a[0]))) call_lot(s, &one, k->parts.p[i].name, k->parts.p[i].shape);
    if (!one.n) STOP("solid(): it has no %q; it is of %t", said(a[0]), call_kit_names(s, k));
    return call_solid(s, call_joined(s, &one).parts.p[0].shape);
}
CALL(kit_move) {
    UNUSED_;
    const CallKit *k = self.host->of; CallKit o = {.plumb = k->plumb}; D3 by = d3(1., 1., 1.);
    OPTIONS(b, "move", 0, "at", "rot", "scale", "m");
    Val v = got(&b, "scale");
    if (given(v)) { if (numeric(v)) { double x = num(s, v, "move() `scale`"); by = d3(x, x, x); } else by = vec3(s, v, "move() `scale`"); }
    if (!(by.c[0] > 0.) || !(by.c[1] > 0.) || !(by.c[2] > 0.)) star_fail(s, "move() `scale` should be more than zero");
    Xf to = call_place(&b), large = xf_scale(by), xf = xf_after(&to, &large);
    for (size_t i = 0; i < k->parts.n; i++) ADD(o.parts, (CallPart){k->parts.p[i].name, solid_of(s, (RSolid){.is = SOLID_MOVED, .moved = {k->parts.p[i].shape, xf}})});
    return call_kit(s, o);
}
CALL(kit_mats) {
    UNUSED_;
    const CallKit *k = self.host->of; Val *v = star_room(s, (k->parts.n + 1) * sizeof *v);
    for (size_t i = 0; i < k->parts.n; i++) v[i] = star_text(s, k->parts.p[i].name);
    return star_list(s, v, k->parts.n);
}
static const Param MAT[] = {{"mat", P_TEXT | P_POS}};
static const Native ON_KIT[] = {{"solid", kit_solid, PARAMS(MAT), NULL, NULL}, TAKES("move", kit_move), {"mats", kit_mats, NULL, 0, NULL, NULL},
    TAKES("take", call_kit_take), TAKES("put", call_kit_put), TAKES("change", call_kit_change), {"pieces", call_kit_pieces, NULL, 0, NULL, NULL}};
const HostType call_KIT = {.name = "kit", .methods = ON_KIT, .n = COUNT(ON_KIT), .show = show_kit};

/// `named`: what each part of it is of once `mats` has been asked. NULL: told.
const Text *call_kit_named(Star *s, const CallKit *k, Val v) {
    Text *to = star_room(s, (k->parts.n + 1) * sizeof *to); const Val *p; size_t n = 0;
    if (BAD) return NULL;
    for (size_t i = 0; i < k->parts.n; i++) to[i] = k->parts.p[i].name;
    // One name alone is of what most of it is; boards of one wood are many parts of one name.
#define OF_NAME(which, now) do { for (size_t j_ = 0; j_ < k->parts.n; j_++) if (recipe_alike(k->parts.p[j_].name, which)) to[j_] = now; } while (0)
    if (is_text(v) && k->parts.n) OF_NAME(k->parts.p[0].name, said(v));
    else if (given(v)) {
        if (v.kind != V_DICT) { star_fail(s, "add() `mats` of a kit should be a dict from its own names (%t) to yours, not %v", call_kit_names(s, k), v); return NULL; }
        if (!star_items(s, v, &p, &n)) return NULL;
        for (size_t i = 0; i < n; i++) {
            Val now = star_get(s, v, p[i]); const CallPart *is = part_named(k, said(p[i]));
            if (!is_text(now)) { star_fail(s, "add() `mats`: a material's name is text"); return NULL; }
            if (!is) { star_fail(s, "add() `mats`: it has no %q; it is of %t", said(p[i]), call_kit_names(s, k)); return NULL; }
            OF_NAME(is->name, said(now));
        }
    }
#undef OF_NAME
    return to;
}
/// `a.add(kit, at=, rot=, mats={"Bark": "OakBark"})`: each part of it in its material.
int call_added(Star *s, Val self, const Val *a) {
    const Val *p; size_t n = 0;
    if (!star_items(s, a[0], &p, &n)) return -1;
    Val first = n ? p[0] : star_get(s, a[1], star_text(s, T("shape")));
    const CallKit *k = held(first, &call_KIT);
    if (!k) return call_piece_added(s, self, first, a);
    static const char *const N[] = {"shape", "mats", "at", "rot", "m", "wear_all", "offset", "uvscale"};
    BOUND(b);
    if (!star_bind(s, &b, "add", N, COUNT(N), 1, a[0], a[1])) return -1;
    Xf xf = call_place(&b); const Text *to = call_kit_named(s, k, got(&b, "mats"));
    if (!to) return -1;
    for (size_t i = 0; i < k->parts.n; i++) if (!call_add_part(s, self, &b, k->parts.p[i].shape, to[i], xf, recipe_uv(&k->parts.p[i].shape))) return -1;
    return 1;
}

/// A solid, a kit, a dict of solids by their materials or a list of any of them, as one kit.
static CallKit any(Star *s, Val v, const char *what, int deep) {
    const CallKit *k = held(v, &call_KIT); CallLots all = {0}; const Val *p; size_t n = 0;
    if (k) return (CallKit){.parts = k->parts, .plumb = k->plumb};
    if (deep > 200) { star_fail(s, "%s is a list in a list in a list", what); return (CallKit){0}; }
    // A ruin asks for the stone itself, so that its rubble is of that; a kit is of whatever there is.
    const bool opens = !strcmp(what, "world.kit()");
    if (opens && held(v, &call_ASSET)) {
        const RAssetRecipe *of = call_asset(s, v);
        for (size_t i = 0; of && i < of->parts.n; i++) call_lot(s, &all, of->parts.p[i].mat, solid_of(s, (RSolid){.is = SOLID_MOVED, .moved = {of->parts.p[i].shape, of->parts.p[i].xf}}));
    } else if (opens && v.kind == V_HOST && !held(v, &call_SOLID)) {
        // A piece of a room or goods: what an asset would get of it.
        RAssetRecipes *assets = &store(s)->recipe.assets; const size_t at = assets->n;
        ADD(*assets, (RAssetRecipe){.name = T("kit")});
        const int is = call_piece_added(s, star_host(s, &call_ASSET, NEW(Handle, (Handle){at, T("kit")})), v, (const Val[]){star_tuple(s, &v, 1), star_dict(s)});
        const RAssetRecipe of = AT(*assets, at);
        assets->n = at;
        for (size_t i = 0; is > 0 && i < of.parts.n; i++) call_lot(s, &all, of.parts.p[i].mat, solid_of(s, (RSolid){.is = SOLID_MOVED, .moved = {of.parts.p[i].shape, of.parts.p[i].xf}}));
        if (!is && !BAD) call_lot(s, &all, T("Stone"), call_shape(s, v, what));
    } else if (v.kind == V_DICT) {
        if (star_items(s, v, &p, &n)) for (size_t i = 0; i < n && !BAD; i++) {
            if (!is_text(p[i])) star_fail(s, "%s: a material's name is text, not %v", what, p[i]);
            call_lot(s, &all, said(p[i]), call_shape(s, star_get(s, v, p[i]), what));
        }
    } else if (v.kind == V_LIST || v.kind == V_TUPLE) {
        if (star_a_list(s, v, what, &p, &n)) for (size_t i = 0; i < n && !BAD; i++) { CallKit in = any(s, p[i], what, deep + 1); for (size_t j = 0; j < in.parts.n; j++) call_lot(s, &all, in.parts.p[j].name, in.parts.p[j].shape); }
    } else call_lot(s, &all, T("Stone"), call_shape(s, v, what));
    if (!BAD && !all.n) star_fail(s, "%s: there is nothing in it", what);
    if (all.n > 24) star_fail(s, "%s: %i materials; at most 24", what, (int64_t)all.n);
    return BAD ? (CallKit){0} : call_joined(s, &all);
}

/// The stone steps one of its words is given, as world.stairs() made them.
static const RKit *steps(Bound *b, const char *name) {
    const CallKit *k = held(got(b, name), &call_KIT); const RGrown *g = k && k->parts.n ? recipe_grown(&k->parts.p[0].shape) : NULL;
    return g && g->what.is == GROWN_KIND_KIT && recipe_is(g->what.kit.what, "stairs") && recipe_is(g->what.kit.kind, "stone") ? &g->what.kit : NULL;
}
static RGrownKind watery(Star *s, RGrownWater w) { return (RGrownKind){.is = GROWN_KIND_WATER, .water = NEW(RGrownWater, w)}; }
/// The water that runs down over them.
static Val over_steps(Bound *b, const RKit *k) {
    Star *s = b->s; RDown o = {.size = k->size, .n = k->n ? k->n : call_whole(round(k->size.c[2] / 0.175), 1., 4294967295.)};
    o.wide = ranged(b, "width", k->size.c[0] * 0.86, 0.1, k->size.c[0], "metres, no wider than its steps,");
    o.at = ranged(b, "at", k->size.c[0] / 2., 0., k->size.c[0], "metres along its steps,");
    o.low = ranged(b, "low", 0., 0., 50., "metres it goes on falling under them,");
    if (has(b, "pool")) o.pool = (RRealOpt){true, ranged(b, "pool", 0., 0., k->size.c[2], "metres that still water stands over the foot of the steps,")};
    o.seed = call_seeded(b);
    return BAD ? WRONG_ : kit(s, watery(s, (RGrownWater){.is = GROWN_WATER_DOWN, .down = o}), ENDED("Water", "Wet"));
}

static Val building(Bound *b, const char *what, Text kind, D3 size, RReal4s open, bool round_, bool end, uint32_t n) {
    Star *s = b->s; RKit k = {.what = recipe_words(what), .kind = kind, .size = size, .n = n, .open = open, .round = round_, .end = end};
    if (BAD) return WRONG_;
    if (!sides(size, 0.01, 200.)) STOP("%s(): each piece is 0.01 to 200 metres a side, not %t", b->fname, shown3(s, size));
    k.seed = call_seeded(b); k.age = call_share(b, "age", 0.15);
    if (!strcmp(what, "wall")) k.gable = real(b, "gable", 0.);
    return kit(s, (RGrownKind){.is = GROWN_KIND_KIT, .kit = k}, call_kit_mats(k.what, kind));
}

/// A piece of gothic stonework; `lo` to `hi`: how many times its width its height may be. How many of its materials count: `most_`, or 0.
static bool asked_for(Bound *b, const char *n, bool usual) { return star_has(b, n) && flag(b, n, usual); }
static Val carved(Bound *b, const char *what, D3 size, uint32_t orders, uint32_t lights, double lo, double hi, size_t most_) {
    Star *s = b->s; RGothic g = {.what = recipe_words(what), .size = size, .orders = orders, .lights = lights, .petals = 12, .point = 1.}; bool portal = !strcmp(what, "portal"), temple = !strcmp(what, "temple");
    if (BAD) return WRONG_;
    if (!sides(size, 0.05, 1000.)) STOP("%s(): 0.05 to 1000 metres a side, not %t", b->fname, shown3(s, size));
    double k = size.c[2] / size.c[0];
    if (k < lo || k > hi) STOP("%s(): height=%g is %s times width=%g; between %g and %g times it can be drawn", b->fname, size.c[2], call_say(s, "%.2f", k), size.c[0], lo, hi);
    g.seed = call_seeded(b);
    if (star_has(b, "petals")) g.petals = counted(b, "petals", 12, 4, 32);
    if (star_has(b, "point")) g.point = ranged(b, "point", 1., 0.5, 3., "1 pointed as an equal triangle, .5 round, 2 a lancet;");
    g.open = asked_for(b, "open", false); g.ring = asked_for(b, "ring", portal); g.gable = asked_for(b, "gable", portal);
    if (!g.gable && temple) g.gable = flag(b, "roof", false);
    g.piers = temple ? flag(b, "piers", true) : asked_for(b, "piers", portal);
    if (star_has(b, "wall")) g.wall = ranged(b, "wall", 0., 0., 1000., "metres of wall to each side");
    const char *const *names = portal ? ENDED("Stone", "Carved", "Light") : !strcmp(what, "window") ? ENDED("Stone", "Carved", "Glass") : temple ? ENDED("Stone", "Carved", "Slate") : !strcmp(what, "pinnacle") ? ENDED("Stone", "Carved") : ENDED("Carved");
    if (BAD) return WRONG_;
    CallKit o = parts_of(s, (RGrownKind){.is = GROWN_KIND_GOTHIC, .gothic = g}, names);
    if (most_ && o.parts.n > most_) o.parts.n = most_;
    return call_kit(s, o);
}

/// A tower, a castle or an aqueduct: the materials it has are its kit.
static Val built(Bound *b, const char *what, D3 size, uint32_t n, uint32_t tiers, double root, double point, RShapeMay on) {
    static const char *const ROOFS[] = {"spire", "battlements", "flat", "crown"};
    Star *s = b->s; RCastle *c = NEW(RCastle, (RCastle){.what = recipe_words(what), .size = size, .n = n, .tiers = tiers, .on = on, .roof = T("flat")});
    if (BAD) return WRONG_;
    c->seed = call_seeded(b);
    if (star_has(b, "roof")) c->roof = ONE_OF(b, "roof", "spire", ROOFS);
    c->root = ranged(b, "root", root, 0., 2000., "metres under the ground"); c->point = ranged(b, "point", point, 0.5, 3., "1 pointed as an equal triangle, .5 round, 2 a lancet;");
    if (star_has(b, "lit")) c->lit = call_share(b, "lit", 0.);
    if (BAD) return WRONG_;
    CallKit k = parts_of(s, (RGrownKind){.is = GROWN_KIND_CASTLE, .castle = c}, ENDED("Stone", "Carved", "Slate", "Glass", "Light"));
    if (c->lit <= 0.) k.parts.n = 4;
    if (!strcmp(what, "aqueduct")) k.parts.n = 2;
    else if (!strcmp(what, "tower") && (recipe_is(c->roof, "battlements") || recipe_is(c->roof, "flat"))) { for (size_t i = 2; i + 1 < k.parts.n; i++) k.parts.p[i] = k.parts.p[i + 1]; k.parts.n--; }
    return call_kit(s, k);
}

/// Its longest side, or all three.
static D3 size_of(Bound *b, D3 usual) {
    Star *s = b->s; Val v = got(b, "size"); D3 o = usual;
    if (given(v)) {
        if (numeric(v)) { double n = num(s, v, call_what(b, "size")), m = 0.; for (int k = 0; k < 3; k++) m = most(m, usual.c[k]); for (int k = 0; k < 3; k++) o.c[k] = usual.c[k] / m * n; } else o = vec3(s, v, call_what(b, "size"));
    }
    if (!finite3(o) || !sides(o, 1e-3, 2000.)) star_fail(s, "%s is in metres, 0.001 to 2000, not %t", call_what(b, "size"), shown3(s, o));
    return o;
}

// ---- rock
static const char *const ROCKS[] = {"boulder", "crag", "layered", "cliff", "slab", "pebble", "tower", "pillar", "spire", "wall", "butte", "arch", "columns", "splinters", "plateau", "mount"};
enum { SMALL = 6 };                                         // the first are stones, the others as large as a hill
static const struct { const char *kind; double size[3], scree; } MASSIFS[] = {{"tower", {80., 65., 200.}, 0.10}, {"pillar", {42., 38., 120.}, 0.05}, {"spire", {55., 50., 180.}, 0.08}, {"wall", {200., 60., 110.}, 0.10}, {"butte", {170., 130., 120.}, 0.30},
    {"arch", {60., 20., 40.}, 0.05}, {"columns", {60., 50., 45.}, 0.12}, {"splinters", {80., 60., 110.}, 0.12}, {"plateau", {120., 90., 26.}, 0.18}, {"mount", {200., 170., 170.}, 0.14}};
static RReal5s hollows(Bound *b, D3 size) {
    static const char *const NAMES[] = {"face", "floor", "width", "height", "depth"};
    Star *s = b->s; RReal5s o = {0}; Val v = got(b, "hollow"); const Val *many = &v, *p; size_t n = 1, k = 0; double small = least(size.c[0], size.c[1]); const char *what = call_what(b, "hollow");
    if (!given(v) || BAD) return o;
    if (v.kind != V_DICT && !held(v, &call_KIT) && !star_a_list(s, v, what, &many, &n)) return o;
    for (size_t i = 0; i < n && !BAD; i++) {
        const CallKit *door = held(many[i], &call_KIT);
        // A door says itself how large its room is.
        if (door) {
            const RGrown *g = NULL;
            for (size_t j = 0; j < door->parts.n && !g; j++) g = recipe_grown(&door->parts.p[j].shape);
            if (!g || g->what.is != GROWN_KIND_GOTHIC) { star_fail(s, "%s is as large as a world.portal(), .window() or .temple(), or {\"width\": 12, \"height\": 20, \"depth\": 10}", what); return o; }
            const RGothic *t = &g->what.gothic;
            ADD(o, (RReal5){{0., 0., t->size.c[0] * 1.02 + t->wall * 1.5, t->size.c[2] * 1.02 + t->wall * 0.8, t->size.c[1] * 1.6}});
            continue;
        }
        if (many[i].kind != V_DICT) { star_fail(s, "%s is a room cut into it, or a list of them: {\"face\": 0, \"width\": 12, \"height\": 20, \"depth\": 10}", what); return o; }
        RReal5 r = {{0., 0., small * 0.3, small * 0.45, small * 0.35}};
        if (star_items(s, many[i], &p, &k)) for (size_t j = 0; j < k && !BAD; j++) {
            size_t at = 0;
            while (at < 5 && !(is_text(p[j]) && recipe_is(said(p[j]), NAMES[at]))) at++;
            if (at == 5) { star_fail(s, "%s has %v: face (degrees round from -y), floor, width, height and depth in metres", what, p[j]); return o; }
            r.c[at] = num(s, star_get(s, many[i], p[j]), call_say(s, "%s \"%s\"", what, NAMES[at]));
        }
        if (!among(r.c[2], 0.1, 2000.) || !among(r.c[3], 0.1, 2000.) || !among(r.c[4], 0.1, 2000.) || !isfinite(r.c[0]) || !among(r.c[1], 0., size.c[2])) star_fail(s, "%s: width, height and depth are metres above zero and its floor is within the rock, not %t", what, show(s, recipe_way_RReal5(), &r));
        ADD(o, r);
    }
    return o;
}
/// Rock as large as a hill: a number for its size is its height, and its foot is as wide as its kind is.
static Val large(Bound *b, Text kind, uint64_t seed) {
    Star *s = b->s; size_t i = 0;
    while (i + 1 < COUNT(MASSIFS) && !recipe_is(kind, MASSIFS[i].kind)) i++;
    const double *u = MASSIFS[i].size; D3 size = d3(u[0], u[1], u[2]); Val v = got(b, "size");
    if (given(v)) { if (numeric(v)) { double h = num(s, v, call_what(b, "size")); size = d3(u[0] / u[2] * h, u[1] / u[2] * h, u[2] / u[2] * h); } else size = vec3(s, v, call_what(b, "size")); }
    if (!sides(size, 1., 3000.)) star_fail(s, "%s is its height or (x, y, z), each 1 to 3000 metres, not %t; a smaller stone is kind=\"crag\" or \"boulder\"", call_what(b, "size"), shown3(s, size));
    RMassif o = {.size = size, .kind = kind, .seed = seed, .hollows = hollows(b, size)};
    o.beds = real(b, "beds", 1.);
    if (!among(o.beds, 0., 4.)) star_fail(s, "%s is how much its layers stand out, 0 to 4, not %g", call_what(b, "beds"), o.beds);
    o.bed = real(b, "bed", 0.);
    if (!among(o.bed, 0., size.c[2])) star_fail(s, "%s is how thick one layer is in metres, less than its height, not %g", call_what(b, "bed"), o.bed);
    o.scree = call_share(b, "scree", MASSIFS[i].scree); o.rough = call_share(b, "rough", 0.5); o.fine = count(b, "fine", 260, 24);
    if (o.fine > 900) o.fine = 900;
    return one(s, (RGrownKind){.is = GROWN_KIND_MASSIF, .massif = o});
}
CALL(world_rock) {
    UNUSED_;
    static const char *const HILLS[] = {"beds", "bed", "scree", "hollow"};
    OPTIONS(b, "world.rock", 0, "size", "kind", "seed", "rough", "fine", "beds", "bed", "scree", "hollow");
    Text kind = ONE_OF(&b, "kind", "crag", ROCKS); uint64_t seed = call_seeded(&b); size_t at = 0;
    if (BAD) return WRONG_;
    while (!recipe_is(kind, ROCKS[at])) at++;
    if (at >= SMALL) return large(&b, kind, seed);
    for (size_t i = 0; i < 4; i++) if (has(&b, HILLS[i])) {
        const char *all = "";
        for (size_t k = SMALL; k < COUNT(ROCKS); k++) all = call_say(s, "%s%s\"%s\"", all, k > SMALL ? ", " : "", ROCKS[k]);
        STOP("%s is for rock as large as a hill: kind=%s; a %t has none", call_what(&b, HILLS[i]), all, kind);
    }
    CallDice d = call_dice(seed, 0x51E); D3 usual = d3(1., 0., 0.);
    if (recipe_is(kind, "cliff")) usual = d3(8., 3., 6.);
    else if (recipe_is(kind, "pebble")) usual = d3(0.08, 0.06, 0.035);
    else {
        bool slab = recipe_is(kind, "slab"), layered = recipe_is(kind, "layered");
        usual.c[1] = slab ? call_from(&d, 0.6, 0.85) : layered ? call_from(&d, 0.6, 0.9) : call_from(&d, 0.68, 0.95);
        usual.c[2] = slab ? call_from(&d, 0.2, 0.3) : layered ? call_from(&d, 0.4, 0.62) : call_from(&d, 0.55, 0.85);
    }
    RRock o = {.kind = kind, .seed = seed};
    o.size = size_of(&b, usual); o.rough = call_share(&b, "rough", 0.5); o.fine = count(&b, "fine", recipe_is(kind, "cliff") ? 220 : 150, 12);
    if (o.fine > 400) o.fine = 400;
    return one(s, (RGrownKind){.is = GROWN_KIND_ROCK, .rock = o});
}

// ---- land
/// A line on the map: places, and the numbers said of it by name, in the order of `extra`.
typedef struct { D2s at; double more[4]; bool is[4]; } Course;
typedef struct { Course *p; size_t n, cap; } Courses;
static bool is_pair(Star *s, Val v) {
    const Val *p; size_t n = 0;
    if (BAD) return false;
    if (star_a_list(s, v, "", &p, &n)) return n == 2 && numeric(p[0]) && numeric(p[1]);
    star_forgive(s);
    return false;
}
static D2s course(Star *s, Val v, const char *what) {
    D2s o = {0}; const Val *p; size_t n = 0;
    if (is_pair(s, v)) ADD(o, vec2(s, v, what));
    else if (star_a_list(s, v, what, &p, &n)) for (size_t i = 0; i < n && !BAD; i++) ADD(o, vec2(s, p[i], what));
    return o;
}
static void no_shape(Star *s, const char *what, const char *const *extra, size_t n) {
    const char *more = "";
    for (size_t i = 0; i < n; i++) more = call_say(s, "%s, \"%s\": 5", more, extra[i]);
    star_fail(s, "%s is a list, each of it (x, y) where it springs, [(x, y), (x, y), ..] along it, or {\"at\": those%s}", what, more);
}
static Course one_line(Star *s, Val v, const char *what, const char *const *extra, size_t many) {
    Course o = {0}; const Val *p; size_t n = 0; bool at = v.kind != V_DICT;
    if (at) o.at = course(s, v, what);
    else if (star_items(s, v, &p, &n)) for (size_t i = 0; i < n && !BAD; i++) {
        Text k = said(p[i]); Val x = star_get(s, v, p[i]); size_t j = 0;
        if (recipe_is(k, "at")) { o.at = course(s, x, what); at = true; continue; }
        while (j < many && !recipe_is(k, extra[j])) j++;
        if (j == many) { star_fail(s, "%s has no %q; it takes \"at\", %t", what, k, call_listed(s, extra, many)); return o; }
        o.more[j] = num(s, x, call_say(s, "%s \"%s\"", what, extra[j])); o.is[j] = true;
    }
    if (BAD) return o;
    if (!at) { no_shape(s, what, extra, many); return o; }
    bool bad = !o.at.n;
    for (size_t i = 0; i < o.at.n; i++) bad |= !isfinite(o.at.p[i].c[0]) || !isfinite(o.at.p[i].c[1]) || (i && o.at.p[i].c[0] == o.at.p[i - 1].c[0] && o.at.p[i].c[1] == o.at.p[i - 1].c[1]);
    if (bad) star_fail(s, "%s: places on the map, no two the same one after the other", what);
    return o;
}
static Courses lines(Bound *b, const char *name, const char *const *extra, size_t many) {
    Star *s = b->s; const char *what = call_what(b, name); Val v = got(b, name); Courses o = {0}; const Val *p; size_t n = 0;
    if (!given(v) || BAD) return o;
    // One alone need not be in a list: [(x, y), (x, y)] of places is a course only inside another.
    if (v.kind == V_DICT || is_pair(s, v)) { ADD(o, one_line(s, v, what, extra, many)); return o; }
    if (!star_a_list(s, v, what, &p, &n)) { star_forgive(s); no_shape(s, what, extra, many); return o; }
    for (size_t i = 0; i < n && !BAD; i++) ADD(o, one_line(s, p[i], what, extra, many));
    return o;
}
static double of_line(Star *s, const Course *c, const char *const *extra, size_t j, double usual, double lo, double hi) {
    double v = c->is[j] ? c->more[j] : usual;
    if (!among(v, lo, hi)) star_fail(s, "world.terrain(): \"%s\" is %g to %g, not %g", extra[j], lo, hi, v);
    return v;
}
static size_t numbers(Star *s, Val v, const char *what, double *out, size_t room, bool *finite) {
    const Val *p; size_t n = 0;
    *finite = true;
    if (star_a_list(s, v, what, &p, &n)) for (size_t i = 0; i < n && !BAD; i++) { double x = num(s, p[i], what); *finite &= isfinite(x) != 0; if (i < room) out[i] = x; }
    return n;
}
/// Streams, pools, a lake and paths of a land that has a height each `step` metres: none is by itself too narrow for it.
static RLandMarks marks(Bound *b, double step) {
    static const char *const STREAM[] = {"width", "depth", "falls", "stones"};
    Star *s = b->s; RLandMarks o = {0}; Courses all = lines(b, "streams", STREAM, 4);
    for (size_t i = 0; i < all.n && !BAD; i++) {
        const Course *c = &all.p[i]; RStream t = {.at = c->at};
        t.width = of_line(s, c, STREAM, 0, most(5., step * 3.), 0.1, 2000.); t.depth = of_line(s, c, STREAM, 1, within(t.width * 0.12, 0.15, 3.), 0.01, 200.);
        if (c->is[2]) t.falls = (RU32Opt){true, (uint32_t)within(of_line(s, c, STREAM, 2, 0., 0., 400.), 0., 400.)};
        t.stones = of_line(s, c, STREAM, 3, 1., 0., 3.);
        ADD(o.streams, t);
    }
    all = lines(b, "paths", STREAM, 1);
    for (size_t i = 0; i < all.n && !BAD; i++) ADD(o.paths, (RLandPath){all.p[i].at, of_line(s, &all.p[i], STREAM, 0, most(2.5, step * 2.6), 0.1, 500.)});
    for (size_t i = 0; i < o.paths.n && !BAD; i++) if (o.paths.p[i].at.n < 2) star_fail(s, "world.terrain() `paths`: one goes through two places or more, [(x, y), (x, y)]; %t is one place", show(s, recipe_way_D2(), &o.paths.p[i].at.p[0]));
    Val v = got(b, "pools"); const Val *p; size_t n = 0; const char *what = call_what(b, "pools");
    if (given(v) && !BAD && star_a_list(s, v, what, &p, &n)) {
        if (n && numeric(p[0])) { p = &v; n = 1; }
        for (size_t i = 0; i < n && !BAD; i++) {
            double x[4] = {0.}; bool fine; size_t many = numbers(s, p[i], what, x, 4, &fine);
            if (many < 3 || many > 4 || !fine || x[2] <= 0.) star_fail(s, "%s are (x, y, how far round), each in metres, with how deep as a fourth", what);
            ADD(o.pools, (RPool){{{x[0], x[1]}}, x[2], within(many > 3 ? x[3] : x[2] * 0.22, 0.02, 500.)});
        }
    }
    v = got(b, "lake");
    if (given(v)) { if (v.kind == V_BOOL) star_fail(s, "world.terrain() `lake` is how high its water stands, metres over z = 0, not %v", v); o.lake = (RRealOpt){true, num(s, v, call_what(b, "lake"))}; }
    o.roads = call_roads(b, step, o.streams.n || o.pools.n || o.lake.is);
    return o;
}
/// Where it should be high: fn(u, v), or rows of numbers.
static RU32FloatsOpt plan(Bound *b) {
    enum { SIDE = 65 };
    Star *s = b->s; Val v = got(b, "plan"); const char *what = call_what(b, "plan"); RU32FloatsOpt o = {.is = true}; Reals to = {0}; uint32_t n = SIDE; const Val *p; size_t rows = 0;
    if (!given(v) || BAD) return (RU32FloatsOpt){0};
    if (!strcmp(star_type(v), "function")) {
        for (uint32_t i = 0; i < SIDE * SIDE; i++) {
            Val z = star_call(s, v, (const Val[]){star_num((double)(i % SIDE) / 64.), star_num((double)(i / SIDE) / 64.)}, 2);
            if (wrong(z)) { star_fail_in(s, "world.terrain() `plan`: "); return o; }
            double x = num(s, z, "world.terrain() `plan(u, v)`");
            if (BAD) return o;
            ADD(to, x);
        }
    } else {
        if (!star_a_list(s, v, what, &p, &rows)) return o;
        bool even = rows >= 2;
        for (size_t i = 0; i < rows; i++) {
            const Val *q; size_t k = 0;
            if (!star_a_list(s, p[i], what, &q, &k)) return o;
            even &= k == rows;
            for (size_t j = 0; j < k; j++) { double x = num(s, q[j], what); if (BAD) return o; ADD(to, x); }
        }
        if (!even) { star_fail(s, "%s should be fn(u, v) or as many rows as each has numbers, at least 2", what); return o; }
        n = (uint32_t)rows;
    }
    o.v.a = n;
    for (size_t i = 0; i < to.n; i++) { if (!isfinite(to.p[i])) { star_fail(s, "%s gave a number that is none", what); return o; } ADD(o.v.b, (float)within(to.p[i], 0., 1.)); }
    return o;
}
static bool file_name(Text t) {
    for (size_t i = 0; i < t.n; i++) { char c = t.p[i]; if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_')) return false; }
    return t.n > 0;
}
CALL(world_terrain) {
    UNUSED_;
    static const char *const LANDS[] = {"mountains", "hills", "valley", "canyon", "island", "volcano", "dunes"}; static const double HIGH[] = {0.34, 0.09, 0.24, 0.17, 0.16, 0.30, 0.05};
    OPTIONS(b, "world.terrain", 0, "size", "height", "kind", "seed", "res", "erode", "plan", "pads", "streams", "pools", "lake", "paths", "roads", "tris", "name");
    RLand l = {.kind = ONE_OF(&b, "kind", "mountains", LANDS)}; size_t at = 0; const Val *p; size_t n = 0;
    if (BAD) return WRONG_;
    while (!recipe_is(l.kind, LANDS[at])) at++;
    l.size = above(&b, "size", 1000.); l.high = above(&b, "height", l.size * HIGH[at]);
    if (!among(l.size, 1., 50000.) || l.high > l.size * 4.) star_fail(s, "%s is metres a side, 1 to 50000, and `height` no more than four times it; got %g and %g", call_what(&b, "size"), l.size, l.high);
    // A size Unreal's Landscape takes as it is, when it is written for one.
    l.res = counted(&b, "res", has(&b, "name") ? 1009 : 1025, 33, 4097);
    l.plan = plan(&b);
    Val v = got(&b, "pads"); const char *what = call_what(&b, "pads");
    if (given(v) && !BAD && star_a_list(s, v, what, &p, &n)) for (size_t i = 0; i < n && !BAD; i++) {
        double x[4] = {0.}; bool fine; size_t many = numbers(s, p[i], what, x, 4, &fine);
        if (many < 3 || many > 4 || !fine || x[2] <= 0.) star_fail(s, "%s are (x, y, how far round), each in metres, with how far it runs out as a fourth", what);
        ADD(l.pads, (RReal4){{x[0], x[1], x[2], most(many > 3 ? x[3] : x[2] * 0.8, 0.)}});
    }
    if (BAD) return WRONG_;
    l.marks = marks(&b, l.size / (l.res - 1.));
    l.tris = counted(&b, "tris", l.marks.streams.n || l.marks.pools.n || l.marks.paths.n || l.marks.roads.n || l.marks.lake.is ? 160000 : 60000, 200, 1000000);
    l.seed = call_seeded(&b); l.erode = real_from(&b, "erode", 1., 0., 4.);
    if (has(&b, "name")) {
        Text name = text(&b, "name", ""); RTextLands *all = &store(s)->recipe.lands; bool there = false;
        if (BAD) return WRONG_;
        if (!file_name(name)) STOP("%s is letters, numbers and _, not %q", call_what(&b, "name"), name);
        for (size_t i = 0; i < all->n; i++) if (recipe_alike(all->p[i].a, name)) { if (!recipe_same(recipe_way_RLand(), &all->p[i].b, &l)) STOP("%s: there is another land named %q", call_what(&b, "name"), name); there = true; }
        if (!there) ADD(*all, (RTextLand){name, l});
    }
    return one(s, (RGrownKind){.is = GROWN_KIND_LAND, .land = l});
}

// ---- water
CALL(world_water) {
    UNUSED_;
    static const char *const OVER[] = {"width", "at", "low", "pool"};
    OPTIONS(b, "world.water", 1, "land", "width", "at", "low", "pool", "seed");
    const RKit *k = steps(&b, "land");
    if (k) return over_steps(&b, k);
    for (int i = 0; i < 4; i++) if (has(&b, OVER[i])) STOP("world.water() width=, at=, low= and pool= are of what runs over world.stairs(); a land's streams have a width of their own");
    RShape on = call_shape(s, got(&b, "land"), call_what(&b, "land"));
    if (BAD) return WRONG_;
    const RGrown *g = recipe_grown(&on);
    if (!g || g->what.is != GROWN_KIND_LAND) STOP("%s is what world.terrain() or world.stairs() of stone gave, before it is in an asset", call_what(&b, "land"));
    const RLandMarks *m = &g->what.land.marks;
    if (!m->streams.n && !m->pools.n && !m->lake.is) STOP("world.water(): that land has none; world.terrain(streams=[(x, y)], pools=[(x, y, r)] or lake=z) makes some");
    return kit(s, watery(s, (RGrownWater){.is = GROWN_WATER_OF, .of = g->what.land}), m->streams.n ? ENDED("Water", "Falls", "Stone") : ENDED("Water"));
}
CALL(world_falls) {
    UNUSED_;
    static const char *const ROCK[] = {"top", "face", "out"};
    OPTIONS(b, "world.falls", 0, "height", "width", "seed", "on", "face", "top", "low", "out", "at", "pool");
    const RKit *k = steps(&b, "on"); RWaterFalls f = {0};
    if (k) {
        // Down a flight of steps it is a sheet over each of them, as high as they are.
        for (int i = 0; i < 3; i++) if (has(&b, ROCK[i])) STOP("world.falls(on=) steps: it comes down all of them, from their top and to their front; %s is of a fall down a rock. width=, at=, low= and pool= are taken", call_what(&b, ROCK[i]));
        if (has(&b, "height") && fabs(real(&b, "height", 0.) - k->size.c[2]) > 0.02 * k->size.c[2]) star_fail(s, "world.falls(on=) steps: it is as high as they are, %g m; low= is how far it goes on falling under them", k->size.c[2]);
        return over_steps(&b, k);
    }
    if (has(&b, "at") || has(&b, "pool")) STOP("world.falls() at= and pool= are of what runs over world.stairs(); on a rock face= says which side");
    if (has(&b, "on")) f.on = NEW(RShape, call_shape(s, got(&b, "on"), call_what(&b, "on")));
    f.low = real(&b, "low", 0.);
    if (BAD) return WRONG_;
    bool tall = has(&b, "height"), top = has(&b, "top");
    if (f.on && tall && top) STOP("world.falls() takes height= in metres or top= as a share of the rock, not both");
    if (!f.on && top) STOP("world.falls() top= is a share of the rock it comes down: say that with on=");
    if (f.on && !tall) {
        double part = ranged(&b, "top", 0.86, 0.02, 1., "a share of its height,"); const RGrown *g = recipe_grown(f.on);
        if (!g || (g->what.is != GROWN_KIND_MASSIF && g->what.is != GROWN_KIND_ROCK)) STOP("world.falls(on=): say height= in metres; only of world.rock() is it known how high it is");
        f.high = f.low + ((g->what.is == GROWN_KIND_ROCK ? g->what.rock.size.c[2] : g->what.massif.size.c[2]) - f.low) * part;
    } else f.high = above(&b, "height", 20.);
    double h = f.high - f.low;
    if (!among(h, 0.2, 2000.)) star_fail(s, "world.falls() falls 0.2 to 2000 metres, not %g", h);
    f.wide = above(&b, "width", within(h * 0.10, 0.3, 12.));
    if (f.wide > h * 40. || f.wide > 2000.) star_fail(s, "%s is metres, no more than 2000 or forty times its height; got %g", call_what(&b, "width"), f.wide);
    f.seed = call_seeded(&b); f.face = real(&b, "face", 0.); f.out = ranged(&b, "out", 1.2, 0., 30., "metres a second,");
    return BAD ? WRONG_ : kit(s, watery(s, (RGrownWater){.is = GROWN_WATER_FALLS, .falls = f}), ENDED("Falls"));
}
CALL(world_terraces) {
    UNUSED_;
    OPTIONS(b, "world.terraces", 0, "width", "drop", "run", "n", "size", "seed");
    RTerraces t = {.wide = above(&b, "width", 20.)};
    t.run = above(&b, "run", t.wide * 0.8); t.size = above(&b, "size", sqrt(t.wide * t.run) * 0.17);
    if (t.size > most(t.wide, t.run) * 1.2 || most(t.wide, t.run) > 5000.) star_fail(s, "world.terraces(): pools %g metres across do not fit on %g by %g metres", t.size, t.wide, t.run);
    if (BAD) return WRONG_;
    t.n = counted(&b, "n", call_whole((t.wide * t.run) / (t.size * t.size) * 1.3, 1., 400.), 1, 400);
    t.drop = ranged(&b, "drop", t.run * 0.28, 0., t.run * 2., "metres, no more than twice run;"); t.seed = call_seeded(&b);
    return BAD ? WRONG_ : kit(s, watery(s, (RGrownWater){.is = GROWN_WATER_TERRACES, .terraces = t}), ENDED("Stone", "Water", "Falls"));
}

// ---- what grows
static RRealOpt maybe_in(Bound *b, const char *n, double lo, double hi) {
    if (!has(b, n)) return (RRealOpt){0};
    double v = real(b, n, 0.);
    if (!among(v, lo, hi)) star_fail(b->s, "%s is %g to %g, not %g", call_what(b, n), lo, hi, v);
    return (RRealOpt){true, v};
}
CALL(world_tree) {
    UNUSED_;
    static const char *const TREES[] = {"oak", "birch", "maple", "poplar", "willow", "pine", "spruce", "palm", "dead", "bush", "umbrella", "cloud", "giant"}, *const CROWNS[] = {"round", "umbrella", "cone", "layers", "column", "weeping", "spread"},
        *const LEAVES[] = {"oval", "maple", "narrow", "needles", "none"}, *const OWN[] = {"crown", "leaf", "clear", "twist", "roots", "gnarl", "thick", "heart"};
    static const double SIZE[][2] = {{11., 1.08}, {13., 0.46}, {12., 0.82}, {18., 0.22}, {9.5, 1.05}, {17., 0.42}, {18., 0.36}, {9., 0.62}, {8., 0.75}, {1.4, 1.25}, {14., 1.35}, {9., 0.95}, {300., 1.5}};
    OPTIONS(b, "world.tree", 0, "kind", "height", "width", "seed", "leaves", "lean", "crown", "leaf", "clear", "twist", "roots", "gnarl", "thick", "heart", "tris");
    RTree t = {.kind = ONE_OF(&b, "kind", "oak", TREES)}; size_t k = 0;
    if (BAD) return WRONG_;
    while (!recipe_is(t.kind, TREES[k])) k++;
    t.high = above(&b, "height", SIZE[k][0]); t.wide = above(&b, "width", t.high * SIZE[k][1]);
    if (!among(t.high, 0.1, 1000.) || t.wide > t.high * 4.) star_fail(s, "%s is metres, 0.1 to 1000, and `width` no more than four times it; got %g and %g", call_what(&b, "height"), t.high, t.wide);
    t.leaves = real(&b, "leaves", 1.);
    if (!among(t.leaves, 0., 6.)) star_fail(s, "%s is times its own, 0 to 6, not %g", call_what(&b, "leaves"), t.leaves);
    if (has(&b, "lean")) t.lean = vec2(s, got(&b, "lean"), call_what(&b, "lean"));
    for (int i = 0; i < 2; i++) if (!(fabs(t.lean.c[i]) <= t.high * 2.) || !isfinite(t.lean.c[i])) star_fail(s, "%s is (x, y) metres at its top, no more than twice its height", call_what(&b, "lean"));
    bool firm = recipe_is(t.kind, "spruce") || recipe_is(t.kind, "palm");
    for (size_t i = 0; firm && i < COUNT(OWN); i++) if (has(&b, OWN[i])) star_fail(s, "%s: a %t grows one way only; an oak, a pine or an umbrella takes it", call_what(&b, OWN[i]), t.kind);
    ROwn *o = &t.own;
    if (has(&b, "crown")) o->crown = (RTextOpt){true, ONE_OF(&b, "crown", "round", CROWNS)};
    if (has(&b, "leaf")) o->leaf = (RTextOpt){true, ONE_OF(&b, "leaf", "oval", LEAVES)};
    o->clear = maybe_in(&b, "clear", 0., 0.9); o->twist = maybe_in(&b, "twist", 0., 6.); o->roots = maybe_in(&b, "roots", 0., 1.5); o->gnarl = maybe_in(&b, "gnarl", 0., 4.); o->thick = maybe_in(&b, "thick", 0.2, 6.); o->heart = maybe_in(&b, "heart", 0., 1.);
    if (!(o->heart.v > 0.)) o->heart = (RRealOpt){0};
    bool bare = t.leaves == 0. || (o->leaf.is ? recipe_is(o->leaf.v, "none") : recipe_is(t.kind, "dead") || recipe_is(t.kind, "giant"));
    if (has(&b, "tris")) t.tris = (RU32Opt){true, counted(&b, "tris", 110000, 3000, 3000000)};
    t.seed = call_seeded(&b);
    if (BAD) return WRONG_;
    RGrownKind what = {.is = GROWN_KIND_TREE, .tree = t}; CallKit all = {0};
    ADD(all.parts, (CallPart){T("Bark"), grown_of(s, &what, 0)});
    if (!bare) ADD(all.parts, (CallPart){T("Leaves"), grown_of(s, &what, 1)});
    if (o->heart.is) ADD(all.parts, (CallPart){T("Heart"), grown_of(s, &what, 2)});
    return call_kit(s, all);
}
CALL(world_plant) {
    UNUSED_;
    static const char *const PLANTS[] = {"grass", "meadow", "reed", "fern", "roots", "stump", "mushroom", "crystal", "flowers", "moss", "litter", "log", "snag", "vines", "rootfall"};
    static const struct { double h, w; uint32_t n; const char *of[3]; } USUAL[] = {{0.35, 1.0, 90, {"Grass"}}, {0.6, 2.2, 420, {"Grass", "Straw"}}, {1.5, 0.35, 60, {"Grass"}}, {0.6, 2.2, 13, {"Leaves"}}, {0.6, 7., 7, {"Bark"}}, {0.6, 4., 6, {"Bark"}}, {0.12, 1.6, 5, {"MushroomCap", "MushroomStem"}},
        {0.5, 1.1, 14, {"Crystal"}}, {0.22, 2.6, 34, {"Leaves", "Petals"}}, {0.07, 5., 2600, {"Moss"}}, {0.09, 11., 70, {"Leaves", "Bark"}}, {0.55, 8., 6, {"Bark", "Wood"}}, {2.2, 0.36, 3, {"Bark", "Wood"}}, {3., 0.6, 16, {"Bark", "Leaves"}}, {4., 0.9, 14, {"Bark"}}};
    OPTIONS(b, "world.plant", 0, "kind", "height", "width", "n", "seed");
    RPlant p = {.kind = ONE_OF(&b, "kind", "grass", PLANTS)}; size_t k = 0;
    if (BAD) return WRONG_;
    while (!recipe_is(p.kind, PLANTS[k])) k++;
    p.high = above(&b, "height", USUAL[k].h); p.wide = above(&b, "width", p.high * USUAL[k].w);
    if (!among(p.high, 0.005, 50.) || p.wide > p.high * 60.) star_fail(s, "%s is metres, 0.005 to 50; got %g, %g wide", call_what(&b, "height"), p.high, p.wide);
    uint32_t top = k <= 2 || k == 8 || k == 9 ? 5000 : 80;                 // grass, meadow, reed, flowers, moss
    p.n = count(&b, "n", USUAL[k].n, 1);
    if (p.n > top) p.n = top;
    p.seed = call_seeded(&b);
    return kit(s, (RGrownKind){.is = GROWN_KIND_PLANT, .plant = p}, USUAL[k].of);
}
CALL(world_ivy) {
    UNUSED_;
    OPTIONS(b, "world.ivy", 1, "on", "height", "width", "n", "seed", "at");
    RShape on = call_shape(s, got(&b, "on"), call_what(&b, "on")); RPlant p = {.kind = T("ivy")};
    p.high = above(&b, "height", 2.);
    if (!among(p.high, 0.02, 60.)) star_fail(s, "%s is metres, 0.02 to 60, not %g", call_what(&b, "height"), p.high);
    p.wide = above(&b, "width", p.high);
    if (has(&b, "at")) p.at = (RD3Opt){true, vec3(s, got(&b, "at"), call_what(&b, "at"))};
    p.n = count(&b, "n", 9, 1);
    if (p.n > 40) p.n = 40;
    p.seed = call_seeded(&b);
    if (BAD) return WRONG_;
    p.on = NEW(RShape, on);
    return kit(s, (RGrownKind){.is = GROWN_KIND_PLANT, .plant = p}, ENDED("Bark", "Leaves"));
}

// ---- carved stone, towers, castles
CALL(world_portal) {
    UNUSED_;
    OPTIONS(b, "world.portal", 0, "height", "width", "depth", "orders", "petals", "ring", "gable", "piers", "wall", "open", "point", "seed");
    double high = above(&b, "height", 12.), wide = above(&b, "width", high * 0.62), deep = above(&b, "depth", wide * 0.22);
    return carved(&b, "portal", d3(wide, deep, high), counted(&b, "orders", 5, 1, 12), 2, 0.25, 4., 0);
}
CALL(world_window) {
    UNUSED_;
    OPTIONS(b, "world.window", 0, "height", "width", "lights", "depth", "orders", "petals", "ring", "wall", "point", "seed");
    double high = above(&b, "height", 5.), wide = above(&b, "width", high * 0.45); uint32_t lights = counted(&b, "lights", wide < 1.4 ? 2 : 4, 1, 16); double deep = above(&b, "depth", wide * 0.22);
    return carved(&b, "window", d3(wide, deep, high), counted(&b, "orders", 2, 1, 6), lights, 0.7, 8., 0);
}
CALL(world_temple) {
    UNUSED_;
    OPTIONS(b, "world.temple", 0, "height", "width", "length", "columns", "lights", "roof", "piers", "point", "seed");
    bool roof = flag(&b, "roof", false); double high = above(&b, "height", 8.), wide = above(&b, "width", high * (roof ? 0.75 : 1.05)), far = above(&b, "length", wide * 1.3); uint32_t bays = counted(&b, "columns", 3, 1, 24);
    // Its columns go on for as long as it is: a kilometre of them took more than 6 GB.
    if (!BAD && !(far <= wide * 30.)) star_fail(s, "%s: %g long and %g wide; 30 times as long as wide at most", call_what(&b, "length"), far, wide);
    return carved(&b, "temple", d3(wide, far, high), bays, counted(&b, "lights", 4, 1, 16), 0.15, 6., roof ? 0 : 2);
}
CALL(world_pier) {
    UNUSED_;
    static const char *const PIERS[] = {"pier", "pinnacle"};
    OPTIONS(b, "world.pier", 0, "kind", "height", "width", "seed");
    bool pier = recipe_is(ONE_OF(&b, "kind", "pier", PIERS), "pier"); double high = above(&b, "height", 5.), wide = above(&b, "width", high * (pier ? 0.20 : 0.24));
    return carved(&b, pier ? "pier" : "pinnacle", d3(wide, wide, high), 1, 1, 0.8, 60., 0);
}
CALL(world_tower) {
    UNUSED_;
    OPTIONS(b, "world.tower", 0, "height", "width", "sides", "roof", "storeys", "root", "lit", "point", "seed");
    double high = above(&b, "height", 30.), wide = above(&b, "width", high * 0.22);
    if (!among(high / wide, 1., 40.) || high > 1500.) star_fail(s, "%s: %g high and %g wide; 1 to 40 times as high as wide, 1500 metres at most", call_what(&b, "height"), high, wide);
    uint32_t round_ = counted(&b, "sides", 8, 4, 24), storeys = counted(&b, "storeys", 0, 0, 40);
    return built(&b, "tower", d3(wide, wide, high), round_, storeys, high * 0.03, 1., NULL);
}
CALL(world_castle) {
    UNUSED_;
    OPTIONS(b, "world.castle", 0, "height", "width", "length", "towers", "roof", "on", "root", "lit", "point", "seed");
    double high = above(&b, "height", 110.); bool rock = has(&b, "on") && !has(&b, "width"); double wide = rock ? 0. : above(&b, "width", high), far = rock && !has(&b, "length") ? 0. : above(&b, "length", rock ? high : wide * 0.85);
    if ((!rock && !among(high / least(wide, far), 0.4, 6.)) || !among(high, 8., 1500.)) star_fail(s, "%s: %g high on %g by %g; 8 to 1500 metres, and 0.4 to 6 times as high as its narrower side", call_what(&b, "height"), high, wide, far);
    RShapeMay on = has(&b, "on") && !BAD ? NEW(RShape, call_shape(s, got(&b, "on"), call_what(&b, "on"))) : NULL;
    return built(&b, "castle", d3(wide, far, high), counted(&b, "towers", 28, 8, 90), 0, high * 0.03, 1., on);
}
/// `powi`: as the compiler's own multiplies it out.
static double raised(double x, uint32_t n) { double o = 1.; for (;; x *= x) { if (n & 1) o *= x; if (!(n >>= 1)) return o; } }
CALL(world_aqueduct) {
    UNUSED_;
    OPTIONS(b, "world.aqueduct", 0, "length", "height", "width", "arches", "tiers", "point", "root", "seed");
    double far = above(&b, "length", 120.), high = above(&b, "height", far * 0.25), rows = 0.; uint32_t tiers = counted(&b, "tiers", high > 24. ? 2 : 1, 1, 4);
    if (BAD) return WRONG_;
    for (uint32_t k = 0; k < tiers; k++) rows += raised(0.62, k);
    double row = 1. / rows * high; uint32_t arches = counted(&b, "arches", call_whole(round(far / (row * 0.62)), 1., 200.), 1, 200); double bay = far / arches;
    if (far > 5000.) star_fail(s, "%s is up to 5000 metres, not %g", call_what(&b, "length"), far);
    if (row < bay * 0.42) star_fail(s, "%s: arches %s metres wide do not fit under %s metres; more arches=, fewer tiers= or a larger height=", call_what(&b, "arches"), call_say(s, "%.1f", bay), call_say(s, "%.1f", row));
    double wide = above(&b, "width", most(bay * 0.34, 1.2));
    return built(&b, "aqueduct", d3(far, wide, high), arches, tiers, high * 0.08, 0.5, NULL);
}
CALL(world_paving) {
    UNUSED_;
    static const char *const PAVINGS[] = {"rings", "squares", "flags"};
    OPTIONS(b, "world.paving", 0, "length", "width", "kind", "drains", "slab", "line", "thick", "age", "seed");
    RPaving p = {0}; double x = above(&b, "length", 10.), y = above(&b, "width", x);
    p.slab = above(&b, "slab", 1.1); p.line = above(&b, "line", p.slab * 0.075); p.size = d3(x, y, above(&b, "thick", p.slab * 0.14));
    if (BAD) return WRONG_;
    double many = x * y / (p.slab * p.slab);
    if (most(x, y) > 1000. || many > 60000.) star_fail(s, "%s: %g by %g metres of slabs %g long is %s stones; at most 60000: make them larger, or lay a piece and put it often", call_what(&b, "length"), x, y, p.slab, call_say(s, "%.0f", many));
    if (least(x, y) < p.slab * 1.5 || p.line > p.slab * 0.4) star_fail(s, "%s: a floor %g by %g has no room for slabs of %g with lines of %g", call_what(&b, "slab"), x, y, p.slab, p.line);
    p.kind = ONE_OF(&b, "kind", "rings", PAVINGS); p.drains = counted(&b, "drains", 1, 0, 64); p.age = call_share(&b, "age", 0.35); p.seed = call_seeded(&b);
    return kit(s, (RGrownKind){.is = GROWN_KIND_PAVING, .paving = p}, ENDED("Stone", "Inlay", "Mortar", "Drain"));
}
CALL(world_kit) { UNUSED_; return call_kit(s, any(s, a[0], "world.kit()", 0)); }

/// Whether "glass" is in a name, in letters of any size.
static bool glassy(Star *s, Text name) { Text t = star_lower(s, name); for (size_t i = 0; i + 5 <= t.n; i++) if (!memcmp(t.p + i, "glass", 5)) return true; return false; }
CALL(world_ruin) {
    UNUSED_;
    OPTIONS(b, "world.ruin", 1, "of", "gone", "seed", "bites", "tilt", "sunk", "rubble", "stone");
    CallKit k = any(s, got(&b, "of"), call_what(&b, "of"), 0), o = {0}; RRuin r = {.gone = call_share(&b, "gone", 0.35)}; Val v = got(&b, "tilt");
    if (given(v)) { if (numeric(v)) { double x = num(s, v, call_what(&b, "tilt")); r.tilt = (D2){{x, x * 0.4}}; } else r.tilt = vec2(s, v, call_what(&b, "tilt")); }
    if (!among(r.tilt.c[0], -90., 90.) || !among(r.tilt.c[1], -90., 90.)) star_fail(s, "%s is degrees about x and y, -90 to 90, not %t", call_what(&b, "tilt"), show(s, recipe_way_D2(), &r.tilt));
    r.stone = above(&b, "stone", 0.42); r.sunk = real(&b, "sunk", 0.); r.rubble = real(&b, "rubble", 1.);
    if (!among(r.rubble, 0., 20.)) star_fail(s, "%s is 0 for none, 1 for a usual lot, at most 20; not %g", call_what(&b, "rubble"), r.rubble);
    if (!among(r.sunk, 0., 1000.)) star_fail(s, "%s is metres of it in the ground, not %g", call_what(&b, "sunk"), r.sunk);
    if (BAD) return WRONG_;
    const CallPart *heap = part_named(&k, T("Carved"));
    if (!heap) heap = part_named(&k, T("Stone"));
    r.heap = heap ? (uint8_t)(heap - k.parts.p) : 0;
    for (size_t i = 0; i < k.parts.n; i++) { ADD(r.of, k.parts.p[i].shape); ADD(r.brittle, glassy(s, k.parts.p[i].name)); }
    r.seed = call_seeded(&b); r.bites = counted(&b, "bites", (uint32_t)round(r.gone * 6.), 0, 60);
    RGrownKind what = {.is = GROWN_KIND_RUIN, .ruin = r};
    if (BAD) return WRONG_;
    for (size_t i = 0; i < k.parts.n; i++) ADD(o.parts, (CallPart){k.parts.p[i].name, grown_of(s, &what, (uint8_t)i)});
    return call_kit(s, o);
}

// ---- walls, arches, columns, stairs
static const char *const ROOFS[] = {"slate", "shingle", "clay"};
CALL(world_wall) {
    UNUSED_;
    static const char *const WALLS[] = {"ashlar", "rubble", "brick", "timber", "planks", "plaster"}; static const double THICK[] = {0.45, 0.45, 0.24, 0.18, 0.07, 0.25};
    OPTIONS(b, "world.wall", 0, "kind", "length", "height", "thick", "door", "window", "arch", "gable", "age", "seed");
    Text kind = ONE_OF(&b, "kind", "ashlar", WALLS); size_t at = 0; double l = above(&b, "length", 4.), h = above(&b, "height", 3.); RReal4s open = {0};
    if (BAD) return WRONG_;
    while (!recipe_is(kind, WALLS[at])) at++;
    double thick = above(&b, "thick", THICK[at]); bool round_ = flag(&b, "arch", false);
    const RReal4 usual[2] = {{{l / 2., least(l * 0.5, 1.1), least(h * 0.8, 2.1), 0.}}, {{l / 2., least(l * 0.4, 0.9), least(h * 0.45, 1.2), least(h * 0.34, 1.)}}};
    for (int i = 0; i < 2 && !BAD; i++) {
        const char *name = i ? "window" : "door"; Val v = got(&b, name); const char *what = call_what(&b, name); const Val *p; size_t n = 0;
        if (!given(v)) continue;
        if (v.kind == V_BOOL) { if (v.b) ADD(open, usual[i]); continue; }
        if (!star_a_list(s, v, what, &p, &n)) return WRONG_;
        if (!n || numeric(p[0])) { p = &v; n = 1; }
        for (size_t j = 0; j < n && !BAD; j++) {
            RReal4 o = usual[i]; bool fine; size_t many = numbers(s, p[j], what, o.c, 4, &fine);
            if (!many || many > 4 || !fine) star_fail(s, "%s is True, or (x of its middle, width, height%s), or a list of them", what, i ? ", sill height" : "");
            ADD(open, o);
        }
    }
    for (size_t i = 0; i < open.n; i++) {
        const double *o = open.p[i].c; double x = o[0], w = o[1], oh = o[2], z = o[3];
        if (w < 0.05 || oh < 0.05 || z < 0. || x - w / 2. < 0.05 || x + w / 2. > l - 0.05 || z + oh > h - 0.05) star_fail(s, "world.wall(): an opening %g wide and %g high at x = %g, %g up, does not fit in a wall %g by %g", w, oh, x, z, l, h);
    }
    double gable = real(&b, "gable", 0.);
    if (!among(gable, 0., 100.)) star_fail(s, "%s is how high its gable stands over its corners, not %g", call_what(&b, "gable"), gable);
    return building(&b, "wall", kind, d3(l, thick, h + gable), open, round_, true, 0);
}
CALL(world_arch) {
    UNUSED_;
    OPTIONS(b, "world.arch", 0, "width", "height", "thick", "age", "seed");
    double w = above(&b, "width", 3.), t = above(&b, "thick", w * 0.22), h = above(&b, "height", w * 1.2);
    return building(&b, "arch", T("stone"), d3(w, t, h), (RReal4s){0}, true, true, 0);
}
static uint32_t up_to(uint32_t n, uint32_t top) { return n < top ? n : top; }
CALL(world_column) {
    UNUSED_;
    static const char *const COLUMNS[] = {"doric", "tuscan", "square", "twisted"};
    OPTIONS(b, "world.column", 0, "kind", "height", "width", "flutes", "age", "seed");
    Text kind = ONE_OF(&b, "kind", "doric", COLUMNS); double h = above(&b, "height", 4.), w = above(&b, "width", h * (recipe_is(kind, "square") ? 0.16 : 0.21));
    return building(&b, "column", kind, d3(w, w, h), (RReal4s){0}, false, true, up_to(count(&b, "flutes", 0, 0), 64));
}
CALL(world_stairs) {
    UNUSED_;
    static const char *const STAIRS[] = {"stone", "wood", "spiral"};
    OPTIONS(b, "world.stairs", 0, "kind", "height", "width", "run", "steps", "age", "seed");
    Text kind = ONE_OF(&b, "kind", "stone", STAIRS); bool spiral = recipe_is(kind, "spiral"); double h = above(&b, "height", 1.4), w = above(&b, "width", spiral ? 2.2 : 1.6), run = spiral ? w : above(&b, "run", h * 1.6);
    return building(&b, "stairs", kind, d3(w, run, h), (RReal4s){0}, false, true, up_to(count(&b, "steps", 0, 0), 400));
}
CALL(world_roof) {
    UNUSED_;
    OPTIONS(b, "world.roof", 0, "kind", "length", "span", "height", "age", "seed");
    Text kind = ONE_OF(&b, "kind", "slate", ROOFS); double span = above(&b, "span", 4.), l = above(&b, "length", 4.), h = above(&b, "height", span * (recipe_is(kind, "clay") ? 0.28 : 0.46));
    return building(&b, "roof", kind, d3(l, span, h), (RReal4s){0}, false, true, 0);
}
CALL(world_floor) {
    UNUSED_;
    static const char *const FLOORS[] = {"flagstone", "cobble", "planks"};
    OPTIONS(b, "world.floor", 0, "kind", "length", "width", "thick", "age", "seed");
    Text kind = ONE_OF(&b, "kind", "flagstone", FLOORS); double l = above(&b, "length", 4.), t = above(&b, "thick", recipe_is(kind, "planks") ? 0.03 : 0.08), w = above(&b, "width", l);
    return building(&b, "floor", kind, d3(l, w, t), (RReal4s){0}, false, true, 0);
}
CALL(world_fence) {
    UNUSED_;
    static const char *const FENCES[] = {"picket", "rail", "iron", "chainlink", "barbed"};
    OPTIONS(b, "world.fence", 0, "kind", "length", "height", "thick", "rails", "end", "age", "seed");
    Text kind = ONE_OF(&b, "kind", "picket", FENCES); bool iron = recipe_is(kind, "iron"), rail = recipe_is(kind, "rail"), net = recipe_is(kind, "chainlink"), wire = net || recipe_is(kind, "barbed");
    double h = above(&b, "height", iron ? 1.6 : net ? 2.1 : rail || wire ? 1.2 : 1.05), t = above(&b, "thick", iron || wire ? 0.05 : rail ? 0.17 : 0.11), l = above(&b, "length", 4.); bool end = flag(&b, "end", true);
    return building(&b, "fence", kind, d3(l, t, h), (RReal4s){0}, false, end, up_to(count(&b, "rails", net ? 3 : 0, 0), 8));
}

// ---- houses and what stands about them
CALL(world_house) {
    UNUSED_;
    static const char *const HOUSES[] = {"timber", "stone", "brick", "plaster"}, *const FRONTS[] = {"gable", "eaves"}, *const MATS[] = {"Beams", "Glass", "Lamp", "Iron", "Clay", "Stone", "Room", "Curtain"};
    OPTIONS(b, "world.house", 0, "kind", "width", "depth", "storeys", "height", "roof", "front", "ridge", "jetty", "lit", "shop", "age", "seed");
    RHouse h = {.kind = ONE_OF(&b, "kind", "timber", HOUSES)};
    h.front = ONE_OF(&b, "front", "gable", FRONTS);
    h.size.c[0] = ranged(&b, "width", 5.6, 2.8, 40., "metres,"); h.size.c[1] = ranged(&b, "depth", 8., 2.8, 40., "metres,"); h.size.c[2] = ranged(&b, "height", 2.7, 2.2, 6., "metres from floor to floor,");
    h.storeys = counted(&b, "storeys", 3, 1, 8);
    double span = h.size.c[recipe_is(h.front, "gable") ? 0 : 1];
    h.jetty = ranged(&b, "jetty", recipe_is(h.kind, "timber") ? 0.42 : 0., 0., 1.5, "metres,"); h.ridge = ranged(&b, "ridge", least(span * 0.72, 7.), 0.3, 30., "metres,");
    h.roof = ONE_OF(&b, "roof", recipe_is(h.kind, "brick") || recipe_is(h.kind, "plaster") ? "clay" : "slate", ROOFS);
    h.lit = call_share(&b, "lit", 0.); h.shop = flag(&b, "shop", false); h.age = call_share(&b, "age", 0.2); h.seed = call_seeded(&b);
    if (h.age > 0.3) star_fail(s, "%s is up to .3: a house that somebody lives in; world.ruin(world.house(..)) is what is left of one", call_what(&b, "age"));
    if (BAD) return WRONG_;
    h.age = least(h.age, 0.29);
    CallPieces p = call_house(store(s)->m, &h); CallLots all = {0};
    for (size_t i = 0; i < p.n; i++) {
        const RKit *k = &p.p[i].kit; const char *const *names = call_kit_mats(k->what, k->kind); RGrownKind what = {.is = GROWN_KIND_KIT, .kit = *k};
        for (uint8_t j = 0; names[j]; j++) call_lot(s, &all, call_house_mat(&h, k, names[j]), solid_of(s, (RSolid){.is = SOLID_MOVED, .moved = {grown_of(s, &what, j), p.p[i].xf}}));
    }
    RGrownKind what = {.is = GROWN_KIND_HOUSE, .house = h};
    for (uint8_t i = 0; i < COUNT(MATS); i++) if (h.lit > 0. || (i != 2 && i != 6 && i != 7)) call_lot(s, &all, recipe_words(MATS[i]), grown_of(s, &what, i));
    return call_kit(s, call_joined(s, &all));
}
/// src/world/prop.rs `mats`.
static const char *const *prop_mats(Text what) {
    static const char *const BOOK[] = {"Leather", "Paper", NULL}, *const BOTTLE[] = {"Glass", "Cork", NULL}, *const POT[] = {"Clay", NULL}, *const LADDER[] = {"Wood", NULL}, *const SACK[] = {"Sack", "Rope", NULL}, *const TENT[] = {"Canvas", "Rope", "Wood", NULL},
        *const LAMP[] = {"Iron", "Glass", "Lamp", NULL}, *const SIGN[] = {"Board", "Iron", "Neon", NULL}, *const POST[] = {"Wood", "Paint", NULL}, *const REST[] = {"Wood", "Iron", NULL};
    static const struct { const char *what; const char *const *of; } ALL[] = {{"book", BOOK}, {"bottle", BOTTLE}, {"pot", POT}, {"ladder", LADDER}, {"sack", SACK}, {"tent", TENT}, {"lamp", LAMP}, {"sign", SIGN}, {"signpost", POST}};
    for (size_t i = 0; i < COUNT(ALL); i++) if (recipe_is(what, ALL[i].what)) return ALL[i].of;
    return REST;
}
CALL(world_goods) {
    UNUSED_;
    OPTIONS(b, "world.goods", 0, "width", "depth", "height", "seed");
    D3 size; CallLots all = {0};
    size.c[0] = ranged(&b, "width", 2.4, 0.6, 30., "metres,"); size.c[1] = ranged(&b, "depth", 1.3, 0.5, 6., "metres,"); size.c[2] = ranged(&b, "height", 1.6, 0.5, 4., "metres,");
    uint64_t seed = call_seeded(&b);
    if (BAD) return WRONG_;
    CallGoods g = call_goods(store(s)->m, size, seed);
    for (size_t i = 0; i < g.n; i++) {
        const char *const *names = prop_mats(g.p[i].prop.what); RGrownKind what = {.is = GROWN_KIND_PROP, .prop = g.p[i].prop};
        for (uint8_t j = 0; names[j]; j++) call_lot(s, &all, recipe_words(names[j]), solid_of(s, (RSolid){.is = SOLID_MOVED, .moved = {grown_of(s, &what, j), g.p[i].xf}}));
    }
    return call_kit(s, call_joined(s, &all));
}
CALL(world_sign) {
    UNUSED_;
    OPTIONS(b, "world.sign", 1, "word", "width", "height", "depth", "seed", "post");
    RProp p = {.what = T("sign"), .age = 0.2}; Text word = text(&b, "word", "BAR"); size_t n = 0; bool fine = true, some = false;
    if (BAD) return WRONG_;
    word = star_upper(s, word);
    if (has(&b, "post")) {
        // Boards on a post where ways part, a word on each.
        size_t boards = 1, letters = 0, longest = 0; bool good = true;
        for (size_t i = 0; i < word.n; i++) { const char c = word.p[i]; if (c == '|') { good &= letters > 0; boards++; letters = 0; continue; } letters++; longest = letters > longest ? letters : longest; good &= (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (c && strchr(" -.!", c)); }
        if (!good || !letters || boards > 6 || longest > 16) STOP("%s of a sign on a post is 1 to 6 words with a | between them, each 1 to 16 letters A to Z, numbers, - . or !, not %q", call_what(&b, "word"), word);
        if (has(&b, "width") || has(&b, "depth")) STOP("world.sign() post= stands on a post: its boards are as long as their words; height= is one board's");
        p.what = T("signpost"); p.kind = word; p.size = d3(0., ranged(&b, "height", 0.2, 0.1, 0.6, "metres,"), ranged(&b, "post", 2.5, 1., 8., "metres high,")); p.seed = call_seeded(&b);
        if (p.size.c[2] < (double)boards * (p.size.c[1] + 0.05) + 0.5) STOP("%s: %i boards need a higher post", call_what(&b, "post"), (int64_t)boards);
        return kit(s, (RGrownKind){.is = GROWN_KIND_PROP, .prop = p}, prop_mats(p.what));
    }
    for (size_t i = 0; i < word.n; i++) {
        char c = word.p[i];
        n += (c & 0xC0) != 0x80;                    // letters, not bytes
        some |= c != ' ';
        fine &= (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (c && strchr(" -.!", c));
    }
    if (n > 16 || !fine || !some) STOP("%s is 1 to 16 letters A to Z, numbers, - . or !, not %q", call_what(&b, "word"), word);
    p.kind = word; p.size.c[2] = ranged(&b, "height", 0.62, 0.2, 4., "metres,"); p.size.c[0] = ranged(&b, "width", p.size.c[2] * (0.42 * (double)n + 0.55), 0.2, 16., "metres,"); p.size.c[1] = ranged(&b, "depth", 0.12, 0.04, 1., "metres,");
    p.seed = call_seeded(&b);
    return kit(s, (RGrownKind){.is = GROWN_KIND_PROP, .prop = p}, prop_mats(p.what));
}
CALL(world_prop) {
    UNUSED_;
    static const char *const PROPS[] = {"barrel", "crate", "chest", "bucket", "book", "bottle", "pot", "ladder", "sack", "cart", "tent", "lamp"}, *const BOTTLES[] = {"wine", "potion", "flask", "jug"}, *const POTS[] = {"jar", "amphora", "bowl", "vase", "urn"};
    // Its family: as large as such things are, and each a little otherwise. Round ones have one number for both sides.
    static const struct { const char *is; bool round; double size[3]; } USUAL[] = {{"barrel", true, {0.60, 0., 0.88}}, {"crate", false, {0.75, 0.6, 0.55}}, {"chest", false, {0.85, 0.5, 0.55}}, {"bucket", true, {0.30, 0., 0.34}}, {"book", false, {0.16, 0.235, 0.}}, {"sack", false, {0.46, 0.40, 0.64}},
        {"cart", false, {1.30, 2.5, 1.15}}, {"tent", false, {2.3, 2.5, 1.65}}, {"lamp", false, {0., 0., 3.9}}, {"ladder", false, {0.45, 0., 2.6}}, {"wine", true, {0.076, 0., 0.30}}, {"potion", true, {0.10, 0., 0.17}}, {"flask", true, {0.10, 0., 0.17}}, {"jug", true, {0.17, 0., 0.26}},
        {"amphora", true, {0.34, 0., 0.75}}, {"bowl", true, {0.26, 0., 0.11}}, {"vase", true, {0.24, 0., 0.42}}, {"urn", true, {0.24, 0., 0.42}}, {"jar", true, {0.30, 0., 0.34}}};
    OPTIONS(b, "world.prop", 1, "kind", "size", "style", "age", "seed");
    RProp p = {.what = ONE_OF(&b, "kind", "crate", PROPS)}; size_t k = 0;
    if (recipe_is(p.what, "bottle")) p.kind = ONE_OF(&b, "style", "wine", BOTTLES);
    else if (recipe_is(p.what, "pot")) p.kind = ONE_OF(&b, "style", "jar", POTS);
    else if (has(&b, "style")) star_fail(s, "%s is for a bottle or a pot; a %t has none", call_what(&b, "style"), p.what);
    p.seed = call_seeded(&b);
    if (BAD) return WRONG_;
    Text is = p.kind.n ? p.kind : p.what; CallDice d = call_dice(p.seed, 0xFA); D3 usual = {0};
    while (k + 1 < COUNT(USUAL) && !recipe_is(is, USUAL[k].is)) k++;
    for (int i = 0; i < 3; i++) {
        double x = USUAL[k].size[i];
        if (i == 1 && USUAL[k].round) usual.c[1] = usual.c[0];
        else if (x != 0.) usual.c[i] = call_about(&d, x, 0.08);
        else usual.c[i] = recipe_is(is, "book") ? call_from(&d, 0.022, 0.055) : recipe_is(is, "ladder") ? 0.06 : 0.46;
    }
    p.size = size_of(&b, usual); p.age = call_share(&b, "age", 0.2);
    return kit(s, (RGrownKind){.is = GROWN_KIND_PROP, .prop = p}, prop_mats(p.what));
}

static const Param OF[] = {{"of", P_ANY}};
const Native call_WORLDS[] = {TAKES("rock", world_rock), TAKES("terrain", world_terrain), TAKES("ground", call_ground), TAKES("water", world_water), TAKES("roads", call_roadwork), TAKES("falls", world_falls), TAKES("terraces", world_terraces), TAKES("tree", world_tree), TAKES("plant", world_plant), TAKES("ivy", world_ivy), TAKES("portal", world_portal),
    TAKES("window", world_window), TAKES("temple", world_temple), TAKES("tower", world_tower), TAKES("castle", world_castle), TAKES("aqueduct", world_aqueduct), TAKES("paving", world_paving), {"kit", world_kit, PARAMS(OF), NULL, NULL}, TAKES("pieces", snug_pieces), TAKES("ruin", world_ruin), TAKES("pier", world_pier),
    TAKES("wall", world_wall), TAKES("arch", world_arch), TAKES("column", world_column), TAKES("stairs", world_stairs), TAKES("house", world_house), TAKES("goods", world_goods), TAKES("sign", world_sign), TAKES("roof", world_roof), TAKES("floor", world_floor), TAKES("fence", world_fence), TAKES("prop", world_prop)};
const size_t call_N_WORLDS = COUNT(call_WORLDS);

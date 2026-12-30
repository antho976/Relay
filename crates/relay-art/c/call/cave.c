// cave.*: closed places one walks into. A cave or a mine is ways from spot to spot, told or drawn from a seed; a dungeon is a plan in letters
// (dungeon.c). Each makes its assets, puts them and says how one gets on in it. What comes of the ways is worked out in c/cave (CallHelp).
#include "call/in.h"
#include "call/house.h"

static const CallHelp *help(Star *s) { return store(s)->help; }
/// A room as a recipe says it: a spot with its name.
typedef struct { RCaveSpot spot; Text name; } Hall;
typedef struct { Text name; D3 at; } Named;
typedef struct { Named *p; size_t n, cap; } Nameds;
typedef struct { Text name; RCave cave; RTexts names; Nameds rooms; CallCavern told; } Cave;
static Text show_room(Star *s, Val v) { const Hall *r = v.host->of; return recipe_words(call_say(s, "cave.room(%g across)", r->spot.room)); }
static const HostType ROOM = {.name = "cave_room", .show = show_room};
static double ranged(Bound *b, const char *name, double usual, double lo, double hi) {
    const double v = real(b, name, usual);
    if (!among(v, lo, hi)) star_fail(b->s, "%s is from %g to %g, not %g", call_what(b, name), call_plain(lo), call_plain(hi), v);
    return v;
}
static bool file_name(Text t) { for (size_t i = 0; i < t.n; i++) { const char c = t.p[i]; if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_')) return false; } return t.n > 0; }

CALL(cave_room) {
    UNUSED_;
    OPTIONS(b, "cave.room", 1, "at", "across", "high", "sky", "name");
    Hall r = {.spot = {.at = three(&b, "at", d3(0., 0., 0.))}};
    r.spot.room = ranged(&b, "across", 9., 2.5, 40.); r.spot.tall = ranged(&b, "high", least(r.spot.room * 0.62, 9.), 2., 25.); r.spot.sky = ranged(&b, "sky", 0., 0., 12.); r.name = text(&b, "name", "");
    if (r.spot.sky > r.spot.room * 0.7) star_fail(s, "%s is how wide a hole goes up to the sky, at most 0.7 of the room, %g, not %g", call_what(&b, "sky"), r.spot.room * 0.7, r.spot.sky);
    return BAD ? WRONG_ : star_host(s, &ROOM, NEW(Hall, r));
}

Val call_dungeon(CALL_ARGS);                                     // crypt.c
// ---- the ways as they are said
typedef struct { bool mine; double wide, high; } Usual;
static void walked(Star *s, Val v, const Usual *u, Cave *c, bool open) {
    static const char WHAT[] = "`ways`, a list of ways, each a list of spots (x, y, z), cave.room(..) or \"out\" at an end that comes into the open,"; const Val *w, *p, *q; size_t n = 0, k = 0, j = 0;
    if (!star_a_list(s, v, WHAT, &w, &n)) return;
    if (n && !(star_a_list(s, w[0], WHAT, &p, &k) && k && !numeric(p[0]))) { star_forgive(s); w = &v; n = 1; }       // one way alone
    for (size_t i = 0; i < n && !BAD; i++) {
        RCaveWay way = {0};
        if (!star_a_list(s, w[i], WHAT, &p, &k)) return;
        for (size_t a = 0; a < k && !BAD; a++) {
            const Hall *r = held(p[a], &ROOM); RCaveSpot spot = {.wide = u->wide, .high = u->high};
            if (is_text(p[a])) {
                if (!recipe_is(said(p[a]), "out") || (a && a + 1 < k)) { star_fail(s, "a way's spots are places; the word \"out\" stands before the first or after the last of them, not %v", p[a]); return; }
                if (a) way.to = true; else way.from = true;
                continue;
            }
            if (r) { spot = r->spot; spot.wide = u->wide; spot.high = u->high; if (r->name.n) ADD(c->rooms, (Named){r->name, r->spot.at}); }
            else {
                double x[5] = {0., 0., 0., u->wide, u->high};
                if (!star_a_list(s, p[a], WHAT, &q, &j)) return;
                if (j < 3 || j > 5) { star_fail(s, "a spot on a way is (x, y, z), or (x, y, z, wide, high), not %v", p[a]); return; }
                star_a_vec(s, p[a], WHAT, x, j);
                spot.at = d3(x[0], x[1], x[2]); spot.wide = x[3]; spot.high = x[4];
                if (!BAD && (!among(spot.wide, 0.7, 20.) || !among(spot.high, 0.9, 20.))) star_fail(s, "a way is 0.7 to 20 metres wide and 0.9 to 20 high, not %g and %g", spot.wide, spot.high);
            }
            for (int g = 0; g < 3 && !BAD; g++) if (!among(spot.at.c[g], -2000., 2000.)) star_fail(s, "a spot of a cave lies within 2000 metres of the origin, not at %v", p[a]);
            ADD(way.spots, spot);
        }
        if (!BAD && way.spots.n < 2) { star_fail(s, "a way goes from one spot to another: it has two at least, not %i", (int64_t)way.spots.n); return; }
        for (size_t a = 0; a + 1 < way.spots.n && !BAD; a++) {
            const D3 x = way.spots.p[a].at, y = way.spots.p[a + 1].at; const double flat = hypot(y.c[0] - x.c[0], y.c[1] - x.c[1]), up = fabs(y.c[2] - x.c[2]);
            if (flat < 0.5) star_fail(s, "two spots of a way, (%g, %g, %g) and (%g, %g, %g), lie less than half a metre apart on the map; nobody walks straight up or down", x.c[0], x.c[1], x.c[2], y.c[0], y.c[1], y.c[2]);
            else if (up > flat) star_fail(s, "from (%g, %g, %g) to (%g, %g, %g) is steeper than 45 degrees, which nobody walks: at least %g metres on the map between them, not %g", x.c[0], x.c[1], x.c[2], y.c[0], y.c[1], y.c[2], up, flat);
        }
        ADD(c->cave.ways, way);
    }
    if (!BAD && !c->cave.ways.n) star_fail(s, "a cave has one way at least");
    // One gets into it somewhere: where nothing is said, at its first spot.
    bool out = false;
    for (size_t i = 0; i < c->cave.ways.n; i++) out |= c->cave.ways.p[i].from || c->cave.ways.p[i].to;
    if (!BAD && !out && open) AT(c->cave.ways, 0).from = true;
}

// ---- the ways drawn from a seed
static bool clear_of(const RCaveWays *all, const RCaveWay *own, D3 at, double by) {
    for (size_t w = 0; w <= all->n; w++) {
        const RCaveWay *q = w < all->n ? &all->p[w] : own;
        for (size_t i = 0; i + (w == all->n ? 1 : 0) < q->spots.n; i++) { const RCaveSpot *o = &q->spots.p[i]; if (hypot(o->at.c[0] - at.c[0], o->at.c[1] - at.c[1]) < by + most(o->room, o->wide) * 0.5) return false; }
    }
    return true;
}
/// One more spot after the last of `way`, about `far` on and `turn` degrees at most to a side.
static bool gone_on(Star *s, const Cave *c, RCaveWay *way, double *head, CallDice *d, const Usual *u, double far, double turn, double down, double room) {
    const D3 a = way->spots.p[way->spots.n - 1].at;
    for (int k = 0; k < 24; k++) {
        const double by = call_from(d, -turn, turn), l = far * call_from(d, 0.8, 1.25), h = *head + (by + (k > 11 ? (k % 2 ? 1. : -1.) * 45. : 0.)) * 0.017453292519943295; D3 to = d3(a.c[0] - sin(h) * l, a.c[1] + cos(h) * l, a.c[2] - l * down);
        if (!clear_of(&c->cave.ways, way, to, room * 0.5 + 3.5)) continue;
        RCaveSpot o = {.at = to, .wide = u->wide, .high = u->high, .room = room};
        if (!u->mine) { const double w = call_from(d, 0.72, 1.35), t = call_from(d, 0.85, 1.4); o.wide *= w; o.high *= t; }
        if (room > 0.) o.tall = u->mine ? least(room * 0.55, 4.2) : room * call_from(d, 0.52, 0.8);
        ADD(way->spots, o);
        *head = h;
        return true;
    }
    return false;
}
static void drawn(Star *s, Cave *c, const Usual *u, double long_, size_t rooms, size_t sides) {
    CallDice d = call_dice(c->cave.seed, u->mine ? 0x317E : 0xCA7E); RCaveWay main_ = {.from = true}; double head = 0., run = 0.; Reals heads = {0}; size_t made = 0;
    ADD(main_.spots, (RCaveSpot){.at = d3(0., 0., 0.), .wide = u->wide * (u->mine ? 1. : 1.5), .high = u->high * (u->mine ? 1. : 1.2)}); ADD(heads, 0.);
    const double each = u->mine ? 14. : 7.5; const size_t steps = call_whole(round(long_ / each), 2., 200.);
    for (size_t i = 0; i < steps && run < long_; i++) {
        const bool room = rooms && made < rooms && (i + 1) * (rooms + 1) / (steps + 1) > made; const double across = room ? u->mine ? call_from(&d, 5.5, 7.5) : call_from(&d, 8., 14.) : 0.;
        if (!gone_on(s, c, &main_, &head, &d, u, room && !u->mine ? each * 1.35 : each, u->mine ? 0. : 38., u->mine ? 0.012 : call_from(&d, 0.02, 0.20), across)) break;
        made += room;
        ADD(heads, head); run += each;
    }
    ADD(c->cave.ways, main_);
    // Side ways: blind, or to a small room of their own.
    for (size_t i = 0; i < sides; i++) {
        const size_t n = main_.spots.n, at = 1 + (i * 2 + 1) * (n - 1) / (sides * 2 + 1); RCaveWay side = {0}; double h = heads.p[at < n ? at : n - 1] + ((i % 2) ? -1. : 1.) * (u->mine ? 90. : call_from(&d, 60., 100.)) * 0.017453292519943295; RCaveSpot from = main_.spots.p[at < n ? at : n - 1];
        from.room = 0.; from.wide = u->wide * (u->mine ? 0.92 : 0.85); from.high = u->high * 0.95; from.sky = 0.;
        ADD(side.spots, from);
        const double end = !u->mine && i % 2 == 0 ? call_from(&d, 5., 7.) : 0.;
        const bool a = gone_on(s, c, &side, &h, &d, u, u->mine ? 11. : most(main_.spots.p[at < n ? at : n - 1].room * 0.5 + 5., 8.), u->mine ? 0. : 15., u->mine ? 0. : 0.05, 0.);
        if (a) (void)gone_on(s, c, &side, &h, &d, u, u->mine ? 9. : 7., u->mine ? 0. : 30., u->mine ? 0. : 0.08, end);
        if (side.spots.n > 1) ADD(c->cave.ways, side);
    }
}

// ---- made
static RShape shape_of(Star *s, const RCave *c, uint8_t part) { return solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_GROWN, .grown = {.what = {.is = GROWN_KIND_CAVE, .cave = NEW(RCave, *c)}, .part = part}})}); }
static const char *const MATS[] = {"Rock", "Dripstone", "Wood", "Iron", "Glass", "Lamp", "Water"};
static void hung(Star *s, Text name, const char *kind, D3 at, double yaw) { ADD(store(s)->recipe.placed, ((RPlaced){.mesh = name, .at = at, .rot = d3(0., 0., yaw), .kind = recipe_words(kind), .props = {.kind = JSON_OBJECT}, .span = here(s)})); }
static void asset(Star *s, Cave *c, Text name, const RCave *of, uint32_t parts, RCollide collide) {
    RAssetRecipe one = {.name = name, .span = here(s)}; RDone d = {.collide = collide, .ao = 0., .sharp = 50.}; RAssetRecipes *all = &store(s)->recipe.assets;
    if (call_taken(s, name)) { star_fail(s, "there is an asset %q already: give this cave another name", name); return; }
    for (uint8_t i = 0; i < COUNT(MATS); i++) if (parts >> i & 1) { const RShape shape = shape_of(s, of, i); ADD(one.parts, (RPart){.shape = shape, .mat = recipe_words(MATS[i]), .xf = xf_none(), .uv = recipe_uv(&shape), .uvscale = 1., .span = here(s)}); }
    ADD(d.lods, 0.);
    one.done = NEW(RDone, d);
    ADD(*all, one);
    ADD(c->names, name);
}
static void warn(Star *s, const char *message, const char *fix) { ADD(store(s)->recipe.warnings, (RWarning){here(s), recipe_words(message), recipe_words(fix)}); }
static const HostType CAVE;
static Val finish(Star *s, Cave *c) {
    if (BAD) return WRONG_;
    if (!help(s)->cavern) return call_later(s, "cave");
    help(s)->cavern(s, &c->cave, &c->told);
    if (BAD) return WRONG_;
    const CallCavern *t = &c->told;
    if (t->parts.n > 400) STOP("that cave comes to %i pieces, and 400 is the most: a larger piece=, or shorter ways", (int64_t)t->parts.n);
    if (t->high < 1.8) warn(s, call_say(s, "at (%.1f, %.1f, %.1f) %.*s is %.2f m high: a grown one has to stoop", t->low.c[0], t->low.c[1], t->low.c[2], (int)c->name.n, c->name.p, t->high), "a spot there says how high the way is: (x, y, z, wide, high)");
    if (t->wide < 0.75) warn(s, call_say(s, "at (%.1f, %.1f, %.1f) %.*s is %.2f m wide: a body 0.7 m across does not get through", t->narrow.c[0], t->narrow.c[1], t->narrow.c[2], (int)c->name.n, c->name.p, t->wide), "a spot there says how wide the way is: (x, y, z, wide, high)");
    for (size_t i = 0; i < t->parts.n && !BAD; i++) {
        RCave one = c->cave;
        one.piece = (uint32_t)i;
        asset(s, c, recipe_words(call_say(s, "SM_%.*s_%02zu", (int)c->name.n, c->name.p, i + 1)), &one, t->parts.p[i], (RCollide){.is = COLLIDE_MESH});
        if (!BAD) hung(s, c->names.p[i], "Static", d3(0., 0., 0.), 0.);
    }
    if (t->water && !BAD) asset(s, c, recipe_words(call_say(s, "SM_%.*s_Water", (int)c->name.n, c->name.p)), &c->cave, 1u << 6, (RCollide){.is = COLLIDE_NO});
    if (t->water && !BAD) hung(s, c->names.p[c->names.n - 1], "Water", d3(0., 0., 0.), 0.);
    // Its lanterns are one asset, hung wherever there is one.
    if (t->lamps.n && !BAD) {
        const RCave one = {.what = recipe_words("lantern"), .long_ = c->cave.long_, .cell = c->cave.cell};
        asset(s, c, recipe_words(call_say(s, "SM_%.*s_Lantern", (int)c->name.n, c->name.p)), &one, 1u << 3 | 1u << 4 | 1u << 5, (RCollide){.is = COLLIDE_NO});
        for (size_t i = 0; i < t->lamps.n && !BAD; i++) { const D3 p = t->lamps.p[i], w = t->ways.p[i]; hung(s, c->names.p[c->names.n - 1], "Static", d3(p.c[0], p.c[1], p.c[2] + 0.23 /* CAVERN_HOOK */), atan2(w.c[1], w.c[0]) * 57.29577951308232); }
    }
    return BAD ? WRONG_ : star_host(s, &CAVE, NEW(Cave, *c));
}
static bool begun(Bound *b, Cave *c, const char *what) {
    Star *s = b->s;
    c->name = text(b, "name", "");
    if (!BAD && !file_name(c->name)) star_fail(s, "%s is a file name: letters, digits and _, not %q", call_what(b, "name"), c->name);
    c->cave.what = recipe_words(what); c->cave.seed = call_seeded(b);
    c->cave.long_ = ranged(b, "piece", 14., 5., 60.); c->cave.cell = ranged(b, "fine", 0.10, 0.05, 0.4);
    return !BAD;
}
CALL(cave_natural) {
    UNUSED_;
    OPTIONS(b, "cave.natural", 1, "name", "ways", "open", "seed", "long", "rooms", "sides", "wide", "high", "rough", "drip", "water", "pools", "piece", "fine");
    Cave c = {0};
    if (!begun(&b, &c, "cave")) return WRONG_;
    const Usual u = {false, ranged(&b, "wide", 2.6, 0.9, 12.), ranged(&b, "high", 2.8, 1.2, 12.)};
    c.cave.rough = call_share(&b, "rough", 0.5); c.cave.drip = call_share(&b, "drip", 0.6); c.cave.pools = call_share(&b, "pools", 0.5);
    if (has(&b, "water")) c.cave.water = (RRealOpt){true, real(&b, "water", 0.)};
    if (BAD) return WRONG_;
    if (has(&b, "ways")) walked(s, got(&b, "ways"), &u, &c, flag(&b, "open", true)); else drawn(s, &c, &u, ranged(&b, "long", 55., 15., 600.), count(&b, "rooms", 2, 0), count(&b, "sides", 2, 0));
    return finish(s, &c);
}
CALL(cave_mine) {
    UNUSED_;
    OPTIONS(b, "cave.mine", 1, "name", "ways", "open", "seed", "long", "rooms", "sides", "wide", "high", "rough", "props", "rails", "lamps", "water", "piece", "fine");
    Cave c = {0};
    if (!begun(&b, &c, "mine")) return WRONG_;
    const Usual u = {true, ranged(&b, "wide", 2.6, 1.4, 8.), ranged(&b, "high", 2.5, 1.6, 6.)};
    c.cave.rough = call_share(&b, "rough", 0.5); c.cave.props = ranged(&b, "props", 1.8, 0., 12.); c.cave.rails = flag(&b, "rails", true); c.cave.lamps = ranged(&b, "lamps", 9., 0., 100.);
    if (has(&b, "water")) c.cave.water = (RRealOpt){true, real(&b, "water", 0.)};
    if (BAD) return WRONG_;
    if (has(&b, "ways")) walked(s, got(&b, "ways"), &u, &c, flag(&b, "open", true)); else drawn(s, &c, &u, ranged(&b, "long", 60., 15., 600.), count(&b, "rooms", 1, 0), count(&b, "sides", 3, 0));
    return finish(s, &c);
}

// ---- what is asked of one
static Val triple(Star *s, D3 v) { return star_tuple(s, (const Val[]){star_num(v.c[0]), star_num(v.c[1]), star_num(v.c[2])}, 3); }
static Val triples(Star *s, const D3s *l) { Val *v = star_room(s, (l->n + 1) * sizeof *v); for (size_t i = 0; i < l->n; i++) v[i] = triple(s, l->p[i]); return star_list(s, v, l->n); }
static Text show_cave(Star *s, Val v) { const Cave *c = v.host->of; return recipe_words(call_say(s, "cave(%.*s, %zu pieces)", (int)c->name.n, c->name.p, c->names.n)); }
static Val attr_cave(Star *s, Val v, Text name) {
    const Cave *c = v.host->of; const CallCavern *t = &c->told;
    if (recipe_is(name, "names")) { Val *p = star_room(s, (c->names.n + 1) * sizeof *p); for (size_t i = 0; i < c->names.n; i++) p[i] = star_text(s, c->names.p[i]); return star_list(s, p, c->names.n); }
    if (recipe_is(name, "lamps")) return triples(s, &t->lamps);
    if (recipe_is(name, "ends")) return triples(s, &t->ends);
    if (recipe_is(name, "spots")) { Val *p = star_room(s, (c->cave.ways.n + 1) * sizeof *p); for (size_t i = 0; i < c->cave.ways.n; i++) { D3s l = {0}; for (size_t k = 0; k < c->cave.ways.p[i].spots.n; k++) ADD(l, c->cave.ways.p[i].spots.p[k].at); p[i] = triples(s, &l); } return star_list(s, p, c->cave.ways.n); }
    if (recipe_is(name, "walk")) {
        Val o = star_dict(s);
        const struct { const char *k; Val v; } ALL[] = {{"high", star_num(t->high)}, {"low", triple(s, t->low)}, {"wide", star_num(t->wide)}, {"narrow", triple(s, t->narrow)}, {"steep", star_num(t->steep)}, {"steepest", triple(s, t->steepest)}, {"long", star_num(t->length)}, {"drop", star_num(t->drop)}, {"ends", triples(s, &t->ends)}};
        for (size_t i = 0; i < COUNT(ALL); i++) star_put(s, o, star_text(s, recipe_words(ALL[i].k)), ALL[i].v);
        return o;
    }
    return (Val){0};
}
CALL(cave_at) {
    UNUSED_;
    const Cave *c = self.host->of; const Text n = said(a[0]); const char *all = "";
    for (size_t i = 0; i < c->rooms.n; i++) if (recipe_alike(c->rooms.p[i].name, n)) return triple(s, c->rooms.p[i].at);
    for (size_t i = 0; i < c->rooms.n; i++) all = call_say(s, "%s%s%.*s", all, i ? ", " : "", (int)c->rooms.p[i].name.n, c->rooms.p[i].name.p);
    STOP("at(): no room is named %v; there is %s", a[0], c->rooms.n ? all : "none with a name: cave.room(.., name=\"hall\")");
}
static const Param NAME[] = {{"name", P_ANY}};
static const Native ON_CAVE[] = {{"at", cave_at, PARAMS(NAME), NULL, NULL}};
static const HostType CAVE = {.name = "cave", .methods = ON_CAVE, .n = COUNT(ON_CAVE), .attr = attr_cave, .show = show_cave};

const Native call_CAVES[] = {TAKES("natural", cave_natural), TAKES("mine", cave_mine), TAKES("dungeon", call_dungeon), TAKES("room", cave_room)};
const size_t call_N_CAVES = COUNT(call_CAVES);

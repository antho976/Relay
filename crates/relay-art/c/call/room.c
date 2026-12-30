// src/star_room.rs: furniture, the pieces of rooms and whole rooms; and `forge.vehicle` of src/star_vehicle.rs. What a piece is made of is worked
// out where its boards are cut, and handed in (CallHelp).
#include "call/in.h"
#include "vehicle/railway.h"

static const CallHelp *help(Star *s) { return store(s)->help; }
typedef struct { RRoomPiece piece; CallLooks looks; } Piece;
typedef CallStood Stood;
typedef CallSet Set;
static const HostType PIECE, SET;

static const char *const STYLES[] = {"medieval", "modern", "worn", "scifi"}, *const DETAIL[] = {"high", "mid", "low"};
static const double THICK = 0.24;                                                       // of a wall

static size_t spot(Text t, const char *const *all, size_t n) { size_t i = 0; while (i < n && !recipe_is(t, all[i])) i++; return i; }
#define SPOT_IN(t, list) spot(t, list, COUNT(list))
/// The one of `all` that is said, by its place there.
static size_t one_of(Bound *b, const char *name, const char *usual, const char *const *all, size_t n) {
    Star *s = b->s; Text v = text(b, name, usual); size_t i = spot(v, all, n);
    if (i < n) return i;
    if (BAD) return 0;
    const char *near = star_nearest(s, v, all, n);
    if (near) star_fail(s, "%s is one of %t, not %q; did you mean %q?", call_what(b, name), call_listed(s, all, n), v, recipe_words(near)); else star_fail(s, "%s is one of %t, not %q", call_what(b, name), call_listed(s, all, n), v);
    return 0;
}
#define ONE_OF(b, name, usual, list) list[one_of(b, name, usual, list, COUNT(list))]
static double ranged(Bound *b, const char *name, double usual, double lo, double hi) {
    double v = real(b, name, usual);
    if (!among(v, lo, hi)) star_fail(b->s, "%s is from %g to %g, not %g", call_what(b, name), call_plain(lo), call_plain(hi), v);
    return v;
}

// ---- how large a piece usually is: the first line whose words fit; NULL fits all
typedef struct { const char *what, *kind, *style; double size[3]; } Usual;
static const Usual USUAL[] = {
    {"seat", "chair", "medieval", {0.48, 0.46, 1.06}}, {"seat", "chair", "scifi", {0.56, 0.56, 0.98}}, {"seat", "chair", NULL, {0.50, 0.53, 0.84}}, {"seat", "armchair", "medieval", {0.68, 0.60, 1.28}}, {"seat", "armchair", "modern", {0.78, 0.82, 0.80}}, {"seat", "armchair", NULL, {0.86, 0.88, 0.96}},
    {"seat", "stool", "medieval", {0.36, 0.36, 0.46}}, {"seat", "stool", NULL, {0.40, 0.40, 0.68}}, {"seat", "bench", "medieval", {1.60, 0.32, 0.46}}, {"seat", "bench", NULL, {1.40, 0.42, 0.46}}, {"seat", "office", NULL, {0.66, 0.66, 1.10}}, {"seat", "sofa", "medieval", {1.70, 0.62, 1.12}}, {"seat", NULL, NULL, {2.10, 0.92, 0.80}},
    {"desk", "work", "scifi", {1.80, 0.80, 0.76}}, {"desk", NULL, "medieval", {1.30, 0.68, 0.80}}, {"desk", NULL, NULL, {1.50, 0.72, 0.75}},
    {"table", "dining", "medieval", {2.20, 0.86, 0.76}}, {"table", "dining", "worn", {1.10, 0.74, 0.76}}, {"table", "dining", NULL, {2.00, 0.95, 0.74}}, {"table", "round", NULL, {1.10, 1.10, 0.74}}, {"table", "side", NULL, {0.46, 0.42, 0.56}}, {"table", "coffee", "worn", {1.05, 0.55, 0.42}},
    {"table", "coffee", NULL, {1.15, 0.62, 0.38}}, {"table", "counter", "medieval", {2.40, 0.66, 1.08}}, {"table", NULL, NULL, {2.10, 0.82, 0.94}},
    {"shelf", "wall", NULL, {1.10, 0.24, 0.40}}, {"shelf", "rack", NULL, {1.20, 0.45, 1.80}}, {"shelf", NULL, "medieval", {1.20, 0.36, 2.00}}, {"shelf", NULL, NULL, {1.10, 0.34, 1.95}},
    {"cupboard", "wardrobe", NULL, {1.20, 0.60, 2.05}}, {"cupboard", "cabinet", "medieval", {1.40, 0.52, 1.50}}, {"cupboard", "cabinet", NULL, {1.60, 0.45, 0.78}}, {"cupboard", "drawers", NULL, {0.95, 0.48, 0.92}}, {"cupboard", "locker", NULL, {0.80, 0.50, 1.85}}, {"cupboard", NULL, NULL, {1.05, 0.52, 0.58}},
    {"rug", "round", NULL, {2.00, 2.00, 0.014}}, {"rug", "hide", NULL, {1.90, 1.60, 0.014}}, {"rug", NULL, NULL, {2.60, 1.70, 0.012}},
    {"bed", "double", "medieval", {1.70, 2.12, 1.35}}, {"bed", "double", NULL, {1.72, 2.12, 1.00}}, {"bed", "bunk", NULL, {1.00, 2.06, 1.85}}, {"bed", "pallet", NULL, {0.95, 1.95, 0.34}}, {"bed", NULL, "medieval", {1.05, 2.06, 1.10}}, {"bed", NULL, NULL, {1.00, 2.08, 0.95}},
    {"things", "curtain", NULL, {2.30, 0.16, 2.50}}, {"things", "banner", NULL, {0.80, 0.08, 1.70}}, {"things", "supper", NULL, {0.80, 0.50, 0.30}}, {"things", "papers", NULL, {0.70, 0.45, 0.12}}, {"things", "glassware", NULL, {0.80, 0.40, 0.34}}, {"things", "bottles", NULL, {0.90, 0.20, 0.32}},
    {"things", "barrel", NULL, {0.62, 0.62, 0.86}}, {"things", "bucket", NULL, {0.31, 0.31, 0.30}}, {"things", "plant", NULL, {0.50, 0.50, 0.95}}, {"things", "picture", NULL, {0.90, 0.04, 0.65}}, {"things", "chains", NULL, {0.90, 0.10, 1.00}}, {"things", "tank", NULL, {0.90, 0.90, 2.30}},
    {"things", "monitor", NULL, {0.80, 0.50, 0.50}}, {"things", "web", NULL, {0.90, 0.10, 0.90}}, {"things", "cobweb", NULL, {0.70, 0.70, 0.60}}, {"things", NULL, NULL, {1.60, 1.60, 0.05}},
    {"wall", NULL, NULL, {2., 0.24, 3.}}, {"floor", NULL, NULL, {2., 0.24, 3.}}, {"ceiling", NULL, NULL, {2., 0.24, 3.}}, {"door", NULL, NULL, {2., 0.24, 3.}}, {"window", NULL, NULL, {2., 0.24, 3.}}, {"corner", NULL, NULL, {2., 0.24, 3.}},
    {NULL, "floor", NULL, {0.46, 0.46, 1.58}}, {NULL, "ceiling", "medieval", {0.90, 0.90, 1.00}}, {NULL, "ceiling", "scifi", {1.20, 0.30, 0.14}}, {NULL, "ceiling", NULL, {0.46, 0.46, 0.90}}, {NULL, "wall", "medieval", {0.16, 0.24, 0.62}}, {NULL, "wall", NULL, {0.16, 0.20, 0.34}},
    {NULL, "candle", NULL, {0.30, 0.12, 0.42}}, {NULL, "lantern", NULL, {0.18, 0.18, 0.36}}, {NULL, NULL, "medieval", {0.15, 0.15, 0.22}}, {NULL, NULL, NULL, {0.32, 0.32, 0.50}}};
static bool fits(const char *is, const char *said_) { return !is || !strcmp(is, said_); }
/// How worn a style is when nothing is said.
static double years(const char *style) { return !strcmp(style, "medieval") ? 0.35 : !strcmp(style, "modern") ? 0.05 : !strcmp(style, "worn") ? 0.75 : 0.15; }
/// A piece as large, as full and as worn as one usually is.
static RRoomPiece plain(const char *what, const char *kind, const char *style) {
    size_t i = 0;
    while (!fits(USUAL[i].what, what) || !fits(USUAL[i].kind, kind) || !fits(USUAL[i].style, style)) i++;
    const double *u = USUAL[i].size;
    return (RRoomPiece){.what = recipe_words(what), .kind = recipe_words(kind), .style = recipe_words(style), .size = d3(u[0], u[1], u[2]), .fill = !strcmp(what, "bed") ? 1. : 0.7, .age = years(style), .seed = 1};
}
static RD3Opt color(Bound *b, const char *name) { return has(b, name) ? (RD3Opt){true, call_color(b->s, got(b, name), call_what(b, name))} : (RD3Opt){0}; }
static Val finish(Bound *b, RRoomPiece p) {
    static const char *const SHELL[] = {"wall", "floor", "ceiling", "door", "window", "corner"}, *const SIDE[] = {"width", "depth", "height"};
    Star *s = b->s; bool shell = SPOT_IN(p.what, SHELL) < COUNT(SHELL); CallLooks l = {0};
    if (BAD) return WRONG_;
    if (!shell && has(b, "size")) {
        D3 x = vec3(s, got(b, "size"), call_what(b, "size"));
        for (int k = 0; k < 3; k++) {
            double lo = p.size.c[k] * 0.4, hi = p.size.c[k] * (recipe_is(p.what, "kitchen") ? 1.3 : 3.5);
            if (!among(x.c[k], lo, hi)) star_fail(s, "%s is (width, depth, height) in metres; one is usually (%g, %g, %g), and its %s goes from %s to %s, not %g", call_what(b, "size"), p.size.c[0], p.size.c[1], p.size.c[2], SIDE[k], call_say(s, "%.2f", lo), call_say(s, "%.2f", hi), x.c[k]);
        }
        p.size = x;
    }
    if (star_has(b, "n")) { p.n = count(b, "n", 0, 0); if (p.n > 12) star_fail(s, "%s is at most 12, not %i", call_what(b, "n"), (int64_t)p.n); }
    if (star_has(b, "open")) p.open = call_share(b, "open", p.open);
    if (star_has(b, "fill")) p.fill = call_share(b, "fill", p.fill);
    if (star_has(b, "age")) p.age = call_share(b, "age", p.age);
    p.seed = call_seeded(b); p.detail = (uint8_t)one_of(b, "detail", "high", DETAIL, 3);
    l.color = color(b, "color"); l.cloth = color(b, "cloth"); l.glow = color(b, "glow");
    l.style = p.style; l.age = p.age; l.seed = (uint32_t)(p.seed % 1000); l.half = (D2){{p.size.c[0] / 2., p.size.c[1] / 2.}}; l.kind = SPOT_IN(p.what, SHELL) < 3 ? p.what : p.kind;
    return BAD ? WRONG_ : star_host(s, &PIECE, NEW(Piece, (Piece){p, l}));
}

// ---- furniture
typedef struct { const char *what, *usual; const char *const *kinds; size_t n; } Sort;
CALL(room_piece) {
    (void)self;
    const Sort *is = of->more;
    OPTIONS(b, of->name, 0, "style", "kind", "size", "n", "open", "fill", "age", "seed", "color", "cloth", "glow", "detail");
    const char *style = ONE_OF(&b, "style", "modern", STYLES), *kind = is->kinds[one_of(&b, "kind", is->usual, is->kinds, is->n)];
    return finish(&b, plain(is->what, kind, style));
}
CALL(room_kitchen) {
    UNUSED_;
    static const char *const UNITS[] = {"base", "drawers", "sink", "stove", "tall", "fridge", "wall", "hood", "gap"}, *const OLD[] = {"base", "stove", "stove", "sink"}, *const WORN[] = {"sink", "base", "stove", "tall"}, *const NEW_[] = {"fridge", "drawers", "sink", "base", "stove", "tall"};
    OPTIONS(b, "kitchen", 0, "style", "units", "open", "fill", "age", "seed", "color", "cloth", "glow", "detail", "size", "n");
    const char *style = ONE_OF(&b, "style", "modern", STYLES); bool old = !strcmp(style, "medieval"); Val v = got(&b, "units"); const Val *p; size_t n = 0; RTexts units = {0};
    if (BAD) return WRONG_;
    if (!given(v)) { bool worn = !strcmp(style, "worn"); const char *const *run = old ? OLD : worn ? WORN : NEW_; for (size_t i = 0; i < (old || worn ? 4 : 6); i++) ADD(units, recipe_words(run[i])); }
    else if (star_a_list(s, v, call_what(&b, "units"), &p, &n)) for (size_t i = 0; i < n; i++) {
        Text u = said(p[i]);
        if (SPOT_IN(u, UNITS) == COUNT(UNITS)) {
            const char *near = star_nearest(s, u, UNITS, COUNT(UNITS));
            if (near) STOP("%s are of %t, not %q; did you mean %q?", call_what(&b, "units"), call_listed(s, UNITS, COUNT(UNITS)), u, recipe_words(near));
            STOP("%s are of %t, not %q", call_what(&b, "units"), call_listed(s, UNITS, COUNT(UNITS)), u);
        }
        ADD(units, u);
    }
    if (!units.n || units.n > 12) star_fail(s, "%s is 1 to 12 of them, not %i", call_what(&b, "units"), (int64_t)units.n);
    return finish(&b, (RRoomPiece){.what = T("kitchen"), .kind = T("run"), .style = recipe_words(style), .size = d3((double)units.n * 0.60, 0.62, old ? 2.10 : 2.15), .fill = 0.6, .age = years(style), .seed = 1, .with = units});
}

// ---- walls, floors and what fills them
static const char *const MADE[] = {"timber", "stone", "plaster", "panelled", "brick", "tile", "panel", "papered"}, *const DOORS[] = {"plank", "bars", "flush", "glazed", "slide"}, *const WINDOWS[] = {"leaded", "barred", "casement", "sash", "slit"},
    *const FLOORS[] = {"planks", "flagstone", "tile", "concrete", "deck"}, *const CEILINGS[] = {"beams", "stone", "plaster", "tile", "deck"};
/// What a piece is made of, or which door or window, in a style.
static const char *usual_of(const char *what, const char *style) {
    static const char *const OF[5][4] = {{"timber", "plaster", "brick", "panel"}, {"planks", "planks", "planks", "deck"}, {"beams", "plaster", "plaster", "deck"}, {"plank", "flush", "glazed", "slide"}, {"leaded", "casement", "sash", "slit"}}, *const WHAT[] = {"wall", "floor", "ceiling", "door"};
    return OF[SPOT_IN(recipe_words(what), WHAT)][SPOT_IN(recipe_words(style), STYLES)];
}
/// The hole one goes in: how wide, and from what height to what.
static D3 hole(Text of) {
    static const D3 HOLES[] = {{{1.00, 0.95, 1.95}}, {{0.70, 1.95, 2.55}}, {{1.50, 0.75, 2.25}}, {{1.00, 0.80, 2.30}}, {{1.40, 1.15, 2.00}}, {{1.00, 0., 2.10}}};
    return HOLES[SPOT_IN(of, WINDOWS)];
}
CALL(room_level) {
    (void)self;
    const Sort *is = of->more;
    OPTIONS(b, of->name, 0, "style", "size", "of", "age", "seed", "color", "cloth", "glow", "detail");
    const char *style = ONE_OF(&b, "style", "modern", STYLES), *made = is->kinds[one_of(&b, "of", usual_of(is->what, style), is->kinds, is->n)]; D2 size = {{2., 2.}};
    if (has(&b, "size")) size = vec2(s, got(&b, "size"), call_what(&b, "size"));
    if (!among(size.c[0], 0.5, 8.) || !among(size.c[1], 0.5, 8.)) star_fail(s, "%s is (x, y) in metres, each 0.5 to 8, not (%g, %g)", call_what(&b, "size"), size.c[0], size.c[1]);
    RRoomPiece p = plain(is->what, is->what, style);
    p.size = d3(size.c[0], size.c[1], 0.12);
    ADD(p.with, recipe_words(made));
    return finish(&b, p);
}
CALL(room_filled) {
    (void)self;
    const Sort *is = of->more;
    OPTIONS(b, of->name, 0, "style", "kind", "length", "open", "age", "seed", "color", "cloth", "glow", "detail");
    const char *style = ONE_OF(&b, "style", "modern", STYLES), *kind = is->kinds[one_of(&b, "kind", usual_of(is->what, style), is->kinds, is->n)]; RRoomPiece p = plain(is->what, kind, style);
    p.size = d3(ranged(&b, "length", 2., hole(p.kind).c[0] + 0.4, 6.), THICK, 3.);
    ADD(p.with, p.kind);
    return finish(&b, p);
}
CALL(room_wall) {
    UNUSED_;
    static const char *const WALLS[] = {"solid", "door", "window"};
    OPTIONS(b, "wall", 0, "style", "kind", "length", "height", "of", "hole", "age", "seed", "color", "cloth", "glow", "detail");
    const char *style = ONE_OF(&b, "style", "modern", STYLES); size_t kind = one_of(&b, "kind", "solid", WALLS, 3); const char *made = ONE_OF(&b, "of", usual_of("wall", style), MADE);
    Text into = kind == 0 ? T("") : recipe_words(kind == 1 ? ONE_OF(&b, "hole", usual_of("door", style), DOORS) : ONE_OF(&b, "hole", usual_of("window", style), WINDOWS)); RRoomPiece p = plain("wall", WALLS[kind], style);
    p.size.c[0] = ranged(&b, "length", 2., kind == 0 ? 0.5 : hole(into).c[0] + 0.4, 6.); p.size.c[1] = THICK; p.size.c[2] = ranged(&b, "height", 3., 2.7, 5.);
    ADD(p.with, recipe_words(made)); ADD(p.with, into);
    return finish(&b, p);
}
CALL(room_corner) {
    UNUSED_;
    OPTIONS(b, "corner", 0, "style", "height", "of", "age", "seed", "color", "cloth", "glow", "detail");
    const char *style = ONE_OF(&b, "style", "modern", STYLES), *made = ONE_OF(&b, "of", usual_of("wall", style), MADE); RRoomPiece p = plain("corner", "corner", style);
    p.size = d3(THICK, THICK, ranged(&b, "height", 3., 2.7, 5.));
    ADD(p.with, recipe_words(made));
    return finish(&b, p);
}

// ---- what a piece is of
static const char *const LATER = "what a piece of a room is made of";
static bool made_of(Star *s, const Piece *p, CallRoom *out) {
    const CallHelp *h = help(s);
    *out = (CallRoom){0};
    if (BAD) return false;
    if (!h->room || !h->room_stuff || !h->room_coats || !h->room_sheen) { call_later(s, LATER); return false; }
    h->room(s, &p->piece, out);
    return !BAD;
}
static void once(Star *s, RTexts *all, Text n) { for (size_t i = 0; i < all->n; i++) if (recipe_alike(all->p[i], n)) return; ADD(*all, n); }
/// Every material of a piece once, its covers' too.
static RTexts names_of(Star *s, const CallRoom *r) {
    RTexts o = {0};
    for (size_t i = 0; i < r->mats.n; i++) once(s, &o, r->mats.p[i].stuff);
    for (size_t i = 0; i < r->covers.n; i++) once(s, &o, r->covers.p[i].name);
    return o;
}
static Text joined(Star *s, const RTexts *t) { const char *o = ""; for (size_t i = 0; i < t->n; i++) o = call_say(s, "%s%s%.*s", o, i ? ", " : "", (int)t->p[i].n, t->p[i].p); return recipe_words(o); }
static RShape shape_of(Star *s, const RRoomPiece *p, RShopOnly only, uint8_t part) {
    RRoomPiece *own = NEW(RRoomPiece, *p);
    own->only = only;
    return solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_GROWN, .grown = {.what = {.is = GROWN_KIND_ROOM, .room = own}, .part = part}})});
}
static Text show_piece(Star *s, Val v) {
    const RRoomPiece *p = &((const Piece *)v.host->of)->piece; Text size = show(s, recipe_way_D3(), &p->size);
    return recipe_words(call_say(s, "room(%.*s %.*s %.*s)", (int)p->style.n, p->style.p, (int)p->kind.n, p->kind.p, (int)size.n, size.p));
}
static Val attr_piece(Star *s, Val v, Text name) {
    const D3 *z = &((const Piece *)v.host->of)->piece.size;
    return recipe_is(name, "size") ? star_tuple(s, (const Val[]){star_num(z->c[0]), star_num(z->c[1]), star_num(z->c[2])}, 3) : (Val){0};
}
CALL(piece_paint) {
    UNUSED_;
    const Piece *p = self.host->of; CallRoom r; Val o = star_dict(s);
    if (!made_of(s, p, &r)) return WRONG_;
    RTexts n = names_of(s, &r);
    for (size_t i = 0; i < n.n; i++) { RLayers l = {0}; if (help(s)->room_coats(s, n.p[i], &p->looks, &l)) star_put(s, o, star_text(s, n.p[i]), call_mat(s, l)); }
    return BAD ? WRONG_ : o;
}
CALL(piece_mats) {
    UNUSED_;
    CallRoom r;
    if (!made_of(s, self.host->of, &r)) return WRONG_;
    RTexts n = names_of(s, &r); Val *v = star_room(s, (n.n + 1) * sizeof *v);
    for (size_t i = 0; i < n.n; i++) v[i] = star_text(s, n.p[i]);
    return star_list(s, v, n.n);
}
static const Native ON_PIECE[] = {{"paint", piece_paint, NULL, 0, NULL, NULL}, {"mats", piece_mats, NULL, 0, NULL, NULL}};
static const HostType PIECE = {.name = "piece", .methods = ON_PIECE, .n = COUNT(ON_PIECE), .attr = attr_piece, .show = show_piece};

/// `a.add(piece, at=, rot=, mats={"Wood": "Oak"})`: each part of it in its material. 0: it is no piece.
int call_piece_added(Star *s, Val self, Val first, const Val *a) {
    static const char *const N[] = {"shape", "mats", "at", "rot", "m", "wear_all", "offset", "uvscale"};
    const Piece *p = held(first, &PIECE); CallRoom r; const Val *keys; size_t n = 0;
    if (!p) return call_goods_added(s, self, first, a);
    BOUND(b);
    if (!star_bind(s, &b, "add", N, COUNT(N), 1, a[0], a[1])) return -1;
    Xf xf = call_place(&b); Val v = got(&b, "mats");
    if (!made_of(s, p, &r)) return -1;
    RTexts own = names_of(s, &r), to = {0};
    for (size_t i = 0; i < own.n; i++) ADD(to, own.p[i]);
    if (given(v)) {
        if (v.kind != V_DICT) { star_fail(s, "add() `mats` of a piece should be a dict from its own names (%t) to yours, not %v", joined(s, &own), v); return -1; }
        if (!star_items(s, v, &keys, &n)) return -1;
        for (size_t i = 0; i < n; i++) {
            Val now = star_get(s, v, keys[i]); Text from = said(keys[i]); size_t k = 0;
            if (!is_text(now)) { star_fail(s, "add() `mats`: a material's name is text"); return -1; }
            while (k < own.n && !recipe_alike(own.p[k], from)) k++;
            if (k == own.n) { star_fail(s, "add() `mats`: it has no %q; it is of %t", from, joined(s, &own)); return -1; }
            to.p[k] = said(now);
        }
    }
    for (size_t i = 0; i < r.mats.n + r.covers.n; i++) {
        bool cover = i >= r.mats.n; Text name = cover ? r.covers.p[i - r.mats.n].name : r.mats.p[i].stuff; size_t k = 0;
        RShape shape = cover ? r.covers.p[i - r.mats.n].shape : shape_of(s, &p->piece, (RShopOnly){.is = SHOP_ONLY_ALL}, (uint8_t)r.mats.p[i].part);
        while (!recipe_alike(own.p[k], name)) k++;
        if (!call_add_part(s, self, &b, shape, to.p[k], xf, recipe_uv(&shape))) return -1;
    }
    // What is not painted is said here, unless the recipe says it.
    RStuffs *all = &store(s)->stuffs;
    for (size_t i = 0; i < own.n; i++) {
        RStuff stuff = {0}; bool there = false;
        if (!help(s)->room_stuff(s, own.p[i], &p->looks, &stuff)) continue;
        for (size_t k = 0; k < all->n; k++) there |= recipe_alike(all->p[k].name, to.p[i]);
        stuff.name = to.p[i]; stuff.span = here(s);
        if (!there) ADD(*all, stuff);
    }
    return BAD ? -1 : 1;
}

// ---- made whole
static double near_(double v) { double r = round(v * 1e4) / 1e4; return r == 0. ? 0. : r; }
/// Where a transform puts things and how it turns them, as `xf_at` takes it.
static void euler(const Xf *x, D3 *at, D3 *rot) {
    double y = asin(within(-x->m[2][0], -1., 1.)); bool level = fabs(x->m[2][0]) < 0.999999;
    double rx = level ? atan2(x->m[2][1], x->m[2][2]) : 0., rz = level ? atan2(x->m[1][0], x->m[0][0]) : atan2(-x->m[0][1], x->m[1][1]);
    const double a[3] = {rx, y, rz};
    for (int k = 0; k < 3; k++) { at->c[k] = near_(x->m[k][3]); rot->c[k] = near_(a[k] * (180. / 3.14159265358979323846264338327950288)); }
}
static void put_down(Star *s, const Set *of, D3 at, double yaw) {
    Xf to = xf_at(at, d3(0., 0., yaw));
    for (size_t i = 0; i < of->n; i++) {
        const Stood *o = &of->p[i]; Xf x = xf_after(&to, &o->xf); RPlaced p = {.mesh = o->mesh, .kind = recipe_words(o->kind), .props = o->props, .span = here(s)};
        euler(&x, &p.at, &p.rot);
        ADD(store(s)->recipe.placed, p);
    }
}
/// Turned about an axis through the origin, degrees.
static Xf about(D3 axis, double deg) {
    double l = most(sqrt(axis.c[0] * axis.c[0] + axis.c[1] * axis.c[1] + axis.c[2] * axis.c[2]), 1e-12), x = axis.c[0] / l, y = axis.c[1] / l, z = axis.c[2] / l, a = deg * (3.14159265358979323846264338327950288 / 180.), n = sin(a), c = cos(a), t = 1. - c;
    return (Xf){{{t * x * x + c, t * x * y - n * z, t * x * z + n * y, 0.}, {t * x * y + n * z, t * y * y + c, t * y * z - n * x, 0.}, {t * x * z - n * y, t * y * z + n * x, t * z * z + c, 0.}}};
}
/// What stops a body: boxes round it, for a piece of a room.
static void body(Star *s, RHullBoxs *to, double x0, double y0, double z0, double x1, double y1, double z1) { ADD(*to, (RHullBox){d3(x1 - x0, y1 - y0, z1 - z0), xf_move(d3((x0 + x1) / 2., (y0 + y1) / 2., (z0 + z1) / 2.))}); }
static RHullBoxs bodies(Star *s, const RRoomPiece *p) {
    double l = p->size.c[0], t = p->size.c[1], h = p->size.c[2], f = 0.06; RHullBoxs o = {0};
    if (recipe_is(p->what, "wall")) {
        if (recipe_is(p->kind, "solid")) { body(s, &o, 0., 0., 0., l, t, h); return o; }
        D3 q = hole(p->with.p[1]); double x0 = l / 2. - q.c[0] / 2., x1 = l / 2. + q.c[0] / 2.;
        body(s, &o, 0., 0., 0., x0, t, h); body(s, &o, x1, 0., 0., l, t, h); body(s, &o, x0, 0., q.c[2], x1, t, h);
        if (q.c[1] > 0.01) body(s, &o, x0, 0., 0., x1, t, q.c[1]);
    } else if (recipe_is(p->what, "floor")) body(s, &o, 0., 0., -h, l, t, 0.);
    else if (recipe_is(p->what, "ceiling") || recipe_is(p->what, "corner")) body(s, &o, 0., 0., 0., l, t, h);
    else if (recipe_is(p->what, "door") || recipe_is(p->what, "window")) {
        // A frame is its sides, so that who runs into it can still go through; what never opens is one.
        Text made = p->with.p[0]; D3 q = hole(made); double x0 = l / 2. - q.c[0] / 2., x1 = l / 2. + q.c[0] / 2., z0 = q.c[1], z1 = q.c[2];
        if (recipe_is(made, "barred") || recipe_is(made, "slit")) { body(s, &o, x0, 0., z0, x1, THICK, z1); return o; }
        body(s, &o, x0, 0., z0, x0 + f, THICK, z1); body(s, &o, x1 - f, 0., z0, x1, THICK, z1); body(s, &o, x0 + f, 0., z1 - f, x1 - f, THICK, z1);
        if (z0 > 0.01) body(s, &o, x0 + f, 0., z0, x1 - f, THICK, z0 + f);
    }
    return o;
}
/// The name a stuff goes by: its own, or its own and a number where that is said of another already.
static Text stuffed(Star *s, RStuff one) {
    RStuffs *all = &store(s)->stuffs; Text base = one.name;
    one.span = here(s);
    for (uint32_t k = 1;; k++) {
        size_t i = 0;
        if (k > 1) one.name = recipe_words(call_say(s, "%.*s%u", (int)base.n, base.p, k));
        while (i < all->n && !recipe_alike(all->p[i].name, one.name)) i++;
        if (i == all->n) { ADD(*all, one); return one.name; }
        RStuff there = all->p[i];
        there.span = one.span;
        if (recipe_same(recipe_way_RStuff(), &there, &one)) return one.name;
    }
}
static double far_(D3 lo, D3 hi) { double o = 0.; for (int k = 0; k < 3; k++) o = most(o, hi.c[k] - lo.c[k]); return o; }
static Json props_of(Star *s, const CallMover *m) {
    JsonOut o = json_out(store(s)->m, false); Json j = {0}; JsonWrong w;
    json_open(&o, '{'); json_key(&o, "axis"); json_open(&o, '[');
    for (int k = 0; k < 3; k++) json_real(&o, m->axis.c[k]);
    json_close(&o, ']'); json_key(&o, m->slides ? "slides" : "turns"); json_real(&o, round(m->most * 1e4) / 1e4); json_close(&o, '}');
    if (!json_read(store(s)->m, o.to.p, o.to.n, &j, &w)) star_fail(s, "%s", call_say(s, "%s", w.why));
    return j;
}
/// How a piece is finished.
typedef struct { uint32_t size; bool lods, movers; RCollide collide; } Finish;
/// The stuffs one asset of a piece has been given: what it is called in the piece, and in the recipe.
typedef struct { Text from, to; } Called;
typedef struct { Called *p; size_t n, cap; } Calls;
static Text called(Star *s, Calls *all, RTextMats *mats, Text n, const CallLooks *looks) {
    RStuff stuff = {0}; RLayers coats = {0}; Text to = n;
    for (size_t i = 0; i < all->n; i++) if (recipe_alike(all->p[i].from, n)) return all->p[i].to;
    if (help(s)->room_stuff(s, n, looks, &stuff)) to = stuffed(s, stuff);
    else {
        if (!help(s)->room_coats(s, n, looks, &coats)) { star_fail(s, "nothing paints %q", n); return n; }
        if (help(s)->room_sheen(s, n, &stuff)) to = stuffed(s, stuff);
        ADD(*mats, (RTextMat){to, {coats}});
    }
    ADD(*all, (Called){n, to});
    return to;
}
/// Makes the assets of a piece: what stands still, and each thing that moves with its origin on its pivot.
static Set raise(Star *s, Text name, const Piece *p, Finish f) {
    CallRoom r; Set out = {0}; RAssetRecipes *all = &store(s)->recipe.assets;
    if (!made_of(s, p, &r)) return out;
    bool moving = f.movers && r.movers.n; RSpan span = here(s);
    for (size_t i = 0; i < 1 + (moving ? r.movers.n : 0) && !BAD; i++) {
        const CallMover *m = i ? &r.movers.p[i - 1] : NULL; RAssetRecipe one = {.name = m ? recipe_words(call_say(s, "%.*s_%.*s", (int)name.n, name.p, (int)m->name.n, m->name.p)) : name, .span = span}; Calls has_ = {0}; RTextMats mats = {0};
        RShopOnly only = m ? (RShopOnly){.is = SHOP_ONLY_MOVER, .mover = (uint8_t)(i - 1)} : (RShopOnly){.is = moving ? SHOP_ONLY_STILL : SHOP_ONLY_ALL};
        for (size_t k = 0; k < all->n; k++) if (recipe_alike(all->p[k].name, one.name)) { RSpan at = all->p[k].span; star_fail(s, "an asset named %q was already started at %t:%i:%i", one.name, at.file, (int64_t)at.line, (int64_t)at.col); return out; }
        for (size_t k = 0; k < r.parts.n + (m ? 0 : r.covers.n) && !BAD; k++) {
            bool cover = k >= r.parts.n;
            if (!cover && moving && r.parts.p[k].mover != (int32_t)i - 1) continue;
            RShape shape = cover ? r.covers.p[k - r.parts.n].shape : shape_of(s, &p->piece, only, (uint8_t)r.parts.p[k].part); Text mat = called(s, &has_, &mats, cover ? r.covers.p[k - r.parts.n].name : r.parts.p[k].stuff, &p->looks);
            ADD(one.parts, (RPart){.shape = shape, .mat = mat, .xf = xf_none(), .uv = recipe_uv(&shape), .uvscale = 1., .offset = true, .span = span});
        }
        // As fine as the rest of it: a drawer's pictures are smaller.
        double share = m ? far_(m->lo, m->hi) / most(far_(r.lo, r.hi), 1e-6) : 1.;
        uint32_t size = (uint32_t)place(exp2(round(log2(most(f.size * share * 1.15, 1.))))), low = f.size < 256 ? f.size : 256;
        size = size < low ? low : size > f.size ? f.size : size;
        if (mats.n) one.texture = NEW(RTexture, (RTexture){.mats = mats, .size = size, .margin = size / 256 < 2 ? 2 : size / 256 > 64 ? 64 : size / 256, .grain = 1., .green = GREEN_UNREAL, .out = TEX_OUT_GLB, .span = span});
        RDone d = {.collide = m ? (RCollide){.is = COLLIDE_BOX} : f.collide, .ao = 0.10, .sharp = 50.};
        if (f.lods) ADD(d.lods, 0.);
        if (!m) one.hulls = bodies(s, &p->piece);
        if (recipe_is(p->piece.kind, "web") || recipe_is(p->piece.kind, "cobweb")) { one.hulls.n = 0; d.collide = (RCollide){.is = COLLIDE_NO}; }
        if (one.hulls.n) d.collide = (RCollide){.is = COLLIDE_BOXES};
        one.done = NEW(RDone, d);
        ADD(*all, one);
        Stood at = {.mesh = one.name, .xf = xf_none(), .kind = m ? "Moves" : "Static", .props = {.kind = JSON_OBJECT}};
        if (m) {
            double far = m->most * p->piece.open; Xf pivot = xf_move(m->at), turned = about(m->axis, far);
            at.xf = m->slides ? xf_move(d3(m->at.c[0] + m->axis.c[0] * far, m->at.c[1] + m->axis.c[1] * far, m->at.c[2] + m->axis.c[2] * far)) : xf_after(&pivot, &turned);
            at.props = props_of(s, m);
        }
        ADD(out, at);
    }
    return out;
}
/// A medieval piece and all it is finished with, at places: what a dungeon is dressed with (crypt.c).
void call_room_stood(Star *s, Text name, const char *what, const char *kind, uint64_t seed, const RReal4s *at);
void call_room_stood(Star *s, Text name, const char *what, const char *kind, uint64_t seed, const RReal4s *at) {
    Piece p = {.piece = plain(what, kind, "medieval")};
    p.piece.seed = seed;
    p.looks = (CallLooks){.style = p.piece.style, .age = p.piece.age, .seed = (uint32_t)(seed % 1000), .half = (D2){{p.piece.size.c[0] / 2., p.piece.size.c[1] / 2.}}, .kind = p.piece.kind};
    const Set made = raise(s, name, &p, (Finish){1024, true, false, {.is = COLLIDE_NO}});
    for (size_t i = 0; i < at->n && !BAD; i++) put_down(s, &made, d3(at->p[i].c[0], at->p[i].c[1], at->p[i].c[2]), at->p[i].c[3]);
}
static Text show_set(Star *s, Val v) {
    const Set *o = v.host->of; RTexts t = {0};
    for (size_t i = 0; i < o->n; i++) ADD(t, o->p[i].mesh);
    Text all = joined(s, &t);
    return recipe_words(call_say(s, "built(%.*s)", (int)all.n, all.p));
}
static Val attr_set(Star *s, Val v, Text name) {
    const Set *o = v.host->of; Val *p = star_room(s, (o->n + 1) * sizeof *p);
    if (!recipe_is(name, "names")) return (Val){0};
    for (size_t i = 0; i < o->n; i++) p[i] = star_text(s, o->p[i].mesh);
    return star_list(s, p, o->n);
}
static double yaw_of(Star *s, Val v, const char *what) { return given(v) && v.kind != V_NONE ? num(s, v, what) : 0.; }
CALL(set_put) {
    UNUSED_;
    D3 at = vec3(s, a[0], "put() at"); double yaw = yaw_of(s, a[1], "put() yaw");
    if (BAD) return WRONG_;
    put_down(s, self.host->of, at, yaw);
    return star_none();
}
static Val triple(Star *s, D3 v) { return star_tuple(s, (const Val[]){star_num(v.c[0]), star_num(v.c[1]), star_num(v.c[2])}, 3); }
CALL(set_at) {
    UNUSED_;
    const Set *o = self.host->of; D3 at = vec3(s, a[0], "at() at"); double yaw = yaw_of(s, a[1], "at() yaw"); Val *p = star_room(s, (o->n + 1) * sizeof *p); Xf to = xf_at(at, d3(0., 0., yaw));
    if (BAD) return WRONG_;
    for (size_t i = 0; i < o->n; i++) {
        Xf x = xf_after(&to, &o->p[i].xf); D3 t, r;
        euler(&x, &t, &r);
        p[i] = star_dict(s);
        star_put(s, p[i], star_text(s, T("of")), star_text(s, o->p[i].mesh)); star_put(s, p[i], star_text(s, T("at")), triple(s, t)); star_put(s, p[i], star_text(s, T("rot")), triple(s, r));
    }
    return BAD ? WRONG_ : star_list(s, p, o->n);
}
static const Param AT_YAW[] = {{"at", P_ANY}, {"yaw", P_ANY | P_OPT}};
static const Native ON_SET[] = {{"put", set_put, PARAMS(AT_YAW), NULL, NULL}, {"at", set_at, PARAMS(AT_YAW), NULL, NULL}};
static const HostType SET = {.name = "built", .methods = ON_SET, .n = COUNT(ON_SET), .attr = attr_set, .show = show_set};

static bool file_name(Text t) {
    for (size_t i = 0; i < t.n; i++) { char c = t.p[i]; if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_')) return false; }
    return t.n > 0;
}
static bool picture(uint32_t n) { return n == 256 || n == 512 || n == 1024 || n == 2048 || n == 4096; }
/// Places: one (x, y, z), (x, y, z, yaw), or a list of them.
static RReal4s places(Star *s, Val v) {
    static const char WHAT[] = "build() `at`, a place (x, y, z), one with a yaw (x, y, z, 90), or a list of them,";
    RReal4s o = {0}; const Val *p, *q; size_t n = 0, k = 0;
    if (!star_a_list(s, v, WHAT, &p, &n)) return o;
    if (n && numeric(p[0])) { p = &v; n = 1; }
    for (size_t i = 0; i < n && !BAD; i++) { RReal4 x = {0}; if (star_a_list(s, p[i], WHAT, &q, &k)) star_a_vec(s, p[i], WHAT, x.c, k == 3 ? 3 : 4); ADD(o, x); }
    return o;
}
/// The name and the places of what is built: "Table" is SM_Table; at=None: nowhere, nothing said: at the origin.
Text call_built_name(Bound *b) {
    Star *s = b->s; const Text name = text(b, "name", "");
    if (!BAD && !file_name(name)) star_fail(s, "%s is a file name: letters, digits and _, not %q", call_what(b, "name"), name);
    return name.n < 3 || memcmp(name.p, "SM_", 3) ? recipe_words(call_say(s, "SM_%.*s", (int)name.n, name.p)) : name;
}
Val call_built(Bound *b, const Val *a, size_t nth, CallSet made) {
    Star *s = b->s; const Val *by; size_t n = 0; RReal4s at = {0}; Val where = star_get(s, a[1], star_text(s, T("at")));
    if (!given(where) && star_items(s, a[0], &by, &n) && n > nth) where = by[nth];
    if (has(b, "at")) at = places(s, got(b, "at")); else if (!given(where) || where.kind != V_NONE) ADD(at, (RReal4){0});
    if (BAD) return WRONG_;
    for (size_t i = 0; i < at.n; i++) put_down(s, &made, d3(at.p[i].c[0], at.p[i].c[1], at.p[i].c[2]), at.p[i].c[3]);
    return star_host(s, &SET, NEW(Set, made));
}
/// A piece with nothing on it yet, and where something can stand on it. NULL: it is no piece.
const D3 *call_piece_bare(Star *s, Text name, Val v, uint32_t size, GoodsTops *tops, CallSet *made) {
    const Piece *p = held(v, &PIECE); CallRoom r; RShapes of = {0};
    if (!p) return NULL;
    Piece *own = NEW(Piece, *p);
    own->piece.fill = 0.;
    if (!made_of(s, own, &r)) return &own->piece.size;
    if (!help(s)->tops) { call_later(s, "room.stock"); return &own->piece.size; }
    for (size_t i = 0; i < r.mats.n; i++) ADD(of, shape_of(s, &own->piece, (RShopOnly){.is = r.movers.n ? SHOP_ONLY_STILL : SHOP_ONLY_ALL}, (uint8_t)r.mats.p[i].part));
    if (help(s)->tops(s, &of, tops)) *made = raise(s, name, own, (Finish){size, true, true, {.is = COLLIDE_CONVEX, .convex = 8}});
    return &own->piece.size;
}
CALL(room_build) {
    UNUSED_;
    OPTIONS(b, "build", 2, "name", "piece", "at", "size", "lods", "parts", "hulls");
    Text name = call_built_name(&b); Val v = got(&b, "piece"); const Piece *p = held(v, &PIECE); CallSet goods = {0};
    if (BAD) return WRONG_;
    if (!p && call_goods_built(&b, name, v, &goods)) return BAD ? WRONG_ : call_built(&b, a, 2, goods);
    if (!p) STOP("%s is made by room.chair(), room.table(), room.goods() and the like, not %v", call_what(&b, "piece"), v);
    // What is longer than a man is tall is painted on a larger picture.
    Finish f = {.size = count(&b, "size", recipe_is(p->piece.what, "kitchen") && p->piece.size.c[0] > 1.9 ? 4096 : 2048, 1)};
    if (!BAD && !picture(f.size)) star_fail(s, "%s is the side of its pictures, 256, 512, 1024, 2048 or 4096, not %i", call_what(&b, "size"), (int64_t)f.size);
    f.lods = flag(&b, "lods", true); f.movers = flag(&b, "parts", true); f.collide = (RCollide){.is = COLLIDE_CONVEX, .convex = (uint8_t)within(ranged(&b, "hulls", 8., 1., 32.), 0., 255.)};
    if (BAD) return WRONG_;
    return call_built(&b, a, 2, raise(s, name, p, f));
}
CALL(room_whole) {
    UNUSED_;
    static const char *const WHOLE[] = {"tavern", "bedroom", "cell", "laboratory", "office"}, *const CALLED[] = {"Tavern", "Bedroom", "Cell", "Laboratory", "Office"}; static const double LEAST[][2] = {{8., 6.}, {6., 4.}, {4., 4.}, {8., 6.}, {6., 4.}};
    OPTIONS(b, "whole", 1, "kind", "name", "size", "seed", "pictures", "detail");
    size_t kind = one_of(&b, "kind", "tavern", WHOLE, 5); D2 size = {{LEAST[kind][0], LEAST[kind][1]}}; const char *cap = CALLED[kind];
    if (has(&b, "size")) size = vec2(s, got(&b, "size"), call_what(&b, "size"));
    for (int k = 0; k < 2; k++) if (size.c[k] < LEAST[kind][k] || size.c[k] > 16. || fmod(size.c[k], 2.) != 0.) star_fail(s, "%s is (x, y) in metres, even numbers from (%g, %g) to (16, 16) for a %s, not (%g, %g)", call_what(&b, "size"), LEAST[kind][0], LEAST[kind][1], WHOLE[kind], size.c[0], size.c[1]);
    Text name = text(&b, "name", cap);
    if (!BAD && !file_name(name)) star_fail(s, "%s is a file name: letters, digits and _, not %q", call_what(&b, "name"), name);
    uint32_t large = count(&b, "pictures", 2048, 1);
    if (!picture(large)) star_fail(s, "%s is the side of its largest pictures, 256, 512, 1024, 2048 or 4096, not %i", call_what(&b, "pictures"), (int64_t)large);
    uint8_t detail = (uint8_t)one_of(&b, "detail", "high", DETAIL, 3); uint64_t seed = call_seeded(&b); CallWhole made = {0}; RTexts names = {0};
    if (BAD) return WRONG_;
    if (!help(s)->room_whole) return call_later(s, "room.whole");
    help(s)->room_whole(s, recipe_words(WHOLE[kind]), size, seed, &made);
    for (size_t i = 0; i < made.items.n && !BAD; i++) {
        const CallItem *it = &made.items.p[i]; Piece p = {it->piece, it->looks}; uint32_t wide = it->size * large / 2048;
        p.piece.detail = detail;
        Set of_ = raise(s, recipe_words(call_say(s, "SM_%.*s_%.*s", (int)name.n, name.p, (int)it->name.n, it->name.p)), &p, (Finish){wide > 256 ? wide : 256, true, true, {.is = COLLIDE_CONVEX, .convex = 8}});
        for (size_t k = 0; k < it->at.n; k++) { const double *x = it->at.p[k].c; put_down(s, &of_, d3(x[0], x[1], x[2]), x[3]); }
        for (size_t k = 0; k < of_.n; k++) ADD(names, of_.p[k].mesh);
    }
    RRenderRecipes *all = &store(s)->recipe.renders; size_t c = strlen(cap);
    for (size_t i = 0; i < made.renders.n && !BAD; i++) {
        Text n = made.renders.p[i].name, ask = made.renders.p[i].ask; JsonWrong w; Json j = {0};
        for (size_t k = 0; k + c <= n.n; k++) if (!memcmp(n.p + k, cap, c)) { n = recipe_words(call_say(s, "%.*s%.*s%.*s", (int)k, n.p, (int)name.n, name.p, (int)(n.n - k - c), n.p + k + c)); break; }
        for (size_t k = 0; k < all->n; k++) if (recipe_alike(all->p[k].name, n)) STOP("two renders are named %q: give this room a name=", n);
        if (!json_read(store(s)->m, ask.p, ask.n, &j, &w)) STOP("%s", call_say(s, "%s", w.why));
        ADD(*all, (RRenderRecipe){n, j, here(s)});
    }
    if (BAD) return WRONG_;
    Val *v = star_room(s, (names.n + 1) * sizeof *v);
    for (size_t i = 0; i < names.n; i++) v[i] = star_text(s, names.p[i]);
    return star_list(s, v, names.n);
}

static const char *const SEATS[] = {"chair", "armchair", "stool", "bench", "office"}, *const SOFAS[] = {"sofa"}, *const TABLES[] = {"dining", "round", "side", "coffee", "counter"}, *const DESKS[] = {"writing", "work"}, *const SHELVES[] = {"bookcase", "wall", "rack"},
    *const CUPBOARDS[] = {"wardrobe", "cabinet", "drawers", "locker", "chest"}, *const BEDS[] = {"single", "double", "bunk", "pallet"}, *const LAMPS[] = {"table", "floor", "ceiling", "wall", "candle", "lantern"}, *const RUGS[] = {"woven", "plain", "round", "hide"},
    *const THINGS[] = {"banner", "curtain", "supper", "papers", "glassware", "bottles", "barrel", "bucket", "plant", "picture", "chains", "tank", "monitor", "straw", "web", "cobweb"};
#define SORT(name, fn, what, usual, kinds) {name, fn, call_OPTIONS, 2, &(const Sort){what, usual, kinds, COUNT(kinds)}, NULL}
const Native call_ROOMS[] = {SORT("chair", room_piece, "seat", "chair", SEATS), SORT("sofa", room_piece, "seat", "sofa", SOFAS), SORT("table", room_piece, "table", "dining", TABLES), SORT("desk", room_piece, "desk", "writing", DESKS), SORT("shelf", room_piece, "shelf", "bookcase", SHELVES),
    SORT("cupboard", room_piece, "cupboard", "wardrobe", CUPBOARDS), SORT("bed", room_piece, "bed", "double", BEDS), SORT("lamp", room_piece, "lamp", "table", LAMPS), SORT("rug", room_piece, "rug", "woven", RUGS), SORT("things", room_piece, "things", "supper", THINGS),
    SORT("floor", room_level, "floor", NULL, FLOORS), SORT("ceiling", room_level, "ceiling", NULL, CEILINGS), SORT("door", room_filled, "door", NULL, DOORS), SORT("window", room_filled, "window", NULL, WINDOWS),
    TAKES("kitchen", room_kitchen), TAKES("wall", room_wall), TAKES("corner", room_corner), TAKES("whole", room_whole), TAKES("build", room_build), TAKES("goods", call_ware), TAKES("stock", call_stock)};
const size_t call_N_ROOMS = COUNT(call_ROOMS);

// ---- a vehicle: for an asset, standing still, `a.add(forge.vehicle("car"))`; for a figure, with its bones, vehicle.c's
const char *const call_VEHICLE[8] = {"kind", "state", "color", "second", "seed", "tris", "texture", "clips"};
void call_vehicle(Bound *b, RVehicleSpec *out) {
    Star *s = b->s;
    #define TOLD(...) do { star_fail(s, __VA_ARGS__); return; } while (0)
    static const struct { const char *kind; uint32_t tris; } KINDS[] = {{"car", 149000}, {"pickup", 140000}, {"truck", 148000}, {"motorbike", 72000}, {"armoured", 118000}, {"rowboat", 46000}, {"ship", 171000}, {"hovercraft", 107000}, {"spaceship", 147000},
        {"biplane", 100000}, {"fighter", 116000}, {"jet", 166000}, {"transport", 201000}, {"helicopter", 94000}, {"airship", 124000}, {"balloon", 109000}, {"drone", 18000},
        {"tank", 112000}, {"digger", 110000}, {"tractor", 69000}, {"bus", 112000}, {"bicycle", 34000}, {"carriage", 54000}, {"cart", 16000}, {"locomotive", 112000}, {"coach", 112000}, {"wagon", 71000}, {"train", 112000}, {"railcar", 112000}, {"minecart", 18000}};
    // Every name there is, and whose it is.
    static const char *const ALL[] = {"car", "hatchback", "pickup", "pickup truck", "truck", "lorry", "motorbike", "motorcycle", "bike", "armoured", "armored", "carrier", "apc", "rowboat", "rowing boat", "ship", "sailing ship", "hovercraft", "spaceship", "starfighter",
        "biplane", "fighter", "warplane", "jet", "jet fighter", "fighter jet", "transport", "transport plane", "cargo plane", "helicopter", "chopper", "airship", "blimp", "zeppelin", "balloon", "hot air balloon", "drone", "quadcopter",
        "tank", "battle tank", "digger", "excavator", "power shovel", "tractor", "farm tractor", "bus", "city bus", "omnibus", "bicycle", "push bike", "cycle", "carriage", "horse carriage", "horse-drawn carriage", "stagecoach", "cart", "horse cart", "farm cart",
        "locomotive", "steam engine", "steam locomotive", "steam train", "coach", "passenger coach", "passenger wagon", "wagon", "goods wagon", "freight car", "boxcar", "train", "modern train", "electric train", "railcar", "train car", "middle car", "minecart", "mine cart", "mine wagon"};
    static const uint8_t WHOSE[] = {0, 0, 1, 1, 2, 2, 3, 3, 3, 4, 4, 4, 4, 5, 5, 6, 6, 7, 8, 8, 9, 10, 10, 11, 11, 11, 12, 12, 12, 13, 13, 14, 14, 14, 15, 15, 16, 16, 17, 17, 18, 18, 18, 19, 19, 20, 20, 20, 21, 21, 21, 22, 22, 22, 22, 23, 23, 23, 24, 24, 24, 24, 25, 25, 25, 26, 26, 26, 26, 27, 27, 27, 28, 28, 28, 29, 29, 29};
    _Static_assert(sizeof WHOSE / sizeof *WHOSE == sizeof ALL / sizeof *ALL, "each name is somebody's");
    static const char *const STATES[] = {"clean", "dirty", "wrecked"}; static const uint32_t IS[] = {VEHICLE_STATE_CLEAN, VEHICLE_STATE_DIRTY, VEHICLE_STATE_WRECKED};
    Text name = text(b, "kind", "car"); size_t at = SPOT_IN(name, ALL); RVehicleSpec v = {0}; const uint32_t top = 130000;
    if (BAD) return;
    if (at == COUNT(ALL)) {
        const char *near = star_nearest(s, name, ALL, COUNT(ALL)), *all = "";
        for (size_t i = 0; i < COUNT(KINDS); i++) all = call_say(s, "%s%s%s", all, i ? ", " : "", KINDS[i].kind);
        if (near) TOLD("no kind of vehicle named %q; did you mean %q?. Kinds: %s", name, recipe_words(near), all);
        TOLD("no kind of vehicle named %q. Kinds: %s", name, all);
    }
    v.kind = recipe_words(KINDS[WHOSE[at]].kind); at = one_of(b, "state", "clean", STATES, 3); v.look.state = IS[at]; v.wrecked = at == 2;
    double tris = real(b, "tris", KINDS[WHOSE[SPOT_IN(name, ALL)]].tris < top ? KINDS[WHOSE[SPOT_IN(name, ALL)]].tris : top), pixels = 2048.;
    if (tris != trunc(tris) || !among(tris, 0., 1e9)) star_fail(s, "%s is a whole number, not %g", call_what(b, "tris"), tris);
    if (!among(tris, 4000., 400000.)) star_fail(s, "%s is about how many triangles it gets, 4000 to 400000, not %g", call_what(b, "tris"), tris);
    Val t = got(b, "texture");
    if (t.kind == V_BOOL) pixels = t.b ? 2048. : 0.;
    else { pixels = real(b, "texture", 2048.); if (pixels != trunc(pixels) || !among(pixels, 0., 1e9)) star_fail(s, "%s is a whole number, not %g", call_what(b, "texture"), pixels); }
    if (BAD) return;
    v.tris = (uint32_t)tris; v.look.pixels = (uint32_t)pixels;
    uint32_t n = v.look.pixels;
    if (n && (n < 256 || n > 8192 || (n & (n - 1)))) star_fail(s, "%s is the size of its pictures, 256, 512, 1024, 2048, 4096 or 8192, or False for none; not %i", call_what(b, "texture"), (int64_t)n);
    v.look.paint = color(b, "color"); v.look.second = color(b, "second");
    double seed = real(b, "seed", 1.);
    if (seed != trunc(seed) || !among(seed, 0., 1e9)) star_fail(s, "%s is a whole number, not %g", call_what(b, "seed"), seed);
    if (BAD) return;
    v.seed = (uint64_t)seed;
    *out = v;
}
CALL(forge_vehicle) {
    UNUSED_;
    BOUND(b);
    RVehicleSpec v = {0};
    if (!star_bind(s, &b, "forge.vehicle", call_VEHICLE, 7, 1, a[0], a[1])) return WRONG_;
    call_vehicle(&b, &v);
    if (BAD) return WRONG_;
    if (!help(s)->vehicle) return call_later(s, "forge.vehicle");
    CallRoomParts parts = {0}; CallKit k = {0};
    help(s)->vehicle(s, &v, &parts);
    for (size_t i = 0; i < parts.n; i++) ADD(k.parts, (CallPart){parts.p[i].stuff, solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_VEHICLE, .vehicle = {v, parts.p[i].part}})})});
    return call_kit(s, k);
}

// ---- rails that bend, and where a train stands on them (vehicle/rails.c, vehicle/railway.h)
static bool laid(Bound *b, D3s *line, Railway *way) {
    Star *s = b->s;
    Val v = got(b, "path"); const Val *p; size_t n;
    if (!star_a_list(s, v, call_what(b, "path"), &p, &n)) return false;
    for (size_t i = 0; i < n && !BAD; i++) ADD(*line, vec3(s, p[i], call_what(b, "path")));
    if (BAD) return false;
    if (line->n < 2 || line->n > RAILWAY_PLACES) { star_fail(s, "%s is 2 to %i places (x, y, z) that the rails go through, z the top of them, not %i", call_what(b, "path"), (int64_t)RAILWAY_PLACES, (int64_t)line->n); return false; }
    if (!railway_laid(line->p, line->n, way)) { star_fail(s, "%s has two places that are one, or is longer than %g m", call_what(b, "path"), RAILWAY_LONG); return false; }
    return true;
}
CALL(forge_rails) {
    UNUSED_;
    static const char *const KINDS[] = {"wood", "concrete", "mine"}, *const NAMES[] = {"rails", "rails_new", "rails_mine"}, *const STATES[] = {"clean", "dirty", "wrecked"};
    static const double TIGHT[] = {25., 25., 3.}, EACH_METRE[] = {3000., 3400., 2200.};
    OPTIONS(b, "forge.rails", 1, "path", "kind", "state", "seed", "tris", "texture", "part");
    D3s line = {0}; Railway *way = star_room(s, sizeof *way);
    size_t kind = one_of(&b, "kind", "wood", KINDS, 3), at = one_of(&b, "state", "clean", STATES, 3);
    if (BAD || !laid(&b, &line, way)) return WRONG_;
    // A stretch of a longer line, laid again through places of it so near each other that it lies on the same one: its pieces meet without a kink.
    Val piece = got(&b, "part");
    if (given(piece) && piece.kind != V_NONE) {
        D2 of = vec2(s, piece, call_what(&b, "part"));
        if (BAD) return WRONG_;
        double from = of.c[0], to = of.c[1];
        if (!(to - from >= 1.) || (!way->round && !(from >= 0. && to <= way->all + 0.01))) STOP("%s is (from, to), metres along the path, 1 apart at least and within 0 to %g, not (%g, %g)", call_what(&b, "part"), round(way->all * 100.) / 100., from, to);
        size_t n = place(within(ceil((to - from) / 0.5), 3., (double)(RAILWAY_PLACES - 1)));
        line.n = 0;
        for (size_t i = 0; i <= n; i++) ADD(line, railway_at(way, from + (to - from) * (double)i / (double)n));
        if (!railway_laid(line.p, line.n, way)) STOP("%s is no stretch of rails", call_what(&b, "part"));
    }
    if (way->all > 30.05) STOP("rails of %g m are one piece too long for its pictures: 30 m at most, best 10 to 25; make several of it: part=(0, 20), part=(20, 40) ..", round(way->all * 10.) / 10.);
    if (way->tight < TIGHT[kind]) STOP("the rails bend round %g m somewhere, too tight for what runs on them: %g m at least for kind=\"%s\"; put the places of %s further out, or fewer of them", round(way->tight * 10.) / 10., TIGHT[kind], KINDS[kind], call_what(&b, "path"));
    RVehicleSpec v = {.kind = recipe_words(NAMES[kind]), .wrecked = at == 2, .way = line};
    v.look.state = (RVehicleState)at;
    double tris = real(&b, "tris", within(way->all * EACH_METRE[kind], 4000., 130000.)), usual = way->all > 8. && kind != 2 ? 4096. : 2048., pixels = usual, seed = real(&b, "seed", 1.);
    tris = trunc(tris);
    if (!among(tris, 2000., 400000.)) star_fail(s, "%s is about how many triangles it gets, 2000 to 400000, not %g", call_what(&b, "tris"), tris);
    Val t = got(&b, "texture");
    if (t.kind == V_BOOL) pixels = t.b ? usual : 0.; else pixels = real(&b, "texture", usual);
    if (pixels != 0. && !(among(pixels, 256., 8192.) && pixels == trunc(pixels) && !((uint32_t)pixels & ((uint32_t)pixels - 1)))) star_fail(s, "%s is the size of its pictures, 256, 512, 1024, 2048, 4096 or 8192, or False for none; not %g", call_what(&b, "texture"), pixels);
    if (seed != trunc(seed) || !among(seed, 0., 1e9)) star_fail(s, "%s is a whole number, not %g", call_what(&b, "seed"), seed);
    if (BAD) return WRONG_;
    v.tris = (uint32_t)tris; v.seed = (uint64_t)seed; v.look.pixels = (uint32_t)pixels;
    if (!help(s)->vehicle) return call_later(s, "forge.rails");
    CallRoomParts parts = {0}; CallKit k = {0};
    help(s)->vehicle(s, &v, &parts);
    for (size_t i = 0; i < parts.n; i++) ADD(k.parts, (CallPart){parts.p[i].stuff, solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_VEHICLE, .vehicle = {v, parts.p[i].part}})})});
    return call_kit(s, k);
}
/// Where a car stands whose bogies are `apart` metres from each other when its middle is `at` metres along: ((x, y, z), (pitch, 0, yaw)).
CALL(forge_on_rails) {
    UNUSED_;
    OPTIONS(b, "forge.on_rails", 2, "path", "at", "apart");
    D3s line = {0}; Railway *way = star_room(s, sizeof *way);
    double at = real(&b, "at", 0.), apart = real(&b, "apart", 12.);
    if (BAD || !laid(&b, &line, way)) return WRONG_;
    if (!among(apart, 0.1, 60.)) STOP("%s is how far its bogies or axles are from each other, .1 to 60 m, not %g", call_what(&b, "apart"), apart);
    if (!way->round && !among(at, -1e-6, way->all + 1e-6)) STOP("%s is how far along the rails its middle is, 0 to %g here, not %g", call_what(&b, "at"), round(way->all * 100.) / 100., at);
    // Both of its ends on the line, its middle between them: as a long car cuts a bend.
    D3 f = railway_at(way, at + apart / 2.), r = railway_at(way, at - apart / 2.);
    double dx = f.c[0] - r.c[0], dy = f.c[1] - r.c[1], dz = f.c[2] - r.c[2];
    Val place[3], turn[3] = {star_num(-atan2(dz, hypot(dx, dy)) * 180. / 3.14159265358979323846), star_num(0.), star_num(atan2(dx, -dy) * 180. / 3.14159265358979323846)}, both[2];
    for (int c = 0; c < 3; c++) place[c] = star_num((f.c[c] + r.c[c]) / 2.);
    both[0] = star_tuple(s, place, 3); both[1] = star_tuple(s, turn, 3);
    return star_tuple(s, both, 2);
}
const Native call_FORGES[] = {TAKES("vehicle", forge_vehicle), TAKES("rails", forge_rails), TAKES("on_rails", forge_on_rails)};
const size_t call_N_FORGES = COUNT(call_FORGES);

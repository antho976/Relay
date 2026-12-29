// What a recipe calls: `world.pieces("Keep", "castle")` makes the set, and what it gives back puts them on the grid.
#include "kit/kit.h"
#include "call/in.h"

typedef struct { size_t at; } Which;                        // its place among the recipe's sets
static const HostType PIECES;
static RSnapSet *set_of(Star *s, Val self) { return &store(s)->recipe.kits.p[((const Which *)self.host->of)->at]; }
static Text joined(Star *s, const char *a, Text name, const char *b, const char *c) { return recipe_words(call_say(s, "%s%.*s%s%s", a, (int)name.n, name.p, b, c)); }
static Text mesh_name(Star *s, const RSnapSet *k, size_t piece) { return joined(s, "SM_", k->name, "_", snug_piece(piece)->name); }

/// Its names, of one style, for a mistake.
static const char *const *names_in(Star *s, Text style, size_t *n) {
    const char **o = star_room(s, snug_many() * sizeof *o);
    *n = 0;
    for (size_t i = 0; i < snug_many(); i++) if (snug_has(style, i)) o[(*n)++] = snug_piece(i)->name;
    return o;
}
/// One of its pieces by name, or one of the recipe's own: those come after the last.
static size_t named(Star *s, const RSnapSet *k, Text name, const char *who) {
    size_t i = snug_which(name), n;
    if (snug_has(k->snap.style, i)) return i;
    for (size_t j = 0; j < k->own.n; j++) if (recipe_alike(k->own.p[j].name, name)) return snug_many() + j;
    if (BAD) return 0;
    const char *const *all = names_in(s, k->snap.style, &n), *near = star_nearest(s, name, all, n);
    if (near) star_fail(s, "%s: a %t set has no piece %q; did you mean %q?", who, k->snap.style, name, recipe_words(near)); else star_fail(s, "%s: a %t set has no piece %q; it has %t", who, k->snap.style, name, call_listed(s, all, n));
    return 0;
}

static RShape part_of(Star *s, const RSnap *one, uint8_t part) { return solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_GROWN, .grown = {.what = {.is = GROWN_KIND_SNAP, .snap = *one}, .part = part}})}); }
/// Makes the asset of a piece where there is none yet, and says what it is called.
static Text raised(Star *s, const RSnapSet *k, size_t piece) {
    if (piece >= snug_many()) return k->own.p[piece - snug_many()].mesh;
    Text name = mesh_name(s, k, piece); RAssetRecipes *all = &store(s)->recipe.assets;
    for (size_t i = 0; i < all->n; i++) if (recipe_alike(all->p[i].name, name)) return name;
    RSnap one = k->snap; Ids parts = {0}; const SnugPiece *is = snug_piece(piece);
    one.what = recipe_words(is->name);
    Why why = snug_parts(store(s)->m, &one, &parts);
    if (why) { star_fail(s, "%s", why); return name; }
    RAssetRecipe a = {.name = name, .span = here(s)};
    for (size_t i = 0; i < parts.n; i++) {
        RShape shape = part_of(s, &one, (uint8_t)parts.p[i]);
        ADD(a.parts, (RPart){.shape = shape, .mat = joined(s, "", k->name, snug_stuff(k->snap.style, parts.p[i]), ""), .xf = xf_none(), .uv = recipe_uv(&shape), .uvscale = 1., .offset = true, .span = a.span});
    }
    SnugBoxes b = snug_boxes(store(s)->m, &one);
    for (size_t i = 0; i < b.n; i++) ADD(a.hulls, (RHullBox){b.p[i].size, b.p[i].xf});
    SnugSockets o = snug_sockets(store(s)->m, &one);
    for (size_t i = 0; i < o.n; i++) ADD(a.sockets, (RSocket){recipe_words(o.p[i].name), o.p[i].at, d3(0., 0., o.p[i].yaw)});
    RDone d = {.collide = {.is = b.n ? COLLIDE_BOXES : is->is == SNUG_ROOF || is->is == SNUG_GABLE ? COLLIDE_CONVEX : is->is == SNUG_ALONE ? COLLIDE_BOX : COLLIDE_NO}, .ao = 0.10, .sharp = 50.};
    if (d.collide.is == COLLIDE_CONVEX) d.collide.convex = 6;
    ADD(d.lods, 0.);
    a.done = NEW(RDone, d);
    ADD(*all, a);
    return name;
}
static void placed(Star *s, const RSnapSet *k, const SnugPut *p, const Xf *to) {
    static const char LEAF[] = "DoorLeaf"; bool leaf = p->piece < snug_many() && !strcmp(snug_piece(p->piece)->name, LEAF);
    double a = p->yaw * (3.14159265358979323846264338327950288 / 180.), way = atan2(to->m[1][0], to->m[0][0]) * (180. / 3.14159265358979323846264338327950288); D3 at; (void)a;
    for (int i = 0; i < 3; i++) at.c[i] = round((to->m[i][0] * p->at.c[0] + to->m[i][1] * p->at.c[1] + to->m[i][2] * p->at.c[2] + to->m[i][3]) * 1e5) / 1e5 + 0.;
    double yaw = round((p->yaw + way) * 1e4) / 1e4; yaw -= 360. * floor((yaw + 180.) / 360.);
    if (yaw == -180.) yaw = 180.;
    RPlaced o = {.mesh = raised(s, k, p->piece), .at = at, .rot = d3(0., 0., yaw + 0.), .kind = recipe_words(leaf ? "Moves" : "Static"), .props = {.kind = JSON_OBJECT}, .span = here(s)};
    if (leaf) {
        JsonOut j = json_out(store(s)->m, false); JsonWrong w;
        json_open(&j, '{'); json_key(&j, "axis"); json_open(&j, '['); for (int i = 0; i < 3; i++) json_real(&j, i == 2); json_close(&j, ']');
        if (recipe_is(k->snap.style, "station")) { json_key(&j, "slides"); json_real(&j, k->snap.size.c[0] * 0.2); } else { json_key(&j, "turns"); json_real(&j, 105.); }
        json_close(&j, '}');
        if (!json_read(store(s)->m, j.to.p, j.to.n, &o.props, &w)) star_fail(s, "%s", call_say(s, "%s", w.why));
    }
    if (!BAD) ADD(store(s)->recipe.placed, o);
}

// ---- world.pieces("Keep", "castle", cell=4, height=4, colors={"Stone": "#998"})
static double ranged(Bound *b, const char *name, double usual, double lo, double hi) {
    double v = real(b, name, usual);
    if (!among(v, lo, hi)) star_fail(b->s, "%s is from %g to %g, not %g", call_what(b, name), lo, hi, v);
    return v;
}
Val snug_pieces(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "pieces", 1, "name", "style", "cell", "height", "thick", "rise", "age", "seed", "colors", "pieces", "texel");
    RSnapSet k = {.name = text(&b, "name", ""), .span = here(s)}; RSnapSets *all = &store(s)->recipe.kits; Text style = call_one_of(&b, "style", "castle", snug_STYLES, 3);
    if (!star_plain_name(k.name, "_")) star_fail(s, "%s becomes file names: letters, digits and _, not %q", call_what(&b, "name"), k.name);
    if (BAD) return WRONG_;
    SnugUsual u = snug_usual(style); double cell = ranged(&b, "cell", u.cell, 1.5, 12.), most_ = cell * 0.35;
    k.snap = (RSnap){.style = style, .what = T(""), .seed = 1};
    k.snap.size = d3(cell, ranged(&b, "thick", u.thick < most_ ? u.thick : most_, 0.1, most_), ranged(&b, "height", u.high, 2.4, 12.));
    k.snap.rise = u.rise > 0. ? ranged(&b, "rise", u.rise * cell / u.cell, cell * 0.25, cell * 2.) : 0.;
    if (!(u.rise > 0.) && has(&b, "rise")) star_fail(s, "%s: the roofs of a %t are flat", call_what(&b, "rise"), style);
    k.snap.age = call_share(&b, "age", u.age);
    if (has(&b, "seed")) k.snap.seed = call_seeded(&b);
    uint32_t px = count(&b, "texel", 1024, 1);
    if (px != 256 && px != 512 && px != 1024 && px != 2048) star_fail(s, "%s is how many pixels a metre has, 256, 512, 1024 or 2048, not %i", call_what(&b, "texel"), (int64_t)px);
    for (size_t i = 0; i < all->n; i++) if (recipe_alike(all->p[i].name, k.name)) star_fail(s, "there is already a set of pieces named %t", k.name);
    Val colors = got(&b, "colors"), want = got(&b, "pieces"); const Val *keys = NULL; size_t n = 0;
    if (given(colors) && colors.kind != V_DICT) star_fail(s, "%s is a dict from a stuff to its colour, {\"%s\": \"#998877\"}, not %v", call_what(&b, "colors"), snug_stuff(style, 0), colors);
    if (BAD || (given(colors) && !star_items(s, colors, &keys, &n))) return WRONG_;
    for (size_t i = 0; i < n; i++) {
        size_t j = 0; const char *of_[9];
        while (snug_stuff(style, j)) { of_[j] = snug_stuff(style, j); j++; }
        size_t at = 0;
        while (at < j && !recipe_is(said(keys[i]), of_[at])) at++;
        if (at == j) STOP("%s: a %t is of %t, not %v", call_what(&b, "colors"), style, call_listed(s, of_, j), keys[i]);
    }
    for (size_t i = 0; snug_stuff(style, i); i++) {
        const char *stuff = snug_stuff(style, i); RD3Opt c = {0}; SnugLook look; Text name = joined(s, "", k.name, stuff, "");
        for (size_t j = 0; j < n; j++) if (recipe_is(said(keys[j]), stuff)) c = (RD3Opt){true, call_color(s, star_get(s, colors, keys[j]), call_what(&b, "colors"))};
        if (BAD) return WRONG_;
        if (!snug_look(store(s)->m, &k.snap, stuff, &c, &look)) STOP("nothing paints %q", recipe_words(stuff));
        for (size_t j = 0; j < store(s)->stuffs.n; j++) if (recipe_alike(store(s)->stuffs.p[j].name, name)) STOP("there is already a material named %t: give the set another name", name);
        if (look.tiled) {
            RTile t = {.name = joined(s, "T_", name, "", ""), .size = (uint32_t)exp2(round(log2(look.metres * px))), .metres = look.metres, .layers = look.coats, .green = GREEN_UNREAL, .out = TEX_OUT_PNG, .span = k.span};
            ADD(store(s)->recipe.tiles, t);
        }
        look.stuff.name = name; look.stuff.span = k.span;
        if (!look.tiled || look.stuff.other.is) ADD(store(s)->stuffs, look.stuff);
    }
    ADD(*all, k);
    RSnapSet *to = &all->p[all->n - 1]; const Val *p = NULL; size_t many = 0; bool used = is_text(want) && recipe_is(said(want), "used");
    if (given(want) && want.kind != V_NONE && !used && !star_a_list(s, want, call_what(&b, "pieces"), &p, &many)) return WRONG_;
    for (size_t i = 0; i < (p ? many : snug_many()) && !used && !BAD; i++) {
        size_t is = p ? named(s, to, said(p[i]), call_what(&b, "pieces")) : i;
        if (BAD || !snug_has(style, is)) continue;
        Text mesh = raised(s, to, is);
        if (!BAD) ADD(to->pieces, mesh);
    }
    return BAD ? WRONG_ : star_host(s, &PIECES, NEW(Which, (Which){all->n - 1}));
}

// ---- k.put("Wall", (0, 0, 1), "n")
static char side_said(Star *s, Text t, const char *who) {
    static const char *const LONG_[] = {"n", "e", "s", "w", "north", "east", "south", "west"};
    for (size_t i = 0; i < 8; i++) if (recipe_is(t, LONG_[i])) return LONG_[i][0];
    star_fail(s, "%s is \"n\", \"e\", \"s\" or \"w\", not %q", who, t);
    return 'n';
}
static size_t like_of(const RSnapSet *k, size_t piece) { return piece < snug_many() ? piece : snug_which(k->own.p[piece - snug_many()].like); }
CALL(set_put) {
    UNUSED_;
    OPTIONS(b, "put", 2, "piece", "at", "side", "fill");
    RSnapSet *k = set_of(s, self); Text name = text(&b, "piece", ""); double at[3] = {0.}; Val v = got(&b, "at");
    if (BAD) return WRONG_;
    if (!call_tried(s, v, at, 3) && !call_tried(s, v, at, 2)) STOP("%s is (column, row) or (column, row, storey), counted in cells from the south-west, not %v", call_what(&b, "at"), v);
    size_t piece = named(s, k, name, call_what(&b, "piece")); char side = side_said(s, text(&b, "side", "n"), call_what(&b, "side")); bool fill = flag(&b, "fill", true);
    if (BAD) return WRONG_;
    piece = snug_sided(piece, side);
    SnugPut p = {.piece = piece}; Xf none = xf_none(); D3 in;
    snug_where(&k->snap, like_of(k, piece), at[0], at[1], at[2], side, &p.at, &p.yaw);
    placed(s, k, &p, &none);
    size_t into = fill && piece < snug_many() ? snug_filled(store(s)->m, &k->snap, piece, &in) : snug_many();
    if (into < snug_many()) { Xf x = xf_at(p.at, d3(0., 0., p.yaw)); p = (SnugPut){.piece = into, .at = in}; placed(s, k, &p, &x); }
    return BAD ? WRONG_ : star_none();
}
/// (column, row, side) or (column, row, side, storey) of one piece.
static void marked(Star *s, SnugMarks *to, size_t piece, Val v, const char *who) {
    const Val *p; size_t n;
    if (!star_a_list(s, v, who, &p, &n)) return;
    for (size_t i = 0; i < n; i++) {
        const Val *q; size_t many; double x[3] = {0.};
        if (p[i].kind != V_TUPLE && p[i].kind != V_LIST) { star_fail(s, "%s is a list of (column, row, side) or (column, row, side, storey), such as [(1, 0, \"s\")], not of %v", who, p[i]); return; }
        if (!star_a_list(s, p[i], who, &q, &many)) return;
        if (many < 3 || many > 4 || !is_text(q[2])) { star_fail(s, "%s is a list of (column, row, side) or (column, row, side, storey), such as [(1, 0, \"s\")], not of %v", who, p[i]); return; }
        x[0] = num(s, q[0], who); x[1] = num(s, q[1], who); x[2] = many > 3 ? num(s, q[3], who) : 0.;
        for (int k = 0; k < 3; k++) if (!BAD && !(x[k] == floor(x[k]) && among(x[k], 0., 64.))) star_fail(s, "%s counts cells from 0, not %g", who, x[k]);
        char side = side_said(s, said(q[2]), who);
        if (BAD) return;
        ADD(*to, (SnugMark){(int32_t)x[0], (int32_t)x[1], side, (uint32_t)x[2], piece});
    }
}
CALL(set_build) {
    UNUSED_;
    OPTIONS(b, "build", 1, "plan", "storeys", "doors", "windows", "own", "roof", "at", "yaw", "seed");
    static const char *const ROOFS[] = {"gable", "hip", "flat", "cone", "none"};
    RSnapSet *k = set_of(s, self); SnugPlan p = {.seed = 1}; const Val *rows, *keys; size_t n; Val v = got(&b, "plan"); SnugPuts out = {0};
    if (!star_a_list(s, v, call_what(&b, "plan"), &rows, &n)) return WRONG_;
    for (size_t i = 0; i < n; i++) { if (!is_text(rows[i])) STOP("%s is a list of rows, from the north down, such as [\"##\", \"##\"], not of %v", call_what(&b, "plan"), rows[i]); ADD(p.rows, said(rows[i])); }
    p.storeys = count(&b, "storeys", 1, 1); p.windows = call_share(&b, "windows", 0.4);
    p.roof = call_one_of(&b, "roof", recipe_is(k->snap.style, "townhouse") ? "gable" : "flat", ROOFS, COUNT(ROOFS));
    if (has(&b, "seed")) p.seed = call_seeded(&b);
    D3 at = three(&b, "at", d3(0., 0., 0.)); double yaw = real(&b, "yaw", 0.);
    if (BAD) return WRONG_;
    if (has(&b, "doors")) marked(s, &p.marks, snug_which(T("Door")), got(&b, "doors"), call_what(&b, "doors"));
    v = got(&b, "own");
    if (!BAD && given(v)) {
        if (v.kind != V_DICT) STOP("%s is a dict from a piece to where it goes, {\"Arch\": [(1, 0, \"s\")]}, not %v", call_what(&b, "own"), v);
        if (!star_items(s, v, &keys, &n)) return WRONG_;
        for (size_t i = 0; i < n && !BAD; i++) {
            size_t is = named(s, k, said(keys[i]), call_what(&b, "own"));
            if (!BAD && snug_piece(like_of(k, is))->is != SNUG_WALL) STOP("%s: only what stands where a wall does, not %q; k.put() puts any piece anywhere", call_what(&b, "own"), said(keys[i]));
            if (!BAD) marked(s, &p.marks, is, star_get(s, v, keys[i]), call_what(&b, "own"));
        }
    }
    if (BAD) return WRONG_;
    for (size_t i = 0; i < k->own.n; i++) ADD(p.likes, (uint32_t)snug_which(k->own.p[i].like));
    Why why = snug_lay(store(s)->m, &k->snap, &p, &out);
    if (why) STOP("build(): %s", why);
    if (out.n > 20000) STOP("build(): %i pieces are more than one call puts down, 20000", (int64_t)out.n);
    Xf to = xf_at(at, d3(0., 0., yaw));
    for (size_t i = 0; i < out.n && !BAD; i++) placed(s, k, &out.p[i], &to);
    return BAD ? WRONG_ : star_int((int64_t)out.n);
}
/// The solids of one of its pieces, each called what its material is: what a piece of one's own begins with, so that it fits as that one does.
CALL(set_shape) {
    UNUSED_;
    OPTIONS(b, "shape", 1, "piece");
    const RSnapSet *k = set_of(s, self); size_t piece = named(s, k, text(&b, "piece", ""), call_what(&b, "piece")); Ids parts = {0}; CallKit o = {0};
    if (BAD) return WRONG_;
    if (piece >= snug_many()) STOP("%s: %q is an asset of yours, not one of the pieces it makes", call_what(&b, "piece"), k->own.p[piece - snug_many()].name);
    RSnap one = k->snap; one.what = recipe_words(snug_piece(piece)->name);
    Why why = snug_parts(store(s)->m, &one, &parts);
    if (why) STOP("%s", why);
    for (size_t i = 0; i < parts.n; i++) ADD(o.parts, (CallPart){joined(s, "", k->name, snug_stuff(one.style, parts.p[i]), ""), part_of(s, &one, (uint8_t)parts.p[i])});
    return call_kit(s, o);
}
CALL(set_own) {
    UNUSED_;
    OPTIONS(b, "own", 2, "name", "asset", "like");
    RSnapSet *k = set_of(s, self); RSnapOwn o = {.name = text(&b, "name", "")}; Text like = text(&b, "like", "Wall");
    if (BAD) return WRONG_;
    o.mesh = call_named(s, got(&b, "asset"), call_what(&b, "asset"));
    if (BAD) return WRONG_;
    size_t is = snug_which(like), n;
    if (!snug_has(k->snap.style, is)) { const char *const *all = names_in(s, k->snap.style, &n); STOP("%s is one of its pieces, %t, not %q", call_what(&b, "like"), call_listed(s, all, n), like); }
    if (!star_plain_name(o.name, "_") || snug_has(k->snap.style, snug_which(o.name))) STOP("%s: a name of its own, letters, digits and _, that no piece of the set has; not %q", call_what(&b, "name"), o.name);
    for (size_t i = 0; i < k->own.n; i++) if (recipe_alike(k->own.p[i].name, o.name)) STOP("own(): there is already a piece named %t", o.name);
    o.like = recipe_words(snug_piece(is)->name);
    ADD(k->own, o);
    return star_none();
}
CALL(set_spread) {
    UNUSED_;
    OPTIONS(b, "spread", 0, "at", "wide");
    RSnapSet *k = set_of(s, self); D3 at = three(&b, "at", d3(0., 0., 0.)); uint32_t wide = count(&b, "wide", 8, 1); double step = k->snap.size.c[0] * 1.9; uint32_t n = 0;
    if (BAD) return WRONG_;
    for (size_t i = 0; i < snug_many() + k->own.n && !BAD; i++) {
        if (i < snug_many() && !snug_has(k->snap.style, i)) continue;
        Xf to = xf_move(d3(at.c[0] + n % wide * step, at.c[1] - n / wide * step, at.c[2])); SnugPut p = {.piece = i};
        placed(s, k, &p, &to); n++;
    }
    return BAD ? WRONG_ : star_none();
}
static Text show_set(Star *s, Val v) { const RSnapSet *k = set_of(s, v); return recipe_words(call_say(s, "pieces(%.*s, %.*s)", (int)k->name.n, k->name.p, (int)k->snap.style.n, k->snap.style.p)); }
static Val attr_set(Star *s, Val v, Text name) {
    const RSnapSet *k = set_of(s, v);
    if (recipe_is(name, "cell")) return star_num(k->snap.size.c[0]);
    if (recipe_is(name, "height")) return star_num(k->snap.size.c[2]);
    if (recipe_is(name, "thick")) return star_num(k->snap.size.c[1]);
    if (!recipe_is(name, "names")) return (Val){0};
    size_t n; const char *const *all = names_in(s, k->snap.style, &n); Val *p = star_room(s, (n + 1) * sizeof *p);
    for (size_t i = 0; i < n; i++) p[i] = star_text(s, recipe_words(all[i]));
    return star_list(s, p, n);
}
static const Native ON_PIECES[] = {TAKES("put", set_put), TAKES("build", set_build), TAKES("own", set_own), TAKES("shape", set_shape), TAKES("spread", set_spread)};
static const HostType PIECES = {.name = "pieces", .methods = ON_PIECES, .n = COUNT(ON_PIECES), .attr = attr_set, .show = show_set};

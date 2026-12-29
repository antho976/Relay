// Marks on what is there: `tex.decal`, a sheet of them, and `put()` of such a sheet. What they look like and where they come to lie is c/decal's.
#include "call/in.h"
#include "decal/kinds.h"

static const DecalKind *kind_of(Bound *b) {
    Star *s = b->s;
    const Text t = text(b, "kind", "");
    const char *all[64];
    size_t n = 0;
    for (; n < decal_many && n < COUNT(all); n++) { all[n] = decal_kinds[n].name; if (recipe_is(t, all[n])) return &decal_kinds[n]; }
    if (BAD) return NULL;
    const char *near = star_nearest(s, t, all, n);
    // A sort said where its kind is meant: tex.decal("T_X", "boot").
    for (size_t i = 0; i < n; i++) for (size_t k = 0; k < COUNT(decal_kinds[i].like) && decal_kinds[i].like[k]; k++) if (recipe_is(t, decal_kinds[i].like[k])) { star_fail(s, "tex.decal() has no kind %q; that is one of %q: tex.decal(name, \"%s\", like=%q)", t, recipe_words(decal_kinds[i].name), decal_kinds[i].name, t); return NULL; }
    if (near) star_fail(s, "tex.decal() has no kind %q; did you mean %q?", t, recipe_words(near)); else star_fail(s, "tex.decal() has no kind %q; there are %t", t, call_listed(s, all, n));
    return NULL;
}
static RTextOpt like_of(Bound *b, const DecalKind *k) {
    Star *s = b->s;
    if (!has(b, "like")) return (RTextOpt){0};
    const Text t = text(b, "like", "");
    size_t n = 0;
    for (; n < COUNT(k->like) && k->like[n]; n++) if (recipe_is(t, k->like[n])) return (RTextOpt){true, recipe_words(k->like[n])};
    const char *near = star_nearest(s, t, k->like, n);
    if (near) star_fail(s, "%s of %q is not %q; did you mean %q?", call_what(b, "like"), recipe_words(k->name), t, recipe_words(near)); else star_fail(s, "%s of %q is %t, not %q", call_what(b, "like"), recipe_words(k->name), call_listed(s, k->like, n), t);
    return (RTextOpt){0};
}
static RTexts words_of(Bound *b, const DecalKind *k) {
    Star *s = b->s;
    RTexts o = {0};
    const Val v = got(b, "text"), *p;
    size_t n = 0;
    if (!given(v)) return o;
    if (!k->says) { star_fail(s, "%s is for what has words: poster, graffiti, writing, road and sign, not %q", call_what(b, "text"), recipe_words(k->name)); return o; }
    if (is_text(v)) { ADD(o, text(b, "text", "")); return o; }
    if (!star_a_list(s, v, call_what(b, "text"), &p, &n)) return o;
    for (size_t i = 0; i < n && !BAD; i++) { if (!is_text(p[i])) star_fail(s, "%s is a text or a list of them, one a mark; %v is none", call_what(b, "text"), p[i]); else ADD(o, said(p[i])); }
    return o;
}
Val call_decal(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "tex.decal", 2, "name", "kind", "like", "n", "wide", "color", "text", "age", "wet", "mat", "size", "seed", "green", "out");
    const DecalKind *k = kind_of(&b);
    if (!k) return WRONG_;
    RTiles *all = &store(s)->recipe.tiles;
    RTile t = {.name = text(&b, "name", ""), .green = GREEN_UNREAL, .out = TEX_OUT_PNG, .span = here(s)};
    RDecal d = {.kind = recipe_words(k->name), .like = like_of(&b, k)};
    if (BAD) return WRONG_;
    const DecalKind as = decal_as(k, d.like.is ? d.like.v.p : NULL);
    d.n = count(&b, "n", as.n, 1); d.wide = call_above(&b, "wide", as.wide); d.tall = as.tall; d.text = words_of(&b, k);
    d.age = call_share(&b, "age", .3); d.seed = call_seeded(&b);
    if (has(&b, "wet")) d.wet = (RRealOpt){true, call_share(&b, "wet", 1.)};
    if (has(&b, "color")) d.color = (RD3Opt){true, call_color(s, got(&b, "color"), call_what(&b, "color"))};
    const bool own = !strcmp(k->name, "own");
    if (own != has(&b, "mat")) star_fail(s, own ? "tex.decal(name, \"own\") is a patch of a material: mat=tex.like(\"rust\")" : "%s is for kind \"own\", a patch of any material; %q has its own look, and color=", call_what(&b, "mat"), d.kind);
    if (has(&b, "mat")) t.layers = call_layers(s, got(&b, "mat"), "tex.decal() `mat`");
    if (BAD) return WRONG_;
    if (d.n > 64) star_fail(s, "%s is how many differ on one sheet, 1 to 64, not %i", call_what(&b, "n"), (int64_t)d.n);
    if (!among(d.wide, .01, 40.)) star_fail(s, "%s is how wide one mark is, .01 to 40 metres, not %g", call_what(&b, "wide"), d.wide);
    if (d.text.n > d.n && !has(&b, "n")) d.n = (uint32_t)d.text.n;
    if (BAD) return WRONG_;
    t.metres = decal_grid(d.n, d.wide, d.tall, as.runs).metres;
    // Sharp from a step away: some 700 pixels a metre, words and fine cracks more, where the sheet allows it.
    uint32_t size = 512;
    while (size < 2048 && size < t.metres * (as.says ? 1400. : 700.)) size *= 2;
    t.size = count(&b, "size", size, 64);
    if (t.size & (t.size - 1) || t.size > 8192) star_fail(s, "%s should be a power of two up to 8192, as engines want it, not %i", call_what(&b, "size"), (int64_t)t.size);
    const Text green = text(&b, "green", "unreal"), out = text(&b, "out", "png");
    if (recipe_is(green, "godot")) t.green = GREEN_GODOT; else if (!recipe_is(green, "unreal")) star_fail(s, "%s should be \"unreal\" (green down) or \"godot\" (green up), not %q", call_what(&b, "green"), green);
    if (recipe_is(out, "png16")) t.out = TEX_OUT_PNG16; else if (recipe_is(out, "dds")) t.out = TEX_OUT_DDS; else if (!recipe_is(out, "png")) star_fail(s, "%s is \"png\", \"png16\" or \"dds\", not %q", call_what(&b, "out"), out);
    // As small as a mark may be drawn.
    if (!BAD && t.size / t.metres * least(d.wide, d.wide * d.tall) < 16.) star_fail(s, "%i of %q on %i pixels are too small to be seen: fewer with n=, or size=%i", (int64_t)d.n, d.kind, (int64_t)t.size, (int64_t)t.size * 2);
    if (!star_plain_name(t.name, "_-")) star_fail(s, "tex.decal() `name` becomes file names: letters, digits, _ and -, not %q", t.name);
    for (size_t i = 0; i < all->n; i++) if (recipe_alike(all->p[i].name, t.name)) star_fail(s, "there is already a tile named %t", t.name);
    if (BAD) return WRONG_;
    t.decal = NEW(RDecal, d);
    ADD(*all, t);
    return star_text(s, t.name);
}

// ---- put()
static const RTile *sheet_named(Star *s, Text name) { const RTiles *l = &store(s)->recipe.tiles; for (size_t i = 0; i < l->n; i++) if (l->p[i].decal && recipe_alike(l->p[i].name, name)) return &l->p[i]; return NULL; }
bool call_is_decal(Star *s, Val v) { return is_text(v) && sheet_named(s, said(v)); }
static const char *const WHERE[] = {"any", "floor", "wall", "ceiling", "foot", "under"};
Val call_marked(Star *s, const Val *a) {
    static const char *const NAMES[] = {"sheet", "at", "way", "turn", "wide", "pick", "on", "n", "per_m2", "where", "near", "off", "along", "every", "seed", "round"};
    BOUND(b);
    const Val by_place[2] = {a[0], a[1]};
    if (!star_bind(s, &b, "put", NAMES, COUNT(NAMES), 1, star_tuple(s, by_place, given(a[1]) && a[1].kind != V_NONE ? 2 : 1), a[5])) return WRONG_;
    const RTile *t = sheet_named(s, said(a[0]));
    if (!t) STOP("no sheet of marks is named %q", said(a[0]));
    const RDecal *d = t->decal;
    const DecalKind as = decal_as(decal_kind(d->kind.p), d->like.is ? d->like.v.p : NULL);
    if (given(a[4]) && a[4].kind != V_NONE) STOP("put() of a mark has no `rot`: it lies on what is there; turn= turns it on that, in degrees");
    if (given(a[3]) && a[3].kind != V_NONE) STOP("put() of a mark has no `kind`");
    RMark m = {.sheet = t->name, .where = recipe_words(as.lies == DECAL_FLOOR ? "floor" : as.lies == DECAL_WALL ? "wall" : "any"), .span = here(s)};
    const bool at = has(&b, "at"), along = has(&b, "along"), many = has(&b, "n") || has(&b, "per_m2");
    const bool around = at && has(&b, "n") && !has(&b, "per_m2");
    if (at + along + many != 1 && !(around && !along)) STOP("put() of a mark says where: at=(x, y, z) for one, and n= and round= for more about it; n= or per_m2= to strew it by where=, near= and off=; or along=[points]");
    if (at) {
        double p[3];
        if (call_tried(s, got(&b, "at"), p, 3)) m.at = (RD3Opt){true, d3(p[0], p[1], p[2])};
        else { const D2 q = vec2(s, got(&b, "at"), "put() at"); m.at = (RD3Opt){true, d3(q.c[0], q.c[1], 0.)}; m.above = true; }
        if (m.above && as.lies == DECAL_WALL && !BAD) star_fail(s, "%q goes on a wall: at=(x, y, z), or way= which way it is thrown from there", m.sheet);
    }
    if (has(&b, "way")) {
        m.way = (RD3Opt){true, three(&b, "way", d3(0., 0., 0.))};
        if (!BAD && !(dlen(m.way.v) > 1e-9)) star_fail(s, "%s is a direction, (0, 1, 0), and this has no length", call_what(&b, "way"));
        if (many && !at) star_fail(s, "%s goes with at= or along=", call_what(&b, "way"));
        m.above = false;
    }
    m.turn = maybe(&b, "turn");
    if (!m.turn.is && given(a[2]) && a[2].kind != V_NONE) m.turn = (RRealOpt){true, num(s, a[2], "put() yaw")};
    if (m.turn.is) call_turned(s, m.turn.v, "put() `turn`");
    if (has(&b, "wide")) m.wide = (RRealOpt){true, call_above(&b, "wide", 1.)};
    if (m.wide.is && !BAD && !among(m.wide.v, .005, 100.)) star_fail(s, "%s is how wide it lies there, .005 to 100 metres, not %g", call_what(&b, "wide"), m.wide.v);
    if (has(&b, "pick")) { m.pick = (RU32Opt){true, count(&b, "pick", 0, 0)}; if (!BAD && m.pick.v >= d->n) star_fail(s, "%s is which of the sheet's %i, from 0, not %i", call_what(&b, "pick"), (int64_t)d->n, (int64_t)m.pick.v); }
    m.on = call_assets(&b, "on");
    if (has(&b, "round") && !around) star_fail(s, "%s is how far from at= the n= of them go, in metres: with both", call_what(&b, "round"));
    if (around) {
        m.n = (RU32Opt){true, count(&b, "n", 1, 1)};
        m.round = (RRealOpt){true, has(&b, "round") ? call_above(&b, "round", 1.) : 1.};
        if (m.n.v > 512) star_fail(s, "%s is at most 512 about one place, not %i", call_what(&b, "n"), (int64_t)m.n.v);
    }
    if (many && !around) {
        if (has(&b, "n") && has(&b, "per_m2")) STOP("put() takes n= how many in all, or per_m2= how many on a square metre: one of them");
        if (has(&b, "n")) m.n = (RU32Opt){true, count(&b, "n", 1, 1)}; else m.per_m2 = (RRealOpt){true, call_above(&b, "per_m2", 1.)};
        if (m.n.is && m.n.v > 4096) star_fail(s, "%s is at most 4096, not %i: an engine draws each", call_what(&b, "n"), (int64_t)m.n.v);
        m.where = call_one_of(&b, "where", m.where.p, WHERE, COUNT(WHERE));
        m.near = call_reaches(&b, "near", 1.5); m.off = call_reaches(&b, "off", .5);
    } else for (int i = 0; i < 3; i++) if (has(&b, ((const char *const[]){"where", "near", "off"})[i])) star_fail(s, "%s says where many are strewn: with n= or per_m2=", call_what(&b, ((const char *const[]){"where", "near", "off"})[i]));
    if (along) {
        const Val v = got(&b, "along"), *p;
        size_t n = 0;
        if (!star_a_list(s, v, "put() `along`", &p, &n)) return WRONG_;
        double q[3];
        m.above = n && !call_tried(s, p[0], q, 3) && !m.way.is;
        if (m.above) { const D2s flat = call_points2(s, v, "put() `along`"); for (size_t i = 0; i < flat.n; i++) ADD(m.along, d3(flat.p[i].c[0], flat.p[i].c[1], 0.)); } else m.along = call_points3(s, v, "put() `along`");
        if (!BAD && m.along.n < 2) star_fail(s, "put() `along` is a line of two points or more");
        if (m.along.n > 10000) star_fail(s, "put() `along` has %i points, more than 10000", (int64_t)m.along.n);
    }
    if (has(&b, "every")) { m.every = (RRealOpt){true, call_above(&b, "every", 1.)}; if (!along) star_fail(s, "%s is how many metres from one to the next along= a line", call_what(&b, "every")); }
    m.seed = count(&b, "seed", (uint32_t)store(s)->recipe.marks.n + 1, 0);
    if (BAD) return WRONG_;
    ADD(store(s)->recipe.marks, m);
    return star_none();
}

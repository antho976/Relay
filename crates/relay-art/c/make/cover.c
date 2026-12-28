// `tex.cover()`, `tex.over()` and `tex.water()`: materials laid on by how a surface faces, and what settles them once a recipe has run.
// src/star_cover.rs. A file of its own, above both c/call, whose calls these are, and c/stuff, which has the covers.
#include "call/in.h"
#include "mats/mats.h"
#include "mats/names.h"
#include "stuff/cover.h"
#include "stuff/nature.h"
#include "stuff/water.h"

Val make_over(CALL_ARGS), make_watery(CALL_ARGS), make_covering(CALL_ARGS);
void make_laid(Star *s, Text name, Text like, RSpan span), make_covered(Star *s);
void make_mean(void *of, const RLayers *layers, double metres, double out[4]);      // cover_mean.c

static const char *quoted(Star *s, Text t) { Text q = star_repr(s, star_text(s, t)); return call_say(s, "%.*s", (int)q.n, q.p); }
static Text show_over(Star *s, Val v) { return recipe_words(call_say(s, "tex.over(%s)", quoted(s, ((const CoverStuff *)v.host->of)->word))); }
static const HostType OVER = {.name = "tex_over", .show = show_over};
static double metric(Bound *b, const char *n, double usual) {
    double v = real(b, n, usual);
    if (!(v > 0.01 && v < 1e4)) star_fail(b->s, "%s is in metres, over 0, not %g", call_what(b, n), v);
    return v;
}
static bool known(Text n) { for (int i = 0; i < NATURE_KINDS; i++) if (recipe_is(n, nature_names[i])) return true; for (int i = 0; i < MATS_NAMES; i++) if (recipe_is(n, mats_names[i])) return true; return false; }
static bool dyed(Mem *m, Text n, RD3Opt own, uint32_t seed, RLayers *out) {
    MatsLook l = mats_usual();
    l.color = own;
    l.seed = seed;
    return mats_made(m, n, &l, out);
}
/// A painted stuff by its name or its layers, and what to call it.
static CoverStuff stuff(Star *s, Val v, RD3Opt own, uint32_t seed, const char *what) {
    CoverStuff o = {0};
    if (BAD) return o;
    if (is_text(v)) {
        o.word = said(v);
        if (dyed(store(s)->m, o.word, own, seed, &o.layers) && known(o.word)) return o;
        const char *near = star_nearest(s, o.word, mats_names, MATS_NAMES);
        if (near) star_fail(s, "%s: no ready stuff %q; did you mean %q?", what, o.word, recipe_words(near));
        else star_fail(s, "%s: no ready stuff %q; out of doors there are %t, and all that tex.like() has", what, o.word, call_listed(s, nature_names, NATURE_KINDS));
        return o;
    }
    if (own.is) star_fail(s, "%s: color= colours a ready one; this one has colours of its own", what);
    o.layers = call_layers(s, v, what);
    o.word = recipe_words("stuff");
    return o;
}
static D3 hex(const char *c) { D3 o = {0}; if (!call_hex(recipe_words(c), &o)) give_up("a ready colour that is none"); return o; }
static RD3Opt hexed(const char *c) { return c ? (RD3Opt){true, hex(c)} : (RD3Opt){0}; }
/// Snow of a ready cover lies where the land it is on is high: `snow` says from where, once that land is known.
static RD2Opt snowline(const char *of, Text like) { return strcmp(of, "snowfield") ? (RD2Opt){0} : recipe_is(like, "alpine") ? (RD2Opt){true, {{1., 1.}}} : (RD2Opt){true, {{0., 0.}}}; }
static CoverStuff ready_one(Star *s, const char *of, RD3Opt color, uint32_t seed) {
    CoverStuff o = {.word = recipe_words(of)};
    if (!dyed(store(s)->m, o.word, color, seed, &o.layers)) give_up("a ready cover of a stuff there is not");
    return o;
}

static bool made(void *of, Mem *m, const char *name, D3 color, uint32_t seed, RLayers *out) { (void)of; return dyed(m, recipe_words(name), (RD3Opt){true, color}, seed, out); }
/// world::in_blocks
static bool in_blocks(void *of, const RShape *s) {
    if (s->is != SHAPE_SOLID) return false;
    const RSolid *o = s->solid;
    if (o->is == SOLID_MOVED) return in_blocks(of, &o->moved.of);
    if (o->is != SOLID_MODEL) return false;
    const ROp *p = o->model;
    const RShapes *more = NULL;
    if (p->is == OP_COPIES) more = &p->copies.of;
    else if (p->is == OP_GROWN) {
        uint32_t k = p->grown.what.is;
        if (k == GROWN_KIND_KIT || k == GROWN_KIND_PAVING || k == GROWN_KIND_HOUSE) return true;
        if (k == GROWN_KIND_RUIN) more = &p->grown.what.ruin.of;
    }
    for (size_t i = 0; more && i < more->n; i++) if (in_blocks(of, &more->p[i])) return true;
    return false;
}
static CoverHelp helped(Star *s) { return (CoverHelp){.of = s, .mean = make_mean, .made = made, .in_blocks = in_blocks}; }

/// What lies on a cover's rock by a rule: how it faces, how high it is, in what share of places.
Val make_over(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "tex.over", 1, "like", "up", "height", "share", "patch", "ragged", "low", "metres", "color", "seed", "bed", "path", "dry");
    RD3Opt own = {0};
    if (has(&b, "color")) own = (RD3Opt){true, call_color(s, got(&b, "color"), "tex.over() `color`")};
    uint32_t seed = count(&b, "seed", 1, 0);
    CoverStuff o = stuff(s, got(&b, "like"), own, seed, "tex.over()");
    double dry = call_share(&b, "dry", cover_dries(o.word));
    D2 up = {{0.55, 0.8}};
    RD2Opt height = {0};
    if (has(&b, "up")) up = vec2(s, got(&b, "up"), call_what(&b, "up"));
    if (!among(up.c[0], -1.2, 1.2) || !among(up.c[1], -1.2, 1.2) || up.c[0] == up.c[1])
        star_fail(s, "tex.over() `up` is (none, all) by how a surface faces: 1 straight up, 0 a wall, -1 a ceiling; (.5, .8) lies on what faces up, (.8, .6) on what is steep; not (%g, %g)", up.c[0], up.c[1]);
    if (has(&b, "height")) height = (RD2Opt){true, vec2(s, got(&b, "height"), call_what(&b, "height"))};
    if (height.is && height.v.c[0] == height.v.c[1]) star_fail(s, "tex.over() `height` is (none, all) in metres: (40, 60) lies high up, (3, 1) low down");
    double part = call_share(&b, "share", 1.), patch = metric(&b, "patch", 7.), ragged = call_share(&b, "ragged", 0.5), low = call_share(&b, "low", 0.), bed = call_share(&b, "bed", 0.), path = call_share(&b, "path", 0.);
    o.coat = cover_coat(metric(&b, "metres", 2.2), up);
    if (BAD) return WRONG_;
    o.coat.height = height; o.coat.share = part; o.coat.patch = patch; o.coat.ragged = ragged; o.coat.low = low; o.coat.bed = bed; o.coat.path = path; o.coat.dry = dry;
    return star_host(s, &OVER, NEW(CoverStuff, o));
}

static double times(Bound *b, const char *n, double usual) {
    double v = real(b, n, 1.);
    if (!among(v, 0., 10.)) star_fail(b->s, "%s is times its own, 0 to 10, not %g", call_what(b, n), v);
    return v * usual;
}
/// How water looks: a stream, a sea, a fall. What the materials of world.water(), world.falls() and world.terraces() are.
Val make_watery(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "tex.water", 1, "name", "like", "color", "clear", "murk", "ripple", "foam", "speed");
    Text name = text(&b, "name", "");
    if (BAD) return WRONG_;
    if (!name.n) STOP("tex.water() needs the name a part's `mat` has: \"Water\", or \"Falls\"");
    bool fall = false;
    for (size_t i = 0; i + 4 <= name.n; i++) fall |= !memcmp(name.p + i, "Fall", 4);
    Text like = text(&b, "like", fall ? "falls" : "stream");
    if (BAD) return WRONG_;
    WaterReady r;
    if (!water_ready(like, &r)) {
        const char *near = star_nearest(s, like, water_names, WATER_KINDS);
        if (near) STOP("tex.water() `like`: no water is like %q; did you mean %q?", like, recipe_words(near));
        STOP("tex.water() `like`: no water is like %q; there are %t", like, call_listed(s, water_names, WATER_KINDS));
    }
    bool falls = recipe_is(like, "falls");
    RWater w = water_plain(name, falls, here(s));
    w.color = has(&b, "color") ? call_color(s, got(&b, "color"), "tex.water() `color`") : r.color;
    for (int k = 0; k < 3; k++) w.color.c[k] = within(w.color.c[k], 0.01, 0.99);
    w.clear = metric(&b, "clear", r.clear);
    w.murk = call_share(&b, "murk", r.murk);
    w.ripple = times(&b, "ripple", r.ripple);
    w.foam = times(&b, "foam", r.foam);
    w.speed = within(real(&b, "speed", falls ? 6. : 1.6), 0., 60.);
    if (BAD) return WRONG_;
    RWaters *all = &store(s)->recipe.waters;
    for (size_t i = 0; i < all->n; i++) if (recipe_alike(all->p[i].name, name)) STOP("tex.water(%q) was said already at %t:%i:%i", name, all->p[i].span.file, (int64_t)all->p[i].span.line, (int64_t)all->p[i].span.col);
    ADD(*all, w);
    return star_none();
}

static double dry_of(Text word, RRealOpt dry) { double own = cover_dries(word); return !dry.is ? own : own > 0. ? dry.v : 0.; }
static CoverStuff laid_over(Star *s, const CoverOver *o, uint32_t seed, double much, Text like, RRealOpt dry) {
    CoverStuff x = ready_one(s, o->of, hexed(o->color), seed);
    x.coat = cover_coat(o->metres, o->up);
    x.coat.share = o->share; x.coat.patch = o->patch; x.coat.low = o->low; x.coat.bed = o->bed; x.coat.path = o->path; x.coat.dry = dry_of(x.word, dry); x.coat.height = snowline(o->of, like);
    if (much != 1.) { x.coat.share = least(o->share * much, 1.); x.coat.low = least(o->low * much, 1.); }
    return x;
}
/// A material laid on by how a surface faces, in the world's metres: for cliffs, land and ruins.
Val make_covering(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "tex.cover", 2, "name", "like", "over", "color", "metres", "bands", "band", "streaks", "stain", "uneven", "wear", "dirt", "wet", "rain", "green", "dry", "along", "seed", "size");
    static const char *const WHAT = "tex.cover() `like`", *const GROUND[] = {"cobbles", "forest", "valley", "alpine", "bark", "pine bark", "mossy bark", "dark bark"};
    static const double PLAIN[6] = {0., 6., 0.3, 0.5, 0.4, 0.6};
    Text name = text(&b, "name", "");
    if (BAD) return WRONG_;
    if (!name.n) STOP("tex.cover() needs the name a part's `mat` has");
    RD3Opt own = {0};
    if (has(&b, "color")) own = (RD3Opt){true, call_color(s, got(&b, "color"), "tex.cover() `color`")};
    uint32_t seed = count(&b, "seed", 1, 0);
    if (BAD) return WRONG_;
    Val like = got(&b, "like");
    Text word = said(like);
    const CoverReady *ready = is_text(like) ? cover_ready(word) : NULL;
    // Said, it is as much for all that grows on it.
    RRealOpt dry = {0}, green = {0};
    if (has(&b, "dry")) dry = (RRealOpt){true, call_share(&b, "dry", 0.)};
    if (BAD) return WRONG_;
    if (is_text(like) && !ready && !known(word)) {
        const char *all[COVER_KINDS + NATURE_KINDS];
        for (int i = 0; i < COVER_KINDS; i++) all[i] = cover_names[i];
        for (int i = 0; i < NATURE_KINDS; i++) all[COVER_KINDS + i] = nature_names[i];
        const char *near = star_nearest(s, word, all, COUNT(all));
        if (near) STOP("%s: no cover is like %q; did you mean %q?", WHAT, word, recipe_words(near));
        STOP("%s: no cover is like %q; there are %t, and any stuff of tex.like()", WHAT, word, call_listed(s, cover_names, COVER_KINDS));
    }
    if (has(&b, "green")) green = (RRealOpt){true, call_share(&b, "green", 0.)};
    const double *by = ready ? ready->by : PLAIN;
    RCover c = {.name = name, .seed = seed, .span = here(s)};
    const char *blocks = cover_laid(ready ? recipe_words(ready->of) : word);
    if (blocks) c.blocks = (RTextD3OptOpt){true, {recipe_words(blocks), own.is ? own : ready ? hexed(ready->color) : (RD3Opt){0}}};
    CoverStuff stuffs[COVER_MOST + 1];
    size_t n = 1;
    if (ready) { stuffs[0] = ready_one(s, ready->of, own.is ? own : hexed(ready->color), seed); stuffs[0].coat = cover_coat(metric(&b, "metres", ready->metres), (D2){{0., 1.}}); }
    else { stuffs[0] = stuff(s, like, own, seed, WHAT); stuffs[0].coat = cover_coat(metric(&b, "metres", 3.), (D2){{0., 1.}}); }
    stuffs[0].coat.dry = dry_of(stuffs[0].word, dry);
    if (BAD) return WRONG_;
    if (has(&b, "over")) {
        const Val *p;
        size_t many = 0;
        if (green.is) STOP("tex.cover() green= is how much of the ready one's moss and turf there is; over= has taken their place: give those share=");
        if (!star_a_list(s, got(&b, "over"), "tex.cover() `over`, a list of tex.over(..),", &p, &many)) return WRONG_;
        for (size_t i = 0; i < many; i++) {
            const CoverStuff *o = held(p[i], &OVER);
            if (!o) STOP("tex.cover() `over` is a list of tex.over(\"turf\", up=(.5, .8)), not of %y `%v`", p[i], p[i]);
            if (n <= COVER_MOST) SPOT(stuffs, n) = *o;
            n++;
        }
    } else for (size_t i = 0; ready && i < ready->n; i++) {
        const CoverOver *o = &SPOT(ready->over, i);
        bool grows = !strcmp(o->of, "turf") || !strcmp(o->of, "moss");
        double k = grows && green.is ? green.v * 2. : 1.;
        if (k <= 0.) continue;
        SPOT(stuffs, n) = laid_over(s, o, seed + 1, k, word, dry);
        n++;
    }
    if (n > COVER_MOST) STOP("tex.cover() lays %i stuffs over its rock; %i are the most: a game's material reads sixteen pictures, three to a stuff", (int64_t)n - 1, (int64_t)COVER_MOST - 1);
    // What one walks on is seen from a metre and a half, and so is a trunk: twice as fine as a wall or a cliff.
    bool ground = false;
    for (size_t i = 0; i < COUNT(GROUND); i++) ground |= is_text(like) && recipe_is(word, GROUND[i]);
    uint32_t size = count(&b, "size", ground ? 2048 : 1024, 256);
    if (BAD) return WRONG_;
    if (size != 256 && size != 512 && size != 1024 && size != 2048 && size != 4096) STOP("tex.cover() `size` is 256, 512, 1024, 2048 or 4096, not %i", (int64_t)size);
    c.along = flag(&b, "along", is_text(like) && cover_along(word));
    c.bands = call_share(&b, "bands", by[0]);
    c.band = metric(&b, "band", by[1]);
    c.streaks = call_share(&b, "streaks", by[2]);
    c.stain = has(&b, "stain") ? call_color(s, got(&b, "stain"), "tex.cover() `stain`") : hex(ready ? ready->stain : "#4a453d");
    c.uneven = call_share(&b, "uneven", by[3]);
    c.wear = call_share(&b, "wear", by[4]);
    c.dirt = call_share(&b, "dirt", by[5]);
    if (has(&b, "wet")) c.wet = (RRealOpt){true, num(s, got(&b, "wet"), "tex.cover() `wet`, the height it is wet under,")};
    if (has(&b, "rain")) c.rain = (RRealOpt){true, call_share(&b, "rain", 0.)};
    if (BAD) return WRONG_;
    RRecipe *r = &store(s)->recipe;
    for (size_t i = 0; i < r->covers.n; i++) if (recipe_alike(r->covers.p[i].name, name)) STOP("tex.cover(%q) was said already at %t:%i:%i", name, r->covers.p[i].span.file, (int64_t)r->covers.p[i].span.line, (int64_t)r->covers.p[i].span.col);
    CoverHelp h = helped(s);
    cover_settle(store(s)->m, r, &c, stuffs, n, size, &h);
    return star_none();
}

/// A ready cover for a part nobody said anything of, as `tex.cover(name, like)` would make it.
void make_laid(Star *s, Text name, Text like, RSpan span) {
    const CoverReady *ready = cover_ready(like);
    if (!ready) return;
    CoverStuff stuffs[4];
    stuffs[0] = ready_one(s, ready->of, hexed(ready->color), 1);
    stuffs[0].coat = cover_coat(ready->metres, (D2){{0., 1.}});
    stuffs[0].coat.dry = cover_dries(stuffs[0].word);
    for (size_t i = 0; i < ready->n; i++) SPOT(stuffs, i + 1) = laid_over(s, &SPOT(ready->over, i), 2, 1., like, (RRealOpt){0});
    RCover c = {.name = name, .along = cover_along(like), .bands = ready->by[0], .band = ready->by[1], .streaks = ready->by[2], .stain = hex(ready->stain), .uneven = ready->by[3], .wear = ready->by[4], .dirt = ready->by[5], .seed = 1, .span = span};
    const char *blocks = cover_laid(recipe_words(ready->of));
    if (blocks) c.blocks = (RTextD3OptOpt){true, {recipe_words(blocks), hexed(ready->color)}};
    CoverHelp h = helped(s);
    cover_settle(store(s)->m, &store(s)->recipe, &c, stuffs, ready->n + 1, 1024, &h);
}
/// How high the land is that wears it, and where the place stands it: the lowest, where it stands more than once. False: none.
static bool line(const RRecipe *r, Text mat, double *at, double *high) {
    for (size_t i = 0; i < r->assets.n; i++) for (size_t k = 0; k < r->assets.p[i].parts.n; k++) {
        const RPart *p = &r->assets.p[i].parts.p[k];
        const RGrown *g = recipe_alike(p->mat, mat) ? recipe_grown(&p->shape) : NULL;
        if (g && g->what.is == GROWN_KIND_LAND && g->what.land.high > 150.) {
            bool any = false;
            *at = 0.; *high = g->what.land.high;
            for (size_t j = 0; r->place && j < r->place->items.n; j++) {
                const RPlaceItem *put = &r->place->items.p[j];
                if (put->is != PLACE_ITEM_PUT || !recipe_alike(put->put.mesh, r->assets.p[i].name)) continue;
                double z = put->put.high.is == PLACE_HIGH_AT ? put->put.high.at : 0.;
                *at = any ? least(*at, z) : z; any = true;
            }
            return true;
        }
    }
    return false;
}
static bool both(RD2Opt h, double x) { return h.is && h.v.c[0] == x && h.v.c[1] == x; }
/// `unlaid`, and `snow`: from what height it lies on the land that has it, when nobody said.
void make_covered(Star *s) {
    RRecipe *r = &store(s)->recipe;
    CoverHelp h = helped(s);
    cover_unlaid(store(s)->m, r, &h);
    for (size_t i = 0; i < r->covers.n; i++) {
        double at = 0., high = 0.;
        bool is = line(r, r->covers.p[i].name, &at, &high);
        RCoats kept = {0};
        for (size_t k = 0; k < r->covers.p[i].coats.n; k++) {
            RCoat c = r->covers.p[i].coats.p[k];
            if (both(c.height, 1.) && !is) continue;
            if (is && both(c.height, 1.)) c.height.v = (D2){{at + high * 0.34, at + high * 0.62}};
            else if (is && both(c.height, 0.)) c.height.v = (D2){{at + high * 0.14, at + high * 0.50}};
            if (both(c.height, 0.)) c.height = (RD2Opt){0};
            ADD(kept, c);
        }
        r->covers.p[i].coats = kept;
    }
}

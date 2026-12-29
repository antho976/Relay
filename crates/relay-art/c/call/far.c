// `far`: what stands for others that are far away. What each comes to is c/far's; here it is read, and made an asset that is done.
#include "call/in.h"

static bool known(Star *s, Text name, const char *what, bool moves) {
    const RRecipe *r = &store(s)->recipe;
    LIST(const char *, Names);
    Names all = {0};
    for (size_t i = 0; i < r->figures.n; i++) {
        if (recipe_alike(r->figures.p[i].name, name)) { if (moves) return true; star_fail(s, "%s: %q is a figure; far.turning() draws those, and far.whole() is of what stands still", what, name); return false; }
        if (moves) ADD(all, call_say(s, "%.*s", (int)r->figures.p[i].name.n, r->figures.p[i].name.p));
    }
    for (size_t i = 0; i < r->assets.n; i++) {
        const RAssetRecipe *a = &r->assets.p[i];
        if (recipe_alike(a->name, name)) {
            if (a->stand) star_fail(s, "%s: %q is a far version itself: name what it stands for", what, name);
            else if (!a->done) star_fail(s, "%s: %q is not done() yet: a far version comes after the thing itself is whole", what, name);
            return !BAD;
        }
        if (a->done && !a->stand) ADD(all, call_say(s, "%.*s", (int)a->name.n, a->name.p));
    }
    const char *near = star_nearest(s, name, all.p, all.n);
    if (near) star_fail(s, "%s: nothing is named %q; did you mean %s?", what, name, near); else star_fail(s, "%s: nothing is named %q", what, name);
    return false;
}
/// An asset or a figure, by its handle or its name.
static Text whose(Star *s, Val v, const char *what, bool moves) {
    const Handle *f = held(v, &call_FIGURE);
    const Text name = f ? f->name : call_named(s, v, what);
    if (!BAD) (void)known(s, name, what, moves);
    return name;
}
static uint32_t sheet(Bound *b, uint32_t usual) {
    Star *s = b->s;
    const uint32_t n = count(b, "size", usual, 1);
    if (!BAD && (n < 256 || n > 4096 || (n & (n - 1)))) star_fail(s, "%s() `size` is 256, 512, 1024, 2048 or 4096 pixels a side, not %i", b->fname, (int64_t)n);
    return n;
}
static uint32_t between(Bound *b, const char *n, uint32_t usual, uint32_t lo, uint32_t hi) {
    Star *s = b->s;
    const uint32_t x = count(b, n, usual, 1);
    if (!BAD && (x < lo || x > hi)) star_fail(s, "%s() `%s` is from %i to %i, not %i", b->fname, n, (int64_t)lo, (int64_t)hi, (int64_t)x);
    return x;
}
/// From where on it takes over, where that is said.
static RRealOpt metres(Bound *b) {
    Star *s = b->s;
    const RRealOpt x = maybe(b, "metres");
    if (!BAD && x.is && !among(x.v, 1., 20000.)) star_fail(s, "%s() `metres` is how far off it takes over, from 1 to 20,000, not %g", b->fname, x.v);
    return x;
}
/// The asset it is. Its own name, or that of the one it stands for with _Far.
static Val stands(Bound *b, RStand st, Text name) {
    Star *s = b->s;
    if (BAD) return WRONG_;
    if (!name.n) { Text of = st.of.p[0].name; if (of.n > 3 && !memcmp(of.p, "SK_", 3)) of = (Text){of.p + 3, of.n - 3}; name = recipe_words(call_say(s, of.p == st.of.p[0].name.p ? "%.*s_Far" : "SM_%.*s_Far", (int)of.n, of.p)); }
    if (call_no_name(name)) STOP("an asset name is a file name: letters, digits and _ (%q)", name);
    if (call_taken(s, name)) STOP("something named %q was already made: far.%s(.., name=\"SM_Other_Far\") names it", name, b->fname + 4);
    RAssetRecipes *all = &store(s)->recipe.assets;
    st.span = here(s);
    ADD(*all, (RAssetRecipe){.name = name, .done = NEW(RDone, (RDone){.collide = {.is = COLLIDE_NO}, .sharp = 50.}), .stand = NEW(RStand, st), .span = here(s)});
    return star_host(s, &call_ASSET, NEW(Handle, (Handle){all->n - 1, name}));
}
static RStandOf one(Text name) { return (RStandOf){.name = name, .scale = 1.}; }

CALL(do_impostor) {
    UNUSED_;
    OPTIONS(b, "far.impostor", 1, "of", "name", "views", "size", "below", "metres");
    RStand st = {.is = RSTAND_IMPOSTOR};
    ADD(st.of, one(whose(s, got(&b, "of"), "far.impostor() of", false)));
    const Text name = text(&b, "name", "");
    st.views = between(&b, "views", 12, 4, 32);
    st.size = sheet(&b, 2048);
    st.all = flag(&b, "below", false);
    st.from = metres(&b);
    if (!BAD && st.size / st.views < 32) STOP("far.impostor(views=%i, size=%i) leaves each view under 32 pixels: a larger size, or fewer views", (int64_t)st.views, (int64_t)st.size);
    return stands(&b, st, name);
}
CALL(do_cards) {
    UNUSED_;
    OPTIONS(b, "far.cards", 1, "of", "name", "n", "top", "size", "metres");
    RStand st = {.is = RSTAND_CARDS};
    ADD(st.of, one(whose(s, got(&b, "of"), "far.cards() of", false)));
    const Text name = text(&b, "name", "");
    st.views = between(&b, "n", 3, 1, 4);
    st.all = flag(&b, "top", false);
    st.size = sheet(&b, 1024);
    st.from = metres(&b);
    return stands(&b, st, name);
}
CALL(do_turning) {
    UNUSED_;
    OPTIONS(b, "far.turning", 1, "of", "name", "sides", "clip", "frames", "tilt", "size", "metres");
    RStand st = {.is = RSTAND_TURNING};
    ADD(st.of, one(whose(s, got(&b, "of"), "far.turning() of", true)));
    const Text name = text(&b, "name", "");
    st.views = between(&b, "sides", 16, 4, 64);
    st.clip = maybe_text(&b, "clip");
    if (!st.clip.is && has(&b, "frames")) STOP("far.turning() `frames` are moments of a clip: say which with clip=");
    st.frames = between(&b, "frames", st.clip.is ? 12 : 1, 1, 64);
    st.tilt = real(&b, "tilt", 8.);
    if (!BAD && !among(st.tilt, 0., 60.)) STOP("far.turning() `tilt` is how many degrees from above it is drawn, 0 to 60, not %g; far.impostor() is for what is looked down on", st.tilt);
    st.size = sheet(&b, 2048);
    st.from = metres(&b);
    // A clip is a figure's.
    if (!BAD && st.clip.is) {
        const RRecipe *r = &store(s)->recipe;
        const RFigureRecipe *f = NULL;
        for (size_t i = 0; i < r->figures.n && !f; i++) if (recipe_alike(r->figures.p[i].name, st.of.p[0].name)) f = &r->figures.p[i];
        if (!f) STOP("far.turning() clip=%q: %q is an asset and has no clips", st.clip.v, st.of.p[0].name);
        LIST(const char *, Names);
        Names all = {0};
        bool is = f->base != NULL;
        for (size_t i = 0; i < f->clips.n; i++) { is |= recipe_alike(f->clips.p[i].name, st.clip.v); ADD(all, call_say(s, "%.*s", (int)f->clips.p[i].name.n, f->clips.p[i].name.p)); }
        if (!is) STOP("far.turning() clip=%q: %q has no such clip; it has %t", st.clip.v, f->name, call_listed(s, all.p, all.n));
    }
    return stands(&b, st, name);
}
/// Where one of a whole stands: `(asset, at)`, `(asset, at, yaw)` or `(asset, at, yaw, scale)`, as put() has them.
static bool placed(Star *s, Val v, RStandOf *out) {
    const char *what = "far.whole() of: each is (asset, at), (asset, at, yaw) or (asset, at, yaw, scale); one";
    const Val *p;
    size_t n;
    if (!star_a_list(s, v, what, &p, &n)) return false;
    if (n < 2 || n > 4) { star_fail(s, "far.whole() `of` has a line of %i things; each is (asset, at), (asset, at, yaw) or (asset, at, yaw, scale)", (int64_t)n); return false; }
    *out = one(whose(s, p[0], "far.whole() of", false));
    if (BAD) return false;
    out->at = vec3(s, p[1], "far.whole() at");
    if (n > 2 && p[2].kind != V_NONE) out->rot.c[2] = call_turned(s, num(s, p[2], "far.whole() yaw"), "far.whole() yaw");
    if (n > 3) out->scale = num(s, p[3], "far.whole() scale");
    if (!BAD && !among(out->scale, 1e-3, 1e3)) star_fail(s, "far.whole() scale is above 0, not %g", out->scale);
    return !BAD;
}
CALL(do_whole) {
    UNUSED_;
    OPTIONS(b, "far.whole", 1, "name", "of", "tris", "size", "metres");
    RStand st = {.is = RSTAND_WHOLE};
    const Text name = text(&b, "name", "");
    const RRecipe *r = &store(s)->recipe;
    if (has(&b, "of")) {
        const Val *p;
        size_t n;
        if (!star_a_list(s, got(&b, "of"), "far.whole() `of`", &p, &n)) return WRONG_;
        for (size_t i = 0; i < n && !BAD; i++) { RStandOf o; if (placed(s, p[i], &o)) ADD(st.of, o); }
    } else for (size_t i = 0; i < r->placed.n && !BAD; i++) {
        // All that was put so far, and stands still: figures, and far versions themselves, are not of it.
        const RPlaced *p = &r->placed.p[i];
        bool still = false;
        for (size_t k = 0; k < r->assets.n; k++) still |= recipe_alike(r->assets.p[k].name, p->mesh) && r->assets.p[k].done && !r->assets.p[k].stand;
        if (still) ADD(st.of, ((RStandOf){p->mesh, p->at, p->rot, 1.}));
    }
    st.size = sheet(&b, 2048);
    st.from = metres(&b);
    if (has(&b, "tris")) { const double t = real(&b, "tris", 0.); if (!BAD && !among(t, 50., 200000.)) STOP("far.whole() `tris` is from 50 to 200,000, not %g", t); st.tris = (RU32Opt){true, (uint32_t)t}; }
    if (BAD) return WRONG_;
    if (!st.of.n) STOP("far.whole(%q) is of nothing: far.whole(name, [(asset, at, yaw), ..]), or put() things before it", name);
    if (st.of.n > 4096) STOP("far.whole(%q) is of %i things; a quarter has 4,096 at most: one for each part of it, so that what is out of sight costs nothing", name, (int64_t)st.of.n);
    st.views = 2;
    return stands(&b, st, name);
}
const Native call_FARS[] = {TAKES("impostor", do_impostor), TAKES("cards", do_cards), TAKES("turning", do_turning), TAKES("whole", do_whole)};
const size_t call_N_FARS = COUNT(call_FARS);

/// Without where anything was written: a line more above it makes nothing else of it.
static Text unplaced(Mem *m, const JsonOut *o) {
    static const char SPAN[] = "\"span\":{";
    Bytes b = {0};
    for (size_t i = 0; i < o->to.n;) {
        const uint8_t *at = memmem(o->to.p + i, o->to.n - i, SPAN, sizeof SPAN - 1), *end = at ? memchr(at, '}', (size_t)(o->to.p + o->to.n - at)) : NULL;
        const size_t to = end ? (size_t)(at - o->to.p) : o->to.n;
        bytes_put(m, &b, o->to.p + i, to - i);
        i = end ? (size_t)(end - o->to.p) + 1 : to;
    }
    return (Text){(const char *)b.p, b.n};
}
/// Once all is settled: the material each is of, and one word for all that those it stands for are made of. A stand-in has to be made again when they change,
/// and nothing of its own says that they did.
void call_far_settled(Star *s) {
    RRecipe *r = &store(s)->recipe;
    Mem *m = store(s)->m;
    for (size_t i = 0; i < r->assets.n; i++) {
        RAssetRecipe *a = &r->assets.p[i];
        if (!a->stand) continue;
        RStand st = *a->stand;
        JsonOut o = json_out(m, false);
        json_open(&o, '[');
        for (size_t k = 0; k < st.of.n; k++) {
            const Text name = st.of.p[k].name;
            bool had = false;
            for (size_t j = 0; j < k && !had; j++) had = recipe_alike(st.of.p[j].name, name);
            for (size_t j = 0; j < r->assets.n && !had; j++) if (recipe_alike(r->assets.p[j].name, name)) recipe_json(&o, recipe_way_RAssetRecipe(), &r->assets.p[j]);
            for (size_t j = 0; j < r->figures.n && !had; j++) if (recipe_alike(r->figures.p[j].name, name)) recipe_json(&o, recipe_way_RFigureRecipe(), &r->figures.p[j]);
        }
        recipe_json(&o, recipe_way_RTiles(), &r->tiles);
        recipe_json(&o, recipe_way_RCovers(), &r->covers);
        recipe_json(&o, recipe_way_RWaters(), &r->waters);
        if (r->place) recipe_json(&o, recipe_way_RRealOpt(), &r->place->rain);
        json_close(&o, ']');
        const Text all = unplaced(m, &o);
        const uint64_t low = call_seed(all), high = call_seed((Text){all.p, all.n / 2});
        st.made = recipe_words(call_say(s, "%016llx%016llx", (unsigned long long)low, (unsigned long long)high));
        a->stand = NEW(RStand, st);
        a->scenic = true;
        const Text bare = a->name.n > 3 && !memcmp(a->name.p, "SM_", 3) ? (Text){a->name.p + 3, a->name.n - 3} : a->name;
        ADD(a->stuffs, ((RStuff){.name = recipe_words(call_say(s, "M_%.*s", (int)bare.n, bare.p)), .color = {true, {{1., 1., 1.}}}, .rough = {true, 1.}, .metal = {true, 1.}, .cut = {true, .5}, .two_sided = {true, st.is == RSTAND_IMPOSTOR || st.is == RSTAND_TURNING}, .span = a->span}));
    }
}

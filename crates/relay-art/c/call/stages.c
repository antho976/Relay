// `a.stages("damage")`: one asset in several states. Each is an asset of its own, beside the whole one, that says which state it is
// (RStage); c/stages makes it of the whole one as that was finished. What changes only in its stuffs is painted here.
#include "call/in.h"
#include "physics/stuff.h"
#include "stages/said.h"

static Text joined(Star *s, Text a, const char *b) { return recipe_words(call_say(s, "%.*s_%s", (int)a.n, a.p, b)); }
static const RAssetRecipe *named(Star *s, Text n) { const RAssetRecipes *l = &store(s)->recipe.assets; for (size_t i = 0; i < l->n; i++) if (recipe_alike(l->p[i].name, n)) return &l->p[i]; return NULL; }
/// What a break of a part of `mat` shows: raw wood, the rough inside of stone or brick; glass and metal are the same all through.
static const char *inside(Star *s, Text mat) {
    const StagesStuff is = stages_stuff(call_say(s, "%.*s", (int)mat.n, mat.p));
    if (is == STAGES_WOOD) return "Broken_Wood";
    if (is != STAGES_MASS) return NULL;
    const PhStuff *of = phys_stuff_of(store(s)->m, call_say(s, "%.*s", (int)mat.n, mat.p));
    return of && (!strcmp(of->name, "brick") || !strcmp(of->name, "clay")) ? "Broken_Brick" : "Broken_Stone";
}
/// The picture of what a change shows, once for all of a recipe: a tile a metre wide.
static bool there(Star *s, Text called) { const RTiles *all = &store(s)->recipe.tiles; for (size_t i = 0; i < all->n; i++) if (recipe_alike(all->p[i].name, called)) return true; return false; }
static void laid(Star *s, Text called, RLayers layers, double metres, RSpan span) { ADD(store(s)->recipe.tiles, ((RTile){.name = called, .size = 1024, .metres = metres, .layers = layers, .span = span, .out = TEX_OUT_PNG})); }
static void tiled(Star *s, const char *name, RSpan span) {
    const Text called = joined(s, T("T"), name);
    RLayers of = {0};
    if (there(s, called)) return;
    if (!stages_layers(store(s)->m, name, 3, &of)) give_up("a stuff of a stage that is none");
    laid(s, called, of, 1., span);
}
static RLayers coats(Star *s, const RLayers *of) { RLayers o = {0}; for (size_t i = 0; i < of->n; i++) ADD(o, of->p[i]); return o; }
/// What fire or the years lay over any stuff.
static void over(Star *s, size_t kind, uint32_t step, uint32_t seed, RLayers *to) {
    const CallHelp *h = store(s)->help;
    if (kind == STAGES_FIRE) {
        if (!h->burnt) { call_later(s, "stages"); return; }
        h->burnt(s, seed, to);
        if (step == 1) stages_embers(store(s)->m, 1., true, seed, to);
        return;
    }
    if (!h->years) { call_later(s, "stages"); return; }
    const double old = step == 1 ? 0.75 : 1.;
    CallLook look = call_LOOK;
    look.age = old; look.dirt = old * 0.9; look.wear = 0.7; look.seed = seed; look.damp = step == 1 ? 0. : 0.25;
    look.moss = (RRealOpt){true, step == 1 ? 0.25 : 0.7};
    h->years(s, &look, to);
}
/// One in other stuffs: painted, with more coats over it; not painted, each of its materials another tile, by the picture it has or its name sounds like.
static void restuffed(Star *s, RAssetRecipe *one, size_t kind, uint32_t step, const char *word, uint32_t seed, RSpan span) {
    if (one->texture) {
        RTexture *t = NEW(RTexture, *one->texture);
        t->over = coats(s, &one->texture->over);
        over(s, kind, step, seed, &t->over);
        one->texture = t;
        return;
    }
    RParts parts = {0};
    for (size_t i = 0; i < one->parts.n && !BAD; i++) {
        RPart p = one->parts.p[i];
        const char *mat = call_say(s, "%.*s", (int)p.mat.n, p.mat.p);
        const Text now = joined(s, p.mat, word), called = joined(s, T("T"), call_say(s, "%.*s", (int)now.n, now.p));
        RLayers of = {0};
        // What light goes through stays what it is; what burns off is gone.
        if (stages_stuff(mat) == STAGES_PANE || recipe_leafy(&p.shape)) { if (!(kind == STAGES_FIRE && recipe_leafy(&p.shape))) ADD(parts, p); continue; }
        if (!there(s, called)) {
            // Not painted, it is as a rule a building: its patches are a building's.
            enum { WIDE = 3 };
            const RTiles *l = &store(s)->recipe.tiles;
            const Text had = joined(s, T("T"), mat);
            double metres = WIDE;
            for (size_t k = 0; k < l->n; k++) if (recipe_alike(l->p[k].name, had)) { of = coats(s, &l->p[k].layers); metres = l->p[k].metres; }
            D3 c = {{0.45, 0.42, 0.38}};
            for (size_t k = 0; k < store(s)->stuffs.n; k++) if (recipe_alike(store(s)->stuffs.p[k].name, p.mat) && store(s)->stuffs.p[k].color.is) c = store(s)->stuffs.p[k].color.v;
            if (!of.n && store(s)->help->sounds) (void)store(s)->help->sounds(p.mat, &c);
            if (!of.n) stages_plain(store(s)->m, c, stages_stuff(mat) == STAGES_WOOD, 1., seed, &of);
            if (kind == STAGES_FIRE) { stages_soot(store(s)->m, step == 1 ? 0.55 : 0.95, 2.2, seed, &of); if (step == 1) stages_embers(store(s)->m, 2.6, false, seed, &of); }
            else stages_years(store(s)->m, step == 1 ? 0.75 : 1., step == 1 ? 0.2 : 0.75, 1.6, seed, &of);
            laid(s, called, of, metres, span);
        }
        p.mat = now;
        ADD(parts, p);
    }
    one->parts = parts;
}
/// What grows on and round it once nobody looks after it: grass along its foot, ivy up its largest side.
static void grown(Star *s, RAssetRecipe *one, uint32_t seed, RSpan span) {
    if (!store(s)->help->bounds) return;
    D3 lo = d3(INFINITY, INFINITY, INFINITY), hi = d3(-INFINITY, -INFINITY, -INFINITY);
    size_t best = 0;
    double large = -1.;
    for (size_t i = 0; i < one->parts.n; i++) {
        const RPart *p = &one->parts.p[i];
        D3 c[2];
        if (!store(s)->help->bounds(s, &p->shape, c)) return;
        for (int k = 0; k < 8; k++) { const V3 q = xf_point(&p->xf, v3((float)c[k & 1].c[0], (float)c[k >> 1 & 1].c[1], (float)c[k >> 2 & 1].c[2])); for (int a = 0; a < 3; a++) { lo.c[a] = least(lo.c[a], (double)q.c[a]); hi.c[a] = most(hi.c[a], (double)q.c[a]); } }
        const D3 e = dsub(c[1], c[0]);
        const double a = e.c[2] * most(e.c[0], e.c[1]);
        if (stages_stuff(call_say(s, "%.*s", (int)p->mat.n, p->mat.p)) != STAGES_PANE && a > large) { large = a; best = i; }
    }
    const D3 size = dsub(hi, lo);
    const double wide_ = most(size.c[0], size.c[1]);
    if (!(dlen(size) > 0.2)) return;
    // A list of its own: until now it is the whole one's.
    RParts own = {0};
    for (size_t i = 0; i < one->parts.n; i++) ADD(own, one->parts.p[i]);
    one->parts = own;
    const RPart like = {.xf = xf_none(), .uv = UV_KEPT, .uvscale = 1., .span = span};
    // Grass by the metre, in tufts of several heights.
    const double round_ = 2. * (size.c[0] + size.c[1]);
    const uint32_t many = (uint32_t)within(round_ / 0.45, 5., 26.);
    uint64_t z = seed * 7919u + 13u;
    for (uint32_t i = 0; i < many; i++) {
        double r[4];
        for (int k = 0; k < 4; k++) { z = z * 6364136223846793005u + 1442695040888963407u; r[k] = (double)(z >> 33) / 2147483648.; }
        const double high = within(wide_ * 0.35, 0.10, 0.5) * (0.45 + 0.75 * r[0]), w = high * (0.9 + r[1]);
        double at = ((double)i + r[2]) / many * round_, x, y;
        if (at < size.c[0]) { x = lo.c[0] + at; y = lo.c[1] - w * 0.22; } else if ((at -= size.c[0]) < size.c[1]) { x = hi.c[0] + w * 0.22; y = lo.c[1] + at; }
        else if ((at -= size.c[1]) < size.c[0]) { x = hi.c[0] - at; y = hi.c[1] + w * 0.22; } else { x = lo.c[0] - w * 0.22; y = hi.c[1] - (at - size.c[0]); }
        RGrownKind what = {.is = GROWN_KIND_PLANT, .plant = {.kind = T("grass"), .high = high, .wide = w, .n = (uint32_t)within(w * 110., 16., 60.), .seed = seed * 31u + i}};
        RPart p = like;
        p.shape = call_grown(s, &what, 0, 0); p.mat = T("Grass"); p.xf = xf_at(d3(x, y, lo.c[2]), d3(0., 0., r[3] * 360.));
        ADD(one->parts, p);
    }
    D3 c[2];
    if (!store(s)->help->bounds(s, &one->parts.p[best].shape, c)) return;
    const D3 e = dsub(c[1], c[0]);
    if (e.c[2] < size.c[2] * 0.3 || most(e.c[0], e.c[1]) < wide_ * 0.5 || size.c[2] < 0.5) return;
    static const char *const OF[] = {"Bark", "Leaves"};
    for (uint32_t lot = 0; lot < 2; lot++) {
        const D3 at = d3(c[0].c[0] + e.c[0] * (lot ? 0.96 : 0.12), lot ? c[0].c[1] + e.c[1] * 0.3 : c[0].c[1] - 0.05, c[0].c[2] + 0.02);
        RGrownKind what = {.is = GROWN_KIND_PLANT, .plant = {.kind = T("ivy"), .high = size.c[2] * (lot ? 0.45 : 0.72), .wide = wide_ * 0.55, .n = lot ? 4 : 6, .seed = seed + lot, .on = NEW(RShape, one->parts.p[best].shape), .at = {true, at}}};
        for (uint32_t k = 0; k < 2; k++) {
            RPart p = like;
            p.shape = call_grown(s, &what, k, 1); p.mat = recipe_words(call_say(s, "Ivy_%s", OF[k])); p.xf = one->parts.p[best].xf;
            ADD(one->parts, p);
        }
    }
}
/// A tree by its season: its leaves turn, or are down; needles stay.
static void turned(Star *s, RAssetRecipe *one, uint32_t step, RSpan span) {
    RParts parts = {0};
    bool any = false;
    for (size_t i = 0; i < one->parts.n; i++) {
        RPart p = one->parts.p[i];
        const char *like = recipe_leafy(&p.shape);
        const bool leaves = like && (!strcmp(like, "foliage") || !strcmp(like, "ivy"));
        if (leaves && step == 2) { any = true; continue; }
        if (leaves) {
            RStuff o = {0};
            const Text now = joined(s, p.mat, "Autumn");
            bool had = false;
            for (size_t k = 0; k < store(s)->stuffs.n; k++) had |= recipe_alike(store(s)->stuffs.p[k].name, now);
            if (!had && store(s)->help->ready && store(s)->help->ready(s, recipe_words(like), &o)) {
                D3 c = {0}, to = {0};
                if (!call_hex(T("#b4541a"), &c) || !call_hex(T("#d8a024"), &to)) give_up("a colour of this file");
                o.name = now; o.color = (RD3Opt){true, c}; o.other = (RD3Opt){true, to}; o.span = span;
                ADD(store(s)->stuffs, o);
            }
            p.mat = now;
            any = true;
        }
        ADD(parts, p);
    }
    if (any && parts.n) one->parts = parts;
}

Val call_stages(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "stages", 0, "kind", "what", "steps", "seed", "much", "at", "axis", "turn", "slide", "rubble", "clip");
    const RAssetRecipe *found = call_asset(s, self);
    const RSpan span = here(s);
    const char *kinds[STAGES_KINDS];
    for (int i = 0; i < STAGES_KINDS; i++) kinds[i] = stages_words[i].name;
    const Text kind = call_one_of(&b, "kind", "damage", kinds, STAGES_KINDS);
    if (BAD) return WRONG_;
    if (!found->done) STOP("%t is not done() yet: stages are made of a finished asset, a.done() first", found->name);
    if (found->stage) STOP("%t is a stage itself: ask the whole one", found->name);
    size_t k = 0;
    while (!recipe_is(kind, kinds[k])) k++;
    const StagesWord *w = &stages_words[k];
    const RAssetRecipe whole = *found;
    uint32_t many = 0;
    while (many < COUNT(w->words) && w->words[many]) many++;
    RStage st = {.of = whole.name, .kind = kind, .seed = count(&b, "seed", 1, 0), .much = call_above(&b, "much", 1.), .rubble = real(&b, "rubble", 1.), .axis = three(&b, "axis", d3(0., 0., 1.)), .turn = real(&b, "turn", 0.), .slide = three(&b, "slide", d3(0., 0., 0.))};
    st.steps = k == STAGES_BUILD ? count(&b, "steps", 5, 2) - 1 : many;
    if (has(&b, "at")) st.at = (RD3Opt){true, three(&b, "at", d3(0., 0., 0.))};
    if (BAD) return WRONG_;
    if (st.steps > STAGES_MOST) STOP("stages() `steps` is at most 9");
    if (has(&b, "what")) {
        const Val v = got(&b, "what"), *p = NULL;
        size_t n = 0;
        if (is_text(v)) ADD(st.what, said(v)); else if (!star_items(s, v, &p, &n)) return WRONG_;
        for (size_t i = 0; i < n; i++) { if (!is_text(p[i])) STOP("stages() `what` names materials of parts, such as \"Lid\""); ADD(st.what, said(p[i])); }
        for (size_t i = 0; i < st.what.n; i++) {
            bool is = false;
            for (size_t q = 0; q < whole.parts.n; q++) is |= recipe_alike(whole.parts.p[q].mat, st.what.p[i]);
            if (!is) STOP("stages() `what`: no part of %t is of %q", whole.name, st.what.p[i]);
        }
    }
    if ((k == STAGES_OPEN || k == STAGES_FILL) && !st.what.n) STOP(k == STAGES_OPEN ? "stages(\"open\") needs what= : the material of the part that opens, such as \"Lid\"" : "stages(\"fill\") needs what= : the material of what is in it");
    if (k == STAGES_OPEN && st.turn == 0. && dlen(st.slide) == 0.) STOP("stages(\"open\") needs turn= degrees about axis= at at=, or slide=(x, y, z)");
    if (k == STAGES_OPEN && st.turn != 0. && !st.at.is) STOP("stages(\"open\", turn=) needs at=: where its hinge is");
    for (size_t i = 0; i < whole.parts.n; i++) ADD(st.mats, whole.parts.p[i].mat);
    // What its breaks show.
    if (k == STAGES_DAMAGE || k == STAGES_FIRE) for (size_t i = 0; i < whole.parts.n; i++) {
        const Text mat = whole.parts.p[i].mat;
        bool had = false;
        for (size_t q = 0; q < st.inner.n; q++) had |= recipe_alike(st.inner.p[q].a, mat);
        const char *in = had ? NULL : inside(s, mat);
        if (!in) continue;
        ADD(st.inner, ((RTextText){mat, recipe_words(in)}));
        tiled(s, in, span);
    }
    if (k == STAGES_BUILD && st.rubble > 0.) { ADD(st.inner, ((RTextText){(Text){"", 0}, T("Broken_Wood")})); tiled(s, "Broken_Wood", span); }
    if (k == STAGES_FIRE) { for (size_t i = 0; i < st.inner.n; i++) if (recipe_is(st.inner.p[i].b, "Broken_Wood")) st.inner.p[i].b = T("Charred"); tiled(s, "Charred", span); }
    if (BAD) return WRONG_;
    Val out = star_dict(s);
    for (uint32_t i = 0; i < st.steps; i++) {
        RAssetRecipe one = whole;
        RStage is = st;
        is.word = recipe_words(k == STAGES_BUILD ? call_say(s, "Built%u", i + 1) : w->words[i]);
        is.step = i + 1;
        one.name = joined(s, whole.name, call_say(s, "%.*s", (int)is.word.n, is.word.p));
        one.span = span;
        if (named(s, one.name)) STOP("stages(%q): there is an asset named %q already", kind, one.name);
        RDone d = *whole.done;
        d.shatter = NULL;
        if (d.collide.is != COLLIDE_MESH && d.collide.is != COLLIDE_NO) d.collide = (RCollide){.is = COLLIDE_CONVEX, .convex = 12};
        one.hulls = (RHullBoxs){0};
        one.done = NEW(RDone, d);
        const char *more = k == STAGES_SEASON ? i ? "Snow" : "Fallen_Leaves" : k == STAGES_AGE ? "Moss" : NULL;
        if (more) { tiled(s, more, span); ADD(is.inner, ((RTextText){(Text){"", 0}, recipe_words(more)})); }
        if (w->own[i & 3]) restuffed(s, &one, k, i + 1, w->words[i], st.seed + i, span);
        if (k == STAGES_AGE && i) grown(s, &one, st.seed, span);
        if (k == STAGES_SEASON) turned(s, &one, i + 1, span);
        if (w->own[i & 3] || k == STAGES_SEASON) {
            // By what they are of now.
            is.mats = (RTexts){0};
            const RTextTexts had = is.inner;
            is.inner = (RTextTexts){0};
            for (size_t q = 0; q < one.parts.n; q++) ADD(is.mats, one.parts.p[q].mat);
            for (size_t q = 0; q < had.n; q++) { ADD(is.inner, had.p[q]); if (had.p[q].a.n && !one.texture && w->own[i & 3]) is.inner.p[is.inner.n - 1].a = joined(s, had.p[q].a, w->words[i]); }
        }
        // A picture that repeats has no light of its own: there the breaks themselves still burn.
        if (k == STAGES_FIRE && !i && !one.texture && store(s)->help->ready) {
            const Text name = T("Embers");
            RStuff o = {0};
            bool had = false;
            for (size_t q = 0; q < store(s)->stuffs.n; q++) had |= recipe_alike(store(s)->stuffs.p[q].name, name);
            if (!had && store(s)->help->ready(s, T("ember"), &o)) { o.name = name; o.span = span; ADD(store(s)->stuffs, o); }
            for (size_t q = 0; q < is.inner.n; q++) if (recipe_is(is.inner.p[q].b, "Charred")) is.inner.p[q].b = name;
        }
        one.stage = NEW(RStage, is);
        ADD(store(s)->recipe.assets, one);
        star_put(s, out, star_text(s, is.word), star_host(s, &call_ASSET, NEW(Handle, (Handle){store(s)->recipe.assets.n - 1, one.name})));
    }
    // The same as a figure: a bone for each piece, and a clip for each step that ends where that state lies.
    if (flag(&b, "clip", false)) {
        if (!w->moves) STOP("stages(%q) has no clip: nothing in it moves; its states are swapped", kind);
        const Text bare = whole.name.n > 3 && !memcmp(whole.name.p, "SM_", 3) ? (Text){whole.name.p + 3, whole.name.n - 3} : whole.name;
        st.step = st.steps;
        const RFigureRecipe f = {.name = recipe_words(call_say(s, "SK_%.*s_%c%s", (int)bare.n, bare.p, w->name[0] - 32, w->name + 1)), .span = span, .stage = NEW(RStage, st)};
        if (call_taken(s, f.name)) STOP("stages(%q): %t is there already", kind, f.name);
        ADD(store(s)->recipe.figures, f);
        star_put(s, out, star_text(s, T("clip")), star_text(s, f.name));
    }
    return BAD ? WRONG_ : out;
}

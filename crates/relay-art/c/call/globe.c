// a.eye(): an eye with a cornea (c/globe) for a head of the maker's own. The painted ball and the clear skin over it are two parts with a material each.
#include "call/in.h"
#include "stuff/orb.h"
#include "stuff/stuff.h"

/// Metres of the option as a share of the ball, or what the kind has.
static float share_or(Bound *b, const char *name, float r, float of, float usual) {
    if (!has(b, name)) return usual;
    const double x = real(b, name, 0.);
    if (!star_failed(b->s) && !(x > 0. && x < 100.)) star_fail(b->s, "eye() `%s` is metres, more than none: a man's iris is .0117 across, not %g", name, x);
    return (float)x * of / r;
}
static float from_0_to_1(Bound *b, const char *name, float usual) {
    const double x = real(b, name, (double)usual);
    if (!star_failed(b->s) && !among(x, 0., 1.)) star_fail(b->s, "eye() `%s` is from 0 to 1, not %g", name, x);
    return (float)x;
}
static V3 dyed(Bound *b, const char *name, V3 usual) {
    if (!has(b, name)) return usual;
    const D3 c = call_color(b->s, got(b, name), call_what(b, name));
    return v3((float)c.c[0], (float)c.c[1], (float)c.c[2]);
}
static RShape shaped(const GlobeMesh *g) { return (RShape){.is = SHAPE_MESH, .mesh = {.positions = g->at, .tris = g->tris, .uvs = {true, g->uv}}}; }
Val call_globe(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "eye", 0, "kind", "at", "look", "r", "both", "color", "inner", "pupil", "open", "narrow", "iris", "bulge", "deep", "white", "veins", "shine", "turn", "seed", "mat", "clear", "round", "px");
    static const char *const PUPILS[] = {"round", "slit", "level"};
    const Text kind = text(&b, "kind", "human");
    char word[24] = "";
    GlobeEye e;
    if (BAD) return WRONG_;
    if (kind.n < sizeof word) copy(word, kind.p, kind.n);
    if (!globe_kind(word, &e)) {
        const char *all[GLOBE_KINDS], *list = "";
        for (size_t i = 0; i < GLOBE_KINDS; i++) { all[i] = globe_kinds[i].name; list = call_say(s, "%s%s%s", list, i ? ", " : "", all[i]); }
        const char *near = star_nearest(s, kind, all, GLOBE_KINDS);
        STOP("eye() has no kind %q%s; its kinds: %s", kind, near ? call_say(s, ", did you mean \"%s\"?", near) : "", list);
    }
    const float r = has(&b, "r") ? (float)real(&b, "r", 0.) : e.r;
    if (!BAD && !(r > 1e-5f && r < 100.f)) STOP("eye() `r` is metres from the ball's middle to its white, .012 for a man: not %g", (double)r);
    e.r = r;
    e.color = dyed(&b, "color", e.color);
    // Another colour takes its ring along, as far as nobody says another for that.
    if (has(&b, "color")) e.inner = lerp(e.inner, e.color, word[0] == 'h' && word[1] == 'u' ? .45f : .7f);
    e.inner = dyed(&b, "inner", e.inner);
    if (has(&b, "white")) { const V3 was = e.white; e.white = dyed(&b, "white", e.white); for (int k = 0; k < 3; k++) e.far.c[k] = leastf(e.far.c[k] * e.white.c[k] / mostf(was.c[k], 1e-4f), 1.f); }
    // What shines back out of it at night; its clear skin has it, so another shine is another skin.
    if (has(&b, "shine")) e.back = mul(dyed(&b, "shine", e.back), .35f);
    const char *skin = ORB_CLEAR;
    if (e.back.c[0] + e.back.c[1] + e.back.c[2] > 0.f) skin = call_say(s, "%s%c%s", ORB_CLEAR, word[0] - 'a' + 'A', word + 1);
    const Text pupil = text(&b, "pupil", PUPILS[e.pupil]);
    size_t is = 0;
    while (is < COUNT(PUPILS) && !recipe_is(pupil, PUPILS[is])) is++;
    if (is == COUNT(PUPILS)) STOP("eye() `pupil` is \"round\", \"slit\" or \"level\", not %q", pupil);
    if (is != e.pupil) { e.pupil = (GlobePupil)is; e.narrow = is == GLOBE_ROUND ? 1.f : is == GLOBE_SLIT ? .26f : .42f; e.open = is == GLOBE_ROUND ? .38f : .62f; }
    e.open = from_0_to_1(&b, "open", e.open);
    e.narrow = from_0_to_1(&b, "narrow", e.narrow);
    e.veins = from_0_to_1(&b, "veins", e.veins);
    const float was = e.wide;
    e.wide = share_or(&b, "iris", r, .5f, e.wide);
    e.high *= e.wide / was;
    if (has(&b, "bulge")) e.apex = 1.f + share_or(&b, "bulge", r, 1.f, 0.f);
    e.deep = share_or(&b, "deep", r, 1.f, e.deep);
    // The ball that goes through the iris's edge and the cornea's top.
    if ((has(&b, "bulge") || has(&b, "iris")) && e.wide < .985f) { const float up = e.apex - sqrtf(1.f - e.wide * e.wide); e.curve = (e.wide * e.wide + up * up) / (2.f * up); }
    e.seed = count(&b, "seed", 1, 0);
    const D3 at = three(&b, "at", (D3){0}), look = three(&b, "look", d3(0., -1., 0.));
    const double turn = call_turned(s, real(&b, "turn", 0.), "eye() `turn`");
    const bool both = flag(&b, "both", false);
    const uint32_t round = count_both(&b, "round", 40, 8, 256) / 4 * 4, px = count_both(&b, "px", 1024, 64, 4096);
    REyes o = {.mat = text(&b, "mat", "Eye"), .clear = text(&b, "clear", skin), .size = px, .span = here(s)};
    if (BAD) return WRONG_;
    if (!(dlen(look) > 1e-9)) STOP("eye() `look` is the way it looks, such as (0, -1, 0), not nothing");
    if (both && fabs(at.c[0]) < 1e-9) STOP("eye() both=True puts another in the mirror at -x: `at` has to be off the middle, x is 0");
    const char *why = globe_wrong_with(&e);
    if (why) STOP("eye(): %s", why);
    if (recipe_alike(o.mat, o.clear)) STOP("eye() `mat` is what is painted and `clear` what is seen through: two names");
    GlobeStand stands[2] = {globe_stand(narrow(at), narrow(look), v3(0.f, 0.f, 1.f), (float)(turn * 3.14159265358979323846 / 180.))};
    if (both) stands[1] = globe_other(&stands[0]);
    const size_t n = both ? 2 : 1;
    for (size_t i = 0; i < n; i++) for (int k = 0; k < 2; k++) {
        GlobeMesh g = k ? globe_clear(store(s)->m, &e, round) : globe_ball(store(s)->m, &e, round);
        globe_put(&g, &stands[i]);
        if (!call_add_part(s, self, &b, shaped(&g), k ? o.clear : o.mat, xf_none(), UV_KEPT)) return WRONG_;
    }
    o.of = stuff_globes(store(s)->m, &e, stands, n);
    RAssetRecipe *to = call_asset(s, self);
    for (size_t i = 0; i < store(s)->recipe.assets.n; i++) for (size_t k = 0; k < store(s)->recipe.assets.p[i].eyes.n; k++) {
        const REyes *had = &store(s)->recipe.assets.p[i].eyes.p[k];
        if (recipe_alike(had->clear, o.clear) && memcmp(&had->of.back, &o.of.back, sizeof o.of.back)) STOP("eye(): %q is another eye's clear skin here, which shines otherwise at night: give this one a clear= of its own", o.clear);
    }
    for (size_t i = 0; i < to->eyes.n; i++) if (recipe_alike(to->eyes.p[i].mat, o.mat)) {
        // One more that looks the same wears the same picture.
        RGlobes had = to->eyes.p[i].of, one = o.of;
        const RGlobeStands all = had.stands, more = one.stands;
        had.stands = one.stands = (RGlobeStands){0};
        if (!recipe_same(recipe_way_RGlobes(), &had, &one)) STOP("eye(): %t has another eye that looks otherwise in %q: give this one a mat= of its own", to->name, o.mat);
        for (size_t k = 0; k < all.n; k++) ADD(had.stands, all.p[k]);
        for (size_t k = 0; k < more.n; k++) ADD(had.stands, more.p[k]);
        REyesList l = {0};
        for (size_t k = 0; k < to->eyes.n; k++) ADD(l, to->eyes.p[k]);
        l.p[i].of = had;
        to->eyes = l;
        return self;
    }
    ADD(to->eyes, o);
    return self;
}

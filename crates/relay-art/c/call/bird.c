// A bird asked for in a call.
#include "call/bird.h"
#include "bird/bird.h"
#include "bird/plume.h"

const char *const call_BIRD[16] = {"kind", "height", "bulk", "neck", "head", "beak", "legs", "claws", "wings", "tail", "crest", "comb", "puff", "stoop", "tris", "seed"};
const char *const call_BIRD_ACT[7] = {"act", "speed", "seconds", "much", "travel", "bank", "branch"};

void call_bird(Bound *b, RBirdRecipe *out) {
    Star *s = b->s;
    Text kind = text(b, "kind", "");
    if (BAD) return;
    RBirdRecipe r = {0};
    char *word = star_room(s, kind.n + 1);
    copy(word, kind.p, kind.n);
    if (memchr(word, 0, kind.n) || !bird_of(word, &r)) {
        const char *all[BIRD_KINDS];
        for (size_t i = 0; i < BIRD_KINDS; i++) all[i] = bird_KINDS[i].name;
        const char *near = star_nearest(s, kind, all, BIRD_KINDS);
        if (near) star_fail(s, "bird() has no kind %q; did you mean %q?", kind, recipe_words(near));
        else star_fail(s, "bird() has no kind %q; there are %t: take the nearest and change it by its sliders and its coat", kind, call_listed(s, all, BIRD_KINDS));
        return;
    }
    for (size_t i = 0; i < BIRD_BODY && !BAD; i++) {
        const BodySlider *of = &bird_BODY[i];
        if (!has(b, of->name)) continue;
        const double v = real(b, of->name, 0.);
        if (BAD) return;
        if (!among(v, of->least, of->most)) star_fail(s, "bird() `%s` is from %g to %g, not %g (%s)", of->name, of->least, of->most, v,
            !strcmp(of->name, "bulk") ? "0.5 is the usual" : !strcmp(of->name, "puff") ? "how far its feathers stand off, .3 is the usual" : !strcmp(of->name, "stoop") ? "degrees its back lies flatter than its kind's" : "1 is the kind's usual");
        *bird_slider(&r, of->name) = v;
    }
    r.height = real(b, "height", r.height);
    if (!BAD && !among(r.height, .03, 20.)) star_fail(s, "bird() `height` is to its crown as it stands, in metres, from .03 to 20: %g is not", r.height);
    const double tris = real(b, "tris", (double)r.tris);
    if (BAD) return;
    r.tris = (uint32_t)within(tris, 0., 200000.);
    if (r.tris < 8000) star_fail(s, "bird() `tris` is 8000 at least: every feather of a wing is there. For fewer, done(lods=[.3]) thins the whole");
    r.seed = count(b, "seed", 1, 0);
    if (!BAD) *out = r;
}
void call_bird_bones(Star *s, const RBirdRecipe *r, RSpan at, RBoneRecipes *out) {
    SkelBones all = {0};
    const char *why = NULL;
    if (!bird_bones(store(s)->m, r, &all, &why)) { star_fail(s, "%s", why); return; }
    for (size_t i = 0; i < all.n; i++) {
        const SkelBone b = AT(all, i);
        RBoneRecipe one = {.name = recipe_words(b.name), .at = {.is = SPOT_AT, .at = d3((double)b.at.c[0], (double)b.at.c[1], (double)b.at.c[2])}, .span = at};
        if (b.on) one.parent = (RTextOpt){true, recipe_words(b.on)};
        ADD(*out, one);
    }
}

static RD3Opt hued(Bound *b, const char *n) { return has(b, n) ? (RD3Opt){true, call_color(b->s, got(b, n), call_say(b->s, "body() `%s`", n))} : (RD3Opt){0}; }
void call_bird_looks(Bound *b, const RBirdRecipe *r, RTextMats *out) {
    static const char *const OTHERS[] = {"skin", "hair", "lips", "brows", "blush", "stubble", "freckles", "scalp", "under", "top", "pattern", "nose", "mane", "horn", "marks", "rough"};
    Star *s = b->s;
    for (size_t i = 0; i < COUNT(OTHERS); i++) if (has(b, OTHERS[i])) { star_fail(s, "body() `%s` is not a bird's, which has coat, eyes, beak, legs, seed", OTHERS[i]); return; }
    BirdLooks k = {0};
    if (has(b, "coat")) {
        const Val v = got(b, "coat");
        const Text w = is_text(v) ? said(v) : (Text){0};
        if (w.n && w.p[0] != '#') {
            const char *const *all = bird_coats(r->kind);
            size_t n = 0;
            bool known = false;
            while (all[n]) known |= recipe_is(w, all[n++]);
            if (!known) { star_fail(s, "body() has no coat %q for a %t; there are %t, or a colour like \"#8a5a30\"", w, r->kind, call_listed(s, all, n)); return; }
            k.coat = w;
        } else k.dye = (RD3Opt){true, call_color(s, v, "body() `coat`")};
    }
    k.eyes = hued(b, "eyes"), k.beak = hued(b, "beak"), k.legs = hued(b, "legs");
    k.seed = count(b, "seed", 1, 0);
    const char *why = NULL;
    if (!BAD && !bird_looks(store(s)->m, r, &k, out, &why)) star_fail(s, "%s", why);
}

bool call_bird_act(RFigureRecipe *f, size_t clip, Bound *b, Val self, bool (*add)(Star *s, Val self, const RAct *a)) {
    Star *s = b->s;
    const Text word = text(b, "act", "");
    const char *all[BIRD_ACTS], *near[4 * BIRD_ACTS];
    size_t many = 0;
    const BirdAct *act = NULL;
    if (BAD) return false;
    if (!f->bird) { star_fail(s, "clip.bird() moves a bird: %t was not made by .bird(...)", f->name); return false; }
    for (size_t i = 0; i < BIRD_ACTS; i++) {
        const BirdAct *a = &bird_ACTS[i];
        all[i] = near[many++] = a->name;
        if (!act && recipe_is(word, a->name)) act = a;
        for (size_t k = 0; k < 3 && a->also[k]; k++) { near[many++] = a->also[k]; if (!act && recipe_is(word, a->also[k])) act = a; }
    }
    if (!act) {
        const char *is = star_nearest(s, word, near, many);
        const Text list = call_listed(s, all, BIRD_ACTS);
        if (is) star_fail(s, "bird() does no %q: did you mean %q?; there are %t", word, recipe_words(is), list); else star_fail(s, "bird() does no %q; there are %t", word, list);
        return false;
    }
    static const struct { const char *is; double lo, hi; } OF[5] = {{"speed", .01, 60.}, {"seconds", .2, 120.}, {"much", 0., 2.}, {"bank", -75., 75.}, {"branch", .001, 1.}};
    double v[5] = {0., 0., 1., 0., 0.};
    for (int i = 0; i < 5; i++) {
        if (!has(b, OF[i].is)) continue;
        v[i] = real(b, OF[i].is, 0.);
        if (!BAD && !among(v[i], OF[i].lo, OF[i].hi)) star_fail(s, "%s is from %g to %g, not %g", call_what(b, OF[i].is), OF[i].lo, OF[i].hi, v[i]);
    }
    const bool travel = flag(b, "travel", false);
    if (BAD) return false;
    if (!act->runs && (has(b, "speed") || travel)) { star_fail(s, "bird() `%s` is for what goes somewhere (walk hop take_off flap glide land swim), not %q", has(b, "speed") ? "speed" : "travel", recipe_words(act->name)); return false; }
    if (!act->flies && has(b, "bank")) { star_fail(s, "bird() `bank` is for \"flap\" and \"glide\", not %q", recipe_words(act->name)); return false; }
    if (strcmp(act->name, "perch") != 0 && has(b, "branch")) { star_fail(s, "bird() `branch` is for \"perch\", not %q", recipe_words(act->name)); return false; }
    RClipRecipe *c = &AT(f->clips, clip);
    if (v[1] <= 0. && c->seconds.is) v[1] = c->seconds.v;
    if ((v[1] > 0. ? v[1] : 60.) * c->fps > 1e5) { star_fail(s, "clip.bird(): more than a hundred thousand frames"); return false; }
    Mem work, *m = &work;
    mem_open(m);
    const BirdAsk ask = {.speed = v[0], .seconds = v[1], .much = v[2], .bank = v[3], .branch = v[4], .travel = travel};
    BirdMoved o;
    const char *why = NULL;
    if (!bird_moved(m, f->bird, act, &ask, c->fps, &o, &why)) { star_fail(s, "bird(): %s", why); mem_close(m); return false; }
    if (!c->acts.n || !c->seconds.is) { c->seconds = (RRealOpt){true, o.seconds}; c->looped = c->looped || (o.looped && !travel); }
    bool good = true;
    for (size_t i = 0; i < o.tracks.n && good; i++) {
        const BirdTrack *t = &AT(o.tracks, i);
        RKeyAts keys = {0};
        for (size_t k = 0; k < t->keys.n; k++) { const BirdKey *x = &AT(t->keys, k); const RKeyAt one = {.t = x->t, .rot = {t->turns, x->rot}, .at = {t->goes, x->at}, .ease = EASE_LINEAR}; ADD(keys, one); }
        good = add(s, self, &(RAct){.is = ACT_KEY, .key = {recipe_words(call_say(s, "%s", t->bone)), keys, false}});
    }
    for (size_t i = 0; i < o.cues.n && good; i++) {
        const BirdCue *q = &AT(o.cues, i);
        RPolish p = {.how = POLISH_HOW_CUE, .much = 1., .start = q->at, .end = {q->long_ > 0., q->at + q->long_}, .fade = .15, .seed = 1};
        ADD(p.names, recipe_words(call_say(s, "%s", q->name)));
        ADD(p.bones, recipe_words(call_say(s, "%s", q->bone)));
        good = add(s, self, &(RAct){.is = ACT_POLISH, .polish = NEW(RPolish, p)});
    }
    mem_close(m);
    return good;
}

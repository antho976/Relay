// Fish and what else lives in the sea, read here and made in c/fish (fish.h).
#include "call/fish.h"
#include "call/figure.h"
#include "call/forged.h"
#include "call/robot.h"
#include "fish/fish.h"
#include "stuff/stuff.h"

const char *const call_FISH[10] = {"kind", "coat", "length", "bulk", "head", "fins", "tail", "tris", "size", "seed"}, *const call_FISH_ACT[6] = {"act", "speed", "seconds", "much", "turn", "travel"};
static const char *const SHOAL[] = {"kind", "many", "form", "coat", "length", "radius", "speed", "vary", "tris", "seed"};

/// `unknown`: a word that is none of them, with what is near it.
static void unknown(Star *s, const char *what, Text word, const char *const *all, size_t n, const char *const *near, size_t many) {
    const char *is = star_nearest(s, word, near, many); Text list = call_listed(s, all, n);
    if (is) star_fail(s, "%s %q: did you mean %q?; there are %t", what, word, recipe_words(is), list); else star_fail(s, "%s %q; there are %t", what, word, list);
}
static const FishKind *kind_of(Star *s, const char *call, Text name) {
    const FishKind *k = fish_kind(name); const char *all[32], *near[128]; size_t n = 0, many = 0;
    if (k) return k;
    for (size_t i = 0; i < fish_MANY && n < COUNT(all); i++) { all[n++] = near[many++] = fish_KINDS[i].name; for (int j = 0; j < 3; j++) if (fish_KINDS[i].also[j]) near[many++] = fish_KINDS[i].also[j]; }
    unknown(s, call, name, all, n, near, many);
    return NULL;
}
/// The colours a word of a kind stands for: "blue whale" is no humpback in any coat.
static const char *usual_coat(Text name, const FishKind *k) {
    static const char *const OF[][2] = {{"salmon", "salmon"}, {"mackerel", "mackerel"}, {"blue whale", "blue_whale"}, {"goldfish", "gold"}, {"tang", "tang"}, {"reef shark", "reef"}, {"eagle ray", "eagle"}, {"carp", "gold"}};
    for (size_t i = 0; i < COUNT(OF); i++) if (recipe_is(name, OF[i][0])) return OF[i][1];
    return k->coat;
}
/// What of a fish a call asks for. False: told.
static bool fish_said(Bound *b, const char *call, uint32_t tris, uint32_t least_, RFish *out) {
    Star *s = b->s; const Text name = text(b, "kind", "");
    if (BAD) return false;
    const FishKind *k = kind_of(s, call, name);
    if (!k) return false;
    *out = fish_usual(k);
    out->coat = text(b, "coat", usual_coat(name, k));
    if (!BAD && !fish_coated(out->coat)) {
        const char *all[64]; size_t n = 0;
        for (size_t i = 0; i < fish_coats() && n < COUNT(all); i++) all[n++] = fish_coat(i);
        const char *near = star_nearest(s, out->coat, all, n); const Text list = call_listed(s, all, n);
        if (near) star_fail(s, "%s is a colour, \"#8a6b4f\", or one of %t, not %q; did you mean %q?", call_what(b, "coat"), list, out->coat, recipe_words(near)); else star_fail(s, "%s is a colour, \"#8a6b4f\", or one of %t, not %q", call_what(b, "coat"), list, out->coat);
        return false;
    }
    out->long_ = forged_within(b, "length", k->long_, k->long_ * 0.1, k->long_ * 10.);
    if (star_has(b, "bulk")) {
        out->bulk = forged_within(b, "bulk", 1., 0.5, 1.8);
        out->head = forged_within(b, "head", 1., 0.6, 1.5);
        out->fins = forged_within(b, "fins", 1., 0.3, 2.5);
        out->tail = forged_within(b, "tail", 1., 0.4, 2.5);
    }
    const double many = real(b, "tris", (double)(tris ? tris : k->tris));
    if (many < (double)least_) star_fail(s, "%s is %i at least: for fewer, done(lods=[.3]) thins the whole", call_what(b, "tris"), (int64_t)least_);
    out->tris = many < 200000. ? (uint32_t)most(many, 0.) : 200000;
    out->seed = count(b, "seed", 1, 0);
    return !BAD;
}
static RShape fish_piece(Star *s, const RFish *r, uint32_t which, const RShoal *shoal) { return solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_FISH, .fish = {.fish = *r, .piece = which, .shoal = shoal ? NEW(RShoal, *shoal) : NULL}})}); }
/// What a name is that goes with `m` when that is closed.
static Text kept(Star *s, const char *name) { return recipe_words(call_say(s, "%s", name)); }

void call_fish(RFigureRecipe *f, Bound *b, RSpan at) {
    Star *s = b->s; RFish r = {0};
    if (!fish_said(b, "fish() has no kind", 0, 4000, &r)) return;
    const uint32_t size = count(b, "size", 0, 0); const FishKind *k = fish_kind(r.kind);
    if (has(b, "size") && size != 256 && size != 512 && size != 1024 && size != 2048 && size != 4096) star_fail(s, "%s is 256, 512, 1024, 2048 or 4096, not %i", call_what(b, "size"), (int64_t)size);
    if (BAD || !k) return;
    if (f->base || f->bones.n || f->lumps.n) { star_fail(s, "fish() comes first: it makes the bones and the parts, and %t already has some", f->name); return; }
    Mem work, *m = &work; mem_open(m);
    const FishBuilt *made = fish_built(m, &r);
    for (size_t i = 0; i < made->bones.n; i++) {
        const MechBone *x = &made->bones.p[i]; RBoneRecipe o = {.name = kept(s, x->name), .at = {.is = SPOT_AT, .at = d3((double)x->at.c[0], (double)x->at.c[1], (double)x->at.c[2])}, .span = at};
        if (x->parent) o.parent = (RTextOpt){true, kept(s, x->parent)};
        ADD(f->bones, o);
    }
    for (uint32_t i = 0; i < FISH_STUFFS; i++) {
        if (!fish_has(k, (FishStuff)i)) continue;
        RWorn w = {.bone = {true, T("auto")}};
        w.part = (RPart){.shape = fish_piece(s, &r, i, NULL), .mat = recipe_words(fish_stuff_name(k, (FishStuff)i)), .xf = xf_scale(d3(1., 1., 1.)), .uv = UV_BOX, .uvscale = 1., .span = at};
        ADD(f->parts, w);
    }
    mem_close(m);
    f->texture = NEW(RTexture, fish_texture(store(s)->m, &r, size, at));
    const RStuffs stuffs = fish_stuffs(store(s)->m, &r, at); RStuffs *all = &store(s)->stuffs;
    for (size_t i = 0; i < stuffs.n; i++) { bool is = false; for (size_t j = 0; j < all->n; j++) is |= recipe_alike(all->p[j].name, stuffs.p[i].name); if (!is) ADD(*all, stuffs.p[i]); }
    if (!f->done) { RFinish o = {.ao = 0., .sharp = 70.}; ADD(o.lods, 0.45); ADD(o.lods, 0.18); ADD(o.lods, 0.06); f->done = NEW(RFinish, o); }
}

static const RFish *fish_in(const RFigureRecipe *f) { const RFish *r = NULL; for (size_t i = 0; i < f->parts.n && !r; i++) r = fish_of(&f->parts.p[i].part.shape); return r; }
bool call_is_shoal(const RShape *of) {
    while (of->is == SHAPE_SOLID && of->solid->is == SOLID_MOVED) of = &of->solid->moved.of;
    return fish_of(of) && of->solid->model->fish.shoal;
}
bool call_is_fish(const RFigureRecipe *f) { return fish_in(f) != NULL; }
bool call_fish_act(RFigureRecipe *f, size_t clip, Bound *b, Val self) {
    Star *s = b->s; const Text word = text(b, "act", ""); const RFish *r = fish_in(f); const FishKind *k = r ? fish_kind(r->kind) : NULL;
    if (BAD || !k) return false;
    const char *what = fish_act(word), *all[16], *near[64]; size_t n = 0, many = 0; bool can = false;
    for (size_t i = 0; i < fish_ACTED && n < COUNT(all); i++) {
        const char *one = fish_does(k, i);
        if (!one) continue;
        all[n++] = near[many++] = one; can |= what && !strcmp(what, one);
        for (int j = 0; j < 3; j++) if (fish_ACTS[i].also[j]) near[many++] = fish_ACTS[i].also[j];
    }
    if (!can) { unknown(s, call_say(s, "swim(): a %s does no", k->name), word, all, n, near, many); return false; }
    const bool goes = !strcmp(what, "cruise") || !strcmp(what, "fast") || !strcmp(what, "crawl"), turns = !strcmp(what, "turn") || !strcmp(what, "dart") || (goes && k->build != FISH_ARMED && k->build != FISH_BELL);
    if (has(b, "turn") && !turns) star_fail(s, "%s is for \"turn\", \"dart\", \"cruise\" and \"fast\" of what has a tail, not %q", call_what(b, "turn"), recipe_words(what));
    const double size = r->long_;
    MechAsk ask = {.has_speed = has(b, "speed"), .has_seconds = has(b, "seconds"), .speed = forged_within(b, "speed", 1., 0.01 * size, 40. * size), .seconds = forged_within(b, "seconds", 1., 0.2, 60.), .much = forged_within(b, "much", 1., 0., 2.), .travel = flag(b, "travel", false)};
    const double turn = forged_within(b, "turn", !strcmp(what, "turn") ? 90. : !strcmp(what, "dart") ? 60. : 0., -360., 360.);
    if (BAD) return false;
    RClipRecipe *c = &AT(f->clips, clip);
    if (!ask.has_seconds && c->seconds.is) { ask.has_seconds = true; ask.seconds = within(c->seconds.v, 0.2, 60.); }
    if (60. * c->fps > 1e6) { star_fail(s, "clip.swim(): more than a million frames"); return false; }
    Mem work, *m = &work; mem_open(m);
    const MechMoved o = fish_moved(m, r, fish_built(m, r), what, &ask, turn, c->fps); const bool good = call_mech_moved(s, c, self, &o, !(ask.travel && fabs(turn) > 0.), call_act);
    mem_close(m);
    return good;
}

/// All of one, or of a shoal, each stuff by its name.
static Val fish_whole(Star *s, const RFish *r, const RShoal *shoal) {
    CallKit k = {0}; const FishKind *is = fish_kind(r->kind);
    if (shoal) { ADD(k.parts, ((CallPart){T("Shoal"), fish_piece(s, r, 0, shoal)})); return call_kit(s, k); }
    for (uint32_t i = 0; i < FISH_STUFFS && is; i++) if (fish_has(is, (FishStuff)i)) ADD(k.parts, ((CallPart){recipe_words(fish_stuff_name(is, (FishStuff)i)), fish_piece(s, r, i, NULL)}));
    return call_kit(s, k);
}
CALL(fish_kit) {
    UNUSED_; BOUND(b); RFish r = {0};
    static const char *const ONE[] = {"kind", "coat", "length", "bulk", "head", "fins", "tail", "tris", "seed"};
    if (!star_bind(s, &b, "world.fish", ONE, COUNT(ONE), 1, a[0], a[1]) || !fish_said(&b, "world.fish() has no kind", 0, 4000, &r)) return WRONG_;
    return fish_whole(s, &r, NULL);
}
CALL(shoal_kit) {
    UNUSED_; BOUND(b); RFish r = {0}; static const char *const FORMS[] = {"school", "ball", "ring"};
    if (!star_bind(s, &b, "world.shoal", SHOAL, COUNT(SHOAL), 1, a[0], a[1]) || !fish_said(&b, "world.shoal() has no kind", 260, 60, &r)) return WRONG_;
    const FishKind *k = fish_kind(r.kind); const Text form = text(&b, "form", "school"); RShoal o = {.many = count(&b, "many", 200, 1), .seed = r.seed};
    if (BAD || !call_word(s, form, FORMS, COUNT(FORMS), "world.shoal() `form`")) return WRONG_;
    if (k && k->build != FISH_FINNED && k->build != FISH_DISC) STOP("world.shoal() is of what swims with its tail or its wings, which the %s does not", k->name);
    o.form = recipe_is(form, "ball") ? SHOAL_FORM_BALL : recipe_is(form, "ring") ? SHOAL_FORM_RING : SHOAL_FORM_SCHOOL;
    if (o.many > 4000) STOP("%s is 4000 at most in one mesh: put several beside each other", call_what(&b, "many"));
    if (has(&b, "tris") && (double)o.many * r.tris > 1.5e6) STOP("world.shoal(): %i fish of %i triangles are more than 1500000: fewer, or tris=", (int64_t)o.many, (int64_t)r.tris);
    // The more there are the plainer each is, or a great shoal costs more than all round it.
    if (!has(&b, "tris")) r.tris = (uint32_t)within(100000. / (double)o.many, 90., 700.);
    // As far apart as such fish keep: about a length in a school, less in a ball.
    const double each = o.form == SHOAL_FORM_SCHOOL ? 1.15 : 0.80; o.radius = forged_within(&b, "radius", most(r.long_ * each * cbrt((double)o.many) * 0.62, r.long_), r.long_, r.long_ * 400.);
    o.vary = forged_within(&b, "vary", 0.5, 0., 1.);
    o.speed = forged_within(&b, "speed", 0., 0., 40. * r.long_);
    return BAD ? WRONG_ : fish_whole(s, &r, &o);
}
const Native call_FISHES[2] = {TAKES("fish", fish_kit), TAKES("shoal", shoal_kit)};
const size_t call_N_FISHES = COUNT(call_FISHES);

bool call_fish_mat(Star *s, const RPart *p, RMat *paint, RStuff *stuff, bool *apart) {
    const RShape *of = &p->shape;
    while (of->is == SHAPE_SOLID && of->solid->is == SOLID_MOVED) of = &of->solid->moved.of;
    const RFish *r = fish_of(of);
    if (!r) return false;
    const RFishPiece *w = &of->solid->model->fish; const char *name = w->shoal ? "Shoal" : fish_stuff_name(fish_kind(r->kind), w->piece < FISH_STUFFS ? (FishStuff)w->piece : FISH_SKIN); Mem *m = store(s)->m;
    const RTextMats mats = w->shoal ? shoal_mats(m, w) : fish_mats(m, r); const RStuffs stuffs = w->shoal ? shoal_stuffs(m, w, p->span) : fish_stuffs(m, r, p->span);
    *stuff = (RStuff){0}; *apart = w->shoal || w->piece == FISH_FIN;
    for (size_t i = 0; i < stuffs.n; i++) if (recipe_is(stuffs.p[i].name, name)) { *stuff = stuffs.p[i]; stuff->name = p->mat; }
    for (size_t i = 0; i < mats.n; i++) if (recipe_is(mats.p[i].a, name)) { *paint = mats.p[i].b; return true; }
    return false;
}

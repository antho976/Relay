// Insects, spiders and crabs ready made, read here and made in c/insect (insect.h).
#include "call/insect.h"
#include "call/forged.h"
#include "insect/insect.h"

const char *const call_INSECT[26] = {"kind", "long", "color", "second", "limbs", "eyes", "pattern", "shine", "metal", "glow", "legs", "thick", "head", "jaws", "feelers", "abdomen", "wings", "claws", "spikes", "horn", "hair", "wear", "dirt", "tris", "size", "seed"};
const char *const call_INSECT_ACT[9] = {"act", "speed", "seconds", "much", "way", "turn", "slope", "side", "travel"};

/// A word that is none of them: what it may have been meant for, and all there are.
static void unknown(Star *s, const char *what, Text said_, const char *const *all, size_t n, const char *const *near, size_t many) {
    const char *is = star_nearest(s, said_, near, many); Text list = call_listed(s, all, n);
    if (is) star_fail(s, "%s %q: did you mean %q?; there are %t", what, said_, recipe_words(is), list); else star_fail(s, "%s %q; there are %t", what, said_, list);
}
static const InsectKind *kind_of(Star *s, Text name, const InsectLook **look) {
    const char *all[INSECT_KINDS + INSECT_LOOKS], *near[2 * INSECT_KINDS + INSECT_LOOKS]; size_t n = 0, many = 0; char *word = star_room(s, name.n + 1); *look = NULL;
    if (name.n) memcpy(word, name.p, name.n);
    // An underline is as good as a blank.
    for (char *c = word; *c; c++) if (*c == '_') *c = ' ';
    const InsectKind *k = insect_kind(word);
    if (k) return k;
    if ((*look = insect_look(word))) return &insect_KINDS[(*look)->is];
    for (int i = 0; i < INSECT_KINDS; i++) { all[n++] = near[many++] = insect_KINDS[i].name; if (insect_KINDS[i].also[0]) near[many++] = insect_KINDS[i].also[0]; }
    for (int i = 0; i < INSECT_LOOKS; i++) all[n++] = near[many++] = insect_LOOKS[i].name;
    unknown(s, "insect() has no kind", name, all, n, near, many);
    return NULL;
}
/// What of it is asked for, and not its paint. False: told.
static bool insect(Bound *b, RInsect *out, const InsectLook **look, bool haired) {
    Star *s = b->s; Text name = text(b, "kind", "");
    if (BAD) return false;
    const InsectKind *k = kind_of(s, name, look); const InsectLook *l = *look;
    if (!k) return false;
    RInsect r = insect_usual(k);
#define OF(it, lo, hi) (l && l->it > 0. ? l->it : r.it), lo, hi
    r.long_ = forged_within(b, "long", l && l->long_ > 0. ? l->long_ : r.long_, 0.005, 20.);
    r.legs = forged_within(b, "legs", OF(legs, 0.6, 1.8)); r.thick = forged_within(b, "thick", OF(thick, 0.4, 2.5)); r.head = forged_within(b, "head", OF(head, 0.6, 1.8)); r.jaws = forged_within(b, "jaws", OF(jaws, 0.4, 5.));
    r.feelers = forged_within(b, "feelers", 1., 0.3, 3.); r.abdomen = forged_within(b, "abdomen", 1., 0.6, 1.6); r.claws = forged_within(b, "claws", OF(claws, 0.6, 1.7)); r.spikes = forged_within(b, "spikes", OF(spikes, 0., 3.));
    r.horn = forged_within(b, "horn", l ? l->horn : 0., 0., 2.5); // No hair grows on a thing that is no figure: its skin is horn.
    r.hair = haired ? forged_within(b, "hair", l && l->hair != 0. ? most(l->hair, 0.) : r.hair, 0., 2.) : 0.;
    if (has(b, "wings") && !k->flies) star_fail(s, "%s: the %s has none", call_what(b, "wings"), k->name);
    if (has(b, "claws") && !k->arms) star_fail(s, "%s are of a scorpion, a crab and a mantis: the %s has none; jaws= is what it bites with", call_what(b, "claws"), k->name);
    r.wings = forged_within(b, "wings", k->flies ? 1. : 0., 0., 1.6);
    if (r.wings > 0. && r.wings < 0.3) star_fail(s, "%s is 0 for none, or .3 to 1.6 times the usual", call_what(b, "wings"));
#undef OF
    double tris = real(b, "tris", (double)k->tris);
    if (!BAD && !among(tris, INSECT_LEAST, INSECT_MOST)) star_fail(s, "%s is %i to %i, not %g: for fewer, done(lods=[.3]) thins the whole", call_what(b, "tris"), (int64_t)INSECT_LEAST, (int64_t)INSECT_MOST, tris);
    if (BAD) return false;
    r.tris = (uint32_t)tris; *out = r;
    return true;
}
static RShape piece(Star *s, const RInsect *r, uint32_t which) {
    return solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_FORGED, .forged = {.what = {.is = FORGED_THING_INSECT, .insect = NEW(RInsectPiece, (RInsectPiece){*r, which})}}})});
}
static Text kept(Star *s, const char *name) { return recipe_words(call_say(s, "%s", name)); }
static D3 hue(Bound *b, const char *n, const char *usual) {
    D3 out = {0}; Val v = got(b, n);
    if (given(v)) return call_color(b->s, v, call_what(b, n));
    if (!call_hex(recipe_words(usual), &out)) give_up("an insect: a colour of its own");
    return out;
}
void call_insect(RFigureRecipe *f, Bound *b, RSpan at) {
    Star *s = b->s; RInsect r = {0}; const InsectLook *l = NULL;
    if (!insect(b, &r, &l, true)) return;
    const InsectKind *k = insect_of_kind(&r);
#define SAID(it) (l && l->it ? l->it : k->it)
    InsectCoat c = {.seed = count(b, "seed", 1, 0), .size = count(b, "size", 0, 0)};
    if (has(b, "size") && c.size != 512 && c.size != 1024 && c.size != 2048 && c.size != 4096) star_fail(s, "%s is 512, 1024, 2048 or 4096, not %i", call_what(b, "size"), (int64_t)c.size);
    // A colour of its own goes over its legs too, unless they are said: darker there, as they mostly are.
    c.color = hue(b, "color", SAID(color)); c.second = hue(b, "second", SAID(second)); c.limbs = hue(b, "limbs", SAID(limbs)); c.eyes = hue(b, "eyes", k->eyes);
    if (has(b, "color") && !has(b, "limbs") && k->is != IS_BEE && k->is != IS_WASP && k->is != IS_BUTTERFLY) for (int i = 0; i < 3; i++) c.limbs.c[i] = c.color.c[i] * 0.7;
    Text word = text(b, "pattern", SAID(pattern)); const char *usual = k->is == IS_BUTTERFLY ? "plain" : "";
    if (BAD) return;
    for (size_t i = 0; i < COUNT(insect_PATTERNS); i++) if (recipe_is(word, insect_PATTERNS[i])) c.pattern = insect_PATTERNS[i];
    if (!c.pattern && !has(b, "pattern")) c.pattern = usual;
    if (!c.pattern) { unknown(s, "insect() has no `pattern`", word, insect_PATTERNS, COUNT(insect_PATTERNS), insect_PATTERNS, COUNT(insect_PATTERNS)); return; }
    c.shine = forged_within(b, "shine", l && l->shine > 0. ? l->shine : k->shine, 0., 1.); c.metal = forged_within(b, "metal", l ? l->metal : 0., 0., 1.);
    c.wear = forged_within(b, "wear", 0.25, 0., 1.); c.dirt = forged_within(b, "dirt", 0.2, 0., 1.);
    if (has(b, "glow")) { c.has_glow = true; c.glow = call_color(s, got(b, "glow"), call_what(b, "glow")); }
#undef SAID
    if (BAD) return;
    if (f->base || f->bones.n || f->lumps.n) { star_fail(s, "insect() comes first: it makes the bones and the parts, and %t already has some", f->name); return; }
    Mem work, *m = &work; mem_open(m);
    const InsectBuilt *made = insect_built(m, &r); RStuffs stuffs = insect_stuffs(store(s)->m, &r, made, at), *all = &store(s)->stuffs;
    for (size_t i = 0; i < made->bones.n; i++) {
        const InsectBone *x = &made->bones.p[i]; RBoneRecipe o = {.name = kept(s, x->name), .at = {.is = SPOT_AT, .at = d3((double)x->at.c[0], (double)x->at.c[1], (double)x->at.c[2])}, .socket = strstr(x->name, "_end_") != NULL, .span = at};
        if (x->parent) o.parent = (RTextOpt){true, kept(s, x->parent)};
        ADD(f->bones, o);
    }
    for (size_t i = 0; i < made->parts.n; i++) {
        const InsectPart *p = &made->parts.p[i]; RWorn w = {.bone = {true, kept(s, p->bone)}};
        w.part = (RPart){.shape = piece(s, &r, (uint32_t)i), .mat = recipe_words(insect_stuff_name(p->stuff)), .xf = xf_scale(d3(1., 1., 1.)), .uv = UV_BOX, .uvscale = 1., .span = at};
        ADD(f->parts, w);
    }
    f->texture = NEW(RTexture, insect_texture(store(s)->m, &r, made, &c, at));
    for (size_t i = 0; i < stuffs.n; i++) { bool is = false; for (size_t j = 0; j < all->n; j++) is |= recipe_alike(all->p[j].name, stuffs.p[i].name); if (!is) ADD(*all, stuffs.p[i]); }
    mem_close(m);
}

static RRealOpt some(Bound *b, const char *n, double lo, double hi) { return has(b, n) ? (RRealOpt){true, forged_within(b, n, 1., lo, hi)} : (RRealOpt){0}; }
bool call_insect_act(RFigureRecipe *f, size_t clip, Bound *b, Val self, bool (*add)(Star *s, Val self, const RAct *a)) {
    Star *s = b->s; Text word = text(b, "act", ""); const char *what = NULL, *all[INSECT_ACTS], *near[5 * INSECT_ACTS]; size_t many = 0; const RInsect *r = NULL;
    if (BAD) return false;
    for (size_t i = 0; i < INSECT_ACTS; i++) {
        const InsectAct *a = &insect_ACTS[i]; all[i] = near[many++] = a->name;
        if (!what && recipe_is(word, a->name)) what = a->name;
        for (size_t k = 0; k < 4; k++) if (a->also[k]) { near[many++] = a->also[k]; if (!what && recipe_is(word, a->also[k])) what = a->name; }
    }
    if (!what) { unknown(s, "insect() does no", word, all, INSECT_ACTS, near, many); return false; }
    for (size_t i = 0; i < f->parts.n && !r; i++) r = insect_of(&f->parts.p[i].part.shape);
    if (!r) { star_fail(s, "clip.insect() moves an insect: %t was not made by .insect(...)", f->name); return false; }
    const char *cannot = insect_cannot(insect_of_kind(r), what);
    if (cannot || (r->wings <= 0. && insect_aloft(what))) { star_fail(s, "insect(%q): %s", recipe_words(what), cannot ? cannot : "it was made with wings=0"); return false; }
    static const char *const WALKS[] = {"speed", "way", "turn", "travel"}, *const GROUND[] = {"slope", "side"};
    bool walks = !strcmp(what, "walk"), flies = !strcmp(what, "fly"), jumps = !strcmp(what, "jump");
    for (size_t i = 0; i < COUNT(WALKS); i++) if (has(b, WALKS[i]) && !walks && !(flies && i != 1) && !(jumps && !i)) star_fail(s, "%s is for \"walk\"%s, not %q", call_what(b, WALKS[i]), i == 1 ? "" : " and \"fly\"", recipe_words(what));
    for (size_t i = 0; i < COUNT(GROUND); i++) if (has(b, GROUND[i]) && (flies || !strcmp(what, "take_off") || !strcmp(what, "land") || !strcmp(what, "dead"))) star_fail(s, "%s is the ground it stands on: not for %q", call_what(b, GROUND[i]), recipe_words(what));
    RRealOpt speed = some(b, "speed", 0., 60.), seconds = some(b, "seconds", 0.1, 60.), way = some(b, "way", -180., 180.);
    InsectAsk ask = {.has_speed = speed.is, .speed = speed.v, .has_seconds = seconds.is, .has_way = way.is, .way = way.v, .much = forged_within(b, "much", 1., 0., 2.), .turn = forged_within(b, "turn", 0., -360., 360.), .slope = forged_within(b, "slope", 0., -180., 180.), .side = forged_within(b, "side", 0., -90., 90.), .travel = flag(b, "travel", false)};
    if (BAD) return false;
    RClipRecipe *c = &AT(f->clips, clip); if (!seconds.is) seconds = c->seconds;
    ask.has_seconds = seconds.is; ask.seconds = seconds.v;
    if ((seconds.is ? seconds.v : 60.) * c->fps > 1e5) { star_fail(s, "clip.insect(): more than a hundred thousand frames"); return false; }
    Mem work, *m = &work; mem_open(m);
    InsectMoved o = insect_moved(m, r, insect_built(m, r), what, &ask, c->fps); bool good = true;
    if (!c->acts.n || !c->seconds.is) { c->seconds = (RRealOpt){true, o.seconds}; c->looped = c->looped || (o.looped && !ask.travel); }
    for (size_t i = 0; i < o.keys.n && good; i++) {
        const InsectTrack *t = &o.keys.p[i]; RKeyAts keys = {0}; LONG(keys, t->keys.n);
        for (size_t k = 0; k < t->keys.n; k++) { const InsectKey *x = &t->keys.p[k]; keys.p[k] = (RKeyAt){.t = x->t, .rot = {x->turns, x->rot}, .at = {x->goes, x->at}, .ease = EASE_LINEAR}; }
        good = add(s, self, &(RAct){.is = ACT_KEY, .key = {kept(s, t->bone), keys, false}});
    }
    for (size_t i = 0; i < o.cues.n && good; i++) {
        const InsectCue *q = &o.cues.p[i]; RPolish p = {.how = POLISH_HOW_CUE, .much = 1., .start = q->at, .end = {false, q->at}, .fade = 0.15, .seed = 1};
        ADD(p.names, kept(s, q->name)); ADD(p.bones, kept(s, q->bone));
        good = add(s, self, &(RAct){.is = ACT_POLISH, .polish = NEW(RPolish, p)});
    }
    mem_close(m);
    return good;
}

static const char *const KIT[] = {"kind", "long", "legs", "thick", "head", "jaws", "feelers", "abdomen", "wings", "claws", "spikes", "horn", "tris"};
CALL(insect_kit) {
    UNUSED_; BOUND(b); RInsect r = {0}; CallKit k = {0}; const InsectLook *l;
    if (!star_bind(s, &b, "insect", KIT, COUNT(KIT), 1, a[0], a[1]) || !insect(&b, &r, &l, false)) return WRONG_;
    Mem work, *m = &work; mem_open(m);
    const InsectBuilt *there = insect_built(m, &r);
    for (size_t i = 0; i < INSECT_STUFFS; i++) {
        bool is = false;
        for (size_t j = 0; j < there->parts.n; j++) is |= there->parts.p[j].stuff == (InsectStuff)i;
        if (is) ADD(k.parts, (CallPart){recipe_words(insect_stuff_name((InsectStuff)i)), piece(s, &r, INSECT_WHOLE + (uint32_t)i)});
    }
    mem_close(m);
    return call_kit(s, k);
}
const Native call_INSECTS[1] = {TAKES("insect", insect_kit)};
const size_t call_N_INSECTS = COUNT(call_INSECTS);

// Robots ready made, read here and made in c/mech: src/star_mech.rs (robot.h).
#include "call/robot.h"
#include "call/forged.h"
#include "mech/mech.h"
#include "insect/insect.h"

#define IS(text, word) recipe_is(text, word)
const char *const call_ROBOT[13] = {"kind", "height", "paint", "trim", "mark", "glow", "wear", "dirt", "number", "legs", "tris", "size", "seed"}, *const call_ROBOT_ACT[5] = {"act", "speed", "seconds", "much", "travel"};
static const char *const KIT[] = {"kind", "height", "number", "legs", "tris"};

/// `unknown`: a word that is none of them.
static void unknown(Star *s, const char *what, Text said_, const char *const *all, size_t n, const char *const *near, size_t many) {
    const char *is = star_nearest(s, said_, near, many); Text list = call_listed(s, all, n);
    if (is) star_fail(s, "%s %q: did you mean %q?; there are %t", what, said_, recipe_words(is), list); else star_fail(s, "%s %q; there are %t", what, said_, list);
}
static size_t letters(Text t) { size_t n = 0; for (size_t i = 0; i < t.n; i++) n += ((uint8_t)t.p[i] & 0xC0) != 0x80; return n; }
static const MechKind *kind_of(Star *s, Text name) {
    const char *all[COUNT(mech_KINDS)], *near[3 * COUNT(mech_KINDS)]; size_t many = 0;
    for (size_t i = 0; i < COUNT(mech_KINDS); i++) {
        const MechKind *k = &mech_KINDS[i]; all[i] = near[many++] = k->name;
        if (IS(name, k->name)) return k;
        for (size_t j = 0; j < 2; j++) if (k->also[j]) { if (IS(name, k->also[j])) return k; near[many++] = k->also[j]; }
    }
    unknown(s, "robot() has no kind", name, all, COUNT(all), near, many);
    return NULL;
}
/// The robot a call asks for, and not its paint. False: told.
static bool robot(Bound *b, RRobot *out) {
    Star *s = b->s; Text name = text(b, "kind", "");
    if (BAD) return false;
    const MechKind *k = kind_of(s, name); const CallHelp *h = store(s)->help; Val v = got(b, "number"); CallRegions r = {0};
    if (!k) return false;
    Text number = given(v) && !is_text(v) ? star_str(s, v) : text(b, "number", "07");
    if (BAD) return false;
    if (letters(number) > 4) { star_fail(s, "%s is painted on its plates: at most 4 letters, not %q", call_what(b, "number"), number); return false; }
    if (forged_bare(number).n) {
        if (!h->text) { call_later(s, "robot"); return false; }
        if (!h->text(s, number, 0.01, T("sans"), 1., 0.5, 0.11, &r)) { star_fail_in(s, "%s: ", call_what(b, "number")); return false; }
    }
    uint32_t legs = count(b, "legs", 8, 1), least_ = mech_least(k->name);
    if (has(b, "legs") && strcmp(k->name, "spider") != 0) star_fail(s, "%s is for a spider: a %s has the legs it has", call_what(b, "legs"), k->name);
    if (legs != 4 && legs != 6 && legs != 8) star_fail(s, "%s is 4, 6 or 8, not %i", call_what(b, "legs"), (int64_t)legs);
    double tris = real(b, "tris", (double)k->tris);
    if (tris < (double)least_) star_fail(s, "%s is %i at least for a %s: for fewer, done(lods=[.3]) thins the whole", call_what(b, "tris"), (int64_t)least_, k->name);
    *out = (RRobot){.kind = recipe_words(k->name), .number = number, .legs = legs, .tris = tris < 400000. ? (uint32_t)most(tris, 0.) : 400000};
    out->height = forged_within(b, "height", k->height, k->height * 0.1, k->height * 10.);
    return !BAD;
}
/// How the letters on it are written: as this recipe has them written.
static const char *written(void *of, Mem *m, const char *text_, double size, const char *font, double spacing, double align, double wide, void *out) {
    Star *s = of; const CallHelp *h = store(s)->help; CallRegions r = {0}; ForgeLetters l = {0};
    // No letters are none, which is no mistake here.
    if (!forged_bare(recipe_words(text_)).n) return "there is nothing to write";
    if (!h->text || !h->text(s, recipe_words(text_), size, recipe_words(font), spacing, align, wide, &r)) return "it cannot be written";
    for (size_t i = 0; i < r.n; i++) {
        ForgeLetter a = {.outer = r.p[i].outer};
        for (size_t k = 0; k < r.p[i].holes.n; k++) PUSH(m, a.holes, r.p[i].holes.p[k]);
        PUSH(m, l, a);
    }
    memcpy(out, &l, sizeof l);
    return NULL;
}
static const MechBuilt *built(Star *s, Mem *m, const RRobot *r) { return mech_built(m, r, &(ForgeNeeds){.threads = 1, .of = s, .written = written}); }
/// What a name is that goes with `m` when that is closed.
static Text kept(Star *s, const char *name) { return recipe_words(call_say(s, "%s", name)); }
static RShape piece(Star *s, const RRobot *r, uint32_t which) {
    return solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_FORGED, .forged = {.what = {.is = FORGED_THING_ROBOT, .robot = NEW(RRobotPiece, (RRobotPiece){*r, which})}}})});
}

/// A colour, or one of the words for them.
static D3 hue(Bound *b, const char *n, const char *usual, const char *const (*words)[2], size_t many) {
    Star *s = b->s; Val v = got(b, n); D3 out = {0}; const char *all[COUNT(mech_COATS)];
    if (!given(v)) { if (!call_hex(recipe_words(usual), &out)) give_up("a robot: a colour of its own"); return out; }
    if (!is_text(v) || (said(v).n && said(v).p[0] == '#')) return call_color(s, v, call_what(b, n));
    for (size_t i = 0; i < many; i++) { all[i] = words[i][0]; if (IS(said(v), words[i][0])) { if (!call_hex(recipe_words(words[i][1]), &out)) give_up("a robot: a colour of its own"); return out; } }
    const char *near = star_nearest(s, said(v), all, many); Text list = call_listed(s, all, many);
    if (near) star_fail(s, "%s is a colour, \"#8a6b4f\", or one of %t, not %q; did you mean %q?", call_what(b, n), list, said(v), recipe_words(near)); else star_fail(s, "%s is a colour, \"#8a6b4f\", or one of %t, not %q", call_what(b, n), list, said(v));
    return out;
}
void call_robot(RFigureRecipe *f, Bound *b, RSpan at) {
    Star *s = b->s; RRobot r = {0};
    if (!robot(b, &r)) return;
    // The trim and the marks that go with a paint, unless they are said.
    enum { N = COUNT(mech_COATS) }; const char *words[N][2]; const MechPaint *own = NULL; Val paint = got(b, "paint");
    const char *usual = IS(r.kind, "drone") ? "white" : IS(r.kind, "spider") ? "sand" : IS(r.kind, "humanoid") ? "grey" : "olive", *light = IS(r.kind, "spider") ? "#ff2d1c" : IS(r.kind, "mech") ? "#ff9a2a" : "#35d0ff";
    for (size_t i = 0; i < N; i++) { words[i][0] = mech_COATS[i].name; words[i][1] = mech_COATS[i].paint; if (is_text(paint) && IS(said(paint), mech_COATS[i].name)) own = &mech_COATS[i]; }
    for (size_t i = 0; i < N && !own; i++) if (!strcmp(mech_COATS[i].name, usual)) own = &mech_COATS[i];
    if (!own) give_up("a robot: no paint of that name");
    MechCoat c = {.size = count(b, "size", 0, 0), .has_size = has(b, "size")};
    if (c.has_size && c.size != 256 && c.size != 512 && c.size != 1024 && c.size != 2048 && c.size != 4096) star_fail(s, "%s is 256, 512, 1024, 2048 or 4096, not %i", call_what(b, "size"), (int64_t)c.size);
    c.paint = hue(b, "paint", own->paint, words, N);
    c.trim = hue(b, "trim", own->trim, words, N);
    c.mark = hue(b, "mark", own->mark, words, N);
    c.glow = hue(b, "glow", light, mech_GLOWS, COUNT(mech_GLOWS));
    c.wear = forged_within(b, "wear", 0.35, 0., 1.);
    c.dirt = forged_within(b, "dirt", 0.35, 0., 1.);
    c.seed = count(b, "seed", 1, 0);
    if (BAD) return;
    if (f->base || f->bones.n || f->lumps.n) { star_fail(s, "robot() comes first: it makes the bones and the parts, and %t already has some", f->name); return; }
    Mem work, *m = &work; mem_open(m);
    const MechBuilt *made = built(s, m, &r); RStuffs stuffs = mech_stuffs(store(s)->m, &c, at), *all = &store(s)->stuffs; Text glow = kept(s, mech_glow(m, &c));
    for (size_t i = 0; i < made->bones.n; i++) {
        const MechBone *x = &made->bones.p[i]; RBoneRecipe o = {.name = kept(s, x->name), .at = {.is = SPOT_AT, .at = d3((double)x->at.c[0], (double)x->at.c[1], (double)x->at.c[2])}, .socket = x->own, .span = at};
        if (x->parent) o.parent = (RTextOpt){true, kept(s, x->parent)};
        ADD(f->bones, o);
    }
    for (size_t i = 0; i < made->parts.n; i++) {
        const MechPart *p = &made->parts.p[i]; RWorn w = {.bone = {true, p->bone ? kept(s, p->bone) : T("auto")}};
        w.part = (RPart){.shape = piece(s, &r, (uint32_t)i), .mat = p->stuff == MECH_GLOW ? glow : recipe_words(mech_stuff_name(p->stuff)), .xf = xf_scale(d3(1., 1., 1.)), .uv = UV_BOX, .uvscale = 1., .span = at};
        ADD(f->parts, w);
    }
    f->texture = NEW(RTexture, mech_texture(store(s)->m, &r, made, &c, at));
    for (size_t i = 0; i < stuffs.n; i++) { bool is = false; for (size_t k = 0; k < all->n; k++) is |= recipe_alike(all->p[k].name, stuffs.p[i].name); if (!is) ADD(*all, stuffs.p[i]); }
    mem_close(m);
}

bool call_mech_moved(Star *s, RClipRecipe *c, Val self, const MechMoved *o, bool loops, bool (*add)(Star *s, Val self, const RAct *a)) {
    bool good = true;
    if (!c->acts.n || !c->seconds.is) { c->seconds = (RRealOpt){true, o->seconds}; c->looped = c->looped || (o->looped && loops); }
    for (size_t i = 0; i < o->keys.n && good; i++) {
        const MechTrack *t = &o->keys.p[i]; RKeyAts keys = {0}; LONG(keys, t->keys.n);
        for (size_t k = 0; k < t->keys.n; k++) { const MechKey *x = &t->keys.p[k]; keys.p[k] = (RKeyAt){.t = x->t, .rot = {x->turns, x->rot}, .at = {x->goes, x->at}, .ease = EASE_LINEAR}; }
        good = add(s, self, &(RAct){.is = ACT_KEY, .key = {kept(s, t->bone), keys, false}});
    }
    for (size_t i = 0; i < o->cues.n && good; i++) {
        const MechCue *q = &o->cues.p[i]; RPolish p = {.how = POLISH_HOW_CUE, .much = 1., .start = q->at, .end = {q->lasts, q->at + q->long_}, .fade = 0.15, .seed = 1};
        ADD(p.names, kept(s, q->name)); ADD(p.bones, kept(s, q->bone));
        good = add(s, self, &(RAct){.is = ACT_POLISH, .polish = NEW(RPolish, p)});
    }
    return good;
}
static RRealOpt some(Bound *b, const char *n, double lo, double hi) { return has(b, n) ? (RRealOpt){true, forged_within(b, n, 1., lo, hi)} : (RRealOpt){0}; }
bool call_robot_act(RFigureRecipe *f, size_t clip, Bound *b, Val self, bool (*add)(Star *s, Val self, const RAct *a)) {
    Star *s = b->s; Text word = text(b, "act", ""); const char *what = NULL, *all[COUNT(mech_ACTS)], *near[4 * COUNT(mech_ACTS)]; size_t many = 0; const RRobot *r = NULL;
    if (BAD) return false;
    for (size_t i = 0; i < COUNT(mech_ACTS); i++) {
        const MechAct *a = &mech_ACTS[i]; all[i] = near[many++] = a->name;
        if (!what && IS(word, a->name)) what = a->name;
        for (size_t k = 0; k < 3; k++) if (a->also[k]) { near[many++] = a->also[k]; if (!what && IS(word, a->also[k])) what = a->name; }
    }
    if (!what) { unknown(s, "robot() does no", word, all, COUNT(all), near, many); return false; }
    if (strcmp(what, "walk") != 0) for (int i = 0; i < 2; i++) { const char *n = i ? "travel" : "speed"; if (has(b, n)) star_fail(s, "%s is for \"walk\", not %q", call_what(b, n), recipe_words(what)); }
    RRealOpt speed = some(b, "speed", 0.05, 60.), seconds = some(b, "seconds", 0.2, 60.); double much = forged_within(b, "much", 1., 0., 2.); bool travel = flag(b, "travel", false);
    if (BAD) return false;
    for (size_t i = 0; i < f->parts.n && !r; i++) r = mech_of(&f->parts.p[i].part.shape);
    if (!r) { star_fail(s, "clip.robot() moves a robot: %t was not made by .robot(...)", f->name); return false; }
    RClipRecipe *c = &AT(f->clips, clip); if (!seconds.is) seconds = c->seconds;
    // The Rust asks for all the memory there is.
    if ((seconds.is ? seconds.v : 60.) * c->fps > 1e6) { star_fail(s, "clip.robot(): more than a million frames"); return false; }
    Mem work, *m = &work; mem_open(m);
    MechAsk ask = {.has_speed = speed.is, .has_seconds = seconds.is, .speed = speed.v, .seconds = seconds.v, .much = much, .travel = travel};
    MechMoved o = mech_moved(m, r, built(s, m, r), what, &ask, c->fps); bool good;
    good = call_mech_moved(s, c, self, &o, !travel, add);
    mem_close(m);
    return good;
}

CALL(robot_kit) {
    UNUSED_; BOUND(b); RRobot r = {0}; CallKit k = {0};
    if (!star_bind(s, &b, "robot", KIT, COUNT(KIT), 1, a[0], a[1]) || !robot(&b, &r)) return WRONG_;
    Mem work, *m = &work; mem_open(m);
    const MechBuilt *there = built(s, m, &r);
    for (size_t i = 0; i < MECH_STUFFS; i++) {
        MechStuff of = mech_STUFFS[i]; bool is = false;
        for (size_t j = 0; j < there->parts.n; j++) is |= there->parts.p[j].stuff == of;
        if (is) ADD(k.parts, (CallPart){recipe_words(mech_stuff_name(of)), piece(s, &r, MECH_WHOLE + (uint32_t)of)});
    }
    mem_close(m);
    return call_kit(s, k);
}
const Native call_ROBOTS[1] = {TAKES("robot", robot_kit)};
const size_t call_N_ROBOTS = COUNT(call_ROBOTS);

const char *call_robot_like(Star *s, const RPart *p) {
    const RForged *f = forge_of(&p->shape);
    if (insect_of(&p->shape)) return insect_plain(call_say(s, "%.*s", (int)p->mat.n, p->mat.p));
    if (!f || f->what.is != FORGED_THING_ROBOT) return forge_like(store(s)->m, &p->shape, NULL);
    // A part on a figure's bone is called what it is of; to know it by its number the robot would be built again.
    return mech_plain(f->what.robot->piece < MECH_WHOLE ? call_say(s, "%.*s", (int)p->mat.n, p->mat.p) : mech_made_of(f->what.robot, NULL));
}

// What a recipe does to a clip of a figure: the second half of src/star_figure.rs. Every call is one more thing done to it, in the order written.
#include "call/figure.h"
#include "call/posed.h"
#include "human/spoken.h"
#include "call/robot.h"
#include "call/serpent.h"
#include "serpent/serpent.h"
#include "call/bird.h"
#include "call/insect.h"
#include <float.h>

static CallClip *clip_of(Star *s, Val self) { CallClip *c = held(self, &call_CLIP); if (!c) star_fail(s, "not a clip"); return c; }
bool call_act(Star *s, Val self, const RAct *a) {
    const CallClip *c = BAD ? NULL : clip_of(s, self);
    if (!c) return false;
    const RFigureRecipe *f = &AT(store(s)->recipe.figures, c->figure);
    if (f->bird && (a->is == ACT_WALK || a->is == ACT_ROAM || a->is == ACT_PLAY)) { star_fail(s, "that is for a body with arms or four legs; %t is a bird, whose moves are c.bird(\"walk\"), hop, peck, flap, glide .., art_spec(\"birds\")", f->name); return false; }
    RActNoSpans *acts = &AT(AT(store(s)->recipe.figures, c->figure).clips, c->index).acts;
    // Keys of one bone given one by one are one curve, until something else is done.
    if (a->is == ACT_KEY) for (size_t i = acts->n; i-- && AT(*acts, i).a.is == ACT_KEY;) {
        RActKey *k = &AT(*acts, i).a.key;
        if (k->add != a->key.add || !recipe_alike(k->bone, a->key.bone)) continue;
        for (size_t j = 0; j < a->key.keys.n; j++) ADD(k->keys, AT(a->key.keys, j));
        return true;
    }
    // Poses told one after another are one way through them all.
    if (a->is == ACT_POSED && acts->n && AT(*acts, acts->n - 1).a.is == ACT_POSED) {
        RPosed *was = AT(*acts, acts->n - 1).a.posed;
        if (was->add == a->posed->add && was->hold == a->posed->hold && was->arc == a->posed->arc) { for (size_t j = 0; j < a->posed->at.n; j++) ADD(was->at, AT(a->posed->at, j)); return true; }
    }
    ADD(*acts, (RActNoSpan){*a, {here(s)}});
    return true;
}
#define ACT(kind, field, ...) (call_act(s, self, &(RAct){.is = kind, .field = __VA_ARGS__}) ? self : WRONG_)
#define DO(name, called, required, ...) CALL(name) { UNUSED_; OPTIONS(b, called, required, __VA_ARGS__);
static Val or_none(Bound *b, const char *n) { Val v = got(b, n); return given(v) ? v : star_none(); }
static RD3Opt maybe_three(Bound *b, const char *n) { return has(b, n) ? (RD3Opt){true, three(b, n, d3(0., 0., 0.))} : (RD3Opt){0}; }
static RSpotMay spot_may(Bound *b, const char *n, const char *what) { Star *s = b->s; return has(b, n) && !BAD ? NEW(RSpot, call_spot(s, got(b, n), what)) : NULL; }

/// Keys of a bone, and when `both` the same mirrored on its other side.
static Val key(Star *s, Val self, Text bone, RKeyAts keys, bool add, bool both) {
    if (BAD) return WRONG_;
    if (both) {
        RTextOpt o = call_twin(s, bone); RKeyAts l = {0};
        if (!o.is) STOP("both=True needs a bone that says its side, such as upperarm_l, not %t", bone);
        for (size_t i = 0; i < keys.n; i++) { RKeyAt k = AT(keys, i); D3 *r = &k.rot.v, *at = &k.at.v; if (k.rot.is) *r = d3(r->c[0], -r->c[1], -r->c[2]); if (k.at.is) at->c[0] = -at->c[0]; ADD(l, k); }
        if (!call_act(s, self, &(RAct){.is = ACT_KEY, .key = {o.v, l, add}})) return WRONG_;
    }
    return ACT(ACT_KEY, key, {bone, keys, add});
}
static REase ease_of(Star *s, Text t) {
    static const char *const WORDS_[] = {"smooth", "stop", "linear", "hold", "in", "out", "past", "back", "bounce"}; static const REase IS[] = {EASE_SMOOTH, EASE_STOP, EASE_LINEAR, EASE_HOLD, EASE_IN, EASE_OUT, EASE_PAST, EASE_BACK, EASE_BOUNCE};
    for (size_t i = 0; i < COUNT(IS); i++) if (recipe_is(t, WORDS_[i])) return IS[i];
    star_fail(s, "ease is \"smooth\", \"stop\", \"linear\", \"hold\", \"in\", \"out\", \"past\", \"back\" or \"bounce\", not %q", t);
    return EASE_SMOOTH;
}
/// A place that may move: one spot, or `[(time, spot), ..]`.
static RRealSpots way(Star *s, Val v, const char *what) {
    RRealSpots o = {0}; const Val *p, *q; size_t n = 0, k = 0;
    if (BAD) return o;
    if (is_text(v)) { ADD(o, (RRealSpot){0., call_spot(s, v, what)}); return o; }
    if (!star_a_list(s, v, what, &p, &n)) return o;
    if (n == 3 && numeric(p[0]) && numeric(p[1]) && numeric(p[2])) { ADD(o, (RRealSpot){0., call_spot(s, v, what)}); return o; }
    for (size_t i = 0; i < n; i++) {
        if (!star_a_list(s, p[i], what, &q, &k)) return o;
        if (k != 2) { star_fail(s, "%s is a place, or a list of (seconds, place)", what); return o; }
        double t = num(s, q[0], what);
        if (BAD) return o;
        ADD(o, (RRealSpot){t, call_spot(s, q[1], what)});
        if (BAD) return o;
    }
    if (!n) star_fail(s, "%s is empty", what);
    return o;
}
/// A dict of names: its keys, and it itself in `d`. False: there is none, or told.
static bool pairs(Bound *b, const char *n, Val *d, const Val **p, size_t *many) {
    Star *s = b->s;
    *d = got(b, n); *many = 0;
    if (!given(*d) || BAD) return false;
    if (d->kind != V_DICT) { star_fail(s, "%s should be a dict", call_what(b, n)); return false; }
    return star_items(s, *d, p, many);
}
static bool named(Bound *b, const char *n, Val v) { Star *s = b->s; if (!BAD && !is_text(v)) star_fail(s, "%s has names for keys", call_what(b, n)); return !BAD; }

DO(do_key, "key", 2, "t", "bone", "rot", "at", "ease", "add", "both")
    RKeyAt k = {.t = real(&b, "t", 0.)}; RKeyAts keys = {0};
    k.rot = maybe_three(&b, "rot"); k.at = maybe_three(&b, "at"); k.ease = ease_of(s, text(&b, "ease", "smooth"));
    if (!BAD && !k.rot.is && !k.at.is) star_fail(s, "key() needs `rot` or `at`");
    ADD(keys, k);
    Text bone = text(&b, "bone", ""); bool add = flag(&b, "add", false), both = flag(&b, "both", false);
    return key(s, self, bone, keys, add, both);
}
DO(do_keys, "keys", 2, "bone", "keys", "add", "both")
    RKeyAts keys = {0}; const Val *p, *q; size_t n = 0, k = 0;
    if (!star_a_list(s, or_none(&b, "keys"), "keys() `keys`", &p, &n)) return WRONG_;
    if (!n) STOP("keys() `keys` is empty: [(0, (0, 0, 0)), (1, (0, 40, 0))], a second and the turn at it");
    for (size_t i = 0; i < n; i++) {
        if (!star_a_list(s, p[i], "keys() key", &q, &k)) return WRONG_;
        if (k != 2 && k != 3) STOP("keys() has (seconds, (x, y, z)) and may end with an ease");
        RKeyAt o = {.ease = EASE_SMOOTH}; o.t = num(s, q[0], "keys() seconds"); if (BAD) return WRONG_;
        o.rot = (RD3Opt){true, vec3(s, q[1], "keys() rot")}; if (BAD) return WRONG_;
        if (k == 3) o.ease = ease_of(s, is_text(q[2]) ? said(q[2]) : T("?"));
        if (BAD) return WRONG_;
        for (size_t j = 0; j < keys.n; j++) if (keys.p[j].t == o.t) STOP("keys() has two keys at %g seconds, the %i. and the %i.: one of them is for another time", o.t, (int64_t)j + 1, (int64_t)i + 1);
        ADD(keys, o);
    }
    Text bone = text(&b, "bone", ""); bool add = flag(&b, "add", false), both = flag(&b, "both", false);
    return key(s, self, bone, keys, add, both);
}
DO(do_pose, "pose", 1, "t", "bones", "ease", "add", "both", "at", "hold", "arc")
    { size_t none_ = 1; const Val *p_; const Val v = got(&b, "bones"); if (!has(&b, "at") && v.kind == V_DICT && star_items(s, v, &p_, &none_) && !none_) STOP("pose() `bones` is empty: say what each part does, {\"tail\": \"curl up 60\"}, or where ends are, at={\"arm_r\": (.3, -.4, 1)}"); }
    if (call_posed_is(&b)) { RPosed o; return call_posed_of(&b, ease_of(s, text(&b, "ease", "smooth")), &o) ? ACT(ACT_POSED, posed, NEW(RPosed, o)) : WRONG_; }
    if (!has(&b, "bones")) STOP("pose() needs `bones`, what each part does, {\"tail\": \"curl up 60\"}, or `at`, where ends are, {\"arm_r\": (.3, -.4, 1)}");
    double t = real(&b, "t", 0.); REase ease = ease_of(s, text(&b, "ease", "smooth")); bool add = flag(&b, "add", false), both = flag(&b, "both", false); Val d; const Val *p; size_t n; D3s rots = {0};
    if (BAD) return WRONG_;
    if (!pairs(&b, "bones", &d, &p, &n)) return BAD ? WRONG_ : self;
    for (size_t i = 0; i < n; i++) { if (!named(&b, "bones", p[i])) return WRONG_; ADD(rots, vec3(s, star_get(s, d, p[i]), "pose() rot")); if (BAD) return WRONG_; }
    for (size_t i = 0; i < n; i++) { RKeyAts keys = {0}; ADD(keys, (RKeyAt){.t = t, .rot = {true, AT(rots, i)}, .ease = ease}); if (wrong(key(s, self, said(p[i]), keys, add, both))) return WRONG_; }
    return self;
}
CALL(do_face) {
    UNUSED_;
    RActFace o = {.name = said(a[0])};
    if (numeric(a[1])) ADD(o.keys, (RRealReal){0., num(s, a[1], "face() `amount`")});
    else { D2s l = call_points2(s, a[1], "face() `amount`"); for (size_t i = 0; i < l.n; i++) ADD(o.keys, (RRealReal){AT(l, i).c[0], AT(l, i).c[1]}); }
    // A shape of the few that every face had is so many of the 52 on one that has those.
    const CallClip *c = BAD ? NULL : clip_of(s, self); const RFigureRecipe *f = c ? &AT(store(s)->recipe.figures, c->figure) : NULL; bool close = false; const char *is, *old = call_say(s, "%.*s", (int)o.name.n, o.name.p);
    if (f && f->human) for (size_t i = 0; i < f->human->shapes.n; i++) close |= recipe_is(AT(f->human->shapes, i), speak_NAMES[0]);
    if (close && speak_also(old, 0)) { for (int k = 0; (is = speak_also(old, k)); k++) { o.name = recipe_words(is); if (!call_act(s, self, &(RAct){.is = ACT_FACE, .face = o})) return WRONG_; } return self; }
    return BAD ? WRONG_ : ACT(ACT_FACE, face, o);
}
/// How reach() holds a hand: a word or a way for its palm, and for its fingers.
static RHeldMay held_of(Bound *b) {
    Star *s = b->s; RHeld o = {0};
    if (!has(b, "palm") && !has(b, "fingers")) return NULL;
    if (has(b, "rot")) { star_fail(s, "reach() has palm= or fingers= and rot=, and each says how the hand is turned: take one of them"); return NULL; }
    bool left = rig_is_left(call_ended(s, text(b, "bone", "")));
    for (int k = 0; k < 2 && !BAD; k++) {
        const char *n = k ? "fingers" : "palm"; Val v = got(b, n); RD3Opt *to = k ? &o.fingers : &o.palm;
        if (!given(v)) continue;
        to->is = true;
        if (!is_text(v)) to->v = vec3(s, v, call_what(b, n));
        else if (!palm_way(call_ended(s, said(v)), k, left, &to->v)) star_fail(s, "%s is %s, or a way (x, y, z) in the model's axes, not %q", call_what(b, n), k ? "\"up\", \"down\", \"in\", \"out\", \"front\", \"back\"" : "\"up\", \"down\", \"in\", \"front\"", said(v));
    }
    return NEW(RHeld, o);
}
DO(do_reach, "reach", 2, "bone", "to", "pole", "start", "end", "fade", "rot", "palm", "fingers", "chain", "body")
    RActReach o = {.held = held_of(&b)}; o.bone = text(&b, "bone", ""); o.to = way(s, or_none(&b, "to"), "reach() `to`"); o.pole = spot_may(&b, "pole", "reach() `pole`"); o.start = real(&b, "start", 0.); o.end = maybe(&b, "end");
    o.fade = real(&b, "fade", 0.15); o.rot = maybe_three(&b, "rot"); o.chain = count(&b, "chain", 2, 1); if (o.chain > 30) o.chain = 30; o.body = flag(&b, "body", false);
    return ACT(ACT_REACH, reach, o);
}
DO(do_aim, "aim", 2, "bone", "to", "start", "end", "fade", "most")
    RActAim o = {.bone = text(&b, "bone", "")}; o.to = way(s, or_none(&b, "to"), "aim() `to`"); o.start = real(&b, "start", 0.); o.end = maybe(&b, "end"); o.fade = real(&b, "fade", 0.25); o.most = real(&b, "most", 70.);
    return ACT(ACT_AIM, aim, o);
}
DO(do_plant, "plant", 0, "bones", "start", "end", "fade", "weight")
    RActPlant o = {.bones = call_names(&b, "bones")}; o.start = real(&b, "start", 0.); o.end = maybe(&b, "end"); o.fade = real(&b, "fade", 0.1); o.weight = real(&b, "weight", 0.);
    if (!BAD && !among(o.weight, 0., 1.)) star_fail(s, "plant() `weight` is how far the body comes over what stands, 0 not at all, 1 until it is balanced, not %g", o.weight);
    return ACT(ACT_PLANT, plant, o);
}
DO(do_touch, "touch", 0, "parts", "start", "end", "fade")
    RActTouch o = {.parts = call_names(&b, "parts")}; o.start = real(&b, "start", 0.); o.end = maybe(&b, "end"); o.fade = maybe(&b, "fade");
    return ACT(ACT_TOUCH, touch, o);
}
DO(do_go, "go", 1, "to", "seconds", "hold", "knee", "knees", "hands", "on", "back", "speed", "cycles", "start")
    NAMES(ALL, "stand", "kneel", "heels", "sit", "fours", "crawl", "belly", "lie")
    static const RGoTo IS[] = {GO_TO_STAND, GO_TO_KNEEL, GO_TO_HEELS, GO_TO_SIT, GO_TO_FOURS, GO_TO_CRAWL, GO_TO_BELLY, GO_TO_LIE};
    Text w = text(&b, "to", ""); uint32_t knees = count(&b, "knees", 2, 1); size_t i = 0; RGo o = {0};
    if (BAD) return WRONG_;
    while (i < COUNT(ALL) && !recipe_is(w, ALL[i])) i++;
    if (i == COUNT(ALL)) { const char *near = star_nearest(s, w, ALL, COUNT(ALL)); STOP("go() is to %t, not %q%s", call_listed(s, ALL, COUNT(ALL)), w, near ? call_say(s, "; did you mean \"%s\"?", near) : ""); }
    o.to = IS[i];
    if (o.to == GO_TO_KNEEL && knees == 1) o.to = GO_TO_KNEE;
    if (o.to == GO_TO_LIE && flag(&b, "back", false)) o.to = GO_TO_BACK;
    Text k = text(&b, "knee", "r");
    if (recipe_is(k, "r") || recipe_is(k, "right")) o.knee = 1; else if (!recipe_is(k, "l") && !recipe_is(k, "left")) star_fail(s, "go() `knee` is \"l\" or \"r\", not %q", k);
    if (has(&b, "seconds")) o.seconds = (RRealOpt){true, call_over_none(s, real(&b, "seconds", 1.), "go() `seconds`")};
    if (!BAD && o.seconds.is && o.seconds.v > 600.) star_fail(s, "go() `seconds` is up to 600");
    o.hold = real_from(&b, "hold", 0., 0., 600.); o.hands = flag(&b, "hands", true); o.on = maybe(&b, "on"); o.speed = call_over_none(s, real(&b, "speed", o.to == GO_TO_BELLY ? 0.3 : 0.5), "go() `speed`");
    o.cycles = count(&b, "cycles", 2, 1); if (o.cycles > 200) o.cycles = 200;
    o.start = text(&b, "start", "");
    return ACT(ACT_GO, go, o);
}
/// One thing of a scene: a file, a figure or a solid.
static RTextShape thing(Star *s, Val v, size_t n) {
    RTextShape o = {0};
    if (BAD) return o;
    if (is_text(v)) {
        Text p = said(v), name = p;
        if (!call_reads(s, p)) return o;
        for (size_t i = 0; i < p.n; i++) if (p.p[i] == '/') name = (Text){p.p + i + 1, p.n - i - 1};
        for (size_t i = 0; i < name.n; i++) if (name.p[i] == '.') name.n = i;
        return (RTextShape){name, solid_of(s, (RSolid){.is = SOLID_FILE, .file = {.path = p}})};
    }
    o.a = SAY("thing %zu", n + 1);
    if (held(v, &call_FIGURE)) { const RFigureRecipe *f = call_figure(s, v); if (f) (void)call_body_of(s, f, &o.b); }
    else o.b = call_shape(s, v, "scene() `things`");
    return o;
}
DO(do_scene, "scene", 0, "things", "floor")
    RActScene o = {0}; Val v = got(&b, "things"), d; const Val *p; size_t n = 0;
    if (!given(v)) ;
    else if (is_text(v) || held(v, &call_SOLID)) ADD(o.things, thing(s, v, 0));
    else if (v.kind == V_DICT) { if (pairs(&b, "things", &d, &p, &n)) for (size_t i = 0; i < n && named(&b, "things", p[i]); i++) { RTextShape x = thing(s, star_get(s, d, p[i]), 0); x.a = said(p[i]); ADD(o.things, x); } }
    else if (star_a_list(s, v, "scene() `things`", &p, &n)) for (size_t i = 0; i < n && !BAD; i++) ADD(o.things, thing(s, p[i], i));
    if (BAD) return WRONG_;
    v = star_get(s, a[1], star_text(s, T("floor")));
    if (!given(v) || v.kind != V_NONE) o.floor = (RRealOpt){true, real(&b, "floor", 0.)};
    return ACT(ACT_SCENE, scene, o);
}
/// True, or the clip it stands as.
static RTextOpt stands(Bound *b, const char *n) { Val v = got(b, n); if (!given(v)) return (RTextOpt){0}; if (is_text(v)) return (RTextOpt){true, said(v)}; return (RTextOpt){flag(b, n, false), T("")}; }
static Val goes(Star *s, Val self, const Val *a, bool run) {
    OPTIONS(b, run ? "run" : "walk", run ? 0 : 1, "speed", "cycles", "legs", "stand", "lift", "bob", "sway", "twist", "swing", "lean", "narrow", "crouch", "travel", "turn", "path", "start", "stop", "way", "style", "stance", "slope", "over", "kg", "gait");
    RWalk o = {0}; bool path = has(&b, "path"); Val v, d; const Val *p; size_t n;
    if (path) o.path = call_points2(s, got(&b, "path"), "walk() `path`");
    if (path && !BAD && !o.path.n) star_fail(s, "walk() `path` needs a point to go to, such as [(0, -2), (2, -4)]");
    o.start = stands(&b, "start"); o.stop = stands(&b, "stop");
    if (BAD) return WRONG_;
    uint32_t least_ = 1 + (o.start.is && o.stop.is);
    if (path && (has(&b, "cycles") || has(&b, "turn"))) STOP("walk() along a `path` takes the cycles and turns it needs: leave out `cycles` and `turn`");
    CallManner m = call_manner(&b);
    if (BAD) return WRONG_;
    o.way = m.way; o.style = m.style; o.stance = m.stance;
    if (o.way != 0. && (o.path.n || has(&b, "turn"))) STOP("walk() goes another `way` straight on: leave out `path` and `turn`");
    // One number up it, or how far it rises ahead and to its left.
    v = got(&b, "slope");
    if (given(v)) { if (numeric(v)) o.slope.c[0] = num(s, v, "walk() `slope`"); else o.slope = vec2(s, v, "walk() `slope`"); }
    if (!BAD && hypot(o.slope.c[0], o.slope.c[1]) > 50.) star_fail(s, "walk() `slope` is degrees the ground rises ahead, up to 45: 15 a steep street, 30 a roof; (0, 15) rises to its left. Steeper is climbed");
    v = got(&b, "over");
    if (v.kind == V_BOOL) o.over.is = v.b; else if (given(v)) o.over = (RTextsOpt){true, call_names(&b, "over")};
    if (!BAD && o.over.is && (o.slope.c[0] != 0. || o.slope.c[1] != 0. || o.way != 0.)) star_fail(s, "walk() goes `over` what the scene holds, which has slopes of its own: leave out `slope` and `way`");
    // What stands there does not come to it: it goes over it.
    o.travel = flag(&b, "travel", false) || o.over.is;
    o.load = maybe(&b, "kg");
    if (!BAD && o.load.is && !among(o.load.v, 0., 300.)) star_fail(s, "walk() `kg` is how heavy what it carries is, 10 a crate, 40 a sack, 75 a person: up to 300");
    o.turn = real(&b, "turn", 0.); o.speed = call_over_none(s, real(&b, "speed", run ? 4. : 1.), run ? "run() `speed`" : "walk() `speed`"); o.cycles = count(&b, "cycles", least_, least_);
    if (pairs(&b, "legs", &d, &p, &n)) for (size_t i = 0; i < n && named(&b, "legs", p[i]); i++) ADD(o.legs, (RTextReal){said(p[i]), num(s, star_get(s, d, p[i]), "walk() `legs`")});
    o.gait = maybe_text(&b, "gait");
    if (!BAD && o.gait.is) WORD(o.gait.v, four_WORDS, "walk() `gait`");
    o.stand = maybe(&b, "stand"); o.lift = maybe(&b, "lift");
    if (!BAD && o.lift.is && !among(o.lift.v, 0., 0.6)) star_fail(s, "walk() `lift` is how many metres a foot rises, .05 in a walk and .2 in a run, not %g", o.lift.v);
    o.bob = maybe(&b, "bob"); o.sway = maybe(&b, "sway"); o.twist = maybe(&b, "twist"); o.swing = maybe(&b, "swing"); o.lean = maybe(&b, "lean"); o.narrow = real(&b, "narrow", 0.75); o.crouch = real(&b, "crouch", 0.);
    if (!BAD && o.stand.is && !among(o.stand.v, 0.1, 0.95)) star_fail(s, "walk() `stand` is the share of the cycle a foot is down, 0.1 to 0.95");
    if (BAD) return WRONG_;
    // Told here, before a body is made for it, and not after (act/act.c has the same words for a clip that is made otherwise).
    const CallClip *c = clip_of(s, self);
    if (!c) return WRONG_;
    if (AT(AT(store(s)->recipe.figures, c->figure).clips, c->index).looped) {
        if (o.over.is) STOP("walk(over=…) goes over what stands there once: clip(…) without loop=True, and `cycles` as far as it goes");
        if ((o.slope.c[0] != 0. || o.slope.c[1] != 0.) && (o.turn != 0. || o.path.n)) STOP("walk(slope=…) in a loop goes straight on: the ground does not turn with the body, so each round would begin on another slope. clip(…) without loop=True, or leave out `turn` and `path`; slope=(0, 15) goes along it");
    }
    return ACT(ACT_WALK, walk, NEW(RWalk, o));
}
CALL(do_walk) { UNUSED_; return goes(s, self, a, false); }
// At such a speed it runs: the same gait, by the name it is looked for.
CALL(do_run) { UNUSED_; return goes(s, self, a, true); }
DO(do_turn, "turn", 1, "by", "stand")
    RActTurn o = {.by = real(&b, "by", 0.)};
    if (!BAD && !among(fabs(o.by), 1., 720.)) star_fail(s, "turn() is by 1 to 720 degrees, below zero to its right");
    o.stand = text(&b, "stand", "");
    return ACT(ACT_TURN, turn, o);
}
DO(do_use, "use", 0, "path", "clip", "feet", "map", "hands")
    RActUse o = {.path = maybe_text(&b, "path")}; Val d; const Val *p; size_t n;
    if (BAD || (o.path.is && !call_reads(s, o.path.v))) return WRONG_;
    if (pairs(&b, "map", &d, &p, &n)) for (size_t i = 0; i < n && named(&b, "map", p[i]); i++) { Val v = star_get(s, d, p[i]); if (!is_text(v)) STOP("use() `map` is names to names"); ADD(o.map, (RTextText){said(p[i]), said(v)}); }
    o.clip = maybe_text(&b, "clip"); o.feet = flag(&b, "feet", true); o.apart = !flag(&b, "hands", true);
    return ACT(ACT_USE, use, o);
}
DO(do_layer, "layer", 1, "clip", "bones", "weight", "start", "fade", "add", "fit")
    RActLayer o = {.clip = text(&b, "clip", "")}; o.bones = call_names(&b, "bones"); o.weight = real_from(&b, "weight", 1., 0., 1.); o.start = real(&b, "start", 0.); o.fade = real(&b, "fade", 0.2); o.add = flag(&b, "add", false); o.fit = flag(&b, "fit", false);
    if (has(&b, "bones") && !o.bones.n && !BAD) STOP("layer() `bones` is empty, so it would lie over none: say which, [\"clavicle_r\"], or leave it out for all of them");
    return ACT(ACT_LAYER, layer, o);
}
DO(do_spring, "spring", 0, "bone", "stiff", "damp", "heavy")
    RActSpring o = {.bone = text(&b, "bone", "")}; o.stiff = real_from(&b, "stiff", 150., 1., 5000.); o.damp = real_from(&b, "damp", 8., 0., 200.); o.heavy = real(&b, "heavy", 0.);
    return ACT(ACT_SPRING, spring, o);
}
DO(do_clean, "clean", 0, "jitter", "pops", "feet", "loop", "drift", "thin")
    RClean o = {0}; Val v = got(&b, "loop");
    if (v.kind == V_BOOL) { if (v.b) o.cycle = (RD2Opt){true, {{0.5, DBL_MAX}}}; }
    else if (given(v)) { o.cycle = (RD2Opt){true, vec2(s, v, "clean() `loop`, True or (least, most) seconds,")}; if (!BAD && !(o.cycle.v.c[0] > 0. && o.cycle.v.c[1] >= o.cycle.v.c[0])) star_fail(s, "clean() `loop` is (least, most) seconds, such as (.8, 1.4)"); }
    v = got(&b, "thin");
    if (given(v)) { o.thin = (RRealOpt){true, num(s, v, "clean() `thin`")}; if (!BAD && !among(o.thin.v, 1e-5, 0.1)) star_fail(s, "clean() `thin` is how far anything may move, in metres: .001 is a millimetre"); }
    o.pops = flag(&b, "pops", true); o.jitter = real_from(&b, "jitter", 1., 0., 10.); o.feet = flag(&b, "feet", true); o.drift = flag(&b, "drift", false);
    return ACT(ACT_CLEAN, clean, o);
}
CALL(do_loop) {
    UNUSED_;
    double by = !given(a[0]) || a[0].kind == V_NONE ? 0.25 : call_over_none(s, num(s, a[0], "loop() `blend`"), "loop() `blend`");
    return ACT(ACT_LOOP, loop, {by});
}
DO(do_expect, "expect", 1, "bone", "near", "still", "above", "below", "within", "start", "end")
    RExpect o = {0};
    if (has(&b, "near")) o.near = way(s, got(&b, "near"), "expect() `near`");
    o.bone = text(&b, "bone", ""); o.still = flag(&b, "still", false); o.above = maybe(&b, "above"); o.below = maybe(&b, "below"); o.within = real(&b, "within", 0.03); o.start = real(&b, "start", 0.); o.end = maybe(&b, "end");
    if (!BAD && !o.near.n && !o.still && !o.above.is && !o.below.is) star_fail(s, "expect() needs near=, still=True, above= or below=");
    if (!BAD && !among(o.within, 0.0001, 10.)) star_fail(s, "expect() `within` is in metres: .03 is three centimetres");
    return ACT(ACT_EXPECT, expect, o);
}
CALL(do_ragdoll) { UNUSED_; RRagdoll r = call_said_ragdoll(s, a); return ACT(ACT_RAGDOLL, ragdoll, r); }
CALL(do_speed) {
    UNUSED_; double by = within(call_over_none(s, num(s, a[0], "speed()"), "speed()"), 0.02, 50.); RActSpeed o = {.by = by};
    if (!BAD && given(a[1]) && a[1].kind != V_NONE) o.start = (RRealOpt){true, num(s, a[1], "speed() start")};
    if (!BAD && given(a[2]) && a[2].kind != V_NONE) o.end = (RRealOpt){true, num(s, a[2], "speed() end")};
    return BAD ? WRONG_ : ACT(ACT_SPEED, speed, o);
}
CALL(do_trim) { UNUSED_; double from = num(s, a[0], "trim() start"), to = BAD ? 0. : num(s, a[1], "trim() end"); return ACT(ACT_TRIM, trim, {.start = from, .end = to}); }
CALL(do_reverse) { UNUSED_; return call_act(s, self, &(RAct){.is = ACT_REVERSE}) ? self : WRONG_; }
CALL(do_mirror) { UNUSED_; return call_act(s, self, &(RAct){.is = ACT_MIRROR}) ? self : WRONG_; }
CALL(do_root_motion) { UNUSED_; return ACT(ACT_ROOT_MOTION, root_motion, {given(a[0]) && a[0].b}); }
CALL(do_in_place) { UNUSED_; return ACT(ACT_IN_PLACE, in_place, {given(a[0]) && a[0].b}); }

#define X(name) TAKES(#name, call_act_##name),
static const Param AMOUNT[] = {{"name", P_TEXT}, {"amount", P_ANY}}, BLEND[] = {{"blend", P_ANY | P_OPT}}, BY[] = {{"by", P_ANY}, {"start", P_ANY | P_OPT}, {"end", P_ANY | P_OPT}}, ENDS[] = {{"start", P_ANY}, {"end", P_ANY}}, TURN[] = {{"turn", P_BOOL | P_OPT}};
CALL(do_robot) {
    UNUSED_; BOUND(b);
    if (!star_bind(s, &b, "robot", call_ROBOT_ACT, COUNT(call_ROBOT_ACT), 1, a[0], a[1])) return WRONG_;
    const CallClip *c = clip_of(s, self);
    return c && call_robot_act(&AT(store(s)->recipe.figures, c->figure), c->index, &b, self, call_act) ? self : WRONG_;
}
CALL(do_serpent) {
    UNUSED_; BOUND(b); RSerpentAct o;
    if (!star_bind(s, &b, "serpent", call_SERPENT_ACT, COUNT(call_SERPENT_ACT), 1, a[0], a[1])) return WRONG_;
    const CallClip *c = clip_of(s, self);
    if (!c) return WRONG_;
    RFigureRecipe *f = &AT(store(s)->recipe.figures, c->figure); RClipRecipe *r = &AT(f->clips, c->index); bool round_;
    // What goes round and round by itself is a loop, until something comes after it on the same bones.
    if (!call_serpent_act(f, &b, &o)) return WRONG_;
    round_ = serpent_rounds(o.what, o.path.n > 0);
    if (!r->acts.n) r->looped |= round_;
    else for (size_t i = 0; i < r->acts.n && !r->seconds.is; i++) { const RAct *x = &r->acts.p[i].a; if (x->is == ACT_SERPENT && recipe_alike(x->serpent->row, o.row) && !(o.from > 0.) && !o.end.is) r->looped = false; }
    return ACT(ACT_SERPENT, serpent, NEW(RSerpentAct, o));
}
CALL(do_bird) {
    UNUSED_; BOUND(b);
    if (!star_bind(s, &b, "bird", call_BIRD_ACT, COUNT(call_BIRD_ACT), 1, a[0], a[1])) return WRONG_;
    const CallClip *c = clip_of(s, self);
    return c && call_bird_act(&AT(store(s)->recipe.figures, c->figure), c->index, &b, self, call_act) ? self : WRONG_;
}
CALL(do_insect) {
    UNUSED_; BOUND(b);
    if (!star_bind(s, &b, "insect", call_INSECT_ACT, COUNT(call_INSECT_ACT), 1, a[0], a[1])) return WRONG_;
    const CallClip *c = clip_of(s, self);
    return c && call_insect_act(&AT(store(s)->recipe.figures, c->figure), c->index, &b, self, call_act) ? self : WRONG_;
}
static const Native ON_CLIP[] = {TAKES("robot", do_robot), TAKES("serpent", do_serpent), TAKES("bird", do_bird), TAKES("insect", do_insect), CALL_ON_CLIP(X) TAKES("key", do_key), TAKES("keys", do_keys), TAKES("pose", do_pose), {"face", do_face, PARAMS(AMOUNT), NULL, NULL}, TAKES("reach", do_reach), TAKES("aim", do_aim),
    TAKES("plant", do_plant), TAKES("touch", do_touch), TAKES("go", do_go), TAKES("scene", do_scene), TAKES("walk", do_walk), TAKES("run", do_run), TAKES("attack", call_act_strike), TAKES("turn", do_turn), TAKES("use", do_use), TAKES("layer", do_layer), TAKES("spring", do_spring),
    TAKES("clean", do_clean), {"loop", do_loop, PARAMS(BLEND), NULL, NULL}, TAKES("expect", do_expect), TAKES("ragdoll", do_ragdoll), {"speed", do_speed, PARAMS(BY), NULL, NULL}, {"trim", do_trim, PARAMS(ENDS), NULL, NULL},
    {"reverse", do_reverse, NULL, 0, NULL, NULL}, {"mirror", do_mirror, NULL, 0, NULL, NULL}, {"root_motion", do_root_motion, PARAMS(TURN), NULL, NULL}, {"in_place", do_in_place, PARAMS(TURN), NULL, NULL}};
static Text show_clip(Star *s, Val v) { const CallClip *c = v.host->of; Text t = show(s, recipe_way_Text(), &c->name); return SAY("clip(%.*s)", TX(t)); }
static Val attr_clip(Star *s, Val v, Text name) { return recipe_is(name, "name") ? star_text(s, ((const CallClip *)v.host->of)->name) : call_missing(s, "clip", name); }
const HostType call_CLIP = {.name = "clip", .methods = ON_CLIP, .n = COUNT(ON_CLIP), .attr = attr_clip, .show = show_clip};

// A weapon worked with by the hands that hold it, and whole sets of clips for a character that is played: `c.wield()`, `f.moves()`.
#include "call/figure.h"
#include "call/forged.h"


static const RGun *gun_in(const RShape *of) {
    if (of->is != SHAPE_SOLID || of->solid->is != SOLID_MODEL || of->solid->model->is != OP_FORGED || of->solid->model->forged.what.is != FORGED_THING_GUN) return NULL;
    return of->solid->model->forged.what.gun;
}
/// What `forge.hold()` put in a hand: that sort of weapon.
static bool has_arm(const RFigureRecipe *r, const char *socket, const char *weapon) {
    for (size_t i = 0; i < r->parts.n; i++) {
        const RSpot *on = r->parts.p[i].on; const RShape *of = &r->parts.p[i].part.shape;
        if (!on || on->is != SPOT_ON || !recipe_is(on->on, socket) || of->is != SHAPE_SOLID || of->solid->is != SOLID_MODEL || of->solid->model->is != OP_FORGED) continue;
        const RForgedThing *what = &of->solid->model->forged.what;
        if (what->is == FORGED_THING_ARM && recipe_is(what->arm->weapon, weapon)) return true;
    }
    return false;
}
/// The gun its right hand has, as `forge.hold()` put it there.
static const RGun *gun_of(const RFigureRecipe *r) {
    for (size_t i = 0; i < r->parts.n; i++) {
        const RSpot *on = r->parts.p[i].on;
        if (on && on->is == SPOT_ON && recipe_is(on->on, "grip_r")) { const RGun *g = gun_in(&r->parts.p[i].part.shape); if (g) return g; }
    }
    return NULL;
}
/// Arms alone are seen through their own eyes.
static bool alone(const RFigureRecipe *r) { return r->human && r->human->arms_alone; }
/// One thing done with it; what of the gun moves then of itself comes along.
static RWield wielded(Star *s, const RFigureRecipe *r, const char *what, bool first) {
    const RGun *gun = gun_of(r);
    RWield o = {.what = recipe_words(what), .pose = T("ready"), .first = first, .power = 1., .weapon = T(""), .stance = T("")};
    if (!gun) { if (has_arm(r, "grip_l", "bow")) o.weapon = T("bow"); return o; }
    o.weapon = gun->kind;
    const char *own = !strcmp(what, "fire") ? "fire" : !strcmp(what, "reload") ? "reload" : !strcmp(what, "inspect") ? "inspect" : NULL;
    if (!own) return o;
    const RClipRecipe c = forge_gun_clip(store(s)->m, gun, own, here(s));
    for (size_t i = 0; i < c.acts.n; i++) {
        const RAct *a = &c.acts.p[i].a;
        // The gun as a whole goes as the hands take it.
        if (a->is == ACT_KEY && !recipe_is(a->key.bone, "gun")) ADD(o.keys, a->key);
    }
    o.gun_long = c.seconds.is ? c.seconds.v : 0.;
    return o;
}
#define WIELD(o) ((RAct){.is = ACT_WIELD, .wield = NEW(RWield, o)})
Val call_act_wield(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "wield", 1, "what", "pose", "first", "seconds", "power", "look", "stance");
    NAMES(POSES, "ready", "aim")
    const CallClip *c = held(self, &call_CLIP); const Text what = text(&b, "what", ""); const Val *p; size_t n = 0;
    if (BAD || !c || !WORD(what, wield_ACTS, "wield() `what`")) return WRONG_;
    RWield o = wielded(s, &AT(store(s)->recipe.figures, c->figure), call_say(s, "%.*s", (int)what.n, what.p), flag(&b, "first", alone(&AT(store(s)->recipe.figures, c->figure))));
    o.what = what; o.pose = text(&b, "pose", "ready"); WORD(o.pose, POSES, "wield() `pose`");
    o.seconds = maybe(&b, "seconds"); o.power = within(real(&b, "power", 1.), 0., 3.);
    if (!BAD && o.seconds.is && !among(o.seconds.v, 0.05, 60.)) star_fail(s, "wield() `seconds` is .05 to 60, not %g", o.seconds.v);
    if (has(&b, "look") && star_a_list(s, got(&b, "look"), "wield() `look`", &p, &n)) {
        if (n != 2) STOP("wield() `look` is (degrees to its left, degrees up), such as (30, 0)");
        for (int i = 0; i < 2; i++) o.look.c[i] = num(s, p[i], "wield() `look`");
        if (!BAD && !(among(o.look.c[0], -80., 80.) && among(o.look.c[1], -70., 70.))) star_fail(s, "wield() `look` is up to 80 degrees to a side and 70 up or down: turn the body for more");
    }
    o.stance = text(&b, "stance", "");
    if (o.stance.n) WORD(o.stance, stance_ALL, "wield() `stance`");
    // A shot and a hand at a magazine are quicker than thirty frames a second show.
    RClipRecipe *on = &AT(AT(store(s)->recipe.figures, c->figure).clips, c->index);
    if (!BAD && !on->looped && !on->acts.n && on->fps == 30.) on->fps = 60.;
    return BAD ? WRONG_ : call_act(s, self, &WIELD(o)) ? self : WRONG_;
}
/// Lower in its knees, over all the clip does so far.
Val call_act_crouch(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "crouch", 0, "by", "turn", "start", "end", "fade");
    RLow o = {.by = real(&b, "by", has(&b, "turn") ? 0. : 0.3), .turn = real(&b, "turn", 0.), .start = most(real(&b, "start", 0.), 0.), .end = maybe(&b, "end"), .fade = within(real(&b, "fade", 0.35), 0., 60.), .in = has(&b, "start")};
    if (!BAD && !among(o.turn, -60., 60.)) star_fail(s, "crouch() `turn` is how many degrees its hips turn to its left under a chest that stays: -60 to 60, not %g", o.turn);
    if (!BAD && !among(o.by, o.turn != 0. ? 0. : 0.01, 3.)) star_fail(s, "crouch() `by` is how many metres its hips come down: .3, not %g", o.by);
    if (!BAD && o.end.is && o.end.v <= o.start) star_fail(s, "crouch() `end` is after its `start`");
    return BAD ? WRONG_ : call_act(s, self, &(RAct){.is = ACT_LOW, .low = o}) ? self : WRONG_;
}

// ---- `f.moves()`: every clip a controller asks for, by the names it asks by
static const char *const KINDS[] = {"hands", "sword", "shield", "two_handed", "rifle", "pistol", "bow"};
typedef enum { M_HANDS, M_SWORD, M_SHIELD, M_BOTH, M_RIFLE, M_PISTOL, M_BOW } MoveKind;
static const char *const GROUPS[] = {"go", "turn", "crouch", "jump", "climb", "swim", "hurt", "dead", "dodge", "fight"};
typedef struct { CallMoves w; const RFigureRecipe *f; MoveKind kind; bool first; RTexts only, named; RMoves all; double low; const char *group; Text idle; } Moves;

/// What it holds is told by what hangs there and by which hands are closed on it.
static MoveKind kind_held(const RFigureRecipe *f) {
    const RGun *gun = gun_of(f);
    bool right = false, both = false, left = false;
    if (gun) { static const char *const SHORT[] = {"pistol", "revolver", "western", "flintlock"}; for (size_t i = 0; i < COUNT(SHORT); i++) if (recipe_is(gun->kind, SHORT[i])) return M_PISTOL; return M_RIFLE; }
    if (has_arm(f, "grip_l", "bow")) return M_BOW;
    // A hand on what hangs from the other's is the second on it.
    for (size_t i = 0; i < f->holds.n; i++) {
        const RHoldRecipe *h = &f->holds.p[i];
        if (h->pose.is) continue;
        const bool r = recipe_is(h->hand, "hand_r"), other = h->what.is && recipe_is(h->what.v, r ? "grip_l" : "grip_r");
        right |= r && !other; left |= !r && !other; both |= other;
    }
    return both ? M_BOTH : right && (left || has_arm(f, "grip_l", "shield")) ? M_SHIELD : right ? M_SWORD : M_HANDS;
}
/// Something for both hands that hangs from the left one: the sets draw and swing what the right hand has.
static bool left_first(const RFigureRecipe *f) {
    bool right = false, both = false;
    for (size_t i = 0; i < f->holds.n; i++) {
        const RHoldRecipe *h = &f->holds.p[i];
        if (h->pose.is) continue;
        const bool r = recipe_is(h->hand, "hand_r"), other = h->what.is && recipe_is(h->what.v, r ? "grip_l" : "grip_r");
        right |= r && !other; both |= r && other;
    }
    return both && !right;
}
static bool is_gun(const Moves *v) { return v->kind == M_RIFLE || v->kind == M_PISTOL; }
static bool asked(Moves *v, const char *group) {
    v->group = group;
    // Of clips asked for by their names all are made, and those that are not wanted left out: fewer().
    bool on = !v->only.n || v->named.n;
    for (size_t i = 0; i < v->only.n; i++) on |= recipe_is(v->only.p[i], group);
    return on;
}
typedef struct { const char *from, *to; double speed, way; RD2Opt aim; } As;
/// One clip, and what a game needs to know of it. `from` and `to`: the clips it comes out of and leads into, where that is not standing.
static void put(Moves *v, const char *name, bool looped, As as, const RAct *acts, size_t n) {
    Star *s = v->w.s; const Text clip = call_set_name(&v->w, name);
    RAct all[8]; bool wields = v->first || v->kind == M_HANDS;
    for (size_t i = 0; i < n; i++) { all[i] = acts[i]; wields |= acts[i].is == ACT_WIELD; }
    // What it holds stays out of its legs and its belly, whatever it does upright; a fall comes to rest on the floor.
    const bool dead = !strcmp(v->group, "dead"), roll = !strncmp(name, "Roll", 4);
    if (!wields && !dead && !(roll && v->kind == M_SHIELD)) all[n++] = WIELD(((RWield){.what = T("clear"), .pose = T("ready"), .power = 1., .weapon = T(""), .stance = T("")}));
    call_set_clip(&v->w, clip, looped, all, n);
    // A shot, a blow, a leap aside and a foot of one who runs are quicker than thirty frames a second show.
    if (!looped && (acts[0].is == ACT_WIELD || (!strcmp(v->group, "dodge") && roll == (v->kind == M_SHIELD)) || !strcmp(v->group, "fight") || !strncmp(name, "Run", 3) || !strcmp(name, "Dive"))) v->w.clips.p[v->w.clips.n - 1].fps = 60.;
    const Text own = looped ? clip : v->idle;
    ADD(v->all, ((RMove){.clip = clip, .group = recipe_words(v->group), .speed = round(as.speed * 100.) / 100., .direction = as.way == 180. ? 180. : 0. - as.way, .from = !as.from ? own : *as.from ? call_set_name(&v->w, as.from) : T(""), .to = !as.to ? own : *as.to ? call_set_name(&v->w, as.to) : T(""), .aim = as.aim}));
}
#define PUT(name, looped, as, ...) do { const RAct put_[] = {__VA_ARGS__}; put(v, name, looped, (As)as, put_, COUNT(put_)); } while (0)
#define THUS(...) {__VA_ARGS__}
#define WALK(o) ((RAct){.is = ACT_WALK, .walk = NEW(RWalk, o)})
#define ROOT(turned) ((RAct){.is = ACT_ROOT_MOTION, .root_motion = {turned}})
#define LOW(...) ((RAct){.is = ACT_LOW, .low = {.by = v->low, __VA_ARGS__}})
/// Led over into the first moment of an earlier clip.
static RAct then(Moves *v, const char *clip, double fade) {
    Star *s = v->w.s; RPolish o = {.how = POLISH_HOW_THEN, .fade = fade, .seed = 1};
    ADD(o.names, call_set_name(&v->w, clip));
    return (RAct){.is = ACT_POLISH, .polish = NEW(RPolish, o)};
}
/// It stands as an earlier clip begins, for the whole clip.
static RAct as_in(Moves *v, const char *clip) {
    Star *s = v->w.s; RPolish o = {.how = POLISH_HOW_COPY, .much = 1., .seed = 1};
    ADD(o.names, call_set_name(&v->w, clip));
    return (RAct){.is = ACT_POLISH, .polish = NEW(RPolish, o)};
}
/// One done out of standing.
static RPlay from_idle(Moves *v, RPlayWhat what, const char *kind) { RPlay o = *call_set_play(&v->w, what, (RRealOpt){0}, kind).play; o.start = v->idle; return o; }
#define PLAY(o) ((RAct){.is = ACT_PLAY, .play = NEW(RPlay, o)})
static RAct hands(Moves *v, const char *what, const char *pose, D2 look) {
    Star *s = v->w.s; RWield o = wielded(s, v->f, what, v->first);
    o.pose = recipe_words(pose); o.look = look; if (!v->first && v->w.how.stance.is) o.stance = v->w.how.stance.v;
    return WIELD(o);
}
/// The other hand lets go of what is held in both, from when to when: arms that are thrown about.
static RAct lets(Moves *v, double start, RRealOpt end) {
    Star *s = v->w.s;
    return (RAct){.is = ACT_GRAB, .grab = NEW(RGrab, ((RGrab){.what = T(""), .hand = T("hand_l"), .pose = {true, T("relaxed")}, .start = start, .end = end, .reach = {true, 0.25}, .much = 1.}))};
}
static RAct roams(Moves *v, RRoam o) {
    Star *s = v->w.s; Text *const said[] = {&o.start, &o.stop, &o.part, &o.way};
    for (size_t i = 0; i < COUNT(said); i++) if (!said[i]->p) *said[i] = T("");
    o.by = 1; o.power = 1.;
    return (RAct){.is = ACT_ROAM, .roam = NEW(RRoam, o)};
}
/// A gait in every way it is gone, its starts and stops ahead, back and to both sides. `low`: crouched. `aims`: what it holds before the eye.
static void gait(Moves *v, const char *name, double speed, bool run, bool low, bool aims, bool ends, const char *stands) {
    Star *s = v->w.s; CallMoves *w = &v->w;
    for (size_t i = 0; i < 8; i++) {
        const double way = call_set_WAYS[i].by, fast = speed * (i ? call_set_pace(way, run) : 1.); const char *clip = i ? call_say(s, "%s_%s", name, call_set_WAYS[i].n) : name;
        RWalk go = call_set_walk(w, fast, way); go.travel = w->root;
        RAct acts[4]; size_t n = 0;
        acts[n++] = WALK(go);
        // Aslant its hips turn half way to where it goes, or against it where it goes back, and its chest does not.
        const double hips = fabs(way) == 45. || fabs(way) == 135. ? (run ? 30. : 16.) * (fabs(way) < 90. ? 1. : -1.) * (way < 0. ? -1. : 1.) : 0.;
        if (low || hips != 0.) acts[n++] = (RAct){.is = ACT_LOW, .low = {.by = low ? v->low : 0., .turn = hips, .fade = 0.35}};
        if (aims) acts[n++] = hands(v, "aim", "aim", (D2){{0., 0.}});
        if (w->root) acts[n++] = ROOT(false);
        put(v, clip, true, (As){.speed = fast, .way = way}, acts, n);
        call_set_sample(w, call_set_name(w, clip), round(fast * 100.) / 100., way == 180. ? 180. : 0. - way);
        if (way == 180.) call_set_sample(w, call_set_name(w, clip), round(fast * 100.) / 100., -180.);
        for (int stop = 0; ends && !(i & 1) && stop < 2; stop++) {
            go = call_set_walk(w, fast, way); go.cycles = run && !i ? 2 : 1; go.travel = true;
            *(stop ? &go.stop : &go.start) = (RTextOpt){true, call_set_name(w, stands)};
            const char *end = call_say(s, "%s_%s%s", name, stop ? "Stop" : "Start", i ? call_say(s, "_%s", call_set_WAYS[i].n) : "");
            PUT(end, false, THUS(.from = stop ? clip : stands, .to = stop ? stands : clip, .speed = fast, .way = way), WALK(go), ROOT(false));
        }
    }
}
/// Where the clips so far lie in a space of their own.
static void spaced(Moves *v, RFigureRecipe *f, const char *name) {
    Star *s = v->w.s;
    ADD(f->blend, ((RTextBlendSamples){call_set_name(&v->w, name), v->w.at}));
    v->w.at = (RBlendSamples){0};
}
static void seen_whole(Moves *v, RFigureRecipe *f, double jog, double run) {
    Star *s = v->w.s; CallMoves *w = &v->w; const bool gun = is_gun(v), bow = v->kind == M_BOW, both = gun || v->kind == M_BOTH; const D2 ahead = {{0., 0.}};
    const RAct idle = call_set_play(w, PLAY_WHAT_IDLE, (RRealOpt){true, 6.}, "");
    const RRealOpt none = {0}, six = {true, 6.};
    // What all else stands as is there whatever is asked for.
    (void)asked(v, "go"); if (gun) PUT("Idle", true, THUS(0), idle, hands(v, "hold", "ready", ahead)); else PUT("Idle", true, THUS(0), idle); call_set_sample(w, v->idle, 0., 0.);
    if (asked(v, "go")) {
        gait(v, "Walk", w->walk, false, false, false, true, "Idle");
        if (jog > 0.) gait(v, "Jog", jog, true, false, false, true, "Idle");
        if (run > 0.) gait(v, "Run", run, true, false, false, true, "Idle");
        spaced(v, f, "");
    }
    w->at = (RBlendSamples){0};
    if (asked(v, "turn")) for (size_t i = 0; i < COUNT(call_set_TURNS); i++) PUT(call_set_TURNS[i].n, false, THUS(0), (RAct){.is = ACT_TURN, .turn = {call_set_TURNS[i].by, v->idle}}, ROOT(true));
    if (asked(v, "crouch")) {
        // Bare hands have a crouch of their own; with a weapon it stands as it did, only lower.
        const RTextOpt was = w->how.stance; const double low = v->low; const bool own = v->kind == M_HANDS && !was.is;
        if (own) { w->how.stance = (RTextOpt){true, T("crouch")}; v->low = low * 0.5; }
        const RAct down = call_set_play(w, PLAY_WHAT_IDLE, six, "");
        if (own) PUT("Crouch_Idle", true, THUS(0), down); else PUT("Crouch_Idle", true, THUS(0), down, LOW(.fade = 0.35));
        call_set_sample(w, call_set_name(w, "Crouch_Idle"), 0., 0.);
        gait(v, "Crouch_Walk", w->walk * 0.9, false, true, false, false, "Crouch_Idle");
        spaced(v, f, "Crouch_");
        for (size_t i = 0; i < COUNT(call_set_TURNS); i++) PUT(call_say(s, "Crouch_%s", call_set_TURNS[i].n), false, THUS(.from = "Crouch_Idle", .to = "Crouch_Idle"), (RAct){.is = ACT_TURN, .turn = {call_set_TURNS[i].by, call_set_name(w, "Crouch_Idle")}}, ROOT(true));
        w->how.stance = was; v->low = low;
        PUT("Crouch_Down", false, THUS(.to = "Crouch_Idle"), PLAY(((RPlay){.what = PLAY_WHAT_IDLE, .kind = T(""), .seconds = {true, 0.05}, .power = 1., .seed = w->seed, .count = 1, .stance = was, .style = w->how.style, .start = v->idle})), as_in(v, "Idle"), then(v, "Crouch_Idle", 0.42));
        PUT("Crouch_Up", false, THUS(.from = "Crouch_Idle"), PLAY(((RPlay){.what = PLAY_WHAT_IDLE, .kind = T(""), .seconds = {true, 0.05}, .power = 1., .seed = w->seed, .count = 1, .stance = was, .style = w->how.style, .start = v->idle})), as_in(v, "Crouch_Idle"), then(v, "Idle", 0.42));
    }
    if (asked(v, "jump")) {
        RPlay up = from_idle(v, PLAY_WHAT_JUMP, "start");
        const RAct holds = hands(v, "hold", "ready", ahead), loop[2] = {call_set_play(w, PLAY_WHAT_JUMP, none, "loop"), holds}, land[3] = {call_set_play(w, PLAY_WHAT_JUMP, none, "land"), then(v, "Idle", 0.2), holds};
        put(v, "Jump_Loop", true, (As){0}, loop, 1 + gun);
        const RAct off[3] = {PLAY(up), then(v, "Jump_Loop", 0.15), holds};
        put(v, "Jump_Start", false, (As){.to = "Jump_Loop"}, off, 2 + gun);
        put(v, "Jump_Land", false, (As){.from = "Jump_Loop"}, land, 2 + gun);
    }
    #define ROAMS(...) roams(v, (RRoam){__VA_ARGS__})
    // What it holds is on its back or put away while it climbs or swims, and a game plays the set for bare hands: with a weapon only when asked for.
    const bool bare = v->kind == M_HANDS || v->only.n || v->named.n;
    if (bare && asked(v, "climb")) {
        #define UP_DOWN(name, says) PUT(name, true, THUS(0), ROAMS(.how = ROAM_HOW_LADDER, .count = 10, .way = T(says), .travel = w->root))
        UP_DOWN("Ladder_Up", "up"); UP_DOWN("Ladder_Down", "down");
        PUT("Hang", true, THUS(0), ROAMS(.how = ROAM_HOW_HANG));
        PUT("Shimmy_L", true, THUS(.way = 90.), ROAMS(.how = ROAM_HOW_SHIMMY, .way = T("left"), .travel = w->root));
        PUT("Shimmy_R", true, THUS(.way = -90.), ROAMS(.how = ROAM_HOW_SHIMMY, .way = T("right"), .travel = w->root));
        PUT("Hang_Start", false, THUS(.to = "Hang"), ROAMS(.how = ROAM_HOW_HANG, .start = v->idle), then(v, "Hang", 0.2));
        PUT("Pull_Up", false, THUS(.from = "Hang"), ROAMS(.how = ROAM_HOW_PULL_UP, .stop = v->idle));
        PUT("Drop", false, THUS(.from = "Hang"), ROAMS(.how = ROAM_HOW_DROP, .stop = v->idle));
        PUT("Mantle", false, THUS(0), ROAMS(.how = ROAM_HOW_MANTLE, .high = {true, 1.2}, .start = v->idle, .stop = v->idle));
        const char *on = run > 0. ? "Run" : jog > 0. ? "Jog" : "Walk"; const double fast = run > 0. ? least(run, 3.6) : jog > 0. ? jog : 2.6;
        if (!asked(v, "go")) on = "";
        (void)asked(v, "climb");
        PUT("Vault", false, THUS(.from = on, .to = on, .speed = fast), ROAMS(.how = ROAM_HOW_VAULT, .speed = {true, fast}));
    }
    if (bare && asked(v, "swim")) {
        PUT("Swim_Idle", true, THUS(0), ROAMS(.how = ROAM_HOW_SWIM, .part = T("tread")));
        PUT("Swim", true, THUS(.speed = 1.3), ROAMS(.how = ROAM_HOW_SWIM, .part = T("crawl"), .speed = {true, 1.3}, .travel = w->root));
        PUT("Swim_Breast", true, THUS(.speed = 0.85), ROAMS(.how = ROAM_HOW_SWIM, .part = T("breast"), .speed = {true, 0.85}, .travel = w->root));
        PUT("Swim_Under", true, THUS(.speed = 0.8), ROAMS(.how = ROAM_HOW_SWIM, .part = T("under"), .speed = {true, 0.8}, .travel = w->root));
        PUT("Dive", false, THUS(.to = "Swim_Under"), ROAMS(.how = ROAM_HOW_SWIM, .part = T("dive"), .start = v->idle), then(v, "Swim_Under", 0.3));
    }
    static const CallWay FOUR[4] = {{"F", 0.}, {"L", 90.}, {"R", -90.}, {"B", 180.}};
    if (asked(v, "hurt")) {
        for (size_t i = 0; i < COUNT(FOUR); i++) for (int hard = 0; hard < 2; hard++) {
            RPlay o = from_idle(v, PLAY_WHAT_HIT, "body"); o.way = (RRealOpt){true, FOUR[i].by}; o.power = hard ? 1.2 : 0.6;
            const RAct acts[4] = {PLAY(o), then(v, "Idle", 0.3), ROOT(false), hands(v, "hold", "ready", ahead)};
            put(v, call_say(s, "%s_%s", hard ? "Stagger" : "Hit", FOUR[i].n), false, (As){.way = FOUR[i].by}, acts, 3 + gun);
        }
        RPlay o = from_idle(v, PLAY_WHAT_HIT, "head"); o.way = (RRealOpt){true, 0.}; o.power = 0.8;
        const RAct acts[4] = {PLAY(o), then(v, "Idle", 0.3), ROOT(false), hands(v, "hold", "ready", ahead)};
        put(v, "Hit_Head", false, (As){0}, acts, 3 + gun);
    }
    if (asked(v, "dead")) {
        static const struct { const char *n, *kind; int side; } FALLS[] = {{"Dead_B", "back", -1}, {"Dead_F", "front", -1}, {"Dead_L", "side", 0}, {"Dead_R", "side", 1}, {"Dead_Knees", "knees", -1}};
        // Not onto what it holds.
        for (size_t i = 0; i < COUNT(FALLS); i++) {
            const char *n = FALLS[i].n;
            static const char *const NOT[] = {[M_HANDS] = "", [M_SWORD] = "Dead_R", [M_SHIELD] = "Dead_R Dead_F Dead_Knees", [M_BOTH] = "Dead_R Dead_F Dead_Knees", [M_RIFLE] = "Dead_Knees", [M_PISTOL] = "", [M_BOW] = "Dead_R Dead_F Dead_Knees"};
            if (strstr(NOT[v->kind], n)) continue;
            RPlay o = from_idle(v, PLAY_WHAT_FALL, FALLS[i].kind); if (FALLS[i].side >= 0) o.side = (RSizeOpt){true, (size_t)FALLS[i].side};
            // The free arm comes over it, and down no quicker than one falls.
            if (v->kind == M_HANDS && FALLS[i].side == 1) o.seconds = (RRealOpt){true, 2.};
            const RAct acts[2] = {PLAY(o), lets(v, 0.12, none)}; put(v, n, false, (As){.to = ""}, acts, 1 + both);
        }
    }
    if (asked(v, "dodge")) for (int roll = 0; roll < 2; roll++) for (size_t i = 0; i < COUNT(FOUR); i++) {
        // It rolls the way it faces: to a side a game turns it first. Nobody does with a bow in his hand.
        if (roll && ((i & 3) % 3 || v->kind == M_BOW)) continue;
        RPlay o = from_idle(v, PLAY_WHAT_DODGE, roll ? "roll" : "hop"); o.way = (RRealOpt){true, FOUR[i].by};
        // From a stance as wide as that of two hands on one blade nobody hops as far.
        if (!roll && v->kind == M_BOTH) o.far = (RRealOpt){true, 0.75};
        // What is long is swung round by it.
        if (roll && v->kind != M_HANDS && !gun) o.seconds = (RRealOpt){true, v->kind == M_BOTH ? 2. : v->kind == M_SHIELD ? 1.5 : 1.3};
        // A gun is taken close with both hands, what is longer with one.
        const RAct acts[4] = {PLAY(o), then(v, "Idle", 0.2), ROOT(false), gun ? hands(v, "tuck", "ready", ahead) : lets(v, 0.02, (RRealOpt){true, 1.2})};
        put(v, call_say(s, "%s_%s", roll ? "Roll" : "Dodge", FOUR[i].n), false, (As){.way = FOUR[i].by}, acts, 3 + (roll && (both || gun)));
    }
    if (!asked(v, "fight")) return;
    if (gun) {
        PUT("Aim", true, THUS(0), idle, hands(v, "aim", "aim", ahead));
        PUT("Aim_In", false, THUS(.to = "Aim"), hands(v, "raise", "ready", ahead));
        PUT("Aim_Out", false, THUS(.from = "Aim"), hands(v, "lower", "ready", ahead));
        w->at = (RBlendSamples){0}; call_set_sample(w, call_set_name(w, "Aim"), 0., 0.);
        gait(v, "Aim_Walk", w->walk, false, false, true, false, "Aim");
        spaced(v, f, "Aim_");
        // Where it can aim without its feet: a middle, and eight round it.
        static const struct { const char *n; double x, y; } LOOKS[] = {{"C", 0., 0.}, {"L", 1., 0.}, {"LU", 0.85, 0.85}, {"U", 0., 1.}, {"RU", -0.85, 0.85}, {"R", -1., 0.}, {"RD", -0.85, -0.85}, {"D", 0., -1.}, {"LD", 0.55, -0.55}};
        for (size_t i = 0; i < COUNT(LOOKS); i++) { const D2 look = {{LOOKS[i].x * 60., LOOKS[i].y * 38.}}; PUT(call_say(s, "Aim_%s", LOOKS[i].n), false, THUS(.from = "Aim", .to = "Aim", .aim = {true, {{0. - look.c[0], round(look.c[1] * 10.) / 10.}}}), hands(v, "look", "aim", look)); }
        PUT("Fire", false, THUS(0), hands(v, "fire", "ready", ahead));
        PUT("Aim_Fire", false, THUS(.from = "Aim", .to = "Aim"), hands(v, "fire", "aim", ahead));
        PUT("Reload", false, THUS(0), hands(v, "reload", "ready", ahead));
        PUT("Inspect", false, THUS(0), hands(v, "inspect", "ready", ahead));
        PUT("Melee", false, THUS(0), hands(v, "melee", "ready", ahead));
        PUT("Equip", false, THUS(.from = ""), hands(v, "equip", "ready", ahead));
        PUT("Holster", false, THUS(.to = ""), hands(v, "holster", "ready", ahead));
        PUT("Crouch_Aim", true, THUS(0), idle, LOW(.fade = 0.35), hands(v, "aim", "aim", ahead));
        return;
    }
    if (bow) {
        // One shot, whole, and in the parts a game holds it by: drawn, held, let go.
        RPlay o = from_idle(v, PLAY_WHAT_GESTURE, "loose");
        const RAct turned = {.is = ACT_REVERSE}, led = then(v, "Idle", 0.12);     // out of standing: led into it backwards
        PUT("Shoot", false, THUS(0), PLAY(o), turned, led, turned, then(v, "Idle", 0.25));
        PUT("Fire", false, THUS(.from = "Aim"), PLAY(o), ((RAct){.is = ACT_TRIM, .trim = {.56, 1., true}}), then(v, "Idle", 0.25));
        PUT("Aim_In", false, THUS(.to = "Aim"), PLAY(o), ((RAct){.is = ACT_TRIM, .trim = {0., .56, true}}), turned, led, turned);
        RPolish alive = {.how = POLISH_HOW_ALIVE, .much = 0.6, .seed = 1, .fade = 0.15};
        PUT("Aim", true, THUS(0), idle, as_in(v, "Fire"), ((RAct){.is = ACT_POLISH, .polish = NEW(RPolish, alive)}));
        return;
    }
    static const struct { const char *n, *kind; int side; } HANDS_[] = {{"Attack_1", "jab", -1}, {"Attack_2", "punch", -1}, {"Attack_3", "hook", -1}, {"Attack_4", "uppercut", -1}, {"Kick", "kick", -1}, {"Kick_2", "roundhouse", -1}},
        BLADE[] = {{"Attack_1", "slash", -1}, {"Attack_2", "backhand", -1}, {"Attack_3", "overhead", -1}, {"Attack_4", "thrust", -1}, {"Kick", "kick", -1}, {"Bash", "bash", -1}};
    const char *stand = "Idle";
    const RTextOpt was = w->how.stance;
    if (v->kind == M_HANDS && !was.is) { w->how.stance = (RTextOpt){true, T("fists")}; stand = "Guard"; PUT("Guard", true, THUS(0), call_set_play(w, PLAY_WHAT_IDLE, six, "")); }
    for (size_t i = 0; i < COUNT(BLADE); i++) {
        const bool own = v->kind == M_HANDS; if (!own && i == 5 && v->kind != M_SHIELD) continue;
        RPlay o = from_idle(v, PLAY_WHAT_STRIKE, own ? HANDS_[i].kind : BLADE[i].kind); o.start = call_set_name(w, stand);
        PUT(own ? HANDS_[i].n : BLADE[i].n, false, THUS(.from = stand, .to = stand), PLAY(o), then(v, stand, 0.25), ROOT(false));
    }
    RPlay o = from_idle(v, PLAY_WHAT_BLOCK, ""); o.start = call_set_name(w, stand); o.hold = 0.35;
    PUT("Block", false, THUS(.from = stand, .to = stand), PLAY(o), then(v, stand, 0.25), ROOT(false));
    w->how.stance = was;
    if (v->kind != M_HANDS) { PUT("Equip", false, THUS(.from = ""), hands(v, "equip", "ready", ahead)); PUT("Holster", false, THUS(.to = ""), hands(v, "holster", "ready", ahead)); }
}
/// Arms alone, before their own eyes.
static void own_eyes(Moves *v) {
    const bool gun = is_gun(v), bow = v->kind == M_BOW; const D2 o = {{0., 0.}}; const double walk = v->w.walk;
    (void)asked(v, "go"); PUT("Idle", true, THUS(0), hands(v, "hold", "ready", o));
    if (asked(v, "go")) { PUT("Walk", true, THUS(.speed = walk), hands(v, "walk", "ready", o)); PUT("Jog", true, THUS(.speed = 3.), hands(v, "run", "ready", o)); PUT("Run", true, THUS(.speed = 5.), hands(v, "sprint", "ready", o)); }
    if (asked(v, "jump")) { PUT("Jump_Start", false, THUS(0), hands(v, "jump", "ready", o)); PUT("Jump_Land", false, THUS(0), hands(v, "land", "ready", o)); }
    if (!asked(v, "fight")) return;
    if (gun || bow) {
        PUT("Aim", true, THUS(0), hands(v, "aim", "aim", o));
        PUT("Aim_In", false, THUS(.to = "Aim"), hands(v, "raise", "ready", o));
        PUT("Aim_Out", false, THUS(.from = "Aim"), hands(v, "lower", "ready", o));
        PUT("Aim_Walk", true, THUS(.speed = walk), hands(v, "walk", "aim", o));
        PUT("Fire", false, THUS(0), hands(v, "fire", "ready", o));
        PUT("Aim_Fire", false, THUS(.from = "Aim", .to = "Aim"), hands(v, "fire", "aim", o));
        PUT("Reload", false, THUS(0), hands(v, "reload", "ready", o));
        PUT("Melee", false, THUS(0), hands(v, "melee", "ready", o));
    } else {
        PUT("Attack_1", false, THUS(0), hands(v, "melee", "ready", o));
        PUT("Attack_2", false, THUS(0), hands(v, "melee_2", "ready", o));
        PUT("Attack_3", false, THUS(0), hands(v, "melee_3", "ready", o));
        PUT("Block", false, THUS(0), hands(v, "block", "ready", o));
    }
    PUT("Inspect", false, THUS(0), hands(v, "inspect", "ready", o));
    PUT("Equip", false, THUS(.from = ""), hands(v, "equip", "ready", o));
    PUT("Holster", false, THUS(.to = ""), hands(v, "holster", "ready", o));
}
/// Leaves only the clips asked for, by a group or by name, and what they come from, lead to and stand as. `spaces`: how many spaces there were before.
static void fewer(Moves *v, RFigureRecipe *f, size_t spaces) {
    Star *s = v->w.s; const size_t n = v->all.n;
    if (BAD) return;
    Mem own; mem_open(&own);
    Flags keep = {0};
    if (v->w.clips.n != n) give_up("a set of moves with a clip that is none of them");
    const char **there = star_room(s, (n + COUNT(GROUPS)) * sizeof *there);
    for (size_t i = 0; i < n; i++) {
        bool on = false;
        there[i] = call_say(s, "%.*s", TX(v->all.p[i].clip));
        for (size_t k = 0; k < v->only.n; k++) on |= recipe_alike(v->all.p[i].group, v->only.p[k]);
        PUSH(&own, keep, on);
    }
    for (size_t i = 0; i < COUNT(GROUPS); i++) there[n + i] = GROUPS[i];
    for (size_t k = 0; k < v->named.n; k++) {
        const Text with = call_set_name(&v->w, call_say(s, "%.*s", TX(v->named.p[k]))); bool is = false;
        for (size_t i = 0; i < n; i++) if (recipe_alike(v->all.p[i].clip, v->named.p[k]) || recipe_alike(v->all.p[i].clip, with)) keep.p[i] = is = true;
        if (is) continue;
        const char *near = star_nearest(s, v->named.p[k], there, n + COUNT(GROUPS));
        if (near) star_fail(s, "moves() `only`: this set has no clip %q; did you mean %q?", v->named.p[k], recipe_words(near));
        else star_fail(s, "moves() `only` is groups (%t) or clips of the set, not %q", call_listed(s, GROUPS, COUNT(GROUPS)), v->named.p[k]);
        mem_close(&own);
        return;
    }
    // Whom one that stays names stays too, whichever of its acts says it.
    for (bool more = true; more;) {
        more = false;
        for (size_t i = 0; i < n; i++) {
            if (!keep.p[i]) continue;
            const Text said_ = recipe_debug(&own, recipe_way_RClipRecipe(), &AT(v->w.clips, i));
            for (size_t k = 0; k < n; k++) {
                const Text c = v->all.p[k].clip; const char *q = call_say(s, "\"%.*s\"", TX(c));
                if (keep.p[k] || !(recipe_alike(v->all.p[i].from, c) || recipe_alike(v->all.p[i].to, c) || memmem(said_.p, said_.n, q, strlen(q)))) continue;
                keep.p[k] = more = true;
            }
        }
    }
    size_t to = 0;
    for (size_t i = 0; i < n; i++) if (keep.p[i]) { v->w.clips.p[to] = v->w.clips.p[i]; v->all.p[to++] = v->all.p[i]; }
    v->w.clips.n = v->all.n = to;
    // A space some of whose clips are gone is none.
    to = spaces;
    for (size_t i = spaces; i < f->blend.n; i++) {
        bool whole = true;
        for (size_t k = 0; k < f->blend.p[i].b.n; k++) { bool is = false; for (size_t c = 0; c < v->all.n; c++) is |= recipe_alike(v->all.p[c].clip, f->blend.p[i].b.p[k].clip); whole &= is; }
        if (whole) f->blend.p[to++] = f->blend.p[i];
    }
    f->blend.n = to;
    mem_close(&own);
}
static double faster(Bound *b, const char *n, double d) { Star *s = b->s; Val v = got(b, n); return given(v) && v.kind == V_NONE ? 0. : call_over_none(s, real(b, n, d), call_say(s, "moves() `%s`", n)); }
Val call_moves(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "moves", 0, "kind", "only", "first", "walk", "jog", "run", "crouch", "stance", "style", "name", "root", "seed");
    RFigureRecipe *f = call_figure(s, self);
    if (!f || BAD) return WRONG_;
    static const char *const STANCE[] = {NULL, "sword", "shield", "two_handed", "rifle", "pistol", "bow"};
    Moves m = {.w = {.s = s, .span = here(s)}, .f = f, .kind = kind_held(f), .first = flag(&b, "first", alone(f)), .low = real(&b, "crouch", 0.32)}, *v = &m;
    if (has(&b, "kind")) { const Text kind = text(&b, "kind", ""); if (BAD || !WORD(kind, KINDS, "moves() `kind`")) return WRONG_; for (size_t i = 0; i < COUNT(KINDS); i++) if (recipe_is(kind, KINDS[i])) m.kind = (MoveKind)i; }
    if (has(&b, "only")) {
        const RTexts all = call_names(&b, "only");
        for (size_t i = 0; i < all.n && !BAD; i++) { bool group = false; for (size_t k = 0; k < COUNT(GROUPS); k++) group |= recipe_is(all.p[i], GROUPS[k]); if (group) ADD(m.only, all.p[i]); else ADD(m.named, all.p[i]); }
    }
    m.w.how = call_manner(&b); m.w.name = text(&b, "name", ""); m.w.root = flag(&b, "root", false); m.w.seed = count(&b, "seed", 1, 0);
    m.w.walk = call_over_none(s, real(&b, "walk", 1.4), "moves() `walk`");
    const double jog = faster(&b, "jog", 3.), run = faster(&b, "run", 4.5);
    if (BAD) return WRONG_;
    if (!among(m.low, 0.05, 1.)) STOP("moves() `crouch` is how many metres its hips come down: .32, not %g", m.low);
    if ((jog > 0. && jog <= m.w.walk) || (run > 0. && run <= (jog > 0. ? jog : m.w.walk))) STOP("moves() goes faster from `walk` to `jog` to `run`; None leaves one out");
    if (is_gun(v) && !gun_of(f)) STOP("moves(kind=%q) is for hands that have a gun: forge.hold(f, forge.gun(%q)) first", recipe_words(KINDS[m.kind]), recipe_words(KINDS[m.kind]));
    if (m.kind == M_BOTH && !m.first && left_first(f)) STOP("moves() is for a weapon in the right hand, the left one second on it, and this one hangs from the left: forge.hold(f, weapon) without hand=\"left\"; or give it single clips, f.clip(\"Jab\").strike(\"thrust\")");
    if (!m.w.how.stance.is && STANCE[m.kind] && !m.first) m.w.how.stance = (RTextOpt){true, recipe_words(STANCE[m.kind])};
    m.idle = call_set_name(&m.w, "Idle");
    const size_t spaces = f->blend.n;
    if (m.first) own_eyes(v); else seen_whole(v, f, jog, run);
    if (m.named.n) fewer(v, f, spaces);
    if (BAD || !call_set_given(&m.w, f)) return WRONG_;
    ADD(f->sets, ((RMoveSet){m.w.name, recipe_words(KINDS[m.kind]), m.first, m.all}));
    return self;
}

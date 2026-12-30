// src/star_act.rs in C: hands that hold and bodies that act, and the set of clips that `f.locomotion()` gives (src/rig/set.rs).
#include "call/figure.h"
#include "call/forged.h"

bool call_word(Star *s, Text w, const char *const *all, size_t n, const char *what) {
    for (size_t i = 0; i < n; i++) if (recipe_is(w, all[i])) return true;
    if (BAD) return false;
    const char *near = star_nearest(s, w, all, n);
    if (n && !*all[0]) { all++; n--; }               // "" is what is meant when nothing is said
    star_fail(s, "%s is %t, not %q%s", what, call_listed(s, all, n), w, near ? call_say(s, "; did you mean \"%s\"?", near) : "");
    return false;
}
static int side_of(Star *s, Text t) { return fingers_side(call_ended(s, t)); }
static Text hand_named(Bound *b, const char *n) { Star *s = b->s; Text h = text(b, n, "hand_r"); if (!BAD && side_of(s, h) < 0) star_fail(s, "%s is \"hand_l\" or \"hand_r\", not %q", call_what(b, n), h); return h; }
static RGripKindOpt kind_of(Bound *b) {
    Star *s = b->s;
    if (!has(b, "kind")) return (RGripKindOpt){0};
    Text k = text(b, "kind", "");
    static const RGripKind IS[] = {GRIP_KIND_POWER, GRIP_KIND_PISTOL, GRIP_KIND_HOOK, GRIP_KIND_PINCH, GRIP_KIND_TRIPOD, GRIP_KIND_BALL, GRIP_KIND_FLAT};
    if (WORD(k, grip_KINDS, call_what(b, "kind"))) for (size_t i = 0; i < COUNT(IS); i++) if (recipe_is(k, grip_KINDS[i])) return (RGripKindOpt){true, IS[i]};
    return (RGripKindOpt){0};
}
static RD3Opt maybe_three(Bound *b, const char *n) { return has(b, n) ? (RD3Opt){true, three(b, n, d3(0., 0., 0.))} : (RD3Opt){0}; }
static bool no_way(RD3Opt a) { return a.is && ddot(a.v, a.v) < 1e-12; }

// ---- of a figure: what its hands hold
Val call_hold_grip(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "grip", 0, "hand", "what", "at", "axis", "kind", "roll", "flip", "seat");
    RFigureRecipe *f = call_figure(s, self); RHoldRecipe o = {.span = here(s)};
    o.hand = hand_named(&b, "hand"); o.what = maybe_text(&b, "what"); o.at = maybe_three(&b, "at"); o.axis = maybe_three(&b, "axis"); o.kind = kind_of(&b); o.roll = real(&b, "roll", 0.); o.flip = flag(&b, "flip", false); o.seat = flag(&b, "seat", true);
    if (!BAD && no_way(o.axis)) star_fail(s, "grip() `axis` is a way, such as (0, 0, 1)");
    if (!f || BAD) return WRONG_;
    ADD(f->holds, o);
    return self;
}
/// The hand a call names, and the other too when it says `both`.
static RTexts hands(Bound *b, Text hand) { Star *s = b->s; RTexts o = {0}; ADD(o, hand); if (flag(b, "both", false)) { RTextOpt t = call_twin(s, hand); if (t.is) ADD(o, t.v); } return o; }
Val call_hold_hand(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "hand", 2, "hand", "pose", "both");
    RFigureRecipe *f = call_figure(s, self); Text hand = hand_named(&b, "hand"), pose = text(&b, "pose", ""); RSpan at = here(s);
    if (BAD || !WORD(pose, fingers_READY, "hand() `pose`")) return WRONG_;
    RTexts all = hands(&b, hand);
    if (!f || BAD) return WRONG_;
    for (size_t i = 0; i < all.n; i++) ADD(f->holds, (RHoldRecipe){.hand = AT(all, i), .seat = true, .pose = {true, pose}, .span = at});
    return self;
}

// ---- words that several calls take
/// Which way: a word or degrees to its left.
static RRealOpt way(Bound *b, const char *n, RRealOpt or) {
    Star *s = b->s; Val v = got(b, n);
    NAMES(ALL, "front", "left", "back", "right", "front_left", "front_right", "back_left", "back_right")
    static const double IS[] = {0., 90., 180., -90., 45., -45., 135., -135.};
    if (!given(v)) return or;
    if (!is_text(v)) return (RRealOpt){true, real(b, n, 0.)};
    if (WORD(said(v), ALL, call_what(b, n))) for (size_t i = 0; i < COUNT(IS); i++) if (recipe_is(said(v), ALL[i])) return (RRealOpt){true, IS[i]};
    return or;
}
CallManner call_manner(Bound *b) {
    Star *s = b->s; CallManner o = {0};
    o.style = maybe_text(b, "style"); if (!o.style.v.n) o.style = (RTextOpt){0};
    if (o.style.is) call_word(s, o.style.v, manner_STYLES + 1, COUNT(manner_STYLES) - 1, call_what(b, "style"));
    o.stance = maybe_text(b, "stance"); if (!o.stance.v.n) o.stance = (RTextOpt){0};
    if (o.stance.is) WORD(o.stance.v, stance_ALL, call_what(b, "stance"));
    if (star_has(b, "way")) o.way = way(b, "way", (RRealOpt){true, 0.}).v;
    return o;
}
static RSizeOpt side(Bound *b, const char *n) {
    Star *s = b->s;
    if (!has(b, n)) return (RSizeOpt){0};
    Text t = text(b, n, ""); int k = side_of(s, t);
    if (k < 0 && !BAD) star_fail(s, "%s is \"hand_l\" or \"hand_r\", not %q", call_what(b, n), t);
    return (RSizeOpt){true, k == 1};
}
static RSpotMay spot_may(Bound *b, const char *n, const char *what) { Star *s = b->s; return has(b, n) && !BAD ? NEW(RSpot, call_spot(s, got(b, n), what)) : NULL; }

// ---- acts
#define WITH "seconds", "hold", "power", "stance", "style", "seed", "start"
#define DO(name, called, required, ...) Val call_act_##name(CALL_ARGS) { UNUSED_; OPTIONS(b, called, required, __VA_ARGS__);
static RPlay played(RPlayWhat what) { return (RPlay){.what = what, .kind = T(""), .power = 1., .seed = 1, .count = 1, .start = T("")}; }
/// What every act takes, besides what `o` has already.
static Val play(Bound *b, Val self, RPlay o) {
    Star *s = b->s;
    o.stance = maybe_text(b, "stance"); o.style = maybe_text(b, "style");
    if (o.stance.is) WORD(o.stance.v, stance_ALL, call_what(b, "stance"));
    if (o.style.is) WORD(o.style.v, manner_STYLES, call_what(b, "style"));
    if (has(b, "start") && !is_text(got(b, "start"))) star_fail(s, "%s is the name of the clip it begins from, \"Idle\"; acts follow each other as they are written", call_what(b, "start"));
    if (has(b, "seconds")) o.seconds = (RRealOpt){true, call_over_none(s, real(b, "seconds", 1.), call_what(b, "seconds"))};
    if (!BAD && o.seconds.is && o.seconds.v > 600.) star_fail(s, "%s is up to 600", call_what(b, "seconds"));
    o.hold = within(real(b, "hold", 0.), 0., 600.); o.power = real(b, "power", 1.);
    if (!BAD && o.far.is && !(fabs(o.far.v) <= 1000.)) star_fail(s, "%s is in metres, .5 is a step, and up to 1000, not %g", call_what(b, "far"), o.far.v);
    if (!BAD && o.power > 10.) star_fail(s, "%s is how hard: 1 is usual, 2 a great deal, not %g", call_what(b, "power"), o.power);
    o.seed = count(b, "seed", 1, 0); o.start = text(b, "start", "");
    return call_act(s, self, &(RAct){.is = ACT_PLAY, .play = NEW(RPlay, o)}) ? self : WRONG_;
}
DO(stance, "stance", 1, "name", "seconds", "hold", "style", "start")
    RPlay o = played(PLAY_WHAT_STANCE); o.kind = text(&b, "name", ""); WORD(o.kind, stance_ALL, "stance() `name`");
    o.style = maybe_text(&b, "style"); if (o.style.is) WORD(o.style.v, manner_STYLES, "stance() `style`");
    o.seconds = maybe(&b, "seconds"); o.hold = within(real(&b, "hold", 0.), 0., 600.); o.start = text(&b, "start", "");
    if (!BAD && o.seconds.is && o.seconds.v > 600.) star_fail(s, "stance() `seconds` is up to 600");
    return call_act(s, self, &(RAct){.is = ACT_PLAY, .play = NEW(RPlay, o)}) ? self : WRONG_;
}
DO(idle, "idle", 0, WITH) return play(&b, self, played(PLAY_WHAT_IDLE)); }
DO(look, "look", 0, "at", "way", "up", WITH)
    RPlay o = played(PLAY_WHAT_LOOK); o.at = spot_may(&b, "at", "look() `at`");
    if (!BAD && !o.at && !has(&b, "way") && !has(&b, "up")) star_fail(s, "look() needs a place to look `at`, or a `way`, such as look(way=40)");
    o.way = way(&b, "way", (RRealOpt){0}); o.high = maybe(&b, "up");
    return play(&b, self, o);
}
DO(strike, "strike", 0, "kind", "at", "hand", "far", "high", WITH)
    RPlay o = played(PLAY_WHAT_STRIKE);
    // The last of a beast's, a kick, is among a person's already.
    const char *all[COUNT(show_STRIKES) + COUNT(creature_STRIKES) - 1];
    for (size_t i = 0; i < COUNT(all); i++) all[i] = i < COUNT(show_STRIKES) ? show_STRIKES[i] : creature_STRIKES[i - COUNT(show_STRIKES)];
    o.kind = text(&b, "kind", "slash");
    if (BAD || !WORD(o.kind, all, "strike() `kind`")) return WRONG_;
    if (!recipe_is(o.kind, "pounce")) for (int i = 0; i < 2; i++) if (has(&b, i ? "high" : "far")) STOP("strike() `%s` is of a \"pounce\", in metres; %q has at= what it hits", i ? "high" : "far", o.kind);
    o.at = spot_may(&b, "at", "strike() `at`"); o.side = side(&b, "hand"); o.far = maybe(&b, "far"); o.high = maybe(&b, "high");
    return play(&b, self, o);
}
DO(block, "block", 0, "kind", WITH) RPlay o = played(PLAY_WHAT_BLOCK); o.kind = text(&b, "kind", ""); if (o.kind.n) WORD(o.kind, show_BLOCKS, "block() `kind`"); return play(&b, self, o); }
DO(dodge, "dodge", 0, "kind", "way", "far", WITH) RPlay o = played(PLAY_WHAT_DODGE); o.kind = text(&b, "kind", "hop"); WORD(o.kind, show_DODGES, "dodge() `kind`"); o.way = way(&b, "way", (RRealOpt){0}); o.far = maybe(&b, "far"); return play(&b, self, o); }
DO(jump, "jump", 0, "high", "far", "way", "part", WITH)
    NAMES(PARTS, "start", "loop", "land")
    RPlay o = played(PLAY_WHAT_JUMP); o.kind = text(&b, "part", ""); if (o.kind.n) WORD(o.kind, PARTS, "jump() `part`");
    if (has(&b, "high")) o.high = (RRealOpt){true, call_over_none(s, real(&b, "high", 0.4), "jump() `high`")};
    if (!BAD && o.high.is && o.high.v > 20.) star_fail(s, "jump() `high` is in metres, .4 is usual, and up to 20, not %g", o.high.v);
    o.way = way(&b, "way", (RRealOpt){0}); o.far = maybe(&b, "far");
    return play(&b, self, o);
}
DO(hurt, "hurt", 0, "way", "kind", "far", WITH) NAMES(PARTS, "body", "head") RPlay o = played(PLAY_WHAT_HIT); o.kind = text(&b, "kind", "body"); WORD(o.kind, PARTS, "hurt() `kind`"); o.way = way(&b, "way", (RRealOpt){true, 0.}); o.far = maybe(&b, "far"); return play(&b, self, o); }
DO(fall, "fall", 0, "kind", "side", WITH) RPlay o = played(PLAY_WHAT_FALL); o.kind = text(&b, "kind", "back"); WORD(o.kind, show_FALLS, "fall() `kind`"); o.side = side(&b, "side"); return play(&b, self, o); }
DO(gesture, "gesture", 1, "kind", "at", "hand", "way", "up", "count", WITH)
    RPlay o = played(PLAY_WHAT_GESTURE); const char *all[COUNT(show_GESTURES) + COUNT(creature_GESTURES)];
    for (size_t i = 0; i < COUNT(all); i++) all[i] = i < COUNT(show_GESTURES) ? show_GESTURES[i] : creature_GESTURES[i - COUNT(show_GESTURES)];
    o.kind = text(&b, "kind", ""); WORD(o.kind, all, "gesture() `kind`");
    o.at = spot_may(&b, "at", "gesture() `at`"); o.side = side(&b, "hand"); o.way = way(&b, "way", (RRealOpt){0}); o.high = maybe(&b, "up"); o.count = count(&b, "count", 1, 1); if (o.count > 200) o.count = 200;
    return play(&b, self, o);
}

// ---- a clip as it is so far, made livelier
static bool there(Bound *b, const char *n) { return star_has(b, n) && has(b, n); }
static RPolish polish(RPolishHow how) { return (RPolish){.how = how, .much = 1., .fade = 0.15, .seed = 1}; }
static Val polished(Star *s, Val self, RPolish o) { return call_act(s, self, &(RAct){.is = ACT_POLISH, .polish = NEW(RPolish, o)}) ? self : WRONG_; }
/// What they all take, besides what `o` has already.
static Val told(Bound *b, Val self, RPolish o, double from, double to) {
    Star *s = b->s; const Val *p; size_t n = 0;
    if (there(b, "bones")) {
        Val v = got(b, "bones");
        if (is_text(v)) ADD(o.bones, said(v));
        else if (star_a_list(s, v, call_what(b, "bones"), &p, &n)) for (size_t i = 0; i < n && !BAD; i++) { if (!is_text(p[i])) star_fail(s, "%s is bones' names", call_what(b, "bones")); ADD(o.bones, said(p[i])); }
    }
    double much = real(b, "much", 1.);
    if (!BAD && !among(much, from, to)) star_fail(s, "%s is %g to %g, not %g", call_what(b, "much"), from, to, much);
    o.much = o.how == POLISH_HOW_BLEND && !has(b, "much") ? 0.5 : much;
    if (there(b, "start")) o.start = most(real(b, "start", 0.), 0.);
    if (there(b, "end")) o.end = maybe(b, "end");
    if (there(b, "fade")) o.fade = within(real(b, "fade", 0.15), 0., 60.);
    return polished(s, self, o);
}
DO(overlap, "overlap", 0, "much", "bones", "start", "end", "fade") return told(&b, self, polish(POLISH_HOW_OVERLAP), 0.05, 5.); }
DO(arcs, "arcs", 0, "much", "bones", "start", "end", "fade") return told(&b, self, polish(POLISH_HOW_ARCS), 0.05, 8.); }
DO(exaggerate, "exaggerate", 1, "much", "bones", "start", "end", "fade") return told(&b, self, polish(POLISH_HOW_EXAGGERATE), 0., 3.); }
DO(alive, "alive", 0, "much", "seed", "start", "end", "fade") RPolish o = polish(POLISH_HOW_ALIVE); o.seed = count(&b, "seed", 1, 0); return told(&b, self, o, 0., 5.); }
DO(beat, "beat", 0, "at", "stop")
    RPolish o = polish(POLISH_HOW_BEAT); o.at = maybe(&b, "at"); o.seconds = real(&b, "stop", 0.07);
    if (!BAD && !among(o.seconds, 0.01, 2.)) star_fail(s, "beat() `stop` is 0.01 to 2 seconds: .05 a slap, .07 a sword, .12 a hammer");
    return polished(s, self, o);
}
DO(ease, "ease", 0, "how", "start", "end", "much") NAMES(HOW, "in", "out", "both") RPolish o = polish(POLISH_HOW_EASE); Text how = text(&b, "how", "both"); WORD(how, HOW, "ease() `how`"); ADD(o.names, how); return told(&b, self, o, 0., 1.); }
DO(jerk, "jerk", 0, "much", "every", "bones", "seed", "start", "end")
    RPolish o = polish(POLISH_HOW_JERK); o.seconds = real(&b, "every", 0.3); o.seed = count(&b, "seed", 1, 0);
    if (!BAD && !among(o.seconds, 0.08, 3.)) star_fail(s, "jerk() `every` is 0.08 to 3 seconds from one jerk to the next, not %g", o.seconds);
    return told(&b, self, o, 0., 3.);
}
DO(copy, "copy", 1, "clip", "at", "bones", "start", "end", "fade", "much") RPolish o = polish(POLISH_HOW_COPY); ADD(o.names, text(&b, "clip", "")); o.at = maybe(&b, "at"); return told(&b, self, o, 0., 1.); }
DO(blend, "blend", 2, "first", "second", "much") RPolish o = polish(POLISH_HOW_BLEND); ADD(o.names, text(&b, "first", "")); ADD(o.names, text(&b, "second", "")); return told(&b, self, o, 0., 1.); }
DO(then, "then", 1, "clip", "fade", "whole")
    RPolish o = polish(POLISH_HOW_THEN); ADD(o.names, text(&b, "clip", "")); o.fade = real(&b, "fade", 0.3); o.much = flag(&b, "whole", false) ? 1. : 0.;
    if (!BAD && !among(o.fade, 0., 10.)) star_fail(s, "then() `fade` is 0 to 10 seconds");
    return polished(s, self, o);
}
DO(cue, "cue", 2, "name", "at", "long", "bone")
    RPolish o = polish(POLISH_HOW_CUE); Text name = text(&b, "name", ""); double at = real(&b, "at", 0.); RRealOpt long_ = maybe(&b, "long");
    if (!BAD && (!name.n || name.n > 60)) star_fail(s, "cue() needs a short name, such as cue(\"swing\", .2)");
    if (!BAD && (at < 0. || (long_.is && long_.v <= 0.))) star_fail(s, "cue() is `at` a time of the clip, for `long` seconds or a moment");
    RTextOpt bone = maybe_text(&b, "bone");
    ADD(o.names, name); if (bone.is) ADD(o.bones, bone.v);
    o.start = at; o.end = (RRealOpt){long_.is, long_.is ? at + long_.v : 0.};
    return polished(s, self, o);
}

// ---- hands, for a while
static Val grabbed(Star *s, Val self, RGrab o) { return call_act(s, self, &(RAct){.is = ACT_GRAB, .grab = NEW(RGrab, o)}) ? self : WRONG_; }
DO(grip, "grip", 2, "hand", "what", "start", "end", "to", "carry", "at", "axis", "kind", "roll", "flip", "reach", "leave")
    RGrab o = {.much = 1.}; const Val *p, *q; size_t n = 0, k = 0;
    if (has(&b, "to") && !star_a_list(s, got(&b, "to"), "grip() `to`", &p, &n)) return WRONG_;
    for (size_t i = 0; i < n; i++) {
        RRealD3D3Opt x = {0};
        if (!star_a_list(s, p[i], "each of grip() `to`", &q, &k)) return WRONG_;
        if (k < 2 || k > 3) STOP("each of grip() `to` is (time, (x, y, z)), and (rx, ry, rz) when it is turned");
        x.a = num(s, q[0], "a time of grip() `to`"); if (BAD) return WRONG_;
        x.b = vec3(s, q[1], "a place of grip() `to`"); if (BAD) return WRONG_;
        if (k == 3) x.c = (RD3Opt){true, vec3(s, q[2], "a place of grip() `to`")};
        if (BAD) return WRONG_;
        ADD(o.to, x);
    }
    o.hand = hand_named(&b, "hand"); o.what = text(&b, "what", ""); o.at = maybe_three(&b, "at"); o.axis = maybe_three(&b, "axis"); o.kind = kind_of(&b); o.roll = real(&b, "roll", 0.); o.flip = flag(&b, "flip", false);
    o.start = most(real(&b, "start", 0.), 0.); o.end = maybe(&b, "end");
    if (has(&b, "reach")) o.reach = (RRealOpt){true, call_over_none(s, real(&b, "reach", 0.5), "grip() `reach`")};
    if (has(&b, "leave")) o.leave = (RRealOpt){true, call_over_none(s, real(&b, "leave", 0.5), "grip() `leave`")};
    o.carry = flag(&b, "carry", false);
    if (!BAD && no_way(o.axis)) star_fail(s, "grip() `axis` is a way, such as (0, 0, 1)");
    return grabbed(s, self, o);
}
DO(hand, "hand", 2, "hand", "pose", "start", "end", "fade", "much", "both")
    Text hand = hand_named(&b, "hand"), pose = text(&b, "pose", ""); RGrab o = {.what = T(""), .pose = {true, pose}};
    if (BAD || !WORD(pose, fingers_READY, "hand() `pose`")) return WRONG_;
    RTexts all = hands(&b, hand);
    o.start = most(real(&b, "start", 0.), 0.); o.end = maybe(&b, "end");
    if (has(&b, "fade")) o.reach = (RRealOpt){true, call_over_none(s, real(&b, "fade", 0.18), "hand() `fade`")};
    o.much = within(real(&b, "much", 1.), 0., 1.);
    for (size_t i = 0; i < all.n; i++) { o.hand = AT(all, i); if (wrong(grabbed(s, self, o))) return WRONG_; }
    return self;
}

// ---- its face
/// What they all take, besides what `o` has already.
static Val faced(Bound *b, Val self, RFaceAct o, double fade) {
    Star *s = b->s;
    o.much = real(b, "much", 1.);
    if (!BAD && !among(o.much, 0., 5.)) star_fail(s, "%s is 0 to 5, not %g", call_what(b, "much"), o.much);
    o.start = most(real(b, "start", 0.), 0.); o.end = maybe(b, "end");
    if (!BAD && o.end.is && o.end.v <= o.start) star_fail(s, "%s is after its `start`", call_what(b, "end"));
    o.fade = there(b, "fade") ? within(real(b, "fade", fade), 0., 60.) : fade; o.seed = there(b, "seed") ? count(b, "seed", 1, 0) : 1;
    return call_act(s, self, &(RAct){.is = ACT_FACE2, .face2 = NEW(RFaceAct, o)}) ? self : WRONG_;
}
DO(express, "express", 1, "feeling", "start", "end", "much", "fade", "seed")
    NAMES(FEELINGS, "joy", "smile", "smirk", "sad", "anger", "fear", "surprise", "disgust", "pain", "effort", "doubt", "tired",
        "laugh", "tender", "proud", "hope", "shy", "guilt", "grief", "worry", "terror", "rage", "contempt", "bored", "confused", "curious", "determined", "awe", "suspicion", "calm")
    Text name = text(&b, "feeling", "");
    if (BAD || !WORD(name, FEELINGS, "express() `feeling`")) return WRONG_;
    return faced(&b, self, (RFaceAct){.how = FACE_HOW_EXPRESS, .text = name}, 0.25);
}
/// Whether there is a mouth for a sound, as the ARPAbet has it or as rig/face.rs has its own.
static bool sound(Star *s, Text t) {
    static const char *const ALL[] = {"rest", "aa", "eh", "ih", "oh", "oo", "er", "mbp", "fv", "l", "tdn", "sz", "sh", "kg", "", "sil", "sp", "pau", "_", "ao", "ah", "a", "ay", "aw", "hh", "h", "ae", "ey", "e", "iy", "y", "i", "ow", "oy", "o",
        "uw", "uh", "w", "u", "r", "m", "b", "p", "f", "v", "t", "d", "n", "th", "dh", "dx", "s", "z", "ch", "jh", "zh", "k", "g", "ng", "x", "q", "c"};
    t = forged_bare(t);
    while (t.n && t.p[t.n - 1] >= '0' && t.p[t.n - 1] <= '9') t.n--;
    t = star_lower(s, t);
    for (size_t i = 0; i < COUNT(ALL); i++) if (recipe_is(t, ALL[i])) return true;
    return false;
}
DO(say, "say", 0, "text", "start", "end", "much", "sounds")
    RFaceAct o = {.how = FACE_HOW_SAY, .text = text(&b, "text", "")}; const Val *p, *q; size_t n = 0, k = 0;
    if (BAD || (has(&b, "sounds") && !star_a_list(s, got(&b, "sounds"), "say() `sounds`", &p, &n))) return WRONG_;
    for (size_t i = 0; i < n; i++) {
        if (!star_a_list(s, p[i], "each of say() `sounds`", &q, &k)) return WRONG_;
        if (k < 2 || !is_text(q[1])) STOP("each of say() `sounds` is (time, \"AA\")");
        if (!sound(s, said(q[1]))) STOP("say() has no mouth for the sound %q: use the ARPAbet, such as \"AA\", \"M\", \"SH\"", said(q[1]));
        double t = num(s, q[0], "a time of say() `sounds`");
        if (BAD) return WRONG_;
        ADD(o.sounds, (RRealText){t, said(q[1])});
        // In the order of their times, and those of one time as they were said. There is no NaN and -0 is before 0.
        for (size_t j = o.sounds.n - 1; j && (t < o.sounds.p[j - 1].a || (t == o.sounds.p[j - 1].a && signbit(t) && !signbit(o.sounds.p[j - 1].a))); j--) { RRealText x = o.sounds.p[j]; o.sounds.p[j] = o.sounds.p[j - 1]; o.sounds.p[j - 1] = x; }
    }
    if (!forged_bare(o.text).n && !n) STOP("say() needs a text, such as say(\"Hold the gate!\"), or `sounds`");
    if (o.text.n > 5000) STOP("say() takes up to 5000 letters a call");
    return faced(&b, self, o, 0.1);
}
DO(blink, "blink", 0, "start", "end", "much", "seed") return faced(&b, self, (RFaceAct){.how = FACE_HOW_BLINK, .text = T("")}, 0.1); }
DO(eyes, "eyes", 0, "at", "start", "end", "much", "fade", "seed") RFaceAct o = {.how = FACE_HOW_EYES, .text = T("")}; o.at = spot_may(&b, "at", "eyes() `at`"); return faced(&b, self, o, 0.1); }
DO(hears, "hears", 0, "text", "start", "end", "at", "much", "seed")
    RFaceAct o = {.how = FACE_HOW_HEAR, .text = text(&b, "text", "")};
    o.at = spot_may(&b, "at", "hears() `at`");
    if (o.text.n > 5000) STOP("hears() takes up to 5000 letters a call");
    return faced(&b, self, o, 0.1);
}
DO(capture, "capture", 1, "path", "start", "end", "much", "head", "fps", "fade")
    RFaceAct o = {.how = FACE_HOW_TAKE, .text = text(&b, "path", "")};
    if (BAD || !call_reads_table(s, o.text)) return WRONG_;
    o.fps = maybe(&b, "fps"); o.head = maybe(&b, "head");
    if (!BAD && o.fps.is && !among(o.fps.v, 1., 240.)) star_fail(s, "capture() `fps` is 1 to 240 pictures a second, not %g", o.fps.v);
    if (!BAD && o.head.is && !among(o.head.v, -2., 2.)) star_fail(s, "capture() `head` is how much of what the head did, 0 for none and below zero the other way round, -2 to 2, not %g", o.head.v);
    return faced(&b, self, o, 0.15);
}

// ---- a whole set of clips for a character that is moved by a player (rig/set.rs); `f.moves()` (moves.c) makes its walks of these too
Text call_set_name(CallMoves *w, const char *n) { Star *s = w->s; return SAY("%.*s%s", TX(w->name), n); }
void call_set_clip(CallMoves *w, Text name, bool looped, const RAct *acts, size_t n) {
    Star *s = w->s; RClipRecipe o = {.name = name, .fps = 30., .looped = looped, .span = w->span};
    for (size_t i = 0; i < n; i++) ADD(o.acts, (RActNoSpan){acts[i], {w->span}});
    ADD(w->clips, o);
}
RAct call_set_play(CallMoves *w, RPlayWhat what, RRealOpt seconds, const char *kind) { Star *s = w->s; RPlay o = played(what); o.kind = recipe_words(kind); o.seconds = seconds; o.stance = w->how.stance; o.style = w->how.style; o.seed = w->seed; return (RAct){.is = ACT_PLAY, .play = NEW(RPlay, o)}; }
RWalk call_set_walk(CallMoves *w, double speed, double way) { return (RWalk){.speed = speed, .cycles = 1, .narrow = 0.75, .way = way, .style = w->how.style, .stance = w->how.stance}; }
void call_set_sample(CallMoves *w, Text clip, double speed, double way) { Star *s = w->s; ADD(w->at, (RBlendSample){clip, speed, way}); }
/// People go slower sideways, and slower still back.
double call_set_pace(double way, bool run) { double a = fabs(way); return run ? (a < 60. ? 0.92 : a < 100. ? 0.8 : 0.68) : a < 60. ? 1. : a < 100. ? 0.9 : 0.85; }
const CallWay call_set_WAYS[8] = {{"F", 0.}, {"FL", 45.}, {"L", 90.}, {"BL", 135.}, {"B", 180.}, {"BR", -135.}, {"R", -90.}, {"FR", -45.}}, call_set_TURNS[4] = {{"Turn_L90", 90.}, {"Turn_R90", -90.}, {"Turn_L180", 180.}, {"Turn_R180", -180.}};
#define WALK(w) ((RAct){.is = ACT_WALK, .walk = NEW(RWalk, w)})
#define ROOT(turned) ((RAct){.is = ACT_ROOT_MOTION, .root_motion = {turned}})
static void set_made(CallMoves *w) {
    static const struct { const char *n, *part; bool looped; } JUMPS[] = {{"Jump_Start", "start", false}, {"Jump_Loop", "loop", true}, {"Jump_Land", "land", false}};
    Star *s = w->s; Text idle = call_set_name(w, "Idle"); RAct acts[2] = {call_set_play(w, PLAY_WHAT_IDLE, (RRealOpt){true, 6.}, "")};
    call_set_clip(w, idle, true, acts, 1); call_set_sample(w, idle, 0., 0.);
    for (int run = 0; run < 1 + w->run.is; run++) {
        const char *gait = run ? "Run" : "Walk"; double speed = run ? w->run.v : w->walk;
        for (size_t i = 0; i < (w->ways == 1 ? 1 : 8); i += w->ways == 4 ? 2 : 1) {
            double way = call_set_WAYS[i].by, fast = speed * (i ? call_set_pace(way, run) : 1.), told_ = round(fast * 100.) / 100.; Text clip = call_set_name(w, i ? call_say(s, "%s_%s", gait, call_set_WAYS[i].n) : gait); RWalk go = call_set_walk(w, fast, way);
            go.travel = w->root; acts[0] = WALK(go); acts[1] = ROOT(false);
            call_set_clip(w, clip, true, acts, 1 + w->root); call_set_sample(w, clip, told_, way == 180. ? 180. : 0. - way);
            // Straight back is at both ends of the way round.
            if (way == 180.) call_set_sample(w, clip, told_, -180.);
        }
        for (int stop = 0; w->starts && stop < 2; stop++) {
            RWalk go = call_set_walk(w, speed, 0.); go.cycles = run ? 2 : 1; go.travel = true;
            *(stop ? &go.stop : &go.start) = (RTextOpt){true, idle};
            acts[0] = WALK(go); acts[1] = ROOT(false);
            call_set_clip(w, call_set_name(w, call_say(s, "%s_%s", gait, stop ? "Stop" : "Start")), false, acts, 2);
        }
    }
    for (size_t i = 0; w->turns && i < COUNT(call_set_TURNS); i++) { acts[0] = (RAct){.is = ACT_TURN, .turn = {call_set_TURNS[i].by, idle}}; acts[1] = ROOT(true); call_set_clip(w, call_set_name(w, call_set_TURNS[i].n), false, acts, 2); }
    for (size_t i = 0; w->jump && i < COUNT(JUMPS); i++) { acts[0] = call_set_play(w, PLAY_WHAT_JUMP, (RRealOpt){0}, JUMPS[i].part); call_set_clip(w, call_set_name(w, JUMPS[i].n), JUMPS[i].looped, acts, 1); }
}
/// All of it on the figure; false: a mistake is told.
bool call_set_given(CallMoves *w, RFigureRecipe *f) {
    Star *s = w->s;
    for (size_t i = 0; i < w->clips.n; i++) for (size_t k = 0; k < f->clips.n; k++) if (recipe_alike(AT(w->clips, i).name, f->clips.p[k].name)) { star_fail(s, "%t already has a clip named %t: give the set a name=\"Sword_\"", f->name, AT(w->clips, i).name); return false; }
    for (size_t i = 0; i < w->clips.n; i++) ADD(f->clips, AT(w->clips, i));
    return true;
}
Val call_locomotion(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "locomotion", 0, "walk", "run", "ways", "starts", "turns", "jump", "stance", "style", "name", "root", "seed");
    RFigureRecipe *f = call_figure(s, self); CallMoves w = {.s = s, .span = here(s)}; Val run = star_get(s, a[1], star_text(s, T("run")));
    w.how = call_manner(&b); w.name = text(&b, "name", ""); w.walk = call_over_none(s, real(&b, "walk", 1.4), "locomotion() `walk`");
    if (!given(run) || run.kind != V_NONE) w.run = (RRealOpt){true, call_over_none(s, real(&b, "run", 4.), "locomotion() `run`")};
    w.ways = count(&b, "ways", 8, 1); w.starts = flag(&b, "starts", true); w.turns = flag(&b, "turns", true); w.jump = flag(&b, "jump", true); w.root = flag(&b, "root", false); w.seed = count(&b, "seed", 1, 0);
    if (!f || BAD) return WRONG_;
    if (w.ways != 1 && w.ways != 4 && w.ways != 8) STOP("locomotion() `ways` is 8, 4 or 1");
    if (w.run.is && w.run.v <= w.walk) STOP("locomotion() `run` is faster than its `walk`; run=None leaves it out");
    set_made(&w);
    if (!call_set_given(&w, f)) return WRONG_;
    ADD(f->blend, (RTextBlendSamples){w.name, w.at});
    return self;
}

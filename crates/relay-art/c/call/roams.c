// src/star_roam.rs in C: a body that gets about where the floor is not flat, or not there: `stairs()`, `climb()`, `swim()` and `fly()` on a clip.
#include "call/figure.h"
#include "call/fish.h"

#define DO(name, called, required, ...) Val call_act_##name(CALL_ARGS) { UNUSED_; OPTIONS(b, called, required, __VA_ARGS__);
static bool there(Bound *b, const char *n) { return star_has(b, n) && has(b, n); }
/// Whether a move goes round and round by itself: it is told as a loop, and there is no other way to make it.
static bool rounds(const RRoam *r) {
    switch (r->how) {
        case ROAM_HOW_SHIMMY: case ROAM_HOW_ROPE: case ROAM_HOW_CLIFF: return true;
        case ROAM_HOW_SWIM: return !recipe_is(r->part, "dive");
        case ROAM_HOW_FLY: return !recipe_is(r->part, "take_off") && !recipe_is(r->part, "land");
        default: return false;
    }
}
static Val roamed(Star *s, Val self, RRoam o) {
    const CallClip *c = held(self, &call_CLIP);
    if (c && rounds(&o)) { RClipRecipe *r = &AT(AT(store(s)->recipe.figures, c->figure).clips, c->index); if (!r->acts.n) r->looped = true; }
    return call_act(s, self, &(RAct){.is = ACT_ROAM, .roam = NEW(RRoam, o)}) ? self : WRONG_;
}
static RRealOpt over(Bound *b, const char *n, double most_) {
    Star *s = b->s;
    if (!there(b, n)) return (RRealOpt){0};
    double v = real(b, n, 0.);
    if (!BAD && !(v > 0. && v <= most_)) star_fail(s, "%s is above zero and up to %g, not %g", call_what(b, n), most_, v);
    return (RRealOpt){true, v};
}
/// What these all take, of what the call names.
static RRoam told(Bound *b, RRoamHow how) {
    Star *s = b->s; RRoam r = {.how = how, .start = T(""), .stop = T(""), .part = T(""), .way = T(""), .by = 1, .power = 1.};
    NAMES(REALS, "speed", "seconds", "high", "deep", "wide", "rise", "tread", "rung", "bank", "power")
    for (int k = 0; k < 2; k++) {
        const char *n = k ? "stop" : "start";
        if (!there(b, n)) continue;
        if (!is_text(got(b, n))) star_fail(s, "%s is the name of the clip it %s as, \"Idle\"", call_what(b, n), k ? "ends" : "begins");
        *(k ? &r.stop : &r.start) = text(b, n, "");
    }
    for (size_t i = 0; i < COUNT(REALS); i++) if (there(b, REALS[i])) { double v = real(b, REALS[i], 0.); if (!BAD && !isfinite(v)) star_fail(s, "%s is a plain number like 1.5, not inf or nan", call_what(b, REALS[i])); }
    r.seconds = over(b, "seconds", 600.); r.speed = over(b, "speed", 60.);
    if (there(b, "travel")) r.travel = flag(b, "travel", false);
    if (there(b, "power")) r.power = within(real(b, "power", 1.), 0.2, 2.);
    return r;
}
static RSizeOpt hand(Bound *b, const char *n) {
    Star *s = b->s;
    if (!has(b, n)) return (RSizeOpt){0};
    Text t = text(b, n, "");
    if (recipe_is(t, "l") || recipe_is(t, "left")) return (RSizeOpt){true, 0};
    if (recipe_is(t, "r") || recipe_is(t, "right")) return (RSizeOpt){true, 1};
    int k = fingers_side(call_ended(s, t));
    if (k < 0 && !BAD) star_fail(s, "%s is \"l\" or \"r\", not %q", call_what(b, n), t);
    return (RSizeOpt){true, k == 1};
}
static bool in(const char *n, const char *const *own) { for (; *own; own++) if (!strcmp(n, *own)) return true; return false; }
/// Says which of a call's words this kind of it does not have.
static bool only(Bound *b, const char *call, Text what, const char *const *all, const char *const *own) {
    Star *s = b->s; const char *list = "";
    if (BAD) return false;
    for (; *all; all++) if (has(b, *all) && !in(*all, own)) {
        for (size_t i = 0; own[i]; i++) list = call_say(s, "%s%s`%s`", list, i ? ", " : "", own[i]);
        star_fail(s, "%s(%q) has no `%s`; it takes %s", call, what, *all, list);
        return false;
    }
    return true;
}
DO(stairs, "stairs", 0, "steps", "rise", "tread", "down", "by", "rail", "wide", "speed", "start", "stop", "travel")
    RRoam r = told(&b, ROAM_HOW_STAIRS); r.count = count(&b, "steps", 6, 1); if (r.count > 200) r.count = 200;
    // As its legs ask, where that is not said.
    r.by = has(&b, "by") ? count(&b, "by", 1, 1) : 0; if (r.by > 12) r.by = 12;
    r.high = maybe(&b, "rise"); r.deep = maybe(&b, "tread"); r.wide = maybe(&b, "wide");
    if (!BAD && ((r.high.is && r.high.v <= 0.) || (r.deep.is && r.deep.v <= 0.) || (r.wide.is && r.wide.v <= 0.))) star_fail(s, "stairs() `rise`, `tread` and `wide` are metres above zero; down=True goes down");
    if (flag(&b, "down", false)) r.way = T("down");
    r.hand = hand(&b, "rail");
    return roamed(s, self, r);
}
static RRealOpt metres(Bound *b, const char *n) { Star *s = b->s; RRealOpt v = maybe(b, n); if (!BAD && v.is && v.v <= 0.02) star_fail(s, "climb() `%s` is metres above zero", n); return v; }
DO(climb, "climb", 1, "what", "way", "high", "deep", "rungs", "rung", "speed", "seconds", "wide", "start", "stop", "travel", "seed")
    NAMES(ALL, "ladder", "mantle", "hang", "pull_up", "shimmy", "drop", "vault", "rope", "cliff")
    NAMES(ITS, "way", "high", "deep", "rungs", "rung", "speed", "seconds", "wide", "seed", NULL)
    static const struct { RRoamHow how; const char *own[5]; } KINDS[] = {{ROAM_HOW_LADDER, {"way", "rungs", "rung", "speed"}}, {ROAM_HOW_MANTLE, {"high", "wide"}}, {ROAM_HOW_HANG, {"high", "seconds", "wide"}}, {ROAM_HOW_PULL_UP, {"high", "wide"}},
        {ROAM_HOW_SHIMMY, {"way", "high", "speed", "wide"}}, {ROAM_HOW_DROP, {"high", "wide"}}, {ROAM_HOW_VAULT, {"high", "deep", "speed", "wide"}}, {ROAM_HOW_ROPE, {"way", "speed"}}, {ROAM_HOW_CLIFF, {"way", "speed", "seed"}}};
    Text what = text(&b, "what", ""); size_t i = 0;
    if (BAD || !WORD(what, ALL, "climb()")) return WRONG_;
    while (!recipe_is(what, ALL[i])) i++;
    RRoamHow how = KINDS[i].how; const char *const *own = KINDS[i].own;
    if (!only(&b, "climb", what, ITS, own)) return WRONG_;
    RRoam r = told(&b, how); r.wide = metres(&b, "wide"); r.deep = metres(&b, "deep");
    if (how == ROAM_HOW_LADDER) { r.count = count(&b, "rungs", 10, 1); if (r.count > 400) r.count = 400; r.high = metres(&b, "rung"); } else r.high = metres(&b, "high");
    if (how == ROAM_HOW_CLIFF) { r.count = count(&b, "seed", 0, 0); if (r.count > 9999) r.count = 9999; }
    if (in("way", own)) {
        NAMES(UP, "up", "down") NAMES(LEFT, "left", "right") const char *const *ways = how == ROAM_HOW_SHIMMY ? LEFT : UP;
        r.way = text(&b, "way", ways[0]);
        if (!BAD) { Text t = show(s, recipe_way_Text(), &what); call_word(s, r.way, ways, 2, call_say(s, "climb(%.*s) `way`", TX(t))); }
    }
    return roamed(s, self, r);
}
/// What lives in the sea has words of its own for it.
static Val swims(CALL_ARGS) {
    UNUSED_; BOUND(b); const CallClip *c = held(self, &call_CLIP);
    if (!c || !star_bind(s, &b, "swim", call_FISH_ACT, COUNT(call_FISH_ACT), 1, a[0], a[1])) return WRONG_;
    return call_fish_act(&AT(store(s)->recipe.figures, c->figure), c->index, &b, self) ? self : WRONG_;
}
Val call_act_swim(CALL_ARGS) {
    const CallClip *c = held(self, &call_CLIP);
    if (c && call_is_fish(&AT(store(s)->recipe.figures, c->figure))) return swims(s, self, a, of);
    UNUSED_; OPTIONS(b, "swim", 1, "how", "speed", "seconds", "high", "start", "stop", "travel");
    NAMES(ALL, "tread", "crawl", "breast", "under", "dive") NAMES(ITS, "speed", "seconds", "high", "start", "stop", "travel", NULL) NAMES(TREAD, "seconds", NULL) NAMES(DIVE, "high", "start", NULL) NAMES(GO, "speed", "travel", NULL)
    Text how = text(&b, "how", "");
    if (BAD || !WORD(how, ALL, "swim()") || !only(&b, "swim", how, ITS, recipe_is(how, "tread") ? TREAD : recipe_is(how, "dive") ? DIVE : GO)) return WRONG_;
    RRoam r = told(&b, ROAM_HOW_SWIM); r.high = maybe(&b, "high"); if (r.high.is) r.high.v = most(r.high.v, 0.);
    r.part = how;
    return roamed(s, self, r);
}
DO(fly, "fly", 1, "how", "speed", "bank", "arms", "seconds", "high", "power", "start", "stop", "travel")
    NAMES(ALL, "hover", "forward", "glide", "flap", "fall", "skydive", "parachute", "take_off", "land") NAMES(ITS, "speed", "bank", "arms", "seconds", "high", "power", "start", "stop", "travel", NULL) NAMES(ARMS, "back", "ahead")
    static const char *const OWN[][6] = {{"seconds"}, {"speed", "bank", "arms", "seconds", "travel"}, {"speed", "bank", "seconds", "travel"}, {"speed", "bank", "seconds", "travel"}, {"seconds", "power"}, {"bank", "seconds"}, {"bank", "seconds"}, {"high", "start"}, {"high", "stop"}};
    Text how = text(&b, "how", ""); size_t i = 0;
    if (BAD || !WORD(how, ALL, "fly()")) return WRONG_;
    while (!recipe_is(how, ALL[i])) i++;
    if (!only(&b, "fly", how, ITS, OWN[i])) return WRONG_;
    RRoam r = told(&b, ROAM_HOW_FLY); r.high = maybe(&b, "high");
    if (!BAD && r.high.is && r.high.v <= 0.) star_fail(s, "fly(%q) `high` is metres above zero", how);
    r.bank = maybe(&b, "bank"); if (r.bank.v == 0.) r.bank = (RRealOpt){0};
    if (!BAD && r.bank.is && fabs(r.bank.v) > 75.) star_fail(s, "fly(%q) `bank` is -75 to 75 degrees, its left side down above zero", how);
    if (has(&b, "arms")) { r.way = text(&b, "arms", ""); if (!BAD) WORD(r.way, ARMS, "fly(\"forward\") `arms`"); }
    r.part = how;
    return roamed(s, self, r);
}

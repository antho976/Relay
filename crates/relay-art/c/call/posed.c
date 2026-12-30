// `c.pose()` told in words, of whole parts of a body and by where their ends shall be: read here, made by c/keys.
//   c.pose(.4, {"body": "move down .1, turn left 20", "tail": "curl up 90", "legs_l": "fold .8"}, at={"arm_r": (.3, -.4, 1)})
// Degrees that are all given bone by bone, as they always were, are keys and none of this (clip.c).
#include "call/figure.h"
#include "call/posed.h"

static const char SAYS[] = "turn up 30, lean ahead 15, curl down 90, twist 20 (degrees), move left .1 (metres), fold .7 (of its length), rest";
static bool is_space(char c) { return c == ' ' || c == '\t' || c == '\n'; }
static bool word_in(Text w, const char *const (*all)[2], size_t n, const char **out) { for (size_t i = 0; i < n; i++) if (recipe_is(w, all[i][0])) { *out = all[i][1]; return true; } return false; }
/// One of "turn up 30, move left .1": what, which way, how much, the last two in any order.
static bool one_said(Star *s, Text t, RPosedSays *out) {
    static const char *const HOW[][2] = {{"turn", "turn"}, {"swing", "turn"}, {"bend", "turn"}, {"raise", "turn"}, {"lean", "lean"}, {"tilt", "lean"}, {"curl", "curl"}, {"twist", "twist"}, {"roll", "twist"}, {"move", "move"}, {"shift", "move"}, {"fold", "fold"}, {"stretch", "fold"}, {"rest", "rest"}};
    static const char *const WAY[][2] = {{"ahead", "ahead"}, {"forward", "ahead"}, {"forwards", "ahead"}, {"front", "ahead"}, {"back", "back"}, {"backward", "back"}, {"backwards", "back"}, {"behind", "back"}, {"left", "left"}, {"right", "right"},
        {"up", "up"}, {"down", "down"}, {"in", "in"}, {"inward", "in"}, {"out", "out"}, {"outward", "out"}};
    const char *how = NULL, *way = NULL; double much = 0.; bool has = false, wrong = false; size_t words = 0;
    for (size_t i = 0; i < t.n;) {
        while (i < t.n && is_space(t.p[i])) i++;
        size_t from = i;
        while (i < t.n && !is_space(t.p[i])) i++;
        if (i == from) break;
        const Text w = {t.p + from, i - from}; double x;
        if (!words++) wrong |= !word_in(w, HOW, COUNT(HOW), &how);
        else if (!way && word_in(w, WAY, COUNT(WAY), &way)) ;
        else if (!has && call_real_in(w, &x) && x == x && fabs(x) <= 1e6) { much = x; has = true; }
        else wrong = true;
    }
    if (!words) return true;
    if (!wrong && !strcmp(how, "rest")) { if (way || has) wrong = true; else { ADD(*out, (RPosedSay){recipe_words("rest"), recipe_words(""), 0.}); return true; } }
    if (wrong || !has || (!way) != (!strcmp(how, "twist") || !strcmp(how, "fold"))) { star_fail(s, "pose() %q: a part is told such things as %s", t, SAYS); return false; }
    if (!strcmp(how, "fold") && !among(much, 0.05, 1.5)) { star_fail(s, "pose() %q: fold is how much of its length is left, .05 to 1.5: 1 as it is, .7 bent, 1.1 stretched", t); return false; }
    if (!strcmp(how, "move") ? !among(much, -1000., 1000.) : !among(much, -1440., 1440.)) { star_fail(s, "pose() %q: move is in metres, all else in degrees, up to four times round", t); return false; }
    ADD(*out, (RPosedSay){recipe_words(how), recipe_words(way ? way : ""), much});
    return true;
}
static RPosedSays all_said(Star *s, Text t) {
    RPosedSays o = {0}; Text rest;
    for (bool more = true; more && !BAD;) { rest = (Text){0}; more = call_split(&t, ',', &rest); if (!one_said(s, t, &o)) break; t = rest; }
    return o;
}
/// The same on its other side.
static Text other_part(Star *s, Text part) { return call_other(s, part); }
static RPosedPart mirrored(Star *s, const RPosedPart *p) {
    RPosedPart o = *p; D3 *r = &o.rot.v;
    o.part = other_part(s, p->part);
    if (o.rot.is) *r = d3(r->c[0], -r->c[1], -r->c[2]);
    o.says = (RPosedSays){0};
    for (size_t i = 0; i < p->says.n; i++) {
        RPosedSay q = AT(p->says, i);
        if (recipe_is(q.way, "left")) q.way = T("right"); else if (recipe_is(q.way, "right")) q.way = T("left");
        if (recipe_is(q.how, "twist")) q.much = -q.much;
        ADD(o.says, q);
    }
    if (o.to) { RSpot to = *o.to; if (to.is == SPOT_AT) to.at.c[0] = -to.at.c[0]; else to.on = call_other(s, to.on); o.to = NEW(RSpot, to); }
    return o;
}
bool call_posed_of(Bound *b, REase ease, RPosed *out) {
    Star *s = b->s;
    const Val bones = got(b, "bones"), ends = got(b, "at"); const Val *p; size_t n = 0;
    RPosedAt o = {.t = real(b, "t", 0.), .ease = ease};
    const bool both = flag(b, "both", false);
    *out = (RPosed){.add = flag(b, "add", false), .hold = flag(b, "hold", true), .arc = real(b, "arc", 1.)};
    if (!BAD && !among(out->arc, 0., 2.)) star_fail(s, "pose() `arc` is how far an end goes round its joint on its way: 0 straight, 1 round it, not %g", out->arc);
    for (int k = 0; k < 2 && !BAD; k++) {
        const Val d = k ? ends : bones;
        if (!given(d)) continue;
        const char *what = k ? "at" : "bones";
        if (d.kind != V_DICT) { star_fail(s, k ? "%s says of parts where their ends are: {\"arm_r\": (.3, -.4, 1)}" : "%s says of parts what they do: {\"tail\": \"curl up 60\"}, or of bones their degrees", call_what(b, what)); return false; }
        if (!star_items(s, d, &p, &n)) return false;
        for (size_t i = 0; i < n && !BAD; i++) {
            if (!is_text(p[i])) { star_fail(s, "%s has names for keys", call_what(b, what)); return false; }
            const Val v = star_get(s, d, p[i]); RPosedPart q = {.part = said(p[i])};
            if (k) { if (v.kind == V_NONE) q.free = true; else { const RSpot to = call_spot(s, v, "pose() `at`"); q.to = NEW(RSpot, to); } }
            else if (is_text(v)) q.says = all_said(s, said(v));
            else q.rot = (RD3Opt){true, vec3(s, v, "pose() rot")};
            if (BAD) return false;
            // What a part does and where its end is are said of one part.
            size_t same = 0;
            while (k && same < o.parts.n && !recipe_alike(AT(o.parts, same).part, q.part)) same++;
            if (k && same < o.parts.n) { AT(o.parts, same).to = q.to; AT(o.parts, same).free = q.free; }
            else ADD(o.parts, q);
        }
    }
    if (BAD) return false;
    if (both) for (size_t i = 0, had = o.parts.n; i < had; i++) {
        const RPosedPart q = AT(o.parts, i), m = mirrored(s, &q);
        if (recipe_alike(q.part, m.part)) { star_fail(s, "both=True needs parts that say their side, such as leg_1_l, not %t", q.part); return false; }
        ADD(o.parts, m);
    }
    ADD(out->at, o);
    return !BAD;
}
/// Whether a pose is one of parts: words in it, or an end's place.
bool call_posed_is(Bound *b) {
    const Val bones = got(b, "bones"); const Val *p; size_t n = 0;
    if (has(b, "at")) return true;
    if (!given(bones) || bones.kind != V_DICT || !star_items(b->s, bones, &p, &n)) return false;
    for (size_t i = 0; i < n; i++) if (is_text(star_get(b->s, bones, p[i]))) return true;
    return false;
}

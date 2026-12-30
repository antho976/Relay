// What an option's own name says of what may stand there, whatever call it is of: a radius is not below zero, a turn is in degrees, a name is no empty
// text. A call that says more of its own option says it itself; this is for the many that took such a thing without a word and made something of it.
#include <stdio.h>
#include <stdlib.h>
#include "call/in.h"

/// Never below zero; `but`: the calls in which it is.
static const struct { const char *name, *but; } NEVER[] = {
    {"start", "bend twist taper"}, {"end", "bend twist taper"}, {"fade", ""}, {"hold", ""}, {"seconds", ""}, {"until", ""}, {"leave", ""}, {"stiff", ""}, {"damp", ""}, {"strong", ""}, {"heavy", ""}, {"power", ""},
    {"most", ""}, {"snaps", ""}, {"narrow", ""}, {"swing", ""}, {"weight", ""}, {"r", ""}, {"r2", ""}, {"wide", ""}, {"thick", ""}, {"w", ""}, {"d", ""}, {"t", ""}, {"k", ""}, {"bev", ""}, {"gap", ""}, {"high", ""},
    {"hole", ""}, {"rim", ""}, {"ring", ""}, {"raised", ""}, {"round", ""}, {"rough", ""}, {"rubble", ""}, {"pucker", ""}, {"back", ""}, {"thread", ""}, {"spread", ""}, {"error", ""}, {"uvscale", ""}, {"wear_all", ""},
    {"ao", ""}, {"sharp", ""}, {"soft", ""}, {"far", "jump"}, {"bob", ""}, {"sway", ""}, {"mass", ""}, {"every", ""}, {"stiffness", ""},
};
/// In metres, and never above that; `of`: the calls it is so in, empty for all. No limit of what may be made, only of what anybody means: what is said in
/// centimetres or millimetres is far above it.
static const struct { const char *name, *of; double most; } METRES[] = {
    {"bev", "", 5.}, {"pitch", "", 5.}, {"r", "bolt nut", 0.4}, {"r", "rivet", 0.2}, {"r", "thread", 2.}, {"r", "rope braid", 0.8}, {"wire", "", 0.5}, {"width", "chain", 5.},
    {"deep", "engrave inlay stamp picture stitch seam grooves", 1.}, {"rise", "engrave inlay", 1.}, {"high", "engrave", 10.}, {"wide", "engrave inlay stitch seam", 5.}, {"gap", "engrave stitch seam marks", 5.}, {"long", "stitch seam", 5.},
    {"thick", "stitch seam", 1.}, {"reach", "grip", 5.}, {"reach", "blast", 100.}, {"wide", "noise", 20.}, {"far", "serpent", 100.}, {"high", "serpent", 50.}, {"length", "serpent skeleton", 100.}, {"width", "skeleton ivy", 60.}, {"long", "rope", 200.},
    {"every", "sculpt", 50.}, {"fine", "sculpt offset round weather", 5.}, {"deep", "limb", 50.}, {"high", "greeble", 50.}, {"cell", "", 50.}, {"wide", "pile drop scatter", 200.}, {"deep", "pictures", 60.}, {"size", "rough", 50.},
};
static const char *const TURNED[] = {"turn", "tilt", "yaw", "bank", "angle", "lean", "a0", "a1", "bend", "twist", "roll", "way", "helix"};
/// `clip`, `style`, `start` and the like may be empty: that says none, or the usual.
static const char *const NAMED[] = {"mat", "name", "trim", "strap", "thread", "metal", "flesh", "ball", "fang", "inside", "on", "kind", "mark", "bone", "edge", "path", "body", "to", "at", "of", "like"};

static bool in_words(const char *all, const char *name) {
    const size_t n = strlen(name);
    for (const char *p = all; (p = strstr(p, name)); p += n) if ((p == all || p[-1] == ' ') && (!p[n] || p[n] == ' ')) return true;
    return false;
}
/// The degrees that these radians are, where they are some that people write: whole twelfths of pi as they come out of radians(), and what is left of them,
/// or of any five degrees, when they are written with three or four places. 0: none.
double call_radians(double v) {
    const double pi = 3.14159265358979323846264338327950288, x = fabs(v), fine = x / (pi / 36.), five = round(fine), r = five * pi / 36.;
    if (!(x > 0.08) || x > 13. || five < 1. || fabs(x * 10. - round(x * 10.)) < 1e-9) return 0.;
    const bool twelfth = fmod(five, 3.) == 0.;
    bool is = twelfth && fabs(fine - five) < 3e-9;
    for (int places = 2; places <= 6 && !is; places++) {
        const double ten = pow(10., places), whole = x * ten;
        if (fabs(whole - round(whole)) > 1e-6) continue;
        // Of two places only what nobody writes for degrees: 1.57, 3.14, 4.71, 6.28.
        if (places == 2 ? fmod(five, 18.) == 0. : places > 3 || twelfth) is = fabs(x - r) <= 0.5 / ten + 1e-9;
        break;
    }
    return is ? copysign(five * 5., v) : 0.;
}
double call_plain(double v) { char room[32]; snprintf(room, sizeof room, "%.12g", v); return strtod(room, NULL); }
void call_sane(Bound *b, const char *n, double v) {
    if (star_failed(b->s)) return;
    const char *dot = strrchr(b->fname, '.'), *call = dot ? dot + 1 : b->fname;
    if (v < 0.) for (size_t i = 0; i < COUNT(NEVER); i++) {
        if (strcmp(NEVER[i].name, n) || in_words(NEVER[i].but, call)) continue;
        star_fail(b->s, "%s is never below zero, and %g is", call_what(b, n), v);
        return;
    }
    for (size_t i = 0; i < COUNT(METRES); i++) if (v > METRES[i].most && !strcmp(METRES[i].name, n) && (!*METRES[i].of || in_words(METRES[i].of, call))) {
        star_fail(b->s, "%s is in metres, and %g is far too much for it, over %g: %g cm is %g, %g mm is %g", call_what(b, n), v, METRES[i].most, v, call_plain(v / 100.), v, call_plain(v / 1000.));
        return;
    }
    for (size_t i = 0; i < COUNT(TURNED); i++) if (!strcmp(TURNED[i], n)) { call_turned(b->s, v, call_what(b, n)); return; }
}
void call_no_text(Bound *b, const char *n) {
    if (star_failed(b->s)) return;
    for (size_t i = 0; i < COUNT(NAMED); i++) if (!strcmp(NAMED[i], n)) { star_fail(b->s, b->n && !strcmp(b->names[0], n) ? "%s is an empty text: say which" : "%s is an empty text: leave it out, or say which", call_what(b, n)); return; }
}

/// The same letters in another order, or one left out or said twice: `ywa`, `yaww`, `knd`. One letter for another is a word of its own: `row` is no `rot`.
static bool slipped(Text k, const char *name) {
    const size_t n = strlen(name); int had[256] = {0}, off = 0;
    if (k.n + 1 < n || k.n > n + 1) return false;
    for (size_t i = 0; i < k.n; i++) had[(uint8_t)k.p[i]]++;
    for (size_t i = 0; i < n; i++) had[(uint8_t)name[i]]--;
    for (int i = 0; i < 256; i++) { if (had[i] && (k.n > n || !k.n) && !strchr(name, i)) return false; off += abs(had[i]); }
    return off == (k.n == n ? 0 : 1);
}
bool call_no_prop(Star *s, const char *fname, const char *takes, Text key) {
    static const char *const SAME[][2] = {{"position", "at"}, {"pos", "at"}, {"location", "at"}, {"loc", "at"}, {"place", "at"}, {"where", "at"}, {"xyz", "at"}, {"translate", "at"}, {"translation", "at"}, {"offset", "at"}, {"rotation", "rot"}, {"rotate", "rot"}, {"orientation", "rot"}, {"euler", "rot"}, {"heading", "yaw"}, {"angle", "yaw"}, {"turn", "yaw"}, {"facing", "yaw"}, {"dir", "yaw"}, {"direction", "yaw"}};
    static const char *const OWN[] = {"yaw", "rot", "kind"};
    const char *is = NULL;
    for (size_t i = 0; i < COUNT(SAME) && !is; i++) if (recipe_is(key, SAME[i][0])) is = SAME[i][1];
    for (size_t i = 0; i < COUNT(OWN) && !is; i++) if (slipped(key, OWN[i])) is = OWN[i];
    if (is) star_fail(s, "%s has no option `%t`; it takes %s, and what else the game is to know of it; did you mean `%s`?", fname, key, takes, is);
    return is != NULL;
}

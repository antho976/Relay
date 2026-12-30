// What an option's own name says of what may stand there, whatever call it is of: a radius is not below zero, a turn is in degrees, a name is no empty
// text. A call that says more of its own option says it itself; this is for the many that took such a thing without a word and made something of it.
#include "call/in.h"

/// Never below zero; `but`: the calls in which it is.
static const struct { const char *name, *but; } NEVER[] = {
    {"start", "bend twist taper"}, {"end", "bend twist taper"}, {"fade", ""}, {"hold", ""}, {"seconds", ""}, {"until", ""}, {"leave", ""}, {"stiff", ""}, {"damp", ""}, {"strong", ""}, {"heavy", ""}, {"power", ""},
    {"most", ""}, {"snaps", ""}, {"narrow", ""}, {"swing", ""}, {"weight", ""}, {"r", ""}, {"r2", ""}, {"wide", ""}, {"thick", ""}, {"w", ""}, {"d", ""}, {"t", ""}, {"k", ""}, {"bev", ""}, {"gap", ""}, {"high", ""},
    {"hole", ""}, {"rim", ""}, {"ring", ""}, {"raised", ""}, {"round", ""}, {"rough", ""}, {"rubble", ""}, {"pucker", ""}, {"back", ""}, {"thread", ""}, {"spread", ""}, {"error", ""}, {"uvscale", ""}, {"wear_all", ""},
    {"ao", ""}, {"sharp", ""}, {"soft", ""}, {"far", "jump"}, {"mass", ""}, {"every", ""}, {"stiffness", ""},
};
static const char *const TURNED[] = {"turn", "tilt", "yaw", "bank", "angle", "lean", "a0", "a1", "bend", "twist", "roll", "way", "helix"};
static const char *const NAMED[] = {"mat", "name", "trim", "strap", "thread", "metal", "flesh", "ball", "fang", "inside", "on", "kind", "mark", "clip", "bone", "edge", "path", "body"};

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
void call_sane(Bound *b, const char *n, double v) {
    if (star_failed(b->s)) return;
    if (v < 0.) for (size_t i = 0; i < COUNT(NEVER); i++) {
        const char *dot = strrchr(b->fname, '.');
        if (strcmp(NEVER[i].name, n) || in_words(NEVER[i].but, dot ? dot + 1 : b->fname)) continue;
        star_fail(b->s, "%s is 0 or more, not %g", call_what(b, n), v);
        return;
    }
    for (size_t i = 0; i < COUNT(TURNED); i++) if (!strcmp(TURNED[i], n)) { call_turned(b->s, v, call_what(b, n)); return; }
}
void call_no_text(Bound *b, const char *n) {
    if (star_failed(b->s)) return;
    for (size_t i = 0; i < COUNT(NAMED); i++) if (!strcmp(NAMED[i], n)) { star_fail(b->s, "%s is an empty text: leave it out, or say which", call_what(b, n)); return; }
}

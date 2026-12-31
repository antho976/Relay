// What a recipe calls: `s.comb("fur", ..)` on a solid, `solid.comb(on, "fur", ..)` on a solid or a figure. It gives the hair alone, to be added
// with a material of its own, whose look it brings along unless somebody says another.
#include "call/in.h"
#include "call/clothes.h"
#include "call/hair.h"
#include "comb/made.h"

#define COMB_WORDS "kind", "length", "n", "density", "wide", "lock", "by", "side", "way", "lines", "reach", "part", "swirl", "lift", "fall", "stiff", "uneven", "wave", "curl", "turns", "frizz", "clump", "wet", "cover", \
    "cut", "within", "into", "plait", "thick", "tied", "how", "tris", "color", "root", "tip", "other", "mix", "seed", "skin"
static const char *const COLOR[COMB_SORTS] = {"#4a3222", "#6e4e30", "#d9cfb8", "#c8a96c", "#567f2c", "#5f7430", "#7d6a55"};

/// A number, or a field that says it by place.
static void by_place(Bound *b, const char *name, double lo, double hi, RRealOpt *number, RFieldMay *field) {
    Star *s = b->s;
    Val v = got(b, name);
    if (!given(v) || BAD) return;
    if (!numeric(v)) { *field = NEW(RField, call_on_skin(s, v, call_what(b, name))); return; }
    double x = num(s, v, call_what(b, name));
    if (!among(x, lo, hi)) star_fail(s, "%s is from %g to %g, not %g", call_what(b, name), lo, hi, x);
    *number = (RRealOpt){true, x};
}
static RRealOpt between(Bound *b, const char *name, double lo, double hi) {
    RRealOpt o = {0};
    if (!has(b, name) || star_failed(b->s)) return o;
    double x = real(b, name, lo);
    if (!among(x, lo, hi)) star_fail(b->s, "%s is from %g to %g, not %g", call_what(b, name), lo, hi, x);
    return (RRealOpt){true, x};
}
/// How deep a value is a list in lists, looked at by its first of each.
static int deep(Star *s, Val v) {
    int n = 0;
    const Val *in;
    for (size_t many; n < 4 && !BAD && (v.kind == V_LIST || v.kind == V_TUPLE) && star_items(s, v, &in, &many) && many; n++) v = in[0];
    return n;
}
/// One line, or a list of them.
static RD3sList lines_of(Bound *b, const char *name) {
    Star *s = b->s;
    RD3sList o = {0};
    Val v = got(b, name);
    if (!given(v) || BAD) return o;
    const char *what = call_what(b, name);
    if (deep(s, v) < 3) { D3s one = call_line(s, v, what); ADD(o, one); return o; }
    const Val *p;
    size_t n = 0;
    if (!star_a_list(s, v, what, &p, &n)) return o;
    if (n > 200) star_fail(s, "%s has %i lines to comb by; 200 are the most. Fix: hairs themselves, to a million: m.strands(\"hair\", lines=(k, points, 3)) on your own mesh", what, (int64_t)n);
    for (size_t i = 0; i < n && !BAD; i++) { D3s one = call_line(s, p[i], what); ADD(o, one); }
    return o;
}
/// `((x, y, z), degrees, reach)`, or a list of such.
static RCombSwirls swirls_of(Bound *b) {
    Star *s = b->s;
    RCombSwirls o = {0};
    Val v = got(b, "swirl");
    if (!given(v) || BAD) return o;
    const char *what = call_what(b, "swirl");
    const Val *p, *q;
    size_t n = 1, k = 0;
    // One of them has a number behind its place; a list has another of its like.
    const int in = deep(s, v);
    if (in > 1 && !star_a_list(s, v, what, &p, &n)) return o;
    if (in < 2 || (in == 2 && n > 1 && numeric(p[1]))) { p = &v; n = 1; }
    for (size_t i = 0; i < n && !BAD; i++) {
        // A place alone goes round a quarter.
        RCombSwirl one = {.turn = 90.};
        if (deep(s, p[i]) == 1) one.at = vec3(s, p[i], what);
        else {
            if (!star_a_list(s, p[i], what, &q, &k)) return o;
            if (!k || k > 3) { star_fail(s, "%s is ((x, y, z), degrees, reach), or a list of such", what); return o; }
            one.at = vec3(s, q[0], what);
            if (k > 1) one.turn = num(s, q[1], what);
            if (k > 2) one.reach = (RRealOpt){true, num(s, q[2], what)};
            if (!BAD && one.reach.is && !(one.reach.v > 0.)) star_fail(s, "%s: how far it reaches should be above zero", what);
        }
        ADD(o, one);
    }
    return o;
}
static Val combed(Bound *b, RShape on) {
    Star *s = b->s;
    RCombed o = {.on = on, .kind = call_one_of(b, "kind", "fur", comb_sorts, COMB_SORTS)};
    size_t sort = 0;
    while (sort + 1 < COMB_SORTS && !recipe_is(o.kind, comb_sorts[sort])) sort++;
    RRealOpt mix = {0};
    by_place(b, "length", 1e-5, 200., &o.length, &o.length_by);
    if (has(b, "n")) {
        double n = num(s, got(b, "n"), call_what(b, "n"));
        if (!among(n, 1., 400000.)) star_fail(s, "%s is from 1 to 400,000, not %g", call_what(b, "n"), n);
        o.n = (RU32Opt){true, call_whole(n, 1., 400000.)};
    }
    o.density = call_maybe(b, "density");
    o.wide = call_maybe(b, "wide");
    o.lock = call_maybe(b, "lock");
    if (has(b, "by")) o.by = NEW(RField, call_on_skin(s, got(b, "by"), call_what(b, "by")));
    o.side = call_side(b, "all");
    if (has(b, "way")) {
        D3 w = vec3(s, got(b, "way"), call_what(b, "way"));
        if (!(dlen(w) > 1e-9)) star_fail(s, "%s should be a way, such as (0, 1, 0)", call_what(b, "way"));
        o.way = (RD3Opt){true, w};
    }
    o.lines = lines_of(b, "lines");
    o.reach = call_maybe(b, "reach");
    o.parts = lines_of(b, "part");
    o.swirls = swirls_of(b);
    by_place(b, "lift", 0., 90., &o.lift, &o.lift_by);
    o.fall = between(b, "fall", 0., 4.);
    o.stiff = between(b, "stiff", 0., 1.);
    o.uneven = between(b, "uneven", 0., 1.);
    o.wave = between(b, "wave", 0., 2.);
    by_place(b, "curl", 0., 10., &o.curl, &o.curl_by);
    o.turns = call_maybe(b, "turns");
    o.frizz = between(b, "frizz", 0., 1.);
    o.clump = between(b, "clump", -1., 1.);
    o.wet = between(b, "wet", 0., 1.);
    o.cover = between(b, "cover", 0.1, 12.);
    if (has(b, "cut")) o.cut = call_some(s, got(b, "cut"), call_what(b, "cut"));
    if (has(b, "within")) o.within = call_some(s, got(b, "within"), call_what(b, "within"));
    o.into = lines_of(b, "into");
    if (has(b, "plait")) {
        o.plait = count(b, "plait", 3, 2);
        if (o.plait > 6) star_fail(s, "%s is of how many ropes it is laid, 2 to 6", call_what(b, "plait"));
        if (!o.into.n) star_fail(s, "%s asks for `into`, the line it is plaited along", call_what(b, "plait"));
    }
    o.thick = call_maybe(b, "thick");
    if (has(b, "tied")) {
        Val v = got(b, "tied");
        const Val *p = &v;
        size_t n = 1;
        if (!numeric(v) && !star_a_list(s, v, call_what(b, "tied"), &p, &n)) return WRONG_;
        for (size_t i = 0; i < n && !BAD; i++) {
            double x = num(s, p[i], call_what(b, "tied"));
            if (!among(x, 0., 1.)) star_fail(s, "%s is a share of its length from 0 to 1, not %g", call_what(b, "tied"), x);
            ADD(o.tied, x);
        }
        for (size_t i = 1; i < o.tied.n; i++) for (size_t k = i; k && o.tied.p[k - 1] > o.tied.p[k]; k--) { double x = o.tied.p[k]; o.tied.p[k] = o.tied.p[k - 1]; o.tied.p[k - 1] = x; }
    }
    if (has(b, "how")) o.how = (RTextOpt){true, call_one_of(b, "how", "strips", comb_hows, COMB_HOWS)};
    if (o.into.n && o.how.is && recipe_is(o.how.v, "shells")) star_fail(s, "%s: what goes `into` a line is strands or strips", call_what(b, "how"));
    const RRealOpt tris = call_maybe(b, "tris");
    if (tris.is && !among(tris.v, 24., 2000000.)) star_fail(s, "%s is from 24 to 2,000,000, not %g", call_what(b, "tris"), tris.v);
    if (tris.is) o.tris = (RU32Opt){true, call_whole(tris.v, 24., 2000000.)};
    by_place(b, "mix", 0., 1., &mix, &o.mix_by);
    o.mix = mix.is ? mix.v : 0.;
    o.seed = call_seeded(b);
    if (has(b, "skin")) {
        static const char *const IN_IT[] = {"length", "by", "lift", "curl", "lines", "way", "part", "swirl"};
        o.skin = (RTextOpt){true, text(b, "skin", "")};
        for (size_t i = 0; i < COUNT(IN_IT); i++) if (!BAD && has(b, IN_IT[i])) star_fail(s, "%s does not go with skin=, whose file has it by point: length, density, lie, curl", call_what(b, IN_IT[i]));
        if (!BAD) call_reads(s, o.skin.v);
    }
    if (BAD) return WRONG_;
    D3 color = {0}, root, tip, other;
    if (has(b, "color")) color = call_tone(s, got(b, "color"), call_what(b, "color")); else call_hex(recipe_words(COLOR[sort]), &color);
    const D3 *is_root = NULL, *is_tip = NULL;
    if (has(b, "root")) { root = call_tone(s, got(b, "root"), call_what(b, "root")); is_root = &root; }
    if (has(b, "tip")) { tip = call_tone(s, got(b, "tip"), call_what(b, "tip")); is_tip = &tip; }
    if (has(b, "other")) { other = call_tone(s, got(b, "other"), call_what(b, "other")); o.other = (RD3Opt){true, other}; }
    else if (mix.is || o.mix_by) star_fail(s, "%s asks for `other`, the colour it goes to", call_what(b, "mix"));
    if (BAD) return WRONG_;
    // Told of a second colour and not where: each lock its own share of it.
    if (o.other.is && !mix.is && !o.mix_by) o.mix = 0.5;
    o.look = comb_look(&o, color, is_root, is_tip);
    // A colour of the call's own is before the file's.
    if (o.skin.is && !has(b, "color") && !is_root && !is_tip && !o.other.is) o.look.skin = o.skin.v;
    return call_model(s, (ROp){.is = OP_COMB, .comb = o});
}
Val comb_on_solid(CALL_ARGS) {
    (void)of;
    OPTIONS(b, "comb", 0, COMB_WORDS);
    return combed(&b, *(const RShape *)self.host->of);
}
CALL(comb_alone) {
    UNUSED_;
    OPTIONS(b, "solid.comb", 1, "on", COMB_WORDS);
    RShape on;
    // A figure is its body as it stands, without what it wears that nothing lies on.
    if (!call_as_body(s, got(&b, "on"), &on) && !BAD) on = call_shape(s, got(&b, "on"), call_what(&b, "on"));
    return BAD ? WRONG_ : combed(&b, on);
}
const Native comb_CALLS[] = {TAKES("comb", comb_alone)};
const size_t comb_N_CALLS = COUNT(comb_CALLS);

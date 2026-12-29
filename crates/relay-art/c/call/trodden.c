// world.ground(): soft ground and what presses it.
#include "call/in.h"
#include "call/clothes.h"
#include "trod/trod.h"

static double range_(Star *s, const char *what, double v, double lo, double hi, const char *is) { if (!among(v, lo, hi)) star_fail(s, "%s is %s %g to %g, not %g", what, is, lo, hi, v); return v; }
static int one_in(Text t, const char *const *all, int n) { for (int i = 0; i < n; i++) if (recipe_is(t, all[i])) return i; return -1; }
static const char *kinds(Star *s) { const Text a = call_listed(s, trod_feet, TROD_FEET), b = call_listed(s, trod_wheels, TROD_WHEELS); return call_say(s, "feet: %.*s; wheels: %.*s", (int)a.n, a.p, (int)b.n, b.p); }
/// {"boot": [(x, y), ..], "stride": .7}: what went over it, its way or its steps one by one.
static void went(Star *s, Val v, RTreads *out) {
    static const char *const MORE[] = {"stride", "width", "size", "out", "deep"};
    RTread t = {.size = 1., .deep = 1.}; const Val *p, *q; size_t n = 0, k = 0; bool wheel = false;
    if (!star_items(s, v, &p, &n)) return;
    for (size_t i = 0; i < n && !BAD; i++) {
        const Text name = said(p[i]); const Val is = star_get(s, v, p[i]); const int more = one_in(name, MORE, COUNT(MORE));
        if (more >= 0) {
            const char *what = call_say(s, "world.ground() `pressed` \"%s\"", MORE[more]); const double x = num(s, is, what);
            if (more == 0) t.stride = range_(s, what, x, 0.02, 10., "metres from one foot to the next,");
            if (more == 1) t.wide = range_(s, what, x, 0.005, 20., "metres between the left and the right,");
            if (more == 2) t.size = range_(s, what, x, 0.1, 10., "times its own size,");
            if (more == 3) t.out = (RRealOpt){true, range_(s, what, x, -90., 90., "degrees turned out,")};
            if (more == 4) t.deep = range_(s, what, x, 0.05, 6., "times as deep as it goes by itself,");
            continue;
        }
        if (one_in(name, trod_feet, TROD_FEET) < 0 && one_in(name, trod_wheels, TROD_WHEELS) < 0) { star_fail(s, "world.ground() `pressed` has %v: %t; and with it stride, width, size, out, deep", p[i], recipe_words(kinds(s))); return; }
        if (t.kind.n) { star_fail(s, "world.ground() `pressed`: %q and %q in one: each is a dict of its own", t.kind, name); return; }
        t.kind = name; wheel = one_in(name, trod_wheels, TROD_WHEELS) >= 0;
        const char *what = call_say(s, "world.ground() `pressed` \"%.*s\", the line it went along [(x, y), ..] or its steps [(x, y, degrees), ..],", (int)name.n, name.p);
        if (!star_a_list(s, is, what, &q, &k)) return;
        if (k > 4000) { star_fail(s, "%s has %i places; at most 4000", what, (int64_t)k); return; }
        for (size_t j = 0; j < k && !BAD; j++) {
            const Val *c; size_t m = 0; double x[3] = {0.}; bool good = true;
            if (!star_a_list(s, q[j], what, &c, &m)) return;
            for (size_t e = 0; e < m && e < 3; e++) { x[e] = num(s, c[e], what); good = good && among(x[e], e == 2 ? -1e5 : -1e3, e == 2 ? 1e5 : 1e3); }
            if (BAD) return;
            if ((m != 2 && m != 3) || !good || (m == 3 && t.line.n) || (m == 2 && t.feet.n)) { star_fail(s, "%s: each is two metres of a line, or each three: two metres and the degrees it faces", what); return; }
            if (m == 2) ADD(t.line, (D2){{x[0], x[1]}}); else ADD(t.feet, d3(x[0], x[1], x[2]));
        }
        if (BAD) return;
        if (wheel && t.feet.n) { star_fail(s, "world.ground() `pressed`: a %q rolls along a line [(x, y), (x, y)]; steps have three numbers", name); return; }
        if (!t.feet.n && t.line.n < 2) { star_fail(s, "%s needs two places at least", what); return; }
    }
    if (BAD) return;
    if (!t.kind.n) { star_fail(s, "world.ground() `pressed`: {\"boot\": [(-1, 0), (1, 0)]}, or a solid as it lies; %t", recipe_words(kinds(s))); return; }
    double far = 0.;
    for (size_t i = 0; i + 1 < t.line.n; i++) far += hypot(t.line.p[i + 1].c[0] - t.line.p[i].c[0], t.line.p[i + 1].c[1] - t.line.p[i].c[1]);
    if (t.line.n && !(far > 1e-3)) { star_fail(s, "world.ground() `pressed`: the line of %q goes nowhere", t.kind); return; }
    if (t.stride > 0. && far / t.stride > 4000.) { star_fail(s, "world.ground() `pressed`: %i steps; at most 4000", (int64_t)(far / t.stride)); return; }
    ADD(*out, t);
}
static void pressed(Star *s, Val v, RTreads *out, int deep) {
    const Val *p; size_t n = 0; RShape body; const CallKit *k = held(v, &call_KIT); RTread t = {.kind = T("solid"), .size = 1., .deep = 1.};
    if (BAD) return;
    if (v.kind == V_DICT) { went(s, v, out); return; }
    if (k) { for (size_t i = 0; i < k->parts.n; i++) ADD(t.of, k->parts.p[i].shape); ADD(*out, t); return; }
    if (call_as_body(s, v, &body)) { ADD(t.of, body); ADD(*out, t); return; }
    if (held(v, &call_SOLID)) { ADD(t.of, call_shape(s, v, "world.ground() `pressed`")); ADD(*out, t); return; }
    if (deep > 4 || (v.kind != V_LIST && v.kind != V_TUPLE)) { star_fail(s, "world.ground() `pressed` is a list of solids as they lie there and of what went over it, {\"boot\": [(-1, 0), (1, 0)]}; not %v", v); return; }
    if (star_a_list(s, v, "world.ground() `pressed`", &p, &n)) for (size_t i = 0; i < n && !BAD; i++) pressed(s, p[i], out, deep + 1);
    if (out->n > 400) star_fail(s, "world.ground() `pressed` has more than 400 things");
}
Val call_ground(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "world.ground", 0, "kind", "size", "wet", "pressed", "water", "on", "at", "seed", "tris");
    static const double WET[TROD_KINDS] = {0.7, 0.1, 0., 0.3}; RGround g = {.size = {{3., 3.}}}; Val v;
    g.kind = call_one_of(&b, "kind", "mud", trod_kinds, TROD_KINDS);
    if (has(&b, "size")) g.size = call_pair(s, got(&b, "size"), call_what(&b, "size"));
    for (int i = 0; i < 2 && !BAD; i++) if (!among(g.size.c[i], 0.3, 60.)) star_fail(s, "%s is metres a side, 0.3 to 60, not %g; larger ground is world.terrain(), with this on= it where something went", call_what(&b, "size"), g.size.c[i]);
    if (BAD) return WRONG_;
    if (most(g.size.c[0], g.size.c[1]) > 16. * least(g.size.c[0], g.size.c[1])) STOP("%s: one side is more than 16 times the other", call_what(&b, "size"));
    const int kind = one_in(g.kind, trod_kinds, TROD_KINDS);
    g.wet = call_share(&b, "wet", WET[kind < 0 ? 0 : kind]);
    if (has(&b, "water")) {
        const double z = real(&b, "water", 0.);
        if (!among(z, -2., 0.)) star_fail(s, "%s is how high its water stands, metres under the top of the ground: -2 to 0, not %g", call_what(&b, "water"), z);
        g.water = (RRealOpt){true, z};
    }
    if (given(v = got(&b, "on"))) {
        const RShape land = call_shape(s, v, call_what(&b, "on")); const RGrown *l = BAD ? NULL : recipe_grown(&land);
        if (!BAD && (!l || l->what.is != GROWN_KIND_LAND)) star_fail(s, "%s is the land it lies on: a world.terrain() as that was made", call_what(&b, "on"));
        if (l && !BAD) g.on = NEW(RLand, l->what.land);
    }
    if (has(&b, "at")) { if (!g.on) star_fail(s, "%s is where on its land it lies: say on= too; else put it with p.put() or add(at=)", call_what(&b, "at")); g.at = vec2(s, got(&b, "at"), call_what(&b, "at")); }
    if (!BAD && g.on) for (int i = 0; i < 2; i++) if (!(fabs(g.at.c[i]) + g.size.c[i] / 2. <= g.on->size / 2.)) { star_fail(s, "%s: %g m from the middle of a land %g m wide, it lies over the edge", call_what(&b, "at"), g.at.c[i], g.on->size); break; }
    if (given(v = got(&b, "pressed"))) pressed(s, v, &g.pressed, 0);
    g.seed = call_seeded(&b);
    const double area = g.size.c[0] * g.size.c[1]; g.tris = call_whole(area * 9000., 20000., 60000.);
    const double tris = range_(s, call_what(&b, "tris"), trunc(real(&b, "tris", g.tris)), 200., 1e6, "triangles, about,");
    if (BAD) return WRONG_;
    g.tris = (uint32_t)tris;
    // Not "Mud" alone: that is a stuff others paint with, and two kinds in one recipe are two materials.
    static const char *const NAMES[TROD_KINDS] = {"MudGround", "SandGround", "SnowGround", "EarthGround"};
    RGroundBox box = NEW(RGround, g); CallKit k = {0};
    const bool wet = trod_level(&g).is;
    for (uint8_t i = 0; i < (wet ? 2 : 1); i++) ADD(k.parts, (CallPart){recipe_words(i ? "Water" : NAMES[kind < 0 ? 0 : kind]), solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_GROWN, .grown = {.what = {.is = GROWN_KIND_GROUND, .ground = box}, .part = i}})})});
    return call_kit(s, k);
}

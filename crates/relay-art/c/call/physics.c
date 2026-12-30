// src/star_physics.rs: things let go of in a level, and things simulated into a clip.
#include "call/figure.h"

/// The stuffs of src/physics/stuff.rs, in its order.
static const char *const STUFFS[] = {
#include "call/stuffs.h"
};

static bool finite_(const double *v, size_t n) { for (size_t i = 0; i < n; i++) if (!isfinite(v[i]) || fabs(v[i]) > 1e6) return false; return true; }
static D3 place3(Star *s, D3 v, const char *what) { if (!BAD && !finite_(v.c, 3)) star_fail(s, "`%s` %t is no place", what, show(s, recipe_way_D3(), &v)); return v; }
static D2 place2(Star *s, D2 v, const char *what) { if (!BAD && !finite_(v.c, 2)) star_fail(s, "`%s` %t is no place", what, show(s, recipe_way_D2(), &v)); return v; }
static D3 spot3(Bound *b, const char *n, D3 or) { return has(b, n) ? place3(b->s, vec3(b->s, got(b, n), n), n) : or; }
static RD3Opt maybe3(Bound *b, const char *n) { return has(b, n) ? (RD3Opt){true, spot3(b, n, d3(0., 0., 0.))} : (RD3Opt){0}; }
static const D3 NOWHERE = {{0., 0., 0.}};

static RTexts assets(Star *s, Val v, const char *what) {
    RTexts o = {0}; const Val *p; size_t n = 0;
    if (is_text(v) || held(v, &call_ASSET)) { ADD(o, call_named(s, v, what)); return o; }
    if (!star_a_list(s, v, what, &p, &n)) return o;
    for (size_t i = 0; i < n && !BAD; i++) ADD(o, call_named(s, p[i], what));
    if (!n) star_fail(s, "%s needs an asset", what);
    return o;
}
static RMade made(Bound *b) {
    Star *s = b->s; RMade o = {0};
    o.mass = maybe(b, "mass");
    if (o.mass.is && !(o.mass.v > 0. && o.mass.v < 1e9)) star_fail(s, "`mass` is in kilograms, more than nothing");
    o.of = maybe_text(b, "made_of");
    if (BAD || !o.of.is) return o;
    for (size_t i = 0; i < COUNT(STUFFS); i++) if (recipe_is(o.of.v, STUFFS[i])) return o;
    const char *near = star_nearest(s, o.of.v, STUFFS, COUNT(STUFFS)); Bytes all = {0}; Mem *m = store(s)->m;
    for (size_t i = 0; i < COUNT(STUFFS); i++) { if (i) bytes_put(m, &all, ", ", 2); bytes_put(m, &all, STUFFS[i], strlen(STUFFS[i])); }
    Text list = {(const char *)all.p, all.n};
    if (near) star_fail(s, "`made_of` knows no %q; did you mean %q?; it knows %t", o.of.v, recipe_words(near), list); else star_fail(s, "`made_of` knows no %q; it knows %t", o.of.v, list);
    return o;
}
/// A height, or None for none; what is not said is `or`.
static RRealOpt height(Bound *b, Val words, const char *name, RRealOpt or) {
    Val v = star_get(b->s, words, star_text(b->s, recipe_words(name)));
    if (!given(v)) return or;
    return v.kind == V_NONE ? (RRealOpt){0} : (RRealOpt){true, real(b, name, 0.)};
}

// ---- let go of
/// A solid, or a list that begins with one.
static bool are_solids(Star *s, Val v, RShapes *out) {
    const Val *p = &v; size_t n = 1;
    if (!held(v, &call_SOLID)) { if ((v.kind != V_LIST && v.kind != V_TUPLE) || !star_items(s, v, &p, &n) || !n || !held(p[0], &call_SOLID)) return false; }
    for (size_t i = 0; i < n && !BAD; i++) ADD(*out, call_shape(s, p[i], "what is let go of"));
    return true;
}
/// Solids fall while the recipe runs, for what lies loose in one asset: [(which of them, xf), ..].
static Val rested(Star *s, const RShapes *of, const RShape *on, const RFall *f, const char *fname) {
    RPlaceds l = {0}; Text note = {0};
    if (!store(s)->help->fall) return call_later(s, fname);
    if (!store(s)->help->fall(s, of, on, f, &l, &note)) return WRONG_;
    if (note.n) ADD(store(s)->recipe.warnings, (RWarning){f->span, note, T("")});
    Val *o = star_room(s, l.n * sizeof *o);
    for (size_t i = 0; i < l.n; i++) {
        int64_t which = 0;
        for (size_t k = 0; k < l.p[i].mesh.n; k++) which = which * 10 + (l.p[i].mesh.p[k] - '0');
        o[i] = star_tuple(s, (const Val[]){star_int(which), star_host(s, &call_XF, NEW(Xf, xf_at(l.p[i].at, l.p[i].rot)))}, 2);
    }
    return star_list(s, o, l.n);
}
static Val falls(Star *s, const Val *a, RFallHow how, const char *fname) {
    static const char *const FALLS[] = {"things", "n", "at", "on", "wide", "rot", "tumble", "push", "spin", "floor", "mass", "made_of", "seed", "kind"};
    BOUND(b);
    if (!star_bind(s, &b, fname, FALLS, COUNT(FALLS), how != FALL_HOW_SETTLE, a[0], a[1])) return WRONG_;
    RFall f = {.how = how}; const Val *p; size_t n; RShapes solids = {0}; const RShape *on = NULL;
    // What put() placed stands already where it stands: these would be taken and do nothing.
    static const char *const PLACED[] = {"n", "at", "on", "wide", "rot", "tumble", "spin", "kind"};
    if (how == FALL_HOW_SETTLE) for (size_t i = 0; i < COUNT(PLACED); i++)
        if (has(&b, PLACED[i])) STOP("%s() lets go of what put() placed, as it stands: `%s` is for drop(), pile() and scatter(); push={asset: (x, y, z)} knocks one over", fname, PLACED[i]);
    if (has(&b, "things") && are_solids(s, got(&b, "things"), &solids)) {
        if (how == FALL_HOW_SETTLE) STOP("%s() lets go of what put() placed; solids go to physics.drop(), pile() or scatter(), which say where each came to rest", fname);
        if (has(&b, "kind")) STOP("%s() places no solids, it says where they lie: `kind` is for assets", fname);
        for (size_t i = 0; i < solids.n; i++) ADD(f.things, recipe_words(call_say(s, "%i", (int)i)));
    } else if (has(&b, "things")) f.things = assets(s, got(&b, "things"), call_say(s, "%s() `things`", fname));
    Val push = got(&b, "push");
    if (push.kind == V_DICT && star_items(s, push, &p, &n)) {
        for (size_t i = 0; i < n && !BAD; i++) {
            Text k = call_named(s, p[i], "`push`"); D3 by = {0};
            if (!BAD) by = place3(s, vec3(s, star_get(s, push, p[i]), "push"), "push");
            ADD(f.push, (RTextD3){k, by});
        }
    } else if (given(push)) {
        D3 by = place3(s, vec3(s, push, call_say(s, "%s() `push`", fname)), "push");
        if (how == FALL_HOW_SETTLE && !f.things.n) star_fail(s, "%s() `push` is {asset: (x, y, z) metres a second}", fname);
        for (size_t i = 0; i < f.things.n; i++) ADD(f.push, (RTextD3){f.things.p[i], by});
    }
    f.n = count(&b, "n", how == FALL_HOW_PILE ? 24 : how == FALL_HOW_SCATTER ? 12 : 1, 1);
    if (f.n > 2000) star_fail(s, "%s() lets go of 2000 at most, not %i", fname, (int64_t)f.n);
    if (has(&b, "wide")) {
        Val v = got(&b, "wide"); D2 w;
        if (numeric(v)) { double x = num(s, v, "wide"); w = (D2){{x, x}}; } else w = vec2(s, v, call_say(s, "%s() `wide`, metres or (x, y),", fname));
        place2(s, w, "wide");
        if (w.c[0] < 0. || w.c[1] < 0.) star_fail(s, "%s() `wide` is how far they spread, in metres", fname);
        f.wide = (RD2Opt){true, w};
    }
    if (solids.n && has(&b, "on")) { on = NEW(RShape, call_shape(s, got(&b, "on"), call_say(s, "%s() `on`, what solids fall on or into,", fname))); f.on = (RTextOpt){true, T("on")}; }
    else if (has(&b, "on")) f.on = (RTextOpt){true, call_named(s, got(&b, "on"), call_say(s, "%s() `on`", fname))};
    f.rot = maybe3(&b, "rot");
    f.made = made(&b);
    f.at = spot3(&b, "at", NOWHERE);
    f.tumble = flag(&b, "tumble", how == FALL_HOW_PILE && !f.rot.is);
    f.spin = spot3(&b, "spin", NOWHERE);
    // Solids that miss what they fall into are left out, and do not lie beside it.
    f.floor = height(&b, a[1], "floor", (RRealOpt){!on, 0.});
    f.seed = count(&b, "seed", 1, 0);
    f.kind = text(&b, "kind", "Static");
    f.span = here(s);
    if (BAD) return WRONG_;
    if (solids.n) return rested(s, &solids, on, &f, fname);
    ADD(store(s)->recipe.falls, f);
    return star_none();
}
CALL(do_drop) { UNUSED_; return falls(s, a, FALL_HOW_DROP, "physics.drop"); }
CALL(do_pile) { UNUSED_; return falls(s, a, FALL_HOW_PILE, "physics.pile"); }
CALL(do_scatter) { UNUSED_; return falls(s, a, FALL_HOW_SCATTER, "physics.scatter"); }
CALL(do_settle) { UNUSED_; return falls(s, a, FALL_HOW_SETTLE, "physics.settle"); }

// ---- a sim: a figure with a bone for each thing
static Text show_sim(Star *s, Val v) { Text t = show(s, recipe_way_Text(), &((const Handle *)v.host->of)->name); return recipe_words(call_say(s, "physics.sim(%.*s)", (int)t.n, t.p)); }
static Val attr_sim(Star *s, Val v, Text name) { return recipe_is(name, "name") ? star_text(s, ((const Handle *)v.host->of)->name) : (Val){0}; }
CALL(do_sim) {
    UNUSED_;
    OPTIONS(b, "physics.sim", 1, "name", "seconds", "fps", "floor", "water", "wind");
    Text name = text(&b, "name", ""); RSim sim = {0}; RRecipe *r = &store(s)->recipe;
    sim.seconds = maybe(&b, "seconds");
    if (sim.seconds.is && !among(sim.seconds.v, 0.1, 120.)) star_fail(s, "physics.sim() `seconds` is 0.1 to 120");
    sim.fps = real(&b, "fps", 30.);
    if (!among(sim.fps, 5., 240.)) star_fail(s, "physics.sim() `fps` is 5 to 240");
    sim.floor = height(&b, a[1], "floor", (RRealOpt){true, 0.});
    sim.water = height(&b, a[1], "water", (RRealOpt){0});
    sim.wind = spot3(&b, "wind", NOWHERE);
    if (BAD) return WRONG_;
    if (call_taken(s, name)) STOP("%q was already started", name);
    if (call_no_name(name)) STOP("a sim's name is a file name: letters, digits and _ (%q)", name);
    RFigureRecipe f = {.name = name, .span = here(s), .sim = NEW(RSim, sim)};
    ADD(r->figures, f);
    return star_host(s, &call_SIM, NEW(Handle, (Handle){r->figures.n - 1, name}));
}
static RSim *sim_of(Star *s, Val self) { const Handle *h = held(self, &call_SIM); if (!h) give_up("a call of a sim on what is none"); return AT(store(s)->recipe.figures, h->index).sim; }

static bool named(const RSim *m, Text n) { for (size_t i = 0; i < m->bodies.n; i++) if (recipe_alike(m->bodies.p[i].name, n)) return true; return recipe_is(n, "root") || recipe_is(n, "world"); }
static Val added(Star *s, Val self, const Val *a, bool fixed, const char *fname) {
    static const char *const N[] = {"asset", "at", "rot", "name", "breaks", "push", "spin", "start", "mass", "made_of"};
    BOUND(b);
    if (!star_bind(s, &b, fname, N, fixed ? 4 : COUNT(N), 1, a[0], a[1])) return WRONG_;
    RSimBody o = {.fixed = fixed}; RTextOpt own;
    o.asset = call_named(s, got(&b, "asset"), call_say(s, "%s() `asset`", fname));
    o.at = spot3(&b, "at", NOWHERE); o.rot = spot3(&b, "rot", NOWHERE);
    if (!fixed) { o.push = spot3(&b, "push", NOWHERE); o.spin = spot3(&b, "spin", NOWHERE); o.breaks = maybe(&b, "breaks"); }
    if (o.breaks.is && !among(o.breaks.v, 0.1, 1000.)) star_fail(s, "%s() `breaks` is the speed of a fall that breaks it whole, in metres a second: 4 for a crate, 15 for a wall", fname);
    own = maybe_text(&b, "name");
    if (!fixed) { o.made = made(&b); o.start = real(&b, "start", 0.); }
    o.span = here(s);
    if (BAD) return WRONG_;
    RSim *m = sim_of(s, self);
    Text base = own.is ? own.v : o.asset;
    if (!own.is && base.n >= 3 && !memcmp(base.p, "SM_", 3)) { base.p += 3; base.n -= 3; }
    if (own.is && named(m, base)) STOP("%s() has %q already", fname, base);
    o.name = base;
    for (uint32_t i = 2; named(m, o.name); i++) o.name = recipe_words(call_say(s, "%.*s_%u", (int)base.n, base.p, i));
    if (m->bodies.n >= 1000) STOP("a sim takes 1000 bodies at most");
    ADD(m->bodies, o);
    return star_text(s, o.name);
}
CALL(do_body) { UNUSED_; return added(s, self, a, false, "add"); }
CALL(do_ground) { UNUSED_; return added(s, self, a, true, "ground"); }

static Val joined(Star *s, Val self, const Val *a, const char *kind, D3 axis) {
    static const char *const N[] = {"body", "at", "to", "axis", "limits", "motor", "snaps", "until"};
    BOUND(b);
    if (!star_bind(s, &b, kind, N, COUNT(N), 2, a[0], a[1])) return WRONG_;
    RSimJoint j = {.kind = recipe_words(kind)};
    Val v = got(&b, "axis");
    if (is_text(v)) {
        int k = recipe_is(said(v), "x") ? 0 : recipe_is(said(v), "y") ? 1 : recipe_is(said(v), "z") ? 2 : 3;
        j.axis = (D3){0};
        if (k < 3) j.axis.c[k] = 1.; else star_fail(s, "%s() `axis` is \"x\", \"y\", \"z\" or a direction, not %q", kind, said(v));
    } else j.axis = spot3(&b, "axis", axis);
    if (fabs(j.axis.c[0]) < 1e-9 && fabs(j.axis.c[1]) < 1e-9 && fabs(j.axis.c[2]) < 1e-9) star_fail(s, "%s() `axis` points nowhere", kind);
    v = got(&b, "limits");
    if (given(v)) {
        j.limits.is = true;
        if (!strcmp(kind, "ball") && numeric(v)) { double l = fabs(num(s, v, "limits")); j.limits.v = (D2){{-l, l}}; }
        else j.limits.v = place2(s, vec2(s, v, call_say(s, "%s() `limits`, (least, most),", kind)), "limits");
    }
    if (j.limits.is && j.limits.v.c[0] > j.limits.v.c[1]) star_fail(s, "%s() `limits` is (least, most)", kind);
    j.snaps = maybe(&b, "snaps");
    if (j.snaps.is && j.snaps.v <= 0.) star_fail(s, "%s() `snaps` is the pull that breaks it, in newtons: a man's weight is 800", kind);
    j.a = text(&b, "body", "");
    j.b = maybe_text(&b, "to");
    j.at = spot3(&b, "at", NOWHERE);
    if (has(&b, "motor")) j.motor = (RD2Opt){true, place2(s, vec2(s, got(&b, "motor"), call_say(s, "%s() `motor`, (degrees a second, newton metres), of a slide (metres a second, newtons),", kind)), "motor")};
    j.until = maybe(&b, "until");
    j.span = here(s);
    if (BAD) return WRONG_;
    ADD(sim_of(s, self)->joints, j);
    return self;
}
CALL(do_hinge) { UNUSED_; return joined(s, self, a, "hinge", d3(0., 0., 1.)); }
CALL(do_slide) { UNUSED_; return joined(s, self, a, "slide", d3(1., 0., 0.)); }
CALL(do_ball) { UNUSED_; return joined(s, self, a, "ball", d3(0., 0., 1.)); }
CALL(do_weld) { UNUSED_; return joined(s, self, a, "weld", d3(0., 0., 1.)); }

static Val forced(Star *s, Val self, RForce f) { if (BAD) return WRONG_; ADD(sim_of(s, self)->forces, f); return self; }
CALL(do_blast) {
    UNUSED_;
    OPTIONS(b, "blast", 1, "at", "speed", "reach", "start");
    RForceBlast f;
    f.at = spot3(&b, "at", NOWHERE); f.speed = within(real(&b, "speed", 9.), 0., 200.); f.reach = real(&b, "reach", 3.); f.start = real(&b, "start", 0.3);
    if (f.reach <= 0.) star_fail(s, "blast() `reach` is in metres, more than nothing");
    return forced(s, self, (RForce){.is = FORCE_BLAST, .blast = f});
}
CALL(do_push) {
    UNUSED_;
    OPTIONS(b, "push", 2, "body", "by", "at", "start");
    RForcePush f;
    f.at = maybe3(&b, "at"); f.body = text(&b, "body", ""); f.by = spot3(&b, "by", NOWHERE); f.start = real(&b, "start", 0.);
    return forced(s, self, (RForce){.is = FORCE_PUSH, .push = f});
}
CALL(do_thrust) {
    UNUSED_;
    OPTIONS(b, "thrust", 2, "body", "force", "at", "own", "start", "end");
    RForceThrust f;
    f.at = maybe3(&b, "at"); f.body = text(&b, "body", ""); f.force = spot3(&b, "force", NOWHERE); f.own = flag(&b, "own", false); f.start = real(&b, "start", 0.); f.end = maybe(&b, "end");
    return forced(s, self, (RForce){.is = FORCE_THRUST, .thrust = f});
}
/// A size of a rope or a chain: more than a hair, less than a kilometre.
static bool no_size(RRealOpt x) { return x.is && !(x.v > 1e-4 && x.v < 1e3); }
static RRealOpt sized(Bound *b, const char *n) { RRealOpt x = maybe(b, n); if (no_size(x)) star_fail(b->s, "rope() `%s` is in metres", n); return x; }
CALL(do_rope) {
    UNUSED_;
    OPTIONS(b, "rope", 3, "body", "at", "to", "on", "long", "snaps", "until", "link", "rope", "mat", "name");
    // One sees it when it is said what of.
    Val link = got(&b, "link"); RRealOpt thick = sized(&b, "rope"), l; RLinks links = {.is = LINKS_ROPE, .rope = 0.012}; bool seen = true;
    if (given(link) && thick.is) star_fail(s, "rope() is of links or a rope, not both");
    if (thick.is) links.rope = thick.v;
    else if (given(link) && !numeric(link)) links = (RLinks){.is = LINKS_ASSET, .asset = call_named(s, link, "rope() `link`, a length or an asset,")};
    else if (given(link)) { l = sized(&b, "link"); links = (RLinks){.is = LINKS_RING, .ring = l.v}; }
    else seen = has(&b, "mat");
    Text mat = text(&b, "mat", seen && links.is == LINKS_ROPE ? "Rope" : "Steel"), name = text(&b, "name", "");
    RSimJoint j = {.kind = T("rope"), .axis = d3(0., 0., 1.), .span = here(s)};
    j.a = text(&b, "body", ""); j.b = maybe_text(&b, "on"); j.at = spot3(&b, "at", NOWHERE); j.to = (RD3Opt){true, spot3(&b, "to", NOWHERE)};
    l = sized(&b, "long");
    if (l.is) j.limits = (RD2Opt){true, {{0., l.v}}};
    j.snaps = maybe(&b, "snaps"); j.until = maybe(&b, "until");
    if (BAD) return WRONG_;
    RSim *m = sim_of(s, self); uint32_t n = 1;
    for (size_t i = 0; i < m->joints.n; i++) n += m->joints.p[i].seen != NULL;
    if (!name.n) name = recipe_words(call_say(s, "rope%u", n));
    if (seen) j.seen = NEW(RHung, (RHung){.name = name, .at = {.is = SPOT_ON}, .of = links, .mat = mat, .strands = 1, .swing = 1., .span = j.span});
    ADD(m->joints, j);
    return self;
}
static const Native ON_SIM[] = {TAKES("add", do_body), TAKES("ground", do_ground), TAKES("blast", do_blast), TAKES("push", do_push), TAKES("thrust", do_thrust), TAKES("hinge", do_hinge), TAKES("slide", do_slide), TAKES("ball", do_ball), TAKES("weld", do_weld), TAKES("rope", do_rope)};
const HostType call_SIM = {.name = "Sim", .methods = ON_SIM, .n = COUNT(ON_SIM), .attr = attr_sim, .show = show_sim};
const Native call_PHYSICS[] = {TAKES("drop", do_drop), TAKES("pile", do_pile), TAKES("scatter", do_scatter), TAKES("settle", do_settle), TAKES("sim", do_sim)};
const size_t call_N_PHYSICS = COUNT(call_PHYSICS);

// ---- what hangs on a figure, and a clip let go to weight
void call_said_hung(Star *s, RFigureRecipe *f, bool worn, const Val *a) {
    NAMES(CHAIN, "at", "holds", "to", "long", "link", "rope", "mat", "strands", "spread", "holds_at", "bones", "mass", "made_of", "name", "swing")
    NAMES(WORN, "holds", "long", "link", "rope", "mat", "holds_at", "bones", "mass", "made_of", "at", "name", "swing")
    const char *fname = worn ? "necklace" : "chain"; RHung h = {.worn = worn, .span = here(s)};
    #define ITS(n) call_say(s, "%s() `" n "`", fname)
    #define SIZE(o, n, what) RRealOpt o = maybe(&b, n); if (!BAD && o.is && !(o.v > 1e-4 && o.v < 1e3)) star_fail(s, "%s() `" n "` is " what ", in metres", fname)
    BOUND(b);
    if (!star_bind(s, &b, fname, worn ? WORN : CHAIN, worn ? COUNT(WORN) : COUNT(CHAIN), !worn, a[0], a[1])) return;
    Val link = got(&b, "link"); SIZE(rope, "rope", "how thick the rope is, its radius");
    if (BAD) return;
    if (given(link) && rope.is) star_fail(s, "%s() is of links or a rope, not both", fname);
    else if (rope.is) h.of = (RLinks){.is = LINKS_ROPE, .rope = rope.v};
    else if (given(link) && !numeric(link)) h.of = (RLinks){.is = LINKS_ASSET, .asset = call_named(s, link, call_say(s, "%s() `link`, a length or an asset,", fname))};
    else { SIZE(ring, "link", "how long a link is"); h.of = (RLinks){.is = LINKS_RING, .ring = ring.is ? ring.v : worn ? 0.009 : 0.026}; }
    h.strands = worn ? 1 : count(&b, "strands", 1, 1);
    if (h.strands > 8) star_fail(s, "%s() takes 8 strands at most", fname);
    if (h.strands > 1 && (!has(&b, "holds") || has(&b, "to"))) star_fail(s, "%s() `strands` hold something between them: holds=an asset", fname);
    h.name = text(&b, "name", fname);
    h.at = has(&b, "at") && !BAD ? call_spot(s, got(&b, "at"), ITS("at")) : (RSpot){.is = SPOT_ON, .on = T("neck_01")};
    if (!worn && has(&b, "to") && !BAD) h.to = NEW(RSpot, call_spot(s, got(&b, "to"), ITS("to")));
    SIZE(long_, "long", "how long it is"); h.long_ = long_;
    h.mat = text(&b, "mat", h.of.is == LINKS_ROPE ? "Rope" : worn ? "Gold" : "Steel");
    if (!worn) { SIZE(spread, "spread", "how far from its middle the strands hold the load"); h.spread = spread; }
    if (has(&b, "holds") && !BAD) h.load = (RTextOpt){true, call_named(s, got(&b, "holds"), ITS("holds"))};
    h.load_at = maybe3(&b, "holds_at"); h.made = made(&b);
    if (has(&b, "bones")) { uint32_t n = count(&b, "bones", 1, 1); h.bones = (RU32Opt){true, n < 128 ? n : 128}; }
    h.swing = within(real(&b, "swing", 1.), 0.05, 3.);
    bool plain = h.name.n > 0;
    for (size_t i = 0; i < h.name.n; i++) { char c = h.name.p[i]; plain &= (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
    if (!plain && !BAD) star_fail(s, "chain() `name` is letters, digits and _: its bones are called after it");
    if (BAD) return;
    Text base = h.name; bool there = true;
    for (int n = 2; there; n++) {
        there = false;
        for (size_t i = 0; i < f->hung.n; i++) there |= recipe_alike(f->hung.p[i].name, h.name);
        if (there) h.name = SAY("%.*s%d", TX(base), n);
    }
    ADD(f->hung, h);
}
RRagdoll call_said_ragdoll(Star *s, const Val *a) {
    NAMES(NAMED, "start", "push", "at", "fade", "only", "back", "seconds", "strong")
    RRagdoll r = {0};
    BOUND(b);
    if (!star_bind(s, &b, "ragdoll", NAMED, COUNT(NAMED), 0, a[0], a[1])) return r;
    r.back = maybe(&b, "back");
    if (!BAD && r.back.is && !among(r.back.v, 0.1, 10.)) star_fail(s, "ragdoll() `back` is how many seconds it takes to be in the clip again: .5 for a hit");
    r.start = most(real(&b, "start", 0.), 0.); r.push = spot3(&b, "push", NOWHERE); r.at = maybe_text(&b, "at"); r.fade = within(real(&b, "fade", 0.45), 0., 60.); r.only = maybe_text(&b, "only");
    r.seconds = maybe(&b, "seconds"); r.strong = within(real(&b, "strong", 1.), 0., 20.);
    if (!BAD && sqrt(ddot(r.push, r.push)) > 40.) star_fail(s, "ragdoll() `push` is how fast the body then goes, in metres a second: 2 a shove, 5 a horse's kick");
    return r;
}

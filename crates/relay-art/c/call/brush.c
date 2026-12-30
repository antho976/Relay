// Painting by hand: tex.strokes and tex.paint, colours between places, a whole material under a mask, wear by its cause; and what is told of masks that make a
// thing look cheap: the same line on every edge, the same patches everywhere.
#include "call/in.h"
#include "mats/mats.h"

// ---- fields put together
static RField number(double x) { return (RField){.is = FIELD_NUM, .num = x}; }
static RField both(Star *s, uint32_t how, RField a, RField b) { RFields of = {0}; ADD(of, a); ADD(of, b); return (RField){.is = FIELD_OP, .op = {how, of}}; }
static RField times(Star *s, RField a, double by) { return both(s, FIELD_HOW_MUL, a, number(by)); }
static RField product(Star *s, RField a, RField b) { return both(s, FIELD_HOW_MUL, a, b); }
static RField plus(Star *s, RField a, RField b) { return both(s, FIELD_HOW_ADD, a, b); }
static RField upper_of(Star *s, RField a, RField b) { return both(s, FIELD_HOW_MAX, a, b); }
static RField stepped(Star *s, RField f, double a, double b) { return (RField){.is = FIELD_STEP, .step = {NEW(RField, f), a, b}}; }
static RField cloud(double size, double rough, double warp, uint32_t seed) { return (RField){.is = FIELD_NOISE, .noise = {.kind = PATTERN_KIND_FBM, .size = size, .stretch = {{1., 1., 1.}}, .rough = rough, .warp = warp, .seed = seed, .share = .5}}; }
static RField marked(const char *name) { return (RField){.is = FIELD_MARK, .mark = recipe_words(name)}; }

// ---- strokes
/// A hand goes round where a few places are joined by straight lines: between each two so many more on the curve through all.
static RLineOns rounded(Star *s, const RLineOns *l) {
    enum { MORE = 6 };
    RLineOns o = {0};
    if (l->n < 3 || l->n > 400) return *l;
    for (size_t i = 0; i + 1 < l->n; i++) {
        const RLineOn *p[4] = {&l->p[i ? i - 1 : 0], &l->p[i], &l->p[i + 1], &l->p[i + 2 < l->n ? i + 2 : i + 1]};
        ADD(o, *p[1]);
        bool same = true;
        for (int k = 0; k < 4; k++) same &= p[k]->is == p[1]->is && p[k]->is != LINE_ON_OUT;
        for (int k = 1; k < MORE && same; k++) {
            const double t = (double)k / (double)MORE, w[4] = {(-t + 2. * t * t - t * t * t) * .5, (2. - 5. * t * t + 3. * t * t * t) * .5, (t + 4. * t * t - 3. * t * t * t) * .5, (-t * t + t * t * t) * .5};
            RLineOn q = *p[1];
            D3 at = {{0.}}; D2 px = {{0.}};
            for (int j = 0; j < 4; j++) { at = dadd(at, dmul(q.is == LINE_ON_SEEN ? p[j]->seen.to : p[j]->near, w[j])); if (q.is == LINE_ON_SEEN) for (int c = 0; c < 2; c++) px.c[c] += p[j]->seen.px.c[c] * w[j]; }
            if (q.is == LINE_ON_SEEN) { q.seen.to = at; q.seen.px = px; } else q.near = at;
            ADD(o, q);
        }
    }
    ADD(o, l->p[l->n - 1]);
    return o;
}
static RLineOns places(Bound *b, const CallLens *l) {
    Star *s = b->s; RLineOns o = {0}; Val v = got(b, "at"); const Val *p; size_t n = 0;
    double one[3];
    if (call_tried(s, v, one, l->is ? 2 : 3)) { p = &v; n = 1; } else if (!star_a_list(s, v, "strokes() `at`", &p, &n)) return o;
    for (int side = 0; side < (l->both ? 2 : 1); side++) for (size_t i = 0; i < n && !BAD; i++) {
        const RLineOn q = l->is ? call_through(l, vec2(s, p[i], "strokes() `at`: with seen= a place is (x, y), a pixel,")) : (RLineOn){.is = LINE_ON_NEAR, .near = vec3(s, p[i], "strokes() `at`")};
        ADD(o, side ? call_mirrored(q, l->both) : q);
    }
    if (!BAD && !n) star_fail(s, "strokes() `at` is no place at all");
    return o;
}
static const RStrokesIs IS[] = {STROKES_IS_PAINT, STROKES_IS_EACH, STROKES_IS_THICK, STROKES_IS_ALONG};
static Val asked(Star *s, const RStrokes *of, RStrokesIs is) { return call_new_field(s, (RField){.is = FIELD_STROKES, .strokes = {(RStrokes *)(uintptr_t)of, is}}); }
Val call_strokes(CALL_ARGS) {
    UNUSED_;
    static const char *const WHAT[] = {"paint", "each", "thick", "along"};
    OPTIONS(b, "strokes", 0, "along", "on", "at", "wide", "long", "run", "every", "dir", "turn", "hair", "soft", "lasts", "much", "uneven", "seen", "both", "seed", "what");
    const Text what = text(&b, "what", "paint"); size_t is = 0;
    while (is < COUNT(WHAT) && !recipe_is(what, WHAT[is])) is++;
    if (is == COUNT(WHAT)) STOP("strokes() `what` is \"paint\" (how much covers, 0 to 1), \"each\" (a number for each stroke), \"thick\" (its ridges, 0 to 1) or \"along\" (0 where one begins, 1 at its end), not %q", what);
    const RField *had = held(got(&b, "along"), &call_FIELD);
    if (had) {
        if (had->is != FIELD_STROKES) STOP("strokes() `along` is points of a line, or strokes made before to ask for what=\"each\"; dabs all over a field are on=<it>");
        return asked(s, had->strokes.of, IS[is]);
    }
    const CallLens l = call_lens(&b);
    const bool along = has(&b, "along"), on = has(&b, "on"), at = has(&b, "at"), run = has(&b, "run");
    if (BAD) return WRONG_;
    if (at ? along || on : !along && !on) STOP("strokes() are drawn along=[points]; or dabs on=<a field>, all over where it is above .5 (with along= too: the way they lie); or at=[places]. With run= they run down from there");
    if (run && along) STOP("strokes() that run= find their own way down: at=[places] or on=<a field> is where they begin, along= nothing");
    RStrokes o = {.how = run ? STROKES_RUNS : on || at ? STROKES_DABS : STROKES_DRAWN};
    // ---- how broad and long
    Val v = got(&b, "wide"); const Val *p; size_t n = 0; double broad = 0.;
    if (!given(v) || numeric(v)) ADD(o.wide, real(&b, "wide", .01));
    else if (star_a_list(s, v, "strokes() `wide`", &p, &n)) for (size_t i = 0; i < n && !BAD; i++) ADD(o.wide, num(s, p[i], "strokes() `wide`"));
    for (size_t i = 0; i < o.wide.n; i++) { broad = most(broad, o.wide.p[i]); if (!BAD && !among(o.wide.p[i], 0., 100.)) STOP("strokes() `wide` is metres, .01, or a list from its beginning to its end, [0, .01, .004]: none below 0"); }
    if (!BAD && !(broad > 1e-6)) STOP("strokes() `wide` should be above zero somewhere on the way");
    if (has(&b, "long") && o.how != STROKES_DABS) STOP("strokes() `long` is of dabs, on=<a field>; %s", run ? "run= is how far down these go" : "a drawn one is as long as its line");
    o.long_ = run ? real(&b, "run", .1) : o.how == STROKES_DABS ? real(&b, "long", broad * 4.) : 0.;
    if (!BAD && o.how != STROKES_DRAWN && !(o.long_ > 1e-6)) STOP("strokes() `%s` is metres, above zero", run ? "run" : "long");
    if (o.how == STROKES_DABS) o.long_ = most(o.long_, broad);
    if (has(&b, "every") && !on) STOP("strokes() `every` is how far apart those on=<a field> are; %s", at ? "at= has its places" : "a line is one stroke, a list of lines one each");
    o.every = on ? call_above(&b, "every", run ? broad * 8. : o.long_ * .5) : 0.;
    // ---- where
    if (along) {
        o.along = call_lines_seen(s, got(&b, "along"), "strokes() `along`", &l);
        if (o.how == STROKES_DRAWN) for (size_t i = 0; i < o.along.a.n && !BAD; i++) o.along.a.p[i] = rounded(s, &o.along.a.p[i]);
    }
    if (at) o.at = places(&b, &l);
    if (on) {
        const RField f = call_field(s, got(&b, "on"), "strokes() `on`");
        if (!BAD && !call_known_there(&f)) STOP("strokes() `on` is found before any ray is sent or height painted: facing, axis, ball, room, mark, part, line, stamp, noise, tex.seen; not edge, ao, cavity, raised or other strokes. Those go over it: tex.paint(<strokes>, color, mask=tex.cavity(.01))");
        if (!BAD && f.is == FIELD_BALL) STOP("strokes() `on`: tex.ball is 0 at its middle and 1 at its rim, so this is all but there; on it: tex.ball(..).step(1, .9)");
        o.on = NEW(RField, f);
    }
    if (has(&b, "dir")) {
        if (o.how == STROKES_DRAWN) STOP("strokes() `dir` is the way dabs lie or drops run; a drawn one goes along its line");
        o.dir = (RD3Opt){true, vec3(s, got(&b, "dir"), "strokes() `dir`")};
        if (!BAD && !(dlen(o.dir.v) > 1e-9)) STOP("strokes() `dir` is a way, such as (0, 0, -1), not nothing");
    }
    if (has(&b, "turn") && o.how != STROKES_DABS) STOP("strokes() `turn` is of dabs, on=<a field>: degrees off the way they lie");
    o.turn = call_turned(s, real(&b, "turn", 0.), "strokes() `turn`");
    // ---- the brush
    o.hair = call_share(&b, "hair", run ? .3 : .5); o.soft = call_share(&b, "soft", run ? .4 : .15); o.load = call_share(&b, "lasts", 1.); o.much = call_share(&b, "much", 1.); o.uneven = call_share(&b, "uneven", .3);
    o.seed = count(&b, "seed", 1, 0);
    if (BAD) return WRONG_;
    if (l.both && on) o.both = l.both;
    return asked(s, NEW(RStrokes, o), IS[is]);
}

/// `colors=`: one, a list, tex.ramp() or tex.between().
static bool coloured(Star *s, Val v, RPaintStrokes *o, const RField **tone) {
    const RPaint *r = call_paint_held(v); const Val *p; size_t n = 0;
    if (r) {
        if (r->is == PAINT_RAMP) { if (!call_known_there(&r->ramp.a)) { star_fail(s, "paint() `colors`: a ramp says which colour each stroke has at its middle, before any ray is sent: by facing, axis, toward, ball, mark, part or noise, not edge, ao or cavity"); return false; } o->colours = r->ramp.b; *tone = &r->ramp.a; }
        else if (r->is == PAINT_BETWEEN) { o->colours = r->between.is_; o->at = r->between.at; o->sharp = r->between.sharp; }
        else { star_fail(s, "paint() `colors` is \"#8a3b20\", a list of colours the strokes lie between, tex.ramp(field, colours) or tex.between(places)"); return false; }
        return true;
    }
    if (is_text(v)) ADD(o->colours, call_color(s, v, "paint() `colors`"));
    else if (star_a_list(s, v, "paint() `colors`", &p, &n)) {
        if (n && numeric(p[0])) ADD(o->colours, call_color(s, v, "paint() `colors`"));
        else for (size_t i = 0; i < n && !BAD; i++) ADD(o->colours, call_color(s, p[i], "paint() `colors`"));
    }
    if (!BAD && !o->colours.n) star_fail(s, "paint() `colors` is no colour at all");
    return !BAD;
}
Val call_paint(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "paint", 2, "strokes", "colors", "rough", "metal", "thick", "wet", "mask", "glow");
    const RField f = call_field(s, got(&b, "strokes"), "paint() `strokes`");
    if (BAD) return WRONG_;
    if (f.is != FIELD_STROKES) STOP("paint() `strokes` is tex.strokes(..); a colour where a field says is tex.layer(color=.., mask=<the field>)");
    RPaintStrokes o = {0}; const RField *tone = NULL;
    if (!coloured(s, got(&b, "colors"), &o, &tone)) return WRONG_;
    RStrokes *laid = NEW(RStrokes, *f.strokes.of);
    if (tone) laid->tone = NEW(RField, *tone);
    o.of = laid;
    const double thick = real(&b, "thick", 0.), wet = call_share(&b, "wet", 0.);
    if (!BAD && !among(fabs(thick), 0., .1)) STOP("paint() `thick` is metres at its thickest ridge, .0003 for oil paint; below 0 it is scratched in: not %g", thick);
    RField mask = {.is = FIELD_STROKES, .strokes = {laid, STROKES_IS_PAINT}}, high = {.is = FIELD_STROKES, .strokes = {laid, STROKES_IS_THICK}};
    if (has(&b, "mask")) mask = product(s, mask, call_share_field(s, got(&b, "mask"), "paint() `mask`"));
    RLayer l = {.color = NEW(RPaint, (RPaint){.is = PAINT_STROKES, .strokes = o}), .wet = wet};
    // Paint is no metal, whatever it is put on.
    l.rough = NEW(RField, has(&b, "rough") ? call_share_field(s, got(&b, "rough"), "paint() `rough`") : number(.55));
    l.metal = NEW(RField, has(&b, "metal") ? call_share_field(s, got(&b, "metal"), "paint() `metal`") : number(0.));
    if (thick != 0.) { l.height = NEW(RField, times(s, high, thick)); l.fill = thick > 0. ? .4 : 0.; }
    if (flag(&b, "glow", false)) l.glow = l.color;
    l.mask = NEW(RField, mask);
    if (BAD) return WRONG_;
    RLayers all = {0};
    ADD(all, l);
    return call_new_layers(s, all);
}

// ---- between places
Val call_between(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "between", 1, "points", "sharp");
    const Val *p, *q; size_t n = 0, k = 0; D3s at = {0}, colours = {0}; Reals is = {0};
    if (!star_a_list(s, got(&b, "points"), "between() `points`", &p, &n)) return WRONG_;
    for (size_t i = 0; i < n && !BAD; i++) {
        if (!star_a_list(s, p[i], "between() `points`", &q, &k) || k != 2) STOP("between() `points` is [((x, y, z), what is there), ..]: colours, or numbers for a field, not `%v`", p[i]);
        ADD(at, vec3(s, q[0], "between() `points`"));
        if (numeric(q[1])) ADD(is, num(s, q[1], "between() `points`")); else ADD(colours, call_color(s, q[1], "between() `points`"));
    }
    if (BAD) return WRONG_;
    if (n < 2 || n > 1000) STOP("between() takes 2 to 1000 places, not %i", (int64_t)n);
    if (is.n && colours.n) STOP("between() has a colour at each place, or a number at each, not some of both");
    const double sharp = real(&b, "sharp", 3.);
    if (!among(sharp, 1., 12.)) STOP("between() `sharp` is how much more the nearer place counts, 1 to 12, not %g", sharp);
    if (is.n) return call_new_field(s, (RField){.is = FIELD_BETWEEN, .between = {at, is, sharp}});
    return call_new_paint(s, (RPaint){.is = PAINT_BETWEEN, .between = {at, colours, sharp}});
}

// ---- a material where a mask says
Val call_where(CALL_ARGS) {
    OPTIONS(b, "where", 1, "mask", "thick");
    const RField mask = call_field(s, got(&b, "mask"), "where() `mask`"); const double thick = real(&b, "thick", 0.);
    if (!BAD && !among(fabs(thick), 0., .2)) STOP("where() `thick` is metres it stands over what is round it, .0002 for paint, .002 for mud; not %g", thick);
    (void)of;
    RLayers o = {0}; const RLayers *all = self.host->of;
    if (BAD) return WRONG_;
    for (size_t i = 0; i < all->n; i++) {
        RLayer l = all->p[i];
        // What is under the whole of it lies under this too: its first coat buries that.
        if (!i && !l.multiply) { if (!l.mask) l.fill = 1.; if (thick != 0.) l.height = NEW(RField, l.height ? plus(s, *l.height, number(thick)) : number(thick)); }
        l.mask = NEW(RField, l.mask ? product(s, *l.mask, mask) : mask);
        ADD(o, l);
    }
    return call_mat(s, o);
}

// ---- why it is worn or dirty there
Val call_cause(CALL_ARGS) {
    UNUSED_;
    static const char *const ALL[] = {"edges", "hands", "hollow", "joints", "dust", "rain", "splash", "sun"};
    OPTIONS(b, "cause", 1, "name", "much", "scale", "seed");
    const Text name = text(&b, "name", ""); size_t is = 0;
    if (BAD) return WRONG_;
    while (is < COUNT(ALL) && !recipe_is(name, ALL[is])) is++;
    if (is == COUNT(ALL)) {
        const char *near = star_nearest(s, name, ALL, COUNT(ALL));
        if (near) STOP("cause() has no %q; did you mean %q?", name, recipe_words(near));
        STOP("cause() is one of %t, not %q", call_listed(s, ALL, COUNT(ALL)), name);
    }
    const double much = call_share(&b, "much", .5), scale = call_above(&b, "scale", 1.), hand = .1 * scale; const uint32_t seed = count(&b, "seed", 1, 0), k = 9000 + 40 * seed + 4 * (uint32_t)is;
    if (BAD) return WRONG_;
    if (much == 0.) return call_new_field(s, number(0.));
    MatsLook look = mats_usual();
    look.wear = look.dirt = much; look.scale = scale; look.seed = seed;
    Mem *m = store(s)->m;
    // Large and small at once, so that no patch is as wide as the next.
    const RField large = cloud(hand * 1.7, .5, .3, k), mid = cloud(hand * .35, .66, .3, k + 1), fine = cloud(hand * .05, .72, .1, k + 2), broken = plus(s, plus(s, times(s, large, .45), times(s, mid, .35)), times(s, fine, .2));
    const RField up = {.is = FIELD_FACING, .facing = {{0., 0., 1.}}};
    RField o;
    switch (is) {
        case 0: o = upper_of(s, mats_rubbed(m, &look, .0014 * scale, k), times(s, mats_worn(m, &look, .004 * scale, .03 * scale), .7)); break;
        case 1: o = product(s, stepped(s, plus(s, upper_of(s, marked("use"), times(s, (RField){.is = FIELD_PROUD, .proud = hand * .4}, .55)), times(s, plus(s, broken, number(-.5)), .8)), .85 - .7 * much, 1.45 - .7 * much), number(1.)); break;
        case 2: o = mats_hidden(m, &look, .10 * scale); break;
        case 3: o = stepped(s, plus(s, (RField){.is = FIELD_JOINT, .joint = hand * (.05 + .25 * much)}, times(s, plus(s, broken, number(-.5)), 1.1)), .25, .75); break;
        case 4: {
            // It lies on what looks up, thinnest where hands wipe it off, thickest against what stands on it.
            const RField lies = plus(s, stepped(s, up, .35, .95), times(s, stepped(s, (RField){.is = FIELD_AO, .ao = hand}, .95, .35), .5));
            o = product(s, times(s, stepped(s, up, .2, .7), least(.25 + much, 1.)), stepped(s, plus(s, plus(s, lies, times(s, plus(s, broken, number(-.5)), 1.3)), times(s, marked("use"), -1.)), 1.1 - .7 * much, 1.7 - .7 * much)); break; }
        case 5: {
            // Many threads of water down whatever stands steep, each begun somewhere else.
            const RField steep = product(s, stepped(s, up, .75, .4), stepped(s, up, -.6, -.2));
            // Broad and faint ones under narrow ones, both gone before their end, close together here and none there: water comes down where it came down before.
            const RField begins = NEW(RField, product(s, steep, stepped(s, plus(s, times(s, large, .5), times(s, cloud(hand * 7., .5, .3, k + 5), .5)), .62 - .26 * much, .66 - .26 * much)))[0];
            RStrokes w = {.how = STROKES_RUNS, .on = NEW(RField, begins), .long_ = hand * 9., .every = hand * (.75 - .35 * much), .hair = .5, .soft = 1., .load = .35, .much = .5, .uneven = .8, .seed = k, .sky = hand * .4}, n = w;
            ADD(w.wide, hand * .10); ADD(w.wide, hand * .34); ADD(w.wide, hand * .26);
            n.every = hand * (.55 - .25 * much); n.much = .75; n.seed = k + 1; n.hair = .2;
            ADD(n.wide, hand * .02); ADD(n.wide, hand * .08); ADD(n.wide, hand * .03);
            o = product(s, plus(s, (RField){.is = FIELD_STROKES, .strokes = {NEW(RStrokes, w), STROKES_IS_PAINT}}, (RField){.is = FIELD_STROKES, .strokes = {NEW(RStrokes, n), STROKES_IS_PAINT}}), plus(s, times(s, mid, 1.1), number(.1 + .4 * much))); break; }
        case 6: {
            const RField high = stepped(s, plus(s, (RField){.is = FIELD_AXIS, .axis = 2}, times(s, plus(s, broken, number(-.5)), -hand * 6. * much)), hand * (.4 + 5. * much), 0.), drops = {.is = FIELD_NOISE, .noise = {.kind = PATTERN_KIND_SPOTS, .size = hand * .12, .stretch = {{1., 1., 1.}}, .octaves = 5, .rough = .5, .warp = .3, .seed = k + 3, .share = .45}};
            // Mud dries thinner here and there, where it was thickest too.
            o = product(s, upper_of(s, stepped(s, high, .35, .95), product(s, stepped(s, high, .02, .3), drops)), plus(s, times(s, stepped(s, broken, .35, .6), .45), number(.55))); break; }
        default: o = product(s, stepped(s, plus(s, up, times(s, plus(s, large, number(-.5)), .8)), -.3, 1.), times(s, stepped(s, (RField){.is = FIELD_AO, .ao = hand * 4.}, .3, .95), much));
    }
    return call_new_field(s, o);
}

// ---- what makes a thing look cheap, told before it is painted
enum { SAYS_EDGE = 1, SAYS_NOISE = 2, SAYS_ELSE = 4 };
typedef struct { uint32_t says; double least_, most_; } Leaves;
static void leaves(const RField *f, Leaves *o) {
    switch (f->is) {
        case FIELD_NUM: return;
        case FIELD_EDGE: case FIELD_RIM: o->says |= SAYS_EDGE; return;
        case FIELD_NOISE: o->says |= SAYS_NOISE; o->least_ = least(o->least_, f->noise.size); o->most_ = most(o->most_, f->noise.size); return;
        case FIELD_OP: for (size_t i = 0; i < f->op.of.n; i++) leaves(&f->op.of.p[i], o); return;
        case FIELD_STEP: leaves(f->step.of, o); return;
        case FIELD_CURVE: leaves(f->curve.of, o); return;
        case FIELD_WAVE: leaves(f->wave.of, o); return;
        case FIELD_POW: leaves(f->pow.of, o); return;
        default: o->says |= SAYS_ELSE;
    }
}
void call_same_everywhere(Star *s, const RTexture *t) {
    for (size_t i = 0; i < t->mats.n && !BAD; i++) {
        const RTextMat *a = &t->mats.p[i];
        Leaves all = {0, INFINITY, 0.}; size_t patches = 0;
        for (size_t k = 0; k < a->b.layers.n; k++) {
            const RLayer *l = &a->b.layers.p[k];
            Leaves one = {0, INFINITY, 0.};
            if (l->mask) leaves(l->mask, &one);
            if (l->mask && l->color && !l->multiply && one.says == SAYS_EDGE)
                ADD(store(s)->recipe.warnings, (RWarning){t->span, recipe_words(call_say(s, "%.*s, coat %zu: a line of one breadth on every edge alike, which reads as cheap", (int)a->a.n, a->a.p, k + 1)), T("mask=tex.cause(\"edges\"), or times what differs from edge to edge: tex.proud(.02), tex.mark(\"use\"), tex.noise(\"fbm\", .1).step(.4, .6)")});
            if (l->color && l->mask && (one.says & SAYS_NOISE)) patches++;
            if (l->color && l->color->is == PAINT_RAMP) leaves(&l->color->ramp.a, &one);
            else if (l->color && l->color->is != PAINT_ONE) one.says |= SAYS_ELSE;
            all.says |= one.says; all.least_ = least(all.least_, one.least_); all.most_ = most(all.most_, one.most_);
        }
        if (patches && all.says == SAYS_NOISE && all.most_ < all.least_ * 4.)
            ADD(store(s)->recipe.warnings, (RWarning){t->span, recipe_words(call_say(s, "%.*s: patches of one size (%.3g m) and nothing of the shape says where they lie, which reads as one blotch pattern everywhere", (int)a->a.n, a->a.p, all.most_)), T("times a cause: tex.cause(\"hollow\"), \"dust\", \"rain\", \"splash\"; and a second size ten times as large")});
    }
}

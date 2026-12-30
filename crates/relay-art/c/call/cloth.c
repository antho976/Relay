// src/star_cloth.rs in C: `cloth.*` in a recipe: cloth cut, laid on things, hung, blown up or worn, each a solid to put in an asset with
// `a.add(cloth, mat)`.
#include "call/clothes.h"
#include "cloth/kinds.h"

/// What every cloth takes after its own options.
#define COMMON "fabric", "at", "rot", "on", "floor", "pin", "step", "t", "hem", "tris", "slack", "rumple", "seed", "stiff", "heavy", "stretch", "wet", "friction", "gravity", "wind", "time", "layers", "m"
#define PASS(b, n, usual, lo, hi) call_among(s, call_what(b, n), real(b, n, usual), lo, hi)
static double over(Star *s, double v, const char *what) { return call_over_none(s, v, what); }
/// A number that a value may be, no mistake where it is none.
static bool can(Star *s, Val v, double *x) { if (!numeric(v)) return false; *x = num(s, v, ""); return true; }
static bool is_no(Val v) { return v.kind == V_BOOL && !v.i; }
static bool is_yes(Val v) { return v.kind == V_BOOL && v.i; }

/// What it falls on or is worn on: solids and figures.
static RShapes under(Bound *b) {
    Star *s = b->s; RShapes o = {0}; Val v = got(b, "on"); const char *what = call_what(b, "on"); RShape one; const Val *p; size_t n = 0;
    if (!given(v)) return o;
    if (held(v, &call_SOLID)) { ADD(o, call_shape(s, v, what)); return o; }
    if (call_as_body(s, v, &one)) { ADD(o, one); return o; }
    if (BAD || !star_a_list(s, v, what, &p, &n)) return o;
    for (size_t i = 0; i < n && !BAD; i++) {
        if (call_as_body(s, p[i], &one)) ADD(o, one);
        else if (!BAD) { one = call_shape(s, p[i], what); if (!BAD) ADD(o, one); }
    }
    return o;
}
/// The same where a mistake is told later, after what is wrong here. False: there is one.
static bool try_under(Bound *b, RShapes *o) {
    Star *s = b->s;
    if (BAD) return false;
    *o = under(b);
    if (!BAD) return true;
    star_forgive(s);
    return false;
}
static double tall_of(const RShapes *on) { return on->n && on->p[0].is == SHAPE_SOLID && on->p[0].solid->is == SOLID_BODY ? call_size_of(on->p[0].solid->body) : 1.; }
/// How large the body a cloth is for is, against one 1.8 m tall.
static double tall(Bound *b) { RShapes on = under(b); return tall_of(&on); }

static RPin pin_of(Star *s, Val v) {
    const Val *p; size_t n = 0;
    if (is_text(v)) return (RPin){.is = PIN_LINE, .line = said(v)};
    if (!star_a_list(s, v, "`pin`", &p, &n)) return (RPin){0};
    if (n == 2) return (RPin){.is = PIN_FLAT, .flat = vec2(s, v, "`pin`")};
    if (n == 3) return (RPin){.is = PIN_AT, .at = vec3(s, v, "`pin`")};
    star_fail(s, "`pin` is a line (\"top\", \"corners\"), a place on the flat cloth (x, y), or one in space (x, y, z), or a list of them");
    return (RPin){0};
}
static RPins pins(Bound *b) {
    Star *s = b->s; RPins o = {0}; Val v = got(b, "pin"); const Val *p; size_t n = 0;
    if (!given(v)) return o;
    if (is_text(v)) { ADD(o, pin_of(s, v)); return o; }
    if (!star_a_list(s, v, "`pin`", &p, &n)) return o;
    if (n && numeric(p[0])) ADD(o, pin_of(s, v)); else for (size_t i = 0; i < n && !BAD; i++) ADD(o, pin_of(s, p[i]));
    return o;
}

/// A share from 0 to 1, or True for all of it.
static double flag_or(Bound *b, const char *n) { Star *s = b->s; Val v = got(b, n); return !given(v) || is_no(v) ? 0. : is_yes(v) ? 1. : PASS(b, n, 0., 0., 1.); }

/// The kinds of cloth that are one skin round what is in them.
static bool full(const RCut *c) { return c->is == CUT_PILLOW || c->is == CUT_CUSHION || (c->is == CUT_STUFFED && !c->stuffed->open.n); }
/// The options every cloth takes, round its cut. False: told.
static bool cloth(Bound *b, RCut cut, double step, const char *usual, double time, RCloth *out) {
    Star *s = b->s; Mem *m = store(s)->m; Text name = text(b, "fabric", usual); bool flat = (cut.is == CUT_RECT && !cut.rect.lay.is) || (cut.is == CUT_SHEET && !cut.sheet.lay.is);
    if (BAD) return false;
    const MatsFabric *of = mats_fabric(m, name);
    if (!of) { star_fail(s, "%t", mats_no_fabric(s, m, name, "")); return false; }
    RFabric fabric = of->is; double stiff = over(s, real(b, "stiff", 1.), call_what(b, "stiff"));
    // Wrinkles at the seams make a pillow, and those at the elbows a sleeve: what is blown up or worn is of the softer kinds.
    fabric.bend *= stiff * (cut.is == CUT_PILLOW ? 0.1 : cut.is == CUT_CUSHION ? 0.25 : cut.is == CUT_STUFFED ? 0.2 : cut.is == CUT_WEAR ? 0.16 : cut.is == CUT_SCARF ? 0.12 : 1.);
    fabric.shear *= sqrt(stiff);
    fabric.weight *= over(s, real(b, "heavy", 1.), call_what(b, "heavy"));
    fabric.stretch /= over(s, real(b, "stretch", 1.), call_what(b, "stretch"));
    // Soaked, cloth weighs about twice as much, has lost its body and holds to what it is on: linen and wool drink more than what is dense.
    double wet = flag_or(b, "wet");
    fabric.weight *= 1. + 0.9 * wet * within(0.25 / most(of->is.weight, 0.05), 0.3, 1.); fabric.bend *= 1. - 0.65 * wet; fabric.shear *= 1. - 0.3 * wet; fabric.air *= 1. - 0.6 * wet;
    double t = PASS(b, "t", of->thick, 0., 0.05); step = PASS(b, "step", step, 0.002, 0.2);
    if (has(b, "rumple") && !flat) star_fail(s, "rumple= is for cloth laid flat: cloth.rect or cloth.sheet without lay");
    bool closed = full(&cut), placed = has(b, "at") || has(b, "rot") || has(b, "m"); RXfOpt at = {0};
    // A turn with no place is a turn over what is under it, which is not known yet: it is where it says.
    if (cut.is == CUT_STUFFED && placed) { star_fail(s, "cloth.stuffed() lies where its form is: move that, solid.box(.., at=), or what comes out, .move()"); return false; }
    if (cut.is != CUT_STUFFED && (placed || (!flat && !closed))) at = (RXfOpt){true, call_place(b)};
    RShapes on = under(b);
    if (BAD) return false;
    if (cut.is == CUT_WEAR) {
        if (!on.n) star_fail(s, "say who wears it: on=f, a Figure or a solid");
        if (has(b, "slack") || placed) star_fail(s, "a garment is where its body is: it takes wide= and long= for slack, and no at, rot or m");
        if (BAD) return false;
        RWear w = *cut.wear; RShapes left = {0};
        w.on = on.p[0];
        for (size_t i = 1; i < on.n; i++) ADD(left, on.p[i]);
        cut.wear = NEW(RWear, w); on = left;
    }
    RRealOpt floor_ = {0}; if (has(b, "floor")) floor_ = (RRealOpt){true, num(s, got(b, "floor"), call_what(b, "floor"))};
    RPins pin = pins(b);
    if (cut.is == CUT_HANG) {
        if (!on.n) star_fail(s, "say who it hangs on: on=f, a Figure");
        if (placed) star_fail(s, "it hangs where along= says: it takes no at, rot or m");
        if (!pin.n) ADD(pin, (RPin){.is = PIN_LINE, .line = T("top")});
    }
    if (cut.is == CUT_SCARF) {
        if (!on.n) star_fail(s, "say who wears it: on=f, a Figure");
        if (placed) star_fail(s, "it goes round= a bone: it takes no at, rot or m");
    }
    // A cushion with nothing under it is blown up where it is.
    const bool sinks = cut.is == CUT_STUFFED && (cut.stuffed->fill == SOFT_GRAIN || cut.stuffed->fill == SOFT_PACKED);
    bool floats = closed && !sinks && !on.n && !floor_.is && !pin.n;
    D3 wind = three(b, "wind", d3(0., 0., 0.));
    if (!on.n && !floor_.is && !pin.n && !closed && cut.is != CUT_CURTAIN && cut.is != CUT_WEAR && !sinks && !(cut.is == CUT_STUFFED && cut.stuffed->inside.n)) star_fail(s, "nothing holds this cloth: give it things to fall on (on=[..] or floor=0) or a pin");
    RClothFall f = {.cut = cut, .fabric = fabric, .step = step, .at = !at.is && !on.n ? (RXfOpt){true, xf_none()} : at, .on = on, .floor = floor_, .pin = pin, .wind = wind};
    f.slack = PASS(b, "slack", cut.is != CUT_STUFFED ? 0. : cut.stuffed->fill == SOFT_PACKED ? 0.1 : cut.stuffed->worn ? 0.12 : 0.03, -0.3, 1.); f.rumple = PASS(b, "rumple", 0., 0., 3.); f.seed = count(b, "seed", 1, 0);
    f.friction = PASS(b, "friction", (cut.is == CUT_STUFFED && cut.stuffed->fill != SOFT_GRAIN ? 1.5 : 0.5) + 1.2 * real(b, "rumple", 0.) + 0.7 * wet, 0., 5.); f.gravity = real(b, "gravity", floats ? 0. : 1.); f.time = PASS(b, "time", time, 0.1, 30.);
    f.gap = t / 2. + 0.0012 + step * 0.05; f.least = t / 2. + 0.0008; f.layers = flag(b, "layers", true);
    *out = (RCloth){.fall = f, .t = closed ? 0. : t}; out->hem = most(real(b, "hem", 0.008), 0.); out->tris = call_as_count(real(b, "tris", cut.is == CUT_WEAR ? 14000. : 0.));
    return !BAD;
}
static Val as_solid(Star *s, RCloth c) { return call_solid(s, solid_of(s, (RSolid){.is = SOLID_CLOTH, .cloth = NEW(RCloth, c)})); }
static Val made(Bound *b, RCut cut, double step, const char *usual, double time) { RCloth c; return !star_failed(b->s) && cloth(b, cut, step, usual, time, &c) ? as_solid(b->s, c) : WRONG_; }

/// `pieces={"front": [(x, y), ..], ..}`: a garment's pieces drawn by hand.
static RTextD2sList drawn(Bound *b) {
    static const char *const PIECES[] = {"front", "back", "sleeve", "hood"};
    Star *s = b->s; RTextD2sList o = {0}; Val v = got(b, "pieces"); const Val *k; size_t n = 0;
    if (!given(v) || BAD) return o;
    if (strcmp(star_type(v), "dict")) { star_fail(s, "cloth.wear() `pieces` is a dict of outlines by piece: {\"front\": [(x, y), ..]}"); return o; }
    if (!star_items(s, v, &k, &n)) return o;
    for (size_t i = 0; i < n; i++) {
        bool known = false;
        if (!is_text(k[i])) { star_fail(s, "cloth.wear() `pieces` is named by strings"); return o; }
        RTextD2s one = {.a = said(k[i])};
        for (size_t j = 0; j < COUNT(PIECES); j++) known |= recipe_is(one.a, PIECES[j]);
        if (!known) { star_fail(s, "cloth.wear() has no piece named %q; a garment's pieces are %t", one.a, call_listed(s, PIECES, COUNT(PIECES))); return o; }
        one.b = call_points2(s, star_get(s, v, k[i]), "cloth.wear() `pieces`");
        if (BAD) return o;
        if (one.b.n < 3) { star_fail(s, "the %t piece needs three points or more, has %i", one.a, (int64_t)one.b.n); return o; }
        ADD(o, one);
        // By name.
        for (size_t j = o.n - 1; j > 0; j--) {
            Text x = o.p[j - 1].a, y = o.p[j].a; int c = memcmp(x.p, y.p, x.n < y.n ? x.n : y.n);
            if (c < 0 || (!c && x.n <= y.n)) break;
            RTextD2s t = o.p[j]; o.p[j] = o.p[j - 1]; o.p[j - 1] = t;
        }
    }
    return o;
}

static double step_for(double area, double n) { return within(round(sqrt(area / n) * 1000.), 6., 40.) / 1000.; }
/// Cloth hung on a body from a line of places; `w` 0 as wide as that.
static Val hang(Bound *b, RTexts along, RD3Opt face, double w, double h, double flare, const char *fabric) {
    Star *s = b->s;
    if (!BAD && along.n < 2) star_fail(s, "%s is two places or more on the body, from one end of its top to the other: [\"upperarm_l+0,.05,.05\", \"neck_01+0,.1,0\", \"upperarm_r+0,.05,.05\"]", call_what(b, "along"));
    h = over(s, real(b, "h", h), call_what(b, "h")); w = PASS(b, "w", w, 0., 20.); flare = PASS(b, "flare", flare, -0.9, 6.);
    if (has(b, "face")) face = (RD3Opt){true, vec3(s, got(b, "face"), call_what(b, "face"))};
    if (BAD) return WRONG_;
    return made(b, (RCut){.is = CUT_HANG, .hang = NEW(RHang, (RHang){.w = w, .h = h, .along = along, .face = face, .flare = flare})}, step_for((w > 0. ? w : flare >= 1. ? 0.4 : 0.7) * h * (1. + flare / 2.), flare >= 1. ? 6500. : 6000.), fabric, flare >= 1. ? 4.5 : 2.5);
}
/// A place by a bone, its offset times `k`.
static Text by(Star *s, const char *bone, double x, double y, double z, double k) { return recipe_words(call_say(s, "%s+%.4f,%.4f,%.4f", bone, x * k, y * k, z * k)); }

/// Where `lay` starts each point of the flat cloth for a step; none when it is not said.
typedef struct { bool sheet; double w, h; D2s outer; RD2sList holes; } FlatOf;
static RD3sOpt laid(Bound *b, double usual, const FlatOf *of) {
    Star *s = b->s; Mem *m = store(s)->m; Val f = got(b, "lay"); D3s at = {0}, o = {0}; const char *what = call_what(b, "lay"), *why = NULL;
    if (!given(f)) return (RD3sOpt){0};
    double step = PASS(b, "step", usual, 0.002, 0.2);
    if (BAD) return (RD3sOpt){0};
    // How many there are to be is known before they are laid: a number may ask for more than there is room for.
    double n = of->sheet ? 0. : (most(round(of->w / step), 2.) + 1.) * (most(round(of->h / step), 2.) + 1.);
    if (of->sheet) { why = call_cut_outline(m, of->outer, of->holes.p, of->holes.n, step, &at); n = (double)at.n; } else if (n <= 60000.) call_cut_rect(m, of->w, of->h, step, &at);
    if (why) star_fail(s, "%s", why); else if (n > 60000.) star_fail(s, "a step of %g makes %i points; use a larger one", step, (int64_t)within(n, 0., 9e18));
    for (size_t i = 0; i < at.n && !BAD; i++) {
        Val q = star_call(s, f, (const Val[]){star_num(at.p[i].c[0]), star_num(at.p[i].c[1])}, 2);
        if (wrong(q)) star_fail_in(s, "%s: ", what); else ADD(o, vec3(s, q, what));
    }
    return (RD3sOpt){true, o};
}

CALL(do_rect) {
    UNUSED_;
    OPTIONS(b, "cloth.rect", 2, "w", "h", "lay", COMMON);
    double w = over(s, real(&b, "w", 1.), "cloth.rect() `w`"), h = over(s, real(&b, "h", 1.), "cloth.rect() `h`");
    if (BAD) return WRONG_;
    double usual = step_for(w * h, 9000.); RD3sOpt lay = laid(&b, usual, &(FlatOf){.w = w, .h = h});
    return made(&b, (RCut){.is = CUT_RECT, .rect = {w, h, lay}}, usual, "cotton", 4.);
}
CALL(do_sheet) {
    UNUSED_;
    OPTIONS(b, "cloth.sheet", 1, "outer", "holes", "lay", COMMON);
    D2s outer = call_points2(s, call_or_none(&b, "outer"), "cloth.sheet() `outer`"); RD2sList holes = {0}; const Val *p; size_t n = 0; double area = -0.;
    if (BAD) return WRONG_;
    if (outer.n < 3) STOP("cloth.sheet() `outer` needs three points or more, has %i", (int64_t)outer.n);
    if (has(&b, "holes") && star_a_list(s, got(&b, "holes"), "cloth.sheet() `holes`", &p, &n)) for (size_t i = 0; i < n && !BAD; i++) ADD(holes, call_points2(s, p[i], "cloth.sheet() hole"));
    if (BAD) return WRONG_;
    for (size_t i = 0; i < outer.n; i++) { const double *c = outer.p[i].c, *d = outer.p[(i + 1) % outer.n].c; area += c[0] * d[1] - d[0] * c[1]; }
    double usual = step_for(fabs(area) / 2., 9000.); RD3sOpt lay = laid(&b, usual, &(FlatOf){.sheet = true, .outer = outer, .holes = holes});
    return made(&b, (RCut){.is = CUT_SHEET, .sheet = {outer, holes, lay}}, usual, "cotton", 4.);
}
CALL(do_curtain) {
    UNUSED_;
    OPTIONS(b, "cloth.curtain", 2, "w", "h", "span", "folds", COMMON);
    double w = over(s, real(&b, "w", 1.), "cloth.curtain() `w`"), h = over(s, real(&b, "h", 1.), "cloth.curtain() `h`"), span = over(s, real(&b, "span", w / 2.), "cloth.curtain() `span`");
    if (!BAD && span >= w * 0.98) star_fail(s, "cloth.curtain() `span` is the width it hangs in: %g leaves no cloth of %g for folds; make `w` 1.5 to 2.5 times as wide", span, w);
    uint32_t n = call_as_count(round(w / 0.18)), folds = count(&b, "folds", n < 2 ? 2 : n, 1);
    return made(&b, (RCut){.is = CUT_CURTAIN, .curtain = {w, h, span, folds}}, step_for(w * h, 14000.), "cotton", 3.);
}
static bool starts(Star *s, Text t, const char *const *all, size_t n) {
    Text low = star_lower(s, t);
    for (size_t i = 0; i < n; i++) { size_t k = strlen(all[i]); if (low.n >= k && !memcmp(low.p, all[i], k)) return true; }
    return false;
}
/// Whether a line of places is that of a shawl: round behind the neck, from the one arm to the other (src/rig/cross.rs `shawl`).
static bool shawl(Star *s, const RTexts *l, double long_) {
    static const char *const ARM[] = {"upperarm", "lowerarm", "hand", "clavicle"}, *const MID[] = {"neck", "spine", "head"};
    if (l->n <= 2 || !(long_ < 0.8) || !starts(s, l->p[0], ARM, 4) || !starts(s, l->p[l->n - 1], ARM, 4)) return false;
    for (size_t i = 1; i + 1 < l->n; i++) if (starts(s, l->p[i], MID, 3)) return true;
    return false;
}
/// What is worn where a hung cloth was asked for, as its kind has it.
static RWear as_worn(const ClothKind *k, double leg) {
    return (RWear){.on = {.is = SHAPE_SOLID}, .kind = recipe_words(k->name), .sleeve = k->sleeve, .leg = leg, .neck = k->neck, .ease = k->ease, .wide = 1., .long_ = 1., .skirt = {k->skirt >= 0., k->skirt >= 0. ? k->skirt : 0.}};
}
CALL(do_hang) {
    UNUSED_;
    OPTIONS(b, "cloth.hang", 1, "h", "along", "w", "flare", "face", COMMON);
    RTexts along = {0}; const Val *p; size_t n = 0;
    if (has(&b, "along") && star_a_list(s, got(&b, "along"), "cloth.hang() `along`", &p, &n)) for (size_t i = 0; i < n; i++) {
        if (!is_text(p[i])) STOP("cloth.hang() `along` is places on bones: \"head+0,.05,.1\"");
        ADD(along, said(p[i]));
    }
    // From one arm behind the neck to the other is how a shawl is laid on: worn so it goes round the shoulders and with the arms. Hung from
    // that line it is a sheet behind the back that the arms go through.
    double long_ = real(&b, "h", 0.6);
    if (BAD) return WRONG_;
    if (shawl(s, &along, long_) && !has(&b, "face") && !has(&b, "pin")) {
        // How wide it was cut and how it stood in folds are read, and the worn one has its own.
        (void)real(&b, "w", 0.); (void)real(&b, "flare", 0.);
        double k = tall(&b); const ClothKind *kind = cloth_kind(T("shawl"));
        if (BAD) return WRONG_;
        return made(&b, (RCut){.is = CUT_WEAR, .wear = NEW(RWear, as_worn(kind, within((long_ / k - 0.32) / 0.21, 0.1, 1.)))}, 0.016 * least(k * 1.5, 1.), kind->fabric, 2.);
    }
    return hang(&b, along, (RD3Opt){0}, 0., 0.6, 0., "linen");
}
CALL(do_cape) {
    UNUSED_;
    OPTIONS(b, "cloth.cape", 1, "h", "w", "flare", "face", COMMON);
    double k = tall(&b); RTexts along = {0};
    if (BAD) return WRONG_;
    // Its neckline goes from collarbone to collarbone behind the neck, and it falls over the shoulders and behind the arms.
    ADD(along, by(s, "clavicle_l:0.35", 0., -0.075, 0.02, k)); ADD(along, by(s, "clavicle_l:0.25", 0., 0., 0.05, k)); ADD(along, by(s, "neck_01", 0., 0.07, 0.03, k)); ADD(along, by(s, "clavicle_r:0.25", 0., 0., 0.05, k));
    ADD(along, by(s, "clavicle_r:0.35", 0., -0.075, 0.02, k));
    return hang(&b, along, (RD3Opt){true, d3(0., 1., 0.)}, 0., 1.25 * k, 4., "wool");
}
CALL(do_tabard) {
    UNUSED_;
    OPTIONS(b, "cloth.tabard", 1, "h", "w", "top", "back", "flare", "face", "from", COMMON);
    double k = tall(&b), y = flag(&b, "back", false) ? 1. : -1., w = over(s, real(&b, "w", 0.32 * k), "cloth.tabard() `w`") * 0.46 / k, z = 0.03, h = 0.8; Text top = text(&b, "from", "waist"); const char *bone = "pelvis"; RTexts along = {0};
    if (has(&b, "top")) top = text(&b, "top", "");
    if (BAD) return WRONG_;
    if (recipe_is(top, "chest")) { bone = "spine_05"; z = 0.02; h = 1.15; } else if (!recipe_is(top, "waist")) STOP("cloth.tabard() `top` is \"waist\" or \"chest\", not %q", top);
    // A long one of leather from the chest is what a smith wears: it is tied on and goes with who wears it. Hung from its top alone it is a board.
    double long_ = real(&b, "h", h * k); Text fabric = text(&b, "fabric", "");
    if (BAD) return WRONG_;
    if (h > 1. && y < 0. && long_ > 0.6 * k && (recipe_is(fabric, "leather") || recipe_is(fabric, "suede")) && !has(&b, "flare") && !has(&b, "face")) {
        const ClothKind *kind = cloth_kind(T("apron")); RWear o = as_worn(kind, within((long_ / k - 0.415) / 0.83, 0.1, 0.92));
        o.skirt = (RRealOpt){true, 0.10};
        return made(&b, (RCut){.is = CUT_WEAR, .wear = NEW(RWear, o)}, 0.016 * least(k * 1.5, 1.), "leather", 2.);
    }
    for (int i = -2; i <= 2; i++) ADD(along, by(s, bone, i / 2. * w, y * 0.06, z, k));
    return hang(&b, along, (RD3Opt){true, d3(0., y, 0.)}, 0.32 * k, h * k, 0., "linen");
}
CALL(do_veil) {
    UNUSED_;
    OPTIONS(b, "cloth.veil", 1, "h", "w", "flare", "face", COMMON);
    static const double AT[][2] = {{0.1, 0.02}, {0.085, 0.11}, {0.045, 0.165}, {0., 0.18}, {-0.045, 0.165}, {-0.085, 0.11}, {-0.1, 0.02}};
    double k = tall(&b); RTexts along = {0};
    if (BAD) return WRONG_;
    for (size_t i = 0; i < COUNT(AT); i++) ADD(along, by(s, "head", AT[i][0], -0.01, AT[i][1], k));
    return hang(&b, along, (RD3Opt){true, d3(0., 1., 0.)}, 0., 0.75 * k, 0.1, "silk");
}
CALL(do_scarf) {
    UNUSED_;
    OPTIONS(b, "cloth.scarf", 0, "h", "w", "folds", "round", COMMON);
    double k = tall(&b); Text at = text(&b, "round", "neck_01"); double w = call_among(s, "cloth.scarf() `w`", real(&b, "w", 0.), 0., 20.), h = over(s, real(&b, "h", 0.42 * k), "cloth.scarf() `h`");
    double folds = call_among(s, "cloth.scarf() `folds`", real(&b, "folds", within(round(h / 0.08), 2., 7.)), 1., 12.);
    if (BAD) return WRONG_;
    return made(&b, (RCut){.is = CUT_SCARF, .scarf = NEW(RScarf, (RScarf){w, h, at, (uint32_t)place(folds)})}, step_for((w > 0. ? w : 0.8 * k) * h, 6000.), "linen", 2.);
}
CALL(do_pillow) {
    UNUSED_;
    OPTIONS(b, "cloth.pillow", 2, "w", "h", "fill", "pucker", COMMON);
    double w = over(s, real(&b, "w", 1.), "cloth.pillow() `w`"), h = over(s, real(&b, "h", 1.), "cloth.pillow() `h`"), fill = call_among(s, "cloth.pillow() `fill`", real(&b, "fill", 0.8), 0.05, 1.);
    double pucker = call_among(s, "cloth.pillow() `pucker`", real(&b, "pucker", 0.1), 0., 0.3);
    return made(&b, (RCut){.is = CUT_PILLOW, .pillow = {w, h, fill, pucker}}, step_for(w * h * 2., 5500.), "linen", 3.);
}
CALL(do_cushion) {
    UNUSED_;
    OPTIONS(b, "cloth.cushion", 3, "w", "d", "h", "r", "fill", "pucker", COMMON);
    double w = over(s, real(&b, "w", 0.), "cloth.cushion() `w`"), d = over(s, real(&b, "d", 0.), "cloth.cushion() `d`"), h = over(s, real(&b, "h", 0.), "cloth.cushion() `h`");
    if (BAD) return WRONG_;
    double r = call_among(s, "cloth.cushion() `r`", real(&b, "r", least(least(w, d) * 0.1, 0.05)), 0., least(w, d) / 2.), fill = call_among(s, "cloth.cushion() `fill`", real(&b, "fill", 1.12), 0.3, 1.6);
    double pucker = call_among(s, "cloth.cushion() `pucker`", real(&b, "pucker", 0.03), 0., 0.3);
    return made(&b, (RCut){.is = CUT_CUSHION, .cushion = {w, d, h, r, fill, pucker}}, step_for(2. * (w * d + w * h + d * h), 4000.), "linen", 3.);
}

// ---- cloth.stuffed
/// A height, a plane across an axis ("x", .1), or a line of places; `what` for a mistake.
static bool soft_at(Star *s, Val v, const char *what, RSoftLine *o) {
    const Val *p; size_t n = 0; double x;
    if (can(s, v, &x)) { o->axis = 2; o->at = x; return true; }
    if (star_items(s, v, &p, &n) && n == 2 && is_text(p[0]) && can(s, p[1], &x)) {
        const Text t = said(p[0]);
        if (t.n == 1 && *t.p >= 'x' && *t.p <= 'z') { o->axis = (uint32_t)(*t.p - 'x'); o->at = x; return true; }
    } else if (n >= 2 && !is_text(p[0]) && !numeric(p[0])) { o->pts = call_points3(s, v, what); return !BAD; }
    if (!BAD) star_fail(s, "%s is a height .4 (all round it there), a plane (\"x\", .1), or a line of two places or more [(x, y, z), ..]", what);
    return false;
}
/// One line, with its own tight= and wide= when it is a dict with "at".
static void soft_line(Star *s, Val v, const char *what, RSoftLine one, RSoftLines *out) {
    if (BAD) return;
    if (!strcmp(star_type(v), "dict")) {
        const Val *k; size_t n = 0;
        const Val at = star_get(s, v, star_text(s, T("at")));
        if (!star_items(s, v, &k, &n)) return;
        for (size_t i = 0; i < n; i++) {
            const Text t = said(k[i]);
            if (recipe_is(t, "at")) continue;
            const double x = num(s, star_get(s, v, k[i]), what);
            if (recipe_is(t, "tight")) one.tight = call_among(s, call_say(s, "%s \"tight\"", what), x, -0.5, 0.7);
            else if (recipe_is(t, "wide")) one.wide = call_among(s, call_say(s, "%s \"wide\"", what), x, 0., 1.);
            else if (!BAD) star_fail(s, "%s: each is {\"at\": where, \"tight\": .1, \"wide\": .02}, and there is no %q", what, t);
            if (BAD) return;
        }
        if (at.kind == V_UNSET) { star_fail(s, "%s: {\"at\": a height or a line, ..} says no \"at\"", what); return; }
        v = at;
    }
    if (soft_at(s, v, what, &one)) ADD(*out, one);
}
/// One, a list of them, or a dict by name. "edges" among them sets `edges`.
static RSoftLines soft_lines(Bound *b, const char *n, const char *plain, double tight, double wide, bool *edges) {
    Star *s = b->s; RSoftLines o = {0}; Val v = got(b, n); const char *what = call_what(b, n); const Val *p; size_t many = 0; double x;
    if (!given(v) || BAD) return o;
    if (edges) *edges = is_text(v) && recipe_is(said(v), "edges");
    if (is_no(v) || (edges && *edges)) return o;
    RSoftLine one = {.name = recipe_words(plain), .tight = tight, .wide = wide};
    const bool dict = !strcmp(star_type(v), "dict");
    if (can(s, v, &x) || (dict && star_get(s, v, star_text(s, T("at"))).kind != V_UNSET)) { soft_line(s, v, what, one, &o); return o; }
    if (is_text(v) || !star_items(s, v, &p, &many)) { if (!BAD) star_fail(s, "%s is a height, a line of places, a list of them or {\"name\": one, ..}%s", what, edges ? "; or \"edges\", the form's sharp edges" : ""); return o; }
    // One plane, or one line of places.
    if (!dict && many && ((is_text(p[0]) && many == 2 && numeric(p[1])) || (!numeric(p[0]) && !is_text(p[0]) && strcmp(star_type(p[0]), "dict")))) {
        const Val *q; size_t k = 0;
        if (is_text(p[0]) || (star_items(s, p[0], &q, &k) && k == 3 && numeric(q[0]))) { soft_line(s, v, what, one, &o); return o; }
    }
    for (size_t i = 0; i < many && !BAD; i++) {
        if (edges && is_text(p[i]) && recipe_is(said(p[i]), "edges")) { *edges = true; continue; }
        if (dict) { if (!is_text(p[i])) { star_fail(s, "%s: its names are strings", what); return o; } one.name = said(p[i]); }
        soft_line(s, dict ? star_get(s, v, p[i]) : p[i], what, one, &o);
    }
    return o;
}
static RShapes soft_solids(Bound *b, const char *n) {
    Star *s = b->s; RShapes o = {0}; Val v = got(b, n); const Val *p; size_t many = 0;
    if (!given(v) || BAD) return o;
    if (held(v, &call_SOLID)) { ADD(o, call_shape(s, v, call_what(b, n))); return o; }
    if (star_a_list(s, v, call_what(b, n), &p, &many)) for (size_t i = 0; i < many && !BAD; i++) { RShape one = call_shape(s, p[i], call_what(b, n)); if (!BAD) ADD(o, one); }
    return o;
}
static Val soft_of(Bound *b, bool worn);
CALL(do_stuffed) {
    UNUSED_;
    OPTIONS(b, "cloth.stuffed", 1, "form", "fill", "seams", "cinch", "pull", "open", "inside", "full", "weight", "give", "lumps", "plump", "gather", "tight", "wide", COMMON);
    return soft_of(&b, false);
}
/// Pulled on over a solid: its skin a little way off, cut open where it says.
CALL(do_over) {
    UNUSED_;
    OPTIONS(b, "cloth.over", 1, "solid", "open", "ease", "seams", "cinch", "pull", "gather", "tight", "wide", COMMON);
    if (!has(&b, "open")) STOP("cloth.over() needs open=, where the cloth ends: {\"neck\": 1.45, \"hem\": .9, \"arm\": [(.3, 0, 1.3), (.45, 0, 1.1)]}, each a height, a plane (\"x\", .5) or a line from in the arm to where it is cut across");
    return soft_of(&b, true);
}
static Val soft_of(Bound *b, bool worn) {
    Star *s = b->s; RShape body = {0};
    static const char *const FILLS[] = {"packed", "soft", "grain", "air", "none"};
    static const RSoftFill IS_[] = {SOFT_PACKED, SOFT_WOOL, SOFT_GRAIN, SOFT_AIR, SOFT_NONE};
    #define OWN(n, usual, lo, hi) (worn ? 0. : PASS(b, n, usual, lo, hi))
    RStuffed o = {.edges = true, .worn = worn};
    const Text fill = worn ? T("none") : call_one_of(b, "fill", "packed", FILLS, COUNT(FILLS));
    if (BAD) return WRONG_;
    for (size_t i = 0; i < COUNT(FILLS); i++) if (recipe_is(fill, FILLS[i])) o.fill = IS_[i];
    const char *const it = worn ? "solid" : "form";
    body = call_shape(s, got(b, it), call_what(b, it));
    if (BAD) return WRONG_;
    if (worn) ADD(o.inside, body); else { ADD(o.form, body); o.inside = soft_solids(b, "inside"); }
    const double tight = PASS(b, "tight", 0.08, -0.5, 0.7), wide = PASS(b, "wide", 0., 0., 1.);
    o.seams = soft_lines(b, "seams", "seam", 0., 0., &o.edges);
    if (!has(b, "seams")) o.edges = !worn;
    o.cinch = soft_lines(b, "cinch", "cinch", tight, wide, NULL);
    o.open = soft_lines(b, "open", "mouth", 0., 0., NULL);
    for (size_t i = 0; i < o.open.n && !BAD; i++) if (o.open.p[i].pts.n > 2 || (o.open.p[i].pts.n == 2 && !(dlen(dsub(o.open.p[i].pts.p[1], o.open.p[i].pts.p[0])) > 1e-6))) star_fail(s, "%s is where it is cut off: a height, a plane (\"y\", .1), or [(x, y, z), (x, y, z)], from a place in an arm to where it is cut across", call_what(b, "open"));
    if (BAD) return WRONG_;
    if (has(b, "pull")) {
        const Val *p, *q; size_t n = 0, k = 0;
        if (!star_a_list(s, got(b, "pull"), call_what(b, "pull"), &p, &n)) return WRONG_;
        for (size_t i = 0; i < n; i++) {
            RSoftPull one = {.r = 0.008}; double x;
            if (!star_items(s, p[i], &q, &k) || k < 2 || k > 3) STOP("%s is [(a place on it, how far in or where to, how large = .008), ..]: [((0, -.1, .4), .03)]", call_what(b, "pull"));
            one.at = vec3(s, q[0], call_what(b, "pull"));
            if (can(s, q[1], &x)) one.deep = x; else one.to = (RD3Opt){true, vec3(s, q[1], call_what(b, "pull"))};
            if (k == 3) one.r = call_among(s, call_what(b, "pull"), num(s, q[2], call_what(b, "pull")), 0., 0.5);
            if (BAD) return WRONG_;
            ADD(o.pull, one);
        }
    }
    D3 ends[2];
    if (!store(s)->help->bounds) return call_later(s, worn ? "cloth.over" : "cloth.stuffed");
    if (!store(s)->help->bounds(s, &body, ends)) return WRONG_;
    const D3 size = dsub(ends[1], ends[0]);
    const double mean = (size.c[0] + size.c[1] + size.c[2]) / 3., area = 2. * (size.c[0] * size.c[1] + size.c[1] * size.c[2] + size.c[2] * size.c[0]);
    if (!(mean > 1e-3)) STOP("%s has no size", call_what(b, it));
    // As fine as suits its size: as many points for a purse as for a mattress.
    const double step = within(round(sqrt(area / (worn ? 40000. : 14000.)) * 10000.) / 10000., 0.002, 0.2);
    if (worn) {
        const double ease = PASS(b, "ease", within(mean * 0.02, 0.002, 0.025), 0.001, 0.3);
        RFuse skin = {.grow = ease, .cell = {true, within(PASS(b, "step", step, 0.002, 0.2), ease * 0.5, most(ease * 1.5, 0.004))}};
        ADD(skin.of, body);
        const Val v = BAD ? WRONG_ : call_model(s, (ROp){.is = OP_FUSE, .fuse = skin});
        if (BAD) return WRONG_;
        ADD(o.form, call_shape(s, v, "cloth.over()"));
    }
    o.full = OWN("full", o.fill == SOFT_GRAIN ? 0.85 : 1.15, 0.02, 2.);
    o.weight = OWN("weight", o.fill == SOFT_GRAIN ? 300. : 0., 0., 5000.);
    o.give = OWN("give", mean * (o.fill == SOFT_WOOL ? 0.04 : 0.02), 0., mean);
    o.lumps = OWN("lumps", o.fill == SOFT_WOOL ? 0.4 : 1.2, 0., 4.); o.plump = worn ? 0. : PASS(b, "plump", mean * 0.03, 0., mean); o.gather = PASS(b, "gather", o.fill == SOFT_PACKED ? 0.15 : 0.07, 0., 1.);
    if (BAD) return WRONG_;
    return made(b, (RCut){.is = CUT_STUFFED, .stuffed = NEW(RStuffed, o)}, step, "cotton", 2.);
    #undef OWN
}

// ---- cloth.wear
/// Other words people write for a garment, and the kind each is cut as.
static const char *const SAME[][2] = {{"waistcoat", "vest"}, {"breeches", "trousers"}, {"pants", "trousers"}, {"jeans", "trousers"}, {"blouse", "shirt"}, {"gown", "dress"}, {"greatcoat", "coat"}, {"overcoat", "coat"}, {"frock coat", "coat"}, {"tee", "tshirt"},
    {"wrap", "shawl"}, {"cravat", "neckcloth"}, {"stock", "neckcloth"}, {"jabot", "neckcloth"}, {"kerchief", "neckerchief"}, {"neck scarf", "neckerchief"}, {"bodice", "vest"}, {"doublet", "jacket"}, {"tailcoat", "coat"}, {"pinafore", "apron"}};
/// Words that say who wears a coat, and what he is known by: the colour of its facings, its lace, and what he has on over it.
typedef struct { const char *words[8], *face, *lace, *has[4]; } Rank;
static const Rank RANKS[] = {
    {{"admiral", "naval", "navy", "captain", "commodore"}, "cbbf9f", "a88a4e", {"epaulettes", "baldric", "sash"}},
    {{"soldier", "infantry", "redcoat", "private", "militia"}, "cbbf9f", "", {"cords", "baldric"}},
    {{"officer", "military", "uniform", "general", "colonel", "marine", "lieutenant", "dress coat"}, "7c2a24", "a88a4e", {"epaulettes", "baldric", "sash"}},
};
/// Garments of other times: cut as a kind there is, by other numbers where the call says none.
static const struct { const char *name, *kind, *fit; double sleeve, leg, neck, skirt; } OLD[] = {
    {"robe", "dress", "baggy", 0.97, 0.94, 0.25, 0.28}, {"habit", "dress", "loose", 0.97, 0.94, 0.25, 0.16}, {"cassock", "dress", "regular", 0.95, 0.94, 0.25, 0.12}, {"tunic", "dress", "loose", 0.60, 0.34, 0.06, 0.16},
    {"surcoat", "dress", "loose", 0., 0.62, 0.04, 0.16}, {"nightshirt", "dress", "loose", 0.95, 0.62, 0.25, 0.10}};
static const char *same(Text k) { for (size_t i = 0; i < COUNT(SAME); i++) if (recipe_is(k, SAME[i][0])) return SAME[i][1]; return NULL; }
static bool contains(Text t, const char *w) { size_t n = strlen(w); for (size_t i = 0; i + n <= t.n; i++) if (!memcmp(t.p + i, w, n)) return true; return false; }

typedef struct { bool told, is; Text v; } Dye;               // whether it was said, and whether it is to be there; no words: in its usual colour
static Dye dye(Bound *b, const char *n) {
    Star *s = b->s; Val v = got(b, n);
    if (!given(v)) return (Dye){0};
    if (v.kind == V_BOOL) return (Dye){true, v.i, T("")};
    Text t = text(b, n, "");
    if (BAD) return (Dye){0};
    RTextOpt c = mats_dyed(store(s)->m, t);
    if (!c.is) star_fail(s, "cloth.wear() `%s` is True, False or a colour: \"#8e2622\", or red, blue, green, white, buff, black, gold, silver, not %q", n, t);
    return (Dye){true, true, c.v};
}
static Dye one(Bound *b, const char *n, bool usual) { Dye d = dye(b, n); return d.told ? d : (Dye){false, usual, T("")}; }
/// What a garment has beside its own cloth. A rank brings its own of all that is not said.
static void outfit(Bound *b, RGarmentTrim *t, Text kind, const Rank *rank, Text fabric) {
    Star *s = b->s; Dye trim = dye(b, "trim"); bool off = trim.told && !trim.is; RTextOpt face = {0}, lace = {0};
    if (BAD) return;
    #define HAS(what, ...) ADD(t->outfit, (RTextText){T(what), SAY(__VA_ARGS__)})
    #define OF(c, usual) (int)((c).n ? (c) : (usual)).n, ((c).n ? (c) : (usual)).p
    if (off) HAS("plain", "%s", "");
    if (rank) { face = (RTextOpt){true, recipe_words(rank->face)}; if (*rank->lace) lace = (RTextOpt){true, recipe_words(rank->lace)}; }
    if (off) face = lace = (RTextOpt){0};
    else if (trim.told && (recipe_is(trim.v, "a88a4e") || recipe_is(trim.v, "a9aaab") || recipe_is(trim.v, "a4884f"))) lace = (RTextOpt){true, trim.v};
    else if (trim.told && trim.v.n) face = (RTextOpt){true, trim.v};
    else if (trim.told && !face.is) lace = (RTextOpt){true, T("a88a4e")};
    Text stuff = SAY("%.*s", TX(fabric));
    if (stuff.n && *stuff.p >= 'a' && *stuff.p <= 'z') stuff = SAY("%c%.*s", *stuff.p - 32, (int)stuff.n - 1, stuff.p + 1);
    if ((face.is || lace.is) && (t->collar > 0. || t->lapels > 0. || t->cuffs > 0.)) {
        t->faced = true;
        if (face.is && lace.is) HAS("facing", "%.*s_%.*s_%.*s", TX(stuff), TX(face.v), TX(lace.v)); else if (face.is) HAS("facing", "%.*s_%.*s", TX(stuff), TX(face.v)); else HAS("facing", "*_laced_%.*s", TX(lace.v));
    }
    if (lace.is) HAS("lace", "Braid_%.*s", TX(lace.v)); else if (face.is && !recipe_is(kind, "coat") && !recipe_is(kind, "shirt")) HAS("lace", "%.*s_%.*s", TX(stuff), TX(face.v));
    Text gilt = lace.is ? lace.v : T("a88a4e");
    bool baldric = false, epaulettes = false, cords = false, sash = false;
    if (rank && !off) for (size_t i = 0; i < COUNT(rank->has) && rank->has[i]; i++) { const char *h = rank->has[i]; baldric |= !strcmp(h, "baldric"); epaulettes |= !strcmp(h, "epaulettes"); cords |= !strcmp(h, "cords"); sash |= !strcmp(h, "sash"); }
    Dye belt = one(b, "belted", baldric), c = one(b, "epaulettes", epaulettes);
    if (c.is) HAS("epaulettes", "Braid_%.*s", OF(c.v, gilt));
    else if (cords) { if (face.is) HAS("cords", "%.*s_%.*s", TX(stuff), TX(face.v)); else HAS("cords", "Braid_a88a4e"); }
    c = one(b, "sash", sash); if (c.is) HAS("sash", "Silk_%.*s", OF(c.v, T("641f28")));
    if (belt.is) { HAS("baldric", "Leather_%.*s", OF(belt.v, lace.is ? T("2e1d14") : T("c4b794"))); HAS("plate", "Brass"); }
    c = one(b, "braces", false); if (c.is) HAS("braces", "Leather_%.*s", OF(c.v, T("3a2417")));
    c = one(b, "laced", recipe_is(kind, "vest") && contains(text(b, "kind", ""), "bodice")); if (c.is) HAS("lacing", "Linen_%.*s", OF(c.v, T("b8ab8c")));
    c = one(b, "underskirt", recipe_is(kind, "dress") && recipe_is(text(b, "kind", ""), "gown")); if (c.is) HAS("underskirt", "Linen_%.*s", OF(c.v, T("b9ae97")));
    // Rags are mended before they are thrown away.
    double torn = 0.; bool rags = false;
    if (t->collar + t->cuffs + t->band > 0.) { Val v = got(b, "torn"); rags = is_yes(v) || (can(s, v, &torn) && torn >= 0.4); }
    c = one(b, "patched", rags);
    if (c.is) { const ClothKind *k = cloth_kind(kind); HAS("patches", "%s_%.*s", recipe_is(stuff, "Linen") ? "Canvas" : "Linen", OF(c.v, k && k->low ? T("6b5a44") : T("5d5a4c"))); }
    if (rank) HAS("buttons", "Brass");
}

/// What a tailor makes a garment of that kind with, unless it is told otherwise: src/cloth/trim.rs `USUAL`.
static const char *const USUAL[][6] = {{"shirt", "collar", "cuffs", "placket"}, {"jacket", "collar", "cuffs", "band", "placket"}, {"coat", "collar", "lapels", "cuffs", "pockets", "flaps"}, {"trousers", "band", "pockets", "fly", "yoke", "loops"},
    {"shorts", "band", "pockets", "fly", "yoke", "loops"}};
static const char *const POCKETS[] = {"chest", "hip", "front", "back", "cargo"};
typedef struct { Bound *b; const char *const *sewn; double ends; } Tailor;
static bool usual_has(const Tailor *t, const char *n) {
    Star *s = t->b->s; bool in = false;
    for (int i = 1; t->sewn && i < 6 && t->sewn[i]; i++) in |= !strcmp(t->sewn[i], n);
    if (!in) return false;
    if (!strcmp(n, "cuffs")) return t->ends > 0.8;
    if (!strcmp(n, "collar")) return !has(t->b, "hood");
    if (strcmp(n, "lapels")) return true;
    static const char *const NEEDS[] = {"collar", "open"};
    for (int i = 0; i < 2; i++) { Val v = got(t->b, NEEDS[i]); double x = 1.; if (is_no(v) || (can(s, v, &x) && x <= 0.)) return false; }
    return !has(t->b, "hood");
}
/// Each is True for its usual width, or a width.
static double width(const Tailor *t, const char *n, double usual, double most_) {
    Bound *b = t->b; Star *s = b->s; Val v = got(b, n);
    if (!given(v)) return usual_has(t, n) ? usual : 0.;
    if (v.kind == V_BOOL) return v.i ? usual : 0.;
    return PASS(b, n, 0., 0., most_);
}
static bool flagged(const Tailor *t, const char *n) { return flag(t->b, n, usual_has(t, n)); }
static RRealOpt some(Bound *b, const char *n, RRealOpt usual) {
    Star *s = b->s;
    if (!has(b, n)) return usual;
    double x = PASS(b, n, 0., 0., 1.);
    return x > 0. ? (RRealOpt){true, x} : (RRealOpt){0};
}
static RRealOpt at_all(double x) { return x >= 0. ? (RRealOpt){true, x} : (RRealOpt){0}; }          // of a ClothKind, below 0 for none
static bool in_edges(Text t, size_t n) { for (size_t i = 0; i < n; i++) if (recipe_is(t, cloth_EDGES[i])) return true; return false; }

CALL(do_wear) {
    UNUSED_;
    OPTIONS(b, "cloth.wear", 0, "kind", "sleeve", "leg", "neck", "ease", "wide", "long", "skirt", "open", "cuts", "hold", "collar", "hood", "cuffs", "band", "placket", "torn", "pockets", "flaps", "lapels", "fly", "yoke", "loops", "pieces", "fit", "folds", "plain",
        "trim", "epaulettes", "sash", "belted", "braces", "laced", "underskirt", "patched", COMMON);
    const Rank *rank = NULL; Text kind = text(&b, "kind", ""), low; const Val *p; size_t n = 0;
    if (BAD) return WRONG_;
    // "officer's coat", "a naval greatcoat": the last word is the garment, the rest says whose.
    low = star_lower(s, kind);
    { char *o = star_room(s, low.n + 1); size_t k = 0; for (size_t i = 0; i < low.n; i++) { if (low.p[i] == '\'' && i + 1 < low.n && low.p[i + 1] == 's') { i++; continue; } o[k++] = low.p[i] == '_' || low.p[i] == '-' ? ' ' : low.p[i]; } low = (Text){o, k}; }
    for (size_t i = 0; i < COUNT(RANKS) && !rank; i++) for (size_t k = 0; k < COUNT(RANKS[i].words) && RANKS[i].words[k]; k++) if (contains(low, RANKS[i].words[k])) rank = &RANKS[i];
    // A wizard's robe, a monk's habit: the last word is the garment here too.
    size_t of_old = COUNT(OLD);
    { size_t from = low.n; while (from && low.p[from - 1] != ' ') from--; const Text last = {low.p + from, low.n - from}; for (size_t i = 0; i < COUNT(OLD); i++) if (recipe_is(last, OLD[i].name)) of_old = i; }
    if (of_old < COUNT(OLD)) kind = recipe_words(OLD[of_old].kind);
    if (!cloth_kind(kind) && !same(kind)) {
        size_t from = low.n; while (from && low.p[from - 1] != ' ') from--;
        Text last = {low.p + from, low.n - from};
        if (cloth_kind(last) || same(last)) kind = last; else if (rank) kind = T("coat");
    }
    if (same(kind)) kind = recipe_words(same(kind));
    const ClothKind *known = cloth_kind(kind), *k = known ? known : &cloth_KINDS[0];
    ClothKind other;
    if (of_old < COUNT(OLD)) { other = *known; other.sleeve = OLD[of_old].sleeve, other.leg = OLD[of_old].leg, other.neck = OLD[of_old].neck, other.skirt = OLD[of_old].skirt, other.fit = OLD[of_old].fit; known = k = &other; }
    if (!known && kind.n) {
        const char *names[COUNT(cloth_KINDS)], *near; for (size_t i = 0; i < COUNT(names); i++) names[i] = cloth_KINDS[i].name;
        if ((near = star_nearest(s, kind, names, COUNT(names)))) STOP("no garment named %q; did you mean %s?", kind, near);
        STOP("no garment named %q; there is %t, or leave it out and say where it ends with cuts=", kind, call_listed(s, names, COUNT(names)));
    }
    bool fitted = known && known->fit, told = has(&b, "fit"); RClothFit fit = {0};
    if (told && !fitted) STOP("fit= is for what goes round arms, legs or a chest, and %t hangs by its own rules: ease=, wide=, skirt=", kind.n ? kind : T("a garment without a kind"));
    if (fitted) {
        const char *names[COUNT(cloth_FITS)]; Text w = text(&b, "fit", known->fit); for (size_t i = 0; i < COUNT(names); i++) names[i] = cloth_FITS[i].name;
        if (BAD || !WORD(w, names, "cloth.wear() `fit`")) return WRONG_;
        for (size_t i = 0; i < COUNT(cloth_FITS); i++) if (recipe_is(w, cloth_FITS[i].name)) { fit = cloth_FITS[i].fit; break; }
        fit.ease = fit.ease + known->room;
    }
    double ease = fitted ? fit.ease : k->ease, wide = fitted ? fit.wide : k->wide, long_ = !fitted ? k->long_ : k->low ? 1. + (fit.long_ - 1.) * 0.2 : fit.long_; RCutOffs cuts = {0};
    if (has(&b, "cuts") && star_a_list(s, got(&b, "cuts"), "cloth.wear() `cuts`", &p, &n)) for (size_t i = 0; i < n && !BAD; i++) {
        const Val *c; size_t many = 0;
        if (!star_a_list(s, p[i], "cloth.wear() cut", &c, &many)) break;
        if (many != 3 || !is_text(c[0]) || !in_edges(said(c[0]), 4)) STOP("a cut is (edge, at, way): (\"hem\", (0, 0, .9), (0, 0, -1)), the edge one of %t", call_listed(s, cloth_EDGES, 4));
        RCutOff o = {.name = said(c[0]), .at = call_spot(s, c[1], "cloth.wear() cut")};
        if (!BAD) o.way = vec3(s, c[2], "cloth.wear() cut");
        ADD(cuts, o);
    }
    const char *usual = !known ? "" : k->low ? "waist" : "neck"; Val v = got(&b, "sleeve"); double sleeve;
    if (BAD) return WRONG_;
    // sleeve="rolled": up over the elbow.
    if (!is_text(v)) sleeve = real(&b, "sleeve", k->sleeve);
    else if (recipe_is(said(v), "rolled")) sleeve = 0.52;
    else if (recipe_is(said(v), "long")) sleeve = k->sleeve > 0.8 ? k->sleeve : 0.95;
    else if (recipe_is(said(v), "short")) sleeve = 0.33;
    else if (recipe_is(said(v), "none")) sleeve = 0.;
    else STOP("cloth.wear() `sleeve` is how far down the arm it goes, 0 to 1, or \"rolled\", \"long\", \"short\", \"none\", not %q", said(v));
    double ends = k->low ? real(&b, "leg", k->leg) : sleeve; RTexts hold = {0};
    v = got(&b, "hold");
    if (!given(v)) {
        if (*usual) {
            // Cut long for its folds, it slides down over the hand or the foot unless its cuffs stay where they are. But for a leg wider than its
            // ankle, with no band there, over shoes that are on already: that falls on them and breaks.
            RShapes on = {0}; bool shod = false;
            if (try_under(&b, &on)) for (size_t i = 0; i < on.n; i++) shod |= on.p[i].is == SHAPE_SOLID && on.p[i].solid->is == SOLID_BODY && on.p[i].solid->body->shoes.n;
            bool falls = shod && k->low && fitted && fit.hem > 0.012;
            if (falls) { Val c = got(&b, "cuffs"); falls = !given(c) || is_no(c); }
            ADD(hold, recipe_words(usual)); if (fitted && ends > 0.8 && !falls) ADD(hold, T("cuff"));
        }
    } else if (is_text(v)) ADD(hold, said(v));
    else if (star_a_list(s, v, "cloth.wear() `hold`", &p, &n)) for (size_t i = 0; i < n; i++) { if (!is_text(p[i])) STOP("cloth.wear() `hold` is names of edges"); ADD(hold, said(p[i])); }
    for (size_t i = 0; i < hold.n; i++) if (!in_edges(hold.p[i], COUNT(cloth_EDGES))) STOP("no edge named %q; a garment has %t", hold.p[i], call_listed(s, cloth_EDGES, COUNT(cloth_EDGES)));
    if (BAD) return WRONG_;
    Tailor tailor = {&b, NULL, ends};
    if (fitted && !flag(&b, "plain", false) && !(real(&b, "t", 1.) <= 0.)) for (size_t i = 0; i < COUNT(USUAL); i++) if (recipe_is(kind, USUAL[i][0])) tailor.sewn = USUAL[i];
    Text hood = text(&b, "hood", "");
    if (BAD) return WRONG_;
    if (hood.n && !recipe_is(hood, "up") && !recipe_is(hood, "down")) STOP("cloth.wear() `hood` is \"up\" or \"down\", not %q", hood);
    if (known && k->low && (hood.n || has(&b, "collar"))) STOP("a %s has no neck for a collar or a hood", k->name);
    RGarmentTrim trim = {0};
    v = got(&b, "pockets");
    if (!given(v)) { if (usual_has(&tailor, "pockets")) { if (k->low) { ADD(trim.pockets, T("front")); ADD(trim.pockets, T("back")); } else ADD(trim.pockets, T("hip")); } }
    else if (is_no(v)) {}
    else if (is_text(v)) ADD(trim.pockets, said(v));
    else if (star_a_list(s, v, "cloth.wear() `pockets`", &p, &n)) for (size_t i = 0; i < n; i++) { if (!is_text(p[i])) STOP("cloth.wear() `pockets` is names: %t", call_listed(s, POCKETS, COUNT(POCKETS))); ADD(trim.pockets, said(p[i])); }
    if (BAD) return WRONG_;
    for (size_t i = 0; i < trim.pockets.n; i++) {
        Text t = trim.pockets.p[i]; bool is = false; for (size_t j = 0; j < COUNT(POCKETS); j++) is |= recipe_is(t, POCKETS[j]);
        if (is) continue;
        const char *near = star_nearest(s, t, POCKETS, COUNT(POCKETS));
        if (near) STOP("no pocket is called %q; did you mean %s?", t, near);
        STOP("no pocket is called %q; there is %t", t, call_listed(s, POCKETS, COUNT(POCKETS)));
    }
    trim.collar = width(&tailor, "collar", 0.055, 0.2); trim.hood = recipe_is(hood, "down"); trim.cuffs = width(&tailor, "cuffs", recipe_is(kind, "coat") ? 0.085 : 0.05, 0.3); trim.band = width(&tailor, "band", 0.04, 0.3);
    trim.placket = width(&tailor, "placket", 0.032, 0.15); trim.flaps = flagged(&tailor, "flaps"); trim.lapels = width(&tailor, "lapels", 0.08, 0.2); trim.fly = flagged(&tailor, "fly"); trim.yoke = flagged(&tailor, "yoke"); trim.loops = flagged(&tailor, "loops");
    // The sleeves of a shirt that end by the elbow are long ones rolled up.
    if (recipe_is(kind, "shirt") && ends >= 0.3 && ends < 0.8 && !flag(&b, "plain", false) && fitted && !is_no(got(&b, "cuffs"))) { trim.rolled = true; trim.cuffs = most(trim.cuffs, 0.064); }
    Text fabric = text(&b, "fabric", k->fabric);
    if (BAD) return WRONG_;
    outfit(&b, &trim, kind, recipe_is(kind, "coat") || recipe_is(kind, "jacket") ? rank : NULL, fabric);
    if (BAD) return WRONG_;
    // A coat to be looked at is worn open, on the waistcoat under it.
    RRealOpt open = known ? at_all(k->open) : (RRealOpt){0};
    if (open.is && trim.faced && recipe_is(kind, "coat")) open.v = 0.09;
    open = some(&b, "open", open);
    if (!BAD && trim.lapels > 0. && !open.is) star_fail(s, "lapels fold back from an open front: give the %t open= as well", kind.n ? kind : T("garment"));
    RTextD2sList pieces = drawn(&b); RShapes on = {0};
    if (BAD) return WRONG_;
    // As far off and as coarse as on a person, cloth on a body under two thirds as tall would lie from its shin onto its foot. That there is no
    // body is said after what is wrong here.
    double tall_ = try_under(&b, &on) ? tall_of(&on) : 1., small = least(tall_ * 1.5, 1.), large = most((tall_ - 1.) * 1.1, 1.);          // on one of twice a man's height a coarser grid: it would have more points than there may be
    // A coat, however wide, is cut in to the waist and goes out from there: straight down from the chest whoever wears it is a post. A child's
    // clothes have no waist.
    if (recipe_is(kind, "coat")) fit.straight = least(fit.straight, 0.5);
    double child = within((0.82 - tall_) / 0.08, 0., 1.);
    fit.straight = fit.straight + (1. - fit.straight) * child;
    #define BETWEEN(n, usual, lo, hi) call_among(s, "cloth.wear() `" n "`", real(&b, n, usual), lo, hi)
    RWear w = {.on = {.is = SHAPE_SOLID}, .sleeve = call_among(s, "cloth.wear() `sleeve`", sleeve, 0., 1.), .cuts = cuts, .hold = hold, .hood = recipe_is(hood, "up"), .pieces = pieces, .vee = trim.lapels > 0., .open = open, .kind = kind};
    w.leg = BETWEEN("leg", k->leg, -0.3, 1.); w.neck = BETWEEN("neck", k->neck, -1., 1.); w.ease = BETWEEN("ease", ease * small, 0., 0.2); w.wide = BETWEEN("wide", wide, 0.7, 2.); w.long_ = BETWEEN("long", long_, 0.7, 2.);
    // A leather apron is cut flat; one of cloth is gathered into its band.
    RRealOpt skirt = known ? at_all(k->skirt) : (RRealOpt){0};
    if (recipe_is(kind, "apron")) { Text f = text(&b, "fabric", ""); if (recipe_is(f, "leather") || recipe_is(f, "suede")) skirt = (RRealOpt){true, 0.10}; }
    w.skirt = some(&b, "skirt", skirt);
    if (fitted) w.fit = NEW(RClothFit, fit);
    // Wet clothes stick to the skin.
    if (!has(&b, "ease")) w.ease *= 1. - 0.6 * flag_or(&b, "wet");
    v = got(&b, "torn");
    w.torn = !given(v) || is_no(v) ? 0. : is_yes(v) ? 0.5 : BETWEEN("torn", 0.5, 0., 1.);
    bool folds = has(&b, "folds");
    if (!fitted && folds && !BAD) star_fail(s, "folds= is for clothes that arms and legs bend in, and %q hangs by its own", kind);
    w.folds = fitted ? BETWEEN("folds", 1., 0., 3.) : 0.;
    if (BAD) return WRONG_;
    // A jacket's folds are larger than a shirt's, and a coat has twice the cloth.
    double step = small * large * (w.skirt.is ? 0.012 : w.open.is ? 0.011 : 0.010); RCloth c; const RGarmentTrim none = {0};
    if (!cloth(&b, (RCut){.is = CUT_WEAR, .wear = NEW(RWear, w)}, step, k->fabric, 2., &c)) return WRONG_;
    if (!recipe_same(recipe_way_RGarmentTrim(), &trim, &none)) {
        if (c.t <= 0.) STOP("collars, cuffs, pockets and plackets are sewn on cloth with a thickness: t= is above 0");
        c.trim = NEW(RGarmentTrim, trim);
    }
    return as_solid(s, c);
}

const Native call_CLOTHS[] = {TAKES("rect", do_rect), TAKES("sheet", do_sheet), TAKES("curtain", do_curtain), TAKES("hang", do_hang), TAKES("cape", do_cape), TAKES("tabard", do_tabard), TAKES("veil", do_veil), TAKES("scarf", do_scarf),
    TAKES("pillow", do_pillow), TAKES("cushion", do_cushion), TAKES("stuffed", do_stuffed), TAKES("over", do_over), TAKES("wear", do_wear)};
const size_t call_N_CLOTHS = COUNT(call_CLOTHS);

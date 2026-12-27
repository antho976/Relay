// src/star_sew.rs in C: `cloth.frill`, `cloth.skirt`, `cloth.puff`, `cloth.band`, `cloth.drape`: cloth sewn in folds along a line of a body or an
// edge of a garment (c/cloth/sew.h); what goes on a cloth of another material than it; and a strap round a body, `f.strap(..)`.
#include "call/clothes.h"
#include "cloth/sew.h"
#include "cloth/rows.h"

/// What each of them takes after its own. The other half of the words is of what is sewn on a garment, which knows who wears it.
#define FOLDED "on", "folds", "full", "wide", "sewn", "flare", "stand", "cut", "points", "deep", "tiers", "lap", "train", "slant", "head", "band", "up", "out", "uneven", "floor", "fabric", "t", "hem", "tris", "seed"
static const char *const FRILL[] = {"along", "h", FOLDED}, *const SKIRT[] = {"h", "along", FOLDED};
static const char *const EDGED[] = {"along", "h", "folds", "full", "wide", "sewn", "flare", "stand", "cut", "points", "deep", "tiers", "lap", "head", "band", "out", "uneven", "fabric", "t", "hem", "tris", "seed"};

/// What a call does when it does not say. full: below 0, as its folds have it.
typedef struct { double h; const char *folds; double flare, stand; const char *fabric; double head, band; const char *cut; double lap, full; } Usual;
static const Usual RUFFLE = {0.05, "gathered", 0.25, 35., "cotton", 0., 0., "straight", 0.3, -1.};

static bool there(Bound *b, const char *n) { return star_has(b, n) && has(b, n); }
static double ranged(Bound *b, const char *n, double usual, double lo, double hi) { return star_has(b, n) ? call_among(b->s, call_what(b, n), real(b, n, usual), lo, hi) : usual; }
static uint32_t counted(Bound *b, const char *n, uint32_t usual, uint32_t hi) { (void)ranged(b, n, usual, 1., hi); return star_has(b, n) ? count(b, n, usual, 1) : usual; }
static Text word_of(Bound *b, const char *n, const char *usual, const char *const *of, size_t many) {
    Star *s = b->s;
    if (!star_has(b, n)) return recipe_words(usual);
    Text v = text(b, n, usual);
    for (size_t i = 0; i < many; i++) if (recipe_is(v, of[i])) return v;
    const char *near = BAD ? NULL : star_nearest(s, v, of, many);
    if (near) star_fail(s, "%s knows no %q; did you mean %q?", call_what(b, n), v, recipe_words(near)); else star_fail(s, "%s knows no %q; there are %t", call_what(b, n), v, call_listed(s, of, many));
    return v;
}

/// The lines these places or this name are on a recipe's own bones, told at once where they are none (src/cloth/sew.rs `named`): how many, and
/// whether each closes.
typedef struct { size_t n; bool closes[64]; } Rings;
static bool a_bone(const RFigureRecipe *f, Text name) { for (size_t i = 0; i < f->bones.n; i++) if (recipe_alike(f->bones.p[i].name, name)) return true; return false; }
static void ring(Star *s, const RFigureRecipe *f, Text at, Rings *o) { CallLine l; if (!at.n || !memchr(at.p, '@', at.n)) at = SAY("%.*s@0", TX(at)); if (!BAD && call_line_at(s, &f->bones, at, &l)) o->closes[o->n++] = true; }
static Rings named(Star *s, const RFigureRecipe *f, const RTexts *along) {
    Rings o = {0};
    if (along->n != 1) { (void)call_drawn(s, f, along, false, "along="); o.n = 1; return o; }
    Text one = along->p[0], bone = one;
    for (size_t i = 0; i < one.n; i++) if (one.p[i] == ':' || one.p[i] == '+' || one.p[i] == '@') { bone.n = i; break; }
    // A bone there is one of on each side: both.
    if (!a_bone(f, bone) && a_bone(f, SAY("%.*s_l", TX(bone))) && a_bone(f, SAY("%.*s_r", TX(bone))) && !call_line_is_ring(one)) {
        for (int k = 0; k < 2; k++) ring(s, f, SAY("%.*s_%c%.*s", TX(bone), "lr"[k], (int)(one.n - bone.n), one.p + bone.n), &o);
        return o;
    }
    if (bone.n < one.n || a_bone(f, bone)) { ring(s, f, one, &o); return o; }
    CallLookeds l = {0};
    call_line_seams(s, f, along, &l);
    for (size_t i = 0; i < l.n && !BAD && o.n < COUNT(o.closes); i++) {
        const CallLooked *x = &l.p[i]; bool same = true;
        for (int k = 0; k < 6; k++) same &= fabs(x->p[0].c[k] - x->p[x->n - 1].c[k]) < 1e-4;
        o.closes[o.n++] = same;
    }
    return o;
}
/// The figure it is on, and the names of its line tried on that figure's own bones.
static RShape worn(Bound *b, const RTexts *along, const RTextOpt *to) {
    Star *s = b->s; Val v = got(b, "on"); RShape o = {0};
    if (!given(v)) star_fail(s, "say who wears it: %s is a Figure", call_what(b, "on"));
    if (BAD) return o;
    if (!call_as_body(s, v, &o)) star_fail(s, "%s is a Figure: it finds its place by the bones", call_what(b, "on"));
    if (BAD) return o;
    const RFigureRecipe *f = call_figure(s, v);
    // Of a body read from a file they are known once it is read.
    if (f && !f->base) { (void)named(s, f, along); if (to->is && !BAD) { RTexts one = {0}; ADD(one, to->v); (void)named(s, f, &one); } }
    return o;
}
/// Where it is sewn: a name, or places.
static RTexts along_of(Bound *b, const char *usual) {
    Star *s = b->s; RTexts o = {0}; const char *what = call_what(b, "along"); Val v = got(b, "along"); const Val *p; size_t n = 0;
    if (!given(v)) { if (*usual) ADD(o, recipe_words(usual)); else star_fail(s, "%s says where it is sewn: a seam of the body (\"waist\", \"neck\", \"cuff\"), a place it goes round (\"thigh:.3\"), or two places or more", what); return o; }
    if (is_text(v)) { ADD(o, said(v)); return o; }
    if (star_a_list(s, v, what, &p, &n)) for (size_t i = 0; i < n && !BAD; i++) { if (is_text(p[i])) ADD(o, said(p[i])); else star_fail(s, "%s is a name or a list of places on the body, not %v", what, p[i]); }
    return o;
}
static Val as_cloth(Star *s, RCloth c) { return call_solid(s, solid_of(s, (RSolid){.is = SOLID_CLOTH, .cloth = NEW(RCloth, c)})); }

/// The piece itself. `edge`: the garment it is sewn on, when it is not the body.
static Val sewn(Bound *b, RTexts along, const RShape *edge, RTextOpt to, double bulge, const Usual *u) {
    static const char *const PRESSED[] = {"knife", "box", "inverted", "accordion"}, *const FULL[] = {"knife", "box", "inverted", "accordion", "flat", "flounce", "draped"}; static const double MANY[] = {2.6, 2.2, 2.8, 1.8, 1., 1.9, 1.35};
    Star *s = b->s; const char *names[COUNT(cloth_FOLDS)]; bool pressed = false; double usual = 2.;
    if (BAD) return WRONG_;
    for (size_t i = 0; i < COUNT(names); i++) names[i] = cloth_FOLDS[i][0];
    Text folds = word_of(b, "folds", u->folds, names, COUNT(names)); double h = ranged(b, "h", u->h, 0.004, 4.);
    if (BAD) return WRONG_;
    for (size_t i = 0; i < COUNT(PRESSED); i++) pressed |= recipe_is(folds, PRESSED[i]);
    for (size_t i = 0; i < COUNT(FULL); i++) if (recipe_is(folds, FULL[i])) usual = MANY[i];
    double full = ranged(b, "full", u->full >= 0. ? u->full : usual, 1., 6.);
    if (!BAD && (recipe_is(folds, "box") || recipe_is(folds, "inverted")) && full > 2.95) star_fail(s, "%s is 2.95 at most in box pleats, whose folds meet behind them then, not %g; knife pleats may have more", call_what(b, "full"), full);
    uint32_t tiers = counted(b, "tiers", 1, 24);
    if (BAD) return WRONG_;
    Text cut = word_of(b, "cut", there(b, "points") || there(b, "deep") ? "points" : u->cut, cloth_HEMS, COUNT(cloth_HEMS)); double one = h / (double)tiers, lap = ranged(b, "lap", u->lap, 0., 3.); bool straight = recipe_is(cut, "straight");
    RSewing o = {.along = along, .edge = edge ? NEW(RShape, *edge) : NULL, .to = to, .folds = folds, .h = h, .full = full, .bulge = bulge, .hem = cut, .tiers = tiers, .lap = lap};
    o.head = ranged(b, "head", u->head, 0., 0.3); o.band = ranged(b, "band", u->band, 0., 0.5); o.wide = ranged(b, "wide", 0., 0., 1.); o.sewn = ranged(b, "sewn", pressed && h > 0.2 ? least(h * 0.2, 0.1) : 0., 0., 2.);
    o.flare = ranged(b, "flare", u->flare, -0.5, 4.); o.free = !there(b, "flare"); o.stand = ranged(b, "stand", u->stand, -30., 150.); o.up = star_has(b, "up") && flag(b, "up", false);
    o.points = straight ? 0 : counted(b, "points", 8, 400); o.deep = straight ? 0. : ranged(b, "deep", least(one * 0.35, 0.2), 0., one * (1. + lap) * 0.95);
    o.train = ranged(b, "train", 0., 0., 4.); o.slant = ranged(b, "slant", 0., -3., 3.); o.out = ranged(b, "out", 0., 0., 0.3); o.uneven = ranged(b, "uneven", pressed ? 0.35 : 0.6, 0., 1.);
    if (o.up && o.train != 0.) star_fail(s, "what goes up from its line has no train");
    Text name = text(b, "fabric", u->fabric);
    if (BAD) return WRONG_;
    const MatsFabric *of = mats_fabric(store(s)->m, name);
    if (!of) STOP("%t", mats_no_fabric(s, store(s)->m, name, call_say(s, "%s: ", call_what(b, "fabric"))));
    double t = ranged(b, "t", of->thick, 0., 0.02); RShapes on = {0};
    if (BAD) return WRONG_;
    const RClothFall *under = edge ? call_garb_fall(edge) : NULL;
    // On a garment it is on whoever wears that.
    if (!under) ADD(on, worn(b, &o.along, &o.to)); else if (under->cut.is == CUT_WEAR) ADD(on, under->cut.wear->on); else on = under->on;
    RRealOpt floor_ = {true, ranged(b, "floor", 0., -1e3, 1e3)}; uint32_t tris = (uint32_t)place(ranged(b, "tris", 0., 0., 2e6));
    RClothFall f = {.cut = {.is = CUT_SEWN, .sewn = NEW(RSewing, o)}, .fabric = of->is, .step = 0.01, .on = on, .floor = floor_, .seed = count(b, "seed", 1, 0), .gravity = 1., .gap = t / 2. + 0.0012, .least = t / 2., .layers = true};
    RCloth c = {.fall = f, .t = t, .hem = ranged(b, "hem", 0., 0., 0.1), .tris = tris};
    return BAD ? WRONG_ : as_cloth(s, c);
}

// ---- a strap: the stuffs it is of, each a part
const char *const call_STRAP[9] = {"along", "mat", "metal", "thread", "w", "thick", "buckle", "turn", "sewn"};
static bool contains(Text t, const char *w) { size_t n = strlen(w); for (size_t i = 0; i + n <= t.n; i++) if (!memcmp(t.p + i, w, n)) return true; return false; }
void call_strap(RFigureRecipe *f, Bound *b, RSpan at) {
    static const char *const LIMB[] = {"arm", "thigh", "calf", "leg", "hand", "wrist", "ankle", "knee", "elbow"};
    Star *s = b->s; RTexts along = along_of(b, ""); RShape body; Rings rings = {0}; bool from_to = false, side = false;
    if (BAD || !call_body_of(s, f, &body)) return;
    if (!f->base) rings = named(s, f, &along);
    for (size_t i = 0; i < rings.n; i++) from_to |= !rings.closes[i];
    double w = ranged(b, "w", 0.028, 0.006, 0.12), thick = ranged(b, "thick", within(w * 0.1, 0.0012, 0.003), 0.0005, 0.01);
    bool none = rings.n; for (size_t i = 0; i < rings.n; i++) none &= !rings.closes[i];
    if (has(b, "turn") && none) star_fail(s, "%s is where round a limb its buckle is: a strap from place to place has it near its first", call_what(b, "turn"));
    if (BAD) return;
    // On a limb to its outer side, else in front.
    for (size_t i = 0; i < COUNT(LIMB) && along.n == 1; i++) side |= contains(along.p[0], LIMB[i]);
    double turn = ranged(b, "turn", side ? 55. : 0., -180., 180.); bool buckle = flag(b, "buckle", true), stitched = flag(b, "sewn", true); Text mat = text(b, "mat", "");
    if (!BAD && !mat.n) star_fail(s, "strap() needs `mat`, the name of what it is of");
    Text thread = text(b, "thread", "Thread"), metal = text(b, "metal", "Metal");
    if (BAD) return;
    const MatsFabric *leather = mats_fabric(store(s)->m, T("leather")); const double t = 0.001;
    RSewing o = {.along = along, .folds = T("flat"), .h = w, .full = 1., .hem = T("straight"), .tiers = 1};
    RClothFall fall = {.cut = {.is = CUT_SEWN, .sewn = NEW(RSewing, o)}, .fabric = leather->is, .step = 0.01, .gravity = 1., .gap = t / 2. + 0.0008, .least = t / 2., .layers = true};
    ADD(fall.on, body);
    const struct { Text mat; bool is; } ALL[] = {{mat, true}, {metal, buckle || from_to}, {thread, stitched}};
    for (uint8_t i = 0; i < 3; i++) {
        if (!ALL[i].is) continue;
        RCloth c = {.fall = fall, .t = t}; const D3 no = {{0., 0., 0.}};
        c.extra = NEW(RExtra, (RExtra){.is = EXTRA_STRAP, .strap = {.part = i, .w = w, .thick = thick, .buckle = {buckle, buckle ? turn : 0.}, .sewn = stitched}});
        ADD(f->parts, (RWorn){.part = {.shape = solid_of(s, (RSolid){.is = SOLID_CLOTH, .cloth = NEW(RCloth, c)}), .mat = ALL[i].mat, .xf = xf_at(no, no), .uv = UV_KEPT, .uvscale = 1., .span = at}, .with = i > 0});
    }
}

// ---- what goes on a cloth of another material than it, worked out on it as it lies
static Val beside(Star *s, const RShape *of, const char *what, RExtra extra) {
    if (BAD) return WRONG_;
    const RCloth *c = of->is == SHAPE_SOLID && of->solid->is == SOLID_CLOTH ? of->solid->cloth : NULL;
    if (!c || c->cord.is || c->extra) STOP("%s() is for a cloth, cloth.wear(..) or cloth.skirt(..), before anything else is done to it", what);
    RCloth o = *c; o.extra = NEW(RExtra, extra);
    return as_cloth(s, o);
}
Val call_on_row(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "row", 1, "what", "along", "size", "n", "every", "up", "turn", "t");
    RShape me = call_shape(s, self, "row"); Val v = got(&b, "what"); RSewnRow o = {0};
    if (!given(v)) star_fail(s, "%s is a shape by name, its outline, or a solid", call_what(&b, "what"));
    if (BAD) return WRONG_;
    if (is_text(v)) { if (!cloth_shape(store(s)->m, said(v), &o.outline)) { RD2sList l = call_stamp_shape(s, said(v), "row()", call_say(s, ", %.*s", TX(call_listed(s, cloth_SHAPES, COUNT(cloth_SHAPES))))); if (l.n) o.outline = l.p[0]; } }
    else if (held(v, &call_SOLID)) o.solid = NEW(RShape, call_shape(s, v, "row"));
    else { o.outline = call_points2(s, v, call_what(&b, "what")); if (o.outline.n < 3) star_fail(s, "%s should be three points or more, from -1 to 1", call_what(&b, "what")); }
    if (has(&b, "every")) o.every = ranged(&b, "every", 0., 0.003, 5.);
    o.along = text(&b, "along", "hem"); o.size = ranged(&b, "size", 0.03, 0.003, 1.);
    if (has(&b, "n")) { o.n = count(&b, "n", 1, 1); if (o.n > 4000) o.n = 4000; }
    o.up = ranged(&b, "up", 0.012, -0.2, 3.); o.turn = real(&b, "turn", 0.); o.t = ranged(&b, "t", 0., 0., 0.03);
    return beside(s, &me, "row", (RExtra){.is = EXTRA_ROW, .row = NEW(RSewnRow, o)});
}
Val call_on_ribbon(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "ribbon", 0, "along", "w", "up", "t");
    RShape me = call_shape(s, self, "ribbon"); REdging o = {.along = text(&b, "along", "hem")};
    o.w = ranged(&b, "w", 0.012, 0.0015, 0.5); o.up = ranged(&b, "up", 0.006, 0., 3.); o.t = ranged(&b, "t", 0., 0., 0.02);
    return beside(s, &me, "ribbon", (RExtra){.is = EXTRA_RIBBON, .ribbon = o});
}
#define SEW_BOUND(called, names, required) UNUSED_; BOUND(b); if (!star_bind(s, &b, called, names, COUNT(names), required, a[0], a[1])) return WRONG_
Val call_on_frill(CALL_ARGS) {
    SEW_BOUND("frill", EDGED, 1);
    RShape me = call_shape(s, self, "frill");
    if (BAD) return WRONG_;
    if (!call_garb_fall(&me) || !call_garb_worn(&me)) STOP("frill() is for a garment, cloth.wear(..) or cloth.skirt(..); on a body it is cloth.frill(\"neck\", on=f)");
    return sewn(&b, along_of(&b, ""), &me, (RTextOpt){0}, 0., &RUFFLE);
}

CALL(do_frill) { SEW_BOUND("cloth.frill", FRILL, 1); return sewn(&b, along_of(&b, ""), NULL, (RTextOpt){0}, 0., &RUFFLE); }
CALL(do_skirt) {
    static const Usual U = {0.45, "knife", 0.4, 0., "cotton", 0., 0.03, "straight", 0.3, -1.};
    SEW_BOUND("cloth.skirt", SKIRT, 0);
    return sewn(&b, along_of(&b, "waist"), NULL, (RTextOpt){0}, 0., &U);
}
CALL(do_drape) {
    static const Usual U = {0.8, "draped", 0.2, 0., "silk", 0., 0., "points", 0.6, -1.};
    SEW_BOUND("cloth.drape", FRILL, 1);
    return sewn(&b, along_of(&b, ""), NULL, (RTextOpt){0}, 0., &U);
}
CALL(do_puff) {
    static const char *const PUFF[] = {"along", "to", "on", "bulge", "full", "wide", "out", "uneven", "folds", "fabric", "t", "tris", "seed"};
    SEW_BOUND("cloth.puff", PUFF, 0);
    RTexts l = along_of(&b, "armhole"); RTextOpt to = {true, text(&b, "to", "upperarm:.62")}; double bulge = ranged(&b, "bulge", 0., 0., 0.5);
    return sewn(&b, l, NULL, to, bulge, &RUFFLE);
}
CALL(do_band) {
    static const Usual U = {0.03, "flat", 0., 0., "cotton", 0., 0., "straight", 0.3, -1.};
    SEW_BOUND("cloth.band", FRILL, 1);
    return sewn(&b, along_of(&b, ""), NULL, (RTextOpt){0}, 0., &U);
}
const Native call_SEWS[] = {TAKES("frill", do_frill), TAKES("skirt", do_skirt), TAKES("drape", do_drape), TAKES("puff", do_puff), TAKES("band", do_band)};
const size_t call_N_SEWS = COUNT(call_SEWS);

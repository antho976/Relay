// Long bodies in a recipe (call/serpent.h). A figure gets its bones here, and a part for each stuff of it; what they look like c/serpent works out
// again wherever it is asked, from the few numbers said here.
#include "call/serpent.h"
#include "call/forged.h"
#include "serpent/serpent.h"

const char *const call_SERPENT[17] = {"kind", "length", "thick", "path", "up", "name", "parent", "head", "hood", "rattle", "suckers", "bones", "tris", "seed", "mat", "at", "turn"};
const char *const call_ROW[9] = {"name", "path", "bones", "r", "parent", "mat", "melt", "up", "tris"};
const char *const call_SERPENT_ACT[18] = {"act", "to", "path", "speed", "seconds", "row", "axis", "hold", "much", "high", "far", "r", "turns", "travel", "start", "end", "fade", "seed"};

/// Points, or places on the bones there are.
static D3s through(Star *s, const RFigureRecipe *f, Val v, const char *what, RTextOpt *first) {
    D3s o = {0}; const Val *p; size_t n = 0;
    if (!star_a_list(s, v, what, &p, &n)) return o;
    for (size_t i = 0; i < n && !BAD; i++) {
        if (!is_text(p[i])) { ADD(o, vec3(s, p[i], what)); continue; }
        CallLine l;
        if (!call_line_at(s, &f->bones, said(p[i]), &l)) return o;
        if (!i && first) { Text t = said(p[i]); size_t k = 0; while (k < t.n && t.p[k] != '+' && t.p[k] != ':' && t.p[k] != '@' && t.p[k] != '^') k++; *first = (RTextOpt){true, {t.p, k}}; }
        ADD(o, l.at);
    }
    if (!BAD && n < 2) star_fail(s, "%s goes through two points or more", what);
    double all = 0.;
    for (size_t i = 0; i + 1 < o.n; i++) { double d = 0.; for (int c = 0; c < 3; c++) d += (o.p[i + 1].c[c] - o.p[i].c[c]) * (o.p[i + 1].c[c] - o.p[i].c[c]); all += sqrt(d); }
    if (!BAD && !(all > 1e-4)) star_fail(s, "%s goes nowhere: its points are in one place", what);
    if (!BAD && !(all < 2000.)) star_fail(s, "%s is in metres: %g is how long it is", what, all);
    return o;
}
/// Degrees round X, then Y, then Z.
static D3 degrees(Quat q) {
    const double x = (double)q.c[0], y = (double)q.c[1], z = (double)q.c[2], w = (double)q.c[3], s = within(2. * (w * y - z * x), -1., 1.), to = 57.29577951308232;
    if (fabs(s) > 0.99999) return d3(0., s > 0. ? 90. : -90., (s > 0. ? -2. : 2.) * atan2(x, w) * to);
    return d3(atan2(2. * (w * x + y * z), 1. - 2. * (x * x + y * y)) * to, asin(s) * to, atan2(2. * (w * z + x * y), 1. - 2. * (y * y + z * z)) * to);
}
static bool there_is(const RFigureRecipe *f, Text name) { for (size_t i = 0; i < f->bones.n; i++) if (!f->bones.p[i].socket && recipe_alike(f->bones.p[i].name, name)) return true; return false; }
/// The bones of it, on `parent` or on a root of their own.
static bool boned(Star *s, RFigureRecipe *f, const RSerpent *r, RTextOpt parent, RSpan at, const char *what) {
    Mem work, *m = &work; bool good = true;
    if (!f->bones.n && !f->base) ADD(f->bones, (RBoneRecipe){.name = recipe_words("root"), .at = {.is = SPOT_AT}, .span = at});
    if (!parent.is) { if (!f->bones.n) { star_fail(s, "%s parent= says which bone of the base() it hangs on", what); return false; } parent = (RTextOpt){true, f->bones.p[0].name}; }
    else if (!f->base && !there_is(f, parent.v)) { star_fail(s, "%s `parent`: no bone named %q", what, parent.v); return false; }
    mem_open(m);
    const SerpentBones all = serpent_bones(m, r);
    for (size_t i = 0; i < all.n && good; i++) {
        const SerpentBone *x = &all.p[i]; const Text name = SAY("%s", x->name);
        if (there_is(f, name)) { star_fail(s, "%s: there is a bone %q already: say another name=", what, name); good = false; break; }
        ADD(f->bones, (RBoneRecipe){.name = name, .parent = x->on ? (RTextOpt){true, SAY("%s", x->on)} : parent, .at = {.is = SPOT_AT, .at = d3((double)x->at.c[0], (double)x->at.c[1], (double)x->at.c[2])}, .rot = degrees(x->turn), .span = at});
    }
    mem_close(m);
    return good;
}
static bool named(Star *s, Text n, const char *what) {
    bool good = n.n > 0 && n.n < 40 && !(n.p[0] >= '0' && n.p[0] <= '9');
    for (size_t i = 0; i < n.n && good; i++) good = (n.p[i] >= 'a' && n.p[i] <= 'z') || (n.p[i] >= 'A' && n.p[i] <= 'Z') || (n.p[i] >= '0' && n.p[i] <= '9') || n.p[i] == '_';
    if (!good) star_fail(s, "%s is what its bones are called after, \"tail\": letters, digits and _, not %q", what, n);
    return good;
}
static uint32_t tris(Bound *b, uint32_t usual) { return (uint32_t)within(forged_within(b, "tris", (double)usual, 60., 400000.), 60., 400000.); }        // refused, it is told all the same
static void pieces(Star *s, RFigureRecipe *f, const RSerpent *r, RTextOpt mat, RSpan at) {
    for (uint32_t i = 0; i < SERPENT_PIECES; i++) {
        const char *stuff = serpent_stuff(r, i); RWorn w = {.bone = {true, recipe_words("auto")}};
        if (!stuff) continue;
        const char *on = serpent_rides(store(s)->m, r, i);
        if (on) w.bone.v = recipe_words(on);
        w.part = (RPart){.mat = mat.is && i == SERPENT_SKIN ? mat.v : recipe_words(stuff), .xf = xf_scale(d3(1., 1., 1.)), .uv = UV_BOX, .uvscale = 1., .span = at};
        w.part.shape = solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_SERPENT, .serpent = {*r, i}})});
        ADD(f->parts, w);
    }
}
void call_serpent(RFigureRecipe *f, Bound *b, RSpan at) {
    Star *s = b->s; RSerpent r = {0}; const Text kind = text(b, "kind", ""); const char *all[SERPENT_KINDS - 1]; RTextOpt parent = {0};
    if (BAD) return;
    for (size_t i = 0; i + 1 < SERPENT_KINDS; i++) all[i] = serpent_KINDS[i].name;
    if (!call_word(s, kind, all, COUNT(all), "serpent() `kind`") || !serpent_usual(kind, &r)) return;
    const SerpentKind *k = serpent_kind(r.kind); const bool snake = k->form == SERPENT_SNAKE, slime = k->form == SERPENT_SLIME;
    r.name = text(b, "name", "body"); r.up = three(b, "up", r.up);
    const double long_ = has(b, "length") ? call_over_none(s, real(b, "length", 1.), "serpent() `length`") : k->long_;
    // Longer it is thicker too, unless said.
    r.thick = has(b, "thick") ? call_over_none(s, real(b, "thick", 1.), "serpent() `thick`") : k->thick * (slime ? long_ / k->long_ : pow(long_ / k->long_, .8));
    if (!BAD && !(long_ < 400.)) star_fail(s, "serpent() `length` is in metres: %g", long_);
    if (!BAD && !slime && !(r.thick < long_ * .5)) star_fail(s, "serpent() `thick` is how wide it is, in metres: %g is half its length or more", r.thick);
    if (!BAD && !(r.thick > 1e-4)) star_fail(s, "serpent() `thick` is in metres: %g", r.thick);
    r.head = forged_within(b, "head", 1., snake ? .5 : 0., 2.5); r.hood = forged_within(b, "hood", r.hood, 0., 2.); r.rattle = forged_within(b, "rattle", r.rattle, 0., 2.5);
    r.suckers = count(b, "suckers", r.suckers, 0); r.bones = count(b, "bones", r.bones, 3); r.tris = tris(b, r.tris); r.seed = call_seeded(b);
    if (r.bones > 120) star_fail(s, "serpent() `bones` is 120 at most, not %i", (int64_t)r.bones);
    if (r.suckers > 4) star_fail(s, "serpent() `suckers` is rows of them, 4 at most, not %i", (int64_t)r.suckers);
    if (BAD || !named(s, r.name, "serpent() `name`")) return;
    static const char *const OF[3] = {"hood", "rattle", "suckers"}; const bool may[3] = {snake, snake, k->form == SERPENT_TENTACLE};
    for (int i = 0; i < 3; i++) if (has(b, OF[i]) && !may[i]) { star_fail(s, "serpent() `%s` is for a %s, not a %s", OF[i], i < 2 ? "snake" : "tentacle", k->name); return; }
    if (has(b, "path")) {
        if (has(b, "length")) { star_fail(s, "serpent(): path= says how long it is: leave out length="); return; }
        if (slime) { star_fail(s, "serpent(): a slime has no path=: length= is how high it is, thick= how wide"); return; }
        r.line = through(s, f, got(b, "path"), "serpent() `path`", &parent);
        double far = 0.;
        for (size_t i = 0; i + 1 < r.line.n; i++) { double d = 0.; for (int c = 0; c < 3; c++) d += (r.line.p[i + 1].c[c] - r.line.p[i].c[c]) * (r.line.p[i + 1].c[c] - r.line.p[i].c[c]); far += sqrt(d); }
        if (!has(b, "thick")) r.thick = k->thick * pow(far / k->long_, .8);
        if (!BAD && !(r.thick < far * .5)) star_fail(s, "serpent() `thick` is %g and path= only %g long", r.thick, far);
    } else {
        serpent_laid(store(s)->m, &r, long_);
        const D3 to = three(b, "at", d3(0., 0., 0.)); const double turn = real(b, "turn", 0.) * 0.017453292519943295, c = cos(turn), n = sin(turn);
        for (size_t i = 0; i < r.line.n; i++) { D3 p = r.line.p[i]; r.line.p[i] = d3(p.c[0] * c - p.c[1] * n + to.c[0], p.c[0] * n + p.c[1] * c + to.c[1], p.c[2] + to.c[2]); }
        r.up = d3(r.up.c[0] * c - r.up.c[1] * n, r.up.c[0] * n + r.up.c[1] * c, r.up.c[2]);
    }
    if (has(b, "parent")) parent = maybe_text(b, "parent");
    if (BAD || !boned(s, f, &r, parent, at, "serpent()")) return;
    pieces(s, f, &r, maybe_text(b, "mat"), at);
    // Of many arms the suckers alone are as many pieces as the farthest lod has room for, and the arms went: such a one has two.
    size_t arms = 0; for (size_t i = 0; i < f->parts.n; i++) { const RSerpentPiece *p = serpent_of(&f->parts.p[i].part.shape); arms += p && p->piece == SERPENT_SUCKERS; }
    if (arms == 3 && f->done && f->done->lods.n == 3 && f->done->lods.p[2] == 0.08) f->done->lods.n = 2;
    if (!f->done && f->parts.n && !f->human && !f->beast) { RFinish o = {.ao = 0.1, .sharp = 60.}; ADD(o.lods, 0.5); ADD(o.lods, 0.22); ADD(o.lods, 0.08); f->done = NEW(RFinish, o); }
}
void call_row(RFigureRecipe *f, Bound *b, RSpan at) {
    Star *s = b->s; RSerpent r = {0}; RTextOpt parent = {0}; const RTextOpt mat = maybe_text(b, "mat"); const bool melt = has(b, "melt");
    if (!serpent_usual(recipe_words("row"), &r)) give_up("a row of no kind");
    r.name = text(b, "name", ""); r.up = three(b, "up", r.up); r.bones = count(b, "bones", 8, 2); r.tris = tris(b, r.tris);
    if (!BAD && r.bones > 200) star_fail(s, "row() `bones` is 200 at most, not %i", (int64_t)r.bones);
    if (BAD || !named(s, r.name, "row() `name`")) return;
    const Val v = got(b, "r");
    if (given(v)) {
        if (numeric(v)) { const double x = call_over_none(s, num(s, v, "row() `r`"), "row() `r`"); ADD(r.radii, ((D2){{0., x}})); ADD(r.radii, ((D2){{1., x}})); }
        else {
            const Val *p; size_t n = 0;
            if (!star_a_list(s, v, "row() `r`", &p, &n)) return;
            if (n < 2) { star_fail(s, "row() `r` is half as thick, in metres: one number, (at its start, at its end), or more, evenly along it"); return; }
            for (size_t i = 0; i < n && !BAD; i++) ADD(r.radii, ((D2){{(double)i / (double)(n - 1), call_over_none(s, num(s, p[i], "row() `r`"), "row() `r`")}}));
        }
    }
    if (BAD) return;
    r.thick = 0.;
    for (size_t i = 0; i < r.radii.n; i++) r.thick = most(r.thick, 2. * r.radii.p[i].c[1]);
    if ((mat.is || melt) && !r.radii.n) { star_fail(s, "row(): %s= needs r=, half as thick", mat.is ? "mat" : "melt"); return; }
    if (!has(b, "path")) { star_fail(s, "row() needs path=, the points it goes through"); return; }
    r.line = through(s, f, got(b, "path"), "row() `path`", &parent);
    if (has(b, "parent")) parent = maybe_text(b, "parent");
    if (BAD || !boned(s, f, &r, parent, at, "row()") || !r.radii.n) return;
    if (!melt) { if (!mat.is) { star_fail(s, "row(): r= is for mat=, a skin of its own, or melt=, part of the body's: which of the two?"); return; } pieces(s, f, &r, mat, at); return; }
    // Bars along it, two to a bone. Only the first melts into the body: one end as thick as the next begins needs no more, and where bars melt they swell.
    const double soft = real_above(b, "melt", 0.02, 0.); Mem work, *m = &work;
    mem_open(m);
    const SerpentMade x = serpent_made(m, &r); const size_t n = r.bones;
    for (size_t i = 0; i < n * 2 && !BAD; i++) {
        const float from = x.trunk * (float)i / (float)(n * 2), to = x.trunk * (float)(i + 1) / (float)(n * 2); const V3 a = serpent_on(&x.line, from).at, c = serpent_on(&x.line, to).at;
        RSpot *end = NEW(RSpot, (RSpot){.is = SPOT_AT, .at = wide(c)});
        ADD(f->lumps, (RLumpRecipe){.bone = {true, SAY("%.*s_%02zu", TX(r.name), i / 2 + 1)}, .a = {.is = SPOT_AT, .at = wide(a)}, .b = end, .r = d3((double)serpent_thick(&x, from), (double)serpent_thick(&x, to), 0.), .melt = i ? soft * .14 : soft, .mat = mat, .row = true, .span = at});
    }
    mem_close(m);
}

// ---- a clip's
/// The rows of bones there are: name_01 on.
static bool a_row(const RFigureRecipe *f, Text name) {
    for (size_t i = 0; i < f->bones.n; i++) { const Text t = f->bones.p[i].name; if (t.n > name.n + 1 && !memcmp(t.p, name.p, name.n) && t.p[name.n] == '_') { size_t k = name.n + 1; while (k < t.n && t.p[k] >= '0' && t.p[k] <= '9') k++; if (k == t.n) return true; } }
    return f->base != NULL;
}
static RRealOpt some(Bound *b, const char *n, double lo, double hi) { return has(b, n) ? (RRealOpt){true, forged_within(b, n, 1., lo, hi)} : (RRealOpt){0}; }
bool call_serpent_act(const RFigureRecipe *f, Bound *b, RSerpentAct *out) {
    Star *s = b->s; const Text what = text(b, "act", ""); size_t many = 0; RSerpentAct a = {.axis = {{0., 0., 0.}}};
    if (BAD) return false;
    while (serpent_ACTS[many]) many++;
    if (!call_word(s, what, serpent_ACTS, many, "clip.serpent() `act`")) return false;
    a.what = what;
    // The first of the figure's own, unless it says which.
    Text row = {0};
    for (size_t i = 0; i < f->parts.n && !row.n; i++) { const RSerpentPiece *p = serpent_of(&f->parts.p[i].part.shape); if (p) row = p->of.name; }
    if (!row.n && a_row(f, recipe_words("tail"))) row = recipe_words("tail");
    a.row = text(b, "row", row.n ? call_ended(s, row) : "");
    if (BAD) return false;
    if (!a.row.n) { star_fail(s, "clip.serpent(): row= says which bones: \"tail\" for tail_01, tail_02 .."); return false; }
    if (!a_row(f, a.row)) { star_fail(s, "clip.serpent() `row`: %t has no bones %q, %q ..", f->name, SAY("%.*s_01", TX(a.row)), SAY("%.*s_02", TX(a.row))); return false; }
    if (has(b, "to")) a.to = NEW(RSpot, call_spot(s, got(b, "to"), "clip.serpent() `to`"));
    if (has(b, "path")) { a.path = call_points3(s, got(b, "path"), "clip.serpent() `path`"); if (!BAD && a.path.n < 2) star_fail(s, "clip.serpent() `path` goes through two points or more"); }
    a.axis = three(b, "axis", d3(0., 0., 1.));
    a.speed = some(b, "speed", 0.001, 100.); a.seconds = some(b, "seconds", 0.05, 600.); a.hold = forged_within(b, "hold", 0., 0., 600.); a.much = forged_within(b, "much", 1., 0., 3.);
    a.high = some(b, "high", 0., 500.); a.far = some(b, "far", 0.0001, 500.); a.r = some(b, "r", 0.0001, 100.); a.turns = forged_within(b, "turns", 0., -20., 20.); a.travel = flag(b, "travel", false);
    a.end = some(b, "end", 0., 600.); a.fade = forged_within(b, "fade", 0.25, 0., 10.); a.seed = call_seeded(b);
    a.from = forged_within(b, "start", 0., 0., 600.);
    *out = a;
    return !BAD;
}

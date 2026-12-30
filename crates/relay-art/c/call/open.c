// What is ready taken apart: take(), put() and change() of a figure and of a kit (c/open makes it).
#include "call/figure.h"
#include "other/blake3/blake3.h"
#include <stdlib.h>

#define OWN(list) do { __auto_type l_ = &(list); __auto_type was_ = *l_; l_->p = NULL; l_->n = l_->cap = 0; for (size_t i_ = 0; i_ < was_.n; i_++) ADD(*l_, was_.p[i_]); } while (0)

// ---- what is meant
/// `within`: two corners, in whatever order.
static D3s corners(Bound *b) {
    Star *s = b->s; D3s o = {0};
    if (!has(b, "within")) return o;
    o = call_points3(s, got(b, "within"), call_what(b, "within"));
    if (!BAD && o.n != 2) star_fail(s, "%s is two corners of a box, ((-.2, -1, .4), (.2, -.5, 1)), not %i places", call_what(b, "within"), (int64_t)o.n);
    for (int k = 0; !BAD && k < 3; k++) if (!(fabs(o.p[0].c[k] - o.p[1].c[k]) > 1e-6)) star_fail(s, "%s: the box has no width along %s", call_what(b, "within"), k == 0 ? "x" : k == 1 ? "y" : "z");
    return o;
}
static ROpenWhat meant(Bound *b, bool nearest) {
    Star *s = b->s; ROpenWhat o = {.names = call_names(b, "what"), .within = corners(b)};
    if (has(b, "at")) o.at = (RD3Opt){true, vec3(s, got(b, "at"), call_what(b, "at"))};
    if (has(b, "r")) o.r = call_over_none(s, real(b, "r", 0.), call_what(b, "r"));
    if (BAD) return o;
    if (o.at.is && !has(b, "r") && !nearest) star_fail(s, "%s is the middle of a ball: say r=, how far from there, in metres", call_what(b, "at"));
    else if (has(b, "r") && !o.at.is) star_fail(s, "%s goes with at=(x, y, z)", call_what(b, "r"));
    else if (o.at.is && o.within.n) star_fail(s, "take(): a box, within=, or a ball, at= and r=, not both");
    else if (!o.names.n && !o.at.is && !o.within.n) star_fail(s, "take() does not know what to take: a name%s, or a place, within=((x, y, z), (x, y, z)) or at=(x, y, z), r=", nearest ? " of pieces()" : ": a bone, with all that hangs on it, or a material");
    return o;
}

// ---- a kit, or a solid as one
/// One piece of what a kit is of: which of its parts, and which of that part's, the largest first.
typedef struct { Text name; size_t part; uint32_t rank; D3 lo, hi; bool gone; } Loose;
typedef struct { CallPart is; bool blind, cut; Ids gone; size_t pieces; } Whole;        // blind: a file, which is read once the recipe has run; cut: some of it went by a box or a ball
/// A kit's pieces as they were when it was first asked, so that each keeps its name whatever else is taken.
struct CallApart { struct { Loose *p; size_t n, cap; } pieces; struct { Whole *p; size_t n, cap; } parts; Text last; };
static int by_large(const void *a, const void *b) {
    const Loose *x = a, *y = b; const double p = dlen(dsub(x->hi, x->lo)), q = dlen(dsub(y->hi, y->lo));
    if (fabs(p - q) > 1e-4 * (p + q)) return p > q ? -1 : 1;
    for (int k = 0; k < 3; k++) { const double u = x->lo.c[k] + x->hi.c[k], v = y->lo.c[k] + y->hi.c[k]; if (fabs(u - v) > 1e-3 * (p + q)) return u < v ? -1 : 1; }
    return x->part != y->part ? (x->part < y->part ? -1 : 1) : (x->rank > y->rank) - (x->rank < y->rank);
}
/// The pieces of the parts from `first` on, with the names they go by.
static void looked(Star *s, struct CallApart *k, size_t first) {
    const size_t from = k->pieces.n;
    for (size_t i = first; i < k->parts.n && !BAD; i++) {
        Whole *w = &AT(k->parts, i); RTexts files = {0}; D3s lo = {0}, hi = {0};
        recipe_files(store(s)->m, &w->is.shape, &files);
        w->blind = files.n || !store(s)->help->shells;
        if (w->blind) continue;
        if (!store(s)->help->shells(s, &w->is.shape, &lo, &hi)) return;
        w->pieces = lo.n;
        for (size_t j = 0; j < lo.n; j++) ADD(k->pieces, ((Loose){.part = i, .rank = (uint32_t)j, .lo = lo.p[j], .hi = AT(hi, j)}));
    }
    if (k->pieces.n > from) qsort(k->pieces.p + from, k->pieces.n - from, sizeof *k->pieces.p, by_large);
    for (size_t i = from; i < k->pieces.n; i++) {
        Loose *x = &k->pieces.p[i]; const Text of = AT(k->parts, x->part).is.name; size_t n = 1;
        for (size_t j = 0; j < i; j++) n += recipe_alike(AT(k->parts, k->pieces.p[j].part).is.name, of);
        x->name = recipe_words(call_say(s, "%.*s_%zu", (int)of.n, of.p, n));
    }
}
static CallKit *kit_of(Star *s, Val self) {
    CallKit *k = self.host->of;
    if (k->apart) return k;
    k->apart = NEW(struct CallApart, (struct CallApart){.last = k->parts.n ? k->parts.p[0].name : T("")});
    for (size_t i = 0; i < k->parts.n; i++) ADD(k->apart->parts, (Whole){.is = k->parts.p[i]});
    looked(s, k->apart, 0);
    return k;
}
static RShape pieces_of(Star *s, const RShape *of, const Ids *which, const ROpenWhat *w, bool rest) {
    ROpenPieces o = {.of = *of, .which = *which, .rest = rest};
    OWN(o.which);                                         // more goes to the kit's own list
    if (w) { o.within = w->within; o.at = w->at; o.r = w->r; }
    return solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_PIECES, .pieces = o})});
}
/// What there is of it now, for who puts it down.
static void as_left(Star *s, CallKit *k) {
    CallParts now = {0};
    for (size_t i = 0; i < k->apart->parts.n; i++) {
        const Whole *w = &k->apart->parts.p[i];
        if (!w->blind && w->gone.n >= w->pieces) continue;
        ADD(now, (CallPart){w->is.name, w->gone.n ? pieces_of(s, &w->is.shape, &w->gone, NULL, true) : w->is.shape});
    }
    k->parts = now;
}
static Text some_names(Star *s, const struct CallApart *k) {
    Bytes b = {0}; Mem *m = store(s)->m; size_t n = 0;
    for (size_t i = 0; i < k->pieces.n; i++) { if (k->pieces.p[i].gone) continue; if (n++ == 12) { bytes_put(m, &b, " ..", 3); break; } if (n > 1) bytes_put(m, &b, ", ", 2); bytes_put(m, &b, k->pieces.p[i].name.p, k->pieces.p[i].name.n); }
    return (Text){(const char *)b.p, b.n};
}
static double off(const Loose *x, D3 at) { double d = 0.; for (int k = 0; k < 3; k++) { const double o = most(most(x->lo.c[k] - at.c[k], at.c[k] - x->hi.c[k]), 0.); d += o * o; } return d; }
/// "Wood_3" of a file, whose pieces are counted only once it is read: which part, and which piece of it.
static bool counted(const struct CallApart *k, Text name, size_t *part, uint32_t *rank) {
    for (size_t i = 0; i < k->parts.n; i++) {
        const Whole *w = &k->parts.p[i]; const Text of = w->is.name; uint32_t n = 0; size_t c = of.n + 1;
        if (!w->blind || name.n < of.n + 2 || memcmp(name.p, of.p, of.n) || name.p[of.n] != '_') continue;
        while (c < name.n && name.p[c] >= '0' && name.p[c] <= '9' && n < 1000000) n = n * 10 + (uint32_t)(name.p[c++] - '0');
        if (c == name.n && n) { *part = i; *rank = n - 1; return true; }
    }
    return false;
}
static const char *const KIT_TAKE[] = {"what", "within", "at", "r"};
/// A piece named twice goes once: it is counted, and one too many would be all there are.
static void named(Star *s, Ids *of, uint32_t rank) { for (size_t i = 0; i < of->n; i++) if (of->p[i] == rank) return; ADD(*of, rank); }
/// Out of the kit, as solids by their stuffs.
static CallKit out_of(Star *s, CallKit *k, Bound *b) {
    ROpenWhat w = meant(b, true); struct CallApart *a = k->apart; CallLots lots = {0}; const bool cut = w.within.n || (w.at.is && w.r > 0.); struct { Ids *p; size_t n, cap; } which = {0}; Flags some = {0}, stuff = {0};
    if (BAD) return (CallKit){0};
    SIZED(store(s)->m, which, a->parts.n); SIZED(store(s)->m, some, a->parts.n); SIZED(store(s)->m, stuff, a->parts.n);
    for (size_t i = 0; i < a->parts.n; i++) { which.p[i] = (Ids){0}; some.p[i] = !w.names.n && cut; stuff.p[i] = 0; }
    for (size_t i = 0; i < w.names.n; i++) {
        const Text is = w.names.p[i]; bool found = false; size_t part; uint32_t rank;
        for (size_t j = 0; j < a->pieces.n; j++) if (recipe_alike(a->pieces.p[j].name, is) && !a->pieces.p[j].gone) { named(s, &AT(which, a->pieces.p[j].part), a->pieces.p[j].rank); some.p[a->pieces.p[j].part] = 1; found = true; }
        // All of one stuff.
        for (size_t j = 0; j < a->parts.n && !found; j++) for (size_t l = j; l < a->parts.n; l++) if (recipe_alike(a->parts.p[l].is.name, is)) { some.p[l] = stuff.p[l] = 1; found = true; }
        if (!found && counted(a, is, &part, &rank)) { named(s, &AT(which, part), rank); some.p[part] = 1; found = true; }
        if (found) continue;
        const Text all = some_names(s, a);
        if (all.n) star_fail(s, "take(): it has no piece %q; it has %t; pieces() says where each is", is, all); else star_fail(s, "take(): it has no piece %q; it is of %t", is, call_kit_names(s, k));
        return (CallKit){0};
    }
    if (w.at.is && !cut) {
        double far = HUGE_VAL, large = HUGE_VAL; const Loose *best = NULL; size_t blind = SIZE_MAX;
        for (size_t i = 0; i < a->pieces.n; i++) { const Loose *x = &a->pieces.p[i]; const double d = off(x, w.at.v), z = dlen(dsub(x->hi, x->lo)); if (!x->gone && (d < far - 1e-12 || (d <= far && z < large))) { far = d; large = z; best = x; } }
        for (size_t i = 0; i < a->parts.n; i++) if (a->parts.p[i].blind) blind = i;
        if (best) { named(s, &AT(which, best->part), best->rank); some.p[best->part] = 1; }
        else if (blind != SIZE_MAX) some.p[blind] = 1;
        else { star_fail(s, "take(): there is nothing left of it"); return (CallKit){0}; }
    }
    // Those there are now: what a cut leaves is put behind them.
    for (size_t i = 0, n = a->parts.n; i < n; i++) {
        Whole *p = &AT(a->parts, i); Ids *of = &AT(which, i);
        if (!AT(some, i)) continue;
        if (AT(stuff, i)) of->n = 0;                     // all of it: a piece of it named beside takes nothing off that
        const bool all = !of->n && !cut && !(w.at.is && p->blind);
        if (cut && !p->blind) {
            // Only of what comes into it.
            bool meets = false, whole = true;
            for (size_t j = 0; j < a->pieces.n; j++) {
                const Loose *x = &a->pieces.p[j]; bool mine = !of->n, in = true, holds = true;
                for (size_t l = 0; l < of->n; l++) mine |= of->p[l] == x->rank;
                if (x->part != i || x->gone || !mine) continue;
                if (w.at.is) { in = off(x, w.at.v) < w.r * w.r; for (int c = 0; c < 8; c++) holds &= dlen(dsub(d3(c & 1 ? x->lo.c[0] : x->hi.c[0], c & 2 ? x->lo.c[1] : x->hi.c[1], c & 4 ? x->lo.c[2] : x->hi.c[2]), w.at.v)) < w.r; }
                else for (int k_ = 0; k_ < 3; k_++) { const double lo = least(w.within.p[0].c[k_], w.within.p[1].c[k_]), hi = most(w.within.p[0].c[k_], w.within.p[1].c[k_]); in &= x->lo.c[k_] < hi && x->hi.c[k_] > lo; holds &= x->lo.c[k_] >= lo && x->hi.c[k_] <= hi; }
                meets |= in; whole &= holds;
            }
            if (!meets) continue;
            if (whole && !of->n) { call_lot(s, &lots, p->is.name, p->gone.n ? pieces_of(s, &p->is.shape, &p->gone, NULL, true) : p->is.shape); p->blind = false; p->pieces = 0; for (size_t j = 0; j < a->pieces.n; j++) if (a->pieces.p[j].part == i) a->pieces.p[j].gone = true; continue; }
        }
        if (all) {
            call_lot(s, &lots, p->is.name, p->gone.n ? pieces_of(s, &p->is.shape, &p->gone, NULL, true) : p->is.shape);
            p->blind = false; p->pieces = 0;
            for (size_t j = 0; j < a->pieces.n; j++) if (a->pieces.p[j].part == i) a->pieces.p[j].gone = true;
        } else if (!cut && of->n) {
            call_lot(s, &lots, p->is.name, pieces_of(s, &p->is.shape, of, NULL, false));
            for (size_t j = 0; j < of->n; j++) { ADD(p->gone, of->p[j]); for (size_t l = 0; l < a->pieces.n; l++) if (a->pieces.p[l].part == i && a->pieces.p[l].rank == of->p[j]) a->pieces.p[l].gone = true; }
        } else {
            // A cut makes other pieces of it, which are counted anew.
            const RShape was = p->gone.n ? pieces_of(s, &p->is.shape, &p->gone, NULL, true) : p->is.shape; Ids now = {0};
            for (size_t j = 0; j < of->n; j++) { uint32_t r = of->p[j]; for (size_t l = 0; l < p->gone.n; l++) r -= p->gone.p[l] < of->p[j]; ADD(now, r); }
            call_lot(s, &lots, p->is.name, pieces_of(s, &was, &now, &w, false));
            const CallPart left = {p->is.name, pieces_of(s, &was, &now, &w, true)};
            for (size_t j = 0; j < a->pieces.n; j++) if (a->pieces.p[j].part == i) a->pieces.p[j].gone = true;
            p->blind = false; p->pieces = 0;
            ADD(a->parts, (Whole){.is = left});
            looked(s, a, a->parts.n - 1);
        }
    }
    if (BAD) return (CallKit){0};
    if (!lots.n) { star_fail(s, "take(): there is nothing of it at that place"); return (CallKit){0}; }
    a->last = lots.p[0].name;
    as_left(s, k);
    return call_joined(s, &lots);
}
static Val handed(Star *s, CallKit k) { return BAD ? WRONG_ : k.parts.n == 1 ? call_solid(s, k.parts.p[0].shape) : call_kit(s, k); }
Val call_kit_take(CALL_ARGS) { UNUSED_; BOUND(b); if (!star_bind(s, &b, "take", KIT_TAKE, COUNT(KIT_TAKE), 0, a[0], a[1])) return WRONG_; CallKit *k = kit_of(s, self); return BAD ? WRONG_ : handed(s, out_of(s, k, &b)); }
static void put_in(Star *s, CallKit *k, Val v, Text mat, const char *call) {
    const CallKit *more = held(v, &call_KIT);
    const size_t first = k->apart->parts.n;
    if (more) for (size_t i = 0; i < more->parts.n; i++) ADD(k->apart->parts, (Whole){.is = more->parts.p[i]});
    else { const RShape is = call_shape(s, v, call); if (!BAD) ADD(k->apart->parts, (Whole){.is = {mat, is}}); }
    looked(s, k->apart, first);
    if (!BAD) as_left(s, k);
}
static const char *const KIT_PUT[] = {"solid", "mat"}, *const KIT_CHANGE[] = {"what", "by", "within", "at", "r"};
Val call_kit_put(CALL_ARGS) {
    UNUSED_; BOUND(b);
    if (!star_bind(s, &b, "put", KIT_PUT, COUNT(KIT_PUT), 1, a[0], a[1])) return WRONG_;
    CallKit *k = kit_of(s, self); const Text mat = has(&b, "mat") ? text(&b, "mat", "") : BAD ? T("") : k->apart->last;
    if (!BAD) put_in(s, k, got(&b, "solid"), mat, "put()");
    return BAD ? WRONG_ : star_none();
}
Val call_kit_change(CALL_ARGS) {
    UNUSED_; BOUND(b);
    if (!star_bind(s, &b, "change", KIT_CHANGE, COUNT(KIT_CHANGE), 2, a[0], a[1])) return WRONG_;
    CallKit *k = kit_of(s, self);
    if (BAD) return WRONG_;
    const Val was = handed(s, out_of(s, k, &b));
    if (BAD) return WRONG_;
    const Text mat = k->apart->last; const Val now = star_call(s, got(&b, "by"), &was, 1);
    if (!BAD && now.kind == V_NONE) STOP("change() `by` gives back what became of the part: lambda s: s.move(at=(0, 0, .1))");
    if (!BAD) put_in(s, k, now, mat, "change() `by`");
    return BAD ? WRONG_ : star_none();
}
/// What there is of it still: a name for each piece, with its middle and how large it is.
Val call_kit_pieces(CALL_ARGS) {
    UNUSED_;
    const CallKit *k = kit_of(s, self); const Val o = star_dict(s);
    if (BAD) return WRONG_;
    // To a tenth of a millimetre: they are read.
    #define FOUR(x) star_num(round((x) * 1e4) / 1e4)
    #define THREE(v) star_tuple(s, (const Val[]){FOUR((v).c[0]), FOUR((v).c[1]), FOUR((v).c[2])}, 3)
    for (size_t i = 0; i < k->apart->pieces.n && !BAD; i++) {
        const Loose *x = &k->apart->pieces.p[i]; const Val is = star_dict(s);
        if (x->gone) continue;
        star_put(s, is, star_text(s, T("at")), THREE(dmul(dadd(x->lo, x->hi), 0.5)));
        star_put(s, is, star_text(s, T("size")), THREE(dsub(x->hi, x->lo)));
        star_put(s, o, star_text(s, x->name), is);
    }
    #undef THREE
    #undef FOUR
    return BAD ? WRONG_ : o;
}

// ---- a figure
/// A figure as it is said so far, so that nothing said after is in it; without what only goes in once it is whole.
static ROpenWhole as_it_is(Star *s, const RFigureRecipe *f) {
    RFigureRecipe *r = NEW(RFigureRecipe, *f); ROpenWhole o = {.made = r}; blake3_hasher h; Mem *m = store(s)->m;
    r->clips = (RClipRecipes){0}; r->blend = (__typeof__(r->blend)){0}; r->sets = (RMoveSets){0};
    if (r->human) { RHumanRecipe *x = NEW(RHumanRecipe, *r->human); OWN(x->fat); OWN(x->shapes); r->human = x; }
    if (r->beast) { RBeastRecipe *x = NEW(RBeastRecipe, *r->beast); OWN(x->shapes); r->beast = x; }
    if (r->done) r->done = NEW(RFinish, *r->done);
    OWN(r->bones); OWN(r->lumps); OWN(r->parts); OWN(r->clothes); OWN(r->panels); OWN(r->plates); OWN(r->shoes); OWN(r->gloves); OWN(r->grooms); OWN(r->faces); OWN(r->hides); OWN(r->stains); OWN(r->inks);
    OWN(r->grafts); OWN(r->hung); OWN(r->stuffs); OWN(r->holds); OWN(r->opens);
    blake3_hasher_init(&h);
    // Its JSON leaves out what no body asks for, but who puts this on another figure sees it.
    const struct { const Way *w; const void *of; } ALL[] = {{recipe_way_RFigureRecipe(), r}, {recipe_way_RGroomRecipes(), &r->grooms}, {recipe_way_RHideRecipes(), &r->hides}, {recipe_way_RStainRecipes(), &r->stains}, {recipe_way_RInkRecipes(), &r->inks}};
    for (size_t i = 0; i < COUNT(ALL); i++) { JsonOut j = json_out(m, false); recipe_json_unplaced(&j, ALL[i].w, ALL[i].of); blake3_hasher_update(&h, j.to.p, j.to.n); }
    blake3_hasher_finalize(&h, o.key, sizeof o.key);
    return o;
}
/// The files a figure reads.
static RTexts files_of(Star *s, const RFigureRecipe *f) {
    const RSolid body = {.is = SOLID_BODY, .body = (RFigureRecipe *)(uintptr_t)f}; const RShape of = {.is = SHAPE_SOLID, .solid = (RSolid *)(uintptr_t)&body}; RTexts o = {0};
    recipe_files(store(s)->m, &of, &o);
    return o;
}
static bool openable(Star *s, const RFigureRecipe *f, const char *call) {
    if (f->folk) star_fail(s, "%s: %t is one of a crowd, and all of a crowd share their bodies: make one by itself, Figure(..).human(..)", call, f->name);
    else if (!f->base && !f->human && !f->beast && !f->bird && !f->lumps.n && !f->parts.n) star_fail(s, "%s: %t has no body yet: make it first, and take it apart after", call, f->name);
    return !BAD;
}
static const char *const TAKE[] = {"what", "keep", "within", "at", "r", "inside"};
static Val taken(Star *s, Val self, Bound *b, bool keep) {
    RFigureRecipe *f = call_figure(s, self); const ROpenWhat what = meant(b, false); const RTextOpt inside = maybe_text(b, "inside");
    if (!f || BAD || !openable(s, f, "take()")) return WRONG_;
    ROpenTaken t = {.what = what};
    t.what.parts = (uint32_t)f->parts.n;
    t.of = as_it_is(s, f);
    t.files = files_of(s, f);
    ADD(store(s)->opened, ((CallOpened){t, ((const Handle *)self.host->of)->index, (uint32_t)f->opens.n}));
    if (!keep) ADD(f->opens, ((ROpenStep){.taken = t, .inside = inside, .span = here(s)}));
    return call_solid(s, solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_TAKEN, .taken = t})}));
}
Val call_take(CALL_ARGS) { UNUSED_; BOUND(b); return star_bind(s, &b, "take", TAKE, COUNT(TAKE), 0, a[0], a[1]) ? taken(s, self, &b, flag(&b, "keep", false)) : WRONG_; }

/// Which part this solid was: what was taken stands in what it says, word for word. NULL: told.
static const CallOpened *part_in(Star *s, const RShape *shape) {
    CallStore *all = store(s); const CallOpened *o = NULL; JsonOut j = json_out(all->m, false); Mem *m = all->m;
    recipe_json(&j, recipe_way_RShape(), shape);
    for (size_t i = 0; i < all->opened.n; i++) {
        const CallOpened *x = &all->opened.p[i]; JsonOut k = json_out(m, false);
        recipe_json(&k, recipe_way_ROpenTaken(), &x->is);
        if (!memmem(j.to.p, j.to.n, k.to.p, k.to.n)) continue;
        if (o && memcmp(o->is.of.key, x->is.of.key, sizeof o->is.of.key)) { star_fail(s, "put(): this solid is of parts of two bodies, or of one before and after it was changed: put each by itself"); return NULL; }
        if (!o) { o = NEW(CallOpened, *x); continue; }
        if (recipe_same(recipe_way_ROpenTaken(), &o->is, &x->is)) continue;
        if (o->is.what.within.n || o->is.what.at.is || x->is.what.within.n || x->is.what.at.is) { star_fail(s, "put(): this solid is of two parts taken by their place: put each by itself"); return NULL; }
        CallOpened *both = NEW(CallOpened, *o);
        OWN(both->is.what.names);
        for (size_t n = 0; n < x->is.what.names.n; n++) ADD(both->is.what.names, x->is.what.names.p[n]);
        o = both;
    }
    if (!o) star_fail(s, "put() is for what take() gave, changed as you like; any other solid is f.add(solid, \"Horn\", bone=\"head\")");
    return o;
}
/// Whether what was taken is gone since, so that it may come back as itself: with the bones it had.
static bool gone(const RFigureRecipe *f, const ROpenTaken *t) {
    bool is = false;
    for (size_t i = 0; i < f->opens.n; i++) { const ROpenStep *k = &f->opens.p[i]; if (recipe_same(recipe_way_ROpenTaken(), &k->taken, t)) is = !k->put ? true : k->end.n ? is : false; }
    return is;
}
/// How it is turned and how large, about the joint it hangs by.
static void posed(Bound *b, ROpenStep *o) {
    Star *s = b->s;
    if (has(b, "rot")) o->rot = call_turned3(s, three(b, "rot", o->rot), call_what(b, "rot"));
    if (!has(b, "scale")) return;
    const Val v = got(b, "scale"); D3 by;
    if (numeric(v)) { const double x = num(s, v, call_what(b, "scale")); by = d3(x, x, x); } else by = vec3(s, v, call_what(b, "scale"));
    if (!(by.c[0] > 0.) || !(by.c[1] > 0.) || !(by.c[2] > 0.)) star_fail(s, "%s should be more than zero", call_what(b, "scale"));
    o->scale = (RD3Opt){true, by};
}
static const char *const PUT[] = {"solid", "at", "rot", "scale", "bone", "name", "join", "inside"};
Val call_put(CALL_ARGS) {
    UNUSED_; BOUND(b);
    if (!star_bind(s, &b, "put", PUT, COUNT(PUT), 1, a[0], a[1])) return WRONG_;
    RFigureRecipe *f = call_figure(s, self); const RShape shape = call_shape(s, got(&b, "solid"), "put()"); ROpenStep o = {.span = here(s), .end = text(&b, "name", ""), .bone = maybe_text(&b, "bone"), .inside = maybe_text(&b, "inside")};
    if (has(&b, "at")) o.at = NEW(RSpot, call_spot(s, got(&b, "at"), "put() `at`"));
    posed(&b, &o);
    if (has(&b, "join")) { o.join = (RRealOpt){true, real(&b, "join", 0.)}; if (!BAD && !among(o.join.v, 0., 1.)) star_fail(s, "put() `join` is how wide the new skin between the two is, in metres, 0 for none, not %g", o.join.v); }
    if (!f || BAD || !openable(s, f, "put()")) return WRONG_;
    const CallOpened *is = part_in(s, &shape);
    if (!is) return WRONG_;
    o.taken = is->is; o.put = NEW(RShape, shape); o.own = is->figure == ((const Handle *)self.host->of)->index; o.from = o.own ? is->from : 0;
    if (!o.end.n && (o.at || o.bone.is || !o.own || !gone(f, &o.taken))) {
        // The next number that no other of the same has.
        uint32_t n = 2;
        for (size_t i = 0; i < f->opens.n; i++) n += f->opens.p[i].put && f->opens.p[i].end.n && f->opens.p[i].end.p[0] == '_' && recipe_same(recipe_way_RTexts(), &f->opens.p[i].taken.what.names, &o.taken.what.names);
        o.end = recipe_words(call_say(s, "_%u", n));
    }
    ADD(f->opens, o);
    return star_none();
}
static const char *const CHANGE[] = {"what", "by", "rot", "scale", "within", "at", "r", "inside"};
Val call_change(CALL_ARGS) {
    UNUSED_; BOUND(b); ROpenStep o = {.own = true, .span = here(s)};
    if (!star_bind(s, &b, "change", CHANGE, COUNT(CHANGE), 0, a[0], a[1])) return WRONG_;
    posed(&b, &o);
    if (!BAD && !has(&b, "by") && !has(&b, "rot") && !has(&b, "scale")) STOP("change() is told how: by=lambda s: s.dent(..), which gets the part as a solid and gives back what became of it, or rot=, scale=");
    Val now = taken(s, self, &b, false);
    if (!BAD && has(&b, "by")) now = star_call(s, got(&b, "by"), &now, 1);
    RFigureRecipe *f = call_figure(s, self);
    if (BAD || !f) return WRONG_;
    if (now.kind == V_NONE) STOP("change() `by` gives back what became of the part: lambda s: s.move(at=(0, 0, .1))");
    const RShape shape = call_shape(s, now, "change() `by`"); const CallOpened *is = BAD ? NULL : part_in(s, &shape);
    if (!is) return WRONG_;
    o.taken = is->is; o.put = NEW(RShape, shape); o.from = is->from; o.inside = maybe_text(&b, "inside");
    ADD(f->opens, o);
    return star_none();
}

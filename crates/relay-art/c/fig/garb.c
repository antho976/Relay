// Cloth on a figure: see garb.h, and src/rig/make.rs, whose order everything here has.
#include "fig/garb.h"
#include "fig/say.h"
#include "fig/lay.h"
#include "call/figure.h"
#include "human/grow.h"
#include "over/over.h"
#include "dress/swung.h"
#include "fig/copy.h"
#include "base/sort.h"

static const float MOST = 3.40282347e+38f;
/// So far under a waistband what is tucked in is kept, for a back that bends. A dress with a wide skirt is one gathered at its waist, by a tape within.
static const float TAIL = 0.11f, TAPE = 0.018f;

// ---- what a shape of cloth is
static const RShape *under(const RShape *of) {
    if (of->is != SHAPE_SOLID) return NULL;
    const RSolid *o = of->solid;
    return o->is == SOLID_MOVED ? &o->moved.of : o->is == SOLID_SMOOTH ? &o->smooth.of : o->is == SOLID_FEWER ? &o->fewer.of : NULL;
}
static const RCloth *itself(const RShape *of) { return of->is == SHAPE_SOLID && of->solid->is == SOLID_CLOTH ? of->solid->cloth : NULL; }
static bool plain(const RCloth *c) { return !c->cord.is && !c->extra; }
/// What kind of garment it is; nothing for what is none.
static Text kind(const RShape *of) { const RClothFall *f = call_garb_fall(of); return f && f->cut.is == CUT_WEAR ? f->cut.wear->kind : (Text){0}; }
static bool one_of(Text is, const char *const *of, size_t n) { for (size_t i = 0; i < n; i++) if (recipe_is(is, of[i])) return true; return false; }
static bool low(const RShape *of) { static const char *const LOW[] = {"trousers", "shorts", "skirt", "kilt"}; return one_of(kind(of), LOW, 4); }
static bool legged(const RShape *of) { static const char *const LOW[] = {"trousers", "shorts"}; return one_of(kind(of), LOW, 2); }
/// How wide the belt is, when it is one; below 0: it is none.
static double belt_of(const RShape *of) { const RShape *p; while ((p = under(of))) of = p; const RCloth *c = itself(of); return c && c->extra && c->extra->is == EXTRA_BELT ? c->extra->belt.w : -1.; }
static bool sheet(const RShape *of) { return recipe_uv(of) == UV_KEPT && !call_garb_cord(of); }
static bool of_cloth(const RShape *of) { const RShape *p; while ((p = under(of))) of = p; return itself(of) != NULL; }
static bool extra_is(const RShape *of, int is) { const RCloth *c = itself(of); return c && c->extra && (int)c->extra->is == is; }
static bool pads(const RShape *of) { return extra_is(of, EXTRA_DRESS) && recipe_is(itself(of)->extra->dress.what, "epaulettes"); }

#define A_NEW(m, T, ...) ({ size_t cap_ = 0; T *new_ = mem_grow(m, NULL, &cap_, 1, sizeof(T)); *new_ = (T)__VA_ARGS__; new_; })
/// A shape is never changed where it is: others may hold it too.
static RShape as_solid(Mem *m, RSolid o) { return (RShape){.is = SHAPE_SOLID, .solid = A_NEW(m, RSolid, o)}; }
static RShape laid_under(Mem *m, const RShape *s, V3s at) {
    if (s->is != SHAPE_SOLID) return *s;
    RSolid o = *s->solid;
    if (o.is == SOLID_CLOTH) { RCloth c = *o.cloth; c.under = A_NEW(m, V3s, at); o.cloth = A_NEW(m, RCloth, c); }
    else if (o.is == SOLID_SMOOTH) o.smooth.of = laid_under(m, &s->solid->smooth.of, at);
    else if (o.is == SOLID_FEWER) o.fewer.of = laid_under(m, &s->solid->fewer.of, at);
    else return *s;
    return as_solid(m, o);
}
static RShape finer(Mem *m, const RShape *s, double edge, double below) {
    if (s->is != SHAPE_SOLID) return *s;
    RSolid o = *s->solid;
    if (o.is == SOLID_CLOTH) { RCloth c = *o.cloth; c.fine.is = true; c.fine.v.c[0] = edge; c.fine.v.c[1] = below; o.cloth = A_NEW(m, RCloth, c); }
    else if (o.is == SOLID_MOVED) o.moved.of = finer(m, &s->solid->moved.of, edge, below);
    else return *s;
    return as_solid(m, o);
}
static RShape holed(Mem *m, const RShape *s, uint32_t n, double r) {
    if (s->is != SHAPE_SOLID) return *s;
    RSolid o = *s->solid;
    if (o.is == SOLID_CLOTH && plain(o.cloth)) { RCloth c = *o.cloth; c.holes.is = true; c.holes.v.a = n; c.holes.v.b = r; o.cloth = A_NEW(m, RCloth, c); }
    else if (o.is == SOLID_SMOOTH) o.smooth.of = holed(m, &s->solid->smooth.of, n, r);
    else if (o.is == SOLID_FEWER) o.fewer.of = holed(m, &s->solid->fewer.of, n, r);
    else return *s;
    return as_solid(m, o);
}

// ---- which lies within which
static const RShape *shape_of(const FigGarb *b, size_t part) { return &AT(b->r->parts, part).part.shape; }
static uint32_t falls(const FigGarb *b, size_t part) { return AT(b->fall, part); }
static bool gown(const FigGarb *b, size_t k) {
    const RClothFall *f = call_garb_fall(shape_of(b, k));
    if (!f || !recipe_is(kind(shape_of(b, k)), "dress")) return false;
    const RWear *w = f->cut.wear;
    return w->skirt.is && w->skirt.v >= 0.4 && !w->open.is && (!w->fit || w->fit->straight < 1.);
}
/// How wide a belt draws this garment in; below 0: none does.
static float belt_on(const FigGarb *b, size_t k) {
    float w = -1.f;
    for (size_t i = 0; i < b->r->parts.n && w < 0.f; i++) if (falls(b, i) && falls(b, i) == falls(b, k)) { const double x = belt_of(shape_of(b, i)); if (x >= 0.) w = (float)x; }
    if (w < 0.f && gown(b, k)) w = TAPE;
    return low(shape_of(b, k)) ? -1.f : w;
}
typedef struct { bool is; V3 at; float size; } Waist;
static Waist waist(Mem *m, const Figure *f, Pose g) {
    const Words names = moved_plains(m, f); const size_t spine = moved_find(names, "spine_01"), neck = moved_find(names, "neck_01"), foot = moved_find(names, "foot_l");
    if (spine == NO_BONE || neck == NO_BONE || foot == NO_BONE) return (Waist){0};
    // Where the belt itself goes (cloth::trim).
    const float size = withinf((AT(g, neck).t.c[2] - AT(g, foot).t.c[2]) / 1.4f, 0.2f, 4.f); V3 at = AT(g, spine).t;
    at.c[2] = at.c[2] + 0.03f * size;
    return (Waist){true, at, size};
}
static bool cinched(const FigGarb *b, const Waist *w, PressLayer *l, size_t beneath, float wide, bool is_gown) { return w->is && cinch_drawn(l, &b->skin, w->at, wide, w->size, 0.0038f * (float)beneath, is_gown); }
static PressLayer sheet_of(const FigGarb *b, Mem *m, const Figure *f, size_t k) {
    DressSewn s = fig_cloth_sewn(b->n->cloths, m, shape_of(b, k)); V3 middle;
    return (PressLayer){.from = AT(b->swing, k) ? swing_hips(m, &s, f, &middle) : -MOST, .at = COPY_OF(m, s.at), .arm = COPY_OF(m, s.arm), .tris = COPY_OF(m, s.tris), .thick = s.t};
}
typedef struct { FigGarb *b; } Loose;
static bool loosen(void *of, Mem *m, size_t i, V3s at, Flags beneath, V3s *out) {
    const FigGarb *b = ((Loose *)of)->b; const RShape *s = shape_of(b, AT(b->own, i)); bool any = false;
    if (b->quick || low(s)) return false;
    // Only what goes into a waistband comes out over it: a shirt into trousers, and no trousers under a vest.
    for (size_t k = i + 1; k < b->own.n; k++) any |= low(shape_of(b, b->own.p[k]));
    return any && fig_cloth_loosened(b->n->cloths, m, call_garb_fall(s), at, beneath, out);
}
static void skins(Mem *m, const Mesh *of, Tri3s *out) {
    const Mesh x = mesh_triangulate(m, of);
    for (size_t t = 0; t < faces_of(&x); t++) { const uint32_t *v = &AT(x.corners, x.from.p[t]); PUSH(m, *out, ((Tri3){{AT(x.at, v[0]), AT(x.at, v[1]), AT(x.at, v[2])}})); }
}
FigGarb fig_garb(Mem *m, const RFigureRecipe *r, const FigNeeds *n, const Figure *f, Pose g, const Fits *fits, const FigMeshes *meshes, size_t shod, size_t base) {
    FigGarb b = {.r = r, .n = n, .fits = fits, .quick = r->draft == DRAFT_IS, .shod = shod, .base = base, .first = meshes->n, .only = NO_BONE};
    bool any = false;
    for (size_t i = 0; i < r->parts.n; i++) {
        const RClothFall *is = call_garb_fall(&r->parts.p[i].part.shape); uint32_t of = 0;
        for (size_t k = 0; is && k < i && !of; k++) { const RClothFall *x = call_garb_fall(&r->parts.p[k].part.shape); if (x && (x == is || recipe_same(recipe_way_RClothFall(), x, is))) of = b.fall.p[k]; }
        PUSH(m, b.fall, is && !of ? (uint32_t)i + 1 : of);
        any |= is != NULL;
    }
    // Buttons, a belt and a cord go with the garment they are of, and swing if it does.
    for (size_t i = 0; i < r->parts.n; i++) {
        const RSwing *s = r->parts.p[i].swing;
        for (size_t k = 0; !s && b.fall.p[i] && call_garb_cord(&r->parts.p[i].part.shape) && k < r->parts.n; k++) if (b.fall.p[k] == b.fall.p[i]) s = r->parts.p[k].swing;
        PUSH(m, b.swing, s);
    }
    if (!any) return b;
    Tri3s bare = {0};
    skins(m, &f->mesh, &bare);
    for (size_t i = 0; i < shod; i++) skins(m, &AT(*meshes, i), &bare);
    b.skin = bvh_new(m, bare, n->threads);
    for (size_t k = 0; k < r->parts.n; k++) {
        const RWorn *w = &r->parts.p[k]; const RShape *s = &w->part.shape; const RClothFall *is = call_garb_fall(s); const Xf none = xf_none(); const Text what = kind(s);
        if (w->on || memcmp(&w->part.xf, &none, sizeof none) || (w->bone.is && !recipe_is(w->bone.v, "body") && !recipe_is(w->bone.v, "auto"))) continue;
        // What is wound round a neck is laid over what is there, and presses nothing: it is a ring with an open middle, that has no inside.
        if (is && is->cut.is == CUT_WEAR && !call_garb_cord(s) && !(what.n >= 4 && !memcmp(what.p, "neck", 4))) PUSH(m, b.own, k);
    }
    const Waist at = waist(m, f, g);
    if (b.own.n == 1) {
        // A single one has none over it, but plates may be strapped over that.
        const size_t k = b.own.p[0]; bool over = false; const float w = belt_on(&b, k);
        for (size_t i = 0; i < r->plates.n; i++) over |= r->plates.p[i].after > k;
        if (over) { PUSH(m, b.alone, k); PressLayer l = sheet_of(&b, m, f, k); PUSH(m, b.sheets, l); }
        if (w >= 0.f) { PressLayer l = sheet_of(&b, m, f, k); if (cinched(&b, &at, &l, 0, w, gown(&b, k))) { b.only = k; b.only_at = l.at; } }
    }
    if (b.own.n < 2) { b.own = (Ats){0}; return b; }
    for (size_t i = 0; i < b.own.n; i++) { PressLayer l = sheet_of(&b, m, f, b.own.p[i]); PUSH(m, b.layers, l); }
    // What an apron is tied by draws in what is under it, all round.
    Ats points = {0}, tris = {0};
    for (size_t i = 0; i < b.layers.n; i++) {
        PressLayer *l = &b.layers.p[i]; V3s band = {0}; Tris of = {0}; const uint32_t from = (uint32_t)l->at.n;
        PUSH(m, points, l->at.n); PUSH(m, tris, l->tris.n);
        if (!fig_cloth_girt(n->cloths, m, shape_of(&b, b.own.p[i]), &band, &of)) continue;
        for (size_t v = 0; v < band.n; v++) { PUSH(m, l->at, band.p[v]); PUSH(m, l->arm, 0); }
        for (size_t t = 0; t < of.n; t++) PUSH(m, l->tris, ((Tri){{of.p[t].v[0] + from, of.p[t].v[1] + from, of.p[t].v[2] + from}}));
    }
    // And with it all that is under it: a shirt left loose in there comes out through the belt where the coat is open.
    for (size_t i = 0; i < b.own.n; i++) {
        const float w = belt_on(&b, b.own.p[i]);
        if (w < 0.f) continue;
        for (size_t k = 0; k < i; k++) (void)cinched(&b, &at, &b.layers.p[k], k, w, false);
        if (cinched(&b, &at, &b.layers.p[i], i, w, gown(&b, b.own.p[i]))) PUSH(m, b.belted, i);
    }
    Loose let = {&b};
    press_tucked(m, &b.layers, &b.skin, (PressLoosen){&let, loosen}, n->threads);
    // A belt is tight over all that is under it, whatever was tucked in and blouses out over it.
    for (size_t x = 0; x < b.belted.n; x++) { const size_t i = b.belted.p[x]; const float w = belt_on(&b, b.own.p[i]); if (w >= 0.f) for (size_t k = 0; k < i; k++) (void)cinched(&b, &at, &b.layers.p[k], k, w, false); }
    for (size_t i = 0; i < b.layers.n; i++) {
        PressLayer *l = &b.layers.p[i];
        l->at.n = AT(points, i); l->arm.n = points.p[i]; l->tris.n = AT(tris, i);
        PUSH(m, b.lies, l->at);
    }
    return b;
}
bool fig_garb_any(const FigGarb *b) { for (size_t i = 0; i < b->worn.n; i++) if (b->worn.p[i]) return true; return false; }

// ---- as it is put on
RShape fig_garb_shape(FigGarb *b, Mem *m, const Figure *f, size_t i) {
    RShape s = *shape_of(b, i); const uint32_t own = falls(b, i); V3 middle;
    if (!own) return s;
    for (size_t x = 0; x < b->own.n; x++) {
        bool may = x + 1 < b->own.n;
        for (size_t k = 0; k < b->belted.n; k++) may |= b->belted.p[k] == x;
        if (may && falls(b, b->own.p[x]) == own) { s = laid_under(m, &s, AT(b->lies, x)); break; }
    }
    if (b->only != NO_BONE && falls(b, b->only) == own) s = laid_under(m, &s, b->only_at);
    if (AT(b->swing, i) && of_cloth(&s)) {
        float from = 1e6f;
        if (call_garb_worn(&s)) { const DressSewn sewn = fig_cloth_sewn(b->n->cloths, m, &s); from = swing_hips(m, &sewn, f, &middle); }
        s = finer(m, &s, 0.055, (double)from);
    }
    if (call_garb_worn(&s) && !call_garb_cord(&s))
        for (size_t k = 0; k < b->r->parts.n; k++) if (falls(b, k) == own && extra_is(shape_of(b, k), EXTRA_BUTTONS)) { const RExtraButtons *of = &itself(shape_of(b, k))->extra->buttons; s = holed(m, &s, of->n, of->r); break; }
    return s;
}
void fig_garb_put(FigGarb *b, Mem *m, Figure *f, const RShape *made, Xf at) {
    const DressSewn *worn = NULL;
    if (call_garb_fall(made)) {
        // A cape and a scarf too, not only what is sewn: how it fell, and what is wrong with it.
        fig_cloth_said(b->n->cloths, m, made, &f->cloth);
        if (call_garb_worn(made)) worn = A_NEW(m, DressSewn, fig_cloth_sewn(b->n->cloths, m, made));
    }
    PUSH(m, b->worn, worn);
    PUSH(m, b->at, at);
}
static const DressSewn *worn_at(const FigGarb *b, size_t mesh) { return mesh >= b->first && mesh - b->first < b->worn.n ? b->worn.p[mesh - b->first] : NULL; }
bool fig_garb_worn(const FigGarb *b, size_t mesh) { return worn_at(b, mesh) != NULL; }
bool fig_garb_far(const FigGarb *b, size_t mesh, V3 p) {
    const DressSewn *s = worn_at(b, mesh); size_t best = NO_BONE; float far = 0.f;
    for (size_t i = 0; s && i < s->at.n; i++) { const float x = len(sub(s->at.p[i], p)); if (best == NO_BONE || rank(x) < rank(far)) { best = i; far = x; } }
    return best != NO_BONE && !AT(s->arm, best);
}

// ---- each garment within those over it
static void pressed(FigGarb *b, Mem *m, Mesh *mesh, Ids part, size_t own, float thick, const PressMoves *by) {
    for (size_t o = 0; o < b->r->parts.n; o++) if (falls(b, o) == falls(b, own)) press_pressed(m, mesh, part, (uint32_t)(b->first + o), o == own ? thick : 0.f, by, b->n->threads);
}
void fig_garb_press(FigGarb *b, Mem *m, const Figure *f, Pose g, Mesh *mesh, Ids part, Ids side, const FigPlates *plates) {
    PressOvers over = {0};
    // From the outermost in: what is sewn on one stands further out than its sheet, and a face between points that lie under.
    for (size_t x = b->layers.n; x-- > 0;) {
        const PressLayer *l = &b->layers.p[x]; const size_t i = AT(b->own, x); const uint32_t k = (uint32_t)(b->first + i); PressOver one;
        if (over.n) {
            PressMoves goes = press_still(m, l, b->n->threads), by;
            for (size_t o = 0; o < over.n; o++) press_within(m, &goes, over.p[o]);
            pressed(b, m, mesh, part, i, l->thick, &goes);
            PUSH(m, b->pressed, ((GarbMove){i, goes}));
            if (press_faces_in(m, mesh, part, side, k, l, over, &b->skin, b->n->threads, &by)) { pressed(b, m, mesh, part, i, 0.f, &by); PUSH(m, b->pressed, ((GarbMove){i, by})); }
        }
        if (press_over(m, mesh, part, side, k, l, b->n->threads, &one)) PUSH(m, over, A_NEW(m, PressOver, one));
    }
    // Then each within the plates strapped over it.
    const Words names = moved_plains(m, f); const size_t a = moved_find(names, "thigh_l"), c = moved_find(names, "thigh_r"); float fork[2]; const bool forked = a != NO_BONE && c != NO_BONE;
    if (forked) { const V3 p = AT(g, a).t, q = AT(g, c).t; fork[0] = (p.c[0] + q.c[0]) / 2.f; fork[1] = leastf(p.c[2], q.c[2]) * 0.8f; }
    for (size_t x = 0; x < b->layers.n + b->sheets.n; x++) {
        const bool layer = x < b->layers.n; const PressLayer *l = layer ? &b->layers.p[x] : &b->sheets.p[x - b->layers.n]; const size_t i = layer ? AT(b->own, x) : AT(b->alone, x - b->layers.n); PressMoves by;
        const Tri3s on = fig_plate_strapped(m, b->r, plates, i); Mem own;
        if (!on.n) continue;
        mem_open(&own);
        const Bvh tree = bvh_new(&own, on, b->n->threads);
        const bool any = press_strapped(&own, l, &tree, &b->skin, 0.0042f * plates->size + l->thick / 2.f, forked ? fork : NULL, b->n->threads, &by);
        if (!any) by = (PressMoves){0};
        MEM_KEEP(m, &own, MEM_ROOT(by));
        if (!any) continue;
        pressed(b, m, mesh, part, i, l->thick, &by);
        PUSH(m, b->pressed, ((GarbMove){i, by}));
    }
}

// ---- what it hangs on
static const RSwing *swings(const FigGarb *b, size_t mesh) { return mesh >= b->first ? AT(b->swing, mesh - b->first) : NULL; }
/// A plate put on after a garment is over it, not under; so is a boot over trousers that go into it.
static bool on_top(const FigGarb *b, size_t t, size_t k) {
    if (k < b->first) return false;
    if (t >= b->base && t < b->first) return AT(b->r->plates, t - b->base).after > k - b->first;
    if (t >= b->shod && t - b->shod < b->fits->on.n) { const Fitted *x = &b->fits->on.p[t - b->shod]; return x->after > k - b->first && x->tucks; }
    return false;
}
size_t fig_garb_edge(const FigGarb *b, size_t mesh) {
    if (mesh < b->first || worn_at(b, mesh)) return NO_BONE;
    const size_t i = mesh - b->first;
    if (!AT(b->swing, i) || b->r->parts.p[i].swing || !falls(b, i) || !call_garb_cord(shape_of(b, i))) return NO_BONE;
    for (size_t o = 0; o < b->r->parts.n; o++) if (o != i && b->r->parts.p[o].swing && falls(b, o) == falls(b, i)) return o + b->first;
    return NO_BONE;
}
Ats fig_garb_order(const FigGarb *b, Mem *m, Flags seats) {
    // Garments after the rest, inner ones first: each takes the weights of what is under it. Then what swings over them, a cape or hair: it is held
    // by them and falls against them. What is mounted sits on any of them: last.
    Ats o = {0}; Ids key = {0};
    for (size_t k = 0; k < seats.n; k++) {
        const bool worn = fig_garb_worn(b, k), swing = swings(b, k) != NULL;
        PUSH(m, key, (uint32_t)(seats.p[k] != 0) << 4 | (uint32_t)(!worn && swing) << 3 | (uint32_t)worn << 2 | (uint32_t)swing << 1 | (uint32_t)(fig_garb_edge(b, k) != NO_BONE));
    }
    for (uint32_t x = 0; x < 32; x++) for (size_t k = 0; k < key.n; k++) if (key.p[k] == x) PUSH(m, o, k);
    return o;
}
Figure fig_garb_bare(const FigGarb *b, Mem *m, const Figure *f, const Mesh *all, Hangs skin, Ids part, Flags keep) {
    V3s at = {0}; Tris tris = {0}; Ids of = {0}; Figure o = {0}; const uint32_t n = (uint32_t)f->mesh.at.n; Data d = {.kind = OF_U32};
    for (size_t v = 0; v < n; v++) PUSH(m, at, f->mesh.at.p[v]);
    for (size_t v = 0; v < all->at.n; v++) PUSH(m, at, all->at.p[v]);
    for (size_t t = 0; t < faces_of(&f->mesh); t++) { const uint32_t *v = &AT(f->mesh.corners, f->mesh.from.p[t]); PUSH(m, tris, ((Tri){{v[0], v[1], v[2]}})); PUSH(m, of, 0); }
    for (size_t t = 0; t < faces_of(all); t++) if (AT(keep, t)) { const uint32_t *v = &AT(all->corners, all->from.p[t]); PUSH(m, tris, ((Tri){{v[0] + n, v[1] + n, v[2] + n}})); PUSH(m, of, AT(part, t) + 1); }
    for (size_t v = 0; v < n; v++) PUSH(m, o.skin, AT(f->skin, v));
    for (size_t v = 0; v < skin.n; v++) PUSH(m, o.skin, skin.p[v]);
    o.mesh = mesh_of_tris(m, at, tris);
    // The parts put on it, for what only the near ones are anything to.
    for (size_t t = 0; t < of.n; t++) PUSH(m, d.u32, of.p[t] > b->shod ? of.p[t] : 0);
    bool ok = mesh_set(m, &o.mesh, "loose", BY_FACE, &d);
    if (b->first > b->base) { d.u32 = (Ids){0}; for (size_t t = 0; t < of.n; t++) PUSH(m, d.u32, of.p[t] > b->base && of.p[t] <= b->first); ok &= mesh_set(m, &o.mesh, "plate", BY_FACE, &d); }
    d.u32 = of;
    if (!mesh_set(m, &o.mesh, "worn", BY_FACE, &d) || !ok) give_up("a layer of another length");
    return o;
}
/// In small letters, as names of what swings are.
static const char *small(Mem *m, Text t) {
    size_t cap = 0; char *o = mem_grow(m, NULL, &cap, t.n + 1, 1);
    for (size_t i = 0; i < t.n; i++) o[i] = t.p[i] >= 'A' && t.p[i] <= 'Z' ? (char)(t.p[i] + 32) : t.p[i];
    o[t.n] = 0;
    return o;
}
static bool same_points(const DressSewn *a, const DressSewn *b) {
    if (a->at.n != b->at.n) return false;
    for (size_t i = 0; i < a->at.n; i++) { for (int k = 0; k < 3; k++) if (!(a->at.p[i].c[k] == b->at.p[i].c[k])) return false; if (AT(a->arm, i) != AT(b->arm, i)) return false; }
    return true;
}
/// The wind a cloth fell in blows on as it swings: it would drop at the first frame of a clip out of how it was laid.
static V3 blown(const FigGarb *b, size_t k) {
    const RClothFall *is = call_garb_fall(shape_of(b, k - b->first)); const Xf *at = &AT(b->at, k - b->first);
    return is ? sub(xf_point(at, v3((float)is->wind.c[0], (float)is->wind.c[1], (float)is->wind.c[2])), xf_point(at, v3(0.f, 0.f, 0.f))) : v3(0.f, 0.f, 0.f);
}
static void swayed(FigGarb *b, Mem *m, size_t mesh, uint32_t is) { while (b->sway.n <= mesh) PUSH(m, b->sway, 0); b->sway.p[mesh] = is; }
/// `m` goes when it is done: what lasts is what is in `made` and in `out`. `is`: which of what swings it is, NO_BONE for one more, 0 for none.
static bool hangs(FigGarb *b, Mem *m, const Figure *f, const Mesh *all, Hangs skin, Ids part, Ids side, Flags hung, size_t k, const Mesh *alone, SharesList *out, struct Sway *made, size_t *is_, const char **why) {
    const DressSewn *sewn = worn_at(b, k); const RSwing *s = swings(b, k); Flags keep = {0}, calm = {0};
    if (!sewn) return false;
    for (size_t t = 0; t < part.n; t++) {
        const size_t p = part.p[t]; const bool is = !AT(side, t) && AT(hung, p) && !on_top(b, p, k) && (!worn_at(b, p) || p < k);
        PUSH(m, keep, is);
        // What a garment that swings lies on as it swings: all that is under it but what swings itself, which it meets as that swings instead.
        PUSH(m, calm, is && !(worn_at(b, p) && swings(b, p)));
    }
    const Figure on = fig_garb_bare(b, m, f, all, skin, part, keep);
    if (!faces_of(&on.mesh)) return false;
    const DressHangs w = dress_weights(m, alone, sewn, &on, f, b->quick, b->n->threads);
    *out = w.mesh;
    if (!s || !sewn->stuff) return true;
    for (size_t i = 0; i < b->sheet.n; i++) if (same_points(b->sheet.p[i], sewn)) { *is_ = b->sheet_of.p[i]; return true; }     // a cord along what swings
    const Figure still = fig_garb_bare(b, m, f, all, skin, part, calm); const RPart *p = &b->r->parts.p[k - b->first].part; const Text what = kind(&p->shape);
    const char *name = what.n ? fig_word(m, what) : small(m, p->mat);
    Why bad = swing_falls(m, sewn, f) ? swing_garment(m, name, *s, &sewn->fabric, sewn, &w.sheet, &on, &still, f, b->n->threads, made) : swing_hung(m, name, *s, &sewn->fabric, sewn, &w.sheet, faces_of(&still.mesh) ? &still : &on, f, b->n->threads, made);
    if (bad) { *why = bad; return false; }
    made->blown = blown(b, k);
    *is_ = NO_BONE;
    return true;
}
bool fig_garb_hang(FigGarb *b, Mem *m, const Figure *f, const Mesh *all, Hangs skin, Ids part, Ids side, Flags hung, size_t k, const Mesh *alone, SharesList *out, const char **why) {
    Mem own; struct Sway made = {0}; size_t is = 0;
    mem_open(&own);
    const bool ok = hangs(b, &own, f, all, skin, part, side, hung, k, alone, out, &made, &is, why);
    MEM_KEEP(m, &own, MEM_ROOT(*out), MEM_ROOT(made), MEM_ROOT(*why));
    if (!ok || !is) return ok;
    if (is != NO_BONE) { swayed(b, m, k, (uint32_t)is); return true; }
    PUSH(m, b->sways, made);
    swayed(b, m, k, (uint32_t)b->sways.n);
    PUSH(m, b->sheet_of, (uint32_t)b->sways.n);
    PUSH(m, b->sheet, worn_at(b, k));
    return true;
}
/// Whether this part and the one before it are one thing in two stuffs, the iron of a lamp and its glass: one place, and they swing alike.
static bool same_thing(const FigGarb *b, size_t k, GarbHolder by) {
    if (by.is != GARB_BONE || k <= b->first || b->one_of != k - 1 || b->one_by != by.bone) return false;
    const RWorn *x = &b->r->parts.p[k - b->first], *w = x - 1;
    if (x->with) return true;
    return x->on && w->on && recipe_same(recipe_way_RSpot(), x->on, w->on) && x->swing && w->swing && recipe_same(recipe_way_RSwing(), x->swing, w->swing);
}
/// What hangs from a hand straight down hangs so however the hand is turned.
static bool plumb(const Figure *f, const struct Sway *s) {
    bool hand = false;
    for (size_t j = s->holder; j != NO_BONE; j = AT(f->joints, j).parent) hand |= !strncmp(AT(f->joints, j).name, "hand_", 5);
    const V3 along = sub(AT(s->nodes, s->nodes.n - 1), AT(s->nodes, 0));
    return hand && -along.c[2] > 0.94f * len(along);
}
static bool sways(FigGarb *b, Mem *m, const Figure *f, Pose g, const Mesh *all, Hangs skin, Ids part, Ids side, Flags hung, size_t k, const Mesh *alone, GarbHolder by, struct Sway *made, const char **why) {
    const RSwing *s = swings(b, k); Flags keep = {0}; Why bad;
    const RPart *p = &b->r->parts.p[k - b->first].part; const char *name = small(m, p->mat);
    for (size_t t = 0; t < part.n; t++) PUSH(m, keep, !AT(side, t) && AT(hung, part.p[t]));
    const Figure on = fig_garb_bare(b, m, f, all, skin, part, keep);
    if (sheet(&p->shape) && of_cloth(&p->shape)) {       // a rope of a solid keeps its uv too, and hangs as solids do
        DressSewn sewn = fig_cloth_sewn(b->n->cloths, m, &p->shape); Ats every = {0}; SharesList own = {0};
        sewn.at = COPY_OF(m, sewn.at);
        for (size_t i = 0; i < sewn.at.n; i++) sewn.at.p[i] = xf_point(&AT(b->at, k - b->first), sewn.at.p[i]);
        for (size_t j = 0; j < f->joints.n; j++) PUSH(m, every, j);
        if (by.is == GARB_BONE) for (size_t i = 0; i < sewn.at.n; i++) { Shares one = {0}; PUSH(m, one, ((Share){(uint16_t)by.bone, 1.f})); PUSH(m, own, one); }
        else own = grow_copied(m, sewn.at, &on, every, (Flags){0}, b->n->threads);
        bad = swing_hung(m, name, *s, &sewn.fabric, &sewn, &own, &on, f, b->n->threads, made);
        if (!bad) made->blown = blown(b, k);
    } else {
        uint16_t j = (uint16_t)by.bone; V3 from;
        if (by.is == GARB_BONE) from = AT(g, by.bone).t;
        else {
            // The bone that holds most of the skin it is nearest to.
            Tri3s all_on = {0};
            for (size_t t = 0; t < faces_of(&on.mesh); t++) { const uint32_t *v = &AT(on.mesh.corners, on.mesh.from.p[t]); PUSH(m, all_on, ((Tri3){{AT(on.mesh.at, v[0]), AT(on.mesh.at, v[1]), AT(on.mesh.at, v[2])}})); }
            const Bvh tree = bvh_new(m, all_on, b->n->threads); Near best, x; bool any = false;
            for (size_t v = 0; v < alone->at.n; v++) if (bvh_nearest(&tree, alone->at.p[v], 1.f, &x) && (!any || rank(x.d) < rank(best.d))) { best = x; any = true; }
            j = 0; from = AT(g, 0).t;
            if (any) { from = best.at; j = AT(on.skin, AT(on.mesh.corners, on.mesh.from.p[best.tri])).c[0].bone; }
        }
        bad = swing_rope(m, name, *s, alone, j, from, &on, f, b->n->threads, made);
        if (!bad) made->plumb = plumb(f, made);
    }
    if (bad) *why = bad;
    return !bad;
}
bool fig_garb_sways(FigGarb *b, Mem *m, const Figure *f, Pose g, const Mesh *all, Hangs skin, Ids part, Ids side, Flags hung, size_t k, const Mesh *alone, GarbHolder by, const char **why) {
    const size_t edge = fig_garb_edge(b, k); struct Sway made = {0}; Mem own;
    if (edge != NO_BONE) { swayed(b, m, k, edge < b->sway.n ? b->sway.p[edge] : 0); return true; }
    if (!swings(b, k) || worn_at(b, k)) return true;
    const bool same = same_thing(b, k, by), hung_by = by.is == GARB_BONE && !of_cloth(&b->r->parts.p[k - b->first].part.shape);
    if (hung_by) {
        Mesh one = same ? b->one : (Mesh){0};
        const uint32_t base = (uint32_t)one.at.n;
        if (!one.from.n) PUSH(m, one.from, 0);
        for (size_t v = 0; v < alone->at.n; v++) PUSH(m, one.at, alone->at.p[v]);
        for (size_t c = 0; c < alone->corners.n; c++) PUSH(m, one.corners, base + alone->corners.p[c]);
        for (size_t t = 0; t < faces_of(alone); t++) PUSH(m, one.from, (uint32_t)(one.corners.n - alone->corners.n) + alone->from.p[t + 1]);
        b->one = one; b->one_of = k; b->one_by = (uint16_t)by.bone;
        alone = &b->one;
    }
    mem_open(&own);
    const bool ok = sways(b, &own, f, g, all, skin, part, side, hung, k, alone, by, &made, why);
    MEM_KEEP(m, &own, MEM_ROOT(made), MEM_ROOT(*why));
    if (!ok) return false;
    if (hung_by && same) AT(b->sways, b->sways.n - 1) = made; else
    PUSH(m, b->sways, made);
    swayed(b, m, k, (uint32_t)b->sways.n);
    return true;
}

// ---- what goes whole with the cloth it is on
LIST(Ats, GarbBits);
typedef struct { Ats own; V3s at; GarbBits pieces; } GarbPieces;
/// The points of a mesh (`half`: 0 all of them, 1 those not on the left, 2 those that are), and what of them hangs together.
static GarbPieces pieces(Mem *m, const Mesh *all, Ids of, size_t k, int half) {
    GarbPieces o = {0}; Ids to = {0}; Tris tris = {0}; Flags had = {0};
    SIZED(m, to, all->at.n);
    FILL(to, UINT32_MAX);
    for (size_t v = 0; v < of.n; v++) if (of.p[v] == k && (!half || (AT(all->at, v).c[0] > 0.f) == (half == 2))) { to.p[v] = (uint32_t)o.own.n; PUSH(m, o.own, v); PUSH(m, o.at, all->at.p[v]); }
    for (size_t t = 0; t < faces_of(all); t++) { const uint32_t *v = &AT(all->corners, all->from.p[t]); const Tri x = {{AT(to, v[0]), AT(to, v[1]), AT(to, v[2])}}; if (x.v[0] != UINT32_MAX && x.v[1] != UINT32_MAX && x.v[2] != UINT32_MAX) PUSH(m, tris, x); }
    const IdsList near = dress_round(m, tris, o.own.n);
    SIZED(m, had, o.own.n);
    FILL(had, 0);
    for (size_t v = 0; v < o.own.n; v++) {
        Ats piece = {0};
        if (had.p[v]) continue;
        had.p[v] = 1;
        PUSH(m, piece, v);
        for (size_t i = 0; i < piece.n; i++) { const Ids *x = &AT(near, piece.p[i]); for (size_t c = 0; c < x->n; c++) if (!AT(had, x->p[c])) { had.p[x->p[c]] = 1; PUSH(m, piece, x->p[c]); } }
        PUSH(m, o.pieces, piece);
    }
    return o;
}
/// Hangs these on what holds the nearest corner of the face they are over.
static void whole_on(Mem *m, const Mesh *all, Hangs *skin, const GarbPieces *o, Ats these, const Bvh *tree, Ids on, float far) {
    V3 mid = v3(0.f, 0.f, 0.f); Near x; uint32_t best = UINT32_MAX; float near = 0.f;
    (void)m;
    for (size_t i = 0; i < these.n; i++) mid = add(mid, AT(o->at, these.p[i]));
    mid = mul(mid, 1.f / (float)these.n);
    if (!bvh_nearest(tree, mid, far, &x)) return;
    const size_t t = AT(on, x.tri);
    for (uint32_t c = all->from.p[t]; c < all->from.p[t + 1]; c++) { const uint32_t v = AT(all->corners, c); const float d = len(sub(AT(all->at, v), x.at)); if (best == UINT32_MAX || rank(d) < rank(near)) { best = v; near = d; } }
    const Hang with = AT(*skin, best);
    for (size_t i = 0; i < these.n; i++) AT(*skin, AT(o->own, these.p[i])) = with;
}
void fig_garb_whole(const FigGarb *b, Mem *m, const Mesh *all, Hangs *skin, Ids part, Ids side, Ids of) {
    // A button goes whole with the cloth it is seen to be on, a cuff turned back and no sleeve under that. The pad of an epaulette and its bullion
    // are stiff and go as one with where the pad is sewn on; its strap bends from there to the collar.
    for (int pad = 0; pad < 2; pad++) for (size_t i = 0; i < b->worn.n; i++) {
        const size_t k = b->first + i; Ids on = {0}; Tri3s tris = {0};
        if (!b->worn.p[i] || !(pad ? pads(shape_of(b, i)) : extra_is(shape_of(b, i), EXTRA_BUTTONS))) continue;
        for (size_t t = 0; t < part.n; t++) {
            const size_t o = part.p[t];
            if (o == k || !worn_at(b, o) || side.p[t] % 2 || falls(b, o - b->first) != falls(b, i) || (pad && call_garb_cord(shape_of(b, o - b->first)))) continue;
            const uint32_t *v = &AT(all->corners, all->from.p[t]);
            PUSH(m, on, (uint32_t)t);
            PUSH(m, tris, ((Tri3){{AT(all->at, v[0]), AT(all->at, v[1]), AT(all->at, v[2])}}));
        }
        if (!on.n) continue;
        const Bvh tree = bvh_new(m, tris, b->n->threads);
        if (!pad) { const GarbPieces o = pieces(m, all, of, k, 0); for (size_t x = 0; x < o.pieces.n; x++) whole_on(m, all, skin, &o, o.pieces.p[x], &tree, on, 0.03f); continue; }
        for (int half = 1; half < 3; half++) {
            const GarbPieces o = pieces(m, all, of, k, half); Ats rest = {0}; Floats inner = {0}; Ats order = {0};
            // The strap is what comes nearest the neck.
            for (size_t x = 0; x < o.pieces.n; x++) { float d = MOST; for (size_t c = 0; c < o.pieces.p[x].n; c++) d = leastf(d, fabsf(AT(o.at, o.pieces.p[x].p[c]).c[0])); PUSH(m, inner, d); PUSH(m, order, x); }
            for (size_t x = 1; x < order.n; x++) for (size_t y = x; y && rank(inner.p[order.p[y]]) < rank(inner.p[order.p[y - 1]]); y--) { const size_t s = order.p[y]; order.p[y] = order.p[y - 1]; order.p[y - 1] = s; }
            for (size_t x = 1; x < order.n; x++) for (size_t c = 0; c < o.pieces.p[order.p[x]].n; c++) PUSH(m, rest, o.pieces.p[order.p[x]].p[c]);
            if (rest.n) whole_on(m, all, skin, &o, rest, &tree, on, 0.08f);
        }
    }
}

// ---- what plates and garments cover
Ats fig_garb_after(const FigGarb *b, Mem *m, Flags cut) {
    Ats o = {0};
    for (size_t k = 0; k < cut.n; k++) {
        size_t is = k < b->first && cut.p[k] ? 0 : NO_BONE;
        if (k >= b->first && !swings(b, k)) for (size_t x = 0; x < b->own.n; x++) if (falls(b, b->own.p[x]) == falls(b, k - b->first)) { is = b->own.p[x] + 1; break; }
        PUSH(m, o, is);
    }
    return o;
}
Ats fig_garb_below(const FigGarb *b, Mem *m, size_t many) { Ats o = {0}; for (size_t k = 0; k < many; k++) PUSH(m, o, k < b->shod ? 0 : worn_at(b, k) && !swings(b, k) ? k - b->first + 1 : NO_BONE); return o; }
/// The inner side of a garment faces the body: what covers it is behind it.
Floats fig_garb_turned(const FigGarb *b, Mem *m, const Mesh *all, Ids part) {
    const Ids worn = dress_layer(all, "worn"); Floats o = {0};
    for (size_t t = 0; t < part.n; t++) PUSH(m, o, worn.n && AT(worn, t) == 1 && worn_at(b, part.p[t]) ? -1.f : 1.f);
    return o;
}
static Tri3 corners(const Mesh *x, size_t t) { const uint32_t *v = &AT(x->corners, x->from.p[t]); return (Tri3){{AT(x->at, v[0]), AT(x->at, v[1]), AT(x->at, v[2])}}; }
static bool armed_at(const Mesh *x, size_t t, Flags arm) { for (uint32_t c = x->from.p[t]; c < x->from.p[t + 1]; c++) if (AT(arm, AT(x->corners, c))) return true; return false; }
static bool kept(const Mesh *x, size_t t, float from, float to) { for (uint32_t c = x->from.p[t]; c < x->from.p[t + 1]; c++) { const float z = AT(x->at, AT(x->corners, c)).c[2]; if (!(z >= from && z < to)) return true; } return false; }
static Flags on_arms(Mem *m, Hangs skin, Flags arms) { Flags o = {0}; for (size_t v = 0; v < skin.n; v++) { float s = 0.f; for (int k = 0; k < HANGS; k++) { const Share *x = &skin.p[v].c[k]; if (x->by > 0.f && AT(arms, x->bone)) s += x->by; } PUSH(m, o, s > 0.5f); } return o; }
void fig_garb_hides(FigGarb *b, Mem *m, const Figure *f, Pose g, const Mesh *all, Hangs skin, Ids part, Ids side, Ids *covered) {
    bool any = false;
    for (size_t i = 0; i < b->worn.n; i++) any |= b->worn.p[i] && b->r->parts.p[i].hide;
    (void)side;
    if (!any) return;
    // Which way the skin and what is on it face, the same for each that covers them.
    const OverFaced bare = over_faced(m, &f->mesh), dressed = over_faced(m, all); const Flags arms = cloth_arm_bones(m, f, moved_plains(m, f)), arm_a = on_arms(m, f->skin, arms), arm_b = on_arms(m, skin, arms);
    const Floats turned = fig_garb_turned(b, m, all, part); const size_t at = faces_of(&f->mesh); const float came = OVER_CAME * dress_size(m, f);
    for (size_t i = 0; i < b->worn.n; i++) {
        const DressSewn *s = b->worn.p[i]; const RClothFall *fall = call_garb_fall(shape_of(b, i)); const size_t k = b->first + i; Tri3s of = {0}, outer = {0}; size_t count = 0; V3 middle;
        if (!s || !b->r->parts.p[i].hide) continue;
        Mem own, *m = &own;
        mem_open(&own);
        // What swings shows what is under it now and then, up to where it is held: from below one would look into the body there.
        const float from = AT(b->swing, i) ? swing_hips(m, s, f, &middle) + 0.03f : -MOST; float to = MOST;
        // And a hood shows the neck, down to where it stands on the shoulders, from below the chin.
        if (fall && fall->cut.is == CUT_WEAR && fall->cut.wear->hood) { const size_t j = rig_joint(f, "neck_01"); if (j != NO_BONE) to = AT(g, j).t.c[2] - 0.06f; }
        for (size_t t = 0; t < part.n; t++) if (part.p[t] == k) {
            const Tri3 x = corners(all, t);
            PUSH(m, of, x);
            if (turned.p[t] > 0.f) PUSH(m, outer, x);
            for (uint32_t c = all->from.p[t]; c < all->from.p[t + 1]; c++) count += AT(arm_b, all->corners.p[c]) != 0;
        }
        // What has no sleeves covers no arm for good: beside its side now, it is seen as soon as it is lifted.
        const bool armed = count * 50 > of.n * 3; const Bvh tree = bvh_new(m, of, b->n->threads); Floats c = {0}, w = {0}; Flags out = {0};
        for (size_t t = 0; t < at; t++) { PUSH(m, c, came); PUSH(m, w, armed || !armed_at(&f->mesh, t, arm_a) ? 1.f : 0.f); }
        Ids gone = over_under(m, &bare, &tree, s->edges, c, w, b->n->threads);
        for (size_t t = 0; t < gone.n; t++) if (!kept(&f->mesh, gone.p[t], from, to)) AT(*covered, gone.p[t]) = (uint32_t)k + 1;
        c = w = (Floats){0};
        for (size_t t = 0; t < part.n; t++) {
            const size_t p = part.p[t]; const bool is = p < k && !on_top(b, p, k) && (armed || !armed_at(all, t, arm_b));
            PUSH(m, c, !worn_at(b, p) && p < b->first ? came : 0.f);
            PUSH(m, w, is ? turned.p[t] : 0.f);
            PUSH(m, out, is && worn_at(b, p));
        }
        gone = over_under(m, &dressed, &tree, s->edges, c, w, b->n->threads);
        for (size_t t = 0; t < gone.n; t++) if (!kept(all, gone.p[t], from, to)) AT(*covered, at + gone.p[t]) = (uint32_t)k + 1;
        // In an armpit two layers have no room and the inner one is squeezed out between sleeve and side: that is cloth nobody has seen come out of a coat.
        const Bvh seen = bvh_new(m, outer, b->n->threads);
        gone = over_out(m, all, &seen, s->edges, out, b->n->threads);
        for (size_t t = 0; t < gone.n; t++) if (!kept(all, gone.p[t], from, to)) AT(*covered, at + gone.p[t]) = (uint32_t)k + 1;
        mem_close(&own);
    }
}
RigHids fig_garb_hid(Mem *m, const Mesh *all, Ids covered) {
    // One of those in 2.5 cm, or a dressed figure would carry each of them.
    const Ids part = dress_layer(all, "part"); Keyeds keys = {0}, spare = {0}; RigHids o = {0};
    for (size_t t = 0; t < covered.n && t < part.n; t++) if (covered.p[t]) {
        const V3 p = AT(all->at, AT(all->corners, all->from.p[t])); uint64_t key = (uint64_t)(part.p[t] & 1023) << 10 | (covered.p[t] & 1023);
        for (int i = 0; i < 3; i++) key = key << 14 | ((uint64_t)whole((double)floorf(p.c[i] * 40.f)) & 16383);
        PUSH(m, keys, ((Keyed){key, (uint32_t)t}));
    }
    sort_keyed(m, &keys, &spare, 1);
    for (size_t i = 0; i < keys.n; i++) if (!i || keys.p[i].key != keys.p[i - 1].key) { const uint32_t t = keys.p[i].v; PUSH(m, o, ((RigHid){part.p[t], covered.p[t], AT(all->at, AT(all->corners, all->from.p[t]))})); }
    return o;
}
static void ends(const PressLayer *l, float out[2]) { out[0] = MOST; out[1] = -MOST; for (size_t i = 0; i < l->at.n; i++) { out[0] = leastf(out[0], l->at.p[i].c[2]); out[1] = mostf(out[1], l->at.p[i].c[2]); } }
void fig_garb_tails(const FigGarb *b, Mem *m, const Figure *f, const Mesh *all, Hangs skin, Ids part, Ids *covered) {
    static const char *const LIMB[] = {"pelvis", "spine", "thigh", "calf"};
    for (size_t x = 0; x < b->layers.n; x++) {
        const size_t i = AT(b->own, x); float own[2], over[2] = {MOST, -MOST}; size_t o = x + 1; Flags limb = {0}; const Words names = moved_plains(m, f);
        ends(&b->layers.p[x], own);
        for (; o < b->layers.n; o++) { ends(&b->layers.p[o], over); if (!legged(shape_of(b, i)) && legged(shape_of(b, b->own.p[o])) && b->r->parts.p[b->own.p[o]].hide && over[0] < own[0]) break; }
        if (o == b->layers.n) continue;
        for (size_t j = 0; j < names.n; j++) { bool is = false; for (int k = 0; k < 4; k++) is |= !strncmp(names.p[j], LIMB[k], strlen(LIMB[k])); PUSH(m, limb, is); }
        const float to = over[1] - TAIL * dress_size(m, f); const size_t at = faces_of(&f->mesh);
        for (size_t t = 0; t < part.n; t++) {
            bool in = part.p[t] >= b->first && falls(b, part.p[t] - b->first) == falls(b, i);
            for (uint32_t c = all->from.p[t]; in && c < all->from.p[t + 1]; c++) { const uint32_t v = AT(all->corners, c); in = AT(all->at, v).c[2] < to && AT(limb, AT(skin, v).c[0].bone); }
            if (in) AT(*covered, at + t) = (uint32_t)(b->first + b->own.p[o]) + 1;
        }
    }
}

// ---- numbers and pictures
typedef struct { size_t at, k; } Put;
LIST(Put, Puts);
void fig_garb_marks(FigGarb *b, Mem *m, Figure *f, Mesh *all, Ids part, Ids side, size_t many) {
    Data d = {.kind = OF_U32};
    if (fig_garb_any(b) || b->fits->on.n) {
        // Which garment each face is of, from 1, twice, and one more on its inner side.
        Ids of = {0}; uint32_t n = 0; const size_t first = b->first;
        for (size_t k = 0; k < many; k++) PUSH(m, of, worn_at(b, k) && !call_garb_cord(shape_of(b, k - first)) ? ++n * 2 : 0);
        // Buttons and a belt are of their garment, and no part of its outer side.
        for (size_t k = first; k < many; k++) {
            if (!falls(b, k - first) || of.p[k]) continue;
            for (size_t o = first; o < many; o++) if (of.p[o] && of.p[o] % 2 == 0 && falls(b, o - first) == falls(b, k - first)) { of.p[k] = of.p[o] + 1; break; }
        }
        // A strap is of the outermost of those before it that it lies on.
        for (size_t k = first; k < many; k++) {
            if (!extra_is(shape_of(b, k - first), EXTRA_STRAP)) continue;
            V3s at = {0}; size_t i = 0, step = faces_of(all) / 4000 > 1 ? faces_of(all) / 4000 : 1;
            for (size_t t = 0; t < part.n; t++) if (part.p[t] == k && i++ % step == 0) PUSH(m, at, corners(all, t).p[0]);
            for (size_t o = k; o-- > first;) {
                Tri3s tris = {0}; size_t near = 0; Near x;
                if (!of.p[o] || of.p[o] % 2) continue;
                for (size_t t = 0; t < part.n; t++) if (part.p[t] == o) PUSH(m, tris, corners(all, t));
                const Bvh tree = bvh_new(m, tris, b->n->threads);
                for (size_t v = 0; v < at.n; v++) near += bvh_nearest(&tree, at.p[v], 0.02f, &x);
                if (near * 3 > at.n) { of.p[k] = of.p[o] + 1; break; }
            }
        }
        // A shoe or a glove counts among them where it was put on: over trousers that go into it, under a sleeve that hangs over it.
        if (b->fits->on.n) {
            Puts puts = {0}; Ids nth = {0}; Ats garments = {0}, whose = {0};
            for (size_t k = first; k < many; k++) if (of.p[k] && of.p[k] % 2 == 0) { PUSH(m, puts, ((Put){k - first + 1, k})); PUSH(m, nth, of.p[k]); PUSH(m, garments, k); }
            for (size_t k = 0; k < many; k++) { size_t is = NO_BONE; if (k >= first && of.p[k] % 2) for (size_t i = 0; i < nth.n && is == NO_BONE; i++) if (nth.p[i] + 1 == of.p[k]) is = i; PUSH(m, whose, is); }
            for (size_t i = 0; i < b->fits->on.n; i++) { const Fitted *x = &b->fits->on.p[i]; PUSH(m, puts, ((Put){x->tucks ? x->after : 0, b->shod + i})); }
            #define LATER(a, c) ((a).at != (c).at ? (a).at > (c).at : ((a).k < first) && !((c).k < first))
            for (size_t i = 1; i < puts.n; i++) for (size_t y = i; y && LATER(puts.p[y - 1], puts.p[y]); y--) { const Put s = puts.p[y]; puts.p[y] = puts.p[y - 1]; puts.p[y - 1] = s; }
            #undef LATER
            for (size_t i = 0; i < puts.n; i++) of.p[puts.p[i].k] = (uint32_t)(i + 1) * 2;
            for (size_t k = 0; k < many; k++) if (whose.p[k] != NO_BONE) of.p[k] = of.p[garments.p[whose.p[k]]] + 1;
        }
        f->keeps = (Ids){0};
        for (size_t i = 0; i < b->r->parts.n; i++) if (!b->r->parts.p[i].hide && AT(of, first + i) > 0) PUSH(m, f->keeps, of.p[first + i] / 2);
        for (size_t t = 0; t < part.n; t++) PUSH(m, d.u32, AT(of, part.p[t]) ? of.p[part.p[t]] | AT(side, t) : 0);
        if (!mesh_set(m, all, "worn", BY_FACE, &d)) give_up("a layer of another length");
    }
}
bool fig_garb_fine(FigGarb *b, Mem *m, const Words *names, FineParts *out, RSpan *at, const char **why) {
    const Xf none = xf_none();
    for (size_t i = 0; b->r->texture && i < b->r->parts.n; i++) {
        const RPart *p = &b->r->parts.p[i].part; RShape s = p->shape; Mesh made; Ids all = {0}; uint32_t slot = 0; bool first = true;
        if (!falls(b, i) || memcmp(&p->xf, &none, sizeof none)) continue;
        for (size_t x = 0; x < b->own.n; x++) if (b->own.p[x] == i) s = laid_under(m, &s, AT(b->lies, x));
        *at = p->span;
        Why bad = fig_cloth_fine(b->n->cloths, m, &s, &made);
        if (bad) { *why = bad; return false; }
        if (!made.at.n) continue;
        SIZED(m, all, faces_of(&made));
        FILL(all, 0);
        for (size_t x = 0; x < b->pressed.n; x++) if (b->pressed.p[x].part == i) { press_pressed(m, &made, all, 0, first && AT(b->worn, i) ? AT(b->worn, i)->t : 0.f, &b->pressed.p[x].goes, b->n->threads); first = false; }
        while (slot < names->n && !recipe_is(p->mat, names->p[slot])) slot++;
        PUSH(m, *out, ((FinePart){(uint32_t)(b->first + i), slot, A_NEW(m, Mesh, made)}));
    }
    return true;
}

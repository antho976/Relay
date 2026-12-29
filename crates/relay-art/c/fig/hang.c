// What hangs on a figure and what is let go, with the assets of the recipe they are made of: what src/engine.rs hands to src/physics
// (`assets_of`, `simulated` and the hung of `figure_of`), and the paint that comes with an asset (`put_on` of src/physics/bake.rs).
#include "dress/harness.h"
#include "physics/physics.h"
#include "stages/clip.h"
#include "fig/body.h"
#include "fig/say.h"

typedef struct { const char *name; const PhAsset *is; } Had;     // `is` NULL: none of that name
LIST(Had, Hads);
struct FigHangs { Mem *m; const FigNeeds *n; Hads had; FigMaps *maps; RSpan at; const char *why; };

static const PhAsset *kept(struct FigHangs *h, const char *name, const FigBuilt *b) {
    PhAsset *a = NULL; FigBuilt *own = NULL; size_t cap = 0, room = 0; Box3 box = {0}; Words mats = {0}; PhPieceList pieces = {0}; Mem *m = h->m;
    if (b) {
        a = mem_grow(m, NULL, &cap, 1, sizeof *a);
        own = mem_grow(m, NULL, &room, 1, sizeof *own);
        *own = *b;
        for (size_t i = 0; i < b->mats.n; i++) PUSH(m, mats, b->mats.p[i]);
        size_t many = 0; Mesh *meshes = mem_grow(m, NULL, &many, b->pieces.n + 1, sizeof *meshes);
        for (size_t i = 0; i < b->pieces.n; i++) {
            Words of = {0};
            meshes[i] = b->pieces.p[i].mesh;
            for (size_t k = 0; k < b->pieces.p[i].mats.n; k++) PUSH(m, of, b->pieces.p[i].mats.p[k]);
            PUSH(m, pieces, ((PhPiece){&meshes[i], of, b->pieces.p[i].at}));
        }
        if (!mesh_box(&own->mesh, &box)) box = (Box3){0};
        *a = (PhAsset){.name = name, .mesh = &own->mesh, .mats = mats, .pieces = pieces, .lo = box.lo, .hi = box.hi, .level = b->level, .of = own};
    }
    PUSH(m, h->had, ((Had){name, a}));
    return a;
}
static const PhAsset *built(void *of, const char *name) {
    struct FigHangs *h = of; FigBuilt b = {0}; const char *why = NULL; RSpan at = {0};
    for (size_t i = 0; i < h->had.n; i++) if (!strcmp(h->had.p[i].name, name)) return h->had.p[i].is;
    const char *own = rig_words(h->m, "%s", name);
    if (!h->n->shop || !h->n->shop->built(h->n->shop->of, h->m, own, &b, &at, &why)) { if (why && !h->why) { h->why = why; h->at = at; } return kept(h, own, NULL); }
    return kept(h, own, &b);
}
static const PhAsset *link_(void *of, const RHung *r, const LinkTube *t, PhWrong *w) {
    struct FigHangs *h = of; FigBuilt b = {0}; const char *why = NULL, *name = rig_words(h->m, "%s_link", fig_word(h->m, r->name));
    if (!h->n->shop || !h->n->shop->link(h->n->shop->of, h->m, name, r->mat, t->pts, t->r, t->seg, t->closed, &b, &why)) { *w = (PhWrong){r->span, why ? why : FIG_LATER "links", NULL}; return NULL; }
    return kept(h, name, &b);
}
static const FigMap *map_of(const FigMaps *l, const char *name) { for (size_t i = 0; l && i < l->n; i++) if (!strcmp(l->p[i].material, name)) return &l->p[i]; return NULL; }
static const FigMaps *maps_of(const PhAsset *a) { return &((const FigBuilt *)a->of)->maps; }
static bool same(void *of, const Figure *f, const char *name, const PhAsset *a, const char *mat) {
    const FigMap *x = map_of(((struct FigHangs *)of)->maps, name), *y = map_of(maps_of(a), mat);
    (void)f;
    if (!x || !y) return !x && !y;
    for (int i = 0; i < FIG_KINDS; i++) if (x->file[i].n != y->file[i].n || (x->file[i].n && memcmp(x->file[i].p, y->file[i].p, x->file[i].n))) return false;
    return true;
}
static void joined(void *of, Mem *m, Figure *f, const char *name, const PhAsset *a, const char *mat) {
    struct FigHangs *h = of; const FigMap *x = map_of(maps_of(a), mat);
    (void)f;
    if (!x || !h->maps) return;
    FigMap own = *x;
    own.material = name;
    PUSH(m, *h->maps, own);
}
static bool onto(void *of, Mem *m, const PhAsset *a, const char *mat, Json *to) {
    const FigBuilt *b = a->of; const struct FigHangs *h = of;
    for (size_t i = 0; i < b->worn.n; i++) {
        if (!recipe_is(b->worn.p[i].name, mat)) continue;
        if (to) fig_stuff(m, &b->worn.p[i], h->n->stuffs, to);
        return true;
    }
    return false;
}
static PhShop shop_of(struct FigHangs *h) { return (PhShop){.of = h, .built = built, .link = link_, .same = same, .joined = joined, .onto = onto, .near = h->n->near}; }
static bool told(const struct FigHangs *h, const PhWrong *w, bool ok, RSpan *at, const char **why) {
    // That an asset cannot be made comes before what is not there without it.
    if (h->why) { *at = h->at; *why = h->why; return false; }
    if (!ok) { *at = w->at; *why = w->why; }
    return ok;
}

bool fig_hung(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, FigMade *made, RSpan *at, const char **why) {
    struct FigHangs h = {.m = m, .n = n, .maps = &made->maps}; PhShop shop = shop_of(&h); const PlaceAsk places = fig_places(m, f, n->near); PhHanged out; PhWrong w = {0}; size_t cap = 0;
    shop.places = &places;
    // Hair has not grown yet, so nothing of it is in the way.
    if (!told(&h, &w, phys_hanged(m, f, f, r->hung, &shop, n->threads, &out, &w), at, why)) return false;
    phys_onto(m, &out, f, &shop);
    // A sparser version has none of its body's pictures, but those of what hangs on it.
    made->lent = mem_grow(m, NULL, &cap, made->many + 1, sizeof *made->lent);
    for (size_t i = 0; i < made->many; i++) { made->lent[i] = (FigMaps){0}; h.maps = &made->lent[i]; phys_onto(m, &out, &made->lods[i], &shop); }
    return true;
}
bool fig_let_go(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, FigMaps *maps, RSpan *at, const char **why) {
    struct FigHangs h = {.m = m, .n = n, .maps = maps}; const PhShop shop = shop_of(&h); PhWrong w = {0};
    *at = r->span;
    if (r->stage) {
        const PhAsset *a = shop.built(shop.of, fig_word(m, r->stage->of));
        if (!a) { if (!h.why) h.why = "the asset its stages are of is not there"; if (!h.at.line) h.at = r->span; return told(&h, &w, false, at, why); }
        return told(&h, &w, stages_figure(m, fig_word(m, r->name), r->stage, a, &shop, n->threads, f, &w), at, why);
    }
    return told(&h, &w, phys_figure(m, r->name, r->span, r->sim, &shop, n->threads, f, &w), at, why);
}
bool fig_fallen(Mem *m, const Figure *f, Clip *c, const RRagdoll *want, NearAsk near, const LevelAsk *level, unsigned threads, const char **why) {
    return phys_ragdoll(m, f, f, c, want, near, level, threads, why);       // no hair has grown yet
}
void fig_plumb(Mem *m, Figure *f, size_t joint, size_t up, V3 at, V3 side, V3s pts) { PUSH(m, f->hung, harness_plumb(m, f->joints, joint, up, at, side, pts)); }

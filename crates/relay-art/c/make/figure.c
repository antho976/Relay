// Whole figures: c/fig is asked for each a recipe has, with the parts and shapes that are made as an asset's are. src/engine.rs, `figures`.
#include "make/in.h"
#include "comb/made.h"
#include "stuff/own.h"
#include "fig/ask.h"
#include "stuff/asks.h"
#include "make/figure.h"
#include "make/forged.h"
#include "fig/cloths.h"
#include "fig/kept.h"
#include "folk/ask.h"
bool groom_hairy(const char *mat);                               // groom/in.h

const struct HeadLore *skull_lore(Mem *m, unsigned threads);     // human/skull.h, whose names and all.h's do not go together
const Pelt *beast_pelt(const void *bodies, const RBeast *of);   // beast/pelt.h, the same
const void *beast_strew(const void *bodies, Mem *m, const RBeast *of, PeltRow row, V3s at, Tris tris, Floats px, unsigned threads);
const void *bird_plumes(Mem *m, const RBird *of, V3s at, Tris tris, unsigned threads);     // bird/plume.h, the same
void bird_plume(const RBird *of, Text marks, const void *laid, V3s p, V3s n, const float (*still)[6], float px, PlumeSaid *out);
const GrowthGround *fig_ground(const struct HeadLore *l);       // fig/people.c
typedef struct { MakeNeeds *needs; const RAssetRecipes *assets; const RFigureRecipes *figures; const struct HeadLore *lore; Mem *m; StuffKit kit; Stuffs stuffs; bool ground; FolkAsk folk; FigMaps crowd; uint8_t crowd_is[32]; } Ask;
// crowd: the pictures of the crowd that was asked for last, and which one that is.

/// Made once, with no lock of its own: figures are made one after another, and an asset comes here only through fig/fallen.c, which holds its lock.
static const struct HeadLore *lore(void *of) { Ask *a = of; if (!a->lore) a->lore = skull_lore(a->m, a->needs->tool->threads); return a->lore; }
Makers make_by(const MakeNeeds *n) { Makers by = n->by; by.alone = fig_cloths_within(); return by; }
static bool shape(void *of, Mem *m, const RShape *s, Mesh *out, const char **why) {
    const Ask *a = of; const Makers by = make_by(a->needs); Mem own;
    mem_open(&own);
    const Shape is = make_shape(&own, s, &a->needs->kit); const Why bad = shape_mesh(&own, &is, &by, out);
    if (bad) *why = make_say(m, "%s", bad), *out = (Mesh){0};
    MEM_KEEP(m, &own, MEM_ROOT(*out));
    return !bad;
}
static bool part(void *of, Mem *m, const RPart *p, const char *asset, uint32_t index, uint32_t slot, uint32_t inner, Mesh *out, const char **why) {
    Placing at = {.xf = p->xf, .grain = p->grain, .box_uv = p->uv == UV_BOX, .uvscale = p->uvscale, .wear_all = p->wear_all, .offset = p->offset, .sharp = p->sharp.is ? p->sharp.v : 0.};
    Mem own;
    mem_open(&own);
    const bool ok = shape(of, &own, &p->shape, out, why);
    if (ok) solid_placed(&own, out, &at, asset, index, slot, inner);
    MEM_KEEP(m, &own, MEM_ROOT(*out), MEM_ROOT(*why));
    return ok;
}

// ---- paint
static const Marked *marked(const void *bodies, const RHideMarks *of) { (void)bodies; return of ? of->made : NULL; }
static void kitted(Ask *a, bool person) {
    if (person && !a->ground) { a->kit.ground = fig_ground(lore(a)); a->ground = true; }
}
static void taken(Mem *m, const Maps *x, FigMaps *out, unsigned threads) {
    size_t cap = 0;
    Maps *made = mem_grow(m, NULL, &cap, 1, sizeof *made);
    *made = *x;
    made->others = (MapsList){0};
    FigMap k = {.material = x->material, .size = x->size, .within = x->out == OUT_GLB || x->out == OUT_BOTH, .grained = x->grained, .metres = x->metres, .strength = x->strength, .made = made};
    static const PicIs is[FIG_KINDS] = {PIC_COLOR, PIC_NORMAL, PIC_ORM, PIC_GLOW, PIC_GRAIN, PIC_CLEAR};
    for (int i = 0; i < FIG_KINDS; i++) { const Bytes *b = sheet_pic(x, is[i]); if (b) k.file[i] = *b; }
    if (x->out != OUT_GLB) { const SheetFiles l = sheet_beside(m, x, false, grain_file, threads); for (size_t i = 0; i < l.n; i++) PUSH(m, k.beside, ((FigBeside){l.p[i].end, l.p[i].b})); }
    PUSH(m, *out, k);
}
static bool paint(void *of, Mem *m, const char *name, Mesh *mesh, FigNotes *mats, const RTexture *t, const FigHigh *high, double shade, FigMaps *out, const char **why) {
    Ask *a = of; MakeTool *tool = a->needs->tool; Maps maps = {0}; Words names = {0}; SheetHigh from = {0};
    kitted(a, true);
    Sheet s = make_sheet(m, t, &a->kit); SheetWith with = {.stuffs = &a->stuffs, .kept = tool->kept, .threads = tool->threads};
    for (size_t i = 0; i < mats->n; i++) PUSH(m, names, mats->p[i]);
    if (high) { from.mesh = high->mesh; from.own = high->own; for (size_t i = 0; i < high->mats->n; i++) PUSH(m, from.names, high->mats->p[i]); }
    const char *bad = own_refused(m, &s, names, mesh, tool->threads);
    if (!bad) bad = sheet_apply(m, name, mesh, &names, high ? &from : NULL, (SheetPaint){.t = &s}, shade, &with, &maps);
    if (bad) { *why = bad; return false; }
    *mats = (FigNotes){0};
    for (size_t i = 0; i < names.n; i++) PUSH(m, *mats, names.p[i]);
    taken(m, &maps, out, tool->threads);
    for (size_t i = 0; i < maps.others.n; i++) taken(m, &maps.others.p[i], out, tool->threads);
    return true;
}
static void sized(void *of, Mem *m, RTexture *t, const Mesh *mesh, const FigNotes *mats) {
    const Ask *a = of; const Sheet s = make_sheet(m, t, &a->kit); Sheet less; Words names = {0};
    for (size_t i = 0; i < mats->n; i++) PUSH(m, names, mats->p[i]);
    const bool is = sheet_small(m, &s, &less) || sheet_enough(m, &s, mesh, names, &less);
    // Seen whole on a small picture half of a draft's usual pixels are as many as can be told apart.
    const uint32_t px = t->rough && t->shown.is && t->shown.v <= 640 ? 512 : UINT32_MAX;
    if (!is && !t->rough) return;
    RTexSets sets = {0};
    for (size_t i = 0; i < t->sets.n; i++) {
        PUSH(m, sets, t->sets.p[i]);
        if (is) { sets.p[i].size = less.sets.p[i].size; sets.p[i].margin = less.sets.p[i].margin; }
        if (sets.p[i].size > px) sets.p[i].size = px;
    }
    t->sets = sets;
    if (is) { t->size = less.size; t->margin = less.margin; t->auto_ = false; }
    if (t->size > px) t->size = px;
    t->quick.is = t->shown.is = false;
}
static bool tones(void *of, Mem *m, const RMat *mat, const Mesh *mesh, V3s at, V3s up, V3s *out) {
    Ask *a = of; Coats coats = stuff_coats(m, &mat->layers, &a->kit);
    SIZED(m, *out, at.n);
    return !tone_at(coats, paint_frames(m, mesh), &a->stuffs.above, &a->stuffs.scans, 0, at, up, a->needs->tool->threads, *out);
}
static bool tone(void *of, const RMat *mat, D3 *out) {
    Ask *a = of; Mem own; bool is = false;
    mem_open(&own);
    Coats coats = stuff_coats(&own, &mat->layers, &a->kit);
    for (size_t i = 0; i < coats.n && !is; i++) {
        const Paint *p = &coats.p[i].color;
        if (p->is == PAINT_ONE) { *out = p->one; is = true; }
        else if (p->is == PAINT_RAMP) { *out = AT(p->colours, p->colours.n / 2); is = true; }
        else if (p->is == PAINT_SCAN && ((const What *)p->scan)->is == STUFF_ADOPT) { Why why; const AdoptFile *f = adopt_find(a->kit.adopts, ((const AdoptedAsk *)p->scan)->path, &why); if (f) { const V3 c = adopt_look(f).color; *out = d3((double)c.c[0], (double)c.c[1], (double)c.c[2]); is = true; } }
        else if (p->is == PAINT_SCAN && ((const What *)p->scan)->is == STUFF_PRINT) { *out = stuff_print_plain(((const PrintAsk *)p->scan)->of); is = true; }
        else if (p->is == PAINT_SCAN && ((const What *)p->scan)->is == STUFF_GLOBE) { *out = ((const GlobeAsk *)p->scan)->of->color; is = true; }
        else if (p->is == PAINT_SCAN) { const ScanAsk *k = p->scan; *out = scan_plain(&k->tint, k->number); is = true; }
    }
    mem_close(&own);
    return is;
}
static void loops(Mem *m, const Letters *l, FigLoops *out) { for (size_t i = 0; i < l->n; i++) { PUSH(m, *out, l->p[i].outer); for (size_t k = 0; k < l->p[i].holes.n; k++) PUSH(m, *out, l->p[i].holes.p[k]); } }
static bool regions(void *of, Mem *m, FigLoops in, FigLoops *out) {
    Ask *a = of; Flats l = {0};
    for (size_t i = 0; i < in.n; i++) PUSH(m, l, in.p[i]);
    Letters all = letter_regions(m, l, &a->needs->tool->flat);
    loops(m, &all, out);
    return true;
}
static bool svg(void *of, Mem *m, const char *path, FigLoops *out, const char **why) {
    Flats l = {0}; Why bad = letter_svg(m, path, NULL, &l);
    (void)of;
    for (size_t i = 0; !bad && i < l.n; i++) PUSH(m, *out, l.p[i]);
    *why = bad;
    return !bad;
}
static bool text(void *of, Mem *m, const char *words, const char *font, FigLoops *out, const char **why) {
    Ask *a = of; Letters l = {0}; Why bad = letter_written(m, words, 1., font, 1., 0., 0.10, &make_fonts, &a->needs->tool->flat, &l);
    if (!bad) loops(m, &l, out);
    *why = bad;
    return !bad;
}
static bool bytes(void *of, Text path, Bytes *out, const char **name) {
    const MakeReads *l = &((const Ask *)of)->needs->files;
    for (size_t i = 0; i < l->n; i++) if (recipe_alike(l->p[i].path, path)) { *out = l->p[i].bytes; *name = l->p[i].name; return true; }
    return false;
}
static ShelfKey files_key(const MakeReads *l, ShelfKey key) {
    for (size_t i = 0; i < l->n; i++) { key = shelf_key_with(&key, l->p[i].path.p, l->p[i].path.n); key = shelf_key_with(&key, l->p[i].key.c, sizeof l->p[i].key.c); }
    return key;
}
static void files(void *of, uint8_t key[32]) { const ShelfKey k = files_key(&((const Ask *)of)->needs->files, shelf_key("", 0)); memcpy(key, k.b, sizeof k.b); }
static const FigShelf ON_SHELF;
// ---- the recipe's own assets, for what hangs and what falls
static void handed(Mem *m, const MakeBuilt *b, const char *name, FigBuilt *out, unsigned threads) {
    *out = (FigBuilt){.name = name, .mesh = b->mesh, .worn = b->worn};
    for (size_t i = 0; i < b->mats.n; i++) PUSH(m, out->mats, b->mats.p[i]);
    for (size_t i = 0; i < b->pieces.n; i++) {
        FigPiece p = {.mesh = b->pieces.p[i].mesh, .at = b->pieces.p[i].at};
        for (size_t k = 0; k < b->pieces.p[i].mats.n; k++) PUSH(m, p.mats, b->pieces.p[i].mats.p[k]);
        PUSH(m, out->pieces, p);
    }
    if (!b->painted) return;
    taken(m, &b->maps, &out->maps, threads);
    for (size_t i = 0; i < b->maps.others.n; i++) taken(m, &b->maps.others.p[i], &out->maps, threads);
}
static bool built(void *of, Mem *m, const char *name, FigBuilt *out, RSpan *at, const char **why) {
    Ask *a = of; MakeBuilt b;
    for (size_t i = 0; i < a->assets->n; i++) {
        const RAssetRecipe *r = &a->assets->p[i];
        if (!r->done || !recipe_is(r->name, name)) continue;
        Why bad = make_built(a->needs->tool, m, r, a->needs, &b, at);
        if (bad) { *why = bad; return false; }
        handed(m, &b, name, out, a->needs->tool->threads);
        out->level = r->done->collide.is == R_COLLIDE_MESH || r->done->collide.is == R_COLLIDE_NO;
        return true;
    }
    return false;
}
static bool linked(void *of, Mem *m, const char *name, Text mat, D3s pts, double r, uint32_t seg, bool closed, FigBuilt *out, const char **why) {
    Ask *a = of; MakeBuilt b; RSpan at; Reals radii = {0};
    for (size_t i = 0; i < pts.n; i++) PUSH(m, radii, r);
    RParts parts = {0};
    PUSH(m, parts, ((RPart){.shape = {.is = R_SHAPE_TUBE, .tube = {.pts = pts, .radii = radii, .seg = seg, .cap = true, .closed = closed}}, .mat = mat, .xf = xf_none(), .uv = UV_KEPT, .uvscale = 1.}));
    RDone done = {.collide = {.is = R_COLLIDE_HULL}, .ao = 0., .sharp = 50.};
    const RAssetRecipe one = {.name = {name, strlen(name)}, .parts = parts, .done = &done};
    Why bad = make_built(a->needs->tool, m, &one, a->needs, &b, &at);
    if (bad) { *why = bad; return false; }
    handed(m, &b, name, out, a->needs->tool->threads);
    return true;
}
static bool high(void *of, Mem *m, const char *name, const RTexture *t, const FigNotes *mats, double sharp, Mesh *out, FigNotes *names, RSpan *at, const char **why) {
    Ask *a = of; Words had = {0}, all;
    for (size_t i = 0; i < mats->n; i++) PUSH(m, had, mats->p[i]);
    Mem own;
    mem_open(&own);
    *why = make_high(a->needs->tool, &own, a->needs, name, t, &had, sharp, out, &all, at);
    if (*why) *out = (Mesh){0}, all = (Words){0};
    MEM_KEEP(m, &own, MEM_ROOT(*out), MEM_ROOT(all), MEM_ROOT(*why));
    if (*why) return false;
    for (size_t i = 0; i < all.n; i++) PUSH(m, *names, all.p[i]);
    return true;
}
// ---- one of a crowd (c/folk)
static bool folk_piece(void *of, Mem *m, const RFigureRecipe *r, bool still, FigAll *out, const char **why) {
    Ask *a = of; const FigWant want = {.still = still}; FigNotes unmade = {0}; MakeWrong wrong = {0};
    // As it is, whatever look the game has: a look takes the pictures that a crowd is made of.
    RFigureRecipe plain = *r;
    plain.look = NULL;
    if (make_figure_all(a->needs, m, &plain, &want, out, &unmade, &wrong)) return true;
    *why = wrong.message;
    return false;
}
static void folk_pictures(void *of, Mem *m, const char *material, const FolkSheet *sheet, size_t drawings, FigMaps *out) {
    const Ask *a = of; static const PicIs is[3] = {PIC_COLOR, PIC_NORMAL, PIC_ORM}; Maps x = {.size = sheet->side, .said = {.size = sheet->side, .coverage = 1.f, .stretch = 1.f, .worst_stretch = 1.f, .px_per_m = sheet->px, .mean = roundf(sheet->mean * 1e3f) / 1e3f}, .material = material, .green = GREEN_UNREAL, .out = OUT_PNG};
    for (int i = 0; i < 3; i++) if (sheet->png[i].n) PUSH(m, x.files, ((Pic){is[i], sheet->png[i]}));
    taken(m, &x, out, a->needs->tool->threads);
    out->p[out->n - 1].drawings = drawings;
}
static bool crowd_maps(Ask *a, Mem *m, const RFigureRecipe *r, FigMaps *out, const char **why);
static void folk_looked_at(void *of, Mem *m, const GuiseSheet *sheet, FigMaps *out) { GuiseSheets all = {0}; PUSH(m, all, *sheet); make_guise_maps(of, m, &all, &(FigMaps){0}, false, out); }
static bool one_of_folk(void *of, Mem *m, const RFigureRecipe *r, struct Figure *out, struct Figure **lods, size_t *many, FigMaps *maps, const char **why) {
    Ask *a = of; struct Figure *less; size_t n;
    return folk_person(&a->folk, m, r, out, lods ? lods : &less, many ? many : &n, why) && (!maps || crowd_maps(a, m, r, maps, why));
}
/// Who asks for figures, for as long as a recipe is made: its assets ask for bodies too, for what falls on them.
struct MakeCloth { Ask a; FigPaint painting; FigShop shop; FigAsk with; };
void make_cloths(MakeNeeds *needs, const CallStore *said) {
    struct MakeCloth *c = NEW(&needs->mem, struct MakeCloth, {.a = {.needs = needs, .assets = &said->recipe.assets, .figures = &said->recipe.figures, .lore = said->lore, .m = &needs->mem, .kit = needs->kit}});
    Ask *a = &c->a;
    a->folk = (FolkAsk){.of = a, .threads = needs->tool->threads, .m = &needs->mem, .lore = lore, .piece = folk_piece, .maps = folk_pictures, .looked = folk_looked_at};
    a->kit.marked = marked;
    a->kit.pelt = beast_pelt;
    a->kit.strew = beast_strew;
    a->kit.plumes = bird_plumes;
    a->kit.plume = bird_plume;
    a->stuffs = stuff_ways(&a->kit);
    c->painting = (FigPaint){a, sized, paint, tones, tone, regions, svg, text, high};
    c->shop = (FigShop){a, built, linked};
    c->with = (FigAsk){.of = a, .threads = needs->tool->threads, .run = said->run, .lore = lore, .part = part, .shape = shape, .bytes = bytes, .files = files, .hollows = needs->tool->hollows, .stuffs = &make_stuffs, .paint = &c->painting, .shop = &c->shop, .pictures = make_guise_maps, .shelf = needs->tool->shelf.dir ? &ON_SHELF : NULL, .folk = one_of_folk};
    c->with.cloths = fig_cloths(&c->with);
    needs->cloth = c;
    comb_colored(&said->recipe, needs);
    needs->said = said;
}
void make_cloths_said(MakeNeeds *n, Mem *m, const RAssetRecipe *a, ClothTolds *out) { for (size_t i = 0; n->cloth && i < a->parts.n; i++) fig_cloth_told(n->cloth->with.cloths, m, &a->parts.p[i].shape, i, out); }
void make_cloths_done(MakeNeeds *n) { if (n->cloth) fig_cloths_done(n->cloth->with.cloths); n->cloth = NULL; }
Why make_cloth(MakeNeeds *n, Mem *m, const Shape *s, Mesh *out) {
    if (!n->cloth) return CALL_LATER "cloth here";             // who asks for an asset by itself, without its recipe (ask/made.c), has no figures to lay it on
    if (s->is == SHAPE_CLOTH) return fig_cloth_mesh(n->cloth->with.cloths, m, s->other, out);
    Mesh all; Why why = fig_body_mesh(n->cloth->with.cloths, m, s->other, &all);
    if (!why) *out = solid_plain(m, &all, n->tool->threads);
    return why;
}
const char *open_taken(Mem *m, FigCloths *c, const ROpenTaken *t, unsigned threads, Mesh *out);          // open/steps.h and open.h, the same: a body has other words there
const char *open_loose(Mem *m, const Mesh *solid, const ROpenPieces *p, unsigned threads, Mesh *out);
void open_bounds(Mem *m, const Mesh *of, V3s *lo, V3s *hi);
Why make_opened(MakeNeeds *n, Mem *m, const ROp *o, const Makers *by, Mesh *out) {
    if (o->is == OP_TAKEN) return n->cloth ? open_taken(m, n->cloth->with.cloths, &o->taken, by->threads, out) : CALL_LATER "a figure's part here";
    Mesh of; const Shape shape = make_shape(m, &o->pieces.of, &n->kit); Why why = model_thinned(m, &shape, by, 0, &of);
    return why ? why : open_loose(m, &of, &o->pieces, by->threads, out);
}
void make_shells(Mem *m, const Mesh *of, V3s *lo, V3s *hi) { open_bounds(m, of, lo, hi); }
Why make_hat(MakeNeeds *n, Mem *m, const RHat *h, unsigned threads, Mesh *out) {
    V3s pts = {0}; V3 neck; Mesh with; Why why;
    if (!n->cloth) return CALL_LATER "a hat here";
    if ((why = fig_cloth_head(n->cloth->with.cloths, m, &h->on, &pts, &neck))) return why;
    if (!h->with.is) return make_hatted(m, h, pts, neck, NULL, threads, out);
    // Nothing is made for a head that is none.
    if ((why = make_hatted(m, &(RHat){.kind = h->kind}, pts, neck, NULL, threads, NULL))) return why;
    const Shape of = make_shape(m, &h->with.v.a, &n->kit); const Makers by = make_by(n);
    why = shape_mesh(m, &of, &by, &with);
    return why ? why : make_hatted(m, h, pts, neck, &with, threads, out);
}
void make_figure_maps(Mem *m, const Maps *of, FigMaps *out, unsigned threads) { for (size_t i = 0; i <= of->others.n; i++) taken(m, i ? &of->others.p[i - 1] : of, out, threads); }
// ---- on the shelf
typedef struct { Bytes name, says; bool in; } Told;
LIST(Told, Tolds);
static void tell(Mem *m, Tolds *all, const Text *name, const Way *w, const void *of) {
    Told x = {0};
    recipe_say_whole(m, &x.name, recipe_way_Text(), name);
    recipe_say_whole(m, &x.says, w, of);
    PUSH(m, *all, x);
}
/// A name as it stands in what is said, without its two quotes.
static bool names(const Bytes *in, const Told *x) { return x->name.n > 2 && memmem(in->p, in->n, x->name.p + 1, x->name.n - 2); }
/// Of all that a figure is made from: what is said of it and of every asset and figure of the recipe that it names, or that one of those names (what hangs
/// on it, falls on it, lies round it), of every model file the recipe reads, and of how much of it is asked for. Too much rather than too little:
/// what is not in here would be answered from the shelf when it is another. A name is looked for in all that is said, wherever it stands.
/// All that is said is 100 MB of a figure with sculpted parts, so it is let go as soon as the key is made.
static ShelfKey made_as_said(const Ask *a, const Bytes is, const Text *own) {
    Tolds all = {0}; Mem said, *m = &said;
    mem_open(m);
    ShelfKey key = shelf_key(is.p, is.n);
    for (size_t i = 0; i < a->assets->n; i++) tell(m, &all, &a->assets->p[i].name, recipe_way_RAssetRecipe(), &a->assets->p[i]);
    for (size_t i = 0; i < a->figures->n; i++) if (!own || !recipe_alike(a->figures->p[i].name, *own)) tell(m, &all, &a->figures->p[i].name, recipe_way_RFigureRecipe(), &a->figures->p[i]);
    Ids look = {0};
    for (size_t at = 0; at <= look.n; at++) {
        const Bytes *in = at ? &all.p[look.p[at - 1]].says : &is;
        for (size_t i = 0; i < all.n; i++) if (!all.p[i].in && names(in, &all.p[i])) { all.p[i].in = true; PUSH(m, look, (uint32_t)i); }
    }
    for (size_t i = 0; i < all.n; i++) if (all.p[i].in) key = shelf_key_with(&key, all.p[i].says.p, all.p[i].says.n);
    mem_close(m);
    return files_key(&a->needs->files, key);
}
static ShelfKey made_of(const Ask *a, const RFigureRecipe *r) {
    Mem said; Bytes is = {0};
    mem_open(&said);
    recipe_say_whole(&said, &is, recipe_way_RFigureRecipe(), r);
    const ShelfKey key = made_as_said(a, is, &r->name);
    mem_close(&said);
    return key;
}
/// Of so much of it as is asked for; `made`: `made_of` it.
static ShelfKey wanted_key(const ShelfKey *made, const FigWant *want) {
    const uint8_t still = want->still;
    ShelfKey key = shelf_key_with(made, &still, 1);
    for (size_t i = 0; i < want->many; i++) key = shelf_key_with(&key, want->clips[i], strlen(want->clips[i]) + 1);
    return key;
}
/// Of a figure's body, before it has clips and paint: of what it is painted with only that it is, and nothing that is done to it after (`fig_body`
/// asks no more of a recipe: src/engine.rs, `body_key`).
static ShelfKey body_key(Mem *m, const Ask *a, const RFigureRecipe *r) {
    RFigureRecipe b = *r;
    b.clips = (RClipRecipes){0}; b.blend = (typeof(b.blend)){0}; b.stuffs = (RStuffs){0}; b.texture = NULL; b.look = NULL;
    b.grooms = (typeof(b.grooms)){0}; b.hairs = (typeof(b.hairs)){0}; b.hides = (typeof(b.hides)){0}; b.stains = (typeof(b.stains)){0}; b.inks = (typeof(b.inks)){0}; b.hung = (typeof(b.hung)){0};
    if (r->done) { RFinish *d = NEW(m, RFinish, {0}); *d = *r->done; d->lods = (Reals){0}; d->tris = (RU32Opt){0}; b.done = d; }
    if (b.draft == DRAFT_MAY) b.draft = DRAFT_NO;                   // that is asked only of what comes after
    const uint8_t painted = r->texture != NULL;
    const ShelfKey key = made_of(a, &b);
    return shelf_key_with(&key, &painted, 1);
}
/// What `fill` writes, on the shelf.
static void shelved(Mem *m, Shelf *shelf, const char *kind, const ShelfKey *key, bool (*fill)(Mem *m, Bytes *to, const void *of), const void *of) {
    Bytes b;
    shelf_begin(m, &b, (size_t)1 << 20);
    if (fill(m, &b, of)) shelf_end(m, shelf, kind, key, &b);
}
static ShelfKey thing_key(Mem *m, const Ask *a, const RFigureRecipe *r, const uint8_t *more) { const ShelfKey key = body_key(m, a, r); return more ? shelf_key_with(&key, more, 32) : key; }
static bool had(void *of, Mem *m, const RFigureRecipe *r, const char *kind, const uint8_t *more, Bytes *out) {
    const Ask *a = of; const ShelfKey key = thing_key(m, a, r, more);
    return shelf_get(m, &a->needs->tool->shelf, kind, &key, out);
}
static void keep(void *of, const RFigureRecipe *r, const char *kind, const uint8_t *more, double begun, bool (*fill)(Mem *m, Bytes *to, const void *what), const void *what) {
    const Ask *a = of; Shelf *shelf = &a->needs->tool->shelf; Mem own;
    if ((make_now() - begun) * 1e3 < shelf->worth) return;
    mem_open(&own);
    const ShelfKey key = thing_key(&own, a, r, more);
    shelved(&own, shelf, kind, &key, fill, what);
    mem_close(&own);
}
/// Of what is no figure's own, as a fall of cloth: by its recipe.
static bool had_said(void *of, Mem *m, const char *kind, Bytes is, Bytes *out) {
    const Ask *a = of; const ShelfKey key = made_as_said(a, is, NULL);
    return shelf_get(m, &a->needs->tool->shelf, kind, &key, out);
}
static void keep_said(void *of, const char *kind, Bytes is, double begun, bool (*fill)(Mem *m, Bytes *to, const void *what), const void *what) {
    const Ask *a = of; Shelf *shelf = &a->needs->tool->shelf; Mem own;
    if ((make_now() - begun) * 1e3 < shelf->worth) return;
    mem_open(&own);
    const ShelfKey key = made_as_said(a, is, NULL);
    shelved(&own, shelf, kind, &key, fill, what);
    mem_close(&own);
}
static bool had_named(void *of, Mem *m, const char *kind, Text name, Bytes *out) {
    const Ask *a = of; const ShelfKey key = shelf_key(name.p, name.n);
    return shelf_get(m, &a->needs->tool->shelf, kind, &key, out);
}
static void keep_named(void *of, const char *kind, Text name, bool (*fill)(Mem *m, Bytes *to, const void *what), const void *what) {
    const Ask *a = of; const ShelfKey key = shelf_key(name.p, name.n); Mem own;
    mem_open(&own);
    shelved(&own, &a->needs->tool->shelf, kind, &key, fill, what);
    mem_close(&own);
}
static bool had_known(void *of, Mem *m, const char *kind, const uint8_t key[32], Bytes *out) {
    const Ask *a = of; ShelfKey is;
    memcpy(is.b, key, sizeof is.b);
    return shelf_get(m, &a->needs->tool->shelf, kind, &is, out);
}
/// Such a thing is asked for by each clip and each picture of a figure: what took two fifths of what another has to is worth it.
static void keep_known(void *of, const char *kind, const uint8_t key[32], double begun, bool (*fill)(Mem *m, Bytes *to, const void *what), const void *what) {
    const Ask *a = of; Shelf *shelf = &a->needs->tool->shelf; Mem own; ShelfKey is;
    if ((make_now() - begun) * 1e3 < 0.4 * shelf->worth) return;
    memcpy(is.b, key, sizeof is.b);
    mem_open(&own);
    shelved(&own, shelf, kind, &is, fill, what);
    mem_close(&own);
}
static const FigShelf ON_SHELF = {had, keep, had_said, keep_said, make_now, had_named, keep_named, had_known, keep_known};
typedef struct { const FigAll *all; const FigNotes *unmade; bool folk; } Finished_;
/// The pictures of a crowd are all of theirs: none of them is written down with a sheet of its own.
static bool all_fill(Mem *m, Bytes *to, const void *of) { const Finished_ *x = of; FigAll all = *x->all; if (x->folk) all.maps = (FigMaps){0}; return fig_keep(m, to, &all, x->unmade); }
/// A whole one that lies there. `unmade` stays as it was when none does.
static bool lies(Mem *m, const Shelf *shelf, const ShelfKey *key, FigAll *out, FigNotes *unmade) {
    Mem own; Bytes there;
    mem_open(&own);
    const bool is = shelf_get(&own, shelf, "figure", key, &there) && fig_kept(m, there.p, there.n, out, unmade);
    if (is) memcpy(out->key, key->b, sizeof key->b);
    mem_close(&own);
    return is;
}
// ---- the pictures that a crowd shares
/// By all that its pieces are made on, and what that names; and by the crowd, which says who wears them.
static ShelfKey crowd_key(Mem *m, const Ask *a, const RFigureRecipe *r, const FolkSaid *said) {
    Bytes is = {0};
    for (size_t i = 0; i < said->pieces.n; i++) if (said->pieces.p[i].on) recipe_say_whole(m, &is, recipe_way_RFigureRecipe(), said->pieces.p[i].on);
    const ShelfKey key = made_as_said(a, is, NULL);
    return shelf_key_with(&key, r->folk->of.key, 32);
}
static bool maps_fill(Mem *m, Bytes *to, const void *of) { return fig_maps_keep(m, to, of); }
/// They lie there by themselves, once for all of the crowd, and are read once for as long as a recipe is made. Who asked to see one of them waited
/// until every coat of the village was cut and painted again: 9 s for a crowd of four.
static bool crowd_maps(Ask *a, Mem *m, const RFigureRecipe *r, FigMaps *out, const char **why) {
    Shelf *shelf = &a->needs->tool->shelf; const FolkSaid *said = folk_of(r, NULL); Mem own; Bytes there;
    if (!shelf->dir || !said) return folk_maps(&a->folk, m, r, out, why);
    if (!a->crowd.n || memcmp(a->crowd_is, r->folk->of.key, 32)) {
        mem_open(&own);
        const ShelfKey key = crowd_key(&own, a, r, said);
        a->crowd = (FigMaps){0};
        const bool is = shelf_get(&own, shelf, "crowd", &key, &there) && fig_maps_kept(a->m, there.p, there.n, &a->crowd);
        if (!is && folk_maps(&a->folk, a->m, r, &a->crowd, why)) shelved(&own, shelf, "crowd", &key, maps_fill, &a->crowd);
        mem_close(&own);
        if (!a->crowd.n) return false;
        memcpy(a->crowd_is, r->folk->of.key, 32);
    }
    *out = (FigMaps){0};
    for (size_t i = 0; i < a->crowd.n; i++) PUSH(m, *out, a->crowd.p[i]);
    return true;
}
/// Whether so much of it as is wanted lies there; `key`: under which name it does or would, `whole`: under which all of it does.
/// `mark`: what else a draft hangs on, NULL for none.
static bool found(MakeNeeds *needs, Mem *own, Mem *m, const RFigureRecipe *r, const FigWant *want, const Bytes *mark, FigAll *out, FigNotes *unmade, ShelfKey *key, ShelfKey *whole) {
    const FigWant every = {0}; const Shelf *shelf = &needs->tool->shelf; Bytes said;
    if (fig_wants_all(r, want)) want = &every;
    const bool part = want->still || want->many;
    ShelfKey made = made_of(&needs->cloth->a, r);
    if (mark && mark->n) made = shelf_key_with(&made, mark->p, mark->n);
    *whole = wanted_key(&made, &every);
    *key = wanted_key(&made, want);
    if (!shelf->dir) return false;
    // Where any clip, or none, comes to the same as all of them, that is said beside the whole one.
    const uint8_t like = want->still ? FIG_STILL : FIG_ANY_CLIP;
    if (part && shelf_get(own, shelf, "alike", whole, &said) && said.n == 1 && said.p[0] & like) *key = *whole;
    const char *why;
    return lies(m, shelf, key, out, unmade) && (!r->folk || crowd_maps(&needs->cloth->a, m, r, &out->maps, &why));
}
// ---- for a quick look
static bool size_fill(Mem *m, Bytes *to, const void *of) { bytes_put(m, to, of, sizeof(uint32_t)); return true; }
/// How large it was painted last; 0: never, or it is not known any more.
static uint32_t size_of(Mem *m, const Ask *a, const RFigureRecipe *r) {
    uint8_t key[32]; Bytes there; uint32_t px = 0;
    if (!r->texture) return 0;
    fig_size_key(r, key);
    if (had((void *)a, m, r, "size", key, &there) && there.n == sizeof px) memcpy(&px, there.p, sizeof px);
    return px;
}
static void size_put(const Ask *a, const RFigureRecipe *r, uint32_t px) {
    Mem own; uint8_t key[32];
    if (!px || !r->texture || r->draft != DRAFT_NO || !a->needs->tool->shelf.dir) return;
    mem_open(&own);
    if (size_of(&own, a, r) != px) { fig_size_key(r, key); keep((void *)a, r, "size", key, -HUGE_VAL, size_fill, &px); }
    mem_close(&own);
}
static bool mark_of(Mem *m, const Ask *a, const RFigureRecipe *r, Bytes *out) { uint8_t key[32]; fig_mends_key(r, key); return had((void *)a, m, r, "mark", key, out); }
/// Whether it has no clip at all, so that nothing is left out of one that stands.
static bool alike_still(MakeNeeds *needs, Mem *own, const RFigureRecipe *r) {
    const FigWant still = {.still = true}, every = {0}; Bytes said;
    if (fig_wants_all(r, &still)) return true;
    const ShelfKey made = made_of(&needs->cloth->a, r), whole = wanted_key(&made, &every);
    return shelf_get(own, &needs->tool->shelf, "alike", &whole, &said) && said.n == 1 && said.p[0] & FIG_STILL;
}
bool make_figure_lies(MakeNeeds *needs, Mem *m, const RFigureRecipe *r, const FigWant *want, struct Figure *out, FigMaps *maps, FigNotes *unmade) {
    Mem own; FigAll all; ShelfKey key, whole; const Ask *a = &needs->cloth->a; Bytes mark;
    mem_open(&own);
    // One that stands was given nothing for its clothes; a draft of it has what the last one in its clips was given, and is made with that.
    const bool other = needs->tool->shelf.dir && ((want->still && !alike_still(needs, &own, r) && mark_of(&own, a, r, &mark)) || !make_as_painted(r->texture, size_of(&own, a, r)));
    const bool is = !other && found(needs, &own, m, r, want, NULL, &all, unmade, &key, &whole);
    if (is) make_sound(m, &all);
    mem_close(&own);
    if (is) { fig_put(out, &all); *maps = all.maps; }
    return is;
}
bool make_figure_all(MakeNeeds *needs, Mem *m, const RFigureRecipe *r, const FigWant *want, FigAll *out, FigNotes *unmade, MakeWrong *wrong) {
    RSpan at = {0}; const char *why = NULL; const FigWant every = {0};
    Shelf *shelf = &needs->tool->shelf; Mem own; ShelfKey key, whole;
    mem_open(&own);
    if (fig_wants_all(r, want)) want = &every;
    RFigureRecipe quick = *r; RTexture t; Bytes mark = {0};
    if (shelf->dir && r->draft == DRAFT_MAY) {
        // The pictures it was painted with last are there to be painted over, however large.
        const uint32_t px = size_of(&own, &needs->cloth->a, r);
        if (px) { t = *r->texture; t.quick.is = true; t.quick.v = px; t.shown.is = false; quick.texture = &t; r = &quick; }
        if (!mark_of(&own, &needs->cloth->a, r, &mark)) mark = (Bytes){0};
    }
    if (found(needs, &own, m, r, want, &mark, out, unmade, &key, &whole)) { make_sound(m, out); size_put(&needs->cloth->a, r, out->px); mem_close(&own); return true; }
    const double begun = make_now(); FigNotes left = {0};
    const bool ok = fig_complete(m, r, &needs->cloth->with, want, out, &left, &at, &why);
    if (ok) make_sound(m, out);
    if (!ok) *wrong = (MakeWrong){at.line, at.col, make_say(m, "%s", why), NULL};
    else if (shelf->dir && (make_now() - begun) * 1e3 >= shelf->worth) {
        // With nothing left out it is the whole one, whatever was asked for.
        if (!left.n) key = whole;
        const Finished_ is = {out, &left, r->folk != NULL}; uint8_t alike = (uint8_t)out->alike;
        shelved(&own, shelf, "figure", &key, all_fill, &is);
        if (!left.n && alike) shelf_put(shelf, "alike", &whole, &(Bytes){&alike, 1, 1});
    }
    if (ok) memcpy(out->key, key.b, sizeof key.b);
    if (ok) size_put(&needs->cloth->a, r, out->px);
    for (size_t i = 0; ok && i < left.n; i++) PUSH(m, *unmade, left.p[i]);
    mem_close(&own);
    return ok;
}
bool make_figure_begun(MakeNeeds *needs, const RFigureRecipe *r) {
    const Shelf *shelf = &needs->tool->shelf; Mem own; Bytes there;
    if (!shelf->dir) return false;
    mem_open(&own);
    const ShelfKey key = body_key(&own, &needs->cloth->a, r);
    const bool is = shelf_get(&own, shelf, "body", &key, &there);
    mem_close(&own);
    return is;
}
bool make_figure_body(MakeNeeds *needs, Mem *m, const RFigureRecipe *r, struct Figure *out, const char **why) { return fig_body_alone(m, r, &needs->cloth->with, out, why); }
bool make_figure_of(MakeNeeds *needs, Mem *m, const RFigureRecipe *r, const FigWant *want, struct Figure *out, FigMaps *maps, FigNotes *unmade, MakeWrong *wrong) {
    FigAll all;
    if (!make_figure_all(needs, m, r, want, &all, unmade, wrong)) return false;
    fig_put(out, &all);
    *maps = all.maps;
    return true;
}
bool make_figure(MakeNeeds *needs, Mem *m, const CallStore *said, const char *name, const FigWant *want, struct Figure *out, FigMaps *maps, FigNotes *unmade, MakeWrong *wrong) {
    for (size_t i = 0; i < said->recipe.figures.n; i++) {
        const RFigureRecipe *r = &said->recipe.figures.p[i];
        if (recipe_is(r->name, name)) return make_figure_of(needs, m, r, want, out, maps, unmade, wrong);
    }
    *wrong = (MakeWrong){0, 0, make_say(m, "the recipe has no figure named %s", name), NULL};
    return false;
}
bool make_figure_file(MakeNeeds *needs, Mem *m, const CallStore *said, const char *name, const FigWant *want, Bytes *glb, FigNotes *unmade, MakeWrong *wrong) {
    for (size_t i = 0; i < said->recipe.figures.n; i++) {
        const RFigureRecipe *r = &said->recipe.figures.p[i]; FigAll all;
        if (!recipe_is(r->name, name)) continue;
        if (!make_figure_all(needs, m, r, want, &all, unmade, wrong)) return false;
        *glb = fig_all_glb(m, &all);
        return true;
    }
    *wrong = (MakeWrong){0, 0, make_say(m, "the recipe has no figure named %s", name), NULL};
    return false;
}
bool make_figures(MakeNeeds *needs, Mem *m, const CallStore *said, const MakeAsk *ask, MakeFiles *out, MakeNotes *notes, MakeWrong *wrong) {
    for (size_t i = 0; i < said->recipe.figures.n; i++) {
        const RFigureRecipe *r = &said->recipe.figures.p[i]; FigFiles files = {0}; FigNotes told = {0}; RSpan at = {0}; const char *why = NULL, *name = make_word(m, r->name); bool is = !ask->many; Mem one;
        for (size_t k = 0; k < ask->many; k++) is |= !strcmp(ask->only[k], name);
        if (!is) continue;
        mem_open(&one);
        bool ok = fig_files(&one, r, &needs->cloth->with, &files, &told, &at, &why);
        if (!ok) *wrong = (MakeWrong){at.line, at.col, make_say(m, "%s", why), NULL};
        for (size_t k = 0; ok && k < files.n; k++) { Bytes b = {0}; SIZED(m, b, files.p[k].b.n); copy(b.p, files.p[k].b.p, b.n); ok = make_put(m, out, &(MakeFile){make_say(m, "%s", files.p[k].name), b}, wrong); }
        for (size_t k = 0; ok && k < told.n; k++) PUSH(m, *notes, make_say(m, "%s: %s", name, told.p[k]));
        mem_close(&one);
        if (!ok) return false;
    }
    return true;
}

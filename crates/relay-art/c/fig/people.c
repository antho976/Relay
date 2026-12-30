// People and beasts for a figure, asked in the recipe's words: `groups`, `beast` and `face` of src/rig/human.
#include "fig/body.h"
#include "human/human.h"
#include "human/skull.h"
#include "human/head.h"
#include "human/make.h"
#include "human/grow.h"
#include "beast/beast.h"
#include "bird/bird.h"
#include "fig/people.h"
#include "fig/cloths.h"
#include "paint/walk.h"
#include "other/blake3/blake3.h"

const char *fig_word(Mem *m, Text t) { size_t cap = 0; char *o = mem_grow(m, NULL, &cap, t.n + 1, 1); copy(o, t.p, t.n); o[t.n] = 0; return o; }
HumanRecipe fig_told(Mem *m, const RHumanRecipe *h) {
    HumanRecipe o = {.kind = fig_word(m, h->kind), .height = h->height, .masc = h->masc, .muscle = h->muscle, .weight = h->weight, .age = h->age, .legs = h->legs, .arms = h->arms, .shoulders = h->shoulders, .hips = h->hips,
        .head = h->head, .neck = h->neck, .hands = h->hands, .feet = h->feet, .hunch = h->hunch, .tris = h->tris, .brows = h->brows, .seed = h->seed, .bare_brow = h->bare_brow, .bare_lid = h->bare_lid, .plain_eyes = h->plain_eyes, .has_hair = h->hair.is};
    for (size_t i = 0; i < FACE_SLIDERS && i < h->face.n; i++) SPOT(o.face, i) = h->face.p[i];
    if (h->hair.is) { const RHumanHair *r = &h->hair.v; o.hair = (HumanHair){fig_word(m, r->style), fig_word(m, r->mat), r->color.is, r->color.v, r->long_, r->thick, r->seed, r->beard, r->tris}; }
    for (size_t i = 0; i < h->shapes.n; i++) PUSH(m, o.shapes, fig_word(m, h->shapes.p[i]));
    for (size_t i = 0; i < h->without.n; i++) PUSH(m, o.without, fig_word(m, h->without.p[i]));
    for (size_t i = 0; i < h->fat.n; i++) {
        const RHumanFat *r = &h->fat.p[i]; const RHumanLobe *l = &r->lobe.v;
        HumanFat f = {.at = fig_word(m, r->at), .much = r->much, .sag = r->sag, .has_folds = r->folds.is, .folds = r->folds.v, .has_lobe = r->lobe.is, .line = r->span.line};
        if (r->lobe.is) f.lobe = (HumanLobe){d3(l->from.c[0], l->from.c[1], l->from.c[2]), d3(l->from.c[3], l->from.c[4], l->from.c[5]), l->wide, l->drop, l->both};
        PUSH(m, o.fat, f);
    }
    return o;
}
bool fig_moulded(const RHumanRecipe *h) { Mem own; mem_open(&own); HumanRecipe k = fig_told(&own, h); bool is = body_moulded(&k); mem_close(&own); return is; }
bool fig_eyes(Mem *m, Figure *f, const char *mat, const char **why) { return whole_eyes(m, f, mat, why); }

struct FigPerson { Human made; WholeBody body; };

// ---- a body made once: one stands under every garment that falls on it, and again when a recipe says something else of its clothes
static void human_io(Io *o, Human *h) {
    const bool in = !o->to; const size_t parts = many_io(o, h->parts.n), names = many_io(o, h->names.n);
    HumanGroups groups = {0}; Words all = {0};
    for (size_t i = 0; i < parts && o->ok; i++) {
        HumanGroup g = {0};
        if (!in) g = h->parts.p[i];
        LIST_IO(o, g.at); LIST_IO(o, g.tris); LIST_IO(o, g.up); LIST_IO(o, g.still);
        const size_t mats = many_io(o, g.mats.n), hang = many_io(o, g.hang.n), moves = many_io(o, g.moves.n);
        Words m = {0}; SharesList l = {0}; HumanMoves v = {0};
        for (size_t k = 0; k < mats && o->ok; k++) { const char *w = in ? NULL : g.mats.p[k]; word_io(o, &w); if (!w) o->ok = false; if (in && o->ok) PUSH(o->m, m, w); }
        for (size_t k = 0; k < hang && o->ok; k++) { Shares x = {0}; if (!in) x = g.hang.p[k]; LIST_IO(o, x); for (size_t j = 0; in && o->ok && j < x.n; j++) o->ok = x.p[j].bone < names; if (in && o->ok) PUSH(o->m, l, x); }
        for (size_t k = 0; k < moves && o->ok; k++) { HumanMove x = {0}; if (!in) x = g.moves.p[k]; word_io(o, &x.name); LIST_IO(o, x.by); if (in) o->ok = o->ok && x.name && x.by.n == g.at.n; if (in && o->ok) PUSH(o->m, v, x); }
        if (!in || !o->ok) continue;
        o->ok = (!g.up.n || g.up.n == g.at.n) && (!g.still.n || g.still.n == g.at.n) && l.n == g.at.n && m.n == g.tris.n;
        for (size_t t = 0; o->ok && t < g.tris.n; t++) for (int k = 0; k < 3; k++) o->ok = o->ok && g.tris.p[t].v[k] < g.at.n;
        g.mats = m; g.hang = l; g.moves = v;
        if (o->ok) PUSH(o->m, groups, g);
    }
    for (size_t i = 0; i < names && o->ok; i++) { const char *w = in ? NULL : h->names.p[i]; word_io(o, &w); if (!w) o->ok = false; if (in && o->ok) PUSH(o->m, all, w); }
    if (in) { h->parts = groups; h->names = all; }
}
bool fig_human_keep(Mem *m, Bytes *to, const void *of) { Io o = {.m = m, .to = to, .ok = true}; Human h = *(const Human *)of; human_io(&o, &h); return o.ok; }
bool fig_human_kept(Mem *m, Bytes from, void *out) {
    Io o = {.m = m, .from = {from.p, from.n}, .ok = true}; Human h = {0};
    human_io(&o, &h);
    if (!o.ok || o.from.n) return false;
    *(Human *)out = h;
    return true;
}
/// All that one is made from.
static Bytes made_from(Mem *m, const RFigureRecipe *r, HumanMores more, uint32_t tris) {
    Bytes is = {0}; Io o = {.m = m, .to = &is, .ok = true};
    if (r->human) recipe_say_whole(m, &is, recipe_way_RHumanRecipe(), r->human); else if (r->bird) recipe_say_whole(m, &is, recipe_way_RBirdRecipe(), r->bird); else recipe_say_whole(m, &is, recipe_way_RBeastRecipe(), r->beast);
    uint32_t much = r->grow ? tris : 0;
    ONE_IO(&o, much);
    for (size_t i = 0; i < more.n; i++) {
        HumanMore x = more.p[i];
        flag_io(&o, &x.is_bar); flag_io(&o, &x.hollow); ONE_IO(&o, x.bar); ONE_IO(&o, x.at); ONE_IO(&o, x.r); ONE_IO(&o, x.turn); ONE_IO(&o, x.melt);
        word_io(&o, &x.bone); word_io(&o, &x.mat);
    }
    return is;
}
static bool make_one(Mem *m, const RFigureRecipe *r, HumanMores more, uint32_t tris, const FigNeeds *n, Human *out, const char **why) {
    if (r->human) {
        HumanRecipe h = fig_told(m, r->human);
        if (r->grow) h.tris = tris;
        return whole_make_of(m, n->lore(n->of), &h, more, n->kept, n->threads, out, why);
    }
    if (r->bird) return bird_make(m, r->bird, n->threads, out, why);
    RBeastRecipe b = *r->beast;
    if (r->grow) b.tris = tris;
    return beast_make(m, &b, more, n->threads, out, why);
}
static bool made_once(Mem *m, const RFigureRecipe *r, HumanMores more, uint32_t tris, const FigNeeds *n, Human *out, const char **why) {
    const FigShelf *l = n->ask ? n->ask->shelf : NULL; const void *had; Mem own; Bytes there; uint8_t key[32]; size_t cap = 0;
    if (!n->cloths) return make_one(m, r, more, tris, n, out, why);
    const Bytes is = made_from(m, r, more, tris);
    blake3_hasher h;
    blake3_hasher_init(&h);
    blake3_hasher_update(&h, is.p, is.n);
    blake3_hasher_finalize(&h, key, 32);
    if ((had = fig_cloths_had(n->cloths, key))) { *out = *(const Human *)had; return true; }
    mem_open(&own);
    Human *made = mem_grow(&own, NULL, &cap, 1, sizeof *made);
    *made = (Human){0};
    bool ok = l && l->had_said(n->ask->of, &own, "person", is, &there) && fig_human_kept(&own, there, made);
    if (!ok) {
        const double begun = l ? l->now() : 0.;
        ok = make_one(&own, r, more, tris, n, made, why);
        if (ok && l) l->keep_said(n->ask->of, "person", is, begun, fig_human_keep, made);
    }
    *out = *made;
    if (ok && fig_cloths_hold(n->cloths, &own, key, made)) return true;
    MEM_KEEP(m, &own, MEM_ROOT(*out), MEM_ROOT(*why));
    return ok;
}
static bool person_in(Mem *m, const RFigureRecipe *r, const Figure *f, const void *lumps, FigSlot slot, const FigNeeds *n, struct FigPerson **out, float *fluff, const char **why) {
    size_t cap = 0; struct FigPerson *p = mem_grow(m, NULL, &cap, 1, sizeof *p); *p = (struct FigPerson){0};
    Words mats = {0};
    for (size_t i = 0; i < r->lumps.n; i++) PUSH(m, mats, r->lumps.p[i].mat.is ? fig_word(m, r->lumps.p[i].mat.v) : NULL);
    HumanMores more = whole_mores(m, f, *(const Lumps *)lumps, mats);
    // grow(tris=0) is the skin as fine as it can be, for what is baked from it.
    uint32_t tris = r->grow && r->grow->tris ? r->grow->tris : 160000;
    if (!made_once(m, r, more, tris, n, &p->made, why)) return false;
    if (!whole_body(m, &p->made, f, (SlotAsk){slot.of, slot.slot}, &p->body, why)) return false;
    if (r->beast) {
        BeastHide h;
        if (!beast_hide(m, r->beast, &h, why)) return false;
        *fluff = beast_fluff(&h, AT(p->made.parts, 0).at, AT(p->made.parts, 0).tris);
    }
    *out = p;
    return true;
}
const char *fig_gait(const RFigureRecipe *r) { const BeastKind *k = r->beast ? beast_kind(r->beast->kind) : NULL; return k ? k->gait : NULL; }
bool fig_person(Mem *m, const RFigureRecipe *r, const Figure *f, const void *lumps, FigSlot slot, const FigNeeds *n, struct FigPerson **out, float *fluff, const char **why) {
    Mem own;
    mem_open(&own);
    *out = NULL;
    const bool ok = person_in(&own, r, f, lumps, slot, n, out, fluff, why);
    MEM_KEEP(m, &own, MEM_ROOT(*out), MEM_ROOT(*why));
    return ok;
}
size_t fig_person_meshes(const struct FigPerson *p) { return p->body.meshes.n; }
Mesh fig_person_mesh(const struct FigPerson *p, size_t i) { return AT(p->body.meshes, i); }
Hang fig_person_held(Mem *m, const struct FigPerson *p, V3 at) { return whole_held(m, &p->body, at); }
void fig_person_finish(Mem *m, const struct FigPerson *p, Mesh *mesh, Ids part) { whole_finish(m, &p->body, mesh, part); }
Morphs fig_person_morphs(Mem *m, const struct FigPerson *p, const Mesh *mesh, Ids part) { return whole_morphs(m, &p->body, mesh, part); }

bool fig_face(Mem *m, const RHumanRecipe *who, const FigNeeds *n, RHumanFace *out, V3 *head) {
    HumanRecipe h; SkelBones b = {0}; const char *why = NULL;
    if (who) h = fig_told(m, who); else if (!human_of("human", &h)) return false;
    if (human_lacks(&h, "head") || !human_bones(m, &h, &b, &why)) return false;
    *out = whole_face(m, n->lore(n->of), &h, b, n->threads);
    *head = body_bone(b, "head");
    return true;
}
const GrowthGround *fig_ground(const struct HeadLore *l) { return l->ground; }
static float long_of(const void *of, V3 p) { return beast_long(of, p); }
void fig_closest(Mem *m, const RFigureRecipe *r, Figure *f) {
    BeastHide hide; CoatAsk coat = {&hide, long_of, 0.f}; const char *none;
    bool furred = r->beast && r->beast->strands && beast_furred(r->beast) && beast_hide(m, r->beast, &hide, &none);
    if (furred) coat.size = hide.size;
    rig_close(m, f, &f->mesh, furred ? &coat : NULL);
}

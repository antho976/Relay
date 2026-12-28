// People and beasts for a figure, asked in the recipe's words: `groups`, `beast` and `face` of src/rig/human.
#include "fig/body.h"
#include "human/human.h"
#include "human/skull.h"
#include "human/head.h"
#include "human/make.h"
#include "human/grow.h"
#include "beast/beast.h"
#include "fig/people.h"

const char *fig_word(Mem *m, Text t) { size_t cap = 0; char *o = mem_grow(m, NULL, &cap, t.n + 1, 1); copy(o, t.p, t.n); o[t.n] = 0; return o; }
HumanRecipe fig_told(Mem *m, const RHumanRecipe *h) {
    HumanRecipe o = {.kind = fig_word(m, h->kind), .height = h->height, .masc = h->masc, .muscle = h->muscle, .weight = h->weight, .age = h->age, .legs = h->legs, .arms = h->arms, .shoulders = h->shoulders, .hips = h->hips,
        .head = h->head, .neck = h->neck, .hands = h->hands, .feet = h->feet, .hunch = h->hunch, .tris = h->tris, .brows = h->brows, .seed = h->seed, .bare_brow = h->bare_brow, .bare_lid = h->bare_lid, .has_hair = h->hair.is};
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
static bool person_in(Mem *m, const RFigureRecipe *r, const Figure *f, const void *lumps, FigSlot slot, const FigNeeds *n, struct FigPerson **out, float *fluff, const char **why) {
    size_t cap = 0; struct FigPerson *p = mem_grow(m, NULL, &cap, 1, sizeof *p); *p = (struct FigPerson){0};
    Words mats = {0};
    for (size_t i = 0; i < r->lumps.n; i++) PUSH(m, mats, r->lumps.p[i].mat.is ? fig_word(m, r->lumps.p[i].mat.v) : NULL);
    HumanMores more = whole_mores(m, f, *(const Lumps *)lumps, mats);
    // grow(tris=0) is the skin as fine as it can be, for what is baked from it.
    uint32_t tris = r->grow && r->grow->tris ? r->grow->tris : 160000;
    if (r->human) {
        HumanRecipe h = fig_told(m, r->human);
        if (r->grow) h.tris = tris;
        if (!whole_make_of(m, n->lore(n->of), &h, more, n->kept, n->threads, &p->made, why)) return false;
    } else {
        RBeastRecipe b = *r->beast;
        if (r->grow) b.tris = tris;
        if (!beast_make(m, &b, more, n->threads, &p->made, why)) return false;
    }
    if (!whole_body(m, &p->made, f, (SlotAsk){slot.of, slot.slot}, &p->body, why)) return false;
    if (!r->human) {
        BeastHide h;
        if (!beast_hide(m, r->beast, &h, why)) return false;
        *fluff = beast_fluff(&h, AT(p->made.parts, 0).at, AT(p->made.parts, 0).tris);
    }
    *out = p;
    return true;
}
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

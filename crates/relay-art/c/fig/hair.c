// What grows on a figure: src/engine.rs, `hair` and what figure_of does with it. By itself, as the words of c/groom go with nothing that moves.
#include "groom/cards.h"
#include "fig/hair.h"
#include "beast/beast.h"
#include "fig/people.h"

struct FigHair { GroomCardsList of; };
bool fig_hairy(const RFigureRecipe *r) { return r->grooms.n || r->hairs.is || (r->human && r->human->brows && (r->human->bare_brow || r->human->bare_lid)); }

// ---- the hide it grows from
static HideHair hair(const void *of, V3 p, V3 n) { BeastHair h = beast_hair(of, p, n); return (HideHair){h.way, h.long_, h.thick}; }
static bool hangs(const void *of, V3 p, HideLong *out) {
    LongHair l;
    if (!beast_hangs(of, p, &l)) return false;
    *out = (HideLong){l.much, l.long_, l.first, l.stiff, l.gap, l.fall, l.tail};
    return true;
}
static V3 falls(const void *of, V3 p, const HideLong *l) { LongHair own = {l->much, l->long_, l->first, l->stiff, l->gap, l->fall, l->tail}; return beast_falls(of, p, &own); }
static V3 way(const void *of, V3 q, V3 n) { return beast_way(of, q, n); }
static float tuft(const void *of, V3 q) { return beast_tuft(of, q); }
static float close_(const void *of, V3 q) { return beast_close(of, q); }
static float bare(const void *of, V3 p) { return beast_bare(of, p); }
static float long_of(const void *of, V3 p) { return beast_long(of, p); }
static bool fewer(const void *of, Mem *m, const Figure *f, size_t tris, Figure *out) { const char *why; return fig_fewer(m, f, f->clips, tris, ((const FigNeeds *)of)->threads, out, &why); }

bool fig_hair(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, struct FigHair **out, size_t *tris, RSpan *at, const char **why) {
    size_t cap = 0; struct FigHair *h = mem_grow(m, NULL, &cap, 1, sizeof *h); HumanRecipe who; BeastHide hide; GroomHide skin = {0}; GroomWith with = {.threads = n->threads}; Grooms grown = {0};
    if (r->human) who = fig_told(m, r->human);
    RGroomRecipes all = groom_all_of(m, r, r->human ? &who : NULL, (GroomPaint){0});
    if (r->beast && all.n) {
        *at = r->span;
        if (!beast_hide(m, r->beast, &hide, why)) return false;
        float coat = 0.f;
        for (size_t i = 0; i < hide.plan.coat.n; i++) coat = mostf(coat, hide.plan.coat.p[i].thick);
        skin = (GroomHide){&hide, hair, hangs, falls, way, tuft, close_, bare, long_of, fig_word(m, r->beast->kind), hide.size, hide.plan.skull.ear_size[0], hide.plan.mane, coat, hide.plan.brush.n != 0, beast_ear_axes(&hide.head).c[2]};
        with.hide = &skin;
    }
    if (r->human && all.n) { with.lore = n->lore(n->of); with.ground = with.lore->ground; }
    for (size_t i = 0; i < all.n; i++) {
        const RGroomRecipe *g = &all.p[i]; Groom *one = NULL; const char *bad = NULL;
        *at = g->span;
        // On a beast it is of the colour its paint has where it grows, unless the call says another.
        if (r->beast && !g->look.said && !g->on.is) { *why = FIG_LATER "hair in the colours of a beast's paint"; return false; }
        if (!f->bare) { *why = "groom() needs a body to grow on: human(), grown muscles or a base()"; return false; }
        if (!groom_grow(m, g, f, f->bare, r->human ? &who : NULL, &with, &one, &bad)) { *why = rig_words(m, "groom(): %s", bad); return false; }
        bool swings = false;
        for (size_t k = 0; one->swings && k < one->free.n; k++) swings |= AT(one->tie, k).c[2] * (1.f - AT(one->free, k)) > 7.f * one->cm;
        if (swings && f->clips.n) { *why = FIG_LATER "hair that swings in clips"; return false; }
        PUSH(m, grown, one);
    }
    for (size_t i = 0; i < grown.n; i++) PUSH(m, f->grooms, grown.p[i]);
    *h = (struct FigHair){0};
    *tris = 0;
    if (f->grooms.n) {
        GroomCardsWith by = {n, fewer, n->threads}; Reals none = {0};
        h->of = groom_cards_all(m, fig_word(m, r->name), f, f->grooms, r->done ? r->done->lods : none, r->done ? r->done->tris : (RU32Opt){0}, &by);
        for (size_t i = 0; i < h->of.n; i++) if (h->of.p[i].lods.n) *tris += h->of.p[i].lods.p[0].tris.n;
    }
    *out = h;
    return true;
}
void fig_hair_onto(Mem *m, const struct FigHair *h, Figure *f, Figure *lods, size_t many, FigMaps *maps) {
    for (size_t i = 0; i < h->of.n; i++) {
        const GroomCards *c = &h->of.p[i]; FigMap k = {.material = c->mat, .within = true};
        groom_cards_onto(m, c, f, lods, many);
        for (size_t j = 0; j < c->files.n; j++) SPOT(k.file, c->files.p[j].is) = c->files.p[j].png;
        PUSH(m, *maps, k);
    }
}

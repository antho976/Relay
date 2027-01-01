// What grows on a figure: src/engine.rs, `hair` and what figure_of does with it. By itself, as the words of c/groom go with nothing that moves.
#include "groom/cards.h"
#include "groom/sway.h"
#include "groom/abc.h"
#include "groom/near.h"
#include "dress/swing.h"
#include "dress/moves.h"
#include "fig/hair.h"
#include "fig/copy.h"
#include "fig/kept.h"
#include "fig/swayed.h"
#include "groom/look.h"
#include "beast/back.h"
#include "open/open.h"
#include "fig/people.h"

struct FigHair { GroomCardsList of; };
bool fig_hairy(const RFigureRecipe *r) { return r->grooms.n || r->hairs.is || (r->human && r->human->brows && (r->human->bare_brow || r->human->bare_lid)); }

/// The paint its kind has for such a part when nobody says any: tex::hide::body.
bool fig_hide(Mem *m, const RBeastRecipe *r, const char *mat, RMat *out);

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
// The same on skin that was moved since: as it is where that skin grew.
typedef struct { const GroomHide *is; const struct OpenMoved *moved; } Shifted;
#define SHIFTED(p, k) const Shifted *o = of; OpenThere t; const bool is = open_there(o->moved, mul(p, k), &t); const V3 p_ = is ? mul(t.at, 1.f / (k)) : p; const void *w = o->is->of
#define THERE(d) (is ? open_way_there(&t, d) : (d))
#define HERE(d) (is ? open_way_here(&t, d) : (d))
static HideHair s_hair(const void *of, V3 p, V3 n) { SHIFTED(p, 1.f); HideHair h = o->is->hair(w, p_, THERE(n)); h.way = HERE(h.way); return h; }
static bool s_hangs(const void *of, V3 p, HideLong *out) { SHIFTED(p, 1.f); if (!o->is->hangs(w, p_, out)) return false; out->first = HERE(out->first); out->fall = HERE(out->fall); return true; }
static V3 s_falls(const void *of, V3 p, const HideLong *l) { SHIFTED(p, 1.f); HideLong own = *l; own.first = THERE(own.first); own.fall = THERE(own.fall); const V3 d = o->is->falls(w, p_, &own); return HERE(d); }
static V3 s_way(const void *of, V3 q, V3 n) { SHIFTED(q, o->is->size); const V3 d = o->is->way(w, p_, THERE(n)); return HERE(d); }
static float s_tuft(const void *of, V3 q) { SHIFTED(q, o->is->size); return o->is->tuft(w, p_); }
static float s_close(const void *of, V3 q) { SHIFTED(q, o->is->size); return o->is->close(w, p_); }
static float s_bare(const void *of, V3 p) { SHIFTED(p, 1.f); return o->is->bare(w, p_); }
static float s_long(const void *of, V3 p) { SHIFTED(p, 1.f); return o->is->long_(w, p_); }
// Of a person: how each head went.
static uint32_t went_which(const void *of, V3 p) { return open_set_at(of, p); }
static GroomWas went_by(const void *of, uint32_t k) {
    OpenThere t; GroomWas w = {0};
    if (!of || !k) return w;
    const OpenShift *s = open_set(of, k);
    if (!open_shift(s, s->now.p[0], &t)) return w;
    w = (GroomWas){.is = true, .from = s->now.p[0], .to = s->was.p[0], .large = t.large};
    for (int i = 0; i < 3; i++) { w.here[i] = t.here[i]; w.there[i] = t.there[i]; }
    return w;
}
#undef SHIFTED
#undef THERE
#undef HERE
static bool fewer(const void *of, Mem *m, const Figure *f, size_t tris, Figure *out) { const char *why; return fig_fewer_once(m, of, f, f->clips, tris, out, &why); }

// ---- as it falls
static bool fall(const void *of, Mem *m, const Figure *f, const Figure *under, GroomFrees all, GroomRows rows, GroomSwayed *out, const char **why) {
    const FigNeeds *n = of; V3s cloth = {0}; Floats free_ = {0}; Sways sways = {0}; Swings s; const Figure bare_ = {.mesh = f->mesh, .skin = f->skin, .joints = f->joints};
    for (size_t i = 0; i < all.n; i++) { PUSH(m, cloth, all.p[i].at); PUSH(m, free_, all.p[i].free_); }
    Figure wall = veil_guarded(m, swing_wall(m, under, f, ARM_UPPER, cloth, free_, (Tris){0}, n->threads), f);
    for (size_t i = 0; i < rows.n; i++) PUSH(m, sways, swing_line_of(rows.p[i].kind, rows.p[i].swing, rows.p[i].nodes, rows.p[i].thick, rows.p[i].holder, wall));
    const char *bad = swing_all(m, &bare_, sways, f->clips, fig_levels(m, f->clips), false, n->threads, n->hoard, &s);
    if (bad) { *why = bad; return false; }
    out->joints = s.joints; out->clips = (PosesList){s.clips.p, s.clips.n, s.clips.cap}; out->chains = s.chains; out->swung = s.said;
    return true;
}

static const RMat *mat_of(const RFigureRecipe *r, const char *name) { for (size_t i = 0; r->texture && i < r->texture->mats.n; i++) if (recipe_is(r->texture->mats.p[i].a, name)) return &r->texture->mats.p[i].b; return NULL; }
typedef struct { const RFigureRecipe *r; const FigPaint *paint; } Toned;
static bool tone(const void *of, const char *mat, D3 *out) { const Toned *t = of; const RMat *is = mat_of(t->r, mat); return is && t->paint && t->paint->tone(t->paint->of, is, out); }

/// What a groom is made from besides the figure's recipe: what is said of it, and all of the figure where it grows, which its clips and its paint may
/// have made another. src/engine.rs, `hair`.
static RecipeKey ground_of(Mem *m, const RGroomRecipe *g, const Bytes *own, const Figure *f) {
    Bytes b = {0}; RecipeKey key;
    // Its colours are only put on what grew (`grown_once`).
    RGroomRecipe plain = *g;
    plain.look = groom_LOOK;
    recipe_say_whole(m, &b, recipe_way_RGroomRecipe(), &plain);
    for (size_t i = 0; i < f->joints.n; i++) { const Joint *j = &f->joints.p[i]; const uint64_t up = j->parent; bytes_put(m, &b, j->name, strlen(j->name) + 1); SHELF_ONE(m, &b, up); SHELF_ONE(m, &b, j->rest); }
    for (size_t i = 0; i < f->morphs.n; i++) bytes_put(m, &b, f->morphs.p[i].name, strlen(f->morphs.p[i].name) + 1);
    const ShelfKey said = shelf_key(b.p, b.n);
    memcpy(key.c, said.b, sizeof key.c);
    if (own) { RecipeKey with; const ShelfKey file = shelf_key(own->p, own->n); memcpy(with.c, file.b, sizeof with.c); key = groom_near_named(&key, &with); }
    return groom_near_on(&key, f);
}
static bool packed(Mem *m, Bytes *to, const void *of) { groom_near_pack(m, to, of); return true; }
static bool grown_once(Mem *m, const RFigureRecipe *r, const FigNeeds *n, const RGroomRecipe *g, const Figure *f, const HumanRecipe *who, const GroomWith *with, const Bytes *file, Groom **out, const char **why) {
    const FigShelf *l = n->ask ? n->ask->shelf : NULL; Mem own; Bytes there;
    if (!l) return groom_grow(m, g, f, f->bare, who, with, out, why);
    mem_open(&own);
    const RecipeKey on = ground_of(&own, g, file, f);
    bool ok = l->had(n->ask->of, &own, r, "hair", on.c, &there) && groom_near_unpack(m, &there, out) && groom_near_hung(*out, f->joints.n);
    mem_close(&own);
    if (ok) { (*out)->look = g->look; return true; }
    const double begun = l->now();
    ok = groom_grow(m, g, f, f->bare, who, with, out, why);
    if (ok) l->keep(n->ask->of, r, "hair", on.c, begun, packed, *out);
    return ok;
}

/// What hangs of it, through all clips, or what an earlier run made of the very same: the figure with all its clips, and its hair but for the colours.
static bool swayed_once(Mem *m, const RFigureRecipe *r, const FigNeeds *n, const Figure *f, GroomSwayed *out, const char **why) {
#define LAID(to, l) (to) = (typeof(to)){(l).p, (l).n, (l).cap}
    const FigShelf *l = n->ask ? n->ask->shelf : NULL; const GroomFall by = {n, fall}; FigSwayed s; Mem own; Bytes there; uint8_t key[32];
    if (!l) return groom_swayed(m, f, &by, n->threads, out, why);
    mem_open(&own);
    Figure plain = *f;
    plain.look = (FileLook){0};
    plain.grooms = (Grooms){0};
    for (size_t i = 0; i < f->grooms.n; i++) {
        size_t cap = 0; Groom *g = mem_grow(&own, NULL, &cap, 1, sizeof *g);
        *g = *f->grooms.p[i];
        g->look = groom_LOOK;
        g->tones = (V3s){0};
        PUSH(&own, plain.grooms, g);
    }
    const bool known = fig_known(&plain, key);
    bool ok = known && l->had(n->ask->of, &own, r, "sway", key, &there) && fig_swayed_kept(m, &there, f, &s);
    for (size_t i = 0; ok && i < s.hang.n; i++) ok = !s.hang.p[i].n || s.hang.p[i].n == f->grooms.p[i]->guides.n;
    mem_close(&own);
    if (ok) { *out = (GroomSwayed){.joints = s.joints, .chains = s.chains, .swung = s.swung}; LAID(out->clips, s.clips); LAID(out->hang, s.hang); return true; }
    const double begun = l->now();
    ok = groom_swayed(m, f, &by, n->threads, out, why);
    if (ok && known) {
        s = (FigSwayed){.joints = out->joints, .chains = out->chains, .swung = out->swung};
        LAID(s.clips, out->clips); LAID(s.hang, out->hang);
        l->keep(n->ask->of, r, "sway", key, begun, fig_swayed_keep, &s);
    }
    return ok;
#undef LAID
}
/// Its strips and their pictures the same way: of the hair with its colours, and of the figure only where a coat's layers are cut from its skin.
static GroomCardsList cards_once(Mem *m, const RFigureRecipe *r, const FigNeeds *n, const Figure *f, Reals lods, RU32Opt most, const GroomCardsWith *with) {
    const FigShelf *l = n->ask ? n->ask->shelf : NULL; const char *name = fig_word(m, r->name); Mem own; Bytes there, is = {0}; uint8_t key[32] = {0}; bool known = true, coat = false;
    if (!l) return groom_cards_all(m, name, f, f->grooms, lods, most, with);
    mem_open(&own);
    for (size_t i = 0; i < f->grooms.n; i++) { coat |= groom_is_coat(f->grooms.p[i]); groom_near_pack(&own, &is, f->grooms.p[i]); }
    if (coat) { Figure plain = *f; plain.look = (FileLook){0}; plain.grooms = (Grooms){0}; known = fig_known(&plain, key); }
    bytes_put(&own, &is, name, strlen(name) + 1);
    SHELF_LIST(&own, &is, lods);
    const uint32_t most_ = most.is ? most.v : UINT32_MAX;
    SHELF_ONE(&own, &is, most_);
    bytes_put(&own, &is, key, sizeof key);
    const ShelfKey said = shelf_key(is.p, is.n);
    memcpy(key, said.b, sizeof key);
    GroomCardsList out;
    const bool ok = known && l->had(n->ask->of, &own, r, "cards", key, &there) && groom_cards_unpack(m, &there, &out);
    mem_close(&own);
    if (ok) return out;
    const double begun = l->now();
    out = groom_cards_all(m, name, f, f->grooms, lods, most, with);
    if (known) l->keep(n->ask->of, r, "cards", key, begun, groom_cards_pack, &out);
    return out;
}

bool fig_hair(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, Figure *lods, size_t many, struct FigHair **out, size_t *tris, RSpan *at, const char **why) {
    size_t cap = 0; struct FigHair *h = mem_grow(m, NULL, &cap, 1, sizeof *h); HumanRecipe who; BeastHide hide; GroomHide skin = {0}, moved; Shifted shifted; GroomWith with = {.threads = n->threads}; Grooms grown = {0}; const Toned toned = {r, n->paint};
    if (r->human) who = fig_told(m, r->human);
    RGroomRecipes all = groom_all_of(m, r, r->human ? &who : NULL, (GroomPaint){&toned, tone});
    if (r->beast && all.n) {
        *at = r->span;
        if (!beast_hide(m, r->beast, &hide, why) || !beast_saddled(m, r, n->threads, &hide, why)) return false;
        float coat = 0.f;
        for (size_t i = 0; i < hide.plan.coat.n; i++) coat = mostf(coat, hide.plan.coat.p[i].thick);
        skin = (GroomHide){&hide, hair, hangs, falls, way, tuft, close_, bare, long_of, fig_word(m, r->beast->kind), hide.size, hide.plan.skull.ear_size[0], hide.plan.mane, coat, hide.plan.brush.n != 0, beast_ear_axes(&hide.head).c[2], hide.plan.skull.beard > 0.f, hide.plan.kind->gait && hide.plan.mane <= 0.f};
        with.hide = &skin;
        if (f->moved) { shifted = (Shifted){&skin, f->moved}; moved = skin; moved.of = &shifted; moved.hair = s_hair; moved.hangs = s_hangs; moved.falls = s_falls; moved.way = s_way; moved.tuft = s_tuft; moved.close = s_close; moved.bare = s_bare; moved.long_ = s_long; with.hide = &moved; }
    }
    const GroomMoved went = {f->moved, open_sets(f->moved), went_which, went_by};
    if (r->human && r->opens.n) with.moved = &went;
    if (r->human && all.n) { with.lore = n->lore(n->of); with.ground = with.lore->ground; }
    for (size_t i = 0; i < all.n; i++) {
        const RGroomRecipe *g = &all.p[i]; Groom *one = NULL; const char *bad = NULL;
        *at = g->span;
        // On a beast it is of the colour its paint has where it grows, unless the call says another.
        const RMat *paint = NULL; RMat own;
        if (r->beast && !g->look.said && !g->on.is) {
            const char *of = recipe_is(g->kind, "mane") ? "Hair" : "Head";
            paint = mat_of(r, of);
            if (!paint && fig_hide(m, r->beast, of, &own)) paint = &own;
        }
        if (!f->bare) { *why = "groom() needs a body to grow on: human(), grown muscles or a base()"; return false; }
        GroomOwn numbers; Bytes file = {0}; const char *stem = NULL;
        with.own = NULL;
        if (g->skin.is) {
            if (!n->ask || !n->ask->bytes || !n->ask->bytes(n->ask->of, g->skin.v, &file, &stem)) { *why = rig_words(m, "groom(): %s was not read", fig_word(m, g->skin.v)); return false; }
            if (!groom_own_read(m, file.p, file.n, fig_word(m, g->skin.v), &numbers, &bad)) { *why = rig_words(m, "groom(): %s", bad); return false; }
            with.own = &numbers;
        }
        if (!grown_once(m, r, n, g, f, r->human ? &who : NULL, &with, file.p ? &file : NULL, &one, &bad)) {
            // Brows and lashes nobody asked for are not missed on a body whose head was taken off.
            if (r->human && r->opens.n && i >= r->grooms.n) continue;
            *why = rig_words(m, "groom(): %s", bad); return false;
        }
        one->look.banded = paint && recipe_is(g->kind, "fur") ? groom_banded(fig_word(m, r->beast->kind)) : 0.f;
        if (paint) {
            V3s from, up, tones = {0};
            groom_places(m, one, &from, &up);
            if (!n->paint || !n->paint->tones(n->paint->of, m, paint, &f->mesh, from, up, &tones)) { *why = FIG_LATER "hair in the colours of a beast's paint"; return false; }
            groom_painted(one, tones);
        }
        PUSH(m, grown, one);
    }
    for (size_t i = 0; i < grown.n; i++) PUSH(m, f->grooms, grown.p[i]);
    bool swings = false;
    for (size_t i = 0; i < f->grooms.n; i++) swings |= groom_swings(f->grooms.p[i]);
    // In a draft it hangs still, and there are no strips of it: its strands are drawn.
    const bool draft = r->draft == DRAFT_IS;
    if (swings && f->clips.n && !draft) {
        // What hangs of it goes by bones of its own in every clip.
        GroomSwayed s;
        *at = r->span;
        if (!swayed_once(m, r, n, f, &s, why)) return false;
        fig_owned(m, f);
        groom_swayed_onto(m, &s, f);
        for (size_t i = 0; i < many; i++) { fig_owned(m, &lods[i]); groom_swayed_onto(m, &s, &lods[i]); }
    }
    *h = (struct FigHair){0};
    *tris = 0;
    if (f->grooms.n && !draft) {
        GroomCardsWith by = {n, fewer, n->threads, false}; Reals none = {0};
        h->of = cards_once(m, r, n, f, r->done ? r->done->lods : none, r->done ? r->done->tris : (RU32Opt){0}, &by);
        for (size_t i = 0; i < h->of.n; i++) if (h->of.p[i].lods.n) *tris += h->of.p[i].lods.p[0].tris.n;
        for (size_t i = 0; i < h->of.n; i++) for (size_t k = 0; k < h->of.p[i].notes.n; k++) PUSH(m, f->notes, h->of.p[i].notes.p[k]);
        // A body out of a file has its lists there until something is put on it: what lies there cannot grow, and the hair is about to be put in.
        if (r->base && h->of.n) {
            f->mesh = mesh_copy(m, &f->mesh); f->skin = COPY_OF(m, f->skin); f->morphs = COPY_OF(m, f->morphs);
            for (size_t i = 0; i < f->morphs.n; i++) f->morphs.p[i].moves = COPY_OF(m, f->morphs.p[i].moves);
        }
    }
    *out = h;
    return true;
}
void fig_hair_onto(Mem *m, const struct FigHair *h, Figure *f, Figure *lods, size_t many, FigMaps *maps) {
    for (size_t i = 0; i < h->of.n; i++) {
        const GroomCards *c = &h->of.p[i]; FigMap k = {.material = c->mat, .size = c->size, .within = true, .drawings = c->drawings};
        groom_cards_onto(m, c, f, lods, many);
        for (size_t j = 0; j < c->files.n; j++) SPOT(k.file, c->files.p[j].is) = c->files.p[j].png;
        PUSH(m, *maps, k);
    }
}

// Cloth and dressed bodies, each made once: see fallen.h.
#include "fig/fallen.h"
#include "fig/body.h"
#include "fig/say.h"
#include "fig/strap.h"
#include "call/figure.h"
#include "call/worn.h"
#include "fig/copy.h"
#include "cloth/make.h"
bool member_place(Mem *m, const Figure *f, Pose g, Pose rest, const char *what, NearAsk near, V3 *out, const char **why);                    // motion/move.h, the same
const char *fig_placed(Mem *m, const Figure *f, Pose g, const char *said, NearAsk near, const PlaceAsk *places, unsigned threads, V3 *out);   // plated.c: dress/plate.h has other words for what a body is
#include "other/blake3/blake3.h"
#include <pthread.h>

typedef struct { uint8_t b[32]; } FallKey;
typedef struct { const void *of; FallKey key; ClothFallen fell; Why why; } Fell;
typedef struct { const void *of; FallKey key; Figure f; Why why; } Stood;
typedef struct { Fell **p; size_t n, cap; } Fells;
typedef struct { Stood **p; size_t n, cap; } Stoods;
enum { HELD_MOST = 6 };
typedef struct { uint8_t key[32]; Mem mem; const void *of; } HeldThing;
struct FigCloths { const FigAsk *ask; Mem mem; pthread_mutex_t lock; Fells fells; Stoods stoods; HeldThing held[HELD_MOST]; size_t holds; };

FigCloths *fig_cloths(const FigAsk *ask) {
    Mem mem; size_t cap = 0; pthread_mutexattr_t again;
    mem_open(&mem);
    FigCloths *c = mem_grow(&mem, NULL, &cap, 1, sizeof *c);
    *c = (FigCloths){.ask = ask, .mem = mem};
    // Cloth falls on a body that wears cloth: who is in comes in again.
    if (pthread_mutexattr_init(&again) || pthread_mutexattr_settype(&again, PTHREAD_MUTEX_RECURSIVE) || pthread_mutex_init(&c->lock, &again)) give_up("no lock to be had");
    pthread_mutexattr_destroy(&again);
    return c;
}
const void *fig_cloths_had(FigCloths *c, const uint8_t key[32]) {
    const void *of = NULL;
    pthread_mutex_lock(&c->lock);
    for (size_t i = 0; i < c->holds && !of; i++) if (!memcmp(SPOT(c->held, i).key, key, 32)) of = SPOT(c->held, i).of;
    pthread_mutex_unlock(&c->lock);
    return of;
}
bool fig_cloths_hold(FigCloths *c, Mem *own, const uint8_t key[32], const void *of) {
    pthread_mutex_lock(&c->lock);
    const bool room = c->holds < HELD_MOST;
    if (room) { HeldThing *h = &SPOT(c->held, c->holds); memcpy(h->key, key, 32); h->mem = *own; h->of = of; c->holds++; }
    pthread_mutex_unlock(&c->lock);
    return room;
}
void fig_cloths_done(FigCloths *c) { if (!c) return; for (size_t i = 0; i < c->holds; i++) mem_close(&SPOT(c->held, i).mem); pthread_mutex_destroy(&c->lock); Mem mem = c->mem; mem_close(&mem); }

static FallKey key_of(const Way *way, const void *of) {
    Mem own; FallKey k; blake3_hasher h;
    mem_open(&own);
    JsonOut o = json_out(&own, false);
    recipe_json(&o, way, of);
    blake3_hasher_init(&h);
    blake3_hasher_update(&h, o.to.p, o.to.n);
    blake3_hasher_finalize(&h, k.b, 32);
    mem_close(&own);
    return k;
}
#define KEPT(m, T) ({ size_t cap_ = 0; T *new_ = mem_grow(m, NULL, &cap_, 1, sizeof(T)); *new_ = (T){0}; new_; })

// ---- a body with what it wears
/// Of a figure what cloth asks of it, in memory of its own.
static Figure lasting(Mem *m, const Figure *f) {
    Figure o = {.name = rig_words(m, "%s", f->name), .mesh = mesh_copy(m, &f->mesh), .stoop = f->stoop};
    SIZED(m, o.skin, f->skin.n);
    copy(o.skin.p, f->skin.p, f->skin.n * sizeof *f->skin.p);
    for (size_t i = 0; i < f->joints.n; i++) { Joint j = f->joints.p[i]; j.name = rig_words(m, "%s", j.name); PUSH(m, o.joints, j); }
    for (size_t i = 0; i < f->mats.n; i++) PUSH(m, o.mats, rig_words(m, "%s", f->mats.p[i]));
    return o;
}
static Why stood(FigCloths *c, const RFigureRecipe *r, bool lasts, const Figure **out) {
    if (lasts) for (size_t i = 0; i < c->stoods.n; i++) if (c->stoods.p[i]->of == r) { *out = &c->stoods.p[i]->f; return c->stoods.p[i]->why; }
    const FallKey key = key_of(recipe_way_RFigureRecipe(), r);
    for (size_t i = 0; i < c->stoods.n; i++) if (!memcmp(&c->stoods.p[i]->key, &key, sizeof key)) { *out = &c->stoods.p[i]->f; return c->stoods.p[i]->why; }
    Mem own; FigNeeds needs; Figure f; RSpan at; const char *why = NULL; Stood *is = KEPT(&c->mem, Stood);
    *is = (Stood){.of = lasts ? r : NULL, .key = key};
    mem_open(&own);
    if (fig_needs(&own, r, c->ask, &needs, &why) && fig_body_once(&own, r, &needs, &f, &at, &why)) is->f = lasting(&c->mem, &f);
    else is->why = rig_words(&c->mem, "%s", why);
    mem_close(&own);
    PUSH(&c->mem, c->stoods, is);
    *out = &is->f;
    return is->why;
}
/// The recipe of the figure a shape is; NULL: it is none.
static const RFigureRecipe *body_of(const RShape *s) { return s->is == SHAPE_SOLID && s->solid->is == SOLID_BODY ? s->solid->body : NULL; }
/// NULL where a shape is no figure.
static Why figure_of(FigCloths *c, const RShape *s, const Figure **out) {
    const RFigureRecipe *r = body_of(s);
    *out = NULL;
    return r ? stood(c, r, true, out) : NULL;
}
static bool is_cloth(const RShape *s) { return call_garb_worn(s) || call_garb_cord(s); }
/// The figure a garment is cut on, with what it wears already pressed flat. `body`: a place for it.
static Why laid(FigCloths *c, Mem *m, const RWear *w, Figure *body, const Figure **out) {
    const Figure *f, *bare; const RFigureRecipe *r = body_of(&w->on); bool any = false; Why why = figure_of(c, &w->on, &f);
    *out = f;
    if (why || !r) return why;
    for (size_t i = 0; i < r->parts.n; i++) any |= is_cloth(&r->parts.p[i].part.shape);
    if (!any || !(w->fit || (w->kind.n >= 4 && !memcmp(w->kind.p, "neck", 4)))) return NULL;
    RFigureRecipe x = *r;
    x.parts = (typeof(x.parts)){0}; x.plates = (typeof(x.plates)){0}; x.shoes = (typeof(x.shoes)){0}; x.gloves = (typeof(x.gloves)){0};
    for (size_t i = 0; i < r->parts.n; i++) if (!is_cloth(&r->parts.p[i].part.shape)) PUSH(m, x.parts, r->parts.p[i]);
    #define CUT(l) for (size_t i = 0; i < r->l.n; i++) { typeof(*r->l.p) o = r->l.p[i]; if (o.after > x.parts.n) o.after = (typeof(o.after))x.parts.n; PUSH(m, x.l, o); }
    CUT(plates)
    CUT(shoes)
    CUT(gloves)
    #undef CUT
    if ((why = stood(c, &x, false, &bare))) return why;
    *body = *f;
    body->mesh = mesh_copy(m, &f->mesh);
    body->mesh.at = press_flat(m, f, bare, c->ask->threads);
    *out = body;
    return NULL;
}
/// What is kept free between two legs.
static Why legs_of(FigCloths *c, Mem *m, const RWear *w, LegsBetween *legs, bool *is) {
    const ClothKind *kind = cloth_kind(w->kind); const Figure *f; Why why; D3 hips[2]; Tri3s faces = {0};
    *is = false;
    if (w->skirt.is || !kind || !kind->low) return NULL;
    if ((why = figure_of(c, &w->on, &f)) || !f) return why;
    // Nor is mail or another skin worn over it: its hem between the thighs is not where they part.
    const RFigureRecipe *r = body_of(&w->on);
    if (r->clothes.n) {
        RFigureRecipe x = *r;
        x.clothes = (typeof(x.clothes)){0}; x.panels = (typeof(x.panels)){0}; x.parts = (typeof(x.parts)){0}; x.plates = (typeof(x.plates)){0}; x.shoes = (typeof(x.shoes)){0}; x.gloves = (typeof(x.gloves)){0};
        if ((why = stood(c, &x, false, &f))) return why;
    }
    Pose g = rig_stands(m, f); Words names = moved_plains(m, f); const Layer *l = mesh_layer(&f->mesh, "worn");
    for (int k = 0; k < 2; k++) {
        size_t j = moved_find(names, k ? "thigh_r" : "thigh_l");
        if (j == NO_BONE) return NULL;
        hips[k] = wide(AT(g, j).t);
    }
    // A shirt that hangs down there is not the body.
    Mesh all = mesh_triangulate(m, &f->mesh);
    if (l) l = mesh_layer(&all, "worn");
    for (size_t t = 0; t < faces_of(&all); t++) {
        if (l && l->data.kind == OF_U32 && AT(l->data.u32, t)) continue;
        const uint32_t *v = &AT(all.corners, all.from.p[t]);
        PUSH(m, faces, ((Tri3){{AT(all.at, v[0]), AT(all.at, v[1]), AT(all.at, v[2])}}));
    }
    *is = cloth_between(hips, faces, legs);
    return NULL;
}

// ---- what a fall asks
static Why place_at(void *of, Mem *m, const Figure *f, Pose g, Text said, V3 *out) {
    const FigCloths *c = of; const NearAsk near = call_near(c->ask->run); RBoneRecipes bones = fig_bones(m, f, g); CallRead read = {m, near, NULL}; const PlaceAsk places = call_line_ask(&read, &bones); 
    return fig_placed(m, f, g, fig_word(m, said), near, &places, c->ask->threads, out);
}
static Why spot(void *of, Mem *m, const Figure *f, Pose g, Text said, V3 *out) {
    const FigCloths *c = of; const char *why = NULL;
    return member_place(m, f, g, g, fig_word(m, said), call_near(c->ask->run), out, &why) ? NULL : why;
}
static Why shaped(FigCloths *c, Mem *m, const RShape *s, Mesh *out) { const char *why = NULL; return c->ask->shape(c->ask->of, m, s, out, &why) ? NULL : why; }

/// The lines a piece is sewn on, by the names a recipe gives (src/cloth/sew.rs `named`).
static Why ringed(FigCloths *c, Mem *m, const RBoneRecipes *bones, Text at, SeamLines *out) {
    CallRead read = {m, call_near(c->ask->run), NULL}; CallLine line; CallLooked l = {0}; SeamLine o = {.closed = true};
    if (!at.n || !memchr(at.p, '@', at.n)) at = recipe_words(rig_words(m, "%s@0", fig_word(m, at)));
    if (!call_line_place(&read, bones, at, 0, &line)) return read.why;
    call_line_ring(m, &line, 0., 0., &l);
    for (size_t i = 0; i < l.n; i++) PUSH(m, o.l, ((SeamLook){d3(l.p[i].c[0], l.p[i].c[1], l.p[i].c[2]), d3(l.p[i].c[3], l.p[i].c[4], l.p[i].c[5])}));
    PUSH(m, *out, o);
    return NULL;
}
static bool a_bone(const RBoneRecipes *b, const char *name) { for (size_t i = 0; i < b->n; i++) if (recipe_is(b->p[i].name, name)) return true; return false; }
static Why star_why(Mem *m, Star *s) {
    if (!star_failed(s)) return NULL;
    Why why = rig_words(m, "%s", fig_word(m, star_wrong(s)->why));
    star_forgive(s);
    return why;
}
static Why along_of(FigCloths *c, Mem *m, const RBoneRecipes *bones, const RTexts *along, SeamLines *out) {
    const RFigureRecipe r = {.bones = *bones}; Star *s = c->ask->run; Why why;
    if (along->n != 1) {
        const RReal6Bools l = call_drawn(s, &r, along, false, "along="); SeamLine o = {0};
        if ((why = star_why(m, s))) return why;
        for (size_t i = 0; i < l.n; i++) { const double *x = l.p[i].a.c; PUSH(m, o.l, ((SeamLook){d3(x[0], x[1], x[2]), d3(x[3], x[4], x[5])})); }
        PUSH(m, *out, o);
        return NULL;
    }
    // A bone or a place on one: right round it there.
    const char *one = fig_word(m, along->p[0]); size_t n = strcspn(one, ":+@"); const char *bone = rig_words(m, "%.*s", (int)n, one), *l = rig_words(m, "%s_l", bone), *right = rig_words(m, "%s_r", bone);
    // A bone there is one of on each side: both.
    if (!a_bone(bones, bone) && a_bone(bones, l) && a_bone(bones, right) && !call_line_is_ring(along->p[0])) {
        why = ringed(c, m, bones, recipe_words(rig_words(m, "%s%s", l, one + n)), out);
        return why ? why : ringed(c, m, bones, recipe_words(rig_words(m, "%s%s", right, one + n)), out);
    }
    if (one[n] || a_bone(bones, bone)) return ringed(c, m, bones, along->p[0], out);
    CallLookeds all = {0};
    call_line_seams(s, &r, along, &all);
    if ((why = star_why(m, s))) return why;
    for (size_t i = 0; i < all.n; i++) {
        const CallLooked *x = &all.p[i]; SeamLine o = {.closed = true};
        for (int k = 0; k < 6; k++) o.closed &= fabs(x->p[0].c[k] - x->p[x->n - 1].c[k]) < 1e-4;
        for (size_t k = 0; k < x->n; k++) { const double *v = x->p[k].c; PUSH(m, o.l, ((SeamLook){d3(v[0], v[1], v[2]), d3(v[3], v[4], v[5])})); }
        PUSH(m, *out, o);
    }
    return NULL;
}
static Why sewn_on(FigCloths *c, Mem *m, const RClothFall *f, ClothFallen *out) {
    const RSewing *s = f->cut.sewn; ClothSewing o = {.f = f, .threads = c->ask->threads}; Why why;
    if (!f->on.n) return "say who wears it: on=f, a Figure";
    if ((why = figure_of(c, &f->on.p[0], &o.body))) return why;
    if (!o.body) return "it finds its place by the body's bones: on= is a Figure";
    Words names = moved_plains(m, o.body); Pose g = rig_stands(m, o.body); RBoneRecipes bones = {0};
    for (size_t i = 0; i < names.n; i++) {
        RBoneRecipe b = {.name = recipe_words(names.p[i]), .at = {.is = SPOT_AT, .at = wide(AT(g, i).t)}}; size_t up = o.body->joints.p[i].parent;
        if (up != NO_BONE) b.parent = (typeof(b.parent)){true, recipe_words(AT(names, up))};
        PUSH(m, bones, b);
    }
    if (s->edge) {
        const RClothFall *of = call_garb_fall(s->edge); const ClothFallen *made;
        if (!of) return "frill() is for a garment, cloth.wear(..)";
        if ((why = fig_cloth_fell(c, of, &made))) return why;
        o.edge = &made->pattern;
    } else if ((why = along_of(c, m, &bones, &s->along, &o.along))) return why;
    if (s->to.is) { RTexts to = {0}; PUSH(m, to, s->to.v); if ((why = along_of(c, m, &bones, &to, &o.to))) return why; }
    return cloth_sewn(m, &o, out);
}
/// All a fall is told besides its recipe. False: `why`.
static Why asked(FigCloths *c, Mem *m, const RClothFall *f, ClothFalls *o) {
    Why why; size_t cap = 0, bytes = 0; Mesh *on = mem_grow(m, NULL, &cap, f->on.n + 1, sizeof *on); uint8_t *worn = mem_grow(m, NULL, &bytes, f->on.n + 1, 1);
    *o = (ClothFalls){.f = f, .on = on, .worn = worn, .n = f->on.n, .ask = {.of = c, .place = place_at, .spot = spot, .near = call_near(c->ask->run), .threads = c->ask->threads}};
    if ((f->cut.is == CUT_HANG || f->cut.is == CUT_SCARF) && f->on.n && (why = figure_of(c, &f->on.p[0], &o->body))) return why;
    for (size_t i = 0; i < f->on.n; i++) {
        const RFigureRecipe *r = body_of(&f->on.p[i]);
        if ((why = shaped(c, m, &f->on.p[i], &on[i]))) return why;
        worn[i] = !r ? 0 : r->plates.n ? 2 : 1;
    }
    if (f->cut.is == CUT_STUFFED) {
        const RStuffed *r = f->cut.stuffed; size_t few = 0; Mesh *in = mem_grow(m, NULL, &few, r->inside.n + 1, sizeof *in);
        if (r->form.n && (why = shaped(c, m, &r->form.p[0], &in[r->inside.n]))) return why;
        for (size_t i = 0; i < r->inside.n; i++) if ((why = shaped(c, m, &r->inside.p[i], &in[i]))) return why;
        o->form = r->form.n ? &in[r->inside.n] : NULL; o->inside = in; o->n_inside = r->inside.n;
    }
    if (f->cut.is == CUT_WEAR) {
        const RWear *w = f->cut.wear; Mesh *whole = KEPT(m, Mesh); LegsBetween *legs = KEPT(m, LegsBetween); bool is;
        if ((why = legs_of(c, m, w, legs, &is))) return why;
        if (is) o->legs = legs;
        if ((why = laid(c, m, w, KEPT(m, Figure), &o->body)) || (why = shaped(c, m, &w->on, whole))) return why;
        o->whole = whole;
    }
    return NULL;
}
static bool fall_filled(Mem *m, Bytes *to, const void *of) { return fig_fall_keep(m, to, of); }
static Why fell(FigCloths *c, const RClothFall *f, const ClothFallen **out) {
    for (size_t i = 0; i < c->fells.n; i++) if (c->fells.p[i]->of == f) { *out = &c->fells.p[i]->fell; return c->fells.p[i]->why; }
    const FallKey key = key_of(recipe_way_RClothFall(), f);
    for (size_t i = 0; i < c->fells.n; i++) if (!memcmp(&c->fells.p[i]->key, &key, sizeof key)) { *out = &c->fells.p[i]->fell; return c->fells.p[i]->why; }
    // Where the recipe says it is not kept: it may be a copy that goes sooner.
    Mem own; Fell *is = KEPT(&c->mem, Fell); ClothFalls o; Why why = NULL; const FigShelf *l = c->ask->shelf; Bytes said = {0}, there;
    is->key = key;
    mem_open(&own);
    const double begun = l ? l->now() : 0.;
    if (l) recipe_say_whole(&own, &said, recipe_way_RClothFall(), f);
    const bool lay = l && l->had_said(c->ask->of, &own, "fall", said, &there) && fig_fall_kept(&own, there.p, there.n, &is->fell);
    if (lay) (void)0;
    else if (f->cut.is == CUT_SEWN) why = sewn_on(c, &own, f, &is->fell);
    else { why = asked(c, &own, f, &o); if (!why) why = cloth_fallen(&own, &o, &is->fell); }
    if (!lay && !why && l) l->keep_said(c->ask->of, "fall", said, begun, fall_filled, &is->fell);
    if (why) is->why = rig_words(&c->mem, "%s", why);
    MEM_KEEP(&c->mem, &own, MEM_ROOT(is->fell));
    PUSH(&c->mem, c->fells, is);
    *out = &is->fell;
    return is->why;
}
Why fig_cloth_fell(FigCloths *c, const RClothFall *of, const ClothFallen **out) {
    pthread_mutex_lock(&c->lock);
    Why why = fell(c, of, out);
    pthread_mutex_unlock(&c->lock);
    return why;
}

// ---- what is made of it
/// Where it is made: as it fell, or as it lies under what is worn over it.
static Why lies(FigCloths *c, Mem *m, const RCloth *of, ClothPattern *out) {
    const ClothFallen *f; Why why = fig_cloth_fell(c, &of->fall, &f);
    if (why) return why;
    *out = f->pattern;
    if (!of->under || of->under->n != f->pattern.at.n) return NULL;
    out->at = (D3s){0};
    for (size_t i = 0; i < of->under->n; i++) PUSH(m, out->at, wide(of->under->p[i]));
    return NULL;
}
static Why strap(void *of, Mem *m, const RGirth *g, const ClothStrap *lines, size_t many, Mesh *out) {
    const FigCloths *c = of; LIST(FigStrap, FigStraps); FigStraps all = {0};
    for (size_t i = 0; i < many; i++) PUSH(m, all, ((FigStrap){lines[i].line, lines[i].up, lines[i].buckle, lines[i].closed}));
    *out = fig_strapped(m, all.p, all.n, (float)g->w, (float)g->thick, g->buckle.is, g->sewn, g->part, c->ask->threads);
    return NULL;
}
static Why mesh_in(FigCloths *c, Mem *m, const RCloth *of, bool fine, Mesh *out) {
    Mem own; ClothPattern p; Mesh solid, made = {0}; Why why;
    mem_open(&own);
    ClothMake a = {.c = of, .p = &p, .of = c, .strap = strap, .near = call_near(c->ask->run), .threads = c->ask->threads};
    why = lies(c, &own, of, &p);
    if (!why && of->fall.cut.is == CUT_WEAR) { pthread_mutex_lock(&c->lock); why = figure_of(c, &of->fall.cut.wear->on, &a.body); pthread_mutex_unlock(&c->lock); }
    if (!why && of->extra && of->extra->is == EXTRA_ROW && of->extra->row->solid) { why = shaped(c, &own, of->extra->row->solid, &solid); a.solid = &solid; }
    if (!why) why = fine ? cloth_detailed(&own, &a, &made) : cloth_made(&own, &a, &made);
    if (why) why = rig_words(m, "%s", why); else *out = mesh_copy(m, &made);
    mem_close(&own);
    return why;
}
Why fig_cloth_mesh(FigCloths *c, Mem *m, const RCloth *of, Mesh *out) { return mesh_in(c, m, of, false, out); }
/// How far off the cloth its lines are told, m: what is laid along them lies on it.
static const double LIES = 0.002;
Why fig_cloth_lines(FigCloths *c, Mem *m, const RCloth *of, Text name, D3s *at, Ids *from) {
    ClothPattern p; ClothPaths all = {0}; Why why = lies(c, m, of, &p);
    if (why || (why = cloth_lines_at(m, &p, name, &all))) return why;
    PUSH(m, *from, 0);
    for (size_t i = 0; i < all.n; i++) {
        ClothPath *l = &AT(all, i);
        cloth_lifted(&p, l->at, LIES);
        for (size_t k = 0; k < l->at.n + l->closed; k++) PUSH(m, *at, AT(l->at, k % l->at.n));
        PUSH(m, *from, (uint32_t)at->n);
    }
    return NULL;
}
Why fig_body_mesh(FigCloths *c, Mem *m, const RFigureRecipe *of, Mesh *out) {
    const Figure *f; (void)m;
    pthread_mutex_lock(&c->lock);
    Why why = stood(c, of, true, &f);
    pthread_mutex_unlock(&c->lock);
    if (!why) *out = f->mesh;
    return why;
}
static const RCloth *cloth_at(const RShape *s) { return s->is == SHAPE_SOLID && s->solid->is == SOLID_CLOTH ? s->solid->cloth : NULL; }
Why fig_cloth_fine(FigCloths *c, Mem *m, const RShape *of, Mesh *out) {
    const RCloth *is = cloth_at(of);
    *out = (Mesh){0};
    if (!is || is->cord.is || is->extra || is->t <= 0. || is->fall.cut.is != CUT_WEAR || !is->fall.cut.wear->fit) return NULL;
    return mesh_in(c, m, is, true, out);
}
DressSewn fig_cloth_sewn(FigCloths *c, Mem *m, const RShape *of) {
    DressSewn o = {0}; const RCloth *is = cloth_at(of);
    if (is) {
        ClothPattern p;
        if (lies(c, m, is, &p)) return o;
        for (size_t i = 0; i < p.at.n; i++) { V3 at = v3((float)p.at.p[i].c[0], (float)p.at.p[i].c[1], (float)p.at.p[i].c[2]); PUSH(m, o.at, at); PUSH(m, o.arm, 0); }
        for (size_t i = 0; i < p.arms.n; i++) AT(o.arm, p.arms.p[i]) = 1;
        for (size_t l = 0; l < p.lines.n; l++) for (size_t i = 0; i < p.lines.p[l].v.n; i++) PUSH(m, o.edges, AT(o.at, p.lines.p[l].v.p[i]));
        o.tris = p.tris; o.held = p.held; o.stuff = true; o.fabric = is->fall.fabric; o.t = (float)is->t; o.ride = p.ride;
        o.strap = is->extra && is->extra->is == EXTRA_STRAP;
        return o;
    }
    if (of->is != SHAPE_SOLID) return o;
    const RSolid *s = of->solid;
    if (s->is == SOLID_SMOOTH) return fig_cloth_sewn(c, m, &s->smooth.of);
    if (s->is == SOLID_FEWER) return fig_cloth_sewn(c, m, &s->fewer.of);
    if (s->is != SOLID_MOVED) return o;
    o = fig_cloth_sewn(c, m, &s->moved.of);
    const Xf *x = &s->moved.xf; const bool turned = xf_size(x) < 0.; ClothRide *ride = NULL;
    o.at = COPY_OF(m, o.at);
    o.edges = COPY_OF(m, o.edges);
    for (size_t i = 0; i < o.edges.n; i++) o.edges.p[i] = xf_point(x, o.edges.p[i]);
    for (size_t i = 0; i < o.at.n; i++) o.at.p[i] = xf_point(x, o.at.p[i]);
    if (o.ride) { ride = KEPT(m, ClothRide); *ride = *o.ride; ride->at = COPY_OF(m, ride->at); for (size_t i = 0; i < ride->at.n; i++) ride->at.p[i] = xf_point(x, ride->at.p[i]); o.ride = ride; }
    // Its mirror image faces out only when it is turned round.
    #define FLIP(l) do { (l) = COPY_OF(m, l); for (size_t i = 0; i < (l).n; i++) { uint32_t v = (l).p[i].v[1]; (l).p[i].v[1] = (l).p[i].v[2]; (l).p[i].v[2] = v; } } while (0)
    if (turned) { FLIP(o.tris); if (ride) FLIP(ride->tris); }
    #undef FLIP
    return o;
}
bool fig_cloth_girt(FigCloths *c, Mem *m, const RShape *of, V3s *at, Tris *tris) {
    const RCloth *is = cloth_at(of); const Figure *f; ClothPattern p;
    if (!is && of->is == SHAPE_SOLID) return of->solid->is == SOLID_SMOOTH ? fig_cloth_girt(c, m, &of->solid->smooth.of, at, tris) : of->solid->is == SOLID_FEWER && fig_cloth_girt(c, m, &of->solid->fewer.of, at, tris);
    if (!is || is->fall.cut.is != CUT_WEAR || !recipe_is(is->fall.cut.wear->kind, "apron") || lies(c, m, is, &p)) return false;
    pthread_mutex_lock(&c->lock);
    Why why = figure_of(c, &is->fall.cut.wear->on, &f);
    pthread_mutex_unlock(&c->lock);
    return !why && f && cloth_girt(m, &p, f, is->t, at, tris);
}
bool fig_cloth_loosened(FigCloths *c, Mem *m, const RClothFall *of, V3s at, Flags under, V3s *out) {
    ClothFalls o; const ClothFallen *f;
    if (of->cut.is != CUT_WEAR || fig_cloth_fell(c, of, &f)) return false;
    pthread_mutex_lock(&c->lock);
    Why why = asked(c, m, of, &o);
    if (!why) why = cloth_loosened(m, &o, &f->pattern, at, under, out);
    pthread_mutex_unlock(&c->lock);
    return !why && out->n;
}
void fig_cloth_said(FigCloths *c, Mem *m, const RShape *of, FallSaids *out) {
    const RCloth *is = cloth_at(of); const ClothFallen *f;
    if (is && !is->cord.is && !is->extra && !fig_cloth_fell(c, &is->fall, &f)) PUSH(m, *out, ((struct FallSaid){f->said}));
    if (of->is != SHAPE_SOLID) return;
    const RSolid *s = of->solid;
    if (s->is == SOLID_MOVED) fig_cloth_said(c, m, &s->moved.of, out);
    else if (s->is == SOLID_SMOOTH) fig_cloth_said(c, m, &s->smooth.of, out);
    else if (s->is == SOLID_FEWER) fig_cloth_said(c, m, &s->fewer.of, out);
}
void fig_cloth_told(FigCloths *c, Mem *m, const RShape *of, size_t part, ClothTolds *out) {
    FallSaids all = {0};
    fig_cloth_said(c, m, of, &all);
    for (size_t k = 0; k < all.n; k++) {
        const ClothSaid *s = &all.p[k].said;
        ClothTold one = {.part = part, .points = s->points, .crossings = s->crossings, .seconds = s->seconds, .speed_mm = s->speed_mm, .stretch = s->stretch, .inside_mm = s->inside_mm, .settled = s->settled};
        for (size_t j = 0; j < s->findings.n; j++) PUSH(m, one.wrong, ((ClothWrong){s->findings.p[j].message, s->findings.p[j].fix, s->findings.p[j].bad}));
        PUSH(m, *out, one);
    }
}
const RHang *fig_cloth_hung(const RShape *of) {
    while (of->is == SHAPE_SOLID) {
        const RSolid *o = of->solid;
        if (o->is == SOLID_CLOTH) return o->cloth->fall.cut.is == CUT_HANG && !o->cloth->cord.is && !o->cloth->extra ? o->cloth->fall.cut.hang : NULL;
        if (o->is == SOLID_MOVED) of = &o->moved.of;
        else if (o->is == SOLID_SMOOTH) of = &o->smooth.of;
        else if (o->is == SOLID_FEWER) of = &o->fewer.of;
        else return NULL;
    }
    return NULL;
}
Why fig_cloth_head(FigCloths *c, Mem *m, const RShape *on, V3s *pts, V3 *neck) {
    const RFigureRecipe *r = body_of(on); const Figure *f; Words names; size_t head = 0; Flags is = {0}, own = {0};
    if (!r) return "a hat is made to a figure's head";
    pthread_mutex_lock(&c->lock);
    Why why = stood(c, r, true, &f);
    pthread_mutex_unlock(&c->lock);
    if (why) return why;
    names = moved_plains(m, f);
    while (head < names.n && strcmp(names.p[head], "head")) head++;
    if (head == names.n) return "a hat needs a bone named head";
    for (size_t j = 0; j < f->joints.n; j++) { size_t k = j; while (k != NO_BONE && k != head) k = AT(f->joints, k).parent; PUSH(m, is, k == head); }
    const Layer *worn = mesh_layer(&f->mesh, "worn");
    if (worn && worn->data.kind != OF_U32) worn = NULL;
    SIZED(m, own, f->mesh.at.n);
    FILL(own, !worn);
    for (size_t t = 0; worn && t < faces_of(&f->mesh); t++) if (!AT(worn->data.u32, t)) for (uint32_t k = f->mesh.from.p[t]; k < f->mesh.from.p[t + 1]; k++) AT(own, AT(f->mesh.corners, k)) = 1;
    for (size_t v = 0; v < f->skin.n && v < f->mesh.at.n; v++) { const Hang *h = &f->skin.p[v]; if (own.p[v] && AT(is, h->c[0].bone) && h->c[0].by > 0.5f) PUSH(m, *pts, f->mesh.at.p[v]); }
    const Pose g = rig_stands(m, f);
    *neck = AT(g, head).t;
    return NULL;
}

// See kept.h. One walk writes and reads (paint/walk.h). What more than one thing of a figure points at, as clips at a hand, a scene or a thing of
// it, or two materials at one picture, is written once and is one again after.
//
// Left out of a finished one: `sways`, which only the making asks for: what came of them is in `swung`, `chains` and the clips. A body has them.
#include "open/open.h"
#include "dress/harness.h"
#include "dress/moves.h"
#include "dress/swing.h"
#include "dress/swung.h"
#include "fig/fallen.h"
#include "fig/kept.h"
#include "fig/mends.h"
#include "fig/swayed.h"
#include "cloth/sew.h"
#include "motion/move.h"
#include "paint/walk.h"
#include "physics/physics.h"
#include "rig/rig.h"
#include "shoe/shoe.h"

// Of built/said.c and groom/near.h, a set of pictures and a head of hair: their words do not go with a figure's.
void built_maps_write(Mem *m, Bytes *to, const struct Maps *x);
const struct Maps *built_maps_new(Mem *m, const uint8_t *p, size_t n);
bool built_maps_pic(const struct Maps *x, int fig_kind, Bytes *out);
void groom_near_pack(Mem *m, Bytes *to, const struct Groom *g);
bool groom_near_unpack(Mem *m, const Bytes *from, struct Groom **out);
bool groom_near_hung(const struct Groom *g, size_t bones);

typedef enum { OF_BYTES, OF_CLIPS, OF_MESH, OF_HAND, OF_HOLD, OF_THING, OF_STAGE, OF_LAPS, OF_MAPS, OF_GROOM } SharedOf;
typedef struct { SharedOf is; const void *p; size_t n; } Shared;
LIST(Shared, Shareds);
typedef struct { Io io; Shareds seen; } Keep;

#define ROOM(k, T) ({ size_t cap_ = 0; T *new_ = mem_grow((k)->io.m, NULL, &cap_, 1, sizeof(T)); *new_ = (T){0}; new_; })
#define ONE(k, x) ONE_IO(&(k)->io, x)
#define NUMBERS(k, list) LIST_IO(&(k)->io, list)
/// A list walked thing by thing, each as `x`.
#define EACH(k, list, x, ...) do { \
    __auto_type l_ = &(list); const bool in_ = !(k)->io.to; const size_t many_ = many_io(&(k)->io, l_->n); __typeof__(*l_) new_ = {0}; \
    for (size_t e_ = 0; e_ < many_ && (k)->io.ok; e_++) { \
        __typeof__(*l_->p) x; \
        memset(&x, 0, sizeof x); \
        if (!in_) x = l_->p[e_]; \
        __VA_ARGS__ \
        if (in_ && (k)->io.ok) PUSH((k)->io.m, new_, x); \
    } \
    if (in_) *l_ = new_; \
} while (0)
static void word(Keep *k, const char **w) { word_io(&k->io, w); }
static void must(Keep *k, const char **w) { word_io(&k->io, w); if (!*w) k->io.ok = false; }
static void flag(Keep *k, bool *b) { flag_io(&k->io, b); }
static void size(Keep *k, size_t *n) { size_io(&k->io, n); }
#define ENUM_IO(k, x, most_) do { uint32_t e = (uint32_t)(x); ONE(k, e); if (e >= (uint32_t)(most_)) (k)->io.ok = false; else (x) = (__typeof__(x))e; } while (0)
#define WORDS_IO(k, list) EACH(k, list, w_, { must(k, &w_); })
/// What a recipe says, as its own words.
static void said(Keep *k, const Way *w, void *of) {
    Io *o = &k->io; Bytes b = {0};
    if (o->to) { const Text t = recipe_debug(o->m, w, of); shelf_list(o->m, o->to, t.p, t.n, 1); return; }
    LIST_IO(o, b);
    if (o->ok) o->ok = recipe_read(o->m, w, (Text){(const char *)b.p, b.n}, of);
}
static void json(Keep *k, Json *j) {
    Io *o = &k->io; Bytes b = {0}; JsonWrong w;
    if (o->to) { JsonOut to = json_out(o->m, false); json_put(&to, j); shelf_list(o->m, o->to, to.to.p, to.to.n, 1); return; }
    LIST_IO(o, b);
    if (o->ok) o->ok = json_read(o->m, b.p, b.n, j, &w);
}
#define JSONS_IO(k, list) EACH(k, list, j_, { json(k, &j_); })
/// Something pointed at. True: it was not met before, and is to be walked now; `at` is then where it goes when it is read (`met`).
static bool first(Keep *k, SharedOf is, const void **p, size_t n, size_t *at) {
    uint32_t which = 0;
    if (k->io.to && *p) {
        while (which < k->seen.n && !(k->seen.p[which].is == is && k->seen.p[which].p == *p && k->seen.p[which].n == n)) which++;
        which++;
    }
    ONE(k, which);
    if (!k->io.ok || !which) { *p = NULL; return false; }
    *at = which - 1;
    if (*at < k->seen.n) {
        const Shared *s = &k->seen.p[*at];
        if (s->is != is || !s->p) k->io.ok = false;
        *p = s->p;
        return false;
    }
    if (*at > k->seen.n) { k->io.ok = false; *p = NULL; return false; }
    PUSH(k->io.m, k->seen, ((Shared){is, k->io.to ? *p : NULL, n}));
    return true;
}
static void met(Keep *k, size_t at, const void *p, size_t n) { if (!k->io.to) { AT(k->seen, at).p = p; AT(k->seen, at).n = n; } }
/// `T *x` pointed at by `at_`, NULL for none, walked by `walk`.
#define POINTED(k, is, T, at_, walk) do { \
    const void *p_ = (at_); size_t i_ = 0; \
    if (first(k, is, &p_, 0, &i_)) { T *x_ = ROOM(k, T); if ((k)->io.to) *x_ = *(at_); walk(k, x_); met(k, i_, x_, 0); if (!(k)->io.to) (at_) = x_; } \
    else if (!(k)->io.to) (at_) = p_; \
} while (0)
static void bytes(Keep *k, Bytes *b) {
    const void *p = b->n ? b->p : NULL; size_t at = 0, n = b->n;
    if (first(k, OF_BYTES, &p, n, &at)) { NUMBERS(k, *b); met(k, at, b->p, b->n); if (!b->n) k->io.ok = false; }
    else if (!k->io.to) *b = p ? (Bytes){(uint8_t *)(uintptr_t)p, k->seen.p[at].n, k->seen.p[at].n} : (Bytes){0};
}

// ---- lists of what has gaps between its parts, part by part
static void hangs(Keep *k, Hangs *h) {
    LIST(uint16_t, Bones); Bones bone = {0}; Floats by = {0}; Mem *m = k->io.m;
    if (k->io.to) {
        SIZED(m, bone, h->n * HANGS);
        SIZED(m, by, h->n * HANGS);
        for (size_t i = 0; i < bone.n; i++) { const Share *s = &h->p[i / HANGS].c[i % HANGS]; bone.p[i] = s->bone; by.p[i] = s->by; }
    }
    NUMBERS(k, bone);
    NUMBERS(k, by);
    if (k->io.to) return;
    *h = (Hangs){0};
    if (bone.n != by.n || bone.n % HANGS) k->io.ok = false;
    if (!k->io.ok || !bone.n) return;
    SIZED(m, *h, bone.n / HANGS);
    for (size_t i = 0; i < bone.n; i++) h->p[i / HANGS].c[i % HANGS] = (Share){bone.p[i], by.p[i]};
}
static void shares(Keep *k, Shares *l) { EACH(k, *l, s, { ONE(k, s.bone); ONE(k, s.by); }); }
static void lap(Keep *k, Lap *l) { size(k, &l->up); size(k, &l->low); NUMBERS(k, l->over); NUMBERS(k, l->pts); ONE(k, l->give); flag(k, &l->has_from); ONE(k, l->from); }
static void slide_more(Keep *k, struct SlideMore *x) {
    EACH(k, x->laps, l, { lap(k, &l); });
    EACH(k, x->soft, s, { ONE(k, s.at); ONE(k, s.out); ONE(k, s.room); shares(k, &s.on); });
}
static void hung(Keep *k, struct Hung *h) {
    size(k, &h->base);
    EACH(k, h->leaves, l, { size(k, &l.joint); ONE(k, l.axis); ONE(k, l.low); NUMBERS(k, l.inner); ONE(k, l.most); ONE(k, l.lap); });
    flag(k, &h->over);
    EACH(k, h->laps, l, { lap(k, &l.lap); ONE(k, l.at); });
}

// ---- hands and what they hold
static void hand(Keep *k, Hand *h) {
    size(k, &h->side); size(k, &h->joint);
    if (h->side > 1) k->io.ok = false;
    ONE(k, h->rest); ONE(k, h->ahead); ONE(k, h->palm); ONE(k, h->thumb); ONE(k, h->long_); ONE(k, h->wide); ONE(k, h->k);
    for (int i = 0; i < 5; i++) {
        Finger *f = &h->digits[i];
        flag(k, &f->is);
        NUMBERS(k, f->joints); NUMBERS(k, f->at); ONE(k, f->flex);
        for (int j = 0; j < 3; j++) NUMBERS(k, f->skin[j]);
        NUMBERS(k, f->pad); ONE(k, f->thick); ONE(k, f->rest);
    }
    EACH(k, h->skin, p, { ONE(k, p.p); ONE(k, p.out); for (int i = 0; i < 4; i++) { ONE(k, p.by[i].slot); ONE(k, p.by[i].by); if (p.by[i].slot >= SLOTS) k->io.ok = false; } });
    NUMBERS(k, h->tris); NUMBERS(k, h->inside); flag(k, &h->together);
}
static void grip(Keep *k, Grip *g) {
    ENUM_IO(k, g->kind, GRIP_FLAT + 1);
    ONE(k, g->digits); ONE(k, g->open); ONE(k, g->held); ONE(k, g->shape.at); ONE(k, g->shape.ways); ONE(k, g->shape.half); flag(k, &g->shape.whole); ONE(k, g->shape.long_); ONE(k, g->shape.ends);
    for (int i = 0; i < 5; i++) { flag(k, &g->off[i].is); ONE(k, g->off[i].near); ONE(k, g->off[i].deep); }
}
static void hold(Keep *k, Hold *h) {
    POINTED(k, OF_HAND, Hand, h->hand, hand);
    ONE(k, h->digits); flag(k, &h->has_on); grip(k, &h->grip); size(k, &h->joint); flag(k, &h->follows); word(k, &h->name); flag(k, &h->always);
}

// ---- clips
static void thing(Keep *k, StageThing *t) {
    must(k, &t->name); mesh_io(&k->io, &t->mesh); flag(k, &t->made);
    if (k->io.to || !k->io.ok) return;
    // Its walls and trees are found again from its mesh, as the scene found them.
    Stage s = {0};
    stage_put(k->io.m, &s, t->name, &t->mesh, t->made);
    if (s.things.n) *t = *s.things.p[0]; else k->io.ok = false;
}
static void stage(Keep *k, Stage *s) {
    flag(k, &s->floored); ONE(k, s->floor);
    EACH(k, s->things, t, { POINTED(k, OF_THING, StageThing, t, thing); if (!t) k->io.ok = false; });
    NUMBERS(k, s->loose);
}
static void baked(Keep *k, struct Baked *b) {
    PhSaid s = {0};
    bool more = b->more != NULL;
    flag(k, &b->has_from); ONE(k, b->from); flag(k, &more);
    if (!more || !k->io.ok) return;
    if (k->io.to) s = *(const PhSaid *)b->more;
    EACH(k, s.hits, h, { ONE(k, h.t); ONE(k, h.at); word(k, &h.bone); word(k, &h.on); word(k, &h.stuff[0]); word(k, &h.stuff[1]); ONE(k, h.speed); ONE(k, h.push); });
    EACH(k, s.broke, h, { word(k, &h.name); ONE(k, h.t); size(k, &h.into); });
    WORDS_IO(k, s.notes);
    if (!k->io.to) { PhSaid *is = ROOM(k, PhSaid); *is = s; b->more = is; }
}
static void roamed(Keep *k, Roamed *r) {
    ENUM_IO(k, r->under, UNDER_SCENE + 1);
    ONE(k, r->slope); ONE(k, r->goes);
    EACH(k, r->borne, b, { ONE(k, b.from); ONE(k, b.to); ENUM_IO(k, b.by, BORNE_BELLY + 1); });
    EACH(k, r->grips, g, { size(k, &g.limb); ONE(k, g.from); ONE(k, g.to); if (g.limb > 3) k->io.ok = false; });
    flag(k, &r->has_water); flag(k, &r->has_edge); flag(k, &r->has_stands); flag(k, &r->has_pit);
    ONE(k, r->water); ONE(k, r->stands); ONE(k, r->pit); ONE(k, r->edge); NUMBERS(k, r->away);
}
static void clip(Keep *k, Clip *c) {
    must(k, &c->name); ONE(k, c->fps); flag(k, &c->looped); flag(k, &c->thin);
    EACH(k, c->frames, p, { NUMBERS(k, p); });
    NUMBERS(k, c->before);
    EACH(k, c->morphs, p, { NUMBERS(k, p); });
    WORDS_IO(k, c->notes);
    JSONS_IO(k, c->did);
    EACH(k, c->expects, e, { said(k, recipe_way_RExpect(), &e); });
    POINTED(k, OF_STAGE, Stage, c->stage, stage);
    size(k, &c->things);
    bool weighed = c->physics != NULL;
    flag(k, &weighed);
    if (weighed) { struct Baked *b = ROOM(k, struct Baked); if (k->io.to) *b = *c->physics; baked(k, b); c->physics = b; }
    EACH(k, c->free, f, { size(k, &f.side); NUMBERS(k, f.by); if (f.side > 1) k->io.ok = false; });
    NUMBERS(k, c->lap);
    EACH(k, c->events, e, { must(k, &e.name); ONE(k, e.t); ONE(k, e.long_); word(k, &e.bone); });
    NUMBERS(k, c->tossed);
    EACH(k, c->props, p, {
        word(k, &p.name); size(k, &p.thing); NUMBERS(k, p.at);
        EACH(k, p.by, b, { POINTED(k, OF_HOLD, Hold, b.by, hold); ONE(k, b.from); ONE(k, b.to); });
        EACH(k, p.led, l, { ONE(k, l.limb); NUMBERS(k, l.by); });
    });
    roamed(k, &c->roam);
    ONE(k, c->held);
}
static void clips(Keep *k, Clips *c) {
    const void *p = c->n ? c->p : NULL; size_t at = 0;
    if (first(k, OF_CLIPS, &p, c->n, &at)) { EACH(k, *c, x, { clip(k, &x); }); met(k, at, c->p, c->n); if (!c->n) k->io.ok = false; }
    else if (!k->io.to) *c = p ? (Clips){(Clip *)(uintptr_t)p, k->seen.p[at].n, k->seen.p[at].n} : (Clips){0};
}

static void joints(Keep *k, Joints *l) { EACH(k, *l, j, { must(k, &j.name); size(k, &j.parent); ONE(k, j.rest); }); }
static void chains(Keep *k, ChainOfs *l) {
    EACH(k, *l, c, {
        WORDS_IO(k, c.bones);
        bool is = c.chain != NULL;
        flag(k, &is);
        if (is) { struct Chain *x = ROOM(k, struct Chain); if (k->io.to) *x = *c.chain; word(k, &x->of); word(k, &x->parent); ONE(k, x->radius); c.chain = x; }
    });
}
static void swung(Keep *k, Swungs *l) {
    EACH(k, *l, s, {
        word(k, &s.of); size(k, &s.bones); ONE(k, s.off_mm); flag(k, &s.limbs); ONE(k, s.on_limbs_mm); ONE(k, s.swings_mm); ONE(k, s.loop_mm); flag(k, &s.lined); ONE(k, s.line);
        NUMBERS(k, s.in_clips); ONE(k, s.ms);
    });
}

// ---- the figure
static void mesh(Keep *k, Mesh *m) { mesh_io(&k->io, m); if (!k->io.to && k->io.ok && !mesh_by_threes(m)) k->io.ok = false; }
/// What another part writes, as NUMBERS has a list of bytes, but written where it is to lie: hair is half of all a beast is kept as.
static size_t part_from(Keep *k) { const uint64_t none = 0; bytes_put(k->io.m, k->io.to, &none, sizeof none); return k->io.to->n; }
static void part_to(Keep *k, size_t from) { const uint64_t n = k->io.to->n - from; memcpy(&AT(*k->io.to, from - sizeof n), &n, sizeof n); }
static void groom(Keep *k, const struct Groom **g) {
    const void *p = *g; size_t at = 0; Bytes b = {0};
    if (!first(k, OF_GROOM, &p, 0, &at)) { *g = p; if (!p) k->io.ok = false; return; }
    if (k->io.to) { const size_t from = part_from(k); groom_near_pack(k->io.m, k->io.to, *g); part_to(k, from); return; }
    NUMBERS(k, b);
    if (!k->io.ok) return;
    struct Groom *is = NULL;
    if (!groom_near_unpack(k->io.m, &b, &is)) { k->io.ok = false; return; }
    *g = is;
    met(k, at, is, 0);
}
static bool under(const uint32_t *p, size_t n, size_t many) { for (size_t i = 0; i < n; i++) if (p[i] >= many) return false; return true; }
static bool layer_under(const Mesh *m, const char *name, size_t many) { const Layer *l = mesh_layer(m, name); return !l || (l->data.kind == OF_U32 && under(l->data.u32.p, l->data.u32.n, many)); }
/// A hand: of each finger one to three bones, where each is and where the last ends, and its skin by places in the hand's own.
static bool hand_sound(const Hand *h, size_t n) {
    const size_t skin = h->skin.n;
    bool ok = h->joint < n && h->k > 0.f && h->k < 1e6f && h->long_ > 0.f && h->long_ < 1e6f && under(h->inside.p, h->inside.n, skin) && (!h->tris.n || under(h->tris.p[0].v, h->tris.n * 3, skin));
    for (int d = 0; d < 5 && ok; d++) {
        const Finger *f = &h->digits[d];
        ok = f->is ? f->joints.n > 0 && f->joints.n < 4 && f->at.n == f->joints.n + 1 : !f->joints.n;
        for (size_t i = 0; ok && i < f->joints.n; i++) ok = f->joints.p[i] < n;
        for (int i = 0; ok && i < 3; i++) ok = under(f->skin[i].p, f->skin[i].n, skin);
        ok = ok && under(f->pad.p, f->pad.n, skin);
    }
    return ok;
}
static bool hold_sound(const Hold *h, size_t n) { return (!h->hand || hand_sound(h->hand, n)) && (h->joint < n || h->joint == NO_BONE); }
/// `n`: how many bones it turns; `shapes`: how many shapes there are for it to set.
static bool clip_sound(const Clip *c, size_t n, size_t shapes) {
    const size_t many = c->frames.n, things = c->stage ? c->stage->things.n : 0;
    bool ok = (!c->before.n || c->before.n == n) && (!c->morphs.n || c->morphs.n == many) && (!c->lap.n || c->lap.n == many);
    for (size_t i = 0; ok && i < many; i++) ok = c->frames.p[i].n == n;
    for (size_t i = 0; ok && i < c->morphs.n; i++) ok = c->morphs.p[i].n == shapes;
    for (size_t i = 0; ok && i < c->free.n; i++) ok = c->free.p[i].by.n == many;
    for (size_t i = 0; ok && i < c->roam.away.n; i++) ok = c->roam.away.p[i] < n;
    for (size_t i = 0; ok && c->stage && i < c->stage->loose.n; i++) ok = c->stage->loose.p[i] && c->stage->loose.p[i] <= things;
    for (size_t i = 0; ok && i < c->props.n; i++) {
        const Prop *p = &c->props.p[i];
        ok = (p->thing == NO_BONE || p->thing < things) && p->at.n == many;
        for (size_t k = 0; ok && k < p->by.n; k++) ok = !p->by.p[k].by || hold_sound(p->by.p[k].by, n);
        for (size_t k = 0; ok && k < p->led.n; k++) { ok = p->led.p[k].by.n == many; for (size_t j = 0; ok && j < sizeof p->led.p[k].limb / sizeof *p->led.p[k].limb; j++) ok = p->led.p[k].limb[j] < n; }
    }
    return ok;
}
static bool laps_sound(const Lap *l, size_t n) { return l->up < n && l->low < n; }
static bool armour_sound(const Figure *f, size_t n) {
    bool ok = true;
    for (size_t i = 0; ok && i < f->slides.n; i++) {
        const struct Slide *s = &f->slides.p[i];
        ok = s->joint < n && s->of[0] < n && s->of[1] < n;
        for (size_t k = 0; ok && s->more && k < s->more->laps.n; k++) ok = laps_sound(&s->more->laps.p[k], n);
        for (size_t k = 0; ok && s->more && k < s->more->soft.n; k++) { const Shares *on = &s->more->soft.p[k].on; for (size_t j = 0; ok && j < on->n; j++) ok = on->p[j].bone < n; }
    }
    for (size_t i = 0; ok && i < f->hung.n; i++) {
        const struct Hung *h = &f->hung.p[i];
        ok = h->base < n;
        for (size_t k = 0; ok && k < h->leaves.n; k++) ok = h->leaves.p[k].joint < n;
        for (size_t k = 0; ok && k < h->laps.n; k++) ok = laps_sound(&h->laps.p[k].lap, n);
    }
    return ok;
}
/// Whether all in it that says a place of another list says one that is there: what was read is asked no more after.
/// `n`: how many bones it hangs on.
static bool sound(const Figure *f, size_t n) {
    const size_t points = f->mesh.at.n;
    for (size_t i = 0; i < f->joints.n; i++) if (f->joints.p[i].parent != NO_BONE && f->joints.p[i].parent >= i) return false;
    if (f->skin.n != points) return false;
    Mem own; bool each = f->guest.n <= f->joints.n; Flags had = {0};
    mem_open(&own);
    SIZED(&own, had, f->guest.n);
    FILL(had, 0);
    for (size_t i = 0; i < f->guest.n && each; i++) { const Guest *x = &f->guest.p[i]; each = x->was < f->guest.n && !had.p[x->was] && (x->up == NO_BONE || x->up < f->guest.n); if (each) had.p[x->was] = 1; }
    mem_close(&own);
    if (!each) return false;
    for (size_t i = 0; i < f->skin.n; i++) for (int k = 0; k < HANGS; k++) if (f->skin.p[i].c[k].bone >= n && f->skin.p[i].c[k].by != 0.f) return false;
    for (size_t i = 0; i < f->morphs.n; i++) for (size_t k = 0; k < f->morphs.p[i].moves.n; k++) if (f->morphs.p[i].moves.p[k].v >= points) return false;
    for (size_t i = 0; i < f->clips.n; i++) if (!clip_sound(&f->clips.p[i], n, f->morphs.n)) return false;
    for (size_t i = 0; i < f->holds.n; i++) if (!hold_sound(f->holds.p[i], n)) return false;
    for (size_t i = 0; i < f->fine.n; i++) if (f->fine.p[i].slot >= f->mats.n) return false;
    if (!armour_sound(f, n) || !layer_under(&f->mesh, "mat", f->mats.n)) return false;     // ("named" may say none of its names: a face nobody found has no number, and who reads it looks)
    for (size_t i = 0; i < f->grooms.n; i++) if (!groom_near_hung(f->grooms.p[i], n)) return false;
    for (size_t i = 0; i < f->driven.n; i++) if (f->driven.p[i].joint >= n || f->driven.p[i].of >= n) return false;
    return true;
}
/// `on`: whose bones it hangs on when it is the skin under another; NULL for a figure of its own.
static void figure(Keep *k, Figure *f, const Figure *on) {
    bool is;
    if (k->io.to && (f->maps || f->bald)) { k->io.ok = false; return; }         // nobody makes one yet
    word(k, &f->name);
    joints(k, &f->joints);
    mesh(k, &f->mesh);
    hangs(k, &f->skin);
    WORDS_IO(k, f->mats);
    EACH(k, f->guest, g, { must(k, &g.name); size(k, &g.up); size(k, &g.was); });
    EACH(k, f->also, a, { must(k, &a.said); must(k, &a.is); ONE(k, a.along); });
    EACH(k, f->morphs, x, { must(k, &x.name); NUMBERS(k, x.moves); });
    clips(k, &f->clips);
    JSONS_IO(k, f->look.materials); JSONS_IO(k, f->look.textures); JSONS_IO(k, f->look.samplers);
    EACH(k, f->look.images, i, { word(k, &i.kind); word(k, &i.name); bytes(k, &i.bytes); });
    size(k, &f->loose);
    WORDS_IO(k, f->notes);
    EACH(k, f->cloth, c, {
        ClothSaid *s = &c.said;
        size(k, &s->points); ONE(k, s->seconds); flag(k, &s->settled); ONE(k, s->speed_mm); ONE(k, s->stretch); ONE(k, s->inside_mm); size(k, &s->crossings);
        EACH(k, s->findings, x, { must(k, &x.message); word(k, &x.fix); flag(k, &x.bad); });
    });
    EACH(k, f->driven, d, { size(k, &d.joint); size(k, &d.of); ONE(k, d.line); ENUM_IO(k, d.how, HOW_KNUCKLE + 1); ONE(k, d.share); ONE(k, d.up); });
    EACH(k, f->slides, s, { size(k, &s.joint); ONE(k, s.of); ONE(k, s.share); POINTED(k, OF_LAPS, struct SlideMore, s.more, slide_more); });
    EACH(k, f->hung, h, { hung(k, &h); });
    WORDS_IO(k, f->parts); WORDS_IO(k, f->named);
    if (!k->io.to) f->sways = (Sways){0};
    chains(k, &f->chains);
    swung(k, &f->swung);
    EACH(k, f->holds, h, { POINTED(k, OF_HOLD, Hold, h, hold); if (!h) k->io.ok = false; });
    ONE(k, f->lift);
    EACH(k, f->arches, a, { ONE(k, a.o); ONE(k, a.out); ONE(k, a.ahead); ONE(k, a.k); ONE(k, a.long_); ONE(k, a.ankle); ONE(k, a.tendon); NUMBERS(k, a.line); ONE(k, a.turn); });
    ONE(k, f->pitch); ONE(k, f->high); ONE(k, f->fluff); word(k, &f->gait);
    EACH(k, f->blend, b, { must(k, &b.name); EACH(k, b.of, s, { must(k, &s.clip); ONE(k, s.speed); ONE(k, s.direction); }); });
    EACH(k, f->sets, b, { must(k, &b.name); must(k, &b.kind); flag(k, &b.first); EACH(k, b.of, s, { must(k, &s.clip); must(k, &s.group); must(k, &s.from); must(k, &s.to); ONE(k, s.speed); ONE(k, s.direction); flag(k, &s.aims); ONE(k, s.aim); }); });
    EACH(k, f->fine, p, { ONE(k, p.part); ONE(k, p.slot); POINTED(k, OF_MESH, Mesh, p.mesh, mesh); });
    NUMBERS(k, f->keeps); NUMBERS(k, f->hid);
    EACH(k, f->grooms, g, { groom(k, &g); });
    WORDS_IO(k, f->hairy);
    is = f->bare != NULL;
    flag(k, &is);
    if (is && on) k->io.ok = false;
    if (is && k->io.ok) { Figure *b = ROOM(k, Figure); if (k->io.to) *b = *f->bare; figure(k, b, f); f->bare = b; }
    ONE(k, f->dress); ONE(k, f->cut); ONE(k, f->sewn); flag(k, &f->blocks);
    // With `backs` it says whether something of it was taken apart, which stands last.
    uint8_t backs = (uint8_t)((f->backs ? 1 : 0) | (f->echo.n || f->moved ? 2 : 0));
    ONE(k, backs);
    if (backs > 3) k->io.ok = false;
    f->backs = backs & 1;
    is = f->girth != NULL;
    flag(k, &is);
    if (is) {
        struct Girth *g = ROOM(k, struct Girth);
        if (k->io.to) *g = *f->girth;
        for (int i = 0; i < 2; i++) { GirthHalf *h = &g->half[i]; size(k, &h->bone); ONE(k, h->low); ONE(k, h->step); ONE(k, h->y); NUMBERS(k, h->out); if (h->bone >= f->joints.n) k->io.ok = false; }
        ONE(k, g->size);
        f->girth = g;
    }
    ONE(k, f->stoop);
    // Bones that go as others do, and where skin was that is somewhere else since.
    if (backs & 2) EACH(k, f->echo, e, { size(k, &e.joint); size(k, &e.of); ONE(k, e.large); const size_t many = on ? on->joints.n : f->joints.n; if (e.joint >= many || (e.of != NO_BONE && e.of >= many)) k->io.ok = false; });
    is = f->moved != NULL;
    if (backs & 2) flag(k, &is); else is = false;
    if (is) {
        Tri3s skin = {0}; Ids of = {0}; OpenShifts all = {0};
        if (k->io.to) open_moved_of(f->moved, &skin, &of, &all);
        NUMBERS(k, skin); NUMBERS(k, of); NUMBERS(k, all);
        if (of.n != skin.n || !skin.n) k->io.ok = false;
        for (size_t i = 0; k->io.ok && i < of.n; i++) if (of.p[i] > all.n) k->io.ok = false;
        for (size_t i = 0; k->io.ok && i < all.n; i++) if (!all.p[i].set || all.p[i].set > all.p[i].most || all.p[i].most > all.p[all.n - 1].most || all.p[i].most > all.n) k->io.ok = false;
        if (!k->io.to) f->moved = k->io.ok ? open_moved(k->io.m, skin, of, all, 1) : NULL;
    }
    if (k->io.ok && !sound(f, on ? on->joints.n : f->joints.n)) k->io.ok = false;
}
/// What stands round a thing that swings, or its sheet: a mesh and what that hangs on, and nothing else. `n`: how many bones there are.
static void hanging(Keep *k, Figure *f, size_t n) {
    if (k->io.to && (f->name || f->joints.n || f->mats.n || f->morphs.n || f->clips.n || f->look.materials.n || f->notes.n || f->bare || f->grooms.n || f->fine.n || f->sways.n)) k->io.ok = false;
    mesh(k, &f->mesh);
    hangs(k, &f->skin);
    if (f->skin.n && f->skin.n != f->mesh.at.n) k->io.ok = false;
    for (size_t i = 0; k->io.ok && i < f->skin.n; i++) for (int c = 0; c < HANGS; c++) if (f->skin.p[i].c[c].bone >= n && f->skin.p[i].c[c].by != 0.f) k->io.ok = false;
}
static void sway(Keep *k, struct Sway *s, size_t bones) {
    SwingSheet *c = &s->s;
    word(k, &s->name); ONE(k, s->swing.amount); ONE(k, s->swing.bones); flag(k, &s->rope);
    ONE(k, c->fabric.weight); ONE(k, c->fabric.stretch); ONE(k, c->fabric.shear); ONE(k, c->fabric.bend); ONE(k, c->fabric.air);
    hanging(k, &c->sheet, bones);
    mesh(k, &c->whole);
    ONE(k, c->thick);
    EACH(k, c->with, l, { NUMBERS(k, l); });
    NUMBERS(k, c->free); NUMBERS(k, c->place); flag(k, &c->round); flag(k, &c->open); ONE(k, c->size); flag(k, &c->folded);
    NUMBERS(k, s->nodes); NUMBERS(k, s->thick); ONE(k, s->holder); ONE(k, s->blown); flag(k, &s->gives);
    hanging(k, &s->wall, bones);
    if (k->io.to || !k->io.ok) return;
    const size_t points = c->sheet.mesh.at.n;
    if (c->free.n != points || c->place.n != points || c->with.n != c->whole.at.n || s->thick.n != s->nodes.n || s->holder >= bones) k->io.ok = false;
    for (size_t i = 0; i < c->with.n; i++) for (size_t j = 0; j < c->with.p[i].n; j++) if (c->with.p[i].p[j].v >= points) k->io.ok = false;
}
static void maps(Keep *k, FigMaps *l) {
    EACH(k, *l, x, {
        must(k, &x.material); ONE(k, x.size); flag(k, &x.within);
        const void *p = x.made; size_t at = 0; Bytes b = {0};
        if (first(k, OF_MAPS, &p, 0, &at)) {
            if (k->io.to) { const size_t from = part_from(k); built_maps_write(k->io.m, k->io.to, x.made); part_to(k, from); } else NUMBERS(k, b);
            if (!k->io.to && k->io.ok) { x.made = built_maps_new(k->io.m, b.p, b.n); if (x.made) met(k, at, x.made, 0); else k->io.ok = false; }
        } else if (!k->io.to) x.made = p;
        // Its pictures are mostly those of the set.
        for (int i = 0; i < FIG_KINDS && k->io.ok; i++) {
            Bytes own = {0};
            const bool there = x.made && built_maps_pic(x.made, i, &own);
            bool same = k->io.to && there && own.p == x.file[i].p && own.n == x.file[i].n;
            flag(k, &same);
            if (!same) bytes(k, &x.file[i]); else if (!there) k->io.ok = false; else x.file[i] = own;
        }
        flag(k, &x.grained); ONE(k, x.metres); ONE(k, x.strength);
        EACH(k, x.beside, s, { must(k, &s.end); bytes(k, &s.b); });
        size(k, &x.drawings);
    });
}
static void all_of(Keep *k, FigAll *a, FigNotes *unmade) {
    size_t many = many_io(&k->io, a->many), cap = 0;
    bool lent = a->lent != NULL;
    Figure *is = ROOM(k, Figure), *lods = mem_grow(k->io.m, NULL, &cap, many + 1, sizeof *lods);
    if (k->io.to) *is = *a->is;
    figure(k, is, NULL);
    for (size_t i = 0; i < many && k->io.ok; i++) { if (k->io.to) lods[i] = a->lods[i]; figure(k, &lods[i], NULL); }
    maps(k, &a->maps);
    flag(k, &lent);
    if (lent) {
        cap = 0;
        FigMaps *l = mem_grow(k->io.m, NULL, &cap, many + 1, sizeof *l);
        for (size_t i = 0; i < many && k->io.ok; i++) { if (k->io.to) l[i] = a->lent[i]; maps(k, &l[i]); }
        a->lent = l;
    }
    said(k, recipe_way_RStuffs(), &a->worn);
    ONE(k, a->px);
    WORDS_IO(k, *unmade);
    a->is = is; a->lods = lods; a->many = many;
}
bool fig_keep(Mem *m, Bytes *to, const FigAll *a, const FigNotes *unmade) {
    Keep k = {.io = {.m = m, .to = to, .ok = true}}; FigAll one = *a; FigNotes notes = *unmade;       // the walk does not change what it writes
    all_of(&k, &one, &notes);
    return k.io.ok;
}
bool fig_kept(Mem *m, const uint8_t *p, size_t n, FigAll *out, FigNotes *unmade) {
    Keep k = {.io = {.m = m, .from = {p, n}, .ok = true}}; FigAll one = {0}; FigNotes notes = {0};
    all_of(&k, &one, &notes);
    if (!k.io.ok || k.io.from.n) return false;
    *out = one;
    for (size_t i = 0; i < notes.n; i++) PUSH(m, *unmade, notes.p[i]);
    return true;
}

bool fig_maps_keep(Mem *m, Bytes *to, const FigMaps *of) {
    Keep k = {.io = {.m = m, .to = to, .ok = true}}; FigMaps all = *of;
    maps(&k, &all);
    return k.io.ok;
}
bool fig_maps_kept(Mem *m, const uint8_t *p, size_t n, FigMaps *out) {
    Keep k = {.io = {.m = m, .from = {p, n}, .ok = true}}; FigMaps all = {0};
    maps(&k, &all);
    if (!k.io.ok || k.io.from.n) return false;
    *out = all;
    return true;
}

static void body(Keep *k, Figure *f) {
    Sways all = f->sways;
    figure(k, f, NULL);
    EACH(k, all, s, { sway(k, &s, f->joints.n); });
    f->sways = all;
}
bool fig_body_keep(Mem *m, Bytes *to, const Figure *f) {
    Keep k = {.io = {.m = m, .to = to, .ok = true}}; Figure one = *f;
    body(&k, &one);
    return k.io.ok;
}
bool fig_body_kept(Mem *m, const uint8_t *p, size_t n, Figure *out) {
    Keep k = {.io = {.m = m, .from = {p, n}, .ok = true}}; Figure one = {0};
    body(&k, &one);
    if (!k.io.ok || k.io.from.n) return false;
    *out = one;
    return true;
}

// ---- one clip, and what hangs of hair through all of them
/// What a body holds is one with what its clips hold of it, there and here.
static void held_by(Keep *k, const Figure *f) {
    for (size_t i = 0; i < f->holds.n; i++) {
        PUSH(k->io.m, k->seen, ((Shared){OF_HOLD, f->holds.p[i], 0}));
        if (f->holds.p[i]->hand) PUSH(k->io.m, k->seen, ((Shared){OF_HAND, f->holds.p[i]->hand, 0}));
    }
}
bool fig_known(const Figure *f, uint8_t key[32]) {
    Mem own; Bytes b = {0};
    mem_open(&own);
    const bool ok = fig_body_keep(&own, &b, f);
    if (ok) { const ShelfKey is = shelf_key(b.p, b.n); memcpy(key, is.b, sizeof is.b); }
    mem_close(&own);
    return ok;
}
bool fig_clip_known(const uint8_t body_[32], const Figure *f, const RClipRecipe *r, const Stage *s, const void *done, uint8_t key[32]) {
    Mem own; Bytes b = {0}; Stage on = *s; Clips before = *(const Clips *)done;
    mem_open(&own);
    bytes_put(&own, &b, body_, 32);
    recipe_say_whole(&own, &b, recipe_way_RClipRecipe(), r);
    Keep k = {.io = {.m = &own, .to = &b, .ok = true}};
    held_by(&k, f);
    stage(&k, &on);
    clips(&k, &before);
    if (k.io.ok) { const ShelfKey is = shelf_key(b.p, b.n); memcpy(key, is.b, sizeof is.b); }
    mem_close(&own);
    return k.io.ok;
}
bool fig_clip_keep(Mem *m, Bytes *to, const void *of) {
    const FigClipOf *x = of; Clip one = *(const Clip *)x->clip; Keep k = {.io = {.m = m, .to = to, .ok = true}};
    held_by(&k, x->on);
    clip(&k, &one);
    return k.io.ok;
}
bool fig_clip_kept(Mem *m, const Bytes *b, const Figure *on, void *out) {
    Clip one = {0}; Keep k = {.io = {.m = m, .from = {b->p, b->n}, .ok = true}};
    held_by(&k, on);
    clip(&k, &one);
    bool ok = k.io.ok && !k.io.from.n;
    ok = ok && clip_sound(&one, on->joints.n, on->morphs.n);
    if (ok) *(Clip *)out = one;
    return ok;
}
static void swayed(Keep *k, FigSwayed *s) {
    joints(k, &s->joints);
    EACH(k, s->clips, c, { EACH(k, c, p, { NUMBERS(k, p); }); });
    chains(k, &s->chains);
    swung(k, &s->swung);
    EACH(k, s->hang, h, { hangs(k, &h); });
}
bool fig_swayed_keep(Mem *m, Bytes *to, const void *of) { FigSwayed one = *(const FigSwayed *)of; Keep k = {.io = {.m = m, .to = to, .ok = true}}; swayed(&k, &one); return k.io.ok; }
bool fig_swayed_kept(Mem *m, const Bytes *b, const Figure *on, FigSwayed *out) {
    FigSwayed s = {0}; Keep k = {.io = {.m = m, .from = {b->p, b->n}, .ok = true}};
    swayed(&k, &s);
    const size_t all = on->joints.n + s.joints.n;
    bool ok = k.io.ok && !k.io.from.n && (!s.joints.n || (s.clips.n == on->clips.n && s.hang.n == on->grooms.n));
    for (size_t i = 0; ok && i < s.joints.n; i++) ok = s.joints.p[i].parent == NO_BONE || s.joints.p[i].parent < on->joints.n + i;
    for (size_t c = 0; ok && c < s.clips.n && s.joints.n; c++) { ok = s.clips.p[c].n == on->clips.p[c].frames.n; for (size_t i = 0; ok && i < s.clips.p[c].n; i++) ok = s.clips.p[c].p[i].n == s.joints.n; }
    for (size_t g = 0; ok && g < s.hang.n; g++) {
        const Hangs *h = &s.hang.p[g];
        for (size_t i = 0; ok && i < h->n; i++) for (int c = 0; c < HANGS; c++) if (h->p[i].c[c].bone >= all && h->p[i].c[c].by != 0.f) ok = false;
    }
    if (ok) *out = s;
    return ok;
}

static void morphs(Keep *k, Morphs *l) { EACH(k, *l, x, { must(k, &x.name); NUMBERS(k, x.moves); }); }
static void mended(Keep *k, FigMended *d) {
    ONE(k, d->laid);
    morphs(k, &d->is.shapes);
    EACH(k, d->is.lods, l, { morphs(k, &l); });
    EACH(k, d->is.amounts, c, { EACH(k, c, t, { NUMBERS(k, t); }); });
    EACH(k, d->is.gone, g, { NUMBERS(k, g); });
}
void fig_mended_keep(Mem *m, Bytes *to, const FigMended *d) { Keep k = {.io = {.m = m, .to = to, .ok = true}}; FigMended one = *d; mended(&k, &one); }
bool fig_mended_kept(Mem *m, const uint8_t *p, size_t n, size_t points, FigMended *out) {
    Keep k = {.io = {.m = m, .from = {p, n}, .ok = true}}; FigMended one = {0};
    mended(&k, &one);
    bool ok = k.io.ok && !k.io.from.n;
    for (size_t i = 0; ok && i < one.is.shapes.n; i++) for (size_t j = 0; ok && j < one.is.shapes.p[i].moves.n; j++) ok = one.is.shapes.p[i].moves.p[j].v < points;
    for (size_t i = 0; ok && i < one.is.amounts.n; i++) for (size_t t = 0; ok && t < one.is.amounts.p[i].n; t++) ok = one.is.amounts.p[i].p[t].n == one.is.shapes.n;
    if (ok) *out = one;
    return ok;
}

// ---- one with fewer triangles
static void thinner(Keep *k, Figure *f) { mesh(k, &f->mesh); hangs(k, &f->skin); morphs(k, &f->morphs); }
bool fig_thin_keep(Mem *m, Bytes *to, const void *of) { Figure one = *(const Figure *)of; Keep k = {.io = {.m = m, .to = to, .ok = true}}; thinner(&k, &one); return k.io.ok; }
bool fig_thin_kept(Mem *m, const Bytes *b, const Figure *on, Figure *out) {
    Figure one = *on; Keep k = {.io = {.m = m, .from = {b->p, b->n}, .ok = true}};
    thinner(&k, &one);
    // The names of its shapes are those it had.
    bool ok = k.io.ok && !k.io.from.n && one.morphs.n == on->morphs.n && one.skin.n == one.mesh.at.n && layer_under(&one.mesh, "mat", on->mats.n);
    for (size_t i = 0; ok && i < one.skin.n; i++) for (int c = 0; c < HANGS; c++) ok = ok && (one.skin.p[i].c[c].bone < on->joints.n || one.skin.p[i].c[c].by == 0.f);
    for (size_t i = 0; ok && i < one.morphs.n; i++) for (size_t j = 0; ok && j < one.morphs.p[i].moves.n; j++) ok = one.morphs.p[i].moves.p[j].v < one.mesh.at.n;
    if (ok) *out = one;
    return ok;
}
bool fig_thin_known(const Figure *f, const V3s *poses, size_t many, size_t tris, float size_, uint8_t key[32]) {
    Mem own; Bytes b = {0}; Figure one = *f;
    mem_open(&own);
    Keep k = {.io = {.m = &own, .to = &b, .ok = true}};
    thinner(&k, &one);
    joints(&k, &one.joints);
    size(&k, &many); size(&k, &tris);
    for (size_t i = 0; i < many; i++) { V3s at = poses[i]; NUMBERS(&k, at); }
    uint32_t way = 2;                    // how it is thinned (fig/solid.c): one more when that changes what comes out, or what is kept of the old way is taken
    ONE(&k, way);
    ONE(&k, size_); ONE(&k, one.dress); ONE(&k, one.cut); ONE(&k, one.sewn);
    if (k.io.ok) { const ShelfKey is = shelf_key(b.p, b.n); memcpy(key, is.b, sizeof is.b); }
    mem_close(&own);
    return k.io.ok;
}

/// Word by word: what was something is something, and what was nothing is nothing. A list with nothing in it may have room there and none here.
static bool there(const void *was, const void *is, size_t n) {
    for (size_t i = 0; i + 8 <= n; i += 8) {
        uint64_t a[2] = {0}, b[2] = {0};
        const size_t two = i + 16 <= n ? 16 : 8;
        memcpy(a, (const char *)was + i, two);
        memcpy(b, (const char *)is + i, two);
        if (a[0] >> 32 && !b[0] && two == 16 && !a[1] && !b[1]) i += 16;
        else if (!a[0] != !b[0]) return false;
    }
    return true;
}
static bool figure_there(Figure a, const Figure *b) {
    a.sways = (Sways){0};
    bool ok = there(&a, b, sizeof a) && a.clips.n == b->clips.n && a.slides.n == b->slides.n && a.hung.n == b->hung.n && a.driven.n == b->driven.n && a.echo.n == b->echo.n && a.swung.n == b->swung.n && a.arches.n == b->arches.n;
    for (size_t i = 0; ok && i < a.clips.n; i++) { Clip x = a.clips.p[i]; ok = there(&x, &b->clips.p[i], sizeof x) && x.fps == b->clips.p[i].fps && (!x.stage || there(x.stage, b->clips.p[i].stage, sizeof *x.stage)); for (size_t k = 0; ok && k < x.props.n; k++) ok = there(&x.props.p[k], &b->clips.p[i].props.p[k], sizeof(struct Prop)); }
    for (size_t i = 0; ok && i < a.clips.n; i++) for (size_t k = 0; ok && k < a.clips.p[i].props.n; k++) ok = there(&a.clips.p[i].props.p[k], &b->clips.p[i].props.p[k], sizeof(struct Prop));
    for (size_t i = 0; ok && i < a.holds.n; i++) ok = there(a.holds.p[i], b->holds.p[i], sizeof(Hold)) && there(a.holds.p[i]->hand, b->holds.p[i]->hand, sizeof(Hand));
    for (size_t i = 0; ok && i < a.slides.n; i++) ok = there(&a.slides.p[i], &b->slides.p[i], sizeof *a.slides.p);
    for (size_t i = 0; ok && i < a.hung.n; i++) ok = there(&a.hung.p[i], &b->hung.p[i], sizeof *a.hung.p);
    for (size_t i = 0; ok && i < a.arches.n; i++) ok = there(&a.arches.p[i], &b->arches.p[i], sizeof *a.arches.p);
    return ok && !a.bare == !b->bare && (!a.bare || figure_there(*a.bare, b->bare)) && (!a.girth || there(a.girth, b->girth, sizeof *a.girth));
}
static bool maps_there(const FigMaps *a, const FigMaps *b) {
    bool ok = a->n == b->n;
    for (size_t i = 0; ok && i < a->n; i++) ok = there(&a->p[i], &b->p[i], sizeof *a->p);
    return ok;
}
bool fig_kept_all(const FigAll *was, const FigAll *is) {
    bool ok = was->many == is->many && !was->lent == !is->lent && was->worn.n == is->worn.n && figure_there(*was->is, is->is) && maps_there(&was->maps, &is->maps);
    for (size_t i = 0; ok && i < was->many; i++) ok = figure_there(was->lods[i], &is->lods[i]) && (!was->lent || maps_there(&was->lent[i], &is->lent[i]));
    return ok;
}
bool fig_body_kept_all(const Figure *was, const Figure *is) {
    Figure less = *is;
    less.sways = (Sways){0};
    bool ok = figure_there(*was, &less) && was->sways.n == is->sways.n;
    for (size_t i = 0; ok && i < was->sways.n; i++) ok = there(&was->sways.p[i], &is->sways.p[i], sizeof(struct Sway));
    return ok;
}

// ---- a cloth that fell
static bool lines_ok(const ClothFallen *f) {
    const ClothPattern *p = &f->pattern; const size_t n = p->at.n; bool ok = p->flat.n == p->tris.n && (!p->sides.n || p->sides.n == p->tris.n);
    for (size_t t = 0; ok && t < p->tris.n; t++) for (int k = 0; k < 3; k++) ok = ok && p->tris.p[t].v[k] < n;
    for (size_t i = 0; ok && i < p->held.n; i++) ok = p->held.p[i] < n;
    for (size_t i = 0; ok && i < p->arms.n; i++) ok = p->arms.p[i] < n;
    for (size_t l = 0; ok && l < p->lines.n; l++) { ok = p->lines.p[l].v.n > 0; for (size_t i = 0; ok && i < p->lines.p[l].v.n; i++) ok = p->lines.p[l].v.p[i] < n; }
    if (ok && p->ride) {
        const ClothRide *r = p->ride; const size_t many = r->at.n;
        ok = r->on.n == n && (many || !n);
        for (size_t t = 0; ok && t < r->tris.n; t++) for (int k = 0; k < 3; k++) ok = ok && r->tris.p[t].v[k] < many;
        for (size_t i = 0; ok && i < r->held.n; i++) ok = r->held.p[i] < many;
        for (size_t i = 0; ok && i < r->grids.n; i++) { const RideGrid *g = &r->grids.p[i]; ok = g->n[0] && ((uint64_t)g->n[0] + 1) * ((uint64_t)g->n[1] + 1) < 1u << 31 && (uint64_t)g->from + ((uint64_t)g->n[0] + !g->closed) * ((uint64_t)g->n[1] + 1) <= many; }
        for (size_t i = 0; ok && i < r->on.n; i++) ok = r->on.p[i].grid < r->grids.n && isfinite(r->on.p[i].at[0]) && isfinite(r->on.p[i].at[1]);
    }
    return ok;
}
static void fall(Keep *k, ClothFallen *f) {
    ClothPattern *p = &f->pattern; ClothSaid *s = &f->said;
    NUMBERS(k, p->at); NUMBERS(k, p->tris); NUMBERS(k, p->flat); NUMBERS(k, p->sides); NUMBERS(k, p->held); NUMBERS(k, p->arms); NUMBERS(k, p->faces);
    flag(k, &p->sided); flag(k, &p->aired); flag(k, &p->woven);
    ONE(k, p->air);
    EACH(k, p->lines, l, { must(k, &l.name); NUMBERS(k, l.v); flag(k, &l.closed); });
    bool slack = p->slack != NULL, ride = p->ride != NULL;
    flag(k, &slack); flag(k, &ride);
    if (slack && k->io.ok) {
        ClothSlack *o = ROOM(k, ClothSlack);
        if (k->io.to) *o = *p->slack;
        EACH(k, o->limbs, x, { ONE(k, x.at); flag(k, &x.leg); });
        ONE(k, o->ends); flag(k, &o->has_trunk); ONE(k, o->trunk); ONE(k, o->folds); ONE(k, o->seed);
        p->slack = o;
    }
    if (ride && k->io.ok) {
        ClothRide *o = ROOM(k, ClothRide);
        if (k->io.to) *o = *p->ride;
        NUMBERS(k, o->at); NUMBERS(k, o->tris); NUMBERS(k, o->held);
        flag(k, &o->arm); flag(k, &o->round);
        EACH(k, o->grids, x, { ONE(k, x.from); ONE(k, x.n); flag(k, &x.closed); });
        NUMBERS(k, o->on);
        p->ride = o;
    }
    size(k, &s->points); size(k, &s->crossings);
    ONE(k, s->seconds); ONE(k, s->speed_mm); ONE(k, s->stretch); ONE(k, s->inside_mm);
    flag(k, &s->settled);
    EACH(k, s->findings, x, { must(k, &x.message); must(k, &x.fix); flag(k, &x.bad); });
}
bool fig_fall_keep(Mem *m, Bytes *to, const ClothFallen *f) { Keep k = {.io = {.m = m, .to = to, .ok = true}}; ClothFallen one = *f; fall(&k, &one); return k.io.ok; }
bool fig_fall_kept(Mem *m, const uint8_t *p, size_t n, ClothFallen *out) {
    Keep k = {.io = {.m = m, .from = {p, n}, .ok = true}}; ClothFallen one = {0};
    fall(&k, &one);
    if (!k.io.ok || k.io.from.n || !lines_ok(&one)) return false;
    *out = one;
    return true;
}

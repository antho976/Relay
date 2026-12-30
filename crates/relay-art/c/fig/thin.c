// A figure with fewer triangles, or without some, turned, made larger, or lifted into its shoes. src/rig/make.rs (`with_faces` to `unlike`),
// calls.rs (`turned`) and fitted/mod.rs (`raised`).
#include "fig/body.h"
#include "act/act.h"
#include "shoe/shoe.h"
#include "dress/moves.h"
#include "dress/dress.h"
#include "dress/swing.h"
#include "fig/ask.h"
#include "fig/copy.h"
#include "fig/kept.h"
#include "fig/solid.h"
#include <stdlib.h>

Mesh fig_lent(Mem *m, const Mesh *of) { Mesh o = *of; o.layers = (Layers){0}; for (size_t i = 0; i < of->layers.n; i++) PUSH(m, o.layers, of->layers.p[i]); return o; }
static void without(Mesh *mesh, const char *name) { size_t k = 0; for (size_t i = 0; i < mesh->layers.n; i++) if (strcmp(mesh->layers.p[i].name, name)) mesh->layers.p[k++] = mesh->layers.p[i]; mesh->layers.n = k; }
/// Which point each corner was, as a layer that is carried through.
static Mesh marked(Mem *m, const Mesh *of) {
    Mesh o = fig_lent(m, of); Data d = {.kind = OF_U32}; d.u32 = of->corners;
    if (!mesh_set(m, &o, "was", BY_CORNER, &d)) give_up("a layer of another length");
    return o;
}
static Ids were(const Mesh *of) { const Layer *l = mesh_layer(of, "was"); return l && l->by == BY_CORNER && l->data.kind == OF_U32 ? l->data.u32 : (Ids){0}; }

Figure fig_with(Mem *m, const Figure *f, Flags keep) {
    Figure o = *f; Mesh all = marked(m, &f->mesh), mesh = mesh_keep(m, &all, keep); Ids was = were(&mesh), to = {0};
    SIZED(m, to, f->mesh.at.n);
    FILL(to, UINT32_MAX);
    o.skin = (Hangs){0};
    SIZED(m, o.skin, mesh.at.n);
    FILL(o.skin, rig_hang((Shares){0}));
    for (size_t c = 0; c < was.n && c < mesh.corners.n; c++) { AT(to, was.p[c]) = mesh.corners.p[c]; AT(o.skin, mesh.corners.p[c]) = AT(f->skin, was.p[c]); }
    without(&mesh, "was");
    o.mesh = mesh;
    o.morphs = (Morphs){0};
    for (size_t i = 0; i < f->morphs.n; i++) {
        Morph x = {f->morphs.p[i].name, {0}}; const MoveList *l = &f->morphs.p[i].moves;
        for (size_t k = 0; k < l->n; k++) if (AT(to, l->p[k].v) != UINT32_MAX) PUSH(m, x.moves, ((Move){to.p[l->p[k].v], l->p[k].by}));
        PUSH(m, o.morphs, x);
    }
    o.loose = 0;
    return o;
}
/// The line round one that is drawn is a shell turned inside out: it stands on nothing and nobody sees into it.
Figure fig_unlined(Mem *m, const Figure *f) {
    const Layer *mat = mesh_layer(&f->mesh, "mat"); size_t ink = 0; Flags keep = {0}; bool any = false;
    while (ink < f->mats.n && strcmp(f->mats.p[ink], "M_Ink")) ink++;
    if (ink == f->mats.n || !mat || mat->data.kind != OF_U32) return *f;
    for (size_t i = 0; i < mat->data.u32.n; i++) { const bool is = mat->data.u32.p[i] != ink; PUSH(m, keep, is); any |= is; }
    return any ? fig_with(m, f, keep) : *f;
}

// ---- moments of clips that are the least alike
typedef struct { const Clip *c; size_t i; } Moment;
LIST(Moment, Moments);
typedef struct { const Figure *f; const Moments *all; FloatsList *is; size_t step; } Aparts;
/// By how far points of it are from others of it: where all of it goes to is no difference.
static Floats apart(Mem *m, V3s p, size_t step) { Floats o = {0}; for (size_t v = 0; v < p.n; v += step) PUSH(m, o, len(sub(p.p[v], AT(p, (v + p.n / 3) % p.n)))); return o; }
static V3s at_moment(Mem *m, const Figure *f, const Moment *x, unsigned threads) { return rig_posed(m, f, AT(x->c->frames, x->i), x->i < x->c->morphs.n ? x->c->morphs.p[x->i] : (Floats){0}, threads); }
static void apart_some(void *of, size_t from, size_t to) {
    Aparts *w = of;
    for (size_t k = from; k < to; k++) {
        Mem own; mem_open(&own);
        Floats x = apart(&own, at_moment(&own, w->f, &AT(*w->all, k), 1), w->step);
        copy(AT(*w->is, k).p, x.p, x.n * sizeof *x.p);
        mem_close(&own);
    }
}
LIST(V3s, V3sList);
static V3sList unlike(Mem *m, const Figure *f, Clips clips, unsigned threads) {
    size_t n = f->mesh.at.n; Moments all = {0}; V3sList out = {0};
    for (size_t i = 0; i < clips.n; i++) {
        const Clip *c = &clips.p[i]; bool fits = true; size_t by = (c->frames.n + 7) / 8;
        for (size_t k = 0; k < c->frames.n; k++) fits &= c->frames.p[k].n == f->joints.n;
        for (size_t k = 0; fits && k < c->frames.n; k += by ? by : 1) PUSH(m, all, ((Moment){c, k}));
    }
    if (n < 2 || !all.n) return out;
    Aparts w = {f, &all, NULL, n / 800 ? n / 800 : 1}; FloatsList is = {0}; Floats far = {0};
    Floats last = apart(m, f->mesh.at, w.step);
    SIZED(m, is, all.n);
    for (size_t i = 0; i < is.n; i++) { is.p[i] = (Floats){0}; SIZED(m, is.p[i], last.n); }
    w.is = &is;
    share(all.n, 1, threads, apart_some, &w);
    SIZED(m, far, all.n);
    FILL(far, 3.40282347e+38f);
    for (int k = 0; k < FIG_MOST_POSES; k++) {
        size_t next = 0;
        for (size_t i = 0; i < all.n; i++) { float s = -0.f; for (size_t j = 0; j < last.n; j++) { float d = is.p[i].p[j] - last.p[j]; s += d * d; } far.p[i] = leastf(far.p[i], s); }
        for (size_t i = 1; i < all.n; i++) if (rank(far.p[i]) > rank(far.p[next])) next = i;
        if (!(far.p[next] > 1e-6f)) break;
        last = is.p[next];
        PUSH(m, out, at_moment(m, f, &all.p[next], threads));
    }
    return out;
}
typedef struct { V3 at; uint32_t v; } Spot;
LIST(Spot, Spots);
static int by_spot(const void *a, const void *b) { const Spot *x = a, *y = b; int c = memcmp(&x->at, &y->at, sizeof x->at); return c ? c : (x->v > y->v) - (x->v < y->v); }
static bool hung_alike(const Hang *a, const Hang *b) { for (int k = 0; k < HANGS; k++) if (a->c[k].by != b->c[k].by || (a->c[k].by > 0.f && a->c[k].bone != b->c[k].bone)) return false; return true; }
/// What thins a mesh takes points in one place for one point, and may give one's faces to the other: two parts that touch and are held by different bones,
/// a lid on its box, would turn together from then on. The second is put a last bit aside for that; where all of them stand is taken from the figure after.
static V3s aside(Mem *m, const Figure *f) {
    Mem own; Spots all = {0}; V3s at = f->mesh.at;
    mem_open(&own);
    for (size_t v = 0; v < at.n; v++) PUSH(&own, all, ((Spot){add(at.p[v], (V3){{0.f, 0.f, 0.f}}), (uint32_t)v}));
    if (all.n) qsort(all.p, all.n, sizeof *all.p, by_spot);
    bool mine = false;
    for (size_t i = 1, first = 0; i < all.n; i++) {
        if (memcmp(&all.p[i].at, &all.p[first].at, sizeof all.p[i].at)) { first = i; continue; }
        if (hung_alike(&AT(f->skin, all.p[i].v), &AT(f->skin, all.p[first].v))) continue;
        if (!mine) { at = COPY_OF(m, f->mesh.at); mine = true; }
        for (size_t k = first; k < i; k++) { float *x = &AT(at, all.p[i].v).c[k % 3]; *x = nextafterf(*x, 3.40282347e+38f); }
    }
    mem_close(&own);
    return at;
}
static int by_point(const void *a, const void *b) { uint32_t x = ((const Move *)a)->v, y = ((const Move *)b)->v; return (x > y) - (x < y); }
static bool thinner(Mem *m, const Figure *f, V3sList poses, size_t tris, unsigned threads, Figure *out, const char **why) {
    Mesh mesh = marked(m, &f->mesh), low, lower_; Ids to = {0}, from = {0}, was, corners = {0}; V3s at = {0};
    mesh.at = aside(m, f);
    // Its seams kept as long as that will do: a triangle across two pieces of its paint shows a strip of all that lies between them there.
    if (!fig_posed(m, &mesh, tris, poses.p, poses.n, &low, why)) return false;
    if (faces_of(&low) > tris) { if (!fig_thinned(m, &low, tris, &lower_, why)) return false; low = lower_; }
    was = were(&low);
    if (was.n != low.corners.n) { *why = "lost its points"; return false; }
    *out = *f;
    out->skin = (Hangs){0};
    SIZED(m, to, f->mesh.at.n);
    FILL(to, UINT32_MAX);
    for (size_t c = 0; c < was.n; c++) {
        uint32_t *t = &AT(to, was.p[c]);
        if (*t == UINT32_MAX) { *t = (uint32_t)at.n; PUSH(m, from, was.p[c]); PUSH(m, at, AT(f->mesh.at, was.p[c])); PUSH(m, out->skin, AT(f->skin, was.p[c])); }
        PUSH(m, corners, *t);
    }
    low.corners = corners;
    low.at = at;
    without(&low, "was");
    out->mesh = low;
    uint32_t shod[2] = {f->dress + f->cut, f->sewn};
    lining_under(m, &out->mesh, &f->mesh, from, shod, poses.p, poses.n, dress_size(m, f), threads);
    out->morphs = (Morphs){0};
    for (size_t i = 0; i < f->morphs.n; i++) {
        Morph x = {f->morphs.p[i].name, {0}}; const MoveList *l = &f->morphs.p[i].moves;
        for (size_t k = 0; k < l->n; k++) if (AT(to, l->p[k].v) != UINT32_MAX) PUSH(m, x.moves, ((Move){to.p[l->p[k].v], l->p[k].by}));
        if (x.moves.n) qsort(x.moves.p, x.moves.n, sizeof *x.moves.p, by_point);
        PUSH(m, out->morphs, x);
    }
    return true;
}
bool fig_fewer(Mem *m, const Figure *f, Clips clips, size_t tris, unsigned threads, Figure *out, const char **why) { return thinner(m, f, unlike(m, f, clips, threads), tris, threads, out, why); }
bool fig_fewer_once(Mem *m, const FigNeeds *n, const Figure *f, Clips clips, size_t tris, Figure *out, const char **why) {
    const FigShelf *l = n->ask ? n->ask->shelf : NULL; uint8_t key[32]; Mem own; Bytes there;
    const V3sList poses = unlike(m, f, clips, n->threads);
    if (!l || !fig_thin_known(f, poses.p, poses.n, tris, dress_size(m, f), key)) return thinner(m, f, poses, tris, n->threads, out, why);
    mem_open(&own);
    const bool had = l->had_known(n->ask->of, &own, "thinner", key, &there) && fig_thin_kept(m, &there, f, out);
    mem_close(&own);
    if (had) return true;
    const double begun = l->now();
    if (!thinner(m, f, poses, tris, n->threads, out, why)) return false;
    l->keep_known(n->ask->of, "thinner", key, begun, fig_thin_keep, out);
    return true;
}

// ---- in its shoes
static const struct Arch *arch_at(const Arches *l, V3 p) { for (size_t i = 0; i < l->n; i++) if (shoe_arch_own(&l->p[i], p)) return &l->p[i]; return NULL; }
/// Bends a mesh as the feet in it are: `held` is how surely each point goes with its foot.
static void bend(Mem *m, Mesh *mesh, const Arches *arches, Floats held) {
    Floats much = {0}; bool any = false; V3s at = {0};
    for (size_t v = 0; v < mesh->at.n; v++) {
        const struct Arch *a = arch_at(arches, mesh->at.p[v]); float h = v < held.n ? held.p[v] : 0.f, x = a ? h + (1.f - h) * shoe_arch_near(a, mesh->at.p[v]) : 0.f;
        any |= !(x <= 0.f);
        PUSH(m, much, x);
    }
    if (!any) return;
    for (int line = 0; line < 2; line++) {
        const char *name = line ? "tangent" : "normal"; const Layer *l = mesh_layer(mesh, name); Data d = {.kind = OF_V3};
        if (!l || l->data.kind != OF_V3 || l->data.v3.n != mesh->corners.n) continue;
        d.v3 = (V3s){0};
        for (size_t c = 0; c < mesh->corners.n; c++) {
            V3 n = l->data.v3.p[c], p = AT(mesh->at, mesh->corners.p[c]); float x = AT(much, mesh->corners.p[c]); const struct Arch *a = x > 0.f ? arch_at(arches, p) : NULL;
            PUSH(m, d.v3, !a ? n : line ? shoe_arch_along(a, p, n, x) : shoe_arch_turned(a, p, n, x));
        }
        if (!mesh_set(m, mesh, name, BY_CORNER, &d)) give_up("a layer of another length");
    }
    for (size_t v = 0; v < mesh->at.n; v++) { V3 p = mesh->at.p[v]; const struct Arch *a = much.p[v] > 0.f ? arch_at(arches, p) : NULL; PUSH(m, at, a ? add(p, shoe_arch_moves(a, p, much.p[v])) : p); }
    mesh->at = at;
}
/// How surely each point goes with a foot.
static Floats footed(Mem *m, Hangs skin, Flags of) {
    Floats own = {0};
    for (size_t v = 0; v < skin.n; v++) { float s = -0.f; for (int k = 0; k < HANGS; k++) { Share x = skin.p[v].c[k]; if (x.bone < of.n && of.p[x.bone]) s += x.by; } PUSH(m, own, leastf(s, 1.f)); }
    return own;
}
/// Its feet and what is on them bent into its high heels; how each joint's place under its parent moves for it.
static V3s stood(Mem *m, Figure *f) {
    V3s shift = {0}, moves = {0}; Flags of = {0}; Arches arches = f->arches;
    SIZED(m, shift, f->joints.n);
    FILL(shift, v3(0.f, 0.f, 0.f));
    if (!arches.n) return shift;
    f->arches = (Arches){0};
    Pose g = rig_stands(m, f); Words plain = moved_plains(m, f);
    for (size_t j = 0; j < f->joints.n; j++) {
        bool on = false;
        for (size_t k = 0; k < f->joints.n && !on; k++) on = !strncmp(AT(plain, k), "foot_", 5) && rig_under(f, j, k);
        const struct Arch *a = on ? arch_at(&arches, AT(g, j).t) : NULL;
        PUSH(m, of, on);
        PUSH(m, moves, a ? shoe_arch_moves(a, g.p[j].t, 1.f) : v3(0.f, 0.f, 0.f));
    }
    for (size_t k = 0; k < f->joints.n; k++) {
        size_t p = f->joints.p[k].parent;
        if (of.p[k] && p != NO_BONE) shift.p[k] = mul(quat_turn(quat_inv(AT(g, p).r), sub(moves.p[k], AT(moves, p))), 1.f / mostf(g.p[p].s.c[2], 1e-6f));
    }
    bend(m, &f->mesh, &arches, footed(m, f->skin, of));
    f->sways = COPY_OF(m, f->sways);
    for (size_t i = 0; i < f->sways.n; i++) {
        struct Sway *s = &f->sways.p[i];
        s->wall.mesh = fig_lent(m, &s->wall.mesh);
        bend(m, &s->wall.mesh, &arches, footed(m, s->wall.skin, of));
        if (s->rope) continue;
        s->s.sheet.mesh = fig_lent(m, &s->s.sheet.mesh);
        s->s.whole = fig_lent(m, &s->s.whole);
        bend(m, &s->s.sheet.mesh, &arches, (Floats){0});
        bend(m, &s->s.whole, &arches, (Floats){0});
    }
    return shift;
}
static void higher(Mem *m, Mesh *mesh, const Trs *up) { V3s at = {0}; SIZED(m, at, mesh->at.n); for (size_t v = 0; v < at.n; v++) at.p[v] = trs_point(up, mesh->at.p[v]); mesh->at = at; }
/// It and all that is on it stand higher by what its soles are thick: the floor stays at 0, and so does the bone that stands on it. The clips it
/// came with go along.
void fig_raised(Mem *m, Figure *f) {
    float by = f->lift;
    if (by == 0.f) return;
    Trs up = trs_at(v3(0.f, 0.f, by)), down = trs_at(v3(0.f, 0.f, -by)); Joints joints = {0}; Clips clips = {0}; Holds holds = {0}; Flags floor_ = {0};
    f->mesh = fig_lent(m, &f->mesh);
    V3s bent = stood(m, f), shift = {0}; Pose g = rig_stands(m, f);
    // What stands on the floor and what is there for a game's own feet to be put by.
    for (size_t k = 0; k < f->joints.n; k++) { const Joint *j = &f->joints.p[k]; PUSH(m, floor_, fabsf(AT(g, k).t.c[2]) < 0.004f && (j->parent == NO_BONE || !strncmp(j->name, "ik_", 3))); }
    for (size_t k = 0; k < f->joints.n; k++) {
        size_t p = f->joints.p[k].parent; V3 a = v3(0.f, 0.f, 0.f);
        if (floor_.p[k]) {} else if (p == NO_BONE) a = v3(0.f, 0.f, by); else if (floor_.p[p]) a = mul(quat_turn(quat_inv(g.p[p].r), v3(0.f, 0.f, by)), 1.f / mostf(g.p[p].s.c[2], 1e-6f));
        PUSH(m, shift, add(a, bent.p[k]));
    }
    for (size_t k = 0; k < f->joints.n; k++) { Joint j = f->joints.p[k]; j.rest.t = add(j.rest.t, shift.p[k]); PUSH(m, joints, j); }
    f->joints = joints;
    for (size_t i = 0; i < f->clips.n; i++) {
        Clip c = f->clips.p[i]; c.frames = (Poses){0};
        for (size_t k = 0; k < f->clips.p[i].frames.n; k++) { Pose was = f->clips.p[i].frames.p[k], p = {0}; for (size_t j = 0; j < was.n; j++) { Trs t = was.p[j]; if (j < shift.n) t.t = add(t.t, shift.p[j]); PUSH(m, p, t); } PUSH(m, c.frames, p); }
        PUSH(m, clips, c);
    }
    f->clips = clips;
    higher(m, &f->mesh, &up);
    f->hid = COPY_OF(m, f->hid);
    for (size_t i = 0; i < f->hid.n; i++) f->hid.p[i].at = trs_point(&up, f->hid.p[i].at);
    if (f->bare) { size_t cap = 0; Figure *b = mem_grow(m, NULL, &cap, 1, sizeof *b); *b = *f->bare; higher(m, &b->mesh, &up); f->bare = b; }
    // What swings, and what it is not to go into: of its own, its sparser versions share it.
    Flags all = {0};
    SIZED(m, all, f->joints.n);
    FILL(all, 1);
    f->sways = COPY_OF(m, f->sways);
    for (size_t i = 0; i < f->sways.n; i++) { swing_goes(m, &f->sways.p[i], &up, all); higher(m, &f->sways.p[i].wall.mesh, &up); }
    for (size_t i = 0; i < f->holds.n; i++) {
        size_t cap = 0; Hold *h = mem_grow(m, NULL, &cap, 1, sizeof *h); *h = *f->holds.p[i];
        size_t more = 0; Hand *hand = mem_grow(m, NULL, &more, 1, sizeof *hand); *hand = *h->hand;
        hand->rest = trs_then(&up, &hand->rest);
        h->hand = hand;
        if (h->has_on) { h->grip.shape = grip_shape_moved(&h->grip.shape, &up); h->grip.held = trs_then(&h->grip.held, &down); }
        PUSH(m, holds, h);
    }
    f->holds = holds;
}

// The body of a figure: src/rig/make.rs `body`, from top to bottom. What cloth does on it is in garb.c.
#include "fig/body.h"
#include "fig/blank.h"
#include "fig/kept.h"
#include "fig/boned.h"
#include "retarget/retarget.h"
#include "call/bones.h"
#include "call/figure.h"
#include "call/worn.h"
#include "human/grow.h"
#include "rig/mount.h"
#include "dress/wear.h"
#include <strings.h>
#include "fig/say.h"
#include "fig/wear.h"
#include "fig/lay.h"
#include "fig/plated.h"
#include "fig/spare.h"
#include "fig/garb.h"
#include "fig/copy.h"
#include "serpent/serpent.h"
#include "fish/fish.h"
#include "open/steps.h"
#include "mimic/mimic.h"

static const float MOST = 3.40282347e+38f;
/// What holds a part. BY_FIT: each point by what it was made with, a shoe or a glove; BY_PLATE: each lame by bones of its own; `which` of them it is;
/// BY_LINE: a snake's, or whatever lies along a row of bones (c/serpent), `which` of the parts.
/// BY_SAID: whoever made it said so at each point (fish/fish.h, fish_HANGS). BY_BESIDE: as the nearest skin that is held so. BY_FOUND: by the bones that were found in it (fig/boned.h).
typedef enum { BY_GROWN, BY_WHOLE, BY_BONE, BY_SKIN, BY_NEAREST, BY_SEAT, BY_FIT, BY_PLATE, BY_LINE, BY_SAID, BY_HEAD, BY_FOUND, BY_BESIDE } HeldBy;
typedef struct { HeldBy by; size_t bone; V3 seat; size_t which; float low; char side; } Holder;
LIST(Holder, Holders);
typedef struct { Mem *m; Words names; } Slots;

/// This bone, or the one of that name on the side asked for if it is of the other.
static size_t of_side(const Figure *f, size_t bone, char side) {
    const char *is = AT(f->joints, bone).name; const size_t n = strlen(is); const char own = fig_side(is);
    if (!own || own == side) return bone;
    for (size_t j = 0; j < f->joints.n; j++) { const char *x = f->joints.p[j].name; if (strlen(x) == n && !memcmp(x, is, n - 1) && x[n - 1] == side) return j; }
    return bone;
}
static uint32_t slot(Slots *s, const char *mat) {
    for (size_t i = 0; i < s->names.n; i++) if (!strcmp(s->names.p[i], mat)) return (uint32_t)i;
    PUSH(s->m, s->names, rig_words(s->m, "%s", mat));                    // who asks may have it in memory that goes sooner
    return (uint32_t)s->names.n - 1;
}
static uint32_t slot_asked(void *of, const char *mat) { return slot(of, mat); }
static uint32_t slot_of(Slots *s, Text mat) { return slot(s, fig_word(s->m, mat)); }
static bool told(RSpan *at, RSpan is, const char **why, const char *what) { *at = is; *why = what; return false; }

size_t fig_bone(Mem *m, const Figure *f, NearAsk near, const char *name, const char **why) {
    size_t j = rig_joint(f, name); Words all = {0};
    if (j != NO_BONE) return j;
    for (size_t k = 0; k < f->joints.n; k++) PUSH(m, all, f->joints.p[k].name);
    const char *is = near.near ? near.near(near.of, name, all.p, all.n) : NULL;
    *why = is ? rig_words(m, "no bone named %s; did you mean %s?", name, is) : rig_words(m, "no bone named %s; there are %s", name, rig_bones_said(m, f));
    return NO_BONE;
}
static bool on_surface(const RSpotMay s) { return s && s->is == SPOT_ON && s->on.n && memchr(s->on.p, '@', s->on.n); }
static Text before_plus(Text s) { const char *p = s.n ? memchr(s.p, '+', s.n) : NULL; if (p) s.n = (size_t)(p - s.p); return s; }

/// One value for every face.
void fig_all(Mem *m, Mesh *mesh, const char *name, uint32_t v) { Data d = {.kind = OF_U32}; d.u32 = (Ids){0}; SIZED(m, d.u32, faces_of(mesh)); FILL(d.u32, v); if (!mesh_set(m, mesh, name, BY_FACE, &d)) give_up("a layer of another length"); }
static void none_worn(Mem *m, Mesh *mesh, const char *name) { Data d = {.kind = OF_F32}; d.f32 = (Floats){0}; SIZED(m, d.f32, faces_of(mesh)); FILL(d.f32, 0.f); if (!mesh_set(m, mesh, name, BY_FACE, &d)) give_up("a layer of another length"); }
static Ids layer_of(const Mesh *mesh, const char *name) { const Layer *l = mesh_layer(mesh, name); return l && l->data.kind == OF_U32 ? l->data.u32 : (Ids){0}; }

// ---- bones
/// Bones no skin should hang on: sockets, helpers for the game's own IK, and a root with others under it.
static Flags bare(Mem *m, const Figure *f, const RBoneRecipes *said) {
    Flags o = {0};
    for (size_t j = 0; j < f->joints.n; j++) {
        const Joint *x = &f->joints.p[j]; bool is = !strncmp(x->name, "ik_", 3);
        for (size_t k = 0; k < said->n; k++) is |= said->p[k].socket && recipe_is(said->p[k].name, x->name);
        if (x->parent == NO_BONE && f->joints.n > 1) is |= !strcasecmp(x->name, "root") || !strcasecmp(x->name, "armature");
        PUSH(m, o, is);
    }
    return o;
}
static GrowBones lines(Mem *m, const Figure *f, Flags not) {
    Pose g = rig_stands(m, f); GrowBones o = {0};
    for (size_t j = 0; j < f->joints.n; j++) {
        if (AT(not, j)) continue;
        GrowBone b = {.bone = (uint16_t)j}; size_t up = f->joints.p[j].parent;
        for (size_t k = 0; k < f->joints.n; k++) if (f->joints.p[k].parent == j && !AT(not, k)) PUSH(m, b.lines, ((GrowLine){g.p[j].t, g.p[k].t}));
        if (!b.lines.n) { V3 d = up == NO_BONE ? v3(0.f, 0.f, 0.f) : mul(sub(g.p[j].t, g.p[up].t), 0.7f); PUSH(m, b.lines, ((GrowLine){g.p[j].t, add(g.p[j].t, d)})); }
        PUSH(m, o, b);
    }
    return o;
}
/// A file does not say of a clip that it goes round: one that ends as it began, and in the midst of moving, does.
static void rounds(Clip *c) {
    const size_t n = c->frames.n; float fast = 0.f;
    if (c->looped || n < 8) return;
    const Pose *a = &c->frames.p[0], *b = &c->frames.p[1], *y = &c->frames.p[n - 2], *z = &c->frames.p[n - 1];
    for (size_t j = 0; j < a->n && j < b->n && j < y->n && j < z->n; j++) {
        if (quat_degrees(quat_mul(quat_inv(a->p[j].r), z->p[j].r)) > 1.f) return;
        fast = mostf(fast, leastf(quat_degrees(quat_mul(quat_inv(y->p[j].r), z->p[j].r)), quat_degrees(quat_mul(quat_inv(a->p[j].r), b->p[j].r))));
    }
    c->looped = fast > 2.f;
}
static bool based(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, RSpan *at, const char **why) {
    const RFigureBase *b = r->base; const Figure *is = n->file ? n->file(n->of, b->path) : NULL; Ids drop = {0};
    if (!is) return told(at, b->span, why, rig_words(m, "%s was not read", fig_word(m, b->path)));
    *f = *is;
    f->mesh = fig_lent(m, &is->mesh);
    // A person's bones get our names; where nothing was said it is turned and sized as one too.
    Pair2s map = {0}; RetargetWay way = {(float)b->turn, (float)b->scale, 0.f}; const char *seen = NULL;
    for (size_t i = 0; i < b->map.n; i++) PUSH(m, map, ((Pair2){fig_word(m, b->map.p[i].a), fig_word(m, b->map.p[i].b)}));
    if (way.turn != 0.f || way.scale != 1.f) *f = judge_turned(m, is, way.turn, way.scale);
    const bool said = b->turn != 0. || b->scale != 1.;
    if (said && b->fit && !retarget_fit(m, f, n->threads, NULL, why)) { *at = b->span; return false; }
    // As often as it finds it turned: to a side, then to the back.
    for (int again = 0; !b->as_is && !said && again < (b->fit ? 4 : 1); again++) {
        way = retarget_way(m, f, map);
        if (b->fit && !retarget_fit(m, f, n->threads, &way, why)) { *at = b->span; return false; }
        if (way.turn != 0.f) seen = rig_words(m, "it looked %s and is turned to look to -Y as all do here: base(turn=) says another way", again ? "another way" : fabsf(way.turn) > 135.f ? "to the back" : "to a side");
        if (way.scale != 1.f) seen = rig_words(m, "%s%sit was %.4g m tall, taken for %s: %.2f m; base(scale=) says another size", seen ? seen : "", seen ? "; " : "", (double)way.tall, way.scale > 1.f ? "a hundredth" : way.scale > 0.02f ? "inches" : "centimetres", (double)(way.tall * way.scale));
        if (way.turn == 0.f && way.scale == 1.f) break;
        *f = judge_turned(m, f, way.turn, way.scale);
    }
    if (!b->clips) f->clips = (Clips){0};
    f->clips = COPY_OF(m, f->clips);
    for (size_t i = 0; i < f->clips.n; i++) rounds(&f->clips.p[i]);
    if (!b->as_is && !retarget_in(m, f, map, true, n->threads, why)) { *at = b->span; return false; }
    for (size_t i = 0; i < b->drop.n; i++) {
        size_t s = 0; const char *all = "";
        while (s < f->mats.n && !recipe_is(b->drop.p[i], f->mats.p[s])) s++;
        for (size_t k = 0; s == f->mats.n && k < f->mats.n; k++) all = rig_words(m, "%s%s%s", all, k ? ", " : "", f->mats.p[k]);
        if (s == f->mats.n) return told(at, b->span, why, rig_words(m, "%s has no material %s; it has %s", fig_word(m, b->path), fig_word(m, b->drop.p[i]), all));
        PUSH(m, drop, (uint32_t)s);
    }
    if (drop.n) {
        Ids mat = layer_of(&f->mesh, "mat"); Flags keep = {0};
        for (size_t t = 0; t < faces_of(&f->mesh); t++) { bool gone = false; for (size_t k = 0; k < drop.n; k++) gone |= drop.p[k] == AT(mat, t); PUSH(m, keep, !gone); }
        *f = fig_with(m, f, keep);
    }
    f->name = fig_word(m, r->name);
    // What grows of these lists here is no more the file's.
    Joints joints = {0}; Words mats = {0}, notes = {0}; Hangs skin = {0}; Morphs morphs = {0}; Jsons look = {0};
    for (size_t i = 0; i < f->joints.n; i++) PUSH(m, joints, f->joints.p[i]);
    for (size_t i = 0; i < f->mats.n; i++) PUSH(m, mats, f->mats.p[i]);
    for (size_t i = 0; i < f->notes.n; i++) PUSH(m, notes, f->notes.p[i]);
    if (seen) PUSH(m, notes, seen);
    for (size_t i = 0; i < f->skin.n; i++) PUSH(m, skin, f->skin.p[i]);
    for (size_t i = 0; i < f->morphs.n; i++) PUSH(m, morphs, f->morphs.p[i]);
    for (size_t i = 0; i < f->look.materials.n; i++) PUSH(m, look, f->look.materials.p[i]);
    f->joints = joints; f->mats = mats; f->notes = notes; f->skin = skin; f->morphs = morphs; f->look.materials = look;
    return true;
}
/// The clips a file brought know nothing of a bone put in since: there it stands as it does at rest.
static void caught_up(Mem *m, Figure *f) {
    f->clips = COPY_OF(m, f->clips);
    for (size_t c = 0; c < f->clips.n; c++) {
        Clip *clip = &f->clips.p[c]; Poses frames = {0}; bool all = true;
        for (size_t i = 0; i < clip->frames.n; i++) all &= clip->frames.p[i].n >= f->joints.n;
        if (all) continue;
        for (size_t i = 0; i < clip->frames.n; i++) { Pose p = COPY_OF(m, clip->frames.p[i]); while (p.n < f->joints.n) PUSH(m, p, f->joints.p[p.n].rest); PUSH(m, frames, p); }
        clip->frames = frames;
    }
}
static bool boned(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, RSpan *at, const char **why) {
    for (size_t i = 0; i < r->bones.n; i++) {
        const RBoneRecipe *b = &r->bones.p[i]; const char *name = fig_word(m, b->name); size_t parent = NO_BONE; V3 here;
        if (rig_joint(f, name) != NO_BONE) return told(at, b->span, why, rig_words(m, "there is already a bone named %s", name));
        Pose g = rig_stands(m, f);
        *at = b->span;
        if (b->parent.is && (parent = fig_bone(m, f, n->near, fig_word(m, b->parent.v), why)) == NO_BONE) return false;
        if (parent == NO_BONE && f->joints.n) return told(at, b->span, why, rig_words(m, "%s needs a parent: a figure has one root, %s", name, f->joints.p[0].name));
        if (!fig_spot(m, f, g, n->near, &b->at, &here, why)) return false;
        Trs t = {here, quat_euler(b->rot), v3(1.f, 1.f, 1.f)};
        PUSH(m, f->joints, ((Joint){name, parent, parent == NO_BONE ? t : trs_from(&t, &g.p[parent])}));
    }
    if (!f->joints.n) PUSH(m, f->joints, ((Joint){"root", NO_BONE, TRS_HERE}));
    return true;
}

// ---- its skin
static bool lumped(Mem *m, const RFigureRecipe *r, const FigNeeds *n, const Figure *f, Pose g, Slots *mats, Lumps *out, RSpan *at, const char **why) {
    // A material is of the shape that names it, not of all there are: the others have the first's, or are skin.
    const char *rest = NULL;
    for (size_t i = 0; i < r->lumps.n && !r->human; i++) if (r->lumps.p[i].mat.is) rest = r->lumps.p[0].mat.is ? fig_word(m, r->lumps.p[0].mat.v) : "Skin";
    for (size_t i = 0; i < r->lumps.n; i++) {
        const RLumpRecipe *l = &r->lumps.p[i]; V3 a, b; size_t j = 0; Lump o = {.mat = UINT32_MAX, .melt = (float)l->melt, .hollow = l->hollow}; V3 size = v3((float)l->r.c[0], (float)l->r.c[1], (float)l->r.c[2]);
        *at = l->span;
        if (!fig_spot(m, f, g, n->near, &l->a, &a, why)) return false;
        // The bone it starts from holds it, unless it says another.
        if (l->bone.is || l->a.is == SPOT_ON) { if ((j = fig_bone(m, f, n->near, fig_word(m, l->bone.is ? l->bone.v : before_plus(l->a.on)), why)) == NO_BONE) return false; }
        else if (!l->hollow) return told(at, l->span, why, "say which bone holds it: bone=\"spine_01\", or start it from one");
        o.bone = (uint16_t)j;
        if (l->b) {
            if (!fig_spot(m, f, g, n->near, l->b, &b, why)) return false;
            o.form = (Form){.is = FORM_BAR, .a = a, .b = b, .ra = size.c[0], .rb = size.c[1]};
        } else { o.form = (Form){.is = FORM_EGG, .a = a, .b = size}; grow_rows(l->rot, o.form.turn); }
        if (l->mat.is) o.mat = slot_of(mats, l->mat.v); else if (rest && !l->hollow) o.mat = slot(mats, rest);
        PUSH(m, *out, o);
    }
    return true;
}
static bool grown(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, Lumps lumps, Slots *mats, const float near[2], Mesh *out, RSpan *at, const char **why) {
    double cell_ = r->grow ? r->grow->cell : 0.; uint32_t soft = r->grow ? r->grow->soft : 1, tris = r->grow ? r->grow->tris : 20000;
    RSpan here = r->grow ? r->grow->span : r->span; float thin = MOST, cell; Grown g; size_t first = SIZE_MAX, gone = 0;
    // Fine enough for the thinnest shape, by itself.
    for (size_t i = 0; i < lumps.n; i++) { const Form *x = &lumps.p[i].form; if (!lumps.p[i].hollow) thin = leastf(thin, x->is == FORM_BAR ? mostf(x->ra, x->rb) : least3(x->b)); }
    cell = cell_ > 0. ? (float)cell_ : withinf(thin * 0.6f, 0.004f, 0.02f);
    *at = here;
    if (!grow_skin(m, lumps, cell, soft, n->threads, &g, why)) return false;
    if (g.dropped) PUSH(m, f->notes, rig_words(m, "%zu loose bits of skin were left out; shapes that should touch do not", g.dropped));
    // A shape thinner than the grid is a gap in the skin, or not there at all.
    float need = MOST;
    for (size_t i = 0; i < g.lost.n; i++) { need = leastf(need, grow_thin(&AT(lumps, g.lost.p[i].which).form)); if (g.lost.p[i].much >= 1.f) { if (first == SIZE_MAX) first = g.lost.p[i].which; gone++; } }
    need *= 1.3f;
    if (first != SIZE_MAX) return told(at, r->lumps.p[first].span, why, fig_say_thin(m, AT(f->joints, lumps.p[first].bone).name, grow_thin(&lumps.p[first].form), cell, gone - 1));
    if (g.lost.n) {
        const char *names = NULL, *last = NULL;
        for (size_t i = 0; i < g.lost.n; i++) { const char *x = AT(f->joints, lumps.p[g.lost.p[i].which].bone).name; if (last && !strcmp(last, x)) continue; names = names ? rig_words(m, "%s, %s", names, x) : x; last = x; }
        PUSH(m, f->notes, rig_words(m, "the skin has gaps where shapes are thinner than its points are apart, on %s: grow(%.4f)", names, (double)need));
    }
    Mesh mesh = g.mesh, low;
    if (tris) { if (!fig_thinned(m, &mesh, tris, &low, why)) return false; mesh = low; }
    if (near) { Edges between = {0}; mesh = grow_finer(m, &mesh, near[0], near[1], &between); }
    Ids own = layer_of(&mesh, "mat"); bool any = false; Data d = {.kind = OF_U32};
    for (size_t i = 0; i < lumps.n; i++) any |= lumps.p[i].mat != UINT32_MAX;
    if (!any) slot(mats, "Skin");
    fig_box_uv(m, &mesh);
    d.u32 = own;
    if (!mesh_set(m, &mesh, "mat", BY_FACE, &d)) give_up("a layer of another length");
    none_worn(m, &mesh, "wear");
    none_worn(m, &mesh, "rand");
    fig_all(m, &mesh, "part", 0);
    *out = mesh;
    return true;
}

// ---- its parts
/// What is wrong with a thing larger both ways than the body that has it.
static const char *vast(Mem *m, const Mesh *mesh, const Mesh *body) {
    Box3 a, b;
    if (!mesh_box(mesh, &a) || !mesh_box(body, &b) || !faces_of(body)) return NULL;
    V3 own = sub(a.hi, a.lo), all = sub(b.hi, b.lo);
    for (int i = 0; i < 2; i++) for (int k = 0; k < 2 - i; k++) {
        if (rank(own.c[k]) < rank(own.c[k + 1])) { float t = own.c[k]; own.c[k] = own.c[k + 1]; own.c[k + 1] = t; }
        if (rank(all.c[k]) < rank(all.c[k + 1])) { float t = all.c[k]; all.c[k] = all.c[k + 1]; all.c[k + 1] = t; }
    }
    return own.c[1] > 1.25f * all.c[0] ? fig_say_vast(m, own, all.c[0]) : NULL;
}
/// `starts`: how many triangles there are up to the end of each mesh, the figure's own first.
typedef struct { size_t of; Bvh tree; Ats starts; const FigGarb *garb; } OnAll;
static size_t mesh_at(const OnAll *on, size_t face) { size_t k = 0; while (k < on->starts.n && on->starts.p[k] <= face) k++; return k; }
/// Of a garment, and not its sleeve.
static bool far_off(const void *of, size_t face, V3 at) { const OnAll *on = of; const size_t k = mesh_at(on, face); return k && fig_garb_far(on->garb, k - 1, at); }
static void all_there(Mem *m, const Figure *f, const FigMeshes *l, const FigWholes *whole, const FigGarb *garb, unsigned threads, OnAll *out) {
    Tri3s tris = {0}; Ats starts = {0};
    for (size_t k = 0; k <= l->n; k++) {
        // As it was before it was thinned: a thing hangs the same on few triangles as on all.
        const Mesh *is = k ? &l->p[k - 1] : &f->mesh;
        for (size_t w = 0; k && w < whole->n; w++) if (whole->p[w].k == k - 1) { is = &whole->p[w].mesh; break; }
        Mem own;
        mem_open(&own);
        const Mesh x = mesh_triangulate(&own, is);
        for (size_t t = 0; t < faces_of(&x); t++) { const uint32_t *v = &AT(x.corners, x.from.p[t]); PUSH(m, tris, ((Tri3){{AT(x.at, v[0]), AT(x.at, v[1]), AT(x.at, v[2])}})); }
        mem_close(&own);
        PUSH(m, starts, tris.n);
    }
    *out = (OnAll){l->n, bvh_new(m, tris, threads), starts, garb};
}
/// Every bone as itself, for weights read off a skin on the same ones.
static Ats same(Mem *m, const Figure *f) { Ats o = {0}; for (size_t j = 0; j < f->joints.n; j++) PUSH(m, o, j); return o; }
/// A thing hung plumb: its bone, the one that hangs from, its first mesh, where and along which line.
typedef struct { size_t joint, up, from; V3 at, side; } Plumb;
LIST(Plumb, Plumbs);
/// Where all that hangs with a part goes, clear of what is worn below it.
static bool plumbed(Mem *m, const RFigureRecipe *r, const FigNeeds *n, const Figure *f, const FigPlates *armour, const Holders *holders, const OnAll *on, OnSkin skin, size_t i, uint32_t own, uint32_t inner, Ground *out, const char **why) {
    const RWorn *w = &r->parts.p[i]; V3s kit = {0}; Tri3s buckle = {0}; const size_t belt = fig_plate_named(r, "belt"); size_t tri; float deep;
    // All that hangs with it, each piece in the kit's own axes.
    for (size_t k = i; k < r->parts.n && (k == i || (r->parts.p[k].with && r->parts.p[k].plumb.is && recipe_alike(r->parts.p[k].plumb.v, w->plumb.v))); k++) {
        Mesh made;
        if (!n->part(n->of, m, &r->parts.p[k].part, f->name, 0, own, inner, &made, why)) return false;
        for (size_t v = 0; v < made.at.n; v++) PUSH(m, kit, made.at.p[v]);
    }
    *out = mount_plumb(skin, (float)w->sink);
    if (belt != NO_BONE) {
        mount_at_belt(m, out, fig_plate_outer(armour, belt), (float)w->sink);
        // All of the belt's own mesh, its buckle and its inner side too, as the ground has it.
        const size_t k = armour->first + belt;
        for (size_t t = AT(on->starts, k); k + 1 < on->starts.n && t < on->starts.p[k + 1]; t++) PUSH(m, buckle, AT(on->tree.tris, t));
    }
    if (mount_clear(m, out, &on->tree, kit, buckle, &tri, &deep)) return true;
    // Which mesh of the ground that triangle is of.
    const size_t k = mesh_at(on, tri); const char *of = "what is worn there";
    if (!k) { *why = rig_words(m, "%s would have to stand %.0f mm off the body to be clear of the hip and thigh below it: hang it further round (at=\"pelvis@..\")", fig_word(m, w->plumb.v), (double)(deep * 1000.f)); return false; }
    if (k && k - 1 < holders->n && holders->p[k - 1].by == BY_PLATE) of = fig_word(m, r->plates.p[holders->p[k - 1].which].name);
    *why = rig_words(m, "%s would have to stand %.0f mm off its belt to be clear of %s below it: hang it further round (at=\"pelvis@..\"), or leave less room under %s (out=)", fig_word(m, w->plumb.v), (double)(deep * 1000.f), of, of);
    return false;
}
/// Held along a row of bones: a piece of a serpent that no one bone has, or anything with bone="tail_*".
static bool along_row(Mem *m, const Figure *f, const RWorn *w) {
    const Text b = w->bone.v;
    return w->bone.is && ((recipe_is(b, "auto") && serpent_of(&w->part.shape)) || (b.n > 2 && b.p[b.n - 1] == '*' && b.p[b.n - 2] == '_' && serpent_row(m, &f->joints, fig_word(m, (Text){b.p, b.n - 2})).n));
}
static SharesList line_held(Mem *m, const Figure *f, const RWorn *w, V3s at) {
    const RSerpentPiece *p = recipe_is(w->bone.v, "auto") ? serpent_of(&w->part.shape) : NULL; SharesList o = {0}; const Text b = w->bone.v;
    if (!p) return serpent_along(m, f, serpent_row(m, &f->joints, fig_word(m, (Text){b.p, b.n - 2})), at);
    if (!serpent_hold(m, &p->of, p->piece, &f->joints, at, &o)) give_up("a serpent without its bones");
    return o;
}
/// The rows of bones whose skin is part of the body's, and that skin held by each as its place along it is: by the nearest bone alone it would break from one to the next.
LIST(Ats, Rows);
static Rows rows_of(Mem *m, const RFigureRecipe *r, const Figure *f) {
    Rows o = {0};
    for (size_t i = 0; i < r->lumps.n; i++) {
        const Text b = r->lumps.p[i].bone.v;
        if (r->lumps.p[i].row && b.n > 3 && !memcmp(b.p + b.n - 3, "_01", 3)) { const Ats row = serpent_row(m, &f->joints, fig_word(m, (Text){b.p, b.n - 3})); if (row.n) PUSH(m, o, row); }
    }
    return o;
}
static void row_held(Mem *m, const Rows *rows, const SharesList *along, size_t v, Shares *had) {
    for (size_t k = 0; k < rows->n; k++) {
        float all = 0.f; Shares o = {0};
        for (size_t i = 0; i < had->n; i++) { bool on = false; for (size_t j = 0; j < rows->p[k].n; j++) on |= rows->p[k].p[j] == had->p[i].bone; if (on) all += had->p[i].by; else PUSH(m, o, had->p[i]); }
        if (!(all > 0.f)) continue;
        for (size_t i = 0; i < AT(along[k], v).n; i++) PUSH(m, o, ((Share){along[k].p[v].p[i].bone, along[k].p[v].p[i].by * all}));
        *had = o;
    }
}
/// `below`: a memory for what all there is on the body is, made anew each time there is more, and what hangs on that.
static bool parted(Mem *m, Mem *below, const RFigureRecipe *r, const FigNeeds *n, Figure *f, Pose g, bool skinned, Slots *mats, FigMeshes *meshes, Holders *holders, FigWholes *whole, const FigPlates *armour, FigGarb *garb, Plumbs *plumbs, const FigBoned *boned_, RSpan *at, const char **why) {
    OnAll on = {SIZE_MAX, {{0}, {0}, {0}}, {0}, NULL}; Ground stood = {0}; bool has = false;
    for (size_t i = 0; i < r->parts.n; i++) {
        const RWorn *w = &r->parts.p[i]; RPart p = w->part; uint32_t own = slot_of(mats, p.mat), inner = p.inside.is ? slot_of(mats, p.inside.v) : own; bool mounted = false; V3 here; Mesh made; Holder by = {0};
        *at = p.span;
        if (w->on && !on_surface(w->on)) {
            D3 rot = d3(0., 0., 0.); Xf put;
            if (!fig_spot(m, f, g, n->near, w->on, &here, why)) return false;
            // In a socket's own axes, as the game stands what it hangs there.
            if (w->on->is == SPOT_ON) { Text of = before_plus(w->on->on); for (size_t k = r->bones.n; k-- > 0;) if (r->bones.p[k].socket && recipe_alike(r->bones.p[k].name, of)) rot = r->bones.p[k].rot; }
            put = xf_at(wide(here), rot);
            p.xf = xf_after(&put, &p.xf);
        }
        if (on_surface(w->on)) {
            mounted = true;
            if (!w->with) {
                if (on.of != meshes->n) { mem_close(below); mem_open(below); all_there(below, f, meshes, whole, garb, n->threads, &on); }
                RBoneRecipes bones = fig_bones(m, f, g); CallRead read = {m, n->near, NULL}; PlaceAsk places = call_line_ask(&read, &bones); OnSkin skin; float half[2]; const FarAsk far = {&on, far_off};
                if (!mount_point(m, &places, &on.tree, fig_word(m, w->on->on), &far, &skin, why)) return false;
                if (w->plumb.is) { if (!plumbed(m, r, n, f, armour, holders, &on, skin, i, own, inner, &stood, why)) return false; }
                else {
                    if (!n->part(n->of, m, &p, f->name, 0, own, inner, &made, why)) return false;
                    mount_half(&made, w->bend, half);
                    stood = mount_ground(m, &on.tree, skin, half, w->bend, (float)w->sink);
                }
                has = true;
            }
            mounted = has;
        } else has = false;
        const Xf over = mounted ? mount_xf(&stood) : xf_none();
        if (w->plumb.is && !w->with) {
            // It turns where it hangs, on a bone of its own: put in now, told what it is when all of it is there.
            const size_t up = fig_bone(m, f, n->near, w->bone.is ? fig_word(m, w->bone.v) : "pelvis", why);
            if (up == NO_BONE) return false;
            PUSH(m, f->joints, ((Joint){fig_word(m, w->plumb.v), up, TRS_HERE}));
            PUSH(m, *plumbs, ((Plumb){f->joints.n - 1, up, meshes->n, mounted ? xf_point(&over, v3(0.f, 0.f, 0.f)) : v3(0.f, 0.f, 0.f), mounted ? stood.ways[0] : v3(1.f, 0.f, 0.f)}));
        }
        const Xf whole_at = mounted ? xf_after(&over, &p.xf) : p.xf;
        p.shape = fig_garb_shape(garb, m, f, i);
        const Mesh *had = fig_boned_part(boned_, i, meshes->n, own, inner);
        if (had) made = fig_lent(m, had);
        else if (!n->part(n->of, m, &p, f->name, (uint32_t)meshes->n, own, inner, &made, why)) return false;
        const Mesh *flesh = faces_of(&f->mesh) ? &f->mesh : meshes->n && (r->human || r->grow) ? &meshes->p[0] : NULL; const char *large = flesh && !serpent_of(&p.shape) ? vast(m, &made, flesh) : NULL;
        if (large) return told(at, p.span, why, large);
        if (mounted && w->rides) by = (Holder){.by = BY_SEAT, .seat = mount_seat(&stood)};
        if (mounted) mount_lay(m, &stood, &made);
        if (fig_spares(r)) fig_spare_part(m, &p.shape, (uint32_t)meshes->n, &made, whole);
        PUSH(m, *meshes, made);
        fig_garb_put(garb, m, f, &p.shape, whole_at);
        if (fig_boned_is(boned_, i)) by.by = BY_FOUND;
        else if (w->plumb.is) by = (Holder){.by = BY_BONE, .bone = plumbs->n ? plumbs->p[plumbs->n - 1].joint : 0};
        else if (by.by == BY_SEAT) {}
        else if (along_row(m, f, w)) by = (Holder){.by = BY_LINE, .which = i};
        else if ((!w->bone.is || recipe_is(w->bone.v, "body")) && skinned) by.by = BY_SKIN;
        else if (!w->bone.is || recipe_is(w->bone.v, "auto")) {
            by.by = mesh_layer(&made, fish_HANGS[0]) ? BY_SAID : BY_NEAREST;
            // A barnacle on a whale goes as the skin under it does.
            for (size_t k = 0; k < holders->n && by.by == BY_NEAREST && !w->bone.is; k++) if (holders->p[k].by == BY_SAID) by.by = BY_BESIDE;
        }
        else if (recipe_is(w->bone.v, "body") && rig_joint(f, "body") != NO_BONE) by = (Holder){.by = BY_BONE, .bone = rig_joint(f, "body")};     // what f.rig() calls the one bone of a trunk
        else if (recipe_is(w->bone.v, "body")) return told(at, p.span, why, "bone=\"body\" needs a body: grown muscles or a base()");
        else { by.by = BY_BONE; if ((by.bone = fig_bone(m, f, n->near, fig_word(m, w->bone.v), why)) == NO_BONE) return false; }
        PUSH(m, *holders, by);
    }
    return true;
}
/// What holds a point by the word of who made it.
static Shares said_at(Mem *m, const Mesh *mesh, size_t v, size_t bones) {
    Shares o = {0};
    for (int c = 0; c < 4; c++) {
        const Layer *l = mesh_layer(mesh, fish_HANGS[c]);
        if (!l || l->data.kind != OF_F32) break;
        const float is = AT(l->data.f32, v), bone = floorf(is);
        if (is - bone > 0.f && is >= 0.f && bone < (float)bones) PUSH(m, o, ((Share){(uint16_t)bone, (is - bone) / 0.999f}));
    }
    return o;
}
/// One part alone, its points numbered from its first. A point that lies in one place with another part's is one with it, and that other's.
static Mesh alone(Mem *m, const Mesh *all, Ats own, V3s at) {
    Ids to = {0}; Tris tris = {0};
    SIZED(m, to, all->at.n);
    FILL(to, UINT32_MAX);
    for (size_t i = 0; i < own.n; i++) AT(to, own.p[i]) = (uint32_t)i;
    for (size_t t = 0; t < faces_of(all); t++) { const uint32_t *v = &AT(all->corners, all->from.p[t]); Tri x = {{AT(to, v[0]), AT(to, v[1]), AT(to, v[2])}}; if (x.v[0] != UINT32_MAX && x.v[1] != UINT32_MAX && x.v[2] != UINT32_MAX) PUSH(m, tris, x); }
    return mesh_of_tris(m, at, tris);
}
/// What a closed solid holds: out through the back of its nearest face, every way one looks.
static bool within_it(const Bvh *tree, V3 p) {
    static const V3 WAYS[3] = {{{0.31f, 0.47f, 0.83f}}, {{-0.62f, 0.55f, -0.56f}}, {{0.2f, -0.93f, 0.31f}}};
    for (int i = 0; i < 3; i++) { Hit h; if (!bvh_ray(tree, p, WAYS[i], 10.f, &h)) return false; const Tri3 *t = &AT(tree->tris, h.tri); if (!(dot(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0])), WAYS[i]) > 0.f)) return false; }
    return true;
}
/// The faces of a mesh all of whose points are in it, of those that `on` says 1 for (an empty list: all).
static void inside(Mem *m, const Mesh *mesh, const Bvh *tree, Flags on, Flags *out) {
    Flags near = {0};
    SIZED(m, near, mesh->at.n);
    FILL(near, 0);
    for (size_t t = 0; t < faces_of(mesh); t++) if (!on.n || AT(on, t)) for (uint32_t c = mesh->from.p[t]; c < mesh->from.p[t + 1]; c++) AT(near, AT(mesh->corners, c)) = 1;
    for (size_t v = 0; v < near.n; v++) near.p[v] = near.p[v] && within_it(tree, mesh->at.p[v]);
    for (size_t t = 0; t < faces_of(mesh); t++) { bool all = true; for (uint32_t c = mesh->from.p[t]; c < mesh->from.p[t + 1]; c++) all &= near.p[mesh->corners.p[c]]; PUSH(m, *out, all); }
}
/// What a mesh was marked with stays, by whatever name its maker gave it: the paint asks for it. All but what only the making reads.
static bool stays(const char *name) {
    static const char *const KEEP[] = {"normal", "uv", "color", "mat", "part", "leaf", "strip", "sewn"};
    static const char *const MADE[] = {"wind", "high", "print", "own_r", "own_g", "own_b", "grime", "skin", "fitted", "lame", "taut", "pull", "fine"};
    for (size_t i = 0; i < sizeof KEEP / sizeof *KEEP; i++) if (!strcmp(name, KEEP[i])) return true;
    if (!strncmp(name, "face:", 5)) return true;
    for (size_t i = 0; i < sizeof MADE / sizeof *MADE; i++) if (!strncmp(name, "mark:", 5) && !strcmp(name + 5, MADE[i])) return false;
    return !strncmp(name, "mark:", 5);
}
Json fig_plain(Mem *m, const char *name) {
    static const char *const LEAF[5] = {"leaves", "leaf", "grass", "fern", "reed"};
    size_t cap = 0; JsonPair *p = mem_grow(m, NULL, &cap, 2, sizeof *p); bool leaf = false;
    for (int i = 0; i < 5; i++) leaf |= fig_holds(name, LEAF[i]);
    p[0] = (JsonPair){"name", 4, {.kind = JSON_TEXT, .n = strlen(name), .text = name}};
    p[1] = (JsonPair){"doubleSided", 11, {.kind = JSON_TRUE}};
    return (Json){.kind = JSON_OBJECT, .n = leaf ? 2 : 1, .pairs = p};
}

/// Two parts that touch and are held by different bones, a box and the lid that lies on it: where they were made one point it is one for each bone again, or
/// whichever turns draws the other's side out after it.
static void own_points(Mem *m, Mesh *mesh, Ids part, Holders holders) {
    Mem own; Ids at = {0}, bone = {0}, next = {0}; const size_t n = mesh->at.n;
    mem_open(&own);
    for (size_t v = 0; v < n; v++) { PUSH(&own, at, (uint32_t)v); PUSH(&own, bone, UINT32_MAX); PUSH(&own, next, 0); }
    for (size_t t = 0; t < part.n; t++) {
        const Holder *h = &AT(holders, part.p[t]);
        if (h->by != BY_BONE) continue;
        for (uint32_t c = AT(mesh->from, t); c < AT(mesh->from, t + 1); c++) {
            uint32_t v = AT(mesh->corners, c);
            while (AT(bone, v) != UINT32_MAX && bone.p[v] != h->bone && next.p[v]) v = next.p[v];
            if (bone.p[v] == UINT32_MAX) bone.p[v] = (uint32_t)h->bone;
            else if (bone.p[v] != h->bone) {
                next.p[v] = (uint32_t)at.n; PUSH(&own, at, AT(at, v)); PUSH(&own, bone, (uint32_t)h->bone); PUSH(&own, next, 0);
                v = (uint32_t)at.n - 1;
            }
            mesh->corners.p[c] = v;
        }
    }
    if (at.n > n) {
        V3s to = {0};
        SIZED(m, to, at.n);
        for (size_t v = 0; v < at.n; v++) to.p[v] = AT(mesh->at, at.p[v]);
        mesh->at = to;
        for (size_t i = 0; i < mesh->layers.n; i++) if (mesh->layers.p[i].by == BY_POINT) mesh->layers.p[i].data = data_pick(m, &mesh->layers.p[i].data, at);
    }
    mem_close(&own);
}

/// All of it in `m`, which is this body's alone: after a step what nothing holds any more is let go.
/// Whether bones are put in place of its flesh (call/bones.c).
static bool fleshless(const RFigureRecipe *r) { for (size_t i = 0; i < r->parts.n; i++) if (call_is_bone(&r->parts.p[i])) return true; return false; }
static bool bodied(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *out, RSpan *at, const char **why) {
    Figure f = {.name = fig_word(m, r->name)}; Slots mats = {m, {0}}; FigMeshes meshes = {0}; Holders holders = {0}; Lumps lumps = {0}; struct FigPerson *person = NULL; Figure under = {0}; Floats hidden = {0}; Fits fits = {0};
    FigPlates armour = {0}; FigWholes whole = {0}; Plumbs plumbs = {0}; FigGarb garb = {0}; RBoneRecipes bones = {0}; CallRead read = {0}; PlaceAsk places = {0}; FigBoned *found = NULL;
    if (r->base && !based(m, r, n, &f, at, why)) return false;
    if (r->rig && !fig_boned(m, r, n, &f, &found, at, why)) return false;
    if (!boned(m, r, n, &f, at, why)) return false;
    caught_up(m, &f);
    Pose g = rig_stands(m, &f); Flags not = bare(m, &f, &r->bones);
    // Everything here that points anywhere and is used after a step: one more variable of this function that is, is one more root.
#define STEP_DONE() MEM_SIFT(m, MEM_ROOT(f), MEM_ROOT(mats), MEM_ROOT(meshes), MEM_ROOT(holders), MEM_ROOT(lumps), MEM_ROOT(person), MEM_ROOT(under), MEM_ROOT(hidden), MEM_ROOT(fits), \
    MEM_ROOT(armour), MEM_ROOT(whole), MEM_ROOT(plumbs), MEM_ROOT(garb), MEM_ROOT(bones), MEM_ROOT(read), MEM_ROOT(places), MEM_ROOT(g), MEM_ROOT(not), MEM_ROOT(found))
    // ---- what it is made of
    if (!lumped(m, r, n, &f, g, &mats, &lumps, at, why)) return false;
    if (r->human || r->beast || r->bird) {
        *at = r->span;
        if (!fig_person(m, r, &f, &lumps, (FigSlot){&mats, slot_asked}, n, &person, &f.fluff, why)) return false;
        if (r->beast) f.gait = fig_gait(r);
        for (size_t k = 0; k < fig_person_meshes(person); k++) { Mesh x = fig_person_mesh(person, k), own = fig_lent(m, &x); fig_all(m, &own, "part", (uint32_t)k); PUSH(m, meshes, own); PUSH(m, holders, (Holder){.by = BY_WHOLE}); }
    }
    bool faceless = false; Mesh plain = {0}; size_t plain_on = 0;
    if (r->human && person && meshes.n) for (size_t i = 0; i < r->human->without.n; i++) faceless |= recipe_is(r->human->without.p[i], "face");
    if (faceless) {
        size_t head = fig_bone(m, &f, n->near, "head", why); Flags held = {0}; Mesh blank;
        if (head == NO_BONE) return false;
        for (size_t v = 0; v < meshes.p[0].at.n; v++) PUSH(m, held, fig_person_held(m, person, meshes.p[0].at.p[v]).c[0].bone == head);
        if (!fig_blank(m, &meshes.p[0], held, AT(g, head).t, (float)r->human->height / 1.8f, slot_asked(&mats, "Head"), n->threads, &blank)) { *why = "human(without=[\"face\"]) finds no head to make plain"; return false; }
        // Nor what stood in it.
        for (size_t k = 0; k < meshes.n; k++) {
            const Ids of = layer_of(&meshes.p[k], "mat"); Flags keep = {0}; bool all = true;
            for (size_t t = 0; t < of.n; t++) { const char *mat = AT(mats.names, of.p[t]); bool is = strcmp(mat, "Eye") && !globe_is_clear(mat) && strcmp(mat, "Teeth") && strcmp(mat, "Mouth"); all &= is; PUSH(m, keep, is); }
            if (!all) meshes.p[k] = mesh_keep(m, &meshes.p[k], keep);
        }
        fig_box_uv(m, &blank);
        fig_all(m, &blank, "part", (uint32_t)meshes.n);
        PUSH(m, meshes, blank); plain = blank; plain_on = head;
        PUSH(m, holders, ((Holder){.by = BY_HEAD, .bone = head, .low = AT(g, head).t.c[2] - 0.037f * (float)r->human->height / 1.8f}));
    }
    // A leg of few long faces cannot bend with a boot that lies on it: up to where that ends it gets more.
    float near[2]; bool booted = fig_boot_top(m, r, &f, g, near);
    if (booted && faces_of(&f.mesh)) fig_boot_finer(m, &f, near);
    if (!person && (r->grow || lumps.n)) {
        Mesh skin;
        if (!grown(m, r, n, &f, lumps, &mats, booted ? near : NULL, &skin, at, why)) return false;
        PUSH(m, meshes, skin);
        PUSH(m, holders, (Holder){.by = BY_GROWN});
    }
    // ---- clothes, cut from the skin there is
    bool skinned = true;
    // What was added is the body then, for all that is worn or mounted.
    if (fig_boned_body(m, found, r, &under, n->threads)) {}
    else if (faces_of(&f.mesh)) { under.mesh = f.mesh; under.skin = f.skin; }
    else if (person && meshes.n) { under.mesh = meshes.p[0]; for (size_t v = 0; v < under.mesh.at.n; v++) PUSH(m, under.skin, fig_person_held(m, person, under.mesh.at.p[v]));
        // What is worn lies on the plain front too.
        if (faceless) { under.mesh = mesh_copy(m, &under.mesh); mesh_add(m, &under.mesh, &plain); while (under.skin.n < under.mesh.at.n) PUSH(m, under.skin, ((Hang){.c = {{(uint16_t)plain_on, 1.f}}})); }
    }
    else if (meshes.n && lumps.n) {
        const Mesh *x = &meshes.p[0]; SharesList w = grow_soften(m, x, grow_held(m, lumps, x->at, n->threads), 3, (Ids){0}, n->threads);
        for (size_t v = 0; v < w.n; v++) PUSH(m, under.skin, rig_hang_on(w.p[v], 4));
        under.mesh = mesh_triangulate(m, x);
    } else skinned = false;
    if (!fig_clothes(m, r, n, &f, g, skinned ? &under : NULL, (FigSlot){&mats, slot_asked}, (uint32_t)meshes.n, &hidden, &fits, at, why)) return false;
    f.dress = (uint32_t)meshes.n;
    f.cut = (uint32_t)(r->clothes.n + r->panels.n);
    for (size_t i = 0; i < fits.cut.n; i++) { PUSH(m, meshes, fits.cut.p[i]); PUSH(m, holders, (Holder){.by = BY_SKIN}); }
    // ---- panels and cords, each over the clothes and those before it
    FigHolds laid = {0};
    if (!fig_panels(m, r, n, &f, g, skinned ? &under : NULL, (FigSlot){&mats, slot_asked}, &meshes, &laid, at, why)) return false;
    for (size_t i = 0; i < laid.n; i++) PUSH(m, holders, ((Holder){.by = laid.p[i] == NO_BONE ? BY_SKIN : BY_BONE, .bone = laid.p[i], .side = r->panels.p[i].beside.is ? fig_side(fig_word(m, r->panels.p[i].beside.v)) : 0}));
    if (hidden.n) {
        // Well inside a hem, so no gap shows.
        const Mesh *x = faces_of(&f.mesh) ? &f.mesh : &meshes.p[0]; Flags keep = {0};
        for (size_t t = 0; t < faces_of(x); t++) { bool all = true; for (uint32_t c = x->from.p[t]; c < x->from.p[t + 1]; c++) all &= AT(hidden, AT(x->corners, c)) > 0.25f; PUSH(m, keep, !all); }
        if (faces_of(&f.mesh)) f = fig_with(m, &f, keep); else meshes.p[0] = mesh_keep(m, x, keep);
    }
    STEP_DONE();
    // ---- gloves and shoes
    if (!fig_fitted(m, r, n, &f, g, skinned ? &under : NULL, (FigSlot){&mats, slot_asked}, &fits, at, why)) return false;
    size_t shod = meshes.n;
    for (size_t i = 0; i < fits.on.n; i++) { fig_all(m, &fits.on.p[i].mesh, "part", (uint32_t)meshes.n); PUSH(m, meshes, fits.on.p[i].mesh); PUSH(m, holders, ((Holder){.by = BY_FIT, .which = i})); }
    // ---- plates: over the skin, the clothes and what was worn before each
    Flags lies = {0};
    for (size_t k = 0; k < holders.n; k++) PUSH(m, lies, holders.p[k].by == BY_SKIN || holders.p[k].by == BY_FIT);
    bones = fig_bones(m, &f, g); read = (CallRead){m, n->near, NULL}; places = call_line_ask(&read, &bones);
    if (!fig_plated(m, r, n, &places, (float)call_size_of(r), &f, g, skinned ? &under : NULL, (FigSlot){&mats, slot_asked}, &meshes, lies, &whole, &armour, at, why)) return false;
    for (size_t i = 0; i < armour.n; i++) PUSH(m, holders, ((Holder){.by = BY_PLATE, .which = i}));
    // ---- its parts
    STEP_DONE();
    size_t first = meshes.n;
    garb = fig_garb(m, r, n, &f, g, &fits, &meshes, shod, armour.first);
    f.sewn = (uint32_t)first;
    Mem below;
    mem_open(&below);
    const bool on = parted(m, &below, r, n, &f, g, skinned, &mats, &meshes, &holders, &whole, &armour, &garb, &plumbs, found, at, why);
    mem_close(&below);
    if (!on) return false;
    STEP_DONE();
    if (whole.n) {
        // What is laid on the rest of a kit, stitches and wire, is in the pictures of that and nowhere else.
        Ids on = {0};
        for (size_t k = 0; k < holders.n; k++) PUSH(m, on, k >= first && AT(garb.swing, k - first) ? FIG_NOWHERE : holders.p[k].by == BY_BONE ? (uint32_t)holders.p[k].bone : holders.p[k].by == BY_SKIN ? UINT32_MAX : FIG_NOWHERE);
        fig_spare_laid(m, &whole, &meshes, on, first, n->threads);
    }
    for (size_t i = 0; i < plumbs.n; i++) {
        const Plumb *p = &plumbs.p[i]; const size_t to = i + 1 < plumbs.n ? plumbs.p[i + 1].from : meshes.n; V3s pts = {0};
        for (size_t k = p->from; k < to; k++) for (size_t v = 0; v < AT(meshes, k).at.n; v++) PUSH(m, pts, meshes.p[k].at.p[v]);
        fig_plumb(m, &f, p->joint, p->up, p->at, p->side, pts);
    }
    // Lists of its own: a file's body has its own put on further down, and a list that grows is freed where it was.
    if (skinned) { size_t cap = 0; Figure *b = mem_grow(m, NULL, &cap, 1, sizeof *b); *b = (Figure){.mesh = under.mesh, .skin = COPY_OF(m, under.skin), .mats = COPY_OF(m, f.mats.n ? f.mats : mats.names)}; b->mesh.layers = COPY_OF(m, under.mesh.layers); f.bare = b; }
    if (meshes.n) {
        const Mesh **all = NULL; size_t cap = 0;
        all = mem_grow(m, NULL, &cap, meshes.n, sizeof *all);
        for (size_t i = 0; i < meshes.n; i++) all[i] = &meshes.p[i];
        Mem joined;
        mem_open(&joined);
        Mesh mesh = fig_finished(&joined, f.name, all, meshes.n, r->done ? r->done->ao : 0.1, r->done ? r->done->sharp : 60., n->hollows, n->threads);
        MEM_KEEP(m, &joined, MEM_ROOT(mesh));
        Ids part = layer_of(&mesh, "part"), side = layer_of(&mesh, "worn"), of = {0}; Hangs skin = {0}; Flags hung = {0}; Ids covered = {0};
        if (!side.n) { SIZED(m, side, faces_of(&mesh)); FILL(side, 0); }
        own_points(m, &mesh, part, holders);
        SIZED(m, of, mesh.at.n);
        FILL(of, 0);
        for (size_t t = 0; t < part.n; t++) for (uint32_t c = mesh.from.p[t]; c < mesh.from.p[t + 1]; c++) AT(of, AT(mesh.corners, c)) = part.p[t];
        // ---- each garment within those over it
        const V3s was_at = COPY_OF(m, mesh.at);
        fig_garb_press(&garb, m, &f, g, &mesh, part, side, &armour);
        // ---- weights
        const Figure *from = NULL; Ats to = {0}, own_ = same(m, &f);
        if (r->weights.is) {
            bool any = false;
            from = n->file ? n->file(n->of, r->weights.v) : NULL;
            if (!from) return told(at, r->span, why, rig_words(m, "%s was not read", fig_word(m, r->weights.v)));
            to = moved_matched(m, from, &f, (Pair2s){0});
            for (size_t i = 0; i < to.n; i++) any |= to.p[i] != NO_BONE;
            if (!any || !faces_of(&from->mesh)) return told(at, r->span, why, rig_words(m, "weights(): %s has no skin on bones named as these are", fig_word(m, r->weights.v)));
        }
        // The armour's own bones, put in since, hold what they were made for and nothing else.
        while (not.n < f.joints.n) PUSH(m, not, 1);
        GrowBones lines_ = lines(m, &f, not); Ats back = dress_back(m, &f); SharesList seat = {0}; V3 seat_at = {{0.f, 0.f, 0.f}}; Flags seats = {0};
        // Parts have bones of their own now, those that hang.
        own_ = same(m, &f);
        for (size_t k = 0; k < holders.n; k++) PUSH(m, seats, holders.p[k].by == BY_SEAT);
        const Rows rows = rows_of(m, r, &f);
        Figure said = {0};
        bool beside = false;
        for (size_t k = 0; k < holders.n; k++) beside |= holders.p[k].by == BY_BESIDE;
        if (beside) {
            Ats own = {0}; V3s here = {0};
            for (size_t v = 0; v < of.n; v++) if (AT(holders, of.p[v]).by == BY_SAID) { PUSH(m, own, v); PUSH(m, here, was_at.p[v]); PUSH(m, said.skin, rig_hang_on(said_at(m, &mesh, v, f.joints.n), 4)); }
            said.mesh = alone(m, &mesh, own, here);
        }
        const Ats order = fig_garb_order(&garb, m, seats);
        Flags of_found = {0}; Hangs by_found = {0};
        for (size_t k = 0; k < holders.n; k++) PUSH(m, of_found, holders.p[k].by == BY_FOUND);
        if (found) by_found = fig_boned_held(m, found, r, &mesh, part, of_found, (uint32_t)first, n->threads);
        SIZED(m, skin, mesh.at.n);
        FILL(skin, rig_hang((Shares){0}));
        SIZED(m, hung, holders.n);
        FILL(hung, 0);
        for (size_t x = 0; x < order.n; x++) {
            const size_t k = order.p[x], edge = fig_garb_edge(&garb, k); const Holder *h = &AT(holders, edge != NO_BONE ? edge : k); Ats own = {0}; V3s here = {0}; SharesList w = {0};
            // Of this one mesh alone; what lasts of it is a number at each point. `m` is what stays: the seat, what swings.
            Mem one_;
            mem_open(&one_);
            // As it was made: it is known by where it stands on its sheet.
            for (size_t v = 0; v < of.n; v++) if (of.p[v] == k) { PUSH(&one_, own, v); PUSH(&one_, here, was_at.p[v]); }
            bool garment = false;
            if (fig_garb_worn(&garb, k) && h->by != BY_BONE) {
                const Mesh one = alone(&one_, &mesh, own, here); const char *bad = NULL;
                garment = fig_garb_hang(&garb, m, &f, &mesh, skin, part, side, hung, k, &one, &w, &bad);
                if (bad) { mem_close(&one_); return told(at, r->parts.p[k - first].part.span, why, bad); }
            }
            if (garment) {}
            else if (h->by == BY_SEAT && (!seat.n || memcmp(&seat_at, &h->seat, sizeof seat_at))) { Flags keep = {0}; for (size_t t = 0; t < part.n; t++) PUSH(&one_, keep, AT(hung, part.p[t])); const Figure b = fig_garb_bare(&garb, &one_, &f, &mesh, skin, part, keep); V3s one = {0}; PUSH(&one_, one, h->seat); seat = grow_copied(m, one, &b, own_, (Flags){0}, n->threads); seat_at = h->seat; }
            if (garment) {}
            else if ((h->by == BY_SKIN || h->by == BY_NEAREST || h->by == BY_BESIDE) && from) w = grow_copied(&one_, here, from, to, (Flags){0}, n->threads);
            else if (h->by == BY_BESIDE) w = grow_copied(&one_, here, &said, own_, (Flags){0}, n->threads);
            else if (h->by == BY_SKIN) w = grow_copied(&one_, here, &under, own_, (Flags){0}, n->threads);
            else if (h->by == BY_GROWN) { Mesh one = alone(&one_, &mesh, own, here); w = grow_soften(&one_, &one, grow_held(&one_, lumps, here, n->threads), 3, (Ids){0}, n->threads); }
            else if (h->by == BY_NEAREST) { Mesh one = alone(&one_, &mesh, own, here); w = grow_auto(&one_, &one, lines_, n->threads); }
            else if (h->by == BY_FIT) w = fig_fit_held(&one_, &fits, h->which, &mesh, own);
            else if (h->by == BY_LINE) w = line_held(&one_, &f, &r->parts.p[h->which], here);
            else if (h->by == BY_PLATE) w = fig_plate_held(&one_, &armour, h->which, &mesh, own);
            Hangs held = {0}; SharesList *along = NULL; size_t many = 0;
            if (rows.n && (h->by == BY_GROWN || h->by == BY_WHOLE)) { along = mem_grow(&one_, NULL, &many, rows.n, sizeof *along); for (size_t i = 0; i < rows.n; i++) along[i] = serpent_along(&one_, &f, rows.p[i], here); }
            for (size_t i = 0; i < own.n; i++) {
                Shares had = {0}, s = {0};
                if (garment) had = AT(w, i);
                else if (h->by == BY_BONE) PUSH(&one_, had, ((Share){(uint16_t)h->bone, 1.f}));
                else if (h->by == BY_FOUND) { const Hang *y = &AT(by_found, own.p[i]); for (int c = 0; c < HANGS; c++) if (y->c[c].by > 0.f) PUSH(&one_, had, y->c[c]); }
                else if (h->by == BY_SAID) had = said_at(&one_, &mesh, own.p[i], f.joints.n);
                else if (h->by == BY_HEAD) {
                    // The head's, and under the jaw more and more its neck's.
                    float x = withinf((here.p[i].c[2] - h->low) / (AT(g, h->bone).t.c[2] - h->low), 0.f, 1.f); size_t neck = AT(f.joints, h->bone).parent;
                    x = neck == NO_BONE ? 1.f : x * x * (3.f - 2.f * x);
                    if (x > 0.f) PUSH(&one_, had, ((Share){(uint16_t)h->bone, x}));
                    if (x < 1.f) PUSH(&one_, had, ((Share){(uint16_t)neck, 1.f - x}));
                }
                else if (h->by == BY_WHOLE) { Hang y = fig_person_held(&one_, person, here.p[i]); for (int c = 0; c < HANGS; c++) if (y.c[c].by > 0.f) PUSH(&one_, had, y.c[c]); }
                else had = h->by == BY_SEAT ? AT(seat, 0) : AT(w, i);
                if (along) row_held(&one_, &rows, along, i, &had);
                // What is wound round one leg goes with that, though the other's skin may be nearer where they touch.
                for (size_t c = 0; h->side && c < had.n; c++) had.p[c].bone = (uint16_t)of_side(&f, had.p[c].bone, h->side);
                for (size_t c = 0; h->side && c < had.n; c++) for (size_t k_ = 0; k_ < c; k_++) if (had.p[k_].bone == had.p[c].bone) { had.p[k_].by += had.p[c].by; had.p[c].by = 0.f; }
                for (size_t c = 0; c < had.n; c++) if (had.p[c].by > 0.004f) PUSH(&one_, s, had.p[c]);
                PUSH(&one_, held, rig_hang_on(dress_few(&one_, s, 4, back), 4));
            }
            if (k >= first && AT(garb.swing, k - first)) {
                const Mesh one = alone(&one_, &mesh, own, here); const char *bad = NULL; const GarbHolder by = {h->by == BY_BONE ? GARB_BONE : GARB_OTHER, h->by == BY_BONE ? h->bone : 0};
                if (!fig_garb_sways(&garb, m, &f, g, &mesh, skin, part, side, hung, k, &one, by, &bad)) { mem_close(&one_); return told(at, r->parts.p[k - first].part.span, why, bad); }
            }
            for (size_t i = 0; i < own.n; i++) AT(skin, own.p[i]) = held.p[i];
            mem_close(&one_);
            hung.p[k] = 1;
        }
        fig_garb_whole(&garb, m, &mesh, &skin, part, side, of);
        // What is cut from the skin lies pressed under a plate strapped over it.
        Flags pressed = {0}, cut = {0};
        if (armour.n) {
            Ats after = {0};
            for (size_t k = 0; k < holders.n; k++) PUSH(m, cut, holders.p[k].by == BY_SKIN);
            const Ats by = fig_garb_after(&garb, m, cut);
            for (size_t v = 0; v < of.n; v++) PUSH(m, after, AT(by, of.p[v]));
            pressed = fig_plate_pressed(m, r, &armour, &f, &mesh, &skin, after, n->threads);
        }
        // ---- what is covered
        size_t was = faces_of(&f.mesh);
        SIZED(m, covered, was + faces_of(&mesh));
        FILL(covered, 0);
        for (size_t t = 0; pressed.n && t < faces_of(&mesh); t++) { bool all = true; for (uint32_t c = mesh.from.p[t]; c < mesh.from.p[t + 1]; c++) all &= AT(pressed, AT(mesh.corners, c)) != 0; if (all) covered.p[was + t] = UINT32_MAX; }
        // Bones that stand for a body's flesh (call/bones.c): all of that is left out, now that what is worn was fitted to it.
        if (fleshless(r)) for (size_t t = 0; t < part.n; t++) if (AT(holders, AT(part, t)).by == BY_WHOLE) covered.p[was + t] = UINT32_MAX;
        fig_garb_hides(&garb, m, &f, g, &mesh, skin, part, side, &covered);
        for (size_t i = 0; i < r->parts.n; i++) {
            if (!r->parts.p[i].hide || AT(garb.worn, i)) continue;
            Tri3s tris = {0}; Flags on = {0}, gone = {0}; bool any = false; uint32_t k = (uint32_t)(first + i);
            Mem own, *m = &own;
            mem_open(&own);
            for (size_t t = 0; t < faces_of(&mesh); t++) {
                const uint32_t *v = &AT(mesh.corners, mesh.from.p[t]); HeldBy by = AT(holders, AT(part, t)).by;
                if (part.p[t] == k) PUSH(m, tris, ((Tri3){{AT(mesh.at, v[0]), AT(mesh.at, v[1]), AT(mesh.at, v[2])}}));
                PUSH(m, on, part.p[t] != k && (by == BY_SKIN || by == BY_WHOLE || by == BY_GROWN || by == BY_HEAD || fig_garb_worn(&garb, part.p[t])));
            }
            Bvh tree = bvh_new(m, tris, n->threads);
            inside(m, &f.mesh, &tree, (Flags){0}, &gone);
            inside(m, &mesh, &tree, on, &gone);
            for (size_t t = 0; t < gone.n; t++) if (gone.p[t]) { AT(covered, t) = k + 1; any = true; }
            mem_close(&own);
            if (!any) return told(at, r->parts.p[i].part.span, why, "hide= leaves out what is inside a closed solid, and nothing is inside this one");
        }
        fig_garb_tails(&garb, m, &f, &mesh, skin, part, &covered);
        FigWorns clad = {0};
        for (size_t i = 0; i < garb.worn.n; i++) if (garb.worn.p[i]) PUSH(m, clad, ((FigWorn){first + i, i, garb.worn.p[i]->t, r->parts.p[i].hide, fig_trousers(&r->parts.p[i].part.shape)}));
        fig_shod(m, &fits, clad, &f, &mesh, &skin, part, (uint32_t)shod, &covered, n->threads);
        fig_plate_hides(m, r, &armour, &f, &mesh, skin, part, side, fig_garb_below(&garb, m, holders.n), fig_garb_turned(&garb, m, &mesh, part), &covered, n->threads);
        if (person) { fig_person_finish(m, person, &mesh, part); f.morphs = fig_person_morphs(m, person, &mesh, of); }
        for (size_t k = first; k < holders.n; k++) if (holders.p[k].by == BY_LINE) { const RSerpentPiece *p = serpent_of(&r->parts.p[holders.p[k].which].part.shape); if (p) serpent_shapes(m, &p->of, mesh.at, of, (uint32_t)k, &f.morphs); }
        size_t kept = 0;
        for (size_t i = 0; i < mesh.layers.n; i++) if (stays(mesh.layers.p[i].name)) mesh.layers.p[kept++] = mesh.layers.p[i];
        mesh.layers.n = kept;
        fig_garb_marks(&garb, m, &f, &mesh, part, side, holders.n);
        fig_plate_marks(m, &armour, &mesh, part);
        if (garb.sways.n) {
            Data d = {.kind = OF_U32};
            for (size_t t = 0; t < part.n; t++) PUSH(m, d.u32, part.p[t] < garb.sway.n ? garb.sway.p[part.p[t]] : 0);
            if (!mesh_set(m, &mesh, "swing", BY_FACE, &d)) give_up("a layer of another length");
            f.sways = garb.sways;
        }
        // ---- onto what was there
        // The body itself is of its own materials, unless it has one.
        bool own_mat = false;
        for (size_t i = 0; i < lumps.n; i++) own_mat |= lumps.p[i].mat != UINT32_MAX;
        f.parts = (Words){0};
        for (size_t k = 0; k < holders.n; k++) PUSH(m, f.parts, k >= first ? fig_word(m, r->parts.p[k - first].part.mat) : holders.p[k].by == BY_PLATE ? fig_word(m, r->plates.p[holders.p[k].which].name) : holders.p[k].by == BY_FIT ? fits.on.p[holders.p[k].which].name : k >= f.dress && k - f.dress < r->clothes.n ? fig_word(m, r->clothes.p[k - f.dress].mat) : k >= f.dress + r->clothes.n && k - f.dress - r->clothes.n < r->panels.n ? fig_word(m, r->panels.p[k - f.dress - r->clothes.n].name) : holders.p[k].by == BY_GROWN && !own_mat && mats.names.n ? mats.names.p[0] : "");
        if (!was) {
            f.mesh = mesh;
            f.skin = skin;
            f.mats = mats.names;
            f.look = (FileLook){0};
            for (size_t i = 0; i < f.mats.n; i++) PUSH(m, f.look.materials, fig_plain(m, f.mats.p[i]));
        } else {
            const Layer *c = mesh_layer(&f.mesh, "color"); Ids own = layer_of(&mesh, "mat"), now = {0}; Data d = {.kind = OF_RGBA8};
            if (!c || c->data.kind != OF_RGBA8) {
                // A viewer multiplies a file's own materials by this: white leaves them as they were.
                d.rgba = (Rgbas){0};
                SIZED(m, d.rgba, f.mesh.corners.n);
                FILL(d.rgba, ((Rgba){{255, 255, 255, 255}}));
                mesh_set(m, &f.mesh, "color", BY_CORNER, &d);
            }
            Ids slots = {0};
            for (size_t i = 0; i < mats.names.n; i++) {
                size_t s = 0;
                while (s < f.mats.n && strcmp(f.mats.p[s], mats.names.p[i])) s++;
                if (s == f.mats.n) { PUSH(m, f.mats, mats.names.p[i]); if (f.look.materials.n + 1 == f.mats.n) PUSH(m, f.look.materials, fig_plain(m, mats.names.p[i])); }
                PUSH(m, slots, (uint32_t)s);
            }
            for (size_t t = 0; t < own.n; t++) PUSH(m, now, AT(slots, own.p[t]));
            d = (Data){.kind = OF_U32};
            d.u32 = now;
            if (!mesh_set(m, &mesh, "mat", BY_FACE, &d)) give_up("a layer of another length");
            Mesh whole_ = mesh_copy(m, &f.mesh);
            // The file's own body is a part too, after all that was put on it: as none it was taken for the first of those.
            PUSH(m, f.parts, "");
            fig_all(m, &whole_, "part", (uint32_t)holders.n);
            mesh_add(m, &whole_, &mesh);
            f.mesh = whole_;
            for (size_t v = 0; v < skin.n; v++) PUSH(m, f.skin, skin.p[v]);
        }
        // Points as its faces come to them and none without a face, whether any is covered or not.
        bool any = false; size_t loose = f.loose; Flags keep = {0};
        for (size_t t = 0; t < covered.n; t++) { any |= covered.p[t] != 0; PUSH(m, keep, !covered.p[t]); }
        if (any) f.hid = fig_garb_hid(m, &f.mesh, covered);
        f = fig_with(m, &f, keep);
        f.loose = any ? 0 : loose;
    }
    STEP_DONE();
    if (!fig_garb_fine(&garb, m, &mats.names, &fits.fine, at, why)) return false;
    for (size_t i = 0; i < fits.fine.n; i++) {
        FinePart x = fits.fine.p[i]; size_t s = 0, cap = 0; const char *mat = AT(mats.names, x.slot); Mesh *own;
        while (s < f.mats.n && strcmp(f.mats.p[s], mat)) s++;
        if (s == f.mats.n) continue;
        own = mem_grow(m, NULL, &cap, 1, sizeof *own);
        *own = fig_lent(m, x.mesh);
        fig_all(m, own, "part", x.part);
        fig_all(m, own, "mat", (uint32_t)s);
        fig_box_uv(m, own);
        PUSH(m, f.fine, ((FinePart){x.part, (uint32_t)s, own}));
    }
    fig_spare_fine(m, &whole, &mats.names, &f, r->done ? r->done->sharp : 60., n->hollows, n->threads);
    if (!fig_grafts(m, &f, r, n, at, why)) return false;
    if (r->mimic) {
        const RMimicRecipe *x = r->mimic; MimicAsk ask = {.ball = fig_word(m, x->mat), .teeth = !x->bare}; Flags keep = {0};
        *at = x->span;
        for (size_t i = 0; i < x->said.n; i++) { V3s l = {0}; for (size_t k = 0; k < x->said.p[i].at.n; k++) { const D3 *p = &x->said.p[i].at.p[k]; PUSH(m, l, v3((float)p->c[0], (float)p->c[1], (float)p->c[2])); } PUSH(m, ask.said, ((MimicSaid){fig_word(m, x->said.p[i].name), l})); }
        for (size_t i = 0; i < x->much.n; i++) PUSH(m, ask.much, ((MimicMuch){fig_word(m, x->much.p[i].shape), (float)x->much.p[i].by}));
        if (!mimic_make(m, n->lore(n->of), &ask, &f, n->threads, why)) return false;
        for (size_t t = 0; t < faces_of(&f.mesh); t++) PUSH(m, keep, 1);
        f = fig_with(m, &f, keep);
    }
    // ---- face shapes
    for (size_t i = 0; i < r->faces.n; i++) {
        const RFaceShape *s = &r->faces.p[i]; MoveList moves = {0}; V3s mid = {0};
        *at = s->span;
        for (size_t k = 0; k < s->pulls.n; k++) { V3 c; if (!fig_spot(m, &f, g, n->near, &s->pulls.p[k].a, &c, why)) return false; PUSH(m, mid, c); }
        for (size_t v = 0; v < f.mesh.at.n; v++) {
            V3 d = v3(0.f, 0.f, 0.f);
            for (size_t k = 0; k < mid.n; k++) { const D3 *by = &s->pulls.p[k].c; float x = leastf(len(sub(f.mesh.at.p[v], mid.p[k])) / (float)s->pulls.p[k].b, 1.f); x = 1.f - x * x; d = add(d, mul(v3((float)by->c[0], (float)by->c[1], (float)by->c[2]), x * x)); }
            if (fabsf(d.c[0]) > 1e-6f || fabsf(d.c[1]) > 1e-6f || fabsf(d.c[2]) > 1e-6f) PUSH(m, moves, ((Move){(uint32_t)v, d}));
        }
        if (!moves.n) return told(at, s->span, why, rig_words(m, "%s moves nothing: no skin within its reach", fig_word(m, s->name)));
        PUSH(m, f.morphs, ((Morph){fig_word(m, s->name), moves}));
    }
    if (r->human) { f.stoop = (float)within((r->human->age - 50.) / 30., 0., 1.2); fig_girth(m, &f, r->human->weight >= 0.9 || r->human->fat.n); }
    *at = r->span;
    if (r->eyes.is && !r->mimic && !fig_eyes(m, &f, fig_word(m, r->eyes.v), why)) return false;
    if (!fig_holds_on(m, &f, r, n, at, why)) return false;
    // Last, so nothing above need know of them.
    caught_up(m, &f);
    if (r->twist) { *at = r->twist->span; if (!rig_add_helpers(m, &f, (Twist){r->twist->count, r->twist->bend, r->twist->fingers, fig_boned_bends(m, found)}, r->human && fig_moulded(r->human) ? 0.15f : 0.38f, n->threads, why)) return false; }
    fig_plate_stiff(m, r, &f);
    if (r->human && r->human->arms_alone && !fig_arms_alone(m, &f, why)) return false;
    *out = f;
    return true;
#undef STEP_DONE
}
bool fig_body(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *out, RSpan *at, const char **why) {
    Mem own;
    mem_open(&own);
    *out = (Figure){0};
    const bool ok = bodied(&own, r, n, out, at, why);
    MEM_KEEP(m, &own, MEM_ROOT(*out), MEM_ROOT(*why));
    return ok;
}
static bool filled(Mem *m, Bytes *to, const void *of) { return fig_body_keep(m, to, of); }
bool fig_body_once(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *out, RSpan *at, const char **why) {
    const FigShelf *l = n->ask ? n->ask->shelf : NULL; Mem own; Bytes there;
    if (r->opens.n) {
        // What was taken off it and put to it comes last, so that the body itself is made once however it is worked on.
        RFigureRecipe whole = *r;
        whole.opens = (ROpenSteps){0};
        return fig_body_once(m, &whole, n, out, at, why) && open_steps(m, r, n, out, NULL, at, why);
    }
    if (r->folk) { *at = r->span; if (n->ask && n->ask->folk) return n->ask->folk(n->ask->of, m, r, out, NULL, NULL, NULL, why); *why = FIG_LATER "folk.crowd() here"; return false; }
    if (!l) return fig_body(m, r, n, out, at, why);
    mem_open(&own);
    bool ok = l->had(n->ask->of, &own, r, "body", NULL, &there) && fig_body_kept(m, there.p, there.n, out);
    mem_close(&own);
    if (ok) { *at = r->span; return true; }
    const double begun = l->now();
    ok = fig_body(m, r, n, out, at, why);
    if (ok) l->keep(n->ask->of, r, "body", NULL, begun, filled, out);
    return ok;
}

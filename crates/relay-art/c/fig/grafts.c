// What grows out of a figure's skin or is cut into it, as src/rig/graft/mod.rs `add_to` is asked by make.rs: with the face its places are said on.
#include "stuff/said.h"
#include "graft/graft.h"
#include "hide/hide.h"
#include "call/figure.h"
#include "fig/people.h"
#include "fig/skin.h"

static HideFace seen(const RHumanFace *f, HideRims *rims) {
    HideFace o = {.at = f->at, .cm = f->cm, .eye = f->eye, .ball = f->ball, .lid = f->lid, .open = {f->open.c[0], f->open.c[1], f->open.c[2]}, .tilt = f->tilt, .mouth = {f->mouth.c[0], f->mouth.c[1]}, .lips = {f->lips.c[0], f->lips.c[1]},
        .nose = f->nose, .nose_wide = f->nose_wide, .cheek = f->cheek, .ear = f->ear, .ear_size = f->ear_size, .chin = f->chin, .brow = f->brow, .hinge = f->hinge, .jaw = f->jaw, .iris = f->iris};
    if (f->lines) { *rims = (HideRims){{f->lines->lids.c[0], f->lines->lids.c[1]}, {f->lines->red.c[0], f->lines->red.c[1]}, f->lines->line}; o.lines = rims; }
    return o;
}
#define KEPT(m, T, x) ({ size_t cap_ = 0; T *new_ = mem_grow(m, NULL, &cap_, 1, sizeof *new_); *new_ = (x); new_; })
const HideFace *fig_seen(Mem *m, const RFigureRecipe *r, const FigNeeds *n, const Figure *f) {
    RHumanFace is; V3 head; HideRims rims; HideFace own, out;
    if (!fig_face(m, r->human, n, &is, &head)) return NULL;
    own = seen(&is, &rims);
    if (own.lines) own.lines = KEPT(m, HideRims, rims);
    if (r->human) return KEPT(m, HideFace, own);
    return hide_guessed(m, f, &own, head, &out) ? KEPT(m, HideFace, out) : NULL;
}
/// A figure's bones as a recipe writes them, for places read off them (mount::bones).
#include "fig/say.h"
RBoneRecipes fig_bones(Mem *m, const Figure *f, Pose g) {
    RBoneRecipes o = {0};
    // What was hung on it since then has no place yet, and is no bone to put things on.
    for (size_t j = 0; j < f->joints.n && j < g.n; j++) {
        const Joint *x = &f->joints.p[j]; RBoneRecipe b = {.name = recipe_words(x->name), .at = {.is = SPOT_AT, .at = wide(AT(g, j).t)}};
        if (x->parent != NO_BONE) b.parent = (RTextOpt){true, recipe_words(AT(f->joints, x->parent).name)};
        PUSH(m, o, b);
        // Bones of our back that a body from elsewhere has not stand between those it has.
        for (size_t i = 0; f->also.n && x->parent != NO_BONE && (!strncmp(x->name, "spine_", 6) || !strncmp(x->name, "neck_", 5) || !strcmp(x->name, "head")) && i < f->also.n; i++) {
            const Alias *a = &f->also.p[i]; const V3 lo = AT(g, x->parent).t;
            if (strcmp(a->is, AT(f->joints, x->parent).name) || (strncmp(a->said, "spine_", 6) && strncmp(a->said, "neck_", 5))) continue;
            const RBoneRecipe last = o.p[o.n - 1];
            o.p[o.n - 1] = (RBoneRecipe){.name = recipe_words(a->said), .parent = last.parent, .at = {.is = SPOT_AT, .at = wide(lerp(lo, AT(g, j).t, a->along))}};
            PUSH(m, o, last);
            o.p[o.n - 1].parent = (RTextOpt){true, recipe_words(a->said)};
        }
    }
    return o;
}
bool fig_grafts(Mem *m, Figure *f, const RFigureRecipe *r, const FigNeeds *n, RSpan *at, const char **why) {
    if (!r->grafts.n) return true;
    RBoneRecipes bones = fig_bones(m, f, rig_stands(m, f)); CallRead read = {m, n->near, NULL}; PlaceAsk places = call_line_ask(&read, &bones);
    GraftAsk a = {.of = &r->grafts, .human = r->human || r->beast, .base = r->base != NULL, .places = &places, .threads = n->threads};
    a.fine = (r->grow && !r->grow->tris) || (r->human && r->human->tris >= FIG_FINE);
    if (graft_faces(&r->grafts)) a.face = fig_seen(m, r, n, f);
    return graft_add(m, f, &a, at, why);
}
PlaceAsk fig_places(Mem *m, const Figure *f, NearAsk near) {
    return call_line_ask(KEPT(m, CallRead, ((CallRead){m, near, NULL})), KEPT(m, RBoneRecipes, fig_bones(m, f, rig_stands(m, f))));
}

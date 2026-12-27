// What grows out of a figure's skin or is cut into it, as src/rig/graft/mod.rs `add_to` is asked by make.rs: with the face its places are said on.
#include "stuff/said.h"
#include "graft/graft.h"
#include "hide/hide.h"
#include "call/figure.h"
#include "fig/people.h"

static HideFace seen(const RHumanFace *f, HideRims *rims) {
    HideFace o = {.at = f->at, .cm = f->cm, .eye = f->eye, .ball = f->ball, .lid = f->lid, .open = {f->open.c[0], f->open.c[1], f->open.c[2]}, .tilt = f->tilt, .mouth = {f->mouth.c[0], f->mouth.c[1]}, .lips = {f->lips.c[0], f->lips.c[1]},
        .nose = f->nose, .nose_wide = f->nose_wide, .cheek = f->cheek, .ear = f->ear, .ear_size = f->ear_size, .chin = f->chin, .brow = f->brow, .hinge = f->hinge, .jaw = f->jaw, .iris = f->iris};
    if (f->lines) { *rims = (HideRims){{f->lines->lids.c[0], f->lines->lids.c[1]}, {f->lines->red.c[0], f->lines->red.c[1]}, f->lines->line}; o.lines = rims; }
    return o;
}
/// A figure's bones as a recipe writes them, for places read off them (mount::bones).
#include "fig/say.h"
RBoneRecipes fig_bones(Mem *m, const Figure *f, Pose g) {
    RBoneRecipes o = {0};
    for (size_t j = 0; j < f->joints.n; j++) {
        const Joint *x = &f->joints.p[j]; RBoneRecipe b = {.name = recipe_words(x->name), .at = {.is = SPOT_AT, .at = wide(AT(g, j).t)}};
        if (x->parent != NO_BONE) b.parent = (RTextOpt){true, recipe_words(AT(f->joints, x->parent).name)};
        PUSH(m, o, b);
    }
    return o;
}
bool fig_grafts(Mem *m, Figure *f, const RFigureRecipe *r, const FigNeeds *n, RSpan *at, const char **why) {
    if (!r->grafts.n) return true;
    RBoneRecipes bones = fig_bones(m, f, rig_stands(m, f)); CallRead read = {m, n->near, NULL}; PlaceAsk places = call_line_ask(&read, &bones);
    GraftAsk a = {.of = &r->grafts, .human = r->human != NULL, .base = r->base != NULL, .places = &places, .threads = n->threads};
    a.fine = (r->grow && !r->grow->tris) || (r->human && r->human->tris >= FIG_FINE);
    HideFace face, own; HideRims rims; RHumanFace is; V3 head;
    if (graft_faces(&r->grafts) && fig_face(m, r->human, n, &is, &head)) {
        own = seen(&is, &rims);
        if (r->human) a.face = &own; else if (hide_guessed(m, f, &own, head, &face)) a.face = &face;
    }
    return graft_add(m, f, &a, at, why);
}

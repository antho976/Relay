// Panels and cords laid over what is worn: src/rig/make.rs, "panels and cords". By itself, as what c/over takes goes with cloth's words.
#include "fig/lay.h"
#include "fig/say.h"
#include "over/over.h"
#include <float.h>
#include "solid/hull.h"

typedef struct { Text name; Mesh mesh; size_t bone; } Solid;
LIST(Solid, Solids);
static bool solid_of(Mem *m, const RFigureRecipe *r, const FigNeeds *n, const Figure *f, Pose g, Text name, Solids *all, size_t *out, const char **why) {
    const RWorn *w = NULL; const char *is = fig_word(m, name); Mesh mesh; Tris tris = {0};
    for (size_t i = 0; i < all->n; i++) if (recipe_alike(all->p[i].name, name)) { *out = i; return true; }
    for (size_t i = 0; i < r->parts.n && !w; i++) if (recipe_alike(r->parts.p[i].part.mat, name)) w = &r->parts.p[i];
    if (!w) { *why = rig_words(m, "there is no part of %s to lie on: on= is the material of a solid added with bone=", is); return false; }
    if (!w->bone.is || recipe_is(w->bone.v, "body") || recipe_is(w->bone.v, "auto")) { *why = rig_words(m, "%s is not held by one bone: add it with bone=", is); return false; }
    RPart p = w->part;
    if (w->on) {
        V3 here;
        if (w->on->is == SPOT_ON && w->on->on.n && memchr(w->on->on.p, '@', w->on->on.n)) { *why = rig_words(m, "%s is mounted on a surface: on= is for a solid put at a bone", is); return false; }
        if (!fig_spot(m, f, g, n->near, w->on, &here, why)) return false;
        Xf put = xf_at(wide(here), d3(0., 0., 0.));
        p.xf = xf_after(&put, &p.xf);
    }
    if (!n->part(n->of, m, &p, f->name, 0, 0, 0, &mesh, why)) return false;
    mesh = mesh_triangulate(m, &mesh);
    for (size_t t = 0; t < faces_of(&mesh); t++) { const uint32_t *v = &AT(mesh.corners, mesh.from.p[t]); PUSH(m, tris, ((Tri){{v[0], v[1], v[2]}})); }
    Solid s = {name, mesh_of_tris(m, mesh.at, tris), fig_bone(m, f, n->near, fig_word(m, w->bone.v), why)};
    if (s.bone == NO_BONE) return false;
    *out = all->n;
    PUSH(m, *all, s);
    return true;
}
/// The hull of what one bone holds, for what is wound tight over it. False: it holds nothing one can wind round.
static bool hull_over(Mem *m, const Figure *under, size_t bone, unsigned threads, Mesh *out) {
    V3s at = {0}; Hull hull;
    for (size_t v = 0; v < under->skin.n && v < under->mesh.at.n; v++) if (under->skin.p[v].c[0].bone == bone) PUSH(m, at, under->mesh.at.p[v]);
    // One point for each centimetre and a half: a strip takes the faces it lies on, and those of a head are a hundred thousand for a few turns.
    V3s few = {0}; V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t v = 0; v < at.n; v++) { lo = lower(lo, at.p[v]); hi = upper(hi, at.p[v]); }
    const float across = len(sub(hi, lo)) * 0.045f;
    for (size_t v = 0; v < at.n; v++) {
        bool is = true;
        for (size_t k = 0; is && k < few.n; k++) is = len(sub(few.p[k], at.p[v])) > across;
        if (is) PUSH(m, few, at.p[v]);
    }
    if (few.n < 4 || !hull_sound(m, few, &hull)) return false;
    // Of long triangles, on which an edge would run in steps: each is cut in four.
    {
        V3s p = {0}; Tris t = {0};
        for (size_t i = 0; i < hull.tris.n; i++) {
            V3 c[6]; uint32_t v = (uint32_t)p.n;
            for (int j = 0; j < 3; j++) c[j] = AT(hull.at, hull.tris.p[i].v[j]);
            for (int j = 0; j < 3; j++) c[3 + j] = mul(add(c[j], c[(j + 1) % 3]), 0.5f);
            for (int j = 0; j < 6; j++) PUSH(m, p, c[j]);
            PUSH(m, t, ((Tri){{v, v + 3, v + 5}})); PUSH(m, t, ((Tri){{v + 3, v + 1, v + 4}})); PUSH(m, t, ((Tri){{v + 5, v + 4, v + 2}})); PUSH(m, t, ((Tri){{v + 3, v + 4, v + 5}}));
        }
        hull = (Hull){p, t};
    }
    const Mesh loose = mesh_of_tris(m, hull.at, hull.tris);
    *out = mesh_weld(m, &loose, 1e-6f, threads);
    return true;
}
/// 'l' or 'r', by how a bone is called; 0 for one in the middle.
char fig_side(const char *bone) { const size_t n = strlen(bone); return n > 2 && bone[n - 2] == '_' && (bone[n - 1] == 'l' || bone[n - 1] == 'r') ? bone[n - 1] : 0; }
/// The skin without what is the other side's: two thighs touch, and what is wound round one is not to hold the other.
static Mesh one_side(Mem *m, const Joints *joints, const Figure *under, char side) {
    Flags far = {0}; Tris t = {0}; const Mesh *of = &under->mesh; float way = 0.f;
    for (size_t v = 0; v < of->at.n; v++) if (v < under->skin.n && fig_side(AT(*joints, under->skin.p[v].c[0].bone).name) == side) way += of->at.p[v].c[0];
    for (size_t v = 0; v < of->at.n; v++) {
        const char is = v < under->skin.n ? fig_side(AT(*joints, under->skin.p[v].c[0].bone).name) : 0;
        PUSH(m, far, is ? is != side : of->at.p[v].c[0] * way < 0.f);
    }
    for (size_t f = 0; f < faces_of(of); f++) {
        const uint32_t *c = &AT(of->corners, of->from.p[f]);
        if (of->from.p[f + 1] - of->from.p[f] == 3 && !(AT(far, c[0]) | AT(far, c[1]) | AT(far, c[2]))) PUSH(m, t, ((Tri){{c[0], c[1], c[2]}}));
    }
    return mesh_of_tris(m, of->at, t);
}
bool fig_panels(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, Pose g, const Figure *under, FigSlot slot, FigMeshes *meshes, FigHolds *holds, RSpan *at, const char **why) {
    Solids solids = {0}; Ats on = {0}; size_t clothes = meshes->n - r->clothes.n, hulled = NO_BONE; Mesh hull = {0}, sided = {0}; bool round_it = false; char cut = 0;
    for (size_t i = 0; i < r->clothes.n; i++) PUSH(m, on, NO_BONE);
    for (size_t i = 0; i < r->panels.n; i++) {
        const RPanelRecipe *p = &r->panels.p[i]; const char *bad = NULL, *name = fig_word(m, p->name); size_t is = NO_BONE; Mesh mesh; const Mesh **below; size_t many = 0, cap = 0; const char beside = p->beside.is ? fig_side(fig_word(m, p->beside.v)) : 0;
        *at = p->span;
        if (!under) { *why = rig_words(m, "%s: a panel needs a body: human(), grown muscles or a base()", name); return false; }
        uint32_t own = slot.slot(slot.of, fig_word(m, p->mat)), trim = p->trim.is ? slot.slot(slot.of, fig_word(m, p->trim.v)) : own;
        if (p->on.is && !solid_of(m, r, n, f, g, p->on.v, &solids, &is, &bad)) { *why = strstr(bad, FIG_LATER) ? bad : rig_words(m, "%s: %s", name, bad); return false; }
        below = mem_grow(m, NULL, &cap, on.n + 1, sizeof *below);
        for (size_t k = 0; k < on.n; k++) if (on.p[k] == is && !(beside && k >= r->clothes.n && r->panels.p[k - r->clothes.n].beside.is && fig_side(fig_word(m, r->panels.p[k - r->clothes.n].beside.v)) != beside)) below[many++] = &AT(*meshes, clothes + k);
        const Mesh *lies = is == NO_BONE ? &under->mesh : &AT(solids, is).mesh;
        if (beside && is == NO_BONE) { if (cut != beside) { cut = beside; sided = one_side(m, &f->joints, under, beside); } lies = &sided; }
        if (p->over.is) {
            size_t bone = fig_bone(m, f, n->near, fig_word(m, p->over.v), &bad);
            if (bone == NO_BONE) { *why = rig_words(m, "%s: %s", name, bad); return false; }
            if (bone != hulled) { hulled = bone; round_it = hull_over(m, under, bone, n->threads, &hull); }
            if (!round_it) { *why = rig_words(m, "%s: %s holds no skin to wind it round", name, fig_word(m, p->over.v)); return false; }
            lies = &hull;
        }
        Mem laid;
        mem_open(&laid);
        bool ok = over_panel(&laid, p, lies, below, many, own, trim, n->threads, &mesh, &bad);
        if (ok && p->fewer.is) { const Mesh all = mesh; ok = fig_thinned(&laid, &all, (size_t)((double)faces_of(&all) * within(p->fewer.v, 0.02, 1.)) + 48, &mesh, &bad); }
        if (!ok) mesh = (Mesh){0};
        MEM_KEEP(m, &laid, MEM_ROOT(mesh), MEM_ROOT(bad));
        if (!ok) { *why = rig_words(m, "%s: %s", name, bad); return false; }
        fig_box_uv(m, &mesh);
        fig_all(m, &mesh, "part", (uint32_t)meshes->n);
        PUSH(m, *meshes, mesh);
        PUSH(m, *holds, p->over.is ? hulled : is == NO_BONE ? NO_BONE : solids.p[is].bone);
        PUSH(m, on, is);
    }
    return true;
}
// ---- the edge of mail
bool fig_ringed(Mem *m, const RGarment *c, size_t plates, Mesh *mesh, Mesh *fine) {
    Mesh rings;
    if (!over_mail(c, plates) || !over_rings(m, mesh, (float)c->out, &rings)) return false;
    mesh_add(m, mesh, &rings);
    // Its pictures are made with them.
    if (fine) { over_lit(m, &rings); mesh_add(m, fine, &rings); }
    return true;
}

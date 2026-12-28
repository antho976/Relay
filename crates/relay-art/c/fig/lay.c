// Panels and cords laid over what is worn: src/rig/make.rs, "panels and cords". By itself, as what c/over takes goes with cloth's words.
#include "fig/lay.h"
#include "fig/say.h"
#include "over/over.h"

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
bool fig_panels(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, Pose g, const Figure *under, FigSlot slot, FigMeshes *meshes, FigHolds *holds, RSpan *at, const char **why) {
    Solids solids = {0}; Ats on = {0}; size_t clothes = meshes->n - r->clothes.n;
    for (size_t i = 0; i < r->clothes.n; i++) PUSH(m, on, NO_BONE);
    for (size_t i = 0; i < r->panels.n; i++) {
        const RPanelRecipe *p = &r->panels.p[i]; const char *bad = NULL, *name = fig_word(m, p->name); size_t is = NO_BONE; Mesh mesh; const Mesh **below; size_t many = 0, cap = 0;
        *at = p->span;
        if (!under) { *why = rig_words(m, "%s: a panel needs a body: human(), grown muscles or a base()", name); return false; }
        uint32_t own = slot.slot(slot.of, fig_word(m, p->mat)), trim = p->trim.is ? slot.slot(slot.of, fig_word(m, p->trim.v)) : own;
        if (p->on.is && !solid_of(m, r, n, f, g, p->on.v, &solids, &is, &bad)) { *why = strstr(bad, FIG_LATER) ? bad : rig_words(m, "%s: %s", name, bad); return false; }
        below = mem_grow(m, NULL, &cap, on.n + 1, sizeof *below);
        for (size_t k = 0; k < on.n; k++) if (on.p[k] == is) below[many++] = &AT(*meshes, clothes + k);
        Mem laid;
        mem_open(&laid);
        const bool ok = over_panel(&laid, p, is == NO_BONE ? &under->mesh : &AT(solids, is).mesh, below, many, own, trim, n->threads, &mesh, &bad);
        if (!ok) mesh = (Mesh){0};
        MEM_KEEP(m, &laid, MEM_ROOT(mesh), MEM_ROOT(bad));
        if (!ok) { *why = rig_words(m, "%s: %s", name, bad); return false; }
        fig_box_uv(m, &mesh);
        fig_all(m, &mesh, "part", (uint32_t)meshes->n);
        PUSH(m, *meshes, mesh);
        PUSH(m, *holds, is == NO_BONE ? NO_BONE : solids.p[is].bone);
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

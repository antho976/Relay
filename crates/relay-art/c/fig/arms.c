// The arms of a body alone, for one that is seen through its own eyes: `human(without="body")`. All of it was made and dressed first, so sleeves, gloves
// and what its hands hold are there as they would be on the whole body; its bones all stay, and every clip fits.
#include "fig/fig.h"
#include "fig/body.h"
#include "fig/garb.h"
#include "human/map.h"
#include "motion/move.h"

typedef struct { uint32_t a, b, corner, face; } Rim;                        // an edge of what stays, as its face goes along it
LIST(Rim, Rims);
/// Where it was cut it is shut again, or one would see into it: a middle to each rim, and a face to each edge.
static void shut(Mem *m, Figure *f, Flags keep, const Words names) {
    const Mesh *mesh = &f->mesh; Map3 gone = {0}; Rims rims = {0};
    #define AROUND(t) for (uint32_t c = mesh->from.p[t], end = mesh->from.p[t + 1], n = mesh->from.p[t] + 1 < end ? c + 1 : c; c < end; c++, n = c + 1 < end ? c + 1 : mesh->from.p[t])
    for (size_t t = 0; t < faces_of(mesh); t++) if (!AT(keep, t)) AROUND(t) map_set(m, &gone, AT(mesh->corners, c), AT(mesh->corners, n), 0, 1);
    for (size_t t = 0; t < faces_of(mesh); t++) if (AT(keep, t)) AROUND(t) {
        const uint32_t a = AT(mesh->corners, c), b = AT(mesh->corners, n);
        if (map_get(&gone, b, a, 0) != UINT32_MAX) PUSH(m, rims, ((Rim){a, b, c, (uint32_t)t}));
    }
    #undef AROUND
    // Those that hang together are one rim.
    Ids of = {0}, middle = {0}; V3s sum = {0}; Ids many = {0};
    SIZED(m, of, mesh->at.n);
    for (size_t v = 0; v < of.n; v++) of.p[v] = (uint32_t)v;
    #define ROOT(v) ({ uint32_t r_ = (v); while (AT(of, r_) != r_) r_ = AT(of, r_); r_; })
    for (size_t i = 0; i < rims.n; i++) { const uint32_t a = ROOT(rims.p[i].a), b = ROOT(rims.p[i].b); if (a != b) AT(of, a > b ? a : b) = a > b ? b : a; }
    SIZED(m, middle, mesh->at.n); FILL(middle, UINT32_MAX);
    Mesh cap = {0}; Hangs hang = {0}; Ids points = {0}, faces = {0}, corners = {0};     // the last: what of the skin each of its is like
    PUSH(m, cap.from, 0);
    for (size_t i = 0; i < rims.n; i++) {
        const uint32_t r = ROOT(rims.p[i].a);
        if (AT(middle, r) == UINT32_MAX) {
            const Hang *near = &AT(f->skin, rims.p[i].a); size_t bone = near->c[0].bone;
            while (bone != NO_BONE && !starts_with(AT(names, bone), "upperarm")) bone = f->joints.p[bone].parent;
            AT(middle, r) = (uint32_t)sum.n;
            PUSH(m, sum, v3(0.f, 0.f, 0.f)); PUSH(m, many, 0);
            Hang h = *near;
            if (bone != NO_BONE) { for (int c = 0; c < HANGS; c++) h.c[c].by = 0.f; h.c[0].bone = (__typeof__(h.c[0].bone))bone; h.c[0].by = 1.f; }
            PUSH(m, hang, h); PUSH(m, points, rims.p[i].a);
        }
        AT(sum, AT(middle, r)) = add(AT(sum, AT(middle, r)), AT(mesh->at, rims.p[i].a));
        AT(many, AT(middle, r))++;
    }
    for (size_t i = 0; i < sum.n; i++) PUSH(m, cap.at, mul(sum.p[i], 1.f / (float)many.p[i]));
    for (size_t i = 0; i < rims.n; i++) {
        const Rim *e = &rims.p[i]; const uint32_t at = (uint32_t)cap.at.n;
        PUSH(m, cap.at, AT(mesh->at, e->a)); PUSH(m, cap.at, AT(mesh->at, e->b));
        PUSH(m, hang, AT(f->skin, e->a)); PUSH(m, hang, AT(f->skin, e->b)); PUSH(m, points, e->a); PUSH(m, points, e->b);
        PUSH(m, faces, e->face); for (int c = 0; c < 3; c++) PUSH(m, corners, e->corner);
        PUSH(m, cap.corners, at + 1); PUSH(m, cap.corners, at); PUSH(m, cap.corners, AT(middle, ROOT(e->a)));
        PUSH(m, cap.from, (uint32_t)cap.corners.n);
    }
    #undef ROOT
    cap.layers = layers_pick(m, mesh, points, faces, corners);
    Layer *l = mesh_layer(&cap, "normal");
    if (l && l->by == BY_CORNER && l->data.kind == OF_V3) for (size_t i = 0; i < rims.n; i++) {
        const uint32_t *v = &AT(cap.corners, i * 3); const V3 p = AT(cap.at, v[0]), n = unit(cross(sub(AT(cap.at, v[1]), p), sub(AT(cap.at, v[2]), p)));
        for (size_t c = 0; c < 3; c++) AT(l->data.v3, i * 3 + c) = n;
    }
    *f = fig_with(m, f, keep);
    if (!rims.n) return;
    Mesh all = mesh_copy(m, &f->mesh);
    mesh_add(m, &all, &cap);
    f->mesh = all;
    Hangs skin = {0};
    for (size_t v = 0; v < f->skin.n; v++) PUSH(m, skin, f->skin.p[v]);
    for (size_t v = 0; v < hang.n; v++) PUSH(m, skin, hang.p[v]);
    f->skin = skin;
}

bool fig_arms_alone(Mem *m, Figure *f, const char **why) {
    const Words names = moved_plains(m, f);
    Flags arm = {0}, keep = {0}; Ids gone = {0}; bool any = false, less = false;
    for (size_t j = 0; j < names.n; j++) { const size_t up = f->joints.p[j].parent; PUSH(m, arm, starts_with(names.p[j], "upperarm") || (up != NO_BONE && AT(arm, up))); }
    for (size_t t = 0; t < faces_of(&f->mesh); t++) {
        bool on = true;
        for (uint32_t c = f->mesh.from.p[t]; on && c < f->mesh.from.p[t + 1]; c++) {
            const Hang *h = &AT(f->skin, AT(f->mesh.corners, c)); float by = 0.f;
            for (int i = 0; i < HANGS; i++) if (h->c[i].by > 0.f && AT(arm, h->c[i].bone)) by += h->c[i].by;
            on = by >= 0.5f;
        }
        PUSH(m, keep, on); PUSH(m, gone, on ? 0 : UINT32_MAX);
        any |= on; less |= !on;
    }
    if (!any) { *why = "human(without=\"body\") leaves the arms, and this one has none"; return false; }
    if (!less) return true;
    const RigHids hid = fig_garb_hid(m, &f->mesh, gone); RigHids all = {0};
    for (size_t i = 0; i < f->hid.n; i++) PUSH(m, all, f->hid.p[i]);
    for (size_t i = 0; i < hid.n; i++) PUSH(m, all, hid.p[i]);
    shut(m, f, keep, names);
    f->hid = all;
    Morphs moves = {0};
    for (size_t i = 0; i < f->morphs.n; i++) if (f->morphs.p[i].moves.n) PUSH(m, moves, f->morphs.p[i]);
    f->morphs = moves;
    return true;
}

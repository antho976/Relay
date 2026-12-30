// A body made whole, put into a figure as its other parts are, and the eyes of one that has none: src/rig/human/figure.rs and the `add_eyes`
// of src/rig/face.rs in C.
#include "human/human.h"
#include "solid/solid.h"

HumanMores whole_mores(Mem *m, const Figure *f, Lumps lumps, Words mats) {
    HumanMores out = {0};
    for (size_t i = 0; i < lumps.n && i < mats.n; i++) {
        const Lump *l = &AT(lumps, i);
        HumanMore x = {.bone = AT(f->joints, l->bone).name, .melt = l->melt, .mat = AT(mats, i), .hollow = l->hollow, .at = l->form.a};
        if (l->form.is == FORM_BAR) {
            x.is_bar = true;
            x.bar[0] = l->form.a;
            x.bar[1] = l->form.b;
            x.r = v3(l->form.ra, l->form.rb, 0.f);
            for (int k = 0; k < 3; k++) x.turn[k].c[k] = 1.f;
        } else { x.r = l->form.b; copy(x.turn, l->form.turn, sizeof x.turn); }
        PUSH(m, out, x);
    }
    return out;
}
static void set_f32(Mem *m, Mesh *mesh, const char *name, By by, Floats v) { Data d = {.kind = OF_F32}; d.f32 = v; if (!mesh_set(m, mesh, name, by, &d)) give_up("a layer of another length"); }
bool whole_body(Mem *m, const Human *made, const Figure *f, SlotAsk slot, WholeBody *out, const char **why) {
    *out = (WholeBody){.human = made};
    for (size_t i = 0; i < made->names.n; i++) {
        size_t j = rig_joint(f, AT(made->names, i));
        if (j == NO_BONE) { *why = rig_words(m, "the body needs its bone %s", AT(made->names, i)); return false; }
        PUSH(m, out->bones, (uint16_t)j);
    }
    for (size_t i = 0; i < made->parts.n; i++) {
        const HumanGroup *g = &AT(made->parts, i);
        Mesh x = mesh_of_tris(m, g->at, g->tris);
        solid_box_uv(m, &x, 0, 1., (D2){{0., 0.}});
        if (g->uv.n) {
            Data on = {.kind = OF_V2};
            on.v2 = (V2s){0};
            for (size_t t = 0; t < g->tris.n; t++) for (int k = 0; k < 3; k++) PUSH(m, on.v2, AT(g->uv, AT(g->tris, t).v[k]));
            if (!mesh_set(m, &x, "uv", BY_CORNER, &on)) give_up("a layer of another length");
        }
        size_t n = faces_of(&x);
        Data mat = {.kind = OF_U32};
        mat.u32 = (Ids){0};
        for (size_t t = 0; t < g->mats.n; t++) PUSH(m, mat.u32, slot.slot(slot.of, AT(g->mats, t)));
        if (!mesh_set(m, &x, "mat", BY_FACE, &mat)) give_up("a layer of another length");
        for (int k = 0; k < 2; k++) { Floats none = {0}; SIZED(m, none, n); FILL(none, 0.f); set_f32(m, &x, k ? "rand" : "wear", BY_FACE, none); }
        PUSH(m, out->meshes, x);
    }
    out->at = whole_found(m, made->parts);
    return true;
}
static const HumanGroup *group_of(const WholeBody *w, V3 p, size_t *v) {
    const Edge *e = whole_find(&w->at, p);
    if (!e) return NULL;
    *v = e->v[1];
    return &AT(w->human->parts, e->v[0]);
}
Hang whole_held(Mem *m, const WholeBody *w, V3 p) {
    Shares own = {0};
    size_t v;
    const HumanGroup *g = group_of(w, p, &v);
    if (g) for (size_t i = 0; i < AT(g->hang, v).n; i++) { Share s = AT(AT(g->hang, v), i); if (s.by > 0.004f) PUSH(m, own, ((Share){(uint16_t)AT(w->bones, s.bone), s.by})); }
    return rig_hang_on(own, 4);
}
void whole_finish(Mem *m, const WholeBody *w, Mesh *mesh, Ids part) {
    const Layer *l = mesh_layer(mesh, "normal");
    if (!l || l->data.kind != OF_V3) return;
    Data n = {.kind = OF_V3};
    n.v3 = (V3s){0};
    SIZED(m, n.v3, l->data.v3.n);
    copy(n.v3.p, l->data.v3.p, n.v3.n * sizeof *n.v3.p);
    size_t v;
    for (size_t c = 0; c < n.v3.n; c++) {
        if (AT(part, c / 3) >= w->human->parts.n) continue;
        const HumanGroup *g = group_of(w, AT(mesh->at, AT(mesh->corners, c)), &v);
        if (!g) continue;
        V3 u = AT(g->up, v);
        if (u.c[0] != 0.f || u.c[1] != 0.f || u.c[2] != 0.f) AT(n.v3, c) = u;
    }
    if (!mesh_set(m, mesh, "normal", BY_CORNER, &n)) give_up("a layer of another length");
    // Where each point of a face is on the usual one: its paint goes by that.
    bool any = false;
    for (size_t i = 0; i < w->human->parts.n; i++) any |= AT(w->human->parts, i).still.n > 0;
    if (!any) return;
    static const char *const LAYERS[6] = {"mark:face.x", "mark:face.y", "mark:face.z", "mark:face.lip", "mark:face.lid", "mark:face.ear"};
    static const Six OFF = {{0.f, 0.f, -20.f, 3.f, 3.f, 0.f}};
    Sixes still = {0};
    SIZED(m, still, mesh->at.n);
    for (size_t i = 0; i < still.n; i++) { const HumanGroup *g = group_of(w, AT(mesh->at, i), &v); AT(still, i) = g && v < g->still.n ? AT(g->still, v) : OFF; }
    for (int k = 0; k < 6; k++) {
        Floats one = {0};
        SIZED(m, one, still.n);
        for (size_t i = 0; i < still.n; i++) AT(one, i) = AT(still, i).c[k];
        set_f32(m, mesh, LAYERS[k], BY_POINT, one);
    }
}
Morphs whole_morphs(Mem *m, const WholeBody *w, const Mesh *mesh, Ids part) {
    Morphs out = {0};
    if (!w->human->parts.n) return out;
    HumanMoves names = AT(w->human->parts, 0).moves;
    for (size_t i = 0; i < names.n; i++) {
        Morph x = {.name = AT(names, i).name};
        for (size_t p = 0, v; p < mesh->at.n; p++) {
            if (AT(part, p) >= w->human->parts.n) continue;
            const HumanGroup *g = group_of(w, AT(mesh->at, p), &v);
            if (!g) continue;
            V3 d = AT(AT(g->moves, i).by, v);
            if (fabsf(d.c[0]) > 1e-6f || fabsf(d.c[1]) > 1e-6f || fabsf(d.c[2]) > 1e-6f) PUSH(m, x.moves, ((Move){(uint32_t)p, d}));
        }
        PUSH(m, out, x);
    }
    return out;
}

/// The middle of the ball that points lie on, by least squares.
static bool ball_of(V3s p, V3 *out) {
    if (p.n < 6) return false;
    V3 sum = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < p.n; i++) sum = add(sum, AT(p, i));
    V3 mid = mul(sum, 1.f / (float)p.n), c;
    double a[4][4] = {{0}}, b[4] = {0};
    *out = mid;
    for (size_t n = 0; n < p.n; n++) {
        V3 d = sub(AT(p, n), mid);
        double q[3] = {(double)d.c[0] * 100., (double)d.c[1] * 100., (double)d.c[2] * 100.}, row[4] = {2. * q[0], 2. * q[1], 2. * q[2], 1.}, r = q[0] * q[0] + q[1] * q[1] + q[2] * q[2];
        for (int i = 0; i < 4; i++) { b[i] += row[i] * r; for (int j = 0; j < 4; j++) a[i][j] += row[i] * row[j]; }
    }
    for (int i = 0; i < 4; i++) {
        int k = i;
        for (int x = i + 1; x < 4; x++) if (!(fabs(a[x][i]) < fabs(a[k][i]))) k = x;
        if (fabs(a[k][i]) < 1e-9) return true;
        for (int j = 0; j < 4; j++) { double t = a[i][j]; a[i][j] = a[k][j]; a[k][j] = t; }
        double t = b[i];
        b[i] = b[k];
        b[k] = t;
        for (int r = 0; r < 4; r++) if (r != i) { double by = a[r][i] / a[i][i]; for (int j = 0; j < 4; j++) a[r][j] -= by * a[i][j]; b[r] -= by * b[i]; }
    }
    for (int i = 0; i < 3; i++) c.c[i] = (float)(b[i] / a[i][i] / 100.);
    float far = 0.f;
    for (size_t i = 0; i < p.n; i++) far = mostf(far, len(sub(AT(p, i), mid)));
    // What is nearly flat has a middle far off: then its own will do.
    if (len(c) < 1.5f * far) *out = add(mid, c);
    return true;
}
bool whole_eyes(Mem *m, Figure *f, const char *mat, const char **why) {
    static const char *const EYES[2] = {"eye_l", "eye_r"};
    Words plains = moved_plains(m, f);
    if (moved_find(plains, EYES[0]) != NO_BONE || moved_find(plains, EYES[1]) != NO_BONE) return true;
    size_t head = moved_find(plains, "head"), slot = 0;
    if (head == NO_BONE) { *why = "eyes() needs a head bone"; return false; }
    while (slot < f->mats.n && strcmp(AT(f->mats, slot), mat)) slot++;
    if (slot == f->mats.n) {
        const char *all = "";
        for (size_t i = 0; i < f->mats.n; i++) all = rig_words(m, "%s%s%s", all, i ? ", " : "", AT(f->mats, i));
        *why = rig_words(m, "eyes(): nothing is made of %s; say what they are of with mat=: %s", mat, all);
        return false;
    }
    Pose stands = rig_stands(m, f);
    Trs top = AT(stands, head);
    const Layer *l = mesh_layer(&f->mesh, "mat");
    Flags on = {0};
    SIZED(m, on, f->mesh.at.n);
    FILL(on, 0);
    if (l && l->data.kind == OF_U32) for (size_t t = 0; t < faces_of(&f->mesh) && t < l->data.u32.n; t++)
        if (AT(l->data.u32, t) == slot) for (uint32_t c = AT(f->mesh.from, t); c < AT(f->mesh.from, t + 1); c++) AT(on, AT(f->mesh.corners, c)) = 1;
    Hangs skin = {0};
    Joints joints = {0};
    for (size_t i = 0; i < f->skin.n; i++) PUSH(m, skin, AT(f->skin, i));
    for (size_t i = 0; i < f->joints.n; i++) PUSH(m, joints, AT(f->joints, i));
    for (int side = 0; side < 2; side++) {
        V3s at = {0};
        V3 mid;
#define OWN(v) (AT(on, v) && (AT(f->mesh.at, v).c[0] > top.t.c[0]) == (side == 0))
        for (size_t v = 0; v < on.n; v++) if (OWN(v)) PUSH(m, at, AT(f->mesh.at, v));
        if (!ball_of(at, &mid)) { *why = "eyes(): there is no ball on each side of the head"; return false; }
        for (size_t v = 0; v < on.n; v++) if (OWN(v)) AT(skin, v) = rig_whole(joints.n);
#undef OWN
        Trs own = trs_at(mid);
        PUSH(m, joints, ((Joint){EYES[side], head, trs_from(&own, &top)}));
    }
    f->skin = skin;
    f->joints = joints;
    return true;
}

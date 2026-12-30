// A recipe's figure as its file would have it: src/render/filed.rs. A file of a whole knight takes long to write and to read, and all that comes
// back changed is what its materials are. So one small face of each goes that way, and the rest stays as it lies.
#include "fig/fig.h"
const Figure *shown_filed(Mem *m, const Figure *f, const Figure **bare, const FigMaps *maps, const char *name, unsigned threads, const char **why);

static const Data *layer(const Mesh *a, const char *name, uint32_t kind) { const Layer *l = mesh_layer(a, name); return l && l->data.kind == kind ? &l->data : NULL; }
static void set(Mem *m, Mesh *a, const char *name, uint32_t by, const Data *d) { if (!mesh_set(m, a, name, by, d)) give_up("a layer of another length"); }

/// A mesh with what a file has of it: `keeps` says of which materials the points keep their colour.
static Mesh drawn(Mem *m, const Mesh *of, Flags keeps) {
    // What a file has of a mesh's faces, and what they were made of before they were painted, to be found by.
    static const char *const KEPT[] = {"mat", "uv", "normal", "color", "named", "uv_fine"};
    Mesh a = *of;
    a.layers = (Layers){0};
    bool any = false, all = true;
    for (size_t i = 0; i < keeps.n; i++) any |= keeps.p[i];
    for (size_t i = 0; i < of->layers.n; i++) for (size_t k = 0; k < sizeof KEPT / sizeof *KEPT; k++) if (!strcmp(of->layers.p[i].name, KEPT[k])) {
        if (k == 3 && of->layers.p[i].data.kind == OF_RGBA8 && !any) continue;
        PUSH(m, a.layers, of->layers.p[i]);
    }
    const Data *mat = layer(of, "mat", OF_U32), *color = layer(of, "color", OF_RGBA8), *normal = layer(of, "normal", OF_V3);
    const size_t n = of->corners.n;
#define SLOT(t) (mat ? AT(mat->u32, t) : 0)
    for (size_t t = 0; color && any && t < faces_of(of); t++) all &= AT(keeps, SLOT(t));
    if (color && any && !all) {
        Data d = {.kind = OF_RGBA8};
        d.rgba = (Rgbas){0};
        SIZED(m, d.rgba, n);
        for (size_t k = 0; k < n; k++) d.rgba.p[k] = AT(keeps, SLOT(k / 3)) ? AT(color->rgba, k) : (Rgba){{255, 255, 255, 255}};
        set(m, &a, "color", BY_CORNER, &d);
    }
#undef SLOT
    if (!mat) { Data d = {.kind = OF_U32}; d.u32 = (Ids){0}; SIZED(m, d.u32, n / 3); FILL(d.u32, 0); set(m, &a, "mat", BY_FACE, &d); }
    if (!layer(of, "uv", OF_V2)) { Data d = {.kind = OF_V2}; d.v2 = (V2s){0}; SIZED(m, d.v2, n); FILL(d.v2, ((V2){{0.f, 0.f}})); set(m, &a, "uv", BY_CORNER, &d); }
    // A normal is one long, and where there is none it is that of the faces round it.
    bool off = !normal;
    for (size_t k = 0; normal && k < normal->v3.n && !off; k++) off = fabsf(dot(normal->v3.p[k], normal->v3.p[k]) - 1.f) > 1e-3f;
    if (off) {
        Data d = {.kind = OF_V3};
        V3s round_ = {0};
        d.v3 = (V3s){0};
        SIZED(m, d.v3, n);
        for (size_t k = 0; k < n; k++) {
            V3 x = normal ? unit(AT(normal->v3, k)) : v3(0.f, 0.f, 1.f);
            if (x.c[0] == 0.f && x.c[1] == 0.f && x.c[2] == 0.f) { if (!round_.n) round_ = rig_smooth_normals(m, &a); x = AT(round_, AT(of->corners, k)); }
            d.v3.p[k] = x;
        }
        set(m, &a, "normal", BY_CORNER, &d);
    }
    return a;
}
const Figure *shown_filed(Mem *m, const Figure *f, const Figure **bare, const FigMaps *maps, const char *name, unsigned threads, const char **why) {
    const uint32_t slots = f->mats.n ? (uint32_t)f->mats.n : 1;
    V3s at = {0};
    Tris tris = {0};
    for (uint32_t i = 0; i < slots * 3; i++) PUSH(m, at, v3((float)i, i % 3 == 1, i % 3 == 2));
    for (uint32_t s = 0; s < slots; s++) PUSH(m, tris, ((Tri){{s * 3, s * 3 + 1, s * 3 + 2}}));
    Mesh one = mesh_of_tris(m, at, tris);
    Data mat = {.kind = OF_U32}, uv = {.kind = OF_V2}, normal = {.kind = OF_V3}, color = {.kind = OF_RGBA8};
    mat.u32 = (Ids){0}; uv.v2 = (V2s){0}; normal.v3 = (V3s){0}; color.rgba = (Rgbas){0};
    for (uint32_t s = 0; s < slots; s++) PUSH(m, mat.u32, s);
    for (uint32_t i = 0; i < slots * 3; i++) { PUSH(m, uv.v2, ((V2){{0.f, 0.f}})); PUSH(m, normal.v3, v3(0.f, 0.f, 1.f)); PUSH(m, color.rgba, ((Rgba){{0, 0, 0, 0}})); }
    set(m, &one, "mat", BY_FACE, &mat);
    set(m, &one, "uv", BY_CORNER, &uv);
    set(m, &one, "normal", BY_CORNER, &normal);
    if (layer(&f->mesh, "color", OF_RGBA8)) set(m, &one, "color", BY_CORNER, &color);
    Joint root = f->joints.n ? f->joints.p[0] : (Joint){.name = "root", .rest = TRS_HERE};
    root.parent = NO_BONE;
    Figure small = {.name = name, .mesh = one, .mats = f->mats, .look = f->look}, back;
    PUSH(m, small.joints, root);
    for (uint32_t i = 0; i < slots * 3; i++) PUSH(m, small.skin, rig_whole(0));
    // All its pictures go in the file, wherever the game gets them.
    FigMaps in = {0};
    for (size_t i = 0; i < maps->n; i++) { FigMap x = maps->p[i]; x.within = true; PUSH(m, in, x); }
    const Bytes b = fig_write(m, &small, &in, true);
    if (!fig_read(m, b.p, b.n, name, threads, &back, why)) return NULL;
    // Whose points keep their colour: a painted face has it in its pictures.
    const Data *c = layer(&back.mesh, "color", OF_RGBA8);
    Flags keeps = {0};
    for (uint32_t s = 0; s < slots; s++) { const Rgba *k = c && s * 3 < c->rgba.n ? &c->rgba.p[s * 3] : NULL; PUSH(m, keeps, k && !(k->c[0] | k->c[1] | k->c[2] | k->c[3])); }
    size_t cap = 0;
    Figure *o = mem_grow(m, NULL, &cap, 1, sizeof *o);
    *o = (Figure){.name = name, .named = f->named, .joints = f->joints, .skin = f->skin, .mesh = drawn(m, &f->mesh, keeps), .morphs = f->morphs, .mats = back.mats, .look = back.look,
        .hairy = f->hairy, .pitch = withinf(f->pitch, 0.f, 90.f), .high = f->high, .fluff = f->fluff, .sewn = f->sewn, .hid = f->hid, .driven = f->driven};
    // A file does not say which of its clips go round. What is round the body in them no file has either, and a picture does: one who sits,
    // sits on the bench.
    for (size_t i = 0; i < f->clips.n; i++) {
        const Clip *k = &f->clips.p[i];
        if (k->frames.n) PUSH(m, o->clips, ((Clip){.name = k->name, .fps = k->fps, .frames = k->frames, .morphs = k->morphs, .events = k->events, .stage = k->stage, .things = k->things, .props = k->props}));
    }
    // What lies under its strands is asked by itself whether its normals are one long: strips whose are not would change the skin's too.
    if (*bare) {
        size_t one_ = 0;
        Figure *b = mem_grow(m, NULL, &one_, 1, sizeof *b);
        *b = *o;
        b->mesh = drawn(m, &(*bare)->mesh, keeps); b->skin = (*bare)->skin; b->morphs = (*bare)->morphs; b->grooms = (*bare)->grooms;
        *bare = b;
    }
    return o;
}

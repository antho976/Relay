// A model file as arrays for numpy (`convert x.glb x.npz`): its points, triangles, places on its pictures, and those pictures, for a program that puts it into a
// file of its own. Read back by the tool (model/npz.h) it is the same shape.
#include "ask/thing.h"
#include "model/npz.h"
#include "service/figure.h"

typedef struct { V3s at, way; V2s uv; Ids tris; Ids mat; } Apart;
/// A point for each way and place on the pictures it is met with: the corners of a mesh as a card wants them.
static Apart apart(Mem *m, const DrawModel *of) {
    Apart o = {0};
    Ids next = {0}, first = {0};
    const Layer *uv = mesh_layer(&of->mesh, "uv"), *way = mesh_layer(&of->mesh, "normal"), *mat = mesh_layer(&of->mesh, "mat");
    if (uv && (uv->by != BY_CORNER || uv->data.kind != OF_V2)) uv = NULL;
    if (way && (way->by != BY_CORNER || way->data.kind != OF_V3)) way = NULL;
    if (mat && mat->data.kind != OF_U32) mat = NULL;
    SIZED(m, first, of->mesh.at.n);
    FILL(first, UINT32_MAX);
    for (size_t t = 0; t < faces_of(&of->mesh); t++) {
        PUSH(m, o.mat, mat ? AT(mat->data.u32, t) : 0);
        for (uint32_t c = AT(of->mesh.from, t); c < AT(of->mesh.from, t + 1); c++) {
            const uint32_t p = AT(of->mesh.corners, c);
            const V2 u = uv ? AT(uv->data.v2, c) : (V2){{0.f, 0.f}};
            const V3 n = way ? AT(way->data.v3, c) : v3(0.f, 0.f, 0.f);
            uint32_t i = AT(first, p);
            while (i != UINT32_MAX && (memcmp(&AT(o.uv, i), &u, sizeof u) || memcmp(&AT(o.way, i), &n, sizeof n))) i = AT(next, i);
            if (i == UINT32_MAX) {
                i = (uint32_t)o.at.n;
                PUSH(m, o.at, AT(of->mesh.at, p)); PUSH(m, o.way, n); PUSH(m, o.uv, u); PUSH(m, next, AT(first, p));
                AT(first, p) = i;
            }
            PUSH(m, o.tris, i);
        }
    }
    return o;
}
/// A picture's red, green and blue, row by row from its top.
static void picture_in(Mem *m, ImportArrays *all, const Picture *p, const char *what, size_t i) {
    if (!p || !p->wide || !p->high) return;
    const Rgba *px = picture_whole(m, p);
    Bytes b = {0};
    uint8_t *to = bytes_more(m, &b, p->wide * p->high * 3);
    for (size_t k = 0; k < p->wide * p->high; k++) memcpy(to + k * 3, &px[k], 3);
    ImportArray a = {.p = b.p, .rows = p->high, .deep = p->wide, .each = 3, .kind = 'u', .size = 1};
    const char *name = jot_fmt(m, "%s%zu", what, i);
    if (strlen(name) >= sizeof a.name) return;
    memcpy(a.name, name, strlen(name) + 1);
    PUSH(m, *all, a);
}
const char *service_numbers(Mem *m, const uint8_t *file, size_t n, const char *name, unsigned threads, Bytes *out, Tree **said) {
    DrawModel of = {0};
    Look look = {0};
    Notes notes = {0};
    const char *why = NULL;
    if (!viewed_read_by(m, file, n, name, threads, &of, &look, &notes, &why)) return why;
    if (!faces_of(&of.mesh)) return "it has no triangle";
    LookKit kit;
    look_kit(&kit, m, NULL, threads);
    const LookMats mats = look_of(&kit, &look, of.mats.p, of.mats.n, &notes);
    const Apart a = apart(m, &of);
    ImportArrays all = {0};
    PUSH(m, all, ((ImportArray){.name = "positions", .p = (const uint8_t *)a.at.p, .rows = a.at.n, .deep = 1, .each = 3, .kind = 'f', .size = 4}));
    PUSH(m, all, ((ImportArray){.name = "tris", .p = (const uint8_t *)a.tris.p, .rows = a.tris.n / 3, .deep = 1, .each = 3, .kind = 'i', .size = 4}));
    PUSH(m, all, ((ImportArray){.name = "uv", .p = (const uint8_t *)a.uv.p, .rows = a.uv.n, .deep = 1, .each = 2, .kind = 'f', .size = 4}));
    PUSH(m, all, ((ImportArray){.name = "normals", .p = (const uint8_t *)a.way.p, .rows = a.way.n, .deep = 1, .each = 3, .kind = 'f', .size = 4}));
    PUSH(m, all, ((ImportArray){.name = "material", .p = (const uint8_t *)a.mat.p, .rows = a.mat.n, .deep = 1, .each = 1, .kind = 'i', .size = 4}));
    Tree *v = jot_object(m), *list = jot_list(m);
    for (size_t i = 0; i < mats.n; i++) {
        const Material *x = &mats.p[i].mat;
        Tree *o = jot_object(m);
        picture_in(m, &all, x->color_map.of, "color", i);
        picture_in(m, &all, x->normal_map.of, "normal", i);
        picture_in(m, &all, x->orm_map.of, "orm", i);
        picture_in(m, &all, x->emit_map.of, "emit", i);
        jot_set(m, o, "name", jot_words(m, jot_t(of.mats.p[i])));
        if (!x->color_map.of) { char hex[8]; look_hex(x->color, hex); jot_set(m, o, "color", jot_words(m, jot_t(hex))); }
        if (!x->orm_map.of) jot_set(m, o, "rough", jot_real(m, round((double)x->rough * 1000.) / 1000.));
        if (x->glass > 0.f) { jot_set(m, o, "glass", jot_real(m, round((double)x->glass * 1000.) / 1000.)); jot_set(m, o, "ior", jot_real(m, round((double)x->ior * 1000.) / 1000.)); }
        jot_push(m, list, o);
    }
    *out = import_npz_of(m, all.p, all.n);
    jot_set(m, v, "tris", jot_whole(m, (int64_t)(a.tris.n / 3)));
    jot_set(m, v, "materials", list);
    jot_set(m, v, "arrays", jot_words(m, jot_t("positions, normals, uv (v down) by point; tris; material by triangle, its number in materials; color<number>, normal<number>, orm<number> its pictures, rows down, color as on a screen")));
    *said = v;
    return NULL;
}

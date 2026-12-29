// The marks of a sheet that lie in a level as something to draw: one mesh of one material, or, over a large level, one for every so many metres of
// it, so that what is out of sight is not drawn.
#include "decal/lie.h"

/// A level wider than this goes into pieces of half of it.
enum { WIDE = 64 };

const char *decal_mat(Mem *m, Text sheet) {
    const bool front = sheet.n > 2 && !memcmp(sheet.p, "T_", 2);
    Bytes o = {0};
    bytes_put(m, &o, "Marks_", 6);
    bytes_put(m, &o, sheet.p + (front ? 2 : 0), sheet.n - (front ? 2 : 0));
    bytes_put(m, &o, "", 1);
    return (const char *)o.p;
}
static Mesh of_these(Mem *m, const DecalLot *l, const Ids *tris, double metres, float lift) {
    V3s at = {0}, normal = {0};
    V2s uv = {0};
    Tris all = {0};
    Ids mat = {0};
    SIZED(m, at, tris->n * 3); SIZED(m, normal, tris->n * 3); SIZED(m, uv, tris->n * 3); SIZED(m, all, tris->n); SIZED(m, mat, tris->n);
    for (size_t i = 0; i < tris->n; i++) {
        for (size_t k = 0; k < 3; k++) {
            const size_t from = (size_t)tris->p[i] * 3 + k, to = i * 3 + k;
            const V2 t = AT(l->uv, from);
            normal.p[to] = AT(l->normal, from);
            at.p[to] = add(AT(l->at, from), mul(normal.p[to], lift));
            uv.p[to] = metres > 0. ? (V2){{t.c[0] / (float)metres, 1.f - (1.f - t.c[1]) / (float)metres}} : t;
        }
        all.p[i] = (Tri){{(uint32_t)i * 3, (uint32_t)i * 3 + 1, (uint32_t)i * 3 + 2}};
        mat.p[i] = 0;
    }
    Mesh o = mesh_of_tris(m, at, all);
    mesh_set(m, &o, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = normal});
    mesh_set(m, &o, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = uv});
    mesh_set(m, &o, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = mat});
    return o;
}
Mesh decal_skin(Mem *m, const DecalLot *l, double metres, float lift) {
    Ids all = {0};
    for (size_t i = 0; i < l->at.n / 3; i++) PUSH(m, all, (uint32_t)i);
    return of_these(m, l, &all, metres, lift);
}
DecalSkins decal_skins(Mem *m, const DecalLot *l, double metres, float lift) {
    DecalSkins out = {0};
    float lo[2] = {INFINITY, INFINITY}, hi[2] = {-INFINITY, -INFINITY};
    for (size_t i = 0; i < l->at.n; i++) for (int k = 0; k < 2; k++) { lo[k] = leastf(lo[k], l->at.p[i].c[k]); hi[k] = mostf(hi[k], l->at.p[i].c[k]); }
    if (!l->at.n) return out;
    size_t many[2];
    for (int k = 0; k < 2; k++) many[k] = hi[k] - lo[k] > (float)WIDE ? (size_t)ceilf((hi[k] - lo[k]) / (float)(WIDE / 2)) : 1;
    LIST(Ids, Squares);
    Squares by = {0};
    SIZED(m, by, many[0] * many[1]);
    FILL(by, (Ids){0});
    for (size_t i = 0; i < l->at.n / 3; i++) {
        size_t at[2];
        for (int k = 0; k < 2; k++) {
            const float mid = (l->at.p[i * 3].c[k] + l->at.p[i * 3 + 1].c[k] + l->at.p[i * 3 + 2].c[k]) / 3.f;
            at[k] = many[k] == 1 ? 0 : (size_t)leastf(floorf(mostf(mid - lo[k], 0.f) / (hi[k] - lo[k]) * (float)many[k]), (float)(many[k] - 1));
        }
        PUSH(m, AT(by, at[1] * many[0] + at[0]), (uint32_t)i);
    }
    for (size_t i = 0; i < by.n; i++) if (by.p[i].n) PUSH(m, out, of_these(m, l, &by.p[i], metres, lift));
    return out;
}

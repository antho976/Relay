// See taut.h.
#include "fig/taut.h"
#include "mats/mats.h"

#define SUNK_UNDER 0.006f      // a sheet as near as this lies on the skin
#define SUNK_BY 0.004f

/// A hollow a limb bends at. `fan`: the pull runs out from its middle, and across it is the way round, from `out` toward up; else it runs across the
/// limb, whose way is `out`. `r`: how far it is felt.
typedef struct { V3 at, out; float r; bool fan; } Hollow;
typedef struct { Hollow of[8]; size_t n; } Hollows;

static V3 toward(V3 a, V3 b) { return unit(sub(b, a)); }
static Hollows hollows(Mem *m, const Figure *f) {
    static const char *const BONES[2][6] = {{"upperarm_l", "lowerarm_l", "hand_l", "thigh_l", "calf_l", "foot_l"}, {"upperarm_r", "lowerarm_r", "hand_r", "thigh_r", "calf_r", "foot_r"}};
    Hollows o = {0};
    Pose g = rig_stands(m, f);
    Words names = moved_plains(m, f);
    size_t neck = moved_find(names, "neck_01");
    for (int side = 0; side < 2 && neck != NO_BONE; side++) {
        V3 at[6];
        bool all = true;
        for (int i = 0; i < 6 && all; i++) { size_t b = moved_find(names, BONES[side][i]); all = b != NO_BONE; if (all) at[i] = AT(g, b).t; }
        if (!all) continue;
        // The body is measured from its neck to its foot, as clothes are (cloth/make.c).
        const V3 top = AT(g, neck).t;
        const float k = withinf((top.c[2] - at[5].c[2]) / 1.4f, 0.2f, 4.f), away = at[0].c[0] > top.c[0] ? 1.f : -1.f;
        V3 pit = v3(at[0].c[0] + (top.c[0] - at[0].c[0]) * 0.12f, at[0].c[1], at[0].c[2] - 0.075f * k), groin = v3(top.c[0] + (at[3].c[0] - top.c[0]) * 0.30f, at[3].c[1], at[3].c[2] - 0.055f * k);
        o.of[o.n++] = (Hollow){pit, v3(-away, 0.f, 0.f), 0.20f * k, true};
        o.of[o.n++] = (Hollow){groin, v3(away, 0.f, 0.f), 0.17f * k, true};
        // It faces forward inside an elbow, and back behind a knee.
        o.of[o.n++] = (Hollow){v3(at[1].c[0], at[1].c[1] - 0.045f * k, at[1].c[2]), toward(at[0], at[2]), 0.075f * k, false};
        o.of[o.n++] = (Hollow){v3(at[4].c[0], at[4].c[1] + 0.055f * k, at[4].c[2]), toward(at[3], at[5]), 0.095f * k, false};
    }
    return o;
}
static float eased(float x) { x = withinf(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }

void taut_marks(Mem *m, const Figure *f, Mesh *mesh) {
    const Hollows all = hollows(m, f);
    Floats taut = {0}, pull = {0};
    SIZED(m, taut, mesh->at.n);
    SIZED(m, pull, mesh->at.n);
    for (size_t v = 0; v < mesh->at.n; v++) {
        // The way is told of the nearest hollow a little past where it is felt, or what lies between a point that has one and one that has none would be torn.
        float most_ = 0.f, way = 0.5f, nearest = HUGE_VALF;
        for (size_t i = 0; i < all.n; i++) {
            const Hollow *h = &SPOT(all.of, i);
            V3 d = sub(AT(mesh->at, v), h->at);
            // The middle of a fan lies deep in the body, and the skin before and behind it is near it all the same.
            if (h->fan) d.c[1] *= 0.55f;
            const float far = len(d) / h->r;
            float much = eased(1.35f * (1.f - far)), is;
            if (far > nearest) continue;
            nearest = far;
            if (h->fan) {
                const float along = d.c[0] * h->out.c[0], up = d.c[2], flat = sqrtf(along * along + up * up), cos = along / mostf(flat, 1e-5f);
                // Not where the lines would all meet, nor straight up and down, nor on the far side, where the way round comes back on itself.
                much *= eased(flat / (0.32f * h->r)) * eased((cos - 0.05f) / 0.45f);
                is = 0.5f + atan2f(up, along) * 0.07f / (float)MATS_SPAN;
            } else is = 0.5f + dot(d, h->out) / (float)MATS_SPAN;
            most_ = much; way = withinf(is, 0.f, 1.f);
        }
        taut.p[v] = most_;
        pull.p[v] = way;
    }
    if (!mesh_set(m, mesh, "mark:taut", BY_POINT, &(Data){.kind = OF_F32, .f32 = taut}) || !mesh_set(m, mesh, "mark:pull", BY_POINT, &(Data){.kind = OF_F32, .f32 = pull})) give_up("a mark of another length");
}

bool taut_sunk(Mem *m, Mesh *mesh, const Bvh *over, const Flags *sheet, V3s *was) {
    const Layer *of = mesh_layer(mesh, "mat");
    if (!of || of->data.kind != OF_U32) return false;
    Flags own = {0};
    SIZED(m, own, mesh->at.n);
    FILL(own, 0);
    for (size_t t = 0; t * 3 + 2 < mesh->corners.n; t++) { const uint32_t is = AT(of->data.u32, t); if (is < sheet->n && sheet->p[is]) for (size_t k = 0; k < 3; k++) AT(own, mesh->corners.p[t * 3 + k]) = 1; }
    const V3s up = rig_smooth_normals(m, mesh);
    V3s to = {0};
    SIZED(m, to, mesh->at.n);
    for (size_t v = 0; v < to.n; v++) {
        const V3 p = mesh->at.p[v];
        Near near;
        to.p[v] = !own.p[v] && bvh_nearest(over, p, SUNK_UNDER, &near) ? sub(p, mul(AT(up, v), SUNK_BY)) : p;
    }
    *was = mesh->at;
    mesh->at = to;
    return true;
}
Bvh taut_sheet(Mem *m, const Mesh *mesh, const Flags *sheet, unsigned threads) {
    const Layer *of = mesh_layer(mesh, "mat");
    Tri3s all = mesh_tri3s(m, mesh->at, mesh->corners), t = {0};
    for (size_t i = 0; of && of->data.kind == OF_U32 && i < all.n; i++) { const uint32_t is = AT(of->data.u32, i); if (is < sheet->n && sheet->p[is]) PUSH(m, t, all.p[i]); }
    return bvh_new(m, t, threads);
}

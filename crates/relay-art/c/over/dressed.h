#pragma once
// For the test.c of over, reel and judge alone: a body of roam/trial.h with two garments, a plate and a tail of hair on it, sound or spoilt.
#include "roam/trial.h"

static inline Figure trial_dressed(Trial *t) {
    Mem *m = t->m;
    Figure f = trial_body(t, 1 + (int)any(t, 2));
    static const char *const NAMES[5] = {"skin", "Suit", "Coat", "Steel", "Hair"};
    f.mats = f.parts = (Words){0};
    for (int i = 0; i < 5; i++) { PUSH(m, f.mats, NAMES[i]); if (i) PUSH(m, f.parts, NAMES[i]); }
    f.named = f.parts;
    f.dress = 2;
    size_t points = f.mesh.at.n, faces = f.mesh.corners.n / 3;
    V3s at = {0};
    Tris tris = {0};
    Ids of[5] = {{0}, {0}, {0}, {0}, {0}};                   // worn, part, named, mat, plate
    for (size_t v = 0; v < points; v++) PUSH(m, at, f.mesh.at.p[v]);
    for (uint32_t layer = 0; layer < 5; layer++) {
        turn(t);
        const uint32_t from = (uint32_t)at.n, skip = layer == 3 ? 40 : 1 + any(t, 3);
        const float far = (float)odd(t, layer == 4 ? .05 : .004 * layer), out = fabsf(far) > 1.f ? 1.f : far;       // (pictures of a body are as large as it is)
        if (layer) for (size_t v = 0; v < points; v++) {
            const V3 p = f.mesh.at.p[v];
            const uint32_t k = (uint32_t)v % 6;
            PUSH(m, at, add(p, mul(v3(cosf((float)k * 1.0472f), sinf((float)k * 1.0472f), 0.f), out)));
            Hang h = f.skin.p[v];
            PUSH(m, f.skin, h);
        }
        for (size_t i = 0; i < faces; i++) {
            if (layer && i / 36 % skip) continue;
            Tri q;
            for (int k = 0; k < 3; k++) q.v[k] = f.mesh.corners.p[i * 3 + (size_t)k] + from;
            PUSH(m, tris, q);
            const uint32_t is[5] = {layer && layer < 3 ? layer : 0, layer, layer, layer, layer == 3 ? 1 : 0};
            for (int k = 0; k < 5; k++) PUSH(m, of[k], is[k]);
        }
    }
    f.mesh = mesh_of_tris(m, at, tris);
    static const char *const LAYERS[5] = {"worn", "part", "named", "mat", "plate"};
    for (int k = 0; k < 5; k++) {
        Data d = {.kind = OF_U32, .u32 = of[k]};
        if ((k == 3 || !t->bad || any(t, 8)) && !mesh_set(m, &f.mesh, LAYERS[k], BY_FACE, &d)) give_up("no such layer");
    }
    return f;
}
/// Its bones turned about a little, frame by frame.
static inline Clip trial_moved(Trial *t, const Figure *f, size_t n) {
    Clip c = {.name = "Walk", .fps = 30.f, .looped = any(t, 3) == 0, .frames = member_still(t->m, f, n)};
    for (int k = 0; k < 6; k++) {
        turn(t);
        const size_t j = any(t, (uint32_t)f->joints.n);
        const V3 about = unit(v3((float)both(t), (float)both(t), (float)both(t) + .01f));
        const float by = (float)odd(t, both(t));
        for (size_t i = 0; i < n; i++) c.frames.p[i].p[j].r = quat_mul(quat_axis(about, by * (float)i / (float)n), c.frames.p[i].p[j].r);
    }
    return c;
}

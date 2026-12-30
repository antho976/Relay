#pragma once
// For the test.c and the fuzz target of keys alone: bodies no template knows, of so many legs of so many joints each, with a tail, arms and skin.
#include "roam/trial.h"
#include "keys/keys.h"

typedef struct { uint32_t legs, joints; bool star, tail, arms, foot; float high, fat; } OddAsk;      // star: its legs stand round it, not in pairs
static inline size_t odd_bone(Mem *m, Figure *f, const char *name, size_t up, V3 from, V3 to) {
    Joint j = {.name = name, .parent = up, .rest = TRS_HERE};
    j.rest.t = sub(to, from);
    PUSH(m, f->joints, j);
    return f->joints.n - 1;
}
/// A tube of four sides from one place to another, all one bone's.
static inline void odd_skin(Mem *m, V3s *at, Hangs *skin, Tris *tris, size_t bone, V3 a, V3 b, float r) {
    const V3 d = sub(b, a), x = len(cross(d, ZWAY)) > 1e-4f * (len(d) + 1e-6f) ? unit(cross(d, ZWAY)) : v3(1.f, 0.f, 0.f), y = len(d) > 1e-6f ? unit(cross(x, d)) : v3(0.f, 1.f, 0.f);
    const uint32_t from = (uint32_t)at->n;
    for (int e = 0; e < 2; e++) for (int k = 0; k < 4; k++) {
        PUSH(m, *at, add(e ? b : a, add(mul(x, k == 0 ? r : k == 2 ? -r : 0.f), mul(y, k == 1 ? r : k == 3 ? -r : 0.f))));
        Share h[1] = {{(uint16_t)bone, 1.f}};
        PUSH(m, *skin, rig_hang((Shares){h, 1, 1}));
    }
    for (uint32_t k = 0; k < 4; k++) { const uint32_t n = (k + 1) % 4; PUSH(m, *tris, ((Tri){{from + k, from + n, from + 4 + n}})); PUSH(m, *tris, ((Tri){{from + k, from + 4 + n, from + 4 + k}})); }
}
/// A row of bones along places, the last bone's skin to the last of them.
static inline void odd_row(Mem *m, Figure *f, V3s *at, Tris *tris, const char *name, const char *side, size_t up, V3 hung, const V3 *p, size_t n, float r) {
    V3 was = hung;
    for (size_t k = 0; k + 1 < n; k++) {
        up = odd_bone(m, f, rig_words(m, "%s_%02zu%s", name, k + 1, side), up, was, p[k]);
        odd_skin(m, at, &f->skin, tris, up, p[k], p[k + 1], r);
        was = p[k];
    }
}
static inline Figure odd_body(Mem *m, const OddAsk *a) {
    Figure f = {.name = "odd"};
    V3s at = {0};
    Tris tris = {0};
    const V3 mid = v3(0.f, 0.f, a->high);
    const size_t root = odd_bone(m, &f, "root", NO_BONE, v3(0.f, 0.f, 0.f), v3(0.f, 0.f, 0.f)), body = odd_bone(m, &f, "body_01", root, v3(0.f, 0.f, 0.f), mid);
    const uint32_t pairs = a->legs / 2;
    const float long_ = a->star ? 0.2f * a->high : 0.35f * a->high * (float)(pairs > 1 ? pairs - 1 : 1), h = a->high;
    odd_skin(m, &at, &f.skin, &tris, body, v3(0.f, -long_ - 0.1f * h, h), v3(0.f, long_ + 0.1f * h, h), a->fat * h);
    const size_t n = a->joints < 1 ? 1 : a->joints > 4 ? 4 : a->joints;
    for (uint32_t i = 0; i < a->legs; i++) {
        const bool star = a->star || (a->legs % 2 && i + 1 == a->legs);
        const float round = TAUf * (float)i / (float)a->legs - 0.5f * PIf, side = i % 2 ? -1.f : 1.f;
        const V3 way = star ? v3(cosf(round), sinf(round), 0.f) : v3(side, 0.f, 0.f);
        const V3 hip = star ? add(mid, mul(way, a->legs > 1 ? 0.2f * h : 0.f)) : v3(side * 0.18f * h, pairs > 1 ? long_ * (2.f * (float)(i / 2) / (float)(pairs - 1) - 1.f) : 0.f, h);
        V3 p[6];
        for (size_t k = 0; k <= n; k++) {
            const float x = (float)k / (float)n;
            p[k] = add(hip, add(mul(way, h * (n > 1 ? 0.3f * sinf(PIf * 0.7f * x) : 0.05f * x)), v3(0.f, n > 1 && k % 2 ? -0.06f * h : 0.f, -h * x)));
        }
        p[n].c[2] = 0.f;
        size_t many = n + 1;
        if (a->foot && n > 1) { p[n].c[2] = 0.05f * h; p[n + 1] = add(p[n], v3(0.f, -0.2f * h, -0.05f * h)); many++; }
        odd_row(m, &f, &at, &tris, rig_words(m, "leg_%u", star ? i + 1 : i / 2 + 1), star ? "" : i % 2 ? "_r" : "_l", body, mid, p, many, 0.02f * h);
    }
    if (a->tail) {
        V3 p[5];
        for (size_t k = 0; k < 5; k++) p[k] = v3(0.f, long_ + h * (0.1f + 0.15f * (float)k), h * (1.f + 0.05f * (float)k));
        odd_row(m, &f, &at, &tris, "tail", "", body, mid, p, 5, 0.02f * h);
    }
    for (int s = 0; a->arms && s < 2; s++) {
        V3 p[4];
        for (size_t k = 0; k < 4; k++) p[k] = v3((s ? -1.f : 1.f) * h * (0.15f + 0.2f * (float)k), -long_, h * (1.1f + (k == 1 ? 0.1f : 0.f)));
        odd_row(m, &f, &at, &tris, "arm_a", s ? "_r" : "_l", body, mid, p, 4, 0.02f * h);
    }
    f.mesh = mesh_of_tris(m, at, tris);
    PUSH(m, f.mats, "skin");
    return f;
}
/// One act on it, or many, as a recipe has them.
static inline bool odd_clip(Mem *m, const Figure *f, const char *name, const RAct *acts, size_t n, double seconds, bool looped, Clips done, const Stage *stage, Clip *out, const char **why) {
    const StandAsk stand = {NULL, stands};
    const NearAsk near = {NULL, near_any};
    const MadeHelp help = {.act = {.near = near, .threads = 1, .stand = stand}, .roam = {near, stand, {NULL, lap_thighs, lap_flat, lap_calm}, 1}};
    RClipRecipe r = {.name = said(name), .fps = 30., .looped = looped, .seconds = {seconds > 0., seconds}};
    const Stage none = {0};
    size_t at;
    for (size_t i = 0; i < n; i++) PUSH(m, r.acts, ((RActNoSpan){.a = acts[i]}));
    return made_clip(m, f, &r, stage ? stage : &none, done, &help, out, &at, why);
}

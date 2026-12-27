// What keeps long hair out of a face: before it, from brow to throat and from cheek to cheek, a body nobody sees goes with the head, and
// what hangs swings against that. src/rig/veil.rs in C.
#include "dress/in.h"
#include "dress/moves.h"

/// How far before the face it goes on, how far under the chin, and how far out its front is against its back, in widths of the head.
#define AHEAD 0.75f
#define BELOW 0.55f
static const float WIDE[2] = {0.76f, 0.86f};                 // half as wide as this share of half the head, behind and before
#define BACK 0.36f                                           // from how far back between the tip of the nose and the back of the head
enum { FINE = 3 };                                           // each side in so many squares

Figure veil_guarded(Mem *m, Figure wall, const Figure *f) {
    const Figure *of = f->bare ? f->bare : f;
    Words names = moved_plains(m, f);
    size_t head = moved_find(names, "head"), own = 0;
    if (head == NO_BONE || moved_find(names, "clavicle_l") == NO_BONE) return wall;
    for (size_t j = 0; j < names.n; j++) if (!strncmp(names.p[j], "tail", 4)) return wall;
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t v = 0; v < of->skin.n && v < of->mesh.at.n; v++) {
        float s = -0.f;
        for (int k = 0; k < HANGS; k++) if (of->skin.p[v].c[k].bone == head) s += of->skin.p[v].c[k].by;
        if (!(s > 0.95f)) continue;
        lo = lower(lo, of->mesh.at.p[v]);
        hi = upper(hi, of->mesh.at.p[v]);
        own++;
    }
    if (own < 50) return wall;
    float mid = (lo.c[0] + hi.c[0]) / 2.f, half = (hi.c[0] - lo.c[0]) / 2.f;
    float y[2] = {lo.c[1] + BACK * (hi.c[1] - lo.c[1]), lo.c[1] - AHEAD * half}, z[2] = {lo.c[2] - BELOW * half, hi.c[2]};
    // Which corner each is: left or right, back or front, low or high. Seen from outside each side goes round against the clock.
    static const uint8_t SIDES[6][4][3] = {
        {{0, 1, 0}, {1, 1, 0}, {1, 1, 1}, {0, 1, 1}}, {{1, 0, 0}, {0, 0, 0}, {0, 0, 1}, {1, 0, 1}}, {{1, 1, 0}, {1, 0, 0}, {1, 0, 1}, {1, 1, 1}},
        {{0, 0, 0}, {0, 1, 0}, {0, 1, 1}, {0, 0, 1}}, {{0, 1, 1}, {1, 1, 1}, {1, 0, 1}, {0, 0, 1}}, {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}},
    };
    Tris tris = SAME_OF(m, dress_tris(m, &wall.mesh));
    V3s points = SAME_OF(m, wall.mesh.at);
    Hangs skin = SAME_OF(m, wall.skin);
    for (int s = 0; s < 6; s++) {
        V3 at[4];
        for (int c = 0; c < 4; c++) { const uint8_t *k = SIDES[s][c]; at[c] = v3(mid + (k[0] ? 1.f : -1.f) * half * WIDE[k[1]], y[k[1]], z[k[2]]); }
        uint32_t base = (uint32_t)points.n, n = FINE + 1;
        for (uint32_t i = 0; i < n; i++) for (uint32_t k = 0; k < n; k++) {
            float u = (float)k / (float)FINE, v = (float)i / (float)FINE, by[4] = {(1.f - u) * (1.f - v), u * (1.f - v), u * v, (1.f - u) * v};
            V3 p = v3(0.f, 0.f, 0.f);
            for (int c = 0; c < 4; c++) p = add(p, mul(at[c], by[c]));
            PUSH(m, points, p);
        }
        for (uint32_t i = 0; i + 1 < n; i++) for (uint32_t k = 0; k + 1 < n; k++) {
            uint32_t a = base + i * n + k;
            PUSH(m, tris, (Tri){{a, a + 1, a + n + 1}});
            PUSH(m, tris, (Tri){{a, a + n + 1, a + n}});
        }
    }
    if (skin.n > points.n) skin.n = points.n;
    while (skin.n < points.n) PUSH(m, skin, rig_whole(head));
    wall.mesh = mesh_of_tris(m, points, tris);
    wall.skin = skin;
    return wall;
}

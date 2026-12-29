#include "fig/blank.h"
#include "mesh/bvh.h"

#include <float.h>
#define FPI 3.14159265f
static float lerpf(float a, float b, float t) { return a + (b - a) * t; }

enum { ACROSS = 44, UP_ = 48 };                               // steps from ear to ear, and from jaw to hair
typedef struct { V3 mid; float z0, z1; float r[UP_ + 1][ACROSS + 1]; } Front;
static float angle_of(int i) { return FPI * (0.56f * (2.f * (float)i / (float)ACROSS - 1.f)); }
static V3 way_of(int i) { float a = angle_of(i); return v3(sinf(a), -cosf(a), 0.f); }
static float level(const Front *f, int j) { return f->z0 + (f->z1 - f->z0) * (float)j / (float)UP_; }
/// Evened out over its neighbours; along its edges only along these.
static void even(Front *f, int times) {
    float o[UP_ + 1][ACROSS + 1];
    while (times--) {
        for (int j = 0; j <= UP_; j++) for (int i = 0; i <= ACROSS; i++) {
            float sum = 0.f, n = 0.f;
            for (int d = -1; d <= 1; d += 2) {
                if (j + d >= 0 && j + d <= UP_) { sum += f->r[j + d][i]; n += 1.f; }
                if (i + d >= 0 && i + d <= ACROSS) { sum += f->r[j][i + d]; n += 1.f; }
            }
            o[j][i] = (i == 0 || i == ACROSS || j == 0 || j == UP_) ? f->r[j][i] : 0.4f * f->r[j][i] + 0.6f * sum / n;
        }
        memcpy(f->r, o, sizeof o);
    }
}
bool fig_blank(Mem *m, Mesh *skin, Flags held, V3 at, float tall, uint32_t mat, unsigned threads, Mesh *out) {
    Tri3s tris = {0}; float top = -FLT_MAX, front = FLT_MAX, back = -FLT_MAX; Front f = {0};
    if (held.n != skin->at.n) return false;
    for (size_t v = 0; v < skin->at.n; v++) if (held.p[v]) { V3 p = skin->at.p[v]; top = mostf(top, p.c[2]); if (p.c[2] > at.c[2] + 0.13f * tall) { front = leastf(front, p.c[1]); back = mostf(back, p.c[1]); } }
    if (!(top > at.c[2] + 0.1f * tall) || !(back > front)) return false;
    for (size_t t = 0; t < faces_of(skin); t++) for (uint32_t c = skin->from.p[t] + 1; c + 1 < skin->from.p[t + 1]; c++) {
        const uint32_t v[3] = {AT(skin->corners, skin->from.p[t]), AT(skin->corners, c), AT(skin->corners, c + 1)};
        bool near = true;
        for (int k = 0; k < 3; k++) near &= AT(skin->at, v[k]).c[2] > at.c[2] - 0.07f * tall && hypotf(AT(skin->at, v[k]).c[0], AT(skin->at, v[k]).c[1]) < 0.17f * tall;
        if (near) PUSH(m, tris, ((Tri3){{AT(skin->at, v[0]), AT(skin->at, v[1]), AT(skin->at, v[2])}}));
    }
    if (!tris.n) return false;
    const Bvh tree = bvh_new(m, tris, threads);
    f.mid = v3(0.f, lerpf(front, back, 0.52f), 0.f); f.z0 = at.c[2] - 0.037f * tall; f.z1 = lerpf(at.c[2], top, 0.95f);
    // What is there now, from outside. Lids, nose and lips are left out: from cheek to cheek over them, from the brow down to the chin.
    for (int j = 0; j <= UP_; j++) for (int i = 0; i <= ACROSS; i++) {
        const V3 d = way_of(i), from = add(v3(0.f, f.mid.c[1], level(&f, j)), mul(d, 0.4f * tall)); Hit h;
        f.r[j][i] = bvh_ray(&tree, from, mul(d, -1.f), 0.4f * tall, &h) ? 0.4f * tall - h.t : j ? f.r[j - 1][i] : 0.05f * tall;
    }
    // Under the jaw it is a neck, and no shoulder.
    for (int j = UP_ - 1; j >= 0; j--) if (level(&f, j) < at.c[2]) for (int i = 0; i <= ACROSS; i++) f.r[j][i] = leastf(f.r[j][i], f.r[j + 1][i] + 0.0005f * tall);
    Front was = f; const int side = 13, mid = ACROSS / 2, brow = (int)roundf((lerpf(at.c[2], top, 0.70f) - f.z0) / (f.z1 - f.z0) * (float)UP_); int chin = 1;
    for (int j = 1; j <= UP_ && level(&f, j) < at.c[2] + 0.03f * tall; j++) if (was.r[j][mid] > was.r[chin][mid]) chin = j;
    // How round it is from cheek to cheek: as the chin is and as the brow, and between them from the one to the other.
    const float low = was.r[chin][mid] - 0.5f * (was.r[chin][side] + was.r[chin][ACROSS - side]), high = was.r[brow][mid] - 0.5f * (was.r[brow][side] + was.r[brow][ACROSS - side]);
    for (int j = chin; j <= brow; j++) for (int i = side; i <= ACROSS - side; i++) {
        const float x = (float)(i - side) / (float)(ACROSS - 2 * side), y = (float)(j - chin) / (float)(brow - chin);
        f.r[j][i] = lerpf(was.r[j][side], was.r[j][ACROSS - side], x) + 4.f * x * (1.f - x) * lerpf(low, high, y);
    }
    // Off the face itself it lies on what is there; both run into each other.
    for (int k = 0; k < 12; k++) {
        even(&f, k < 11 ? 8 : 4);
        for (int j = 0; j <= UP_; j++) for (int i = 0; i <= ACROSS; i++) if (i < side || i > ACROSS - side || j < 4 || j > UP_ - 9) f.r[j][i] = mostf(f.r[j][i], was.r[j][i] + 0.0002f * tall);
    }
    // Its edge goes into the skin, a finger's breadth wide.
    V3s p = {0}; Tris t = {0};
    for (int j = 0; j <= UP_; j++) for (int i = 0; i <= ACROSS; i++) {
        const float in = leastf(leastf((float)i, (float)(ACROSS - i)), leastf((float)j * 2.f, (float)(UP_ - j))) / 6.f, k = withinf(in, 0.f, 1.f), s = k * k * (3.f - 2.f * k);
        const float r = lerpf(leastf(was.r[j][i], f.r[j][i]) - 0.004f * tall, f.r[j][i], s); f.r[j][i] = r;
        PUSH(m, p, add(v3(0.f, f.mid.c[1], level(&f, j)), mul(way_of(i), r)));
    }
    for (int j = 0; j < UP_; j++) for (int i = 0; i < ACROSS; i++) {
        const uint32_t a = (uint32_t)(j * (ACROSS + 1) + i), b = a + 1, c = a + ACROSS + 1, d = c + 1;
        PUSH(m, t, ((Tri){{a, b, d}})); PUSH(m, t, ((Tri){{a, d, c}}));
    }
    // And what is under it goes: nobody sees it, and a nose would come through.
    Flags keep = {0}, under = {0};
    for (size_t v = 0; v < skin->at.n; v++) {
        const V3 q = skin->at.p[v]; const float x = q.c[0], y = q.c[1] - f.mid.c[1];
        const float u = (atan2f(x, -y) / (FPI * 0.56f) + 1.f) * 0.5f * (float)ACROSS, w = (q.c[2] - f.z0) / (f.z1 - f.z0) * (float)UP_;
        PUSH(m, under, q.c[2] > at.c[2] - 0.07f * tall && hypotf(x, y) < (q.c[2] < at.c[2] - 0.005f * tall ? 0.085f : 0.17f) * tall && leastf(leastf(u, (float)ACROSS - u), leastf(w * 1.6f, (float)UP_ - w)) > 6.5f);
    }
    for (size_t t_ = 0; t_ < faces_of(skin); t_++) { bool all = true; for (uint32_t c = skin->from.p[t_]; c < skin->from.p[t_ + 1]; c++) all &= AT(under, AT(skin->corners, c)); PUSH(m, keep, !all); }
    *skin = mesh_keep(m, skin, keep);
    *out = mesh_of_tris(m, p, t);
    Data mats = {.kind = OF_U32}, none = {.kind = OF_F32};
    SIZED(m, mats.u32, t.n); SIZED(m, none.f32, t.n);
    for (size_t i = 0; i < t.n; i++) { mats.u32.p[i] = mat; none.f32.p[i] = 0.f; }
    mesh_set(m, out, "mat", BY_FACE, &mats); mesh_set(m, out, "wear", BY_FACE, &none); mesh_set(m, out, "rand", BY_FACE, &none);
    return true;
}

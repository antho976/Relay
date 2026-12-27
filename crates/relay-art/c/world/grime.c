// Dirt that has a cause: what rain washes off a sill, what wheels throw at the foot of a house, soot under its eaves and over its
// windows. It goes with the mesh, as how much lies at each point. The C of src/world/grime.rs.
#include "solid/net.h"
#include "tex/noise.h"
#include "world/in.h"

#define FINE_ 0.22f                         // the longest side of a triangle that shows where dirt begins and ends

static float wild(uint32_t seed, float x, float z, uint32_t l) { return fwithin(noise_smooth(v3(x, z, 0.37f), seed + l, (Wrap){0}) * 0.7f + 0.5f, 0.f, 1.f); }
static float to_one(float x) { return fwithin(x, 0.f, 1.f); }
/// How dirty a wall is at a place on it, 0 to 1. `foot`: it stands on the ground.
static float dirt_at(const RKit *k, bool foot, float x, float z) {
    uint32_t seed = folded(k->seed); float high = (float)(k->size.c[2] - k->gable), out = 0.f;
    if (foot) {
        // Splashed: thick at the ground, its upper edge ragged, single throws higher up.
        float top = 0.24f + 0.75f * squaref(wild(seed, x * 1.3f, 0.f, 1)) + 0.30f * wild(seed, x * 6.f, z * 4.f, 2);
        out = fmost(out, powf(to_one(1.f - z / top), 0.6f));
    }
    for (size_t o = 0; o < k->open.n; o++) {
        const double *q = k->open.p[o].c; float ox = (float)q[0], w = (float)q[1], h = (float)q[2], sill = (float)q[3];
        if (sill < 0.05f) continue;
        // Runs, longest from under the ends of the sill; thin and broken between them.
        float down = sill - z;
        if (down > -0.02f) {
            for (int i = 0; i < 2; i++) {
                float side = i ? 1.f : -1.f, long_ = 0.6f + 1.2f * wild(seed, ox * 3.1f + (float)i * 5.f, sill, 3);
                float mid = ox + side * (w / 2.f + 0.05f) + 0.05f * (wild(seed, z * 2.2f, ox, 4) - 0.5f), wide_ = 0.045f + 0.10f * to_one(down / long_);
                out = fmost(out, sqrtf(to_one(1.f - fabsf(x - mid) / wide_)) * sqrtf(to_one(1.f - down / long_)));
            }
            if (fabsf(x - ox) < w / 2.f + 0.05f) {
                float long_ = 0.15f + 0.75f * squaref(wild(seed, x * 8.f, sill, 5));
                out = fmost(out, to_one(1.f - down / long_) * 0.8f);
            }
        }
        // What a lamp and a stove let out over the window.
        float up = z - sill - h;
        if (up > 0.f) out = fmost(out, to_one(1.f - up / 0.55f) * grid_smoothstep(w * 0.62f, w * 0.2f, fabsf(x - ox)) * 0.45f * wild(seed, x * 3.f, z * 3.f, 6));
    }
    // Soot where no rain comes, right under what is over the wall.
    if (k->gable <= 0.) out = fmost(out, grid_smoothstep(0.35f + 0.2f * wild(seed, x * 2.f, 1.f, 7), 0.f, high - z) * 0.5f);
    return to_one(out * (float)k->grime);
}

/// Whether a triangle looks to the street: a wall's outside is at its -Y.
static bool out_of(V3s p, const uint32_t *t) {
    V3 a = AT(p, t[0]), u = sub(AT(p, t[1]), a), v = sub(AT(p, t[2]), a), n = v3(u.c[1] * v.c[2] - u.c[2] * v.c[1], u.c[2] * v.c[0] - u.c[0] * v.c[2], u.c[0] * v.c[1] - u.c[1] * v.c[0]);
    return n.c[1] < -0.5f * sqrtf(n.c[0] * n.c[0] + n.c[1] * n.c[1] + n.c[2] * n.c[2]);
}

/// The middle of each side that is split.
typedef struct { uint64_t key; uint32_t mid; bool is; } Split;
LIST(Split, Splits);
static uint64_t key_of(uint32_t a, uint32_t b) { return a < b ? (uint64_t)a << 32 | b : (uint64_t)b << 32 | a; }
static Split *split_at(Splits s, uint64_t key) { size_t i = (size_t)((key * 0x9E3779B97F4A7C15u) >> 20) & (s.n - 1); while (s.p[i].is && s.p[i].key != key) i = (i + 1) & (s.n - 1); return &s.p[i]; }
typedef struct { uint32_t v[3], of; V2 uv[3]; } Bit;
LIST(Bit, Bits);
static float far_of(V3s p, uint32_t a, uint32_t b) { V3 d = sub(AT(p, a), AT(p, b)); return d.c[0] * d.c[0] + d.c[1] * d.c[1] + d.c[2] * d.c[2]; }
/// A mesh of triangles whose sides are none longer than `most_` where it looks to the street; both triangles at a side split it at one point.
static Mesh finer(Mem *m, const Mesh *of, float most_) {
    V3s p = {0}; Bits tris = {0}; V2s *uv = v2s(of, "uv"); size_t faces = of->from.n ? of->from.n - 1 : 0;
    for (size_t i = 0; i < of->at.n; i++) PUSH(m, p, of->at.p[i]);
    for (size_t f = 0; f < faces; f++) {
        Bit b = {.of = (uint32_t)f};
        for (size_t i = 0; i < 3; i++) { size_t c = AT(of->from, f) + i; b.v[i] = AT(of->corners, c); if (uv) b.uv[i] = AT(*uv, c); }
        PUSH(m, tris, b);
    }
    for (int round_ = 0; round_ < 7; round_++) {
        // Only the longest side of each is split in a round, and a side that is split for one is for the other: so none becomes a splinter.
        size_t room = 64, before = p.n;
        while (room < tris.n * 2 + 2) room *= 2;
        Splits mids = {0};
        SIZED(m, mids, room);
        memset(mids.p, 0, room * sizeof *mids.p);
        for (size_t i = 0; i < tris.n; i++) {
            const uint32_t *t = tris.p[i].v;
            if (!out_of(p, t)) continue;
            int k = 0; float far = far_of(p, t[0], t[1]);
            for (int j = 1; j < 3; j++) { float x = far_of(p, t[j], t[(j + 1) % 3]); if (x > far || (!(x < far) && key_of(t[j], t[(j + 1) % 3]) >= key_of(t[k], t[(k + 1) % 3]))) { k = j; far = x; } }
            if (!(far > most_ * most_)) continue;
            uint32_t a = t[k], b = t[(k + 1) % 3]; Split *s = split_at(mids, key_of(a, b));
            if (s->is) continue;
            *s = (Split){key_of(a, b), (uint32_t)p.n, true};
            V3 x = AT(p, a), y = AT(p, b), mid;
            for (int c = 0; c < 3; c++) mid.c[c] = (x.c[c] + y.c[c]) / 2.f;
            PUSH(m, p, mid);
        }
        if (p.n == before) break;
        Bits out = {0};
        for (size_t i = 0; i < tris.n; i++) {
            Bits left = {0};
            PUSH(m, left, tris.p[i]);
            while (left.n) {
                Bit t = left.p[--left.n]; const Split *s = NULL; int a = 0;
                for (int k = 0; k < 3 && !s; k++) { const Split *x = split_at(mids, key_of(t.v[k], t.v[(k + 1) % 3])); if (x->is) { s = x; a = k; } }
                if (!s) { PUSH(m, out, t); continue; }
                int b = (a + 1) % 3, c = (a + 2) % 3; V2 q = uv2((t.uv[a].c[0] + t.uv[b].c[0]) / 2.f, (t.uv[a].c[1] + t.uv[b].c[1]) / 2.f);
                PUSH(m, left, ((Bit){{t.v[a], s->mid, t.v[c]}, t.of, {t.uv[a], q, t.uv[c]}}));
                PUSH(m, left, ((Bit){{s->mid, t.v[b], t.v[c]}, t.of, {q, t.uv[b], t.uv[c]}}));
            }
        }
        tris = out;
    }
    Tris all = {0}; V2s uvs = {0};
    for (size_t i = 0; i < tris.n; i++) { Tri t; for (int k = 0; k < 3; k++) { t.v[k] = tris.p[i].v[k]; PUSH(m, uvs, tris.p[i].uv[k]); } PUSH(m, all, t); }
    Mesh out = mesh_of_tris(m, p, all);
    set_v2(m, &out, "uv", BY_CORNER, uvs);
    static const char *const NAMES[] = {"wear", "soft", "phase"};
    for (size_t n = 0; n < COUNT(NAMES); n++) {
        Floats *v = f32s(of, NAMES[n]), l = {0};
        if (!v) continue;
        for (size_t i = 0; i < tris.n; i++) PUSH(m, l, AT(*v, tris.p[i].of));
        set_f32(m, &out, NAMES[n], BY_FACE, l);
    }
    return out;
}

/// A wall with its dirt on it.
Mesh grime_lay(Mem *m, Mesh of, const RKit *k, uint8_t part, uint8_t level) {
    if (k->grime <= 0. || !IS(k->what, "wall") || level > 1 || of.from.n < 2) return of;
    const char *mat = kit_mat(k->what, k->kind, part);
    if (mat && !strcmp(mat, "Plaster")) of = finer(m, &of, FINE_ * (level > 0 ? 1.8f : 1.f));
    // The rooms behind it are clean.
    Flags seen = {0}; Floats much = {0};
    SIZED(m, seen, of.at.n);
    memset(seen.p, 0, seen.n * sizeof *seen.p);
    for (size_t f = 0; f + 1 < of.from.n; f++) { size_t a = of.from.p[f], b = of.from.p[f + 1]; if (b - a >= 3 && out_of(of.at, &AT(of.corners, a))) for (size_t c = a; c < b; c++) AT(seen, AT(of.corners, c)) = true; }
    for (size_t i = 0; i < of.at.n; i++) PUSH(m, much, seen.p[i] ? dirt_at(k, k->foot, of.at.p[i].c[0], of.at.p[i].c[2]) : 0.f);
    set_f32(m, &of, "mark:grime", BY_POINT, much);
    return of;
}

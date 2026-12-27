// The C of src/fx/noise.rs.
#include "fx/in.h"

FxNoise *fx_noise(Mem *mem, uint32_t seed, float phase, float turns) {
    FxNoise *n = one_of(mem, sizeof *n);
    n->seed = seed;
    turns = roundf(turns);
    for (uint32_t i = 0; i < FX_SLOPES; i++) {
        V3 g = way_of(seed, i, 0), u = beside(g);
        float often = turns * (luck(seed, i, 2) < 0.3f ? 2.f : 1.f) * (luck(seed, i, 3) < 0.5f ? 1.f : -1.f);
        Turn t = turn_of(TAU_F * often * phase);
        n->slopes[i] = add(mul(g, t.c), mul(u, t.s));
    }
    for (uint32_t i = 0; i < FX_SLOPES; i++) {
        V3 mid, w = way_of(seed, i, 7), u = beside(w), v = cross(w, u);
        for (uint32_t k = 0; k < 3; k++) mid.c[k] = 0.5f + (luck(seed, i, 4 + k) - 0.5f) * 0.5f;
        float often = turns * (luck(seed, i, 9) < 0.5f ? 1.f : -1.f);
        Turn t = turn_of(TAU_F * (often * phase + luck(seed, i, 10)));
        n->points[i] = add(mid, mul(add(mul(u, t.c), mul(v, t.s)), 0.24f));
    }
    return n;
}
static inline uint32_t corner(uint32_t seed, uint32_t x, uint32_t y, uint32_t z) {
    const uint32_t m = FX_WRAP - 1;
    uint32_t h = (x & m) * 0x9e3779b1u ^ (y & m) * 0x85ebca77u ^ (z & m) * 0xc2b2ae3du ^ seed;
    h = (h ^ (h >> 15)) * 0x2c1b3c6du;
    return (h ^ (h >> 13)) >> 7 & (FX_SLOPES - 1);
}
static inline __attribute__((always_inline)) float slope_at(const FxNoise *n, V3 p) {
    V3 f;
    uint32_t i[3];
    float w[3];
    for (int k = 0; k < 3; k++) {
        float down = floorf(p.c[k]), t = p.c[k] - down;
        i[k] = (uint32_t)to_i32(down);
        f.c[k] = t;
        w[k] = t * t * t * (t * (t * 6.f - 15.f) + 10.f);
    }
    float face[2];
    for (uint32_t dz = 0; dz < 2; dz++) {
        float row[2];
        for (uint32_t dy = 0; dy < 2; dy++) {
            float g[2];
            for (uint32_t dx = 0; dx < 2; dx++) {
                const V3 *s = &n->slopes[corner(n->seed, i[0] + dx, i[1] + dy, i[2] + dz)];
                g[dx] = s->c[0] * (f.c[0] - (float)dx) + s->c[1] * (f.c[1] - (float)dy) + s->c[2] * (f.c[2] - (float)dz);
            }
            row[dy] = g[0] + (g[1] - g[0]) * w[0];
        }
        face[dz] = row[0] + (row[1] - row[0]) * w[1];
    }
    return (face[0] + (face[1] - face[0]) * w[2]) * 1.6f;
}
float fx_noise_at(const FxNoise *n, V3 p) { return slope_at(n, p); }
V3 fx_noise_push(const FxNoise *n, V3 p) {
    return v3(slope_at(n, p), slope_at(n, v3(p.c[1] + 5.31f, p.c[2] + 1.7f, p.c[0] + 8.23f)), slope_at(n, v3(p.c[2] + 2.77f, p.c[0] + 11.13f, p.c[1] + 6.41f)));
}
static V3 finer(V3 q) { return v3(q.c[0] * 2.f + 3.7f, q.c[1] * 2.f + 9.1f, q.c[2] * 2.f + 1.3f); }
float fx_noise_cloudy(const FxNoise *n, V3 q, int times_) {
    float sum = 0.f, k = 1.f;
    for (int i = 0; i < times_; i++) { sum += slope_at(n, q) * k; k *= 0.5f; q = finer(q); }
    return sum;
}
float fx_noise_veins(const FxNoise *n, V3 q, int times_) {
    float sum = 0.f, all = 0.f, k = 1.f;
    for (int i = 0; i < times_; i++) {
        float v = 1.f - leastf(fabsf(slope_at(n, q)), 1.f);
        sum += v * v * v * k;
        all += k;
        k *= 0.55f;
        q = finer(q);
    }
    return sum / all;
}
/// How far off a whole layer of cells is, `d` on from the one a place is in.
static float layer(int d, float f) { return p2(d < 0 ? f : d > 0 ? 1.f - f : 0.f); }
void fx_noise_cells(const FxNoise *n, V3 p, float out[2]) {
    V3 f;
    uint32_t i[3];
    for (int k = 0; k < 3; k++) { float down = floorf(p.c[k]); f.c[k] = p.c[k] - down; i[k] = (uint32_t)to_i32(down); }
    float a = 9.f, b = 9.f;
    for (int dz = -1; dz <= 1; dz++) {
        float z2 = layer(dz, f.c[2]);
        if (z2 >= b) continue;          // farther off than what is found already
        for (int dy = -1; dy <= 1; dy++) {
            float y2 = z2 + layer(dy, f.c[1]);
            if (y2 >= b) continue;
            for (int dx = -1; dx <= 1; dx++) {
                if (y2 + layer(dx, f.c[0]) >= b) continue;
                V3 q = n->points[corner(n->seed, i[0] + (uint32_t)dx, i[1] + (uint32_t)dy, i[2] + (uint32_t)dz)];
                V3 to = v3(q.c[0] + (float)dx - f.c[0], q.c[1] + (float)dy - f.c[1], q.c[2] + (float)dz - f.c[2]);
                float d = dot(to, to);
                if (d < a) { b = a; a = d; } else if (d < b) b = d;
            }
        }
    }
    a = sqrtf(a);
    out[0] = a;
    out[1] = sqrtf(b) - a;
}

V3 fx_skin_way(size_t n, size_t i) {
    float x = (float)(i % n) / (float)(n - 1) * 2.f - 1.f, y = (float)(i / n) / (float)(n - 1) * 2.f - 1.f, z = 1.f - fabsf(x) - fabsf(y);
    if (!(z >= 0.f)) { float was = x; x = (1.f - fabsf(y)) * copysignf(1.f, x); y = (1.f - fabsf(was)) * copysignf(1.f, y); }
    return unit(v3(x, y, z));
}
typedef struct { FxSkin *s; FxEach each; const void *of; } Skinned;
static void skin_some(void *of, size_t from, size_t to) {
    Skinned *w = of;
    for (size_t i = from; i < to; i++) AT(w->s->v, i) = w->each(w->of, fx_skin_way(w->s->n, i));
}
FxSkin *fx_skin(Mem *mem, size_t n, FxEach each, const void *of, unsigned threads) {
    if (n < 2) give_up("a skin of no places");
    FxSkin *s = one_of(mem, sizeof *s);
    s->n = n;
    SIZED(mem, s->v, n * n);
    share(n * n, 256, threads, skin_some, &(Skinned){s, each, of});
    return s;
}
FxSkin *fx_skin_for(Mem *mem, float wide_, FxEach each, const void *of, unsigned threads) {
    return fx_skin(mem, whole_of(withinf(wide_ * 3.2f, 24.f, 860.f)), each, of, threads);
}

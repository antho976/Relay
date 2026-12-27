// How thick something hangs in the air: the C of src/fluid/mod.rs.
#include "fluid/fluid.h"

V3 cloud_hi(const Cloud *c) { return v3(c->lo.c[0] + (float)c->n[0] * c->step, c->lo.c[1] + (float)c->n[1] * c->step, c->lo.c[2] + (float)c->n[2] * c->step); }
size_t cloud_bytes(const Cloud *c) { return (c->thick.n + c->heat.n + c->blocks.n) * 4; }

static float between(const Cloud *c, const Floats *v, V3 p) {
    size_t i[3], w = c->n[0], s = c->n[0] * c->n[1];
    float f[3];
    for (int k = 0; k < 3; k++) {
        float q = p.c[k] - 0.5f;
        if (!(q >= 0.f && q < (float)c->n[k] - 1.f)) return 0.f;
        i[k] = (size_t)q;
        f[k] = q - (float)i[k];
    }
    size_t a = i[0] + w * (i[1] + c->n[1] * i[2]);
    const float *e = SPAN(*v, a, s + w + 2);
#define ROW(o) (e[o] + (e[(o) + 1] - e[o]) * f[0])
    float r0 = ROW(0), r1 = ROW(w), r2 = ROW(s), r3 = ROW(s + w), near = r0 + (r1 - r0) * f[1], far = r2 + (r3 - r2) * f[1];
#undef ROW
    return near + (far - near) * f[2];
}
float cloud_at(const Cloud *c, V3 p) { return between(c, &c->thick, p); }
float cloud_hot(const Cloud *c, V3 p) { return c->heat.n ? between(c, &c->heat, p) : 0.f; }

static Floats again(Mem *mem, Floats of) {
    Floats out = {0};
    if (!of.n) return out;
    SIZED(mem, out, of.n);
    copy(out.p, of.p, of.n * sizeof *of.p);
    return out;
}
Cloud cloud_copy(Mem *mem, const Cloud *c) {
    Cloud out = *c;
    out.thick = again(mem, c->thick);
    out.heat = again(mem, c->heat);
    out.blocks = again(mem, c->blocks);
    return out;
}

void cloud_blocked(Mem *mem, Cloud *c) {
    enum { B = CLOUD_BLOCK };
    for (int k = 0; k < 3; k++) c->wide[k] = (c->n[k] + B - 1) / B;
    size_t w = c->wide[0], h = c->wide[1], d = c->wide[2];
    c->blocks = (Floats){0};
    if (!w || !h || !d) return;
    Mem mine;
    mem_open(&mine);
    Floats own = {0};
    SIZED(&mine, own, w * h * d);
    SIZED(mem, c->blocks, w * h * d);
    for (size_t z = 0; z < c->n[2]; z++) for (size_t y = 0; y < c->n[1]; y++) {
        const float *row = SPAN(c->thick, c->n[0] * (y + c->n[1] * z), c->n[0]);
        float *b = SPAN(own, w * (y / B + h * (z / B)), w);
        for (size_t x = 0; x < c->n[0]; x++) b[x / B] = mostf(b[x / B], row[x]);
    }
    // A place read by a block's edge is half the next block's.
    for (size_t z = 0; z < d; z++) for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
        float most_ = 0.f;
        for (size_t c_ = z ? z - 1 : 0; c_ < d && c_ < z + 2; c_++) for (size_t b = y ? y - 1 : 0; b < h && b < y + 2; b++) for (size_t a = x ? x - 1 : 0; a < w && a < x + 2; a++) most_ = mostf(most_, AT(own, a + w * (b + h * c_)));
        AT(c->blocks, x + w * (y + h * z)) = most_;
    }
    mem_close(&mine);
}

static float side(size_t i, size_t n, float rim) {
    float t = leastf(leastf((float)i + 0.5f, (float)n - (float)i - 0.5f) / rim, 1.f);
    return t * t * (3.f - 2.f * t);
}
bool cloud_softened(Mem *mem, const Cloud *c, float comes, Cloud *out) {
    size_t w = c->n[0], h = c->n[1], d = c->n[2];
    float rim = mostf((float)(w < h ? w : h) * 0.16f, 1.f), most_ = 0.f;
    for (size_t i = 0; i < c->blocks.n; i++) most_ = mostf(most_, AT(c->blocks, i));
    bool met = false;
    for (size_t z = 0; z < d && !met; z++) for (size_t i = 0; i < (w > h ? w : h) && !met; i++) {
        size_t at[4][2] = {{i, 1}, {i, h < 2 ? 0 : h - 2}, {1, i}, {w < 2 ? 0 : w - 2, i}};
        for (int k = 0; k < 4; k++) if (at[k][0] < w && at[k][1] < h) met |= AT(c->thick, at[k][0] + w * (at[k][1] + h * z)) > most_ * 0.01f;
    }
    if (!met && comes <= 0.f) return false;
    *out = cloud_copy(mem, c);
    for (size_t z = 0; z < d; z++) {
        float up = 1.f;
        if (comes > 0.f) { float t = withinf((c->lo.c[2] + ((float)z + 0.5f) * c->step) / comes, 0.f, 1.f); up = t * t * (3.f - 2.f * t); }
        for (size_t y = 0; y < h; y++) {
            float k = up * (met ? side(y, h, rim) : 1.f), *row = SPAN(out->thick, w * (y + h * z), w);
            for (size_t x = 0; x < w; x++) {
                // Out of a flame it goes up as wide as that was, and spreads from there: none rolls down beside it.
                float own = 1.f;
                if (comes > 0.f) {
                    float px = c->lo.c[0] + ((float)x + 0.5f) * c->step, py = c->lo.c[1] + ((float)y + 0.5f) * c->step, pz = c->lo.c[2] + ((float)z + 0.5f) * c->step;
                    float t = withinf((1.35f - hypotf(px, py) / (0.35f * comes + 0.42f * mostf(pz, 0.f))) / 0.7f, 0.f, 1.f);
                    own = t * t * (3.f - 2.f * t);
                }
                row[x] *= k * own * (met ? side(x, w, rim) : 1.f);
            }
        }
    }
    cloud_blocked(mem, out);
    return true;
}

// Numbers a solid is made uneven by, and where a picture lies on a triangle. From src/solid.rs.
#include "solid/in.h"

static double hash(int64_t x, int64_t y, int64_t z, uint64_t seed) {
    uint64_t h = seed ^ (uint64_t)x * 0x9E3779B97F4A7C15u ^ (uint64_t)y * 0xC2B2AE3D27D4EB4Fu ^ (uint64_t)z * 0x165667B19E3779F9u;
    return (double)(stirred(h) >> 11) / 9007199254740992. * 2. - 1.;
}
static double one(D3 p, uint64_t seed) {
    double f[3], s = 0.;
    int64_t i[3];
    for (int k = 0; k < 3; k++) {
        double low = floor(p.c[k]), t = p.c[k] - low;
        f[k] = t * t * t * (t * (t * 6. - 15.) + 10.);
        i[k] = whole(low);
    }
    for (int c = 0; c < 8; c++) {
        int o[3] = {c & 1, c >> 1 & 1, c >> 2 & 1};
        double w = 1.;
        for (int k = 0; k < 3; k++) w *= o[k] ? f[k] : 1. - f[k];
        // Past the last whole number it goes on at the first, as the Rust does.
        s += w * hash((int64_t)((uint64_t)i[0] + (uint64_t)o[0]), (int64_t)((uint64_t)i[1] + (uint64_t)o[1]), (int64_t)((uint64_t)i[2] + (uint64_t)o[2]), seed);
    }
    return s;
}
double solid_noise(D3 p, uint64_t seed) {
    D3 q = d3(p.c[0] * 2.03 + 17.1, p.c[1] * 2.03 + 17.1, p.c[2] * 2.03 + 17.1), r = d3(p.c[0] * 4.1 - 9.7, p.c[1] * 4.1 - 9.7, p.c[2] * 4.1 - 9.7);
    return (one(p, seed) + one(q, seed) * 0.5 + one(r, seed) * 0.25) / 1.4;
}

V2 solid_mix(V3 p, const Tri3 *on, const V2 uv[3]) {
    V3 e = sub(on->p[1], on->p[0]), f = sub(on->p[2], on->p[0]), g = sub(p, on->p[0]);
    double ee = (double)dot(e, e), ef = (double)dot(e, f), ff = (double)dot(f, f), eg = (double)dot(e, g), fg = (double)dot(f, g);
    double d = ee * ff - ef * ef;
    if (fabs(d) < 1e-24) return uv[0];
    float s = (float)((ff * eg - ef * fg) / d), t = (float)((ee * fg - ef * eg) / d);
    V2 o;
    for (int k = 0; k < 2; k++) o.c[k] = uv[0].c[k] + (uv[1].c[k] - uv[0].c[k]) * s + (uv[2].c[k] - uv[0].c[k]) * t;
    return o;
}

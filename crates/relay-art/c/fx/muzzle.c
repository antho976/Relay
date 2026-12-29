// What leaves the muzzle of a gun: a tongue of burning gas ahead, tongues to the sides, a glare, and grains of powder that fly on; gone in a
// twentieth of a second, and there again at the next shot.
#include "fx/in.h"

/// One tongue: out of `from` along `d`, `l` long, its widest `r`; torn as the air has it.
static void tongue(Mem *mem, const FxNow *n, const FxNoise *air, V3 from, V3 d, float l, float r, float hot, float lit, float own, FxLines *out) {
    const FxAsk *a = n->ask;
    V3 x = beside(d), y = cross(d, x);
    STRAND(14,
        float bulge = powf(s, 0.55f), aside = 0.13f * a->wild * l * s;
        V3 q = v3(own + s * 2.2f, own * 1.7f, 0.4f);
        is.p = add(add(from, mul(d, l * s)), add(mul(x, aside * fx_noise_at(air, q)), mul(y, aside * fx_noise_at(air, add(q, v3(0.f, 5.3f, 3.1f))))));
        float lumps = 1.f + 0.45f * a->wild * fx_noise_at(air, v3(own * 3.f + s * 5.f, 2.f, own));
        is.r = r * mostf(sinf(PI_F * mostf(leastf(0.12f + 0.88f * bulge, 1.f), 0.f)), 0.05f) * lumps;
        is.c = mul(heat(a->ramp, hot * (1.f - 0.62f * s)), lit * (1.f - 0.55f * s) * lumps););
}
FxGlow fx_muzzle(Mem *mem, const FxNow *n) {
    const FxAsk *a = n->ask;
    FxGlow g = {0};
    const float l = a->size, rate = times_of(n, a->rate), beat = a->round / rate, lasts = leastf(0.05f, beat * 0.6f);
    for (size_t k = 0; k < n->moments; k++) {
        const V3 at = AT(n->here[k].at, 0), d = a->to_eye ? fx_to_eye(n, at) : a->facing, x = beside(d), y = cross(d, x);
        FxLines lines = {0}, *out = &lines;
        // The shot is the one the picture's middle has, or what is seen would be half of one and half of the next.
        const float t = fx_phase(n) * rate, since = part_of(t) * beat + fx_off(n, k), age = since / lasts;
        const uint32_t shot = strewn(a->seed * 7919u ^ which_of(t, rate) * 0x71u ^ 0x3f1a);
        const bool on = age >= -0.5f && age < 1.f;
        const float left = on ? p2(1.f - mostf(age, 0.f)) : 0.f, grown = 0.8f + 0.35f * withinf(age, 0.f, 1.f), size = l * grown * (0.85f + 0.3f * luck(shot, 0, 9));
        Mem own;
        mem_open(&own);
        const FxNoise *air = fx_noise(&own, shot, 0.f, 1.f);
        const uint32_t sides = to_u32(roundf(5.f * a->many));
        if (left > 0.f) {
            // The glare in the air about it, its body, and the white of it at the muzzle.
            spark(mem, out, add(at, mul(d, size * 0.28f)), mul(d, size * 0.2f), size * 0.34f, mul(a->ramp[2], 0.35f * left));
            spark(mem, out, add(at, mul(d, size * 0.12f)), mul(d, size * 0.1f), size * 0.16f, mul(a->ramp[1], 0.9f * left));
            tongue(mem, n, air, at, d, size, size * 0.115f, 0.85f, 1.1f * left, 0.f, out);
            tongue(mem, n, air, at, d, size * 0.62f, size * 0.06f, 1.2f, 2.f * left, 7.f, out);
            for (uint32_t i = 0; i < sides; i++) {
                // Off to the sides and forward, no two as long.
                Turn q = turn_of(TAU_F * ((float)i + 0.55f * luck(shot, i, 1)) / (float)sides);
                const float lean = 0.55f + 0.5f * luck(shot, i, 2), far = size * (0.24f + 0.3f * luck(shot, i, 3));
                V3 w = unit(add(mul(d, lean), add(mul(x, q.c), mul(y, q.s))));
                tongue(mem, n, air, at, w, far, far * 0.15f, 0.8f, 0.9f * left, 13.f + (float)i * 3.7f, out);
                tongue(mem, n, air, at, w, far * 0.55f, far * 0.07f, 1.1f, 1.5f * left, 31.f + (float)i * 3.7f, out);
            }
            spark(mem, out, add(at, mul(d, size * 0.03f)), mul(d, size * 0.05f), size * 0.05f, mul(a->ramp[0], 6.f * left));
        } else for (uint32_t i = 0; i < 2u * (14u * (1u + sides)) + 3u; i++) nothing(mem, out, at);
        // Powder still burning: it outlives the flash, slowed by the air.
        for (uint32_t i = 0, some = to_u32(26.f * a->sparks); i < some; i++) {
#define U(j) luck(shot ^ 0x55, i, j)
            const float goes = 0.07f + 0.12f * U(0), was = since / mostf(goes, 1e-3f);
            if (!in_one(was)) { nothing(mem, out, at); continue; }
            Turn q = turn_of(TAU_F * U(1));
            V3 w = unit(add(d, mul(add(mul(x, q.c), mul(y, q.s)), 0.5f * U(2)))), p[2];
            const float far = l * (0.7f + 2.6f * U(3)), when[2] = {0.18f + 0.82f * was, mostf(0.18f + 0.82f * was - 0.05f, 0.f)};
            for (int e = 0; e < 2; e++) p[e] = add(at, mul(w, far * (1.f - p2(1.f - when[e]))));
            spark(mem, out, p[0], sub(p[1], p[0]), l * (0.004f + 0.007f * U(4)), mul(heat(a->ramp, 0.72f - 0.3f * was), 5.f * (1.f - was)));
#undef U
        }
        mem_close(&own);
        PUSH(mem, g.lines, lines);
    }
    return g;
}

// Numbers for the paths: each pair of choices along a path takes its own scrambled Sobol sequence, seeded by its pixel: the same
// picture every time, however the work was shared between threads. All of it here, to be drawn into the loops that ask. The C of
// src/render/sample.rs.
#pragma once
#include <float.h>
#include "base/vec.h"

#define PI_F 3.14159274101257324219f
#define TAU_F 6.28318548202514648438f
/// f32::to_radians and to_degrees.
static inline float to_radians(float degrees) { return degrees * (PI_F / 180.f); }
static inline float to_degrees(float radians) { return radians * 57.2957795130823208767981548141051703f; }
static inline float signed_as(float size, float sign) { return copysignf(size, sign); }

/// Most samples a pixel can take: the sequence repeats after them.
enum { SAMPLE_MOST = 1 << 14 };

/// `when` is the path's moment, 0 to 1 through the time the picture takes.
typedef struct { uint32_t seed, index, pair; float when; } Sampler;

static inline uint32_t sample_hash(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu;
    return x ^ (x >> 16);
}
/// Owen's scrambling of a number whose bits are turned round.
static inline uint32_t sample_scramble(uint32_t x, uint32_t seed) {
    x += seed; x ^= x * 0x6c50b47cu; x ^= x * 0xb82f1e52u; x ^= x * 0xc7afe638u;
    return x ^ (x * 0x8d22f6e6u);
}
static inline uint32_t bits_round(uint32_t x) {
    x = __builtin_bswap32(x);
    x = (x >> 4 & 0x0f0f0f0fu) | (x & 0x0f0f0f0fu) << 4;
    x = (x >> 2 & 0x33333333u) | (x & 0x33333333u) << 2;
    return (x >> 1 & 0x55555555u) | (x & 0x55555555u) << 1;
}
/// Sobol's second dimension with its bits turned round; the first, so turned, is the index itself.
static inline uint32_t sample_second(uint32_t i) {
    i ^= (i & 0xffff0000u) >> 16; i ^= (i & 0xff00ff00u) >> 8; i ^= (i & 0xf0f0f0f0u) >> 4; i ^= (i & 0xccccccccu) >> 2;
    return i ^ (i & 0xaaaaaaaau) >> 1;
}
static inline float sample_unit(uint32_t x) { return (float)(x >> 8) * (1.f / 16777216.f); }

static inline Sampler sampler(uint32_t x, uint32_t y, uint32_t seed, uint32_t index) { return (Sampler){sample_hash(x ^ sample_hash(y ^ sample_hash(seed))), index, 0, .5f}; }
/// The next pair's own seed, and this sample's place in it.
static inline uint32_t sampler_next(Sampler *r, uint32_t *i) {
    r->pair++;
    uint32_t s = sample_hash(r->seed ^ r->pair * 0x9e3779b9u);
    *i = bits_round(sample_scramble(bits_round(r->index), s)) & (SAMPLE_MOST - 1);
    return s;
}
static inline V2 draw_two(Sampler *r) {
    uint32_t i, s = sampler_next(r, &i);
    return (V2){{sample_unit(bits_round(sample_scramble(i, sample_hash(s ^ 0x51abc04du)))), sample_unit(bits_round(sample_scramble(sample_second(i), sample_hash(s ^ 0xa3c59ac3u))))}};
}
/// The first of the next pair; the other is not used.
static inline float draw_one(Sampler *r) {
    uint32_t i, s = sampler_next(r, &i);
    return sample_unit(bits_round(sample_scramble(i, sample_hash(s ^ 0x51abc04du))));
}
/// Numbers for a path that parts from this one, with none in common.
static inline Sampler sampler_aside(const Sampler *r, uint32_t k) { return (Sampler){sample_hash(r->seed ^ sample_hash(r->pair ^ k * 0x9e3779b9u ^ 0x2545f491u)), r->index, 0, r->when}; }
/// With a moment of its own, spread over a pixel's samples as evenly as the rest, which stays as it was.
static inline Sampler sampler_timed(Sampler r) { Sampler a = sampler_aside(&r, 0x74696d65u); r.when = draw_one(&a); return r; }

/// A point of the unit disc, evenly.
static inline V2 sample_disc(V2 u) { float r = sqrtf(u.c[0]), a = u.c[1] * TAU_F; return (V2){{r * cosf(a), r * sinf(a)}}; }
/// A way out from a flat surface, as much as each is worth to a matte one.
static inline V3 sample_cosine(V2 u) { V2 p = sample_disc(u); float x = p.c[0], y = p.c[1]; return v3(x, y, sqrtf(mostf(1.f - x * x - y * y, 0.f))); }
static inline V3 sample_ball(V2 u) {
    float z = 1.f - 2.f * u.c[0], r = sqrtf(mostf(1.f - z * z, 0.f)), a = u.c[1] * TAU_F;
    return v3(r * cosf(a), r * sinf(a), z);
}
static inline float lum(V3 c) { return c.c[0] * 0.2126f + c.c[1] * 0.7152f + c.c[2] * 0.0722f; }
static inline V3 each_mul(V3 a, V3 b) { return v3(a.c[0] * b.c[0], a.c[1] * b.c[1], a.c[2] * b.c[2]); }
static inline float smooth3(float t) { return t * t * (3.f - 2.f * t); }

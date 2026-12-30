// src/tex/noise.rs in C: patterns by code, each a plain function of a place and a seed. Those ending in `_all` do many places
// at once, eight side by side where the processor can (the same numbers where it cannot), and want `out` as long as `p`.
#pragma once
#include "tex/vec.h"

/// How many steps of a pattern go into a tile each way, for one that must meet itself; 0 for one that need not.
typedef struct { int32_t n[3]; } Wrap;

static inline uint32_t noise_mix(uint32_t h) {
    h ^= h >> 15; h *= 0x2c1b3c6du;
    h ^= h >> 12; h *= 0x297a2d39u;
    return h ^ h >> 15;
}
static inline uint32_t noise_hash(int32_t x, int32_t y, int32_t z, uint32_t seed) {
    return noise_mix((uint32_t)x * 0x8da6b343u ^ (uint32_t)y * 0xd8163841u ^ (uint32_t)z * 0xcb1ab31fu ^ seed * 0x9e3779b9u);
}
/// 0 to 1.
static inline float noise_unit(uint32_t h) { return (float)(h >> 8) / 16777216.f; }
static inline float smoothstep(float t) { t = fwithin(t, 0.f, 1.f); return t * t * (3.f - 2.f * t); }

/// What `noise_rich` is told besides where: layers; each one's strength times the one before; how far the place itself is moved
/// about first, in cells; a pixel's share of a cell (layers finer than two pixels fade out).
typedef struct { uint32_t octaves; float gain, warp; uint32_t seed; float px; } Rich;
enum { NOISE_MOST = 12 };              // the most layers it lays over each other
#define NOISE_STREAKS 14.f             // how many streaks lie side by side across a patch that was rubbed one way

float noise_smooth(V3 p, uint32_t seed, Wrap w);
void noise_smooth_all(V3s p, uint32_t seed, Wrap w, Floats out);
void noise_fbm(V3s p, uint32_t octaves, uint32_t seed, Wrap w, Floats out);
void noise_rich(V3s p, Rich r, Wrap w, Floats out);
/// Where each place is after the warp; `out` may be `p`.
void noise_places(V3s p, Rich r, Wrap w, V3s out);

void noise_grit(V3s p, float share, float px, uint32_t seed, Wrap w, Floats out);
void noise_crystals(V3s p, float px, uint32_t seed, Wrap w, Floats out);
/// What broke in plates, and some of those again, up to `levels` (tex/plate.c). `p` in cells, `by`: how many cells a metre each way; `size`, `wide` (of the
/// widest crack) and `px` in metres; `share` of the places a crack could run where there is one; `salt`: other numbers for the same plates.
enum { PLATES_MOST = 3 };
typedef struct { uint32_t levels, seed, salt; float by[3], size, wide, share, px; } Brittle;
/// `own`: a number of each plate's, 0 to 1; `crack`: how much of a pixel is one. Either may be an empty list.
void noise_plates(V3s p, Brittle r, Wrap w, Floats own, Floats crack);
void noise_facets(V3s p, uint32_t seed, Wrap w, Floats out);
/// The nearest scattered point, the second, and a number of the nearest's own; `second` and `own` may be empty lists.
void noise_cells(V3s p, uint32_t seed, Wrap w, Floats out, Floats second, Numbers own);
void noise_spots(V3s p, float share, uint32_t seed, Wrap w, Floats out);
void noise_scratches(V2s p, float wide, float px, float share, uint32_t seed, Wrap w, Floats out);
/// `n`: which way each place faces; `layers`: how strong each doubling of the streaks' fineness is.
void noise_strokes(V3s p, V3s n, Floats layers, uint32_t seed, Wrap w, Floats out);
/// `p` where, `n` which way out, `way` which way they run; none is asked for where `on` is 0.
void noise_furrows(Bytes on, V3s p, V3s n, V3s way, float length, float wide, uint32_t seed, Floats out);
void noise_knit(V2s p, Floats out);
/// How high the thread on top stands, or (`up`) 1 where it is the one that runs up.
void noise_weave(V2s p, int32_t over, bool up, Floats out);

/// How high, and a number for the one on top.
typedef struct { float high, own; } Fallen;
Fallen noise_fallen(V2 p, float wide, float share, uint32_t seed, Wrap w);
float noise_veins(V3 p, float push, float thick, uint32_t seed, bool tile);
typedef struct { float in; uint32_t own; } Brick;
Brick noise_bricks(V2 p, float length, float shift, uint32_t seed, Wrap w);
float noise_head(V2 p, float length, float shift, uint32_t seed, int32_t rows);
float noise_wood(V3 p, float ring, float wild, uint32_t seed);
float noise_sheet(V3 p, float ring, float wild, uint32_t seed, float tile);
typedef struct { float dark, knot; } Log;
Log noise_log(V3 p, float ring, float wild, float knots, uint32_t seed, float tile);

// What the files of c/serpent say to each other.
#pragma once
#include "serpent/serpent.h"

#ifndef PIf
#define PIf 3.14159265358979323846264338327950288f
#endif
#define COUNT_OF(a) (sizeof(a) / sizeof *(a))
/// Points and triangles as they are put down, and whether a mesh of them is seen from outside.
typedef struct { Mem *m; V3s pts; Tris tris; } SnakeSoup;
static inline uint32_t snake_point(SnakeSoup *o, V3 p) { PUSH(o->m, o->pts, p); return (uint32_t)o->pts.n - 1; }
/// Told as they go round from the back over the left, looked at from behind: that is turned about here, so that it is seen from outside.
static inline void snake_tri(SnakeSoup *o, uint32_t a, uint32_t b, uint32_t c) { if (a != b && b != c && a != c) PUSH(o->m, o->tris, (Tri){{a, c, b}}); }
/// Two lines of `n` points each, from `a` and from `b` on; `shut`: the last goes on to the first. Seen from outside where b lies to the nose of a and they go round to the left.
void snake_strip(SnakeSoup *o, uint32_t a, uint32_t b, size_t n, bool shut);
/// Two closed lines of any many points, each begun at the same side.
void snake_zip(SnakeSoup *o, uint32_t a, size_t na, uint32_t b, size_t nb);
void snake_fan(SnakeSoup *o, uint32_t mid, uint32_t a, size_t n, bool ahead);        // ahead: `mid` lies to the nose of the ring
/// A bent cone from a place, thinner to its tip; `bend`: where its tip leans, beside its length.
void snake_spike(SnakeSoup *o, V3 at, V3 way, V3 bend, float long_, float r, size_t sides, size_t rows);
void snake_ball(SnakeSoup *o, V3 at, V3 way, V3 size, size_t sides, size_t rows);     // its pole looks along `way`; size: across, across, along
/// So many places from a to b, closer together where `dense` is large.
Floats snake_spread(Mem *m, float a, float b, size_t n, float (*dense)(const void *of, float t), const void *of);

/// A cross section of a body: how wide, how high over its middle and how deep under it.
typedef struct { float half, top, under; } Section;
Section serpent_section(const SerpentMade *s, float far);
V3 serpent_place(const SerpentMade *s, float far, float round);                   // round: radians from its back over its left

// ---- skull.c
typedef struct { float half, top, under, box, lip, gap; } SkullRing;
SkullRing snake_ring(const SerpentMade *s, float t);
V3 snake_out(const SerpentMade *s, float t, float phi, bool low);              // a place on its skin, in the figure's space; phi: from the left lip over it to the right one
void snake_skin(const SerpentMade *s, SnakeSoup *o, uint32_t neck, size_t sides);   // goes on from the last ring of the body
void snake_mouth(const SerpentMade *s, SnakeSoup *o);
void snake_teeth(const SerpentMade *s, SnakeSoup *o, bool low);
void snake_fang(const SerpentMade *s, SnakeSoup *o, bool left);
void snake_tongue(const SerpentMade *s, SnakeSoup *o);
V3 snake_hinge(const SerpentMade *s, float t, float x, float z);               // a place in the head
V3 snake_fang_at(const SerpentMade *s, bool left);
#define SKULL_NOSE_LOW .965f                                                   // how far the lower jaw goes
#define FOLDS .15f                                                              // a fang longer than this folds back

static inline float hashed(uint32_t a, uint32_t b, uint32_t c) {
    uint32_t h = a * 0x9e3779b9u ^ (b * 0x85ebca6bu + 0x7f4a7c15u) ^ (c * 0xc2b2ae35u);
    h = (h ^ h >> 16) * 0x7feb352du; h = (h ^ h >> 15) * 0x846ca68bu; h ^= h >> 16;
    return (float)(h >> 8) / 16777216.f;
}

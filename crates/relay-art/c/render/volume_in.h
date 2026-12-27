// What volume.c and volume_light.c share.
#pragma once
#include "render/volume.h"

/// Even places in the world, each with some light; `per` so many of them to a metre.
typedef struct { size_t n[3]; V3 lo, per; Cell4s v; } AirRoom;
/// The eye's own net through the haze: columns of its picture, each in so many depths. `sums`: from the eye to each depth (one more of them
/// than places) the light the haze sends from there on to the eye, and how much of what is behind gets through.
typedef struct { bool is; Eye eye; size_t n[3]; float near, far; Cell4s v, sums; } AirNet;
/// A cloud where it hangs, with what is known of the light in it. `soft`: half as many places each way, for shadows and what is far from the
/// eye. `eye`: lamps' light as it goes on to the eye; `lamps`: what comes from lamps, all ways alike; `rest`: all else. `fire`: what burns in
/// it, or null, and which of the picture's lights that is.
typedef struct { Puff puff; Floats soft; size_t soft_n[3]; V3 lo, hi; float step; AirRoom eye, lamps, rest; const Flame *fire; size_t light; } AirHung;
LIST(AirHung, AirHungs);
struct Air {
    Mem *mem;
    unsigned threads;
    bool hazy;
    Haze haze;
    AirNet net;
    AirRoom lamps, rest;
    AirHungs hung;
    const Stir *stir;
    float fine;
    SceneAir told;
};

static inline V3 along_ray(V3 o, V3 d, float t) { return add(o, mul(d, t)); }
static inline V3 room_at(const AirRoom *r, V3 p) {
    AirLook l = air_look(r->v, r->n);
    Cell4 v = f4_to(air_at(&l, _mm_setr_ps((p.c[0] - r->lo.c[0]) * r->per.c[0], (p.c[1] - r->lo.c[1]) * r->per.c[1], (p.c[2] - r->lo.c[2]) * r->per.c[2], 0.f)));
    return v3(v.c[0], v.c[1], v.c[2]);
}
/// How much of a haze there is by how far from its middle.
static inline float haze_within(const Haze *h, V3 p) { V3 q = sub(p, h->mid); float k = mostf(1.f - dot(q, q) / (h->reach * h->reach), 0.f); return k * k; }
static inline float layer_at(const HazeLayer *l, V3 p) {
    return l->thick * (!l->lies || p.c[2] <= l->low[0] ? 1.f : expf(-(p.c[2] - l->low[0]) / l->low[1] * 0.693147180559945309417f));
}
/// Its colour at a place in `h`: with how much it has there of that far off.
static inline V3 layer_color(const HazeLayer *l, const Haze *h, V3 p) {
    if (!l->far.is) return l->color;
    float t = withinf(dot(sub(p, h->sharp), h->turns) / h->turned, 0.f, 1.f);
    t = t * t * (3.f - 2.f * t);
    V3 o;
    for (int k = 0; k < 3; k++) o.c[k] = l->color.c[k] + (l->far.at.c[k] - l->color.c[k]) * t;
    return o;
}
float haze_even(const Haze *h, V3 p);                                     // how thick all of it is at a place, billows left out
float haze_lets(const Haze *h, V3 o, V3 d, float far);                    // how much of the light gets from one end to the other
size_t volume_rounds(const Air *a);                                            // how many times over its light is thrown on
float hung_softly(const AirHung *h, V3 p);
F4 airnet_sum(const AirNet *n, V3 p);                                        // all that the haze sends from before `p`, and how much of what is at `p` gets through it

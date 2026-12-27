// A sky with weather in it: the air's own light by where the sun stands, and clouds with volume lit by it. It lights a picture, is what
// is seen behind it, and is written out as a .hdr. The C of src/render/sky.rs, but for the reading of what is asked (`ask`'s) and for
// keeping a sky from one picture to the next (whoever draws').
#pragma once
#include "render/eye.h"
#include "render/light.h"

/// A block of noise that meets itself on every side, SKY_GRAIN places a side: smooth hills, and how far it is to the nearest of scattered
/// points. Made once by whoever draws, and handed in.
enum { SKY_GRAIN = 96, SKY_HEAPS = 45 * 45 };
typedef struct { V2s v; } SkyGrain;
void sky_grain(Mem *m, unsigned threads, SkyGrain *out);

/// What lies between near and far: metres till two thirds of a thing are hidden; mist that lies low, how high it goes, how far one sees in
/// it and the height it lies at; `flat`, with a top like water.
typedef struct { float far, mist, thick; MaybeF level; float flat, uneven; MaybeF billows; MaybeV3 color; float rays; } AirAsk;
/// A kind of sky: the sun where it is unless said; how much heaped clouds take, how wide one is and how much higher than wide; a layer's
/// share, height and thickness; ice over all; dust; and the air it has.
typedef struct { float sun[2], heaps, wide, tall, layer, high, thick, veil, dust; const char *air; } SkyKind;
/// false: none is called so.
bool sky_kind(const char *name, SkyKind *out);
bool sky_air(const char *name, AirAsk *out);

/// `sun`: degrees to the right of straight ahead, and over the horizon; `ahead`: the way straight ahead is, from +Y to the right.
typedef struct {
    const char *kind;
    float sun[2], clouds, size;
    MaybeF high;
    uint32_t seed;
    float wind, warm, power, stars, hazy;
    bool aired;                // whether `air` is said
    AirAsk air;
    float ranges;
    bool hold;
    float ahead;
} SkyAsk;
V3 sky_way(const SkyAsk *a);

/// How much light gets through the air from a height by the way's cosine, and what is thrown about many times.
typedef struct { float dust; V3s lets, many; } Skyward;
typedef struct { float x[8], y[8], z[8], r[8]; } Balls;
LIST(Balls, Ballses);
/// One heaped cloud: balls on a flat foot, all of it in a ball of its own.
typedef struct { V3 mid; float reach, foot, top, grain; V3 seed; Ballses balls; } Heap;
LIST(Heap, Heaps);
/// Clouds in a layer that the wind has drawn out and torn.
typedef struct { float high, thick, much, wide, wind[2]; V3 seed; } Shreds;
/// A sky, ready to be looked at. `sun`: on a place that faces it; `shade`: the light of all the rest on the mean.
typedef struct {
    SkyAsk ask;
    const SkyGrain *grain;
    V3 way, sun, shade;
    Skyward air;
    V3 on_clouds;
    Heaps heaps;
    bool layered;
    Shreds layer;
    float veil, low, turn;     // low: how low the sun is, 0 to 1; turn: the way to it, round
    V3 by;
    V3s clear;                 // the clear sky by turn from the sun and height
    bool moon;
    V3 under;                  // what the lamps of a town throw on the foot of its clouds
} Weather;
/// Keeps `g`. `a->kind` is one there is.
void sky_weather(Mem *m, const SkyAsk *a, const SkyGrain *g, unsigned threads, Weather *out);
V3 sky_open(const Weather *w, V3 d);
/// The sky just over the horizon that way: what far things fade to.
V3 sky_edge(const Weather *w, V3 d);
/// The clouds along a way: their light, and how much of what is behind gets through. `fine`: how wide what is looked at is, a metre off;
/// `u`: where between two steps it starts.
V3 sky_clouds(const Weather *w, V3 d, float fine, float u, float *left);
/// All that is seen that way: with stars, and with the sun's own disc.
V3 sky_seen(const Weather *w, V3 d, float fine, float u, bool stars, bool disc);
V3 sky_disc(const Weather *w);
float sky_hid(const Weather *w);
Light sky_light(const Weather *w);
V3s sky_round(Mem *m, const Weather *w, size_t wide, bool sharp, unsigned threads);
World sky_world(Mem *m, const Weather *w, size_t wide, unsigned threads);

/// What an eye sees behind all else.
typedef struct { size_t n[2]; V3s px; Eye eye; } Plate;
Plate sky_plate(Mem *m, const Weather *w, const Eye *eye, const uint32_t size[2], unsigned threads);
bool sky_plate_see(const Plate *p, V3 d, V3 *out);
/// A Radiance .hdr, its rows packed.
Bytes sky_hdr(Mem *m, size_t wide, size_t high, const V3s *px);

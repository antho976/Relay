// How a thin layer that shrinks on what is under it cracks: paint, glaze, varnish, mud, a dried hide. One crack after another, each where the pull is the first to be more than the
// layer bears, across that pull, until it meets an older one or the pull is spent. A crack takes away the pull across itself, the more the nearer, over a few thicknesses; what is left
// beside it runs along it, and so the next one comes in at a right angle and ends there, and how far apart they stand follows how thick the layer is. Nothing here is drawn by a net.
//
// The layer lies on the skin of a mesh, whole by its places (weld it first). Where that ends or turns sharply the layer ends too.
#pragma once
#include "base/vec.h"

/// Places strewn evenly over the skin, several to a plate. A crack begins at one of these; what is told of the layer is told here.
typedef struct {
    V3s at; Ids tri;            // where, and on which triangle
    Floats pull;                // how hard it is drawn here, 1 as usual, 0: there is no layer
    Floats bear;                // how much it bears here before it cracks, 1 as usual
    Floats deep;                // metres over which a crack takes the pull away
    V3s grain;                  // which way what is under it grows; none of these, or (0, 0, 0): no way
} CrazeSites;
/// `across`: how hard it is drawn across the grain for one along it. `far`: the pull at the end, for the first crack's. `rough`: how crooked they run. `sharp`: cosine of the turn at which it ends.
typedef struct { double across, far, rough, sharp; uint64_t seed; } Craze;

typedef struct { V3 a, b, n; float born, open; uint32_t crack, side[2]; } CrazeBit;     // a piece of a crack: when it came, 1 to far; the pull it let go; the plates left and right of it, seen from outside
typedef struct { V3 at; float born, old; uint32_t bit, on; } CrazeMeet;                 // where a crack ended on an older one: its last bit, and that of the older that ends there and goes on in the next
LIST(CrazeBit, CrazeBits);
LIST(CrazeMeet, CrazeMeets);
typedef struct { CrazeBits bits; CrazeMeets meets; Ids plate; uint32_t plates, cracks; } Crazed;         // plate: by site, UINT32_MAX where there is no layer
enum { CRAZE_SITES = 16000000 };
/// The same on one thread and on many. Triangles are of places that are there, sites on triangles that are there.
Crazed craze_all(Mem *m, const V3s *at, const Tris *f, const CrazeSites *on, const Craze *how, unsigned threads);

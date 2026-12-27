// src/rig/human/growth.rs in C (but its lashes, which are real): where hair grows on a face and which way it lies, on the usual head in its
// centimetres, so that it holds for every head made from it.
#pragma once
#include "mesh/bvh.h"

/// Handed in by the part that makes bodies (src/rig/human/bust.rs, `base`): the usual head's skin as triangles (`still`), what lies over each
/// (`over`), and the points Ef and Eg of the loops 1, 2, 4, 6 and 7 round the eye's socket, between which the brow lies (`on`).
typedef struct { Tri3s tris, over; V3 low[5], high[5]; } GrowthHead;
typedef struct { Tri3s tris, over; V3s out; Bvh tree; V3 brow[2][33]; } GrowthGround;     // `out`: how each triangle faces; `brow`: its line, hers and his
GrowthGround *growth_ground(Mem *m, const GrowthHead *h, unsigned threads);

V3 growth_onto(const GrowthGround *g, V3 q);           // the nearest place on the skin, on either side
V3 growth_out(const GrowthGround *g, V3 q);            // the way out there
V3 growth_front(const GrowthGround *g, V3 q);          // the skin right behind a place as seen from ahead
/// A place, the way out, a number to go on with.
typedef struct { V3 at, out; int32_t own; } GrowthSpot;
LIST(GrowthSpot, GrowthSpots);
/// Places strewn `many` a square centimetre where `thick` (told the place and what is over it) lets them, on both sides.
GrowthSpots growth_strewn(Mem *m, const GrowthGround *g, float many, uint32_t seed, float (*thick)(V3 q, V3 over));

V3 growth_brow_at(const GrowthGround *g, float t, float masc);         // along the brow, 0 at the nose to 1
float growth_brow_wide(float t, float masc);                           // half as wide as it is there
float growth_brow(const GrowthGround *g, V3 q, float masc);            // how thick it grows, 0 to 1
float growth_off_brow(const GrowthGround *g, V3 q, float masc, float *along);     // how far a place is from its line, and where along it that is
float growth_hairline(V3 q);                                           // how far above where the scalp's hair begins a place is; less than 0 on the face and neck
float growth_scalp(V3 q, float ear);
float growth_beard(V3 q, float lip, float ear);
V3 growth_way(V3 q, bool scalp);                                       // which way a hair lies, about

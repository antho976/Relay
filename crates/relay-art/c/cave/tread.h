// Where one can walk: a body goes from a place on over what an engine collides with, and comes back with what it found. Asked of the hulls that are
// exported, not of the triangles that are seen.
//
//   TreadTold t = cavern_tread(&mem, blocks, n, &(TreadBody){.wide = .6f, .high = 1.8f, .step = .45f, .slope = 45.f}, from, to, many);
#pragma once
#include "mesh/mesh.h"

/// One convex hull where it stands.
typedef struct { const Mesh *hull; Xf at; } TreadBlock;
LIST(TreadBlock, TreadBlocks);
/// How wide and high one is, how high a step one takes and how steep one goes. Metres and degrees.
typedef struct { float wide, high, step, slope; } TreadBody;
/// How one gets to a place: how long the way is, how high and wide it is where that is least, and where.
typedef struct { V3 to; bool there; float long_, high, wide; V3 low, narrow; } TreadWay;
LIST(TreadWay, TreadWays);
/// `why`: one cannot stand where it begins. `area`: of all floor one gets to; how low it is anywhere, its highest step; the far end of it; the places where
/// one would fall, each with how far (0: there is no floor under it at all); the ways to the places that were asked about.
typedef struct { const char *why; V3 from, far; float area, high, step; V3 low, stepped; float far_long; V3s falls; Floats deep; TreadWays ways; float cell; } TreadTold;
TreadTold cavern_tread(Mem *m, const TreadBlock *of, size_t n, const TreadBody *body, V3 from, const V3 *to, size_t many);

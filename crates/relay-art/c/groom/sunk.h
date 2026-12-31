// Lines cut into a skin that its own hair hides: closed lids, a mouth, the side of a nose. sunk.c finds them by the skin alone, then asks how much of each
// is still seen through the hairs that stand over it.
#pragma once
#include "mesh/mesh.h"

/// Hairs, each of so many points as `counts` says, two and more, how wide each is at each point, metres, and of what colour there, linear.
typedef struct GroomOver { const V3 *at; const uint32_t *counts; const float *wide; const V3 *color; size_t many; } GroomOver;
/// One line. from, over, to: its ends and a place between; deep, and thick, the hair over its bottom: metres; seen: the share of its bottom that is seen from
/// outside; reach: with no hair rooted nearer to it than this three quarters and more of it are.
typedef struct { V3 from, over, to; float long_, deep, thick, seen, reach; } GroomSunk;
LIST(GroomSunk, GroomSunks);
/// The lines of `skin`, of triangles, that these hairs hide and somebody would miss, the longest first. Its layer "hue" (V3 by point, as a screen has colours)
/// is what is painted on it, if anything is.
GroomSunks groom_sunk(Mem *m, const Mesh *skin, const GroomOver *hair, unsigned threads);

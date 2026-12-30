// The smooth form a mesh of flat triangles stands for: curved patches between its points, that meet its corners' own directions. Rays that
// look for hollows go against this, or each fold between two flat faces would be a hollow of its own.
#pragma once
#include "paint/bake.h"

/// One triangle as a cubic patch, in `steps` by `steps` flat ones.
typedef struct { V3 c[10]; uint32_t steps; float bow; } Patch;
LIST(Patch, Patches);
/// `of`: for each face its patch, NONE for one that is flat.
typedef struct { Ids of; Patches patches; } Curved;
/// What bends within `reach` more than a ray can miss. No patches at all where nothing does.
Curved smoothed_new(Mem *m, const Model *model, float reach, unsigned threads);
void smoothed_put(Mem *m, const Patch *p, Tri3s *out);
/// Where a place of the flat face lies on those triangles, and which way the form faces there (as `n` does, that way round).
V3 smoothed_at(const Patch *p, const V3 corner[3], V3 at, V3 *n);

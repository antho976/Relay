// What paint knows a bird's feathers by. Those with a shape of their own (quill.c) say at each point where on them it is; those that are only
// drawn on its skin are strewn over it and lie as bird_lie has them. The same eight numbers come of both, so that one coat covers all.
//
//   A coat's `marks`: 48 letters, three for each sort of feather (BirdZone): the first sixteen how it is marked (plume.c, MARKS), the next
//   how pale its edge is, 0 to 9, the last how much it shines.
#pragma once
#include "bird/bird.h"
#include "stuff/plume.h"

/// `still`: the six numbers of quill.c at each place, NULL where there are none.
const void *bird_plumes(Mem *m, const RBird *of, V3s at, Tris tris, unsigned threads);
void bird_plume(const RBird *of, Text marks, const void *laid, V3s p, V3s n, const float (*still)[6], float px, PlumeSaid *out);

/// All the coats of one (looks.c), by its materials.
bool bird_looks(Mem *m, const RBirdRecipe *r, const BirdLooks *k, RTextMats *out, const char **why);

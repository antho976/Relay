// What the files that finish an asset share.
#pragma once
#include "mesh/bvh.h"
#include "model/in.h"

LIST(uint64_t, U64s);
/// A smooth edge between two facets: the fans at its ends, where they are, and its facets.
typedef struct { uint32_t fans[2]; V3 at[2]; uint32_t facets[2]; } BentLine;
LIST(BentLine, BentLines);
/// Mends `normal` (by fan). `by_fan`: each fan above each facet it has, in order.
void finish_mend(Mem *mem, V3s *normal, U64s by_fan, BentLines lines, const Mesh *m, const V3s *face_n);
/// How shut in every point is, by 14 rays. `kept` may be NULL.
Floats hollow_all(Mem *mem, const Mesh *tri, V3s vn, float reach, Hollows *kept, unsigned threads);
Floats finish_asked(Mem *mem, const Wide *tree, V3s at, V3s vn, float reach, unsigned threads);

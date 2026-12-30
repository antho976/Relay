// The wet line: where a lid rises from the eye tears stand in the corner between them, and that thin bright rim is what sets an eye into its head.
#pragma once
#include "globe/globe.h"
#include "mesh/mesh.h"

/// Lays it along whatever of `round` touches the clear skin of the eyes at `at`, or nearly does, and adds it to `clear`, their mesh. Answers how many triangles;
/// 0: nothing lies on them.
size_t globe_wet(Mem *m, const GlobeEye *e, const GlobeStand *at, size_t n, const Mesh *const *round, size_t many, Mesh *clear);

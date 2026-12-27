// A thing put down: on which of its sides it lies still, and whether as it was placed it would fall over. The C of src/render/rest.rs.
#pragma once
#include "mesh/mesh.h"

/// Handed in: the convex hull of points, its corners and its triangles, facing out (`hull_sound` of solid/hull.h). False: there is none.
typedef bool (*RestHull)(Mem *m, V3s points, V3s *at, Tris *tris);
/// Where a mesh of triangles lies still, from how it was turned: the least turn that puts it on a side it does not fall from, lying on z = 0 with its
/// weight over the place where that was. False: it has no such side.
bool lain_down(const Mesh *a, const Xf *put, V3 turned, RestHull hull, Xf *out);
/// What is wrong with how it stands on a floor `*up` metres under the place it was put at; the floor is under the lowest of it where `up`
/// is null. False: it would stay.
typedef struct { char c[160]; } RestSaid;
bool lain_wrong(const Mesh *a, const Xf *put, V3 turned, float scale, const float *up, RestHull hull, RestSaid *out);

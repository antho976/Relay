// What a clip's scene has round the body, in the picture of that clip: the bench under one who sits, the cup in a hand. The C of
// src/render/around.rs, but for what wants a figure and its clip: where something carried is in each frame, and which things those are.
#pragma once
#include "mesh/mesh.h"

/// Whether two boxes are so much in one another, each a little thick, that they are one thing: what the picture has there already, an
/// asset that is the bench, takes a thing's place.
bool around_same(const Box3 *a, const Box3 *b);
/// Points as they are put, in a box; of none it is inside out.
Box3 around_box(const V3s *at, const Xf *put);
/// A thing of a scene as one of a picture: welded, all of its first material, with a normal a corner that is round over what bends
/// little and sharp at an edge.
Mesh around_mesh(Mem *m, const Mesh *a, unsigned threads);

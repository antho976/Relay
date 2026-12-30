// The same thing in many places: a wood, a meadow, a scree. Its triangles are held once, where they are in the thing itself, and each
// place is a few numbers; a ray is taken into the thing's own space and looks there. The C of src/render/crowd.rs.
#pragma once
#include "mesh/bvh.h"
#include "mesh/mesh.h"
#include "render/light.h"

/// One of a crowd: where it is, and what its colours are times.
typedef struct { Put34 xf; Rgba tint; } Twin;
LIST(Twin, Twins);

/// Where a ray met a triangle, and where on it: `u` towards its second corner, `v` its third; `of`: which of the scene's copies it is
/// on, ONCE for what is there once.
typedef struct { float t, u, v; uint32_t tri, of; } CrowdMet;
#define ONCE UINT32_MAX
typedef bool (*OnSees)(void *of, const CrowdMet *m);

/// A thing that is there many times: its tree, which of the scene's triangles is its first, and which it was of those given.
typedef struct { Wide tree; uint32_t first, of; } CrowdKind;
LIST(CrowdKind, CrowdKinds);
/// One of them put: from its own space to the world and from the world to its own.
typedef struct { Put34 out, back; uint32_t kind; Rgba tint; } CrowdPut;
LIST(CrowdPut, CrowdPuts);
typedef struct { CrowdKinds kinds; CrowdPuts put; Edges parts; Boxes tree; } Crowd;

typedef struct { Xf xf; Rgba tint; } CrowdPlace;
LIST(CrowdPlace, CrowdPlaces);
typedef struct { TriPlaces tris; uint32_t first; CrowdPlaces places; } CrowdMany;
LIST(CrowdMany, CrowdManys);

/// `more`: how many more boxes than things its tree may have, CROWD_MORE for a picture's.
#define CROWD_MORE ((size_t)1 << 17)
Crowd crowd_new(Mem *m, CrowdManys of, size_t more, unsigned threads);
bool crowd_first(const Crowd *c, V3 o, V3 d, float far, OnSees sees, void *of, CrowdMet *out);
bool crowd_passes(const Crowd *c, V3 o, V3 d, float far, OnSees lets, void *of);
Tri3 crowd_corners(const Crowd *c, uint32_t of, const Tri3 *t);
Tri3 crowd_ways(const Crowd *c, uint32_t of, const Tri3 *n);

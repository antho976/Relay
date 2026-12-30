// What the files of c/open share.
#pragma once
#include "open/open.h"
#include "base/sort.h"
#include "mesh/bvh.h"
#include "mesh/winding.h"
#include <float.h>
#include <stdio.h>
#include <stdlib.h>

#ifndef COPY_OF
#define COPY_OF(m, list) ({ __auto_type c_ = (list); __typeof__(c_) o_ = {0}; SIZED(m, o_, c_.n); copy(o_.p, c_.p, c_.n * sizeof *c_.p); o_; })
#endif
/// A point or a corner made between two that were: `t` of the way from `a` to `b`; one that was there is itself twice.
typedef struct { uint32_t a, b; float t; } OpenMid;
LIST(OpenMid, OpenMids);
/// The values of a layer at such places.
Data open_mixed(Mem *m, const Data *d, OpenMids at);
Hang open_hang_mixed(const Hang *a, const Hang *b, float t);
/// The mesh with other points, corners and faces, each told by which it was; its layers go along. `face`: which face each now is of. All triangles.
Mesh open_made(Mem *m, const Mesh *of, OpenMids points, OpenMids corners, Ids corner_at, Ids face);
const Ids *open_ids(const Mesh *mesh, const char *name, uint32_t by);      // a layer of whole numbers; NULL for none
static inline V3 open_face(const Mesh *g, size_t t) {                      // its normal, as long as it is large
    const uint32_t *v = &AT(g->corners, t * 3 + 2) - 2;
    const V3 a = AT(g->at, v[0]);
    return cross(sub(AT(g->at, v[1]), a), sub(AT(g->at, v[2]), a));
}
static inline Tri3 open_tri(const Mesh *g, size_t t) { const uint32_t *v = &AT(g->corners, t * 3 + 2) - 2; return (Tri3){{AT(g->at, v[0]), AT(g->at, v[1]), AT(g->at, v[2])}}; }
/// Edges by their two points in `same`, each with the face it is of: in order.
typedef struct { uint32_t lo, hi, face; bool turned; } OpenEdge;           // turned: the face goes along it from the higher to the lower
LIST(OpenEdge, OpenEdges);
OpenEdges open_edges(Mem *m, const Mesh *g, Ids same, const Flags *some);
void open_layer(Mem *m, Mesh *to, const char *name, uint32_t by, Data d);
/// How far a place is from a line of points that closes, and the nearest place on it; how far such a line lies about its middle.
float open_ring_far(const V3s *r, V3 p, V3 *at);
float open_ring_wide(const V3s *r);
bool open_filled(Mem *m, const V3s *ring, Tris *out);                     // part.c
/// Triangles in `may` that go over the line where `g`, one a point, is 0 cut in two there; `in`: by face then, whether it is above. A point within `snap` of 0 is put on it: its `g` is 0 after.
void open_cut(Mem *m, Figure *f, Floats g, Flags may, float snap, Flags *in);

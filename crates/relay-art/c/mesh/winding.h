// Inside or outside by how often a surface goes round a point, not by which way the nearest triangle looks: src/winding.rs of
// crates/relay-mesh. A closed skin gives 1 inside and 0 outside; over a half is inside, whatever holes it has.
#pragma once
#include "mesh/mesh.h"

/// A cluster of triangles: far off it stands for them as one small magnet.
typedef struct {
    V3 at;
    float far2;              // farther than this from `at` (squared) the two moments below do for it
    V3 way;                  // the sum of its triangles' normals, each as long as the triangle is large
    V3 turn[3];              // the sum of (middle - `at`) times normal, row by row
    uint32_t first, count;   // a leaf's triangles; else the right child (the left comes next) and 0
} WindNode;
LIST(WindNode, WindNodes);
typedef struct { WindNodes nodes; Tri3s tris; } Winding;

Winding winding_new(Mem *mem, Tri3s tris, unsigned threads);      // triangles with a corner that is no number are left out
Winding winding_of(Mem *mem, const Mesh *m, unsigned threads);
/// The triangle whose middle is the k-th along an axis put at k, those before it before it: in the order the Rust leaves them.
void tris_select(Tri3s t, int axis, size_t k);
float winding_at(const Winding *w, V3 p);
static inline bool winding_inside(const Winding *w, V3 p) { return winding_at(w, p) > 0.5f; }
static inline size_t winding_bytes(const Winding *w) { return w->nodes.n * sizeof(WindNode) + w->tris.n * 36; }

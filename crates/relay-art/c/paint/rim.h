// src/tex/rim.rs in C: the edges a shape has, to the pixel: how near the next that stands out is, and the next that lies in.
#pragma once
#include "mesh/mesh.h"
#include "tex/field.h"

typedef struct Rims Rims;
/// `reach`: the farthest any field asks. What bends more gently than that is a round and no edge. It lives in `m`.
Rims *rim_new(Mem *m, const Mesh *mesh, double reach, unsigned threads);
/// Of one place: how near the next edge that stands out is and how sharp that is, and the same of one that lies in.
typedef struct { struct { float off, sharp; } of[2]; } RimNear;
RimNear rim_near(const Rims *r, V3 p, V3 n);
/// The same of `n` places beside one another: what is far from a few of them is looked at once for them all.
void rim_nears(const Rims *r, const V3 *p, const V3 *ways, size_t n, RimNear *out);
RimNear rim_near_plain(const Rims *r, V3 p, V3 n);          // the same by looking at every edge there is: for a test
/// 1 on an edge, 0 from `reach` off it. `low`: one that lies in.
float rim_much(double reach, bool low, const RimNear *near);
/// For each corner the corner of the other face that has the same side, by where its ends are; NONE where not just two faces have it.
Ids rim_mates(Mem *m, const Mesh *mesh, unsigned threads);
size_t rim_count(const Rims *r, bool low);

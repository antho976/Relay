// What of c/folk is made of meshes and pictures alone (far.c): for who has names of c/solid, which do not go with a recipe's.
#pragma once
#include "file/bytes.h"
#include "mesh/mesh.h"

/// The pictures of one thing, as PNG files (colour, normals with green up, and occlusion, roughness, metal), and how many pixels a side it wants of the
/// sheet: a power of two.
typedef struct { Bytes png[3]; uint32_t want; } FolkPic;
LIST(FolkPic, FolkPics);
/// One shut skin round all that `of` is, however many loose sheets and strips that are: it goes `reach` over gaps and round thin things. Its points have a
/// `normal` by corner that is the shape's own. False: there is nothing there.
bool folk_round(Mem *m, V3s at, Tris tris, float cell, float reach, float grow, unsigned threads, Mesh *out);
/// The same with about so many triangles, its normals kept.
Mesh folk_few(Mem *m, const Mesh *of, size_t tris);
/// A picture of strands, for what lies under strips of hair: `side` pixels, light, running down it. `mean`: how light it is.
FolkPic folk_strands(Mem *m, uint32_t side, float *mean);
/// Which way its pictures lie on a mesh, as they were painted: a relief is read by that, and two engines would each work it out in their own way.
void folk_ways(Mem *m, Mesh *mesh);

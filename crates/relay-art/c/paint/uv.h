// src/tex/uv.rs and pack.rs in C: a mesh's surface laid out flat, cut into pieces, each unrolled with little stretch and put side by
// side in one square. Meshes here are of triangles alone.
#pragma once
#include "mesh/mesh.h"
#include "file/bytes.h"

#define NONE UINT32_MAX

/// Pixels a side, and between pieces. `fine`: pixels a side of the picture it is for in the end, where that is another; 0 for not. `tubes`: what is long and
/// round is laid out as straight strips, over its creases too.
typedef struct { uint32_t size, margin, fine; bool tubes; } UvAsk;
/// `coverage`: the share of the picture that is on the model. `stretch` over all of it, `worst` the 99th of a hundred parts; 1 is not
/// at all. `density`: pixels a metre of the model. `overlaps`: pixels that two places of the model share. `blunt`: the share of the
/// surface that got less than half of what `dense` asked for it, and one face of it. `tubes`: pieces that lie as strips.
typedef struct { size_t pieces; float coverage, stretch, worst, density; size_t overlaps; float blunt; uint32_t blunt_at; size_t tubes; } UvSaid;
/// `uv`: every corner's place in the picture (0 to 1, v up). `flat`: the same unrolled, in metres, up the model as far as can be.
/// `piece`: of each face; NONE for one that is not in the picture.
typedef struct { V2s uv, flat; Ids piece; UvSaid said; } Layout;

/// Lays the faces `on` out in one square. `dense`: how many times finer each face is laid.
Layout uv_unwrap(Mem *m, const Mesh *mesh, Flags on, UvAsk ask, Floats dense, unsigned threads);
/// The UVs a mesh has, as they are; false when it has none, or they do not fit in the square.
bool uv_kept(Mem *m, const Mesh *mesh, Flags on, uint32_t size, unsigned threads, Layout *out, Wrong *w);
/// Whether places of a sheet laid flat lie on one another: faces turned over, or its rim across its rim.
bool uv_folds(Mem *m, Tris faces, V2s at);
/// A sheet laid flat as it would lie, as near as it goes to how `like` has it; false when it will not without a cut.
bool uv_flattened(Mem *m, V3s at, Tris faces, V2s like, V2s *out);
/// A piece of cloth laid flat, front up, as near to its own size as it goes; it may lie over itself, as the two sides of a slit do. False where it does not: a tube, a ball.
bool uv_laid(Mem *m, V3s at, Tris faces, V2s *out);

/// Which corner lies across each corner's edge, wherever the surface of what is `on` goes on over it; NONE for none.
Ids uv_twins(Mem *m, const Mesh *mesh, Flags on, unsigned threads);

// ---- pack.c
/// A flat piece ready to be put: its triangles about its middle, turned to its tightest box.
typedef struct { V2s tris; V2 middle, turn, size; float area; } Shape;
LIST(Shape, Shapes);
/// Where a piece goes: about its middle turned, then moved.
typedef struct { V2 middle, turn, to; } UvPut;
LIST(UvPut, UvPuts);
/// `scale`: of the square a metre; `fill`: the share of the square that is covered.
typedef struct { UvPuts puts; float scale, fill; } PackedUp;
Shape uv_shape(Mem *m, V2s at, float dense);
static inline float uv_long(const Shape *s) { return mostf(s->size.c[0], s->size.c[1]); }
/// `beat`: 0, or the scale of another way: `scale` is 0 where they cannot be put larger than that.
PackedUp uv_packed(Mem *m, Shapes shapes, uint32_t size, uint32_t margin, float beat, unsigned threads);
V2 uv_place(const UvPut *p, V2 at, float scale);

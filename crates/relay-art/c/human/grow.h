// One skin over many shapes: src/rig/grow.rs in C. Bars and eggs on bones, melted into each other where they meet, hollows melted out,
// and the surface of it all meshed; then what holds each point of a skin, however it was made.
#pragma once
#include "rig/rig.h"

typedef enum { FORM_BAR, FORM_EGG } FormIs;
/// A bar from `a` to `b`, `ra` and `rb` thick; or an egg about `a` with the half sizes `b`, `turn` the rows of the turn that takes the
/// model's axes to its own.
typedef struct { FormIs is; V3 a, b; float ra, rb; V3 turn[3]; } Form;
typedef struct { Form form; uint16_t bone; uint32_t mat; float melt; bool hollow; } Lump;    // mat UINT32_MAX: whatever is beside it
LIST(Lump, Lumps);
typedef struct { uint32_t v[4]; } Quad;
LIST(Quad, Quads);

static inline float least3(V3 r) { return leastf(leastf(leastf(3.40282347e+38f, r.c[0]), r.c[1]), r.c[2]); }
static inline float most3(V3 r) { return mostf(mostf(mostf(0.f, r.c[0]), r.c[1]), r.c[2]); }
float grow_far(const Form *f, V3 p);                              // from its surface, below 0 inside
Box3 grow_box(const Form *f);
static inline float grow_thin(const Form *f) { return f->is == FORM_BAR ? (f->ra + f->rb) / 2.f : least3(f->b); }
/// The rows of the turn that takes the model's axes to those turned by `rot` degrees.
void grow_rows(D3 rot, V3 out[3]);

typedef struct { size_t which; float much; } GrowLost;
LIST(GrowLost, GrowLosts);
/// The mesh has a `mat` a face. dropped: loose bits too small to be meant, left out; lost: shapes too thin for the cell, and how much of each.
typedef struct { Mesh mesh; size_t dropped; GrowLosts lost; } Grown;
bool grow_skin(Mem *m, Lumps lumps, float cell, uint32_t soft, unsigned threads, Grown *out, const char **why);
/// The surface where a grid goes from below zero to above: a point in each cell it passes and a quad across each edge it cuts.
void grow_net(Mem *m, Floats grid, const size_t n[3], V3 lo, float cell, V3s *at, Quads *quads, unsigned threads);
/// Leaves the pieces of a fiftieth of the largest or more, and those round one of the places `meant`; how many it dropped.
size_t grow_whole(Mem *m, V3s *at, Quads *quads, V3s meant);

SharesList grow_held(Mem *m, Lumps lumps, V3s points, unsigned threads);
/// Weights evened out along a mesh, `steps` times, or each point as many times as `each` says where that is no empty list.
SharesList grow_soften(Mem *m, const Mesh *mesh, SharesList w, size_t steps, Ids each, unsigned threads);
typedef struct { V3 a, b; } GrowLine;
LIST(GrowLine, GrowLines);
typedef struct { uint16_t bone; GrowLines lines; } GrowBone;
LIST(GrowBone, GrowBones);
SharesList grow_auto(Mem *m, const Mesh *mesh, GrowBones bones, unsigned threads);
/// Weights read off another skin; `to`: a bone here for each there, NO_BONE for none. `on`: only off what hangs most on the bones it
/// says 1 for, where that is near; an empty list is all.
SharesList grow_copied(Mem *m, V3s points, const Figure *from, Ats to, Flags on, unsigned threads);
/// The mesh with its tall faces cut across under `top` till none of their sides rises more than `long_`; `between`: for each new point the
/// two it was put between.
Mesh grow_finer(Mem *m, const Mesh *mesh, float top, float long_, Edges *between);

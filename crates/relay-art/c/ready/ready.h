// All that a game's engine wants of a model beyond its look, for a .glb from anywhere: what it lacks, and the same model with that done. The maker's shape, UVs,
// materials and pictures stay as they are; what is new lies beside them.
//   hulls.c   what it is bumped into by: few convex pieces that lie close and leave its openings open; and the same looked at where a file has them
//   light.c   a second set of UVs, for baked light: whether there is one that will do, and one laid out
//   model.c   a file taken apart into one body in its own numbers, and written again
//   tidy.c    materials that are one, pictures that are one, empty or packed ill, names
//   told.c    what is wrong with all that, worst first, and what is done about it
// Metres, Z up, the front to -Y, as all else here has it, but where a file's own numbers are meant.
#pragma once
#include "mesh/mesh.h"
#include "file/bytes.h"
#include "tree/tree.h"

// ---- hulls.c
typedef struct { V3s at; Tris tris; } ReadyHull;                           // facing out
LIST(ReadyHull, ReadyHulls);
/// `most`: how many pieces at best; 0 for as many as its openings want, READY_PIECES at the most. `corners`: of each, 32 where it is 0. `near`: how far one may stand off the
/// model, metres; 0 for as suits its size.
typedef struct { size_t most, corners; double near; unsigned threads; } ReadyBump;
enum { READY_PIECES = 32 };
/// How hulls lie on a model. `out`: the most one of them stands off it, at `out_at`, and which of them; `bare`: the most of the model that stands out of all of them, at `bare_at`;
/// `shut`: litres of air further than `near` from the model that nothing gets into any more; `cell`: how fine it was looked at.
typedef struct { double near, out, bare, shut, cell; V3 out_at, bare_at; size_t out_of; } ReadyLies;
/// NULL, or why there are none.
const char *ready_hulls(Mem *m, V3s at, Tris tris, const ReadyBump *ask, ReadyHulls *out, ReadyLies *lies);
bool ready_hulls_lie(Mem *m, V3s at, Tris tris, const ReadyHulls *of, const ReadyBump *ask, ReadyLies *out);
/// Its points as an engine takes them, which makes a hull of whatever a file has there: false where they hold nothing.
bool ready_hull_of(Mem *m, V3s at, ReadyHull *out);

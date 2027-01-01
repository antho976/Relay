// Ropes, cords and straps laid roughly round a maker's meshes and drawn tight: each line takes its shortest way with its thickness, on what it lies on and beside or over the others as it was
// laid; then what is free or has slack hangs by its weight. Lines come back, no mesh.
//   things.c  the meshes: what is solid and what a sheet, how far a place is off each
//   band.c    the sums of one step: a band for each line, and what ties lines to each other round it
//   near.c    which turns lie near which
//   pull.c    the steps: tight, then hung
//   cord.c    from lines as given to lines as they lie, and what is wrong with them
#pragma once
#include "mesh/bvh.h"
#include "mesh/winding.h"

enum { CORD_LINES = 400, CORD_NODES = 400000 };
/// One line as its maker laid it. `pin`: of each place, whether it stays where it is. The first place given again as the last closes it, and then `at` has it once.
typedef struct { D3s at; Flags pin; double r, wide, slack; bool closed; } CordLine;
LIST(CordLine, CordLines);
/// A mesh of triangles, and of each triangle a number that its loose piece has.
typedef struct { const Mesh *of; Ids piece; } CordThing;
LIST(CordThing, CordThings);
/// stiff: times what such a cord is; grip: how well it holds sideways, as a share of how hard it presses; press: how far it gives where it lies on something, as a share of r.
typedef struct { double stiff, grip, press; unsigned threads; bool (*go_on)(void *of); void *of; } CordHow;
enum { CORD_AIR = UINT32_MAX, CORD_CORD = UINT32_MAX - 1 };
/// The lines one behind another, line i from first[i] to first[i + 1]. out: away from what it lies on; side: across it, the broad side of a strap; press: how hard it lies on, as 1 / radius of the bend it makes there;
/// off: how far its skin is from the nearest mesh or other turn, INFINITY for far; on: which mesh it touches, CORD_CORD another turn, CORD_AIR nothing.
typedef struct { Ids first; D3s at; V3s out, side; Reals along, press, off; Ids on; } CordRun;
typedef enum { CORD_THROUGH, CORD_IN, CORD_TANGLED, CORD_NOTHING, CORD_LOST } CordKind;
/// Line `line` at `at`, `much` metres; `other`: which mesh or which line.
typedef struct { CordKind kind; uint32_t line, other; D3 at; double much; } CordWrong;
LIST(CordWrong, CordWrongs);
/// Why not, or NULL.
const char *cord_lay(Mem *m, const CordLines *lines, const CordThings *on, const CordHow *how, CordRun *to, CordWrongs *wrong);

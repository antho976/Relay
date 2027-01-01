// Hair by a maker's own numbers: a skin with values at its points, or lines that are the hairs themselves, out of numpy's .npz or a .glb whose points
// have them as attributes (_LENGTH, _LIE ..). own.c reads it, grow.c grows by it.
#pragma once
#include "file/bytes.h"
#include "mesh/mesh.h"

enum { GROOM_OWN_LINES = 1000000 };           // hairs in one call
/// What is not said is an empty list. Metres, Z up; colours linear. `lie`: the way hair goes where it leaves the skin, as long as 1, or nothing where it
/// was not said; what of it is along the way out is how much it stands.
typedef struct {
    V3s at; Tris tris;
    Floats length, density, clump, curl, stiff, under, wide, lock, wave, fly, often;
    V3s lie, root, tip, other;                  // other: what `often`, 0 to 1, of the hairs have for a colour instead of the two before it
    Floats fade;                                // of no file (edge.h): 1 in the midst of a coat, less where it runs out, and hair is finer there
    Floats fine;                                // of no file (edge.h): 1 where a short coat ends, whose hairs are seen there one by one, 0 where the locks of a long one do
    V3s lines; size_t points;                   // the hairs themselves, so many points each; `wide`, `root` and `tip` are then one a line
    bool locks;                                 // each line is the middle of a lock, to be filled with hairs (locks.h), and every number is one a line
} GroomOwn;
/// Whether a .npz is such a one, and no mesh or picture's paint.
bool groom_own_is(const void *file, size_t n);
/// false: it cannot be, and `why` says which numbers and what was expected.
bool groom_own_read(Mem *m, const void *file, size_t n, const char *name, GroomOwn *out, const char **why);

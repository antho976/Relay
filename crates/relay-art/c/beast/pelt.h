// A beast to be painted (src/tex/hide.rs, `Beast`): what c/stuff asks of its coat, through its `StuffKit` (stuff/coats.h, which this does not read: two of the names in it are also c/human's).
//
//   RBeast b; if (!beast_painted(m, &recipe, &b, &why)) ..
//   StuffKit kit = {.pelt = beast_pelt, .strew = beast_strew, ..};
#pragma once
#include "beast/beast.h"
#include "stuff/pelt.h"
#include "stuff/looks.h"

/// `out->made` is what was measured off it, and lasts as `m` does. Two beasts that differ only in their shapes or in how their hair is made are one.
bool beast_painted(Mem *m, const RBeastRecipe *r, RBeast *out, const char **why);
const Pelt *beast_pelt(const void *bodies, const RBeast *of);
const void *beast_strew(const void *bodies, Mem *m, const RBeast *of, PeltRow row, V3s at, Tris tris, Floats px, unsigned threads);
/// What the coats of a kind ask of it. NULL when it was not made by `beast_painted`.
bool beast_looks(const RBeast *of, LooksBeast *out);

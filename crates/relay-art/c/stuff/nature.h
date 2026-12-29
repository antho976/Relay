// src/tex/nature.rs in C: what lies out of doors, as pictures that repeat: broken rock, turf, scree, sand and mud. Made as the coats a
// recipe holds (c/recipe).
#pragma once
#include "recipe/recipe.h"

/// Ready ones: what `tex.like()` and a cover may be of.
enum { NATURE_KINDS = 18 };
extern const char *const nature_names[NATURE_KINDS];
/// What of a `Look` (src/tex/mats.rs) counts here.
typedef struct { RD3Opt color; RRealOpt rough; double age, scale; uint32_t seed; } NatureLook;
/// Its coats, put after those in `out`; false when it is none of these.
bool nature_layers(Mem *m, Text name, const NatureLook *l, RLayers *out);

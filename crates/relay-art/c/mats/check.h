// What can be wrong with a model's pictures, from numbers. A header of its own: it speaks of what is painted (paint/sheet.h), and mats.h of what a
// recipe said, whose types have the same names.
#pragma once
#include "paint/sheet.h"

/// Of a class's rules what pictures need: src/check.rs `Rules`.
typedef struct { const char *name; float texels[2]; uint32_t texture_max; float texture_mb; } MatsRules;
/// `error`: else it is a warning.
typedef struct { const char *check; bool error; const char *message, *fix; } MatsFinding;
LIST(MatsFinding, MatsFindings);
/// `told`: whether a material wants no picture: its look was said with material(), or no line of the recipe names it, as a shoe's thread.
/// `color`: what its name alone says of its colour, linear (src/render/material.rs `by_name`).
typedef struct { const void *of; bool (*told)(const void *of, const char *name); V3 (*color)(const void *of, const char *name); } MatsTold;
/// The checks of a painted model's or a tile's pictures. `tile`: it is meant to be laid many times.
MatsFindings mats_check(Mem *m, const Maps *maps, const MatsRules *rules, bool tile, MatsTold told);
/// The checks of pictures a file from elsewhere holds; `sizes` the pictures inside it.
typedef struct { const char *name; uint32_t wide, high; } MatsSize;
LIST(MatsSize, MatsSizes);
MatsSizes mats_sizes(Mem *m, const uint8_t *glb, size_t n);
MatsFindings mats_check_file(Mem *m, const uint8_t *glb, size_t n, const MatsRules *rules);

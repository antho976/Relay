// The flat shapes sewn on in a row that have names of their own (src/cloth/row.rs).
#pragma once
#include "recipe/recipe.h"

bool cloth_shape(Mem *m, Text name, D2s *out);             // an outline by name, from -1 to 1
extern const char *const cloth_SHAPES[5];

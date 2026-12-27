// Whether the words of a recipe's `render(..)` are such as a picture is asked for with: for whoever runs recipes, who knows nothing else
// of c/ask. The C of `as_if` of src/render/stand.rs, and of the reading in src/starlib.rs.
#pragma once
#include "star/star.h"

/// `ask`: the words as JSON. False: what is wrong was told to `s`.
bool ask_good(Star *s, Mem *m, Text ask);

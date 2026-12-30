// Where a model's triangles and its pictures' memory go (cost.c).
#pragma once
#include "service/in.h"

/// {"cost": "SM_X"} or {"cost": true}: each model by its name.
Tree *duty_cost(Duty *a, const char *rel, const Tree *q);

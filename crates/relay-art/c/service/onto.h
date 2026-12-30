// The same as `check` is asked for it: high= and px=.
#pragma once
#include "service/held.h"
#include "service/in.h"

/// What is looked at, a line each, and what is wrong into `out`; NULL with `wrong`.
Tree *duty_onto(Duty *a, const ProbeFile *f, const Tree *high, ProbeFinds *out);

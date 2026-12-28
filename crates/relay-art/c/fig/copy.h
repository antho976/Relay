#pragma once
#include "base/safe.h"
// A list of its own with the same things in it: what is shared with another figure is written to only so. As c/cloth/in.h has it.
#ifndef COPY_OF
#define COPY_OF(m, list) ({ __auto_type c_ = (list); __typeof__(c_) o_ = {0}; SIZED(m, o_, c_.n); copy(o_.p, c_.p, c_.n * sizeof *c_.p); o_; })
#endif

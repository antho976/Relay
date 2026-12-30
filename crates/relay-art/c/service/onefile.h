// A placed recipe as one .glb (onefile.c).
#pragma once
#include "service/in.h"

/// Whether `convert` is asked for a recipe's place and not for its one body; it is run then. False with a->wrong where it cannot be read.
bool duty_one_file_is(Duty *a, const char *rel, Made *made);
Tree *duty_one_file(Duty *a, const char *rel, Made *made);

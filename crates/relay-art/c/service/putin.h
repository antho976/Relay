#pragma once
#include "rig/rig.h"
#include "tree/tree.h"
/// Bones into a figure read from a file, in place of any it has: found, `joints` of the maker's own, or a person's. Why not, NULL when they are in.
const char *service_put_in(Mem *m, const Tree *req, Figure *f, unsigned threads);

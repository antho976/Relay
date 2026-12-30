// What the files of this part share among themselves.
#pragma once
#include "cloth/in.h"
#include "drape/drape.h"

#define drape_why(m, ...) rig_words(m, __VA_ARGS__)
/// Adds what is wrong, the worst first when all are in: `size` is told in the same measure for all, a share of what makes a model useless.
#define FAULT(m, list, i, p, much, ...) PUSH(m, list, ((DrapeFault){drape_why(m, __VA_ARGS__), (uint32_t)(i), p, much}))
enum { DRAPE_MOST = 4000000 };                         // points of one cloth, or of one body

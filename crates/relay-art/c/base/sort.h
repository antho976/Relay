// Sorting whose result does not hang on how it is done: like stays in the order it was in, or there is no like.
#pragma once
#include "base/safe.h"

typedef struct { uint64_t key; uint32_t v; } Keyed;
LIST(Keyed, Keyeds);
/// By key; what has the same key stays in the order it was in. `spare` is room it needs and may be used again.
void sort_keyed(Mem *m, Keyeds *of, Keyeds *spare, unsigned threads);
/// Plain numbers in place, a few or many, with no memory asked for.
void sort_numbers(uint64_t *p, size_t n);

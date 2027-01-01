// Long hair shared out among strips lock by lock: a strip of hairs of two locks that go apart is as wide as both, a sheet that bends in corners. So each has hairs of one lock only, some of
// those that lie side by side all the way down, and a lock is several strips that part towards its end.
#pragma once
#include "groom/fleece.h"

/// Which strip each hair of a lock is on, 0 .. as many as come back, UINT32_MAX for hairs of none; about `many` in all, by `share`, how much of a strip each hair asks for.
size_t groom_skeins(Mem *m, const GroomHairs *h, const Floats *share_, size_t many, uint32_t seed, unsigned threads, Ids *to);
/// A line of `n` points made rounder until it turns by no more than `most_` (radians) at any of them, as long as it was.
void groom_rounder(V3 *line, size_t n, float most_);

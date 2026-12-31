// A coat of single hairs by numbers at the points of a skin: how long, which way, how curled, how much drawn together. Hairs grow in locks. A lock is one
// line, and what is curled is the lock, not each hair for itself: its hairs come together into it soon after the skin and go its way, or rings do not show.
#pragma once
#include "groom/own.h"
#include "mesh/mesh.h"

/// Hairs of `n` points each, metres, Z up, root first; by hair how wide, its colour at both ends (linear), and the way out of the skin where it grows.
/// bare: the share of the skin seen through a coat nobody said was thin there, most of it about `where`; wants: hairs in all that would hide it.
/// fade: 1 in the midst of a coat, less where it runs out on bare skin; empty: 1 for all. full: so many times as wide its hairs were meant, where they were made finer; 0: they were not.
typedef struct { size_t n; V3s at, root, tip, up; Floats wide, fade; float bare, full; V3 where; size_t wants; } GroomHairs;
/// strands: how many, 0 for as many as cover it; vary: how much lighter one is than the next.
/// head: short coats and people's hair, 200 on a cm2 where `density` is 1, finer and shorter where it is less than at its thickest.
typedef struct { size_t strands; uint32_t seed; float vary; V3 color; unsigned threads; bool head; } GroomFleeceWith;
/// Of what `o` says at the points of its skin. None grow: `n` is there and `at` is empty.
GroomHairs groom_fleece(Mem *m, const GroomOwn *o, const GroomFleeceWith *with);

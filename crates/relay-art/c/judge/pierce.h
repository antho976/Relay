// Stiff pieces that go through one another in a clip and are clear of one another at rest.
//
//   ThroughOne p;
//   if (judge_pierced(f, &clip, threads, &p)) ..       // p.a goes `deep` metres through p.b, at frame `frame`
#pragma once
#include "mesh/bvh.h"
#include "motion/move.h"

/// The worst of them: numbers of the `part` layer, the bones they hang on, where in the figure's own space; `pairs`: how many there are.
typedef struct { uint32_t a, b; size_t bone[2], frame, pairs; float deep; V3 at; } ThroughOne;
bool judge_pierced(const Figure *f, const Clip *c, unsigned threads, ThroughOne *out);

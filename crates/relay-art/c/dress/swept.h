// What swept.c and chain.c share: something that swings gone through one clip.
#pragma once
#include "cloth/sway.h"
#include "dress/in.h"
#include "dress/swing.h"
#include "human/grow.h"

static const double SWEPT_CLOSER = 0.5;                        // what leaps out is let swing so much less
/// A sheet that swung, for those put on over it: as it was made, its triangles facing out, where it went in each clip, and how far out it is met.
typedef struct { V3s rest; Tris tris; ClipAts at; float lift; } SweptDone;
LIST(SweptDone, SweptDones);
LIST(Xfs, XfsList);
/// Where each point went at each frame, and how the body's bones stood; how much each point's place counts, more where it lies on a limb;
/// how far a loop's end was from its start, and how far it swung.
typedef struct { FrameAts at; XfsList by; FloatsList counts; bool looped, care; float gap, swings; Why bad; } SweptRun;
LIST(SweptRun, SweptRuns);
/// `k`: how many times larger than this the body is; `care`: it goes down in some clip.
SweptRun swept_run(Mem *m, const Figure *f, const struct Sway *s, const Clip *c, size_t clip, const SweptDones *over, V3 wind, float k, bool care, bool quick, unsigned threads);
bool swept_strides(Mem *m, const Figure *f, const Clip *c);
bool swept_over_knees(Mem *m, const Figure *f, const struct Sway *s);
struct Sway swept_as_worn(Mem *m, const Figure *f, const struct Sway *s, unsigned threads);
/// The faces of what stands round it in a clip, `k` times smaller, and how high the floor is; false: there is none (stand.c).
bool swept_stands(Mem *m, const Clip *c, float k, Tri3s *out, float *floor_);

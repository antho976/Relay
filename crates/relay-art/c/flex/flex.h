// What clothes need once a body's clips are there (src/rig/hide.rs and flex.rs in C, to the last bit): which faces under them nobody ever sees, and
// the shapes they take where hips and knees bend far. c/dress/mend.h asks for both.
//
// What goes in is read; what comes out lies in the `Mem` given. Nothing is handed in.
#pragma once
#include "dress/mend.h"
#include "dress/swing.h"
#include "over/over.h"

/// The faces to leave out, rising: what lies under clothes and is not seen in any of these clips, nor in a person's own bends (hide::never).
Ids flex_never(Mem *m, const Figure *f, Clips clips, unsigned threads);
/// The shapes the clothes of a figure have in its clips, by number, and how much of each every frame has (flex::flexed). `sims`: what swings on
/// it, as it was simulated, in the order of its sways.
void flex_shapes(Mem *m, const Figure *f, FollowSims sims, unsigned threads, Morphs *shapes, MendAmounts *amounts);
/// Both as c/dress/mend.h asks for them: `with` has to last as long as they are asked.
typedef struct { FollowSims sims; unsigned threads; } FlexWith;
MendAsk flex_ask(FlexWith *with);

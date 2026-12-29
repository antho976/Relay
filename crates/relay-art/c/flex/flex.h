// What clothes need once a body's clips are there (src/rig/hide.rs and flex.rs in C, to the last bit): which faces under them nobody ever sees, and
// the shapes they take where hips and knees bend far. c/dress/mend.h asks for both.
//
// What goes in is read; what comes out lies in the `Mem` given. Nothing is handed in.
#pragma once
#include "dress/mend.h"
#include "dress/swing.h"
#include "over/over.h"

/// The faces to leave out, rising: what lies under clothes and is not seen in any of these clips, nor in a person's own bends (hide::never).
/// `hoard`: where what is seen in a pose lies for the next time (dress/hoard.h); NULL: nowhere.
Ids flex_never(Mem *m, const Figure *f, Clips clips, unsigned threads, Hoard *hoard);
/// The shapes the clothes of a figure have in its clips, by number, and how much of each every frame has (flex::flexed). `sims`: what swings on
/// it, as it was simulated, in the order of its sways.
void flex_shapes(Mem *m, const Figure *f, FollowSims sims, unsigned threads, Hoard *hoard, Morphs *shapes, MendAmounts *amounts);
/// Where a point of a cloth's other side is, `p` before, once the place it is across from went from `was`, whose way out is `way`, to `to` with `out`:
/// `off` along its way out. A small face in a tight roll, a lapel's, may turn over as the cloth is settled and would have it on the wrong side:
/// there (`turned`) it goes along and no more.
V3 flex_other_side(V3 p, V3 was, V3 way, V3 to, V3 out, float off, bool *turned);
/// Both as c/dress/mend.h asks for them: `with` has to last as long as they are asked.
typedef struct { FollowSims sims; unsigned threads; Hoard *hoard; } FlexWith;
MendAsk flex_ask(FlexWith *with);

// ---- what lies in a hoard, read back; false: it is not that
bool flex_moves_kept(Mem *m, ShelfRead r, size_t points, bool *better, MoveList *out);
/// came, shown: a number for each face there is.
bool flex_told_kept(Mem *m, ShelfRead r, float *through, Floats came, Floats shown);
bool flex_scraps_kept(Mem *m, ShelfRead r, Ids *layers, V3s *at);
/// What a figure's clothes are looked at by, told for a key; and how its bones stand in a pose from how they stood at rest.
void flex_say_eye(HoardAsk *a, const LookWorn *w, const Figure *f);
void flex_say_pose(Mem *m, HoardAsk *a, const Figure *f, Pose pose);

// What a clip's scene has round the body, in a picture of that clip. The C of src/render/around.rs, `Carried` and `round`; what of it knows no
// clip is render/beside.h. No clip and no picture is named here, for their headers cannot stand together: the figure's side asks, the
// picture's side makes a `Given` of each (beside, with no clip; `carried` {LevelRound.carried, level_carried}).
#pragma once
#include "render/beside.h"

/// A thing of the scene as a picture has it: its colour and roughness where a picture gives it none, and what carries it, or NULL.
typedef struct { const char *name; Mesh mesh; V3 color; float rough; const void *carried; } LevelRound;
LIST(LevelRound, LevelRounds);
/// Of a `Clip`. put: where the one it is of stands (`Given::stands`); from: the time its picture begins at; there: the boxes, by
/// `around_box`, of the things in the picture with fewer than three bones: what is there already takes a thing's place.
LevelRounds level_round(Mem *m, const void *clip, const Xf *put, float from, const Box3s *there, unsigned threads);
/// Where one that is carried is, `t` seconds into the picture.
Xf level_carried(const void *carried, float t);

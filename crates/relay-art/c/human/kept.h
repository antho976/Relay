// What the makes of one body have in common. Its paint has a body made once or twice more, finer, and most of the work in each is one and the
// same: how far every place is from the skin it stands in (flesh.h, `SkinStand`). The first such skin stays till it is let go of; any other is
// made by itself. One maker at a time is at it, and what was made of it holds nothing of it once it is done.
#pragma once
#include "base/safe.h"

typedef struct StandKept { Mem mem; const struct SkinStand *is; uint8_t key[32]; } StandKept;
void flesh_stand_open(StandKept *kept);
void flesh_stand_drop(StandKept *kept);                             // empty again, and open

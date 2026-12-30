// What of a broken wall can stand. Each brick is a stiff block, each joint between two a bed of springs over the face they share; the weight of all goes down
// through them to what is held. A joint that is asked for more than mortar bears is broken: from then on it only bears what presses on it, and gives where it is
// turned over its edge or slides, so that others take their share; one that is pulled open, or gives and gives, is gone. What is joined to nothing any more falls, and no longer holds what lay on it: all is reckoned again,
// until every joint left bears what it carries. Then nothing that stands could fall by this strength of mortar: each piece of it is in balance.
#pragma once
#include "base/safe.h"

/// In metres, 1 of the three is up; `held`: it lies on the ground, or on what is no part of this. `weak`: how much of the mortar about it still holds, 0 to 1.
typedef struct { double lo[3], hi[3], weak; bool held, gone; } WeighBlock;
LIST(WeighBlock, WeighBlocks);
/// Side by side along `way`, b the farther.
typedef struct { uint32_t a, b; int way; } WeighJoint;
LIST(WeighJoint, WeighJoints);
/// Of mortar: what it bears in pull and in shear, Pa, lying and upright (those are never well filled), and how a broken face rubs. One joint has from .6 to 1.4 of it.
#define WEIGH_HEAVY 18600.      /* N a cubic metre of wall */
#define WEIGH_PULL_LYING 70e3
#define WEIGH_PULL_UPRIGHT 45e3
#define WEIGH_SHEAR 110e3
#define WEIGH_RUB 0.65
#define WEIGH_CRUSH 4e6
#define WEIGH_SHOVE 0.04         /* of its weight, along the wall, to either side: whatever broke it shook it */
/// Marks as `gone` what falls. How many did.
size_t masonry_weighed(WeighBlocks *of, const WeighJoints *joints, uint64_t seed);

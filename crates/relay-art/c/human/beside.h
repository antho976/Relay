// Skeletons and people beside all other parts in one file: include it last, in place of rig/*.h and human/*.h. The names of c/rig that
// c/orn, c/paint, c/model, c/render, c/fx or file/glb.h have for things of their own go by Rig.. here: RigWords, RigClip, RigClips, RigJoints, RigStep,
// RigSteps, RigBalls, RigHangs, RigTress, rig_each_mul, rig_part_of, rig_to_degrees, rig_to_radians. recipe/recipe.h comes with it; where solid.h or model.h is wanted too, make/all.h comes first and sees to that.
#pragma once
#include "stuff/said.h"
#define Words RigWords
#define Clip RigClip
#define Clips RigClips
#define Joints RigJoints
#define Step RigStep
#define Steps RigSteps
#define Balls RigBalls
#define Hangs RigHangs
#define Tress RigTress
#define each_mul rig_each_mul
#define part_of rig_part_of
#define to_degrees rig_to_degrees
#define to_radians rig_to_radians
#include "rig/mount.h"
#include "rig/motion.h"
#include "human/rind.h"
#include "human/head.h"
#undef Words
#undef Clip
#undef Clips
#undef Joints
#undef Step
#undef Steps
#undef Balls
#undef Hangs
#undef Tress
#undef each_mul
#undef part_of
#undef to_degrees
#undef to_radians

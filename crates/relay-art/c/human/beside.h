// Skeletons and people beside all other parts in one file: include it last, in place of rig/*.h and human/*.h. The names of c/rig that
// c/orn, c/paint, c/model or file/glb.h have for things of their own go by Rig.. here: RigWords, RigClip, RigClips, RigJoints, RigStep,
// RigSteps. recipe/recipe.h comes with it; where solid.h or model.h is wanted too, make/all.h comes first and sees to that.
#pragma once
#include "stuff/said.h"
#define Words RigWords
#define Clip RigClip
#define Clips RigClips
#define Joints RigJoints
#define Step RigStep
#define Steps RigSteps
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

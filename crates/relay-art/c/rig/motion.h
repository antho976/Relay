// What a clip is measured by, src/rig/motion.rs's ground: which bones are feet, what of them is on the floor, how fast the ground goes by.
// Its findings (`measure`) lean on much written later and are not here.
#pragma once
#include "rig/rig.h"

Ats motion_feet(Mem *m, const Figure *f);
/// A point as it lies on its bone.
typedef struct { size_t bone; V3 at; } OnBone;
LIST(OnBone, OnBones);
OnBones motion_soles(Mem *m, const Figure *f, size_t foot, Pose g, float high, size_t many);
/// Points of a foot as they are in the skin; without one, places on bones.
typedef struct { SkinAts points; OnBones bare; } FootSkin;
FootSkin motion_skin(Mem *m, const Figure *f, size_t foot, Pose rest, size_t many);
V3s motion_skin_at(Mem *m, const FootSkin *s, const Figure *f, Pose pose);
size_t rig_row_named(const char *name);                    // how long the name of a row is that a bone is one of, "flag" of flag_03; 0: of none, or of the body's own
bool motion_comes_round(const Clip *c);                          // whether it ends as it began but for where it stands: a round of a walk that nobody said loops
float motion_scale(const Figure *f, Pose rest);                                   // how big a figure is against a person
float motion_size(const Figure *f, Pose rest);                   // the same in its shoes
float motion_turned(const Clip *c);                              // how far the root turns through a clip, degrees to its left

/// A clip over a slope or a scene: where a point would be on a flat floor (roam::ground::Height). NULL, or no `flat`: the floor is flat.
typedef struct { const void *of; V3 (*flat)(const void *of, V3 p); } LevelAsk;
typedef struct { float c[2]; bool is; } Step;
LIST(Step, Steps);
/// One foot through a clip: how fast its sole goes over the ground each frame it is down, the lowest it is and when, how high it is.
typedef struct { size_t foot; Steps step; float low; size_t low_at; Floats high; } Tread;
LIST(Tread, Treads);
typedef struct { Treads feet; V3 way; bool walks; V3 travel; } Treading;
Treading motion_ground(Mem *m, const Figure *f, const Clip *c, Pose rest, Poses frames, bool own, const LevelAsk *level);
V3 motion_going(Mem *m, const Figure *f, const Clip *c, const LevelAsk *level);
/// When a foot stands, in frames, and how high its sole should be each frame between (feet::Stand).
typedef struct { size_t from, to; } FromTo;
LIST(FromTo, FromTos);
typedef struct { size_t foot; FromTos runs; Floats high; } Stand;
LIST(Stand, Stands);
Stands motion_stands(Mem *m, const Figure *f, const Clip *c, bool own, const LevelAsk *level, V3 *way);
/// moved::standing: when the feet of `to` stand by when those of `from` do, in `n` frames at `fps`.
Stands moved_standing(Mem *m, const Figure *from, const Clip *clip, const Figure *to, float fps, size_t n, Pair2s map, V3 *way);

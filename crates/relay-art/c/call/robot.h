// Robots in a recipe: src/star_mech.rs, `figure.robot(..)`, `clip.robot(..)` and `forge.robot(..)`. Each reads the options bound for it and
// tells in the Rust's words what is wrong with them. A clip's needs clip.c's `call_act`.
#pragma once
#include "call/in.h"

extern const char *const call_ROBOT[13], *const call_ROBOT_ACT[5];
void call_robot(RFigureRecipe *f, Bound *b, RSpan at);
/// `add`: one more thing done to the clip `self`, `clip` of `f`.
bool call_robot_act(RFigureRecipe *f, size_t clip, Bound *b, Val self, bool (*add)(Star *s, Val self, const RAct *a));
/// What a clip that was worked out frame by frame does to it: its keys, its cues and how long it is. loops: whether one that comes round does so here.
struct MechMoved;
bool call_mech_moved(Star *s, RClipRecipe *c, Val self, const struct MechMoved *o, bool loops, bool (*add)(Star *s, Val self, const RAct *a));
extern const Native call_ROBOTS[1];                        // forge.robot
extern const size_t call_N_ROBOTS;
/// `Forged::like`, a robot's parts with the rest: what one is like that nobody said anything of. NULL: nothing.
const char *call_robot_like(Star *s, const RPart *p);

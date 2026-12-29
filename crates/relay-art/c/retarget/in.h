// What the files of retarget/ share.
#pragma once
#include "retarget/retarget.h"

// ---- crust.c
typedef struct { V3 lo; float cell; int32_t n[3]; Ids of, where; V3s at; } Crust;        // of: its number at each cube, UINT32_MAX for none
/// false: there is too much of it to go through.
bool retarget_crust(Mem *m, const Mesh *mesh, Box3 b, float cell, Crust *c);
size_t retarget_cube(const Crust *c, V3 p);
/// How far each cube is from the nearest of some, going from one to those that touch it, in tenths of a cube's side; UINT32_MAX for one that is not reached.
Ids retarget_along(Mem *m, const Crust *c, Ids from);

// ---- fingers.c
/// A thumb, then the fingers from beside it on: its three joints from the palm on, and its tip.
typedef struct { V3 joint[3], tip; } FitFinger;
/// Those of the hand beyond `wrist`, which is `way` from the elbow; false where there are not five to be told apart.
bool retarget_fingers(Mem *m, const Mesh *mesh, V3 wrist, V3 way, float tall, FitFinger out[5]);

// A list of its own with the same in it.
#define COPY_OF_(m, list) ({ __auto_type c_ = (list); __typeof__(c_) o_ = {0}; SIZED(m, o_, c_.n); copy(o_.p, c_.p, c_.n * sizeof *c_.p); o_; })

// Where a light was aimed for (src/render/light.rs, Aim).
#pragma once
#include "base/vec.h"

/// `pdf`: the chance of this way, by angle. `sole`: no path finds it by itself. `deep`: it is a point within something this deep, all
/// of which a path that comes along the same way finds; 0 where what is aimed for is a surface, or nothing nearer than the world.
typedef struct { V3 way; float far; V3 glow; float pdf; bool sole; float deep; } Aim;

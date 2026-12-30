// What of a recipe's place Godot has no word for of its own: ground that is laid on by rule (tex.cover), water (tex.water), and the place as a scene,
// with its copies, its sun, sky and air. Each is made of what an export's manifest says of it anyway, so there is one telling of it.
#pragma once
#include "godot/godot.h"
#include "level/level.h"

/// The material of a slot, as Godot has it: `of` is one entry of the manifest's `covers`, or of its `waters`.
const char *outdoors_cover(Mem *m, const Tree *of);
const char *outdoors_water(Mem *m, const Tree *of);
/// `name`.tscn: all that stands in it, of what is in `made`. `scene`: what level_scene told of the place, in Unreal's numbers, and `files` its files; both NULL
/// where a recipe only put things down.
void outdoors_scene(GodotKit *k, Mem *m, const char *name, const RPlaceds *placed, const Words *made, const Tree *scene, const LevelFiles *files);

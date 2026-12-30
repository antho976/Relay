// A .obj, a .ply or a .stl as the one .glb that all else here reads (c/probe): what every program writes, and what an agent's own code does.
//   .obj  y is up and one is a metre, as Blender and most write it; its .mtl and the pictures that names, from beside it; objects and materials by their names
//   .ply  z is up; colours, UVs of points or of corners, one picture by "comment TextureFile"; as text or as numbers of either order
//   .stl  z is up; points that lie in one place are one; no materials
#pragma once
#include "probe/pack.h"

bool brought_is(const char *path);               // by how its name ends
const char *brought_no(Mem *m, const char *path); // what to do with a model that nothing here reads (.blend, .dae, .usd ..); NULL for any other name
const char *brought_glb(Mem *m, const char *path, const uint8_t *file, size_t n, ProbeFrom from, Bytes *out);

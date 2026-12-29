// What stands for others that are far away, made of the others themselves: a sheet of pictures from all sides (an impostor), a few cards, a sheet of
// sides and moments that turns to the eye, and many things as one mesh with one material. The calls are in c/call/far.c.
//
//   tool->stand = afar_stand;                    // c/make knows no more of it; without it an asset that stands for others is refused
//
// How an impostor is laid, which the shaders of both engines have line for line (src/godot/relay_art_far.gdshader, unreal_py/art_far.py): the sheet is
// `views` pictures a side. The one at column i, row j (from the top) is seen from where the point e = 2(i, j) / (views - 1) - 1 lies on an octahedron
// folded flat: all of it, or its upper half with `all` false. Each picture is square, 2 `reach` metres a side round `mid`; its depth is in the alpha of
// the ORM: 0 to 1 from `reach` behind the middle to `reach` before it. Normals lean along the picture's own right, up and out.
#pragma once
#include "make/in.h"
#include "far/see.h"
#include "render/scene.h"

/// The hook of MakeTool. NULL: well.
Why afar_stand(MakeNeeds *needs, Mem *m, const RAssetRecipe *a, Mesh *mesh, Words *mats, Maps *maps, RStuffs *worn);

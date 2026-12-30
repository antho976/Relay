// The tears between an eye of a.eye() and its lids.
#pragma once
#include "mesh/mesh.h"
#include "recipe/recipe.h"

/// `parts`: the meshes of the asset's parts, in its order; the clear skin of an eye that something lies on is another one after this, in `m`.
void make_wetted(Mem *m, const RAssetRecipe *a, const Mesh **parts, size_t n);

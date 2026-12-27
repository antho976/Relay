// What c/render and c/fx have made for a picture, as the graphics card is told of it (gpu.h). All of it is made in `m` and looks into what it
// is made of, which has to stay until the picture is drawn. Of effects: `fx_told` (fx/fx.h); of a wide view's air: `far_told` (render/far.h).
#pragma once
#include "gpu/gpu.h"
#include "render/volume.h"
#include "stuff/grain.h"

/// Opens covers, water and fine tiles, whose pictures are in `shelf`.
GpuOpens gpu_opens(GrainShelf *shelf);
/// The air with no light in it yet, `volume_lamps` done. NULL: there is none.
const GpuAir *gpu_told_air(Mem *m, const Air *a);
/// Hair with the parts of its strands (`hair_combs`).
const GpuHair *gpu_told_hair(Mem *m, const Hair *h, HairParts parts);

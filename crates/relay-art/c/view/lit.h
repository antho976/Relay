// A painted model as a game would light it, and its pictures side by side, for `view`: what paint/shot.c draws, to the byte (view/test.c, `lit`),
// in a third of the time. Its pictures are unpacked at once, sixteen rays go together, and what is the same for a whole material or view is worked
// out once.
#pragma once
#include "paint/shot.h"

/// As `shot_lit` and `shot_maps` of paint/shot.h.
const char *view_lit(Mem *m, const ShotOf *f, ShotShow show, ShotViews views, uint32_t size, ShotEye eye, unsigned threads, ShotPicture *out);
const char *view_maps(Mem *m, const Maps *maps, ShotShow show, uint32_t size, unsigned threads, ShotPicture *out);

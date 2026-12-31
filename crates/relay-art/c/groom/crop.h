// Strips for short coats and the hair of people: at a muzzle, an eye, a scar or a brow few stand on each cm2, and skin is seen between them. So each strip is some
// hairs that grow side by side and lie alike, no more and no fewer than there are, and goes the way they go, from the skin to their ends; where hair thins out, so does it.
// Of so few hairs that there are triangles for each, every one is a sliver of its own.
#pragma once
#include "groom/weft.h"

/// `under` of `with` is not looked at: nothing lies under them but the skin.
GroomWefts groom_crop(Mem *m, const GroomHairs *h, const GroomWeftWith *with);
/// How much of all their length is in curls, 0 to 1.
float groom_curls(const GroomHairs *h);

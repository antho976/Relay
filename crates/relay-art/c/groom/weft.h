// Strips made of hairs that are there already, whoever drew them: hairs that grow side by side go on one small card, which lies over the skin as they do and
// has their picture, seen from above. From 1 to 3 m that is the coat itself, short or curled, where a strip bent along each lock shows its corners.
#pragma once
#include "groom/fleece.h"
#include "groom/pics.h"
#include "mesh/mesh.h"

/// The skin that a coat grows on, of few triangles and a little off it: `up` the way out by point, `much` how close hair stands where it stands least, 0 to 1, by triangle.
typedef struct { Mesh on; V3s up; Floats much; } GroomGround;
/// under: the skin again, of few triangles, which are among `tris` (more than a third of them: it is left out): what is seen between the cards is hair then. NULL for none.
/// wool: for strips of hairs, what its wool lies on (wool.h), which is among `tris`; NULL for none.
/// coat: it is an animal's, grown by numbers: soft where it begins (crop.h).
/// skin: what strips of hairs (crop.h) are not to lie in, NULL where nobody knows.
typedef struct { size_t tris; uint32_t seed; unsigned threads; const Mesh *under, *skin; const GroomGround *wool; bool coat, fur; } GroomWeftWith;
/// uv and n by corner; the pictures `side` wide and high; cards: how many; asks: triangles it would need to lie as close as its hair asks, 0 when it does; apart: how far they stand from each other, metres;
/// covers: of strips alone, how many times over they lie on the skin that its hairs hide, 0 where those let it be seen.
typedef struct { V3s at, n; V2s uv; Tris tris; GroomPics files; size_t side, cards, asks; float apart, covers; } GroomWefts;
/// `h` may be of any number of hairs, and grows on `skin`.
GroomWefts groom_weft(Mem *m, const GroomHairs *h, const Mesh *skin, const GroomWeftWith *with);
/// The way out of `skin` at the root of each, for hairs that somebody drew.
void groom_ways_out(Mem *m, GroomHairs *h, const Mesh *skin, unsigned threads);

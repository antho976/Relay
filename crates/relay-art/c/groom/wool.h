// The wool under a coat: between its strips the bare skin is seen, where an animal has short dense hair. It is the skin again, of few triangles, a little off it, and wears pictures
// of such hair in the colours of what grows there. Inside it is shut. Towards its end it wears a picture that goes from shut to nothing, so that no end of it is seen:
// down that picture lies 0 at its top, where there is nothing, and 1 at its bottom. A coat's far levels are laid on both again by that (door/far.c).
#pragma once
#include "groom/strip.h"
#include "groom/weft.h"

/// wears: of each triangle of the ground which of `sheets`, UINT32_MAX for none; way: where its hair goes; full: by corner, how shut it is there, 0 to 1; across: metres a picture is wide.
typedef struct { const GroomGround *on; Ids wears; V3s way; Floats full; GroomSheets sheets; float across; } GroomWool;
/// `h`: the coat whose colours and ways it has. Nothing, without `wears`: its triangles are too large for its pictures.
GroomWool groom_wool(Mem *m, const GroomHairs *h, const GroomGround *on, uint32_t seed, unsigned threads);
/// spots: where all sheets lie on the whole picture, its own from `first` on.
void groom_wool_lay(Mem *m, const GroomWool *w, const GroomSpots *spots, size_t first, uint32_t seed, GroomWefts *out);

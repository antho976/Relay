// The coats of a recipe (RLayers) as what paints asks for them (Coats), and all the special surfaces answered: wood, stone, seams, ornament,
// scans, faces, skin's marks, hides, the fine tiles. The one way from the one to the other.
//
// A field of a special surface is an F_ABOVE whose `what` is one of the asks here; `said` is its JSON, so that two that say the same are
// the same. Handed in, in `StuffKit`: the shelves of scans and of fine tiles, one for a program; and, by the part that makes bodies, the ground hair is drawn on, what a hide and a skin's marks are, and what is
// strewn on a beast (each may be left out: its fields are 0 then, as on a model that has none of it). A Marked stays where
// it is as long as anything is painted: places keep what they read of it by where it is.
#pragma once
#include "stuff/said.h"
#include "paint/paint.h"
#include "adopt/adopt.h"
#include "goods/litho.h"
#include "stuff/gild.h"
#include "stuff/grain.h"
#include "stuff/marked.h"
#include "stuff/pelt.h"
#include "stuff/plume.h"
#include "stuff/scan.h"
#include "stuff/growth.h"

typedef struct StuffKit {
    ScanShelf *scans;
    GrainShelf *tiles;
    const GrowthGround *ground;
    const void *bodies;
    const Marked *(*marked)(const void *bodies, const RHideMarks *of);
    const Pelt *(*pelt)(const void *bodies, const RBeast *of);
    /// Its locks, scales or short hair laid on these triangles of a model (Beast::strew, Beast::nap): what `Pelt.lock` and the like are told.
    /// `px`: for PELT_NAP alone, how wide a pixel is on each.
    const void *(*strew)(const void *bodies, Mem *m, const RBeast *of, PeltRow row, V3s at, Tris tris, Floats px, unsigned threads);
    /// A bird's feathers (c/bird/plume.h): those drawn on its skin, laid on these triangles; and all that is asked of a feather, at each place.
    const void *(*plumes)(Mem *m, const RBird *of, V3s at, Tris tris, unsigned threads);
    void (*plume)(const RBird *of, Text marks, const void *laid, V3s p, V3s n, const float (*still)[6], float px, PlumeSaid *out);
    /// The models from outside that the recipe reads, or NULL.
    Adopts *adopts;
    /// Pictures of a maker's own on a model's UVs, or NULL.
    struct Owns *owns;
    /// Where labels and pages are drawn, or NULL.
    Lithos *prints;
} StuffKit;

/// What is asked, by `what.is`.
enum { STUFF_SCAN = WHAT_ABOVE, STUFF_ORNAMENT, STUFF_SEWN, STUFF_FACE, STUFF_HAIRS, STUFF_UNDER, STUFF_VISAGE, STUFF_HIDE, STUFF_PELT, STUFF_ADOPT, STUFF_PUNCH, STUFF_SEEN, STUFF_OWN, STUFF_SERPENT, STUFF_SCALES, STUFF_PRINT, STUFF_PLUME, STUFF_STROKES, STUFF_BETWEEN, STUFF_JOINT, STUFF_GLOBE };

/// They hold on to `of` and to `kit`, which are to last as long as they do.
Coats stuff_coats(Mem *m, const RLayers *of, const StuffKit *kit);
Field stuff_field(Mem *m, const RField *of, const StuffKit *kit);
/// A line of a recipe.
PaintWay stuff_way(Mem *m, const RLines *of);

/// What `paint_all` and the like are to be given. `kit` is to last as long as any painting.
Stuffs stuff_ways(const StuffKit *kit);

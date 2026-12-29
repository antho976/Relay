// Marks thrown on whatever is there: blood, dirt, puddles, cracks, bullet holes, posters, road marks, writing. As sheets of variants with colour,
// normal, roughness and edge (`tex.decal`), laid in a level (`put`) by hand, by rule or along a line, and handed to both engines.
//
//   DecalAsk a = {.kind = "blood", .like = "splat", .n = 4, .size = 2048, .wide = .8, ..};      // what is 0 or NULL is the kind's own
//   decal_sheet(m, &a, &with, &maps);                                                         // pictures as those of tex.tile
//   lie.h: where they lie, and the skin of what is there that they cover
#pragma once
#include "decal/kinds.h"
#include "model/font.h"
#include "paint/apply.h"

/// What a sheet is asked to be. `wide`: metres of one mark. `age`: 0 fresh, 1 old. `wet`: how much it shines, below 0 its own.
typedef struct {
    const char *name;
    const DecalKind *kind;
    const char *like;
    uint32_t n, size, seed;
    double wide, tall, age, wet;
    bool colored;
    D3 color;
    Words text;
    const TileAsk *mat;        // of `own`: what it is of; NULL for the rest
    Green green;
    OutTo out;
    FontBytes serif, sans;     // the files letters are drawn from
} DecalAsk;

/// The pictures; false when it was stopped.
bool decal_sheet(Mem *m, const DecalAsk *a, const SheetWith *with, Maps *out);

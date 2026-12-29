// Marks thrown on whatever is there: blood, dirt, puddles, cracks, bullet holes, posters, road marks, writing. As sheets of variants with colour,
// normal, roughness and edge (`tex.decal`), laid on an asset (`a.decal`) or in a level (`put`), by hand or by rule, and handed to both engines.
//
//   DecalAsk a = {.kind = "blood", .like = "splat", .n = 4, .size = 2048, .wide = .8, ..};      // what is 0 or NULL is the kind's own
//   decal_sheet(m, &a, &with, &maps);                                                         // pictures as those of tex.tile
//   lie.h: where they lie, and the skin of what is there that they cover
#pragma once
#include "model/font.h"
#include "paint/apply.h"

/// What a kind is by itself. `like`: what it may be, the first its usual. `wide`: metres of one across; `tall`: how high for its width. `n`: how
/// many a sheet has. `deep`: how far it reaches into what it lies on, as a share of its width. `whole`: how much of it must have something under it.
typedef enum { DECAL_ANY, DECAL_FLOOR, DECAL_WALL } DecalLies;
typedef struct {
    const char *name, *like[8];
    double wide, tall;
    uint32_t n;
    DecalLies lies;
    bool turns;                // any way round is right; else it has an upper edge
    bool says;                 // it is of words: `text`
    bool runs;                 // one goes on into the next, end to end
    double whole;
} DecalKind;
extern const DecalKind decal_kinds[];
extern const size_t decal_many;
const DecalKind *decal_kind(const char *name);          // NULL: none
/// The kind as one of its own sorts has it: a hand is smaller than a pool, and a run of blood has an upper edge. `like` may be NULL.
DecalKind decal_as(const DecalKind *k, const char *like);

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

/// How a sheet is cut: columns and rows, how large a cell is and how large its mark, in metres; `metres`: the whole sheet, which is square.
typedef struct { uint32_t cols, rows; double wide, high, mark[2], metres; } DecalGrid;
DecalGrid decal_grid(uint32_t n, double wide, double tall, bool runs);
/// Where a mark is on the sheet, 0 to 1, u to the right and v up: its left, lower, right and upper edge.
void decal_cell(const DecalGrid *g, uint32_t i, double out[4]);

/// The pictures; false when it was stopped.
bool decal_sheet(Mem *m, const DecalAsk *a, const SheetWith *with, Maps *out);

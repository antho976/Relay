// The kinds of marks there are and how a sheet of them is cut: what a recipe is read by, and what lays them, without a word of painting.
#pragma once
#include "base/vec.h"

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

/// How a sheet is cut: columns and rows, how large a cell is and how large its mark, in metres; `metres`: the whole sheet, which is square.
typedef struct { uint32_t cols, rows; double wide, high, mark[2], metres; } DecalGrid;
DecalGrid decal_grid(uint32_t n, double wide, double tall, bool runs);
/// Where a mark is on the sheet, 0 to 1, u to the right and v up: its left, lower, right and upper edge.
void decal_cell(const DecalGrid *g, uint32_t i, double out[4]);

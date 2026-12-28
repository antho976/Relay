// What a figure's clothes need once its clips are there (src/rig/mend.rs), in C, to the last bit: the shapes they have where hips and knees
// bend far, which every engine plays, and what is never seen of them and under them cut away.
//
//   Mended d = mend_of(m, &f, lods, n, &ask);     mend_onto(m, &d, &f, lods, n);
//
// Left out: the key that says which sparser versions these are (Mended::laid); whoever keeps one knows them.
#pragma once
#include "dress/dress.h"

#define MEND_NAME "fold_"                                     // what the shapes are named, a number after it
LIST(Morphs, MorphsList);
LIST(FloatsList, MendAmounts);
typedef struct {
    Morphs shapes;                                            // by the points there are before any face goes
    MorphsList lods;                                          // of each sparser version
    MendAmounts amounts;                                      // of each clip, how much of each shape every frame has
    IdsList gone;                                             // the faces of the figure and of each sparser version that are never seen, rising: they go first
} Mended;
/// Handed in: src/rig/flex.rs `flexed` (what swings, as it was simulated, is the asker's to know) and hide.rs `never`.
typedef struct {
    void *of;
    void (*flexed)(void *of, Mem *m, const Figure *f, Morphs *shapes, MendAmounts *amounts);
    Ids (*never)(void *of, Mem *m, const Figure *f, Clips clips);
} MendAsk;
bool mend_takes(const Mended *d);                             // whether faces go
/// Puts them on the figure they were made for. Lists it shares with another stay as they are.
void mend_onto(Mem *m, const Mended *d, Figure *f, Figure *lods, size_t n);
Mended mend_for(Mem *m, const Mended *d, const Figure *f, const Figure *lods, size_t n, const MendAsk *ask);     // the same for other sparser versions of the same figure
Mended mend_of(Mem *m, const Figure *f, const Figure *lods, size_t n, const MendAsk *ask);

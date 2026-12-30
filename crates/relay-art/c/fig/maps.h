// What a figure is painted with, as it goes into its file. By itself: a paint's own words go with none of a figure's.
#pragma once
#include "file/bytes.h"

/// The pictures one material is painted with, as PNG files; empty for one there is not. (paint/sheet.h's Maps, which goes with no header here.)
typedef enum { FIG_COLOR, FIG_NORMAL, FIG_ORM, FIG_GLOW, FIG_GRAIN, FIG_CLEAR, FIG_KINDS } FigMapIs;
typedef struct { const char *end; Bytes b; } FigBeside;
LIST(FigBeside, FigBesides);
typedef struct {
    const char *material;
    uint32_t size;                  // how many pixels each side of them has
    bool within;                    // they go in the .glb: if not, it names the material alone
    Bytes file[FIG_KINDS];
    bool grained; float metres, strength;   // of its fine tiles
    FigBesides beside;              // the files that go beside the model, by how their names end; none when all is within
    const struct Maps *made;        // the set of c/paint it was painted as, with all that is said of it; NULL: pictures of hair, made of so many `drawings`
    size_t drawings;
} FigMap;
LIST(FigMap, FigMaps);              // the model's own set first, then the others

// A place worked out once its parts are made: what is put stands on its ground, what is strewn lies where the rules let it. The C of
// src/place/mod.rs and sound.rs.
#pragma once
#include "place/place.h"
#include "mesh/mesh.h"
#include "render/crowd.h"
#include "render/sky.h"
#include "world/world.h"

/// An asset as it was made: its mesh (three corners a face), the names its layer "mat" counts in, its box.
typedef struct { const Mesh *mesh; RTexts mats; V3 lo, hi; } PlaceBuilt;
/// What it needs of those above it.
typedef struct {
    void *of;
    bool (*built)(void *of, Text name, PlaceBuilt *out);     // false: the recipe does not finish it
    const SkyAsk *sky;                                       // the place's sky, read; NULL when it has none
    const WorldNeeds *world;
    unsigned threads;
} PlaceNeeds;

typedef struct { Text mesh; D3 at, rot; Text kind; JsonMap props; RSpan span; } PlacePlaced;
LIST(PlacePlaced, PlacePlaceds);
/// One asset in many places.
typedef struct { Text mesh; Twins twins; } PlaceStrewn;
LIST(PlaceStrewn, PlaceStrewns);
/// Where water throws up spray, and mist that was put: the middle, how far round, how much.
typedef struct { V3 at; float r, much; } PlaceSpray;
LIST(PlaceSpray, PlaceSprays);
typedef struct { bool is; float v[2]; } PlaceTwo;
typedef struct {
    PlacePlaceds placed;
    PlaceStrewns strewn;
    bool seen;                              // whether there is an eye: where it is, what it looks at, its lens
    D3 eye, look;
    double lens;
    RTexts said;                            // what came of each strewing and what is to be told, each as JSON
    PlaceSprays spray;
    PlaceTwo sun;                           // where the sky's sun went so that it reaches the land before the eye
    PlaceTwo open;                          // what part of the air before the eye it reaches: on the whole, and towards it
} PlaceLaid;
typedef struct { RSpan at; Text message, fix; } PlaceWrong;
enum { PLACE_MOST = CALL_PLACE_MOST };      // the most copies one place holds

/// Works out the place of a recipe that has one.
bool place_lay(Mem *m, const RRecipe *r, const PlaceNeeds *needs, PlaceLaid *out, PlaceWrong *wrong);
/// The cover the land of a place has, where it is of what goes dry; or NULL.
const RCover *place_turf(const RRecipe *r, const RPlace *p);
/// The share of a mesh's leaves that come apart: two of its triangles share an edge, and wind moves them by two numbers.
double place_torn(Mem *m, const Mesh *of);

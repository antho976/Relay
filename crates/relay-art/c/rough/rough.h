// Forms to begin from in clay: whole animals, birds and fish, a person, a head, a hand, a foot, a skull, each closed, in a stance, with the places
// on it told by name. Beasts and people are those of c/beast and c/human, bare, with their eyes, claws and horns; birds, fish and skulls are put
// together here. What comes out is the steps of a clay (clay/clay.h, whose words these are; it does not go with the recipe's), so whatever is
// done to clay goes on from there.
//
//   RoughAsk ask = {.kind = "hound", .pose = "sit", .height = 0.7f};
//   RoughSteps steps = {0}; if (!rough_steps(&m, &ask, threads, &steps, &why)) ..
//   RoughSpots spots = {0}; if (!rough_spots(&m, &ask, &spots, &why)) ..        // without making it: at once
//
// Metres, Z up, facing -Y, its left at +X, on the floor at z = 0.
#pragma once
#include "mesh/mesh.h"

typedef enum { ROUGH_BALL, ROUGH_LIMB, ROUGH_FLAP, ROUGH_LINE, ROUGH_BODY } RoughIs;
/// As ClayStep has them. keep: only what is in it stays; cut: it is taken away; thick: a flap's; wide, high: a line's, everywhere alike.
typedef struct { RoughIs is; bool keep, cut; float join; V3s at, by, more; V3 ways[3]; float thick, wide, high; const Mesh *body; const char *mark; } RoughStep;
LIST(RoughStep, RoughSteps);

typedef struct { const char *name; float v; } RoughSet;
LIST(RoughSet, RoughSets);
typedef struct { const char *bone; V3 by; } RoughTurn;                      // degrees about x, y, z, with all that hangs on it
LIST(RoughTurn, RoughTurns);
/// part: "" for all of it. height: 0 for the kind's own. jaw: how far open, 0 to 1. like: a person in words, "" for none.
typedef struct { const char *kind, *part, *pose, *like; float height, jaw; RoughSets sets; RoughTurns turns; uint32_t seed; } RoughAsk;
typedef struct { const char *name; V3 at; } RoughSpot;
LIST(RoughSpot, RoughSpots);
/// A slider and what it may be; `usual` is this kind's.
typedef struct { const char *name; float least, most, usual; } RoughSlider;
LIST(RoughSlider, RoughSliders);

LIST(const char *, RoughNames);
/// The name nearest to a misspelt one, as NearAsk has it.
typedef struct { void *of; const char *(*near)(void *of, const char *name, const char *const *names, size_t n); } RoughNear;

extern const char *const rough_KINDS[];
extern const size_t rough_MANY;
bool rough_is(const char *kind);
RoughSliders rough_sliders(Mem *m, const char *kind);
RoughNames rough_poses(Mem *m, const char *kind);
RoughNames rough_parts(Mem *m, const char *kind);                                // but for ""
RoughNames rough_bones(Mem *m, const char *kind);                                // what `turns` may name
bool rough_like(Mem *m, const char *like, RoughNear near, const char **why);  // whether these words say somebody
bool rough_spots(Mem *m, const RoughAsk *a, RoughSpots *out, const char **why);
bool rough_steps(Mem *m, const RoughAsk *a, unsigned threads, RoughSteps *out, const char **why);

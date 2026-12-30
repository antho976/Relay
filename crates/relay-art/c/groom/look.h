// What hair is like and its strands as lines, with nothing of rig/ or of render/, whose headers cannot stand together: groom.h makes them
// from a figure's hair, drawn.c hands them to a picture.
#pragma once
#include "recipe/recipe.h"

/// What a strand has of its colour that others have not. gray: how white it is, 0 to 1: of a few white hairs most are only on their way there.
typedef struct { bool streak; float gray, bright; RV3Opt own, tip; } GroomTint;
extern const RLook groom_LOOK;
#define GROOM_GRAY v3(0.52f, 0.50f, 0.46f)      /* a hair with no colour of its own any more: a little yellow, and no wire */
GroomTint groom_tinted(const RLook *l, uint32_t seed, uint32_t strand, uint32_t lock);
/// A strand's colour a share of the way from root to tip, and the light it gives itself.
V3 groom_look_at(const RLook *l, const GroomTint *own, float u, V3 *glow);

/// Strands as lines of `n` points each, one after another; half as thick as each is at its root, metres; and its number in the groom.
typedef struct { size_t n; V3s at; Floats wide; Ids which; } GroomStrands;
/// The same and all a picture asks of them. lock: the large one each is of.
typedef struct { GroomStrands s; Ids lock; const RLook *look; V3s tones, tips; uint32_t seed; float thin; } GroomLines;

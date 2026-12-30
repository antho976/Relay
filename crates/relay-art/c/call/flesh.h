// What a recipe asks of a body made whole: `f.beast(..)` and its paint (src/star_beast.rs), and flesh, skin, drawings, what lies on it and
// what grows out of it, `f.fat(..)` to `f.horn(..)` (src/star_flesh.rs). Each reads its options, says in the Rust's words what is wrong with
// them and writes down the rest; what it says goes by star_fail, so who calls looks at star_failed once.
//
// The calls themselves, methods of a Figure, come with src/star_figure.rs: they bind their options (the names are here) and hand on the figure.
#pragma once
#include "call/in.h"
#include "human/human.h"
#include "rig/mount.h"
#include "stuff/looks.h"

/// A figure as far as it is said. human: what human() said of it, NULL for none; places: on its bones.
typedef struct { RFigureRecipe *f; HumanRecipe *human; const PlaceAsk *places; } FleshOf;
/// The options of each, in order.
extern const char *const call_BEAST[18], *const call_FAT[7], *const call_MAW[18], *const call_EYE[11], *const call_CRUST[12], *const call_HORN[13], *const call_SKIN[14], *const call_STAIN[11], *const call_INK[15];

/// What the call says over its kind's usual.
void call_beast(Bound *b, RBeastRecipe *out);
/// The bones of a beast as the recipe's own.
void call_beast_bones(Star *s, const RBeastRecipe *r, RSpan at, RBoneRecipes *out);
/// How it is painted: `tex.body(f, coat="bay", marks=["blaze", "socks"])`.
void call_beast_looks(Bound *b, const RBeastRecipe *r, LooksPelt *out);

RTexts call_without(Bound *b);                                   // what a human() body is made without
void call_fat(FleshOf *f, Bound *b, RSpan at);
void call_skin(FleshOf *f, Bound *b, RSpan at);
void call_ink(FleshOf *f, Bound *b, RSpan at);
void call_stain(FleshOf *f, Bound *b, RSpan at);
void call_maw(FleshOf *f, Bound *b, RSpan at);
void call_eye(FleshOf *f, Bound *b, RSpan at);
void call_crust(FleshOf *f, Bound *b, RSpan at);
void call_horn(FleshOf *f, Bound *b, RSpan at);

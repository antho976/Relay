// A crowd nobody sees twice: from one recipe many people of a town or an army, who differ in face, build, age, hair, clothes, colours and gait, and
// share their bones, one material and one set of pictures, so that a hundred of them stand in a scene.
//
// What a recipe says of it is read in said.c: kinds of people, slots of clothes with the pieces that can be in each, and what may not go together. Who
// is who is thrown there and then, by rules, so that a recipe knows its people by name; each is an ordinary figure of the recipe with `folk` set.
// Every piece of clothing, head of hair and skin is made ONCE, by all the means there are for one person, on a body nobody sees. What a member is,
// is then laid together (make.c): the skin and each piece carried over to its body (like.c), the inner ones pressed in under the outer ones and what
// is never seen left out (wear.c), coloured by its points, all on one sheet of pictures (sheet.c), and seen from afar of fewer triangles (far.c).
#pragma once
#include "recipe/recipe.h"

/// A range a number is thrown from.
typedef struct { double lo, hi; } FolkSpan;
typedef struct { Text mat; D3s of; } FolkTint;                      // mat: which of its materials those colours are for; empty: the one there is most of
LIST(FolkTint, FolkTints);
typedef enum { FOLK_WEAR, FOLK_HAIR, FOLK_SKIN } FolkIs;
/// One thing that is made once. on: the figure it was made on, all that lies on it besides only there to shape it; mats: which of its materials are
/// the piece. share: how often it is worn beside others in its slot. who: the kinds that wear it, none said: all.
typedef struct { Text name; FolkIs is; RTexts mats, who; FolkTints tints; double share; const RFigureRecipe *on; RSpan span; } FolkPiece;
LIST(FolkPiece, FolkPieces);
/// Of a slot one piece is worn, or none (UINT32_MAX in the list of them, with a share of its own).
typedef struct { Text name; Ids of; Reals shares; } FolkSlot;
LIST(FolkSlot, FolkSlots);
/// A kind of people and how many of the crowd they are. face: words, one of which is taken; gaits: styles of c.walk(); grey: how grey its hair goes.
/// like: the ready kind it was made from, whose clothes it may wear too.
typedef struct { Text name, like; double share; FolkSpan masc, muscle, weight, age, height; RTexts face, gaits; D3s skins, hairs, eyes; } FolkKind;
LIST(FolkKind, FolkKinds);
typedef struct { uint32_t piece; D3s tints; } FolkOn;               // tints: one for each of the piece's
LIST(FolkOn, FolkOns);
/// Somebody: `who` as human() has it; on: inner to outer; skin: the piece its skin is.
typedef struct { uint32_t kind, skin; const RHumanRecipe *who; FolkOns on; D3 tone, eyes, hair; double grey, pace; Text gait; } FolkPerson;
LIST(FolkPerson, FolkPersons);
typedef struct {
    Text name; FolkPieces pieces; FolkSlots slots; FolkKinds kinds; struct FolkNevers { RTexts *p; size_t n, cap; } never; FolkPersons people;
    FolkPersons spare;                                              // of each kind some who are nobody (kind and on alone): what they wear is for somebody whom his own clothes do not suit
    uint32_t tris, size, seed; const RFigureRecipe *mover;          // mover: somebody nobody sees who walks and stands in each gait there is among them; NULL: they have no clips
} FolkSaid;

/// A crowd as it was said, of a figure that is one of it; `one`, if asked for, who that is.
const FolkSaid *folk_of(const RFigureRecipe *r, const FolkPerson **one);
extern const char *const folk_READY[3];

// ---- said.c
#include "call/call.h"
extern const Native folk_CALLS[]; extern const size_t folk_N_CALLS;
/// The figures the pieces are made on are settled with those of the recipe (call/eval.c): put among them, and taken back, when each crowd has its key.
void folk_lent(Star *s);
void folk_taken(Star *s);

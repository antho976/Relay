// The combing a recipe asks for (RCombed) as c/comb has it, and the hair made of it.
#pragma once
#include "comb/comb.h"
#include "recipe/recipe.h"

struct MakeNeeds;
/// All of it but what is said by place and what cuts it, at the size its length asks where nobody says otherwise.
CombAsk comb_asked(Mem *m, const RCombed *c, uint8_t level);
/// How its picture is drawn.
RCombLook comb_look(const RCombed *c, D3 color, const D3 *root, const D3 *tip);
CombDraw comb_drawn(const RCombLook *l);
/// Combed hair whose file has colours by point wears those: hair has one colour and a second it goes to (`other`), so they are the two its points lie between,
/// and at its roots and tips what those are to the middle of a hair. For all stuffs of a recipe, once its files are read; asked again it changes nothing.
void comb_colored(const RRecipe *r, const struct MakeNeeds *n);
struct Makers;
Why comb_made(struct MakeNeeds *n, Mem *m, const RCombed *c, uint8_t level, const struct Makers *by, Mesh *out, CombCost *cost);

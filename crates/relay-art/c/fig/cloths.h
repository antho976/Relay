// Cloth and dressed bodies while they are asked for: src/cloth/mod.rs `fallen`, `lies`, `make`, `detailed` and `drop`, src/cloth/wear.rs `figure`,
// `laid` and `legs_of`, and src/rig/make.rs `stood`. A body wears cloth that fell on a body that wears cloth: each is made once and kept as long
// as the recipe is, found again by what it was made from. What figures ask of them besides is in fallen.h.
#pragma once
#include "fig/ask.h"

typedef struct FigCloths FigCloths;
/// `ask` stays where it is as long as this is asked. By several threads at once: they take turns.
FigCloths *fig_cloths(const FigAsk *ask);
void fig_cloths_done(FigCloths *c);
/// The mesh of a cloth, and of a body with all it wears.
const char *fig_cloth_mesh(FigCloths *c, Mem *m, const RCloth *of, Mesh *out);
const char *fig_body_mesh(FigCloths *c, Mem *m, const RFigureRecipe *of, Mesh *out);

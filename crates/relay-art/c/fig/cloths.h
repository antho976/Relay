// Cloth and dressed bodies while they are asked for: src/cloth/mod.rs `fallen`, `lies`, `make`, `detailed` and `drop`, src/cloth/wear.rs `figure`,
// `laid` and `legs_of`, and src/rig/make.rs `stood`. A body wears cloth that fell on a body that wears cloth: each is made once and kept as long
// as the recipe is, found again by what it was made from. What figures ask of them besides is in fallen.h.
#pragma once
#include "fig/ask.h"
#include "cloth/told.h"

typedef struct FigCloths FigCloths;
/// `ask` stays where it is as long as this is asked. By several threads at once: they take turns.
FigCloths *fig_cloths(const FigAsk *ask);
void fig_cloths_done(FigCloths *c);
/// What else is asked for again while a recipe is made, as a bare body for each garment that falls on it: found by its key; NULL: it is not here.
const void *fig_cloths_had(FigCloths *c, const uint8_t key[32]);
/// `of`, which lies in `own`, kept as long as `c`: true, and `own` is no longer the caller's; false: there are enough, all is as it was.
bool fig_cloths_hold(FigCloths *c, Mem *own, const uint8_t key[32], const void *of);
/// The mesh of a cloth, and of a body with all it wears.
const char *fig_cloth_mesh(FigCloths *c, Mem *m, const RCloth *of, Mesh *out);
/// The skin of a head and what hangs from it, and where that bone is, for what is made to it.
const char *fig_cloth_head(FigCloths *c, Mem *m, const RShape *on, V3s *pts, V3 *neck);
/// The lines of that name on a cloth, a closed one ending where it began: `from` is where each begins in `at`, and the end of the last.
const char *fig_cloth_lines(FigCloths *c, Mem *m, const RCloth *of, Text name, D3s *at, Ids *from);
const char *fig_body_mesh(FigCloths *c, Mem *m, const RFigureRecipe *of, Mesh *out);
/// How each cloth in a shape fell, which is part `part` of what is asked about. The words last as long as `c`.
void fig_cloth_told(FigCloths *c, Mem *m, const RShape *of, size_t part, ClothTolds *out);

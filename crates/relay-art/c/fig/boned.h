// A figure whose bones are found (`rig()`): its own shapes are made before there is a bone, those are found in them (c/bones), and what holds each point after.
#pragma once
#include "fig/body.h"

typedef struct FigBoned FigBoned;
/// Makes what the bones are found in, or takes the file's body; `f` gets the bones, and a file's body its weights.
bool fig_boned(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, FigBoned **out, RSpan *at, const char **why);
bool fig_boned_is(const FigBoned *b, size_t part);                     // whether that part is held by them; false where `b` is NULL
const Mesh *fig_boned_part(const FigBoned *b, size_t part, size_t at, uint32_t own, uint32_t inner);       // as it was made, if it has that place and those numbers; else NULL
Ats fig_boned_bends(Mem *m, const FigBoned *b);                        // the joints within its limbs: where twist() has something to keep in shape
/// The body that what is worn lies on, where something is worn; false: nothing asks for it.
bool fig_boned_body(Mem *m, const FigBoned *b, const RFigureRecipe *r, Figure *under, unsigned threads);
/// part: of which mesh each face is, from `first` on the recipe's parts in their order; found: which of those are held so.
Hangs fig_boned_held(Mem *m, const FigBoned *b, const RFigureRecipe *r, const Mesh *mesh, Ids part, Flags found, uint32_t first, unsigned threads);

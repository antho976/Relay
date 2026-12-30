// What a recipe asks of hair: `f.groom(..)` and `f.hair(..)`, read here and grown in c/groom. The C of src/star_groom.rs.
//
// The calls themselves, methods of a Figure, come with src/star_figure.rs: they bind their options (the names are here) and put what these give
// into the figure. What is wrong is told by star_fail, so who calls looks at star_failed once.
#pragma once
#include "call/in.h"

extern const char *const call_GROOM[41], *const call_HAIR[40];      // the options of groom() and of hair(), in order
/// A colour of hair, linear: as any other is said, or by the word for it.
D3 call_tone(Star *s, Val v, const char *what);
/// hair()'s second word was the name of its material once, and one that can only be that is so still. Before anything else is read of it.
void call_hair_named(Bound *b);
/// The colour a call of hair() says.
RD3Opt call_hair_said(Bound *b);
/// A head's hair, and a beard in its colour.
RGroomRecipes call_hair(Bound *b, RSpan at);
/// known: its kind, where the call has no word for it, or NULL. furred: it is asked of a beast, which has fur of its own.
RGroomRecipe call_groom(Bound *b, RSpan at, const char *known, bool furred);
/// The coat of a beast as strands, in place of its locks of solid mesh, and its mane with it unless that is asked for by itself.
void call_coat(Star *s, RFigureRecipe *f, const RGroomRecipe *own);
/// The same, unasked, of one that is painted.
void call_coat_usual(Star *s, RFigureRecipe *f);

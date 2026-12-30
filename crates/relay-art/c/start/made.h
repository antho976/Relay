// Shapes to begin from, of what is made: `start("bottle", neck=.4)`. How each looks is written in recipes of the tool's own (made_*.star, one text for
// star_book), which run beside the one that asks; what they give is solids and places by name, and nothing of them is in the recipe but the solids.
#pragma once
#include "call/in.h"

Text start_book(void);                                       // KINDS, ALIAS and made_() are what C asks of it
/// `start(kind, ..)` where the kind is one of these; whoever has more kinds asks `start_has_made` first.
Val start_made(CALL_ARGS);                                 // in call/in.h too, for the list of calls
bool start_has_made(Star *s, Text kind);
const char *const *start_made_kinds(Star *s, size_t *n);    // their names, for a mistake

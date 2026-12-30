// Shapes to begin from, in a recipe: `start(..)` and what `.set()` and `.place()` make of their places. Laid down in c/start.
#pragma once
#include "call/in.h"
#include "start/start.h"

/// Every slider a kind of c/start may have. One more goes here and in told/shapes.txt.
#define START_SLID "thick", "long", "bend", "curl", "spread", "fingers", "head", "legs", "neck", "wings", "open", "twist", "petals", "branches", "fins", "jaw", "nose", "arms", "wide"
Val call_start(CALL_ARGS), call_set_on(Bound *b, Val self);
/// Where a place of that name is on a shape that has any. False: it has none; or with `may`, not that one. Else told, where there is none so called.
bool call_start_place(Star *s, const RShape *o, Text name, bool may, D3 *at);
bool call_form_place(Star *s, const RShape *o, Text name, D3 *at);      // form.c: the same of a solid.form() in it; tells nothing

// ---- clay.c
RClay call_clay_of(Star *s, Val self);
Val call_clay_done(Star *s, const RClay *c, const RClayStep *more, size_t n);
D3 call_clay_spot(Bound *b, const RClay *c, const char *n);
void call_clay_marked(Bound *b, const RClay *c, RClayStep *o);          // mark=

// What forge.c, arms.c and guns.c of c/call share: star_forge.rs, star_horned.rs, star_arms.rs and star_gun.rs.
#pragma once
#include "call/in.h"
#include "forge/forge.h"

/// Something forged as a kit, a part for each of its stuffs (star_forge `kit`).
Val forged_kit(Star *s, RForgedThing what);
/// A number between two; a word of a list. A mistake is told in the words of star_forge's `within` and `one_of`.
double forged_within(Bound *b, const char *n, double usual, double lo, double hi);
Text forged_word(Bound *b, const char *n, Text usual, const char *const *all, size_t many);
/// The first thing of this kind a kit was made as; NULL for none.
const RForgedThing *forged_in(Val v, uint32_t kind);
Val forged_gun(CALL_ARGS);
Val forged_fitting(CALL_ARGS);
/// `forge.paint` of a gun: false when it is given anything else.
bool forged_gun_paint(Star *s, const Val *a, Val *out);
/// Without the spaces round it, as the Rust's `trim`.
Text forged_bare(Text t);

// What can be done to a vehicle to make a wreck of it. wreck.c does each of these to its own kinds; flywreck.c to what flies.
#pragma once
#include "vehicle/craft.h"
/// Something that ran into it: where, how wide, which way and how far it pushed.
typedef struct { D3 at; double r; D3 push; } Blow;
LIST(Blow, Blows);
enum { ON_PAINT = 1u << PAINT, ON_SECOND = 1u << SECOND, ON_WOOD = 1u << WOOD, ON_TRIM = 1u << TRIM, ON_STEEL = 1u << STEEL, ON_DECK = 1u << DECK, ON_LAMP = 1u << LAMP, ON_RUBBER = 1u << RUBBER };
double wreck_noise(D3 p, double size, uint64_t seed);                                   // -1 to 1, smooth
void wreck_hit(Craft *b, uint64_t seed, Blows blows);
void wreck_turn(Craft *b, const char *bone, const D3 *about, double deg);               // about its hinge, or `about`, with all that hangs on it
void wreck_gone(Craft *b, const char *bone, Stuff of);                                  // `of`: NO_STUFF for all that is on it
void wreck_hole(Craft *b, uint64_t seed, unsigned stuffs, D3 at, double r);
void wreck_glass(Craft *b, uint64_t seed, double share);
void wreck_lay(Craft *b, double over, double fore);                                     // by degrees about y and x, and down on the floor again
void wreck_bent(Craft *b, const char *const *bones, size_t n, Bend3 f);                 // what is on some bones, or on all, moved by one rule
void wreck_off(Craft *b, uint64_t seed, const char *bone, D3 at, D3 way, double rag, double reach);   // broken off: nothing left past there as far as `reach` (0: at all), on one bone or on all
/// Which of these triangles (three points each) lies foremost at each pixel, seen down z in a picture so many pixels across.
Ids wreck_foremost(Mem *mem, const D3s *at, double pixels, double finest);
void wreck_lined(Craft *b, const char *bone, unsigned stuffs, double behind);            // cloth: all of it given its other side
void wreck_finer(Craft *b, const char *bone, double longest);

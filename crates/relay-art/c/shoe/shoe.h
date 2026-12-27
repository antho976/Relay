// Shoes and boots made on the body that wears them: `f.shoes(...)`. A smooth foot, the last (last.c), is measured off the body's own; the upper is
// one sheet over it (sheet.c), stood on a sole of its own (sole.c), sewn, laced and buckled (dress/fitted.h). The left one is measured and the
// right one is it turned over, wherever the body is the same on both sides. The C of src/rig/shoe, to the last bit.
//
// A sole goes under a foot, so the whole body stands higher by as much: the ground stays at 0. Until all is made and painted everything is where it
// was barefoot, and the shoes reach below 0; whoever dresses the figure then lifts it all at once.
//
// A shoe with a high heel is made on the flat foot too, with what it stands on laid out flat under it (post.c). As it is raised, the foot, the shoe
// and all that is near them are bent together into how a foot stands in it (Arch). No bone turns for that: with its foot bone at rest a shoe stands
// flat on heel and ball, in any clip, of this body or another's.
//
//   ShoesMade made; const char *why;
//   if (!shoe_make(m, recipe, f, globals, (ShoeSkins){skins, n}, slot, threads, &made, &why)) ..;
#pragma once
#include "dress/fitted.h"
#include "recipe/recipe.h"
#include "shoe/kinds.h"

/// A foot stood up in a high heel: a map of places beside it, the same for the shoe, the skin in it and the cloth round it.
typedef struct Arch {
    V3 o, out, ahead;
    float k, long_;
    float ankle[2];                                          // ahead and up, from the back of the heel on the floor
    float tendon;                                            // how far up from the heel its tendon is drawn along
    V3s line;                                                // the sole of the foot, every step of its length: ahead, up, and how steep it goes down
    float turn;                                              // how far the foot is turned at the ankle, radians
} Arch;
/// The same for the other foot, where that is this one turned over.
Arch shoe_arch_over(const Arch *a);
void shoe_arch_to(const Arch *a, const float p[2], float out[2]);        // where a place beside the foot goes, ahead and up in its own axes
void shoe_arch_back(const Arch *a, const float q[2], float out[2]);      // the place that goes to `q`
float shoe_arch_lowest(const Arch *a, float thick);                      // the lowest the lower side of a sole `thick` under the foot is
V3 shoe_arch_moves(const Arch *a, V3 p, float much);                     // how far a place on the body moves, `much` of the way
V3 shoe_arch_along(const Arch *a, V3 p, V3 line, float much);            // a line on the body there, turned along
V3 shoe_arch_turned(const Arch *a, V3 p, V3 normal, float much);         // a normal there
bool shoe_arch_own(const Arch *a, V3 p);                                 // whether a place is on its side of the body
float shoe_arch_near(const Arch *a, V3 p);                               // how much of the foot's own way what is loose there goes
extern const FittedArch shoe_ARCH;                                       // those of them that stand a figure up

/// The body's own skin first, then what is worn under the shoes.
typedef struct { const Figure *const *p; size_t n; } ShoeSkins;
typedef struct {
    Fitteds of;
    float lift;                                              // how much higher a body stands in them
    Arches arches;                                           // on what, if they are high
} ShoesMade;
/// The shoes `r` says. g: where the bones stand at rest; slot: the number of a material.
bool shoe_make(Mem *m, const RShoesRecipe *r, const Figure *f, Pose g, ShoeSkins skins, FittedSlot slot, unsigned threads, ShoesMade *out, const char **why);
/// How far up the leg a pair goes that lies on it like a glove, or stands it up on a high heel; false for others.
bool shoe_close(const RShoesRecipe *r, float *high);

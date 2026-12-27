// What a gun is told by, and what is asked of one: beside recipe.h and beside c/solid's headers alike, whose shapes have the same
// names (gun.h has the rest).
#pragma once
#include "forge/lists.h"

typedef struct { const char *kind; double length; const char *barrel, *stock, *grip, *fit[16]; size_t fits; const char *detail, *only, *finish; double wear; uint32_t seed; } Gun;
/// How letters are written: `ForgeNeeds.written` of forge.h.
typedef struct { void *of; const char *(*written)(void *of, Mem *m, const char *text, double size, const char *font, double spacing, double align, double wide, void *out); } GunWriter;
typedef struct { const char *bone, *mat; } GunStuff;
LIST(GunStuff, GunStuffs);
/// What it is of, each with the joint it goes with, in the order all its kind have.
GunStuffs gun_stuffs(Mem *m, const Gun *g);
/// What of a gun is of this stuff, and goes with the joint it says.
Why gun_make(Mem *m, const Gun *g, const char *mat, const GunWriter *by, unsigned threads, Mesh *out);
const char *gun_like(const Gun *g, const char *mat);
extern const char *const GUN_MATS[18];

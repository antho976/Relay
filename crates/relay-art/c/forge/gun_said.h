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
extern const char *const GUN_MATS[18], *const GUN_CLIPS[3];

// ---- what moves on it and where it is held, in millimetres on the bench
typedef struct { const char *name, *parent; D3 at; } GunJoint;
/// A place with a name: where a hand goes, or something is fixed.
typedef struct { const char *name, *bone; D3 at, rot; } GunPoint;
typedef struct { D3 at, size; double lean; } GunBox;                        // what a game bumps into; `lean`: about y, degrees
LIST(GunJoint, GunJoints);
LIST(GunPoint, GunPoints);
LIST(GunBox, GunBoxes);
typedef struct { GunJoints joints; GunPoints points; GunBoxes boxes; D3 hold; } GunFrame;    // `hold`: what stands at the model's origin
GunFrame gun_frame(Mem *m, const Gun *g);
D3 gun_place(D3 p, D3 from);                                                // a place of the bench in the model, metres
const char *gun_hand(const Gun *g);                                         // what the hand holds is of
static inline bool like(const char *a, const char *b) { return !strcmp(a, b); }

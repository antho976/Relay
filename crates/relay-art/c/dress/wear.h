// Clothes cut from the body's own skin, and the creases in them: src/rig/wear.rs and crease.rs in C, to the last bit.
#pragma once
#include "dress/dress.h"

/// How much of each bone's length a garment is on: 0 to 1, INFINITY for all of it, WEAR_NOT for a bone it is not on.
#define WEAR_NOT (-1.f)
/// The bones that names mean: `upperarm` is both upper arms, `thigh_l:0.4` the first 0.4 of one thigh, `spine_*` is `spine`.
bool wear_bones(Mem *m, const Figure *f, Words names, NearAsk near, Floats *out, const char **why);
bool wear_clothed(Mem *m, const Figure *f, Words names, NearAsk near, Floats *out, const char **why);     // and on a whole hand's fingers too
/// How far inside the cut each point is: the hem is where it is 0, and well inside from 0.25. `g`: where the bones are at rest.
Floats wear_inside(Mem *m, const Figure *f, Pose g, const Mesh *mesh, Hangs skin, Floats on);

typedef struct { uint32_t a, b; float x; } WearOf;           // a share of the way from one of the skin's points to another
LIST(WearOf, WearOfs);
/// A garment before its hems are turned in: where it lies, the skin under each point and the way out there, and where on the skin that is.
typedef struct { V3s pos, at, up; Tris tris; WearOfs of; } WearSheet;
/// The skin (triangles) where `s` is above 0, cut along that line, `out` metres off and evened out `soft` times.
WearSheet wear_sheet(Mem *m, const Mesh *mesh, Floats s, float out, uint32_t soft);
Mesh wear_hemmed(Mem *m, const WearSheet *l, Edges hems, float out);
Mesh wear_cut(Mem *m, const Mesh *mesh, Floats s, float out, uint32_t soft);

typedef struct {
    float folds, wide, out;                                  // how much there is to spare (1: a tailored jacket), how broad a crease is, how far off the skin
    uint32_t fine;                                           // how often the light sheet's triangles are cut in four
    RReal6BoolsList seams, pulls;                            // lines it is sewn along, and pulled along, each from where it is held
} CreaseAsk;
typedef struct { WearSheet light, fine; Ats beside; } Creased;     // beside: which of the pulls asked for do not lie on it
Creased crease_of(Mem *m, const WearSheet *sheet, const Figure *f, const Mesh *mesh, Hangs skin, const CreaseAsk *ask, unsigned threads);
/// A garment with its creases: the light one, the fine one with its normals.
void wear_creased(Mem *m, const Mesh *mesh, Hangs skin, Floats s, float out, uint32_t soft, const Figure *f, const CreaseAsk *ask, unsigned threads, Mesh *light, Mesh *fine, Ats *beside);

/// A piece of a line laid on what is worn (panel.rs `laid`): its ends, the way out there, which line it is of.
typedef struct { V3 a, b, n; size_t line; } LaidSeg;
LIST(LaidSeg, LaidSegs);
/// A line of the recipe on what is worn, in steps of 3 mm, put to `out`. NULL, or why not. `outline`: it closes too where its ends are near.
const char *crease_laid(Mem *m, RReal6Bools line, const Bvh *tree, size_t which, bool outline, LaidSegs *out);

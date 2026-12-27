// src/tex/mats.rs in C: materials ready made: what stone, steel, wood, leather or cloth looks like close to and worn, each a few coats
// an agent can add its own to, as a recipe holds them (c/recipe). Sizes are the real ones, in metres, so a thing twice as large gets more
// grain and not larger grain. Each has tone, roughness and height at three scales or more (the block, the hand, the grain).
#pragma once
#include "recipe/recipe.h"

/// What every ready material may be told. What is not there (`is` false) is its own way.
typedef struct {
    RTextOpt kind;          // which stone, wood or clay: `mats_kinds`
    RD3Opt color;
    double wear, dirt, age; // 0 is new, 1 much used; `age` is what years do that nobody touched
    RRealOpt moss;
    double damp;            // wet through in places, 0 to 1
    RRealOpt rough;
    double scale;           // how large its grain is, times the real one
    uint32_t seed;
    RRealOpt rust;          // on iron and steel; the green or brown on copper, brass and bronze
    double heat;            // the colours fire leaves on steel
    Text weave, under;      // cloth: `mats_weaves`; what shows where paint is gone: another material's name
    RRealOpt boards;        // wood: how wide the boards are that a wide thing is joined of, in metres; 0 for one of a piece
} MatsLook;
/// As it is when nothing is said.
MatsLook mats_usual(void);

enum { MATS_NAMES = 62, MATS_WEAVES = 9, MATS_MARKS = 11, MATS_KINDS = 6 };
extern const char *const mats_names[MATS_NAMES], *const mats_weaves[MATS_WEAVES];
/// What a tool that works a shape says of it, point by point (mesh layers `mark:<name>`), and the ready materials read.
extern const char *const mats_marks[MATS_MARKS];
/// What `kind=` may be, by material.
typedef struct { const char *name; const char *kinds[8]; } MatsKinds;       // a NULL after the last
extern const MatsKinds mats_kinds[MATS_KINDS];

/// The coats of a material by its name, put after those in `out`; false (and none) when there is none of that name.
bool mats_made(Mem *m, Text name, const MatsLook *l, RLayers *out);
/// The years alone, for a material of the recipe's own: what they do to any stone, brick, plaster or fired clay, whatever its colour is.
void mats_years(Mem *m, const MatsLook *l, RLayers *out);
/// What a fire that went off in a thing does to it: its paint is gone but for scabs, its metal black, scaled and red with heat's own rust.
void mats_burnt(Mem *m, uint32_t seed, RLayers *out);
/// Metal thread woven into a braid: over all of a thing, or a line of it sewn on a little in from each of its edges.
void mats_lace(Mem *m, D3 c, bool all, RLayers *out);

/// How a material is sewn: its thread; in metres how thick the cloth is where it is turned in, a stitch and what is between two, the
/// thread's width; rows at a seam, metres from it; a second row beside that of a hem, metres further in (0 for none); how deep the puckers
/// are and how wide; the colour rubbed on its ridges, and how much, 0 to 1.
typedef struct { D3 thread; double thick, length, gap, wide, seams[2]; int n; double second, pucker, size; D3 pale; double paled; } MatsSewn;
/// The coats that sew a cloth, over its own (src/tex/sewn.rs, `coats`): nothing on what no cloth is.
RLayers mats_sewn(Mem *m, const MatsSewn *w, D3 dark);

/// src/rig/graft/paint.rs: what grows on a figure, by its kind: "flesh", "fang", "horn", "bone", "eyeball". `l`: its colour, roughness, dirt
/// and seed count. And what a crust is on the skin it grows out of.
bool mats_grown(Mem *m, Text kind, const MatsLook *l, RLayers *out);
void mats_crusted(Mem *m, RD3Opt color, uint32_t seed, RLayers *out);

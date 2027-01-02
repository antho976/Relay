// src/tex/mats.rs in C: materials ready made: what stone, steel, wood, leather or cloth looks like close to and worn, each a few coats
// an agent can add its own to, as a recipe holds them (c/recipe). Sizes are the real ones, in metres, so a thing twice as large gets more
// grain and not larger grain. Each has tone, roughness and height at three scales or more (the block, the hand, the grain).
#pragma once
#include "mats/names.h"
#include "recipe/recipe.h"

/// What every ready material may be told; c/call's `CallLook` has the same in the same order. What is not there (`is` false) is its own way.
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
    RRealOpt boards;        // wood: how wide the boards are that a wide thing is joined of, in metres; 0 for one of a piece
    Text weave, under;      // cloth: `mats_weaves`; what shows where paint is gone: another material's name
} MatsLook;
/// As it is when nothing is said.
MatsLook mats_usual(void);

enum { MATS_WEAVES = 9, MATS_MARKS = 13, MATS_KINDS = 9 };
/// The mark `pull` goes from 0 to 1 over so many metres across the lines of a pull (fig/taut.c).
#define MATS_SPAN 0.44
extern const char *const mats_weaves[MATS_WEAVES];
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

/// Masks that ready materials wear by, 0 to 1 (words.c): bright along the edges something slides over, by lengths of them; edges broken up by the grain,
/// `patch` metres; where nothing rubs and no rain falls, so far out of corners.
RField mats_rubbed(Mem *m, const MatsLook *l, double wide, uint32_t k);
RField mats_worn(Mem *m, const MatsLook *l, double wide, double patch);
RField mats_hidden(Mem *m, const MatsLook *l, double reach);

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

// ---- src/tex/words.rs: one word for a stuff wherever it is said, in large or small letters
/// The coats of anything there is a word for: a name of `mats_names`, a word people use for one of them in a colour, or a word of
/// `stuff_names`. What the word says of its colour gives way to what the call says. False: there is none.
bool mats_paint(Mem *m, Text name, const MatsLook *l, RLayers *out);
/// What a material said to be like it is.
bool mats_stuff(Mem *m, Text name, RStuff *out);
/// The fine tile that is on it (stuff/grain.h); -1 for no such word.
int mats_tile(Mem *m, Text name);
/// Every word there is a paint for.
RTexts mats_all(Mem *m);
/// The paint of what a garment brings along, told by its own name: `Wool_8e2622`, a stuff in a colour; `Wool_8e2622_c9a24a`, that with lace
/// of the second sewn in from its edges; `Coat_laced_c9a24a`, what `Coat` is painted with, laced so; `Braid_c9a24a`, all lace.
bool mats_named(Mem *m, Text name, const RTextMats *told, RLayers *out);
/// A colour by its name as people say it of cloth, or `#rrggbb`: six letters without the #. Not there: it is none.
RTextOpt mats_dyed(Mem *m, Text s);
/// What ready-made shoes and gloves bring besides what they are asked to be of, painted.
RTextMats mats_stock(Mem *m);
/// A cloth as it falls (src/cloth/mod.rs, `FABRICS`) and how thick it is, metres. `bends`: how stiff a piece of it by itself is, newton metres, by how far such stuff hangs out over an
/// edge: what settle takes. That of `is`, mostly two to six times as much, is what ready garments were cut and tried with.
/// `crease`: bent further than so round, one over metres, it gives and a fold keeps a sharp edge; 0 is the usual. Chosen by what folds look like, not measured: flax hardly springs back, wool
/// does, and hide is too thick to be bent sharply.
typedef struct { const char *name; RFabric is; double thick, bends, crease; } MatsFabric;
enum { MATS_FABRICS = 23 };
extern const MatsFabric mats_fabrics[MATS_FABRICS];
/// How it falls, when the word is one for a cloth; NULL for none.
const MatsFabric *mats_fabric(Mem *m, Text name);
/// Why a word is no `fabric=`, after the words `what`.
Text mats_no_fabric(Star *s, Mem *m, Text name, const char *what);

// ---- src/tex/mod.rs
/// The same shape with nothing on it a normal map can show: no bevels, no smoothing, no lumps. What it has in common with `s` they share.
RShape mats_plainer(Mem *m, const RShape *s);
/// The same asset of such shapes.
void mats_lighter(Mem *m, const RAssetRecipe *a, RAssetRecipe *out);

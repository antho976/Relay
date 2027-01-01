// A maker's own pictures, held against what they are of: colours nothing real has, metal that is none, a normal picture that is no such picture or has its
// green turned over, light painted in, a patch that comes again and again, pieces of the picture with nothing round them, a blurred place beside sharp
// ones. Read as they lie on the model, stuff by stuff, of any file; found is only what is wrong, and where. And what 42 common stuffs are in numbers
// (dyed_real), for who asks for one by its name.
//
// What it shares: probe/skin.c lays a stuff out and hands it in, and says how its UVs lie; eye/ sees the whole from outside (blotches of one size, the same line on every edge).
#pragma once
#include "probe/probe.h"
#include "render/material.h"
#include "tree/tree.h"

/// One stuff of a file. `tris`: which of the file's triangles; `uv`: where each lies in the picture; `chart`: which UV piece it is of; `mirrored`, `turned`: of
/// each piece, as probe/skin.c has them. `tiles`: its picture is laid again and again. `of`: what a finding begins with. `texel`: pixels of the picture a metre.
typedef struct {
    const ProbeFile *f;
    const ProbeForm *s;
    const ProbeMat *mat;
    const Picture *const *maps;
    const uint32_t *tris, *chart;
    const V2 (*uv)[3];
    size_t n, charts;
    const uint8_t *mirrored;
    const double *turned;
    bool tiles;
    double area;
    const char *of;
} DyedStuff;

/// A place of the surface with all that is said of it there: its light in linear numbers, 0 to 1. `seen`: how bright, of one number. `plain`: its face shows no more than one pixel, as of a palette.
typedef struct { V3 at, way, light; float seen, rough, metal, shade; uint32_t tri; bool plain; } DyedSpot;
LIST(DyedSpot, DyedSpots);
/// Of all stuffs, for what only the whole can tell.
typedef struct { Mem *m; DyedSpots spots; } DyedWhole;
/// What was measured, whether it is a fault or not: for the tests, and for setting a bound.
typedef struct DyedNumbers {
    double part[3][3];           // light of what is no metal, light of metal, roughness: 5, 50, 95 in 100
    double dark, bright, metal, metal_dark, copy, copy_off;
    double votes[2][4][5];       // relief: of pieces as they lie and mirrored, by size: how many blocks, wrong, right, surely wrong, surely right (shares)
    double ring[4], ring_n;      // edges of pieces: of the first, second, third and fourth pixel beyond them the share that is another colour
    double soft, soft_of;        // of what has detail the share that is blurred beside the rest; and how much has detail
    double streaks;              // the share whose grain is one pixel wide on pixels as long as that
    double tile[5];              // laid again: how often across, how blotched it is, how far its two pairs of edges are from meeting, how much of it has a grain
    double again, again_px, lone;      // a patch within a piece that comes again: how alike, how far on, and how many times more than moved elsewhere
    double plain;                // the share of it whose faces show one plain colour each, as of a palette
    double lit, lit_no, lit_of, lit_by;      // light painted in: of the places that bend the share brighter towards it, and away from it; how many those are; how many times brighter
} DyedNumbers;

/// `whole`, `numbers`: may be NULL.
void dyed_look(Mem *m, const DyedStuff *a, unsigned threads, DyedWhole *whole, DyedNumbers *numbers, ProbeFinds *out);
/// Of all that only its normal picture: whether it is one, and whether its green points up. And only whether it is all metal because nobody said that it is not.
void dyed_normals(Mem *m, const DyedStuff *a, unsigned threads, ProbeFinds *out);
void dyed_unsaid(Mem *m, const DyedStuff *a, ProbeFinds *out);
/// Light painted into the colour, of all stuffs together. `whole` is empty after it.
void dyed_light(Mem *m, const ProbeForm *s, DyedWhole *whole, DyedNumbers *numbers, ProbeFinds *out);

/// What a stuff is in numbers, by its name or another of its names ("oak", "a gold ring"): a line for each that is named; the names there are where nothing is said; NULL where none of them is meant.
const char *dyed_real(Mem *m, Text said);
bool dyed_all_real(Text said);                                       // whether most of these words, and two or more, are stuffs it knows

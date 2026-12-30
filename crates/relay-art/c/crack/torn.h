// A maker's own wall, slab, pot, board or coat of plaster broken off along a line or through at some places, in the manner of its stuff: what stands, and what
// fell, each as it lay before it did. Not in even teeth: large bites and lumps of all sizes along the line, what hangs on nothing falls too.
//   brick     goes by groups of bricks: some along their joints, some sheared straight through; each course and each skin of the wall ends elsewhere
//   plaster   comes off in patches, no strips or shards left, a little slanted at its edge, a few cracks running on into what holds
//   wood      splits along its grain into long splinters, each to an end of its own, and cracks run on from there into both ends
//   the rest  breaks as crack.h does it, and what lies past the line falls
#pragma once
#include "crack/crack.h"
#include "solid/body.h"

typedef struct {
    CrackStuff of;
    D3s along, at;          // a line over it, past which it is gone; or the middles of holes. Neither: plaster in patches, a board through its middle
    bool keeps; D3 keep;    // a place that stays: which side of the line; untold the larger one
    double bite;            // how large the largest bites are, metres; the radius of a hole
    bool faces; D3 out;     // which way a coat of plaster looks: its edge thins to that side. Untold: straight through
    Tri3s on;               // what a coat of plaster holds on to, if told: where that is gone it goes too
    double much;            // of plaster, how much of it goes all over, 0 to 1
    double band;            // of the outer one of two coats: gone about so much farther than the one under it, by the same seed and much
    D3 brick; double joint; // how long, how deep and how high a brick is with its joint, and the joint
    bool mortar; uint32_t mortar_slot;      // of a wall of single bricks: mortar between those by the break
    uint64_t seed; size_t most_;            // so many fallen pieces at most
    uint32_t slot;          // the material of broken faces
    unsigned threads;
} Torn_;
/// `from`: which of the parts it is of, whole or not; UINT32_MAX: mortar. `lump`: those of one number fell as one.
typedef struct { Mesh mesh; uint32_t from, lump; bool fell; } TornPiece;
LIST(TornPiece, TornPieces);
/// What became of each part: stands as it is, or a hair moved; fell whole, with which lump; or is among the pieces.
typedef enum { TORN_STANDS, TORN_FELL, TORN_CUT } TornIs;
typedef struct { TornIs is; uint32_t lump; D3 by, turn; bool near_; } TornPart;     // by, turn: how far it was knocked, metres and a turn as a vector, about its middle; near_: by the break
LIST(TornPart, TornParts);
/// One closed mesh; or, of brick, many: a wall of single bricks. NULL, or why not.
Why torn_off(Mem *mem, const Mesh *const *parts, size_t many, const Torn_ *how, TornPieces *out, TornParts *became);
Why torn_flakes(Mem *mem, const Mesh *m, const Torn_ *how, TornPieces *out);     // flake.c
Why torn_split(Mem *mem, const Mesh *m, const Torn_ *how, TornPieces *out);      // split.c: wood

// ---- what both go by (torn.c)
/// The flat a thing stands in: u along it, v up in it, w through it.
typedef struct { D3 at, u, v, w; double lu, lv, lw; } TornFlat;
typedef struct { D2 at, way[8]; double far[8]; int n; bool out; } Shard;
LIST(Shard, Shards);
typedef struct { D2s line; double side; Shards bites, holes; double bite; uint64_t seed; bool none; } TornEdge;
TornFlat torn_flat(const Mesh *all, bool level);
TornEdge torn_edge(Mem *m, const TornFlat *f, const Torn_ *how);
double torn_from(const TornEdge *e, double u, double v);     // how far inside what stands a place is, below 0 past the break
double torn_lumps(uint64_t seed, double x, double y, double size);
Why torn_body(Shop *s, Mem *m, const Mesh *of, Body *out);   // its materials kept through what is done to it
Body torn_joined(Shop *s, const Body *of, size_t n);         // two and two: many small ones in one go would each be sewn to all before it
Body torn_whole(Shop *s, Mem *m, Body b, double least_);
/// What of `of` lies in each of many cutters, by themselves on many threads: a piece for each, empty where there is nothing.
void torn_each(Shop *s, Mem *mem, Body of, const Body *in, size_t n, uint32_t slot, unsigned threads, TornPieces *out);
bool torn_mesh(Shop *s, Mem *m, Body b, uint32_t slot, Mesh *out);
/// All past a rough face through `at`, for what lies about there: apart.c
Mesh crack_rough(Mem *m, uint64_t seed, const V3s *about, D3 at, D3 way, double high);
/// All past a face through `at`, `ra` and `rb` to either side of it along `a` and across, as high as `h` says at each of `col` by `row` (-1 to 1 along those).
Mesh crack_past(Mem *m, D3 at, D3 way, D3 a, double ra, double rb, double deep, Reals col, Reals row, Reals h);
/// Broken faces of wood laid on their picture with the grain along u.
void crack_grained(uint32_t slot, D3 grain, Mesh *m, Ids mats);

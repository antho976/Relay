// What is made on the body that wears it, not cut or let fall: shoes and gloves (src/rig/shoe, src/rig/glove.rs) build on this. How one is put
// together of points and triangles that know what they are of, how it becomes a part of a figure, and what holds it together and shuts it.
// src/rig/fitted in C, to the last bit.
//
// A closure of the Rust's is a function and what it knows (`of`, handed back to it as its first word).
#pragma once
#include "dress/dress.h"

#define FITTED_MARK "mark:fitted"                            // the layer that says which point as it was made each is, for its weights
/// What a part of it is of; FIT_HEEL is a high heel, or a wedge.
typedef enum { FIT_UPPER, FIT_TRIM, FIT_LINING, FIT_ELASTIC, FIT_WELT, FIT_SOLE, FIT_HEEL, FIT_THREAD, FIT_LACE, FIT_METAL } FittedOf;
LIST(FittedOf, FittedOfs);
/// A shoe or a glove as it is put together, in axes of its own.
typedef struct {
    V3s at, by;                                              // `by`: the place whose weights each point has
    Floats low;                                              // 1 for what is of the sole, which no leg pulls at
    Tris tris;
    FittedOfs of;                                            // of each triangle, as `inner`: the inner side, seen only from above
    Flags inner;
} FittedBits;
uint32_t fitted_point(Mem *m, FittedBits *o, V3 p, V3 by, float low);
void fitted_tri(Mem *m, FittedBits *o, Tri t, FittedOf of, bool inner);
void fitted_facing(Mem *m, FittedBits *o, Tri t, V3 out, FittedOf of);       // turned to look the way `out` goes
/// Its materials by what they are of; NULL is that of the whole (`own`).
typedef struct { const char *own, *trim, *lining, *sole, *heel, *lace, *metal, *thread; } FittedMats;
typedef struct { void *of; uint32_t (*slot)(void *of, const char *mat); } FittedSlot;
/// A mesh of it with all the layers a part has, its points where `at` says; `flip`: it was turned over on the way.
Mesh fitted_mesh(Mem *m, const FittedBits *o, V3s at, bool flip, const FittedMats *mats, FittedSlot slot);

/// How one lies with what else is worn, places on the body as it was barefoot (the Rust's trait `Over`).
typedef struct {
    const void *of;
    bool (*hides)(const void *of, V3 p);                     // whether nothing is seen of a place on the body in it
    V3 (*pressed)(const void *of, V3 p);                     // where a place on the skin in it goes; NULL: it stays
    bool (*holds)(const void *of, Mem *m, V3 p, Shares *on, float *much);     // what that hangs on and how much it does; false, or NULL: nothing
    V3 (*tucked)(const void *of, V3 p, bool leg);            // where a place on a garment tucked into it goes; leg: of a trouser leg of this side, however far out
    V3 (*cleared)(const void *of, V3 p);                     // where one on a garment that hangs over it goes: clear of it
    bool (*under)(const void *of, V3 p, const Bvh *over);    // whether a garment `over` it covers a place on it
} FittedOver;
/// One of a pair, made.
typedef struct {
    const char *name;
    Mesh mesh;                                               // where it is on the body as it was barefoot
    SharesList hang;                                         // what each of its points hangs on, by FITTED_MARK
    size_t after;                                            // how many parts were worn when it was put on
    bool tucks, hide;                                        // whether those go into it, and whether the skin in it is left out
    FittedOver on;
} Fitted;
LIST(Fitted, Fitteds);

static inline float fitted_ease(float x) { x = withinf(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
/// The smaller of two with the corner between them rounded over `k`.
static inline float fitted_least(float a, float b, float k) { float h = mostf(k - fabsf(a - b), 0.f) / mostf(k, 1e-6f); return leastf(a, b) - h * h * k * 0.25f; }

enum { FITTED_ROUND = 48, FITTED_ROWS = 32 };
/// How far a limb's skin is from a line through it, all round and all along, without corners.
typedef struct { Floats r; float from, to; } FittedLimb;
/// How far the skin is at a place along it and an angle; false: there is none. Called from several threads at once.
typedef struct { const void *of; bool (*far)(const void *of, float z, float a, float *out); } FittedFeel;
FittedLimb fitted_limb(Mem *m, float from, float to, float usual, size_t even, FittedFeel feel, unsigned threads);
float fitted_limb_at(const FittedLimb *l, float z, float a);

/// Which side the piece of a garment lies on that a point is of, below `high`: 1 the left, -1 the right, 0 for what goes round both.
Floats fitted_sides(Mem *m, const Mesh *mesh, Ids part, uint32_t which, float high);
typedef struct { const void *of; V3 (*to)(const void *of, size_t v, V3 p); } FittedMove;
/// Moves the points of a garment `t` thick and turns its normals along. Both its sides go as the middle between them does.
void fitted_moved(Mem *m, Mesh *mesh, Ids part, uint32_t which, float t, FittedMove to);

/// A foot stood up in a high heel (shoe/arch.rs, which is the shoe's): what is asked of one here. `of` is one of Figure's `arches`.
typedef struct {
    bool (*own)(const struct Arch *of, V3 p);
    float (*near)(const struct Arch *of, V3 p);
    V3 (*along)(const struct Arch *of, V3 p, V3 line, float much);
    V3 (*turned)(const struct Arch *of, V3 p, V3 normal, float much);
    V3 (*moves)(const struct Arch *of, V3 p, float much);
} FittedArch;

// ---- trim.c: stitches, laces in their eyelets, straps with buckles, tongues, tabs and cuffs
typedef struct { V3 at, out; } FittedSpot;                   // a place, and the way out there
typedef struct { V3 at, out, by; } FittedLeaf;               // and the place whose weights it has
LIST(FittedSpot, FittedSpots);
/// A way walked at even steps.
typedef struct { FittedSpots at; Floats far; } FittedWay;
FittedWay fitted_way(Mem *m, FittedSpots at);
float fitted_way_long(const FittedWay *w);
FittedSpot fitted_way_at(const FittedWay *w, float s);
void fitted_stitches(Mem *m, FittedBits *o, FittedSpots way, float length, float gap, float r, float low);
void fitted_bank(Mem *m, FittedBits *o, const V3 hi[4], const V3 lo[4], FittedOf of, V3 by);     // a block between two faces, open above
void fitted_cord(Mem *m, FittedBits *o, V3s at, float r, size_t sides, FittedOf of, const V3 *hung);      // hung: the place whose weights it has; NULL: each its own
void fitted_eyelet(Mem *m, FittedBits *o, V3 at, V3 n, float r);
/// A surface a strap lies on, by how far along the strap a place is, 0 to 1, and how far to the side of its middle, metres.
typedef struct { const void *of; FittedSpot (*at)(const void *of, float u, float x); } FittedOn;
typedef struct { const void *of; float (*at)(const void *of, float u); } FittedWide;
/// A strap or a band, let into what is under it, and shut if it is a `ring`; `high`: how high its outer side stands over the surface.
typedef struct { FittedOn on; FittedWide wide; float high, thick; size_t many; bool ring; } FittedBand;
void fitted_band(Mem *m, FittedBits *o, float k, const FittedBand *b, FittedOf of, bool stitch);
void fitted_buckle(Mem *m, FittedBits *o, V3 at, V3 along, V3 out, float wide, float length, float r);
typedef struct { const void *of; FittedLeaf (*at)(const void *of, float u, float v); } FittedLeafOn;      // u across, v up
void fitted_leaf(Mem *m, FittedBits *o, FittedLeafOn at, size_t across, size_t up, float thick, FittedOf of);
typedef struct { FittedOn on; float length; bool ring; float shut; } FittedTrack;     // shut: where along it its buckle is
void fitted_strap(Mem *m, FittedBits *o, float k, const FittedTrack *t, float wide, float high, bool buckled, bool stitch);
float fitted_turn(V2s e, float u);                           // the angle a share of the way along a ring is, by how far along it each angle is

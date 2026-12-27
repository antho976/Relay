// Smoke, fire and what drifts: the C of src/fluid. A small box of moving air (`Flow`) carries a million points from what burns
// (`Plume`), and how thick they lie is a `Cloud`, which the render draws in a picture and the effects on a sheet of frames for a
// game; a fire's torn film is a `Burn`. The same bytes on any number of threads.
//
// Handed in: what of a plume was made before, in memory and on the disk (`PlumeKeep`): the Rust's cache.rs, shelf.rs and blake3.
#pragma once
#include "fluid/four.h"
#include "star/star.h"
#include "mesh/bvh.h"
#include "mesh/winding.h"

// ---- cloud.c: how thick something hangs in the air, in a box of even places, and how hot it is
typedef struct {
    size_t n[3];
    /// Where its box begins and how wide one place is, in heights of the whole plume: its source is at the origin, its top at about 1.
    V3 lo;
    float step;
    Floats thick;            // 1 is about as thick as it gets where it is thick
    Floats heat;             // 0 to 1, for what burns; none for what does not
    Floats blocks;           // the most in each CLOUD_BLOCK places a side, with those next to it: air that is empty is passed over
    size_t wide[3];          // and how many of those there are
    bool lost;               // it started within something, so nothing stood in its way
} Cloud;
enum { CLOUD_BLOCK = 8 };
void cloud_blocked(Mem *mem, Cloud *c);                                 // works out what is empty; after any change to `thick`
Cloud cloud_copy(Mem *mem, const Cloud *c);
/// Thinned out toward the sides of its box, and coming in over the first `comes` of its height; false when it stays as it is.
bool cloud_softened(Mem *mem, const Cloud *c, float comes, Cloud *out);
V3 cloud_hi(const Cloud *c);
size_t cloud_bytes(const Cloud *c);
float cloud_at(const Cloud *c, V3 p);                                   // between the eight places round `p`; nothing outside
float cloud_hot(const Cloud *c, V3 p);

// ---- walls.c: what stands in the way
/// How open the sides of each cell are: down and up along X, along Y and along Z.
typedef struct {
    size_t n[3];
    Floats side[6];
    Floats over;             // one over how much is open in all; 0 for a cell that is shut in, or in a solid
    Flags air, plain;        // of each row along X, whether all of it is as if nothing stood anywhere
} Gate;
enum { FLOW_WIDE = 512, FLOW_GRIDS = 9 };        // cells a side, at most, and so many grids of halving size
typedef struct {
    size_t n[3], gates;
    Gate gate[FLOW_GRIDS];   // by the air's own cells, and by those of each coarser grid its pressure is found on
    Flags near;              // how many cells off the nearest is that a surface goes through: 5 at most; 255 within a solid
    Floats free;             // how far no surface is from its middle, in cells
    Flags clear;             // of the eight cells up from each, whether air goes freely between them all
    Wide wide;
    Bvh tree;
    Winding inside;
} Walls;
typedef struct { uint32_t cell; V3 by; float much; } FlowDrag;          // against something that goes so fast, and takes so much of it on
LIST(FlowDrag, FlowDrags);
bool walls_any(const size_t n[3], Tri3s tris);                          // whether any of them is in the box
/// `tris`: in cells, whole things; null when none of them is in the box. `open`: air goes through its floor.
const Walls *walls_new(Mem *mem, const size_t n[3], bool open, Tri3s tris, unsigned threads);
size_t walls_bytes(const Walls *w);
Cell4 walls_look(const Walls *w, const AirLook *l, V3 p);
V3 walls_until(const Walls *w, V3 a, V3 b);                             // as far from `a` to `b` as nothing stands in the way
V3 walls_along(const Walls *w, V3 a, V3 b);                             // and along what it meets
V3 walls_out(const Walls *w, V3 p);                                     // out of what has come to be where a point is
bool walls_free(const Walls *w, V3 p, float least, V3 *out);            // where air is above a place, a little off everything
/// `was` and `now`: the same triangles, so many steps apart.
FlowDrags walls_dragged(Mem *mem, const Walls *w, Tri3s was, Tri3s now, float steps);

// ---- flow.c, parted.c: air that moves
typedef struct { size_t n[3]; Floats p, b, t; } FlowLevel;              // what is pushed together there, and the pressure that parts it
typedef struct { V3 at; float wide, much; } FlowSwell;
LIST(FlowSwell, FlowSwells);
typedef struct {
    Mem *mem;
    unsigned threads;
    size_t n[3];
    Cell4s v, other, third, from;        // speed in cells a step, and heat
    bool open;                           // air goes in and out at the floor too; closed, it goes along it
    size_t levels;
    FlowLevel level[FLOW_GRIDS];
    FlowSwells swells;                   // where air swells: round places, how wide each is, and how much in a step
    const Walls *walls;                  // what stands in its way; none when null
    FlowDrags dragged;
    V3 drift;                            // how far the box itself goes in a step: the air in it stays behind
} Flow;
/// What moves the air in one step.
typedef struct { float rise, curl, cool, drag; V3 wind; } FlowPush;
Flow *flow_new(Mem *mem, const size_t n[3], bool open, unsigned threads);
void flow_step(Flow *f, const FlowPush *push);
void flow_parted(Flow *f, size_t rounds);
void flow_parted_by(Flow *f, const Walls *w);

// ---- plume.c, laid.c: what rises from a place
/// How a kind of smoke is made. Lengths are cells of the air's box, times its steps.
typedef struct {
    size_t n[3], brief;                  // cells its box is short of at the top: what is above a ceiling is no use to it
    size_t fine;                         // places of the picture's grid in a cell
    float from, tall, rim;               // how wide what it comes from is, how flat, and how much of it comes from the rim
    float heat, rise, curl, cool, drag;
    float gust, gusts;                   // air of the room moving: how fast, and how wide its whirls are
    float stir, stirs, calm;             // whirls finer than the cells, on the points alone: how fast, how wide, from how high up
    float stray, thins[2];               // how far a point strays in a step; thin after how many steps, by half in how many
    size_t points, burst;                // how long it is let go; without end when 0
    float blast, swells;
    uint32_t bursts;                     // in so many bursts, thrown out this fast; one ball when 0
    float throws, ground;                // how many cells over a floor it goes off; in the air when 0
    float lean, clumps[2], frays, swirl;
    uint32_t arms;                       // let go in so many threads round the rim, which turn
    float tongues;
    V3 wind;
    size_t full;                         // steps until it stands as it will
    bool burns;
    float cools;
    bool open;
    uint32_t seed;
    float shutter;                       // how many steps a picture of it takes
} Plume;
extern const char *const plume_kinds[];
enum { PLUME_KINDS = 9, PLUME_WIDTHS = 7 };
bool plume_named(Text kind, Plume *out);
Plume plume_wider(const Plume *p, size_t steps);
void plume_room(const Plume *p, V3 out[2]);                             // from its lowest to its highest corner, as a cloud has it
/// How high above its source, in cells, all of what goes up has met something, in its own box and in each wider one.
void plume_roofs(const Plume *p, Tri3s tris, unsigned threads, float out[PLUME_WIDTHS]);
Plume plume_under(const Plume *p, const float roofs[PLUME_WIDTHS]);
V3 plume_source(const Plume *p);
float plume_high(const Plume *p);                                       // how many cells 1 is to a cloud
Text plume_told(Mem *mem, const Plume *p);                              // as the Rust's serde_json writes it

/// What stands in the smoke's way from one of its steps on, until the next that is said. `tris` is asked only when the smoke has
/// come so far: whole things, by where a cloud has them. `was`: the same so many steps before, when they go about.
typedef Tri3s (*PlumeTris)(void *of, Mem *mem);
typedef struct { size_t from; uint8_t key[32]; void *of; PlumeTris tris, was; float steps; V3 drift; } PlumeStand;
LIST(PlumeStand, PlumeStands);
LIST(size_t, PlumeSteps);

/// A point of smoke: where it is, when it was let go, how it last went, which way it strays, and how long it lasts, over the usual.
typedef struct { V3 at; float born; V3 went, off; float lasts, lives; } PlumePoint;
LIST(PlumePoint, PlumePoints);
/// The points at one step, for what wants to know how they move.
typedef struct { const Plume *of; PlumePoints points; size_t step; unsigned threads; } PlumeMoved;
/// The cloud is there only as long as this is not done: `cloud_copy` keeps it.
typedef void (*PlumeEach)(void *of, size_t i, const Cloud *cloud, const PlumeMoved *moved);
/// Lets it rise, and hands over the smoke at each of `steps` (rising numbers).
void plume_blow(const Plume *p, PlumeSteps steps, PlumeStands stands, unsigned threads, PlumeEach each, void *of);
/// Sums over all points there still are: `to` is told where one is and how fast it goes in a step, by the cloud's own measure, and
/// how much of it is left, and says which of `n` sums it adds to; false for none. Asked from many threads.
typedef bool (*PlumeTo)(void *of, V3 at, V3 went, float much, size_t *i, int64_t v[3]);
typedef struct { int64_t c[3]; } Sum3;
LIST(Sum3, Sum3s);
Sum3s plume_sums(Mem *mem, const PlumeMoved *m, size_t n, PlumeTo to, void *of);
float plume_balls(V3 p, uint32_t seed);                                 // how far the nearest of points strewn about is

typedef struct {
    void *of;
    void (*sign)(void *of, const void *bytes, size_t n, uint8_t key[32]);
    bool (*had)(void *of, const uint8_t key[32], Mem *mem, Cloud *out);
    void (*put)(void *of, const uint8_t key[32], const Cloud *c);          // a copy: this one goes
    /// The disk's, for a picture's one moment; null for none. `put_disk` is told how long it took.
    bool (*had_disk)(void *of, const uint8_t key[32], Mem *mem, Cloud *out);
    void (*put_disk)(void *of, const uint8_t key[32], const Cloud *c, double seconds);
} PlumeKeep;
LIST(Cloud, Clouds);
/// The smoke at each of these steps, made once and kept.
Clouds plume_at(Mem *mem, const Plume *p, PlumeSteps steps, PlumeStands stands, unsigned threads, const PlumeKeep *keep);

// inside plume.c and laid.c
float plume_tall_in(const Plume *p);
void plume_left(const Plume *p, const PlumePoint *q, size_t step, float out[2]);
Cloud plume_laid(Mem *mem, const Plume *p, PlumePoints points, size_t step, const Walls *walls, unsigned threads);

// ---- burn.c: fire that burns
/// A fire, in its own height.
typedef struct {
    float base, slim;                    // how far round its fuel lies, and how thick a tongue of it is
    float side, high, low;               // half as wide, and how high over its foot and how far under it, the room it has
    float churn, cells, burns;           // how much the air tears it; cells to its height; in how many steps it is burnt up
    uint32_t seed;
} Burn;
#define BURN_CLIMB 26.f                  // steps in which what leaves the fuel has gone up the fire's whole height
/// What is seen of it straight from one side: how much of its core's colour, its main one and its edge's, how much it hides; and how
/// far what is seen goes in a step, in its height, to the right and up.
typedef struct { float c[4], way[2]; } BurnSeen;
LIST(BurnSeen, BurnSeens);
typedef void (*BurnEach)(void *of, size_t i, BurnSeens seen);           // there only as long as this is not done
void burn_looks(const Burn *b, PlumeSteps steps, const float lo[2], const float wide[2], const size_t size[2], unsigned threads, BurnEach each, void *of);

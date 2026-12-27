// Things with weight: bodies that fall, lie on each other, hang, break and are knocked about. src/physics in C, to the last bit of each step.
//
// A `World` is stepped: each step finds what meets once, then solves it in several small ones, so stacks stand and heavy hangs from light.
// Its lists are its own and grow in its `mem`; the pieces bodies are made of are shared and never changed. The same world gives the same
// bytes on one thread and on many: only what meets is looked for by several.
//
//   World w = world_new(&mem, 1);
//   PhThing *t = thing_of(&mem, &asset, &made, 1);
//   size_t i = world_add(&w, thing_body(&mem, t, "crate", (DPose){DUP(2.), DQ_STILL}));
//   world_settle(&w, 6.);                                  // w.bodies.p[i].at is where it came to rest
#pragma once
#include "physics/shape.h"
#include "rig/rig.h"

// ---- stuff.c: what things are made of, told by the words in a material's name
typedef struct { const char *name; double density, friction, bounce, roll, thick; } PhStuff;   // roll: a share of a round thing's own radius; thick: of an open sheet
enum { PHYS_STUFFS = 35 };
extern const PhStuff phys_STUFFS[PHYS_STUFFS], phys_UNKNOWN;
const PhStuff *phys_stuff_named(const char *name);          // NULL for none
const PhStuff *phys_stuff_of(Mem *m, const char *name);     // the stuff a material's name speaks of; NULL for none

// ---- world.c
#define PH_SKIN 0.0006                                      // how far apart two surfaces at rest are held
/// A weight, its middle, and how hard it is to turn about that.
typedef struct { double mass; D3 at; D33 inertia; } Heft;
LIST(Heft, Hefts);
Heft heft_with(const Heft *a, const Heft *b);               // both as one
/// The pieces of something that breaks, held to each other until a hit is too much.
typedef struct { uint32_t a, b; double area; D3 at; } PhBond;
LIST(PhBond, PhBonds);
typedef struct {
    Ids piece;                      // which piece each shape is
    Hefts own;                      // each piece's own, in the body's space
    PhBonds held;
    double breaks;                  // a fall at this speed breaks every bond
} Bonds;
typedef struct {
    const char *name;
    const Convexes *shapes;         // about its own middle of weight
    DPose at; D3 v, w;
    double mass; D33 inertia;       // no mass for what never moves, or is moved
    double friction, bounce;
    double roll;                    // how far ahead of its middle a rolling thing is held, metres
    double wide;                    // how wide it is to the wind, square metres
    double damp;                    // how much of its speed goes in a second whatever it touches
    uint32_t group;                 // bodies of one group, when it is not 0, pass through each other
    const Bonds *bonds;
    bool asleep, gone;              // gone: broken into others
    double still;
    uint32_t tag;                   // whose it is, for the caller; its fragments have it too
    D3 lo, hi;
} PhBody;
LIST(PhBody, PhBodies);
PhBody body_new(Mem *m, const char *name, const Convexes *shapes, const Heft *heft, DPose at);
PhBody body_fixed(Mem *m, const char *name, const Convexes *shapes, DPose at);
static inline bool body_moves(const PhBody *b) { return b->mass > 0. && !b->gone; }
double body_far(const PhBody *b);                           // how far it reaches from its middle
double body_high(const PhBody *b);
double body_low(const PhBody *b);

#define PH_FREE ((D2){{-1e9, 1e9}})
#define PH_LOCK ((D2){{0., 0.}})
typedef struct { bool is; Dq to; double hertz, damp, most; } PhDrive;    // a muscle: turned towards `to`
typedef struct { bool is; size_t axis; double speed, most; } PhMotor;
/// Two bodies held to each other. `lin` and `ang` say how far the second may go and turn from the first along and about each axis of the joint.
typedef struct {
    const char *name;
    size_t a, b;
    DPose fa, fb;                   // where it is and how it is turned in each body's own space
    D2 lin[3], ang[3];
    bool is_rope; D2 rope;          // instead of `lin`: how near and how far the two places may be
    PhDrive drive; PhMotor motor;
    double snaps;                   // newtons that break it
    bool on;
    double pull;                    // the most it was pulled with in the last step, newtons
    D3 jl, ja; D33 ways; D3 jd; double jm; D3 between;       // how hard each was held; the world's own
} PhJoint;
LIST(PhJoint, PhJoints);

/// Something struck something: how fast they met, how hard (newton seconds), which bodies and which shape of each.
typedef struct { double t; D3 at; double speed, push; size_t a, b, sa, sb; } PhHit;
LIST(PhHit, PhHits);
#define PH_FLOOR ((size_t)1 << 30)                          // where a hit's other side is no body: the floor, then each ground

typedef struct { D3 ra, rb, lb; double s0, jn, jt[2], mn, mt[2], v0, top, sum; } PhHeld;
typedef struct {
    uint32_t key[4];                // a, its shape, b, its shape; `a` may be no body
    D3 n, t[2];
    PhHeld p[4]; size_t count;
    double friction, bounce, roll; D3 jr; double mr;
    PhHint hint;
    double old;                     // how long they have touched
} PhTouch;
LIST(PhTouch, PhTouches);
typedef struct { D3 v, w, dx; D33 dr; double im; D33 ii; Dq q; D3 fv, fw; double thin; } PhNow;
LIST(PhNow, PhNows);
typedef struct { const PhGround *g; double friction, bounce; } PhLand;
LIST(PhLand, PhLands);
typedef struct { size_t body; double t; Ids made; } PhBroke;
LIST(PhBroke, PhBrokes);
typedef struct { size_t joint; double t; } PhSnapped;
LIST(PhSnapped, PhSnappeds);
typedef struct { size_t body; D3 pull, turn; } PhForce;     // newtons and newton metres
LIST(PhForce, PhForces);
typedef struct { uint64_t pair; double t; } PhHeard;
LIST(PhHeard, PhHeards);
struct WorldRoom;
typedef struct {
    Mem *mem; unsigned threads;
    PhBodies bodies; PhJoints joints;
    D3 gravity, wind;
    bool has_floor, has_water; double floor, water;
    double floor_friction, floor_bounce;
    PhLands ground;                 // models that never move, as their own triangles
    double time, dt; size_t steps;
    PhHits hits; PhBrokes broke; PhSnappeds snapped;
    PhLongs apart;                  // pairs that pass through each other, in order
    PhForces force;                 // more pull on some bodies in this step only
    bool sleeps;
    double loud;                    // sounds only from meetings at least this fast
    PhTouches touches;
    PhHeards heard;
    struct WorldRoom *room;         // lists used again from step to step
} World;
World world_new(Mem *m, unsigned threads);
World world_copy(Mem *m, const World *w);                   // to go on by itself, in memory of its own
size_t world_add(World *w, PhBody b);
void world_pass(World *w, size_t a, size_t b);              // two that never meet
void world_wake(World *w, size_t i);
bool world_rests(const World *w);
void world_kick(World *w, size_t i, D3 push, D3 at);        // newton seconds, at a place
void world_blast(World *w, D3 at, double speed, double reach);
void world_step(World *w);
Ids world_split(World *w, size_t i, Flags cut);             // a body whose cut bonds leave it in more than one lot becomes that many
bool world_settle(World *w, double most);                   // until everything rests, or for `most` seconds: false
double world_deepest(const World *w);
typedef struct { size_t a, b; D3 at; } PhLean;
LIST(PhLean, PhLeans);
PhLeans world_leaning(Mem *m, const World *w);              // the bodies that touch, PH_FLOOR and up for what is none
PhJoint world_joint(const World *w, size_t a, size_t b, DPose frame);     // at a place and turn in the world, as the bodies now stand

// ---- thing.c: a built asset as a body
/// An asset as built: `pieces` are what shatter() made of it, each a mesh about its own middle.
typedef struct { const Mesh *mesh; Words mats; V3 at; } PhPiece;
LIST(PhPiece, PhPieceList);
typedef struct { const char *name; const Mesh *mesh; Words mats; PhPieceList pieces; const void *of; } PhAsset;    // of: the caller's own
/// How a caller changes what a thing is taken to be: kilograms, whatever it is made of; the stuff of all of it (NULL: by its materials).
typedef struct { bool has_mass; double mass; const char *of; } PhMade;
typedef struct { Mesh mesh; Words mats; D3 at; } PhLook;
LIST(PhLook, PhLooks);
typedef struct {
    const char *name;
    Convexes shapes;
    Ids piece;                      // which broken piece each shape is of; empty for what does not break
    Hefts own;
    PhLooks looks;                  // the pieces themselves, and where each has its middle
    Heft heft;
    double volume;
    PhStuff stuff;                  // that most of its weight is of
    Words unknown;                  // materials whose name says no stuff
    D3 lo, hi;
} PhThing;
typedef struct { const char *name; double mass; } PhPart;
LIST(PhPart, PhParts);
/// What a mesh weighs by its own triangles: closed lumps by what they hold, open ones as sheets. `all`, `or`: may be NULL.
Heft thing_weigh(Mem *m, const Mesh *mesh, Words mats, const PhStuff *all, const PhStuff *or, double *volume, PhParts *by);
PhThing *thing_new(Mem *m, const char *name, const Mesh *mesh, Words mats, const PhMade *made, size_t most, unsigned threads);
PhThing *thing_of(Mem *m, const PhAsset *a, const PhMade *made, unsigned threads);
PhThing *thing_broken(Mem *m, const PhAsset *a, const PhMade *made, unsigned threads);       // as its pieces, still together
PhBody thing_body(Mem *m, const PhThing *t, const char *name, DPose at);
PhBody thing_breakable(Mem *m, const PhThing *t, const char *name, DPose at, double breaks); // held together until a fall at so many m/s
Tris thing_tris(Mem *m, const Mesh *mesh);                  // a mesh's triangles, faces of more corners as fans
/// Those made before in one job, by the asset's own place in memory and how it was asked for.
typedef struct { const PhAsset *a; PhMade made; bool broken; const PhThing *t; } PhKept;
LIST(PhKept, PhThings);
const PhThing *thing_kept(Mem *m, PhThings *kept, const PhAsset *a, const PhMade *made, bool broken, unsigned threads);

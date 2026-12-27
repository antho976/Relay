// Things with weight: bodies that fall, lie on each other, hang, break and are knocked about. src/physics in C, to the last bit of each step.
//
// A `World` is stepped: each step finds what meets once, then solves it in several small ones, so stacks stand and heavy hangs from light.
// Its lists are its own and grow in its `mem`; the pieces bodies are made of are shared and never changed. The same world gives the same
// bytes on one thread and on many: only what meets is looked for by several.
//
//   World w = phworld_new(&mem, 1);
//   PhThing *t = thing_of(&mem, &asset, &made, 1);
//   size_t i = phworld_add(&w, thing_body(&mem, t, "crate", (DPose){DUP(2.), DQ_STILL}));
//   phworld_settle(&w, 6.);                                  // w.bodies.p[i].at is where it came to rest
#pragma once
#include "physics/shape.h"
#include "physics/stuff.h"
#include "recipe/recipe.h"
#include "motion/move.h"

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
PhBody phbody_new(Mem *m, const char *name, const Convexes *shapes, const Heft *heft, DPose at);
PhBody phbody_fixed(Mem *m, const char *name, const Convexes *shapes, DPose at);
static inline bool phbody_moves(const PhBody *b) { return b->mass > 0. && !b->gone; }
double phbody_far(const PhBody *b);                           // how far it reaches from its middle
double phbody_high(const PhBody *b);
double phbody_low(const PhBody *b);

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
World phworld_new(Mem *m, unsigned threads);
World phworld_copy(Mem *m, const World *w);                   // to go on by itself, in memory of its own
size_t phworld_add(World *w, PhBody b);
void phworld_pass(World *w, size_t a, size_t b);              // two that never meet
void phworld_wake(World *w, size_t i);
bool phworld_rests(const World *w);
void phworld_kick(World *w, size_t i, D3 push, D3 at);        // newton seconds, at a place
void phworld_blast(World *w, D3 at, double speed, double reach);
void phworld_step(World *w);
Ids phworld_split(World *w, size_t i, Flags cut);             // a body whose cut bonds leave it in more than one lot becomes that many
bool phworld_settle(World *w, double most);                   // until everything rests, or for `most` seconds: false
double phworld_deepest(const World *w);
typedef struct { size_t a, b; D3 at; } PhLean;
LIST(PhLean, PhLeans);
PhLeans phworld_leaning(Mem *m, const World *w);              // the bodies that touch, PH_FLOOR and up for what is none
double phworld_sunk(World *w, size_t i, const Ats *others);    // how far a body is in the floor, the ground or some others, at worst
PhJoint phworld_joint(const World *w, size_t a, size_t b, DPose frame);     // at a place and turn in the world, as the bodies now stand

// ---- thing.c: a built asset as a body
/// An asset as built: `pieces` are what shatter() made of it, each a mesh about its own middle.
typedef struct { const Mesh *mesh; Words mats; V3 at; } PhPiece;
LIST(PhPiece, PhPieceList);
typedef struct {
    const char *name; const Mesh *mesh; Words mats; PhPieceList pieces;
    V3 lo, hi;                      // its box, as its report has it
    bool level;                     // done(collide="mesh") or "no": what is entered or walked on, and never falls
    const void *of;                 // the caller's own
} PhAsset;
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

// ---- flesh.c: a figure's body as bodies. Its own chains hang against these, and a ragdoll is made of them.
/// One body of a figure, in its bone's own space.
typedef struct {
    size_t bone; const char *plain;         // its bone's name in Unreal's words
    size_t parent;                          // the limb it hangs on, before it in the list; NO_BONE for none
    Convex shape; Heft heft;
    Ats bones;                              // all the bones that go with it, its own first
    /// Where it hangs in the limb above: the joint's own axes in its bone's space, its first the one it bends about, its third along it.
    /// And how far it goes about each, in radians.
    Dq frame; D2 ang[3];
} Limb;
LIST(Limb, Limbs);
/// The bodies of a figure, the ones that others hang on first. `f` is the figure without its hair (Figure::unhaired).
Limbs flop_limbs(Mem *m, const Figure *f);
DPoses flop_poses(Mem *m, const Joints *j, Pose p);                     // where a pose has every joint, in the figure's space
static inline DPose flop_pose(const Trs *t) { return (DPose){wide(t->t), dq_norm((Dq){{t->r.c[0], t->r.c[1], t->r.c[2], t->r.c[3]}})}; }
static inline Trs flop_trs(D3 x, Dq q) { return (Trs){thin(x), {{(float)q.c[0], (float)q.c[1], (float)q.c[2], (float)q.c[3]}}, {{1.f, 1.f, 1.f}}}; }
/// Whether two bodies that no joint is between pass through each other: they lie `deep` in each other as the body stands, or hang on one piece of the back.
bool flop_pass(const Limbs *all, size_t a, size_t b, double deep);
/// The same for an engine's own ragdoll, rounded as a file has it. A capsule: from, to, radius; a box: its middle and half sizes.
typedef struct { const char *bone; bool capsule; D3 a, b; double radius, mass_kg; } FleshBody;
LIST(FleshBody, FleshBodies);
typedef struct { const char *bone, *on; Dq frame; D2 bend, side, twist; } FleshJoint;       // degrees
LIST(FleshJoint, FleshJoints);
typedef struct { FleshBodies bodies; FleshJoints joints; Pair2s pass; } FleshSaid;
bool flop_said(Mem *m, const Figure *f, FleshSaid *out);                // false: it has no two bodies
double phys_round(double x, double by);                                  // to so many parts of one, and no -0

// ---- what a clip has of all this: what lies behind `struct Baked`'s `more`, where there is any.
/// What struck what, for a sound, a spark, a puff of dust: metres a second as they met, and newton seconds.
typedef struct { double t; D3 at; const char *bone, *on, *stuff[2]; double speed, push; } Struck;
LIST(Struck, Strucks);
typedef struct { const char *name; double t; size_t into; } BrokeUp;
LIST(BrokeUp, BrokeUps);
typedef struct {
    Strucks hits; BrokeUps broke;
    Words notes;                        // what came out otherwise than one would want it
} PhSaid;
static inline PhSaid phys_said(const Clip *c) { return c->physics && c->physics->more ? *(const PhSaid *)c->physics->more : (PhSaid){0}; }
/// What one would hear of all the blows: of those at one time and between the same two the strongest, of a landslide not each pebble.
Strucks phys_loudest(Mem *m, Strucks all);

// ---- ragdoll.c
/// A clip handed over to weight (`c.ragdoll()`): from a moment on the body goes as it was going, struck or not, its muscles giving out,
/// until it lies; or is staggered and comes back into the clip. `flesh` is the figure without its hair. False: `why`, and the clip as it was.
bool phys_ragdoll(Mem *m, const Figure *f, const Figure *flesh, Clip *c, const RRagdoll *want, NearAsk near, const LevelAsk *level, unsigned threads, const char **why);

// ---- hang.c: chains, ropes and what hangs on them
/// Why something of a recipe cannot be: where it says so, what is wrong, and what mends it (NULL: nothing to say).
typedef struct { RSpan at; const char *why, *fix; } PhWrong;
/// A link of a chain, or a rope laid straight down: a tube of this radius through these points, `seg` round, its ends capped unless it is
/// closed. An asset of one part of it, of the material `h->mat`, collide hull, ao 0, sharp 50 (Hung::own); its name is `h->name` and "_link".
typedef struct { D3s pts; double r; uint32_t seg; bool closed; } LinkTube;
bool phys_link(Mem *m, const RLinks *of, double long_, LinkTube *out);   // false: it is of an asset
/// What the engine has and does, handed in; asked from one thread only. What is NULL is not asked for.
typedef struct {
    void *of;
    const PhAsset *(*built)(void *of, const char *name);                 // an asset of the recipe; NULL when it builds none of that name
    const PhAsset *(*link)(void *of, const RHung *h, const LinkTube *t, PhWrong *w);     // built, or NULL and why not
    /// Whether the pictures a figure has for the material `name` are those the asset has for its `mat`; none and none are the same.
    bool (*same)(void *of, const Figure *f, const char *name, const PhAsset *a, const char *mat);
    /// The asset's pictures for `mat` put with the figure's own (`f->maps`), for the material `name`; nothing when it has none.
    void (*joined)(void *of, Mem *m, Figure *f, const char *name, const PhAsset *a, const char *mat);
    /// Whether the asset has a stuff of its own for `mat` (glass on a lamp), and, unless `to` is NULL, that put on a material.
    bool (*onto)(void *of, Mem *m, const PhAsset *a, const char *mat, Json *to);
    NearAsk near;                                                        // starlib::nearest
} PhShop;
/// Bones in a row, for an engine's own spring bones: of what they are, the bone they hang on, and how thick what hangs on them is.
struct Chain { const char *of, *parent; float radius; };
/// What came of something that swings (rig/swing.rs Said). `line`: how long it is, and how far it swings in each clip.
struct Swung { const char *of; size_t bones; float off_mm[2]; bool limbs; float on_limbs_mm[2]; float swings_mm, loop_mm; bool lined; float line; Floats in_clips; float ms; };
/// Faces to be put on a figure, the asset they are of, and the bones they hang on by their place among the new ones.
typedef struct { Mesh mesh; Hangs hangs; const PhAsset *built; } PhDress;
LIST(PhDress, PhDresses);
LIST(Poses, PhPosesList);
LIST(Words, PhWordsList);
/// What hangs on a figure, for it and for its sparser versions.
typedef struct { Joints joints; PhPosesList clips; PhWordsList notes; PhDresses looks; ChainOfs chains; Swungs said; } PhHanged;
/// All that hangs on a figure, through every clip it has. `flesh`: the figure without its hair. `ms` of what is said is left 0.
bool phys_hanged(Mem *m, const Figure *f, const Figure *flesh, RHungs hung, const PhShop *shop, unsigned threads, PhHanged *out, PhWrong *w);
void phys_onto(Mem *m, const PhHanged *h, Figure *f, const PhShop *shop);

// ---- bake.c: things that move, made a clip
/// `physics.sim()`: a figure with a bone for each thing, or for each piece of what breaks, and its one clip.
bool phys_figure(Mem *m, Text name, RSpan at, const RSim *s, const PhShop *shop, unsigned threads, Figure *out, PhWrong *w);

// ---- place.c: placing by letting go
typedef struct { RPlaceds placed; Jsons said; } PhLevel;                 // with everything at rest, and what each fall came to
/// Every fall of a recipe, one after another, on what is there by then.
bool phys_level(Mem *m, RPlaceds placed, RFalls falls, const PhShop *shop, unsigned threads, PhLevel *out, PhWrong *w);
Json phys_holds(Mem *m, RPlaceds placed, const PhShop *shop, double seconds, unsigned threads);     // whether it holds as it stands, and what does not
const char *phys_name_of(const World *w, size_t i, Words ground);        // what a hit was on: the floor, or a name

// ---- ask.c
D2s phys_round_floor(Mem *m, D2s p);                                      // round some points on the floor, corner by corner to the left
Json phys_thing(Mem *m, const PhAsset *a, const PhMade *made, unsigned threads);     // what it weighs and whether it stands
extern const char phys_SPEC[];                                           // art_spec("physics")

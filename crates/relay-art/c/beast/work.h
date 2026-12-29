// What the files of c/beast say to each other.
#pragma once
#include "beast/beast.h"
#include "human/make.h"
#include "human/head.h"
#include "hide/in.h"

/// A place in the side view: how far ahead, how high, how far out, in heights at the withers (build::place).
static inline V3 aside(float f, float z, float x) { return v3(x, -f, z); }
static inline V3 joint(V3 j) { return aside(j.c[0], j.c[1], j.c[2]); }
static inline float cbrt3(float a, float b) { return cbrtf(cube(a) + cube(b)); }
/// A place along a leg: 0 at its first joint, 1 at the next, and so on.
V3 plan_along(const V3 *joints, size_t n, float t);
static inline V3 mirrored(V3 p) { return v3(-p.c[0], p.c[1], p.c[2]); }
static inline V3 left_of(V3 p) { return v3(fabsf(p.c[0]), p.c[1], p.c[2]); }
/// A chance of its own for a thing `i`, thrown for the `k`th time (tufts::die), and those of strewn.rs and nap.rs.
static inline uint32_t stirred(uint32_t h) {
    h = (h ^ h >> 16) * 0x7feb352du;
    h = (h ^ h >> 15) * 0x846ca68bu;
    return h ^ h >> 16;
}
static inline float thrown(uint32_t a, uint32_t b, uint32_t seed) { return (float)(stirred(stirred(a * 0x9e3779b9u ^ seed) + b * 0x85ebca6bu) >> 8) / 16777216.f; }
static inline size_t bucket_of(BoxAt c, size_t many) { return (size_t)stirred(stirred(stirred((uint32_t)c.c[0]) + (uint32_t)c.c[1]) + (uint32_t)c.c[2]) & (many - 1); }
/// `usize::next_power_of_two`.
static inline size_t power_over(size_t n) { size_t p = 1; while (p < n) p *= 2; return p; }

// ---- head.c
void head_skull(const BeastHead *h, BodyMake *b);
void head_pieces(const BeastHead *h, TableHorn horns, float much, BodyMake *b);

// ---- trunk.c: src/rig/beast/body.rs
/// Where a claw starts and which way it goes; how long and thick it is beside its kind's; whether it is before.
typedef struct { V3 at, way; float long_, thick; bool fore; } Claw;
LIST(Claw, Claws);
V3s trunk_neck(Mem *m, const BeastPlan *p);
float trunk_apart(float on, bool furred);
Claws trunk_pieces(const BeastPlan *p, const BeastHead *h, BodyMake *b);
OverLines trunk_top(Mem *m, const BeastPlan *p);                    // the middle line from the back of the head to the tail's end, and which way is over it
void trunk_coat(const BeastPlan *p, const BeastHead *h, BodyMake *b);

// ---- beast.c
/// What the skin of a plan would be, without making it: for who asks where on it a place is (c/rough).
bool beast_flesh_as(Mem *m, const BeastPlan *p, const RBeastRecipe *r, unsigned threads, FleshField *out, const char **why);

// ---- extra.c: what only the kinds of flock.c, wild.c and low.c have
float extra_wool(V3 at);                                             // how far out a fleece stands at a place beside its thickest, in clumps
/// A trunk's middle line, how thick it is at each of its places, and on it: how far along a place is, and how far off its middle, in its thicknesses.
typedef struct { V3s at; Floats r, far; } Snout;
Snout extra_snout(Mem *m, const BeastHead *h);
void extra_snout_bones(Mem *m, const BeastHead *h, SkelBones *out);
void extra_snout_flesh(const BeastHead *h, BodyMake *b);
void extra_lumps(const BeastPlan *p, BodyMake *b);
void extra_feet(const BeastPlan *p, BodyMake *b, V3 hock, Claws *claws);         // PAD, FIST and WEB
Rind extra_nail(Mem *m, const Claw *c, float wide, float high, float thick, size_t sides);
Rind extra_coil(Mem *m, const BeastHead *h, const BeastHorn *x, V3 at, float long_, float r, size_t rows, size_t sides);
Rind extra_shell(Mem *m, const BeastPlan *p, float fine);
/// How long the hair under its chin hangs, in heights.
static inline float plan_beard(const BeastPlan *p) { return p->skull.beard * p->long_ * leastf(p->fur, 1.6f); }
static inline bool foot_new(const BeastPlan *p) { return p->foot.is >= FOOT_PAD; }

// ---- bits.c: what is hard and has no skin
Rind bits_tube(Mem *m, const V3 *line, const Row2 *r, size_t n, V3 over, size_t sides);
Rind bits_spike(Mem *m, V3 at, V3 way, V3 bend, float long_, Row2 r, size_t rows, size_t sides);
void bits_join(Mem *m, Rind *to, const Rind *s);
Rind bits_whiskers(Mem *m, const FleshField *f, const BeastHead *h, uint32_t seed, size_t rows, V3s *roots);
Rind bits_lock(Mem *m, const V3 *line, const V3 *out, size_t n, float wide, float thick, bool blunt);       // human::hair::lock

// ---- mouth.c
typedef struct { V3s up, low; } Gums;
MienMarks mouth_eyes(Mem *m, Rind *s, const BeastHead *h, unsigned threads);
const char *mouth_open(Mem *m, Rind *s, const BeastHead *h, MienCut *marks, Gums *out, unsigned threads);         // NULL, or why not
void mouth_teeth(Mem *m, const BeastHead *h, const Gums *g, Rind *upper, Rind *lower, Rind *tongue);

// ---- wing.c
/// What a place hangs on, by the wing's own bones and those of the body: a name, or a place in the body's names.
typedef struct { Rind skin; SharesList hang; } WingSheet;
/// The left wing's bones in the order `wing_bones` tells them: 01, 02, then a1 a2 .. d1 d2.
enum { WING_BONES = 10 };
extern const char *const wing_LEFT[WING_BONES];
BeastWing wing_times(const BeastWing *w, float size);
typedef struct { const char *name, *up; V3 at; } WingBone;          // with `*` for its side; "" hangs on the back
void wing_bones(const BeastWing *w, WingBone out[WING_BONES]);
static inline void wing_arm(const BeastWing *w, V3 out[3]) { out[0] = joint(w->root); out[1] = joint(w->elbow); out[2] = joint(w->wrist); }
/// `ids`: where in the body's names each of those is.
WingSheet wing_sheet(Mem *m, const BeastWing *w, V3s side, SharesList held, const uint16_t ids[WING_BONES], float fine);
WingSheet wing_fingers(Mem *m, const BeastWing *w, const uint16_t ids[WING_BONES], float fine);
void wing_claw(const BeastWing *w, V3 *at, V3 *way, V3 *bend);

// ---- holds.c: src/rig/beast/hang.rs
/// Bones one after another, and how far along them all each starts; over how many metres each joint lets go.
typedef struct { Ids ids; V3s at; Floats far, wide; } BoneChain;
typedef struct { BoneChain back, tail, fore[2], hind[2], wing[2]; bool has_wing; uint16_t scapula[2], ear[2], jaw, head; Snout snout; Ids trunk; } BeastBones;
BeastBones holds_bones(Mem *m, const BeastPlan *p, Words names);
/// Weights by bone, each a place in the body's names.
SharesList holds_hang(Mem *m, const FleshField *f, const BeastPlan *p, const BeastHead *h, const BeastBones *b, V3s points, unsigned threads);
Shares holds_tail(Mem *m, const BeastBones *b, V3 p);
void holds_even(Mem *m, SharesList *hang, Tris tris, Floats by, unsigned threads);

// ---- tufts.c
typedef struct { Rind skin; SharesList hang; V3s up; } BeastLocks;
BeastLocks tufts_fur(Mem *m, const FleshField *f, const BeastHead *h, const BeastHide *hide, const BeastPlan *p, const BeastBones *bones, const Rind *skin, float tris, uint32_t seed, unsigned threads);
OverLines tufts_crest(Mem *m, const BeastPlan *p, const BeastHead *h);
void tufts_of_mane(const BeastPlan *p, float tris, float out[2]);    // what share of its long locks a body has within so many triangles, and what they take
BeastLocks tufts_mane(Mem *m, const FleshField *f, const BeastHead *h, const BeastPlan *p, const BeastBones *bones, float share, uint32_t seed);

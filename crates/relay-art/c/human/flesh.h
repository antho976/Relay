// What a body's skin is the surface of: src/rig/human/field.rs, roll.rs, strand.rs and stand.rs in C. Bars, eggs, limbs and paths whose
// outline is given all the way along, melted into each other in the order they are said, then raised and dented where a muscle, a bone
// or a fold shows. All are places in the model; a number below zero is inside. A beast is made of the same (rig/beast).
//
//   Fleshes all = {0};
//   PUSH(m, all, flesh_new(as_limb(limb), flesh_join(0.02f), part_of(PART_LEG)));
//   FleshField f = flesh_field(m, all, threads);        float d = flesh_at(&f, p);
#pragma once
#include "human/four.h"
#include "human/grow.h"
#include "human/kept.h"

/// How wide a limb is at a place along it: outward, inward, ahead and behind its line, how far that line lies outward and ahead of the
/// bone, and how square it is (2 is an ellipse).
typedef struct { float at, r[4], off[2], square; } Ring;
LIST(Ring, RingList);
typedef struct { float r[4], off[2], square; } LimbRow;
enum { LIMB_STEPS = 40, PATH_KNOTS = 6 };
typedef struct { V3 a, dir, out, front; float from, to, ends[2]; LimbRow table[LIMB_STEPS + 1]; float most; } Limb;
/// `out` need not be square to the line. RingList are at metres along it, in order.
const Limb *limb_new(Mem *m, V3 a, V3 dir, V3 out, RingList rings, const float ends[2]);

/// A shape alike on both sides, known by how far off it is at the points of a grid over its left half (field::Cast).
typedef struct { V3 lo; float cell; size_t n[3]; Floats far; } Mold;
float mold_far(const Mold *c, V3 p);

/// How wide a path is at one of its places: outward, inward, over and under its line, and how square.
typedef struct { V3 at; float r[4], square; } PathNode;
LIST(PathNode, PathNodes);
typedef struct { V3 at, along, out, over; float r[4], square; } PathKnot;
LIST(PathKnot, PathKnotList);
typedef struct { PathKnotList knots; LineFours line; float ends[2], most; } Path;
/// `over`: which way is up from its line, anywhere along it; what is outward is then toward +x.
const Path *path_new(Mem *m, PathNodes nodes, V3 over, const float ends[2]);
const Path *path_laid(Mem *m, PathNodes nodes, V3s over, const float ends[2]);      // a way for each node
float path_along(const Path *p, V3 at);                                             // 0 to 1, by its knots

// ---- roll.rs: flesh that hangs
typedef struct { V3 a, b; float ra, rb; } RollCut;
LIST(RollCut, RollCuts);
typedef struct { V3 at; float r; } Ball;
LIST(Ball, Balls);
typedef struct { RollCuts cuts; bool closed; float above, under; RollCuts fine; Balls balls; } Roll;
typedef struct { float far, up; V3 lift; float r; V3 out; } OnRoll;
const Roll *roll_new(Mem *m, RollCuts cuts, bool closed, float above, float under);
float roll_about(const Roll *r, V3 p);
OnRoll roll_on(const Roll *r, V3 p);
bool roll_within(const Roll *r, V3 p, float most, OnRoll *out);
static inline float roll_melt(const Roll *r, float up) { return r->under + (r->above - r->under) * up * up * (3.f - 2.f * up); }
void roll_smooth(Mem *m, RollCuts cuts, bool closed, size_t times);
float roll_lumps(V3 p, uint32_t seed);                             // soft lumps from -1 to 1, one about each metre
float roll_along(const float *v, size_t n, float t);               // a smooth line through values at even steps from 0 to 1
V3 roll_way(float degrees);                                        // straight out of the body's middle: 0 in front, 90 to its left

// ---- strand.rs: a muscle under the skin
typedef struct { V3 at, side, out; float wide, high, deep; } StrandKnot;
LIST(StrandKnot, StrandKnots);
typedef struct { StrandKnots knots; LineFours line; float soft; } FleshStrand;
typedef struct { V3 at, out; float wide, high, deep; } StrandAt;
LIST(StrandAt, StrandLine);
const FleshStrand *strand_new(Mem *m, StrandLine line, float soft);
void strand_line(Mem *m, FleshStrand *s);                                           // its line, out of its knots
float strand_at(const FleshStrand *s, V3 p);
/// Numbers told at a few places (`n` rows of `wide`), read smoothly between them.
void strand_curve(const float *rows, size_t n, size_t wide, float x, float *out);

// ---- stand.rs: a skin made of triangles, how far off it is kept in small blocks round it; its left half is given
typedef struct { V3 lo, hi; uint32_t at, many; } StandBox;
LIST(StandBox, StandBoxes);
/// Four triangles side by side: their first corners, and the ways from there to the second and to the third.
typedef struct { float a[3][4], b[3][4], c[3][4], ab[3][4], ac[3][4]; } StandFour;
LIST(StandFour, StandFours);
typedef struct { Tri3s tri; Ids id; Flags fine; StandBoxes boxes; Ids leaf; StandFours fours; } StandTree;      // leaf: by box, which of the fours it has
typedef struct { float c[6]; } Six;
LIST(Six, Sixes);
typedef struct { Six v[3]; } Six3;
LIST(Six3, Six3s);
typedef struct { uint32_t at, steps; } StandBlock;
LIST(StandBlock, StandBlocks);
typedef struct SkinStand { V3 lo; float block; size_t n[3]; Floats coarse; StandBlocks fine; Floats far; bool has_whose; StandTree tree; Six3s by; } SkinStand;
const SkinStand *flesh_stand_new(Mem *m, V3s at, Tris tris, Flags fine, float block, unsigned threads);
/// The same, knowing how much of each point of the skin is each finger's, thumb first, and how much the whole arm's.
const SkinStand *flesh_stand_with(Mem *m, const SkinStand *s, V3s at, Tris tris, Sixes shares);
const SkinStand *flesh_stand_once(Mem *m, StandKept *kept, V3s at, Tris tris, Flags fine, float block, Sixes shares, unsigned threads);     // `kept` may be NULL (kept.h)
Six flesh_stand_whose(const SkinStand *s, V3 p);
float flesh_stand_far(const SkinStand *s, V3 p);

// ---- field.rs
typedef enum { SHAPE_FORM, SHAPE_LIMB, SHAPE_MOLD, SHAPE_STAND, SHAPE_ROLL, SHAPE_PATH, SHAPE_STRAND } FleshIs;
typedef struct { FleshIs is; Form form; const Limb *limb; const Mold *mold; const SkinStand *stand; const Roll *roll; const Path *path; const FleshStrand *strand; } FleshShape;
static inline FleshShape as_form(Form f) { return (FleshShape){.is = SHAPE_FORM, .form = f}; }
static inline FleshShape as_limb(const Limb *l) { return (FleshShape){.is = SHAPE_LIMB, .limb = l}; }
static inline FleshShape as_mold(const Mold *c) { return (FleshShape){.is = SHAPE_MOLD, .mold = c}; }
static inline FleshShape as_stand(const SkinStand *s) { return (FleshShape){.is = SHAPE_STAND, .stand = s}; }
static inline FleshShape as_roll(const Roll *r) { return (FleshShape){.is = SHAPE_ROLL, .roll = r}; }
static inline FleshShape as_path(const Path *p) { return (FleshShape){.is = SHAPE_PATH, .path = p}; }
static inline FleshShape as_strand(const FleshStrand *s) { return (FleshShape){.is = SHAPE_STRAND, .strand = s}; }

typedef enum {
    FLESH_JOIN,             // melted into what there is, `by` far round where they meet
    FLESH_TAKE,             // or out of it
    FLESH_MARK,             // no flesh of its own: it only says whose the skin near it is
    FLESH_HANG,             // a roll of flesh, joined as softly as it says at each place on it
    FLESH_RAISE,            // the surface raised by so much in the middle of an egg, to nothing at its rim; less than 0 dents
    FLESH_PRESS,            // raised inside the shape's box by what a function says of each place
} FleshDoes;
typedef float (*PressAt)(const void *of, V3 p);
typedef struct { FleshDoes is; float by; PressAt press; const void *of; bool flipped; } FleshWhat;
static inline FleshWhat flesh_does(FleshDoes is, float by) { return (FleshWhat){is, by, 0, 0, false}; }
static inline FleshWhat flesh_join(float by) { return flesh_does(FLESH_JOIN, by); }
static inline FleshWhat flesh_take(float by) { return flesh_does(FLESH_TAKE, by); }

/// Which part of the body a shape is of: a point belongs to the part it is nearest. FLESH: of the trunk, over the legs; FINGER: `n` from
/// the thumb; OWN: something the recipe added, on bone `n`; WHOLE: all of a body's skin in one, whose a place on it is the marks say.
typedef enum { PART_TRUNK, PART_FLESH, PART_HEAD, PART_ARM, PART_LEG, PART_FINGER, PART_OWN, PART_WHOLE, PART_TAIL, PART_EAR, PART_WING } PartIs;
typedef struct { PartIs is; uint16_t n; } BodyPart;
static inline BodyPart part_of(PartIs is) { return (BodyPart){is, 0}; }
/// Several of them, for the calls that ask of some alone.
#define PART_BIT(is) (1u << (is))
#define PART_ALL 0x7ffu

typedef struct { FleshShape shape; FleshWhat what; BodyPart part; V3 lo, hi; } Flesh;
LIST(Flesh, Fleshes);
Flesh flesh_new(FleshShape shape, FleshWhat what, BodyPart part);
Flesh flesh_across(Mem *m, const Flesh *p);                       // the same on the other side
static inline Flesh flesh_marking(Flesh p) { p.what = flesh_does(FLESH_MARK, 0.f); return p; }
static inline bool flesh_left_out(const Flesh *p) { return p->lo.c[0] + p->hi.c[0] < 0.f; }        // whether it lies on the right alone
static inline bool flesh_solid(const Flesh *p) { return p->what.is == FLESH_JOIN || p->what.is == FLESH_HANG || p->what.is == FLESH_MARK; }
float flesh_far(const Flesh *p, V3 at);

/// All the pieces, with those that matter in each small block of space: near[start[i]] up to near[start[i + 1]].
LIST(uint16_t, FleshIds);
typedef struct { Fleshes pieces; V3 lo; size_t n[3]; Ats start; FleshIds near; float block; } FleshField;
FleshField flesh_field(Mem *m, Fleshes pieces, unsigned threads);
Box3 flesh_bounds(const FleshField *f);
Box3 flesh_round(const FleshField *f, uint32_t parts);             // the box round the pieces of some parts
float flesh_at(const FleshField *f, V3 p);                         // how far from the skin, about; far from it only far
V3 flesh_slope(const FleshField *f, V3 p, float e);                // which way out is, and how steep the field is there
V3 flesh_onto(const FleshField *f, V3 p, float e, float most, size_t steps);        // the nearest place on the skin, about; `onto` is 3 steps
float flesh_crease(const FleshField *f, V3 p);                     // from a crease a roll makes with what is under it, about; 1 with none near
V3 flesh_from_where(const FleshField *f, V3 p);                    // where on the body what hangs at a place hangs from
float flesh_from_part(const FleshField *f, V3 p, uint32_t parts);  // how far from the shapes of some parts alone, not melted
float flesh_from_own(const FleshField *f, V3 p, uint16_t bone);     // the same of what the recipe added on one bone
static inline V3 over_x(V3 v) { return v3(-v.c[0], v.c[1], v.c[2]); }

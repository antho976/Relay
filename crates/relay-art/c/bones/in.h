// What the files of bones/ share.
#pragma once
#include "bones/bones.h"

#define FAR_OFF 3.40282347e+38f
#define NOWHERE UINT32_MAX
static inline float bones_01(float x) { return withinf(x, 0.f, 1.f); }
static inline float bones_soft(float x) { x = bones_01(x); return x * x * (3.f - 2.f * x); }
/// The way to neighbour k of 26 (13 is the cube itself), and how long that is in cubes.
static inline void bones_way(int k, int32_t s[3]) { s[0] = k % 3 - 1; s[1] = k / 3 % 3 - 1; s[2] = k / 9 - 1; }
extern const float bones_STEP[27];
/// The number of the solid cube beside `v` that way, NOWHERE for none or where a gap lies between them.
uint32_t bones_next(const BonesSolid *s, uint32_t v, int k);
/// The body as cubes, its hollows inside filled: false where there is nothing of it, or it is out of all measure.
bool bones_solid(Mem *m, const Mesh *mesh, uint32_t cubes, unsigned threads, BonesSolid *out, const char **why);
/// Which shell each point is of, those at one place being one; how many there are.
Ids bones_shells(Mem *m, const Mesh *mesh, size_t *many);
uint32_t bones_cube(const BonesSolid *s, V3 p);                 // the solid cube at or nearest to a place, NOWHERE if none is within a few

typedef struct { uint32_t cube, shell; } BonesOf;
LIST(BonesOf, BonesOfs);
BonesOfs bones_of_shells(Mem *m, const BonesSolid *s, const Mesh *tris, Ids shell);     // each shell that passes each cube, by cube and once

// ---- a way through the cubes, nearest first
typedef struct { float far; uint32_t v; } BonesDue;
LIST(BonesDue, BonesDues);
void bones_due(Mem *m, BonesDues *h, BonesDue x);
BonesDue bones_soonest(BonesDues *h);
/// How far each cube is from the nearest of some, in cubes, through the body.
Floats bones_far(Mem *m, const BonesSolid *s, Ids from);

// ---- lines.c: the rows without joints or names
bool bones_lines(Mem *m, const BonesAsk *ask, BonesFound *b, const char **why);
bool bones_alike(const BonesSolid *s, float *mid);              // whether it is the same on both sides of its middle
void bones_measure(Mem *m, BonesRow *r);                        // `far` out of `at`
V3 bones_along(const BonesRow *r, float far);
float bones_wide(const BonesRow *r, float far);
float bones_nearest(const BonesRow *r, V3 p, float from, float to, float *off);    // how far along it the place nearest to p is, between two; off: how far off it p is
// ---- joints.c: joints, sides, what the recipe said, names
bool bones_name(Mem *m, const BonesAsk *ask, BonesFound *b, const char **why);
void bones_called(Mem *m, BonesFound *b);                       // the limbs' names
/// What the recipe said, and all of it as a skeleton: of rows whose `joints` are flags, one a point, and `names` words or NULL.
bool bones_finish(Mem *m, const BonesAsk *ask, BonesFound *b, const char **why);
// ---- parts.c
bool bones_parts(Mem *m, const Mesh *mesh, const BonesAsk *ask, BonesFound *b, const char **why);
// ---- amiss.c: what is wrong with a joint bent
typedef struct BonesLook BonesLook;
const BonesLook *bones_look(Mem *m, const Figure *f, unsigned threads);       // what is asked of the body once for all joints
/// Its faults into `keep`. a, b: where all points are when it is bent and turned about itself; on: how much each goes with it; broad: how thick it is there; turn: how it was bent.
void bones_judge(Mem *keep, const BonesLook *l, V3s a, V3s b, Floats on, V3 at, float broad, Quat turn, BonesBend *x);

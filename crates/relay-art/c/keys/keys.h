// Moving things by hand: what an animator does with a skeleton nobody planned. The parts of any body found from its bones and its skin (keys_body), poses
// told of those parts (keys_pose), a gait for however many legs it has (keys_walk), weight brought over what stands (keys_plant), and what follows
// late by itself (keys_loose). No Rust has any of it.
//
// A part is a row of bones from where it leaves the trunk to its end: a leg, an arm, a tail, a neck, a lid. Its end is where its skin ends, not its last
// joint. The names c/bones gives (`leg_1_01_l`) make rows (`leg_1_l`), a person's bones too (`upperarm_l` .. `hand_l` is `arm_l`).
//
// Memory: what is made lies in the `Mem` given; calls that may fail answer false and tell why.
#pragma once
#include "motion/move.h"

typedef struct {
    const char *name;           // "tail", "leg_1_l"; a bone's own name where one was asked for
    Ats bones;                  // from where it leaves the trunk to its last; none of the trunk itself but where it is that
    size_t from;                // of `bones`: the first that a turn of it turns; 0 but for one asked for by a bone's name
    V3 root, tip, way;          // at rest: where it begins, its far end, and what of it a turn turns: from one to the other, or ahead
    V3 line;                    // from where it begins to its far end, whether it has a face or not: what it curls by
    V3 end;                     // the far end as its last bone has it
    bool trunk, front;          // front: it has a face that looks ahead (a trunk, a head), so it turns that way and leans with its top
    bool stands;                // its end is on the floor at rest
    size_t foot;                // of `bones`: from here on it lies on the ground as a foot does; bones.n: it stands on its tip
    V3 fold;                    // the way its middle goes as it folds, where it is too straight to tell: a knee over its toes, an elbow behind; none
    int side;                   // 1 left, -1 right, 0 neither
} KeysRow;
LIST(KeysRow, KeysRows);
typedef struct {
    const Figure *f;
    Pose rest;                  // its globals
    KeysRows rows;              // the trunk's first, if it has one
    Ats legs;                   // which of them stand
    Flags trunk, kept;          // of each joint; kept: a bone of the body, no helper, no socket, nothing that swings by itself
    size_t body;                // the bone that carries all of it, below the root where there is one
    float size, low;            // how high it is; where its lowest skin is
} KeysBody;
KeysBody keys_body(Mem *m, const Figure *f);
/// The parts a word means: a bone's name, a row's, the body, or many of a kind ("legs", "legs_l"). False: none, and what there is.
bool keys_find(Mem *m, const KeysBody *b, const char *word, KeysRows *out, const char **why);
/// How long a bone is: to the next of its row, or to where its skin ends.
float keys_long(const KeysBody *b, size_t j);
/// Whether a body goes on legs the older walk knows: a person's, or four with the names of those.
bool keys_known(Mem *m, const Figure *f, const RWalk *w);

// ---- limb.c
/// Brings the end of `bones` (of the figure `p` with its globals `g`), `end` in the last one's space, to a place: they bend as they are bent, more or less.
/// `fold`: the way the middle of it bulges where it is all but straight; none: up and away from the middle of the body. How far short of it that stops. `g` of these bones is as it then is.
float keys_lead(const Figure *f, Pose p, Pose g, const size_t *bones, size_t n, V3 end, V3 to, V3 fold);
/// The same for a leg: its foot turned as `foot` has the first bone of it (NULL: it stands on its tip), its end at a place.
float keys_put(const Figure *f, const KeysRow *row, Pose p, Pose g, const Quat *foot, V3 to);
V3 keys_tip(const KeysRow *row, Pose g);                                     // where its far end is
void keys_under(const Figure *f, Pose p, Pose g, size_t j);                  // the globals of all that hangs under a bone, once it was moved

// ---- what is done to a clip
bool keys_pose(Mem *m, const Figure *f, Clip *c, const RPosed *a, NearAsk near, const char **why);
bool keys_plant(Mem *m, const Figure *f, Clip *c, const RActPlant *a, const char **why);
/// The first bones of all that hangs loose: no trunk, no leg, no head, and none that `told` has.
Ats keys_loose(Mem *m, const KeysBody *b, const Flags *told);
/// How stiff and how damped such a row is by its length: as a pendulum of it, livelier.
void keys_springy(const KeysBody *b, size_t top, float *stiff, float *damp);
/// Bones without a side in their names that stand across from each other: for each joint its other, or itself.
Ats keys_twins(Mem *m, const Figure *f);

// ---- gait.c
bool keys_takes(Mem *m, const Figure *f, const RWalk *w, NearAsk near, double *seconds, const char **why);
bool keys_walk(Mem *m, const Figure *f, Clip *c, const RWalk *w, NearAsk near, const char **why);

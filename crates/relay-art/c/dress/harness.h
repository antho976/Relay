// What carries armour as its wearer moves (src/rig/harness.rs), in C, to the last bit. A plate never bends, so a lame between two bones has a
// bone of its own, turned by its share about the joint it covers; one that hangs from straps turns about its upper edge, down by its own
// weight and up as far as the leg under it needs. The bones are ordinary ones and their motion is written into every clip.
//
//   SharesList on = harness_add_to(m, f, "cuisse_l", lames, frames, false, NO_BONE);     // before it is weighed: what each lame hangs on now
//   harness_drive(m, f, &clip, threads);                                                  // into the very frames the clip has
//
// The lists of a figure or a clip that grow lie in the `Mem` given.
#pragma once
#include "motion/move.h"

/// Where one lame turns and what it keeps clear with, in the space it was made in.
typedef struct { V3 c[4]; } LameRow;                          // the line it stands round, its one side, its middle and its other side
LIST(LameRow, LameRows);
typedef struct {
    V3 top[2], sides[2], low;                                 // two places on its upper edge, two at its sides where rivets hold it
    V3s inner;                                                // places over its inner side
    LameRows rows;                                            // down it at even steps
    V3s over, under;                                          // more closely, its inner side and its outer one: slip.c
    float off;                                                // how far off what it lies on it was made
    SharesList skin;                                          // what the skin or the shoe next to each of `inner` hangs on, where a foot is under it
} LameFrame;
LIST(LameFrame, LameFrames);
/// A place on what is under a lame and bends: where it was, which way is out there, how much room it had, and what it hangs on.
typedef struct { V3 at, out; float room; Shares on; } Soft;
LIST(Soft, Softs);
struct SlideMore { Laps laps; Softs soft; };                  // the first of a plate says how all of its lames lie under one another
/// One lame of a plate that hangs, in the axes of its own bone. `lap`: where on it the one above it ends.
typedef struct { size_t joint; V3 axis, low; V3s inner; float most; V3 lap; } Leaf;
LIST(Leaf, Leaves);
typedef struct { Lap lap; V3 at; } LeafLap;
LIST(LeafLap, LeafLaps);
/// A plate that hangs: its lames from the first, each on the one before it. `over`: hung over the armour, not a part of it. `laps`: of its
/// lames each under the one before it, and where to look at the two from.
struct Hung { size_t base; Leaves leaves; bool over; LeafLaps laps; };

void harness_put(const struct Slide *s, Pose g, Pose rest);    // a lame where its two bones have it; both are globals
bool harness_gives(const struct Hung *h, size_t joint);        // whether a bone is one of its lames, which give a little on their straps
Flags harness_lames(Mem *m, const Figure *f);                  // which joints were put in for lames
/// Puts in the bones of one plate and says what each of its lames hangs on now. `on`: the last bone of a plate that hangs which this one
/// hangs from, or NO_BONE.
SharesList harness_add_to(Mem *m, Figure *f, const char *name, SharesList lames, LameFrames frames, bool hang, size_t on);
/// A lame over the edge of another plate stays over it as the two turn. `outer`: the outer side of that one, which hangs on `low`.
void harness_over_edge(Mem *m, Figure *f, size_t joint, const LameFrame *frame, size_t low, Tri3s outer);
/// What hangs plumb from a belt: it turns about the line it hangs along, as far out as the leg needs.
struct Hung harness_plumb(Mem *m, Joints joints, size_t joint, size_t up, V3 at, V3 side, V3s pts);
void harness_drive(Mem *m, const Figure *f, Clip *c, unsigned threads);
/// What no smith's work does: a plate that hangs stands off further than the leg under it or its own weight asks for, or one bends.
/// `frames`, `rest`: globals.
RigFindings harness_strays(Mem *m, const Figure *f, const Clip *c, Poses frames, Pose rest, unsigned threads);

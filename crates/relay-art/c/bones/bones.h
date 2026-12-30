// Bones for a body nobody planned: six arms, a walking tree, a lamp that hops, a purse with a mouth. They are found from its shape: its limbs, where
// those bend, what stands on the floor, what is alike on both sides; a few named points put right what the shape does not say. Then what holds
// each point of its skin, and a sheet of each joint bent with numbers of what tears.
//
//   BonesFound b; if (!bones_find(m, &mesh, &ask, threads, &b, &why)) ..   // b.joints: a skeleton like any other
//   Hangs h = bones_hold(m, &b, &mesh, stiff, threads);                    // one a point
//   BonesBent t = bones_bend(m, &figure, 60.f, threads);                   // a clip with a joint a frame, and what is wrong with each
//
// How: the body is small cubes (solid.c). How far each is from the root, going through the body, cuts it into rings, and the rings into limbs
// (lines.c). Joints lie where a limb bends or swells, their names say what it is and which side it is on (joints.c). What is of stiff pieces turns
// where those meet (parts.c). A point goes with its limb by how far it is along it, never by which bone is near through the air (hold.c).
#pragma once
#include "rig/rig.h"

/// A word of the recipe's: one place is a joint, more are a limb from joint to joint to its tip.
typedef struct { const char *name; V3s at; } BonesSaid;
LIST(BonesSaid, BonesSaids);
typedef struct { const char *limb; uint32_t many; } BonesMany;
LIST(BonesMany, BonesManys);
typedef struct {
    BonesSaids said; Words drop; BonesManys many;
    uint32_t each;               // bones a limb where `many` says nothing; 0: as it bends
    bool has_root; V3 root;
    bool only;                   // no limbs but those said
    bool parts;                  // of stiff pieces: each shell is whole and turns where it meets the one before it
    uint32_t cubes;              // about how many the body is cut into; 0: as many as tell fingers apart
    bool floor;                  // it stands on its lowest point, wherever that is; else only when that is at z = 0
} BonesAsk;

typedef struct { V3 lo; float cell; int32_t n[3]; Ids of, where, link, shell, piece; V3s at; Floats deep; float size, low; size_t strings; } BonesSolid;    // strings: cubes from that one on tie pieces that float; piece: which of those, of the cubes before
/// A limb, or the trunk (the first): a line from its first joint to its tip. joints: how far along it each of its bones begins, the first at 0;
/// first: the number of its first bone, one after another from there. on: the row it hangs on, and where along that.
typedef struct {
    V3s at; Floats far, wide; Floats joints; Words names; const char *name; size_t first, on; float from; bool stands, said, middle; char side; V3 tip;
} BonesRow;
LIST(BonesRow, BonesRows);
typedef struct {
    Joints joints; BonesRows rows; BonesSolid solid; Words notes;
    Ids pieces; Box3s boxes;     // `parts`: the bone of each shell, by its number in `solid`, and its box; else none
    bool alike; float mid;       // it is the same on both sides of x = mid
} BonesFound;
/// False: why not. What is found lies in `m`.
bool bones_find(Mem *m, const Mesh *mesh, const BonesAsk *ask, unsigned threads, BonesFound *out, const char **why);
/// A joint of the maker's own; on: the name of the one it hangs on, NULL for the first.
typedef struct { const char *name, *on; V3 at; } BonesJoint;
LIST(BonesJoint, BonesJoints);
/// The same for a skeleton that is there already, in his words and places; a first that lies outside of the body is its root. given.c
bool bones_given(Mem *m, const Mesh *mesh, BonesJoints all, unsigned threads, BonesFound *out, const char **why);
/// What holds each point of `mesh`, which is all of that body or a part of it: at most four bones. stiff: 1 for a face whose shell stays whole, or none.
Hangs bones_hold(Mem *m, const BonesFound *b, const Mesh *mesh, Flags stiff, unsigned threads);

/// What is wrong with a joint that is bent, the worst first. OFF: a piece that sat on another (`by`) has come off it, `much` metres; DRAWN: skin drawn out,
/// `much` times as long; THROUGH: `of` came so far through `by`, which lay over it, on `area` square metres; THIN, ROLLED: so much is left of its thickness, bent or turned
/// about itself; FOLDED: skin stands inside out there, for all to see, `area` square metres. at: where that is at rest, now: bent; way: how the skin looks there, bent.
typedef enum { BONES_OFF, BONES_DRAWN, BONES_THROUGH, BONES_THIN, BONES_FOLDED, BONES_ROLLED } BonesAmiss;
typedef struct { BonesAmiss kind; float much, area; V3 at, now, way; const char *of, *by; } BonesFault;
LIST(BonesFault, BonesFaults);
/// What bending one joint does. stretch: how much longer the worst edge gets, `typical` that of 1 in 100; room, rolled: how much of what it holds it holds
/// still, bent and turned about itself; tube: it is one there, so that room says something; degrees: how far it was bent, a short and thick one less far; slim: how thick it is nearest to the bone, whatever else hangs on it far off; folded, drawn: skin that stands inside out and that is drawn out where it is seen, in squares of its thickness.
typedef struct { size_t joint; float stretch, typical, room, rolled, folded, drawn, thick, slim, degrees; V3 axis; bool tube; BonesFaults faults; } BonesBend;
LIST(BonesBend, BonesBends);
typedef struct { BonesBends of; Clip clip; float degrees; size_t broken; } BonesBent;      // clip: at rest, then a frame a joint
/// `broken`: how many of them have a fault.
BonesBent bones_bend(Mem *m, const Figure *f, float degrees, unsigned threads);

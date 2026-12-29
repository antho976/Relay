// What is worn that swings as a body moves (src/rig/swing.rs), and bones and weights that follow what cloth did where it was simulated
// (src/rig/follow.rs), in C, to the last bit. What swings is worked out over each clip with c/cloth's solver, against the body as it moves;
// then a few bones are put in, moved and weighted so that the skin on them goes as the cloth did.
//
//   struct Sway s; Why why = swing_garment(m, "skirt", swing, &fabric, &sewn, &weights, under, still, f, threads, &s);
//   Swings all; why = swing_all(m, f, sways, f->clips, NULL, false, threads, NULL, &all);
//   swing_onto(m, &all, f, threads);                         // and onto its sparser versions
//
// Nothing is kept from one call to the next, and nothing on disk: the Rust's `Kept` is left out, and so is how long it took (`ms` is 0).
#pragma once
#include "dress/dress.h"
#include "dress/hoard.h"
#include "dress/swung.h"
#include "rig/motion.h"

typedef struct { uint32_t v; float by; } GoesBy;             // a point goes along with another by a share
LIST(GoesBy, GoesBys);
LIST(GoesBys, GoesByList);
LIST(V3s, FrameAts);                                          // where points are, a frame
LIST(FrameAts, ClipAts);                                      // the same, a clip

typedef struct {
    RFabric fabric;
    Figure sheet;             // the cloth at rest, and what each of its points hangs on when it is stiff
    Mesh whole;               // the cloth as it fell, and which points of the sheet each of its own goes along with
    float thick;
    GoesByList with;
    Floats free;              // how far each point may go; 0 where it is held
    V2s place;                // where round it each point is, and how far down, both 0 to 1
    bool round, open;         // round: the first meets the last; open: it does not go all the way round, as a coat does not
    float size[2];            // how long it hangs and how far round it is
    bool folded;              // sewn in folds that go along with the sheet
} SwingSheet;
/// Something on a body that swings, before it does: a sheet, or a rope (hair, a strap, a tail) of points along its middle from where it is held.
/// plumb: it hangs from a hand, however that is turned. blown: the wind it fell in, which goes on in every clip.
/// gives: it hangs from above the hips and goes aside for a hand, which need not keep off it.
struct Sway { const char *name; RSwing swing; bool rope, plumb; SwingSheet s; V3s nodes; Floats thick; uint16_t holder; Figure wall; V3 blown; bool gives; };

/// A sheet as it was simulated: few points, where they went at each frame of each clip, and the cloth itself. is: false for a rope.
typedef struct { bool is; V3s rest; Tris tris; ClipAts at; Mesh whole; GoesByList with; Floats new_; float thick; } FollowSim;
LIST(FollowSim, FollowSims);
/// A sheet with its new weights, how much of each point's are new, and how thick it is; 0 for a rope.
typedef struct { Mesh mesh; Hangs skin; Floats new_; float thick; } SwingSkin;
LIST(SwingSkin, SwingSkins);
LIST(Poses, SwingClips);
/// What the clips of a figure make of all that swings on it. gone: of the figure and each of its sparser versions, the faces that would only
/// ever come through (mend.c); laid: whether that was looked at.
typedef struct { Joints joints; SwingClips clips; SwingSkins skins; ChainOfs chains; FollowSims sims; Swungs said; IdsList gone; bool laid; } Swings;

// ---- swing.c: before it moves
float swing_big(Mem *m, const Figure *f);                     // how many times larger than a person it is, 1 for one that is not so by much
/// What a body is to something that swings on it. `cloth`: its points, `free`: how far each may go; `over`: its triangles, when it has any.
typedef enum { ARM_UPPER, ARM_NONE, ARM_WHOLE } SwingArms;    // what of an arm it meets
Figure swing_wall(Mem *m, const Figure *under, const Figure *f, SwingArms arms, V3s cloth, Floats free, Tris over, unsigned threads);
Mesh swing_finer(Mem *m, const Mesh *mesh, float most_, float under, unsigned threads);
float swing_hips(Mem *m, const DressSewn *sewn, const Figure *f, V3 *middle);
bool swing_falls(Mem *m, const DressSewn *s, const Figure *f);
Why swing_garment(Mem *m, const char *name, RSwing swing, const RFabric *fabric, const DressSewn *sewn, const SharesList *w, const Figure *under, const Figure *still, const Figure *f, unsigned threads, struct Sway *out);
Why swing_hung(Mem *m, const char *name, RSwing swing, const RFabric *fabric, const DressSewn *p, const SharesList *w, const Figure *under, const Figure *f, unsigned threads, struct Sway *out);
Why swing_rope(Mem *m, const char *name, RSwing swing, const Mesh *mesh, uint16_t holder, V3 from, const Figure *under, const Figure *f, unsigned threads, struct Sway *out);
struct Sway swing_line_of(const char *name, RSwing swing, V3s nodes, Floats thick, uint16_t holder, Figure wall);
/// It moved with what holds it, when that is one of `with`: a chain brought into a hand.
void swing_goes(Mem *m, struct Sway *s, const Trs *by, Flags with);
typedef struct { const char *bone; V3 from, to; float radius; } SwingLimb;
LIST(SwingLimb, SwingLimbs);
SwingLimbs swing_limbs(Mem *m, const Figure *f);
/// How far each line goes in a clip for its length, and as it is; the lines of one groom together and the stillest first. A groom's first to last
/// are told by swing_same_lock.
typedef struct { const char *of; float by, far; size_t at; } SwingLock;
LIST(SwingLock, SwingLocks);
SwingLocks swing_locks(Mem *m, Swungs said, size_t clip);
size_t swing_same_lock(const SwingLocks *o, size_t from);
bool swing_apart(float one, float usual);
RigFindings swing_wild(Mem *m, const Figure *f, size_t clip);
/// A sheet's triangles, turned so that they face away from what it lies on.
Tris swing_outward(Mem *m, V3s at, Tris tris, const Mesh *on, unsigned threads);
/// make.rs `fewer_in`: the same with about `tris` triangles, by how it goes in these clips. false: it cannot be, and why.
/// What thinning drew across two bones of plate put on one (harness.rs `stiffen`).
void harness_stiffen(Mem *m, Figure *f);
bool dress_fewer(Mem *m, const Figure *f, Clips clips, size_t tris, unsigned threads, Figure *out, Why *why);

// ---- swept.c, chain.c: as it moves
bool swing_deep(const Figure *f, const Clip *c);
/// `levels`: the ground of each clip that goes over a slope or a scene (motion.h); NULL: all are on a flat floor. `quick`: for a draft.
/// `hoard`: where how a thing swings in a clip lies for the next time (hoard.h); NULL: nowhere.
Why swing_all(Mem *m, const Figure *f, Sways sways, Clips clips, const LevelAsk *levels, bool quick, unsigned threads, Hoard *hoard, Swings *out);
void swing_onto(Mem *m, const Swings *s, Figure *f, unsigned threads);        // the lists of `f` that grow lie in `m`
/// Where the points of the `k`th thing that swings are on the sheet it was simulated as: by which of its few each goes, and how much.
typedef struct { uint32_t v; GoesBys by; float much; } SwingPlace;
LIST(SwingPlace, SwingPlaces);
SwingPlaces swing_placed(Mem *m, const Figure *f, size_t k, const FollowSim *s, unsigned threads);

// ---- follow.c
Quat follow_turned(const double a[3][3], Quat from);          // the turn that takes a sum of outer products nearest to one
/// What is round each of a few points, two steps along the cloth, by which one knows how the cloth turned there.
typedef struct { IdsList near; V3s up; } FollowTurns;
FollowTurns follow_turns(Mem *m, V3s rest, Tris tris);
void follow_turns_at(Mem *m, const FollowTurns *t, V3s rest, Tris tris, V3s x, unsigned threads, Xfs *out);
V3 follow_goes(V3 p, const GoesBys *by, const Xf *turns);
/// A sheet to be hung on bones: its points, those round each, the bones each starts on and would hang on without the new ones, how much of it
/// is new, and the new bones: what each hangs from (NO_BONE: none), their middles, which of the body's holds them all, how many the body has.
typedef struct { V3s rest; const IdsList *near; SharesList own; Floats share; Ats above; V3s middle; size_t holder, body; SharesList w; SharesList on; IdsList told; unsigned threads; } FollowFit;
/// A pose the fit is made to: the body's bones, where the points are to be, and the new bones.
typedef struct { Xfs by; V3s to; Pose own; } FollowPose;
LIST(FollowPose, FollowPoses);
void follow_tell(Mem *m, FollowFit *f);                       // after `w` is set
void follow_at(const FollowFit *f, Xfs by, Pose own, unsigned threads, V3s out);
void follow_bones(const FollowFit *f, FollowPose *p, size_t times, V3s now);     // now: room for as many points
void follow_fit(Mem *m, FollowFit *f, FollowPoses poses, size_t passes);
/// The few shapes that together are nearest to all of `moves`, and how much of each every pose has, at most 1.
void follow_shapes(Mem *m, FrameAts moves, float left, size_t most_, unsigned threads, FrameAts *all, FloatsList *much);

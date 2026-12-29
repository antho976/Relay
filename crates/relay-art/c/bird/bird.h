// A bird made whole in one call, as a beast is (c/beast): bones, a skin over a trunk, neck and head, a beak that opens, feet that hold a branch,
// and wings whose every flight feather is a body of its own, so that they fold one over another and nothing between them can tear. What paint
// asks of its feathers is in plume.c, how it moves in moves.c.
//
//   RBirdRecipe r; bird_of("crow", &r);
//   Human out; if (!bird_make(&m, &r, threads, &out, &why)) ..
//
// All of it is made in lengths of its trunk (from the tail's root to the breast) and brought to size at the end. It faces -Y and stands on z = 0 with
// its wings spread: that is the stance its bones are at rest in.
#pragma once
#include "human/human.h"
#include "human/rind.h"
#include "stuff/said.h"
#include "bird/looks.h"

/// Three toes ahead and one behind; two and two, as parrots and owls have them; three with a web between; two, both ahead.
typedef enum { TOES_PERCH, TOES_YOKE, TOES_WEB, TOES_RUN } BirdFoot;
typedef enum { TAIL_FAN, TAIL_POINT, TAIL_ARCH } BirdTail;
typedef struct {
    const char *name;
    float height, pitch;                                                // metres to its crown; how steep its trunk stands, in degrees
    float deep, wide;                                                   // half of it
    struct { float long_, base, top, rise, bend; } neck;                // rise: degrees from its root to the head; bend: how much of an S
    struct { float long_, high, wide, brow, disc; } head;               // disc: a flat face, as an owl's
    struct { float size, round, up; } eye;                              // round: degrees out from straight ahead
    struct { float long_, high, wide, hook, flat; } beak;               // flat: broad to its end, as a duck's
    struct { float femur, tibia, tarsus, thick, lean[3], boot; } leg;   // lean: degrees off upright; boot: how far down feathers go, 0 the ankle, 1 the toes; under 0 a bare thigh
    struct { BirdFoot is; float long_, thick, claw; } toe;
    struct { float upper, fore, hand, prim, sec, vane, point; uint32_t many; } wing;    // prim, sec: the longest of the outer and of the inner feathers; vane: how wide one is; point: 0 fingers, 1 a sharp wing
    struct { float long_, wide, up; BirdTail is; } tail;                // up: degrees over the back's line
    float crest, comb;
} BirdKind;
enum { BIRD_KINDS = 14, BIRD_BODY = 12, BIRD_PRIMS = 10, BIRD_TAILS = 12, BIRD_NECKS = 8 };
extern const BirdKind bird_KINDS[BIRD_KINDS];
extern const BodySlider bird_BODY[BIRD_BODY];
const BirdKind *bird_kind(Text name);                                   // NULL for none
bool bird_of(const char *kind, RBirdRecipe *out);                       // a kind's usual body; false: there is no such kind
double *bird_slider(RBirdRecipe *r, const char *name);                  // NULL for none

/// A wing's frame: straight out, back along the body, and over it.
typedef struct { V3 out, back, over; } WingFrame;
/// The bones of one wing, the left's by their names without a side: arm, forearm, hand; four for the outer feathers and their ends, three for the
/// inner ones, one for those at the elbow.
enum { BW_ARM, BW_FORE, BW_HAND, BW_P1, BW_P2, BW_P3, BW_P4, BW_E1, BW_E2, BW_E3, BW_E4, BW_S1, BW_S2, BW_S3, BW_T, BIRD_WING };
extern const char *const bird_WING[BIRD_WING];
typedef struct { V3 at; float turn; } WingBoneAt;                       // turn: degrees back from straight out

/// A bird's own measures in trunk lengths. `size`: metres one is.
typedef struct {
    const BirdKind *kind;
    BirdKind k;                                                         // with the sliders on it
    float size, claws, puff, comb;
    V3 from, axis, over;                                                // the trunk: its end at the tail, the way to its front, and which way is over it
    V3 neck[BIRD_NECKS + 1]; size_t necks;                              // its joints, the head's last
    V3 skull, ahead, up;                                                // the middle of the skull and its ways
    V3 beak, eye, look; float ball;
    V3 leg[4];                                                          // hip, knee, ankle, and where the toes part
    V3 shoulder; WingFrame wing;
    V3 tail, tail_way;
    float leant, raised;                                                // degrees it leans forward and lifts its tail so that this clears the ground
} BirdPlan;
bool bird_plan(Mem *m, const RBirdRecipe *r, BirdPlan *out, const char **why);
V3 bird_trunk(const BirdPlan *p, float t, float over);                  // a place in the middle of the trunk, 0 at the tail to 1 at the breast
V3 bird_neck(const BirdPlan *p, float t);                               // along the neck's middle, 0 to 1
SkelBones bird_plan_bones(Mem *m, const BirdPlan *p);                   // in trunk lengths
bool bird_bones(Mem *m, const RBirdRecipe *r, SkelBones *out, const char **why);        // in metres
/// Where the bones of a wing in some frame are, its arm turned by three angles (degrees back from straight out).
void bird_wing_at(const BirdPlan *p, const WingFrame *f, V3 shoulder, const float turn[3], const float feathers[5], WingBoneAt out[BIRD_WING]);
V3 bird_shut_at(const BirdPlan *p);                                    // where the left shoulder is with the wing shut: further out, on the flank
extern const float bird_OPEN[3], bird_SPREAD[5];                        // those it is made with
V3 bird_wing_way(const WingFrame *f, float degrees);

// ---- skin.c
Fleshes bird_pieces(Mem *m, const BirdPlan *p);
FleshField bird_field(Mem *m, const BirdPlan *p, unsigned threads);
Rind bird_skin(Mem *m, const BirdPlan *p, const FleshField *f, float tris, unsigned threads);      // both halves
/// Which bones hold a place of the skin; and which feathers grow there, and the way they lie.
Shares bird_hold(Mem *m, const BirdPlan *p, const SkelBones *b, V3 at);
typedef struct { BirdZone zone; V3 way; float long_, neck; } BirdLie;   // long_: how long a feather is there, in trunk lengths; neck: how far up the neck, 0 to 1
BirdLie bird_lie(const BirdPlan *p, V3 at, V3 n);

// ---- quill.c: one feather, thin and closed
enum { QUILL_ROWS = 10 };
typedef struct {
    V3 at[QUILL_ROWS], side[QUILL_ROWS], up[QUILL_ROWS]; float v[QUILL_ROWS]; size_t rows;      // its shaft from root to tip, which way its hinder vane lies, and which way is over it
    float wide, lead, thick, blunt, arch;                               // lead: the share of its width before the shaft; blunt: how round its end is, 0 a point; arch: how far its edges hang
    BirdZone zone; float own, long_;
    bool under, soft, flat;                                             // whether its other side is seen; whether it is lit as what it lies on, by `up`; whether that other side is one face across
    bool rolled;                                                        // several small ones drawn on one, round an edge
} Quill;
/// Its points and faces go behind what is there; for each point the six numbers paint knows it by (plume.h).
typedef struct { Rind skin; SharesList hang; Sixes still; V3s up; } BirdPart;       // up: how a point faces, none where its faces say it
void quill_put(Mem *m, const Quill *q, BirdPart *to, Floats *along);

// ---- wing.c, make.c
void bird_wing(Mem *m, const BirdPlan *p, const SkelBones *b, float fine, uint32_t seed, BirdPart *flight, BirdPart *arm);
bool bird_make(Mem *m, const RBirdRecipe *r, unsigned threads, Human *out, const char **why);
uint16_t bird_id(const SkelBones *b, const char *name);

// ---- moves.c: what it does, as keys for each bone (degrees and metres beside how it stands), frame by frame
/// `speed`: metres a second, 0 its own usual; `seconds`: 0 the act's own; `much`: 1 as it is; `bank`: degrees, its left side down; `branch`: how thick in
/// metres what it perches on is, 0 as fits its feet; `travel`: its root goes along.
typedef struct { double speed, seconds, much, bank, branch; bool travel; } BirdAsk;
typedef struct { double t; D3 rot, at; } BirdKey;
LIST(BirdKey, BirdKeys);
typedef struct { const char *bone; bool turns, goes; BirdKeys keys; } BirdTrack;
LIST(BirdTrack, BirdTracks);
typedef struct { const char *name; double at; const char *bone; double long_; } BirdCue;      // long_: 0 for a moment
LIST(BirdCue, BirdCues);
typedef struct { double seconds; bool looped; BirdTracks tracks; BirdCues cues; } BirdMoved;
enum { BIRD_ACTS = 12 };
typedef struct { const char *name, *also[3]; bool looped, runs, flies; } BirdAct;           // runs: takes speed= and travel=; flies: bank=
extern const BirdAct bird_ACTS[BIRD_ACTS];
bool bird_moved(Mem *m, const RBirdRecipe *r, const BirdAct *act, const BirdAsk *ask, double fps, BirdMoved *out, const char **why);

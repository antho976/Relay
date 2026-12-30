// What a body does in a clip beside its steps: hands that close on things, reaching, gestures, fights. The C of src/rig's grip, holds, whole,
// grab, act and of acting, to the last bit.
//
// As in motion/move.h: whole poses, one a frame; what is made lies in the `Mem` given; calls that may fail answer false and tell why.
#pragma once
#include "motion/move.h"

// ---- grip.c: a hand that closes on a thing
/// What of a thing says that hands go there (`mark:held`): where the first hand goes, on its middle line, and how far that goes on each way.
typedef struct { V3 at, way; float ends[2], r; } GripHandle;
/// Something to take hold of, in whatever space it is told in.
typedef struct { Wall wall; Bvh tree; V3s dots; V3 lo, hi; bool has_handle; GripHandle handle; } GripThing;
extern const char *const grip_KINDS[7];                                     // as `GripKind` counts them
bool grip_thing(Mem *m, const Mesh *mesh, GripThing *out);                  // false: it has no surface
bool grip_far(const GripThing *t, V3 p, float most, float *out);            // how far a point is over its surface, below zero inside; false: past `most`
static inline V3 grip_middle(const GripThing *t) { return lerp(t->lo, t->hi, 0.5f); }
V3 grip_place(const GripHandle *h, V3 near, float wide);                    // where a hand so wide goes that is brought to a place
GripShape grip_shape(Mem *m, const GripThing *t, V3 near, float k, const V3 *told);        // told: the way of the handle, or NULL
GripShape grip_shape_moved(const GripShape *s, const Trs *by);
GripKind grip_suits(const GripShape *s, float k);
typedef struct {
    bool has_kind; GripKind kind;
    V3 at;
    bool has_axis; V3 axis;
    bool has_ahead; V3 ahead;   // the way of it that goes where the fingers point; `axis` then goes out by the thumb, longer or not
    bool has_trigger; V3 trigger;       // where the tip of the first finger goes of a pistol grip
    float roll;                 // turned round the handle by so many degrees, from how it would be, or from `ahead`
    bool flip;                  // held the other way round: the thumb toward the other end
    bool has_up; V3 up;         // the way of it that goes out by the thumb; its longer end when left out
    Trs now;                    // where the thing is now, from the wrist
    bool seat;                  // it is laid in the palm; else it stays and the fingers do what they can
    const Hold *other;          // another hand that is on it already
} GripAsk;
Grip grip_close(Mem *m, const Hand *h, const GripThing *t, const GripAsk *ask);
bool grip_missed(const Grip *g, float k, float *out);                       // how far off the nearest finger is when none touches it
const char *grip_wrong(Mem *m, const Grip *g, float k);                     // what is wrong with it, short; NULL: nothing
Trs grip_hand_at(const Hand *h, const Trs *held, const Trs *at);            // where the hand's bone is for a thing that is at `at`
void grip_solve(double a[5][6], double out[5]);                             // five equations; 0 for a number that none of them tells
Trs grip_thing_at(const Hand *h, const Trs *held, const Trs *hand);         // where a thing is that a hand holds, by the hand's bone

// ---- hold.c: what a figure's hands hold in every clip (`f.grip()`), and how they are when they hold nothing (`f.hand()`)
/// What swings that hangs on what is brought into a hand goes along (swing::Swing::goes): c/rig's or the cloth's. `with`: the bones that go.
typedef struct { void *of; void (*goes)(void *of, Mem *m, Figure *f, const Trs *by, Flags with); } SwayAsk;
typedef struct { NearAsk near; SwayAsk sways; } HoldHelp;
/// `at`: which of the recipe's holds it was that failed.
bool hold_add(Mem *m, Figure *f, const RHoldRecipe *const *all, size_t n, const HoldHelp *help, size_t *at, const char **why);
bool hold_hung(Mem *m, const Figure *f, size_t bone, Mesh *out);            // what hangs on a bone, or on those under it, as a mesh of its own at rest
V3 hold_beside(const GripThing *t, const Hold *o, const Hand *h, const V3 *near);          // where a second hand goes on a thing one holds already
/// Put on a pose: the fingers, and the arm when it goes where something else does. `by`: how much. Gives how far short it stops.
float hold_onto(const Hold *h, const Figure *f, Pose rest, Pose p, float by);
/// Every hold on every frame of a clip, less where the clip itself has a hand do something else. `acted`: the clip knows what is held;
/// `fist`: how far shut a hand is that does nothing.
void hold_drive(Mem *m, const Figure *f, Clip *c, bool acted, float fist, unsigned threads);
Pose hold_standing(Mem *m, const Figure *f);                                // as it stands with its hands closed on what they hold
/// grasp.c: a thing in both hands goes as near to where the clip has it as the body and its arms leave room; false: it was well as it was.
bool grasp_clear(Mem *m, const Figure *f, const Doll *d, Clip *c, unsigned threads, float *off, float *when);
bool hold_both(const Figure *f);                                             // whether it has something in both hands
void hold_alone(Mem *m, const Figure *f, Clip *c, unsigned threads);       // what is long in one hand is taken out of the body it goes through
void hold_kept(const Figure *f, Clip *c, Poses was);                        // and the arms that do have it as they were
Words hold_said(Mem *m, const Figure *f);
void hold_check(Mem *m, const Figure *f, RigFindings *out);

// ---- whole.c: a whole body that reaches
/// A hand that already holds on to something: from its end to its root, and how much, each frame.
typedef struct { Ats line; Floats by; } KeptOne;
LIST(KeptOne, KeptOnes);
typedef struct { V3 at; float by; } Wanted;
LIST(Wanted, Wanteds);
/// An end of a limb (from its end to its root) and where it is to be, each frame, and how much.
typedef struct { Ats line; Wanteds to; } Want;
LIST(Want, Wants);
/// How far from its shoulder each arm's place is, each frame, once the body is all there; the frames in which it helped a body that stood.
typedef struct { FloatsList far; Flags stood; } HelpedBy;
V2s entire_outline(Mem *m, V2s p);                                           // round points on the floor, as it goes round to the left; puts `p` in order
float entire_outside(V2s line, V2 p);                                        // how far a point is outside it, below zero inside
/// Moves the body of every frame so that one arm or two can be where they are to be, feet and other hands kept where the clip has them. The arms
/// themselves are left for `entire_lead`. Says what it did.
bool entire_help(Mem *m, const Figure *f, Clip *c, Wants arms, KeptOnes held, HelpedBy *out, const char **why);
/// Leads a limb to a place, `by` of the way from how it is held to how it is held there. `pole`: NULL, and an elbow points out, back and down.
void entire_lead(const Figure *f, Pose rest, Pose p, Ats line, V3 to, const V3 *pole, float by, float soft, float far);
/// The least the middle of the weight was inside the feet's outline, in centimetres, and when, over the frames `when` says.
bool entire_balance(Mem *m, const Figure *f, const Clip *c, Flags when, float *cm, float *t);

// ---- grab.c: a hand that takes something in a clip (`c.grip()`), and hand poses at a time (`c.hand()`)
bool grab_take(Mem *m, const Figure *f, Clip *c, const RGrab *g, NearAsk near, unsigned threads, const char **why);
double grab_needs(const RGrab *const *all, size_t n);                       // how long a clip is that only takes things
typedef struct { size_t of; Trs at; } GrabMoved;
LIST(GrabMoved, GrabMoveds);
GrabMoveds grab_moved(Mem *m, const Clip *c, float time);                   // where each thing of the scene is at a time, for those that are carried

// ---- act.c: what a recipe does to a clip, step by step
/// What is written elsewhere and handed in: weight and the face (`fall`, `face`; NULL: such a step is refused).
typedef struct {
    NearAsk near; unsigned threads;
    void *of;
    bool (*fall)(void *of, Mem *m, const Figure *f, Clip *c, const RRagdoll *how, const char **why);
    bool (*face)(void *of, Mem *m, const Figure *f, Clip *c, const RFaceAct *how, const char **why);
    StandAsk stand;
} ActHelp;
float act_there(double t, double start, double end, double fade, double whole_);           // how much of an act there is at `t` (act::hold)
bool act_bone(Mem *m, const Figure *f, const char *name, NearAsk near, size_t *out, const char **why);
bool act_earlier(Mem *m, const Figure *f, Clips done, const char *name, NearAsk near, const Clip **out, const char **why);      // a clip made before this one
RWalk act_on_the_spot(double by);                                           // a walk that goes nowhere, in as many cycles as a turn takes
bool act_path(Mem *m, const Figure *f, const RWalk *w, NearAsk near, RWalk *out, double *seconds, const char **why);        // the walk of a path
bool act_stood(Mem *m, const Figure *f, const RWalk *w, const char *name, Clips done, const ActHelp *help, Pose *out, const char **why);
/// One step of a clip that is there already; those that make it (use, play, go, roam, scene) do nothing here.
bool act_work(Mem *m, const Figure *f, Clip *c, size_t nth, RActNoSpans acts, Clips done, const ActHelp *help, const char **why);

// ---- show.c: acting (gesture.c, fight.c, written.c, lying.c, beast.c): a body told in a word what to do
/// `lives`: what a face does by itself while the body acts (face::lives), handed in; NULL: nothing.
typedef struct {
    NearAsk near; unsigned threads;
    void *of; void (*lives)(void *of, Mem *m, const Figure *f, Clip *c, const RPlay *plays, size_t n, Jsons did, double begin);
} PlayHelp;
extern const char *const show_STRIKES[13], *const show_BLOCKS[6], *const show_DODGES[5], *const show_FALLS[4], *const show_GESTURES[28];
/// All of the acts one after another at the end of a clip, or as one of its own (`fresh`), as long as the clip is when `long_`. `first`: the
/// pose it begins from when it goes on from something, else empty.
bool show_play(Mem *m, const Figure *f, Clip *c, const RPlay *plays, size_t n, bool fresh, bool long_, Pose first, const PlayHelp *help, const char **why);
float show_toward(V3 from, V3 to);                                          // the way from one place to another, degrees to the left of straight ahead
bool creature_acts(Mem *m, const Figure *f);                                   // whether a body goes as a beast does
bool creature_play(Mem *m, const Figure *f, Clip *c, const RPlay *plays, size_t n, bool fresh, bool long_, Pose first, const PlayHelp *help, const char **why);
extern const char *const creature_STRIKES[5], *const creature_GESTURES[10];

// ---- weigh.c: hips brought over what carries a body (go.rs's `carried`)
/// Adds to how far its hips go over, a frame; false where they are over it already. `w`, `slow`: how tall and slow it is; `may`: how much they may go.
bool weigh_carried(Mem *m, const Figure *f, const Clip *own, Pose rest, float w, double slow, V2s over, size_t lead, Floats may, unsigned threads);

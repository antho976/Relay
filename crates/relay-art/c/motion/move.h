// How a body moves: what clips are made with. The C of src/rig's act (its limbs and its walk), elbow, feet, hand, palm, manner, taken, gaits,
// stride, turning, slip, stage, of acting's doll, stance and clear and of roam's ground, to the last bit.
//
// Everything works on whole poses, one a frame, each bone from the one it hangs on (rig/rig.h). A body is in metres, faces -Y, its left is +X.
// A walk is planned: each foot is put down on the ground first and the body carried over it, so that none slides.
//
//   Clip c = {.fps = 30.f, .looped = true, .frames = limb_still(&mem, f, 41)};
//   bool ok = walk_lay(&mem, f, &c, &walk, &help, &why);   // walk: a recipe's `RWalk`
//
// Memory: what is made lies in the `Mem` given; what a call needs for itself alone goes with the call.
// Calls that may fail answer false and tell why in words (`why`).
#pragma once
#include "mesh/bvh.h"
#include "mesh/winding.h"
#include "recipe/recipe.h"
#include "rig/motion.h"
#include "rig/rig.h"

#define PIf 3.14159265358979323846f
#define TAUf 6.28318530717958647693f
#define PId 3.14159265358979323846
#define TAUd 6.28318530717958647693
#define XWAY v3(1.f, 0.f, 0.f)
#define YWAY v3(0.f, 1.f, 0.f)
#define ZWAY v3(0.f, 0.f, 1.f)

static inline double clamp01(double x) { return within(x, 0., 1.); }
static inline float clamp01f(float x) { return withinf(x, 0.f, 1.f); }
static inline double soft01(double x) { return x * x * (3. - 2. * x); }                 // from 0 to 1, slow at both ends; `x` is in there already
static inline float soft01f(float x) { return x * x * (3.f - 2.f * x); }
static inline Quat turn_by(V3 about, float degrees) { return quat_axis(about, to_radians(degrees)); }
static inline V3 flat_on(V3 v, V3 n) { return sub(v, mul(n, dot(v, n))); }               // what of `v` lies across `n`
static inline double remd(double x, double n) { double r = fmod(x, n); return r < 0. ? r + fabs(n) : r; }
static inline int64_t remi(int64_t x, int64_t n) { int64_t r = x % n; return r < 0 ? r + n : r; }
static inline double fractd(double x) { return x - trunc(x); }
static inline float fractf(float x) { return x - truncf(x); }
static inline bool starts_with(const char *s, const char *with) { return !strncmp(s, with, strlen(with)); }
static inline bool same_quat(Quat a, Quat b) { return a.c[0] == b.c[0] && a.c[1] == b.c[1] && a.c[2] == b.c[2] && a.c[3] == b.c[3]; }

// ---- limb.c: one bone, one limb, and values told by keys
Trs limb_at(const Figure *f, Pose p, size_t j);                             // where one bone is: `rig_globals` of it alone
Quat limb_above(const Figure *f, Pose p, size_t j);                         // how the bone it hangs on is turned
void limb_global(const Figure *f, Pose p, size_t j, const Trs *to);         // a bone put where `to` says, in the figure's space
Poses limb_still(Mem *m, const Figure *f, size_t n);                        // n frames of its rest
Pose limb_copy(Mem *m, Pose p);
Poses limb_copies(Mem *m, Poses p);                                         // each a list of its own
size_t limb_find(Words plains, const char *name);                           // the first bone called so by its plain name, or NO_BONE
const char *limb_text(Mem *m, Text t);                                      // with a 0 at its end
bool limb_of(const Figure *f, size_t end, size_t out[3]);                   // the two bones above one and itself; false: there are not so many
/// Puts the end of a limb at `to`, its middle joint bent toward `pole` (NULL: as it bends now), the end turned as it was. `by`: how much of
/// the way; `soft`: the last share of its length that it gives out slowly.
void limb_bend(const Figure *f, Pose p, const size_t limb[3], V3 to, const V3 *pole, float by, float soft);
void limb_curl(const Figure *f, Pose p, Ats chain, V3 to, float by);        // a longer chain, its end first
void limb_turned(const Figure *f, Pose p, size_t j, Quat to, float by);
void limb_give(Pose rest, Pose p, size_t j, Quat q);                        // a turn about the axes of the body's rest on top of how it is turned; `rest`: its globals
bool limb_knee_back(const size_t limb[3], Pose rest);                       // whether it bends to the rear, as a dog's elbow does
/// `elbow.rs`: upper arm and forearm rolled so that the inside of the elbow is away from `pole`.
void limb_hinged(const Figure *f, Pose rest, Pose o, const size_t arm[3], V3 thumb, V3 pole);
/// A value along its keys: up to seven numbers, each going its own way.
typedef struct { double t; REase ease; float c[7]; } Key;
LIST(Key, Keys);
/// `round`: how long a loop is whose last key leads to its first; below 0 for none.
void limb_along(Keys k, size_t wide, double t, double round, float *out);
static inline float limb_along1(Keys k, double t, double round) { float o; limb_along(k, 1, t, round, &o); return o; }
static inline V3 limb_along3(Keys k, double t, double round) { V3 o; limb_along(k, 3, t, round, o.c); return o; }

// ---- manner.c
typedef struct {
    double long_; RRealOpt stand; double lift, bob, sway, twist, list, turn, roll, swing; RRealOpt narrow; double crouch, strike, push; RRealOpt lands;
    double toes, lean, hunch, tilt, nod, up, fore, out, fold, wrist, wander, look, fist, behind;
    bool has_arms; float arms[2][4]; bool palms; double load; bool before;
} Manner;
extern const Manner manner_NONE;
extern const char *const manner_STYLES[19];
Manner manner_of(Text word);
Manner manner_by(const RWalk *w, double long_);

// ---- taken.c: movement taken from people
enum { TAKEN_WIDE = 38, TAKEN_N = 32, AT_HIPS = 0, AT_PELVIS = 3, AT_CHEST = 6, AT_HEAD = 9, AT_SHOULDER = 12, AT_ARM = 16, AT_LEG = 30 };
typedef struct { float c[TAKEN_WIDE]; } TakenRow;
LIST(TakenRow, TakenRows);
typedef struct { char style[17], kind[17]; float pace, long_, stand, apart, toes, low, seconds; TakenRows at; } Cycle;
extern const char *const taken_CREDIT[2];
size_t taken_all(const Cycle **out);
const Cycle *taken_of(const char *style, const char *kind);
TakenRows taken_smooth(Mem *m, TakenRows at);
TakenRow taken_between(TakenRows at, double u);
bool taken_at_pace(Mem *m, const char *style, const char *kind, double pace, Cycle *out);
typedef struct { const Cycle *c; double from, long_, slow; TakenRow zero; } SwayOf;
SwayOf taken_sway(const char *style, float from, double long_, double slow);
TakenRow taken_sway_at(const SwayOf *s, double t);
void taken_owe(Mem *m, Clip *c, size_t which);                             // says whose recordings it goes by: 0 walks, runs and stands, 1 the sword
Words taken_owed(Mem *m, const Figure *f);

// ---- slip.c: lames that slide over one another
enum { OVER_W = 29, OVER_H = 9, UNDER_W = 19, UNDER_H = 12 };
typedef struct { size_t up, low; V3s over, pts; float give[2]; bool has_from; V3 from; } Lap;
LIST(Lap, Laps);
typedef struct { size_t i; V3 low, down; float far; } Tucked;
LIST(Tucked, Tuckeds);
typedef struct { const Lap *lap; Bvh tree; V3 about; float gap; Tuckeds tucked; } LapUnder;
LIST(LapUnder, LapUnders);
bool slip_new(Mem *m, const Lap *lap, V3 about, LapUnder *out);            // false: the two do not lie so at rest
V3s slip_beneath(Mem *m, V3s over, V3 from, V3s places);
float slip_lacks(const LapUnder *u, const Trs *now, const Trs *above, const Trs *rest_low, const Trs *rest_up);
void slip_settle(LapUnders laps, Pose g, Pose rest);

// ---- hand.c: a hand as it is made
enum { SLOTS = 16 };                                                        // what of a hand moves its skin: 0 the hand itself, then three to a digit
typedef struct { float c[5][5]; } Digits;                                   // how far each digit is bent, from the thumb out: hand.rs says which number is what
extern const Digits hand_LEAST, hand_MOST;
extern const char *const hand_DIGITS[5], *const hand_READY[12];
typedef struct {
    bool is;
    Ats joints;                 // from the knuckle out
    V3s at;                     // their places and the end of the last, from the wrist
    V3 flex;                    // about what it bends, toward the palm
    Ids skin[3], pad;           // its points, by the bone that has most of each; those that feel
    float thick, rest[5];
} Finger;
typedef struct { uint8_t slot; float by; } SlotBy;
typedef struct { V3 p, out; SlotBy by[4]; } HandPoint;
LIST(HandPoint, HandPoints);
typedef struct Hand {
    size_t side, joint;         // side: 0 left, 1 right
    Trs rest;
    V3 ahead, palm, thumb;
    float long_, wide, k;
    Finger digits[5];
    HandPoints skin;
    Tris tris;
    Ids inside;
    bool together;
} Hand;
typedef struct { Trs c[SLOTS]; } HandMoves;
bool hand_of(Mem *m, const Figure *f, const char *name, Ids but, Hand *out, const char **why);     // but: parts that are held, no skin of it
int hand_side(const char *name);                                            // 0 left, 1 right, -1 neither
/// Which slot of a hand each joint is, 255 for none.
Flags hand_slots(Mem *m, const Figure *f, size_t hand, const Finger digits[5]);
size_t hand_most(const HandPoint *p);                                       // which slot moves it most
bool hand_has_fingers(const Hand *h);
bool hand_straight(const Hand *h);
void hand_turns(const Hand *h, size_t digit, const float d[5], Quat out[3]);
HandMoves hand_moves(const Hand *h, const Digits *d);
V3 hand_point(const Hand *h, size_t i, const HandMoves *m);
bool hand_tip(const Hand *h, size_t digit, const HandMoves *m, V3 *at, V3 *feels);
void hand_onto(const Hand *h, const Figure *f, Pose rest, Pose p, const Digits *d, const float by[5]);     // the fingers of a frame, each by how much
bool hand_ready(const char *name, Digits *out);                             // a pose by its name
Digits hand_resting(Mem *m, const Figure *f);
Digits hand_mix(const Digits *a, const Digits *b, float x);
void hand_held_in(Digits *d);
/// Open skin as something with an outside.
typedef struct { Bvh tree; Flags rim; } Side;                               // rim: three a triangle
Side side_new(Mem *m, Tri3s tris);
Side side_hand(Mem *m, const Hand *h, const HandMoves *by, uint32_t slots, const Trs *to);   // a hand's in a pose: a bit for each slot of it; `to` NULL: from the wrist
bool side_over(const Side *s, V3 p, V3 d, float above, float most, float *out);
bool side_far(const Side *s, V3 p, float most, float *out);

// ---- palm.c: a hand's turn told by where its palm looks and its fingers point
bool palm_way(const char *word, bool fingers, bool left, D3 *out);
RHeld palm_eased(const RHeld *how, V3 arm);
bool palm_held(Mem *m, const Figure *f, Pose rest, const Trs *now, size_t j, const RHeld *how, Quat *out, const char **why);

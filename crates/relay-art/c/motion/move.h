// How a body moves: what clips are made with. The C of src/rig's act (its limbs and its walk), elbow, feet, hand, palm, manner, taken, gaits,
// stride, turning, slip, stage, of acting's doll, stance and clear and of roam's ground, to the last bit.
//
// Everything works on whole poses, one a frame, each bone from the one it hangs on (rig/rig.h). A body is in metres, faces -Y, its left is +X.
// A walk is planned: each foot is put down on the ground first and the body carried over it, so that none slides.
//
//   Clip c = {.fps = 30.f, .looped = true, .frames = member_still(&mem, f, 41)};
//   bool ok = tread_lay(&mem, f, &c, &walk, &help, &why);   // walk: a recipe's `RWalk`
//
// Memory: what is made lies in the `Mem` given; what a call needs for itself alone goes with the call.
// Calls that may fail answer false and tell why in words (`why`).
#pragma once
#include "mesh/bvh.h"
#include "mesh/sights.h"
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
/// One more on a list that another clip may have too: growing would take it away from under that one, so it becomes a new list first.
#define ADDED(m, list, ...) do { __auto_type a_ = &(list); __typeof__(*a_) all_ = {0}; SIZED(m, all_, a_->n); copy(all_.p, a_->p, a_->n * sizeof *all_.p); PUSH(m, all_, __VA_ARGS__); *a_ = all_; } while (0)
static inline int64_t rank64(double x) { int64_t b; memcpy(&b, &x, 8); return b ^ (int64_t)((uint64_t)(b >> 63) >> 1); }     // `total_cmp` as an order of whole numbers
static inline bool starts_with(const char *s, const char *with) { return !strncmp(s, with, strlen(with)); }
static inline bool same_quat(Quat a, Quat b) { return a.c[0] == b.c[0] && a.c[1] == b.c[1] && a.c[2] == b.c[2] && a.c[3] == b.c[3]; }

// ---- limb.c: one bone, one limb, and values told by keys
Trs member_at(const Figure *f, Pose p, size_t j);                             // where one bone is: `rig_globals` of it alone
Quat member_above(const Figure *f, Pose p, size_t j);                         // how the bone it hangs on is turned
void member_global(const Figure *f, Pose p, size_t j, const Trs *to);         // a bone put where `to` says, in the figure's space
Poses member_still(Mem *m, const Figure *f, size_t n);                        // n frames of its rest
Pose member_copy(Mem *m, Pose p);
Poses member_copies(Mem *m, Poses p);                                         // each a list of its own
FloatsList member_faces(Mem *m, FloatsList v);                                // the same of a clip's faces
/// A clip whose frames, faces and things are its own. `Clip b = *a` has a's: what is then done to b's is done to a's.
Clip member_clip(Mem *m, const Clip *c);
size_t member_find(Words plains, const char *name);                           // the first bone called so by its plain name, or NO_BONE
const char *member_text(Mem *m, Text t);                                      // with a 0 at its end
bool member_of(const Figure *f, size_t end, size_t out[3]);                   // the two bones above one and itself; false: there are not so many
/// Puts the end of a limb at `to`, its middle joint bent toward `pole` (NULL: as it bends now), the end turned as it was. `by`: how much of
/// the way; `soft`: the last share of its length that it gives out slowly.
void member_bend(const Figure *f, Pose p, const size_t limb[3], V3 to, const V3 *pole, float by, float soft);
void member_curl(const Figure *f, Pose p, Ats chain, V3 to, float by);        // a longer chain, its end first
void member_turned(const Figure *f, Pose p, size_t j, Quat to, float by);
void member_give(Pose rest, Pose p, size_t j, Quat q);                        // a turn about the axes of the body's rest on top of how it is turned; `rest`: its globals
bool member_knee_back(const size_t limb[3], Pose rest);                       // whether it bends to the rear, as a dog's elbow does
/// `elbow.rs`: upper arm and forearm rolled so that the inside of the elbow is away from `pole`.
void member_hinged(const Figure *f, Pose rest, Pose o, const size_t arm[3], V3 thumb, V3 pole);
/// A value along its keys: up to seven numbers, each going its own way.
typedef struct { double t; REase ease; float c[7]; } Key;
LIST(Key, Keys);
/// `round`: how long a loop is whose last key leads to its first; below 0 for none.
void member_along(Keys k, size_t wide, double t, double round, float *out);
static inline float limb_along1(Keys k, double t, double round) { float o; member_along(k, 1, t, round, &o); return o; }
static inline V3 limb_along3(Keys k, double t, double round) { V3 o; member_along(k, 3, t, round, o.c); return o; }

bool member_has(const char *name, const char *word);                          // whether a name has a word in it, in letters large or small; the word in small ones
#define LIMB_HAS(name, ...) member_has_any((name), (const char *const[]){__VA_ARGS__}, sizeof((const char *const[]){__VA_ARGS__}) / sizeof(char *))
bool member_has_any(const char *name, const char *const *words, size_t n);
const Ids *member_layer(const Mesh *m, const char *name);                     // a layer of whole numbers, or NULL
/// A place on a figure (motion::place): a bone's name, `bone+x,y,z` turned with it, `bone^x,y,z` in the world's axes. `g`, `rest`: globals.
bool member_place(Mem *m, const Figure *f, Pose g, Pose rest, const char *what, NearAsk near, V3 *out, const char **why);
bool member_target(Mem *m, const Figure *f, Pose rest, Pose pose, RRealSpots keys, double t, NearAsk near, V3 *out, const char **why);   // where a moving target is

/// What was done to a clip, for its `did`: an object of one key made of what is told, thing by thing.
LIST(JsonPair, JsonPairs);
void member_tell(Mem *m, JsonPairs *o, const char *key, Json is);
Json member_real(Mem *m, double x);                                           // as serde_json's `json!` has it: null for what is no number
Json member_real32(Mem *m, float x);
Json member_whole(Mem *m, uint64_t x);
static inline Json limb_said(const char *s) { return (Json){.kind = JSON_TEXT, .n = strlen(s), .text = s}; }
static inline Json limb_flag(bool is) { return (Json){.kind = is ? JSON_TRUE : JSON_FALSE}; }
static inline Json limb_object(JsonPairs o) { return (Json){.kind = JSON_OBJECT, .n = o.n, .pairs = o.p}; }
void member_did(Mem *m, Clip *c, const char *what, Json is);
static inline double limb_near(double x, double by) { return round(x * by) / by; }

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
typedef struct { const Lap *lap; Sights seen; V3 about; float gap; Tuckeds tucked; } LapUnder;
LIST(LapUnder, LapUnders);
bool slip_new(Mem *m, const Lap *lap, V3 about, LapUnder *out);            // false: the two do not lie so at rest
V3s slip_beneath(Mem *m, V3s over, V3 from, V3s places);
float slip_lacks(const LapUnder *u, const Trs *now, const Trs *above, const Trs *rest_low, const Trs *rest_up);
void slip_settle(LapUnders laps, Pose g, Pose rest);

// ---- hand.c: a hand as it is made
enum { SLOTS = 16 };                                                        // what of a hand moves its skin: 0 the hand itself, then three to a digit
typedef struct { float c[5][5]; } Digits;                                   // how far each digit is bent, from the thumb out: hand.rs says which number is what
extern const Digits fingers_LEAST, fingers_MOST;
extern const char *const fingers_DIGITS[5], *const fingers_READY[12];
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
bool fingers_of(Mem *m, const Figure *f, const char *name, Ids but, Hand *out, const char **why);     // but: parts that are held, no skin of it
int fingers_side(const char *name);                                            // 0 left, 1 right, -1 neither
/// Which slot of a hand each joint is, 255 for none.
Flags fingers_slots(Mem *m, const Figure *f, size_t hand, const Finger digits[5]);
size_t fingers_most(const HandPoint *p);                                       // which slot moves it most
bool fingers_has_fingers(const Hand *h);
bool fingers_straight(const Hand *h);
void fingers_turns(const Hand *h, size_t digit, const float d[5], Quat out[3]);
HandMoves fingers_moves(const Hand *h, const Digits *d);
V3 fingers_point(const Hand *h, size_t i, const HandMoves *m);
bool fingers_tip(const Hand *h, size_t digit, const HandMoves *m, V3 *at, V3 *feels);
void fingers_onto(const Hand *h, const Figure *f, Pose rest, Pose p, const Digits *d, const float by[5]);     // the fingers of a frame, each by how much
bool fingers_ready(const char *name, Digits *out);                             // a pose by its name
Digits fingers_resting(Mem *m, const Figure *f);
Digits fingers_mix(const Digits *a, const Digits *b, float x);
void fingers_held_in(Digits *d);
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

// ---- wall.c: a surface with an inside, or a sheet (src/cloth/hit.rs), and what stands round a body in a clip (stage.rs)
typedef struct { V3 c[7]; } Normals7;                                       // of a face, its three edges and its three corners
LIST(Normals7, Normals7s);
typedef struct { Bvh tree; Normals7s ways; bool closed; Winding *whole; } Wall;     // whole: by which all of it goes round a place
Wall wall_new(Mem *m, const Mesh *mesh);
/// The nearest place no further than `far`: how far, below zero inside, where, and the way out.
bool wall_look(const Wall *w, D3 p, float far, double *d, D3 *at, D3 *way);
typedef struct { const char *name; Mesh mesh; bool made; Wall wall; Bvh tree; V3 lo, hi; } StageThing;
LIST(const StageThing *, StageThings);
typedef struct Stage { bool floored; float floor; StageThings things; Ats loose; } Stage;      // loose: those carried about, from 1
extern const Stage stage_NONE;                                              // a floor at 0 and nothing on it
static inline const Stage *stage_of(const Clip *c) { return c->stage ? c->stage : &stage_NONE; }
typedef struct { float far; V3 out; size_t of; } Off;                       // of: 0 for the floor, then the things from 1
/// Adds a thing; none is added that has no points. `made`: a move stands there what it goes on.
void stage_put(Mem *m, Stage *s, const char *name, const Mesh *mesh, bool made);
/// All that stands there put elsewhere, the floor aside. `over`: as a mirror has it.
typedef struct { const void *of; V3 (*to)(const void *of, V3 p); } Elsewhere;
void stage_moved(Mem *m, Stage *s, Elsewhere to, bool over);
void stage_cut(Mem *m, Stage *s, V3 at, Elsewhere to);                      // what a move made and is stood on at `at`
Stage stage_copy(Mem *m, const Stage *s);                                   // lists of its own; the things are shared
void stage_give(Mem *m, Clip *c, const Stage *s);                           // the clip among these
const char *stage_name(const Stage *s, size_t of);
bool stage_from(const Stage *s, size_t of, V3 p, float most, Off *out);
bool stage_under(const Stage *s, size_t of, V3 p, float *high);
bool stage_off(const Stage *s, V3 p, float most, Off *out);

// ---- ground.c: ground that is no flat floor
Quat ground_tilt(float ahead, float left);
double ground_grade(const RWalk *w);
double ground_shorter(const RWalk *w);
void ground_bent(const RWalk *w, double out[3]);
RWalk ground_suits(RWalk o, const RWalk *w, double long_, bool trunk);
void ground_tips(double g, double *strike, double *push);
typedef struct { Quat tilt; bool scene; StageThings things; bool floored; float floor; } Land;
typedef struct { V3 at; Quat tilt; } Lay;
static inline Land ground_slope(D2 s) { return (Land){.tilt = ground_tilt((float)s.c[0], (float)s.c[1])}; }
bool ground_scene(Mem *m, const Stage *s, RTexts names, NearAsk near, Land *out, const char **why);
static inline bool ground_flat(const Land *g) { return !g->scene && same_quat(g->tilt, STILL); }
bool ground_high(const Land *g, float x, float y, float top, float *out);
Lay ground_lay(Mem *m, const Land *g, V3 at, Quat yaw, V3s sole, float near, float step, bool goes);
/// How far up from the ground a clip has it a point is (roam::ground::Height).
typedef struct { bool sloped, scene; Quat back; Land over; } Height;
Height ground_height(Mem *m, const Roamed *r, const Stage *s);
static inline bool ground_level(const Height *h) { return !h->sloped && !h->scene; }
V3 ground_flatten(const void *height, V3 p);                                // a `LevelAsk.flat`

// ---- foot.c: what of a foot touches the ground as it tips, and feet that slide put right
typedef struct { V3 at; bool toe; } SolePoint;
LIST(SolePoint, SolePoints);
typedef struct { SolePoints points; V3 toe; V2s rolled; float pitch; } Sole;
Sole sole_new(Mem *m, const Figure *f, Pose rest, size_t foot, size_t toe);
static inline double sole_worn(const Sole *s, double t) { return rig_worn(s->pitch, t); }
V3 sole_stands(const Sole *s);
V3s sole_under(Mem *m, const Sole *s, size_t n);
SolePoints sole_rim(Mem *m, const Sole *s);
V3s sole_tipped(Mem *m, const Sole *s, SolePoints rim, double t, double with);
float sole_clear(const Sole *s, double t, double with);
V2 sole_roll(const Sole *s, double t);
void sole_hold(Mem *m, const Figure *f, Clip *c, Stands stands, V3 way);
void sole_helpers(Mem *m, const Figure *f, Clip *c);                        // Unreal's helper bones put where what they stand for is
V3s sole_eased(Mem *m, V3s v, size_t wide);                                 // a way through a clip without its sway

// ---- gaits.c: walks that go another way than the body faces, and manners laid over a walk
typedef struct { float feet, hips, toes; bool back; } GaitWay;
GaitWay gait_way(double way);
static inline bool gait_ahead(const GaitWay *w) { return w->feet == 0.f && w->hips == 0.f && w->toes == 0.f && !w->back; }
V2 gait_place(const GaitWay *w, V3 home, float gone, float rolled);
static inline double gait_when(const GaitWay *w, double at, double stand) { return w->back ? remd(stand - at, 1.) : at; }
static inline Quat gait_toe_turn(const GaitWay *w) { return turn_by(ZWAY, w->toes); }
RWalk gait_suits(const RWalk *w, double long_, double heels, bool person);
/// A pose of standing so with nothing else (acting::play of a stance alone), for a walk that holds itself as one: written above this.
typedef struct { void *of; bool (*stand)(void *of, Mem *m, const Figure *f, const char *stance, Pose *out, const char **why); } StandAsk;
typedef struct { Ats spine, neck; size_t head, arms[2][4]; bool has_stance; Pose stance, at; } GaitBody;
bool gait_body(Mem *m, const Figure *f, const RWalk *w, StandAsk stand, GaitBody *out, const char **why);
void gait_lay(const GaitBody *b, const Figure *f, Pose p, const RWalk *w, double at, double through);
double gait_hips(const RWalk *w, double at, double long_, double turned[3]);        // how far down they are
bool gait_style(const RWalk *w, const char *word);
void gait_turn(const Figure *f, Pose p, size_t j, Quat q);                  // a bone turned about the figure's axes as it now is

// ---- what a hand is on (grip.rs, holds.rs): made by what takes hold (c/act), read by all that moves
typedef enum { GRIP_POWER, GRIP_PISTOL, GRIP_HOOK, GRIP_PINCH, GRIP_TRIPOD, GRIP_BALL, GRIP_FLAT } GripKind;
typedef struct { V3 at, ways[3]; float half[3]; bool whole; float long_, ends[2]; } GripShape;
typedef struct { bool is; float near, deep; } GripOff;
typedef struct {
    GripKind kind;
    Digits digits, open;        // open: as far as it is just before it closes
    Trs held;                   // from the thing's own space to the hand's, at rest, from the wrist
    GripShape shape;
    GripOff off[5];             // for each digit that is to touch: how far its nearest skin is off, and how deep any of it is in
} Grip;
typedef struct Hold {
    const Hand *hand;
    Digits digits;
    bool has_on;                // on: what it is on; `joint` the bone that hangs on, `follows`: it hangs on something else than this hand
    Grip grip; size_t joint; bool follows; const char *name;
    bool always;                // how much of it there is where a clip says nothing
} Hold;

// ---- doll.c: a body worked like a doll (acting/doll.rs): poses told in its own lengths, and scores of them
typedef struct { V3 ahead, thumb, palm, blade, edge, grip; bool has_long; float long_[2]; bool broad; } DollHand;
typedef struct {
    const Figure *f;
    Pose rest;
    size_t pelvis;
    Ats spine, neck;
    size_t legs[2][3], toes[2];
    bool has_arm[2]; size_t arms[2][3], clav[2];
    float size; double slow;
    float leg, thigh, arm, half;
    V3 mid;
    Sole soles[2];
    DollHand hands[2];
    size_t two;                 // the side of a weapon that both hands are on, or NO_BONE
    bool close;                 // and one hand is right by the other there, as on a sword and not on a pike
    float apart;                // how far, for a body of its size
    float beside[2], waist[2];
} Doll;
#define SIDE_OF(k) ((k) ? -1.f : 1.f)                                       // which way its left and its right are
/// Everything of a body at one moment but its feet; doll.rs says what each number is.
typedef struct { float hips[3], pelvis[3], chest[3], head[3], shoulder[2][2], arm[2][4], wrist[2][3], aim[2][5]; } DollSet;
typedef struct { double hips, pelvis, chest, head, shoulder, arm[2], wrist[2]; } Lag;
typedef struct { V3 at; float yaw; } DollBase;
typedef struct { float c[7]; } DollFoot;
typedef struct { Keys hips, pelvis, chest, head, yaw, shoulder[2], arm[2], wrist[2], foot[2], fingers[2][4], tumble; } Score;    // fingers: 26 numbers, seven a list
extern const DollSet doll_EASY;
extern const Lag doll_TOGETHER, doll_WHIP, doll_EASILY;
bool doll_new(Mem *m, const Figure *f, Doll *out, const char **why);
V2 doll_home(const Doll *d, int k);
bool doll_armed(const Doll *d, int k);
Quat doll_aimed(V3 blade, V3 edge);
void doll_aim(DollSet *s, int k, V3 blade, V3 edge);                       // told for the right hand
DollSet doll_mix(const DollSet *a, const DollSet *b, float x);
DollSet doll_before(const DollSet *a, const DollSet *b, float x);
DollSet doll_mirrored(const DollSet *s);
static inline Quat base_turn(const DollBase *b) { return turn_by(ZWAY, b->yaw); }
static inline V3 base_point(const DollBase *b, V3 p) { return add(b->at, quat_turn(base_turn(b), p)); }
static inline V3 base_own(const DollBase *b, V3 p) { return quat_turn(quat_inv(base_turn(b)), sub(p, b->at)); }
void score_put(Mem *m, Keys *k, double t, const float *v, size_t wide, REase e);
void score_set(Mem *m, Score *o, double t, const DollSet *s, const DollBase *b, const Doll *d, const Lag *lag, REase e);
void score_finger(Mem *m, Score *o, int k, double t, const Digits *d, float much);
void score_fingers(const Score *o, int k, double t, float out[26]);
static inline void score_step(Mem *m, Score *o, int k, double t, DollFoot v, REase e) { score_put(m, &o->foot[k], t, v.c, 7, e); }
static inline DollFoot score_foot(const Score *o, int k, double t) { DollFoot v; member_along(o->foot[k], 7, t, -1., v.c); return v; }
void score_at(const Score *o, double t, const Doll *d, DollSet *s, DollBase *b);
V3 doll_way(int k, float az, float el);                                    // the way of an arm told as outward and up
void doll_told(int k, V3 v, float out[2]);
void doll_pose(const Doll *d, const DollSet *s, const DollBase *b, const DollFoot feet[2], float tumble, Pose out);
void doll_over(const Doll *d, Pose o, const DollSet *s, const DollBase *b);
void doll_swung(const Doll *d, Pose o, int k, const float how[4], const float wrist[3], Quat round);
void doll_borne(const Doll *d, Pose o, V3 mid, Quat q, const float chest[3], float shoulder[2][2]);
void doll_gaze(const Doll *d, Pose o, Quat want);
void doll_arm(const Doll *d, Pose o, int k, const DollSet *s, Quat yaw);
V3 doll_pole(const Doll *d, int k, V3 way, float elbow, Quat yaw);
/// How a hand is to be turned once the way its forearm goes is known.
typedef struct { const void *of; Quat (*turn)(const void *of, V3 ahead); } Turning;
void doll_reach(const Doll *d, Pose o, int k, V3 to, V3 out, V3 fore, Turning q);      // out, fore: the way out of the elbow as each half of the arm has it
Quat doll_wrist(const Doll *d, int k, V3 ahead, V3 out, const float w[3]);
Quat doll_easy(const Doll *d, int k, V3 ahead, V3 out);
bool doll_fit(const Doll *d, int k, const DollSet *s, bool swing, const float *like, float wrist[3], float *elbow, float *off);
DollSet doll_resolved(const Doll *d, const DollSet *s);
void doll_ease(const Doll *d, int k, DollSet *s, const DollSet *like);      // `like`: NULL, or a pose just before or after
void doll_carry(const Doll *d, Pose p);
void doll_foot(const Doll *d, int k, const DollFoot *v, V3 *at, Quat *foot, Quat *toe);
float doll_short(const Doll *d, const DollSet *s, const DollBase *b, const DollFoot feet[2], const float rise[2]);
float doll_long(const Doll *d, int k);
DollFoot doll_air(const Doll *d, int k, V3 ankle, float tip, float yaw, float loose);
V3 doll_shoulder(const Doll *d, int k, const DollSet *s, const DollBase *b);

// ---- stance.c: how a body stands ready
typedef struct { const char *name; DollSet set; float feet[2][3]; const char *fingers[2]; bool aims[2]; } Stance;
extern const char *const stance_ALL[15];                                    // those of guns last: nobody stands so who holds none (show.c)
Stance stance_of(const char *name, const Doll *d, const char *style);
void stance_manner(DollSet *s, float feet[2][3], const char *style);

// ---- armed.c: how a gun lies to who holds it (`forge.hold(f, forge.gun(..))`: its bones hang under the socket grip_r, which lies as it does)
/// What a hand has: `own`: where it is at rest, `in`: that from the wrist, in the model's axes; `socket`: the bone it all hangs on, or NO_BONE; the rest are places of its own: muzzle to -Y, up +Z.
typedef struct { int k; size_t socket; Trs own, in; V3 muzzle, aim, butt; bool has_butt, is_long; } ArmedGun;
typedef enum { ARMED_READY, ARMED_AIM, ARMED_RUN } ArmedHow;
/// Where it is held: from the middle between the shoulders, metres of a person; its muzzle up, to the left, its top over to the left, in degrees; and
/// how much its end is in the shoulder instead.
typedef struct { V3 at; float pitch, yaw, roll, seat; } ArmedLie;
bool armed_of(const Doll *d, ArmedGun *out);
void armed_hands(const Doll *d, int k, ArmedGun *out);                        // the same of anything else in hand k, or of the empty hand: -Y goes where its blade goes, or the thumb, -Z where its edge does, or the fingers
ArmedLie armed_pose(const ArmedGun *a, ArmedHow how);
V3 armed_pocket(V3 joint, Quat chest, int k, float size);
Quat armed_turned(const ArmedLie *l, Quat yaw);
Trs armed_lies(const ArmedGun *a, const ArmedLie *l, V3 from, Quat yaw, V3 pocket, float size);
Trs armed_hand(const Trs *in, const Trs *thing);
bool armed_other(const Doll *d, const ArmedGun *a, const Trs *thing, const Pose *p, Trs *out);     // p: how its parts are moved, or NULL
void armed_set(const Doll *d, DollSet *s, const ArmedGun *a, const ArmedLie *l);

// ---- clear.c: hands kept out of the body, and wings.c: what a beast does by itself in every clip
/// How much of a hand may be moved at a frame; NULL `much`: all of it.
typedef struct { const void *of; float (*much)(const void *of, size_t side, size_t frame); } MuchAsk;
float clear_around(Tri3s tris, V3 p);                                      // the winding number of a skin round a point (motion::around)
bool clear_inside(Tri3s tris, V3 p);                                       // whether that is more than a half
bool clear_sunk(Mem *m, const Figure *f, Poses frames, size_t hand, bool arm, unsigned threads, float *far, size_t *when, size_t *bone);    // `arm`: not what it holds but its forearm
/// `swings`: all of the arm goes out to its side from the shoulder, as folded as it was, as one that swings as it walks does.
void clear_hands(Mem *m, const Figure *f, Poses frames, float fps, bool looped, const bool busy[2], bool swings, MuchAsk much, unsigned threads);
typedef struct { const void *of; float (*on)(const void *of, size_t frame); } OnAsk;
void clear_over(const Figure *f, Clip *c, const size_t line[3], size_t but, OnAsk on);      // but: a thing it may touch, or NO_BONE
typedef enum { WING_UPPER, WING_FORE, WING_FINGER, WING_TIP } WingPart;
typedef struct { size_t j; float side; WingPart part; Quat folded; } Wing;
LIST(Wing, Wings);
typedef struct { size_t j; float side; } Ear;
LIST(Ear, Ears);
typedef struct { Pose rest; size_t blades[2]; float under[2]; Ats spine, neck; size_t head; Ears ears; Ats tail; Wings wings; Ats arms; bool stiff; Ats trunk; } Gear;     // under: how long the leg under a blade is
Gear wings_new(Mem *m, const Figure *f);
void wings_fold(const Gear *g, const Figure *f, Pose p, float open);
void wings_ride(const Gear *g, const Figure *f, Pose p, float to[2][2]);
void wings_follow(const Gear *g, const Figure *f, Pose p, float beat, bool run, bool gallop, float dives);
bool wings_two(Mem *m, const Figure *f);                                    // whether a beast goes on two legs (acting::beast::two)

// ---- stride.c: a person's walk and run above and between its steps
double stride_pace(double speed, double long_);
double stride_far(double p, bool run);                                      // how far a cycle goes, in legs
typedef struct { double stand, lift, bob, sway; } StridePlain;
StridePlain stride_plain(double p, bool run);
double stride_fast(double p);
void stride_tips(double p, bool run, double out[2]);
float stride_fist(const RWalk *w, bool run, double long_);
double stride_behind(double p, bool run);
enum { AIR_N = 48 };
typedef struct { bool is; float at[AIR_N + 1][4], from, far; } Air;         // a foot in the air over one swing
void air_on_the_spot(const Air *a, double x, float out[4]);
float air_gone(const Air *a, double x);
/// One leg of a walk, and how all of it goes; act.rs says what each is.
typedef struct {
    size_t limb[3], toe;
    double phase; V3 home; Sole sole; double fold;
    bool has_digit; V3 digit; double lean[2];
    float long_, thigh; V3 hip; float toes;
    Air air;
} Leg;
LIST(Leg, Legs);
// ---- four.c: ways of going on four legs, by name
typedef enum { FOUR_WALK, FOUR_AMBLE, FOUR_PACE, FOUR_TROT, FOUR_CANTER, FOUR_GALLOP, FOUR_HOP, FOUR_LEAP, FOUR_CRAWL, FOUR_KNUCKLE, FOUR_GAITS } FourGait;
extern const char *const four_WORDS[FOUR_GAITS];
/// `when` each foot lands: hind left and right, fore left and right. `stand`: the share of a cycle it is down, `least_` at the least. Lift, bob and
/// sway in lengths of its legs; how far hock and wrist fold, degrees the hips turn, the body rolls and the head nods; how much its back bows and
/// rocks beside a horse's at a gallop; `once`: it is up once in a cycle, highest at `peak`, off the ground for `air` of it; `splay`: its knees go out.
typedef struct { FourGait is; double when[4], stand, least_, lift, bob, sway, fold[2], twist, roll, nod, wag, bow, rock, peak, air, stride; bool quick, leaps, once, splay; } FourWay;
bool four_word(Text said);
bool four_of(const Figure *f, const RWalk *w, double high, double stretched, FourWay *out, double *long_);       // false: it goes as its speed has it, as ever
typedef struct { Legs legs; bool person, run; double long_, stand, lift, bob, sway, speed, cycle, step, strike, push; GaitWay way; bool gallop; double heel, off; Quat tilt; double behind; bool named; FourWay four; } WalkSteps;
bool four_evened(const Clip *c, size_t j, const Flags *down, float from, int rounds);
void four_eased(Mem *m, const Figure *f, const Clip *c, const size_t bones[4], const Flags *down, int rounds);
void four_follow(const FourWay *w, const Gear *g, Pose p, double beat, double dives);
Air air_new(Mem *m, const WalkSteps *s, const Leg *l, double lift, const Cycle *seen);
bool stride_seen(Mem *m, const RWalk *w, bool run, double long_, Cycle *out);
typedef struct {
    RWalk w; Manner m; bool run; double fast, hill[3], heels, much, stand, bob, sway, long_, beside[2];
} StrideLaw;
typedef struct { Doll d; StrideLaw law; TakenRows more; bool has_stance; Stance stance, easy; } Stride;       // more: empty where nobody was recorded
bool stride_new(Mem *m, const Figure *f, const RWalk *w, const WalkSteps *s, Stride *out);
void stride_lay(const Stride *s, Pose p, double at, double through, float sink, float back);

// ---- tread.c: any number of legs, each put down on its beat and kept there while the body goes by
typedef struct { NearAsk near; StandAsk stand; unsigned threads; } WalkHelp;
typedef struct { size_t foot; double when; } Beat;
LIST(Beat, Beats);
typedef struct { V3 at; double tip, with; bool down; } FootAt;
bool tread_gait(Mem *m, const Figure *f, const RWalk *w, NearAsk near, Beats *legs, bool *run, double *long_, const char **why);
bool tread_stride(Mem *m, const Figure *f, const RWalk *w, NearAsk near, double *out, const char **why);
bool tread_steps(Mem *m, const Figure *f, Pose rest, const RWalk *w, double cycle, NearAsk near, WalkSteps *out, const char **why);
double tread_tip(const WalkSteps *s, double p, double strike, double push);
void tread_swung(double p, double strike, double push, double *tip, double *with);
float tread_round(const Leg *l, double long_, double p);
FootAt tread_foot(const WalkSteps *s, const Leg *l, double at);
bool tread_lay(Mem *m, const Figure *f, Clip *c, const RWalk *w, const WalkHelp *help, const char **why);

// ---- turning.c: steps round a curve or along a path, that start or stop, and turning on the spot
/// What the steps are to do. `turn`: degrees to its left through the whole clip, on the spot where it does not walk; `start`, `stop`: poses it
/// starts from and comes to, none for one that is walking already.
typedef struct { const RWalk *walk; double turn; Pose start, stop; const Land *ground; } TurnPlan;
bool turning_needed(const RWalk *w);                                        // whether the plain walk will not do
double turning_beats(const RWalk *w);                                       // how many cycles a clip is long, with its coming to rest
bool turning_length(D2s path, double *out, const char **why);
bool turning_standing(Mem *m, const Figure *f, const RWalk *w, const WalkHelp *help, Pose *out, const char **why);
bool turning_go(Mem *m, const Figure *f, Clip *c, const TurnPlan *plan, const WalkHelp *help, const char **why);
/// The way the trunk faces given to the root, smoothed; or, with `take_out`, taken out of the clip.
bool turning_heading(Mem *m, const Figure *f, Clip *c, bool take_out, const char **why);

// ---- loose.c: hands that hold nothing
/// What bodies with weight did to a clip, as far as movement asks (physics::bake::Baked): from when until when they fall and lie as they do. The
/// rest of it, what is heard and what broke, lies behind `more` and is its maker's.
struct Baked { bool has_from; float from[2]; const void *more; };
static inline bool baked_whole(const Clip *c) { return c->physics && c->physics->has_from && c->physics->from[0] == 0.f && c->physics->from[1] == 3.40282347e+38f; }
/// Hands no one gave a pose, `fist` of the way from hanging to shut, or to flat when it is below none. `late`: fingers come after the wrist.
void loose_lay(Mem *m, const Figure *f, Clip *c, Pose rest, float fist, bool late);

// ---- roamed.c: what a clip goes over and what bears it, cut, led on and turned about; and what is built to go on (roam/build.rs)
/// Something that is taken in a clip (grab::Prop): where it is each frame, from where the scene has it, and by which hands.
typedef struct { const Hold *by; float from, to; } PropHold;
LIST(PropHold, PropHolds);
typedef struct { size_t limb[3]; Floats by; } PropLed;                     // how much an arm is led to it, a frame
LIST(PropLed, PropLeds);
typedef struct Prop { const char *name; size_t thing; Pose at; PropHolds by; PropLeds led; } Prop;      // thing: of the scene, or NO_BONE for one that hangs on a bone
/// Times put elsewhere; false: there is none any more.
typedef struct { const void *of; bool (*when)(const void *of, const float in[2], float out[2]); } WhenAsk;
Roamed roamed_timed(Mem *m, const Roamed *r, WhenAsk when);
Roamed roamed_back(Mem *m, const Roamed *r, float long_);                   // backwards, in a clip so many seconds long
Roamed roamed_mirrored(Mem *m, const Roamed *r);
static inline float roamed_stands(const Clip *c) { const Stage *s = stage_of(c); return c->roam.has_stands ? c->roam.stands : s->floored ? s->floor : 0.f; }
void roamed_floor(Mem *m, const Figure *f, Clip *c, const Trs *base, Poses on, const Roamed *r);        // as much of its floor as a move leaves
void roamed_with(Mem *m, const Figure *f, Clip *c, const Clip *next, const Trs *put, float begin);
bool roamed_shown(Mem *m, const Figure *f, const Clip *c, Clip *out);       // the clip as a picture shows it; false: as it is
Mesh roamed_block(Mem *m, V3 lo, V3 hi);
Mesh roamed_bar(Mem *m, V3 a, V3 b, float r);
Mesh roamed_moved(Mem *m, const Mesh *mesh, Elsewhere to);
static inline V3 roamed_point(const void *trs, V3 p) { return trs_point(trs, p); }
Stands ground_stands(Mem *m, const Figure *f, const Clip *c, bool own, V3 *way);        // `motion_stands` over the clip's own ground
const char *member_num(Mem *m, double x);                                     // as `{}` writes a number

// ---- chance.c: numbers that look like chance and are the same every time, and slow waves of them (acting/mod.rs)
typedef struct { uint64_t at; } Chance;
Chance chance_new(uint64_t seed);
float chance_roll(Chance *d);
static inline float chance_within(Chance *d, float a, float b) { return a + (b - a) * chance_roll(d); }
typedef struct { float c[4][3]; } Waves;
Waves chance_waves(Chance *d, double long_, double slow, double fast);
float chance_wave(const Waves *w, float u);

// ---- polish.c: what makes a clip that is right look alive
typedef struct { const void *of; const Clip *(*get)(const void *of, Mem *m, const char *name, const char **why); } EarlierAsk;      // a clip made before
typedef struct { NearAsk near; EarlierAsk earlier; unsigned threads; } PolishHelp;
bool polish_apply(Mem *m, const Figure *f, Clip *c, const RPolish *p, const PolishHelp *help, const char **why);
/// The clip played again at other times: `at` of a time of the new gives one of the old, never back. Its events go with it.
typedef struct { const void *of; double (*at)(const void *of, double t); } AgainAsk;
void polish_again(Mem *m, Clip *c, double seconds, AgainAsk at);
#define OUT_OF_STEP "feet out of step"
bool polish_blend(Mem *m, const Figure *f, const Clip *a, const Clip *b, float much, float fps, bool looped, unsigned threads, Clip *out, const char **why);

// ---- settle.c: a pose changed as little as may be until what is asked of its skin holds
/// A joint that gives about up to three axes, each one number of the search.
typedef struct { size_t joint, from, n; V3 axes[3]; float ends[3][2]; } SettleGive;
LIST(SettleGive, SettleGives);
typedef struct { size_t give; float by; } SettleLed;
LIST(SettleLed, SettleLeds);
LIST(SettleLeds, SettleLedLists);
typedef struct { size_t bone; Ats fingers; } SettleHand;
typedef struct { size_t from, to; float thick[2]; } Flesh;
typedef struct {
    const Figure *f;
    size_t pelvis, n, head;
    SettleGives gives;
    SettleLedLists lead;        // for each bone, the joints that move it and how much of their turn it has
    Xfs rest_moves; Pose rest;
    float size;
    Floats ease;
    SettleHand hands[2]; size_t many;
    Flags need, finger;         // finger: of each number, whether it bends one
    Flesh flesh[6]; size_t thick;
} Settling;
typedef struct { size_t at; V3 to; } Pin;
/// One part at rest on a surface; settle.rs says what each number is.
typedef struct { size_t part, on; float by; Pin pins[3]; size_t many; float flat, less, high, grip; } SettleRest;
LIST(SettleRest, SettleRests);
typedef struct { size_t of; float by; } Much;
LIST(Much, Muches);
typedef struct { size_t bone; V3 at; Quat turn; float by; } Kept;
LIST(Kept, Kepts);
typedef struct { SettleRests rests; Ats near; float clear; Muches lift, beside; Kepts hold; } SettleAsk;
bool settle_new(Mem *m, const Figure *f, RestParts parts, Settling *out, const char **why);
void settle_pose(const Settling *j, Pose from, const float *x, Pose out);
Xfs settle_moves(Mem *m, const Settling *j, Pose globals);
V3 settle_flesh(const Settling *j, Pose globals, V3s at, V3 by);           // how far points of a hand are in the legs or the trunk, and the way out along the ground
void settle_least(const Settling *j, Pose from, float *x, RestParts parts, const Stage *stage, const SettleAsk *ask, const float *near, float hard, int steps);
float settle_looks(const RestPart *part, const Settling *j, Pose globals, V3 out);
float settle_flat(const RestPart *part, float looks);

// ---- touch.c: hands, knees, elbows, seat and feet put on what they rest on and kept there
typedef struct { size_t bone; Floats by; } TouchHeld;                       // a bone and how much each frame has it where an earlier step put it
LIST(TouchHeld, TouchHelds);
typedef struct { Words parts; float start, end, fade; TouchHelds held; } TouchAsk;     // parts: all of them when empty
/// One stay of a part on a surface, both frames in it; past a loop's end it goes on from its start.
typedef struct { size_t part, on, from, to; } Stay;
LIST(Stay, Stays);
typedef struct { bool is; float far; size_t of, at; V3 out; } Lowest;       // the nearest surface to a part, and the point of its skin that is
LIST(Lowest, Lowests);
LIST(V3s, V3Lists);
typedef struct { Lowests low; V3Lists at; } Lie;                        // how a body's parts lie to what is round them, a frame
LIST(Lie, Lies);
Lies touch_lie(Mem *m, const Settling *j, const Clip *c, RestParts parts, const Stage *stage, bool fine, unsigned threads);
Stays touch_stays(Mem *m, Lies lies, RestParts parts, const Stage *stage, float size, float fps, float loose, bool round);
bool touch_lay(Mem *m, const Figure *f, Clip *c, const TouchAsk *ask, unsigned threads, const char **why);
void touch_settle(Mem *m, Clip *c, const Settling *j, RestParts parts, const Stage *stage, Stays runs, const TouchAsk *ask, int times, unsigned threads);
RigFindings touch_wrong(Mem *m, const Figure *f, const Clip *c, unsigned threads);
LIST(V2s, V2Lists);
V2Lists touch_carriers(Mem *m, const Figure *f, const Clip *c, float near, unsigned threads);    // where hands, knees, a seat carry it, a frame; empty: only feet may
bool prop_busy(const Clip *c, Ats bones, size_t of, float t);               // whether a hand is busy with a thing of the scene (from 1) at a time (grab::busy)

// ---- watch.c: a clip judged as an animator's eye would, its timing in words, and what the game is told of it
/// What the checks share: the clip's poses, each joint in the figure's space. `walks`: its weight is meant to fall from foot to foot.
typedef struct { const Figure *f; const Clip *c; Pose rest; Poses frames; bool walks; NearAsk near; unsigned threads; } Seen;
static inline float seen_time(const Seen *s, size_t i) { return roundf((float)i / s->c->fps * 100.f) / 100.f; }
void gaze_say(Mem *m, RigFindings *out, const char *check, bool error, const char *said, const char *fix);
bool watch_tip(Mem *m, const Figure *f, size_t j, size_t *bone, V3 *at);    // the farthest point of what a hand holds; false when that is nothing long
void watch_all(Mem *m, const Seen *s, RigFindings *out);
bool watch_gripped(const Seen *s, const char *said);
void watch_arm(Mem *m, const Seen *s, RigFindings *out);
void watch_through(Mem *m, const Seen *s, RigFindings *out);
Events watch_events(Mem *m, const Figure *f, const Clip *c);
Floats watch_moments(Mem *m, const Figure *f, const Clip *c, size_t many);
Words watch_timing(Mem *m, const Figure *f, const Clip *c);

// ---- sense.c: what one would see watching it: weight, life, what is held, what was asked
typedef struct { bool is; float far, way[2]; } Leant;                       // how far the body's middle is past what carries it, and which way
LIST(Leant, Leants);
void sense_all(Mem *m, const Seen *s, RigFindings *out);
float sense_weight(Mem *m, const Figure *f, Pose rest, size_t joint);       // the share of a body's weight that is of this joint and what hangs on it
Leants sense_leans(Mem *m, const Figure *f, const Clip *c, Pose rest, unsigned threads);
typedef struct { size_t part, bone; } PartOn;
LIST(PartOn, PartOns);
PartOns sense_in_hand(Mem *m, const Figure *f);                             // the parts a hand holds, with their bones

// ---- meet.c: a clip's end led into its start, and the body's way given to its root
void meet_ends(Mem *m, Clip *c, double blend);                              // over its last `blend` seconds, played round from then on
bool meet_root(Mem *m, const Figure *f, Clip *c, const char **why);         // the body's way over the ground given to the root, without its sway
bool meet_in_place(Mem *m, const Figure *f, Clip *c, const char **why);     // the body kept over one spot

// ---- clean.c: motion capture put right
#define CLEAN_POOR_LOOP "the best loop"
bool clean_apply(Mem *m, const Figure *f, Clip *c, const RClean *how, unsigned threads, const char **why);

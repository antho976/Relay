// Things that move: a skeleton, the skin on it, and its clips. The C of src/rig/mod.rs, math.rs, skeleton.rs, moved.rs, helpers.rs, range.rs,
// parts.rs and pieces.rs, to the last bit; motion.h has what a clip is measured by, mount.h what is put on a body.
//
// A figure is in metres, Z up, facing -Y. Its bones stand as they stood when the skin was made, so no bind matrices are kept beside them,
// and a bone always comes after the one it hangs on. A clip is a whole pose a frame. Names end with a 0.
//
// Memory: what a call makes lies in the `Mem` it is given; an `out` list is used again from one call to the next, so a loop over frames asks
// for none after the first. A figure's lists are its own, but for what is behind a pointer to const: that may be shared by many.
// Calls that may fail answer false and tell why in words (`why`), which lie in the same `Mem`.
//
//   Pose g = {0}; rig_globals(&mem, f, clip.frames.p[i], &g);      // where each bone is
//   V3s at = rig_posed(&mem, f, clip.frames.p[i], (Floats){0}, threads);
#pragma once
#include "file/json.h"
#include "mesh/bvh.h"
#include "mesh/mesh.h"

#define NO_BONE SIZE_MAX

// ---- turns as x, y, z, w, and a bone's place as move, turn and size
typedef struct { float c[4]; } Quat;
typedef struct { V3 t; Quat r; V3 s; } Trs;
LIST(Quat, Quats);
LIST(Trs, Pose);                          // one a joint: each from the one it hangs on, or, as `globals`, all in the figure's space
LIST(Pose, Poses);
LIST(Xf, Xfs);
#define STILL ((Quat){{0.f, 0.f, 0.f, 1.f}})
#define TRS_HERE ((Trs){{{0.f, 0.f, 0.f}}, {{0.f, 0.f, 0.f, 1.f}}, {{1.f, 1.f, 1.f}}})

static inline float to_radians(float d) { return d * (3.14159265358979323846264338327950288f / 180.f); }
static inline float to_degrees(float r) { return r * 57.2957795130823208767981548141051703f; }
static inline double dto_radians(double d) { return d * (3.14159265358979323846264338327950288 / 180.); }
static inline double dto_degrees(double r) { return r * (180. / 3.14159265358979323846264338327950288); }
static inline float remf(float x, float n) { float r = fmodf(x, n); return r < 0.f ? r + fabsf(n) : r; }     // `rem_euclid`
static inline float signf(float x) { return x != x ? x : copysignf(1.f, x); }                                  // `signum`

static inline Quat quat_mul(Quat a, Quat b) {                       // `a` after `b`
    const float *p = a.c, *q = b.c;
    return (Quat){{p[3] * q[0] + p[0] * q[3] + p[1] * q[2] - p[2] * q[1], p[3] * q[1] - p[0] * q[2] + p[1] * q[3] + p[2] * q[0],
                   p[3] * q[2] + p[0] * q[1] - p[1] * q[0] + p[2] * q[3], p[3] * q[3] - p[0] * q[0] - p[1] * q[1] - p[2] * q[2]}};
}
static inline Quat quat_inv(Quat q) { return (Quat){{-q.c[0], -q.c[1], -q.c[2], q.c[3]}}; }
static inline float quat_dot(Quat a, Quat b) { return a.c[0] * b.c[0] + a.c[1] * b.c[1] + a.c[2] * b.c[2] + a.c[3] * b.c[3]; }
static inline Quat quat_norm(Quat q) {
    float l = sqrtf(quat_dot(q, q));
    return l > 1e-12f ? (Quat){{q.c[0] / l, q.c[1] / l, q.c[2] / l, q.c[3] / l}} : STILL;
}
static inline V3 quat_turn(Quat q, V3 v) {
    V3 u = v3(q.c[0], q.c[1], q.c[2]), t = mul(cross(u, v), 2.f);
    return add(add(v, mul(t, q.c[3])), cross(u, t));
}
Quat quat_axis(V3 a, float radians);
Quat quat_euler(D3 degrees);                                       // round X, then Y, then Z: a recipe's `rot`
Quat quat_slerp(Quat a, Quat b, float t);
Quat quat_between(V3 a, V3 b);                                     // the shortest turn from one direction to another
float quat_degrees(Quat q);                                        // how far it turns
static inline Quat quat_yaw(Quat q) { return quat_norm((Quat){{0.f, 0.f, q.c[2], q.c[3]}}); }    // how far it turns about up (`whole::yaw_of`)
V3 quat_leant(V3 a, V3 b, V3 v);                                   // `v` turned as `a` is to come to lie on `b`

static inline Trs trs_at(V3 t) { Trs o = TRS_HERE; o.t = t; return o; }
static inline V3 each_mul(V3 a, V3 b) { return v3(a.c[0] * b.c[0], a.c[1] * b.c[1], a.c[2] * b.c[2]); }
static inline Trs trs_then(const Trs *a, const Trs *inner) {       // `a`, then `inner` inside it
    return (Trs){add(a->t, quat_turn(a->r, each_mul(a->s, inner->t))), quat_norm(quat_mul(a->r, inner->r)), each_mul(a->s, inner->s)};
}
Trs trs_from(const Trs *a, const Trs *parent);                     // `a` as seen from `parent`
static inline V3 trs_point(const Trs *a, V3 p) { return add(a->t, quat_turn(a->r, each_mul(p, a->s))); }
Trs trs_mix(const Trs *a, const Trs *b, float t);
Xf trs_xf(const Trs *a);
Trs trs_of(const Xf *m);                                           // shear is lost, and a mirror goes into the size on X
Xf trs_invert(const Xf *m);                                        // the transform that undoes `m`

// ---- the figure
typedef struct { const char *name; size_t parent; Trs rest; } Joint;      // parent: always before it; NO_BONE for a root
LIST(Joint, Joints);
/// The bones that move a point and how much, most first; unused ones are bone 0 with 0.
enum { HANGS = 8 };
typedef struct { uint16_t bone; float by; } Share;
typedef struct { Share c[HANGS]; } Hang;
LIST(Share, Shares);
LIST(Hang, Hangs);
LIST(Shares, SharesList);
/// Points moved from where they are, by an amount a clip or the game sets.
typedef struct { uint32_t v; V3 by; } Move;
LIST(Move, MoveList);
typedef struct { const char *name; MoveList moves; } Morph;
LIST(Morph, Morphs);
LIST(const char *, Words);
LIST(Json, Jsons);
LIST(Floats, FloatsList);

// What parts written elsewhere put on a figure or into a clip: each has its struct in its own header, here it is only carried.
struct Stage; struct Baked; struct RExpect; struct Prop; struct Hold; struct Sway; struct Chain; struct Swung; struct SlideMore; struct Hung;
struct Arch; struct Girth; struct Groom; struct Bald; struct FallSaid; struct Maps; struct Tex;
LIST(struct RExpect, Expects);
LIST(struct Prop, Props);
LIST(const struct Hold *, Holds);
LIST(struct Sway, Sways);
LIST(struct Swung, Swungs);
/// A lame that goes with two bones by a share (harness::Slide); `more` is what lies under one another and what gives, harness.rs's own.
struct Slide { size_t joint, of[2]; float share; const struct SlideMore *more; };
LIST(struct Slide, Slides);
LIST(struct Hung, Hungs);
LIST(struct Arch, Arches);
LIST(const struct Groom *, Grooms);
LIST(struct FallSaid, FallSaids);

/// Something of note in a clip (acting::Event); `long_` below 0 for a moment, `bone` NULL for none.
typedef struct { const char *name; float t, long_; const char *bone; } Event;
LIST(Event, Events);
/// The ground a clip goes over where that is no flat floor, and what bears it where that is not its feet (roam::Roamed).
typedef enum { UNDER_NONE, UNDER_SLOPE, UNDER_SCENE } UnderIs;
typedef enum { BORNE_NONE, BORNE_HANDS, BORNE_WATER, BORNE_AIR, BORNE_BELLY } Borne;
typedef struct { float from, to; Borne by; } BorneTime;
LIST(BorneTime, BorneTimes);
typedef struct { size_t limb; float from, to; } GripTime;           // left hand, right hand, left foot, right foot
LIST(GripTime, GripTimes);
LIST(size_t, Ats);                        // places, NO_BONE for none
typedef struct {
    UnderIs under; float slope[2];
    V3 goes;                        // how far the game moves the body through a clip that stays on its spot
    BorneTimes borne;
    GripTimes grips;
    bool has_water, has_edge, has_stands, has_pit;
    float water, stands, pit; V3 edge;
    Ats away;                   // the bones of what it has on its back for a while
} Roamed;
/// How much each hand does something of the clip's own: a side, a frame.
typedef struct { size_t side; Floats by; } Free;
LIST(Free, Frees);

typedef struct {
    const char *name;
    float fps;
    bool looped, thin;              // thin: a file leaves out keys on the line between their neighbours
    Poses frames;
    Pose before;                    // the frame before its first where it was cut out of a loop; else empty
    FloatsList morphs;              // each morph's amount, a frame; empty when none moves
    Words notes;                    // what did not come out as the recipe asked
    Jsons did;                      // what was done to it that is worth a number
    Expects expects;
    const struct Stage *stage;      // what stands round it; NULL for a flat floor and nothing on it
    size_t things;                  // and how many things that is
    const struct Baked *physics;    // NULL: no body with weight moved it
    Frees free;
    V2s lap;
    Events events;
    V2s tossed;                     // seconds from and to in which it is not on its feet by intent
    Props props;
    Roamed roam;
    float held;                     // so many whole frames each pose stands still, as in a film shot by hand (look("clay")); 0: it moves on in each
} Clip;
LIST(Clip, Clips);

/// Materials and pictures as the file they came from has them.
typedef struct { const char *kind, *name; Bytes bytes; } FileImage;
LIST(FileImage, FileImages);
typedef struct { Jsons materials, textures, samplers; FileImages images; } FileLook;

/// What a bone does that another moves (`twist()`, helpers.rs).
typedef enum { HOW_HOLD, HOW_CARRY, HOW_HALF_CARRIED, HOW_HALF_HELD, HOW_HALF, HOW_KNUCKLE } DrivenHow;
typedef struct { size_t joint, of; V3 line; DrivenHow how; float share; V3 up; } Driven;    // share: of HOLD and CARRY; up: of HALF_HELD
LIST(Driven, Drivens);
/// A bone that goes as another does in every clip that does not turn it by its own name (c/open): the second head of a wolf. of: NO_BONE for none.
typedef struct { size_t joint, of; float large; } Echo;
LIST(Echo, Echoes);
/// What is worn that swings has bones of its own (swing::Chain): their names are what others ask for.
typedef struct { Words bones; const struct Chain *chain; } ChainOf;
LIST(ChainOf, ChainOfs);
/// One clip in a blend space.
typedef struct { const char *clip; double speed, direction; } Sample;
LIST(Sample, Samples);
typedef struct { const char *name; Samples of; } Blend;
LIST(Blend, Blends);
/// One clip of a set a game plays (`moves()`): what for, how fast and which way, what it comes out of and leads into (empty: it stays as it ends),
/// and where it aims, in degrees to its right and up.
typedef struct { const char *clip, *group, *from, *to; double speed, direction; bool aims; D2 aim; } SetMove;
LIST(SetMove, SetMoves);
typedef struct { const char *name, *kind; bool first; SetMoves of; } MoveSet;
LIST(MoveSet, MoveSets);
/// A part there is a finer make of, for its pictures: its number in the `part` layer, the slot of its material.
typedef struct { uint32_t part, slot; const Mesh *mesh; } FinePart;
LIST(FinePart, FineParts);

/// Where a face of one part was left out for good under another (its number from 1; UINT32_MAX: not known which), one of those close together.
typedef struct { uint32_t of, by; V3 at; } RigHid;
LIST(RigHid, RigHids);

/// A bone of a body from elsewhere that has our name now (retarget/): what its file calls it, the joint here it hangs on there, its place there.
typedef struct { const char *name; size_t up, was; } Guest;
LIST(Guest, Guests);
/// Another word for one of its bones: what its file calls it, or one of ours that it has not (`spine_04` of a back of three).
typedef struct { const char *said, *is; float along; } Alias;             // along: how far from `is` to the next one up it is
LIST(Alias, Aliases);

typedef struct Figure Figure;
struct Figure {
    const char *name;
    Joints joints;
    Mesh mesh;                      // triangles, with corner `normal` and `uv`, `color` where it has any; face `mat`
    Hangs skin;                     // one a point
    Words mats;
    Morphs morphs;
    bool close;         // its shapes are seen near: only the points that go are in a file, with how the light on them turns
    Clips clips;
    FileLook look;
    size_t loose;                   // points the file hung on no bone
    Words notes;
    const struct Tex *maps;         // its pictures, when the recipe paints it
    FallSaids cloth;
    Drivens driven;
    Echoes echo;
    const struct OpenMoved *moved;  // where skin was that is somewhere else since (open/), NULL: all is where it grew
    Slides slides; Hungs hung;      // bones of armour
    Words parts;                    // what was put on it, by its `part` layer
    Words named;
    Sways sways; ChainOfs chains; Swungs swung;
    Holds holds;
    float lift;
    Arches arches;
    float pitch, high, fluff;
    Blends blend;
    MoveSets sets;
    FineParts fine;
    Ids keeps; RigHids hid;
    Grooms grooms;
    Words hairy;
    const struct Bald *bald;
    const Figure *bare;             // its skin whole, with what clothes hide of it
    uint32_t dress, cut, sewn;
    const struct Girth *girth;
    float stoop;
    Guests guest;                   // one for each of its first joints; none for a body of our own
    Aliases also;
    const char *gait;               // the way of going of its own that it has on four legs, a word of motion/four.c; NULL: none
    bool backs;                     // some of its faces have a back of their own, a tenth of a millimetre behind them (look("lowpoly")): no engine draws the wrong one
    bool blocks;                    // of stiff pieces that only meet (look("voxel")): its joints gape as a toy's do
};

// ---- rig.c
Pose rig_rest(Mem *m, const Figure *f);
void rig_globals(Mem *m, const Joints *j, Pose pose, Pose *out);          // every joint in the figure's own space; `out` is no list that goes in
void rig_locals(Mem *m, const Joints *j, Pose g, Pose *out);              // the pose that puts every joint where `g` says
Pose rig_stands(Mem *m, const Figure *f);                                 // the globals of its rest
Pose rig_where(Mem *m, const Figure *f, Pose pose);                       // the globals of a pose, as a new list
/// Its bones as a mistake lists them: up to 24, no tips and halves, then "..".
const char *rig_bones_said(Mem *m, const Figure *f);
size_t rig_joint(const Figure *f, const char *name);                      // NO_BONE for none; a word of `also` does too
Clip *rig_clip(const Figure *f, const char *name);                        // NULL for none
static inline double rig_heels(const Figure *f) { return least((double)f->pitch / 35., 1.5); }      // 0 barefoot, 1 in heels of ten centimetres
/// Cut to the `most` that weigh most, adding up to 1; on joint 0 when nothing holds it. What is in `w` is put in another order.
Hang rig_hang_on(Shares w, size_t many);
static inline Hang rig_hang(Shares w) { return rig_hang_on(w, HANGS); }
static inline Hang rig_whole(size_t bone) { Hang h = {0}; h.c[0] = (Share){(uint16_t)bone, 1.f}; return h; }
/// Each joint's move of what hangs on it, from rest to a pose, and that of one point by them.
void rig_moves(Mem *m, const Figure *f, Pose pose, Xfs *out);
Xf rig_blend(Xfs by, const Hang *h);
V3 rig_there(Mem *m, const Figure *f, Pose pose, size_t v);
/// Where the skin's points are in a pose, with the morphs at `amounts` (which may be fewer than there are).
V3s rig_posed(Mem *m, const Figure *f, Pose pose, Floats amounts, unsigned threads);
V3s rig_points(Mem *m, const Figure *f, Pose pose, Ids some);
Mesh rig_posed_mesh(Mem *m, const Figure *f, Pose pose, Floats amounts, unsigned threads);
/// Which way the faces round points looked, and look once some have `moved` (one place a point; `is` 0 where it did not).
typedef struct { V3 was, now; } Lean;
LIST(Lean, Leans);
Leans rig_leans(Mem *m, const Figure *f, V3s moved, Flags is, Flags *leant);
V3s rig_smooth_normals(Mem *m, const Mesh *mesh);
/// What stands after the `^` of a place such as `hand_r^0,0,.15`. False: no three numbers.
bool rig_upright(const char *off, V3 *out);
bool rig_number(const char *text, size_t n, float *out);                  // what the Rust's `trim().parse()` takes for a number
/// How long hair is at a place of a beast's hide (beast::coat::Hide::long); `size`: how large the beast is.
typedef struct { const void *of; float (*long_)(const void *of, V3 p); float size; } CoatAsk;
/// Marks hands and feet as what is looked at closest; `coat` may be NULL.
void rig_close(Mem *m, const Figure *f, Mesh *mesh, const CoatAsk *coat);
/// Marks how much of what lies under plates is open to the outside.
void rig_seen(Mem *m, const Figure *f, Mesh *mesh, unsigned threads);
bool rig_under(const Figure *f, size_t j, size_t top);                    // whether `j` is `top` or hangs below it (motion::under)
const char *rig_quoted(Mem *m, const char *s);                             // as `{:?}` writes a text
const char *rig_num(Mem *m, float x);                                      // as `{}` writes a number
const char *rig_words(Mem *m, const char *how, ...) __attribute__((format(printf, 2, 3)));

// ---- a clip
static inline float clip_length(const Clip *c) { return (float)(c->frames.n ? c->frames.n - 1 : 0) / c->fps; }
bool clip_tossed(const Clip *c, size_t i);                                 // whether it rolls or falls at a frame
Borne clip_borne(const Clip *c, size_t i);
bool clip_leans(const Clip *c, size_t i);                                  // on something it pushes or pulls
void clip_at(Mem *m, const Clip *c, float time, Pose *out);                // the pose at a time, held past either end
bool clip_round(const Clip *c);                                            // whether it ends as it began
float clip_near(Mem *m, const Clip *c, float time, float off, Pose *out);  // the pose `off` seconds beside a time, and what time that is
/// The clip with its root where the game has it, for one that stays on its spot among things. False: it is `c` as it is.
bool clip_travelled(Mem *m, const Clip *c, Clip *out);

// ---- check.rs, what others ask of it
/// The other side's name for a bone that says its side; NULL for one that does not.
const char *rig_twin(Mem *m, const char *name);
bool rig_is_left(const char *name);
typedef struct { float far, along; } ToLine;
static inline ToLine to_segment(V3 p, V3 a, V3 b) {                         // how far from the line, and how far along it the nearest place is
    V3 ab = sub(b, a); float l = dot(ab, ab), t = l < 1e-12f ? 0.f : withinf(dot(sub(p, a), ab) / l, 0.f, 1.f);
    return (ToLine){len(sub(p, add(a, mul(ab, t)))), t};
}

// ---- skeleton.c
/// What a body is built like: 1 is as the template has it.
typedef struct { double height, legs, arms, width, head, neck, length; bool fingers; uint32_t tail; } Build;
/// A bone as where it is in the model, hung on a name (NULL: on none).
typedef struct { const char *name, *on; V3 at; } SkelBone;
LIST(SkelBone, SkelBones);
/// The name nearest to a misspelt one (starlib::nearest); NULL for none. `near` itself may be NULL.
typedef struct { void *of; const char *(*near)(void *of, const char *name, const char *const *names, size_t n); } NearAsk;
bool skel_hang(Mem *m, SkelBones bones, NearAsk near, Joints *out, const char **why);
bool skel_template(Mem *m, const char *kind, const Build *b, NearAsk near, SkelBones *out, const char **why);
double skel_tall(const char *kind);
extern const char *const skel_KINDS[4];

// ---- moved.c: a clip of one body on another
const char *moved_plain(Mem *m, const char *name);                         // a bone's name in Unreal's words with its side last
Words moved_plains(Mem *m, const Figure *f);
size_t moved_find(Words plains, const char *name);                          // the first of these, or NO_BONE
typedef struct { const char *theirs, *ours; } Pair2;
LIST(Pair2, Pair2s);
Ats moved_matched(Mem *m, const Figure *from, const Figure *to, Pair2s map);
bool moved_ahead(Mem *m, const Figure *f, V2 *out);                         // which way it faces on the ground
bool moved_swapped(Mem *m, const Figure *f);                                // whether the bones named left are on its right
float moved_facing(Mem *m, const Figure *from, const Figure *to);
bool moved_onto(Mem *m, const Figure *from, const Clip *clip, const Figure *to, float fps, Pair2s map, Clip *out, const char **why);
/// How a foot in one body's shoes is tipped when one in another's is tipped `t` (feet::shod), and what a pitch makes of it (feet::worn).
double rig_shod(double t, float from, float to);
double rig_worn(float pitch, double t);
typedef struct { size_t foot; V3s to; } Footing;
LIST(Footing, Footings);
Footings moved_footing(Mem *m, const Figure *from, const Clip *clip, const Figure *to, Pair2s map);

// ---- helpers.c
typedef struct { uint32_t count; bool bend, fingers; Ats at; } Twist;       // recipe::TwistRecipe; at: joints of any other name that get a half bone too
bool rig_add_helpers(Mem *m, Figure *f, Twist r, float lift, unsigned threads, const char **why);
void rig_drive(Mem *m, const Figure *f, Clip *c);                            // puts the helpers where the other bones want them, in the very frames `c` has
Trs rig_driven(const Driven *d, const Figure *f, Pose p);
typedef struct { size_t joint, of; float by; } Follows;
Follows rig_follows(const Driven *d);

// ---- range.c: a few poses past what most clips do, for what is worn to be tried in
Poses rig_poses(Mem *m, const Figure *f, bool feet);

// ---- parts.c: what of a body can rest on something
typedef enum { REST_FOOT, REST_KNEE, REST_HAND, REST_ELBOW, REST_SEAT, REST_BACK, REST_HEAD } RestKind;
typedef struct { V3 at; Hang on; } SkinAt;
LIST(SkinAt, SkinAts);
typedef struct { const char *name; RestKind kind; size_t bone; SkinAts skin; size_t can; SkinAts all; bool has_palm; V3 palm; } RestPart;
LIST(RestPart, RestParts);
RestParts rest_parts(Mem *m, const Figure *f);
/// Which joints were put in for what swings (swing::added).
Flags rig_added(Mem *m, const Figure *f);
bool rest_palm(Mem *m, const Figure *f, Pose rest, size_t hand, V3 *out);
V3s rest_at(Mem *m, SkinAts skin, Xfs by);
bool rest_is(const RestPart *p, const char *word);

// ---- pieces.c: what a figure is put together from
typedef struct { const char *check; bool error; const char *message, *fix; Words of; bool quiet; } RigFinding;         // quiet: told only to who asks (judge_bought)
LIST(RigFinding, RigFindings);
bool pieces_budget(Mem *m, const Figure *f, const char *class_, size_t budget, RigFinding *out);
RigFindings pieces_floating(Mem *m, const Figure *f, unsigned threads);
typedef struct { const char *name; Tri3s tris; V3 lo, hi; bool grown; Bvh tree; } Piece;
LIST(Piece, Pieces);
/// The parts of a mesh by their numbers, to ask which of them touch; and how far two are apart, no nearer told than `enough`.
Pieces pieces_new(Mem *m, const Mesh *mesh, Ids part, size_t n);
float pieces_gap(Mem *m, Pieces *p, size_t a, size_t b, float enough, unsigned threads);

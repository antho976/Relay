// What the files of shoe/ share.
#pragma once
#include <float.h>
#include <stdlib.h>
#include "human/map.h"
#include "shoe/shoe.h"
#include "tex/vec.h"

#define PI_ 3.14159265358979323846264338327950288f
#define TAU_ 6.28318530717958647692528676655900577f
#define ease fitted_ease
static inline float sq(float x) { return x * x; }
static inline size_t least_of(size_t a, size_t b) { return a < b ? a : b; }
static inline size_t most_of(size_t a, size_t b) { return a > b ? a : b; }
static inline size_t between(size_t x, size_t lo, size_t hi) { return x < lo ? lo : x > hi ? hi : x; }
/// How many of the first `n` are so, for a list whose others are not; of any other the one the Rust's `partition_point` comes to.
#define PARTED(n_, i, so) ({ size_t left_ = (n_), base_ = 0; \
    if (left_) { while (left_ > 1) { const size_t half_ = left_ / 2, i = base_ + half_; if (so) base_ = i; left_ -= half_; } const size_t i = base_; if (so) base_++; } base_; })
/// Words for a mistake, in `m`.
const char *shoe_say(Mem *m, const char *how, ...) __attribute__((format(printf, 2, 3)));

// ---- last.c
enum { TAB = 49 };
typedef struct { float t[TAB]; } Tab;                                    // a number along the foot, without corners
/// A foot and its leg as they are on the body, in axes of their own: x out to its side, y ahead from the back of the heel, z up from the floor.
typedef struct {
    V3 o, out, ahead;
    float k, long_;                                                      // its size against a foot of 26.5 cm, and how long it is
    V3 ankle, ball, knee;
    float wide[2];                                                       // half as wide as it is, at the heel and at the ball
    V2s top;                                                             // how high its upper side is, by the share of its length
    FittedLimb leg;                                                      // how far its skin is from the line up it, from `low` to the knee
    float low;
    bool higher; V3 hip; FittedLimb over;                                // the leg over the knee, where a boot goes that high
} Foot;
LIST(Foot, Feet);
bool shoe_foot(Mem *m, const Figure *f, Pose g, const size_t bones[3], Flags on, ShoeSkins skins, unsigned threads, Foot *out, const char **why);
void shoe_foot_up(Mem *m, Foot *f, V3 hip, float share, Flags on, ShoeSkins skins, unsigned threads);      // the leg on up from the knee
float shoe_foot_reach(const Foot *f, float z, float usual);              // further out than this from its line there is no leg at that height
static inline V3 foot_local(const Foot *f, V3 p) { const V3 d = sub(p, f->o); return v3(dot(d, f->out), dot(d, f->ahead), d.c[2]); }
static inline V3 foot_way(const Foot *f, V3 d) { return add(mul(f->out, d.c[0]), add(mul(f->ahead, d.c[1]), v3(0.f, 0.f, d.c[2]))); }
static inline V3 foot_world(const Foot *f, V3 p) { return add(f->o, foot_way(f, p)); }
static inline bool foot_flipped(const Foot *f) { return cross(f->out, f->ahead).c[2] < 0.f; }    // its axes are turned the other way round, as a right foot's are
Foot shoe_foot_other(const Foot *f);                                     // the same foot on the other side
bool shoe_foot_twin(const Foot *f, const Foot *o);                       // whether `o` is this one turned over
void shoe_foot_raise(Foot *f, float by);                                 // the floor is `by` lower: a sole goes under it
float shoe_foot_height(const Foot *f, float high);                       // how high a place on the leg is: 0 at the ankle, 1 at the knee, 2 at the hip
V3 shoe_foot_axis(const Foot *f, float z);                               // the line up the leg, at a height

/// How a shoe stands on a high heel.
typedef struct {
    ShoeShape shape;
    Arch arch;
    float floor, platform;                                               // how much lower the floor is than barefoot, and how thick what is under the ball is besides the sole
    bool covered;                                                        // its heel is of what the upper is of, and comes up to it
} Stand;
/// A shoe's measures for one foot, metres. block: its heel is a block of its own under a waist that is off the floor, else the sole is flat; ahead: how
/// far it goes on past the toes; toe: where its rounding begins between the ball and the tip, how sudden it is, and how full its upper side; taper: how
/// much narrower the outer and the inner side are at the tip; stand: it is made on the flat foot and bent by that.
typedef struct {
    ShoeCut cut;
    float sole, heel;
    bool block;
    float spring, ahead, toe[3], taper[2], lean, room[2], loose, slouch, welt;
    bool stitch;
    float lugs, draw;
    bool stands; Stand stand;
    float slim;
    bool laces;
    uint32_t straps;
    bool cap;
    float cuff, fine, thick;
} Design;
/// The smooth foot a shoe is made on. Where its surface is follows from one number at each place (`shoe_f`), below zero inside.
typedef struct {
    Foot foot;
    float y0, y1;                                                        // from the back of the heel to the tip of the toes, the shoe's own
    Tab out, inn, mid, high, seat;                                       // mid: its middle, which goes over to the big toe's side; seat: where the upper meets the sole
    float toe[3], room[2], loose, slouch, slim;
} Last;
Last shoe_last(Mem *m, const Foot *foot, const Design *d);
static inline float last_share(const Last *l, float y) { return (y - l->y0) / (l->y1 - l->y0); }
float shoe_seat(const Last *l, float y);                                 // how high the sole's upper side is there
float shoe_middle(const Last *l, float y, float z);                      // the middle of the foot's upper side, and higher up of the leg's front
float shoe_half(const Last *l, float y, float side);                     // how far out to a side it is at most there
float shoe_f(const Last *l, V3 p);                                       // how far a place is outside its surface, about; below zero inside
FittedSpot shoe_on(const Last *l, V3 p);                                 // the place on its surface near `p`, and the way out there
/// The outermost of its surface on a way from `o`, inside it, along `d`; `high`: how high that way goes by how far ahead it is, or NULL.
typedef struct { const void *of; float (*at)(const void *of, float y); } High;
V3 shoe_meet(const Last *l, V3 o, V3 d, const High *high, float most_);
V3s shoe_profile(Mem *m, const Last *l, bool back, float top);           // its outline from the side, up from the sole

// ---- arch.c
bool shoe_arch(Mem *m, const Foot *f, float drop, float spring, Arch *out, float *most_);    // false: the most its heel can be higher than its ball

// ---- sheet.c
/// A point of the sheet: on the last, the way out, and how high the leather stands there.
typedef struct { V3 p, n; float h; } Pt;
LIST(Pt, Pts);
typedef struct {
    Pts pts;
    Tris tris;
    FittedOfs of;
    Ids foot, top;                                                       // where it meets the sole, round from the toes by the outer side; and its top edge
    Flags held;                                                          // the points no later line may move
} Sheet;
/// Where its top edge is: how high in front, at the back, and how much lower at the sides.
typedef struct { float front, back, dip; } Top;
float shoe_top_at(const Top *t, float c);                                // its height `c` of the way from the back to the front
/// How far a place on the last is to one side of a line on it.
typedef struct { const void *of; float (*at)(const void *of, V3 p); } Side;
LIST(FittedSpots, SpotsList);
Sheet shoe_sheet(Mem *m, const Last *l, Top top, float fine, unsigned threads);
void shoe_sheet_hold(Mem *m, Sheet *s, const Last *l, Side g);           // points along the line where `g` is 0, that stay where they are
void shoe_sheet_piece(Mem *m, Sheet *s, const Last *l, Side g, float thick, const FittedOf *of);      // the part where `g` is above 0 stands higher
SpotsList shoe_sheet_line(Mem *m, const Sheet *s, Side g, float at);     // the lines on it where `g` is `at`
void shoe_sheet_onto(Mem *m, const Sheet *s, const Last *l, FittedBits *o, float thick, float deep, FittedOf edge, FittedOf lining);

// ---- sole.c
typedef struct { V3s at, out; } Outline;                                 // a closed line on the floor, and the way out at each of its points
LIST(V3s, Rows);
Outline shoe_outline(Mem *m, V3s at);
/// Each point of an outline `by` further out and as high as `z`, both said of its `y`.
#define ROW(e, by, z) ({ V3s row_ = {0}; SIZED(&own, row_, (e).at.n); \
    for (size_t at_no = 0; at_no < row_.n; at_no++) { const V3 p_ = AT((e).at, at_no); const float y = p_.c[1]; (void)y; const V3 q_ = add(p_, mul(AT((e).out, at_no), (by))); AT(row_, at_no) = v3(q_.c[0], q_.c[1], (z)); } row_; })
Ids shoe_walls(Mem *m, FittedBits *o, Rows rows, FittedOf of);           // rows of as many points, one under the other, seen from outside; the last's points
void shoe_shut(Mem *m, FittedBits *o, Ids r, FittedOf of);               // shuts a row of points below, by rungs across it
float shoe_under(const Last *l, const Design *d, float y);               // how high the sole's lower side is there, the heel aside
void shoe_sole(Mem *m, FittedBits *o, const Last *l, const Design *d, V3s line);
void shoe_bed(Mem *m, FittedBits *o, const Last *l, const Design *d, V3s line);
void shoe_tread(Mem *m, FittedBits *o, const Last *l, const Design *d, const Outline *e, float out, const High *base);

// ---- post.c
void shoe_thin(Mem *m, FittedBits *o, const Last *l, const Design *d, V3s line);
void shoe_post(Mem *m, FittedBits *o, const Last *l, const Design *d, V3s line);

// ---- details.c
FittedWay shoe_front(Mem *m, const Last *l, float to);                   // the middle of the front from the toes up, on over its top edge
float shoe_up(const Last *l, float share, float further);                // how high the front is `further` up than a share of the shoe's length
void shoe_laces(Mem *m, FittedBits *o, const Last *l, Top top, float y, float h);
float shoe_gap(const Last *l, V3 p);                                     // how wide the opening its laces shut is to a side
void shoe_cuff(Mem *m, FittedBits *o, const Last *l, Top top, const float ends[2], float long_, float base, bool stitch);
void shoe_tab(Mem *m, FittedBits *o, const Last *l, Top top, bool ahead, float h);
/// A strap round the last through a place in front and one behind: all round where `part` is NULL, else from one angle to another.
void shoe_strapped(Mem *m, FittedBits *o, const Last *l, V3 front, V3 back, const float part[2], float wide, float high, bool stitch);

// ---- sandal.c
bool shoe_sandal(Mem *m, FittedBits *o, const Last *l, const Design *d, float high, Feet feet, ShoeSkins skins, unsigned threads, const char **why);

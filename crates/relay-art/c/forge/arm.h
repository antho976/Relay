// What the files of forge/arm*.c have among themselves (src/forge/arms/): weapons with a haft, a string or a strap. Each is a table of what
// may be said of it and a maker that draws its moving parts and notes where hands hold it. A weapon stands up +Z and strikes or shoots to
// +X; the hand is at the origin.
#pragma once
#include "forge/in.h"

// ---- arm_body.c: patches over a grid of points, each corner laid out flat as it is made, whose turns are smooth within a patch and an
//      edge between two of different kinds, as a ground bevel meets a flat
typedef float ArmKind;
#define BY_ANGLE 0.f
#define ALL_HARD -1.f                                                       // every turn is an edge: a cut gem
#define SOFT(k) (1.f + (float)(k))                                          // smooth in itself, with an edge to any other number
/// How a patch is laid out: unrolled along its rows; as it is seen along the cross of two ways with room for an ornament, or with none.
typedef struct { enum { LAY_STRIP, LAY_PANEL, LAY_FLAT } is; V3 a, b; } ArmLay;
#define STRIPED ((ArmLay){.is = LAY_STRIP})
#define PANELLED(x, y) ((ArmLay){LAY_PANEL, x, y})
#define FLATLY(x, y) ((ArmLay){LAY_FLAT, x, y})
/// Triangles of one stuff on one moving part. `rub`: how worn what is made next is; `held`: how much a hand or the ground rubs it; `keen`: what
/// of it is ground bright, a stuff of its own.
typedef struct ArmBody ArmBody;
struct ArmBody { Mem *m; V3s pts; Tris tris; V3s say; Floats soft, wear, used; float strip, panel, rub, held; ArmBody *keen; };
ArmBody *arm_body(Mem *m);
ArmBody *arm_keen(ArmBody *o);                                              // made when there is none yet
/// A skin over rows of points that looks the way `out` says in the middle of each of its squares, row by row. `shut`: the last of each row is
/// joined to its first. As PATCH.
void arm_patch(ArmBody *o, Rows rows, bool shut, ArmKind kind, ArmLay lay, V3s out);
V3s arm_middles(Mem *m, Rows rows, bool shut);
#define PATCH(o, rows, shut, kind, lay, p, ...) do { Rows of_ = (rows); V3s way_ = arm_middles(m, of_, shut); for (size_t i_ = 0; i_ < way_.n; i_++) { V3 p = way_.p[i_]; (void)p; V3 to_ = (__VA_ARGS__); way_.p[i_] = to_; } arm_patch(o, of_, shut, kind, lay, way_); } while (0)
void arm_cap(ArmBody *o, V3s ring, V3 out, ArmKind kind);
void arm_turned(ArmBody *o, V3 at, V3 up, V3 side, V2s prof, size_t n, float flat, ArmKind kind);
/// A section carried along a line: `sections` one for each of its points, and `half` the one half way, which says which side is out. As SWEEP.
void arm_sweep(ArmBody *o, V3s line, V3 side, Faces2 sections, V2s half, ArmKind kind, bool ends);
#define SWEEP(o, line, side, k, kind, ends, ...) do { V3s line_ = (line); if (line_.n > 1) { Floats far_ = arm_far(m, line_); Faces2 all_ = {0}; V2s half_ = {0}; \
    for (size_t i_ = 0; i_ <= far_.n; i_++) { float k = i_ < far_.n ? far_.p[i_] : 0.5f; (void)k; V2s one_ = (__VA_ARGS__); if (i_ < far_.n) PUSH(m, all_, one_); else half_ = one_; } arm_sweep(o, line_, side, all_, half_, kind, ends); } } while (0)
Floats arm_far(Mem *m, V3s line);                                           // how far along each point is, 0 to 1
void arm_bar(ArmBody *o, V3s line, Floats r, float half, size_t n);         // `r` at each point, and half way; as ROD
#define ROD(o, line, many_, k, ...) do { V3s line_ = (line); Floats r_ = arm_far(m, line_); PUSH(m, r_, 0.5f); for (size_t i_ = 0; i_ < r_.n; i_++) { float k = r_.p[i_]; (void)k; float to_ = (__VA_ARGS__); r_.p[i_] = to_; } float half_ = r_.p[--r_.n]; arm_bar(o, line_, r_, half_, many_); } while (0)
void arm_dome(ArmBody *o, V3 at, V3 out, float r, float high, size_t n);
void arm_gem(ArmBody *o, V3 at, V3 out, V2 r, float high, bool cut);
/// All of another's, each of its points where the expression says; `over` if that turns it inside out.
void arm_put(ArmBody *o, const ArmBody *more, bool over);
ArmBody *arm_again(Mem *m, const ArmBody *o);                               // a copy, with what is ground of it
#define PUT_IN(o, more, over, p, ...) do { ArmBody *of_ = arm_again(m, more); for (ArmBody *k_ = of_; k_; k_ = k_->keen) for (size_t i_ = 0; i_ < k_->pts.n; i_++) { V3 p = k_->pts.p[i_]; V3 to_ = (__VA_ARGS__); k_->pts.p[i_] = to_; } arm_put(o, of_, over); } while (0)
void arm_take(ArmBody *o, const Loft *s);                                   // what the smith's other tools make
Mesh arm_skin(const ArmBody *o, unsigned threads);

#define ease eased
/// An outline whose corners are taken off, `w` of each side: a ridge as low as a beak's is no edge to what finds edges, and a narrow face along it
/// takes the light as one. Hard sides in its place are hard triangles, where a thing bends and tapers.
V2s arm_ridged(Mem *m, V2s p, float w);
static inline float mix(float a, float b, float t) { return a + (b - a) * t; }
static inline V2 mix2(V2 a, V2 b, float t) { return v2(mix(X(a), X(b), t), mix(Y(a), Y(b), t)); }
Floats arm_steps(Mem *m, float a, float b, size_t n);                       // from `a` to `b` in `n` steps
#define AFTER_FIRST(list) ({ __auto_type a1_ = (list); PART(a1_, 1, a1_.n); })
/// A smooth line through places in a plane, at 0 to 1 along it.
typedef struct { V2s at; Floats far; } ArmWay;
typedef struct { float t; V2 p; } ArmStop;
LIST(ArmStop, ArmStops);
ArmWay arm_way(Mem *m, V2s p);
ArmWay arm_way_line(Mem *m, V2s p);                                         // straight from place to place
ArmWay arm_way_by(Mem *m, ArmStops p);                                      // through places that are each at a share of its own
V2 arm_on(const ArmWay *w, float t);
#define WAY(...) arm_way(m, V2S(__VA_ARGS__))
#define STOPS(...) arm_way_by(m, THE(ArmStops, __VA_ARGS__))
/// A side of a plate: how broad its bevel is, and how thick (half) it is left where that ends.
typedef struct { bool is; float wide, left; } ArmSide;
#define SHARP(w) ((ArmSide){true, w, 0.00012f})                             // ground to an edge
#define EASED(w) ((ArmSide){true, w, -1.f})                                 // its corner taken off
#define NO_SIDE ((ArmSide){0})                                              // nothing is there to close
/// A flat thing of steel: a place (across, up) for each (u, v), as thick as `half` says, each of its four sides (u = 0, u = 1, v = 0, v = 1)
/// ground or eased. u goes from where it is held to its edge, v from its lower side to its upper. `room`: where along u an ornament may be;
/// `leaf`: that room is pointed at both ends, up to this share of the width; `kin`: two of the same number that meet are one smooth face.
typedef struct { V2 (*at)(const void *of, float u, float v); float (*half)(const void *of, float u, float v); const void *of; Floats us, vs; ArmSide sides[4]; bool has_room; V2 room; float leaf; int kin; } ArmPlate;
typedef struct { V3 (*f)(const void *of, V3 p); const void *of; } ArmTo;
void arm_plate(const ArmPlate *p, ArmBody *o, ArmTo to);
V2 arm_between(const ArmWay *held, const ArmWay *edge, const ArmWay *low, const ArmWay *top, float u, float v);

/// What a hand holds: a pole along z whose middle (none: the axis) and halves (across x, through y) go with the height. `round`: 1 an oval, less
/// than that flatter sides.
typedef struct { V2 (*f)(const void *of, float z); const void *of; } ArmLine;
typedef struct { ArmLine mid, half; float round; } Stem;
static inline V2 arm_mid(const Stem *s, float z) { return s->mid.f ? s->mid.f(s->mid.of, z) : v2(0.f, 0.f); }
static inline V2 arm_half(const Stem *s, float z) { return s->half.f(s->half.of, z); }
V3 stem_at(const Stem *s, float z, float a, float lift);
V3s stem_ring(Mem *m, const Stem *s, float z, float lift, size_t n);
void stem_drawn(const Stem *s, ArmBody *o, Floats zs, size_t n, Floats lift);    // `lift`: at each height, all round; as STEM
#define STEM(s, o, zs, many_, z, t, ...) do { Floats zs_ = (zs); size_t n_ = (many_); stem_drawn(s, o, zs_, n_, FLOATS(zs_.n * n_, i_, ({ float z = zs_.p[i_ / n_], t = ((float)(i_ % n_) + 0.5f) / (float)n_ * FTAU; (void)z; (void)t; (float)(__VA_ARGS__); }))); } while (0)
void stem_collar(const Stem *s, ArmBody *o, float z, V2s prof, size_t n, ArmKind kind);
void stem_lining(const Stem *s, ArmBody *o, float a, float b, float thick, size_t n);    // a thin skin that goes with it all the way
void stem_sleeve(const Stem *s, ArmBody *o, float a, float b, float thick, size_t n);
void stem_bead(const Stem *s, ArmBody *o, float z, float r, size_t n);
void stem_pearls(const Stem *s, ArmBody *o, float z, float r, size_t many);
void stem_wound(const Stem *s, ArmBody *o, V2 span, float pitch, size_t per, V2s section, float start, float way);
void stem_grip(const Stem *s, ArmBody *o, V2 span, Text how, float detail);
V2s arm_oval(Mem *m, float rx, float ry, float round, size_t n);
V2s arm_boxed(Mem *m, float x, float y, float c);
V3s arm_line(Mem *m, V3 a, V3 b, size_t n);

// ---- arm.c: a weapon being made
#define ROOT "weapon"                                                       // the body of it that does not move
typedef struct { const char *joint, *mat; ArmBody *b; } ArmPart;
LIST(ArmPart, ArmParts);
/// `bends`: stuffs bent by the bones nearest each point; `lies`: stuffs that are painted by where on them a place is, from where and which way.
typedef struct { Mem *m; ArmParts parts; ArmJoints joints; ArmPoints points; ArmMotions motions; ArmWords bends; ArmLiesAll lies; } ArmMake;
ArmBody *arm_of(ArmMake *o, const char *mat);
ArmBody *arm_of_joint(ArmMake *o, const char *joint, const char *mat);
void arm_joint(ArmMake *o, const char *name, const char *on, V3 at);
void arm_point(ArmMake *o, const char *name, const char *on, V3 at, V3 rot);
void arm_hands(ArmMake *o, bool two, float other);
float arm_n(const RArm *a, const char *name);
Text arm_w(const RArm *a, const char *name);
int arm_fine(const RArm *a);                                                // 0 plain, 1 fine, 2 ornate
size_t arm_many(const RArm *a, size_t n, size_t least);                     // so many of something round or along it, by how fine it is to be
float arm_d(const RArm *a);
/// `also`: up to a NULL, as the lists of words are.
typedef struct { const char *name; const char *also[4]; double nums[16]; const char *words[10]; } ArmSort;
typedef struct { const char *name; double lo, hi; } ArmNum;
typedef struct { const char *name; const char *const *of; } ArmWord;
typedef struct { const char *weapon; const ArmSort *sorts; ArmNum nums[16]; ArmWord words[10]; void (*make)(const RArm *a, ArmMake *o); } ArmTable;
extern const ArmTable arm_axe;
ArmMake arm_made(Mem *m, const RArm *a);

// ---- arm_haft.c: hafts, and what goes on them
extern const char *const arm_stuffs[], *const arm_wraps[];
/// A haft along z, the hand at the origin. `mid`: its middle, where it is not straight; `swell`: how much thicker it is there; `hold`: where it is
/// wound; `head`: from here up nothing is put on it; `dome`: how much of its top is rounded over.
typedef struct { float low, high, rx, ry; ArmLine mid; float (*swell)(const void *of, float z); const void *swell_of; Text stuff, wrap; V2s hold; float head, dome; } Haft;
Haft arm_haft(const RArm *a, float low, float high, float thick);
Stem haft_stem(const Haft *h);                                              // its surface, for what is put round it
void haft_draw(const Haft *h, const RArm *a, ArmMake *o);
void haft_foot(const Haft *h, const RArm *a, ArmMake *o, float spike);
V2s haft_knob(Mem *m, float r, float h);
void haft_set(ArmMake *o, const RArm *a, V3 at, V3 out, float r, float deep);
void haft_band(ArmBody *b, const Stem *s, float z, const RArm *a, int fine);
void haft_langets(ArmMake *o, const Stem *s, const RArm *a, float from, float to, float wide);
void haft_tassel(ArmMake *o, const Stem *s, const RArm *a, float z, float length);
void arm_spike(ArmBody *b, V3s line, V3 side, V2 r, float belly);

// ---- arm_pole.c: spears, halberds; and blades with a ridge down their middle, which daggers and arrows have too
/// A blade along a line of its own: at each share of its length the place of the ridge, how far it goes to its lower (left) and upper (right)
/// side, and half its thickness at the ridge. `level`: straight up from it, or square to its own line; `hollow`: how the flat goes from the ridge
/// to the bevel, 0 straight, 1 hollow; `back`: the left side is not ground but as thick as this share of the ridge.
typedef struct { V2 (*mid)(const void *of, float u); float (*left)(const void *of, float u), (*right)(const void *of, float u), (*thick)(const void *of, float u); const void *of; bool level, has_back, has_room; float ground, hollow, back; Floats us; V2 room; float leaf; int kin; } ArmLeaf;
void arm_leaf(const ArmLeaf *l, ArmBody *o, size_t across);
Floats arm_along(Mem *m, size_t n);                                         // stations from a root to a point, closer to its end
void arm_barbed(ArmBody *b, float x, float root, float top, float broad, float sweep, float thick, size_t n);
V3 arm_same(const void *of, V3 p);                                          // where it is
#define AS_IS ((ArmTo){arm_same, NULL})
/// The one of some rows whose first number is nearest to `x`, the first of two as near.
#define ROW_NEAR(rows, n, x) ({ size_t is_ = 0; for (size_t i_ = 1; i_ < (n); i_++) if (rank(fabsf((rows)[i_][0] - (x))) < rank(fabsf((rows)[is_][0] - (x)))) is_ = i_; is_; })
extern const ArmTable arm_mace, arm_hammer, arm_spear, arm_halberd, arm_dagger, arm_staff, arm_shield;
extern const char *const arm_tops[];

// ---- arm_bow.c: bows and arrows
extern const ArmTable arm_bow, arm_arrow, arm_crossbow;
typedef enum { NO_ARROW, BODKIN, BROADHEAD, BARBED, BLUNT, FIRE, BOLT } ArmArrow;
/// One whose nock is at the origin and that points up z, put where `to` says.
void arm_shaft(const RArm *a, ArmMake *o, const char *on, ArmArrow kind, float length, float r, float vane, ArmTo to);
/// Between two numbers, where what the expression says of `x` turns from true to false.
#define UNTIL(a, b, x, ...) ({ float a_ = (a), b_ = (b); for (int i_ = 0; i_ < 40; i_++) { float x = (a_ + b_) / 2.f; if (__VA_ARGS__) a_ = x; else b_ = x; } (a_ + b_) / 2.f; })

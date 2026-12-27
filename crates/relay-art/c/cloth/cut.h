// Cloth before, between and after its falls: src/cloth/ in C, to the last bit. Patterns laid flat, what they lie on, garments cut from a
// body, how much of their cloth is to spare, and what takes a cloth apart that went through itself. cloth.h has the fall itself.
//
// Lists that go in are read, those told as changed are changed in place; what comes out lies in the `Mem` given. Calls that may fail
// answer NULL when all is well and why in words else, as those of solid.h do.
#pragma once
#include "cloth/cloth.h"
#include "mesh/bvh.h"
#include "mesh/winding.h"
#include "rig/rig.h"
#include "recipe/recipe.h"

typedef const char *Why;                              // as in solid.h: NULL when nothing is wrong. Its other names clash with recipe.h's, so it is not included here
LIST(D2s, ClothLoops);
LIST(D3s, ClothRings);

LIST(Tie, ClothTies);
LIST(Bend, ClothBends);
LIST(Tether, ClothTethers);
typedef struct { D2 p[3]; } Flat3;                    // where a triangle's corners are on the flat cloth
typedef struct { double l[3]; } Side3;                // its sides' lengths: ab, bc, ca
LIST(Flat3, Flat3s);
LIST(Side3, Side3s);
/// A line of points a trim can follow; `name` is a constant's.
typedef struct { const char *name; Ids v; bool closed; } ClothLine;
LIST(ClothLine, ClothLines);
typedef struct { Edge e; double by; } ClothDrawn;     // extra length across a line, a share
LIST(ClothDrawn, ClothDrawns);

// ---- slack.c: where a garment has more cloth than the body needs just now
typedef struct { D3 at[3]; bool leg; } SlackLimb;
LIST(SlackLimb, SlackLimbs);
typedef struct { size_t on; double from[2], way[2], long_, bend, wide[2], high, lean; bool grows, fine; } Crease;
LIST(Crease, Creases);
typedef struct { SlackLimbs limbs; double ends[2]; bool has_trunk; double trunk[2], folds; uint32_t seed; bool apron; Creases creases; } ClothSlack;
ClothSlack *cloth_slack(Mem *m, const SlackLimbs *limbs, const double ends[2], const double *trunk, double folds, uint32_t seed, bool apron);
double cloth_heavy(double bend);
static inline bool cloth_slack_short(const ClothSlack *s) { return s->ends[0] >= 0.25 && s->ends[0] < 0.8; }
static inline bool cloth_slack_cut(const ClothSlack *s) { return s->limbs.n > 0; }
D3 cloth_slack_pull(const ClothSlack *s, D3 p, bool arm);
double cloth_slack_stands(const ClothSlack *s, D3 p, double heavy, bool arm, bool fine);
double cloth_slack_side(const ClothSlack *s, D3 a, D3 b, bool arm);

// ---- pattern.c
struct ClothRide;
/// Cut and laid, not yet a body: triangles, and where each corner is on the flat cloth.
typedef struct {
    D3s at; Tris tris; Flat3s flat;
    bool sided; Side3s sides;                         // each triangle's sides when they are not the flat's
    Ids held;
    bool aired; double air;
    bool woven;                                       // threads run along the flat's axes, so it gives on the slant
    ClothLines lines;
    ClothDrawns drawn;
    Ids arms;                                         // the points of a garment's sleeves
    const ClothSlack *slack;                          // NULL: none
    const struct ClothRide *ride;                     // what folded cloth goes along with as it moves; NULL: nothing
    D2s faces;                                        // the middle of each pressed pleat's own face at the hem, on the flat cloth
} ClothPattern;
/// Cloth as the solver takes it.
typedef struct {
    D3s at; Tris tris; ClothTies ties; ClothBends bends; Reals mass; Flags held; Edges seams; bool blown; double air; ClothTethers tethers; D3s pull; double step;
} ClothSewn;
Side3 cloth_sides(const ClothPattern *p, size_t t);
ClothSewn cloth_body(Mem *m, const ClothPattern *p, const RFabric *f, double step, double extra);
void cloth_rumple(ClothPattern *p, double by, uint64_t seed);
void cloth_uneven(Mem *m, ClothPattern *p, double by);
Why cloth_too_large(Mem *m, double w, double h, double step);
ClothPattern cloth_rect(Mem *m, double w, double h, double step, size_t n[2]);
/// The first `n` points are the outline's.
Why cloth_outline(Mem *m, D2s outer, const D2s *holes, size_t many, double step, ClothPattern *out, size_t *n);
ClothPattern cloth_pillow(Mem *m, double w, double h, double step, double fill, double pucker);
Why cloth_cushion(Mem *m, double w, double d, double h, double r, double step, double fill, double pucker, ClothPattern *out);
ClothPattern cloth_curtain(Mem *m, double w, double h, double span, uint32_t folds, double step, uint64_t seed);
double cloth_volume(D3s x, Tris tris);

// ---- wall.c: what cloth lies on
typedef struct ClothWall ClothWall;
ClothWall *cloth_wall(Mem *m, const Mesh *mesh, unsigned threads);
/// The part `near` of `mesh` that is in reach: what has an inside still has it, though its far side is left out.
ClothWall *cloth_wall_part(Mem *m, const Mesh *near, const Mesh *mesh, unsigned threads);
bool cloth_shut(Mem *m, const Mesh *mesh, unsigned threads);
/// Asked from many threads at once.
bool cloth_wall_look(const ClothWall *w, D3 p, float far, double *d, D3 *at, D3 *way);
bool cloth_wall_ray(const ClothWall *w, D3 p, D3 d, double far, double *t, D3 *way);
bool cloth_wall_between(const ClothWall *w, D3 a, D3 b);
Box3 cloth_wall_box(const ClothWall *w);
Tri3s cloth_wall_tris(const ClothWall *w);            // its triangles; the corners of them are its points
bool cloth_wall_closed(const ClothWall *w);
ClothRings *cloth_wall_ends(ClothWall *w);                 // where the body it is ends open: the edges there, set by whoever knows
typedef struct { ClothWall *const *p; size_t n; } ClothWalls;

// ---- fit.c: how a garment is cut
typedef struct { D3 line[3]; double from, to; D3s mid; Reals wide; bool parted; double apart; } FitLimb;
LIST(FitLimb, FitLimbs);
typedef struct { double x, top; } LegsBetween;
typedef struct { D3 at, down, over; double long_; } Armhole;
LIST(Armhole, Armholes);
typedef struct { bool has_legs; LegsBetween legs; Armholes arms; } ClothGaps;
typedef struct { RClothFit fit; FitLimbs limbs; bool has_top; double top; ClothLoops rows; double low, step, ends[2]; } ClothCutting;
typedef struct { D3 p[3]; } Limb3;
LIST(Limb3, Limb3s);
typedef struct { Limb3s arms, legs; double sleeve, leg; bool has_top; double top, low; D3s skin, trunk; } FitMeasure;
extern const struct ClothFitNamed { const char *name; RClothFit fit; } cloth_FITS[5];
double cloth_along(const D3 l[3], D3 p, D3 *at);
bool cloth_between(const D3 hips[2], Tri3s faces, LegsBetween *out);
double cloth_slot(const LegsBetween *b, D3 p);
void cloth_clear(const LegsBetween *b, V3s at);
bool cloth_across(const LegsBetween *b, const Tri3 *t);
Mesh cloth_slit(Mem *m, const LegsBetween *b, const Mesh *mesh, Ids worn);
void cloth_side(const LegsBetween *b, D3 *p, double was, double least_);
bool cloth_armhole(const D3 arm[3], double (*off)(void *of, D3 p), void *of, double low, Armhole *out);
double cloth_gaps_open(const ClothGaps *g, D3 p, double d, double ease, double step);
double cloth_gaps_loose(const ClothGaps *g, D3 p);
ClothCutting cloth_cutting(Mem *m, const RClothFit *fit, const FitMeasure *of, double step);
Armholes cloth_armholes(Mem *m, const ClothCutting *c, Limb3s arms, double (*off)(void *of, D3 p), void *of);
ClothSlack *cloth_cutting_slack(Mem *m, const ClothCutting *c, double folds);
double cloth_room(const ClothCutting *c, D3 p);
double cloth_off(const ClothCutting *c, D3 p);
double cloth_from_loop(D2 p, D2s l);
D2s cloth_hull(Mem *m, D2s p);                        // of a copy of `p`, turning left

// ---- close.c: the sides of its layers a cloth that has fallen came to lie on
typedef struct ClothLayers ClothLayers;
ClothLayers *cloth_layers(Mem *m, D3s at, Tris tris, double apart, double step, unsigned threads);
void cloth_layers_anew(ClothLayers *l, D3s x);
/// Moves what has come too near, or through, back to its own side. How many did.
size_t cloth_layers_part(ClothLayers *l, D3s x, Flags held);

// ---- untangle.c
Flags cloth_crossed(Mem *m, V3s at, Tris tris, unsigned threads);
float cloth_through(Mem *m, V3s at, Tris tris, unsigned threads);
typedef struct ClothKept ClothKept;
ClothKept *cloth_kept(Mem *m, D3s x, Tris tris, double apart, double step, unsigned threads);
bool cloth_kept_hold(ClothKept *k, D3s x);
bool cloth_kept_part(ClothKept *k, D3s x, size_t turns);
/// What of the rules of a fall is needed besides the cloth.
typedef struct { ClothWalls walls; bool floored; double floor, gap, least, apart; unsigned threads; } ClothOn;
size_t cloth_untangle(ClothSewn *b, const ClothOn *r, size_t was);

// ---- what of others' parts is asked while a cloth is laid. `of` is the asker's own.
typedef struct {
    void *of;
    /// Where a place said in words ("spine_05:0.4", "head+0,0,.1") is on a body whose bones stand at `g`: src/rig/plate.rs's `place`.
    Why (*place)(void *of, Mem *m, const Figure *f, Pose g, Text said, V3 *out);
    /// The same as a garment's cut says it: src/rig/motion.rs's `place`.
    Why (*spot)(void *of, Mem *m, const Figure *f, Pose g, Text said, V3 *out);
    NearAsk near;                                     // the name nearest to a misspelt one
    unsigned threads;
} ClothAsk;

// ---- hang.c: cloth hung from a line of places on a body, and a ring of it round a neck
Why cloth_hung(Mem *m, const RHang *h, const Figure *body, ClothWalls walls, double step, double gap, const ClothAsk *ask, ClothPattern *out);
Why cloth_scarf(Mem *m, const RScarf *s, const Figure *body, ClothWalls walls, double step, double gap, uint64_t seed, const ClothAsk *ask, ClothPattern *out);

// ---- wear.c: garments cut from the body they are worn on
typedef struct { const char *name, *fabric; double sleeve, leg, neck, ease, wide, long_, skirt, open; bool low, over; const char *fit; double room; } ClothKind;     // skirt, open: below 0 for none
extern const ClothKind cloth_KINDS[15];
extern const char *const cloth_EDGES[5];
const ClothKind *cloth_kind(Text name);                // NULL for none
/// The foot of a body's neck and of its head, by its bones' plain names. False: it has no bones for either.
bool cloth_throat(Words names, Pose g, D3 *neck, D3 *head);
Flags cloth_arm_bones(Mem *m, const Figure *f, Words names);      // which bones are an arm's, from the shoulder on
/// How low the hem of what hangs as a skirt does is meant to be. False for anything else.
bool cloth_hem_of(Mem *m, const RWear *w, const Figure *body, const ClothAsk *ask, double *out);
/// A body that ends open, at the neck or a wrist, closed there, and the edges it ended at.
Mesh cloth_ended(Mem *m, const Mesh *mesh, ClothRings *rims, unsigned threads);
/// What a garment lies on: `laid` is the figure with what it wears pressed flat (NULL: it is worn on no figure), `whole` its shape's mesh.
Mesh cloth_worn_on(Mem *m, const RWear *w, const Figure *laid, const Mesh *whole, unsigned threads);
/// What a body is to the cloth on it: one skin round all of it. `within` (two corners of a box) and `legs` may be NULL.
Why cloth_wrapped(Mem *m, const Mesh *mesh, double over, const D3 *within, const LegsBetween *legs, unsigned threads, Mesh *out);
/// The garment cut and laid: `body` as `laid` above, `legs` what is kept free between its legs (NULL: nothing), `wall` what it lies on.
Why cloth_shell(Mem *m, const RWear *w, const Figure *body, const LegsBetween *legs, ClothWall *wall, double step, double gap, uint32_t seed, const ClothAsk *ask, ClothPattern *out);
/// How long each side of a garment's triangles is cut. `slack` may be NULL; `arms`: its sleeves' points.
Side3s cloth_cut_sides(Mem *m, D3s at, Tris tris, Flat3s flat, const RWear *w, double least_, const ClothSlack *slack, Ids arms);

// ---- worn.c: what is laid on a body and tied or thrown round it; `body` as `laid` above
Why cloth_worn(Mem *m, const RWear *w, const Figure *body, const ClothWall *wall, double step, double gap, uint32_t seed, unsigned threads, ClothPattern *out);
Side3s cloth_worn_sides(Mem *m, bool shawl, const ClothPattern *p);

// ---- vee.c
/// The front of a coat that has fallen cut away to a V, from beside the neck down to its first button.
void cloth_vee(Mem *m, ClothPattern *p);

// ---- lay.c: a cloth cut and laid, let fall and touched up
/// What a cloth falls on, made by whoever knows how, and what of the bodies under it is asked. `n` meshes, one for each of the recipe's
/// `on`, and of each: 0 what is no figure, 1 a figure, 2 a figure with plates.
typedef struct {
    const RClothFall *f;
    const Mesh *on; const uint8_t *worn; size_t n;
    const Figure *body;       // what is hung or wound: the figure it is on; a garment: the figure it is cut on, what it wears pressed flat (src/rig/press.rs). NULL: none
    const Mesh *whole;        // a garment: the mesh of what it is worn on
    const LegsBetween *legs;  // a garment: what is kept free between two legs (wear.rs's `legs_of`: cloth_between of the bare body). NULL: nothing
    ClothAsk ask;
    bool (*go_on)(void *of);  // of `ask.of`; false: whoever asked no longer waits. NULL: always
} ClothFalls;
typedef struct { const char *message, *fix; bool bad; } ClothFinding;
LIST(ClothFinding, ClothFindings);
typedef struct { size_t points; double seconds; bool settled; double speed_mm, stretch, inside_mm; size_t crossings; ClothFindings findings; } ClothSaid;
typedef struct { ClothPattern pattern; ClothSaid said; } ClothFallen;
/// What of a garment's fall lies under and in reach.
Why cloth_cut(Mem *m, const ClothFalls *o, ClothWalls walls, ClothPattern *out);
Why cloth_fallen(Mem *m, const ClothFalls *o, ClothFallen *out);
/// Where a cloth passes through itself.
D3s cloth_crossings(Mem *m, D3s x, Tris tris, double step, unsigned threads);
const char *cloth_line_names(Mem *m, const ClothPattern *p);

// ---- touch.c: the last touches of one that has fallen
typedef struct { ClothOn on; double friction, gravity; D3 wind; double air, time, from, rate, easy; } ClothRule;
bool cloth_freed(ClothSewn *b, const ClothOn *r);
void cloth_gone(D3s at, D3s was, Apart *own, size_t times);
void cloth_out_of(ClothSewn *b, const ClothOn *r, double gap, double least_);
void cloth_fair(D3s at, const ClothPattern *p, Flags held, size_t times, Apart *own);
void cloth_folded(ClothSewn *b, const ClothSlack *s, Ids arms, double bend);
D3s cloth_even(Mem *m, const ClothSewn *b, double by, Flags free_);
double cloth_inside(const ClothSewn *b, D3s x, const ClothOn *r, D3 *where);

// ---- tuck.c: a garment that goes in under another
/// `at`: the points of the fallen garment pressed under what is over it, `under`: which of them that is over. Where all are then; none of a
/// garment with nothing to come out.
Why cloth_loosened(Mem *m, const ClothFalls *o, const ClothPattern *fell, V3s at, Flags under, V3s *out);

// ---- make.c: the mesh of a cloth that lies
/// The line of a strap, the way out along it, and where along it its buckle is when it has one.
typedef struct { V3s line, up; float buckle; bool closed; } ClothStrap;
typedef struct {
    const RCloth *c;
    const ClothPattern *p;    // as it fell: cloth_fallen's, or what src/cloth/sew.rs makes
    const Figure *body;       // of a garment: what it is worn on, when that is a figure; else NULL
    /// Of what goes on by the cloth's own flat pattern (row.c): the mesh of the solid sewn on in a row, NULL when it is a flat shape; and a
    /// strap along lines, made of the weapons' things (src/forge/join.rs), so handed in: its stuff `g->part` of all of them, no points when
    /// there is none. NULL: it says there is none in C yet.
    const Mesh *solid;
    void *of;
    Why (*strap)(void *of, Mem *m, const RGirth *g, const ClothStrap *lines, size_t many, Mesh *out);
    NearAsk near;
    unsigned threads;
} ClothMake;
Why cloth_made(Mem *m, const ClothMake *a, Mesh *out);
/// A garment before it was thinned, for a normal map to be baked from: its outer side made smooth and fine, the rest of it as it is. No points
/// for what is no garment cut to a body.
Why cloth_detailed(Mem *m, const ClothMake *a, Mesh *out);

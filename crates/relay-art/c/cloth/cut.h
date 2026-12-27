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

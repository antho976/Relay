// What the files of glove/ share.
#pragma once
#include <float.h>
#include <stdlib.h>
#include "glove/glove.h"
#include "human/grow.h"
#include "human/map.h"
#include "motion/move.h"
#include "tex/vec.h"

#define TAU_ 6.28318530717958647692528676655900577f
#define ease fitted_ease
#define least_ fitted_least
static inline float sq(float x) { return x * x; }
static inline size_t least_of(size_t a, size_t b) { return a < b ? a : b; }
static inline size_t between(size_t x, size_t lo, size_t hi) { return x < lo ? lo : x > hi ? hi : x; }
/// How many of the first `n` are so, for a list whose others are not.
#define PARTED(n_, i, so) ({ size_t lo_ = 0, hi_ = (n_); while (lo_ < hi_) { const size_t i = (lo_ + hi_) / 2; if (so) lo_ = i + 1; else hi_ = i; } lo_; })
const char *glove_say(Mem *m, const char *how, ...) __attribute__((format(printf, 2, 3)));

/// A glove's measures for one hand, metres. cell: how far apart its points are; hem: how thick what is seen of its edges is.
typedef struct { float thick, cuff, flare, fingers; GloveEnd end; bool mitt, pads, stitch; uint32_t straps; float cell, hem; } Design;

// ---- laid.c
enum { TUBE = 10 };
/// A finger as a tube: places along its middle and how thick it is there; how far along each is, from the knuckle; how long the finger is; its back, and
/// to the thumb's side of it.
typedef struct { bool is; V3 at[TUBE]; float r[TUBE], far[TUBE], long_; V3 back, side; } Tube;
typedef struct { float d, along; V3 mid; } TubeNear;
TubeNear glove_near(const Tube *t, V3 p);                                // how far a place is from its surface, how far along it, and what of its middle it is nearest to
typedef struct { V3 at; float r; V3 ahead; } TubeSpot;
TubeSpot glove_place(const Tube *t, float s);
/// A hand laid out: x to its thumb's side, y ahead along its fingers, z out of its back, from the wrist.
typedef struct {
    float k;
    Xfs by;                                                              // what takes each bone's skin there from where it is at rest
    Figure skin;                                                         // the skin there, with what holds it
    Bvh tree;
    Flags whose;                                                         // whose each of its triangles is: a finger's, by its number, 255 none's
    bool flip;                                                           // left and right are turned over there
    Tube tubes[5];
    FittedLimb limb;                                                     // the palm and the arm: how far the skin is from a line through them
    V2 mid[FITTED_ROWS];
    V2 row[4];                                                           // the knuckles' places, from the thumb's side
    size_t rows;
    float up;                                                            // how far up the arm there is skin
} Laid;
bool glove_laid(Mem *m, const Figure *f, Pose g, const Hand *hand, const Figure *body, bool mitt, bool whole_, unsigned threads, Laid *out, const char **why);
V2 glove_middle(const Laid *l, float y);
float glove_knuckle(const Laid *l, float x);                             // how far ahead the knuckles are at a place across the hand
int glove_own(const Laid *l, V3 p);                                      // whose the skin nearest to a place is, -1 none's
int glove_finger(const Laid *l, V3 p);                                   // which finger a place is on: the skin at the root of a thumb is the palm's far along it
float glove_stop(const Laid *l, size_t i, float share_);                 // how far along a finger a glove goes that covers a share of it
V3 glove_round(const Laid *l, float y, float a, float out);              // a place on the skin round the palm or the arm, `out` from it
V3 glove_world(const Laid *l, V3 p, const Hang *h);                      // back to where the hand is at rest
bool glove_twin(const Laid *l, const Laid *o);                           // whether another hand is it turned over: fingers and arm within a millimetre or so
/// The form a glove has. more: between the fingers of a mitten, so that it has no valleys.
typedef struct { const Laid *l; const Design *d; Tube more[3]; size_t many; } Shape;
float glove_palm(const Shape *f, V3 p, V3 *way);                         // how far a place is from the palm and the arm, and the way out of them there
float glove_form(const Shape *f, V3 p);                                  // how far a place is from its surface, below zero inside
FittedSpot glove_onto(const Shape *f, V3 p);                             // the nearest place on it, and the way out there

// ---- sheet.c: a sheet of triangles that can be cut along a line
typedef struct { V3s at; Tris tris; FittedOfs of; Floats up; } Sheet;    // up: how much higher than the rest a point stands
typedef struct { const void *of; float (*at)(const void *of, V3 p); } Cut;
LIST(V3s, Rows);
LIST(Ids, Rings);
bool glove_sheet(Mem *m, const Shape *f, float low, unsigned threads, Sheet *out, const char **why);   // the surface of a form, open behind `low`
Rings glove_keep(Mem *m, Sheet *s, Cut g);                              // only what of it is where `g` is above 0; the edges that leaves, each a ring of points in order
void glove_piece(Mem *m, Sheet *s, Cut g, float high, FittedOf of);     // what of it is where `g` is above 0 is a piece of its own on the rest, `high` over it
Rows glove_lines(Mem *m, const Sheet *s, Cut g);                        // the lines on it where `g` is 0

// ---- sewn.c
/// A glove laid out, and how many of its points, the first, are the sheet all else is sewn on.
bool glove_sewn(Mem *m, const Laid *l, const Design *d, unsigned threads, FittedBits *o, size_t *sheet, const char **why);
float glove_opens(float flare, float t);                                 // how far out a flared cuff is a share of the way up it

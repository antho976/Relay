// What the files of mimic/ share.
#pragma once
#include "mimic/mimic.h"
#include "human/skull.h"
#include "human/speak.h"
#include "mesh/bvh.h"
#include "open/in.h"

#define FAR_OFF 3.40282347e+38f
static inline float mimic_01(float x) { return withinf(x, 0.f, 1.f); }
static inline float mimic_soft(float x) { x = mimic_01(x); return x * x * (3.f - 2.f * x); }
static inline float mimic_mix(float a, float b, float t) { return a + (b - a) * t; }
static inline V3 mimic_none(void) { return v3(0.f, 0.f, 0.f); }
bool mimic_solved(Mem *m, double *a, double *b, size_t n, size_t wide);  // a x = b for `wide` columns of b, by rows; b becomes x. False: there is none
bool mimic_ball(V3s at, V3 *mid, float *r);                              // the ball points lie on, by least squares

// ---- eyes.c: a ball and its lids, as seen from its middle: how far aside, and how far up about the line through both its corners, which is what a lid turns about
enum { MIMIC_COLS = 49 };
typedef struct {
    bool is, lids; V3 mid; float r; V3 ahead, across, up; Bvh ball;      // lids: some of it is open and skin lies round that
    float from, to, low[MIMIC_COLS], high[MIMIC_COLS];                   // from its inner corner to its outer: where the lower lid ends and the upper one begins
} MimicEye;
typedef struct { float across, up, far; } MimicView;
MimicView mimic_view(const MimicEye *e, V3 p);
V3 mimic_way(const MimicEye *e, float across, float up);
float mimic_round(const MimicEye *e, V3 way);                            // how far the ball reaches that way
void mimic_rims(const MimicEye *e, float across, float *low, float *high);
/// Whether that way nothing lies over the ball. deep: how far under its face skin lies there that should be over it; 0 where there is none.
bool mimic_bare(const MimicEye *e, const Bvh *skin, V3 way, float *deep);
bool mimic_seen(const MimicEye *e, const Bvh *skin, V3 way);             // whether somebody before the face sees the ball there
bool mimic_lids(MimicEye *e, const Bvh *skin);                           // finds which way it looks and its rims; false: there are none

// ---- the head
/// What a point is, in a layer of the mesh while a face is made (LAYER), so that it goes along when skin is cut.
typedef enum { IS_SKIN, IS_BALL, IS_UPPER, IS_LOWER, IS_TONGUE, IS_BAG, IS_ON, IS_LASH, IS_WALL, IS_STILL } MimicIs;     // IS_UPPER, IS_LOWER: teeth and gums of either jaw; IS_ON: a brow, a beard: goes with the skin under it; IS_LASH: hangs on a lid's edge; IS_WALL: goes with the lower jaw by `deep`
#define LAYER "mimic"
typedef struct {
    bool is; V3 axis; float wide, from, to;                              // about a line upright behind the lips: from its right corner to its left, as angles
    float z[MIMIC_COLS], out[MIMIC_COLS];                                // how high the line between the lips is, and how far from the axis
    bool open, grooved;                                                  // it was open already; there was a valley
} MimicMouth;
typedef struct {
    Figure *f; unsigned threads; const MimicAsk *ask; float mid, high;   // mid: the middle of it across; high: from the lips to the eyes
    MimicEye eye[2]; MimicMouth mouth; V3 middle, chin, hinge;           // middle: between its eyes
    Bvh skin; V3s usual;                                                 // teeth and tongue put in: where each point is on the usual head, by point from `first`
    size_t first; float cm;                                              // and how large a centimetre of its is here
    V3 at_usual, at_here; float squeeze;                                 // the middle of the lips on both, and how much less deep the teeth's arch is
    size_t head;                                                         // the bone the face hangs on
    Floats deep; Ids root;                                               // by point: how far into the mouth, 0 at the lips to 1; and the point of the lips it hangs from, UINT32_MAX for none
    bool tongued;                                                        // it has a tongue that is of one piece with its gums
    Floats jaw;                                                          // walls it had already: how much each goes with the jaw; empty where they were put in
    Flags cut;                                                           // of the points where it was cut open: 1 of the upper lip, 2 of the lower, 0 for all others
    Words notes;
} MimicHead;
float mimic_angle(const MimicMouth *k, V3 p, float *out);                // round the mouth's axis, and how far from it
float mimic_line(const MimicMouth *k, float angle, float *out);          // how high the line between the lips is there
float mimic_outer(const MimicHead *h, const MimicMouth *k, float angle, float z);   // how far out from the axis the skin lies at a height, from outside; 0: one looks through
Ids mimic_is(const MimicHead *h);
Ids mimic_weld(Mem *m, const MimicHead *h, Flags *above);                 // by point the first of its place; of the lips each its own, though they lie on each other. above: it is of the skin over the line between them
Floats mimic_sides(Mem *m, const MimicHead *h);                          // of a mouth that is open: by point 1 for the upper lip's to -1 for the lower's, 0 for neither
Ids mimic_pieces(Mem *m, const Mesh *g, size_t *many);                    // by point the piece it is of, of faces that hang together by whole edges
void mimic_skin(Mem *m, MimicHead *h);                                   // the tree over its skin, made anew
bool mimic_said(const MimicAsk *a, const char *name, size_t many, V3 *out);
void mimic_note(Mem *m, MimicHead *h, const char *how, ...) __attribute__((format(printf, 3, 4)));

// ---- mouth.c
bool mimic_mouth(Mem *m, MimicHead *h, const char **why);                // finds it
bool mimic_parted(Mem *m, MimicHead *h, const char **why);               // cuts it open
void mimic_opened(Mem *m, MimicHead *h);                                 // the eyes: a ball stuck through closed skin gets lids with an edge
// ---- inside.c
void mimic_inside(Mem *m, MimicHead *h, const struct HeadLore *lore);
void mimic_added(Mem *m, MimicHead *h, V3s at, Tris tris, Ids is, Ids like, uint32_t face, const char *mat, V3 color);     // like: the point each is like; face: one it is beside; mat NULL: of what that is

// ---- warp.c: this head laid on the usual one
typedef struct { V3s at, by; V3 from, to; float k; } MimicWarp;          // to + k (q - from) + the sum of by |q - at|
V3 mimic_warped(const MimicWarp *w, V3 q);
typedef struct { MimicWarp here, there; } MimicFit;                      // here: from the usual head to this one; there: back
bool mimic_fit(Mem *m, const MimicHead *h, const struct HeadLore *lore, MimicFit *out);

// ---- check.c
bool mimic_word(const char *name, const char *word);                     // whether a name has a word in it, large or small
// ---- shapes.c
void mimic_shapes(Mem *m, MimicHead *h, const struct HeadLore *lore, const MimicFit *fit);

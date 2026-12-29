// What the files of c/rough say to each other.
#pragma once
#include "rough/rough.h"
#include "human/human.h"
#include "rig/rig.h"

/// Bones in a stance: how each is turned in the world from how it stood, and where it is.
typedef struct { SkelBones bones; Quats turn; V3s at; } RoughPose;
RoughPose limber_still(Mem *m, SkelBones bones);
size_t limber_bone(const RoughPose *p, const char *name);                     // NO_BONE for none
size_t limber_up(const RoughPose *p, size_t b);                               // the bone it is on
void limber_settle(RoughPose *p);                                             // each bone put where the one it hangs on takes it
/// This bone turned so, whatever the one before it does; those after it, until they are told their own, turn with it.
void limber_turn(RoughPose *p, size_t b, Quat q);
void limber_turned(RoughPose *p, const RoughTurns *by);                       // what a recipe turns, on top of the stance
void limber_shift(RoughPose *p, V3 by);
RoughPose limber_laid(Mem *m, const RoughPose *p, Quat q, V3 by, float size);  // a copy turned, moved, then made so large
V3 limber_at(const RoughPose *p, size_t b, V3 rest);                          // where a place that stood there is now, on that bone
void limber_skin(const RoughPose *p, HumanGroup *g, unsigned threads);
void limber_point(RoughPose *p, size_t b, size_t next, V3 to);                // turned so that `next` lies that way from it
void limber_even(HumanGroup *g, const Floats *much, int times, unsigned threads);       // smoothed, each point so much, 0 to 1
Quat limber_pitch(float degrees);                                             // the front up

// ---- knead.c: steps
void knead_ball(Mem *m, RoughSteps *s, V3 at, V3 r, float join, bool both);
void knead_limb(Mem *m, RoughSteps *s, const V3 *at, const V3 *by, size_t n, V3 up, float join, bool both);      // by: across, along `up`, degrees
void knead_flap(Mem *m, RoughSteps *s, const V3 *rim, size_t n, const V3 *in, size_t more, V3 to, float thick, float join, bool both);
void knead_line(Mem *m, RoughSteps *s, const V3 *at, size_t n, float wide, float high, bool both);
void knead_mesh(Mem *m, RoughSteps *s, V3s at, Tris tris, const char *mark);
void knead_shut(Mem *m, V3s *at, Tris *tris);
void knead_keep(Mem *m, RoughSteps *s, V3 at, V3 way, float far);            // only what lies on that side of a plane is kept
RoughStep *knead_last(RoughSteps *s);
void knead_move(RoughSteps *s, V3 by);
void knead_turn(RoughSteps *s, Quat q);                                      // about (0, 0, 0)
void knead_size(RoughSteps *s, float by);
float rough_set(const RoughAsk *a, const char *name, float usual);
void rough_spot(Mem *m, RoughSpots *s, const char *name, V3 at, bool both); // `name` with * for its side
void rough_spot_on(Mem *m, RoughSpots *s, const char *name, V3 at, const RoughPose *p, size_t bone);
/// What pulls do to a place: soft bells round them, wide ones first; how steep they are together stays below 1, so nothing folds over.
enum { KNEAD_BELLS = 4 };
typedef struct { const RoughPulls *pulls; float wide[KNEAD_BELLS]; V3s by[KNEAD_BELLS]; } KneadPull;
KneadPull knead_pull(Mem *m, const RoughAsk *a);
V3 knead_drawn(const KneadPull *p, V3 at);
void knead_pulled(const KneadPull *p, RoughSteps *steps, unsigned threads);
/// a x = b for as many right sides, a symmetric and above 0, row by row; spoils a, leaves x in b. False: it is not.
bool knead_solved(double *a, double *b, size_t n, size_t sides);
void rough_moved(RoughSpots *s, Quat q, V3 by, float size);

/// What of a body's group is had, as a body of its own that is shut: with its mouth closed, nothing of its inside; and only what is in `within`, where
/// that is said.
void knead_group(Mem *m, RoughSteps *s, const HumanGroup *g, bool open, const Box3 *within);

bool rough_posed(Mem *m, const RoughAsk *a, RoughSpots *out, RoughPose *pose, const char **why);       // rough_spots, and its bones there, where it has some

// ---- by what they are: beast.c, person.c, bird.c, fish.c, skull.c, bones.c
typedef struct {
    RoughSliders (*sliders)(Mem *m, const char *kind);
    RoughNames (*poses)(Mem *m, const char *kind);
    const char *const *parts;                                               // ended by NULL
    RoughNames (*bones)(Mem *m, const char *kind);
    /// `steps` NULL: only the places. `pose`, where not NULL: its bones as they are where the places are, if it has any.
    bool (*make)(Mem *m, const RoughAsk *a, unsigned threads, RoughSteps *steps, RoughSpots *spots, RoughPose *pose, const char **why);
} RoughWay;
extern const RoughWay rough_BEAST, rough_PERSON, rough_BIRD, rough_FISH, rough_SKULL, rough_PART, rough_BONES;
void parts_named(Mem *m, const char *kind, RoughNames *out);
RoughSliders parts_sliders(Mem *m, const char *kind, const char *part);

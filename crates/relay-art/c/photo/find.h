// The camera a photograph was taken with, to a part of a pixel: from the outline of a model of what is on it, from places the agent points at in
// both, or from both. The first look is c/review's (`aim_ways`); from there it goes downhill by least squares over the distance of the
// two outlines, which what is wrong with the model pulls at only a little.
#pragma once
#include "review/aim.h"

/// A pair the agent gave: `seen` in the plate's pixels.
typedef struct { const char *name; V3 at; V2 seen; } PhotoPair;
LIST(PhotoPair, PhotoPairs);
/// An outline on a picture `w` by `h`: how far each pixel is from it, below nothing within; the pixels it goes through, and which way out is there.
typedef struct { size_t w, h; Flags on; Floats off; Ids line; V2s way; } PhotoEdge;
PhotoEdge photo_edge(Mem *m, const Flags *on, size_t w, size_t h, unsigned threads);
float photo_off(const PhotoEdge *e, V2 at);                     // between its pixels too
V2 photo_way(const PhotoEdge *e, V2 at);                        // the way out there, one long
/// Where a place is on a picture, in pixels.
V2 photo_at(const Eye *e, V3 p, size_t w, size_t h);
/// The points of a model that make its outline from a camera, and where they are on the picture.
typedef struct { SeeSeen seen; Flags on; Ids line; V3s at; } PhotoRim;
PhotoRim photo_rim_of(Mem *m, SeeSeen seen, const SeeCam *cam, unsigned threads);
/// Which of a rim's points is the nearest to a pixel (`UINT32_MAX`: there are none): in each column the nearest up and down once for all pixels, and along the row
/// when one is asked for. Of two as near the one further left, then the one further up: as `subject_far` has it, which makes the whole table.
typedef struct { size_t w, h; Ids row, of; } PhotoNearest;
PhotoNearest photo_nearest(Mem *m, const PhotoRim *r);
uint32_t photo_nearest_to(const PhotoNearest *n, uint32_t pixel);
PhotoRim photo_rim(Mem *m, const Mesh *s, const Eye *e, size_t w, size_t h, unsigned threads);

/// `aim` with the `shape` it was found by (of which only `mid` and `reach` count): together a camera that stays where it is when the model changes.
typedef struct { AimCam aim; V3 mid; float reach; } PhotoCam;
static inline AimShape photo_shape(const PhotoCam *c) { return (AimShape){.mid = c->mid, .reach = c->reach}; }
/// `meets`: how much of both outlines is shared; `off`: how far they are apart on the whole, in shares of the picture's height; `alike`: how alike what lies
/// within is (photo/within.h). `other`, if there `is` one: the next best way to stand that sees another side of the thing, and by how much this one is
/// `clear` of it. `same`: the model looks the same from both. `weak`: no camera fits well, by the outline and by what is within: a wrong cut, or another thing.
/// `level`: open because of how far from above it was taken, near by or from afar, not of the side.
/// `open`: nobody should count on this camera, as another side fits as well or none does, and the agent has not said which side it is.
typedef struct { PhotoCam cam; float meets, off, alike, clear; bool is, same, weak, open, level; PhotoCam other; } PhotoFound;
#define PHOTO_CLEAR 0.06f
/// What has to speak for a camera at the least (find.c, Seen): below it none fits.
#define PHOTO_FITS 0.1f
/// `stiff`: over how many degrees the turn and tilt of the hint may be left as lightly as anything else; 0: 20.
typedef struct { const PhotoPairs *pairs; AimHint hint; float stiff; } PhotoAsk;
/// False: nothing fits at all. `px`: the picture `cut` was made of.
bool photo_find(const BodyOf *b, const Mesh *s, const CutOf *cut, const Rgbas *px, const PhotoAsk *ask, unsigned threads, PhotoFound *out);
/// Whether the photograph shows the other side of the thing than this camera does, by far.
bool photo_behind(const BodyOf *b, const Mesh *s, const CutOf *cut, const Rgbas *px, const PhotoCam *cam, unsigned threads);
/// A photograph's camera at every lens of a ladder and a range of tilts round `from`, lens by lens: each fitted to the outline, and what speaks for it (find.c, Seen).
/// `hair`: how little off, in shares of the picture's height, a model is that is right.
enum { PHOTO_LENSES = 6, PHOTO_TILTS = 9 };
#define PHOTO_PACE 4.f
typedef struct { AimCam cam[PHOTO_LENSES * PHOTO_TILTS]; float worth[PHOTO_LENSES * PHOTO_TILTS], off[PHOTO_LENSES * PHOTO_TILTS], alike[PHOTO_LENSES * PHOTO_TILTS], hair; } PhotoWays;
float photo_ladder(size_t i);                                   // the lens of a rung
void photo_ways(const BodyOf *b, const Mesh *s, const CutOf *cut, const Rgbas *px, const PhotoAsk *ask, const PhotoCam *from, unsigned threads, PhotoWays *out);
/// From a camera near by, for a model or a picture that has changed a little.
PhotoFound photo_near(const Mesh *s, const CutOf *cut, const PhotoAsk *ask, const PhotoCam *from, unsigned threads);
/// How well a camera fits as it is.
PhotoFound photo_fits(const Mesh *s, const CutOf *cut, const PhotoCam *cam, unsigned threads);
/// How far a model has to be moved for `n` cameras that hold to show it where their photographs have it: one that was moved, not made otherwise.
V3 photo_slid(const Mesh *s, const CutOf *const *cuts, const PhotoCam *cams, size_t n, unsigned threads);

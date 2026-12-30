// How far a model is from a photograph of what it should be, said as whoever made it thinks of it: not where its outline is off, but which of its parts is too
// long, too wide, too low or bends otherwise, by how much in hundredths, the largest first; and of what parts the colour is another. What one photograph
// cannot tell is called a guess. Of a model that is right nothing is said.
//
// The camera is found by c/photo from the outline. Here the camera and the model are changed together until the model lies on the photograph: one part in one way
// at a time, always the way that explains most, until nothing explains much. So few changes are found, each a word of the maker's, and the camera is put right on
// the way: one that was found by a model with a wrong part has given in to it a little.
#pragma once
#include "photo/in.h"
#ifdef PHOTO_TELL
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#define TICK(w) do { static struct timespec o_; struct timespec n_; clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &n_); TELL("TICK %s %.2f\n", w, (double)(n_.tv_sec - o_.tv_sec) + 1e-9 * (double)(n_.tv_nsec - o_.tv_nsec)); (void)o_; } while (0)
#define TELL(...) do { FILE *f_ = fopen(getenv("PHOTO_TELL"), "a"); if (f_) { fprintf(f_, __VA_ARGS__); fclose(f_); } } while (0)
#else
#define TELL(...) ((void)0)
#define TICK(w) ((void)0)
#endif

/// One photograph: `g` the ground c/photo looks at it on, `cut`, `px` (its pixels, or NULL), `doubt` (where it may be wrong, or nothing) and `wide` (over high) of the whole picture, `box` the part of it `g` shows, in shares of it; `hint`: what the agent said of its
/// view. `cam`: as it was found, `other` the next best where there `is` one; after: as it stands with what is wrong taken into account. `held`: it stays as it is (by points). `open`: nobody
/// should count on `cam`; after: neither now, and nothing is said of the form. `twin`: `other` shows the same faults, so which of the two it is does not matter. `none`: no camera fits.
typedef struct { const ApartGround *g; const CutOf *cut; const Rgbas *px; const Flags *doubt; AimHint hint; float box[4], wide; PhotoCam cam, other; bool is, held, open, twin, none; } BesideShot;
/// `text`: "Handle is 12% too long: 134 mm, there 120"; `guess`: what else would look the same, or NULL. `at`: on the model, where it shows most, of photograph `shot`; `off`: how far that is off,
/// metres. `key`: what it is of, the same from one look to the next.
typedef struct { const char *key, *text, *guess; V3 at; size_t shot; float off, by; } BesideFault;
LIST(BesideFault, BesideFaults);
/// `is`: how far the outlines are still apart with all that put right, metres, `off` in shares of the whole; `lies`: that is next to nothing. `unseen`: the parts no photograph shows. `then`: the model with all that put right, none where nothing is wrong, and
/// `from` which triangle of the model each of its own is. `also`: cameras nearly as good as the one it has; `tipped`: of several things that stand apart, each as seen a little more from above and from below (a picture may be put together of several), or none. `either`: nobody can tell from where the photograph was taken, and what would be wrong if it was from the one place, and from the other.
typedef struct { BesideFaults all; float is, off; bool lies; BodyNames unseen, either; Mesh then; Ids from; AimCam also[4]; size_t others; Mesh tipped[2]; } BesideForm;
/// The form: what of it is not as the photographs have it. `size`: of the model, metres.
BesideForm differ_form(Mem *m, const BodyOf *b, const Mesh *s, BesideShot *shots, size_t n, unsigned threads);

/// The colours: by part, once the light of the whole is taken out. `off`: "Handle is lighter and yellower than there: ..", the most first; `guess`: what of it nobody can know, or NULL.
/// `then`: what is seen of the model with its form put right, or NULL: only where both have the same part is it held against the photograph.
typedef struct { const PhotoStage *stage; const SeeSeen *then; bool grey; } BesideLit;
typedef struct { BodyNames off; const char *guess; } BesidePaint;
BesidePaint differ_paint(Mem *m, const BodyOf *b, const Mesh *mesh, const BesideLit *shots, size_t n);
/// Whether a triangle's material has a picture of its colours, or its recipe painted it: elsewhere a part is of one colour.
bool differ_patterned(const BodyOf *b, uint32_t tri);
/// Puts the cut of the photograph right where it and the model, as it is `then`, part and only the model ends at an edge of the picture's own: a shadow that was taken for the subject, a dark part that was not.
void differ_mend(ApartGround *g, const Flags *then);

/// The outline of a subject that was found by its colour, put right where the ground round it is plain: dark steel before a dark wall, a shadow it stands in.
/// What may be a shadow or something dark is taken off too, and is what it gives: there nobody goes by the cut.
Flags differ_cut(Mem *m, const PlateOf *p, CutOf *c, unsigned threads);

/// Glass, what is in it: what lies behind is seen in its place.
bool differ_clear(const BodyOf *b, uint32_t part);
/// Of the places where the outlines are apart, those that the photograph itself bears out: it has an edge there, the ground's colours where the thing is not, and none of the cameras that are nearly
/// as good (`other`: the model by each, on `g`) has it right. `then`: the model on `g` as it was when the places were taken.
void differ_sure(Mem *m, const ApartGround *g, const Flags *then, const BodyOf *b, const Flags *other, size_t others, PhotoPlaces *places);
/// The outline found anew round where the model is seen (`mine`, of the plate's size), for a photograph whose ground says little by itself: glass before a dark shelf, a thing in a room. What is near
/// the model's outline goes to the side whose colours right there it has, and is parted where the picture has an edge; where it has none it is the model's, and nobody should go by it.
void differ_grow(Mem *m, const PlateOf *p, const Flags *mine, CutOf *c, unsigned threads);
/// Each of several things that lie apart in one picture as a cut of its own, the largest first: a thing drawn from three sides, four barrels. None where it is one thing, or one and its crumbs.
LIST(CutOf, BesideCuts);
BesideCuts differ_things(Mem *m, const CutOf *c);

/// A length as one says it of a thing so large, with its unit.
const char *differ_length(Mem *m, float side, float x);

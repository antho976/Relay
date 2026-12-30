// How far a model is from a photograph of what it should be, said as whoever made it thinks of it: not where its outline is off, but which of its parts is too
// long, too wide, too low or bends otherwise, by how much in hundredths, the largest first; and of what parts the colour is another. What one photograph
// cannot tell is called a guess. Of a model that is right nothing is said.
//
// The camera is found by c/photo from the outline. Here the camera and the model are changed together until the model lies on the photograph: one part in one way
// at a time, always the way that explains most, until nothing explains much. So few changes are found, each a word of the maker's, and the camera is put right on
// the way: one that was found by a model with a wrong part has given in to it a little.
#pragma once
#include "photo/in.h"

/// One photograph: `g` the ground c/photo looks at it on, `cut`, `doubt` (where it may be wrong, or nothing) and `wide` (over high) of the whole picture, `box` the part of it `g` shows, in shares of it; `hint`: what the agent said of its
/// view. `cam`: as it was found, `other` the next best where there `is` one; after: as it stands with what is wrong taken into account. `held`: it stays as it is (by points). `open`: nobody
/// should count on `cam`; after: neither now, and nothing is said of the form. `twin`: `other` shows the same faults, so which of the two it is does not matter.
typedef struct { const ApartGround *g; const CutOf *cut; const Flags *doubt; AimHint hint; float box[4], wide; PhotoCam cam, other; bool is, held, open, twin; } BesideShot;
/// `text`: "Handle is 12% too long: 134 mm, there 120"; `guess`: what else would look the same, or NULL. `at`: on the model, where it shows most, of photograph `shot`; `off`: how far that is off,
/// metres. `key`: what it is of, the same from one look to the next.
typedef struct { const char *key, *text, *guess; V3 at; size_t shot; float off, by; } BesideFault;
LIST(BesideFault, BesideFaults);
/// `is`: how far the outlines are still apart with all that put right, metres; `lies`: that is next to nothing. `unseen`: the parts no photograph shows. `then`: the model with all that put right, none where nothing is wrong, and
/// `from` which triangle of the model each of its own is. `either`: nobody can tell from where the photograph was taken, and what would be wrong if it was from the one place, and from the other.
typedef struct { BesideFaults all; float is; bool lies; BodyNames unseen, either; Mesh then; Ids from; } BesideForm;
/// The form: what of it is not as the photographs have it. `size`: of the model, metres.
BesideForm beside_form(Mem *m, const BodyOf *b, const Mesh *s, BesideShot *shots, size_t n, unsigned threads);

/// The colours: by part, once the light of the whole is taken out. `off`: "Handle is lighter and yellower than there: ..", the most first; `guess`: what of it nobody can know, or NULL.
/// `then`: what is seen of the model with its form put right, or NULL: only where both have the same part is it held against the photograph.
typedef struct { const PhotoStage *stage; const SeeSeen *then; bool grey; } BesideLit;
typedef struct { BodyNames off; const char *guess; } BesidePaint;
BesidePaint beside_paint(Mem *m, const BodyOf *b, const Mesh *mesh, const BesideLit *shots, size_t n);
/// Whether a triangle's material has a picture of its colours, or its recipe painted it: elsewhere a part is of one colour.
bool beside_patterned(const BodyOf *b, uint32_t tri);
/// Puts the cut of the photograph right where it and the model, as it is `then`, part and only the model ends at an edge of the picture's own: a shadow that was taken for the subject, a dark part that was not.
void beside_mend(ApartGround *g, const Flags *then);

/// The outline of a subject that was found by its colour, put right where the ground round it is plain: dark steel before a dark wall, a shadow it stands in.
/// What may be a shadow or something dark is taken off too, and is what it gives: there nobody goes by the cut.
Flags beside_cut(Mem *m, const PlateOf *p, CutOf *c, unsigned threads);

/// A length as one says it of a thing so large, with its unit.
const char *beside_length(Mem *m, float side, float x);

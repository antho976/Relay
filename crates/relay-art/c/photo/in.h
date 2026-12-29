// What the files of c/photo share.
#pragma once
#include "photo/off.h"
#include "photo/photo.h"
#include "view/folder.h"

bool photo_kept_read(Mem *m, const char *name, const Json *j, PhotoKept *out);
/// Keeps a camera under its name. `high`: how high the photograph's file is, in pixels.
bool photo_put(Mem *m, const char *root, const PhotoKept *k, size_t high, const char **why);

/// Which way a photograph was taken, about, as the agent says it: a number of degrees, or for the turn a word.
bool photo_hinted(Mem *m, const char *path, const Json *says, AimHint *out, const char **why);
/// The name a camera is kept by: the one that is `said`, or the photograph's own; with its folder where another's of that name is kept, or is among the `i` before it. `is`: `was` is kept there of this picture.
typedef struct { const char *path, *hash, *name; } PhotoNamed;
const char *photo_name(Mem *m, const char *root, const PhotoNamed *all, size_t i, const char *said, PhotoKept *was, bool *is, const char **why);
/// The cameras of photographs from points named in them, without a model: `points` of the request is an object.
Doc *photo_points(Mem *m, const char *root, const Json *req, unsigned threads);

/// One photograph and the model seen by its camera, on one ground: `box` is the part of the plate it shows, in its pixels (left, top, right, bottom).
typedef struct { float box[4]; ApartGround g; SeeCam cam; PhotoRim rim; SeePhoto shot; } PhotoStage;
/// Lit as the photograph is, as far as that can be told, or by `lit` if there is one; what it was lit by goes there.
PhotoStage photo_stage(Mem *m, const BodyOf *b, const Mesh *s, const PlateOf *plate, const CutOf *cut, const Eye *eye, const float box[4], const size_t to[2], bool mend, SeeLight *lit, bool lit_is, unsigned threads);
/// A box in the stage's pixels, shown by its letter.
typedef struct { char letter; float box[4]; } PhotoFrame;
LIST(PhotoFrame, PhotoFrames);
/// A row of a sheet: the photograph (not with `less`), the model, both over each other; with `across` the photograph, the model by one camera and by another, whose turns (`level`: tilts) are `turn`. `marks`: the places, by their numbers, in the stage's pixels.
typedef struct { const char *head; const PhotoStage *stage, *across; float turn[2]; bool level; V2s marks; Ids numbers; PhotoFrames frames; bool less; size_t to[2]; } PhotoRow;
LIST(PhotoRow, PhotoRows);
SeePaper photo_paper(Mem *m, const PhotoRows *rows, unsigned threads);

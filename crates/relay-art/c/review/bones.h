// A body with bones: a recipe's figure, or a model's file with bones, as what is reviewed: which part each of its triangles is of, by what its
// recipe put on it and what it is made of, and the place of the body it is at (`chest`, `hand_l`); how it stands in a clip; its landmarks, its
// measures, and how near two of its parts come as it moves. The C of what src/review/body.rs and measure.rs have for figures.
//
// The words of c/rig are not to stand beside those of c/render, so whoever asks sees a figure as a pointer.
#pragma once
#include "fig/maps.h"
#include "review/measure.h"

/// `r`: its recipe, or NULL for one of a file; `text`: the recipe's. The figure has to live as long.
BodyOf review_figure(Mem *m, const struct Figure *f, const RFigureRecipe *r, Text text);
/// Its looks, as its file would have them with these pictures. `shelf`: a GrainShelf.
void review_figure_looks(Mem *m, BodyOf *b, const FigMaps *maps, void *shelf, unsigned threads);

/// What of a body a question is about, by its key and by its clip and time.
size_t review_joints(const BodyOf *b);                          // 0 for a body without
const char *review_joint(const BodyOf *b, size_t i);
size_t review_clips(const BodyOf *b);
const char *review_clip(const BodyOf *b, size_t i);
Floats review_times(Mem *m, const BodyOf *b, size_t clip, size_t most_);        // no more than that, its last among them
/// Where its points are at a time of a clip.
V3s review_there(Mem *m, const BodyOf *b, size_t clip, float time, unsigned threads);
/// A clip as where the bones are at five moments of it, and how long it is.
const char *review_prints(Mem *m, const BodyOf *b, size_t clip, float *long_);
bool review_still(const BodyOf *b, size_t clip);                // whether nothing moves in it

/// Heights and spans of a body that a sketch shows too.
typedef struct { const char *name; V3 at; } ReviewMark;
LIST(ReviewMark, ReviewMarks);
ReviewMarks review_marks(Mem *m, const BodyOf *b, const ReviewStand *s);
/// The closest two sets of parts come over a clip: when, and where; and how near they are at each time.
typedef struct { float time; MeasureGap gap; Floats times, track; } ReviewSwept;
bool review_swept(Mem *m, const BodyOf *b, size_t clip, const Ids *pa, const Ids *pb, size_t most_, size_t points, unsigned threads, ReviewSwept *out);
/// The answer to `sizes`.
Doc *review_sizes(Mem *m, Star *s, const BodyOf *b, unsigned threads);
/// A bone, or a share of the way along it ("neck_01:.3"): where that is, and which way the bone goes there. False: `why`.
bool review_place(Mem *m, const BodyOf *b, const ReviewStand *s, const char *said, V3 *at, V3 *way, const char **why);
/// `n` places evenly along a line drawn tight right round some of its parts, where the plane through `at` and across `way` cuts them, `off`
/// metres outside; the first on top (in front, where the plane lies level), then by its left. `tape`: metres round. False: nothing goes round `at`.
bool review_round(Mem *m, const BodyOf *b, const ReviewStand *s, const Ids *parts, V3 at, V3 way, size_t n, float off, V3s *out, float *tape);
bool review_hair(const BodyPiece *p);

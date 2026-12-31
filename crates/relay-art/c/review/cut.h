// A reference picture, and the subject found in it: by its own alpha, by what the agent says (a box, an outline, a mask), or by how its
// colours differ from what is round the edges. The C of src/review/cut.rs.
#pragma once
#include "ask/look.h"
#include "base/vec.h"
#include <float.h>

/// A picture read, no larger than it has to be; `by`: how many of its pixels make one here.
typedef struct { size_t w, h; Rgbas px; float by; } PlateOf;
/// Averaged down, or as it is; never larger.
Rgbas snap_shrink(Mem *m, size_t w, size_t h, const Rgba *px, const size_t to[2], unsigned threads);
bool snap_read(Mem *m, const void *file, size_t n, size_t side, unsigned threads, PlateOf *out, const char **why);
/// The same; and `whole`, if it is not NULL: all the file's own pixels, if there are not many and `out` has fewer, so that a file need not be read twice (`w` 0: read it again).
bool snap_whole(Mem *m, const void *file, size_t n, size_t side, unsigned threads, PlateOf *out, PlateOf *whole, const char **why);
/// A place said in the file's pixels, or in shares of it, in this one's pixels.
static inline V2 snap_place(const PlateOf *p, V2 at, bool shares) {
    return shares ? (V2){{at.c[0] * (float)p->w, at.c[1] * (float)p->h}} : (V2){{at.c[0] / p->by, at.c[1] / p->by}};
}

/// Lightness, green to red, blue to yellow (Oklab): as far apart as they look.
V3 subject_lab(Rgba c);
/// Of a whole picture, by a table made once.
void subject_labs(const Rgba *px, size_t n, unsigned threads, V3 *out);

LIST(const char *, CutNotes);
/// How the subject was found, and how well: `sure` 0 a guess, 1 clear; `runs`: it runs out of the picture, left, top, right, bottom. `box`: left, top, right, bottom of where it is to be looked for, in pixels; all of it 0: everywhere.
typedef struct { size_t w, h; Flags mask; const char *how; float sure; CutNotes notes; bool runs[4]; float box[4]; } CutOf;
/// What stands before a plain ground, by how the rim of the picture goes on (or by its alpha), to the pixel: no guess, so false where the ground is not plain. `unsure`: of what
/// stands there, what may be only a soft shadow on the ground.
bool subject_plain(Mem *m, const PlateOf *p, unsigned threads, Flags *out, Flags *unsure);
/// Takes off a cut what lies outside its box.
void subject_boxed(CutOf *c);
/// Finds the subject. `says` may hold `box`, `polygon` and `landmarks`; `mask`: a picture that is light or there where the subject is, or NULL.
bool subject_of(Mem *m, const PlateOf *p, const Json *says, const void *mask, size_t n, unsigned threads, CutOf *out, const char **why);
/// The box round the subject: left, top, right, bottom.
void subject_bounds(const CutOf *c, size_t out[4]);
/// Whether places are shares of the picture: none is over 1.
bool subject_shares(const V2s *all);

/// A piece of a mask that hangs together: its pixels, its box, and where they are on average.
typedef struct { size_t n, b[4]; float mid[2]; } CutLump;
LIST(CutLump, CutLumps);
/// The pieces of a mask, and which each pixel is of (`UINT32_MAX` none); `corners` joins across them.
void subject_pieces(Mem *m, const uint8_t *on, size_t w, size_t h, bool corners, Ids *of, CutLumps *out);
/// How far each pixel is from the nearest that is on, in pixels, and which that is.
void subject_far(Mem *m, const uint8_t *on, size_t w, size_t h, unsigned threads, Floats *far, Ids *at);
/// The outline that costs least: `lean` is how much each pixel wants to be subject (below 0: not), `part` what it costs to part it from the next across and the next down. `out`: 0 to 1.
void subject_cheapest(Mem *m, const Floats *lean, const V2s *part, size_t w, size_t h, unsigned threads, Floats *out);
/// In the order of the Rust's `total_cmp`.
void subject_sort(Mem *m, Floats *f);

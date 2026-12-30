// A maker's own paint: pictures of colour, roughness, metal, height, a mask and how clear a glass is, that some program of theirs made on a model's UVs (its places as
// art_query's "texels" wrote them), laid back on the model. A place is found on the stored surface by where it is, so that the model may be thinned
// and laid out anew; one that has become another shape is refused.
//
// The pictures are numpy's arrays in the file that has `tri` and `uv`, or .png files beside it. They are read where they lie.
#pragma once
#include "adopt/adopt.h"
#include "paint/paint.h"
#include "stuff/said.h"

enum { OWN_KINDS = OWN_IS_CLEAR + 1 };
typedef struct OwnFile OwnFile;
typedef struct { const void *p; size_t n; } OwnBytes;
/// `files`: by ROwnIs, those that were given by themselves; none has `n` 0. All of them last as long as what is made. NULL: why not.
const OwnFile *own_read(Mem *m, OwnBytes on, const OwnBytes files[OWN_KINDS], double deep, unsigned threads, Why *why);
/// Whether these bytes are such a file: numpy's arrays, with `tri` and `uv`.
bool own_is(const void *p, size_t n);
/// `out`: a number a place, or three for the colour, linear. Without a file grey and bare.
void own_run(const OwnFile *f, ROwnIs is, const Batch *b, float *out, size_t n);
/// Where the model stands farthest from what was painted: NULL, or how far, where and what to do, when it is too far. `uses`: by face, those that wear it.
const char *own_apart(Mem *m, const OwnFile *f, const Mesh *light, Flags uses, unsigned threads);
/// Of a whole paint: why one of the maker's own in it cannot be used, or NULL.
const char *own_refused(Mem *m, const Sheet *s, Words mats, const Mesh *light, unsigned threads);

// ---- several, each read once
typedef struct Owns Owns;
Owns *own_open(Mem *m, AdoptBytes bytes, void *of, unsigned threads);
void own_close(Owns *o);
/// `hex`: the sum of all its files. `o` may be NULL.
const OwnFile *own_find(Owns *o, const ROwnPaint *of, char hex[17], Why *why);
/// It was read, and has no such picture.
bool own_lacks(Owns *o, const ROwnPaint *of, ROwnIs is);

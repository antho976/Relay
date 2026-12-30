// src/tex/again.rs in C, for paint.c alone: what a painting leaves for the next one of the same layout. A coat with another colour changes the
// pixels of its own material and nothing else of them than their colours: where the seams and scratches run, how high the paint stands
// and what lies in shade is as it was. So those pixels alone are painted again, over the pictures there are.
#pragma once
#include "paint/paint.h"
#include "paint/rim.h"
#include "paint/shelf.h"

/// Of no material that is painted.
#define NOTHING UINT8_MAX
/// Of a pixel: which, its colour, and its shade, roughness and metal.
typedef struct { uint32_t at; uint8_t color[3], orm[3]; } Raw;
LIST(Raw, Raws);
/// Of one material: how many pixels, how bright they are together, how many are all but black and all but white. Whole numbers, so that
/// it is the same in whatever order they are added up.
typedef struct { uint64_t all, bright, dark, light; } Sum;
LIST(Sum, Sums);
static inline void sum_with(Sum *a, const Sum *b) { a->all += b->all; a->bright += b->bright; a->dark += b->dark; a->light += b->light; }

/// All that was found on the model, in memory of its own: what is in `mem` too.
typedef struct { const What *what; const char *said; Shorts v; float by; } Shored;                 // of paint/shore.h: `v` times `by` at each pixel
LIST(Shored, Shoreds);
typedef struct { Mem mem; Painting p; Scene scene; const Rims *rims; V4s turns; bool marked; void *above; Shoreds shores; } Found;
/// A new one, with nothing in it; and the end of one.
Found *again_found(void);
void again_drop(Found *f);

/// Room for a thing that holds the memory it lies in, `at` in it, all else of it 0; and the end of that memory.
void *again_memory(size_t size, size_t at);
void again_gone(Mem *in);

LIST(Bytes, Said_);
struct Painted {
    Mem mem;
    size_t side, margin;
    bool deep, grained;
    float grain;
    Said_ all, how;                          // each material's coats by all they are, and by how they lie; empty for one not painted
    Bytes over, shade;
    pthread_mutex_t lock;
    Found *found;                            // NULL while another painting has it
    Flags kinds;                             // which material each pixel is of
    Raws raw;                                // the pixels where two stuffs meet, as they were before they were mixed
    Ids from;                                // the painted pixel nearest to each
    Sums sums;
    Pics files;
    Words notes;
};
/// What is told of a painting is copied; what was found goes over to it.
Painted *again_new(const PaintAsk *ask, Found *found, Flags kinds, Raws raw, Ids from, Sums sums, Pics files, Words notes);
/// Which materials have to be painted again for what is asked now, and what was found on the model, if that is still there; false when it is
/// another painting altogether.
bool again_which(Mem *m, const Painted *last, const PaintAsk *ask, Flags *some, Found **found);
/// Whether any coat that is painted for `some` asks how high the paint stands.
bool again_stands(const PaintAsk *ask, Flags some);
/// Each field of a coat, in the Rust's order: its number of them; NULL from there on.
const Field *again_field(const Coat *c, int i);
#define EACH_FIELD(c, f) for (int i_ = 0; i_ < 11; i_++) for (const Field *f = again_field(c, i_); f; f = NULL)
/// Whether `is` says yes of any field in one, or in any of a coat's.
typedef bool (*Is)(const void *of, const Field *f);
bool again_any(const Field *f, Is is, const void *of);
bool again_coat(const Coat *c, Is is, const void *of);
bool again_relief(const void *none, const Field *f);
/// A painting as bytes, all of it but what was found on the model; and back, for a layout whose pixels are of `faces`: NULL when it is none.
void again_pack(Mem *m, Bytes *to, const Painted *p);
Painted *again_unpack(ShelfRead *from, Ids faces, unsigned threads);

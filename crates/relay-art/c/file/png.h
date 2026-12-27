// PNG files. Read: every kind there is, of 1 to 16 bits, palettes and interlaced ones, what the Rust's reader (the crate png
// 0.18) takes and nothing it refuses. Written: the bytes the crate writes.
//
// Limits when read: a file says how large its picture is, and one of a few bytes can say 65535 x 65535. No room is made for more
// pixels than its packed bytes can hold (1032 for one), nor for more than 1 GB of them as they are asked for (16384 x 16384 of four
// bytes), which the crate would read. All that is beside the picture, and one row of it, take 64 MB together.
#pragma once
#include "file/flate.h"

#define PNG_MOST ((size_t)1 << 30)
typedef enum { PNG_GREY = 0, PNG_RGB = 2, PNG_PALETTE = 3, PNG_GREY_ALPHA = 4, PNG_RGBA = 6 } PngKind;
static inline unsigned png_channels(unsigned kind) { return kind == PNG_RGB ? 3 : kind == PNG_GREY_ALPHA ? 2 : kind == PNG_RGBA ? 4 : 1; }

/// Rows of packed pixels, each from a byte of its own; 16 bits with the high byte first.
typedef struct { uint32_t wide, high; uint8_t kind, bits; size_t row; Bytes px; } Png;
/// `as8`: as 8 bits a channel, with a palette looked up and what is seen through in a channel of its own, as the crate's
/// `normalize_to_color8`; else as the file has it.
bool png_read(Mem *m, const void *file, size_t n, bool as8, Png *out, Wrong *w);
/// The same as red, green, blue and how much of it is there, a byte each.
bool png_rgba(Mem *m, const void *file, size_t n, Png *out, Wrong *w);

/// QUICK packs with fdeflate's fixed code, SMALL with miniz at level 6: the crate's `Fast` and `Balanced`.
typedef enum { PNG_QUICK, PNG_SMALL } PngHow;
typedef struct {
    uint32_t wide, high;
    uint8_t kind, bits;            // no palettes
    PngHow how;
    bool srgb;                     // says it is sRGB, seen as a photograph is
    const char *key, *text;        // words of it, in Latin 1; none if null
} PngAsk;
bool png_write(Mem *m, const PngAsk *ask, const void *px, size_t n, Bytes *out, Wrong *w);

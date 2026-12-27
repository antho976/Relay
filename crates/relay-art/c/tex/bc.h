// src/tex/bc.rs in C: pictures as a graphics card holds them, BC7 for colour and ORM, BC5 for normals, a byte a pixel each,
// with their smaller copies, in a `.dds`. Of BC7's eight ways of writing a block four are tried: 6, 5, 1 and 3.
#pragma once
#include "tex/vec.h"

/// Four by four pixels, 0 to 255, each channel by itself.
typedef struct { float c[3][16]; } Block4;
typedef struct { uint8_t b[16]; } Packed;

/// What a file is of: colour for the eye (averaged as light, marked sRGB), numbers, or directions (made as long as one again).
typedef enum { OF_COLOR, OF_DATA, OF_NORMAL } PictureOf;

/// A block of a picture with nothing clear in it.
Packed bc_7(const Block4 *px);
/// Red and green, each by itself.
Packed bc_5(const Block4 *px);
/// How a linear colour is written, 0 to 1.
float tex_seen(float x);
/// A square picture packed, with all its smaller copies, added to `out`, which is of `mem`; its side is to be a power of two.
/// False, and nothing written, when `px` is not `side` by `side` or has no side.
bool bc_dds(Mem *mem, V3s px, size_t side, PictureOf of, unsigned threads, Bytes *out);

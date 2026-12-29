// An asset for weak machines, phones and the web: pictures a graphics card holds packed (.ktx2: ETC1S and UASTC for whatever card there is, ASTC for a phone's own),
// meshes packed as glTF allows, all of it drawn at once, in one small .glb. All of it is written here and read back here; nothing of it needs a library.
#pragma once
#include "base/safe.h"
#include "file/bytes.h"

// ---- ktx.c: pictures
/// Rows of four bytes a pixel, red first.
typedef struct { uint32_t wide, high; Bytes px; } SlimPic;
/// ETC1S: the smallest file, four bits a pixel on the card. UASTC: eight bits on the card, near to what it was, a file two to four times as large.
/// ASTC: what phones have, as it is; no program has to turn it into anything, and nothing but a phone can show it.
typedef enum { SLIM_ETC1S, SLIM_UASTC, SLIM_ASTC, SLIM_PLAIN } SlimHow;
/// Colour for the eye, directions, or numbers.
typedef enum { SLIM_COLOR, SLIM_NORMAL, SLIM_DATA } SlimIs;
typedef struct {
    SlimHow how;
    SlimIs is;
    int fine;              // 1 to 100: how much of a file it may be for how like it stays
    int side;              // of an ASTC block: 4, 5, 6 or 8 pixels
    bool clear, one;       // its fourth channel counts; without its smaller copies
    unsigned threads;
} SlimAsk;
/// NULL, or why not: its sides are multiples of four, no longer than 8192.
const char *slim_ktx(Mem *m, const SlimPic *of, const SlimAsk *ask, Bytes *out);
typedef struct { SlimHow how; uint32_t wide, high, levels, side; bool clear, seen; size_t card; } SlimTold;    // seen: sRGB; card: bytes on the graphics card
/// Any .ktx2 of one flat picture in those three ways, or of plain bytes, packed once more by Zstandard or not. `level`: 0 is the whole.
const char *slim_unktx(Mem *m, const uint8_t *p, size_t n, uint32_t level, SlimPic *out, SlimTold *told);

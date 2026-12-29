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

// ---- glb.c: whole models
/// What it is for says how much it may take: far away, a thing among others, one that is looked at, one with bones.
typedef enum { SLIM_AUTO, SLIM_FAR, SLIM_PROP, SLIM_HERO, SLIM_FIGURE, SLIM_CLASSES } SlimClass;
/// Of each model: triangles, the side of its sheet in pixels, kilobytes of the file.
typedef struct { const char *name; size_t tris; uint32_t side; size_t kb; } SlimBudget;
extern const SlimBudget slim_BUDGETS[SLIM_CLASSES];
typedef struct { const char *name; const uint8_t *p; size_t n; } SlimFile;      // a .glb, said plainly (probe_plain)
typedef struct {
    SlimClass class;
    size_t tris, kb;           // 0: as its class has them, times how many models there are
    uint32_t side;             // 0: its class's; 32 to 4096
    bool plain;                // for an engine that packs for itself: PNG, plain numbers, what is bumped into in its scene; nothing a reader of glTF 2.0 may not know
    const char *name;          // of the material where several models share one
    void *tiles;               // a GrainShelf (stuff/grain.h) with the fine tiles there are; NULL: they are drawn anew
    unsigned threads;
} SlimWant;
typedef struct { const char *name; size_t tris, points, tris_before, draws; size_t far[2]; double worked; } SlimThing;      // far: triangles of its sparser versions
LIST(SlimThing, SlimThings);
typedef struct { const char *is, *how; uint32_t wide, high; size_t bytes, card; } SlimPicture;
LIST(SlimPicture, SlimPictures);
LIST(const char *, SlimWords);
typedef struct {
    SlimThings things;
    SlimPictures pictures;
    size_t bytes, mesh, clips, card, draws, before;      // mesh, clips: bytes of the file; card: bytes on the graphics card, all of it; before: the files it was made of
    size_t kb;                                           // what it was to stay under
    SlimClass class;
    SlimWords notes;
} SlimReport;
/// One small .glb of one model or of many, which then stand in a row, each a node with its name, and share their sheets. `far`: for `plain`, its sparser versions as files of their
/// own (they wear what the first has, by name); else NULL, for they are in it. NULL or why not.
const char *slim_glb(Mem *m, const SlimFile *of, size_t n, const SlimWant *want, Bytes *out, Bytes far[2], SlimReport *told);

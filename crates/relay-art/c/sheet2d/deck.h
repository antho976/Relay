// Pictures for the screen, made many at once and all alike: icons, portraits, cards, sprites of a figure's clips, tiles, a paper doll's layers,
// a map. What a `render(..)` with set= asks for (read.c), what is done to the pictures the path tracer gives (paint.c, pixel.c), how they lie in
// one picture (pack.c) and the files that say where (tell.c). Who asks for each picture is set.h's.
//
//   DeckAsk a;  Json rest;
//   if (!deck_read(star, json, &a, &rest)) .. star_wrong(star)->why             // rest: the same without what is of the set alone
#pragma once
#include "file/bytes.h"
#include "render/opts.h"
#include "render/shoot.h"
#include "stuff/doc.h"

typedef enum { DECK_ICONS, DECK_PORTRAITS, DECK_CARDS, DECK_SPRITES, DECK_TILES, DECK_DOLL, DECK_MAP, DECK_KINDS } DeckKind;
typedef enum { DECK_BARE, DECK_SQUARE, DECK_CIRCLE, DECK_HEX, DECK_SHIELD, DECK_DIAMOND, DECK_CARD, DECK_SHAPES } DeckShape;
typedef enum { DECK_ISO, DECK_FLAT, DECK_HEXES, DECK_GRIDS } DeckGrid;
typedef enum { DECK_DRAWN, DECK_REAL, DECK_PLAN, DECK_STYLES } DeckStyle;
extern const char *const deck_kinds[DECK_KINDS], *const deck_shapes[DECK_SHAPES], *const deck_grids[DECK_GRIDS], *const deck_styles[DECK_STYLES];
LIST(const char *, DeckNames);

/// `width`: of its rim, a share of the picture's shorter side.
typedef struct { uint8_t shape; MaybeV3 back, rim; float width; } DeckFrame;
/// Pixels of the finished picture; `ink`: the edges within it too.
typedef struct { bool is, ink; V3 color; float width; } DeckLine;
/// `these`: the palette, or empty where `colors` are to be found for all of the set.
typedef struct { bool is; uint32_t colors; V3s these; float dither, steady; } DeckPixel;
/// What a thing of `of` says for itself.
typedef struct { const char *name, *title, *text, *pose; MaybeV3 back, rim; } DeckOne;
LIST(DeckOne, DeckOnes);
typedef struct { const char *of[2]; } DeckBlend;
LIST(DeckBlend, DeckBlends);
typedef struct {
    uint8_t kind, grid, style;
    DeckFrame frame;
    DeckLine line;
    DeckPixel pixel;
    uint32_t gap;
    bool apart, godot, unreal;       // each picture a file too; the files of one engine
    bool same;                       // all at one scale
    DeckNames clips;                 // empty: all there are
    const Json *layers;              // of a doll, what lies on it by itself: names, or {name: [names]}; NULL: all it has on
    Floats ways;                     // degrees; empty: as many as the kind has
    float fps, cell;                 // cell: a tile's side in metres
    bool mirror, blend;
    DeckBlends blends;      // grounds that go over into each other; empty with `blend`: each with the next
    MaybeF metre;                    // pixels a metre has
    bool has_area;
    float area[4];                   // of a map: from X and Y to X and Y
    DeckOnes ones;                   // one for each of `of`
} DeckAsk;
/// `v`: all of an ask, its `set` in it. `rest`: what is left of it for c/ask. False: what is wrong was told to `s`.
bool deck_read(Star *s, const Json *v, DeckAsk *out, Json *rest);

// ---- paint.c: on pictures in linear light, times how much is there
/// How far each pixel is from the nearest that is there, in pixels; 0 in one that is.
Floats deck_far(Mem *m, const Print *p, float there);
/// A line round what is there, under it.
void deck_outline(Mem *m, Print *p, V3 color, float width);
/// Lines where the shape breaks off or folds: `normal` and `depth` as c/ask's relief has them, `deep` metres from the nearest to the farthest.
void deck_ink(Mem *m, Print *p, const Print *normal, const Print *depth, float deep, float fold, V3 color, float width);
/// Behind it a plate of a shape with a rim, and it on that.
Print deck_framed(Mem *m, const Print *p, const DeckFrame *f, const DeckOne *one, float px);
/// Where in a card its picture is: left, top, wide, high.
void deck_window(const size_t size[2], size_t out[4]);
Print deck_carded(Mem *m, const Print *p, const size_t size[2], const DeckFrame *f, const DeckOne *one, float px);
/// Letters about a middle, no wider than `wide`: made smaller for that. `serif`: which font.
void deck_text(Print *p, const char *words, bool serif, float x, float y, float size, float wide, V3 color);
Print deck_flipped(Mem *m, const Print *p);
/// What stands before what: `b` over `a`.
void deck_over(Print *a, const Print *b);

// ---- pixel.c
typedef struct { float c[3]; } DeckLab;                                   // OKLab, where as far is as different to the eye
DeckLab deck_lab(V3 linear);
V3 deck_unlab(DeckLab c);
LIST(DeckLab, DeckLabs);
/// A picture as pixel art has it before it has its colours: of each pixel whether it is there, by most of it, and its mean colour.
typedef struct { size_t size[2]; Floats there; DeckLabs lab; } DeckCel;
LIST(DeckCel, DeckCels);
DeckCel deck_cel(Mem *m, const Print *p, size_t by);                     // by: how many times larger the picture is
/// The palette of all of them: `n` colours, or fewer where there are no more.
V3s deck_palette(Mem *m, const DeckCel *cels, size_t many, uint32_t n);
/// Each pixel's place in the palette from 1 on; 0: none is there. `before`: the picture before it of the same clip, or NULL: a pixel keeps its colour
/// where another is hardly nearer.
Ids deck_colored(Mem *m, const DeckCel *c, const V3s *palette, const DeckPixel *how, const DeckCel *was, const Ids *before);
Print deck_colors(Mem *m, const DeckCel *c, const Ids *of, const V3s *palette);
/// A line one pixel wide outside of it.
void deck_pixel_line(Ids *of, const size_t size[2], uint32_t color);
/// Of all pixels that are there in both, the share that changed its colour though what is under it hardly did.
float deck_crawl(const DeckCel *a, const Ids *of_a, const DeckCel *b, const Ids *of_b);

// ---- pack.c
/// One picture of the set. `clip`, `frame`: of an animation, or NULL. `at`: where it lies in the sheet, as large as `cut`, which begins at `off` in the
/// whole cell. `as`: the place in the list of the one it is the same as, its own if none.
/// `ground`: of a tile, its corners' grounds from 1 on, from the one at the top (or the top left) on clockwise; 0: it is none.
typedef struct { const char *name, *clip; uint32_t frame; uint8_t ground[4]; float pivot[2]; Print pic, normal; size_t size[2], off[2], cut[2], at[2], as; } DeckCell;
LIST(DeckCell, DeckCells);
/// `trim`: what is clear round them is left out and they lie close; else in rows, all as large. NULL, or why not.
const char *deck_pack(Mem *m, DeckCells *c, size_t gap, bool trim, size_t size[2]);
/// All in one, straight colours; `hard`: exactly those that are given. The clear round each has its colour, so no dark edge shows where it is made smaller.
Bytes deck_sheet(Mem *m, const DeckCells *c, const size_t size[2], bool hard, bool normals, unsigned threads);
Bytes deck_png(Mem *m, const Bytes *rgba, const size_t size[2]);

// ---- tell.c
typedef struct { const char *name; float fps; bool loop; } DeckClip;
LIST(DeckClip, DeckClips);
typedef struct {
    const DeckAsk *ask;
    const char *name, *image;        // of the set, and the picture's file
    size_t size[2];
    const DeckCells *cells;
    DeckClips clips;
    float metre;                     // 0: not told
    V3s palette;
    size_t tile[2];                  // a tile's own, without what stands on it
    DeckNames grounds;               // of tiles, by their numbers less 1
    V3s tones;                       // the mean colour of each
    Doc *more;                       // put into meta; or NULL
    Doc *marks;                      // of a map, what is where in it; or NULL
} DeckTold;
/// As TexturePacker's "JSON hash" has it, which Phaser, Pixi, Unity's importers and Unreal's Paper2D read.
Bytes deck_json(Mem *m, const DeckTold *t);
/// Resources of Godot 4: SpriteFrames for what moves and for icons (one animation each), a TileSet for tiles.
Bytes deck_tres(Mem *m, const DeckTold *t);
/// A scene with what moves, its feet at the scene's origin; `layers`: of a doll, the names its animations begin with. Nothing where no clip is.
Bytes deck_tscn(Mem *m, const DeckTold *t, const char *frames);

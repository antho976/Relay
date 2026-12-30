// What src/tex/mod.rs calls Texture, Tile, Set, Mat and Maps, in C: what a recipe asks to be painted, and the pictures that come of it.
#pragma once
#include "paint/way.h"
#include "tex/tone.h"

typedef struct { const char *name; Coats coats; } Mat;
LIST(Mat, Mats);
LIST(const char *, Words);
/// So many times the usual pixels a metre for a material.
typedef struct { const char *name; double by; } Dense;
LIST(Dense, Denses);

/// Which way green points in the normal map beside the model: down for Unreal, up for Godot. In a `.glb` it is always up.
typedef enum { GREEN_UNREAL, GREEN_GODOT } Green;
/// Where the pictures go: in the .glb; beside it; the same, the normal map in 16 bits; both; beside it, packed (tex/bc.h).
typedef enum { OUT_GLB, OUT_PNG, OUT_PNG16, OUT_BOTH, OUT_DDS } OutTo;

/// Some of a model's materials, painted on a picture of their own.
typedef struct { const char *name; Words mats; uint32_t size, margin; bool keep; } SheetSet;
LIST(SheetSet, SheetSets);
/// `a.texture(...)`.
typedef struct {
    Mats mats;
    Coats over;                    // over every material
    uint32_t size, margin;
    bool is_auto;                  // no size was said
    uint32_t quick, shown;         // for a draft: no larger; for a picture so many pixels long that shows all of it; 0 for not said
    bool rough;                    // it is on a model for a quick look
    double cage;                   // 0 for not said
    Denses dense;
    bool keep;                     // the UVs the parts have
    bool alike;                    // what lies over one another on them means to
    double grain;                  // how strong the fine tiles are over it
    Green green;
    OutTo out;
    bool lightmap;
    SheetSets sets;
} Sheet;
/// A repeating picture: `tex.tile(...)`.
typedef struct { const char *name; uint32_t size; double metres; Coats coats; Green green; OutTo out; } TileAsk;

/// PIC_NORMAL green up; PIC_ORM red occlusion, green roughness, blue metal; PIC_HEIGHT and PIC_EDGE for looking at only; PIC_GRAIN
/// which fine tile lies where; PIC_CLEAR how much of its glass is glass (red, as glTF reads it; the other two the same). They keep these numbers in files.
typedef enum { PIC_COLOR, PIC_NORMAL, PIC_ORM, PIC_GLOW, PIC_HEIGHT, PIC_EDGE, PIC_GRAIN, PIC_CLEAR, PIC_KINDS } PicIs;
typedef struct { PicIs is; Bytes png; } Pic;
LIST(Pic, Pics);
/// What an agent is told of a texture. `missed` and `cage` only where there was a detailed model (`has_high`).
typedef struct {
    uint32_t size;
    size_t pieces, overlaps, outside;
    float coverage, stretch, worst_stretch, px_per_m;
    bool has_high;
    float missed, cage;
    Words unpainted;
    float mean, dark, light, memory_mb, uv_ms, bake_ms, paint_ms;
    Words notes;
    const char *flaws;             // of what was baked onto it (paint/proof.c): a line each, its check, what is so and what mends it, a tab between; NULL and "" for none
} Said;
typedef struct Maps Maps;
LIST(Maps, MapsList);
/// The pictures of one model, as PNG files, and what is said of them.
struct Maps {
    uint32_t size;
    const char *material;
    Green green;
    OutTo out;
    Pics files;
    Said said;
    bool grained, over;            // over: a sheet of marks, seen through where none of them is
    float metres, strength;        // the picture goes across; of its fine tiles
    MapsList others;               // the model's other sets
};
const Bytes *sheet_pic(const Maps *m, PicIs is);     // NULL when there is none
/// The set a material is painted with; NULL for none.
const Maps *sheet_of(const Maps *m, const char *material);
bool sheet_holes(const Maps *m);                     // its colour picture says where it is not there
size_t sheet_bytes(const Maps *m);                   // of this set and the others
/// `SM_Axe` is painted with `M_Axe`: the name without what stands before it.
const char *sheet_bare(const char *name);

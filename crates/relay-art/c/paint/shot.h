// src/tex/shot.rs in C: pictures of a painted model as a game would light it, ray by ray and with no window, read from the very files that are
// exported; and its pictures and its layout themselves, laid out side by side.
#pragma once
#include "paint/sheet.h"
#include "paint/uv.h"

/// SHOT_TEXTURED lit, with all its maps; SHOT_CLAY the same with one grey for its colour; SHOT_CHECKER squares of 64 pixels; SHOT_UV where each
/// face lies in the picture (`shot_layout`); SHOT_MAPS all the pictures side by side, and one of them each (`shot_maps`).
typedef enum { SHOT_TEXTURED, SHOT_CLAY, SHOT_CHECKER, SHOT_UV, SHOT_MAPS, SHOT_COLOR, SHOT_NORMAL, SHOT_ORM, SHOT_AO, SHOT_ROUGH, SHOT_METAL, SHOT_HEIGHT, SHOT_EDGE, SHOT_GLOW, SHOT_KINDS } ShotShow;
extern const char *const shot_shows[SHOT_KINDS];
/// SHOT_SHEET: front, side, top and three-quarter, two by two. SHOT_SOLID: three-quarter, in depth.
typedef enum { SHOT_SHEET, SHOT_FRONT, SHOT_SIDE, SHOT_TOP, SHOT_SOLID } ShotViews;
/// Where a picture is taken from. `zoom`: how many times larger than all of it; `at`, where `is_at`: what is in the middle.
typedef struct { float turn, tilt, zoom; bool is_at; V3 at; } ShotEye;
static inline ShotEye shot_eye(void) { return (ShotEye){.turn = 35.f, .tilt = 25.f, .zoom = 1.f}; }

/// What a material is beyond its pictures, as `Stuff::guess` tells it of one that was said; `is` false for one of which nothing was.
typedef struct { bool is; D3 color, glow; double rough, metal, power, sheer, glass, cut; } ShotStuff;
LIST(ShotStuff, ShotStuffs);
/// A finished model: `stuffs` one for each of `mats`, or none at all; `maps` NULL for one without pictures. Its mesh is of triangles.
typedef struct { const Mesh *mesh; Words mats; const Maps *maps; ShotStuffs stuffs; } ShotOf;

/// A part of a picture: `across` and `up` in metres, where `flat`; `area`: x, y, how wide and how high.
typedef struct { const char *view; bool flat; float across, up; uint32_t area[4]; } ShotPane;
LIST(ShotPane, ShotPanes);
typedef struct { uint32_t wide, high; Bytes rgba; ShotPanes panes; } ShotPicture;

/// These give NULL, or why there is no picture.
/// A painted model lit, one view or the sheet of four; `size` 64 to 4096.
const char *shot_lit(Mem *m, const ShotOf *f, ShotShow show, ShotViews views, uint32_t size, ShotEye eye, unsigned threads, ShotPicture *out);
/// The pictures themselves: one, or all in a sheet. Of a model with several sets each has its own, named by its material.
const char *shot_maps(Mem *m, const Maps *maps, ShotShow show, uint32_t size, unsigned threads, ShotPicture *out);
/// Where each face lies in the picture, or in each of its sets' pictures: pieces in their own colours, red where two lie on one place.
const char *shot_layout(Mem *m, const ShotOf *f, uint32_t size, unsigned threads, ShotPicture *out);
/// A tile's slab to be lit, `metres` twice each way, so its seams show if it has any. Its one material is the tile's.
Mesh shot_slab(Mem *m, float metres);

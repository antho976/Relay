// What the files of c/far share.
#pragma once
#include "far/far.h"
#include "far/things.h"
#include "paint/bake.h"

// ---- look.c: what a ray finds on the things
typedef struct { RenderScene s; World dark; Box3 box; float glow; } AfarScene;
typedef struct { const AfarThing *of; Xf at; } AfarPut;
LIST(AfarPut, AfarPuts);
AfarScene *afar_scene(Mem *m, const SceneTables *tables, AfarPuts of, unsigned threads);
/// A place on a surface: how far off, its colour (linear), the way it faces (to who looks), and the rest a game's material has.
typedef struct { float t; V3 at, color, n, glow; float rough, metal; bool leaf; } AfarMet;      // leaf: of a sheet with holes, one of many that lie over each other
/// `wide`: how many metres are seen at once; `luck`: 0 to 1, what is part there is met by it.
bool afar_look(const AfarScene *s, V3 o, V3 d, float far, float wide, float luck, AfarMet *out);
/// How open to the sky a place is: 0 to 1. `near`: the same for what is close by alone, as leaves shade each other; or NULL.
float afar_open(const AfarScene *s, V3 at, V3 n, float reach, uint32_t dice, uint32_t rays, float *near);

// ---- sheet.c: pictures of what rays find
/// Each pixel's four pictures as bytes. `out`: how far out of the picture's plane.
typedef struct { uint32_t side; Rgbas color, normal, orm, glow; bool glows; } AfarPics;
AfarPics afar_pics(Mem *m, uint32_t side, bool glows);
/// What the rays of one pixel came to, added up.
typedef struct { float n, all; V3 color, way, glow; float rough, metal, out, shade, leaf, lit; } AfarSum;
void afar_add(AfarSum *a, const AfarMet *met, V3 way, float out);
void afar_dot(AfarPics *p, size_t at, const AfarSum *a, float glow);
/// One picture of a sheet: seen from `way`, `half` metres each way round `mid`, at `x`, `y` of the sheet, `cell` pixels.
typedef struct { const AfarScene *of; V3 way, right, up, mid; float half[2], reach; uint32_t x, y, cell[2]; } AfarShot;
LIST(AfarShot, AfarShots);
void afar_shoot(AfarPics *p, const AfarShots *all, float glow, unsigned threads);
/// Colour carried on into what is empty, so that smaller copies have no dark rims.
void afar_filled(AfarPics *p, unsigned threads);
/// The pictures as files, those of the normals and the rest half as large.
Maps afar_maps(Mem *m, const char *material, AfarPics *p, unsigned threads);

// ---- shape.c: the meshes
/// A picture standing in the room: `half` its size each way, `lo` to `hi` (0 to 1) what of it is there. `at`, `cell`: where its lower left lies on the
/// sheet and how large, v up. `shift`: put to the u of "uv2", which is a corner's place in the picture: 2 and more is a card the shaders leave out.
typedef struct { V3 mid, right, up; float half[2]; V2 at, cell, lo, hi; float shift; } AfarCard;
LIST(AfarCard, AfarCards);
Mesh afar_cards(Mem *m, const AfarCards *all);
/// A closed skin round the `solid` faces of a thing, all that is hollow filled and all openings under `shut` metres shut, `cell` metres fine, of about
/// `tris` triangles (0: as few as hold it within `off` metres), without what lies on the ground. `onto`: it lies on the thing itself, and not round
/// about it as a crown's does.
Why afar_skin(Mem *m, const Mesh *of, Flags solid, float cell, float shut, uint32_t tris, float off, bool onto, unsigned threads, Mesh *out);
/// Says in the layer "far" what no other place of the mesh does.
void afar_told(Mem *m, Mesh *mesh, const AfarFacts *f);
void afar_layers(Mem *m, Mesh *mesh, const V2s *uv, const V2s *uv2, const V3s *normal, const V4s *tangent);

// ---- like.c
/// Of 1: how much of the two outlines is one, how near the colours are where both are, and how much of it there is beside the thing itself.
typedef struct { float outline, color, much; } AfarLike;
/// `mesh`, or the `sheet` of one that turns: held against the thing itself from nine places `metres` off.
AfarLike afar_like(const AfarScene *real, const AfarScene *mesh, const AfarSheet *sheet, float metres, unsigned threads);
/// What was made, held so from where it takes over: `mesh` with the pictures on it, or NULL where it is they that turn.
void afar_held(const AfarScene *real, const Mesh *mesh, const AfarPics *p, AfarFacts *f, unsigned threads);

// ---- whole.c: cards and whole quarters, whose pictures lie as they fit
typedef struct { const AfarThing *of; bool cards, crown; } AfarKind;       // crown: leaves, that a skin goes round with holes in it
LIST(AfarKind, AfarKinds);
Why afar_whole(Mem *m, const SceneTables *tables, const RStand *st, const AfarKinds *kinds, const AfarPuts *puts, const char *material, unsigned threads, Mesh *mesh, Maps *maps, AfarFacts *f);
Why afar_impostor(Mem *m, const SceneTables *tables, const RStand *st, const AfarThing *of, const char *material, unsigned threads, Mesh *mesh, Maps *maps, AfarFacts *f);
Why afar_turning(Mem *m, const SceneTables *tables, const RStand *st, const AfarThing *of, const char *material, unsigned threads, Mesh *mesh, Maps *maps, AfarFacts *f);
/// From how far off a pixel of so many metres is one of a screen 1,080 high that sees 60 degrees.
#define AFAR_EVEN 935.f

static inline float afar_unit(uint32_t *dice) { *dice = *dice * 747796405u + 2891336453u; const uint32_t w = ((*dice >> ((*dice >> 28) + 4)) ^ *dice) * 277803737u; return (float)((w >> 22 ^ w) >> 8) / 16777216.f; }

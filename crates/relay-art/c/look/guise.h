// Another look than real, chosen once and kept by all in a game: low poly, hand painted, toon, clay, paper, voxels, old console. A recipe says
// `look("toon")`, or a project's art.toml `[look]`; every asset, person, beast and place of it is then made as it always is, and last of all given
// that look here: its form, its pictures, and what its materials are to an engine (`RStuff.bands`, `ink`, `crisp`).
//
// So nothing that makes a thing knows of looks, and what is new in the tool has them too. This part knows neither an asset's words nor a
// figure's: a thing is handed in as a `Guised` and comes back as one (make/looked.c for assets, look/body.c for figures).
#pragma once
#include "file/bytes.h"
#include "mesh/mesh.h"
#include "stuff/said.h"

typedef enum { GUISE_REAL, GUISE_LOWPOLY, GUISE_PAINTED, GUISE_TOON, GUISE_CLAY, GUISE_PAPER, GUISE_VOXEL, GUISE_RETRO, GUISE_KINDS } GuiseIs;
extern const char *const guise_names[GUISE_KINDS];
GuiseIs guise_is(const RGuise *l);                        // GUISE_REAL for NULL
/// What a look is when nothing more is said of it. False: there is no such look.
bool guise_usual(Text kind, RGuise *out);
/// A palette by its name, in linear light; false: there is none.
enum { GUISE_PALETTES = 8 };
extern const char *const guise_palettes[GUISE_PALETTES];
bool guise_palette(Mem *m, Text name, D3s *out);
/// Whether all its colours lie in the one small picture that every thing of the game shares, and it has no picture of its own.
bool guise_swatched(GuiseIs is);

// ---- a thing
typedef enum { GUISE_COLOR, GUISE_NORMAL, GUISE_ORM, GUISE_GLOW, GUISE_PICS } GuisePic;
/// The pictures of one material, as PNG files; none where there is no `p`.
/// tint: its colours are light alone, and the corners of the mesh have the colour (a crowd's).
typedef struct GuiseSheet { const char *material; uint32_t size; Bytes pic[GUISE_PICS]; bool tint; } GuiseSheet;
LIST(GuiseSheet, GuiseSheets);
LIST(const char *, GuiseWords);
/// What moves a point: up to eight bones and how much each, as c/rig has it.
enum { GUISE_HANGS = 8 };
typedef struct { struct { uint16_t bone; float by; } c[GUISE_HANGS]; } GuiseHang;
LIST(GuiseHang, GuiseHangs);
typedef struct { uint32_t v; V3 by; } GuiseMove;
LIST(GuiseMove, GuiseMoves);
LIST(GuiseMoves, GuiseMorphs);
/// `mesh` is all of triangles, with corner `normal`, `uv` and `color` and face `mat`. `hangs`: one a point, none for what stands still; `joints`: where
/// each bone begins and `parents` the one it hangs on (UINT32_MAX: none), and which of them a stiff body has as one (`stiff`).
typedef struct {
    const char *name;
    Mesh mesh;
    GuiseWords mats, threads;                               // threads: which of `mats` are strips with hair drawn on them
    GuiseSheets sheets;
    RStuffs worn;
    GuiseHangs hangs; GuiseMorphs morphs;
    V3s joints; Ids parents, stiff, fine;                   // fine: which bones are of a head or a hand: what is looked at closest
} Guised;
/// What a name alone says of a material that is not painted, which who asks knows: its colour, how rough and how much of a metal.
typedef struct { const void *of; void (*tint)(const void *of, const RStuffs *worn, const char *mat, V3 *color, float *rough, float *metal, V3 *glow); } GuiseHelp;

/// Tufts of a coat that hardly stand out of the skin they grow from are left away: in few colours they are patches with a rim.
void guise_shorn(Mem *m, Guised *io);
/// Of a picture of colours how light it is all in all, and the share of it that is nearly black and nearly white.
void guise_light(const Bytes *png, float *mean, float *dark, float *light);
/// What GuiseHelp asks, by what is said of a material and by its name; `of` is a StuffHelp.
void guise_tint(const void *of, const RStuffs *worn, const char *mat, V3 *color, float *rough, float *metal, V3 *glow);

/// Gives `from` the look: `share` 1 for the thing itself, less for a sparser version of it, made anew from the same. What comes back lies in `m`.
/// NULL, or why it cannot be.
const char *guise_onto(Mem *m, const RGuise *look, const Guised *from, float share, const GuiseHelp *help, unsigned threads, Guised *out);
/// A body of so few faces that one of them turns over where a limb folds: `at`, where its points are in each of `many` poses; what is seen from behind
/// in one of them gets a back.
void guise_turned(Mem *m, const RGuise *look, Guised *io, const V3s *at, size_t many, unsigned threads);
/// How many sparser versions one of so many triangles has, and the share of each. `again`: each is made anew by `guise_onto`; else it is what came of
/// that with fewer triangles, and wears the same pictures.
size_t guise_shares(GuiseIs is, size_t tris, float out[4], bool *again);
/// What an engine is to know of its materials beyond their pictures: steps of light, hard pixels.
void guise_dressed(Mem *m, const RGuise *look, Guised *io);
/// The outline of one whose pictures are done: more triangles, turned inside out, of a material by itself. Nothing where the look has none.
void guise_inked(Mem *m, const RGuise *look, Guised *io, unsigned threads);
/// A picture that repeats, in the look; the same files where the look paints none.
const char *guise_tile(Mem *m, const RGuise *look, GuiseSheet *io, double metres, unsigned threads);
// ---- a crowd (c/folk), where all wear one set of pictures and each has his colours in his points (look/body.c makes one of them over)
/// The sheet all of them share in the look: `from`, light alone, painted over, `across` metres a side; or the swatches or the card that everything
/// wears. NULL, or why it cannot be.
const char *guise_crowd_sheet(Mem *m, const RGuise *look, const GuiseSheet *from, const char *material, double across, unsigned threads, GuiseSheet *out);
/// A colour of somebody's as the look has it, for what is multiplied with that sheet.
D3 guise_crowd_color(const RGuise *look, D3 c);
/// Whether the look makes his form anew and reads his colours off `from`, or keeps his form and paints the sheet.
bool guise_crowd_formed(GuiseIs is);
/// How often a second what moves stands anew; 0: always.
double guise_held(const RGuise *l);

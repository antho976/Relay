// src/tex/cover.rs in C: a material that lies on things by how they face and where they are. Here is what a recipe is told of one; the
// pictures are tiles.
#pragma once
#include "recipe/recipe.h"

enum { COVER_KINDS = 54, COVER_LAID = 3, COVER_MOST = 4 };      // the most stuffs one cover has
extern const char *const cover_names[COVER_KINDS];
typedef struct { const char *of, *color; double metres; D2 up; double share, patch, low, bed, path; } CoverOver;
/// A ready one: what it is of, in which colour (NULL: its own) and how large; what lies on it; bands, band, streaks, uneven, wear, dirt.
typedef struct { const char *name, *of, *color; double metres; size_t n; CoverOver over[3]; double by[6]; const char *stain; } CoverReady;
const CoverReady *cover_ready(Text kind);        // NULL for none
/// Whether a ready one goes along what it is on.
bool cover_along(Text kind);
/// How much of straw a stuff has by itself.
double cover_dries(Text word);
/// Stuffs that are a wall with its joints: the word in this list, or NULL.
const char *cover_laid(Text word);
RCoat cover_coat(double metres, D2 up);

/// A stuff before it is a tile; `word` is what it is called in its tile's name.
typedef struct { RLayers layers; Text word; RCoat coat; } CoverStuff;
typedef struct {
    void *of;
    /// Its colour and roughness on the whole, from a picture of it 48 pixels wide (src/tex/cover.rs, `mean`): whoever draws tiles hands it in.
    void (*mean)(void *of, const RLayers *layers, double metres, double out[4]);
    /// A ready stuff by its name and colour (src/tex/mats.rs), false for none; whether a part is built block by block (src/world).
    bool (*made)(void *of, Mem *m, const char *name, D3 color, uint32_t seed, RLayers *out);
    bool (*in_blocks)(void *of, const RShape *s);
} CoverHelp;
/// Makes a cover's stuffs into tiles of the recipe. One stuff that two covers have is one tile.
void cover_settle(Mem *m, RRecipe *r, const RCover *of, const CoverStuff *stuffs, size_t n, uint32_t size, const CoverHelp *h);
/// What is modelled block by block has its joints from that alone: its rock is then that of one block.
void cover_unlaid(Mem *m, RRecipe *r, const CoverHelp *h);
/// What it is as one plain colour and roughness: red, green, blue, rough.
void cover_plain(const RCover *c, double out[4]);
/// As the manifest tells the game's importer.
void cover_said(JsonOut *o, const RCover *c);
/// The mean of a tile's two pictures, four bytes a pixel, as `mean` has it; NULL for one that is not there.
void cover_mean(const uint8_t *color, const uint8_t *orm, size_t pixels, double out[4]);

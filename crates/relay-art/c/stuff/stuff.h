// src/tex/stuff.rs in C: what a material is beyond its colour: whether it glows, is seen through, lets light wander in it, or has a coat
// or a nap. Told to a .glb in glTF's own words, and to a game's importer by the manifest.
#pragma once
#include "recipe/recipe.h"
#include "stuff/doc.h"

/// Ready ones: what `like=` may be. `out` as the Rust has it, without a name; false for no such word.
enum { STUFF_KINDS = 47 };
extern const char *const stuff_names[STUFF_KINDS];
bool stuff_like(Text kind, RStuff *out);

/// What a name alone says of a material: src/render/material.rs, `by_name`, which whoever uses this hands in.
typedef struct { float color[3], metal, rough, glass; } StuffGuess;
typedef struct {
    void *of;
    StuffGuess (*guess)(void *of, Text name);
    bool (*winged)(void *of, const RBeastRecipe *b);                                       // src/rig/beast
    const char *(*near)(void *of, Text name, const Text *names, size_t n, size_t *long_);   // starlib::nearest, NULL for none
} StuffHelp;

typedef struct { D3 color; double rough, metal; } StuffPlain;
/// Its colour, how rough and how much a metal, with what it does not say taken from its name.
StuffPlain stuff_guess(const RStuff *s, const StuffHelp *h);
bool stuff_two_sided(const RStuff *s);
/// How light a cloth's nap is, of its colour.
double stuff_nap(double x);
/// A model's name without `SM_`, `SK_`, `S_`, `M_`.
Text stuff_bare(Text name);

/// Says all of it of a material of a .glb; what is painted keeps its pictures.
void stuff_onto(Mem *m, const RStuff *s, const StuffHelp *h, Doc *mat);
/// What a game's material needs to look so.
Doc *stuff_needs(Mem *m, const RStuff *s);
/// What a painted material keeps of what was `said` of it.
Doc *stuff_over(Mem *m, Doc *said, Doc *painted);
bool stuff_is_said(const Doc *mat);
/// A colour of points that is no colour, put where no viewer looks for one; `accessors` and `views` apart from their file.
void stuff_uncoloured(Mem *m, Doc *file, Doc *accessors, Doc *views);
/// glTF wants the extensions a file uses named at its top.
void stuff_listed(Mem *m, Doc *file);
/// Takes out of its materials what is said to be nothing: glTF knows no null.
void stuff_unsaid(Doc *file);
/// A .glb whose materials are what was said of them; the same bytes where nothing was. `leaves` has two pictures drawn: `leaf_pictures`.
void stuff_dressed(Mem *m, const uint8_t *glb, size_t n, const RStuffs *of, const StuffHelp *h, Bytes *out);

/// What each material of a model's file is, by its name there. `t` may be NULL.
RStuffs stuff_worn(Mem *m, Text model, const RTexture *t, const RStuffs *all);
/// Gives every asset and figure what it is made of, once the whole recipe is read; false with where and why.
bool stuff_settle(Mem *m, RRecipe *r, const RStuffs *all, const StuffHelp *h, RSpan *at, Text *why);
/// The one colour that a scan is nearest to, as it is tinted.
D3 stuff_scan_plain(const RPaintScan *s);
D3 stuff_print_plain(const RPrint *p);
/// The middle of the colours that strokes have, or places.
D3 stuff_brush_plain(const RPaint *p);
/// A painted material as one colour, one roughness and one metal; false when it has no colour.
bool stuff_plainly(Text name, const RMat *mat, RStuff *out);

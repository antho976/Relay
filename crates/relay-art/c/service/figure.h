// The calls about things that move: what a figure is and what is wrong with it (`rig`), a strip of pictures or a film of it (`film`), and a
// file read in and written out as one a game takes (`convert`). The C of src/rig/calls.rs.
//
// Its words are those of c/rig, which do not stand beside those of c/make and of service/in.h: moves.c, which knows those, asks here and hands
// in where a recipe's figure comes from.
#pragma once
#include "fig/ask.h"
#include "fig/maps.h"
#include "tree/tree.h"
#include "view/film.h"

struct Figure;
/// Everything of a call. What it says goes to `m`, and all that is only looked at to `own`, which whoever asks closes when it is over.
typedef struct {
    Mem *m, *own;
    const Tree *req;
    const char *root;
    unsigned threads;
    void *of;
    /// A recipe's figure, as much of it as `want` says; `unmade`: the clips left out. False with `wrong`.
    bool (*made)(void *of, const char *rel, const char *name, const FigWant *want, struct Figure *out, FigMaps *maps, FigNotes *unmade, Tree **wrong);
    FilmBy film;
    Tree *wrong;
} FigureCall;
Tree *service_rig(FigureCall *k);           // each NULL with `wrong`
Tree *service_film(FigureCall *k);
Tree *service_convert(FigureCall *k);
/// A file's (.glb, .fbx) or a recipe's figure, with its bones. NULL is the only one of the recipe.
bool service_figure(FigureCall *k, const char *rel, const char *name, const FigWant *want, struct Figure *out, FigMaps *maps, FigNotes *unmade);
/// A figure in a few lines: its size, its faults, a line a clip. `tree`: its bones too, however many.
Tree *service_figure_said(FigureCall *k, const struct Figure *f, bool tree);

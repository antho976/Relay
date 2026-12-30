// The calls about things that move: what a figure is and what is wrong with it (`rig`), a strip of pictures or a film of it (`film`), and a
// file read in and written out as one a game takes (`convert`). The C of src/rig/calls.rs.
//
// Its words are those of c/rig, which do not stand beside those of c/make and of service/in.h: moves.c, which knows those, asks here and hands
// in where a recipe's figure comes from.
#pragma once
#include "fig/ask.h"
#include "fig/maps.h"
#include "paint/shelf.h"
#include "tree/tree.h"
#include "view/film.h"

struct Figure;
/// Everything of a call. What it says goes to `m`, and all that is only looked at to `own`, which whoever asks closes when it is over.
typedef struct {
    Mem *m, *own;
    const Tree *req;
    const char *root;
    unsigned threads;
    Shelf *shelf;                        // where what was found of a clip is kept; NULL, or one without a folder: nowhere
    void *of;
    /// A recipe's figure, as much of it as `want` says; `unmade`: the clips left out. False with `wrong`.
    bool (*made)(void *of, const char *rel, const char *name, const FigWant *want, struct Figure *out, FigMaps *maps, FigNotes *unmade, Tree **wrong);
    FilmBy film;
    Tree *wrong;
    bool bought;                         // the figure is a file another tool wrote (service_figure sets it): its findings are judge_bought's
    const char *const *more; size_t asks; // the kinds of findings that are asked for by name, or `all`
    bool filed;                          // the figure asked for last came from a file as it is, not from a recipe
} FigureCall;
const char *figure_mark(const FigureCall *k, const char *but);           // folder_mark of the call
Tree *service_rig(FigureCall *k);           // each NULL with `wrong`
Tree *service_film(FigureCall *k);
/// Of a .glb: its points, triangles and pictures as numpy reads them, and what is where in it. NULL or why not.
const char *service_numbers(Mem *m, const uint8_t *file, size_t n, const char *name, unsigned threads, Bytes *out, Tree **said);
Tree *service_convert(FigureCall *k);
Tree *service_trace(FigureCall *k);
/// trace.c: the same of as much of the figure as `want` says; that and what was left out of it in `made` and `unmade`.
Tree *service_traced(FigureCall *k, const FigWant *want, FigNotes *unmade, const struct Figure **made);
/// A file's (.glb, .fbx) or a recipe's figure, with its bones. NULL is the only one of the recipe.
bool service_figure(FigureCall *k, const char *rel, const char *name, const FigWant *want, struct Figure *out, FigMaps *maps, FigNotes *unmade);             // the last two may be NULL
/// A figure in a few lines: its size, its faults, a line a clip. `tree`: its bones too, however many.
Tree *service_figure_said(FigureCall *k, const struct Figure *f, bool tree);
/// A file (.glb, .fbx) in the same lines. NULL without `wrong` when it is one still thing: a .glb with neither bones nor clips.
Tree *service_file_said(FigureCall *k, const char *rel);
Tree *service_file_torn(FigureCall *k, const char *rel);        // of a thing without bones: where one sees into it, as rig says it
/// What a clip tells a game, a list; NULL for nothing.
Tree *service_events(Mem *m, const struct Figure *f, size_t clip);

// ---- whole.c: a recipe's figure with all of it, as a build and an export have it
/// How a cloth fell, in numbers: what is wrong with it is among the findings.
Tree *service_cloth_said(Mem *m, size_t points, double seconds, bool settled, double speed_mm, double stretch, double inside_mm, size_t crossings);
/// What a build says of it: its lines, how many triangles its sparser versions have, its cloth, what swings, its hair (which takes `hair_mb`).
Tree *service_measured(FigureCall *k, const FigAll *b, float hair_mb);
/// Its entry in a manifest, but for its name, file and key: `materials`, `strands`, `wears` and `accepted` are put in where they belong, NULL where
/// there is none.
typedef struct { Tree *materials, *strands, *wears, *accepted; } FigureWith;
void service_entry(FigureCall *k, const FigAll *b, const FigureWith *with, Tree *to);
/// Its .glb and those of its sparser versions, by the names of their files.
FigFiles service_glbs(Mem *m, const FigAll *b);
/// The whole for a file that is made small, no sparser than that.
Bytes service_for_small(Mem *m, const FigAll *b, size_t tris, size_t most_);
/// The same .glb with these pictures.
Bytes service_glb(Mem *m, const struct Figure *f, const FigMaps *maps);
/// Its hair by the strand for the engine's own groom, and what is said of it; NULL: it has none.
Tree *service_strands(Mem *m, const struct Figure *f, unsigned threads, FigFiles *out);
/// How many clips it has, and whether a hand of it holds something.
size_t service_moves(Mem *m, const struct Figure *f, bool *held);
/// Whether it has more triangles than its class may have, as a finding; NULL: no.
Tree *service_budget(Mem *m, const struct Figure *f, const char *class_, size_t most_);
/// The bones of these that are there.
FigNotes service_there(Mem *m, const struct Figure *f, const FigNotes *bones);
/// What it is as a mesh, for who asks for no more of it; as it stands.
typedef struct { const Mesh *mesh; const char *const *mats; size_t many; const char *const *hairy; size_t hair; } FigureMesh;
FigureMesh service_mesh(const struct Figure *f);
const Mesh *service_far(const FigAll *b, size_t i);                     // that of one of its sparser versions
/// What each number of its `part` layer is called, and which of the `worn` things its recipe put on that is, SIZE_MAX for none.
typedef struct { const char *name; size_t worn; } FigurePart;
LIST(FigurePart, FigureParts);
FigureParts service_parts(Mem *m, const struct Figure *f, size_t worn);

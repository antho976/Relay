// Whole figures from a recipe, as files: for who knows the words of c/make, which are not those of c/rig, so none of these are here.
//
//   FigFiles files = {0};
//   if (!fig_files(m, recipe, &ask, &files, &at, &why)) ..
#pragma once
#include "file/bytes.h"
#include "mesh/mesh.h"
#include "stuff/said.h"
#include "fig/paint.h"
#include "stuff/stuff.h"
#include "fig/built.h"
#include "look/guise.h"

struct Hollows; struct HeadLore; struct Figure;
/// What took long to make of a figure, kept for the next time this program starts (paint/shelf.h, by make/figure.c). A thing is known by its kind, by
/// all that a body is made from in `r`, and by `more`, 32 bytes, of what else it was made from; NULL: of nothing else.
typedef struct {
    bool (*had)(void *of, Mem *m, const RFigureRecipe *r, const char *kind, const uint8_t *more, Bytes *out);
    /// Made since `begun`; written by `fill` if that was long enough ago.
    void (*keep)(void *of, const RFigureRecipe *r, const char *kind, const uint8_t *more, double begun, bool (*fill)(Mem *m, Bytes *to, const void *what), const void *what);
    /// The same of what is no figure's own, known by all that is said of it (`is`).
    bool (*had_said)(void *of, Mem *m, const char *kind, Bytes is, Bytes *out);
    void (*keep_said)(void *of, const char *kind, Bytes is, double begun, bool (*fill)(Mem *m, Bytes *to, const void *what), const void *what);
    double (*now)(void);
    /// The same of what is known by a name and nothing more: what lies there is only ever a start, and each of its pieces says of itself what it
    /// was made from. Always written, over what was there.
    bool (*had_named)(void *of, Mem *m, const char *kind, Text name, Bytes *out);
    void (*keep_named)(void *of, const char *kind, Text name, bool (*fill)(Mem *m, Bytes *to, const void *what), const void *what);
    /// The same of what is known by all that it was made from, 32 bytes, whoever's it is: a skin with fewer triangles, what is seen of a face.
    bool (*had_known)(void *of, Mem *m, const char *kind, const uint8_t key[32], Bytes *out);
    void (*keep_known)(void *of, const char *kind, const uint8_t key[32], double begun, bool (*fill)(Mem *m, Bytes *to, const void *what), const void *what);
} FigShelf;
/// What is made elsewhere; fig/body.h has the words for it. `run`: whose recipe it is, for "did you mean".
typedef struct FigAsk {
    void *of; unsigned threads; Star *run;
    const struct HeadLore *(*lore)(void *of);
    bool (*part)(void *of, Mem *m, const RPart *p, const char *asset, uint32_t index, uint32_t slot, uint32_t inner, Mesh *out, const char **why);
    bool (*shape)(void *of, Mem *m, const RShape *s, Mesh *out, const char **why);
    bool (*bytes)(void *of, Text path, Bytes *out, const char **name);      // a file that was read and its name without its end; may be NULL
    void (*files)(void *of, uint8_t key[32]);                               // of every model file the recipe reads; may be NULL
    struct Hollows *hollows;
    const FigPaint *paint;
    const StuffHelp *stuffs;
    const FigShop *shop;
    struct FigCloths *cloths;                                               // what falls on its bodies (fig/fallen.h, made of this very ask)
    /// A figure's pictures done over in its look (c/look): as they go into files. `was`: what they were.
    void (*pictures)(void *of, Mem *m, const GuiseSheets *s, const FigMaps *was, bool godot, FigMaps *out);
    const FigShelf *shelf;                                                  // may be NULL: all is made each time
    /// One of a crowd (c/folk) as it stands, with `many` sparser versions and its pictures; those three may be NULL. NULL: nobody makes crowds here.
    bool (*folk)(void *of, Mem *m, const RFigureRecipe *r, struct Figure *out, struct Figure **lods, size_t *many, FigMaps *maps, const char **why);
} FigAsk;
/// The model in a file of any kind, for who asks for no more of it, and its materials.
bool fig_mesh_in(Mem *m, const uint8_t *p, size_t n, const char *name, Mesh *out, FigNotes *mats, const char **why);
/// Whether a .glb is bones and clips with no skin on them, as the libraries of clips give them.
bool fig_clips_alone(const uint8_t *p, size_t n);
typedef struct { const char *name; Bytes b; } FigFile;
LIST(FigFile, FigFiles);
/// `<name>.glb` and `<name>_LOD1.glb` and on, put to `out`. notes: what the figure says of itself.
/// What an answer needs of a figure (src/want.rs). {0}: all its clips; still: none; clips, `many` of them: those with those they start from, or all
/// when one is not there. Where cloth or hair swings all are made, for how it does in one hangs on the others.
typedef struct { bool still; const char *const *clips; size_t many; } FigWant;
enum { FIG_ANY_CLIP = 1, FIG_STILL = 2 };
/// What else lies on a shelf by its body, for a draft (src/engine.rs `figure_of`, "mend for a look" and "size"): "mended", what its clothes were
/// given for these clips; "mends", the last that they were given for any; "mark", 32 bytes that are others whenever one of those was written; and
/// "size", how large it was painted last. These say `more` of the last three.
void fig_mends_key(const RFigureRecipe *r, uint8_t key[32]);
void fig_size_key(const RFigureRecipe *r, uint8_t key[32]);
/// Whether these clips, with those they start from, are all it has.
bool fig_wants_all(const RFigureRecipe *r, const FigWant *want);
struct Figure *fig_room(Mem *m);                                        // where one can be put by who does not know what it is
/// The figure `fig_files` writes as <name>.glb, with its look and all its lists, and its pictures for fig_write. It points into `m` and into what
/// `ask` keeps; with its sparser versions, `many` of them in `lods`, `lent` what each has of the pictures of what hangs on it (NULL: nothing), and what its
/// materials are beyond their pictures. `alike`: of one made with all its clips, which less than that comes to the very same. `key`: the same only for a figure made of the same, as who asks for it puts there (make/figure.c). `px`: how large it was painted, 0 for not at all.
typedef struct { struct Figure *is, *lods; size_t many; FigMaps maps, *lent; RStuffs worn; uint8_t key[32]; unsigned alike; uint32_t px; } FigAll;
bool fig_complete(Mem *m, const RFigureRecipe *r, const FigAsk *ask, const FigWant *want, FigAll *out, FigNotes *unmade, RSpan *at, const char **why);
/// It alone, where there is room for one (fig_room); one of its sparser versions; it as a .glb.
void fig_put(struct Figure *out, const FigAll *all);
const struct Figure *fig_far(const FigAll *all, size_t lod);
Bytes fig_all_glb(Mem *m, const FigAll *all);
/// Its body alone, before it has clips and paint.
bool fig_body_alone(Mem *m, const RFigureRecipe *r, const FigAsk *ask, struct Figure *out, const char **why);
bool fig_files(Mem *m, const RFigureRecipe *r, const FigAsk *ask, FigFiles *out, FigNotes *notes, RSpan *at, const char **why);

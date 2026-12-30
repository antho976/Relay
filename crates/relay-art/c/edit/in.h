// What the files of this part share among themselves.
#pragma once
#include "edit/edit.h"
#include "model/skin.h"

#define NONE UINT32_MAX
Why edit_why(Mem *mem, const char *how, ...) __attribute__((format(printf, 2, 3)));
/// A place for a mistake: (x, y, z) in four figures.
const char *edit_spot(Mem *mem, D3 p);

/// The step at work. `m` is the mesh's, `own` goes when the step is done.
typedef struct { Mem *m, *own; EditMesh *e; const EditStep *s; } Edit;

// ---- how faces hang together, as they lie when it is asked (net.c)
/// An edge, a < b. `c[0]`: the corner of a face that runs it from a to b, `c[1]` from b to a; `many`: how many faces run it. `mark`: its place in e->e.
typedef struct { uint32_t a, b, c[2], many, mark; } EditEdge;
LIST(EditEdge, EditEdges);
typedef struct { EditEdges e; Ids edge, face; } EditNet;                    // by corner: the edge it begins, the face it is of; NONE for a corner of none
EditNet edit_net(Mem *own, const EditMesh *e);
static inline uint32_t edit_next(const EditMesh *e, const EditNet *n, uint32_t c) { const EditFace *f = &AT(e->f, AT(n->face, c)); return c + 1 == f->from + f->n ? f->from : c + 1; }
static inline uint32_t edit_prev(const EditMesh *e, const EditNet *n, uint32_t c) { const EditFace *f = &AT(e->f, AT(n->face, c)); return c == f->from ? f->from + f->n - 1 : c - 1; }
/// The corner of the other face at the edge that corner `c` begins; NONE where there is none, or more than one.
static inline uint32_t edit_twin(const EditNet *n, uint32_t c) { const EditEdge *x = &AT(n->e, AT(n->edge, c)); return x->many != 2 ? NONE : x->c[0] == c ? x->c[1] : x->c[1] == c ? x->c[0] : NONE; }
static inline uint32_t edit_face_at(const EditNet *n, const EditEdge *x, int side) { return x->c[side] == NONE ? NONE : AT(n->face, x->c[side]); }
uint32_t edit_edge(const EditNet *n, uint32_t a, uint32_t b);               // NONE: there is none
D3 edit_area(const EditMesh *e, uint32_t f);                                // its normal, as long as it is large
static inline D3 edit_normal(const EditMesh *e, uint32_t f) { return dway(edit_area(e, f)); }
D3 edit_middle(const EditMesh *e, uint32_t f);
D3s edit_normals(Mem *own, const EditMesh *e);                              // of each point
double edit_span(const EditMesh *e);                                        // across all of it

// ---- what a step makes: faces and points are added at the end, and what is dead goes when the step is done
uint32_t edit_point(Edit *w, D3 at, uint32_t like);                         // with the names of `like`, or NONE
uint32_t edit_between(Edit *w, uint32_t a, uint32_t b, double t);
uint32_t edit_face(Edit *w, const uint32_t *c, size_t n, uint32_t like);    // names and wear of the face `like`, or of none
void edit_reface(Edit *w, uint32_t f, const uint32_t *c, size_t n);         // other corners; n = 0: it is gone
void edit_mark(Edit *w, uint32_t a, uint32_t b, uint32_t label, float crease);
static inline uint32_t edit_marked(const EditMesh *e, const EditNet *n, uint32_t edge, float *crease) { const uint32_t k = AT(n->e, edge).mark; *crease = k == NONE ? 0.f : AT(e->e, k).crease; return k == NONE ? 0 : AT(e->e, k).label; }
void edit_settle(Edit *w);                                                  // the dead go, and what no face uses

// ---- names
uint32_t edit_named(Mem *m, EditMesh *e, const char *name);                 // its place in `names`, a new one if need be
uint32_t edit_label(Mem *m, EditMesh *e, uint32_t label, uint32_t name);    // the label of what has that name too
bool edit_has(const EditMesh *e, uint32_t label, uint32_t name);
void edit_forget(Edit *w);                                                  // "last" and the step's own name, with all that hangs on them, are free again
/// What the step made gets its name and "last", with `more` behind them: "", ".side" ..
typedef struct { uint32_t last, own; } EditTitle;                           // places in `names`; own NONE: the step has no name
EditTitle edit_title(Edit *w, const char *more);
static inline uint32_t edit_titled(Edit *w, uint32_t label, EditTitle t) { if (t.last == NONE) return label; label = edit_label(w->m, w->e, label, t.last); return t.own == NONE ? label : edit_label(w->m, w->e, label, t.own); }
static inline void edit_call_face(Edit *w, uint32_t f, EditTitle t) { AT(w->e->f, f).label = edit_titled(w, AT(w->e->f, f).label, t); }
static inline void edit_call_edge(Edit *w, uint32_t a, uint32_t b, EditTitle t) { edit_mark(w, a, b, edit_titled(w, 0, t), 0.f); }

// ---- what is chosen (pick.c)
enum { FACES = 0, EDGES = 1, POINTS = 2, ANY_KIND = 3 };
typedef struct { uint32_t kind; Flags on; size_t n; } EditPick;
/// `want`: FACES, EDGES (of faces: their outline), POINTS (of faces and edges: theirs, once it is narrowed down) or ANY_KIND: what the words say.
Why edit_pick(Mem *m, Mem *own, const EditMesh *e, const EditNet *n, const EditChoice *c, uint32_t want, EditPick *out);
Flags edit_points_of(Mem *own, const EditMesh *e, const EditNet *n, const EditPick *p);
/// The faces of a choice in pieces that hang together by the edges two of them share. `of`: which piece a face is of, NONE for the others; `faces`: those of each.
typedef struct { Ids of; EditSets faces; Flags seen; } EditPieces;
EditPieces edit_pieces(Mem *own, const EditMesh *e, const EditNet *n, const Flags *on, bool each);
/// The corners whose edge is the outline of a piece, in the order they follow one another; each loop once. Asked once for each piece.
EditSets edit_outline(Mem *own, const EditMesh *e, const EditNet *n, EditPieces *pieces, uint32_t which);

// ---- the steps
Why edit_extrude(Edit *w), edit_inset(Edit *w), edit_array(Edit *w), edit_mirror(Edit *w), edit_add(Edit *w);              // grow.c
Why edit_bevel(Edit *w);                                                                                                    // bevel.c
Why edit_loop(Edit *w), edit_cut(Edit *w), edit_split(Edit *w), edit_smooth(Edit *w);                                       // cut.c
Why edit_bridge(Edit *w), edit_fill(Edit *w), edit_dissolve(Edit *w), edit_delete(Edit *w), edit_merge(Edit *w), edit_weld(Edit *w);      // join.c
Why edit_slide(Edit *w), edit_move(Edit *w), edit_flatten(Edit *w), edit_rounded(Edit *w), edit_warp(Edit *w);              // move.c
/// All faces cut by the plane at `at` along `way`; the points on it are in `on`. Shared with the mirror.
Why edit_sliced(Edit *w, const Flags *faces, D3 way, double at, EditTitle t, size_t *cuts);
/// A face of many sides as triangles, no point of it left out though it lies on a line: places in `c`, three each, n - 2 of them.
void edit_ears(Mem *own, const D3s *at, const uint32_t *c, size_t n, Ids *out);

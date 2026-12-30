// What is worn on a body and moves with it: src/rig's dress, press, cinch, wear, lining, tear, mend, veil and what else clothes need of it, in
// C, to the last bit. c/cloth makes a garment and lets it fall; here it is hung on bones, laid under what is worn over it, drawn in by a
// belt, and looked at as the body moves.
//
// What goes in is read; what is told as changed is changed in place; what comes out lies in the `Mem` given. Nothing is kept on disk (the
// Rust's blake3 keys): whoever calls keeps what it likes.
#pragma once
#include "cloth/sew.h"
#include "rig/rig.h"

LIST(Ids, IdsList);

// ---- weigh.c: what a garment hangs on
/// A garment as it fell (cloth::Sewn): its points and which are of a sleeve, how thick it is made, the ends of its edges.
typedef struct {
    V3s edges, at; Flags arm; Tris tris; Ids held;
    bool stuff; RFabric fabric;                          // stuff: false for none
    float t;
    const ClothRide *ride;                               // what folds go along with; NULL: nothing
    bool close;                                          // it is drawn tight, and goes as what it lies on does
    bool legs;                                           // it goes round each leg, though it has sleeves too
    Ids loose;                                           // points of what is bunched up
    bool strap;                                          // it goes just as what it is drawn tight on does
} DressSewn;
typedef struct { SharesList mesh, sheet; } DressHangs;
/// The weights of the points of a garment `mesh`, by the sheet it fell as: both of its sides get the same. Then those of the sheet's own
/// points. `quick`: tried in its poses but twice.
DressHangs dress_weights(Mem *m, const Mesh *mesh, const DressSewn *sewn, const Figure *under, const Figure *f, bool quick, unsigned threads);
SharesList dress_ridden(Mem *m, const RideWith *with, const SharesList *w, unsigned threads);
SharesList dress_sewn_on(Mem *m, const Mesh *mesh, const Mesh *sheet, const Hangs *skin, float t, unsigned threads);
Shares dress_few(Mem *m, Shares w, size_t n, Ats back);          // `w` is changed
Ats dress_back(Mem *m, const Figure *f);                         // the bones of the back, from the hips up
Shares dress_most(Shares w, size_t n);                           // only the shares that weigh most, one in all; `w` is changed
Shares dress_four(Shares w);
IdsList dress_round(Mem *m, Tris tris, size_t n);                // the points round each point of a sheet, in order
SharesList dress_held(Mem *m, const IdsList *near, SharesList own, Floats keep, size_t times, unsigned threads);
Tris dress_seen(Mem *m, const Figure *f, unsigned threads);      // the faces of what is under a garment that lie on the outside
Tris dress_tris(Mem *m, const Mesh *mesh);
Ids dress_layer(const Mesh *mesh, const char *name);             // a layer of numbers by face; none: an empty list
Figure dress_part(Mem *m, const Figure *f, Flags keep);          // with only these faces and the points they use; no morphs
Hangs dress_hangs(Mem *m, const SharesList *w);
float dress_size(Mem *m, const Figure *f);                       // poke::size: how large a body is, for what is measured on it

// ---- wish.c: weights fitted to where points should be (src/rig/fit.rs)
enum { WISH_MOST = 10 };
typedef struct { double m[WISH_MOST][WISH_MOST]; size_t n; double alone; } Wish;
static inline Wish wish_new(size_t n) { Wish w = {0}; w.n = n < WISH_MOST ? n : WISH_MOST; return w; }
void dress_wish_place(Wish *w, const V3 *off, size_t n, double counts);
Wish dress_wish_of(const Wish *w, const size_t *some, size_t n);
void dress_wish_best(const Wish *w, const double own[WISH_MOST], double hold, double out[WISH_MOST]);

// A maker's own mesh as cloth: it lies on, in or round other meshes, held, sewn, corded, filled, and comes back with the same points in the same order.
// Metres, Z up. What is told by point is told by the given mesh's own numbers.
//
//   DrapeCloth c = {.at = .., .tris = ..}; DrapeSet s = drape_usual(); DrapeEnd e;
//   Why why = drape_settle(m, &c, bodies, n, &s, threads, &e);
//
// Fine cloth is let fall as a coarse one first: some of its own points, evenly far apart, with the cloth between them. That is the rough answer; the
// settled one goes on from there on more and more of them, so both have the same folds in the large.
#pragma once
#include "cloth/cut.h"
#include "file/bytes.h"

/// Points drawn in along a line of them: `tight` 0.1 is a tenth shorter than the cloth there.
typedef struct { Ids v; bool closed; double tight; } DrapeCord;
LIST(DrapeCord, DrapeCords);
/// A point pulled from where it lies to a place while the cloth falls, and held there: a corner hauled to its cleat.
typedef struct { uint32_t p; D3 to; } DrapeHaul;
LIST(DrapeHaul, DrapeHauls);
/// A tie that closes round the line through `at` along `way` as the cloth falls: what was laid within `reach` of that line, `wide` of it, is drawn in to within `r`, or as near as there is room.
typedef struct { D3 at, way; double r, wide, reach; } DrapeBand;
LIST(DrapeBand, DrapeBands);
/// The cloth as it is given. Every list by point is empty or as long as `at`.
typedef struct {
    D3s at;                 // where it begins
    Tris tris;
    D3s rest;               // as it was cut: its lengths are taken from here; none: from `at`
    D3s cuts;               // the same by corner, three a triangle, in place of `rest`: a seam that is shut has both its sides
    D3s way;                // along the cloth, for a slack of two numbers
    Reals slack[2];         // more cloth than there is there, a share: 0.05 a twentieth, below 0 less; the second across `way`; two and no `way`: a tube's, along it and round it
    Reals along;            // how far along a tube each point was cut, metres: drape_tube's own, nobody gives it
    Reals stiff, weight;    // times the fabric's
    Reals press;            // from within, N a square metre
    Reals packed;           // filled with its own form, that far under it, metres; below 0: with nothing there
    Reals hold;             // drawn back to `at`: 0 free, 1 fixed
    Reals crease;           // what share of the bends it has in `at` were pressed into it: 0 it was flat, 1 it lies so by itself
    Flags pin;
    Edges seams;            // two points that are drawn together
    DrapeCords cords;
    DrapeHauls hauls;
    DrapeBands bands;
} DrapeCloth;
typedef struct { const char *name; Mesh mesh; } DrapeBody;
typedef struct {
    RFabric fabric;
    double gap;             // how far off what it lies on it stays
    double thick;           // the sheet is the middle of cloth so thick: its inner side stays that far off, and its layers as far apart as it is thick
    double friction, gravity;
    D3 down;                // the way it falls: what leans may be dressed as it stands
    double grip;            // how it rubs on poles and ropes: canvas on wood 0.5 to 0.7, and less lets an awning off its ridge; who says a friction means that for these too
    bool floored;
    double floor;
    size_t points;          // no more of them are let fall; the rest go along
    double time;            // the longest it may fall, seconds
    double folds;           // so many are laid across it first, where it lies narrower than it was cut; 0: none
    bool rough;
    bool (*go_on)(void *of);
    void *of;
} DrapeSet;
DrapeSet drape_usual(void);

typedef struct { const char *what; uint32_t point; D3 at; double size; } DrapeFault;       // size: how bad, to put the worst first
LIST(DrapeFault, DrapeFaults);
typedef struct {
    D3s at;                 // as many as were given, in their order
    Floats stretch;         // by point: how much longer its threads are than they were cut, a share
    size_t solved;          // so many points were let fall at last
    double seconds;         // of the cloth's own time
    double stretched, inside, moving;      // the 95th of a hundred threads; the deepest, metres; metres a second
    size_t crossings;
    DrapeFaults faults;     // the worst first; none when all is well
} DrapeEnd;
/// NULL, or why it cannot be done, in words for whoever asked.
Why drape_settle(Mem *m, const DrapeCloth *cloth, const DrapeBody *on, size_t many, const DrapeSet *set, unsigned threads, DrapeEnd *out);

// ---- coarse.c
/// Of points that lie in one place the first: which each is, by its own number. `far`: that near is one place.
Ids drape_one(Mem *m, D3s at, double far);
/// The cloth with each triangle cut in four, round where it is round: its old points first, then one for each edge. `mid`: the two each new one is between.
void drape_finer(Mem *m, D3s *at, Tris *tris, Edges *mid);
/// The same of all that is told of a cloth: the points between are told what is halfway.
Edges drape_halved(Mem *m, DrapeCloth *c);
/// The sheet `at` as both sides of cloth `thick` metres thick with the sheet in its middle, and a rim where it ends open. The outer points come first, the one behind each is `at.n` further
/// on. `of`: the triangle each is made from. `one`: points in one place by the first of them. What is `held` has its inner side where it is. Where a fold or its next layer leaves no room for
/// all of that it is thinner there, so that it does not go through itself: how many edges do all the same, and by which point one of them is.
size_t drape_thick(Mem *m, D3s *at, Tris *tris, double thick, Ids one, Flags held, unsigned threads, Ids *of, uint32_t *where);
/// Some points of a cloth, about `apart` from each other, and the triangles between them.
typedef struct { Ids from, label; Tris tris; double apart; } DrapeFew;
/// `lines`: points that lie along something, each list in its order, chosen from first; `tied`: pairs that are chosen together; `cut`: how far apart is measured on it as it was cut, for what is laid narrower than that; NULL: as it lies. False: it cannot be had without another shape.
bool drape_few(Mem *m, D3s at, Tris tris, const Ids *lines, size_t many, Edges tied, const DrapeCloth *cut, double apart, DrapeFew *out);
/// Where every point of the cloth is on one of fewer points, and it as that one has moved from `was` to `now`.
typedef struct { uint32_t v[3]; double w[3]; } DrapeHold;
LIST(DrapeHold, DrapeHolds);
DrapeHolds drape_holds(Mem *m, D3s at, const DrapeFew *few, unsigned threads);
D3s drape_moved(Mem *m, D3s at, Tris tris, const DrapeFew *few, DrapeHolds holds, D3s now, Flags pin, unsigned threads);
D3s drape_ways(Mem *m, D3s at, Tris tris);             // the way out at each point

// ---- fold.c
/// `folds` of them laid evenly over all of its width, the way in which it lies narrower than it was cut, pinned points as they were; `side`: 0 half of each to
/// either side, 1 or -1 all of it to one. Where it is then, how far each fold goes out
/// to one side there, and how much cloth one takes.
typedef struct { D3s at, out; double wide; } DrapeFolds;
Why drape_folded(Mem *m, const DrapeCloth *c, double folds, double side, DrapeFolds *out);

// ---- tube.c
/// Finds `way` and `along` of a cloth that goes round and is open at two ends, and lifts slack[0] to what its longest side needs. `bent`: how much longer that is than the
/// middle of it where it is bent the most, a share, at point `where`. Of a pair of trousers it finds `way` alone. False: it is no such cloth.
bool drape_tube(Mem *m, DrapeCloth *c, double *bent, uint32_t *where);
/// How folded a cloth is: by how many degrees it looks another way than what lies within `about` metres of it does, the mean over all of it. 2 a bag, 20 a sleeve pushed up.
double drape_smooth(Mem *m, D3s at, Tris tris, double about);

// ---- cut.c
double drape_cut_side(const DrapeCloth *c, size_t tri, int side);      // how long that side was cut, from corner `side` to the next
/// The pattern as those few points are asked of it; NULL where every point has one place in it and `rest` or `at` tells all.
typedef struct DrapePattern DrapePattern;
const DrapePattern *drape_pattern(Mem *m, const DrapeCloth *c, const DrapeFew *few);
/// How far two points are apart along the cloth as it was cut, through a seam where that is the way. `la`, `lb`: which of the few they are, or NOT_ONE where
/// the two are beside each other.
double drape_cut_far(const DrapePattern *p, uint32_t a, uint32_t b, uint32_t la, uint32_t lb);
/// The piece that three points are all of, or NOT_ONE; and how far two are apart in it where another piece has both too, for that is a seam between the two
/// and may be longer on the one side: 0 where it is none.
uint32_t drape_cut_piece(const DrapePattern *p, uint32_t a, uint32_t b, uint32_t c);
double drape_cut_in(const DrapePattern *p, uint32_t piece, uint32_t a, uint32_t b);

// ---- file.c: a maker's file read, and written again with nothing changed but where its points are
typedef struct {
    bool npz, y_up;
    Bytes bytes;            // as it was, a .glb said plainly (probe_plain)
    struct DrapeGlb *glb;
    D3s at;                 // its points as they are numbered in it, metres, Z up; of a .glb those of all its surfaces, one after another, a list that two share once
    Tris tris;
    double scale;           // metres one of its own units is
} DrapeFile;
/// `file` has to live as long as `out`.
Why drape_read(Mem *m, const void *file, size_t n, bool y_up, double scale, DrapeFile *out);
/// Its arrays for a cloth, by name: pin, hold, slack, stiff, weight, press, packed, rest, way, seams, cords (points in order, -1 between two), tight, haul (points) and haul_to (k, 3), ties (k, 9: at, way, r, how wide, reach). `of`: whose points they
/// are for. What `to` has already stays.
Why drape_arrays(Mem *m, const DrapeFile *of, const void *npz, size_t n, DrapeCloth *to);
/// More points than there were: which two old ones each new one is between, and which old triangle each new one is of; `front`: so many points
/// are its front, and as many behind them; 0: a sheet. An .npz is given it too: from (n, 3), share (n, 3): which given points each is made of; of (m,), side (n,): 1 front, -1 back.
typedef struct { Tris tris; Edges between; Ids of; size_t front; } DrapeMore;
/// The same file with its points at `at`, and `stretch` beside them where it is an .npz. `more`: NULL where it has the points it had; else .npz only.
Why drape_written(Mem *m, const DrapeFile *f, D3s at, const DrapeMore *more, Floats stretch, Bytes *out);
/// An .npz of `many` arrays as long as each other, of `each` numbers of four bytes a row: kinds 'f' or 'i', a letter for each.
Why drape_listed(Mem *m, const char *const *names, const void *const *lists, const size_t *each, const char *kinds, size_t many, size_t rows, Bytes *out);
Why drape_body(Mem *m, const void *file, size_t n, const char *name, bool y_up, double scale, Mesh *out);

// What the files of this part share.
#pragma once
#include "clay/clay.h"
#include "solid/in.h"
#include "tex/eight.h"

/// A piece of a limb between two rounds of it: where, how far on a point is, its two ways across, and how far out it goes along each. A limb's
/// goes from `a` to `b` in a bend, as `pa` and `pb` point at its ends, and so do its radii; `off` at most beside the straight way. A stroke's is straight.
typedef struct { V3 a, b, x[2], y[2]; float rx[2], ry[2], over, run[2]; V3 pa, pb; float sx[2], sy[2], off; bool bent, end[2]; } ClaySeg;      // bent: a line's, its width and height go by `sx` and `sy`; end: it is broken off there; over: 1 over its length squared
LIST(ClaySeg, ClaySegs);
/// A body that was read or frozen: its trees, which of its triangles each of theirs is `from`, and its points' marks.
typedef struct { Bvh tree; Wide wide; V3s p; Tris tris; Ids from; V3 lo, hi; const Floats *marks[CLAY_MARKS]; } ClayBody;
/// A flap: its outline on the flat, and how deep it lies there: weights of the distances to `knots`, and a plane.
typedef struct { V2s line, knots; Floats weight; float plane[3], thick; bool round; } ClayFlap;      // round: weights of the distances' cubes, without a corner at any knot
typedef enum { PIECE_BALL, PIECE_LIMB, PIECE_FLAP, PIECE_BODY, PIECE_OPEN, PIECE_CLOSE, PIECE_DAB, PIECE_GONE } PieceIs;
typedef struct {
    PieceIs is;
    ClayHow how;
    float k;                                // how wide it joins; a stroke: how far off the skin it is still felt
    int mark;                               // below 0: none
    V3 c, ways[3], r;                       // a ball
    uint32_t from, to;                      // a limb's and a dab's pieces in `segs`
    uint32_t strands; float deep, turn;
    const ClayFlap *flap;
    const ClayBody *body, *part;            // part: what a close look sees of it, finer, for the skin that is cut to its frames
    bool soft, step; float high;            // a dab that is a swelling: its pieces are places, `x` which way the skin faces there, `y` to its higher side, `rx` how far it goes, `ry` its share
    Box3 box;                               // of all it changes
    float more;                             // how much farther it is felt than it joins: a set part's, as far as that joins
} ClayPiece;
LIST(ClayPiece, ClayPieces);
/// For a look alone: how far a body is at 5 x 5 x 5 places of a block, between which it goes on evenly.
enum { CLAY_NEAR = 5 };
typedef struct { V3 lo; float over; float d[CLAY_NEAR][CLAY_NEAR][CLAY_NEAR]; } ClayNear;
typedef struct { uint32_t piece, from, to; const ClayNear *near; } ClayTold;     // a piece that is felt somewhere, and which of its segments
LIST(ClayTold, ClayTolds);
typedef struct { V3 lo; float size; int n[3]; Ids *cell; size_t cells; float slack; uint32_t done; } ClayBins;     // which pieces are felt in each box of a coarse grid
typedef struct {
    Mem *mem;                               // of the lists
    ClayPieces pieces;
    ClaySegs segs;
    ClayBins bins;
    float raised;                           // the most a stroke lifts the skin
    bool soft;                              // there are swellings: the distance without strokes is kept beside the other
    float lift;                             // and they may carry the skin so far from the forms it is reckoned from, which are felt from as far (0 until the skin is made)
    unsigned threads;
    bool look;                              // for a look alone (Makers.look)
    const SolidClose *close;                // the skin that is made is cut off outside of these; NULL: whole
} ClayField;

/// Eight places, how far each is from the skin, and how much of each mark is there (`marks` 0: not asked).
typedef struct { F8 c[3]; } Clay8;
void clay_eight(const ClayField *f, const ClayTold *told, size_t n, const Clay8 *p, F8 *d, F8 *marks, int many);
void clay_hard(const ClayField *f, const ClayTold *told, size_t n, const Clay8 *p, F8 *d, F8 *marks, int many), clay_soft(const ClayField *f, const ClayTold *told, size_t n, const Clay8 *p, F8 *d, F8 *marks, int many);      // the same without swellings, and with
/// The pieces felt within `r` of a place, from `first` on; `r` no more than the bins' slack. `bare`: without strokes.
void clay_felt(const ClayField *f, Mem *mem, V3 at, float r, uint32_t first, bool bare, ClayTolds *out);
void clay_binned(ClayField *f, Box3 all, float slack);     // sorts in the pieces that came since
/// Lays those of a body for a block from `lo` on, `side` long, felt within `far` of it.
void clay_nears(const ClayField *f, const ClayPiece *q, V3 lo, float side, ClayNear *out);
/// Those of a list that are felt within a smaller `r` of a place inside its own.
void clay_fewer(const ClayField *f, Mem *mem, const ClayTolds *of, V3 at, float r, ClayTolds *out);
/// The distance at one place from the forms without strokes, felt `r` far, and which way it grows. `room` is used again from call to call.
float clay_at(const ClayField *f, Mem *own, ClayTolds *room, V3 p, uint32_t first, float r, float step, V3 *way);

/// The skin of all pieces from `first` on, `h` between points (skin.c). `marks`: how many of its marks are asked, written to `out->marks` in order.
typedef struct { V3s p; Tris tris; Floats marks[CLAY_MARKS]; } ClaySkin;         // `bare`: without strokes
Why clay_skin(Mem *mem, const ClayField *f, uint32_t first, Box3 all, float h, int marks, bool bare, ClaySkin *out);
/// Which body it is that a place is nearest to: its triangle, or none.
ClayBody *clay_body(Mem *mem, V3s p, Tris tris, unsigned threads);

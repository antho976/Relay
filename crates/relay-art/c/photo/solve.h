// The cameras of photographs and the places of the points somebody named in them, before there is any model: all of them at once by least squares, over the
// distance in pixels, with what is known beside (a mirrored pair, the middle plane, the ground, a ring, a size) and what photographs usually are (level, a usual
// lens). A point read wrong pulls at little, and is found by leaving it out. How sure each number is comes from the same sums.
#pragma once
#include "base/vec.h"

/// `name` is not read here. `pair`: which other point is its mirror image, or below 0. `known`, where `has`: its x, y, z in metres. `ring`: points of one
/// level circle have one number, 0 and up; below 0 none.
typedef struct { const char *name; int pair, ring; bool has[3]; double known[3]; } SolvePoint;
LIST(SolvePoint, SolvePoints);
/// `at`: in the file's pixels.
typedef struct { size_t shot, point; double at[2]; bool out; } SolveSeen;       // `out`: left out, as the others say it is read wrong
LIST(SolveSeen, SolveSeens);
/// `turn`, `tilt` in degrees and `lens` in mm on 36, about, where they are said. `sharp`: how many pixels a point is read wrongly by, as a rule.
typedef struct { double wide, high, sharp; bool turned, tilted, lensed; double turn, tilt, lens; } SolveShot;
LIST(SolveShot, SolveShots);
/// `mirror`: the axis across which pairs lie, 0 for x (the middle plane is x = 0) or 1 for y. `size`: how far the points reach across x, y and z in metres, 0 where nobody said. `one`: all taken with one lens.
typedef struct { const SolvePoints *points; const SolveShots *shots; const SolveSeen *seen; size_t n; double size[3]; size_t mirror; bool one; } SolveAsk;

/// A camera round (0, 0, 0) of the answer's metres: turn, tilt and roll in degrees, how far off, `f` its focal length in heights of the picture, and how far beside the
/// middle it looks, in metres across and up. `sure`: one standard error of turn, tilt, lens (a share of it).
typedef struct { double turn, tilt, roll, away, f, at[2], sure[3]; } SolveCam;
LIST(SolveCam, SolveCams);
/// `sure`: one standard error along x, y, z, against the other points.
typedef struct { D3 at, sure; } SolvePlace;
LIST(SolvePlace, SolvePlaces);
/// One that does not fit: the others have it at `by`, `off` pixels away. `twin`: leaving out what photo `twin` has of the same point would mend it as well; else SIZE_MAX.
typedef struct { size_t seen, twin; double by[2], off; } SolveOdd;
LIST(SolveOdd, SolveOdds);
/// `off`: pixels each of `seen` is off, `mean` a photo's own. `sized`: whether metres are known at all. `turned`: a photo whose turn as said does not fit, and which does; SIZE_MAX none.
/// `swapped`: one in which left and right were exchanged, as the rest has it, and which are taken the other way round; SIZE_MAX none.
typedef struct { SolveCams cams; SolvePlaces places; Reals off, mean; SolveOdds odd; bool sized; size_t turned, swapped; double turn; } Solved;
/// False: `why`, in words for who gave the points.
bool solve_shots(Mem *m, const SolveAsk *ask, Solved *out, const char **why);
/// Where a place is on a photograph of this size, in its pixels.
void solve_on(const SolveCam *c, const SolveShot *s, D3 p, double out[2]);

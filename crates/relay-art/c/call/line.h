// Lines a recipe says: src/model/curve.rs from `clean` to `section`, `gear` and `holes` of src/model/form.rs. A line is a list of points
// in space; what is not said to be closed ends where it ends.
#pragma once
#include "base/vec.h"

/// A place on a line: which way it goes, what is right and what is up there, and how far along it is; at a corner which way it turns,
/// and how much wider a section is that lies in the mitre.
typedef struct { D3 at, t, x, y; double run; D3 bend; double wider; } LineFrame;
LIST(LineFrame, LineFrames);

D3 line_way(D3 a);                                                       // one long; none stays none
D3 line_turned(D3 v, D3 round, double by);                               // by so many radians round a unit axis
V3 line_small(D3 a);
D3s line_clean(Mem *m, const D3s *p);                                    // no point on top of the one before
double line_length(const D3s *p, bool closed);
D3s line_even(Mem *m, const D3s *p, size_t n, bool closed);              // n equal steps: n + 1 points, or n when it is closed
D3s line_spline(Mem *m, const D3s *p, bool closed, size_t each);         // through the points, `each` steps between two
D3s line_fair(Mem *m, const D3s *p, bool closed, size_t each);           // whose bend runs on through them too
D3s line_hang(Mem *m, D3 a, D3 b, double slack, size_t n);
D3s line_helix(Mem *m, double r, double r2, double turns, double h, size_t each);
LineFrames line_frames(Mem *m, const D3s *p, bool closed, const D3 *up);

extern const char *const line_SECTIONS[21];
/// A section by its name, counter-clockwise.
D2s line_section(Mem *m, const char *name, double w, double h, size_t seg);
double line_area2(const D2s *p);                                         // twice what an outline holds; less than 0 clockwise
D2s line_gear(Mem *m, uint32_t teeth, double module, bool inside);
typedef struct { D2s *p; size_t n, cap; } LineLoops;
LineLoops line_holes(Mem *m, const char *how, double w, double h, double cell, double wall, double rim);

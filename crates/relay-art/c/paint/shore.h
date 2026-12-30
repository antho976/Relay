// Where a field crosses a half, as a line on the surface: how far each pixel is from it (a coat's edge, for what lies along that: its lip, the primer
// that looks out, the stain round it), and what runs down from it by its weight. Found once for a painting, after the rays and before the heights. No Rust
// has it.
#pragma once
#include "paint/paint.h"

/// tex.margin: metres from where the field in it (`Field.of`) is a half, above 0 where it is more, no farther than `reach` either way.
typedef struct { What what; double reach; } MarginAsk;
/// tex.runs: 0 to 1, what ran down from `at`, or from the lower edges of where the field in it is over a half. `wide`, `length`: of a large one, metres;
/// `share`: of the places one could begin at, how many do.
typedef struct { What what; Strand at; double length, wide, share; uint32_t seed; } RunsAsk;

/// Of a pixel on or beside the line: where it crosses, the way out of the surface there, and the way from more to less.
typedef struct { V3 p, n, to; } Shore;
LIST(Shore, Shores);
/// What is known of every pixel of a picture: the field's number, NAN where there is no surface; its place; the way out.
typedef struct { Floats v; V3s p, n; const uint32_t *faces, *pieces; size_t side; bool tiled; float tile, px; unsigned threads; } ShorePic;
Shores shore_line(Mem *m, const ShorePic *pic);
/// `out`: -32767 to 32767 for -reach to reach. Places on what faces the other way are no neighbours, however thin the thing is.
Shorts shore_margin(Mem *m, const ShorePic *pic, const Shores *line, float reach);
/// The same measured to each piece of the line there is: for a test.
Shorts shore_margin_plain(Mem *m, const ShorePic *pic, const Shores *line, float reach);

/// A run a step at a time: from, to, the way out there; half as wide and how strong at both ends; which run it is of.
typedef struct { V3 a, b, n; float wa, wb, sa, sb; uint32_t run; } RunSeg;
LIST(RunSeg, RunSegs);
/// `line`: NULL or none where they begin at `ask->at` alone. `tree`: of the body they run on, NULL for a sheet.
RunSegs shore_runs(Mem *m, const ShorePic *pic, const RunsAsk *ask, const Shores *line, const Bvh *tree);
/// 0 to 32767 at every pixel.
Shorts shore_wet(Mem *m, const ShorePic *pic, const RunSegs *runs);

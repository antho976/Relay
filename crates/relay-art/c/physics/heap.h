// Many loose pieces let fall onto what stands there, and left where they come to lie: rubble, scree, a woodpile. Thousands of them in seconds:
//   how high it all heaps up is reckoned first, as sand would lie on that ground against those walls; what lies deep under its top is no pieces but a
//   core of that form; the rest falls in lots, each onto what lies there already and moves no more. The same ask gives the same bytes on any number of threads.
#pragma once
#include "physics/shape.h"
#include "physics/stuff.h"

LIST(const char *, HeapNames);

/// Where it is poured: x, y and how high it comes from (`high`: no higher than that is ground looked for, so it may be under a floor), how wide, how much of it all.
typedef struct { D3 at; bool high; double wide, much; } HeapSpot;
LIST(HeapSpot, HeapSpots);
/// One mesh, how many of it, from what size to what size.
typedef struct { const Mesh *mesh; size_t n; double lo, hi; bool as_it_is; double tris; } HeapKind;       // as_it_is: each falls from where it is; tris: what one of them costs of `tris`
LIST(HeapKind, HeapKinds);
typedef struct {
    HeapKinds of; PhTris on; HeapSpots at; double steep;        // steep: degrees, how it lies as sand
    HeapNames mats; const char *stuff;                              // by the names of their materials, or all of one (NULL: none told)
    bool core; double cover;                                    // cover: how deep pieces lie over the core, metres; 0: as their size wants
    double tris;                                                // about so many triangles are to be seen in the end: of the commonest kinds fewer fall then; 0: any
    uint64_t seed; unsigned threads;
    bool (*go_on)(void *of); void *of_;
} HeapAsk;
typedef struct { uint32_t of; double size; DPose at; float seen; } HeapPiece;      // a point p of its mesh is at.x + turn(p * size); seen: 0 to 1, how much of it shows, from the side that shows most
LIST(HeapPiece, HeapPieces);
typedef struct {
    HeapPieces lie;
    V3s core; Tris core_tris;
    size_t under, lost, rock; D3 lost_at, rock_at; double seconds;   // under: not made, for they lie in the core; lost: fell off what was there; rock: stopped while they still moved
} Heap;
/// NULL, or why not.
const char *heap_pour(Mem *m, const HeapAsk *ask, Heap *out);
/// How much of each shows from above and all round, 0 to 1: pieces as triangles one after another, `from` where each begins, `still` what stands about them. seen.c
Floats heap_seen(Mem *m, Tri3s of, Ids from, PhTris still, unsigned threads);
/// Which triangles of these anybody sees who stands about them or over them, `still` in the way too: 1 or 0 for each. open: which are of an open sheet,
/// seen from both sides (NULL: all may be). seen.c
Flags heap_shown(Mem *m, Tri3s of, const Ids *open, PhTris still, unsigned threads);

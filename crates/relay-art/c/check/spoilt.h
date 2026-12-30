// What an agent does to a sound model by mistake and nobody hears of till the game shows it (c/spoil/ways.py, c/cloud/79.md): of any file, as c/probe
// reads it. Each line has the part, the place and the number; of what is well not a word. How sure each has to be was measured on 155 sound files.
#pragma once
#include "ask/look.h"
#include "probe/probe.h"

/// Pictures that were read, for what looks at them after: no more of them at once than a budget, for a file may have hundreds.
typedef struct { uint32_t image; bool is; Mem mem; Picture p; } CheckHeld;
enum { CHECK_HOLDS = 6 };
typedef struct { CheckHeld of[CHECK_HOLDS]; size_t n, px; } CheckHolds;
typedef struct { Mem *m; const ProbeFile *f; const ProbeForm *s; unsigned threads; ProbeFinds *out; V3s way; Ids home; CheckHolds *holds; } CheckSpoilt;      // way: of each triangle of s->mesh, one long; home: the part of each
/// All of them, onto what was found before.
void check_spoilt(Mem *m, const ProbeFile *f, const ProbeForm *s, unsigned threads, ProbeFinds *out);

void check_twins(CheckSpoilt *w);        // twins.c: pieces that are alike and lie as mirror images, but for one
void check_planes(CheckSpoilt *w);       // planes.c: two sides in one plane, cracks, hard edges shaded round
void check_stance(CheckSpoilt *w);       // stance.c: askew on the ground, far from its own origin; what a version for far off has lost
void check_doors(CheckSpoilt *w);        // doors.c: a hull that shuts a way through
void check_stuffs(CheckSpoilt *w);       // stuffs.c: materials that say what nobody means
void check_points(CheckSpoilt *w);       // points.c: a point drawn out after its picture was laid
void check_words(CheckSpoilt *w);        // words.c: letters that read back to front
void check_buried(CheckSpoilt *w);       // buried.c: an eye that lies under the skin
/// Where a point of the file lies on a picture, after what the file lays between them.
V2 check_laid(const ProbeTex *t, V2 u);
const Picture *check_picture(const CheckSpoilt *w, uint32_t image);      // NULL: there is none that can be read; good till the next is asked for
Rgba check_pixel(const Picture *p, V2 u);
ProbeFind *check_told(CheckSpoilt *w, const char *check, const char *message, const char *fix, ProbeSpots at, const char *unit);
/// Faces for its picture, where one is asked for.
void check_face(const CheckSpoilt *w, ProbeMarks *to, uint32_t tri);

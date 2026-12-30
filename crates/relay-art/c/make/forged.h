// What is forged, and the parts of robots, for a solid that asks for them (needs.c). c/forge's words go with a recipe's.
// `writer`: a ForgeWriter (forge/write.h). What comes back is what is wrong, or NULL.
#pragma once
#include "stuff/said.h"
#include "mesh/mesh.h"
#include <pthread.h>

struct MechBuilt;
typedef struct { RRobot of; const void *built; const RInsect *insect; } MakeRobot;       // insect: it is one of c/insect, and `of` says nothing
LIST(MakeRobot, MakeRobots);
/// A robot is built once for all its parts: `kept`, in `long_`, which `lock` is for.
const char *make_forged(void *writer, Mem *m, const RForged *f, MakeRobots *kept, Mem *long_, pthread_mutex_t *lock, unsigned threads, Mesh *out);
/// A hat on a head, by the points of its skin and where its bone is; `with`: what is hung at a side of it, if anything is. `out` NULL: only whether there is a head.
const char *make_hatted(Mem *m, const RHat *h, V3s pts, V3 neck, const Mesh *with, unsigned threads, Mesh *out);
/// A saddle or a pack on the back it is for.
const char *make_saddled(Mem *m, const RSaddle *s, unsigned threads, Mesh *out);
/// A wire or a strap on what it is tied to; what holds two things together.
const char *make_tied(void *writer, Mem *m, const RTie *t, const Mesh *on, unsigned threads, Mesh *out);
/// All the parts of a strap that lies on something: forge.h `tie_laid`.
const char *make_strapped(Mem *m, const RTie *t, const Mesh *on, unsigned threads, Mesh out[4], bool has[4]);
const char *make_fastened(void *writer, Mem *m, const RFasten *f, const Mesh *a, const Mesh *b, unsigned threads, Mesh *out);

// What a picture's time went on, for its answer: a slow one says of itself what to change. The C of src/render/took.rs.
#pragma once
#include "star/star.h"

typedef enum { TOOK_SET_UP, TOOK_LIGHT, TOOK_METER, TOOK_RAYS, TOOK_CARD, TOOK_CLEAN, TOOK_FINISH, TOOK_LAPS } Lap;
typedef struct { Text name; double seconds; } Spent;
LIST(Spent, Spents);
/// Seconds by what was done, over all pictures of one answer; and of the drawing by what the eye met there, in the order of the names.
/// Several threads may add to one. Zeroes, but for `m`, whose memory the names are kept in, and the lock.
typedef struct { Mem *m; pthread_mutex_t lock; double laps[TOOK_LAPS]; bool has[TOOK_LAPS]; Spents by; } Took;
void took_open(Took *t, Mem *m);
void took_close(Took *t);
void took_add(Took *t, Lap lap, double seconds);
/// What of the drawing went on what the eye met: of each material's place in the scene (nothing first) the seconds, and all but the first's names.
void took_met(Took *t, const double *spent, const Text *names, size_t n);
/// In one line, when it was long: false for one that was not. `all`: seconds since it was asked for; `made`: those before there was
/// anything to draw, and what was made then, each with its own seconds; `draft`: it was a quick look already.
bool took_said(Mem *m, Took *t, double all, double made, const Spent *things, size_t n, bool draft, Text *out);

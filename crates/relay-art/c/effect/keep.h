// Smoke that was made once and is wanted again: `plume_at`'s keeping (fluid/fluid.h), some of it in memory and a picture's one moment on
// the disk, on the shelf that painted sheets lie on (paint/shelf.h). The C of what src/fluid/plume.rs, `Plume::at`, does by cache.rs and
// shelf.rs.
//
//   EffectKeep k;
//   effect_keep_open(&k, &shelf, EFFECT_KEEP_MOST);         shelf: NULL for memory alone
//   PlumeKeep keep = effect_keep(&k);
//   Clouds c = plume_at(&mem, &plume, steps, stands, threads, &keep);
//   effect_keep_close(&k);
#pragma once
#include <pthread.h>
#include "fluid/fluid.h"
#include "paint/shelf.h"

#define EFFECT_KEEP_MOST ((size_t)400 << 20)
enum { EFFECT_KEEP_SLOTS = 256 };                                        // never more clouds than this at once
typedef struct { uint8_t key[32]; Mem mem; Cloud cloud; size_t bytes; uint64_t used; bool is; } EffectKept;
/// Asked from many threads at once. It stays where it was opened. What was used longest ago goes first when it holds more than `most` bytes.
typedef struct { Shelf *shelf; size_t most, bytes; uint64_t now; pthread_mutex_t lock; EffectKept slots[EFFECT_KEEP_SLOTS]; } EffectKeep;
void effect_keep_open(EffectKeep *k, Shelf *shelf, size_t most);
void effect_keep_close(EffectKeep *k);
PlumeKeep effect_keep(EffectKeep *k);

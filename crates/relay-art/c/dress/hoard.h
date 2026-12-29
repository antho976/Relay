// What took long to make of a figure and comes to the very same for as long as what it was made from does: how one lock swung through one clip,
// what one sees of the clothes in one pose. A figure of which one clip is another takes all the rest from here.
//
//   HoardAsk ask = hoard_ask("swept");  HOARD_LIST(&ask, places);  HOARD_ONE(&ask, wind);  const HoardKey key = hoard_key(&ask);
//   if (hoard_had(h, &key, &there)) ..read it..; else { ..make it..; hoard_keep(h, &key, made.p, made.n); }
//
// A key is the BLAKE3 of all that the piece was made from, each list with its length, and nothing else is trusted: no name, no count of changes.
// What is in no key and changes what comes out is a mistake that shows as an old answer, so say too much rather than too little; how many threads
// there are is left out, for nothing made hangs on it. Many threads may ask and keep at once. NULL for a hoard: nothing is had, nothing kept.
#pragma once
#include "paint/shelf.h"
#include "rig/rig.h"

typedef ShelfKey HoardKey;
typedef struct { HoardKey key; const uint8_t *p; size_t n; bool asked; } HoardPiece;
LIST(HoardPiece, HoardPieces);
LIST(uint64_t, HoardFirsts);
/// Asked only by the calls below. firsts: the first eight bytes of each key, so that a look for one reads little.
typedef struct { Mem mem; pthread_mutex_t lock; HoardPieces all; HoardFirsts firsts; bool grew; } Hoard;
typedef struct { blake3_hasher h; } HoardAsk;
#define HOARD_CAP ((size_t)64 << 20)                         // the most bytes one figure keeps; what this making did not ask for goes first

HoardAsk hoard_ask(const char *what);
void hoard_say(HoardAsk *a, const void *p, size_t bytes);
HoardKey hoard_key(const HoardAsk *a);
/// A skin, each bone by its number in `to`, or by its own where that is empty. What has no weight is not told of, nor what lies in memory between
/// two numbers.
void hoard_skin(HoardAsk *a, Hangs skin, Ids to);
/// Shapes as they are moved, but for their names.
void hoard_moves(HoardAsk *a, MoveList l);
#define HOARD_LIST(a, list) hoard_say(a, (list).p, (list).n * sizeof *(list).p)
#define HOARD_ONE(a, x) hoard_say(a, &(x), sizeof(x))

/// One that holds what `hoard_fill` wrote, as far as that is whole.
void hoard_open(Hoard *h, Bytes was);
void hoard_close(Hoard *h);
/// What lies there. It stays where it is until the hoard is closed.
bool hoard_had(Hoard *h, const HoardKey *key, ShelfRead *out);
void hoard_keep(Hoard *h, const HoardKey *key, const Bytes *is);
/// Whether anything was put in since it was opened: else what was read is as good.
bool hoard_grew(Hoard *h);
/// All of it as bytes for a shelf (fig/ask.h, `fill`): what was asked for or made since it was opened, then the rest, up to HOARD_CAP. `of`: a Hoard.
bool hoard_fill(Mem *m, Bytes *to, const void *of);

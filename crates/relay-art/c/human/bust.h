// The head as a sculptor would block it: a cage of some 700 points laid through a face's own landmarks (src/rig/human/head.cage), its
// loops running round the eye, the mouth, the nostril and the ear as the muscles do, made smooth by cage.h. What a person is like moves
// regions of the cage; what a face does moves its loops. Places are centimetres on a head 23.2 cm tall, from the point between the eyes:
// x to its left, y to its back, z up. The C of src/rig/human/bust.rs and chins.rs. The cage is the same for every head: `bust_base` makes
// it once, in the caller's own Mem, and it is handed along from there.
#pragma once
#include "human/cage.h"

enum { BUST_LEVELS = 3 };                                           // how finely the cage can be cut
#define BUST_EYE v3(3.2f, -7.2f, 0.f)                               /* the usual eye's middle, and the radius of its ball */
#define BUST_BALL 1.2f
#define BUST_JAW 0.27f                                              /* how far a jaw opens, and round where */
#define BUST_HINGE v3(5.6f, -0.6f, -1.8f)

/// What a point of the cage is, by its name. LID: loops round the eye, r 0 on the ball under the lids, 2 the lid's front edge, 4 its fold, 6
/// the rim of the socket, 7 the brow; and k where on it, 0 the inner corner, 4 over the pupil, 8 the outer corner. LIP: rows round the
/// mouth, 0 inside, 1 where the lips meet, 2 their fullest, 3 the edge of the red; and where, 0 the upper middle, 5 the corner, 10 the
/// lower middle. EAR: rings from the ear's root to its canal, 0 to 7. BAG: behind the lips, how deep. NECK: how far down it, 0 to 1.
typedef enum { OF_LID, OF_LIP, OF_EAR, OF_BAG, OF_NECK, OF_SKIN } BustIs;
typedef struct { BustIs is; uint8_t r, k; float down; } BustOf;
LIST(BustOf, BustOfs);
typedef struct {
    Words names;
    V3s on;                     // where the surface goes at each point of the cage on the usual head
    BustOfs of;
    CageNets nets;
    V3s still;                  // the usual head at the finest points: what paint and strokes go by, whoever's head it is
    V3s over;                   // how far each of those is over the lips, the lids and the ears
    V2s down;                   // how far down the neck each point of the cage is: 0 on the jaw's edge, 1 on the last row, less than 0 above; beside a nought
    bool has_chains;            // lines along its loops, where its points have no names: upper and lower, from the inner corner to the
    Ids lid[2], edge[2], line[2], red[2];       // outer, or from the middle to the corner
} BustBase;
/// What a head is like: sliders by name, 0 the usual, and the build it goes with.
typedef struct { float (*face)(const void *of, const char *slider); const void *of; float masc, old, young, heavy, lean; } BustLike;
typedef struct { V3 at; float size, tilt, open; } BustEye;          // and how it differs from the usual
typedef struct { V3s on; BustEye eye; } BustHead;                   // where a head's surface goes at each point of the cage

BustBase bust_base(Mem *m);
size_t bust_point(const BustBase *b, const char *name);             // 0 for one there is not
BustHead bust_head(Mem *m, const BustBase *b, const BustLike *like);
/// How far each point of the cage goes for a face's shape: blink squint jaw_open smile frown pucker brow_up brow_down sneer.
V3s bust_feel(Mem *m, const BustBase *b, const BustHead *h, const char *name);
/// A region drawn along: whole in the middle of an egg, nothing at its rim.
static inline V3 bust_pull(V3 q, V3 at, V3 r, V3 by) {
    float x = (q.c[0] - at.c[0]) / r.c[0], y = (q.c[1] - at.c[1]) / r.c[1], z = (q.c[2] - at.c[2]) / r.c[2], d = x * x + y * y + z * z;
    return d >= 1.f ? v3(0.f, 0.f, 0.f) : mul(by, (1.f - d) * (1.f - d));
}

// ---- chins.c: a heavy head, its chins and rolls made of the head's own net
typedef struct { bool has; float much, sag; uint32_t folds; } ChinFat;      // folds: two where none are said
/// What of a head is heavy. brief: it hangs before its shoulders and is cut off along them.
typedef struct { ChinFat chins, neck, jowls, brow; bool brief; } ChinHeavy;
static inline bool chin_any(const ChinHeavy *h) { return h->chins.has || h->neck.has || h->jowls.has || h->brow.has; }
V2s chin_rows(Mem *m, Words names, V3s on);
/// A head's finest points with its flesh laid on. body: what it is on; from: the middle between its ears there, and cm a centimetre.
V3s chin_fatten(Mem *m, const BustBase *b, V3s at, const FleshField *body, V3 from, float cm, const ChinHeavy *heavy, unsigned threads);

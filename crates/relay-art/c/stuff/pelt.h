// The numbers of a beast's hide that its coats ask for, at each place (src/tex/hide.rs, `rows`), in C.
// Handed in, by the part that makes beasts (src/rig/beast): `Pelt`, how its hair lies, its head's own places, the leather of its nose, and
// what of locks, scales and short hair is strewn on the model.
#pragma once
#include "tex/vec.h"

/// How a place of the skin lies: `Hide::lie`'s second answer.
typedef struct { float over, down, tail, along, head; } PeltLie;
/// A hide. Places `q` are in heights at the withers, `n` is over the skin there.
typedef struct {
    const void *of;
    PeltLie (*lie)(const void *of, V3 q, V3 n);
    V3 (*of_place)(const void *of, V3 q);                    // Head::of_place: across, along, up
    void (*leather)(const void *of, V3 q, float out[2]);     // how much it is nose, and lips
    float (*ear_deep)(const void *of, V3 q), (*in_ear)(const void *of, V3 q);
    V3 (*at_eye)(const void *of, V3 q);
    float (*in_eye)(const void *of, V3 q);
    float (*coat_at)(const void *of, V3 q, V3 placed), (*between)(const void *of, V3 q);
    /// On what is strewn on the model (metres again): strewn::lock, strewn::scale, Nap::on.
    void (*lock)(const void *laid, V3 p, V3 n, float long_, float out[5]);
    void (*scale)(const void *laid, V3 p, V3 n, float out[4]);
    void (*nap)(const void *laid, V3 p, V3 n, float out[4]);
    float size;                                              // the withers' height in metres
    V3 ear_out;                                              // ear_axes()[2]
    float ball;                                              // Head::ball
    float fang, ear, eye, lids;                              // its skull's fang, ear_size[0], ball, lids[0]
    bool toed;                                               // whether its feet have toes, and how thick one is
    float toe;
    const char *kind;
} Pelt;
/// How long a lock is in its own widths.
#define PELT_LONG 3.2f

/// The rows its numbers come in. PELT_LOCKS, PELT_SCALES and PELT_NAP are read off what is strewn.
typedef enum { PELT_LIES = 0, PELT_LOCKS = 2, PELT_SCALES = 3, PELT_BARE = 4, PELT_EYES = 5, PELT_THICK = 6, PELT_NAP = 7 } PeltRow;
/// In which row a number (c/recipe's RPeltIs) is, and which of its eight it is there.
PeltRow pelt_row(uint32_t is, uint32_t *which);
static inline bool pelt_strewn(PeltRow row) { return row == PELT_LOCKS || row == PELT_SCALES || row == PELT_NAP; }
typedef struct { float v[8]; } PeltSaid;
/// A row at every place. `laid`: what is strewn for it, NULL for nothing; `px`: metres a pixel.
void pelt_rows(const Pelt *h, PeltRow row, const void *laid, V3s p, V3s n, float px, PeltSaid *out);

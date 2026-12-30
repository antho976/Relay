// The numbers of a skin's marks at each place (src/tex/field.rs, `Field::Hide`), in C.
// Handed in, by the part that makes hides (src/hide/marks.rs, ink.rs): `Marked`, what one body's skin has.
#pragma once
#include "tex/field.h"

/// What the skin is at a point of the mesh, HIDE_IS_PORE to HIDE_IS_NETTED; and which way its creases run.
typedef struct { float is[8]; V3 way; } MarkedHere;
LIST(MarkedHere, MarkedHeres);
enum { MARKED_SAYS = 10 };                       // HIDE_IS_TALL to HIDE_IS_QUICK
/// How large the net a thick hide lies in is, 1 on a body of 1.8 m: metres apart, how many times as long, how much of the skin.
typedef struct {
    const void *of;
    float s;
    MarkedHeres skin;                            // by point; empty for a skin with no zones
    size_t charts;                               // drawings on it
    float (*within)(const void *of, size_t chart, const Round *at);      // Chart::within
    float (*cover)(const void *of, size_t chart, float far, float px);   // Chart::cover
    void (*run)(const void *of, V3s p, V3s n, float px, float (*out)[MARKED_SAYS]);      // Marks::run
    void (*ready)(const void *of);                                       // makes what `run` would make when first asked; NULL for nothing
} Marked;
/// `is`: c/recipe's RHideMarkIs; `h`: NULL for a skin without marks. It stays where it is as long as the batch does.
void marked_run(const Marked *h, uint32_t is, Batch *b, Floats out);

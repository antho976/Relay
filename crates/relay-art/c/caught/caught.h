// What the light does not catch: a model's own pictures held against each other and against its form. Cracks, chips and grain that are only in the colour, and light
// strokes strewn evenly over a piece like confetti. Measured on the finished file, whoever made it. How the bounds were found: tell.c.
#pragma once
#include "review/model.h"

typedef enum { CAUGHT_DRAWN, CAUGHT_STREWN, CAUGHT_KINDS } CaughtKind;
extern const char *const caught_words[CAUGHT_KINDS];
/// What was measured of a kind, whether it is told or not: `is` of `most`, from which on it is told; `what`: of what the number is.
typedef struct { float is, most; const char *what; } CaughtNumber;
/// `drawn on`: marks of the colour that neither relief nor roughness nor the mesh knows of; `strewn`: strokes of wear as evenly laid as dice would. The worst first, of each kind
/// one at most, `worth` 1 and more; nothing where nothing is.
Faults caught_faults(Mem *m, const BodyOf *b, unsigned threads, CaughtNumber numbers[CAUGHT_KINDS]);

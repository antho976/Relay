// What a stranger would find wrong with a model at first sight, measured on what is seen of it: bare flats, one blotch over all, the same line on every
// edge, one thing that goes through another, bodies that only enter each other, a claw only put into its skin, one shape or picture twice, corners on round things, edges cut to nothing, a picture that takes no
// notice of the form, colours too dark or all one; and what went wrong in the making: a surface that is open or turned,
// a bit in the air, a foot that does not reach the ground, lines finer than its picture's pixels, a picture drawn out. The three worst, each with its place, its number and a close picture; nothing where nothing is.
// It informs and refuses nothing.
#pragma once
#include "review/model.h"
#include "review/see.h"

/// Of what goes through what: how many are told, each with a picture of its own.
enum { GLANCE_THROUGH = 4 };
enum { GLANCE_VIEWS = 10, GLANCE_SIDE = 320, GLANCE_KINDS = 19 };
/// What it looks for. A kind's word is what an answer calls it (`glance_words`).
typedef enum { GLANCE_BLANK, GLANCE_BLOTCH, GLANCE_WEAR, GLANCE_ENTERS, GLANCE_TWINS, GLANCE_CORNERS, GLANCE_SHARP, GLANCE_FORM, GLANCE_DARK, GLANCE_EVEN, GLANCE_OPEN, GLANCE_LOOSE, GLANCE_FINE, GLANCE_DRAWN, GLANCE_EYES, GLANCE_SEAT, GLANCE_FEET, GLANCE_FLAT, GLANCE_STREWN } GlanceKind;
extern const char *const glance_words[GLANCE_KINDS];
/// What was measured of a kind, whether it is a fault or not: `is` of `most`, above which it is told; `what`: of what the number is.
typedef struct { float is, most; const char *what; } GlanceNumber;

/// All that is found, the worst first (`worth` 1 and over: told), and what was measured of each kind.
Faults glance_look(Mem *m, const BodyOf *b, unsigned threads, GlanceNumber numbers[GLANCE_KINDS]);
/// The same, and of what goes through what the pictures (those of the findings `enters`, in their order; `n` 0 where they have none), `side` pixels wide; `more`: how many more there are.
typedef struct { size_t side, n, more; SeePhoto photo[GLANCE_THROUGH]; } GlanceShown;
Faults glance_shown(Mem *m, const BodyOf *b, unsigned threads, GlanceNumber numbers[GLANCE_KINDS], GlanceShown *shown);
/// The answer, and its sheet of close pictures in the folder. `numbers`: tells what was measured too.
Doc *glance_call(Mem *m, Star *s, const char *root, const char *rel, const BodyOf *b, bool numbers, bool inline_, unsigned threads);

// What is done to a whole row of numbers at once, eight side by side where the processor can.
#pragma once
#include "tex/vec.h"

typedef enum { ADD, SUB, MUL, MIN, MAX } How;
void row_fill(Floats x, float v);
/// `b` joined to `x`; it is to be as long.
void row_join(How how, Floats x, Floats b);
/// `mid` and `by` times what it is (or, for `round`, times how far from 0 it is); between 0 and 1.
void row_even(Floats x, float mid, float by, bool round);
/// `mean` and `much` of how far it is from that.
void row_fade(Floats x, float mean, float much);
/// 0 at `a` and less, 1 from 1 / `by` past it on, and smoothly between.
void row_step(Floats x, float a, float by);
/// How many of its radii `r` each place is from `at`; and how far it is along `e` from `from`, 0 to 1, `l` being `e` times itself.
void row_ball(V3s p, V3 at, V3 r, Floats out);
void row_toward(V3s p, V3 from, V3 e, float l, Floats out);

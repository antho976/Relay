// The kinds of live_*.c, each an entry of start_LIVE (live.c).
#pragma once
#include "start/start.h"

extern const StartKind start_HAND;
#define ROWS(...) (const StartRow[]){__VA_ARGS__}, sizeof (StartRow[]){__VA_ARGS__} / sizeof (StartRow)
#define PTS(...) (const D3[]){__VA_ARGS__}, sizeof (D3[]){__VA_ARGS__} / sizeof (D3)
static const D3 LEFT_ = {{1., 0., 0.}}, RIGHT_ = {{-1., 0., 0.}}, FRONT_ = {{0., -1., 0.}}, BACK_ = {{0., 1., 0.}}, UP_ = {{0., 0., 1.}}, DOWN_ = {{0., 0., -1.}}, NO_ = {{0., 0., 0.}};
static inline double mixed(double a, double b, double t) { return a + (b - a) * t; }
static inline D3 between(D3 a, D3 b, double t) { return dadd(a, dmul(dsub(b, a), t)); }
static inline double deg(double x) { return x * 0.017453292519943295; }
static inline double eased(double x) { x = within(x, 0., 1.); return x * x * (3. - 2. * x); }

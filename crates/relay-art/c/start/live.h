// The kinds of live_*.c, each an entry of start_LIVE (live.c), and what they share.
#pragma once
#include "start/start.h"

extern const StartKind start_PERSON, start_HEAD, start_TORSO, start_ARM, start_HAND, start_LEG, start_FOOT;
#define ROWS(...) (const StartRow[]){__VA_ARGS__}, sizeof (StartRow[]){__VA_ARGS__} / sizeof (StartRow)
#define PTS(...) (const D3[]){__VA_ARGS__}, sizeof (D3[]){__VA_ARGS__} / sizeof (D3)
#define HAVE(rows) (const StartRow *)(rows), sizeof (rows) / sizeof *(rows)
static const D3 LEFT_ = {{1., 0., 0.}}, RIGHT_ = {{-1., 0., 0.}}, FRONT_ = {{0., -1., 0.}}, BACK_ = {{0., 1., 0.}}, UP_ = {{0., 0., 1.}}, DOWN_ = {{0., 0., -1.}}, NO_ = {{0., 0., 0.}};
static inline double mixed(double a, double b, double t) { return a + (b - a) * t; }
static inline D3 between(D3 a, D3 b, double t) { return dadd(a, dmul(dsub(b, a), t)); }
static inline double deg(double x) { return x * 0.017453292519943295; }
static inline double eased(double x) { x = within(x, 0., 1.); return x * x * (3. - 2. * x); }
/// 1 stays 1; `by` says how much of a slider's way a part goes.
static inline double part_of(double slider, double by) { return 1. + (slider - 1.) * by; }
/// One of a kind as it usually is, for start_other.
static inline StartAsk usual_of(const StartKind *k, const char *form) { StartAsk a = {.kind = k}; for (size_t i = 0; i < START_FORMS && k->forms[i]; i++) if (!strcmp(k->forms[i], form)) a.form = i; start_usual(&a); return a; }
static inline void set_to(StartAsk *a, const char *slider, double x) { for (size_t i = 0; i < START_SLIDERS && a->kind->sliders[i].name; i++) if (!strcmp(a->kind->sliders[i].name, slider)) a->set[i] = within(x, a->kind->sliders[i].least, a->kind->sliders[i].most); }

void start_beast_head(StartWork *w), start_bird_head(StartWork *w);     // live_beast.c, live_bird.c: forms of "head"

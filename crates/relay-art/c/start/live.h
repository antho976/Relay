// The kinds of live_*.c, each an entry of start_LIVE (live.c), and what they share.
#pragma once
#include "start/start.h"

extern const StartKind start_PERSON, start_HEAD, start_TORSO, start_ARM, start_HAND, start_LEG, start_FOOT;                  // people
extern const StartKind start_BEAST, start_PAW, start_HOOF, start_EAR, start_EYE, start_HORN, start_CLAW, start_TAIL, start_MUZZLE, start_BEAK, start_FIN;
extern const StartKind start_BIRD, start_WING, start_FISH, start_INSECT, start_SNAKE, start_BODY, start_TREE, start_LEAF, start_FLOWER, start_MUSHROOM;
#define ROWS(...) (const StartRow[]){__VA_ARGS__}, sizeof (StartRow[]){__VA_ARGS__} / sizeof (StartRow)
#define PTS(...) (const D3[]){__VA_ARGS__}, sizeof (D3[]){__VA_ARGS__} / sizeof (D3)
#define HAVE(rows) (const StartRow *)(rows), sizeof (rows) / sizeof *(rows)
static const D3 LEFT_ = {{1., 0., 0.}}, RIGHT_ = {{-1., 0., 0.}}, FRONT_ = {{0., -1., 0.}}, BACK_ = {{0., 1., 0.}}, UP_ = {{0., 0., 1.}}, DOWN_ = {{0., 0., -1.}}, NO_ = {{0., 0., 0.}};
static inline double lerpd(double a, double b, double t) { return a + (b - a) * t; }
static inline D3 between(D3 a, D3 b, double t) { return dadd(a, dmul(dsub(b, a), t)); }
static inline double deg(double x) { return x * 0.017453292519943295; }
static inline double eased(double x) { x = within(x, 0., 1.); return x * x * (3. - 2. * x); }
/// 1 stays 1; `by` says how much of a slider's way a part goes.
static inline double share_of(double slider, double by) { return 1. + (slider - 1.) * by; }
/// One of a kind as it usually is, for start_other.
static inline StartAsk usual_of(const StartKind *k, const char *form) { StartAsk a = {.kind = k}; a.form = start_form(k, recipe_words(form)); if (a.form == START_FORMS) give_up("a start of a form there is not"); start_usual(&a); return a; }
static inline void set_to(StartAsk *a, const char *slider, double x) { for (size_t i = 0; i < START_SLIDERS && a->kind->sliders[i].name; i++) if (!strcmp(a->kind->sliders[i].name, slider)) a->set[i] = within(x, a->kind->sliders[i].least, a->kind->sliders[i].most); }

void start_beast_head(StartWork *w), start_bird_head(StartWork *w);     // live_beast.c, live_bird.c: forms of "head"
void start_beast_leg(StartWork *w), start_bird_leg(StartWork *w);       // and of "leg"
/// live_beast.c: toes before a knuckle down to where they end, and the wall of a hoof from its top; `spot` names the place at its front.
void start_paw_at(StartWork *w, D3 knuckle, D3 tip, double wide_, double toe, double spread, double claw, const char *spot, bool both);
void start_hoof_at(StartWork *w, D3 top, D3 tip, double wide_, bool cloven, const char *spot, bool both);
/// live_people.c: a bird's toes round where its shank ends, on the ground; `spot` NULL: each toe has its own place.
void start_talons_at(StartWork *w, D3 at, double t, double spread, double n_, bool web, const char *spot, bool both);
/// live_parts.c: a beak that lies so, its tip given as it would lie by itself.
D3 start_beak_at(StartWork *w, const Xf *lies, double l, double wd, double hi, double hook, double flat, double open);

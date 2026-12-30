// Half-made shapes to begin from: `start("hand", curl=.6)`. No finished thing: what somebody would block out in the first ten minutes, right in
// proportion and in its big forms, with places on it told by name, on which the next part is set (call/start.c, `.set()`), so that any two become one body.
//
// Each kind is one entry of a list and one function that lays it down in metres, at the size the thing usually has:
//   live.c, live_*.c   what lives: clay (steps of balls, limbs, flaps, swellings), `start_limb` .. below
//   made.c, made_*     what is made: solids, written in recipes of the tool's own (made.h)
// Whatever has a foot stands on z = 0, all else grows up z from its root at (0, 0, 0); its front, palm or underside to -Y, its left at +X. A kind with a root is
// a part, set on another by that place, wherever it is on it. Whoever calls brings it to its size.
//
//   StartAsk ask = {.kind = start_kind("hand"), .form = 0}; start_usual(&ask);
//   StartWork w; if (!start_lay(m, &ask, &w)) .. w.why; else w.shape, w.spots
#pragma once
#include "recipe/recipe.h"

enum { START_FORMS = 16, START_SLIDERS = 4 };
/// A place on it. out: the way off it, one long; front: which way what is set there faces; r: how thick what grows there usually is, half across.
typedef struct { const char *name; D3 at, out, front; double r; } StartSpot;
LIST(StartSpot, StartSpots);
/// `usual`: by form; one that is 0 past the first is as the first (say NONE for a true 0 there).
typedef struct { const char *name; double least, most, usual[START_FORMS]; } StartSlider;
#define START_NONE 1e-12
typedef struct StartWork StartWork;
typedef struct {
    const char *name, *also[4];
    const char *forms[START_FORMS + 1];                         // the first is what it is unsaid; NULL after the last, or none at all; "light|dog": either word
    StartSlider sliders[START_SLIDERS];                         // `name` NULL after the last
    double size[START_FORMS];                                   // metres, by form as `usual`: how long, or how high what stands is, as `make` lays it down
    const char *root;                                           // the place it grows from; NULL: it stands by itself, and is set by its middle
    void (*make)(StartWork *w);
    bool said;                                                  // each of its forms is a name by itself: start("horse")
} StartKind;
extern const StartKind *const start_LIVE[];    // NULL after the last
const StartKind *start_kind(Text name);                         // NULL for none
const StartKind *start_nth(size_t i);                           // NULL past the last
size_t start_form(const StartKind *k, Text name);               // START_FORMS for none
const StartKind *start_kind_of(Text name, size_t *form);        // a kind by its name, or by that of one of its forms; `form` is that, or START_FORMS
double start_slid(const StartSlider *s, size_t form);           // as it is unsaid
double start_long(const StartKind *k, size_t form);

typedef struct { const StartKind *kind; size_t form; double set[START_SLIDERS]; } StartAsk;
void start_usual(StartAsk *a);
struct StartWork {
    Mem *m;
    const StartAsk *ask;
    const char *form;                                           // "" where it has none
    StartSpots spots;
    RShape shape;                                               // what came out: the clay of its steps
    RClaySteps steps, late;                                     // late: what is drawn on the skin, once all forms are there
    double narrow;                            // half as thick as its thinnest part is
    double size;                                                // how long it came out, where its sliders say; 0 as `StartKind.size` has it
    double by;                                                  // all of it so many times as large as it was laid down; 0: 1
    const char *why;
};
bool start_lay(Mem *m, const StartAsk *a, StartWork *w);
double start_set(const StartWork *w, const char *slider);
bool start_is(const StartWork *w, const char *form);
RClay start_scaled(Mem *m, const RClay *c, double by);          // the clay so many times as large, its joins with it
RShape start_larger(Mem *m, const RShape *s, double by);        // any shape; clay as clay
double start_fine(double size, double skin, double narrow);     // metres between the points of its skin, by how long it is and how much skin it has: coarse, but no thin part is lost

// ---- for who lays one down
/// A place. `both`: "left .." at +x and "right ..", its mirror image.
void start_spot(StartWork *w, const char *name, D3 at, D3 out, D3 front, double r, bool both);
const StartSpot *start_place(const StartSpots *s, const char *name);   // NULL for none
/// Rows of x, y, z, how far it goes out across and along `up` (0: as far). join: how wide it melts into what is there, below 0 as suits it.
typedef double StartRow[5];
void start_limb(StartWork *w, const StartRow *rows, size_t n, D3 up, double join, bool both);
/// The same as one skin through rings, for what is thicker than its rows are apart (a limb that is so and does not bend much becomes one by itself); square: 0 round, 1 a box;
/// flat: its rings all lie across the straight way from the first to the last, as slices do, however the middle goes.
void start_tube(StartWork *w, const StartRow *rows, size_t n, D3 up, double square, bool flat, double join, bool both);
void start_ball(StartWork *w, D3 at, D3 r, D3 turned, double join, bool both);
void start_flap(StartWork *w, const D3 *rim, size_t n, const D3 *in, size_t more, double thick, double join, bool both);
/// The last step, or both of a pair, takes away what it would have put there.
void start_cuts(StartWork *w, bool both);
void start_named(StartWork *w, const char *mark, bool both);    // or has a mark for paint to find
void start_swell(StartWork *w, double wide, double high, const D3 *at, size_t n, bool both);
void start_line(StartWork *w, double wide, double high, const D3 *at, size_t n, bool both);
void start_soften(StartWork *w, D3 at, double r, double by, bool both);
/// Another kind laid down in this one: its root at `at`, growing `out`, its front to `front`, `by` as large as it is usually, its first step melting in
/// `join` wide. `both`: and in the mirror.
void start_other(StartWork *w, const StartAsk *a, D3 at, D3 out, D3 front, double by, double join, const char *named, bool both);
Xf start_way(D3 at, D3 out, D3 front, double by);               // the turn that brings +Z to `out` and -Y towards `front`
D3 start_at(const Xf *x, D3 p);                                  // a place once it lies so
D3 start_turned(const Xf *x, D3 way);                            // and a way, one long
double start_by(const double (*rows)[2], size_t n, double x);   // read off a line through (x, y), x rising; level past its ends
double start_smooth(const double (*rows)[2], size_t n, double x);     // the same, round through its points

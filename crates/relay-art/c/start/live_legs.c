// Legs of all sorts, standing: down to a foot, a paw, a hoof, a bird's toes, or the one point of an insect's.
#include "start/live.h"

/// An insect's: three pieces, up to its knee and down to the ground.
static void thin(StartWork *w) {
    const double t = .0125 * start_set(w, "thick"), l = .40 * start_set(w, "long"), up = lerpd(.62, .30, start_set(w, "bend"));
    const D3 hip = d3(0., 0., l * .60), knee = d3(0., -l * .36, l * (.55 + up)), ankle = d3(0., -l * .78, l * .10), end = d3(0., -l * .98, t * .5);
    start_limb(w, ROWS({hip.c[0], hip.c[1], hip.c[2], t * 1.25, t * 1.25}, {0., lerpd(hip.c[1], knee.c[1], .5), lerpd(hip.c[2], knee.c[2], .5), t * 1.45, t * 1.45}, {0., knee.c[1], knee.c[2], t * 1.05, t * 1.05}, {0., lerpd(knee.c[1], ankle.c[1], .5), lerpd(knee.c[2], ankle.c[2], .5), t * .85, t * .85}, {0., ankle.c[1], ankle.c[2], t * .60, t * .60}, {0., end.c[1], end.c[2], t * .45, t * .45}), UP_, 0., false);
    start_spot(w, "hip", hip, d3(0., .6, -.5), FRONT_, t * 1.25, false);
    start_spot(w, "knee", dadd(knee, d3(0., 0., t)), UP_, FRONT_, t * .8, false);
    start_spot(w, "toe", end, d3(0., -1., -.3), DOWN_, t * .4, false);
    w->size = l;
}
static void leg(StartWork *w) {
    if (start_is(w, "dog") || start_is(w, "hoofed")) { start_beast_leg(w); return; }
    if (start_is(w, "bird")) { start_bird_leg(w); return; }
    if (start_is(w, "insect")) { thin(w); return; }
    const double t = start_set(w, "thick"), l = start_set(w, "long"), bend = start_set(w, "bend");
    const double h = .925 * l, z0 = .100, up = h - z0, back = bend * .30 * up;
    #define UP(s) (z0 + up * (s))
    // Thigh and calf, the knee ahead where it bends.
    start_tube(w, ROWS({0., .004, UP(1.02), .074 * t, .080 * t}, {.003, -.004 - back * .22, UP(.88), .079 * t, .087 * t}, {.001, -.004 - back * .60, UP(.72), .070 * t, .077 * t}, {.002, .000 - back * .92, UP(.58), .055 * t, .059 * t}, {0., .000 - back, UP(.49), .051 * t, .055 * t},
        {.001, .008 - back * .82, UP(.41), .050 * t, .055 * t}, {.002, .013 - back * .64, UP(.32), .053 * t, .058 * t}, {0., .008 - back * .42, UP(.20), .043 * t, .046 * t}, {0., .001 - back * .18, UP(.09), .029 * share_of(t, .7), .036 * share_of(t, .7)}, {0., 0., UP(0.), .0275 * share_of(t, .6), .0360 * share_of(t, .6)}), FRONT_, 0., false, 0., false);
    start_ball(w, d3(0., -.036 * t - back, UP(.505)), d3(.027 * t, .018 * t, .032 * t), NO_, .030, false);
    StartAsk f = usual_of(&start_FOOT, "person");
    set_to(&f, "thick", share_of(t, .6));
    if (start_is(w, "person")) start_other(w, &f, d3(0., 0., z0), DOWN_, FRONT_, 1., .012, "", false);
    start_spot(w, "hip", d3(0., 0., UP(1.)), UP_, FRONT_, .080 * t, false);
    start_spot(w, "knee", d3(0., -.057 * t - back, UP(.50)), FRONT_, DOWN_, .028 * t, false);
    start_spot(w, "calf", d3(0., .070 * t - back * .64, UP(.32)), BACK_, DOWN_, .03 * t, false);
    start_spot(w, "ankle", d3(0., 0., z0), DOWN_, FRONT_, .031 * share_of(t, .6), false);
    w->size = h;
    #undef UP
}
const StartKind start_LEG = {.name = "leg", .forms = {"person", "bare", "dog|cat", "hoofed|horse", "bird", "insect"}, .root = "hip", .size = {.925, .925, .40, 1.15, .40, .40}, .make = leg, .sliders = {{"thick", .4, 2., {1.}}, {"long", .4, 2., {1.}}, {"bend", 0., 1., {START_NONE}}}};

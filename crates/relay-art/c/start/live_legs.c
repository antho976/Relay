// Legs of all sorts, standing: down to a foot, a paw, a hoof, a bird's toes, or the one point of an insect's.
#include "start/live.h"

static void leg(StartWork *w) {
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
const StartKind start_LEG = {.name = "leg", .forms = {"person", "bare"}, .root = "hip", .size = {.925}, .make = leg, .sliders = {{"thick", .4, 2., {1.}}, {"long", .4, 2., {1.}}, {"bend", 0., 1., {START_NONE}}}};

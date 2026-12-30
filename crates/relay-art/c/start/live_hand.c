// Hands: a palm, and fingers bent at three joints each by one slider.
#include "start/live.h"

typedef struct { double at[3], long_[3], r; } Finger;           // where it leaves the palm; its three bones; half as thick at its root
static const Finger INDEX = {{-.0300, -.001, .0920}, {.043, .026, .022}, .0097}, MIDDLE = {{-.0095, .001, .0970}, {.047, .030, .023}, .0100}, RING = {{.0115, .000, .0930}, {.043, .028, .023}, .0094}, PINKY = {{.0305, -.003, .0835}, {.034, .020, .020}, .0084};
/// How far each joint is bent, degrees, as `curl` goes from flat through loose and holding to a fist.
static const double BENT[4][3] = {{0., 2., 2.}, {14., 26., 16.}, {44., 62., 34.}, {82., 100., 66.}}, CURLED[4] = {0., .25, .65, 1.};
/// The thumb's four joints then, from the wrist on.
static const D3 THUMB[4][4] = {
    {{{-.018, -.006, .020}}, {{-.0420, -.012, .0500}}, {{-.0640, -.0150, .0790}}, {{-.0790, -.0160, .1050}}},
    {{{-.018, -.007, .020}}, {{-.0400, -.020, .0500}}, {{-.0560, -.0310, .0800}}, {{-.0620, -.0400, .1070}}},
    {{{-.018, -.009, .020}}, {{-.0340, -.032, .0480}}, {{-.0330, -.0540, .0740}}, {{-.0200, -.0660, .0960}}},
    {{{-.018, -.009, .020}}, {{-.0390, -.029, .0480}}, {{-.0350, -.0520, .0700}}, {{-.0110, -.0565, .0850}}}};
static double by_curl(const double q[4], double curl) {
    size_t i = 0;
    while (i < 2 && curl > CURLED[i + 1]) i++;
    return lerpd(q[i], q[i + 1], (curl - CURLED[i]) / (CURLED[i + 1] - CURLED[i]));
}
static D3 thumb_at(size_t joint, double curl) {
    D3 o;
    for (int k = 0; k < 3; k++) { const double q[4] = {THUMB[0][joint].c[k], THUMB[1][joint].c[k], THUMB[2][joint].c[k], THUMB[3][joint].c[k]}; o.c[k] = by_curl(q, curl); }
    return o;
}
static Finger blended(Finger a, Finger b, double t) {
    Finger o;
    for (int k = 0; k < 3; k++) { o.at[k] = lerpd(a.at[k], b.at[k], t); o.long_[k] = lerpd(a.long_[k], b.long_[k], t); }
    o.r = lerpd(a.r, b.r, t);
    return o;
}
static void finger(StartWork *w, Finger f, double splay, double curl, double thick, const char *name) {
    // It lies in a plane that is turned `splay` about the palm's front, and bends there towards the palm.
    const D3 side = d3(cos(deg(splay)), 0., -sin(deg(splay))), along = d3(sin(deg(splay)), 0., cos(deg(splay)));
    StartRow rows[8]; double a = 0.; D3 at = d3(f.at[0], f.at[1], f.at[2]), was = at, way = along;
    size_t n = 0;
    #define ROW_(p, r, r2) do { const D3 q_ = (p); rows[n][0] = q_.c[0]; rows[n][1] = q_.c[1]; rows[n][2] = q_.c[2]; rows[n][3] = (r); rows[n][4] = (r2); n++; } while (0)
    const double r = f.r * thick;
    ROW_(dsub(at, dmul(along, f.long_[0] * .45)), r * .95, r * .95);
    for (int k = 0; k < 3; k++) {
        const double q[4] = {BENT[0][k], BENT[1][k], BENT[2][k], BENT[3][k]}, fat = k == 0 ? 1.03 : k == 1 ? .97 : .88;
        a += deg(by_curl(q, curl));
        ROW_(at, r * fat, r * fat * 1.04);
        way = dadd(dmul(along, cos(a)), dmul(FRONT_, sin(a)));
        if (k < 2) ROW_(dadd(at, dmul(way, f.long_[k] * .5)), r * fat * .95, r * fat * .95);
        was = at;
        at = dadd(at, dmul(way, f.long_[k] - (k == 2 ? r * .74 : 0.)));
    }
    ROW_(at, r * .78, r * .70);
    #undef ROW_
    start_limb(w, (const StartRow *)rows, n, dcross(way, side), .0060, false);
    const D3 out = dmul(dsub(at, was), 1. / dlen(dsub(at, was)));
    start_spot(w, name, dadd(at, dmul(out, r * .74)), out, dadd(dmul(along, sin(a)), dmul(FRONT_, cos(a))), r * .6, false);
}
static void hand(StartWork *w) {
    const double curl = start_set(w, "curl"), spread = start_set(w, "spread"), t = start_set(w, "thick"), many = floor(start_set(w, "fingers") + .5);
    static const char *const TIPS[5][5] = {{"middle tip"}, {"index tip", "ring tip"}, {"index tip", "middle tip", "ring tip"}, {"index tip", "middle tip", "ring tip", "pinky tip"}, {"index tip", "middle tip", "ring tip", "pinky tip", "sixth tip"}};
    const Finger all[4] = {INDEX, MIDDLE, RING, PINKY};
    const size_t n = (size_t)many - 1;
    // The palm: narrow at the wrist, broad and flat at the knuckles, a pad under the thumb and one across from it.
    start_tube(w, ROWS({0., .002, 0., .0270 * t, .0200 * t}, {-.001, .002, .022, .0310 * t, .0190 * t}, {-.001, .001, .052, .0375, .0155 * t}, {0., .000, .074, .0385, .0125 * t}, {0., -.001, .086, .0370, .0095 * t}), FRONT_, .15, true, 0., false);
    start_ball(w, d3(-.0225, -.0080, .0390), d3(.0155 * t, .0140 * t, .0300), d3(0., -28., 0.), .018, false);
    start_ball(w, d3(.0215, -.0050, .0400), d3(.0135 * t, .0110 * t, .0320), d3(0., 5., 0.), .018, false);
    for (size_t i = 0; i < n; i++) {
        // Fewer or more than four stand as far apart as there is room.
        const double on = n > 1 ? 3. * (double)i / (double)(n - 1) : 1.2, k = floor(on);
        Finger f = blended(all[(size_t)k], all[k < 3. ? (size_t)k + 1 : 3], on - k);
        if (n != 4) f.r *= n < 4 ? lerpd(1.32, 1.12, ((double)n - 1.) / 2.) : .86;
        finger(w, f, lerpd(-1.5, 24., spread) * (on - 1.15) / 1.85, curl, t, TIPS[n - 1][i]);
    }
    D3 j[4];
    for (size_t k = 0; k < 4; k++) j[k] = thumb_at(k, curl);
    // Held out with the fingers spread.
    for (size_t k = 1; k < 4 && curl < .5; k++) j[k] = dadd(j[k], dmul(d3(-.0075 * (double)k, 0., -.0040 * (double)k), (spread - .3) * (1. - 2. * curl)));
    start_limb(w, ROWS({j[0].c[0], j[0].c[1], j[0].c[2], .0120 * t, .0120 * t}, {j[1].c[0], j[1].c[1], j[1].c[2], .0118 * t, .0125 * t}, {j[2].c[0], j[2].c[1], j[2].c[2], .0104 * t, .0104 * t}, {j[3].c[0], j[3].c[1], j[3].c[2], .0092 * t, .0080 * t}), FRONT_, .010, false);
    const D3 end = dsub(j[3], j[2]);
    start_spot(w, "wrist", d3(0., .002, 0.), DOWN_, FRONT_, .0235 * t, false);
    start_spot(w, "thumb tip", dadd(j[3], dmul(end, .0085 / dlen(end))), end, FRONT_, .006 * t, false);
    start_spot(w, "palm", d3(0., -.013 * t, .058), FRONT_, UP_, .020, false);
    start_spot(w, "back", d3(0., .017 * t, .055), BACK_, UP_, .020, false);
}
const StartKind start_HAND = {.name = "hand", .also = {"fist", "glove"}, .forms = {"relaxed", "flat", "holding", "fist"}, .root = "wrist", .size = {.19}, .make = hand,
    .sliders = {{"curl", 0., 1., {.25, START_NONE, .65, 1.}}, {"spread", 0., 1., {.3, .3, .1, START_NONE}}, {"thick", .6, 1.8, {1.}}, {"fingers", 2., 6., {5.}}}};

// Birds by the measures c/bird has of its kinds, their heads, and wings of all sorts.
#include "start/live.h"
#include "bird/work.h"

static const char *const BIRDS[] = {"crow", "eagle", "duck", "swan", "heron", "owl", "chicken", "ostrich", "parrot"};
/// The forms of "head" that are a bird's.
static const char *const HEADS[4][2] = {{"bird", "crow"}, {"eagle", "eagle"}, {"duck", "duck"}, {"owl", "owl"}};
static BirdPlan plan_of(StartWork *w, const char *kind, double neck, double legs, double head, double beak) {
    RBirdRecipe r; BirdPlan p; const char *why = "";
    if (!bird_of(kind, &r)) give_up("a start is made by a bird there is not");
    r.neck = neck; r.legs = legs; r.head = head; r.beak = beak;
    if (!bird_plan(w->m, &r, &p, &why)) give_up(why);
    return p;
}
static void row(StartRow *o, D3 at, double r, double r2) { (*o)[0] = at.c[0]; (*o)[1] = at.c[1]; (*o)[2] = at.c[2]; (*o)[3] = r; (*o)[4] = r2; }
/// Its skull, cheeks, eyes and beak: `by` added to its places, `s` metres to its trunk's length.
static void skull(StartWork *w, const BirdPlan *p, D3 by, double s, double thick, double jaw) {
    const BirdKind *k = &p->k; const double hl = (double)k->head.long_ * s, hh = (double)k->head.high * s, hw = (double)k->head.wide * s * thick, disc = (double)k->head.disc, ball = (double)p->ball * s;
    #define P(v) dadd(by, dmul(wide(v), s))
    const D3 c = P(p->skull), beak = P(p->beak);
    start_ball(w, c, d3(.5 * hw, .5 * hl, .5 * hh), NO_, .22 * hh, false);
    start_ball(w, between(c, beak, .52), d3(least(.86 * (double)k->beak.wide * s, .46 * hw), .64 * dlen(dsub(beak, c)), least(.92 * (double)k->beak.high * s, .44 * hh)), NO_, .22 * hh, false);
    start_ball(w, dadd(c, d3(.22 * hw, -.10 * hl, -.16 * hh)), d3(.24 * hw, .30 * hl, .28 * hh), NO_, .22 * hh, true);
    if (disc > 0.) {
        // Two dishes side by side and the ridge between them.
        start_ball(w, dadd(c, d3(.20 * hw, -.40 * hl, -.03 * hh)), d3(.30 * hw, .12 * hl, .45 * hh), d3(0., 0., 10.), .14 * hh, true);
        start_ball(w, dadd(c, d3(.21 * hw, -.60 * hl, -.02 * hh)), d3(.19 * hw, .10 * hl, .30 * hh), NO_, .06 * hh, true);
        start_cuts(w, true);
    }
    D3 look = wide(p->look), eye = P(bird_eye(p)); eye.c[0] += (thick - 1.) * hw * .4;
    start_ball(w, dsub(eye, dmul(look, ball * .15)), d3(ball * 1.12, ball * 1.12, ball * 1.05), NO_, ball * .25, true);
    start_named(w, "eye", true);
    if (k->head.brow > .3f) start_limb(w, ROWS({eye.c[0] * .82, eye.c[1] - 1.5 * ball, eye.c[2] + .85 * ball, .30 * ball, .30 * ball}, {eye.c[0] + .22 * ball, eye.c[1] - .1 * ball, eye.c[2] + 1.02 * ball, .40 * ball, .36 * ball}, {eye.c[0], eye.c[1] + 1.6 * ball, eye.c[2] + .85 * ball, .28 * ball, .28 * ball}), UP_, .5 * ball, true);
    const double l = (double)k->beak.long_ * s, bw = (double)k->beak.wide * s * .5, bh = (double)k->beak.high * s * .5 * jaw; const Xf lies = start_way(dadd(beak, d3(0., .10 * l, 0.)), d3(0., -1., -.10), DOWN_, 1.);
    const D3 tip = start_at(&lies, start_beak_at(w, &lies, l * 1.10, bw, bh * 1.35, (double)k->beak.hook * 82. + 4., (double)k->beak.flat, 0.));
    start_spot(w, "crown", dadd(c, d3(0., 0., .5 * hh)), UP_, FRONT_, .22 * hw, false);
    start_spot(w, "eye", dadd(eye, dmul(look, ball * .9)), look, DOWN_, ball, true);
    start_spot(w, "beak", dadd(beak, d3(0., -.05 * l, 0.)), FRONT_, DOWN_, sqrt(bw * bh), false);
    start_spot(w, "beak tip", tip, FRONT_, DOWN_, bw * .15, false);
    start_spot(w, "chin", dadd(c, d3(0., -.28 * hl, -.42 * hh)), DOWN_, FRONT_, .18 * hw, false);
    start_spot(w, "horn", dadd(c, d3(.26 * hw, -.02 * hl, .43 * hh)), d3(.5, 0., 1.), FRONT_, .10 * hw, true);
    start_spot(w, "ear", dadd(c, d3(.40 * hw, .12 * hl, .28 * hh)), d3(1., .2, .7), FRONT_, .12 * hw, true);
    #undef P
}
void start_bird_head(StartWork *w) {
    size_t i = 0;
    while (strcmp(HEADS[i][0], w->form) != 0) i++;
    const BirdPlan p = plan_of(w, HEADS[i][1], 1., 1., 1., within(start_set(w, "nose") * lerpd(1., start_set(w, "long"), .6), .4, 2.)); const double s = (double)p.size, hh = (double)p.k.head.high * s, hl = (double)p.k.head.long_ * s, r = (double)p.k.neck.top * s * start_set(w, "thick"), high = 1.15 * hh;
    // It stands on a piece of its neck.
    const D3 by = dsub(d3(0., -.24 * hl, high), dmul(wide(p.skull), s)), c = d3(0., -.24 * hl, high);
    start_tube(w, ROWS({0., .10 * hl, 0., r * 1.35, r * 1.40}, {0., .10 * hl, high * .45, r * 1.05, r * 1.08}, {0., c.c[1] + .10 * hl, c.c[2] - .05 * hh, r * .95, r * .95}), FRONT_, 0., false, 0., false);
    skull(w, &p, by, s, lerpd(1., start_set(w, "thick"), .4), start_set(w, "jaw"));
    start_spot(w, "neck", d3(0., .10 * hl, 0.), DOWN_, FRONT_, r * 1.35, false);
    w->size = high + .5 * hh;
}
/// Thigh, shank and toes, `by` added to their places.
static void leg(StartWork *w, const BirdPlan *p, D3 by, double join, double wide_, bool both) {
    #define L(v) dadd(by, dmul(wide(v), s))
    const BirdKind *k = &p->k; const double s = (double)p->size, wd = (double)k->wide * s * wide_, deep = (double)k->deep * s * wide_; const D3 hip = L(p->leg[0]), knee = L(p->leg[1]), ankle = L(p->leg[2]), foot = L(p->leg[3]); const double thick = (double)k->leg.thick * s * wide_, q = k->leg.boot < 0.f ? .80 : 1., boot = most((double)k->leg.boot, 0.), low = thick * (1.30 + .7 * boot), calf = thick * 1.6 + .10 * wd * q;
    const D3 a = between(hip, knee, .55), b = between(knee, ankle, .42), c = between(knee, ankle, .80);
    start_tube(w, ROWS({lerpd(by.c[0], hip.c[0], .92), hip.c[1], hip.c[2], .32 * wd, .46 * deep * q}, {a.c[0], a.c[1], a.c[2], .33 * wd, .42 * deep * q}, {knee.c[0], knee.c[1], knee.c[2], .26 * wd * q, .33 * deep * q}, {b.c[0], b.c[1], b.c[2], calf, calf * 1.12}, {c.c[0], c.c[1], c.c[2], low, low * 1.1}, {ankle.c[0], ankle.c[1], ankle.c[2], thick * 1.08, thick * 1.16}), FRONT_, 0., false, join, both);
    const D3 sole = d3(foot.c[0], foot.c[1], least(ankle.c[2] * .5, foot.c[2] + thick * 4.));
    start_limb(w, ROWS({ankle.c[0], ankle.c[1], ankle.c[2], thick * 1.10, thick * 1.18}, {lerpd(ankle.c[0], sole.c[0], .5), lerpd(ankle.c[1], sole.c[1], .5), lerpd(ankle.c[2], sole.c[2], .5), thick * .90, thick * .96}, {sole.c[0], sole.c[1], sole.c[2], thick * .98, thick * 1.02}), FRONT_, thick * .3, both);
    start_talons_at(w, sole, most(thick * .92, (double)k->toe.thick * s * 1.05), .5, (double)k->toe.long_ * s, k->toe.is == TOES_WEB, both ? "foot" : "toe", both);
    #undef L
}
void start_bird_leg(StartWork *w) {
    const double thick = start_set(w, "thick"); const BirdPlan p = plan_of(w, "eagle", 1., within(start_set(w, "long"), .5, 1.7), 1., 1.); const double s = (double)p.size; const D3 by = dmul(d3((double)p.leg[0].c[0], (double)p.leg[0].c[1], 0.), -s), hip = dadd(by, dmul(wide(p.leg[0]), s)), knee = dadd(by, dmul(wide(p.leg[1]), s)), ankle = dadd(by, dmul(wide(p.leg[2]), s));
    leg(w, &p, by, 0., thick, false);
    start_spot(w, "hip", hip, UP_, FRONT_, .36 * (double)p.k.deep * s * thick, false);
    start_spot(w, "knee", dadd(knee, d3(0., -.30 * (double)p.k.deep * s * thick, 0.)), FRONT_, DOWN_, .10 * s * thick, false);
    start_spot(w, "ankle", dadd(ankle, d3(0., (double)p.k.leg.thick * s * thick, 0.)), BACK_, DOWN_, (double)p.k.leg.thick * s * thick, false);
    w->size = hip.c[2];
}
static void bird(StartWork *w) {
    static const double TRUNK[9][4] = {{-.05, .15, .17, .20}, {.05, .40, .44, .46}, {.20, .72, .80, .80}, {.38, .93, 1.00, .97}, {.56, 1.00, 1.10, 1.00}, {.72, .98, 1.09, .96}, {.86, .82, .88, .80}, {.95, .54, .56, .52}, {1.01, .24, .26, .24}};
    const double size = start_set(w, "head"), wings = start_set(w, "wings"); const bool whole = size >= .15;
    const BirdPlan p = plan_of(w, BIRDS[w->ask->form], start_set(w, "neck"), start_set(w, "legs"), whole ? most(size, .6) : 1., 1.); const BirdKind *k = &p.k; const double s = (double)p.size, deep = (double)k->deep * s, wd = (double)k->wide * s;
    #define P(v) dmul(wide(v), s)
    const D3 over = wide(p.over), axis = wide(p.axis);
    StartRow rows[16]; size_t n = 0;
    for (; n < 9; n++) row(&rows[n], dadd(P(bird_trunk(&p, (float)TRUNK[n][0], 0.f)), dmul(over, (TRUNK[n][1] - TRUNK[n][2]) * .5 * deep)), TRUNK[n][3] * wd, (TRUNK[n][1] + TRUNK[n][2]) * .5 * deep);
    start_tube(w, (const StartRow *)rows, 9, UP_, 0., true, 0., false);
    // The neck, out of the breast in one line and as far as into the skull.
    StartRow nk[16]; size_t m = 0; const double base = (double)k->neck.base * s, top = (double)k->neck.top * s;
    row(&nk[m++], P(bird_trunk(&p, .60f, 0.f)), .5 * (.80 * wd + base), .5 * (.84 * deep + base));
    for (int i = 1; i <= 10; i++) { const float t = (float)i / 10.f; const double r = top + (base - top) * pow(1. - (double)t, 1.35); row(&nk[m++], P(bird_neck(&p, t)), r, r); }
    const D3 end = P(p.neck[p.necks]), before = P(bird_neck(&p, .9f)), on = dmul(dsub(end, before), 1. / most(dlen(dsub(end, before)), 1e-9));
    if (whole) row(&nk[m++], between(end, P(p.skull), .7), top * .72, top * .72);
    start_tube(w, (const StartRow *)nk, m, d3(0., .2, 1.), 0., false, .20 * deep, false);
    leg(w, &p, NO_, .22 * deep, 1., true);
    // The tail: a wedge out of the rump, as its feathers lie together.
    const D3 root = P(p.tail), way = wide(p.tail_way), ts = dadd(root, dmul(way, (double)k->tail.long_ * s)); const double tl = (double)k->tail.long_ * s, tw = (double)k->tail.wide * s;
    if (whole) {
        const D3 side = dadd(root, dmul(way, tl * .55));
        start_flap(w, PTS(dadd(root, d3(-.30 * wd, -.04 * s, 0.)), dadd(side, d3(-tw * .95, 0., 0.)), dadd(ts, d3(-tw * 1.25, 0., 0.)), dadd(ts, dmul(way, tl * .07)), dadd(ts, d3(tw * 1.25, 0., 0.)), dadd(side, d3(tw * .95, 0., 0.)), dadd(root, d3(.30 * wd, -.04 * s, 0.))), PTS(dadd(side, dmul(over, .02 * s))), .055 * s, .10 * s, false);
        start_ball(w, dadd(root, dmul(way, tl * .10)), d3(.40 * wd, tl * .22 + .06 * s, .26 * deep), NO_, .10 * s, false);
        start_spot(w, "tail tip", dadd(ts, dmul(way, tl * .07)), way, DOWN_, .02 * s, false);
    }
    const D3 shoulder = P(p.shoulder);
    if (wings > .1 && k->wing.upper > 0.f) {
        // A wing shut: from the shoulder along the flank to over the tail's root, thin behind.
        const double l = (.62 + .45 * least((double)k->wing.prim, 1.3)) * s * lerpd(.72, 1., least(wings, 1.)) * most(wings, 1.); const D3 back = dmul(axis, -1.), start = dadd(P(bird_trunk(&p, .86f, .10f * k->deep)), d3(wd * .74, 0., 0.));
        #define W(t, x, z) dadd(dadd(start, dmul(back, l * (t))), dadd(d3(wd * (x), 0., 0.), dmul(over, deep * (z))))
        const D3 r[5] = {W(.03, -.12, .02), W(.18, .16, .02), W(.45, .14, .10), W(.75, -.18, .22), W(1., -.52, .30)};
        start_tube(w, ROWS({r[0].c[0], r[0].c[1], r[0].c[2], .10 * wd, .30 * deep}, {r[1].c[0], r[1].c[1], r[1].c[2], .15 * wd, .52 * deep}, {r[2].c[0], r[2].c[1], r[2].c[2], .13 * wd, .48 * deep}, {r[3].c[0], r[3].c[1], r[3].c[2], .09 * wd, .26 * deep}, {r[4].c[0], r[4].c[1], r[4].c[2], .05 * wd, .08 * deep}), over, 0., false, .035 * s, true);
        start_spot(w, "wing tip", r[4], back, FRONT_, .05 * wd, true);
        #undef W
    }
    if (whole) skull(w, &p, NO_, s, 1., 1.);
    else { start_spot(w, "neck", dadd(end, dmul(on, top * .6)), on, DOWN_, top, false); start_spot(w, "tail", root, way, DOWN_, .28 * sqrt(wd * deep), false); }
    start_spot(w, "wing", shoulder, d3(1., .1, .35), FRONT_, .16 * wd + .02 * s, true);
    start_spot(w, "back", dadd(P(bird_trunk(&p, .55f, 0.f)), dmul(over, deep)), over, axis, .4 * wd, false);
    start_spot(w, "breast", dadd(P(bird_trunk(&p, .80f, 0.f)), dadd(dmul(over, -.62 * deep), dmul(axis, .10 * s))), dadd(axis, dmul(over, -.9)), DOWN_, .4 * wd, false);
    start_spot(w, "belly", dadd(P(bird_trunk(&p, .50f, 0.f)), dmul(over, -1.09 * deep)), dmul(over, -1.), axis, .4 * wd, false);
    #undef P
    w->size = start_long(w->ask->kind, w->ask->form);
    if (whole) w->size = (double)(p.skull.c[2] + .5f * k->head.high) * s;
}
const StartKind start_BIRD = {.said = true, .name = "bird", .forms = {"crow|songbird|pigeon", "eagle|hawk|falcon", "duck|gull", "swan|goose", "heron|stork|crane", "owl", "chicken|hen|rooster", "ostrich", "parrot"},
    .size = {.38, .86, .38, 1.35, .95, .39, .46, 2.5, .42}, .make = bird, .sliders = {{"neck", .5, 1.6, {1.}}, {"legs", .5, 1.7, {1.}}, {"head", 0., 1.6, {1.}}, {"wings", 0., 1.5, {1.}}}};

// ---- a wing spread: it grows out z, its leading edge to -Y, thick along X, its underside to +X
static void wing(StartWork *w) {
    const double l = start_set(w, "long"), wd = start_set(w, "wide"), t = start_set(w, "thick"), droop = start_set(w, "bend");
    #define AT_(y, z) d3(droop * .34 * (z) * (z) * l, (y) * wd, (z) * l)
    #define BAR(y, z, r) AT_(y, z).c[0], AT_(y, z).c[1], AT_(y, z).c[2], (r) * t, (r) * t
    double root = .030, tall = 1.; D3 tip;
    if (start_is(w, "bird")) {
        // An arm along its front, the blade of the inner feathers, and the outer ones in broad fingers.
        start_limb(w, ROWS({BAR(0., 0., .034)}, {BAR(.030, .16, .030)}, {BAR(.050, .26, .026)}, {BAR(-.035, .44, .022)}, {BAR(-.060, .60, .019)}, {BAR(-.030, .74, .012)}), RIGHT_, 0., false);
        start_flap(w, PTS(AT_(.0, .0), AT_(.03, .16), AT_(.05, .26), AT_(-.035, .44), AT_(-.060, .60), AT_(-.035, .78), AT_(.03, .92), AT_(.115, 1.), AT_(.125, .92), AT_(.185, .93), AT_(.190, .84), AT_(.245, .82), AT_(.250, .72), AT_(.285, .62), AT_(.300, .45), AT_(.295, .28), AT_(.260, .12), AT_(.180, .02)),
            PTS(AT_(.12, .12), AT_(.14, .30), AT_(.12, .48), AT_(.09, .64), AT_(.08, .78)), .020 * t, .010 * t, false);
        tip = AT_(.115, 1.);
    } else if (start_is(w, "bat")) {
        // An arm, a hand of four long fingers, and the skin between them.
        start_limb(w, ROWS({BAR(0., 0., .030)}, {BAR(.060, .20, .022)}, {BAR(.075, .26, .021)}, {BAR(-.080, .50, .017)}), RIGHT_, 0., false);
        static const double ENDS[4][4] = {{-.070, .78, .080, 1.}, {.120, .78, .300, .92}, {.190, .62, .430, .66}, {.180, .42, .430, .38}};
        for (int i = 0; i < 4; i++) start_limb(w, ROWS({BAR(-.080, .50, .013)}, {BAR(ENDS[i][0], ENDS[i][1], .0095)}, {BAR(ENDS[i][2], ENDS[i][3], .0050)}), RIGHT_, .006, false);
        start_limb(w, ROWS({BAR(-.080, .50, .011)}, {BAR(-.135, .535, .008)}, {BAR(-.150, .52, .003)}), RIGHT_, .006, false);
        start_named(w, "claw", false);
        start_flap(w, PTS(AT_(.0, .0), AT_(.06, .20), AT_(.075, .26), AT_(-.080, .50), AT_(-.070, .78), AT_(.080, 1.), AT_(.180, .92), AT_(.300, .92), AT_(.330, .78), AT_(.430, .66), AT_(.385, .52), AT_(.430, .38), AT_(.360, .24), AT_(.350, .06), AT_(.200, .0)),
            PTS(AT_(.17, .15), AT_(.20, .36), AT_(.14, .56), AT_(.12, .72), AT_(.28, .62)), .012 * t, .006 * t, false);
        tip = AT_(.080, 1.); root = .032;
    } else if (start_is(w, "insect")) {
        start_limb(w, ROWS({BAR(0., 0., .013)}, {BAR(-.012, .30, .010)}, {BAR(-.016, .70, .008)}, {BAR(.030, .97, .005)}), RIGHT_, 0., false);
        start_flap(w, PTS(AT_(-.006, .0), AT_(-.012, .30), AT_(-.016, .70), AT_(.010, .92), AT_(.060, 1.), AT_(.120, .94), AT_(.160, .78), AT_(.165, .56), AT_(.120, .32), AT_(.050, .12), AT_(.010, .0)), PTS(AT_(.05, .30), AT_(.07, .55), AT_(.07, .80)), .010 * t, .004 * t, false);
        start_limb(w, ROWS({BAR(.004, .04, .008)}, {BAR(.060, .42, .006)}, {BAR(.110, .86, .004)}), RIGHT_, .004, false);
        tip = AT_(.060, 1.); root = .014;
    } else {
        // A butterfly's two: the fore one over the hind one.
        start_limb(w, ROWS({BAR(0., 0., .016)}, {BAR(-.110, .50, .012)}, {BAR(-.150, .92, .007)}), RIGHT_, 0., false);
        start_flap(w, PTS(AT_(-.010, .0), AT_(-.110, .50), AT_(-.160, .92), AT_(-.110, 1.), AT_(.010, .92), AT_(.110, .70), AT_(.120, .36), AT_(.020, .02)), PTS(AT_(-.01, .35), AT_(-.03, .68)), .014 * t, .006 * t, false);
        start_flap(w, PTS(AT_(.0, .0), AT_(.080, .36), AT_(.160, .62), AT_(.290, .66), AT_(.420, .52), AT_(.470, .32), AT_(.350, .12), AT_(.120, .0)), PTS(AT_(.17, .28), AT_(.30, .36)), .014 * t, .006 * t, false);
        tip = AT_(-.130, .98); root = .018; tall = 1.;
    }
    start_spot(w, "root", NO_, DOWN_, FRONT_, root * t, false);
    start_spot(w, "tip", tip, UP_, FRONT_, .008 * t, false);
    start_spot(w, "wrist", start_is(w, "bat") ? AT_(-.090, .50) : AT_(-.045, .50), d3(0., -1., .1), UP_, .015 * t, false);
    #undef BAR
    #undef AT_
    w->size = tall * l;
}
const StartKind start_WING = {.name = "wing", .forms = {"bird|angel", "bat|dragon", "insect|fly|dragonfly", "butterfly"}, .root = "root", .size = {1.}, .make = wing, .sliders = {{"long", .4, 2.5, {1.}}, {"wide", .4, 2.5, {1.}}, {"thick", .5, 2.5, {1.}}, {"bend", -1., 1., {START_NONE}}}};

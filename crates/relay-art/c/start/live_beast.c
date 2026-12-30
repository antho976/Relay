// Four-legged bodies and their heads, by the measures c/beast has of its kinds, laid down in as few forms as will do: no hair, no folds, no teeth.
#include "start/live.h"
#include "beast/work.h"

/// By form, in the order of start_BEAST's: whose measures, how high at its withers; how much longer than theirs its trunk, legs and neck are; its ears, and how large.
typedef struct { const char *kind; double height, long_, legs, neck; const char *ear; double ears; } Built;
static const Built BEASTS[] = {
    {"dog", .62, 1., 1., 1., "pointed", 1.}, {"cat", .30, 1., 1., 1., "pointed", 1.}, {"bear", 1.10, 1., 1., 1., "round", 1.}, {"horse", 1.60, 1., 1., 1., "long", 1.}, {"cow", 1.40, 1., 1., 1., "leaf", 1.},
    {"deer", 1.25, 1., 1., 1., "leaf", 1.}, {"pig", .75, 1., 1., 1., "hanging", 1.}, {"fox", .16, 1.75, .62, 1.25, "round", .48}, {"crocodile", .40, 1., 1., 1., NULL, 0.}, {"elephant", 3.1, 1., 1., 1., "round", 1.}};
/// The forms of "head" that are a beast's, and which of those above it is.
static const struct { const char *form; size_t of; } HEADS[] = {{"dog", 0}, {"cat", 1}, {"bear", 2}, {"horse", 3}, {"cow", 4}, {"deer", 5}, {"pig", 6}, {"lizard", 8}};

/// One being laid down: metres to a height at the withers, and what is added to a place.
typedef struct { StartWork *w; const Built *of; BeastPlan p; BeastHead h; double s; D3 by; } Beast;
static D3 there(const Beast *b, V3 v) { return dadd(b->by, dmul(wide(v), b->s)); }
static Beast beast_as(StartWork *w, const Built *of, double legs, double neck, double head, double muzzle) {
    RBeastRecipe r; Beast b = {.w = w, .of = of, .s = of->height}; const char *why = "";
    if (!beast_of(of->kind, &r)) give_up("a start is made by a beast there is not");
    r.legs = within(legs * of->legs, .6, 1.5); r.neck = within(neck * of->neck, .6, 1.6); r.head = within(head, .6, 1.6); r.muzzle = within(muzzle, .6, 1.5);
    if (!beast_plan(w->m, &r, &b.p, &why)) give_up(why);
    // Longer: what lies behind its middle goes back, what lies before it ahead.
    if (of->long_ != 1.) {
        const float k = (float)of->long_ - 1.f, fore = b.p.fore[1].c[0] * k, hind = b.p.hind[0].c[0] * k;
        for (size_t i = 0; i < b.p.trunk.n; i++) { float *c = AT(b.p.trunk, i).c; c[0] += c[0] > b.p.fore[1].c[0] ? fore : c[0] < b.p.hind[0].c[0] ? hind : c[0] * k; }
        for (size_t i = 0; i < b.p.back.n; i++) { float *c = AT(b.p.back, i).at.c; c[0] += c[0] > b.p.fore[1].c[0] ? fore : c[0] < b.p.hind[0].c[0] ? hind : c[0] * k; }
        for (int i = 0; i < 6; i++) b.p.fore[i].c[0] += fore;
        for (int i = 0; i < 5; i++) b.p.hind[i].c[0] += hind;
        for (size_t i = 0; i < b.p.tail.n; i++) AT(b.p.tail, i).c[0] += hind;
    }
    b.h = beast_head(&b.p);
    return b;
}
static void row(StartRow *o, D3 at, double r, double r2) { (*o)[0] = at.c[0]; (*o)[1] = at.c[1]; (*o)[2] = at.c[2]; (*o)[3] = r; (*o)[4] = r2; }

// ---- its head
static void skull(const Beast *b, double jaw, double nose, double thick, const char *ears) {
    StartWork *w = b->w; const BeastHead *h = &b->h; const double l = (double)h->long_ * b->s; const D3 up = wide(h->up), ahead = wide(h->ahead);
    StartRow rows[16]; size_t n = 0;
    for (size_t i = 0; i < h->of.rings.n && n < 16; i++, n++) {
        const float *q = h->of.rings.p[i].c; const float low = q[2] * (float)share_of(jaw, eased(((double)q[0] - .1) / .4));
        row(&rows[n], there(b, beast_head_p(h, 0.f, q[0], (q[1] + low) / 2.f)), (double)q[3] * l * thick, (double)(q[1] - low) / 2. * l);
    }
    start_tube(w, (const StartRow *)rows, n, up, .22, true, .05 * l, false);
    #define P(x, t, u) there(b, beast_head_p(h, (float)(x), (float)(t), (float)(u)))
    for (size_t i = 0; i < h->of.lumps.n; i++) {
        const float *q = h->of.lumps.p[i].c; const D3 at = P(q[2], q[0], q[1]);
        if (q[6] > .014f) start_swell(w, (double)(q[3] + q[4] + q[5]) * .85 * l, (double)q[6] * .65 * l, &at, 1, q[2] > .02f);
    }
    // Eyes under their lids, the nose, the line between its lips.
    const Axes3 look = beast_eye_axes(h); const double ball = (double)beast_ball(h) * b->s; const D3 eye = there(b, beast_eye(h)), out = wide(look.c[2]);
    D3 e = eye; e.c[0] += (thick - 1.) * (double)h->of.rings.p[4].c[3] * l;
    start_ball(w, dadd(e, dmul(out, ball * -.42)), d3(ball * 1.16, ball * 1.16, ball * 1.10), NO_, ball * .28, true);
    start_named(w, "eye", true);
    const D3 brow[3] = {dadd(e, dadd(dmul(wide(look.c[0]), -ball * 1.1), dadd(dmul(out, ball * -.35), dmul(wide(look.c[1]), ball * .60)))), dadd(e, dadd(dmul(out, ball * .12), dmul(wide(look.c[1]), ball * .92))), dadd(e, dadd(dmul(wide(look.c[0]), ball * 1.2), dadd(dmul(out, ball * -.45), dmul(wide(look.c[1]), ball * .42))))};
    start_limb(w, ROWS({brow[0].c[0], brow[0].c[1], brow[0].c[2], ball * .34, ball * .34}, {brow[1].c[0], brow[1].c[1], brow[1].c[2], ball * .40, ball * .40}, {brow[2].c[0], brow[2].c[1], brow[2].c[2], ball * .30, ball * .30}), FRONT_, ball * .7, true);
    const HeadLine front = beast_outline(h, .97f);
    const float *q = h->of.nose, *hole = h->of.nostril;
    const bool disc = !strcmp(b->of->kind, "pig");
    if (disc) {
        // A pig's ends in a flat round disc, wider than the snout behind it, its holes to the front.
        const D3 face = P(0., .985, front.bottom * .5f + front.top * .5f); const double r = most((double)front.half * l * thick * 1.45, .085 * l) * share_of(nose, .6);
        start_ball(w, face, d3(r, .30 * r + .006 * l, r * .92), d3(12., 0., 0.), .012 * l, false);
        start_ball(w, dadd(face, d3(.42 * r, -.36 * r, -.02 * r)), d3(.17 * r, .30 * r, .27 * r), NO_, .008 * l, true);
        start_cuts(w, true);
    } else if (q[2] > .01f) start_ball(w, P(0., q[0], q[1]), d3((double)q[2] * l * nose, (double)q[3] * .95 * l * nose, (double)q[3] * l * nose), NO_, .020 * l, false);
    if (hole[3] > .004f && !disc) { start_ball(w, P(hole[2] * (float)nose, q[2] > .01f ? q[0] + (hole[0] + .045f - q[0]) * (float)nose : hole[0] + .045f * (float)share_of(nose, .7), q[2] > .01f ? q[1] + (hole[1] - q[1]) * (float)nose : hole[1]), d3((double)hole[3] * l * share_of(nose, .4), (double)hole[3] * 2.4 * l * share_of(nose, .7), (double)hole[3] * l * share_of(nose, .4)), NO_, .008 * l, true); start_cuts(w, true); }
    D3 lips[8]; size_t many = 0;
    for (size_t i = 0; i < h->of.lips.n && many < 8; i++) { const float t = h->of.lips.p[i].c[0], u = h->of.lips.p[i].c[1]; const D3 at = P(0.f, t, u); lips[many] = at; lips[many++].c[0] = (double)beast_side(h, t, u) * l * thick; }
    if (many > 2) start_line(w, .020 * l, -.012 * l, lips, many, true);
    const double e_long = (double)beast_ear_long(h) * b->s; const Axes3 ear = beast_ear_axes(h); D3 root = there(b, beast_ear_root(h)); root.c[0] *= share_of(thick, .8);
    if (e_long > 0. && ears) {
        StartAsk a = usual_of(&start_EAR, ears);
        start_other(w, &a, root, wide(ear.c[0]), wide(ear.c[2]), b->of->ears * e_long / start_long(&start_EAR, a.form), .030 * l, "", true);
    }
    const HeadLine o = beast_outline(h, h->of.eye.c[0] - .02f), back = beast_outline(h, .16f), low = beast_outline(h, .80f);
    start_spot(w, "nose", dadd(P(0., q[0], q[1]), dmul(ahead, (double)q[3] * l * nose)), ahead, DOWN_, .06 * l, false);
    if (disc) start_spot(w, "mouth", P(0., .86, beast_outline(h, .86f).bottom * (float)jaw), dadd(ahead, dmul(up, -1.)), ahead, .07 * l, false);
    else start_spot(w, "mouth", dadd(P(0., .975, front.bottom * .5f), dmul(ahead, .03 * l)), ahead, DOWN_, .07 * l, false);
    start_spot(w, "chin", P(0., .82, low.bottom * (float)jaw), dmul(up, -1.), ahead, .06 * l, false);
    start_spot(w, "brow", P(0., h->of.eye.c[0], o.top), dadd(up, dmul(ahead, .35)), ahead, .08 * l, false);
    start_spot(w, "crown", P(0., .16, back.top), up, ahead, .12 * l, false);
    start_spot(w, "eye", dadd(e, dmul(out, ball * .68)), out, DOWN_, ball, true);
    start_spot(w, "horn", dadd(P(.42f * back.half * (float)thick, .20f, beast_outline(h, .20f).top * .90f), NO_), dadd(dmul(up, 1.), d3(.45, 0., 0.)), ahead, .070 * l, true);
    if (!ears || !(e_long > 0.)) start_spot(w, "ear", P(back.half * .8f * (float)thick, .13f, back.top * .55f), d3(1., .3, .6), ahead, .06 * l, true);
    // One whose nose goes on as a trunk.
    if (h->of.snout.n > 2) {
        StartRow s[16]; n = 0;
        for (size_t i = 0; i < h->of.snout.n && n < 16; i++, n++) { const float *c = h->of.snout.p[i].c; row(&s[n], P(0., c[0], c[1]), (double)c[2] * l, (double)c[2] * l); }
        start_tube(w, (const StartRow *)s, n, up, 0., false, .06 * l, false);
    }
    #undef P
}
void start_beast_head(StartWork *w) {
    size_t i = 0;
    while (strcmp(HEADS[i].form, w->form) != 0) i++;
    const Built *of = &BEASTS[HEADS[i].of]; Beast b = beast_as(w, of, 1., 1., 1., start_set(w, "long"));
    // A piece of neck to stand on: the skull's back lies over it.
    const double l = (double)b.h.long_ * b.s, thick = start_set(w, "thick"); const HeadLine o = beast_outline(&b.h, .10f);
    const double r = (double)o.half * l * thick * .84, r2 = (double)(o.top - o.bottom) * .5 * l * .84, high = .42 * l;
    b.by = dsub(d3(0., -.34 * l, high), dmul(wide(b.h.at), b.s));
    const D3 in = there(&b, beast_head_p(&b.h, 0.f, .10f, (o.top + o.bottom) * .4f));
    start_tube(w, ROWS({0., .10 * l, 0., r * 1.12, r2 * 1.20}, {0., lerpd(.10 * l, in.c[1], .42), in.c[2] * .50, r * 1.02, r2 * 1.06}, {0., in.c[1], in.c[2], r * .92, r2 * .84}), d3(0., .6, 1.), 0., false, 0., false);
    skull(&b, start_set(w, "jaw"), start_set(w, "nose"), thick, of->ear);
    start_spot(w, "neck", d3(0., .10 * l, 0.), d3(0., .62, -.78), FRONT_, sqrt(r * r2) * 1.1, false);
    w->size = l;
}

// ---- what it stands on: the toes before a knuckle, or a hoof
void start_paw_at(StartWork *w, D3 knuckle, D3 tip, double wide_, double toe, double spread, double claw, const char *spot, bool both) {
    static const double TOES[4][2] = {{-1.5, .77}, {-.5, 1.}, {.5, 1.}, {1.5, .77}};
    const double far = most(knuckle.c[1] - tip.c[1], toe), kz = knuckle.c[2], apart = lerpd(.42, .72, spread);
    start_ball(w, dadd(knuckle, d3(0., -.24 * far, -kz * .30)), d3(wide_ * .80, far * .48, kz * .72), NO_, toe * .8, both);
    for (int k = 0; k < 4; k++) {
        const double x = TOES[k][0], r = toe * (fabs(x) < 1. ? 1. : .94), go = knuckle.c[0] + (tip.c[0] - knuckle.c[0]) + x * wide_ * lerpd(apart, apart * 1.25, spread);
        const D3 from = dadd(knuckle, d3(x * wide_ * .42, -.05 * far, -.12 * kz)), to = d3(go, knuckle.c[1] - far * TOES[k][1], r * .96), bend = d3((from.c[0] + to.c[0]) / 2., lerpd(from.c[1], to.c[1], .56), r + most(kz - r, 0.) * .70);
        start_limb(w, ROWS({from.c[0], from.c[1], from.c[2], r * .92, r * .92}, {bend.c[0], bend.c[1], bend.c[2], r * .99, r * .99}, {to.c[0], to.c[1], to.c[2], r * 1.02, r * .96}), UP_, toe * .16, both);
        if (claw > 0.) {
            const D3 way = d3(dsub(to, bend).c[0] / most(dlen(dsub(to, bend)), 1e-9), -1., 0.); const double c = claw * toe;
            #define ON(s, z) to.c[0] + way.c[0] * (r * .8 + c * (s)), to.c[1] - r * .8 - c * (s), (z)
            start_limb(w, ROWS({ON(-.15, r * 1.10), r * .42, r * .46}, {ON(.5, r * 1.05), r * .32, r * .38}, {ON(1., r * .45), r * .12, r * .14}), UP_, r * .08, both);
            start_named(w, "claw", both);
            #undef ON
        }
    }
    start_spot(w, spot, d3(tip.c[0], tip.c[1] - toe * .8, toe), FRONT_, DOWN_, toe * .8, both);
}
void start_hoof_at(StartWork *w, D3 top, D3 tip, double wide_, bool cloven, const char *spot, bool both) {
    for (int i = cloven ? -1 : 0; i < (cloven ? 2 : 1); i += 2) {
        const double x = cloven ? wide_ * .52 * i : 0., r = cloven ? wide_ * .58 : wide_, y0 = top.c[1], y1 = lerpd(top.c[1], tip.c[1], .62);
        start_tube(w, ROWS({top.c[0] + x * .8, y0, top.c[2] * 1.04, r * .70, r * .82}, {top.c[0] + x * .9, lerpd(y0, y1, .5), top.c[2] * .62, r * .86, r * 1.04}, {top.c[0] + x, y1, top.c[2] * .26, r * .98, r * 1.24}, {top.c[0] + x * 1.04, y1 - r * .03, r * .16, r * 1.02, r * 1.28}), FRONT_, .10, true, r * .30, both);
        start_named(w, "hoof", both);
    }
    start_spot(w, spot, d3(tip.c[0], tip.c[1] - wide_ * .3, wide_ * .4), FRONT_, DOWN_, wide_ * .6, both);
}

// ---- all of it
static void leg(const Beast *b, const V3 *joints, Row5s rings, double thick, double join, bool both) {
    StartRow rows[16]; size_t n = 0; StartWork *w = b->w;
    for (size_t i = 0; i < rings.n && n < 16; i++, n++) {
        const float *q = AT(rings, i).c; const V3 at = plan_along(joints, 5, q[0]); const double t = share_of(thick, q[0] < 1.f ? .8 : .6) * (i ? 1. : .72);
        row(&rows[n], dadd(there(b, at), d3((double)(q[1] - q[2]) / 2. * b->s, (double)(q[4] - q[3]) / 2. * b->s, 0.)), (double)(q[1] + q[2]) / 2. * b->s * t, (double)(q[3] + q[4]) / 2. * b->s * t);
    }
    start_tube(w, (const StartRow *)rows, n, FRONT_, 0., false, join * b->s, both);
}
/// `one`: the hind leg's alone.
static void feet(const Beast *b, double thick, bool one) {
    const BeastPlan *p = &b->p; StartWork *w = b->w; const double wide_ = (double)p->foot.wide * b->s * share_of(thick, .5), toe = (double)p->foot.toe * b->s * share_of(thick, .5);
    for (int k = one ? 1 : 0; k < 2; k++) {
        const V3 *joints = k ? p->hind : p->fore + 1; const char *spot = one ? "toe" : k ? "hind foot" : "front foot"; const D3 knuckle = there(b, joint(joints[3])), tip = there(b, joint(joints[4]));
        if (p->foot.is == FOOT_PAW) start_paw_at(w, knuckle, tip, wide_ * (k ? .94 : 1.), toe, .25, p->foot.claw > .02f ? .8 + 12. * (double)p->foot.claw : 0., spot, !one);
        else if (p->foot.is == FOOT_PAD) {
            const D3 a = there(b, plan_along(joints, 5, 2.9f)); const double r = (double)p->foot.wide * b->s * 1.05 * share_of(thick, .5);
            start_tube(w, ROWS({a.c[0], a.c[1], a.c[2] + r * .3, r * .90, r * .90}, {a.c[0], lerpd(a.c[1], tip.c[1], .2), r * .62, r * 1.02, r * 1.06}, {a.c[0], lerpd(a.c[1], tip.c[1], .25), r * .30, r * 1.12, r * 1.18}), FRONT_, 0., true, r * .3, !one);
            start_spot(w, spot, d3(a.c[0], lerpd(a.c[1], tip.c[1], .25) - r * 1.1, r * .4), FRONT_, DOWN_, r * .5, !one);
        } else start_hoof_at(w, there(b, plan_along(joints, 5, 3.40f)), tip, wide_ * (p->foot.is == FOOT_CLOVEN ? 1. : .86), p->foot.is == FOOT_CLOVEN, spot, !one);
    }
    if (plan_flat(p) && p->foot.is == FOOT_PAW) {
        // It stands on its heels.
        const D3 h = there(b, joint(p->hind[2])), a = there(b, joint(p->hind[3])); const double s = b->s;
        start_limb(w, ROWS({h.c[0], h.c[1] + .030 * s, .044 * s, wide_ * .46, .042 * s}, {h.c[0], h.c[1] - .02 * s, .042 * s, wide_ * .56, .042 * s}, {h.c[0], (h.c[1] + a.c[1]) / 2., .036 * s, wide_ * .66, .036 * s}, {a.c[0], a.c[1], .030 * s, wide_ * .80, .030 * s}), UP_, .055 * s, !one);
        start_limb(w, ROWS({h.c[0], h.c[1] - .010 * s, h.c[2] + .06 * s, wide_ * .56, wide_ * .62}, {h.c[0], h.c[1] + .004 * s, .05 * s, wide_ * .52, wide_ * .60}), FRONT_, .05 * s, !one);
    }
}
/// The point of the hock and the sinew over it.
static void hock_of(const Beast *b, double thick, bool both) {
    const BeastPlan *p = &b->p; const D3 stifle = there(b, joint(p->hind[1])), hock = there(b, joint(p->hind[2])); const double shin = dlen(dsub(stifle, hock)), hr = (double)AT(p->hind_r, 5).c[1] * b->s * share_of(thick, .6);
    if (!plan_flat(p)) start_limb(b->w, ROWS({hock.c[0], hock.c[1] + .115 * shin, hock.c[2] + .055 * shin, hr * .62, hr * .70}, {lerpd(stifle.c[0], hock.c[0], .5), lerpd(stifle.c[1], hock.c[1], .5) + .080 * shin, lerpd(stifle.c[2], hock.c[2], .5), hr * .60, hr * .72}), FRONT_, hr * 1.2, both);
}
void start_beast_leg(StartWork *w) {
    const double thick = start_set(w, "thick"); Beast b = beast_as(w, &BEASTS[start_is(w, "hoofed") ? 3 : 0], start_set(w, "long"), 1., 1., 1.); const BeastPlan *p = &b.p;
    // Its foot under its hip.
    b.by = d3(-(double)p->hind[0].c[2] * b.s, (double)p->hind[0].c[0] * b.s, 0.);
    for (int i = 1; i < 5; i++) b.p.hind[i].c[2] = p->hind[0].c[2] + (p->hind[i].c[2] - p->hind[0].c[2]) * .4f;
    leg(&b, p->hind, p->hind_r, thick, 0., false);
    hock_of(&b, thick, false);
    feet(&b, thick, true);
    const D3 hip = there(&b, joint(p->hind[0])), knee = there(&b, joint(p->hind[1])), hock = there(&b, joint(p->hind[2])); const double r = (double)AT(p->hind_r, 0).c[1] * b.s * share_of(thick, .8);
    start_spot(w, "hip", hip, UP_, FRONT_, r * 1.3, false);
    start_spot(w, "knee", dadd(knee, d3(0., -.07 * b.s, 0.)), FRONT_, DOWN_, r * .5, false);
    start_spot(w, "ankle", dadd(hock, d3(0., .04 * b.s, 0.)), BACK_, DOWN_, r * .3, false);
    w->size = hip.c[2];
}
static void beast(StartWork *w) {
    const double thick = start_set(w, "thick"), legs = start_set(w, "legs"), size = start_set(w, "head"), neck = start_set(w, "neck");
    const bool whole = size >= .15; Beast b = beast_as(w, &BEASTS[w->ask->form], legs, neck, whole ? size : 1., 1.); const BeastPlan *p = &b.p; const double s = b.s;
    StartRow rows[16]; size_t n = 0; const double deep = share_of(thick, .8);
    for (size_t i = 0; i < p->trunk.n && n < 16; i++, n++) {
        const float *q = AT(p->trunk, i).c; const double over = (double)q[2] * share_of(thick, .25), under = (double)q[3] * deep;
        row(&rows[n], there(&b, aside(q[0], q[1] + (float)(over - under) / 2.f, 0.f)), (double)q[4] * s * thick, (over + under) / 2. * s);
    }
    start_tube(w, (const StartRow *)rows, n, UP_, .04, true, 0., false);
    #define TRUNK(k, z) d3(0., rows[k][1], rows[k][2] + (z) * rows[k][4])
    // The neck, as far as into the skull.
    const HeadLine nod = beast_outline(&b.h, .20f); const double wide_most = (double)nod.half * (double)b.h.long_ * s * 1.02, high_most = (double)(nod.top - nod.bottom) * .5 * (double)b.h.long_ * s * 1.05;
    const V3s line = trunk_neck(w->m, p); StartRow nape[16]; size_t m = 0; const double nt = share_of(thick, .7); D3 last = {0}, was = {0};
    for (size_t i = 0; i < p->neck.n && m < 14; i++, m++) {
        const float *q = AT(p->neck, i).c; const float x = q[0] * (float)(line.n - 1); size_t k = (size_t)x;
        if (k > line.n - 2) k = line.n - 2;
        const V3 way = unit(sub(AT(line, k + 1), AT(line, k))), over = unit(v3(0.f, -way.c[2], way.c[1])); const float side = over.c[2] < 0.f ? -1.f : 1.f;
        const D3 at = there(&b, add(lerp(AT(line, k), AT(line, k + 1), x - (float)k), mul(over, side * (q[1] - q[2]) / 2.f)));
        was = last; last = at;
        // Towards the head no thicker than the back of the skull.
        const double up = whole ? eased(((double)q[0] - .25) / .6) : 0.;
        row(&nape[m], at, lerpd((double)q[3] * s * nt, least((double)q[3] * s * nt, wide_most), up), lerpd((double)(q[1] + q[2]) / 2. * s * nt, least((double)(q[1] + q[2]) / 2. * s * nt, high_most), up));
    }
    const D3 on_ = dmul(dsub(last, was), 1. / most(dlen(dsub(last, was)), 1e-9));
    if (whole) { row(&nape[m], there(&b, beast_head_p(&b.h, 0.f, .16f, -.02f)), nape[m - 1][3] * .80, nape[m - 1][4] * .80); m++; }
    start_tube(w, (const StartRow *)nape, m, d3(0., .6, 1.), 0., false, .11 * s, false);
    // Shoulders and haunches, then its legs with the points of the elbow and the hock.
    const D3 blade = there(&b, joint(p->fore[0])), shoulder = there(&b, joint(p->fore[1])); const double r = (double)AT(p->fore_r, 0).c[3] * s * share_of(thick, .7);
    start_limb(w, ROWS({blade.c[0] * thick * .8, blade.c[1], blade.c[2] - .10 * s, r * .55, r * .9}, {shoulder.c[0] * share_of(thick, .8) * .84, shoulder.c[1] + .03 * s, shoulder.c[2], r * .66, r * 1.0}), FRONT_, .110 * s, true);
    leg(&b, p->fore + 1, p->fore_r, thick, .085, true);
    leg(&b, p->hind, p->hind_r, thick, .075, true);
    hock_of(&b, thick, true);
    const D3 elbow = there(&b, joint(p->fore[2]));
    start_ball(w, dadd(elbow, d3(0., .040 * s, .018 * s)), d3(.024 * s, .024 * s, .030 * s), NO_, .035 * s, true);
    feet(&b, thick, false);
    if (whole) skull(&b, 1., 1., 1., b.of->ear);
    // A head on it looks ahead, not along the neck to the ground.
    else start_spot(w, "neck", dadd(last, dmul(on_, nape[m - 1][4] * .6)), dadd(on_, d3(0., 0., .9)), DOWN_, sqrt(nape[m - 1][3] * nape[m - 1][4]), false);
    const D3 end = there(&b, aside(AT(p->tail, 0).c[0], AT(p->tail, 0).c[1], 0.f)), next = there(&b, aside(AT(p->tail, 1).c[0], AT(p->tail, 1).c[1], 0.f)); const double tr = (double)AT(p->tail, 0).c[2] * s;
    if (whole) {
        StartRow t[16]; size_t k = 0;
        for (size_t i = 0; i < p->tail.n && k < 16; i++, k++) { const float *q = AT(p->tail, i).c; row(&t[k], there(&b, aside(q[0], q[1], 0.f)), (double)q[2] * s, (double)q[2] * s); }
        start_tube(w, (const StartRow *)t, k, d3(0., .3, 1.), 0., false, .05 * s, false);
        start_spot(w, "tail tip", dadd(there(&b, aside(AT(p->tail, p->tail.n - 1).c[0], AT(p->tail, p->tail.n - 1).c[1], 0.f)), NO_), dsub(d3(t[k - 1][0], t[k - 1][1], t[k - 1][2]), d3(t[k - 2][0], t[k - 2][1], t[k - 2][2])), DOWN_, t[k - 1][3], false);
    } else start_spot(w, "tail", end, dsub(next, end), DOWN_, tr, false);
    const size_t mid = n / 2, rump = n > 8 ? 2 : 1, chest = n - 3;
    start_spot(w, "withers", TRUNK(chest, 1.), UP_, FRONT_, .09 * s, false);
    start_spot(w, "back", TRUNK(mid, 1.), UP_, FRONT_, .10 * s, false);
    start_spot(w, "rump", TRUNK(rump, 1.), d3(0., .2, 1.), FRONT_, .09 * s, false);
    start_spot(w, "belly", TRUNK(mid, -1.), DOWN_, FRONT_, .08 * s, false);
    start_spot(w, "chest", d3(0., rows[n - 1][1] - rows[n - 1][4] * .4, rows[n - 1][2]), FRONT_, DOWN_, .09 * s, false);
    start_spot(w, "side", d3(rows[mid][3], rows[mid][1], rows[mid][2]), LEFT_, FRONT_, .08 * s, true);
    start_spot(w, "wing", d3(rows[chest][3] * .72, rows[chest][1] + .06 * s, rows[chest][2] + rows[chest][4] * .72), d3(1., .1, .9), FRONT_, .06 * s, true);
    #undef TRUNK
}
const StartKind start_BEAST = {.said = true, .name = "beast", .also = {"animal", "four-legged body", "quadruped"},
    .forms = {"light|dog|wolf", "cat|lion", "heavy|bear", "hoofed|horse", "cow|ox", "deer|antelope", "pig|boar", "long|weasel|otter", "lizard|crocodile", "giant|elephant"},
    .size = {.62, .30, 1.10, 1.60, 1.40, 1.25, .75, .16, .40, 3.1}, .make = beast, .sliders = {{"thick", .6, 1.8, {1.}}, {"legs", .6, 1.5, {1.}}, {"neck", .6, 1.6, {1.}}, {"head", 0., 1.6, {1.}}}};

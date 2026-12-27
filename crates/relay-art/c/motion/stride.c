#include "motion/move.h"

double stride_pace(double speed, double long_) { return speed / sqrt(9.81 * long_); }
/// People take longer steps the faster they walk, and in a run keep nearly the same beat.
double stride_far(double p, bool run) { return run ? p * most(2.6 - 0.17 * p - 0.25 * pow(most(p - 2., 0.), 1.2), 1.2) : 2.5 * pow(p * p, 0.258); }
/// The share of a running cycle a foot stands: a jog hardly leaves the ground, a sprint hardly touches it.
static double stands(double p) { return within(0.545 - 0.163 * p, 0.20, 0.44); }
static double mix(double a, double b, double x) { return a + (b - a) * x; }
double stride_fast(double p) { return clamp01((p - 0.75) / 1.9); }                     // from a jog to a sprint
StridePlain stride_plain(double p, bool run) {
    if (run) return (StridePlain){stands(p), 0.2, mix(0.045, 0.032, stride_fast(p)), 0.012};
    double u = p / 0.48;
    return (StridePlain){within(0.70 - 0.08 * u, 0.58, 0.68), 0.05, 0.0236 * least(pow(u, 0.9), 1.35), 0.029};
}
/// How a foot lands and leaves: heel first in a walk, flat in a run, on its ball in a sprint.
void stride_tips(double p, bool run, double out[2]) {
    out[0] = run ? mix(-8.2, 10., clamp01((stride_fast(p) - 0.1) * 1.8)) : -least(9. + 24. * p, 22.);
    out[1] = run ? mix(57., 65., least(stride_fast(p) * 1.6, 1.)) : least(45. + 44. * p, 68.);
}
/// How far shut its hands are, from hanging to a fist: loosely in a run, and tighter the faster.
float stride_fist(const RWalk *w, bool run, double long_) {
    double own = manner_by(w, long_).fist;
    return own < 0. ? (float)own : (float)most(run ? mix(0.5, 0.62, stride_fast(stride_pace(w->speed, long_))) : 0., own * 0.95);
}
/// How far behind its hips the middle of a stand is, as a share of how far that goes: it lands near under them and is left far behind. More at a
/// jog, which is off the ground so little that it would leave on a bent leg. The most at a run between a jog and a sprint: its body comes down the
/// fastest, and a leg all but straight would give all at once. A sprint lands a little further ahead again, or on a knee bent too far to give.
double stride_behind(double p, bool run) {
    if (!run) return 0.065;
    double f = stride_fast(p), x = (f - 0.62) / 0.12;
    return mix(0.135, 0.158, least(f * 1.5, 1.)) + 0.02 * most(1. - 4. * f, 0.) + 0.010 * exp(-(x * x)) - 0.005 * clamp01((f - 0.66) / 0.16);
}

// ---- a foot in the air
typedef struct { Key keys[9]; size_t n; } Curve;
static void key(Curve *c, double t, double v) { SPOT(c->keys, c->n) = (Key){.t = t, .c = {(float)v}}; c->n++; }
static double on_curve(const Curve *c, double x) { return (double)limb_along1((Keys){(Key *)(uintptr_t)c->keys, c->n, c->n}, x, -1.); }
/// How a thigh goes ahead of hanging and its knee folds over a swing, in degrees.
static void open_and_fold(double p, bool run, Curve *thigh, Curve *knee) {
    thigh->n = knee->n = 0;
    if (run) {
        double f = stride_fast(p), up = mix(27., 69., pow(f, 0.8)), fold = mix(72., 128., pow(f, 0.62));
        key(thigh, 0., -22. - 4. * f); key(thigh, 0.12, -21. - 5. * f); key(thigh, 0.27, -10.); key(thigh, 0.42, up * 0.30); key(thigh, 0.57, up * 0.78);
        key(thigh, 0.72, up); key(thigh, 0.86, up * 0.80); key(thigh, 1., mix(22., 27., f));
        key(knee, 0., 18.); key(knee, 0.12, fold * 0.42); key(knee, 0.27, fold * 0.82); key(knee, 0.42, fold); key(knee, 0.57, fold * 0.90);
        key(knee, 0.72, fold * 0.60); key(knee, 0.86, fold * 0.36); key(knee, 0.95, 17.); key(knee, 1., 14.);
    } else {
        double u = least(p / 0.48, 1.25), up = mix(13., 26., least(u, 1.1)), fold = mix(42., 62., least(u, 1.1));
        key(thigh, 0., -8.); key(thigh, 0.26, up * 0.30); key(thigh, 0.5, up * 0.80); key(thigh, 0.75, up); key(thigh, 1., up * 0.86);
        key(knee, 0., fold * 0.62); key(knee, 0.24, fold); key(knee, 0.40, fold * 0.88); key(knee, 0.56, fold * 0.62); key(knee, 0.72, fold * 0.33);
        key(knee, 0.88, fold * 0.10); key(knee, 1., 4.);
    }
}
typedef struct {
    const WalkSteps *s; const Leg *l; double p, thigh, shin, lands;
    Curve open, fold;
    bool has_seen; double seen[AIR_N + 1][2];
} Flight;
/// The ankle and the shin's own tip by those alone.
static D3 on_ground(const Flight *a, double p) {
    const Leg *l = a->l;
    double tip = tread_tip(a->s, p, a->s->strike, a->s->push);
    V2 r = sole_roll(&l->sole, tip);
    return d3((double)l->home.c[1] + (double)(r.c[0] * cosf(l->toes)) + a->s->step * (p - 0.5 + a->s->behind), (double)r.c[1], tip);
}
/// Where its hip is meanwhile: walking, as low as a straight leg has it where the foot lands, and up over the other in between.
static double hip_high(const Flight *a, double x) {
    double hip = (double)a->l->hip.c[2];
    return a->s->run ? hip - 0.065 * a->s->long_ : least(a->lands, hip - 0.004 * a->s->long_) + 1.5 * a->s->bob * pow(most(sin(PId * x), 0.), 1.6);
}
static D3 raw(const Flight *a, double x) {
    double t = on_curve(&a->open, x), k = on_curve(&a->fold, x), m = 0., n = 0.;
    if (a->has_seen) {
        double at = x * (double)AIR_N;
        size_t i = place(at) < AIR_N - 1 ? place(at) : AIR_N - 1;
        double u = at - (double)i;
        m = mix(a->seen[i][0], a->seen[i + 1][0], u);
        n = mix(a->seen[i][1], a->seen[i + 1][1], u);
    }
    t = t + m;
    k = most(k + n, 3.);
    double q = dto_radians(t), c = dto_radians(t - k), f = mix(16., 22., stride_fast(a->p));
    // Turned down from the shin as it leaves, square to it as it goes by.
    double point = f * (1. - soft01(least(x / 0.42, 1.))) + 4. * soft01(clamp01((x - 0.30) / 0.25)) * (1. - soft01(clamp01((x - 0.62) / 0.3)));
    return d3((double)a->l->hip.c[1] - a->thigh * sin(q) - a->shin * sin(c), hip_high(a, x) - a->thigh * cos(q) - a->shin * cos(c), k - t + point);
}
static double lead(double x, double w) { return 1. - soft01(least(x / w, 1.)); }
static double slope(double x, double w) { double y = 1. - x / w; return x < w ? x * (y * y) : 0.; }
/// Thigh and knee as they go in such a walk or run, led to where it leaves the ground and where it lands.
Air air_new(Mem *mem, const WalkSteps *s, const Leg *l, double lift, const Cycle *seen) {
    (void)mem;
    Flight a = {.s = s, .l = l, .p = stride_pace(s->speed, s->long_), .thigh = (double)l->thigh, .shin = (double)l->long_ - (double)l->thigh, .has_seen = seen != NULL};
    double p = a.p, long_ = (double)l->long_;
    bool right = l->hip.c[0] < 0.f;
    open_and_fold(p, s->run, &a.open, &a.fold);
    // And as people were seen to do it, where that is otherwise.
    if (seen) {
        Curve t, k;
        double was = (double)seen->pace, stand = (double)seen->stand;
        open_and_fold(was, s->run, &t, &k);
        size_t leg = (size_t)AT_LEG + (right ? 4 : 0);
        // Of a leg that was seen at a very different speed little is left.
        double jog = s->run ? 0.3 * clamp01(1. - (stride_fast(p) - stride_fast(was))) : clamp01(1. - fabs(log(p / was)) / 1.2);
        for (int i = 0; i <= AIR_N; i++) {
            double x = (double)i / (double)AIR_N;
            TakenRow got = taken_between(seen->at, (right ? 0.5 : 0.) + stand + x * (1. - stand));
            double knee = (double)got.c[leg + 1] - on_curve(&k, x);
            // It comes down on a leg as open as the laws have it: how far that gives is the hips' to say.
            a.seen[i][0] = ((double)got.c[leg] - on_curve(&t, x)) * jog;
            a.seen[i][1] = (knee > 0. ? knee * (1. - soft01(clamp01((x - 0.62) / 0.25))) : knee) * jog;
        }
    }
    D3 from = on_ground(&a, 1.), to = on_ground(&a, 0.);
    double e = 0.02, was = 1e-3, y = 0.995 * s->long_, z = to.c[0] - (double)l->hip.c[1], per = (1. - s->stand) / s->stand;
    a.lands = to.c[1] + sqrt(most(y * y - z * z, 0.));
    // How fast each goes as it leaves and as it lands: on with the ground.
    D3 q = on_ground(&a, 1. - e), r0 = raw(&a, 0.), r1 = raw(&a, 1.), n0 = raw(&a, was), n1 = raw(&a, 1. - was), va, d0, d1;
    D3 vb = d3(s->speed * s->cycle * (1. - s->stand), -0.25 * s->long_ * (s->run ? 1.4 : 0.5), 0.);
    for (int k = 0; k < 3; k++) { va.c[k] = (from.c[k] - q.c[k]) / e * per; d0.c[k] = (n0.c[k] - r0.c[k]) / was; d1.c[k] = (r1.c[k] - n1.c[k]) / was; }
    Air o = {.is = true, .from = (float)from.c[0], .far = (float)(s->speed * s->cycle * (1. - s->stand))};
    for (int i = 0; i <= AIR_N; i++) {
        double x = (double)i / (double)AIR_N, w = 4. * x * (1. - x), v[3], high = hip_high(&a, x), hip = (double)l->hip.c[1];
        D3 r = raw(&a, x);
        for (int k = 0; k < 3; k++)
            v[k] = r.c[k] + (from.c[k] - r0.c[k]) * lead(x, 0.6) + (to.c[k] - r1.c[k]) * lead(1. - x, 0.55) + (va.c[k] - d0.c[k]) * slope(x, 0.2) - (vb.c[k] - d1.c[k]) * slope(1. - x, 0.3);
        // Never further from the hip than the leg is long, however fast it is left behind.
        double far = hypot(v[0] - hip, v[1] - high), top;
        if (x < 0.5) top = mix(most(most(hypot(from.c[0] - hip, from.c[1] - hip_high(&a, 0.)), 0.93 * long_), 0.99 * long_), 0.93 * long_, soft01(least(x / 0.25, 1.)));
        else top = mix(most(hypot(to.c[0] - hip, to.c[1] - hip_high(&a, 1.)), 0.93 * long_), (s->run ? 0.95 : 0.92) * long_, soft01(least((1. - x) / (s->run ? 0.25 : 0.45), 1.)));
        // Drawn in over a while and not from one moment to the next: a knee would snap.
        double give = 0.08 * s->long_ * w, d = top - far, near = d >= give ? far : d <= -give ? top : far - (give - d) * (give - d) / (4. * give);
        v[0] = hip + (v[0] - hip) * near / most(far, 1e-6);
        v[1] = high + (v[1] - high) * near / most(far, 1e-6);
        // Toes hang on as it leaves and come along; put down on them, they are flat first.
        double with = soft01(least(x / (s->run ? 0.42 : 0.35), 1.)) * (1. - soft01(clamp01((x - 0.75) / 0.25)) * clamp01(s->strike / 4.));
        // Off the ground by a finger's breadth at least.
        double clear = (double)sole_clear(&l->sole, v[2], with), over = v[1] - clear;
        // The heel skims in: lower as it comes to land.
        double low = 0.034 * s->long_ * pow(w, 0.55) * (s->run ? 1. : mix(1., 0.6, soft01(clamp01((x - 0.55) / 0.3)))) * soft01(least(x / 0.2, 1.)), soft = 0.040 * s->long_ * w;
        d = over - low;
        over = low + (d >= soft ? d : d <= -soft ? 0. : (d + soft) * (d + soft) / (4. * soft));
        // Lifted much higher it goes up and comes down as a bell does, not from one frame to the next.
        v[1] = clear + (x > 0. && x < 1. ? over * least(lift, 1.6) + most(lift - 1.6, 0.) * 0.036 * s->long_ * pow(w, 1.4) : over);
        for (int k = 0; k < 3; k++) o.at[i][k] = (float)v[k];
        o.at[i][3] = (float)with;
    }
    return o;
}
/// Seen from the body: back from it, over the ground, tipped, the toes with it.
void air_on_the_spot(const Air *a, double x, float out[4]) {
    float t = (float)(clamp01(x) * (double)AIR_N);
    const int64_t at = whole((double)floorf(t));
    const int i = at > AIR_N - 1 ? AIR_N - 1 : at < 0 ? 0 : (int)at;
    const float *p = a->at[i ? i - 1 : 0], *b = a->at[i], *c = a->at[i + 1], *q = a->at[i + 2 < AIR_N ? i + 2 : AIR_N];
    float u = t - (float)i, u2 = u * u, u3 = u * u * u;
    // Through its neighbours: no corner at any of them.
    for (int k = 0; k < 4; k++) {
        float m = i == 0 ? c[k] - b[k] : (c[k] - p[k]) / 2.f, n = i == AIR_N - 1 ? c[k] - b[k] : (q[k] - b[k]) / 2.f;
        out[k] = (2.f * u3 - 3.f * u2 + 1.f) * b[k] + (u3 - 2.f * u2 + u) * m + (3.f * u2 - 2.f * u3) * c[k] + (u3 - u2) * n;
    }
}
/// Over the ground: how much of the way from where it left it to where it lands is behind it.
float air_gone(const Air *a, double x) {
    float p[4], q[4];
    air_on_the_spot(a, x, p);
    air_on_the_spot(a, 1., q);
    return (a->far * (float)x - (p[0] - a->from)) / mostf(a->far - (q[0] - a->from), 1e-4f);
}

// ---- the laws of what is above the feet
/// The recorded cycle that goes for a walk, and the style that was asked for when it is of that.
bool stride_seen(Mem *m, const RWalk *w, bool run, double long_, Cycle *out) {
    GaitWay way = gait_way(w->way);
    if (fabsf(way.feet) > 50.f || (way.back && run)) return false;
    const char *kind = way.back ? "back" : run ? "run" : "walk", *style = w->style.is ? member_text(m, w->style.v) : "";
    double p = stride_pace(w->speed, long_);
    if (taken_at_pace(m, style, kind, p, out)) return true;
    // Arms that do something else than swing are nobody's but the style's own.
    if (*style && manner_of(w->style.v).has_arms) return false;
    return taken_at_pace(m, "", kind, p, out);
}
static StrideLaw law_new(const RWalk *w, const Manner *m, bool run, double stand, double bob, double sway, double long_, double heels, const double beside[2]) {
    double p = stride_pace(w->speed, long_);
    StrideLaw l = {.w = *w, .m = *m, .run = run, .fast = stride_fast(p), .heels = heels, .much = within(p / 0.48, 0., 1.35), .stand = stand, .bob = bob, .sway = sway, .long_ = long_, .beside = {beside[0], beside[1]}};
    ground_bent(w, l.hill);
    return l;
}
/// An arm by its joints: ahead of hanging and out from it, folded, the forearm turned in; its wrist; and how far the chest has it round.
typedef struct { bool is; double ahead, out, fold, in, wrist[3], round; } Swing;

static double wave1(double b, double peak) { return cos(b - TAUd * peak); }            // one wave a step pair, highest at `peak` of the cycle
static double wave2(double b, double peak) { return cos(2. * (b - TAUd * peak)); }
static double slowly(double through, double k, double late) { return sin(TAUd * (k * through + late)); }
/// How it is from the hips up `at` of the way through its cycle, `through` the clip: a pose, and each arm by its joints.
static void law_at(const StrideLaw *l, double at, double through, DollSet *set, Swing arms[2]) {
    const Manner *m = &l->m;
    const RWalk *w = &l->w;
    bool run = l->run;
    double b = TAUd * at, mid = l->stand / 2., fast = l->fast, heels = l->heels;
    // When the legs are furthest apart, the left one ahead.
    double apart = run ? -(0.5 - l->stand) / 2. - 0.045 : -0.02;
    GaitWay way = gait_way(w->way);
    double side = fabs(sin(dto_radians((double)way.feet))), less = 1. - 0.6 * side, back = way.back ? -1. : 1.;
    if (way.back) apart = -apart;
    double slow = least(l->much, 1.), own = run ? mix(9.5, 12.5, fast) : 7.5 * pow(slow, 0.6);
    // Told how far the hips turn, all of the trunk goes with it.
    double told = w->twist.is ? within(w->twist.v / most(own, 0.5), -3., 3.) : 1., much = told * less * (1. + 0.7 * heels);
    double twist = own * m->twist * much + l->hill[2];
    double list = (run ? mix(5.5, 4.5, fast) : 5.6 * pow(slow, 0.5)) * m->list * (1. - 0.4 * side) * fabs(told) * (1. + 0.4 * heels);
    double turned = (run ? mix(16., 21., fast) : 10. * pow(slow, 0.7)) * m->turn * told * less;
    double lean = (w->lean.is ? w->lean.v : (way.back ? 2.5 : run ? mix(11., 20., fast) : 2.4 + 2.2 * slow) + (side > 0.3 ? 1.5 * side : 0.) - 1.5 * heels) + m->lean + l->hill[0];
    // How it wanders: whole waves in the clip, so a loop meets.
    double reel = m->wander * (slowly(through, 1., 0.10) + 0.5 * slowly(through, 2., 0.37)), reel2 = m->wander * (slowly(through, 1., 0.62) + 0.6 * slowly(through, 3., 0.2));

    DollSet s = doll_EASY;
    double up = -l->bob * wave2(b, run ? mid : 0.025), sway = l->sway * wave1(b, mid) + 0.02 * l->long_ * reel;
    s.hips[0] = (float)(sway / l->long_);
    s.hips[1] = (float)(0.006 * (run ? 1. : slow) * wave2(b, mid - 0.05));
    s.hips[2] = (float)(up / l->long_);
    // Hips: the side that goes ahead leads, the free side drops.
    double hips_turn = -twist * wave1(b, apart) * back, over = run ? wave1(b, mid + 0.01) : wave1(b, 0.17);
    // No two sides of a body are alike: one hip drops a little further, that shoulder hangs a little lower and its arm swings less.
    double hips_tip = -list * (over + 0.07 * over * over);
    s.pelvis[0] = (float)(lean * (run ? 0.55 : 0.45) + (run ? 2.2 * wave2(b, l->stand * 0.9) : 0.9 * wave2(b, 0.12)));
    s.pelvis[1] = (float)hips_turn;
    s.pelvis[2] = (float)hips_tip;
    // The chest goes against them, a little after; what is told is on top of the hips.
    double late = 0.03, after_ = run ? 0.02 : 0.04, chest_turn = 0.05 * turned + turned * wave1(b, apart + late + after_) * back;
    // The shoulder over the foot that stands is the lower one.
    double chest_tip = (0.42 * most(fabs(list), 1.) * m->roll) * (run ? wave1(b, mid + 0.05) : wave1(b, 0.17 + 0.05)) + (run ? 0.8 : 1.0 * slow) * wave1(b, mid + 0.02) * least(m->sway, 2.) + m->tilt + 5. * reel - 0.7;
    double bend = lean * (run ? 0.45 : 0.55) + m->hunch + (run ? 2.6 * wave2(b, mid + 0.07) : 1.5 * slow * wave2(b, 0.10)) + 4. * reel2;
    s.chest[0] = (float)bend;
    s.chest[1] = (float)(chest_turn - hips_turn);
    s.chest[2] = (float)(chest_tip - hips_tip);
    // Eyes ahead: it gives a little to each step, a beat after the chest, and a little more to the side it leads with.
    double after = turned * wave1(b, apart + late + after_ + 0.07) * back, q = slowly(through, 1., 0.), look = m->look * 30. * (q * q * q);
    double nod = 1.5 + 0.12 * lean + m->nod + (run ? 1.6 * wave2(b, mid + 0.12) : 1.1 * slow * wave2(b, 0.17)) + 5. * m->wander * slowly(through, 2., 0.8);
    s.head[0] = (float)nod;
    s.head[1] = (float)(0.20 * after + 0.8 * wave1(b, 0.3) + look);
    s.head[2] = (float)(0.35 * (chest_tip - m->tilt) + 0.5 * m->tilt + 0.9 * slow * wave1(b, mid + 0.12) - 7. * reel2 * 0.6);
    if (!gait_ahead(&way)) {
        // Its hips part of the way round, the chest nearly ahead, the head ahead; all of it leaning the way it goes.
        double h = (double)way.hips, tilt = 2.5 * sin(dto_radians((double)way.feet)) * (way.back ? -1. : 1.);
        s.pelvis[1] += (float)h;
        s.chest[1] -= (float)(h * 0.86);
        s.chest[2] -= (float)tilt;
        float a = to_radians((float)h), x = s.hips[0];
        s.hips[0] = x * cosf(a);
        s.hips[1] = s.hips[1] + x * sinf(a);
    }
    bool limps = gait_style(w, "limp");
    if (limps || gait_style(w, "wounded")) {
        // It falls onto its right leg and hurries off it.
        double r = most(wave1(b, 0.61), 0.) * (limps ? 1. : 0.45);
        s.hips[2] -= (float)(0.035 * r);
        s.pelvis[2] -= (float)(5. * r);
        s.chest[0] += (float)(6. * r);
        s.chest[2] += (float)(13. * r);
        s.chest[1] -= (float)(4. * r);
        s.head[0] += (float)(5. * r);
        s.head[2] += (float)(3. * r);
    }

    // Arms: each against its own side's leg.
    double swing = (w->swing.is ? w->swing.v / (run ? 38. : 20.) : m->swing * less * l->hill[1]) * (way.back ? 0.7 : 1.);
    for (int k = 0; k < 2; k++) {
        // Never quite the same on both sides.
        double half = 0.5 * (double)k, uneven = k ? 0.88 : 1.;
#define FORE(late_) (-wave1(b, apart + (late_) + half) * back)                          // 1 as far ahead as it goes
        double mean = run ? mix(-14., -5., fast) : -3.5, wide_ = run ? mix(25., 50., fast) : 17. * pow(l->much, 0.8), fold = run ? mix(94., 97., fast) : 13. + 6. * slow;
        double more = run ? mix(9., 17., fast) : 10. * l->much, in = run ? mix(24., 20., fast) : 17., out = run ? mix(13., 10., fast) : 1.5;
        double x = FORE(run ? 0.0 : 0.03), bent = FORE(run ? 0.02 : 0.09), goes = wave1(b, apart + half + 0.25) * back;
#undef FORE
        double ahead = mean + wide_ * x * swing * uneven;
        fold = most(fold + more * bent * least(swing, 1.3) + m->fold * (run ? 0.25 : 1.), 6.);
        // The hand comes in before the body and swings out behind it; it hangs after its wrist.
        in = in + (run ? 7. : 6. * slow) * bent;
        out = out + m->out + l->beside[k] + (run ? 2.5 * (1. - x) : 0.);
        double drag = goes * swing * (run ? 7. : 8. * slow);
        s.shoulder[k][0] = (float)(m->up + (run ? 2. + 1.5 * x : 0.5 * x));
        s.shoulder[k][1] = (float)(m->fore + (run ? 4. + 8. * x : 1. + 3.2 * x * swing));
        arms[k] = (Swing){true, ahead, out, fold, in, {0.}, chest_turn * 0.45};
        arms[k].wrist[0] = run ? 7. - drag * 0.6 + m->wrist : 9. + drag * 0.55 + m->wrist;
        arms[k].wrist[1] = run ? 4. - drag : -2. - drag * 0.8;
        arms[k].wrist[2] = run ? 22. : 20.;
    }
    *set = s;
}
/// The same as a recorded cycle has it.
static TakenRow law_row(const StrideLaw *l, double at) {
    TakenRow o = {0};
    DollSet s;
    Swing arms[2];
    law_at(l, at, 0., &s, arms);
    memcpy(o.c + AT_HIPS, s.hips, sizeof s.hips);
    memcpy(o.c + AT_PELVIS, s.pelvis, sizeof s.pelvis);
    memcpy(o.c + AT_CHEST, s.chest, sizeof s.chest);
    memcpy(o.c + AT_HEAD, s.head, sizeof s.head);
    for (int k = 0; k < 2; k++) {
        memcpy(o.c + AT_SHOULDER + 2 * k, s.shoulder[k], sizeof s.shoulder[k]);
        const Swing *a = &arms[k];
        double v[7] = {a->ahead, a->out, a->fold, a->in, a->wrist[0], a->wrist[1], a->wrist[2]};
        for (int i = 0; i < 7; i++) o.c[AT_ARM + 7 * k + i] = (float)v[i];
    }
    return o;
}
static void middle(TakenRows r, int k, float *mean, float *half) {
    float lo = 3.40282347e+38f, hi = -3.40282347e+38f, sum = -0.f;
    for (size_t i = 0; i < r.n; i++) { lo = leastf(lo, r.p[i].c[k]); hi = mostf(hi, r.p[i].c[k]); sum += r.p[i].c[k]; }
    *mean = sum / (float)TAKEN_N;
    *half = (hi - lo) / 2.f;
}
/// What was done in a recorded cycle that the laws do not say of that speed, for this one: as much of it at any speed as it is of a bearing, and
/// its swing grown and shrunk with theirs. Where the hips are is left to the laws, which know where these feet are.
static TakenRows beyond(Mem *m, const StrideLaw *l, const Cycle *c) {
    // As they went: no word, no load, on the level, in flat shoes, and slim.
    RWalk w = l->w;
    w.speed = (double)c->pace * sqrt(9.81 * l->long_);
    w.style.is = w.stance.is = w.load.is = w.twist.is = w.swing.is = w.lean.is = false;
    w.slope = (D2){{0., 0.}};
    StridePlain n = stride_plain((double)c->pace, l->run);
    static const double SLIM[2] = {2.1, 2.1};
    StrideLaw was = law_new(&w, &manner_NONE, l->run, n.stand, n.bob * l->long_, n.sway * l->long_, l->long_, 0., SLIM);
    TakenRows got = {0}, then = {0}, now = {0}, o = {0};
    SIZED(m, got, TAKEN_N);
    SIZED(m, then, TAKEN_N);
    SIZED(m, now, TAKEN_N);
    SIZED(m, o, TAKEN_N);
    for (int i = 0; i < TAKEN_N; i++) {
        double at = (double)i / (double)TAKEN_N;
        got.p[i] = taken_between(c->at, at);
        then.p[i] = law_row(&was, at);
        now.p[i] = law_row(l, at);
        o.p[i] = (TakenRow){0};
    }
    // Those recorded running jog: of a real run it is as they held themselves, and little of how they moved.
    float jog = l->run ? (float)(1. - most(l->fast - was.fast, 0.)) : 1.f, grown = l->run ? jog : (float)within(l->much / most(was.much, 0.1), 0.5, 1.3);
    float swing = l->w.swing.is ? (float)within(l->w.swing.v / (l->run ? 38. : 20.), 0., 1.5) : 1.f, above = 0.f;
    bool plain = !c->style[0];
    for (int k = AT_PELVIS; k < AT_LEG; k++) {
        float g, wide_, t, had, mean, has, bearing;
        middle(got, k, &g, &wide_);
        middle(then, k, &t, &had);
        middle(now, k, &mean, &has);
        int arm = k >= AT_ARM ? (k - AT_ARM) % 7 : -1;
        // No one without a word goes askew.
        if (plain && k < AT_SHOULDER && k % 3 > 0) bearing = 0.f;
        else if ((k == AT_PELVIS || k == AT_CHEST) && l->w.lean.is) bearing = 0.f;
        else if (k == AT_PELVIS) {
            // It leans above the hips what these would take their legs along with: at a run most of it.
            float hips = l->run ? 0.25f : 0.7f;
            above = (1.f - hips) * (g - t);
            bearing = hips * (g - t);
        } else bearing = k == AT_CHEST ? g - t + above : k >= AT_ARM ? (g - t) * jog : g - t;
        // Hips, chest and arms go to and fro as recorded, by as much as the laws have for a speed and a word: an easy walk in a studio is a small
        // one, and in a game nobody would see it. So little that it is as much the suit's as the actor's is the laws' for the rest. A style's own is
        // as small as it was.
        if (k == AT_PELVIS + 1 || k == AT_PELVIS + 2 || k == AT_CHEST + 1 || k == AT_CHEST + 2 || arm == 0) {
            float far = wide_ * has / mostf(had, 0.5f), rest = 0.f;
            if (plain && far < has) { far = leastf(2.f * far, has); rest = 1.f - far / mostf(has, 0.1f); }
            // At a run a foot lands under hips that are where the laws have them, or its knee has to give for that.
            float by = l->run && k < AT_CHEST ? (k == AT_PELVIS + 2 ? 0.f : 0.5f * jog) : jog;
            for (int i = 0; i < TAKEN_N; i++) o.p[i].c[k] = bearing + ((got.p[i].c[k] - g) * far / mostf(wide_, 0.5f) - (now.p[i].c[k] - mean) * (1.f - rest)) * by;
            continue;
        }
        float by = grown * (arm >= 0 ? swing : 1.f);
        for (int i = 0; i < TAKEN_N; i++) {
            float x = bearing + ((got.p[i].c[k] - g) - (then.p[i].c[k] - t)) * by;
            if (arm == 3 || arm == 6) x = withinf(x, -60.f, 60.f);
            if (arm == 4 || arm == 5) x = withinf(x, -20.f, 20.f);
            o.p[i].c[k] = x;
        }
    }
    return taken_smooth(m, o);
}

// ---- a person going along
bool stride_new(Mem *mem, const Figure *f, const RWalk *w, const WalkSteps *s, Stride *out) {
    const char *why;
    Stride o = {.has_stance = w->stance.is};
    if (!doll_new(mem, f, &o.d, &why)) return false;
    Manner m = manner_by(w, s->long_);
    if (o.has_stance) o.stance = stance_of(member_text(mem, w->stance.v), &o.d, "");
    o.easy = stance_of("relaxed", &o.d, "");
    double beside[2];
    for (int k = 0; k < 2; k++) beside[k] = dto_degrees(atan(0.174 * tan(dto_radians((double)o.d.beside[k]))));
    RWalk own = *w;
    Cycle c;
    bool seen = stride_seen(mem, w, s->run, s->long_, &c);
    // One recorded in this very style holds itself so already: of the word only what no even cycle has is left, and what it carries.
    if (seen && c.style[0]) {
        own.style = (RTextOpt){0};
        Manner bare = manner_by(&own, s->long_);
        bare.wander = m.wander;
        bare.look = m.look;
        bare.fist = m.fist;
        bare.toes = m.toes;
        m = bare;
    }
    o.law = law_new(&own, &m, s->run, s->stand, s->bob, s->sway, s->long_, rig_heels(f), beside);
    if (seen) o.more = beyond(mem, &o.law, &c);
    *out = o;
    return true;
}
/// Swung about its left, ahead below zero.
static V3 about(V3 v, double back) { return quat_turn(turn_by(XWAY, (float)back), v); }
#define SET4(to, a, b, c, d) do { float *t_ = (to); t_[0] = (a); t_[1] = (b); t_[2] = (c); t_[3] = (d); } while (0)
#define SET3(to, a, b, c) do { float *t_ = (to); t_[0] = (a); t_[1] = (b); t_[2] = (c); } while (0)
static float shake(double b, double late) { return (float)cos(2. * b - late); }
/// Arms that do something else than swing: they carry, guard, or hold what hurts.
static void hands(const Stride *t, DollSet *s, Swing arms[2], double b) {
    const Manner *m = &t->law.m;
    const Doll *d = &t->d;
    if (t->has_stance) {
        // Its chest as it stands on guard, whatever its hips do, with what is left of each step in it.
        const DollSet *g = &t->stance.set;
        for (int i = 0; i < 3; i++) s->chest[i] = g->pelvis[i] + g->chest[i] - s->pelvis[i];
        // Under a load it leans the other way, or in under it, and each step shakes all of that.
        float heavy = (float)m->load;
        s->chest[0] += (float)(m->lean + m->hunch) + 1.6f * heavy * shake(b, 1.1);
        s->chest[2] += 1.8f * heavy * (float)cos(b - 0.4);
        s->chest[0] += 1.2f * shake(b, 0.9);
        s->chest[1] += 1.5f * (float)cos(b);
        memcpy(s->head, g->head, sizeof s->head);
        s->head[0] += (float)m->nod + 0.8f * shake(b, 1.6);
        memcpy(s->arm, g->arm, sizeof s->arm);
        memcpy(s->wrist, g->wrist, sizeof s->wrist);
        memcpy(s->aim, g->aim, sizeof s->aim);
        memcpy(s->shoulder, g->shoulder, sizeof s->shoulder);
        // What it carries is heavy: it comes down after each step.
        for (int k = 0; k < 2; k++) {
            s->shoulder[k][0] += (float)m->up - 1.5f * heavy * shake(b, 1.2);
            s->shoulder[k][1] += (float)m->fore;
            s->arm[k][1] -= (1.8f + 1.6f * heavy) * shake(b, 1.3 + 0.3 * (double)k) + (m->before ? 5.f * heavy : 0.f);
            arms[k].is = false;
        }
        return;
    }
    if (m->has_arms) {
        // Out for its balance, or on what it pushes: they give with each step, and go against how it tips.
        float tips = (float)cos(b) * (m->palms ? 0.f : 1.f);
        for (int k = 0; k < 2; k++) {
            const float *a = m->arms[k];
            SET4(s->arm[k], a[0] + 2.f * tips * SIDE_OF(k), a[1] - 5.f * tips * SIDE_OF(k) + 1.2f * shake(b, 1.0 + 0.4 * (double)k), a[2] - (m->palms ? 0.012f * shake(b, 0.4) : 0.f), a[3]);
            SET3(s->wrist[k], -6.f, 0.f, 30.f);
            if (m->palms) doll_aim(s, k, v3(0.95f, 0.f, 0.3f), v3(-0.2f, -0.45f, 0.88f));
            arms[k].is = false;
        }
    }
    if (gait_style(&t->law.w, "scared")) {
        for (int k = 0; k < 2; k++) { SET4(s->arm[k], -14.f, -18.f + 1.6f * shake(b, 1.2), 0.44f, 6.f); SET3(s->wrist[k], 10.f, 0.f, 20.f); arms[k].is = false; }
    } else if (gait_style(&t->law.w, "wounded")) {
        // A hand on its side, under the ribs.
        SET4(s->arm[0], -52.f, -58.f, 0.60f, 34.f);
        SET3(s->wrist[0], 16.f, 0.f, 30.f);
        arms[0].is = false;
    }
    const DollSet *easy = &t->easy.set;
    for (int k = 0; k < 2; k++) {
        if (!arms[k].is) continue;
        const DollHand *h = &d->hands[k];
        if (!h->has_long || !(h->long_[0] > 0.2f * d->size)) {
            if (!h->broad) continue;
            memcpy(s->arm[k], easy->arm[k], sizeof s->arm[k]);
            s->arm[k][1] -= 1.5f * shake(b, 1.2);
            memcpy(s->wrist[k], easy->wrist[k], sizeof s->wrist[k]);
            arms[k].is = false;
            continue;
        }
        // What is long and heavy hardly swings, and pulls the arm down after each step.
        double x = (arms[k].ahead + (t->law.run ? 9. : 3.5)) * (t->law.run ? 0.45 : 0.7);
        if (t->law.run) {
            // It pumps as the free one does, shorter, and the blade nods after the fist.
            float y = (float)x;
            SET4(s->arm[k], 30.f - 0.35f * y, -44.f + 0.75f * y - 2.5f * shake(b, 1.0), 0.62f - 0.0022f * y, 16.f);
            double nods = (double)(-0.45f * y + 5.f * shake(b, 1.9));
            doll_aim(s, k, about(v3(-0.34f, -0.30f, 0.89f), nods), about(v3(0.12f, -0.95f, -0.28f), nods));
        } else {
            memcpy(s->arm[k], easy->arm[k], sizeof s->arm[k]);
            memcpy(s->wrist[k], easy->wrist[k], sizeof s->wrist[k]);
            doll_told(k, about(doll_way(k, s->arm[k][0], s->arm[k][1]), -x), s->arm[k]);
            s->arm[k][1] = s->arm[k][1] - 0.8f * shake(b, 1.3);
            s->wrist[k][1] += 2.5f * shake(b, 1.9);
        }
        arms[k].is = false;
    }
}
/// Laid on a pose: all but the legs. `sink`: how much lower its hips are for its feet to reach.
void stride_lay(const Stride *t, Pose p, double at, double through, float sink, float back) {
    const Doll *d = &t->d;
    DollSet s;
    Swing arms[2];
    law_at(&t->law, at, through, &s, arms);
    if (t->more.n) {
        TakenRow x = taken_between(t->more, at);
        for (int i = 0; i < 3; i++) { s.pelvis[i] += x.c[AT_PELVIS + i]; s.chest[i] += x.c[AT_CHEST + i]; s.head[i] += x.c[AT_HEAD + i]; }
        for (int k = 0; k < 2; k++) {
            for (int i = 0; i < 2; i++) s.shoulder[k][i] += x.c[AT_SHOULDER + 2 * k + i];
            const float *v = &x.c[AT_ARM + 7 * k];
            Swing *a = &arms[k];
            a->ahead += (double)v[0];
            a->out = most(a->out + (double)v[1], 1.5);
            a->fold = most(a->fold + (double)v[2], 6.);
            a->in += (double)v[3];
            for (int i = 0; i < 3; i++) a->wrist[i] += (double)v[4 + i];
            a->round = 0.45 * (double)(s.pelvis[1] + s.chest[1]);
        }
    }
    hands(t, &s, arms, TAUd * at);
    s.hips[2] -= sink / d->leg;
    s.hips[1] += back / d->leg;
#define RESTED(j) AT(p, j) = AT(d->f->joints, j).rest
    RESTED(d->pelvis);
    for (size_t i = 0; i < d->spine.n; i++) RESTED(d->spine.p[i]);
    for (size_t i = 0; i < d->neck.n; i++) RESTED(d->neck.p[i]);
    for (int k = 0; k < 2; k++) if (d->clav[k] != NO_BONE) RESTED(d->clav[k]);
#undef RESTED
    s = doll_resolved(d, &s);
    doll_over(d, p, &s, &(DollBase){0});
    for (int k = 0; k < 2; k++) {
        const Swing *a = &arms[k];
        if (!a->is) continue;
        float how[4] = {(float)a->ahead, (float)a->out, (float)a->fold, (float)a->in}, wrist[3] = {(float)a->wrist[0], (float)a->wrist[1], (float)a->wrist[2]};
        doll_swung(d, p, k, how, wrist, turn_by(ZWAY, (float)a->round));
    }
}

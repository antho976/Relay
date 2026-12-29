#include "motion/move.h"

// ---- a walk's feet, its size and its speed
static size_t bone(Mem *m, const Figure *f, const char *name, NearAsk near, const char **why) {
    size_t j = rig_joint(f, name);
    if (j != NO_BONE) return j;
    Words all = {0};
    for (size_t i = 0; i < f->joints.n; i++) PUSH(m, all, f->joints.p[i].name);
    const char *is = near.near ? near.near(near.of, name, all.p, all.n) : NULL;
    *why = rig_words(m, "no bone named %s%s%s%s", name, is ? "; did you mean " : "", is ? is : "", is ? "?" : "");
    return NO_BONE;
}
/// Whether a body on four legs is so fast that it leaps along.
static bool gallops(const RWalk *w, double long_) { return !w->legs.n && !w->stand.is && w->speed * w->speed / (9.81 * long_) > 2.6; }
static bool is_quick(const RWalk *w, double long_) { return w->stand.is ? w->stand.v < 0.5 : w->speed * w->speed / (9.81 * long_) > 0.5; }

/// The feet a walk is on; whether it is a run (or a trot), by how fast that is for legs so long; and how long they are.
bool tread_gait(Mem *m, const Figure *f, const RWalk *w, NearAsk near, Beats *out, bool *run, double *long_, const char **why) {
    Pose rest = rig_stands(m, f);
    Words names = moved_plains(m, f);
    Beats legs = {0};
    for (size_t i = 0; i < w->legs.n; i++) {
        size_t j = bone(m, f, member_text(m, w->legs.p[i].a), near, why);
        if (j == NO_BONE) return false;
        PUSH(m, legs, (Beat){j, w->legs.p[i].b});
    }
    if (!w->legs.n) {
        size_t l = moved_find(names, "foot_l"), r = moved_find(names, "foot_r");
        if (l == NO_BONE) { *why = "walk() found no foot_l; name the feet with legs={\"foot\": when}"; return false; }
        if (r == NO_BONE) { *why = "walk() found no foot_r"; return false; }
        PUSH(m, legs, (Beat){l, 0.});
        PUSH(m, legs, (Beat){r, 0.5});
    }
    size_t leg[3];
    if (!member_of(f, AT(legs, 0).foot, leg)) { *why = "a foot needs two bones above it"; return false; }
    double high = (double)AT(rest, leg[0]).t.c[2], l = (double)(len(sub(AT(rest, leg[0]).t, AT(rest, leg[1]).t)) + len(sub(AT(rest, leg[1]).t, AT(rest, leg[2]).t)));
    // The feet of a limp: the hurt one lands early after the other and is soon off the ground again.
    if (!w->legs.n && gait_style(w, "limp") && legs.n == 2) legs.p[1].when = 0.44;
    size_t a = rig_joint(f, "forefoot_l"), b = rig_joint(f, "forefoot_r");
    bool four = !w->legs.n && a != NO_BONE && b != NO_BONE;
    if (w->gait.is && !four) { *why = w->legs.n ? "walk() takes a `gait` or `legs`, which say when each foot comes down: leave out one" : "walk(gait=) is for a body on four legs, with forefoot_l and forefoot_r: on two it walks, and runs when it is fast"; return false; }
    FourWay how;
    if (four && four_of(f, w, high, l, &how, &l)) {
        PUSH(m, legs, ((Beat){a, 0.}));
        PUSH(m, legs, ((Beat){b, 0.}));
        for (int i = 0; i < 4; i++) legs.p[i].when = how.when[i];
        *out = legs;
        *run = how.quick;
        *long_ = l;
        return true;
    }
    if (!w->legs.n && wings_two(m, f)) l = high;
    else if (!w->legs.n && a != NO_BONE && b != NO_BONE) {
        // On its toes, how long it strides goes by how high its hips are, long feet and all.
        l = high;
        bool quick = is_quick(w, l);
        // A walk goes hind, fore, on one side and then the other; a trot in pairs across.
        PUSH(m, legs, (Beat){a, quick ? 0.5 : 0.25});
        PUSH(m, legs, (Beat){b, quick ? 0. : 0.75});
        // Hind, hind, a stretch through the air, fore, fore, and gathered under it.
        if (gallops(w, l)) { legs.p[1].when = 0.11; legs.p[2].when = 0.5; legs.p[3].when = 0.61; }
    }
    *out = legs;
    // Where walking animals break into a run: half their legs' own speed squared.
    *run = is_quick(w, l);
    *long_ = l;
    return true;
}
/// The way with a name that it goes on its four feet, if it has one.
static bool four_as(Mem *m, const Figure *f, const RWalk *w, FourWay *out) {
    size_t foot = moved_find(moved_plains(m, f), "foot_l"), leg[3];
    if (w->legs.n || foot == NO_BONE || rig_joint(f, "forefoot_l") == NO_BONE || rig_joint(f, "forefoot_r") == NO_BONE || !member_of(f, foot, leg)) return false;
    Pose rest = rig_stands(m, f);
    double l, long_ = (double)(len(sub(AT(rest, leg[0]).t, AT(rest, leg[1]).t)) + len(sub(AT(rest, leg[1]).t, AT(rest, leg[2]).t)));
    return four_of(f, w, (double)AT(rest, leg[0]).t.c[2], long_, out, &l);
}
/// How far a cycle goes: what animals of any size do at that speed (Alexander's rule).
bool tread_stride(Mem *m, const Figure *f, const RWalk *w, NearAsk near, double *out, const char **why) {
    Beats legs;
    bool run;
    double long_;
    if (!tread_gait(m, f, w, near, &legs, &run, &long_, why)) return false;
    // Sideways and back steps are shorter; so are those of one that hides or hurts.
    GaitWay way = gait_way(w->way);
    double own = manner_by(w, long_).long_, plain = stride_far(stride_pace(w->speed, long_), run);
    // Small steps get no quicker than legs go: the faster, the longer they are after all.
    if (own < 1. && legs.n == 2) own = most(own, least(0.80 * w->speed * sqrt(long_ / 0.9) / (long_ * plain), 1.));
    double shorter = (1. - 0.24 * fabs(sin(dto_radians((double)way.feet)))) * (way.back ? 0.86 : 1.) * own;
    // And of one in high heels, by a fifth in heels of ten centimetres.
    shorter = shorter * most(1. - 0.21 * rig_heels(f), 0.6);
    shorter = shorter * ground_shorter(w);
    FourWay how;
    if (legs.n == 4 && four_as(m, f, w, &how)) shorter *= how.stride;
    *out = legs.n == 2 ? long_ * plain * shorter : 2.3 * long_ * pow(w->speed * w->speed / (9.81 * long_), 0.3) * shorter;
    return true;
}

// ---- how all of it goes
static double or_else(RRealOpt x, bool run, double slow, double fast) { return x.is ? x.v : run ? fast : slow; }
bool tread_steps(Mem *m, const Figure *f, Pose rest, const RWalk *told, double cycle, NearAsk near, WalkSteps *out, const char **why) {
    Beats feet;
    WalkSteps s = {.cycle = cycle, .speed = told->speed};
    if (!tread_gait(m, f, told, near, &feet, &s.run, &s.long_, why)) return false;
    bool run = s.run, two = feet.n == 2;
    double long_ = s.long_, heels = rig_heels(f);
    s.person = two && !wings_two(m, f);
    Manner manner = manner_by(told, long_);
    RWalk own = ground_suits(gait_suits(told, long_, heels, s.person), told, long_, s.person);
    const RWalk *w = &own;
    s.gallop = !two && gallops(w, long_);
    double stand = or_else(w->stand, run, two ? 0.62 : 0.66, two ? 0.36 : s.gallop ? 0.27 : 0.45);
    s.named = !two && four_as(m, f, told, &s.four);
    if (s.named) { s.gallop = s.four.leaps; if (!w->stand.is) stand = s.four.stand; }
    s.lift = or_else(w->lift, run, 0.05 * long_, 0.2 * long_);
    s.bob = or_else(w->bob, run, 0.022 * long_, 0.045 * long_);
    s.sway = or_else(w->sway, run, 0.025 * long_, 0.012 * long_);
    if (s.named) {
        // Off the ground it goes up as far as it falls again in that time.
        double up = s.four.air * cycle;
        s.lift = w->lift.is ? w->lift.v : s.four.lift * long_;
        s.bob = w->bob.is ? w->bob.v : s.four.air > 0. ? least(0.65 * 9.81 * up * up / 8., 0.30 * long_) : s.four.bob * long_;
        s.sway = w->sway.is ? w->sway.v : s.four.sway * long_;
    }
    Words names = moved_plains(m, f);
    Flags soled = {0};
    SIZED(m, soled, f->joints.n);
    FILL(soled, !f->skin.n);
    for (size_t v = 0; v < f->skin.n; v++) if (f->skin.p[v].c[0].by > 0.5f) AT(soled, f->skin.p[v].c[0].bone) = 1;
    for (size_t i = 0; i < feet.n; i++) {
        size_t j = feet.p[i].foot;
        Leg l = {.phase = feet.p[i].when, .toe = NO_BONE};
        if (!member_of(f, j, l.limb)) { *why = rig_words(m, "%s needs two bones above it", AT(f->joints, j).name); return false; }
        V3 up = AT(rest, l.limb[0]).t, mid = AT(rest, l.limb[1]).t, a = AT(rest, j).t;
        for (size_t k = f->joints.n; k-- > 0;) if (f->joints.p[k].parent == j && AT(rest, k).t.c[2] < a.c[2]) l.toe = k;
        bool fore = starts_with(AT(names, j), "forefoot");
        l.fold = s.person ? 0. : two ? (run ? 44. : 26.) : s.gallop ? (fore ? 84. : 58.) : run ? (fore ? 74. : 44.) : fore ? 50. : 32.;
        // No quicker than a hock turns.
        if (s.named) l.fold = least(s.four.fold[fore], 126. * cycle * (1. - s.four.stand));
        // Only where toes have a skin of their own to stand on: else it rolls over the foot's end.
        if (l.toe != NO_BONE && !s.person && soled.p[l.toe]) {
            l.digit = sub(AT(rest, l.toe).t, a);
            l.has_digit = -l.digit.c[2] > fabsf(l.digit.c[1]);
        }
        l.home = v3(a.c[0] * (float)(s.named && s.four.splay && w->narrow == 0.75 ? 1. : w->narrow), a.c[1], 0.f);
        l.sole = sole_new(m, f, rest, j, l.toe);
        l.thigh = len(sub(up, mid));
        l.long_ = len(sub(up, mid)) + len(sub(mid, a));
        l.hip = up;
        l.toes = s.person ? to_radians((float)manner.toes) * signf(a.c[0]) : 0.f;
        PUSH(m, s.legs, l);
    }
    // No longer on the ground than its legs reach without its body coming down: a blade that rides, and a foot that leans with the leg, help them.
    if (!s.person && !w->stand.is && !w->legs.n) {
        double stride = w->speed * cycle, far = 1.7976931348623157e308;
        for (size_t i = 0; i < s.legs.n; i++) {
            const Leg *l = &s.legs.p[i];
            float high = mostf(l->hip.c[2] - AT(rest, l->limb[2]).t.c[2] - 0.035f * (float)long_, 0.f), reach = 0.985f * l->long_, flat = sqrtf(mostf(reach * reach - high * high, 0.f));
            size_t b = AT(f->joints, l->limb[0]).parent;
            float blade = b != NO_BONE && starts_with(AT(names, b), "scapula") ? 0.2f * len(sub(AT(rest, b).t, l->hip)) : 0.f;
            far = least(far, (double)(2.f * (flat + blade + (l->has_digit ? -0.42f * l->digit.c[2] : 0.f))));
        }
        stand = least(stand, most(far / most(stride, 1e-6), s.named ? s.four.least_ : run ? 0.15 : 0.52));
    }
    s.stand = stand;
    s.step = w->speed * cycle * stand;
    for (size_t i = 0; i < s.legs.n; i++) {
        Leg *l = &s.legs.p[i];
        if (!l->has_digit) continue;
        // Nor faster than an ankle turns, on the ground for a moment only.
        double half = s.step / 2. / (double)mostf(-l->digit.c[2], 1e-3f), top = 340. * cycle * stand;
        l->lean[0] = -least(dto_degrees(asin(least(0.30 * half, 0.42))), top);
        l->lean[1] = least(dto_degrees(asin(least(0.55 * half, 0.70))), top);
        if (s.named && s.four.splay) for (int k = 0; k < 2; k++) l->lean[k] *= 0.5;
    }
    double p = stride_pace(w->speed, long_), tips[2] = {0., 20.};
    s.way = gait_way(w->way);
    double g = ground_grade(w);
    if (s.person) {
        stride_tips(p, run, tips);
        // Sideways a foot is put down nearly flat, and what sneaks comes down on its toes.
        double flat = 1. - 0.65 * fabs(sin(dto_radians((double)s.way.feet)));
        tips[0] = (manner.lands.is && !run ? manner.lands.v : tips[0] * manner.strike) * flat;
        tips[1] = tips[1] * manner.push * flat;
        ground_tips(g * (s.way.back ? -1. : 1.), &tips[0], &tips[1]);
    }
    // A foot that stands on a high heel is up already: less is left for it to go.
    if (s.legs.n) for (int k = 0; k < 2; k++) tips[k] = sole_worn(&s.legs.p[0].sole, tips[k]);
    s.strike = tips[0];
    s.push = tips[1] * (1. - 0.3 * least(heels, 1.));
    bool ahead = s.person && gait_ahead(&s.way);
    // Up a steep hill an ankle is soon bent as far as it goes, and the heel comes up.
    s.heel = (s.person && run ? 0.55 - 0.2 * stride_fast(p) : ahead ? 0.665 : 0.62) - 0.012 * within(g - 6., 0., 24.);
    s.off = !ahead ? 0. : run ? 1.6 : 1.63;
    s.tilt = ground_tilt((float)w->slope.c[0], (float)w->slope.c[1]);
    // What it leans against or drags leaves its feet behind it, at a run no further than its legs go. In high heels a foot is put down nearer:
    // there an ankle turned down already has the leg behind it to follow.
    double behind = stride_behind(p, run);
    if (ahead) s.behind = least(behind + manner.behind + (run ? 0. : 0.05 * least(heels, 1.)), most(0.85 * long_ / most(s.step, 1e-6) - 0.5, behind));
    if (ahead) {
        // How much higher than plain it lifts its feet.
        double high = s.lift / ((run ? 0.2 : 0.05) * long_);
        Cycle c;
        bool seen = stride_seen(m, w, run, long_, &c);
        for (size_t i = 0; i < s.legs.n; i++) s.legs.p[i].air = air_new(m, &s, &s.legs.p[i], high, seen ? &c : NULL);
    }
    *out = s;
    return true;
}
/// How far a foot that stands is tipped, `p` of the way through: on the heel, flat, then up over the ball.
double tread_tip(const WalkSteps *s, double p, double strike, double push) {
    // Short legs step quick, and an ankle takes its tenth of a second to let the toes down all the same.
    double down = within(0.11 / (s->cycle * s->stand), 0.16, 0.34);
    if (p < down) return strike * (1. - soft01(p / down));
    if (!(p > s->heel)) return 0.;
    double x = (p - s->heel) / (1. - s->heel);
    return push * (s->off > 0. ? pow(x, s->off) : soft01(x));
}
/// The same of one in the air, and how far its toes are tipped with it: they hang on as it leaves, then come up with it.
void tread_swung(double p, double strike, double push, double *tip, double *with) {
    *tip = p < 0.4 ? push * (1. - soft01(p / 0.4)) : strike * soft01((p - 0.4) / 0.6);
    *with = soft01(least(p / 0.4, 1.));
}
/// How far to its own side a foot in the air goes by the one that stands, where they are put down too near one line for it to go straight.
float tread_round(const Leg *l, double long_, double p) {
    double s = sin(PId * p);
    return mostf(0.125f * (float)long_ - 2.f * fabsf(l->home.c[0]), 0.f) * signf(l->hip.c[0]) * (float)(s * s);
}
/// On its toes it turns about their joint, and they lie where they are.
static V2 about_toes(const Leg *l, double tip) {
    V3 q = quat_turn(turn_by(XWAY, (float)tip), l->digit);
    return (V2){{l->digit.c[1] - q.c[1], sole_roll(&l->sole, 0.).c[1] + l->digit.c[2] - q.c[2]}};
}
static V3 on_ground(const WalkSteps *s, const Leg *l, double tip, double y) {
    V2 r = l->has_digit ? about_toes(l, tip) : sole_roll(&l->sole, tip);
    if (gait_ahead(&s->way)) return v3(l->home.c[0] - r.c[0] * sinf(l->toes), l->home.c[1] + r.c[0] * cosf(l->toes) + (float)y, r.c[1]);
    V2 at = gait_place(&s->way, l->home, (float)y, r.c[0]);
    return v3(at.c[0], at.c[1], r.c[1]);
}
/// Where an ankle is, how far the foot is tipped, and its toes with it, at a moment of its own cycle.
FootAt tread_foot(const WalkSteps *s, const Leg *l, double at) {
    double stand = s->stand, strike = l->has_digit ? l->lean[0] : s->strike, push = l->has_digit ? l->lean[1] : s->push;
    at = gait_when(&s->way, at, stand);
    // The foot rolls over its own sole, so what touches the ground goes back just as fast as it does.
    if (at < stand) {
        double p = at / stand, tip = !l->has_digit ? tread_tip(s, p, strike, push) : p < 0.5 ? strike * pow(1. - 2. * p, 1.25) : push * pow(2. * p - 1., 1.25);
        return (FootAt){on_ground(s, l, tip, s->step * (p - 0.5 + s->behind)), tip, 0., true};
    }
    double p = (at - stand) / (1. - stand);
    if (l->air.is) {
        float v[4];
        air_on_the_spot(&l->air, p, v);
        float from = on_ground(s, l, s->push, 0.).c[0], to = on_ground(s, l, s->strike, 0.).c[0];
        return (FootAt){v3(from + (to - from) * (float)soft01(p) + tread_round(l, s->long_, p), v[0], v[1]), (double)v[2], (double)v[3], false};
    }
    V3 a = on_ground(s, l, push, s->step / 2.), b = on_ground(s, l, strike, -s->step / 2.), q;
    // It leaves and lands going back as fast as the ground does.
    float v = (float)(s->speed * s->cycle * (1. - stand)), x = (float)p, x2 = x * x, x3 = x * x * x;
    // FourWay legs at speed are drawn in at once: they do not trail behind by half a stride.
    if (!s->person) v = leastf(v, 1.5f * (float)s->step);
    for (int k = 0; k < 3; k++) q.c[k] = (2.f * x3 - 3.f * x2 + 1.f) * a.c[k] + (3.f * x2 - 2.f * x3) * b.c[k];
    v = (x3 - 2.f * x2 + x) * v + (x3 - x2) * v;
    if (gait_ahead(&s->way)) q.c[1] += v;
    else { float w = to_radians(s->way.feet); q.c[0] -= v * sinf(w); q.c[1] += v * cosf(w); }
    // It comes down on the ground, not along it: a foot low over the floor for long looks dragged.
    double tip, with;
    tread_swung(p, strike, push, &tip, &with);
    // The toes of one on its toes are flat again before they are put down. Till then they hang from it, further than it is tipped itself.
    if (l->has_digit) with = with * (1. + 0.8 * soft01(least(p / 0.35, 1.)) * (1. - soft01(clamp01((p - 0.45) / 0.35)))) * (1. - soft01(clamp01((p - 0.62) / 0.38)));
    // Wrist and hock fold as the foot comes off, and open again before it lands.
    tip = tip + l->fold * soft01(least(p / 0.42, 1.)) * (1. - soft01(clamp01((p - 0.42) / 0.50)));
    float clear = l->has_digit && tip <= 0. ? about_toes(l, tip).c[1] : sole_clear(&l->sole, tip, with);
    q.c[2] = clear + (float)s->lift * 4.55f * powf(x, 1.2f) * (1.f - x);
    return (FootAt){q, tip, with, false};
}

// ---- laid on a clip
typedef struct {
    const Figure *f; const RWalk *w; const WalkSteps *s; Pose rest;
    const Stride *one; const GaitBody *manner; const Gear *gear;
    size_t body, head, arms[2], elbows[2]; Ats spine; Quat up; bool armed[2]; size_t held[2];
    Flags fore; double twist, swing, lean;
} Lay_;
static Quat degd(double a, V3 v) { return turn_by(v, (float)a); }
/// Turned about the model's axes from rest, whatever it was.
static void give(const Lay_ *t, Pose p, size_t j, Quat q) {
    Quat r = AT(t->rest, j).r;
    AT(p, j).r = quat_norm(quat_mul(AT(t->f->joints, j).rest.r, quat_mul(quat_inv(r), quat_mul(q, r))));
}
/// All but the legs of what no `Stride` moves, `at` of the way through a cycle.
static void lay_body(const Lay_ *t, Pose p, double at, double through, float sink, float behind) {
    const WalkSteps *s = t->s;
    const Figure *f = t->f;
    bool two = s->legs.n == 2, run = s->run, person = s->person;
    double beat = TAUd * at, stand = s->stand, bob = s->bob;
    // Lowest just after a foot lands, highest as it passes under; a runner's lowest is there.
    double rise = two ? -bob * cos(2. * beat - TAUd * (run ? stand : 0.12)) : -bob * cos(2. * beat) * 0.5;
    if (s->gallop) rise = bob * 0.7 * cos(2. * (beat - TAUd * 0.43));
    if (s->named && s->four.once) rise = bob * cos(beat - TAUd * s->four.peak);
    double side_on = two ? s->sway * sin(beat - TAUd * (stand / 2. - 0.25)) : s->sway * sin(beat) * 0.5;
    V3 d = v3((float)side_on, 0.f, (float)rise - sink), own = AT(f->joints, t->body).rest.t;
    AT(p, t->body).t = add(own, quat_turn(quat_inv(t->up), d));
    double yaw = -t->twist * cos(beat), rolls = s->named ? s->four.roll * sin(beat) : 0., roll = two ? t->twist * 0.4 * sin(beat - TAUd * (stand / 2. - 0.25)) : 0., more[3] = {0., 0., 0.}, dip = 0.;
    if (t->manner) {
        dip = gait_hips(t->w, at, s->long_, more);
        p.p[t->body].t = add(own, quat_turn(quat_inv(t->up), add(quat_turn(degd(more[2], ZWAY), v3(d.c[0], 0.f, 0.f)), v3(0.f, 0.f, d.c[2] - (float)dip))));
    }
    give(t, p, t->body, quat_mul(degd(yaw + more[2], ZWAY), quat_mul(degd(roll + rolls + more[1], YWAY), degd(t->lean * 0.3, XWAY))));
    p.p[t->body].t = add(p.p[t->body].t, quat_turn(quat_inv(t->up), v3(0.f, behind, 0.f)));
    // At a gallop the back bows as the legs gather and stretches as they part, and all of it rocks.
    double supple = t->gear && t->gear->stiff ? 0.38 : 1., bow = 0., rock = 0.;
    if (s->gallop) {
        bow = 17. * supple * cos(beat - TAUd * 0.95);
        rock = 5. * sin(beat - TAUd * 0.4);
        // One that is thrown up by its hind legs has its nose up as it leaves the ground, and down as it comes to it.
        if (s->named) { bow *= s->four.bow; rock = s->four.rock * (s->four.once ? 5. * sin(beat - TAUd * (stand + 0.26)) : rock); }
        give(t, p, t->body, quat_mul(degd(yaw * 0.3, ZWAY), degd(rock - bow * 0.4, XWAY)));
    }
    double n = (double)(t->spine.n ? t->spine.n : 1);
    for (size_t k = 0; k < t->spine.n; k++) {
        // The chest turns against the hips, and the head keeps ahead.
        double back = person ? yaw * -1.9 : two ? yaw * -1.1 : yaw * -2. * ((double)k + 1.) / n / (n + 1.) * n;
        double sag = person ? t->lean * 0.7 : s->gallop ? bow : bob * 40. * cos(2. * beat + PId * (double)k / n);
        give(t, p, t->spine.p[k], quat_mul(degd(back / n, ZWAY), quat_mul(degd(-roll * 1.2 / n, YWAY), degd(sag / n, XWAY))));
    }
    if (t->head != NO_BONE) {
        double turned = person ? yaw * 0.9 : 0.;
        double nod = person ? -t->lean * 0.6 - bob * 60. * cos(2. * beat - 1.2) : s->gallop ? (t->gear ? 0. : -0.6 * (bow * 0.6 + rock)) : bob * 60. * cos(2. * beat);
        give(t, p, t->head, quat_mul(degd(turned, ZWAY), degd(nod, XWAY)));
    }
    for (int k = 0; k < 2; k++) {
        size_t j = t->arms[k], el = t->elbows[k];
        if (!person || !(t->swing > 0.) || j == NO_BONE || el == NO_BONE) continue;
        double side = k ? -1. : 1., swing = t->armed[k] ? t->swing * 0.45 : t->swing;
        // Hung at its side, then swung against its leg: a little late, and more ahead than behind. One that carries a blade keeps it down, off its
        // leg, and swings less.
        if (t->armed[k] && !run) give(t, p, t->held[k], quat_mul(degd(14. * side, ZWAY), degd(38., XWAY)));
        Quat down = quat_between(sub(AT(t->rest, el).t, AT(t->rest, j).t), v3((t->armed[k] ? 0.42f + 0.007f * mostf(s->way.hips * (float)side, 0.f) : 0.16f) * (float)side, 0.02f, -1.f));
        double a = side * cos(beat - 0.25), fold = run ? 72. : 9. + 0.35 * swing;
        give(t, p, j, quat_mul(degd(swing * a + (run ? 12. : -2.), XWAY), down));
        // The forearm folds about the same axis as the upper arm hangs with.
        give(t, p, el, quat_mul(quat_inv(down), quat_mul(degd(-(fold + swing * 0.45 * most(-a, 0.)), XWAY), down)));
        size_t cl = AT(f->joints, j).parent;
        if (cl != NO_BONE) give(t, p, cl, degd(swing * 0.12 * -a * side, ZWAY));
    }
    if (t->manner) gait_lay(t->manner, f, p, t->w, at, through);
    if (!t->gear) return;
    wings_follow(t->gear, f, p, (float)beat, run, s->gallop && !(s->named && s->four.splay), (float)(bow * 0.6 + rock));
    if (s->named) four_follow(&s->four, t->gear, p, beat, s->four.splay ? rock : 0.);
    float to[2][2] = {{0.f, 0.f}, {0.f, 0.f}};
    for (size_t i = 0; i < s->legs.n; i++) {
        const Leg *l = &s->legs.p[i];
        if (!t->fore.p[i]) continue;
        V3 foot = tread_foot(s, l, remd(at - l->phase, 1.)).at;
        float *o = to[l->home.c[0] < 0.f];
        o[0] = foot.c[1] - l->home.c[1];
        o[1] = foot.c[2] - AT(t->rest, l->limb[2]).t.c[2];
    }
    wings_ride(t->gear, f, p, to);
}
/// A foot of four that is in the air, or of a beast on two, no nearer its hip than its flesh lets it, and no further than its leg is long.
static V3 let_out(const Lay_ *t, const Leg *l, V3 hip, V3 to, double *tipped, double with, double at) {
    const WalkSteps *s = t->s;
    float across = len(sub(l->hip, AT(t->rest, l->limb[2]).t));
    if (s->legs.n == 2) {
        // One on two legs that passes under its hip is let down below it, less tipped if it must: pushed away from the hip it would leap from
        // behind it to ahead.
        float low = leastf(0.62f * l->long_, 0.84f * across), flat = hypotf(to.c[0] - hip.c[0], to.c[1] - hip.c[1]);
        float top = hip.c[2] - sqrtf(mostf(low * low - flat * flat, 0.f));
        while (*tipped > 0. && sole_clear(&l->sole, *tipped, with) > top) *tipped = most(*tipped - 3., 0.);
        return v3(to.c[0], to.c[1], leastf(to.c[2], mostf(top, sole_clear(&l->sole, *tipped, with))));
    }
    // Nor does it fold up past what its flesh lets it: a stifle never comes over the back. One that stands bent folds from there, and what it is
    // let out by never puts it in the floor.
    V3 d = sub(to, hip);
    float far = mostf(len(d), 1e-4f), low = leastf(0.66f * l->long_, 0.82f * across) * (s->named && s->four.is == FOUR_HOP ? 0.70f : 1.f);
    // What trails is drawn in a little before it is straight: a straight knee folds all at once.
    double p = (remd(at - l->phase, 1.) - s->stand) / (1. - s->stand);
    float soft = 0.14f * l->long_ * (float)within(6. * least(p, 1. - p), 0.01, 1.), near = 0.985f * l->long_ - soft;
    float out = far > near ? near + soft * (1.f - expf(-(far - near) / soft)) : far;
    V3 on = add(hip, mul(d, (far < low ? low - (low - far) * 0.25f : out) / far));
    float above = sole_clear(&l->sole, *tipped, with) + 0.02f * l->long_;
    if (t->w->slope.c[0] == 0. && t->w->slope.c[1] == 0.) { on.c[2] = mostf(on.c[2], leastf(to.c[2], above)); return on; }
    // On a hill the ground is that hill.
    Quat level = quat_inv(s->tilt);
    V3 up = quat_turn(level, on);
    up.c[2] = mostf(up.c[2], leastf(quat_turn(level, to).c[2], above));
    return quat_turn(s->tilt, up);
}

bool tread_lay(Mem *mem, const Figure *f, Clip *c, const RWalk *told, const WalkHelp *help, const char **why) {
    Mem own, *m = &own;
    mem_open(m);
    Pose rest = rig_stands(m, f), g = {0};
    WalkSteps s;
    const char *said = NULL;
    double cycle = (double)clip_length(c) / (double)told->cycles;
    size_t n = c->frames.n;
    bool ok = n > 0;
    if (!ok) said = "no frames";
    ok = ok && tread_steps(m, f, rest, told, cycle, help->near, &s, &said);
    Stride one;
    GaitBody body;
    Gear gear;
    Lay_ t = {.f = f, .rest = rest, .s = &s, .up = STILL};
    RWalk suited;
    double first = 0.;
    // A body whose bones are a person's goes as one; two legs under anything else, simply.
    if (ok && s.person && stride_new(m, f, told, &s, &one)) t.one = &one;
    if (t.one && one.more.n) taken_owe(mem, c, 0);
    if (ok) {
        for (size_t i = s.legs.n; i-- > 0;) if (s.legs.p[i].home.c[0] >= 0.f) first = s.legs.p[i].phase;
        suited = ground_suits(gait_suits(told, s.long_, rig_heels(f), s.person), told, s.long_, t.one != NULL);
        t.w = &suited;
        if (!t.one && s.person && (suited.style.is || suited.stance.is || !gait_ahead(&s.way))) {
            ok = gait_body(m, f, &suited, help->stand, &body, &said);
            if (ok) t.manner = &body;
        }
    }
    Words names = moved_plains(m, f);
    t.body = moved_find(names, "pelvis");
    if (ok && t.body == NO_BONE) { ok = false; said = "walk() needs a pelvis"; }
    if (!ok) { *why = rig_words(mem, "%s", said); mem_close(m); return false; }
    const RWalk *w = &suited;
    bool run = s.run, two = s.legs.n == 2, level = w->slope.c[0] == 0. && w->slope.c[1] == 0.;
    t.twist = s.named && !w->twist.is ? s.four.twist : or_else(w->twist, run, 5., 8.);
    t.swing = or_else(w->swing, run, 20., 38.);
    t.lean = or_else(w->lean, run, 2., 9.);
    t.head = moved_find(names, "head");
    for (int i = 1; i <= 9; i++) { size_t j = moved_find(names, rig_words(m, "spine_%02d", i)); if (j != NO_BONE) PUSH(m, t.spine, j); }
    size_t above = f->joints.p[t.body].parent;
    if (above != NO_BONE) t.up = AT(rest, above).r;
    bool held = false, both = false;
    for (size_t i = 0; i < f->holds.n; i++) { held |= f->holds.p[i]->has_on && !f->holds.p[i]->follows; both |= f->holds.p[i]->has_on && f->holds.p[i]->follows; }
    for (int k = 0; k < 2; k++) {
        t.arms[k] = moved_find(names, k ? "upperarm_r" : "upperarm_l");
        t.elbows[k] = NO_BONE;
        float far = 0.f;
        for (size_t j = 0; t.arms[k] != NO_BONE && j < f->joints.n; j++) {
            if (f->joints.p[j].parent != t.arms[k]) continue;
            float d = len(f->joints.p[j].rest.t);
            if (t.elbows[k] == NO_BONE || rank(d) >= rank(far)) { t.elbows[k] = j; far = d; }
        }
        for (size_t i = 0; i < f->holds.n && !t.armed[k]; i++) {
            const Hold *h = f->holds.p[i];
            t.armed[k] = h->hand->side == (size_t)k && h->has_on && !h->follows && h->grip.shape.long_ > 0.2f * h->hand->k;
            t.held[k] = h->hand->joint;
        }
    }
    // What rides and follows by itself on four legs.
    if (!s.person) { gear = wings_new(m, f); t.gear = &gear; }
    SIZED(m, t.fore, s.legs.n);
    for (size_t i = 0; i < s.legs.n; i++) t.fore.p[i] = starts_with(AT(names, s.legs.p[i].limb[2]), "forefoot");
    float sink = 0.f, worst = 0.f, heels = s.person ? (float)rig_heels(f) : 0.f;
    double last = (double)(n - 1);
    // Bent into a hill its hips are behind its feet by as much as its head is ahead of them.
    float behind = level ? 0.f : (float)(0.0016 * most(ground_grade(w), 0.) * s.long_);
    // Twice: once to see how low the body must be for its feet to reach, once to do it.
    for (int pass = 0; pass < 2; pass++) {
        for (size_t i = 0; i < n; i++) {
            double at = fractd((double)i / last * (double)w->cycles);
            Pose p = c->frames.p[i];
            if (t.one) stride_lay(t.one, p, remd(at - first, 1.), (double)i / last, sink, behind);
            else lay_body(&t, p, at, (double)i / last, sink, behind);
            // A beast is all as the hill is.
            if (!s.person && !level) {
                Trs b = member_at(f, p, t.body), to = {quat_turn(s.tilt, b.t), quat_norm(quat_mul(s.tilt, b.r)), b.s};
                if (above != NO_BONE) { Trs u = member_at(f, p, above); to = trs_from(&to, &u); }
                AT(p, t.body) = to;
            }
            rig_globals(m, &f->joints, p, &g);
            for (size_t q = 0; q < s.legs.n; q++) {
                const Leg *l = &s.legs.p[q];
                FootAt foot = tread_foot(&s, l, remd(at - l->phase, 1.));
                V3 to = level ? foot.at : quat_turn(s.tilt, foot.at), hip = AT(g, l->limb[0]).t;
                double tip = foot.tip;
                if (pass == 0) {
                    // How far the hip must come down for the leg to be there, bent a little. One of four legs that is in the air reaches as far as it
                    // does, and no body comes down for it.
                    if (!s.person && !foot.down) continue;
                    // A walk goes over a leg that is all but straight; a run lands on a bent one. In high heels a knee is never let out so far: its
                    // foot is tipped already and comes up late, and from straight the leg would fold in one frame.
                    float far = l->long_ * (foot.down && (!t.one || run || !gait_ahead(&s.way)) ? 0.985f : 0.9975f - 0.016f * heels), flat = hypotf(hip.c[0] - to.c[0], hip.c[1] - to.c[1]);
                    if (flat >= far) {
                        *why = rig_words(mem, "steps of %.2f m are too long for legs of %.2f m: walk slower, or in more cycles", s.step, (double)l->long_);
                        mem_close(m);
                        return false;
                    }
                    worst = mostf(worst, hip.c[2] - to.c[2] - sqrtf(far * far - flat * flat));
                    continue;
                }
                Quat toes = l->toes == 0.f ? gait_toe_turn(&s.way) : quat_mul(gait_toe_turn(&s.way), quat_axis(ZWAY, l->toes));
                if (!s.person && !foot.down) to = let_out(&t, l, hip, to, &tip, foot.with, at);
                V3 pole = add(l->hip, quat_turn(toes, v3(0.f, member_knee_back(l->limb, rest) ? 9.f : -9.f, two && !s.person ? -3.5f : 0.f)));
                // One that goes low has its elbows and knees out to its sides, where they are as it stands.
                if (s.named && s.four.splay) {
                    V3 knee = sub(AT(rest, l->limb[1]).t, l->hip), line = unit(sub(AT(rest, l->limb[2]).t, l->hip));
                    knee = sub(knee, mul(line, dot(knee, line)));
                    if (len(knee) > 0.05f * l->thigh) pole = add(hip, mul(unit(knee), 9.f));
                } else if (s.named) {
                    // A foot thrown out ahead as high as its hip is would have its knee flip over: that stays on the same side of the leg, wherever
                    // the leg points.
                    const V3 over = cross(sub(to, hip), quat_turn(toes, XWAY));
                    if (len(over) > 1e-6f) pole = add(hip, mul(unit(over), member_knee_back(l->limb, rest) ? -9.f : 9.f));
                }
                member_bend(f, p, l->limb, to, &pole, 1.f, 0.f);
                if (!level) toes = quat_mul(s.tilt, toes);
                member_turned(f, p, l->limb[2], quat_mul(quat_mul(toes, degd(tip, XWAY)), AT(rest, l->limb[2]).r), 1.f);
                // The toes stay flat as the heel comes up, and catch up in the air.
                if (l->toe != NO_BONE) member_turned(f, p, l->toe, quat_mul(toes, quat_mul(degd(tip > 0. || l->has_digit ? tip * foot.with : tip, XWAY), AT(rest, l->toe).r)), 1.f);
            }
            if (pass == 0 || !w->travel) continue;
            float d = (float)-(w->speed * (double)i / (double)c->fps), a = to_radians((float)w->way);
            V3 from = f->joints.p[0].rest.t;
            if (w->way != 0.) p.p[0].t.c[0] = from.c[0] - d * sinf(a);
            p.p[0].t.c[1] = from.c[1] + (w->way == 0. ? d : d * cosf(a));
            if (!level) p.p[0].t = add(from, quat_turn(s.tilt, v3(-d * sinf(a), d * cosf(a), 0.f)));
        }
        if (pass == 0) sink = worst + (float)w->crouch;
    }
    for (size_t q = 0; s.named && q < s.legs.n; q++) {
        const Leg *l = &s.legs.p[q];
        Flags down = {0};
        for (size_t i = 0; i < n; i++) PUSH(m, down, tread_foot(&s, l, remd(fractd((double)i / last * (double)w->cycles) - l->phase, 1.)).down);
        four_eased(m, f, c, (size_t[4]){l->limb[0], l->limb[1], l->limb[2], l->toe}, &down, 4);
        // Toes that hang and are flat again within a frame or two.
        if (l->toe != NO_BONE && !s.four.once) four_evened(c, l->toe, NULL, 8.f, 4);
    }
    if (!level) {
        float a = to_radians((float)w->way), far = (float)w->speed * clip_length(c);
        c->roam = (Roamed){.under = UNDER_SLOPE, .slope = {(float)w->slope.c[0], (float)w->slope.c[1]}};
        if (!w->travel) c->roam.goes = quat_turn(s.tilt, v3(far * sinf(a), -far * cosf(a), 0.f));
        c->roam.has_stands = w->travel && !c->looped;
        if (c->roam.has_stands) c->roam.stands = c->frames.p[n - 1].p[0].t.c[2];
    }
    // Hands, and a blade in one, stay off its legs and its belly, however wide it is.
    if (t.one || (s.person && held)) clear_hands(m, f, c->frames, c->fps, c->looped, (bool[2]){both, both}, true, (MuchAsk){0}, help->threads);
    mem_close(m);
    return true;
}

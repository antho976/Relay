#include <float.h>
#include "motion/move.h"

// The way is planned first: how far along it the body is at each moment, and which way the way goes there. Each foot is put down on the way as
// it goes at the middle of its stand, turned with it, and stays there; the root goes along and turns with it; the body leans into the curve by
// just as much as its speed asks and looks ahead round it. On the spot the root stays, and the ground turns under it as a game will turn the body.
#define STEP_ 0.01
/// Metres that a walk along a path goes at most in one clip: ten minutes at a run.
#define FARTHEST 5000.
static Quat yaw_(double a) { return quat_axis(ZWAY, (float)a); }

/// A line on the ground by how far along it one is: places and headings every STEP_ metres, in radians to the left of straight ahead (-Y). Past
/// its ends it goes on as it was; `on`: how much it bends there, in radians a metre.
typedef struct { D2 at; double way; } Mark;
LIST(Mark, Marks);
typedef struct { Marks at; double on; } Line;
/// How it bends along the way: evenly, evenly but for its ends, or as a path does.
typedef struct { double turns, total; bool eased; const Reals *along, *heads; double long_; } Bend;

/// Nothing, then evenly, then nothing: how a heading goes over that starts and ends straight.
static double bend_up(double x, double e) { return x * x / (2. * e); }
static double bend_in(double x) {
    double e = 0.25;
    return (x < e ? bend_up(x, e) : x > 1. - e ? 1. - e - bend_up(1. - x, e) : x - e / 2.) / (1. - e);
}
static double raw_heading(const Bend *b, double s) {
    if (s <= 0.) return 0.;
    double to = within(s, 0., b->long_);
    size_t lo = 0, hi = b->along->n;
    while (lo < hi) { size_t mid = lo + (hi - lo) / 2; if (AT(*b->along, mid) < to) lo = mid + 1; else hi = mid; }
    if (lo < 1) lo = 1;
    if (lo > b->heads->n) lo = b->heads->n;
    return AT(*b->heads, lo - 1);
}
static double heading(const Bend *b, double s) {
    if (b->along) { double sum = -0.; for (int k = -10; k <= 10; k++) sum += raw_heading(b, s + (double)k * 0.02); return sum / 21.; }
    return b->eased ? b->turns * bend_in(clamp01(s / b->total)) : b->turns * s / b->total;
}
static Line line_bent(Mem *m, double long_, double on, const Bend *b) {
    size_t n = place(most(ceil(long_ / STEP_), 1.));
    Line l = {.on = on};
    SIZED(m, l.at, n + 1);
    l.at.p[0] = (Mark){{{0., 0.}}, heading(b, 0.)};
    for (size_t i = 1; i <= n; i++) {
        double s = (double)i * STEP_, mid = heading(b, s - STEP_ / 2.);
        D2 last = l.at.p[i - 1].at;
        l.at.p[i] = (Mark){{{last.c[0] + sin(mid) * STEP_, last.c[1] - cos(mid) * STEP_}}, heading(b, s)};
    }
    return l;
}
static double far2(D2 a, D2 b) { return hypot(b.c[0] - a.c[0], b.c[1] - a.c[1]); }
/// Smoothly through points, from the origin and straight ahead. Its length too.
static bool line_through(Mem *m, D2s points, Line *out, double *long_, const char **why) {
    D2s p = {0}, way = {0}, fine = {0};
    PUSH(m, p, (D2){{0., 0.}});
    for (size_t i = 0; i < points.n; i++) if (hypot(points.p[i].c[0], points.p[i].c[1]) > 1e-6) PUSH(m, p, points.p[i]);
    if (p.n < 2) { *why = "walk() `path` needs a point to go to, such as [(0, -2), (2, -4)]"; return false; }
    // Each point left the way its neighbours lie, as steep as the shorter side is long: no loops.
    size_t n = p.n;
    for (size_t i = 0; i < n; i++) {
        D2 d = {{0., -1.}};
        if (i > 0 && i + 1 == n) d = (D2){{p.p[i].c[0] - p.p[i - 1].c[0], p.p[i].c[1] - p.p[i - 1].c[1]}};
        else if (i > 0) {
            double a = most(far2(p.p[i - 1], p.p[i]), 1e-6), b = most(far2(p.p[i], p.p[i + 1]), 1e-6);
            for (int k = 0; k < 2; k++) d.c[k] = (p.p[i].c[k] - p.p[i - 1].c[k]) / a + (p.p[i + 1].c[k] - p.p[i].c[k]) / b;
        }
        double l = most(hypot(d.c[0], d.c[1]), 1e-9);
        PUSH(m, way, (D2){{d.c[0] / l, d.c[1] / l}});
    }
    PUSH(m, fine, p.p[0]);
    for (size_t i = 0; i + 1 < n; i++) {
        double l = far2(p.p[i], p.p[i + 1]);
        for (int k = 1; k <= 200; k++) {
            double x = (double)k / 200., x2 = x * x, x3 = x * x * x;
            D2 q;
            for (int a = 0; a < 2; a++) q.c[a] = (2. * x3 - 3. * x2 + 1.) * p.p[i].c[a] + (x3 - 2. * x2 + x) * l * way.p[i].c[a] + (3. * x2 - 2. * x3) * p.p[i + 1].c[a] + (x3 - x2) * l * way.p[i + 1].c[a];
            PUSH(m, fine, q);
        }
    }
    // Read again at even steps, its bends eased over a step's length.
    Reals along = {0}, heads = {0};
    PUSH(m, along, 0.);
    double last = 0.;
    for (size_t i = 0; i + 1 < fine.n; i++) {
        D2 a = fine.p[i], b = fine.p[i + 1];
        PUSH(m, along, along.p[i] + far2(a, b));
        double w = atan2(b.c[0] - a.c[0], a.c[1] - b.c[1]);
        last += remd(w - last + PId, TAUd) - PId;
        PUSH(m, heads, last);
    }
    *long_ = along.p[along.n - 1];
    if (!(*long_ <= FARTHEST)) { *why = "walk() `path` is over 5000 m long, more than one clip goes: in metres, from where the body stands, such as [(0, -2), (2, -4)]"; return false; }
    *out = line_bent(m, *long_, 0., &(Bend){.along = &along, .heads = &heads, .long_ = *long_});
    return true;
}
static Mark line_get(const Line *l, double s) {
    size_t last = l->at.n - 1;
    double x = s / STEP_;
    if (x >= 0. && x <= (double)last) {
        size_t i = place(floor(x));
        if (i > (last ? last - 1 : 0)) i = last ? last - 1 : 0;
        Mark a = AT(l->at, i), b = AT(l->at, i + 1 < last ? i + 1 : last);
        double t = x - (double)i;
        return (Mark){{{a.at.c[0] + (b.at.c[0] - a.at.c[0]) * t, a.at.c[1] + (b.at.c[1] - a.at.c[1]) * t}}, a.way + (b.way - a.way) * t};
    }
    // On from an end, round if it was going round.
    Mark p = AT(l->at, x < 0. ? 0 : last);
    double d = x < 0. ? s : s - (double)last * STEP_, mid = p.way + l->on * d / 2.;
    double far = fabs(l->on * d) < 1e-6 ? d : 2. * sin(l->on * d / 2.) / l->on;
    return (Mark){{{p.at.c[0] + sin(mid) * far, p.at.c[1] - cos(mid) * far}}, p.way + l->on * d};
}

// ---- how long
#define LEAD_ 0.2               // how long one that starts takes to get over the foot that stays, before it moves the other
/// How long after its last step a body that stops takes to come to rest, as a share of a cycle: the faster it came, the longer.
static double settles(const RWalk *w) { return 0.35 + 0.5 * clamp01(w->speed / 4.); }
bool turning_needed(const RWalk *w) { return w->turn != 0. || w->path.n || w->start.is || w->stop.is || w->over.is; }
/// To its left the left foot goes first and the right one closes up last, and no foot crosses the other: that is half a cycle on from how a plain
/// walk begins and ends.
static bool leads_left(const RWalk *w) { double way = remd(w->way, 360.); return way > 20. && way < 160.; }
static double steps_of(const RWalk *w) { return (double)w->cycles + (leads_left(w) && w->start.is != w->stop.is ? 0.5 : 0.); }
double turning_beats(const RWalk *w) { return steps_of(w) + (w->start.is ? LEAD_ : 0.) + (w->stop.is ? settles(w) : 0.); }
bool turning_length(D2s path, double *out, const char **why) {
    Mem m;
    Line l;
    mem_open(&m);
    bool ok = line_through(&m, path, &l, out, why);
    mem_close(&m);
    return ok;
}

static RRealOpt real_(double v) { return (RRealOpt){.is = true, .v = v}; }
/// How a body stands that no pose was given for: as it walks, but still, its arms at its sides.
bool turning_standing(Mem *mem, const Figure *f, const RWalk *w, const WalkHelp *help, Pose *out, const char **why) {
    Mem own, *m = &own;
    mem_open(m);
    Clip c = {.fps = 30.f, .looped = true, .frames = member_still(m, f, 2)};
    RWalk still = *w;
    still.speed = 0.02;
    still.way = 0.;
    still.cycles = 1;
    still.stand = real_(0.62);
    still.lift = still.bob = still.sway = still.twist = still.lean = real_(0.);
    still.swing = real_(0.01);
    still.narrow = 1.;
    still.travel = false;
    const char *said = NULL;
    bool ok = tread_lay(m, f, &c, &still, help, &said);
    if (ok) {
        Pose p = c.frames.p[0], rest = rig_rest(m, f);
        Words names = moved_plains(m, f);
        Ats feet = motion_feet(m, f);
        // On its feet as it is at rest, the hips over them.
        for (size_t i = 0; i < feet.n; i++) {
            for (size_t k = feet.p[i]; k != NO_BONE && strcmp(AT(names, k), "pelvis") && !starts_with(AT(names, k), "spine"); k = AT(f->joints, k).parent) AT(p, k) = AT(rest, k);
            for (size_t j = 0; j < p.n; j++) if (rig_under(f, j, feet.p[i])) p.p[j] = AT(rest, j);
        }
        size_t pelvis = moved_find(names, "pelvis");
        if (pelvis == NO_BONE) { ok = false; said = "walk() needs a pelvis"; }
        else { AT(p, pelvis) = AT(rest, pelvis); *out = member_copy(mem, p); }
    }
    if (!ok) *why = rig_words(mem, "%s", said);
    mem_close(m);
    return ok;
}

// ---- where a foot stands and how it gets from there to where it stands next
/// One stand of a foot: where, turned how, and when; tipped so as it lands and leaves; how the ground under it is turned; and when it would land
/// and leave on a floor.
typedef struct { V3 at; double yaw, from, to, strike, push; Quat tilt; double due[2]; } Print;
LIST(Print, Prints);
/// A foot at a moment: its ankle on the ground, how it and its toes are tipped, how it is turned, and the ground under it.
typedef struct { V3 at; double tip, with, yaw; Quat tilt; } Put;
/// How a foot in the air gets over what lies on its way: how long it goes up before it goes ahead, and is ahead before it comes down, of its time
/// in the air; how much higher than over a floor it goes, and in how much of its time it is up there and down again; how much higher it stands after.
typedef struct { double first, last; float high; double up, down; float rise; } Over;
LIST(Over, Overs);

/// How much of a step there is between two stands: none for a foot that stays where it is.
static double lifted(const Print *a, const Print *b, double long_) {
    double d = (double)hypotf(b->at.c[0] - a->at.c[0], b->at.c[1] - a->at.c[1]) + fabs(b->yaw - a->yaw) * 0.2;
    return sqrt(clamp01((d - 0.004) / (0.25 * long_)));
}
/// A foot's ankle where it stands, tipped so.
static V3 rolled(const Leg *l, const Print *p, double tip, bool flat) {
    V2 r = sole_roll(&l->sole, tip);
    V3 v = add(quat_turn(yaw_(p->yaw), v3(0.f, r.c[0], 0.f)), v3(0.f, 0.f, r.c[1]));
    return add(p->at, flat ? v : quat_turn(p->tilt, v));
}
typedef struct { float gone; double tip, with; float high; } Flown;
/// A foot in the air: how much of its way it has gone, how it is tipped, its toes with that, and how high over what its sole needs.
static Flown flown(const WalkSteps *s, const Leg *l, const Print *p, const Print *n, double much, double x) {
    double tip, with, plain_tip, plain_with;
    if (s->way.back) {
        // A walk ahead, the other way round in time.
        tread_swung(1. - x, p->push * much, n->strike * much, &tip, &with);
        float part = (float)(much * (0.6 + 0.4 * least(n->strike / most(s->push, 1e-6), 1.)));
        return (Flown){(float)soft01(x), tip, with, (float)s->lift * part * 4.55f * powf((float)(1. - x), 1.2f) * (float)x};
    }
    tread_swung(x, n->strike * much, p->push * much, &tip, &with);
    // How much of its height a step has by how fast it goes.
    float part = (float)(much * (0.6 + 0.4 * least(p->push / most(s->push, 1e-6), 1.)));
    if (!l->air.is) return (Flown){(float)soft01(x), tip, with, (float)s->lift * part * 4.55f * powf((float)x, 1.2f) * (1.f - (float)x)};
    // As thigh and knee take it, by as much as it is a whole step: one that only closes up is not thrown up behind. A first step is slower, and
    // no lower for that: its toes would scrape along.
    part = part * (float)much;
    float v[4], plain = (float)soft01(x);
    air_on_the_spot(&l->air, x, v);
    tread_swung(x, s->strike, s->push, &plain_tip, &plain_with);
    return (Flown){
        plain + (air_gone(&l->air, x) - plain) * part, tip + ((double)v[2] - plain_tip) * (double)part, (double)v[3],
        (v[1] - sole_clear(&l->sole, (double)v[2], (double)v[3])) * mostf(part, 0.9f * (float)(much * much)),
    };
}
/// How much of that height it has at a moment.
static float over_much(const Over *o, double x) { return (float)(soft01(clamp01(x / o->up)) * soft01(clamp01((1. - x) / o->down))); }
/// As high over the line between its two places as over a floor, and so much more; up a step it rises first, down one it drops last.
static Put over_at(const Over *o, const WalkSteps *s, const Leg *l, const Print *p, const Print *n, double x) {
    double much = lifted(p, n, s->long_), push = p->push * much, strike = n->strike * much;
    Flown w = flown(s, l, p, n, much, x);
    double ahead = soft01(clamp01((x - o->first) / (1. - o->first - o->last)));
    float y = (float)ahead, u = (float)x, v = 1.f - u;
    Quat tilt = quat_slerp(p->tilt, n->tilt, y);
    V3 base = lerp(p->at, n->at, y), own = quat_turn(quat_inv(tilt), sub(lerp(rolled(l, p, push, false), rolled(l, n, strike, false), y), base));
    V3 q = add(base, quat_turn(tilt, v3(own.c[0], own.c[1], sole_clear(&l->sole, w.tip, w.with) + w.high)));
    float early = o->rise > 0.f ? 1.f - v * v * v : u * u * u;
    q.c[2] += o->rise * (early - y);
    if (o->high > 0.f) q.c[2] += o->high * over_much(o, x);
    return (Put){q, w.tip, w.with, p->yaw + (n->yaw - p->yaw) * ahead, tilt};
}
/// With a finger's breadth to spare over all there is, seen from as high as a foot is ever put. By what stands close before it or behind it a foot
/// goes straight up or comes straight down; of all the ways that will do, the one that is least hurried.
static Over over_what(const WalkSteps *s, const Leg *l, const Print *p, const Print *n, const Land *ground) {
    Over own = {.rise = n->at.c[2] - p->at.c[2], .up = 0.5, .down = 0.5};
    if (lifted(p, n, s->long_) == 0.) return own;
    Mem room, *m = &room;
    mem_open(m);
    float long_ = (float)s->long_;
    SolePoints rim = sole_rim(m, &l->sole);
    for (size_t i = 0; i < rim.n; i++) { V3 *v = &rim.p[i].at; float by = 1.f + 0.012f * long_ / mostf(hypotf(v->c[0], v->c[1]), 1e-6f); *v = v3(v->c[0] * by, v->c[1] * by, v->c[2]); }
    float top = mostf(p->at.c[2], n->at.c[2]) + 0.75f * long_, far = hypotf(n->at.c[0] - p->at.c[0], n->at.c[1] - p->at.c[1]) / long_, best = FLT_MAX;
    Over out = own;
    static const double EASED[4] = {0.25, 0.35, 0.45, 0.6};
    for (int all = 0; all <= 8; all++) {
        // The least it can be: gone so far in what time is left.
        float ahead = far / (1.f - 0.05f * (float)all);
        ahead = ahead * ahead;
        if (ahead >= best) break;
        for (int i = 0; i <= all; i++) {
            Over way = own;
            way.first = 0.05 * (double)i;
            way.last = 0.05 * (double)(all - i);
            // How much too low it is, a finger's breadth and all.
            struct { double x; float by; } low[39];
            size_t many = 0;
            for (int k = 1; k < 40; k++) {
                double x = (double)k / 40.;
                Put at = over_at(&way, s, l, p, n, x);
                Quat turned = quat_mul(at.tilt, yaw_(at.yaw));
                Mem now;
                mem_open(&now);
                V3s pts = sole_tipped(&now, &l->sole, rim, at.tip, at.with);
                float deep = -FLT_MAX, z;
                for (size_t v = 0; v < pts.n; v++) { V3 w = add(at.at, quat_turn(turned, pts.p[v])); if (ground_high(ground, w.c[0], w.c[1], top, &z)) deep = mostf(deep, z - w.c[2]); }
                mem_close(&now);
                deep = deep + 0.015f * long_ * (float)(4. * x * (1. - x));
                if (deep > 0.f) { low[many].x = x; low[many++].by = deep; }
            }
            for (int u = 0; u < 4; u++) for (int d = 0; d < 4; d++) {
                way.up = EASED[u];
                way.down = EASED[d];
                float high = 0.f;
                for (size_t k = 0; k < many; k++) high = mostf(high, low[k].by / over_much(&way, low[k].x));
                float h = high / long_, a = h / (float)way.up, b = h / (float)way.down, cost = ahead + a * a + b * b + 3.f * h * h;
                if (cost < best - 1e-5f) { best = cost; out = way; out.high = leastf(high, 0.6f * long_); }
            }
        }
    }
    mem_close(m);
    return out;
}
/// Where a foot is at a moment. `ways`: how it gets over what a scene has between where it stands.
static Put foot_at(const WalkSteps *s, const Leg *l, Prints prints, double t, const Land *ground, Overs ways) {
    bool flat = ground_flat(ground);
    size_t k = 0;
    for (size_t i = prints.n; i-- > 0;) if (prints.p[i].from <= t) { k = i; break; }
    const Print *p = &AT(prints, k);
    if (t <= p->to || k + 1 == prints.n) {
        // One it stood on before, or will after, is not landed on or left.
        double long_ = ground->scene && p->from > -DBL_MAX && p->to < DBL_MAX ? p->to - p->from : s->stand * s->cycle;
        double at = p->to == DBL_MAX ? least((t - p->from) / long_, 0.5) : 1. - (p->to - t) / long_;
        if (p->from == -DBL_MAX) at = 0.5 + 0.5 * clamp01(1. - (p->to - t) / (0.25 * s->cycle));
        double next = k + 1 < prints.n ? lifted(p, p + 1, s->long_) : 0., last = k ? lifted(p - 1, p, s->long_) : 1.;
        double tip = s->way.back ? tread_tip(s, 1. - clamp01(at), p->push * next, p->strike * last) : tread_tip(s, clamp01(at), p->strike * last, p->push * next);
        return (Put){rolled(l, p, tip, flat), tip, 0., p->yaw, p->tilt};
    }
    const Print *n = p + 1;
    double x = clamp01((t - p->to) / (n->from - p->to));
    if (!flat) { Over none = {0}; return over_at(k < ways.n ? &ways.p[k] : &none, s, l, p, n, x); }
    double much = lifted(p, n, s->long_), push = p->push * much, strike = n->strike * much;
    Flown w = flown(s, l, p, n, much, x);
    // It comes round as it goes over.
    V3 q = lerp(rolled(l, p, push, flat), rolled(l, n, strike, flat), w.gone);
    q.c[2] = sole_clear(&l->sole, w.tip, w.with) + w.high;
    if (l->air.is) q = add(q, quat_turn(yaw_(p->yaw + (n->yaw - p->yaw) * x), v3(tread_round(l, s->long_, x) * (float)much, 0.f, 0.f)));
    return (Put){q, w.tip, w.with, p->yaw + (n->yaw - p->yaw) * soft01(x), STILL};
}

// ---- all that is known of the clip at any moment of it
typedef struct { double t, high; } Stood;
LIST(Stood, Stoods);
typedef struct {
    const RWalk *w;
    const TurnPlan *plan;
    const Land *ground;
    double long_, cycle, begin, end, whole, ramp, dt, before, zero, turns, scale;
    bool starts, stops, on_spot, flat, falls;
    Reals far, brakes;
    size_t count;
    Line line;
    Stoods stood;
} Going;
typedef double (*Told)(const Going *g, double t);

/// How fast it goes at a moment, as a share of its speed.
static double pace_at(const Going *g, double t) {
    if (g->on_spot) return 0.;
    double a = g->starts ? soft01(clamp01(t / g->ramp)) : 1., b = g->stops ? soft01(clamp01((g->end - t) / g->ramp)) : 1.;
    return least(a, b);
}
/// How far it is by then: the pace added up, on past both ends.
static double read_far(const Going *g, double t) {
    double x = within((t + g->before) / g->dt, 0., (double)g->count);
    size_t i = place(floor(x));
    if (i > g->count - 1) i = g->count - 1;
    return AT(g->far, i) + (AT(g->far, i + 1) - AT(g->far, i)) * (x - (double)i);
}
static double gone_at(const Going *g, double t) { return read_far(g, t) - g->zero; }
static Mark place_at(const Going *g, double t) {
    if (g->on_spot) return (Mark){{{0., 0.}}, g->turns * soft01(clamp01((t - 0.06 * g->cycle) / (g->end - 0.06 * g->cycle)))};
    Mark p = line_get(&g->line, gone_at(g, t) * g->scale);
    if (g->w->way == 0.) return p;
    // Sideways and back it faces as it did, and only goes there.
    double a = dto_radians(g->w->way), s = sin(a), c = cos(a);
    return (Mark){{{p.at.c[0] * c - p.at.c[1] * s, p.at.c[0] * s + p.at.c[1] * c}}, p.way};
}
static double way_at(const Going *g, double t) { return place_at(g, t).way; }
static Trs flat_root(const Going *g, double t) { Mark p = place_at(g, t); return (Trs){v3((float)p.at.c[0], (float)p.at.c[1], 0.f), yaw_(p.way), v3(1.f, 1.f, 1.f)}; }
/// How high the ground is under a body on its way from foot to foot.
static double level_once(const Going *g, double t) {
    size_t k = 0;
    while (k < g->stood.n && !(g->stood.p[k].t > t)) k++;
    if (k == g->stood.n) return k ? g->stood.p[k - 1].high : 0.;
    if (k == 0) return g->stood.p[0].high;
    Stood a = g->stood.p[k - 1], b = g->stood.p[k];
    return a.high + (b.high - a.high) * soft01(clamp01((t - a.t) / most(b.t - a.t, 1e-6)));
}
static double level_at(const Going *g, double t) {
    if (!g->stood.n) return 0.;
    double sum = -0.;
    for (int k = -4; k <= 4; k++) sum += level_once(g, t + (double)k / 4. * 0.16 * g->cycle);
    return sum / 9.;
}
static Trs root_at(const Going *g, double t) {
    Trs r = flat_root(g, t);
    if (g->flat) return r;
    if (g->ground->scene) r.t.c[2] = (float)level_at(g, t);
    else r.t = quat_turn(g->ground->tilt, r.t);
    return r;
}
/// How steep it goes up just now, in degrees.
static double steep_at(const Going *g, double t) {
    if (g->flat || g->on_spot) return 0.;
    if (!g->ground->scene) return ground_grade(&(RWalk){.way = dto_degrees(way_at(g, t)) + g->w->way, .slope = g->w->slope});
    double d = 0.3 * g->cycle;
    return within(dto_degrees(atan((level_at(g, t + d) - level_at(g, t - d)) / most(gone_at(g, t + d) - gone_at(g, t - d), 0.15 * g->long_))), -35., 35.);
}
/// Getting going its weight is ahead of its feet, stopping it is behind them; there it swings past the middle and back before it is still.
static double hold_at(const Going *g, double t, double much, double top) {
    double x = clamp01(t / g->ramp);
    return top * tanh(0.65 * g->w->speed * much * 6. * x * (1. - x) / g->ramp / 9.81 / top);
}
/// How far it leans ahead for that, in radians.
static double braced_at(const Going *g, double t) {
    if (!g->falls) return 0.;
    double a = g->starts ? hold_at(g, t + 0.05 * g->cycle, 1., 0.38) * soft01(clamp01((t - g->begin) / (0.15 * g->cycle))) : 0.;
    size_t i = place(most((t - g->end + g->ramp) / 0.005, 0.));
    return a - (i < g->brakes.n ? g->brakes.p[i] : 0.);
}
static double turning_at(const Going *g, double t) { return (way_at(g, t + 0.02) - way_at(g, t - 0.02)) / 0.04; }
static double smoothed(const Going *g, Told of, double t, double wide) {
    double sum = -0.;
    for (int k = -6; k <= 6; k++) sum += of(g, t + (double)k / 6. * wide);
    return sum / 13.;
}
/// How near a moment is to one it stands at, as the pose it was given: 1 at it.
static double near_by(const Going *g, double by) { return 1. - soft01(clamp01(by / (0.25 * g->cycle))); }
static double still_at(const Going *g, double t) { return most(g->starts ? near_by(g, t - g->begin) : 0., g->stops ? near_by(g, g->whole - t) : 0.); }

// ---- where each foot stands
/// Where a foot of a pose is, put where the root is then: its place on the ground and how it is turned.
static Mark set_down(const Trs *root, Pose g, Pose rest, size_t ankle, double turned) {
    V3 q = trs_point(root, AT(g, ankle).t);
    double own = 2. * asin((double)quat_yaw(quat_mul(AT(g, ankle).r, quat_inv(AT(rest, ankle).r))).c[2]);
    return (Mark){{{(double)q.c[0], (double)q.c[1]}}, own + turned};
}
static Prints put_down(Mem *m, const Going *g, const WalkSteps *s, const Leg *l, Pose rest, const Pose poses[2]) {
    size_t ankle = l->limb[2];
    double stands = s->stand * g->cycle, cycle = g->cycle;
    Prints out = {0};
    for (int64_t k = -2; k < (int64_t)ceil(steps_of(g->w)) + 3; k++) {
        double from = ((double)k + l->phase) * cycle, to = from + stands;
        bool first = g->starts && from <= 1e-6, last = g->stops && to >= g->end - 1e-6;
        // One that runs has a foot in the air just then: it stands till the start, and from the end.
        if (last) from = least(from, g->end);
        // Aside and back it takes its time to close up all the same.
        if (last && g->w->way != 0. && out.n && out.p[out.n - 1].to < DBL_MAX) from = most(from, least(out.p[out.n - 1].to + 0.32 * cycle, g->whole - 0.1 * cycle));
        if (first) to = most(to, 0.);
        double mid = (from + to) / 2., turned;
        V3 at;
        if (first || last) {
            double t = first ? g->begin : g->whole;
            Trs root = flat_root(g, t);
            Mark p = set_down(&root, poses[first ? 0 : 1], rest, ankle, way_at(g, t));
            at = v3((float)p.at.c[0], (float)p.at.c[1], 0.f);
            turned = p.way;
        } else if (!gait_ahead(&s->way)) {
            Mark p = place_at(g, mid);
            float much = (float)pace_at(g, mid), own = AT(rest, ankle).t.c[0];
            GaitWay way = {s->way.feet, s->way.hips * much, s->way.toes * much, s->way.back};
            V2 q = gait_place(&way, v3(own + (l->home.c[0] - own) * much, l->home.c[1], 0.f), 0.f, 0.f);
            at = add(v3((float)p.at.c[0], (float)p.at.c[1], 0.f), quat_turn(yaw_(p.way), v3(q.c[0], q.c[1], 0.f)));
            turned = p.way + dto_radians((double)way.toes) + (double)(l->toes * much);
        } else {
            // A leg before or behind the middle of the body goes the way its own part of it does. One that runs has it behind its hips by the
            // middle of its stand.
            Mark p = g->on_spot ? place_at(g, mid) : line_get(&g->line, gone_at(g, mid - s->behind * stands) * g->scale - (double)l->home.c[1]);
            float y = g->on_spot ? l->home.c[1] : 0.f, much = g->on_spot ? 0.f : (float)pace_at(g, mid), own = AT(rest, ankle).t.c[0], wide_ = own + (l->home.c[0] - own) * much;
            V3 q = quat_turn(yaw_(p.way), v3(wide_, y, 0.f));
            at = v3((float)p.at.c[0] + q.c[0], (float)p.at.c[1] + q.c[1], 0.f);
            turned = p.way + (double)(l->toes * much);
        }
        double hard[2] = {g->on_spot ? 0.3 : most(pace_at(g, from), 0.3), g->on_spot ? 0.3 : most(pace_at(g, to), 0.3)};
        PUSH(m, out, (Print){.at = at, .yaw = turned, .from = first ? -DBL_MAX : from, .to = last ? DBL_MAX : to, .strike = (s->way.back ? s->push : s->strike) * hard[0], .push = (s->way.back ? s->strike : s->push) * hard[1], .tilt = STILL, .due = {from, to}});
        if (last) break;
    }
    // Of stands before the first step only the last counts.
    size_t skip = 0;
    while (out.n - skip > 1 && out.p[skip + 1].from == -DBL_MAX) skip++;
    for (size_t i = 0; skip && i + skip < out.n; i++) out.p[i] = out.p[i + skip];
    out.n -= skip;
    return out;
}
/// Each put on what is there; when each foot is passed over, and how high it stands then: the body goes along between those.
static void put_on(Mem *m, Going *g, const WalkSteps *s, Prints *prints, double spare) {
    const Land *ground = g->ground;
    if (!prints) return;                                                    // no feet
    size_t legs = s->legs.n;
    LIST(V3s, V3Lists);
    typedef struct { size_t k, i; } Which;
    LIST(Which, Whiches);
    V3Lists under = {0};
    Whiches order = {0};
    for (size_t k = 0; k < legs; k++) { PUSH(m, under, sole_under(m, &s->legs.p[k].sole, 9)); for (size_t i = 0; i < prints[k].n; i++) PUSH(m, order, (Which){k, i}); }
    // In the order they are put down, each looked for near where the last one was.
    for (size_t i = 1; i < order.n; i++) {
        Which w = order.p[i];
        const Print *a = &prints[w.k].p[w.i];
        size_t at = i;
        for (; at > 0; at--) {
            const Print *b = &prints[order.p[at - 1].k].p[order.p[at - 1].i];
            if (!(b->from > a->from || (b->from == a->from && b->to > a->to))) break;
            order.p[at] = order.p[at - 1];
        }
        order.p[at] = w;
    }
    // Far enough past either end nothing need be there.
    float near = 0.f;
    if (ground->scene && !ground_high(ground, 0.f, 0.f, (float)s->long_, &near)) near = 0.f;
    for (size_t o = 0; o < order.n; o++) {
        Print *p = &prints[order.p[o].k].p[order.p[o].i], was = *p;
        bool goes = p->from > -DBL_MAX && p->to < DBL_MAX;
        Lay lay = ground_lay(m, ground, p->at, yaw_(p->yaw), under.p[order.p[o].k], near, (float)s->long_, goes);
        // One put further back leaves earlier, one further ahead lands later, as far as another foot is down by then.
        if (ground->scene && goes) {
            V3 way = quat_turn(yaw_(p->yaw), v3(0.f, -1.f, 0.f));
            double on = (double)dot(sub(lay.at, p->at), v3(way.c[0], way.c[1], 0.f)) / most(g->w->speed, 0.3);
            if (on < 0.) p->to += most(on, -spare);
            else p->from += least(on, spare);
        }
        p->at = lay.at;
        p->tilt = lay.tilt;
        near = lay.at.c[2];
        if (!ground->scene) continue;
        Stood now = {(most(was.from, g->begin - g->cycle) + least(was.to, g->whole + g->cycle)) / 2., (double)lay.at.c[2]};
        size_t at = g->stood.n;
        PUSH(m, g->stood, now);
        for (; at > 0 && g->stood.p[at - 1].t > now.t; at--) g->stood.p[at] = g->stood.p[at - 1];
        g->stood.p[at] = now;
    }
}

// ---- laid on a clip
static size_t round_of(int64_t i, size_t n, bool looped) { int64_t last = (int64_t)n - 1; return (size_t)(looped ? remi(i, last > 1 ? last : 1) : i < 0 ? 0 : i > last ? last : i); }
typedef struct { size_t past[2], own, more; } Edged;
static float near_edge(size_t i, size_t open, size_t more) { return open ? soft01f(clamp01f(leastf((float)i / (float)(more ? more : 1), 1.f))) : 1.f; }
/// The arms of the walk itself are off its body already: where it leads into that they are just as they are in there.
static float edge_much(const void *of, size_t side, size_t i) {
    const Edged *e = of;
    (void)side;
    size_t last = e->past[0] + e->own - 1;
    return near_edge(i > e->past[0] ? i - e->past[0] : 0, e->past[0], e->more) * near_edge(last > i ? last - i : 0, e->past[1], e->more);
}
static void pelvis_to(const Figure *f, Pose p, size_t j, Trs q) { member_global(f, p, j, &q); }
static float share_of(size_t k) { return 1.f / (float)(k ? k : 1); }
static Quat x_turn(float radians) { return quat_axis(XWAY, radians); }
static void turn_it(Quat *q, Quat by) { *q = quat_norm(quat_mul(by, *q)); }

static bool steps_laid(Mem *mem, Mem *m, const Figure *f, Clip *c, const TurnPlan *plan, const WalkHelp *help, const char **why) {
    const RWalk *w = plan->walk;
    Pose rest = rig_stands(m, f);
    double fps = (double)c->fps, cycles = steps_of(w), long_whole = (double)clip_length(c), cycle = long_whole / turning_beats(w);
    Going g = {.w = w, .plan = plan, .ground = plan->ground, .cycle = cycle, .starts = plan->start.n > 0, .stops = plan->stop.n > 0, .on_spot = w->speed <= 0., .scale = 1.};
    // The walk's own time: its first step is at zero, the clip begins a little before.
    g.begin = g.starts ? -LEAD_ * cycle : 0.;
    g.whole = long_whole + g.begin;
    bool on_spot = g.on_spot;
    double whole_ = g.whole, begin = g.begin;
    RWalk steady = *w;
    if (on_spot) steady.speed = 0.4;
    steady.cycles = 1;
    steady.travel = false;
    steady.turn = 0.;
    steady.path = (D2s){0};
    steady.start.is = steady.stop.is = false;
    WalkSteps s;
    if (!tread_steps(m, f, rest, &steady, cycle, help->near, &s, why)) return false;
    bool person = s.person;
    size_t legs = s.legs.n;
    // The foot on the side it turns to goes first.
    if (on_spot && plan->turn > 0.) for (size_t i = 0; i < legs; i++) s.legs.p[i].phase = fractd(s.legs.p[i].phase + 0.5);
    double shift = !on_spot && w->start.is && leads_left(w) ? 0.5 : 0.;
    for (size_t i = 0; shift > 0. && i < legs; i++) s.legs.p[i].phase = fractd(s.legs.p[i].phase + shift);
    // One cycle of the plain walk for how the body goes, frame by frame what the walk's own loop is: one leads into the other.
    size_t fine = place(round(cycle * fps));
    if (fine < 12) fine = 12;
    Clip stride = {.fps = (float)((double)fine / cycle), .looped = true, .frames = member_still(m, f, fine + 1)};
    if (!tread_lay(m, f, &stride, &steady, help, why)) return false;

    g.long_ = s.long_;
    g.end = cycles * cycle;
    g.ramp = 0.9 * cycle;
    g.dt = cycle / 400.;
    g.before = 2. * cycle;
    double end = g.end, after = whole_ + 2. * cycle;
    PUSH(m, g.far, 0.);
    g.count = place(most(ceil((after + g.before) / g.dt), 1.));
    for (size_t i = 0; i < g.count; i++) PUSH(m, g.far, g.far.p[i] + pace_at(&g, ((double)i + 0.5) * g.dt - g.before) * most(w->speed, 0.) * g.dt);
    g.zero = read_far(&g, begin);
    double total = gone_at(&g, whole_);
    g.turns = dto_radians(plan->turn);
    bool path = w->path.n > 0;
    if (path) {
        double far;
        if (!line_through(m, w->path, &g.line, &far, why)) return false;
        if (fabs(far - total) > far * 0.02 + 0.02) { *why = rig_words(m, "the path is %.2f m and the walk goes %.2f m in %.2f s: leave the clip's length out, or make it fit", far, total, whole_); return false; }
        double scale = (double)g.line.at.n * STEP_ / most(total, 1e-6);
        if (fabs(scale - 1.) < 0.03) g.scale = scale;
    } else if (on_spot || total < 1e-6) PUSH(m, g.line.at, (Mark){{{0., 0.}}, 0.});
    else if (c->looped || (!w->travel && !g.starts && !g.stops)) g.line = line_bent(m, total, g.turns / total, &(Bend){.turns = g.turns, .total = total});
    // It comes out of straight ahead and goes into it again, so that it follows and leads to a straight walk.
    else g.line = line_bent(m, total, 0., &(Bend){.turns = g.turns, .total = total, .eased = true});

    // Where each foot stands.
    Pose poses[2] = {{0}, {0}};
    if (g.starts) poses[0] = rig_where(m, f, plan->start);
    if (g.stops) poses[1] = rig_where(m, f, plan->stop);
    LIST(Prints, PrintLists);
    PrintLists prints = {0};
    for (size_t k = 0; k < legs; k++) PUSH(m, prints, put_down(m, &g, &s, &s.legs.p[k], rest, poses));
    double worst = 0.;
    for (size_t k = 0; k < legs; k++) for (size_t i = 0; i < prints.p[k].n; i++) {
        const Print *p = &prints.p[k].p[i];
        if (!(p->from > -DBL_MAX && p->to < DBL_MAX)) continue;
        worst = most(worst, dto_degrees(fabs(way_at(&g, within(p->to, -cycle, whole_ + cycle)) - way_at(&g, within(p->from, -cycle, whole_ + cycle)))));
    }
    if (worst > (on_spot ? 125. : 80.)) {
        *why = rig_words(m, "it turns %.0f degrees while a foot stands: go slower round it, turn less, or in more cycles%s", worst, on_spot ? "" : "; turn() turns on the spot");
        return false;
    }
    const Land *ground = plan->ground;
    bool scene = ground->scene, flat = ground_flat(ground);
    g.flat = flat;
    // How long two feet are down at once, but for a moment.
    double spare = most((s.stand - 0.53) * cycle, 0.);
    if (!flat) put_on(m, &g, &s, prints.p, spare);

    g.falls = person && !on_spot && w->speed > 0.;
    if (g.falls && g.stops) {
        double dt = 0.005, slow = sqrt(most(s.long_ / 0.95, 0.1)), stiff = TAUd / (0.66 * slow), damp = 0.34, x = 0., v = 0.;
        size_t many = place(ceil((whole_ - end + g.ramp) / dt)) + 1;
        for (size_t i = 0; i < many; i++) {
            // It feels it a little before it does it, and has the lean it went with to come out of.
            double t = end - g.ramp + (double)i * dt, to = hold_at(&g, end - t - 0.10 * slow, 1.12, 0.36);
            v += (stiff * stiff * (to - x) - 2. * damp * stiff * v) * dt;
            x += v * dt;
            PUSH(m, g.brakes, x * soft01(clamp01((whole_ - 0.05 * cycle - t) / (0.24 * slow))));
        }
    }

    // The body, frame by frame.
    Words names = moved_plains(m, f);
    size_t pelvis = moved_find(names, "pelvis");
    if (pelvis == NO_BONE) { *why = "walk() needs a pelvis"; return false; }
    Ats spine = {0}, head = {0};
    for (int i = 1; i <= 9; i++) { size_t j = moved_find(names, rig_words(m, "spine_%02d", i)); if (j != NO_BONE) PUSH(m, spine, j); }
    for (int i = 0; i < 2; i++) { size_t j = moved_find(names, i ? "head" : "neck_01"); if (j != NO_BONE) PUSH(m, head, j); }
    size_t chest = spine.n ? spine.p[spine.n - 1] : pelvis;
    V3 hip = AT(rest, pelvis).t;
    float back = mostf(hip.c[1] - AT(rest, chest).t.c[1], 0.f);
    // Where it leads into the walk itself it goes on a little, so that what is smoothed at its ends is as it is in there.
    Edged edge = {.own = c->frames.n, .more = place((double)(0.35f * c->fps))};
    size_t ends_in = place(0.9 * cycle * fps);
    if (ends_in < edge.more) edge.more = ends_in;
    for (int k = 0; k < 2; k++) if (!(k ? g.stops : g.starts) && person && !c->looped && !on_spot && !scene && c->frames.n > 1) edge.past[k] = edge.more;
    size_t n = edge.own + edge.past[0] + edge.past[1];
    double first = begin - (double)edge.past[0] / fps;
    Poses frames = member_still(m, f, n);
    // How each foot gets over what lies between where it stands and where it stands next.
    LIST(Overs, OverLists);
    OverLists ways = {0};
    for (size_t k = 0; k < legs; k++) {
        Overs o = {0};
        Prints p = prints.p[k];
        for (size_t i = 0; scene && i + 1 < p.n; i++) PUSH(m, o, over_what(&s, &s.legs.p[k], &p.p[i], &p.p[i + 1], ground));
        PUSH(m, ways, o);
    }
    // What it lifts high it lifts sooner and puts down later.
    for (size_t k = 0; k < legs; k++) for (size_t i = 0; i < ways.p[k].n; i++) {
        double more = spare * least((double)(ways.p[k].p[i].high / (0.25f * (float)s.long_)), 1.);
        Print *p = prints.p[k].p + i;
        if (p[0].from > -DBL_MAX) p[0].to = least(p[0].to, p[0].due[1] - more);
        if (p[1].to < DBL_MAX) p[1].from = most(p[1].from, p[1].due[0] + more);
    }
    LIST(Put, Puts);
    Puts put = {0};
    Pose pose = {0}, globe = {0};
    for (size_t i = 0; i < n; i++) {
        double t = first + (double)i / fps, much = on_spot ? 0. : smoothed(&g, pace_at, t, 0.1 * cycle);
        clip_at(m, &stride, (float)(remd(t / cycle + shift, 1.) * cycle), &pose);
        // Between standing and walking by how fast it goes.
        const Pose *near = (t < whole_ / 2. && g.starts) || !g.stops ? &plan->start : &plan->stop;
        if (on_spot) near = t < end / 2. ? &plan->start : &plan->stop;
        if (near->n) {
            if (on_spot && g.starts && g.stops) {
                float x = (float)soft01(clamp01((t - begin) / (end - begin)));
                for (size_t j = 0; j < pose.n; j++) pose.p[j] = trs_mix(&AT(plan->start, j), &AT(plan->stop, j), x);
            } else for (size_t j = 0; j < pose.n; j++) pose.p[j] = trs_mix(&AT(*near, j), &pose.p[j], (float)much);
        }
        Trs now = root_at(&g, t);
        double here = way_at(&g, t), speed = most(w->speed, 0.) * much, lean = atan(speed * smoothed(&g, turning_at, t, 0.15) / 9.81);
        double ahead = within(smoothed(&g, way_at, t + 0.4, 0.1) - here, -0.6, 0.6);
        // Turning on the spot it begins just as it stood.
        if (on_spot) ahead *= 1. - still_at(&g, t);
        // A body that starts, stops or turns on the spot is over the foot that stays before the other leaves.
        double over = -0.;
        for (size_t k = 0; person && k < legs; k++) {
            double air = 0.;
            Prints p = prints.p[k];
            for (size_t q = 0; q + 1 < p.n; q++) {
                double a = p.p[q].to, b = p.p[q + 1].from, e = 0.13 * cycle, d = q == 0 && g.starts ? 0.3 * cycle : 0.13 * cycle;
                air = most(air, soft01(clamp01((t - a + d) / d)) * soft01(clamp01((b + e - t) / e)) * lifted(&p.p[q], &p.p[q + 1], s.long_));
            }
            over += -air * (double)AT(rest, s.legs.p[k].limb[2]).t.c[0];
        }
        over = over * 0.45 * (1. - much) * (1. - still_at(&g, t));
        Trs q = member_at(f, pose, pelvis);
        double brace = braced_at(&g, t);
        // Over the way it goes.
        V3 over_way = w->way == 0. ? XWAY : quat_turn(yaw_(dto_radians(w->way)), XWAY), back_way = w->way == 0. ? v3(0.f, -1.f, 0.f) : quat_turn(yaw_(dto_radians(w->way)), v3(0.f, -1.f, 0.f));
        #define BRACE(a) quat_axis(over_way, a)
        turn_it(&q.r, BRACE((float)brace * 0.4f));
        // Its hips go that way too, and its knees give when it has to be held: no deeper than the leg that trails can follow.
        q.t = add(q.t, add(mul(back_way, (float)(sin(brace) * 0.28) * hip.c[2]), v3(0.f, 0.f, (float)-least(sin(most(-brace, 0.)) * 0.24, 0.045) * hip.c[2])));
        double bends = person || on_spot ? 0. : turning_at(&g, t) / most(speed, 0.1);
        q.r = quat_norm(quat_mul(quat_axis(YWAY, (float)lean * 0.85f), quat_mul(yaw_(-bends * (double)hip.c[1]), q.r)));
        q.t = add(q.t, v3((float)(sin(lean) * (double)hip.c[2] + over + bends * (double)(hip.c[1] * hip.c[1]) / 2.), 0.f, (float)-((1. - cos(lean)) * (double)hip.c[2])));
        pelvis_to(f, pose, pelvis, q);
        float each = share_of(spine.n), top = share_of(head.n);
        for (size_t k = 0; k < spine.n; k++) {
            // The back bends round the curve, straightens a little out of the lean, and leads the turn.
            float a = (float)(person ? ahead * 0.3 : bends * (double)back);
            Quat turned = quat_mul(quat_axis(ZWAY, a * each), quat_axis(YWAY, -(float)lean * 0.2f * each));
            member_give(rest, pose, spine.p[k], quat_mul(BRACE((float)brace * 0.6f * each), turned));
        }
        for (size_t k = 0; k < head.n; k++) {
            // Its eyes stay on where it goes.
            Quat turned = quat_mul(quat_axis(ZWAY, (float)ahead * 0.45f * top), quat_axis(YWAY, -(float)lean * 0.5f * top));
            member_give(rest, pose, head.p[k], quat_mul(BRACE(-(float)brace * 0.65f * top), turned));
        }
        #undef BRACE
        // Up a hill it is bent into it from the hips, and its hips are behind its feet; down it, it stays upright.
        double hill = steep_at(&g, t) * much;
        if (hill != 0.) {
            double told = scene ? hill : hill - ground_grade(w);
            float bent = (float)(told > 0. ? 0.8 * told : 0.28 * told);
            q = member_at(f, pose, pelvis);
            turn_it(&q.r, x_turn(to_radians(bent * 0.3f)));
            if (scene) q.t = add(q.t, v3(0.f, (float)(0.0016 * most(hill, 0.) * s.long_), 0.f));
            pelvis_to(f, pose, pelvis, q);
            for (size_t k = 0; k < spine.n; k++) member_give(rest, pose, spine.p[k], x_turn(to_radians(bent * 0.7f * each)));
            for (size_t k = 0; k < head.n; k++) member_give(rest, pose, head.p[k], x_turn(to_radians(-bent * 0.6f * top)));
        }
        copy(frames.p[i].p, pose.p, pose.n * sizeof(Trs));
        // The feet as they are on the ground, seen from the root.
        Quat turned = quat_inv(now.r);
        for (size_t k = 0; k < legs; k++) {
            Put p = foot_at(&s, &s.legs.p[k], prints.p[k], t, ground, ways.p[k]);
            p.at = quat_turn(turned, sub(p.at, now.t));
            p.yaw = p.yaw - here;
            p.tilt = flat ? STILL : quat_norm(quat_mul(turned, quat_mul(p.tilt, now.r)));
            PUSH(m, put, p);
        }
    }

    // The legs, the hips as low as they need to be.
    Floats lacks = {0}, peak = {0}, down = {0};
    for (size_t i = 0; i < n; i++) {
        rig_globals(m, &f->joints, frames.p[i], &globe);
        double t = first + (double)i / fps;
        float lack = 0.f;
        for (size_t k = 0; k < legs; k++) {
            const Leg *l = &s.legs.p[k];
            V3 to = AT(put, i * legs + k).at, top = AT(globe, l->limb[0]).t;
            // Steps leave the knees a little bent; standing they are as straight as they were.
            Pose own = poses[t > whole_ / 2.];
            float straight = own.n ? mostf(len(sub(AT(own, l->limb[0]).t, AT(own, l->limb[2]).t)) / l->long_, 0.996f) : 0.996f;
            float far = l->long_ * (0.996f + (straight - 0.996f) * (float)still_at(&g, t)), across = hypotf(top.c[0] - to.c[0], top.c[1] - to.c[1]);
            if (across >= far) {
                *why = rig_words(m, "steps of %.2f m are too long for legs of %.2f m at %.2f s: walk slower, or in more cycles", (double)across, (double)l->long_, (double)((float)i / c->fps));
                return false;
            }
            lack = mostf(lack, top.c[2] - to.c[2] - sqrtf(far * far - across * across));
        }
        PUSH(m, lacks, lack);
    }
    // Eased over less and less toward a pose it stands in, which stays as it is.
    int64_t wide0 = whole(round(fps * cycle * 0.12));
    if (wide0 < 1) wide0 = 1;
    for (int pass = 0; pass < 2; pass++) for (size_t i = 0; i < n; i++) {
        int64_t at = (int64_t)i, r = wide0, to = (int64_t)n - 1 - at;
        if (g.starts && at < r) r = at;
        if (g.stops && to < r) r = to;
        if (pass == 0) { float top = 0.f; for (int64_t k = -r; k <= r; k++) top = mostf(top, AT(lacks, round_of(at + k, n, c->looped))); PUSH(m, peak, top); continue; }
        r /= 2;
        float sum = -0.f;
        for (int64_t k = -r; k <= r; k++) sum += AT(peak, round_of(at + k, n, c->looped));
        PUSH(m, down, sum / (float)(2 * r + 1));
    }
    for (size_t i = 0; i < n; i++) {
        Pose p = frames.p[i];
        double t = first + (double)i / fps, still = still_at(&g, t);
        Trs to = member_at(f, p, pelvis);
        to.t = add(to.t, v3(0.f, 0.f, -down.p[i]));
        pelvis_to(f, p, pelvis, to);
        for (size_t k = 0; k < legs; k++) {
            const Leg *l = &s.legs.p[k];
            Put q = put.p[i * legs + k];
            V3 up = member_at(f, p, l->limb[0]).t;
            // The knee points between the way the hips face and the way the foot does.
            V3 out = quat_turn(yaw_(gait_ahead(&s.way) ? q.yaw * 0.5 : q.yaw), v3(0.f, member_knee_back(l->limb, rest) ? 9.f : -9.f, 0.f));
            Pose own = poses[t > whole_ / 2.];
            // One that stands on its toes, as in a crouch, goes back onto them.
            const bool toes = flat && own.n && still > 0. && AT(own, l->limb[2]).t.c[2] - q.at.c[2] > 0.01f * s.long_;
            if (toes) q.at = lerp(q.at, AT(own, l->limb[2]).t, (float)still);
            if (own.n) {
                // Standing, just where the pose has it.
                V3 a = AT(own, l->limb[0]).t, mid = AT(own, l->limb[1]).t, along = unit(sub(AT(own, l->limb[2]).t, a)), off = sub(sub(mid, a), mul(along, dot(sub(mid, a), along)));
                if (len(off) > 1e-4f) out = lerp(out, mul(unit(off), 9.f), (float)still);
            }
            V3 pole = add(up, out);
            Quat was[3];
            for (int j = 0; j < 3; j++) was[j] = AT(p, l->limb[j]).r;
            member_bend(f, p, l->limb, q.at, &pole, 1.f, 0.f);
            // A solved knee is never quite straight; one that stands may be.
            float keep = (float)soft01(clamp01((still - 0.85) / 0.15));
            if (keep > 0.f && flat) for (int j = 0; j < 3; j++) { Quat *r = &AT(p, l->limb[j]).r; *r = quat_slerp(*r, was[j], keep); }
            for (int toe = 0; toe < (l->toe != NO_BONE ? 2 : 1); toe++) {
                size_t j = toe ? l->toe : l->limb[2];
                Quat tipped = quat_mul(yaw_(q.yaw), turn_by(XWAY, (float)(toe && q.tip > 0. ? q.tip * q.with : q.tip)));
                if (!flat) tipped = quat_mul(q.tilt, tipped);
                member_turned(f, p, j, quat_mul(tipped, AT(rest, j).r), 1.f);
                if (toes) member_turned(f, p, j, AT(own, j).r, (float)still);
            }
        }
        if (w->travel || on_spot || g.starts || g.stops || path) { Trs r = root_at(&g, t); AT(p, 0) = trs_then(&r, &f->joints.p[0].rest); }
    }
    if (person) {
        bool both = false;
        for (size_t i = 0; i < f->holds.n; i++) both |= f->holds.p[i]->has_on && f->holds.p[i]->follows;
        clear_hands(m, f, frames, c->fps, c->looped, (bool[2]){both, both}, true, (MuchAsk){&edge, edge_much}, help->threads);
    }
    for (size_t i = 0; i < edge.own; i++) copy(c->frames.p[i].p, frames.p[edge.past[0] + i].p, f->joints.n * sizeof(Trs));
    // Out of the midst of a walk: how fast a leg came to its first frame is no jump.
    if (edge.past[0]) c->before = member_copy(mem, frames.p[edge.past[0] - 1]);
    Trs at[2] = {root_at(&g, begin), root_at(&g, whole_)};
    if (!flat) {
        V3 goes = w->travel || g.starts || g.stops || path ? v3(0.f, 0.f, 0.f) : sub(at[1].t, at[0].t);
        c->roam = (Roamed){.under = scene ? UNDER_SCENE : UNDER_SLOPE, .goes = goes};
        if (!scene) for (int k = 0; k < 2; k++) c->roam.slope[k] = (float)w->slope.c[k];
        c->roam.has_stands = goes.c[0] == 0.f && goes.c[1] == 0.f && goes.c[2] == 0.f && !c->looped;
        if (c->roam.has_stands) c->roam.stands = at[1].t.c[2];
    }
    double headed = way_at(&g, whole_) - way_at(&g, begin);
    JsonPairs did = {0};
    member_tell(mem, &did, "turned", member_real(mem, limb_near(dto_degrees(headed), 10.)));
    member_tell(mem, &did, "goes", member_real(mem, limb_near(total, 100.)));
    member_tell(mem, &did, "cycle_s", member_real(mem, limb_near(cycle, 1000.)));
    if (fabs(headed) > 0.02 && total > 0.01) {
        double tight = 0.;
        for (int i = 0; i <= 60; i++) { double at_ = total * (double)i / 60.; tight = most(tight, fabs(line_get(&g.line, at_ + 0.05).way - line_get(&g.line, at_ - 0.05).way) / 0.1); }
        member_tell(mem, &did, "tightest_m", member_real(mem, limb_near(1. / most(tight, 1e-6), 100.)));
        member_tell(mem, &did, "lean", member_real(mem, limb_near(dto_degrees(atan(w->speed * w->speed * tight / 9.81)), 10.)));
    }
    member_did(mem, c, "steps", limb_object(did));
    return true;
}
bool turning_go(Mem *mem, const Figure *f, Clip *c, const TurnPlan *plan, const WalkHelp *help, const char **why) {
    Mem own;
    mem_open(&own);
    const char *said = NULL;
    bool ok = steps_laid(mem, &own, f, c, plan, help, &said);
    if (!ok) *why = rig_words(mem, "%s", said);
    mem_close(&own);
    return ok;
}

// ---- the way it faces, given to the root or taken out
static double yaw_of(Quat q) { q = quat_yaw(q); return 2. * atan2((double)q.c[2], (double)q.c[3]); }
static double faces(Pose g, Pose rest, size_t pelvis, size_t chest) {
    Quat a = quat_yaw(quat_mul(AT(g, pelvis).r, quat_inv(AT(rest, pelvis).r))), b = quat_yaw(quat_mul(AT(g, chest).r, quat_inv(AT(rest, chest).r))), q = quat_slerp(a, b, 0.5f);
    return 2. * atan2((double)q.c[2], (double)q.c[3]);
}
bool turning_heading(Mem *mem, const Figure *f, Clip *c, bool take_out, const char **why) {
    (void)mem;
    Mem own, *m = &own;
    mem_open(m);
    Words names = moved_plains(m, f);
    size_t pelvis = moved_find(names, "pelvis"), n = c->frames.n;
    if (pelvis == NO_BONE || f->joints.p[pelvis].parent == NO_BONE) { mem_close(m); *why = "turn=True needs a pelvis under a root"; return false; }
    Pose rest = rig_stands(m, f), local = {0};
    Poses g = {0};
    for (size_t i = 0; i < n; i++) PUSH(m, g, rig_where(m, f, c->frames.p[i]));
    // Which way the trunk faces: hips and chest together, so that a twist of either is not a turn.
    size_t chest = pelvis;
    for (size_t j = 0; j < names.n; j++) if (starts_with(names.p[j], "spine_")) chest = j;
    // `own_`: how far the root has turned already (turn(), a walk that turns): only what the trunk does beside that is left to give.
    Reals way = {0}, own_ = {0};
    for (size_t i = 0; i < n; i++) {
        double a = faces(g.p[i], rest, pelvis, chest), last = i ? way.p[i - 1] : a, b = yaw_of(quat_mul(AT(g.p[i], 0).r, quat_inv(AT(rest, 0).r))), was = i ? own_.p[i - 1] : 0.;
        PUSH(m, way, last + remd(a - last + PId, TAUd) - PId);
        PUSH(m, own_, was + remd(b - (i ? yaw_of(quat_mul(AT(g.p[i - 1], 0).r, quat_inv(AT(rest, 0).r))) : b) + PId, TAUd) - PId);
    }
    bool turns = false;
    for (size_t i = 0; i < n; i++) turns |= fabs(own_.p[i]) > 1e-4;
    for (size_t i = 0; i < n; i++) if (turns) way.p[i] -= own_.p[i]; else own_.p[i] = 0.;
    double from = n ? way.p[0] : 0.;
    for (size_t i = 0; i < n; i++) way.p[i] = way.p[i] - from;
    if (c->looped && n) {
        double all = way.p[n - 1];
        for (size_t i = 0; i < n; i++) way.p[i] = all * (double)i / (double)(n > 1 ? n - 1 : 1);
    } else {
        V3s v = {0};
        for (size_t i = 0; i < n; i++) PUSH(m, v, v3((float)way.p[i], 0.f, 0.f));
        v = sole_eased(m, v, place((double)roundf(c->fps * 0.2f)));
        // A root that turns by itself ends just where it was meant to, if the trunk stands as good as straight on it: there another clip goes on.
        const bool still = turns && n && fabs(way.p[n - 1]) < 0.2;
        const double at = still ? -(double)v.p[0].c[0] : 0., off = still ? -(double)v.p[n - 1].c[0] : 0.;
        for (size_t i = 0; i < n; i++) way.p[i] = (double)v.p[i].c[0] + (still ? at + (off - at) * (double)i / (double)(n > 1 ? n - 1 : 1) : 0.);
    }
    for (size_t i = 0; i < n; i++) {
        Pose now = g.p[i], p = c->frames.p[i];
        Quat q = yaw_(way.p[i]), back = quat_inv(turns ? yaw_(way.p[i] + own_.p[i]) : q);
        V3 about = AT(now, 0).t;
        // The whole body turned back about its root.
        if (take_out) for (size_t j = 1; j < now.n; j++) now.p[j] = (Trs){add(about, quat_turn(back, sub(now.p[j].t, about))), quat_norm(quat_mul(back, now.p[j].r)), now.p[j].s};
        else now.p[0].r = quat_norm(quat_mul(q, now.p[0].r));
        if (take_out && turns) now.p[0].r = quat_norm(quat_mul(quat_inv(yaw_(own_.p[i])), now.p[0].r));
        rig_locals(m, &f->joints, now, &local);
        for (size_t j = 0; j < now.n; j++) if (j == 0 || f->joints.p[j].parent == 0) p.p[j] = local.p[j];
    }
    mem_close(m);
    return true;
}

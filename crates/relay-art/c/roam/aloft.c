#include "roam/aloft.h"

// A body that is not on a floor, moment by moment: its limbs told round their own joints or held to a place, or going from one hold to the next.
// Where a limb would not reach what it holds the hips give way, softly, over the frames round it.

double airborne_ease(double x) { x = clamp01(x); return x * x * x * (x * (6. * x - 15.) + 10.); }
static inline float ease(double x) { return (float)airborne_ease(x); }
static inline float square(float x) { return x * x; }
Quat airborne_turned(const float v[3]) { return quat_norm(quat_mul(turn_by(ZWAY, v[1]), quat_mul(turn_by(YWAY, v[2]), turn_by(XWAY, v[0])))); }
/// The turn that takes one way to another and what is across it along.
Quat airborne_framed(V3 d0, V3 l0, V3 d, V3 l) {
    d0 = unit(d0);
    d = unit(d);
    Quat q = quat_between(d0, d);
    V3 u = flat_on(quat_turn(q, l0), d), v = flat_on(l, d);
    if (len(u) < 1e-4f || len(v) < 1e-4f) return q;
    u = unit(u);
    v = unit(v);
    return quat_norm(quat_mul(quat_axis(d, atan2f(dot(cross(u, v), d), dot(u, v))), q));
}
V3 airborne_across(V3 v, V3 along) {
    V3 s = flat_on(v, along);
    if (len(s) < 1e-4f) return unit(flat_on(fabsf(along.c[0]) < 0.9f ? XWAY : ZWAY, along));
    return unit(s);
}
void airborne_put(Mem *m, Keys *k, double t, const float *v, size_t wide, REase e) {
    size_t i = 0;
    for (size_t j = 0; j < k->n; j++) i += k->p[j].t < t - 1e-6;
    Key key = {.t = t, .ease = e};
    memcpy(key.c, v, (wide < 7 ? wide : 7) * sizeof *v);
    if (i < k->n && fabs(k->p[i].t - t) <= 1e-6) { k->p[i] = key; return; }
    PUSH(m, *k, key);
    for (size_t j = k->n - 1; j > i; j--) k->p[j] = k->p[j - 1];
    k->p[i] = key;
}

// ---- one stand of a foot
static V3 tipped(const Foothold *s, const Doll *d, int k, float tip) {
    V2 r;
    if (s->has_edge) {
        float high = sole_roll(&d->soles[k], 0.).c[1], a = to_radians(tip), si = sinf(a), c = cosf(a);
        r = (V2){{s->edge * (c - 1.f) - high * si, s->edge * si + high * c}};
    } else r = sole_roll(&d->soles[k], (double)tip);
    return add(add(s->at, quat_turn(turn_by(ZWAY, s->yaw), v3(0.f, r.c[0], 0.f))), v3(0.f, 0.f, r.c[1]));
}
static Quat foot_turned(const Foothold *s, float tip) { return quat_norm(quat_mul(turn_by(ZWAY, s->yaw), turn_by(XWAY, tip))); }
static V3 knee_of(const Foothold *s, int k) { return quat_turn(turn_by(ZWAY, s->yaw + 5.f * SIDE_OF(k)), v3(0.f, -1.f, 0.f)); }
Trs foothold_flat(const Foothold *s, const Doll *d, int k) { return (Trs){tipped(s, d, k, 0.f), foot_turned(s, 0.f), {{1.f, 1.f, 1.f}}}; }
static Cling stood(const Foothold *s, const Doll *d, int k, double t) {
    double p = clamp01((t - s->from) / most(s->to - s->from, 1e-6)), land = least(0.13 * d->slow / most(s->to - s->from, 0.2), 0.25);
    float tip = p < land ? s->strike * (float)(1. - airborne_ease(p / land)) : p > s->heel ? s->push * (float)airborne_ease((p - s->heel) / (1. - s->heel) * 0.5) * 2.f : 0.f;
    Cling h = cling_new(s->from, s->to, (Trs){tipped(s, d, k, tip), foot_turned(s, tip), {{1.f, 1.f, 1.f}}}, knee_of(s, k));
    h.bent = s->has_edge ? 0.f : mostf(tip, 0.f);
    return h;
}
/// On its way to the next, `x` of the time gone.
static Cling stepped(const Foothold *s, const Doll *d, int k, const Foothold *n, double x) {
    const Sole *sole = &d->soles[k];
    float y = ease(x), x_ = (float)x;
    // It hangs in between, and is ready for the ground before it is there.
    Key hangs[4] = {{.t = 0., .ease = EASE_SMOOTH, .c = {s->push}}, {.t = 0.5, .ease = EASE_SMOOTH, .c = {s->hang}}, {.t = 0.9, .ease = EASE_SMOOTH, .c = {n->strike}}, {.t = 1., .ease = EASE_SMOOTH, .c = {n->strike}}};
    float tip = limb_along1((Keys){hangs, 4, 4}, x, -1.);
    V3 a = tipped(s, d, k, s->push), b = tipped(n, d, k, n->strike);
    float rise = b.c[2] - a.c[2], left = 1.f - x_;
    // Up first where it goes up, down last where it goes down.
    float up = rise > 0.f ? 1.f - left * left * left : x_ * x_ * x_;
    up = y + (up - y) * leastf(fabsf(rise) / (0.12f * d->size), 1.f);
    float hump = mostf(sinf(PIf * x_), 0.f), low = sole_clear(sole, (double)tip, 0.);
    float flat = sole_clear(sole, (double)s->push, 0.) * (1.f - y) + sole_clear(sole, (double)n->strike, 0.) * y;
    float z = a.c[2] + rise * up + s->lift * 4.55f * powf(x_, 1.2f - 0.4f * clamp01f(rise / (0.10f * d->size))) * (1.f - x_) + s->clear * powf(hump, 0.6f) + (low - flat) * hump;
    // Off a stair's edge it draws back before it goes on.
    float steep = clamp01f(rise / (0.10f * d->size)) * (s->push > 44.f ? 0.4f : 1.f);
    // Onto one it is over its place first and then comes down: else it skims the tread.
    if (steep > 0.f) y = ease(x * (1. + 0.16 * (double)leastf(steep, 1.f)));
    V3 at = lerp(a, b, powf(y, 1.f + 0.5f * steep) - 0.055f * steep * square(sinf(PIf * leastf(x_ / 0.5f, 1.f))));
    at.c[2] = z;
    Quat q = quat_norm(quat_mul(quat_slerp(turn_by(ZWAY, s->yaw), turn_by(ZWAY, n->yaw), y), turn_by(XWAY, tip)));
    // Its toes are bent back by then as the floor will have them.
    float bent = mostf(s->has_edge ? 0.f : mostf(s->push, 0.f) * (1.f - ease(x / 0.35)), n->has_edge ? 0.f : mostf(n->strike, 0.f) * ease((x - 0.7) / 0.3));
    Cling h = cling_new(s->to, n->from, (Trs){at, q, {{1.f, 1.f, 1.f}}}, unit(lerp(knee_of(s, k), knee_of(n, k), y)));
    h.bent = bent;
    return h;
}

// ---- a performance at one moment
/// It and all that its limbs hold, those before and after of what goes round too.
typedef struct { const Feat *p; const Doll *d; const Hand *const *hands; Clings all[4]; Footholds stands[2]; unsigned threads; double fps; } Played;
Clings airborne_held(Mem *m, const Feat *p, int limb) {
    Clings o = {0}, h = p->holds[limb];
    for (int n = p->round ? -1 : 0; n <= (p->round ? 1 : 0); n++)
        for (size_t i = 0; i < h.n; i++) {
            Cling x = h.p[i];
            if (p->round) { double by = (double)n * p->seconds; x.from += by; x.to += by; x.at.t = add(x.at.t, mul(p->goes, (float)n)); }
            PUSH(m, o, x);
        }
    return o;
}
static Footholds all_stands(Mem *m, const Feat *p, int k) {
    Footholds o = {0}, h = p->steps[k];
    for (int n = p->round ? -1 : 0; n <= (p->round ? 1 : 0); n++)
        for (size_t i = 0; i < h.n; i++) {
            Foothold x = h.p[i];
            if (p->round) { double by = (double)n * p->seconds; x.from += by; x.to += by; x.at = add(x.at, mul(p->goes, (float)n)); }
            PUSH(m, o, x);
        }
    return o;
}
static Played played(Mem *m, const Feat *p, const Doll *d, const Hand *const *hands, unsigned threads) {
    Played o = {.p = p, .d = d, .hands = hands, .threads = threads};
    for (int l = 0; l < 4; l++) o.all[l] = airborne_held(m, p, l);
    for (int k = 0; k < 2; k++) o.stands[k] = all_stands(m, p, k);
    return o;
}
static void told(const Feat *p, Keys k, double t, float *out, size_t wide) { if (k.n) member_along(k, wide, t, p->round ? p->seconds : -1., out); }
/// The same of a place, which a loop moves on.
static V3 place_at(Mem *m, const Feat *p, Keys k, double t) {
    if (!k.n) return v3(0.f, 0.f, 0.f);
    if (!p->round) return limb_along3(k, t, -1.);
#define GONE(t) mul(p->goes, (float)((t) / p->seconds))
    Keys own = {0};
    SIZED(m, own, k.n);
    for (size_t i = 0; i < k.n; i++) {
        V3 v = sub(v3(k.p[i].c[0], k.p[i].c[1], k.p[i].c[2]), GONE(k.p[i].t));
        own.p[i] = (Key){.t = k.p[i].t, .ease = k.p[i].ease, .c = {v.c[0], v.c[1], v.c[2]}};
    }
    return add(limb_along3(own, t, p->seconds), GONE(t));
}
/// What each limb is held to, and how much: 0 for not at all.
typedef struct { Cling h; float much; } Grips1;
static Grips1 by(const Cling *h, V3 over, double much) {
    Grips1 o = {*h, 0.f};
    if (!(much > 0.)) return o;
    o.h.at.t = add(h->at.t, mul(over, 1.f - (float)much));
    o.much = (float)much;
    o.h.over = over;
    return o;
}
static Grips1 onto(const Cling *h, double much) { return by(h, h->has_come ? h->come : h->over, much); }
static Grips1 left(const Cling *h, double much) { return by(h, h->has_off ? h->off : h->over, much); }
static float part(double x, double from, double to) { return ease((x - from) / (to - from)); }
/// Whether it is held at all, though it may be by nothing; Rust's `Some`.
static bool step_at(const Played *q, int k, double t, Grips1 *o) {
    Footholds all = q->stands[k];
    if (!all.n) return false;
    size_t i = 0;
    for (size_t j = 0; j < all.n; j++) if (all.p[j].from <= t + 1e-9) i = j;
    const Foothold *a = &all.p[i], *n = i + 1 < all.n ? a + 1 : NULL;
    if (t <= a->to) { *o = (Grips1){stood(a, q->d, k, t), 1.f}; return true; }
    if (a->has_free) {
        double near = a->free, off = 1. - airborne_ease((t - a->to) / near), on = n ? airborne_ease(1. - (n->from - t) / near) : 0.;
        if (off > on) *o = (Grips1){stood(a, q->d, k, a->to), (float)off};
        else if (n) *o = (Grips1){stood(n, q->d, k, n->from), (float)on};
        else return false;
        return o->much > 0.f;
    }
    *o = (Grips1){n ? stepped(a, q->d, k, n, (t - a->to) / most(n->from - a->to, 1e-6)) : stood(a, q->d, k, t), 1.f};
    return true;
}
/// Where a limb is held, and how much: all where it holds, and on its way from hold to hold.
static bool hold_at(const Played *q, int limb, double t, Grips1 *o) {
    if (limb > 1 && q->p->steps[limb - 2].n) return step_at(q, limb - 2, t, o);
    Clings all = q->all[limb];
    size_t k = NO_BONE;
    for (size_t j = 0; j < all.n; j++) if (all.p[j].from <= t + 1e-9) k = j;
    size_t nth = k == NO_BONE ? 0 : k + 1;
    const Cling *b = nth < all.n ? &all.p[nth] : NULL;
    double much;
    if (k == NO_BONE) { if (!b) return false; *o = onto(b, much = airborne_ease(1. - (b->from - t) / b->near)); return much > 0.; }
    const Cling *a = &all.p[k];
    if (t <= a->to) { *o = (Grips1){*a, 1.f}; return true; }
    if (!b) { *o = left(a, much = 1. - airborne_ease((t - a->to) / a->near)); return much > 0.; }
    double x = (t - a->to) / most(b->from - a->to, 1e-6);
    if (a->loose) {
        // Off it, round its own joint, and onto the next.
        double half = (b->from - a->to) * 0.5, off = 1. - airborne_ease((t - a->to) / least(a->near, half)), on = airborne_ease(1. - (b->from - t) / least(b->near, half));
        *o = off > on ? left(a, off) : onto(b, on);
        return (off > on ? off : on) > 0.;
    }
    float y = ease(x), arc = (float)sin(PId * x);
    V3 at;
    if (a->past > 0.f) {
        float up = part(x, 0.04, 0.66), in = part(x, 0.50, 0.96);
        V3 f = a->at.t, z = b->at.t;
        V3 to = v3(f.c[0] + (z.c[0] - f.c[0]) * y, f.c[1] + (z.c[1] - f.c[1]) * in, f.c[2] + (z.c[2] - f.c[2]) * up + a->past * part(x, 0.34, 0.64) * (1.f - part(x, 0.78, 1.)));
        at = add(to, mul(a->over, part(x, 0., 0.36) * (1.f - part(x, 0.50, 0.96))));
    } else at = add(lerp(a->at.t, b->at.t, y), mul(a->over, arc));
    Cling h = cling_new(a->to, b->from, (Trs){at, quat_slerp(a->at.r, b->at.r, y), {{1.f, 1.f, 1.f}}}, unit(lerp(a->out, b->out, y)));
    // Toes hang.
    h.bent = a->bent + (b->bent - a->bent) * y;
    h.free = ease(least(x, 1. - x) / 0.35);
    *o = (Grips1){h, 1.f};
    return true;
}
static Digits fingers(const Played *q, int k, double t) {
    const Feat *p = q->p;
    Digits own;
    if (p->has_open[k]) own = p->open[k];
    else if (!fingers_ready("relaxed", &own)) own = (Digits){0};
    for (size_t i = 0; i < q->all[k].n; i++) {
        const Cling *h = &q->all[k].p[i];
        if (!h->has_fingers && !p->has_shut[k]) continue;
        const Digits *shut = h->has_fingers ? &h->shut : &p->shut[k], *wide = h->has_fingers ? &h->open : &p->wide[k];
        double from = (t - h->from) / h->near, to = (h->to - t) / h->near;
        float on = (float)(airborne_ease(1.3 * (1. + from)) * airborne_ease(1.3 * (1. + to)));
        if (on <= 0.f) continue;
        own = fingers_mix(&own, wide, on);
        own = fingers_mix(&own, shut, h->bent * (float)least(airborne_ease((t - h->from + 0.02) / 0.13), 1. - airborne_ease((t - h->to + 0.09) / 0.13)));
    }
    return own;
}
float airborne_busy(Mem *m, const Feat *p, int k, double t) {
    Clings all = airborne_held(m, p, k);
    float o = 0.f;
    for (size_t i = 0; i < all.n; i++) { const Cling *h = &all.p[i]; o = mostf(o, (float)(airborne_ease(1.3 * (1. + (t - h->from) / h->near)) * airborne_ease(1.3 * (1. + (h->to - t) / h->near)))); }
    return o;
}
void airborne_cleared(Mem *m, Feat *p, const Doll *d, const Land *ground) {
    for (int k = 0; k < 2; k++) {
        Footholds all = all_stands(m, p, k);
        size_t own = p->steps[k].n, first = p->round ? own : 0;
        V3s rim = sole_tipped(m, &d->soles[k], sole_rim(m, &d->soles[k]), 0., 0.);
        for (size_t i = first; i < first + own && i + 1 < all.n; i++) {
            const Foothold *a = &all.p[i], *b = a + 1;
            if (a->has_free) continue;
            float most_ = 0.f, z;
            for (int j = 3; j < 46; j++) {
                double x = (double)j / 48.;
                float hump = (float)pow(sin(PId * x), 0.6);
                Cling h = stepped(a, d, k, b, x);
                for (size_t v = 0; v < rim.n; v++) {
                    V3 q = add(h.at.t, quat_turn(h.at.r, rim.p[v]));
                    if (ground_high(ground, q.c[0], q.c[1], mostf(a->at.c[2], b->at.c[2]) + 0.3f * d->size, &z)) most_ = mostf(most_, (z + 0.018f * d->size * hump - q.c[2]) / hump);
                }
            }
            p->steps[k].p[i - first].clear = leastf(most_, 0.4f * d->size);
        }
    }
}

/// A body at one moment.
typedef struct {
    Trs root; V3 hips; Quat pelvis; float chest[3]; Quat gaze; Quats more;
    float shoulder[2][2], told[2][4], wrist[2][3], elbow[2][4], leg[2][5];
    bool has[4]; Grips1 held[4]; Digits digits[2];
} Now;
LIST(Now, Nows);
static Now now_at(Mem *m, const Played *q, double t) {
    const Feat *p = q->p;
    float v[3] = {0}, yaw = 0.f, gaze[3] = {0};
    told(p, p->pelvis, t, v, 3);
    told(p, p->yaw, t, &yaw, 1);
    told(p, p->head, t, gaze, 3);
    Now o = {.root = {place_at(m, p, p->root, t), turn_by(ZWAY, yaw), {{1.f, 1.f, 1.f}}}, .hips = place_at(m, p, p->hips, t), .pelvis = airborne_turned(v), .gaze = airborne_turned(gaze),
        .told = {{HANGS}, {HANGS}}, .wrist = {{8.f, 0.f, 10.f}, {8.f, 0.f, 10.f}}};
    told(p, p->chest, t, o.chest, 3);
    SIZED(m, o.more, p->more.n);
    for (size_t i = 0; i < p->more.n; i++) { float b[3] = {0}; told(p, p->more.p[i].by, t, b, 3); o.more.p[i] = airborne_turned(b); }
    for (int k = 0; k < 2; k++) {
        told(p, p->shoulder[k], t, o.shoulder[k], 2);
        told(p, p->arm[k], t, o.told[k], 4);
        told(p, p->wrist[k], t, o.wrist[k], 3);
        told(p, p->elbow[k], t, o.elbow[k], 4);
        told(p, p->leg[k], t, o.leg[k], 5);
        o.digits[k] = fingers(q, k, t);
    }
    for (int l = 0; l < 4; l++) o.has[l] = hold_at(q, l, t, &o.held[l]);
    return o;
}

// ---- a pose of it
/// Knee, ankle, how the foot is turned from rest and its toes' bend, of a leg told round its hip.
typedef struct { V3 knee, ankle; Quat foot; float toe; } Swung;
static Swung leg_swung(const Doll *d, int k, V3 hip, Quat pelvis, const float v[5]) {
    Quat q = quat_mul(pelvis, quat_mul(turn_by(YWAY, -v[1] * SIDE_OF(k)), turn_by(XWAY, -v[0])));
    q = quat_norm(quat_mul(q, turn_by(ZWAY, v[2] * SIDE_OF(k))));
    V3 thigh = quat_turn(q, v3(0.f, 0.f, -1.f)), front = quat_turn(q, v3(0.f, -1.f, 0.f)), left_ = quat_turn(q, XWAY);
    float a = to_radians(mostf(v[3], 1.f)), s = sinf(a), c = cosf(a);
    V3 shin = add(mul(thigh, c), mul(front, -s)), at = add(hip, mul(thigh, d->thigh));
    return (Swung){at, add(at, mul(shin, d->leg - d->thigh)), quat_norm(quat_mul(airborne_framed(v3(0.f, 0.f, -1.f), XWAY, shin, left_), turn_by(XWAY, v[4]))), withinf(-v[4] * 0.3f, -8.f, 8.f)};
}
static V3 leg_place(const Doll *d, int k, Quat pelvis, const float v[5], bool foot) { Swung s = leg_swung(d, k, v3(0.f, 0.f, 0.f), pelvis, v); return foot ? s.ankle : s.knee; }
/// A leg told round its hip, told so that its knee or its foot is so far off: by the thigh, and for a foot the knee, each as much as it does for that.
static void leg_moved(const Doll *d, int k, Quat pelvis, float v[5], bool foot, V3 by_) {
    static const int WHICH[3] = {0, 1, 3};
    V3 now = leg_place(d, k, pelvis, v, foot), way = unit(by_);
    float far = len(by_), g[3], all = -0.f;
    for (int i = 0; i < 3; i++) { float t[5]; memcpy(t, v, sizeof t); t[WHICH[i]] += 1.f; g[i] = dot(sub(leg_place(d, k, pelvis, t, foot), now), way); }
    for (int i = 0; i < 3; i++) all += g[i] * g[i];
    all = mostf(all, 1e-7f);
    for (int i = 0; i < 3; i++) v[WHICH[i]] += withinf(g[i] * far / all, -14.f, 14.f);
    v[3] = withinf(v[3], 0.f, 150.f);
}
/// Which way a forearm points, with the hand so far along a way from the shoulder and the elbow out to that side, and which way is out of the
/// elbow as the forearm has it.
void airborne_fore(const Doll *d, int k, V3 along, float far, V3 out, V3 *fore, V3 *side) {
    if (!d->has_arm[k]) { *fore = along; *side = out; return; }
    const size_t *arm = d->arms[k];
#define REST(j) AT(d->rest, j).t
    float a = len(sub(REST(arm[1]), REST(arm[0]))), b = len(sub(REST(arm[2]), REST(arm[1])));
    float x = (a * a - b * b + far * far) / (2.f * mostf(far, 1e-3f)), h = sqrtf(mostf(a * a - x * x, 0.f));
    *fore = unit(sub(mul(along, far - x), mul(out, h)));
    *side = unit(add(mul(out, far - x), mul(along, h)));
}
/// Which way an elbow goes for a hand turned so, as near to what is wanted as a forearm rolls: some hundred degrees either way from where the
/// thumb is across from the elbow. Further, the elbow comes round after it.
static V3 turnable(const Doll *d, int k, V3 out, V3 v, float far, Quat hand) {
    V3 along = unit(v);
    for (int i = 0; i < 4; i++) {
        V3 fore, side;
        airborne_fore(d, k, along, far, out, &fore, &side);
        Quat r = quat_norm(quat_mul(quat_inv(doll_easy(d, k, fore, side)), hand));
        float turn = 2.f * atan2f(dot(v3(r.c[0], r.c[1], r.c[2]), d->hands[k].ahead), r.c[3]) * SIDE_OF(k);
        // Past half a turn it is the palm turned down and on that is meant, which goes further than up.
        float t = remf(turn + 2.2f, TAUf) - 2.2f, over = t - withinf(t, -1.6f, 1.8f);
        if (fabsf(over) < 0.01f) break;
        out = airborne_across(quat_turn(quat_axis(along, over * SIDE_OF(k) / mostf(dot(fore, along), 0.4f)), out), along);
    }
    return out;
}
typedef struct { const Doll *d; int k; V3 fore; const float *wrist; Quat *was; } Wrists;
static Quat its_wrist(const void *of, V3 ahead) { const Wrists *q = of; return *q->was = doll_wrist(q->d, q->k, ahead, q->fore, q->wrist); }
static Quat held_so(const void *of, V3 ahead) { (void)ahead; return *(const Quat *)of; }
static float some(float much, float from, float to) { return ease((double)((much - from) / (to - from))); }
static void pose_arm(const Played *q, Pose o, int k, const Now *w, Quat chest) {
    const Doll *d = q->d;
    if (!d->has_arm[k]) return;
    const size_t *arm = d->arms[k];
    const float *v = w->told[k], *elbow = w->elbow[k];
    V3 from = member_at(d->f, o, arm[0]).t;
    float af = to_radians(v[0]), ao = to_radians(v[1]), sf = sinf(af), cf = cosf(af), so = sinf(ao), co = cosf(ao);
    V3 to = quat_turn(chest, v3(so * SIDE_OF(k), -co * sf, -co * cf)), own = doll_pole(d, k, to, v[3], chest);
    V3 out = elbow[3] > 0.f ? airborne_across(lerp(own, quat_turn(chest, unit(v3(elbow[0], elbow[1], elbow[2]))), leastf(elbow[3], 1.f)), to) : own;
    V3 at = add(from, mul(to, doll_long(d, k) * withinf(v[2], 0.2f, 0.995f)));
    float much = w->has[k] ? w->held[k].much : 0.f;
    Trs free = TRS_HERE;
    if (much < 1.f) {
        V3 way, fore;
        airborne_fore(d, k, to, len(sub(at, from)), out, &way, &fore);
        Quat was = STILL;
        doll_reach(d, o, k, at, out, fore, (Turning){&(Wrists){d, k, fore, w->wrist[k], &was}, its_wrist});
        free = (Trs){at, was, {{1.f, 1.f, 1.f}}};
    }
    if (w->has[k]) {
        const Cling *h = &w->held[k].h;
        // What is still out of reach it only goes towards, stretched for it as far as it has hold.
        V3 off = sub(h->at.t, from), near = add(from, mul(unit(off), leastf(len(off), doll_long(d, k) * (0.93f + 0.055f * much * much))));
        Trs there = much < 1.f ? (Trs){lerp(free.t, near, much), quat_slerp(free.r, h->at.r, much), {{1.f, 1.f, 1.f}}} : h->at;
        if (h->has_bar && much < 1.f) {
            // First up beside it with the fingers all but as they will lie, then over it, and only there down on it.
            V3 n = sub(h->at.t, free.t);
            float up = 1.f - square(mostf(1.f - much / 0.8f, 0.f)), over = some(much, 0.35f, 0.90f), on = dot(n, h->bar) * up;
            V3 across = sub(n, mul(h->bar, dot(n, h->bar)));
            there.t = add(add(free.t, mul(h->bar, on)), v3(across.c[0] * over, across.c[1] * over, across.c[2] * up + h->bar_high * some(much, 0.f, 0.7f) * (1.f - some(much, 0.78f, 1.f))));
            there.r = quat_slerp(free.r, h->at.r, some(much, 0.f, 0.7f));
        }
        // No further than the arm is long: then it is beside what it holds, and is told so.
        V3 n = sub(there.t, from), way, fore;
        float far = leastf(len(n), doll_long(d, k) * 0.998f);
        V3 hand = add(from, mul(unit(n), far));
        out = airborne_across(much < 1.f ? lerp(out, h->out, much) : h->out, unit(n));
        out = turnable(d, k, out, n, far, there.r);
        airborne_fore(d, k, unit(n), far, out, &way, &fore);
        doll_reach(d, o, k, hand, out, fore, (Turning){&there.r, held_so});
    }
    if (q->hands[k]) fingers_onto(q->hands[k], d->f, d->rest, o, &w->digits[k], (const float[5]){1.f, 1.f, 1.f, 1.f, 1.f});
}
static void pose_leg(const Played *q, Pose o, int k, const Now *w) {
    const Doll *d = q->d;
    const size_t *leg = d->legs[k];
    V3 hip = member_at(d->f, o, leg[0]).t;
    Swung s = leg_swung(d, k, hip, w->pelvis, w->leg[k]);
    V3 front = sub(s.knee, hip);
    if (w->has[2 + k]) {
        const Cling *h = &w->held[2 + k].h;
        float much = w->held[2 + k].much;
        if (much < 1.f) {
            front = sub(s.knee, lerp(hip, s.ankle, 0.5f));
            // What is still out of reach it only goes towards.
            V3 v = sub(h->at.t, hip);
            float own = mostf(len(sub(s.ankle, hip)), d->leg * 0.95f);
            V3 at = add(hip, mul(unit(v), leastf(len(v), own + (d->leg * 0.9995f - own) * much)));
            s.ankle = lerp(s.ankle, at, much);
            s.foot = quat_slerp(s.foot, h->at.r, much);
            s.toe = s.toe + (h->bent - s.toe) * much;
            front = add(mul(unit(front), 1.f - much), mul(h->out, much));
        } else { s.ankle = h->at.t; s.foot = h->at.r; s.toe = h->bent; front = h->out; }
        // On its way past its own hip it goes round the outside of that: no leg folds to nothing, and one that did would turn over.
        V3 v = sub(s.ankle, hip), side = quat_turn(w->pelvis, v3(SIDE_OF(k), 0.f, 0.f));
        float least_ = 0.28f * d->leg * h->free, own = dot(v, side), off = dot(v, v);
        if (off < least_ * least_) s.ankle = add(s.ankle, mul(side, sqrtf(least_ * least_ - off + own * own) - own));
    }
    V3 v = sub(s.ankle, hip);
    float a = d->thigh, b = d->leg - d->thigh, far = withinf(len(v), fabsf(a - b) + 1e-3f, (a + b) * 0.9995f);
    V3 way = unit(v), side = airborne_across(front, way);
    float x = (a * a - b * b + far * far) / (2.f * far);
    V3 knee = add(hip, add(mul(way, x), mul(side, sqrtf(mostf(a * a - x * x, 0.f))))), ankle = add(hip, mul(way, far));
    // Knees bend across the leg: thigh and shin are rolled with that.
    V3 left_ = cross(side, way), ways[2] = {sub(knee, hip), sub(ankle, knee)};
    for (int i = 0; i < 2; i++) member_turned(d->f, o, leg[i], quat_mul(airborne_framed(sub(REST(leg[i + 1]), REST(leg[i])), XWAY, ways[i], left_), AT(d->rest, leg[i]).r), 1.f);
    V3 pole = add(hip, mul(side, 20.f * d->size));
    member_bend(d->f, o, leg, ankle, &pole, 1.f, 0.f);
    member_turned(d->f, o, leg[2], quat_norm(quat_mul(s.foot, AT(d->rest, leg[2]).r)), 1.f);
    if (d->toes[k] != NO_BONE) member_turned(d->f, o, d->toes[k], quat_norm(quat_mul(quat_mul(s.foot, turn_by(XWAY, -s.toe)), AT(d->rest, d->toes[k]).r)), 1.f);
}
static Pose hipped(Mem *m, const Played *q, const Now *w) {
    const Doll *d = q->d;
    Pose o = {0};
    SIZED(m, o, d->f->joints.n);
    for (size_t j = 0; j < o.n; j++) o.p[j] = d->f->joints.p[j].rest;
    Trs r = AT(o, 0);
    AT(o, 0) = (Trs){add(w->root.t, quat_turn(w->root.r, r.t)), quat_norm(quat_mul(w->root.r, r.r)), r.s};
    float shoulder[2][2];
    memcpy(shoulder, w->shoulder, sizeof shoulder);
    doll_borne(d, o, w->hips, w->pelvis, w->chest, shoulder);
    return o;
}
static Pose pose_of(Mem *m, const Played *q, const Now *w) {
    const Doll *d = q->d;
    Pose o = hipped(m, q, w);
    doll_gaze(d, o, w->gaze);
    for (int k = 0; k < 2; k++) pose_leg(q, o, k, w);
    size_t top = d->spine.n ? d->spine.p[d->spine.n - 1] : d->pelvis;
    Quat chest = quat_norm(quat_mul(member_at(d->f, o, top).r, quat_inv(AT(d->rest, top).r)));
    for (int k = 0; k < 2; k++) pose_arm(q, o, k, w, chest);
    for (size_t i = 0; i < q->p->more.n; i++) member_give(d->rest, o, q->p->more.p[i].bone, w->more.p[i]);
    return o;
}
/// Which way and how far the hips must go for all that is held to be in reach.
static V3 short_of(Mem *m, const Played *q, const Now *w) {
    const Doll *d = q->d;
    if (!w->has[0] && !w->has[1] && !w->has[2] && !w->has[3]) return v3(0.f, 0.f, 0.f);
    Pose o = hipped(m, q, w);
    V3 from[4], to[4], by_ = v3(0.f, 0.f, 0.f);
    float long_[4];
    int n = 0;
    for (int k = 0; k < 2; k++) {
        if (w->has[k] && d->has_arm[k] && w->held[k].much > 0.98f) { from[n] = member_at(d->f, o, d->arms[k][0]).t; to[n] = w->held[k].h.at.t; long_[n++] = doll_long(d, k) * q->p->most[0]; }
        if (w->has[2 + k] && w->held[2 + k].much > 0.98f) { from[n] = member_at(d->f, o, d->legs[k][0]).t; to[n] = w->held[2 + k].h.at.t; long_[n++] = d->leg * q->p->most[1]; }
    }
    for (int i = 0; i < 12; i++)
        for (int l = 0; l < n; l++) {
            V3 v = sub(to[l], add(from[l], by_));
            float far = len(v);
            if (far > long_[l]) by_ = add(by_, mul(unit(v), far - long_[l]));
        }
    return by_;
}
typedef struct { V3 c[5]; } Need;
LIST(Need, Needs);
/// Which way and how far its hips must go, and each knee and then each foot of a leg that nothing holds, to be out of what stands there.
static Need inside(Mem *m, const Played *q, const Now *w, RestParts parts, const Settling *j, const Stage *solid) {
    const Doll *d = q->d;
    Xfs moves = settle_moves(m, j, rig_where(m, d->f, pose_of(m, q, w)));
    Need out = {0};
    for (size_t i = 0; i < parts.n; i++) {
        const RestPart *p = &parts.p[i];
        size_t l = strlen(p->name), who = 0;
        int side = l > 1 && !strcmp(p->name + l - 2, "_r");
        float held = w->has[2 + side] ? w->held[2 + side].much : 0.f, much = 1.f;
        if (p->kind == REST_HAND || p->kind == REST_ELBOW) continue;
        // One that is held goes where it is held, its knee with the hips.
        if (p->kind == REST_FOOT && held > 0.3f) continue;
        if (p->kind == REST_KNEE && held > 0.5f) much = 1.6f;
        else if (p->kind == REST_KNEE) who = 1 + (size_t)side;
        else if (p->kind == REST_FOOT) who = 3 + (size_t)side;
        V3s at = rest_at(m, p->skin, moves);
        bool any = false;
        Off deep = {0}, o;
        V3 where = {0};
        for (size_t k = 0; k < at.n; k++) if (stage_off(solid, at.p[k], 0.01f, &o) && o.far < 0.f && (!any || rank(o.far) < rank(deep.far))) { any = true; deep = o; where = at.p[k]; }
        if (!any) continue;
        V3 push = q->p->over ? v3(0.f, 0.f, AT(solid->things, deep.of - 1)->hi.c[2] - where.c[2] + 0.004f * d->size) : mul(deep.out, 0.004f * d->size - deep.far);
        // The most that any of them asks, each way.
        for (int k = 0; k < 3; k++) { float v = withinf(push.c[k] * much, -0.12f * d->size, 0.12f * d->size); if (fabsf(v) > fabsf(out.c[who].c[k])) out.c[who].c[k] = v; }
    }
    return out;
}

// ---- all of it as poses
typedef struct { const Played *q; Nows now; V3s need; Needs needs; RestParts parts; const Settling *j; const Stage *solid; Poses out; } Working;
static void make_short(void *of, size_t from, size_t to) { Working *w = of; Mem m; mem_open(&m); for (size_t i = from; i < to; i++) AT(w->need, i) = short_of(&m, w->q, &AT(w->now, i)); mem_close(&m); }
static void make_inside(void *of, size_t from, size_t to) { Working *w = of; Mem m; mem_open(&m); for (size_t i = from; i < to; i++) AT(w->needs, i) = inside(&m, w->q, &AT(w->now, i), w->parts, w->j, w->solid); mem_close(&m); }
static void make_pose(void *of, size_t from, size_t to) {
    Working *w = of;
    Mem m;
    mem_open(&m);
    for (size_t i = from; i < to; i++) { Pose p = pose_of(&m, w->q, &AT(w->now, i)); copy(AT(w->out, i).p, p.p, p.n * sizeof *p.p); }
    mem_close(&m);
}
/// Spread over the frames round it, so that nothing jerks.
static V3s softly(Mem *m, const Played *q, V3s need, double calm) {
    int64_t n = (int64_t)need.n, wide = (int64_t)round(calm * q->fps);
    V3s o = {0};
    SIZED(m, o, need.n);
    for (int64_t i = 0; i < n; i++) {
        V3 s = v3(0.f, 0.f, 0.f);
        float all = 0.f;
        for (int64_t k = -2 * wide; k <= 2 * wide; k++) {
            int64_t at = i + k;
            at = q->p->round ? remi(at, n - 1) : at < 0 ? 0 : at > n - 1 ? n - 1 : at;
            float w = expf(-square((float)k / (float)(wide > 1 ? wide : 1)));
            s = add(s, mul(AT(need, at), w));
            all += w;
        }
        o.p[i] = mul(s, 1.f / all);
    }
    return o;
}
static void reach(Mem *m, Working *w) {
    for (int pass = 0; pass < 4; pass++) {
        share(w->now.n, 4, w->q->threads, make_short, w);
        bool any = false;
        for (size_t i = 0; i < w->need.n; i++) any |= !(len(w->need.p[i]) < 5e-4f);
        if (!any) break;
        // The last of it is not eased: what is held is held.
        V3s soft = softly(m, w->q, w->need, pass == 3 ? 0. : w->q->p->calm);
        for (size_t i = 0; i < soft.n; i++) w->now.p[i].hips = add(w->now.p[i].hips, mul(soft.p[i], pass == 0 ? 1.15f : 1.f));
    }
}
static Poses all_poses(Mem *m, const Played *q, const Stage *solid) {
    const Feat *p = q->p;
    const Doll *d = q->d;
    size_t n = place(most(round(p->seconds * q->fps), 1.)) + 1;
    Working w = {.q = q, .solid = solid};
    SIZED(m, w.now, n);
    SIZED(m, w.need, n);
    for (size_t i = 0; i < n; i++) w.now.p[i] = now_at(m, q, (double)i / (double)(n - 1) * p->seconds);
    reach(m, &w);
    if (solid->things.n) w.parts = rest_parts(m, d->f);
    Settling j;
    const char *why;
    if (w.parts.n && settle_new(m, d->f, w.parts, &j, &why)) {
        w.j = &j;
        SIZED(m, w.needs, n);
        for (int pass = 0; pass < 8; pass++) {
            share(n, 2, q->threads, make_inside, &w);
            bool any = false;
            for (size_t i = 0; i < n; i++) for (int k = 0; k < 5; k++) any |= !(len(w.needs.p[i].c[k]) < 0.004f * d->size);
            if (!any) break;
            V3s soft[5];
            for (int k = 0; k < 5; k++) {
                V3s one = {0};
                SIZED(m, one, n);
                for (size_t i = 0; i < n; i++) one.p[i] = w.needs.p[i].c[k];
                soft[k] = softly(m, q, one, p->calm * 1.4);
            }
            for (size_t i = 0; i < n; i++) {
                Now *o = &w.now.p[i];
                o->hips = add(o->hips, mul(soft[0].p[i], 1.7f));
                for (int l = 1; l < 5; l++) { int k = (l - 1) % 2; V3 v = soft[l].p[i]; if (len(v) > 1e-4f) leg_moved(d, k, o->pelvis, o->leg[k], l > 2, mul(v, 1.7f)); }
            }
            reach(m, &w);
        }
    }
    w.out = member_still(m, d->f, n);
    share(n, 4, q->threads, make_pose, &w);
    if (p->round) { Trs root = AT(w.out.p[n - 1], 0); w.out.p[n - 1] = member_copy(m, w.out.p[0]); AT(w.out.p[n - 1], 0) = root; }
    return w.out;
}
void airborne_onto(Mem *m, const Doll *d, Clip *c, const Feat *p, const Hand *const hands[2], bool spot, const Pose ends[2], const Stage *solid, unsigned threads) {
    Played q = played(m, p, d, hands, threads);
    const Figure *f = d->f;
    q.fps = (double)c->fps;
    Poses made = all_poses(m, &q, solid);
    size_t n = made.n, lead = place(round(0.3 * d->slow * q.fps)), top = (n > 2 ? n : 2) - 1;
    lead = lead < 1 ? 1 : lead > top ? top : lead;
    for (int end = 0; end < 2; end++) {
        if (!ends[end].n) continue;
        for (size_t i = 0; i < lead; i++) {
            size_t at = end ? n - 1 - i : i;
            float much = 1.f - ease((double)i / (double)lead);
            Pose was = AT(made, at), g = rig_where(m, f, was), o = member_copy(m, was);
            for (size_t j = 1; j < o.n; j++) o.p[j] = trs_mix(&was.p[j], &AT(ends[end], j), much);
            // Its feet stay where they stand.
            for (int k = 0; k < 2; k++) {
                const size_t *l = d->legs[k];
                V3 hip = member_at(f, o, l[0]).t, pole = add(hip, mul(sub(lerp(member_at(f, o, l[1]).t, AT(g, l[1]).t, 1.f - much), hip), 20.f));
                member_bend(f, o, l, AT(g, l[2]).t, &pole, 1.f, 0.f);
                member_turned(f, o, l[2], AT(g, l[2]).r, 1.f);
            }
            made.p[at] = o;
        }
    }
    if (spot) for (size_t i = 0; i < n; i++) AT(made.p[i], 0) = f->joints.p[0].rest;
    c->frames = made;
    c->morphs = (FloatsList){0};
}

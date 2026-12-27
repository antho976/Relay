#include <stdlib.h>
#include "roam/plan.h"

// Down on a knee or both, onto a seat or the floor, on hands and knees, flat, and up again: `go()`. A move is written as where the hips, the back, the
// feet and the hands go and when, sized by the body's own bones, the weight put over what carries it before anything leaves the floor. What rests and
// when is then known, and touch.c puts the skin there to the millimetre. A large body takes its time as a longer pendulum does.
static const float TUCKED = 68.f, PLATED = 54.f;                            // how far a foot that is up on bent toes is tipped; and one in lames, which slide only so far
static const float PULL = 0.0217f, EASY = 0.95f;                            // how much a person's leg weighs on its own side; up to this share of its length a leg goes just where its foot is asked for
static const float UP[3] = {0.f, 0.f, 1.f};
static inline float quick(float x) { return soft01f(clamp01f(x)); }
static inline bool eq(const char *a, const char *b) { return !strcmp(a, b); }

// ---- a body's sizes
static int by_rank(const void *a, const void *b) { int32_t x = rank(*(const float *)a), y = rank(*(const float *)b); return (x > y) - (x < y); }
static float at_share(Floats d, size_t i, float or_) { if (d.n) qsort(d.p, d.n, sizeof *d.p, by_rank); return i < d.n ? d.p[i] : or_; }
/// How far the skin of a part goes from a joint one way, but for its last few points.
static float skin_far(Mem *m, RestParts parts, const char *name, V3 from, V3 way, float near, float or_, float whole) {
    Floats d = {0};
    for (size_t i = 0; i < parts.n; i++) {
        if (!starts_with(parts.p[i].name, name)) continue;
        SkinAts all = parts.p[i].all;
        for (size_t j = 0; j < all.n; j++) { V3 v = sub(all.p[j].at, from); if (fabsf(v.c[2]) < near * whole) PUSH(m, d, dot(v, way)); }
    }
    return withinf(at_share(d, (d.n ? d.n - 1 : 0) * 97 / 100, or_ * whole), 0.01f * whole, 0.3f * whole);
}
static bool go_body(Mem *m, const Figure *f, RestParts parts, GoBody *b, const char **why) {
    static const char *const LEG[2][3] = {{"thigh_l", "calf_l", "foot_l"}, {"thigh_r", "calf_r", "foot_r"}}, *const ARM[2][3] = {{"upperarm_l", "lowerarm_l", "hand_l"}, {"upperarm_r", "lowerarm_r", "hand_r"}};
    Words names = moved_plains(m, f);
    *b = (GoBody){.f = f, .rest = rig_stands(m, f)};
    Pose rest = b->rest;
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < 3; i++)
            if ((b->legs[k][i] = member_find(names, LEG[k][i])) == NO_BONE) { *why = rig_words(m, "go() needs a body with a %s", LEG[k][i]); return false; }
    for (int k = 0; k < 2; k++) {
        size_t a[3];
        bool all = true;
        for (int i = 0; i < 3; i++) all &= (a[i] = member_find(names, ARM[k][i])) != NO_BONE;
        if (all) memcpy(b->arms[b->many++], a, sizeof a);
    }
    if ((b->pelvis = member_find(names, "pelvis")) == NO_BONE) { *why = "go() needs a body with a pelvis"; return false; }
#define REST(j) AT(rest, j).t
    const size_t (*legs)[3] = (const size_t (*)[3])b->legs;
    float whole = motion_size(f, rest);
    for (int k = 0; k < 2; k++) {
        b->toes[k] = NO_BONE;
        for (size_t j = 0; j < names.n && b->toes[k] == NO_BONE; j++) if (f->joints.p[j].parent == legs[k][2] && REST(j).c[2] < REST(legs[k][2]).c[2]) b->toes[k] = j;
    }
    V3 hip = lerp(REST(legs[0][0]), REST(legs[1][0]), 0.5f), shoulder = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < b->many; i++) shoulder = add(shoulder, REST(b->arms[i][0]));
    shoulder = b->many ? mul(shoulder, 1.f / (float)b->many) : add(hip, v3(0.f, 0.f, 0.5f * whole));
    size_t points = f->skin.n < f->mesh.at.n ? f->skin.n : f->mesh.at.n;
    float palm = 0.03f * whole;
    V3 n;
    if (b->many && rest_palm(m, f, rest, b->arms[0][2], &n)) {
        Floats d = {0};
        for (size_t i = 0; i < points; i++) if (f->skin.p[i].c[0].bone == b->arms[0][2]) PUSH(m, d, dot(sub(f->mesh.at.p[i], REST(b->arms[0][2])), n));
        palm = withinf(at_share(d, d.n * 9 / 10, 0.03f * whole), 0.01f * whole, 0.06f * whole);
    }
    Floats over[2] = {{0}, {0}};
    V3 a = REST(legs[0][0]), z = REST(legs[0][1]);
    for (size_t i = 0; i < points; i++) {
        const char *on = AT(names, f->skin.p[i].c[0].bone);
        size_t l = strlen(on);
        if (!starts_with(on, "thigh") || l < 2 || !eq(on + l - 2, "_l")) continue;
        V3 p = f->mesh.at.p[i];
        float t = to_segment(p, a, z).along, d = sub(p, lerp(a, z, t)).c[1];
        if (t >= 0.25f && t < 0.95f && f->skin.p[i].c[0].by > 0.4f && d < 0.f) PUSH(m, over[t > 0.6f], -d);
    }
    // Whether there are lames over the balls of its feet.
    bool plated = false;
    for (size_t i = 0; i < f->slides.n; i++) for (int k = 0; k < 2; k++) plated |= b->toes[k] != NO_BONE && f->slides.p[i].of[1] == b->toes[k] && f->slides.p[i].of[0] == legs[k][2];
#define FAR(a, b) len(sub(REST(a), REST(b)))
    GoSize *s = &b->size;
    *s = (GoSize){
        .whole = whole, .slow = sqrt((double)whole), .thigh = FAR(legs[0][0], legs[0][1]), .shin = FAR(legs[0][1], legs[0][2]), .ankle = REST(legs[0][2]).c[2],
        .knee = skin_far(m, parts, "knee", REST(legs[0][1]), v3(0.f, -1.f, 0.f), 0.05f, 0.05f, whole),
        .seat = skin_far(m, parts, "seat", hip, v3(0.f, 1.f, 0.f), 0.12f, 0.11f, whole), .front = skin_far(m, parts, "seat", hip, v3(0.f, -1.f, 0.f), 0.12f, 0.1f, whole),
        .trunk = len(sub(shoulder, hip)), .wide = b->many ? fabsf(REST(b->arms[0][0]).c[0]) : 0.18f * whole,
        .arm = b->many ? FAR(b->arms[0][0], b->arms[0][1]) + FAR(b->arms[0][1], b->arms[0][2]) : 0.5f * whole, .palm = palm,
        .half = fabsf(REST(legs[0][0]).c[0]), .high = hip.c[2], .pull = sense_weight(m, f, rest, legs[0][0]) * fabsf(REST(legs[0][0]).c[0]) / whole,
        .heels = (float)rig_heels(f), .tucked = plated ? PLATED : TUCKED,
    };
    for (int k = 0; k < 2; k++) { s->lap[k] = leastf(at_share(over[k], over[k].n * 9 / 10, 0.07f * whole), 0.2f * whole); s->soles[k] = sole_new(m, f, rest, legs[k][2], b->toes[k]); }
    for (size_t j = 0; j < names.n; j++) if (starts_with(names.p[j], "spine_") && strlen(names.p[j]) == 8) PUSH(m, b->spine, j);
    static const char *const NECK[2] = {"neck_01", "head"};
    for (int i = 0; i < 2; i++) { size_t j = member_find(names, NECK[i]); if (j != NO_BONE) PUSH(m, b->neck, j); }
    return true;
}
/// Where the ankle of a foot is, back and up, that would be tipped so without its shoe.
static V2 rolled(const GoSize *s, int k, float tip) { return sole_roll(&s->soles[k], sole_worn(&s->soles[k], (double)tip)); }
/// How high the ankle of a foot laid back on its instep is: in a high heel the toe of the shoe is under it.
static float instep(const GoSize *s, int k) {
    float own = 0.055f * s->whole;
    const Sole *o = &s->soles[k];
    return o->pitch == 0.f ? own : mostf(own, sole_clear(o, sole_worn(o, 150.), 1.));
}

// ---- the plan's own words
static const char *part_on(const char *part, int k) {
    static const char *const ALL[3][2] = {{"foot_l", "foot_r"}, {"knee_l", "knee_r"}, {"hand_l", "hand_r"}};
    return ALL[part[0] == 'f' ? 0 : part[0] == 'k' ? 1 : 2][k];
}
static void key7(GoPlan *p, Keys *to, double t, float a, float b, float c, float d, float e, float f, float g) { PUSH(p->m, *to, (Key){.t = t, .ease = EASE_SMOOTH, .c = {a, b, c, d, e, f, g}}); }
void intent_hip(GoPlan *p, double t, float x, float y, float z) { key7(p, &p->hips, t, x, y, z, 0.f, 0.f, 0.f, 0.f); }
void intent_trunk(GoPlan *p, double t, float lean, float turned, float tip, float back, float wrung) { key7(p, &p->trunk, t, lean, turned, tip, back, wrung, 0.f, 0.f); }
void intent_see(GoPlan *p, double t, float down) { key7(p, &p->look, t, down, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f); }
void intent_foot(GoPlan *p, int k, double t, FootLies v) { key7(p, &p->feet[k], t, v.c[0], v.c[1], v.c[2], v.c[3], v.c[4], 0.f, 0.f); }
Key intent_last(const GoPlan *p, int k) { const Keys *h = &p->hands[k]; return h->n ? h->p[h->n - 1] : (Key){0}; }
static void hand_as(GoPlan *p, int k, double t, V3 at, float there, float thigh, float along, float flat) { key7(p, &p->hands[k], t, at.c[0], at.c[1], at.c[2], there, thigh, along, flat); }
void intent_hand(GoPlan *p, int k, double t, V3 at) { hand_as(p, k, t, at, 1.f, 0.f, intent_last(p, k).c[5], 1.f); }
/// A hand on its way, held as its arm brings it.
static void wave(GoPlan *p, int k, double t, V3 at) { hand_as(p, k, t, at, 1.f, 0.f, intent_last(p, k).c[5], 0.f); }
static V3 hand_at(const GoPlan *p, int k) { Key l = intent_last(p, k); return v3(l.c[0], l.c[1], l.c[2]); }
/// A hand on a thigh, `along` of the way from hip to knee.
static void on_thigh(GoPlan *p, int k, double t, float much, float along) { hand_as(p, k, t, hand_at(p, k), 0.f, much, along, intent_last(p, k).c[6]); }
static void hang(GoPlan *p, int k, double t) { hand_as(p, k, t, hand_at(p, k), 0.f, 0.f, intent_last(p, k).c[5], intent_last(p, k).c[6]); }
void intent_rest(GoPlan *p, const char *part, double t) { for (size_t i = 0; i < p->open.n; i++) if (eq(p->open.p[i].part, part)) return; PUSH(p->m, p->open, (GoRest){part, t, 0.}); }
void intent_lift(GoPlan *p, const char *part, double t) {
    for (size_t i = 0; i < p->open.n; i++) {
        if (!eq(p->open.p[i].part, part)) continue;
        PUSH(p->m, p->rests, (GoRest){p->open.p[i].part, p->open.p[i].from, t});
        for (size_t j = i + 1; j < p->open.n; j++) p->open.p[j - 1] = p->open.p[j];
        p->open.n--;
        return;
    }
}
void intent_put(GoPlan *p, const char *part, int k, double t) { intent_rest(p, part_on(part, k), t); }
void intent_free(GoPlan *p, const char *part, int k, double t) { intent_lift(p, part_on(part, k), t); }
/// A hand on the floor taken up and put down at another place there.
static void step(GoPlan *p, int k, double from, double to, V3 at) {
    V3 was = hand_at(p, k);
    intent_free(p, "hand", k, from);
    intent_hand(p, k, from, was);
    intent_hand(p, k, (from + to) / 2., v3((was.c[0] + at.c[0]) / 2.f, (was.c[1] + at.c[1]) / 2.f, mostf(was.c[2], at.c[2]) + 0.10f * p->b->whole));
    intent_hand(p, k, to, at);
    intent_put(p, "hand", k, to);
}
/// What has no key at `t` yet is held to where it last was: passing through, or, with `stop`, stopping there.
static void stay_on(GoPlan *p, Keys *k, double t, bool stop) {
    if (!k->n) return;
    Key *l = &k->p[k->n - 1], o = *l;
    if (!(t > l->t + 1e-6)) return;
    if (stop) l->ease = EASE_STOP;
    o.t = t;
    o.ease = stop ? EASE_STOP : EASE_SMOOTH;
    PUSH(p->m, *k, o);
}
static void stays(GoPlan *p, double t, bool stop) {
    stay_on(p, &p->hips, t, stop);
    stay_on(p, &p->trunk, t, stop);
    stay_on(p, &p->look, t, stop);
    for (int k = 0; k < 2; k++) { stay_on(p, &p->feet[k], t, stop); stay_on(p, &p->hands[k], t, stop); if (stop) stay_on(p, &p->out[k], t, stop); }
    if (stop) { stay_on(p, &p->belly, t, stop); p->now = t; }
}
void intent_stay_from(GoPlan *p, double t) { stays(p, t, false); }

// ---- where things are in it
/// How far down its thighs a body on its knees has its hands: as far as its arms hang, bent a little.
static float lap_at(const GoSize *b) { return withinf((0.95f * b->arm - b->trunk) / b->thigh + 0.12f, 0.24f, 0.7f); }
/// A foot flat where it stands; and with its heel up over its toes.
static FootLies flat_foot(const GoPlan *p, int k) { return (FootLies){{p->spot[k][0], p->spot[k][1], p->b->ankle, 0.f, 0.f}}; }
static FootLies heel_up(const GoPlan *p, int k, float tip) { V2 r = rolled(p->b, k, tip); return (FootLies){{p->spot[k][0], p->spot[k][1] + r.c[0], r.c[1], tip, 0.f}}; }
/// The foot of a shin on the floor: on its toes, or laid back on its instep.
static FootLies behind(const GoPlan *p, int k, bool laid) {
    const GoSize *s = p->b;
    float up = laid ? instep(s, k) : rolled(s, k, s->tucked).c[1], rise = withinf(up - s->knee, -s->shin * 0.5f, s->shin * 0.7f);
    V3 at = p->knee[k];
    return (FootLies){{at.c[0], at.c[1] + sqrtf(s->shin * s->shin - rise * rise), up, laid ? 150.f : s->tucked, laid ? 150.f : 0.f}};
}
/// Where the hips are with one knee down behind the other's foot, and where that knee is.
static V3 half_down(const GoPlan *p, V3 *knee) {
    const GoSize *s = p->b;
    float y = p->spot[1 - p->down][1] + s->thigh * 0.93f, lean = to_radians(6.f);
    if (knee) *knee = v3(s->half * SIDE_OF(p->down), y + s->thigh * sinf(lean) - 0.06f * s->thigh, s->knee);
    return v3(0.f, y, s->knee + s->thigh * cosf(lean));
}
/// The hips over both knees, so far behind upright: the sine and the cosine of it.
static V3 knees_under(const GoPlan *p, float sine, float cosine) {
    const GoSize *s = p->b;
    return v3(0.f, (p->knee[0].c[1] + p->knee[1].c[1]) / 2.f + s->thigh * sine, s->knee + s->thigh * cosine);
}
static V3 over_knees(const GoPlan *p, float back) { const float a = to_radians(back); return knees_under(p, sinf(a), cosf(a)); }        // `back`: degrees
/// The hips over the feet, standing; and over feet as they will be to get up.
static V3 stood(const GoPlan *p) { return v3((p->spot[0][0] + p->spot[1][0]) / 2.f, (p->spot[0][1] + p->spot[1][1]) / 2.f, p->b->high); }
static V3 level(const GoPlan *p) { V3 c = stood(p); c.c[1] += (p->fore[0] + p->fore[1]) / 2.f; return c; }
/// How high the hips are over a knee that is down when they are at a place.
static float on_knee(const GoPlan *p, int k, float x, float y) {
    const GoSize *s = p->b;
    // The joint of the thigh is beside the middle of the hips.
    x = x + s->half * SIDE_OF(k) - p->knee[k].c[0];
    y = y - p->knee[k].c[1];
    return s->knee + sqrtf(mostf(s->thigh * s->thigh - x * x - y * y, 0.f));
}
/// On hands and knees: where the hips are and how far the trunk leans, the shoulders over the hands.
static V3 table(const GoPlan *p, float *lean) {
    const GoSize *s = p->b;
    V3 h = over_knees(p, 0.f);
    *lean = 90.f - to_degrees(asinf(withinf((s->arm * 0.925f + s->palm - h.c[2]) / s->trunk, -0.7f, 0.8f)));
    return h;
}
static V3 palm_at(const GoPlan *p, int k, V3 hip) {
    const GoSize *s = p->b;
    float up;
    table(p, &up);
    return v3(hip.c[0] + s->wide * 1.02f * SIDE_OF(k), hip.c[1] - s->trunk * sinf(to_radians(up)) - 0.01f * s->whole, s->palm + 0.02f * s->whole);
}
/// A hand by the ribs of a body on its front with its hips at `hip`: its forearm upright, the elbow behind the shoulder.
static V3 ribs(const GoPlan *p, int k, V3 hip) { const GoSize *s = p->b; return v3(hip.c[0] + s->wide * 1.3f * SIDE_OF(k), hip.c[1] - s->trunk + 0.4f * s->arm, s->palm + 0.02f * s->whole); }
/// The hips on a seat: the shins as upright as its height lets them be.
static V3 sat(const GoPlan *p) {
    const GoSize *s = p->b;
    V3 c = level(p);
    float z = p->seat + s->seat, rise = z - (s->shin + s->ankle);
    return v3(c.c[0], c.c[1] + sqrtf(mostf(s->thigh * s->thigh - rise * rise, 0.05f * s->thigh * s->thigh)) * 0.99f, z);
}
/// The hips on the floor, knees up, feet flat.
static V3 floored(const GoPlan *p) { const GoSize *s = p->b; V3 c = level(p); return v3(c.c[0], c.c[1] + (s->thigh + s->shin) * 0.66f, s->seat); }
/// How far back it leans on the floor for its arms to hold it: until they reach.
static float lean_back(const GoSize *s) { return to_degrees(acosf(withinf((0.93f * s->arm + s->palm - s->seat) / s->trunk, 0.5f, 0.97f))); }
/// A hand on the floor behind the hips, to lean on.
static V3 propped(const GoPlan *p, int k, V3 hip) {
    const GoSize *s = p->b;
    float near = k == p->down ? 0.f : 0.045f * s->whole;
    return v3(hip.c[0] + s->wide * 1.15f * SIDE_OF(k), hip.c[1] + s->trunk * sinf(to_radians(lean_back(s))) + 0.04f * s->whole - near, s->palm + 0.02f * s->whole);
}
/// Where a hand is laid on the seat beside the hips; false: there is not as much of it there.
static bool beside(const GoPlan *p, int k, V3 hip, V3 *out) {
    const GoSize *s = p->b;
    if (p->wide[k] < s->half + 0.17f * s->whole) return false;
    *out = v3(hip.c[0] + (s->half + 0.15f * s->whole) * SIDE_OF(k), hip.c[1] - 0.01f * s->whole, p->seat + s->palm + 0.004f * s->whole);
    return true;
}
typedef struct { double t; float on, up, tip; } Lifted;
/// A foot taken up and put down again elsewhere by three moments between.
static void put_down(GoPlan *p, int k, double from, double to, FootLies was, const Lifted by[3]) {
    FootLies end = flat_foot(p, k);
    for (int i = 0; i < 3; i++)
        intent_foot(p, k, from + (to - from) * by[i].t, (FootLies){{end.c[0], was.c[1] + (end.c[1] - was.c[1]) * by[i].on, end.c[2] + by[i].up * p->b->whole, by[i].tip, 0.f}});
    intent_foot(p, k, to, end);
    intent_put(p, "foot", k, to);
}
/// One foot put a little ahead of the other: nobody sits with two alike.
static void stretch(GoPlan *p, int k, double from, double to, float far) {
    // Up first, then on: one that goes as it rises drags.
    static const Lifted BY[3] = {{0.27, 0.10f, 0.030f, 9.f}, {0.55, 0.62f, 0.044f, 0.f}, {0.83, 0.98f, 0.014f, -5.f}};
    FootLies was = flat_foot(p, k);
    intent_foot(p, k, from, was);
    intent_free(p, "foot", k, from);
    p->spot[k][1] -= far;
    p->fore[k] += far;
    put_down(p, k, from, to, was, BY);
}
/// A foot taken up and put down so much farther back.
static void tread(GoPlan *p, int k, double from, double to, float back) {
    static const Lifted BY[3] = {{0.27, 0.12f, 0.035f, 10.f}, {0.58, 0.66f, 0.045f, 2.f}, {0.85, 0.98f, 0.012f, 4.f}};
    FootLies was = flat_foot(p, k);
    intent_foot(p, k, from, was);
    intent_free(p, "foot", k, from);
    p->spot[k][1] += back;
    put_down(p, k, from, to, was, BY);
}
/// Both insteps laid back on the floor, or both feet up on their toes again, the shins turning about the knees.
static void feet_to(GoPlan *p, bool laid, double from, double to) {
    for (int k = 0; k < 2; k++) {
        FootLies was = last_foot(p->feet[k]), end = behind(p, k, laid), mid;
        intent_free(p, "foot", k, from);
        intent_foot(p, k, from, was);
        for (int i = 0; i < 5; i++) mid.c[i] = (was.c[i] + end.c[i]) / 2.f;
        mid.c[2] += 0.05f * p->b->whole;
        // The long toe of a high heel swings lower.
        const Sole *sole = &p->b->soles[k];
        if (sole->pitch > 0.f) { double t = sole_worn(sole, (double)mid.c[3]); mid.c[2] = mostf(mid.c[2], sole_clear(sole, t, sole_worn(sole, (double)mid.c[4]) / t) + 0.05f * p->b->whole); }
        intent_foot(p, k, (from + to) / 2., mid);
        intent_foot(p, k, to, end);
        intent_put(p, "foot", k, to);
    }
}

// ---- from one way of being down to the next
/// One move under way: `d` is the knee that goes down first, `f` the other; `side` puts the hips so far over from the middle to a foot.
typedef struct { GoPlan *p; const GoSize *s; double t0, long_; int d, f; float w, high; V3 stand; float spots[2][2]; float over_d, over_f; } Going;
static float side_of(const Going *g, int k, float much) { return g->stand.c[0] + (g->spots[k][0] - g->stand.c[0]) * much; }
#define WHEN(u) (g->t0 + (u) * g->long_)
#define HIP(u, x, y, z) intent_hip(p, WHEN(u), x, y, z)
#define HIP3(u, v) do { V3 v_ = (v); intent_hip(p, WHEN(u), v_.c[0], v_.c[1], v_.c[2]); } while (0)
#define LEAN(u, hips, tip, back) intent_trunk(p, WHEN(u), hips, 0.f, tip, back, 0.f)
#define WRING(u, hips, tip, back, wrung) intent_trunk(p, WHEN(u), hips, 0.f, tip, back, wrung)
#define SEE(u, down) intent_see(p, WHEN(u), down)
#define GLANCE(u, down, left) key7(p, &p->look, WHEN(u), down, left, 0.f, 0.f, 0.f, 0.f, 0.f)
#define FOOT(k, u, v) intent_foot(p, k, WHEN(u), v)
#define FOOT5(k, u, ...) intent_foot(p, k, WHEN(u), (FootLies){{__VA_ARGS__}})
#define HAND(k, u, ...) intent_hand(p, k, WHEN(u), __VA_ARGS__)
#define WAVE(k, u, ...) wave(p, k, WHEN(u), __VA_ARGS__)
#define THIGH(k, u, much, along) on_thigh(p, k, WHEN(u), much, along)
#define HANG(k, u) hang(p, k, WHEN(u))
#define PUT(part, k, u) intent_put(p, part, k, WHEN(u))
#define FREE(part, k, u) intent_free(p, part, k, WHEN(u))
#define GOING GoPlan *p = g->p; const GoSize *s = g->s; const int d = g->d, f = g->f; const float w = g->w, high = g->high; const V3 stand = g->stand; (void)s; (void)d; (void)f; (void)w; (void)high; (void)stand

static void onto_knee(const Going *g) {
    GOING;
    // The weight goes over the foot that stays, then the other steps back.
    V3 k, h = half_down(p, &k);
    p->knee[d] = v3(p->spot[d][0], k.c[1], k.c[2]);
    HIP(0.14, g->over_f, stand.c[1] - 0.01f * w, high - 0.012f * w);
    FREE("foot", d, 0.12);
    FootLies back = behind(p, d, false), from = flat_foot(p, d), land;
    p->spot[d][1] = back.c[1] - rolled(s, d, s->tucked).c[0];
    land = heel_up(p, d, 38.f);
    FOOT(d, 0.12, from);
    FOOT5(d, 0.30, (from.c[0] + land.c[0]) / 2.f + 0.015f * w * SIDE_OF(d), from.c[1] + (land.c[1] - from.c[1]) * 0.5f, land.c[2] + 0.05f * w, 34.f, 22.f);
    FOOT(d, 0.48, land);
    PUT("foot", d, 0.48);
    FOOT(d, 0.94, back);
    HIP(0.32, side_of(g, f, 0.5f), stand.c[1] + (h.c[1] - stand.c[1]) * 0.30f, high - 0.06f * high);
    HIP(0.56, side_of(g, f, 0.25f), stand.c[1] + (h.c[1] - stand.c[1]) * 0.72f, h.c[2] + (high - h.c[2]) * 0.52f);
    HIP(0.93, side_of(g, d, 0.15f), h.c[1], h.c[2] + 0.004f * w);
    HIP(1., side_of(g, d, 0.12f), h.c[1], h.c[2]);
    PUT("knee", d, 0.93);
    LEAN(0.3, 9.f, 0.f, 5.f);
    LEAN(0.62, 17.f, 0.f, 9.f);
    LEAN(0.9, 11.f, 0.f, 7.f);
    LEAN(1., 6.f, 0.f, 5.f);
    SEE(0.5, 24.f);
    SEE(1., 6.f);
    HANG(d, 0.3);
    if (p->help) { THIGH(f, 0.34, 0.f, 0.92f); THIGH(f, 0.62, 1.f, 0.92f); }
}
static void knee_to_kneel(const Going *g) {
    GOING;
    // Over the knee that is down; the front foot goes back under the body and its knee comes down beside.
    p->knee[f] = v3(p->spot[f][0], p->knee[d].c[1], s->knee);
    V3 hip = over_knees(p, 4.f);
    FootLies from = flat_foot(p, f);
    float back = knees_under(p, 0.224951044f, 0.974370062f).c[1];      // 13 degrees: the Rust's compiler has the sine rightly rounded, sinf not
    HIP(0.18, g->over_d, back, on_knee(p, d, g->over_d, back));
    FREE("foot", f, 0.2);
    FootLies end = behind(p, f, false), up = heel_up(p, f, 30.f);
    FOOT(f, 0.1, from);
    FOOT5(f, 0.24, up.c[0], up.c[1], up.c[2] + 0.01f * w, 34.f, 10.f);
    FOOT5(f, 0.48, from.c[0] + 0.02f * w * SIDE_OF(f), from.c[1] + (end.c[1] - from.c[1]) * 0.52f, end.c[2] + 0.07f * w, 72.f, 40.f);
    FOOT5(f, 0.82, end.c[0], end.c[1], end.c[2] + 0.004f * w, s->tucked, 0.f);
    p->spot[f][1] = end.c[1] - rolled(s, f, s->tucked).c[0];
    HIP(0.66, g->over_d, back, on_knee(p, d, g->over_d, back) - 0.002f * w);
    HIP(0.9, stand.c[0], hip.c[1], hip.c[2]);
    PUT("knee", f, 0.8);
    PUT("foot", f, 0.86);
    LEAN(0.24, 5.f, 7.f * SIDE_OF(d), 6.f);
    LEAN(0.6, 4.f, 7.f * SIDE_OF(d), 6.f);
    LEAN(0.86, 5.f, 0.f, 5.f);
    LEAN(1., 2.f, 0.f, 4.f);
    SEE(0.4, 14.f);
    SEE(1., 4.f);
    for (int k = 0; k < 2; k++) if (p->help) { THIGH(k, 0.42, intent_last(p, k).c[4], 0.6f); THIGH(k, 0.95, 1.f, lap_at(s)); } else HANG(k, 0.6);
    HIP3(1., hip);
}
static void kneel_to_knee(const Going *g) {
    GOING;
    // Weight off the knee that comes up, that foot set down in front.
    float ahead = p->knee[d].c[1] - (s->thigh * sinf(to_radians(6.f)) - 0.06f * s->thigh) - s->thigh * 0.93f;
    FootLies from = behind(p, f, false);
    float back = over_knees(p, 17.f).c[1];
    HIP(0.21, g->over_d, back, on_knee(p, d, g->over_d, back));
    FREE("knee", f, 0.24);
    FREE("foot", f, 0.24);
    FOOT(f, 0.2, from);
    p->spot[f][1] = ahead;
    FootLies to = flat_foot(p, f);
    V3 h = half_down(p, NULL);
    FOOT5(f, 0.33, from.c[0] + 0.01f * w * SIDE_OF(f), from.c[1] - 0.08f * w, from.c[2] + 0.05f * w, 62.f, 40.f);
    // As high as clears the toes, and by hips this low never so high that its knee has nowhere to go.
    float up = mostf(leastf(to.c[2] + 0.13f * w, on_knee(p, d, g->over_d, back) - 0.28f * s->thigh), to.c[2] + 0.03f * w);
    FOOT5(f, 0.47, (from.c[0] + to.c[0]) / 2.f + 0.02f * w * SIDE_OF(f), from.c[1] + (to.c[1] - from.c[1]) * 0.36f, up, 44.f, 32.f);
    FOOT5(f, 0.63, to.c[0] + 0.03f * w * SIDE_OF(f), from.c[1] + (to.c[1] - from.c[1]) * 0.70f, up, 20.f, 16.f);
    FOOT(f, 0.84, to);
    PUT("foot", f, 0.84);
    back = over_knees(p, 15.f).c[1];
    HIP(0.66, g->over_d, back, on_knee(p, d, g->over_d, back));
    HIP(1., side_of(g, d, 0.2f), h.c[1], h.c[2]);
    LEAN(0.22, -4.f, 7.f * SIDE_OF(d), 6.f);
    LEAN(0.66, -4.f, 7.f * SIDE_OF(d), 8.f);
    LEAN(1., 11.f, 0.f, 8.f);
    SEE(0.5, 16.f);
    SEE(1., 12.f);
    if (p->help) { THIGH(f, 0.3, 1.f, lap_at(s) + 0.1f); THIGH(f, 0.9, 1.f, 0.92f); THIGH(d, 0.4, 0.f, 0.62f); } else { HANG(0, 0.6); HANG(1, 0.6); }
}
static void up_from_knee(const Going *g) {
    GOING;
    // Forward over the front foot until it carries, then up, and the other foot comes to it.
    V3 h = half_down(p, NULL);
    float spot = p->spot[f][1];
#define Y(x) (spot + (h.c[1] - spot) * (x))
    LEAN(0.24, 27.f, 0.f, 13.f);
    HIP(0.24, side_of(g, f, 0.45f), Y(0.84f), h.c[2] + 0.012f * w);
    FREE("knee", d, 0.26);
    HIP(0.46, side_of(g, f, 0.5f), Y(0.58f), h.c[2] + (high - h.c[2]) * 0.42f);
    LEAN(0.5, 27.f, 0.f, 13.f);
    HIP(0.66, side_of(g, f, 0.6f), Y(0.26f), h.c[2] + (high - h.c[2]) * 0.86f);
    LEAN(0.72, 13.f, 0.f, 8.f);
#undef Y
    // The toes behind push, then swing past to stand beside the other.
    FOOT(d, 0.22, behind(p, d, false));
    FOOT(d, 0.46, heel_up(p, d, 60.f));
    FOOT(d, 0.52, heel_up(p, d, 64.f));
    FREE("foot", d, 0.52);
    FootLies from = heel_up(p, d, 64.f), to;
    p->spot[d][0] = s->half * SIDE_OF(d);
    p->spot[d][1] = spot;
    to = flat_foot(p, d);
    FOOT5(d, 0.63, from.c[0], from.c[1] - 0.24f * (from.c[1] - to.c[1]), from.c[2] + 0.025f * w, 58.f, 46.f);
    FOOT5(d, 0.75, to.c[0] + 0.012f * w * SIDE_OF(d), from.c[1] + (to.c[1] - from.c[1]) * 0.70f, to.c[2] + 0.06f * w, 20.f, 16.f);
    FOOT(d, 0.88, to);
    PUT("foot", d, 0.88);
    V3 end = stood(p);
    HIP(0.86, side_of(g, f, 0.35f), end.c[1] + 0.012f * w, high - 0.006f * w);
    HIP3(1., end);
    LEAN(1., 0.f, 0.f, 0.f);
    SEE(0.4, 20.f);
    SEE(1., 0.f);
    // Let go before the shoulders are an arm's length over the knee: held on to, the arm would be pulled straight.
    if (p->help) { THIGH(f, 0.36, 1.f, 0.9f); THIGH(f, 0.62, 0.f, 0.8f); }
    HANG(d, 0.4);
}
static void heels(const Going *g, bool down) {
    GOING;
    // Down until the seat is on the heels.
    float low = to_degrees(acosf(withinf((0.09f * w + s->heels * 0.10f * w + s->seat - s->knee) / s->thigh, -0.2f, 0.9f)));
    // While both feet are off the floor two knees alone carry it: for as long the hips are over them and the chest a little ahead, and they go back
    // only over insteps that lie there.
    V3 up = over_knees(p, 2.f), mid = over_knees(p, low * 0.55f);
    if (down) {
        HIP3(0.08, up);
        feet_to(p, true, WHEN(0.08), WHEN(0.46));
        HIP3(0.46, up);
        HIP3(0.74, mid);
        HIP3(1., over_knees(p, low));
        LEAN(0.12, 11.f, 0.f, 7.f);
        LEAN(0.46, 11.f, 0.f, 7.f);
        LEAN(0.74, 18.f, 0.f, 9.f);
        LEAN(1., -3.f, 0.f, 9.f);
    } else {
        HIP3(0.28, mid);
        HIP3(0.52, up);
        feet_to(p, false, WHEN(0.54), WHEN(0.92));
        HIP3(0.92, up);
        HIP3(1., over_knees(p, 4.f));
        LEAN(0.24, 20.f, 0.f, 10.f);
        LEAN(0.54, 11.f, 0.f, 7.f);
        LEAN(0.88, 11.f, 0.f, 7.f);
        LEAN(1., 2.f, 0.f, 4.f);
    }
    if (p->help) for (int k = 0; k < 2; k++) THIGH(k, 0.9, 1.f, 0.62f);
}
static void onto_fours(const Going *g) {
    GOING;
    float up;
    V3 hip = table(p, &up);
    HIP3(0.42, over_knees(p, 24.f));
    HIP3(1., hip);
    LEAN(0.42, 42.f, 0.f, 24.f);
    feet_to(p, true, WHEN(0.05), WHEN(0.45));
    LEAN(1., up * 0.86f, 0.f, up * 0.14f);
    SEE(0.5, 50.f);
    SEE(1., 42.f);
    for (int k = 0; k < 2; k++) {
        V3 q = palm_at(p, k, hip);
        HAND(k, 0.36, v3(q.c[0] * 1.1f, q.c[1] + 0.12f * w, q.c[2] + 0.16f * w));
        HAND(k, 0.56 + 0.04 * (double)k, q);
        PUT("hand", k, 0.56 + 0.04 * (double)k);
        HAND(k, 1., q);
    }
}
static void up_from_fours(const Going *g) {
    GOING;
    for (int k = 0; k < 2; k++) {
        V3 q = hand_at(p, k);
        FREE("hand", k, 0.3 + 0.05 * (double)k);
        HAND(k, 0.3 + 0.05 * (double)k, q);
        if (p->help) THIGH(k, 0.85, 1.f, lap_at(s)); else HANG(k, 0.85);
    }
    HIP3(0.42, over_knees(p, 24.f));
    feet_to(p, false, WHEN(0.5), WHEN(0.9));
    HIP3(1., over_knees(p, 4.f));
    LEAN(0.36, 50.f, 0.f, 26.f);
    LEAN(0.72, 18.f, 0.f, 14.f);
    LEAN(1., 2.f, 0.f, 4.f);
    SEE(0.5, 26.f);
    SEE(1., 4.f);
}
static void onto_front(const Going *g) {
    GOING;
    // Let down on bent arms, the hips forward and down. The shoulders go forward by a thigh's length as they do: hands left where they bore it would
    // lie by the hips, with wrists no hand has. One after the other goes ahead first, to where the ribs come to lie.
    float y = (p->knee[0].c[1] + p->knee[1].c[1]) / 2.f, z = s->front, up;
    V3 h = v3(stand.c[0], y - sqrtf(s->thigh * s->thigh - (z - s->knee) * (z - s->knee)), z), from = table(p, &up);
    step(p, f, WHEN(0.10), WHEN(0.23), ribs(p, f, h));
    step(p, d, WHEN(0.25), WHEN(0.38), ribs(p, d, h));
    HIP3(0.25, from);
    LEAN(0.25, up * 0.86f, 0.f, up * 0.14f);
    HIP(0.57, stand.c[0], from.c[1] + (h.c[1] - from.c[1]) * 0.55f, from.c[2] * 0.62f);
    HIP3(0.83, h);
    LEAN(0.57, up * 0.9f, 0.f, up * 0.05f);
    LEAN(0.84, 91.f, 0.f, -4.f);
    SEE(1., 80.f);
    intent_rest(p, "seat", WHEN(0.84));
    intent_rest(p, "back", WHEN(0.85));
}
static void up_from_front(const Going *g) {
    GOING;
    float up;
    V3 hip = table(p, &up);
    // Having crawled, its elbows come in under it.
    if (p->belly.n) { float was = p->belly.p[p->belly.n - 1].c[0]; PUSH(p->m, p->belly, (Key){.t = WHEN(0.08), .ease = EASE_SMOOTH, .c = {was}}); PUSH(p->m, p->belly, (Key){.t = WHEN(0.46), .ease = EASE_SMOOTH}); }
    intent_lift(p, "seat", WHEN(0.10));
    intent_lift(p, "back", WHEN(0.08));
    HIP3(0.08, last3(p->hips, hip));
    HIP(0.46, stand.c[0], hip.c[1] - s->thigh * 0.45f, hip.c[2] * 0.62f);
    HIP3(0.80, hip);
    LEAN(0.21, 84.f, 0.f, -6.f);
    LEAN(0.50, up * 0.84f, 0.f, up * 0.06f);
    LEAN(0.80, up * 0.86f, 0.f, up * 0.14f);
    SEE(0.42, 50.f);
    SEE(1., 42.f);
    // And back under the shoulders, once the knees carry it again.
    step(p, d, WHEN(0.66), WHEN(0.80), palm_at(p, d, hip));
    step(p, f, WHEN(0.82), WHEN(0.96), palm_at(p, f, hip));
}
typedef struct { double t; float much, along; } OnThigh;
#define THIGHS(k, ...) do { static const OnThigh ALL[] = {__VA_ARGS__}; for (size_t i_ = 0; i_ < sizeof ALL / sizeof *ALL; i_++) THIGH(k, ALL[i_].t, ALL[i_].much, ALL[i_].along); } while (0)
static void sits(const Going *g) {
    GOING;
    const float sd = SIDE_OF(d), sf = SIDE_OF(f);
    // The feet go to where it will sit from, if they are not there; one is felt back for the seat, a look over that shoulder and a hand after it. Then
    // down, more and more of the trunk ahead over the feet that still carry it; it lands, the chest and the head sink on after the hips have stopped,
    // and it rocks back and settles.
    float far = p->shift;
    if (fabsf(far) > 0.02f * w) {
        int first = far > 0.f ? d : f;
        tread(p, first, WHEN(0.), WHEN(0. + 0.13), far);
        tread(p, 1 - first, WHEN(0.11), WHEN(0.11 + 0.13), far);
        V3 c = stood(p);
        HIP(0.20, c.c[0], c.c[1] - 0.02f * w, high - 0.012f * w);
    }
    p->shift = 0.f;
    stretch(p, d, WHEN(0.10), WHEN(0.25), -0.05f * w);
    V3 h = sat(p), c = stood(p), q;
#define Y(x) (c.c[1] + (h.c[1] - c.c[1]) * (x))
    WRING(0.14, 7.f, 1.5f * sf, 4.f, 11.f * sd);
    GLANCE(0.13, 24.f, 46.f * sd);
    HIP(0.15, side_of(g, f, 0.34f), Y(0.05f), high - 0.014f * w);
    HIP(0.31, side_of(g, f, 0.22f), Y(0.40f), high - (high - h.c[2]) * 0.20f);
    WRING(0.31, 25.f, 0.f, 11.f, 12.f * sd);
    GLANCE(0.34, 34.f, 30.f * sd);
    HIP(0.50, side_of(g, d, 0.20f), Y(0.86f), h.c[2] + (high - h.c[2]) * 0.33f);
#undef Y
    WRING(0.53, 42.f, 4.f * sd, 17.f, 9.f * sd);
    HIP(0.635, side_of(g, d, 0.30f), h.c[1] - 0.004f * w, h.c[2] + 0.003f * w);
    intent_rest(p, "seat", WHEN(0.635));
    // The hips have stopped, and what is over them has not.
    WRING(0.70, 33.f, 5.f * sd, 27.f, 6.f * sd);
    GLANCE(0.68, 40.f, 6.f * sd);
    WRING(0.87, -5.f, -2.5f * sd, 17.f, -4.f * sd);
    HIP(0.87, side_of(g, f, 0.20f), h.c[1], h.c[2]);
    HIP(1., side_of(g, d, 0.10f), h.c[1], h.c[2]);
    WRING(1., 2.f, 1.5f * sd, 17.f, -3.f * sd);
    GLANCE(0.86, 4.f, -9.f * sd);
    GLANCE(1., 7.f, -5.f * sd);
    stretch(p, f, WHEN(0.72), WHEN(0.93), 0.072f * w);
    if (!p->help) { HANG(d, 0.42); HANG(f, 0.5); return; }
    if (beside(p, d, h, &q)) {
        // It feels for the seat, takes some of the weight down, and comes forward once that is there.
        HANG(d, 0.20);
        WAVE(d, 0.40, v3(q.c[0] * 1.10f, q.c[1] + 0.02f * w, q.c[2] + 0.13f * w));
        HAND(d, 0.55, q);
        HAND(d, 0.76, q);
        // Off it before it goes ahead: its fingers hang, and would trail along.
        HAND(d, 0.795, v3(q.c[0] * 1.02f, q.c[1] - 0.005f * w, q.c[2] + 0.05f * w));
        HAND(d, 0.835, v3(q.c[0] * 1.04f, q.c[1] - 0.05f * w, q.c[2] + 0.12f * w));
        WAVE(d, 0.875, v3(q.c[0] * 1.06f, q.c[1] - 0.12f * w, q.c[2] + 0.16f * w));
        THIGH(d, 1., 1.f, 0.66f);
    } else THIGHS(d, {0.24, 0.f, 0.55f}, {0.46, 1.f, 0.80f}, {0.70, 1.f, 0.76f}, {1., 1.f, 0.66f});
    THIGHS(f, {0.26, 0.f, 0.55f}, {0.50, 1.f, 0.84f}, {0.72, 1.f, 0.90f}, {0.88, 1.f, 0.70f}, {1., 1.f, 0.76f});
}
/// The feet drawn in under the body, one after the other.
static void draw_in(const Going *g, double first, double then, float by) {
    GOING;
    for (int i = 0; i < 2; i++) {
        int k = i ? d : f;
        double u = i ? then : first;
        FootLies from = flat_foot(p, k), to;
        FREE("foot", k, u);
        p->spot[k][1] += by + p->fore[k];
        p->fore[k] = 0.f;
        to = flat_foot(p, k);
        FOOT(k, u, from);
        FOOT5(k, u + 0.065, to.c[0], (from.c[1] + to.c[1]) / 2.f, to.c[2] + 0.05f * w, 3.f, 2.f);
        FOOT(k, u + 0.13, to);
        PUT("foot", k, u + 0.13);
    }
}
static void up_from_seat(const Going *g) {
    GOING;
    const float sd = SIDE_OF(d), sf = SIDE_OF(f);
    // It looks up to where it goes; the feet are drawn in one after the other as it rocks back a little; the trunk is thrown ahead over them, and only
    // when it is there do the hips leave the seat, one hand pushing them off it and one on a knee. The back unrolls last, from below, a shoulder ahead
    // of the other.
    V3 h = sat(p), q;
    float x = last3(p->hips, h).c[0];
    GLANCE(0.08, -4.f, 8.f * sf);
    draw_in(g, 0.03, 0.14, 0.10f * w);
    V3 end = stood(p);
#define Y(x) (end.c[1] + (h.c[1] - end.c[1]) * (x))
    WRING(0.13, -5.f, 2.f * sf, 14.f, 3.f * sf);
    HIP(0.27, x, h.c[1] - 0.012f * w, h.c[2]);
    WRING(0.39, 46.f, 3.f * sd, 17.f, 8.f * sf);
    intent_lift(p, "seat", WHEN(0.40));
    HIP(0.42, side_of(g, d, 0.24f), Y(0.90f), h.c[2] + 0.014f * w);
    WRING(0.50, 47.f, 4.f * sd, 20.f, 9.f * sf);
    HIP(0.58, side_of(g, d, 0.34f), Y(0.46f), h.c[2] + (high - h.c[2]) * 0.40f);
    WRING(0.67, 27.f, 3.f * sd, 22.f, 5.f * sf);
    HIP(0.77, side_of(g, d, 0.30f), Y(0.03f), high - (high - h.c[2]) * 0.09f);
    WRING(0.83, 3.f, 1.f * sd, 15.f, 1.f * sf);
    HIP(0.90, side_of(g, f, 0.10f), Y(-0.03f), high - 0.004f * w);
    WRING(0.93, -3.f, 0.f, 1.f, 0.f);
    HIP3(1., end);
    LEAN(1., 0.f, 0.f, 0.f);
    GLANCE(0.42, 24.f, 0.f);
    SEE(0.70, 6.f);
    SEE(1., 0.f);
    if (!p->help) { HANG(0, 0.5); HANG(1, 0.5); return; }
    if (beside(p, f, h, &q)) {
        WAVE(f, 0.14, v3(q.c[0] * 1.08f, q.c[1] - 0.08f * w, q.c[2] + 0.10f * w));
        HAND(f, 0.29, q);
        HAND(f, 0.44, q);
        HAND(f, 0.49, v3(q.c[0] * 1.02f, q.c[1] - 0.005f * w, q.c[2] + 0.05f * w));
        WAVE(f, 0.58, v3(q.c[0] * 1.08f, q.c[1] - 0.10f * w, q.c[2] + 0.12f * w));
        HANG(f, 0.78);
    } else THIGHS(f, {0.30, 1.f, 0.62f}, {0.46, 1.f, 0.58f}, {0.72, 0.f, 0.40f});
    THIGHS(d, {0.30, 1.f, 0.90f}, {0.58, 1.f, 0.82f}, {0.70, 1.f, 0.66f}, {0.92, 0.f, 0.45f});
}
static void onto_floor(const Going *g) {
    GOING;
    const float sd = SIDE_OF(d);
    V3 h = floored(p);
#undef Y
#define Y(x) (stand.c[1] + (h.c[1] - stand.c[1]) * (x))
    HIP(0.22, side_of(g, d, 0.25f), Y(0.12f), high * 0.80f);
    WRING(0.22, 24.f, 2.f * sd, 10.f, 4.f * sd);
    GLANCE(0.12, 20.f, 22.f * sd);
    HIP(0.46, side_of(g, d, 0.2f), Y(0.17f), high * 0.40f);
    // A hip folds so far and no further: the back does the rest.
    WRING(0.46, 20.f, 5.f * sd, 48.f, 9.f * sd);
    for (int k = 0; k < 2; k++) {
        FOOT(k, 0.24, flat_foot(p, k));
        FREE("foot", k, 0.24);
        PUT("foot", k, 0.3);
        FOOT(k, 0.46, heel_up(p, k, 16.f));
        FOOT(k, 0.66, heel_up(p, k, 8.f));
        FOOT(k, 0.78, flat_foot(p, k));
        // One hand goes behind it first, the other after it has landed.
        V3 q = propped(p, k, h);
        double late = k == d ? 0. : 0.13;
        HANG(k, 0.26 + late);
        WAVE(k, 0.53 + late, v3(q.c[0] * 1.05f, q.c[1] - 0.06f * w, q.c[2] + 0.2f * w));
        HAND(k, 0.68 + late, q);
        PUT("hand", k, 0.68 + late);
        HAND(k, 1., q);
    }
    // The last of it is a drop: past its heels nothing holds it up.
    HIP(0.57, side_of(g, d, 0.15f), Y(0.22f), high * 0.33f);
    WRING(0.56, 6.f, 7.f * sd, 52.f, 13.f * sd);
    WRING(0.68, -8.f, 5.f * sd, 40.f, 11.f * sd);
    HIP3(0.68, h);
    intent_rest(p, "seat", WHEN(0.68));
    HIP3(1., h);
    WRING(0.86, -lean_back(s) * 0.75f, 1.f * sd, 14.f, 2.f * sd);
    stretch(p, f, WHEN(0.77), WHEN(0.96), 0.09f * w);
    LEAN(1., -lean_back(s) - 6.f, 0.f, 10.f);
    SEE(0.5, 34.f);
    SEE(1., 0.f);
#undef Y
}
static void up_from_floor(const Going *g) {
    GOING;
    const float sd = SIDE_OF(d);
    // The feet drawn in under the knees, the trunk thrown forward over them, then up.
    V3 h = floored(p);
    draw_in(g, 0.02, 0.11, (s->thigh + s->shin) * 0.20f);
    V3 end = stood(p);
#define Y(x) (end.c[1] + (h.c[1] - end.c[1]) * (x))
    HIP3(0.28, h);
    LEAN(0.14, -lean_back(s), 0.f, 14.f);
    WRING(0.36, -10.f, 5.f * sd, 62.f, 8.f * sd);
    intent_lift(p, "seat", WHEN(0.36));
    HIP(0.47, end.c[0], Y(0.45f), high * 0.33f);
    WRING(0.5, 8.f, 3.f * sd, 60.f, 4.f * sd);
    HIP(0.62, end.c[0], Y(0.15f), high * 0.46f);
    LEAN(0.66, 32.f, 0.f, 36.f);
    HIP(0.81, end.c[0], Y(0.08f), high * 0.79f);
    LEAN(0.82, 20.f, 0.f, 10.f);
    HIP3(1., end);
    LEAN(1., 0.f, 0.f, 0.f);
    SEE(0.45, 34.f);
    SEE(1., 0.f);
#undef Y
    for (int k = 0; k < 2; k++) {
        const float sk = SIDE_OF(k);
        // From behind it to beside its hips, one hand after the other, where they can push: the one it leans on the longest.
        V3 was = hand_at(p, k), q = v3(h.c[0] + mostf(s->wide * 1.2f, 0.20f * w) * sk, h.c[1] - 0.05f * w, was.c[2]);
        double late = k == d ? 0.03 : 0.;
        step(p, k, WHEN(0.03 + late * 2.), WHEN(0.13 + late * 2.), q);
        HAND(k, 0.34 + late, q);
        FREE("hand", k, 0.34 + late);
        // Up off the floor by its heel before it goes on: its fingers would drag.
        hand_as(p, k, WHEN(0.375 + late), v3(q.c[0] + 0.012f * w * sk, q.c[1] - 0.02f * w, q.c[2] + 0.08f * w), 1.f, 0.f, intent_last(p, k).c[5], 0.5f);
        // Round the legs to the knees.
        WAVE(k, 0.43 + late, v3((fabsf(p->spot[k][0]) + 0.19f * w) * sk, q.c[1] * 0.45f + p->spot[k][1] * 0.55f, s->shin * 0.66f));
        WAVE(k, 0.50 + late, v3(p->spot[k][0] + 0.13f * w * sk, p->spot[k][1] + 0.12f * w, s->shin * 0.95f));
        if (p->help) { THIGH(k, 0.62, 1.f, 0.98f); THIGH(k, 0.76 - late, 1.f, 0.9f); THIGH(k, 0.92 + late, 0.f, 0.7f); } else HANG(k, 0.75);
        FOOT(k, 0.36, flat_foot(p, k));
        FOOT(k, 0.52, heel_up(p, k, 14.f));
        FOOT(k, 0.78, flat_foot(p, k));
    }
}
static void on_back(const Going *g, bool down) {
    GOING;
    V3 h = floored(p);
    // Vertebra by vertebra: bent as it goes, straight once it lies.
    LEAN(down ? 0.45 : 0.55, -60.f, 0.f, 26.f);
    LEAN(1., down ? -90.f : -lean_back(s) - 6.f, 0.f, down ? 2.f : 10.f);
    HIP3(1., h);
    SEE(0.5, -20.f);
    SEE(1., down ? -84.f : 0.f);
    if (down) { intent_rest(p, "back", WHEN(0.9)); intent_rest(p, "head", WHEN(0.98)); } else { intent_lift(p, "head", WHEN(0.05)); intent_lift(p, "back", WHEN(0.16)); }
    for (int k = 0; k < 2; k++) {
        // Beside it as it lies, under its shoulders as it props itself up.
        V3 q = propped(p, k, h), by = v3(q.c[0] * 1.25f, h.c[1] + 0.02f * w, q.c[2]);
        if (down) {
            FREE("hand", k, 0.42);
            HAND(k, 0.42, q);
            HAND(k, 0.66, v3(by.c[0] * 1.05f, (q.c[1] + by.c[1]) / 2.f, by.c[2] + 0.10f * w));
            HAND(k, 0.95, by);
            PUT("hand", k, 0.95);
        } else {
            FREE("hand", k, 0.12);
            HAND(k, 0.12, by);
            HAND(k, 0.32, v3(by.c[0], (q.c[1] + by.c[1]) / 2.f, by.c[2] + 0.05f * w));
            HAND(k, 0.55, q);
            PUT("hand", k, 0.55);
            HAND(k, 1., q);
        }
    }
}
static void go_one(GoPlan *p, Down to, double long_) {
    const GoSize *s = p->b;
    Going going = {.p = p, .s = s, .t0 = p->now, .long_ = long_, .d = p->down, .f = 1 - p->down, .w = s->whole, .high = s->high, .stand = stood(p)}, *g = &going;
    memcpy(g->spots, p->spot, sizeof g->spots);
    // Over one knee, with the other leg off the floor: the more that leg weighs on its own side, the further the rest goes over.
    float wide = withinf(s->pull / PULL, 1.f, 1.3f);
    g->over_d = side_of(g, g->d, 1.25f * wide);
    g->over_f = side_of(g, g->f, 0.62f);
#define FROM(a, b) (p->at == (a) && to == (b))
    if (FROM(DOWN_STAND, DOWN_KNEE)) onto_knee(g);
    else if (FROM(DOWN_KNEE, DOWN_KNEEL)) knee_to_kneel(g);
    else if (FROM(DOWN_KNEEL, DOWN_KNEE)) kneel_to_knee(g);
    else if (FROM(DOWN_KNEE, DOWN_STAND)) up_from_knee(g);
    else if (FROM(DOWN_KNEEL, DOWN_HEELS)) heels(g, true);
    else if (FROM(DOWN_HEELS, DOWN_KNEEL)) heels(g, false);
    else if (FROM(DOWN_KNEEL, DOWN_FOURS)) onto_fours(g);
    else if (FROM(DOWN_FOURS, DOWN_KNEEL)) up_from_fours(g);
    else if (FROM(DOWN_FOURS, DOWN_FRONT)) onto_front(g);
    else if (FROM(DOWN_FRONT, DOWN_FOURS)) up_from_front(g);
    else if (FROM(DOWN_STAND, DOWN_SIT)) sits(g);
    else if (FROM(DOWN_SIT, DOWN_STAND)) up_from_seat(g);
    else if (FROM(DOWN_STAND, DOWN_FLOOR)) onto_floor(g);
    else if (FROM(DOWN_FLOOR, DOWN_STAND)) up_from_floor(g);
    else if (FROM(DOWN_FLOOR, DOWN_BACK)) on_back(g, true);
    else if (FROM(DOWN_BACK, DOWN_FLOOR)) on_back(g, false);
    p->at = to;
    p->now = g->t0 + long_;
    intent_stay_from(p, g->t0 + long_);
}
/// How long a person takes from one to the next.
static double seconds(Down from, Down to) {
    static const double ALL[DOWN_ALL][DOWN_ALL] = {
        [DOWN_STAND] = {[DOWN_KNEE] = 1.25, [DOWN_SIT] = 2.2, [DOWN_FLOOR] = 2.3}, [DOWN_KNEE] = {[DOWN_KNEEL] = 1.05, [DOWN_STAND] = 1.3},
        [DOWN_KNEEL] = {[DOWN_KNEE] = 1.2, [DOWN_HEELS] = 1.2, [DOWN_FOURS] = 1.1}, [DOWN_HEELS] = {[DOWN_KNEEL] = 1.2},
        [DOWN_FOURS] = {[DOWN_KNEEL] = 1., [DOWN_FRONT] = 2.7}, [DOWN_FRONT] = {[DOWN_FOURS] = 2.5}, [DOWN_SIT] = {[DOWN_STAND] = 2.}, [DOWN_FLOOR] = {[DOWN_STAND] = 2.8},
    };
    double o = SPOT(SPOT(ALL, from), to);
    return o > 0. ? o : 1.5;
}
/// What of `to` the plan goes through from where it is, the shortest way; how many that are.
static size_t way_to(Down from, Down to, Down out[DOWN_ALL]) {
    static const Down NEXT[DOWN_ALL][4] = {      // what it can go to at once, ended by itself
        [DOWN_STAND] = {DOWN_KNEE, DOWN_SIT, DOWN_FLOOR, DOWN_STAND}, [DOWN_KNEE] = {DOWN_KNEEL, DOWN_STAND, DOWN_KNEE}, [DOWN_KNEEL] = {DOWN_HEELS, DOWN_KNEE, DOWN_FOURS, DOWN_KNEEL},
        [DOWN_HEELS] = {DOWN_KNEEL, DOWN_HEELS}, [DOWN_FOURS] = {DOWN_KNEEL, DOWN_FRONT, DOWN_FOURS}, [DOWN_FRONT] = {DOWN_FOURS, DOWN_FRONT}, [DOWN_SIT] = {DOWN_STAND, DOWN_SIT},
        [DOWN_FLOOR] = {DOWN_BACK, DOWN_STAND, DOWN_FLOOR}, [DOWN_BACK] = {DOWN_FLOOR, DOWN_BACK},
    };
    Down line[DOWN_ALL] = {from}, before[DOWN_ALL];
    bool seen[DOWN_ALL] = {false};
    size_t head = 0, tail = 1, n = 0;
    SPOT(seen, from) = true;
    while (head < tail && line[head] != to) {
        Down at = line[head++];
        for (int i = 0; i < 4 && NEXT[at][i] != at; i++) { Down x = NEXT[at][i]; if (!seen[x]) { seen[x] = true; before[x] = at; line[tail++] = x; } }
    }
    if (!seen[to]) return 0;
    for (Down x = to; x != from; x = before[x]) n++;
    size_t i = n;
    for (Down x = to; x != from; x = before[x]) out[--i] = x;
    return n;
}

/// One who stays on a seat does not stay as it landed: its weight goes over to one side and back, and it looks about.
static void sat_idles(GoPlan *p, double from, double long_) {
    if (p->at != DOWN_SIT || long_ < 0.8) return;
    // In a short while less of it: nobody lands on a seat and is a picture of himself for a second.
    float much = (float)within((long_ - 0.4) / 1.6, 0.35, 1.), w = p->b->whole;
    V3 h = last3(p->hips, v3(0.f, 0.f, 0.f));
    Key t = p->trunk.p[p->trunk.n - 1], l = p->look.p[p->look.n - 1];
    size_t n = place(most(round(long_ / 3.4), 1.));
    double one = long_ / (double)n;
#define LOOK(when, down, left) key7(p, &p->look, when, down, left, 0.f, 0.f, 0.f, 0.f, 0.f)
    for (size_t i = 0; i < n; i++) {
        double o = from + one * (double)i;
        float s = SIDE_OF(i % 2 == 0 ? 1 - p->down : p->down);
        LOOK(o + one * 0.30, l.c[0] - 5.f * much, l.c[1] + 17.f * s * much);
        intent_hip(p, o + one * 0.46, h.c[0] + 0.014f * w * s * much, h.c[1], h.c[2]);
        intent_trunk(p, o + one * 0.50, t.c[0] + 5.f * much, 0.f, t.c[2] - 2.5f * s * much, t.c[3] + 4.f * much, t.c[4] + 5.f * s * much);
        LOOK(o + one * 0.62, l.c[0] + 2.f * much, l.c[1] + 14.f * s * much);
        intent_hip(p, o + one, h.c[0], h.c[1], h.c[2]);
        intent_trunk(p, o + one, t.c[0], t.c[1], t.c[2], t.c[3], t.c[4]);
        LOOK(o + one, l.c[0], l.c[1]);
    }
}
/// On hands and knees over the ground: a knee and the hand across from it at a time.
static void crawls(GoPlan *p, float speed, uint32_t cycles) {
    const GoSize *s = p->b;
    double t0 = p->now, cycle = least(1.25 * s->slow, 0.9 * (double)s->thigh / (double)mostf(speed, 0.01f)), whole = cycle * (double)cycles, swing = 0.36;
    float step_ = speed * (float)cycle, up, w = s->whole;
    V3 hip = table(p, &up);
    size_t n = (size_t)(cycles * 8);
    for (size_t i = 0; i <= n; i++) {
        double t = (double)i / (double)n, beat = TAUd * (t * (double)cycles), at = t * whole;
        // It sways into the first step and out of the last.
        float go = speed * (float)at, much = (float)least(least(at, (1. - t) * whole) / (cycle * 0.4), 1.), sway = (float)sin(beat - 0.6);
        intent_hip(p, t0 + at, hip.c[0] + 0.022f * w * much * sway, hip.c[1] - go, hip.c[2] - 0.012f * w * much);
        intent_trunk(p, t0 + at, up * 0.86f, 5.f * much * (float)cos(beat - 0.6), 3.f * much * sway, up * 0.14f, 0.f);
    }
    intent_see(p, t0 + whole, 34.f);
    // Where a limb's place is under the body as it lands: half a stand ahead of the middle.
    float ahead = step_ * (float)(1. - swing) / 2.f;
    V3 knees[2] = {p->knee[0], p->knee[1]}, palms[2] = {palm_at(p, 0, hip), palm_at(p, 1, hip)};
    for (int k = 0; k < 2; k++)
        for (int hand = 0; hand < 2; hand++) {
            double late = hand ? (double)(1 - k) * 0.5 + 0.04 : (double)k * 0.5;
            V3 base = hand ? palms[k] : knees[k], at = base;
            const char *part = hand ? "hand" : "knee";
            for (size_t c = 0; c <= cycles; c++) {
                double off = t0 + ((double)c + late) * cycle, down = t0 + ((double)c + late + swing) * cycle;
                if (off >= t0 + whole - 1e-6) break;
                V3 to = v3(base.c[0], base.c[1] - speed * (float)(down - t0) - ahead, base.c[2]);
                // The last step only comes to where the body then is.
                if (down >= t0 + whole) { down = t0 + whole; to = v3(base.c[0], base.c[1] - speed * (float)whole, base.c[2]); }
                V3 mid = v3((at.c[0] + to.c[0]) / 2.f, (at.c[1] + to.c[1]) / 2.f, base.c[2] + (hand ? 0.055f : 0.03f) * w);
                double when[3] = {off, (off + down) / 2., down};
                V3 by[3] = {at, mid, to};
                intent_free(p, part, k, off);
                if (!hand) intent_free(p, "foot", k, off);
                for (int i = 0; i < 3; i++) {
                    if (hand) { intent_hand(p, k, when[i], by[i]); continue; }
                    p->knee[k] = by[i];
                    FootLies foot = behind(p, k, true);
                    foot.c[2] += by[i].c[2] - base.c[2];
                    intent_foot(p, k, when[i], foot);
                }
                if (!hand) intent_put(p, "foot", k, down);
                intent_put(p, part, k, down);
                at = to;
            }
            if (!hand) p->knee[k] = at;
        }
    for (int k = 0; k < 2; k++) p->spot[k][1] = p->spot[k][1] - speed * (float)whole;
    p->now = t0 + whole;
    intent_stay_from(p, p->now);
}

// ---- one moment of the plan as a pose
Quat go_lay(V3 a, V3 b, V3 to_a, V3 to_b) {
    Quat q = quat_between(a, to_a);
    V3 on = unit(to_a), u = quat_turn(q, b), v = to_b;
    u = unit(sub(u, mul(on, dot(u, on))));
    v = unit(sub(v, mul(on, dot(v, on))));
    return quat_norm(quat_mul(quat_axis(on, atan2f(dot(cross(u, v), on), dot(u, v))), q));
}
/// Where the plan lies in the world, and what it begins as.
typedef struct { const GoBody *b; const GoPlan *p; Pose first; Quat yaw; V3 origin; Words names; } Placed;
static V3 world(const Placed *q, V3 v) { return add(quat_turn(q->yaw, v), q->origin); }
static float first1(Keys k, double t) { float o[7]; member_along(k, 7, t, -1., o); return o[0]; }
static void pose_at(Mem *m, const Placed *q, double t, float breath, V3 over, Pose o) {
    const GoBody *b = q->b;
    const GoPlan *p = q->p;
    const Figure *f = b->f;
    const GoSize *s = &b->size;
    const Quat yaw = q->yaw;
    Pose rest = b->rest;
    for (size_t j = 0; j < o.n; j++) o.p[j] = AT(f->joints, j).rest;
    // A root that turned or went somewhere stays there; the pelvis is put in the world.
    AT(o, 0) = AT(q->first, 0);
    V3 hips = limb_along3(p->hips, t, -1.);
    float trunk[5], see[2];
    member_along(p->trunk, 5, t, -1., trunk);
    member_along(p->look, 2, t, -1., see);
    float lean = trunk[0], turned = trunk[1], tip = trunk[2], back = trunk[3], wrung = trunk[4];
    Quat body = quat_mul(yaw, quat_mul(turn_by(ZWAY, turned), quat_mul(turn_by(YWAY, tip), turn_by(XWAY, lean))));
    V3 mid = lerp(AT(rest, b->legs[0][0]).t, AT(rest, b->legs[1][0]).t, 0.5f);
    Trs g = {add(add(world(q, hips), over), quat_turn(body, sub(AT(rest, b->pelvis).t, mid))), quat_norm(quat_mul(body, AT(rest, b->pelvis).r)), {{1.f, 1.f, 1.f}}};
    member_global(f, o, b->pelvis, &g);
    float n = (float)(b->spine.n ? b->spine.n : 1);
    for (size_t i = 0; i < b->spine.n; i++) member_give(rest, o, b->spine.p[i], quat_mul(turn_by(ZWAY, (wrung - turned * 1.4f) / n), quat_mul(turn_by(YWAY, -tip * 1.2f / n), turn_by(XWAY, (back - breath * 1.6f) / n))));
    // It looks where it goes, not where its chest does.
    float all = lean + back;
    n = (float)b->neck.n;
    for (size_t i = 0; i < b->neck.n; i++) member_give(rest, o, b->neck.p[i], quat_mul(turn_by(ZWAY, see[1] / n), turn_by(XWAY, (withinf(see[0] - all, -62.f, 45.f) + breath * 0.8f) / n)));
    // The arms hang from wherever the shoulders are, a little with the chest.
    for (size_t k = 0; k < b->many; k++) {
        const size_t *arm = b->arms[k];
        size_t on = AT(f->joints, arm[0]).parent;
        if (on == NO_BONE) on = 0;
        Quat chest = member_at(f, o, on).r, down = quat_between(sub(AT(rest, arm[1]).t, AT(rest, arm[0]).t), v3(0.13f * SIDE_OF(k), 0.02f - withinf(all / 90.f, -0.3f, 0.6f) * 0.12f, -1.f));
        float flat = leastf(fabsf(all) / 90.f, 1.f);
        Quat hung = quat_norm(quat_mul(quat_mul(yaw, down), AT(rest, arm[0]).r)), with = quat_norm(quat_mul(quat_mul(chest, quat_inv(AT(rest, on).r)), quat_mul(down, AT(rest, arm[0]).r)));
        member_turned(f, o, arm[0], quat_slerp(with, hung, 0.65f + 0.25f * flat), 1.f);
        member_give(rest, o, arm[1], quat_mul(quat_inv(down), quat_mul(turn_by(XWAY, -14.f), down)));
    }
    // The legs: an ankle where its foot has it, the knee the way a knee goes.
    V3 left = quat_turn(yaw, XWAY);
    for (int k = 0; k < 2; k++) {
        const size_t *leg = b->legs[k];
        float v[5], drawn = p->out[k].n ? clamp01f(first1(p->out[k], t)) : 0.f;
        member_along(p->feet[k], 5, t, -1., v);
        V3 hip = member_at(f, o, leg[0]).t, ankle = world(q, v3(v[0], v[1], v[2])), d = unit(sub(ankle, hip));
        // A foot in the air is not reached for with a leg pulled straight: from bent to that a knee goes in one frame.
        float whole = s->thigh + s->shin, much = len(sub(ankle, hip)) / whole;
        if (much > EASY) {
            double off = 1.7976931348623157e308;
            for (size_t i = 0; i < p->rests.n; i++) { const GoRest *r = &p->rests.p[i]; if (eq(r->part, part_on("foot", k))) off = least(off, most(most(r->from - t, t - r->to), 0.)); }
            float less = EASY + (0.999f - EASY) * (1.f - expf(-(much - EASY) / (0.999f - EASY)));
            ankle = add(hip, mul(d, whole * (much + (less - much) * quick((float)(off / (0.12 * s->slow))))));
        }
        V3 pole = add(cross(d, left), quat_turn(yaw, v3(0.10f * SIDE_OF(k), 0.f, 0.f)));
        if (drawn > 0.f) pole = lerp(pole, quat_turn(yaw, v3(SIDE_OF(k), -0.35f, -0.10f)), drawn);
        pole = add(hip, mul(pole, 20.f * s->whole));
        // Turned about its left first, as a hip and a knee turn: straight from how they hang to how a deep squat has them there is no one shortest way.
        float la = s->thigh, lb = s->shin, far = withinf(len(sub(ankle, hip)), fabsf(la - lb) + 1e-3f, (la + lb) * 0.9995f), x = (la * la - lb * lb + far * far) / (2.f * far);
        V3 to_pole = sub(pole, hip), side = unit(sub(to_pole, mul(d, dot(to_pole, d)))), knee = add(hip, add(mul(d, x), mul(side, sqrtf(mostf(la * la - x * x, 0.f)))));
        for (int i = 0; i < 2; i++) {
            V3 w = quat_turn(quat_inv(yaw), i ? sub(ankle, knee) : sub(knee, hip));
            member_turned(f, o, leg[i], quat_mul(quat_mul(yaw, quat_axis(XWAY, atan2f(w.c[1], -w.c[2]))), AT(rest, leg[i]).r), 1.f);
        }
        if (drawn > 0.f) belly_drawn(b, o, k, sub(knee, hip), sub(ankle, knee), drawn);
        member_bend(f, o, leg, ankle, &pole, 1.f, 0.f);
        // Its own way out at rest, tipped about its left.
#define WORN(t) (float)sole_worn(&s->soles[k], (double)(t))
        member_turned(f, o, leg[2], quat_mul(quat_mul(yaw, turn_by(XWAY, WORN(v[3]))), AT(rest, leg[2]).r), 1.f);
        if (b->toes[k] != NO_BONE) member_turned(f, o, b->toes[k], quat_mul(quat_mul(yaw, turn_by(XWAY, WORN(v[4]))), AT(rest, b->toes[k]).r), 1.f);
        if (drawn > 0.f) belly_edge(b, o, k, yaw, drawn);
    }
    float flat = p->belly.n ? clamp01f(first1(p->belly, t)) : 0.f;
    for (size_t k = 0; k < b->many; k++) {
        const size_t *arm = b->arms[k], *leg = b->legs[k];
        const float sk = SIDE_OF(k);
        float v[7];
        member_along(p->hands[k], 7, t, -1., v);
        size_t on_ = AT(f->joints, arm[0]).parent;
        Quat chest = on_ == NO_BONE ? STILL : quat_mul(member_at(f, o, on_).r, quat_inv(AT(rest, on_).r));
        V3 from = member_at(f, o, arm[0]).t, bent = lerp(v3(1.1f * sk, 1.6f, -0.9f), v3(2.f * sk, 0.35f, -0.3f), clamp01f((-all - 25.f) / 25.f));
        V3 elbow = add(from, quat_turn(chest, mul(lerp(bent, v3(1.6f * sk, -0.55f, -0.55f), flat), s->whole * 3.f))), palm;
        bool has = rest_palm(m, f, rest, arm[2], &palm);
        // Laid on a thigh: over it, the fingers down along it toward the knee.
        V3 a = member_at(f, o, leg[0]).t, z = member_at(f, o, leg[1]).t, on = unit(sub(z, a)), front = unit(cross(on, quat_turn(yaw, XWAY)));
        float thick = s->lap[0] + (s->lap[1] - s->lap[0]) * clamp01f((v[5] - 0.4f) / 0.4f) + s->palm;
        V3 spot = add(add(add(lerp(a, z, v[5]), mul(front, thick)), mul(on, -0.07f * s->whole)), quat_turn(yaw, v3(0.3f * s->lap[0] * sk, 0.f, 0.f)));
        for (int i = 0; i < 2; i++) {
            float much = i ? v[3] : v[4], lies = i ? clamp01f(v[6]) : 1.f;
            V3 to = i ? world(q, v3(v[0], v[1], v[2])) : spot, out = i ? v3(UP[0], UP[1], UP[2]) : front, ahead = i ? quat_turn(yaw, v3(0.10f * -sk, -1.f, 0.f)) : on;
            if (much <= 1e-3f) continue;
            Pose there = member_copy(m, o);
            AT(there, arm[2]).r = AT(f->joints, arm[2]).rest.r;
            // An arm that lies along the way its elbow is sent has none to bend to, and flips as it goes by that: there it goes up and back.
            V3 line = unit(sub(to, from)), way = unit(sub(elbow, from)), bends = elbow;
            float near = quick(clamp01f((fabsf(dot(line, way)) - 0.8f) / 0.2f));
            if (near > 0.f) bends = add(from, mul(add(flat_on(way, line), mul(flat_on(quat_turn(yaw, unit(v3(0.35f * sk, 0.5f, 1.f))), line), 0.8f * near)), s->whole * 3.f));
            member_bend(f, there, arm, to, &bends, 1.f, 0.02f);
            if (has) {
                // From how palm and fingers lie at rest to how they are to lie.
                V3 fingers = sub(AT(rest, arm[2]).t, AT(rest, arm[1]).t);
                for (size_t j = 0; j < f->joints.n; j++) if (f->joints.p[j].parent == arm[2] && starts_with(AT(q->names, j), "middle")) { fingers = sub(AT(rest, j).t, AT(rest, arm[2]).t); break; }
                // On a thigh the hand goes on as its arm comes to it, and no wrist is bent back to point at the knee.
                if (out.c[0] == front.c[0] && out.c[1] == front.c[1] && out.c[2] == front.c[2]) ahead = add(mul(ahead, 0.6f), unit(sub(member_at(f, there, arm[2]).t, member_at(f, there, arm[1]).t)));
                member_turned(f, there, arm[2], quat_mul(go_lay(palm, fingers, mul(out, -1.f), ahead), AT(rest, arm[2]).r), lies);
                V3 side = unit(sub(fingers, mul(palm, dot(fingers, palm))));
                member_hinged(f, rest, there, arm, mul(cross(palm, side), sk), bends);
            }
            for (int j = 0; j < 3; j++) AT(o, arm[j]).r = quat_slerp(AT(o, arm[j]).r, AT(there, arm[j]).r, much);
        }
    }
}

// ---- all of it as frames
typedef struct { double from, to; } Breath;
LIST(Breath, Breaths);
typedef struct {
    Mem *m; const Figure *f; Placed at; RestParts parts; const Settling *j; const Stage *stage; Breaths breaths;
    Pose g0; size_t n, lead; double fps; float rate; bool ends; unsigned threads; const Clip *c; V2s over; Poses frames;
} Making;
static void make_frames(void *of, size_t from, size_t to) {
    Making *q = of;
    const GoBody *b = q->at.b;
    const GoPlan *p = q->at.p;
    Mem m;
    mem_open(&m);
    for (size_t i = from; i < to; i++) {
        double t = (double)i / q->fps, breath = 0.;
        for (size_t k = 0; k < q->breaths.n; k++) {
            double a = q->breaths.p[k].from, z = q->breaths.p[k].to;
            if (!(t >= a && t < z)) continue;
            breath = sin((t - a) * TAUd / (3.6 * b->size.slow)) * clamp01(least((t - a) / 0.6, (z - t) / 0.6));
            break;
        }
        Pose o = AT(q->frames, i);
        V2 by = AT(q->over, i);
        pose_at(&m, &q->at, t, (float)breath, v3(0.f, 0.f, 0.f), o);
        if (by.c[0] == 0.f && by.c[1] == 0.f) continue;
        // A knee that rests stays where it is: the hips go round it.
        float sum = -0.f, many = 0.f;
        for (int k = 0; k < 2; k++) {
            bool rests = false;
            for (size_t r = 0; r < p->rests.n; r++) rests |= eq(p->rests.p[r].part, part_on("knee", k)) && t >= p->rests.p[r].from && t <= p->rests.p[r].to;
            if (!rests) continue;
            V3 v = sub(member_at(q->f, o, b->legs[k][0]).t, member_at(q->f, o, b->legs[k][1]).t);
            float x = v.c[0] + by.c[0], y = v.c[1] + by.c[1];
            sum += sqrtf(mostf(dot(v, v) - x * x - y * y, 0.f)) - v.c[2];
            many += 1.f;
        }
        pose_at(&m, &q->at, t, (float)breath, v3(by.c[0], by.c[1], many > 0.f ? sum / many : 0.f), o);
    }
    mem_close(&m);
}
/// The pose it began in, moved over the ground to where it now stands.
static Pose moved_to(Mem *m, const Making *q, Pose last) {
    const GoBody *b = q->at.b;
    Pose g = rig_where(m, q->f, last), out = member_copy(m, q->g0), p = {0};
    V3 a = lerp(AT(q->g0, b->legs[0][2]).t, AT(q->g0, b->legs[1][2]).t, 0.5f), z = lerp(AT(g, b->legs[0][2]).t, AT(g, b->legs[1][2]).t, 0.5f);
    Quat turned = quat_mul(quat_yaw(quat_mul(AT(g, b->pelvis).r, quat_inv(AT(b->rest, b->pelvis).r))), quat_inv(q->at.yaw));
    for (size_t k = 1; k < out.n; k++) { Trs was = AT(q->g0, k); out.p[k] = (Trs){add(quat_turn(turned, sub(was.t, a)), v3(z.c[0], z.c[1], a.c[2])), quat_norm(quat_mul(turned, was.r)), was.s}; }
    AT(out, 0) = AT(g, 0);
    rig_locals(m, &q->f->joints, out, &p);
    AT(p, 0) = AT(q->at.first, 0);
    return p;
}
static void mixed_in(Pose p, Pose to, float x) { for (size_t j = 0; j < p.n && j < to.n; j++) p.p[j] = trs_mix(&p.p[j], &to.p[j], x); }
/// The thing a part is nearest to in a frame.
static size_t nearest(Mem *m, const Making *q, const Stage *stage, const RestPart *part, Pose p) {
    V3s at = rest_at(m, part->skin, settle_moves(m, q->j, rig_where(m, q->f, p)));
    size_t best = 0;
    float far = 0.f;
    for (size_t k = 1; k <= stage->things.n; k++) {
        bool any = false;
        float low = 0.f;
        for (size_t i = 0; i < at.n; i++) { Off o; if (stage_from(stage, k, at.p[i], 0.5f * q->j->size, &o) && (!any || rank(o.far) < rank(low))) { any = true; low = o.far; } }
        if (any && (!best || rank(low) < rank(far))) { best = k; far = low; }
    }
    return best;
}
/// All of it, its hips `over` from where they are planned.
static Clip make(Making *q) {
    Mem *m = q->m;
    const GoPlan *p = q->at.p;
    size_t n = q->n;
    q->frames = member_still(m, q->f, n);
    share(n, 4, q->threads, make_frames, q);
    // From how it stood, and as it stands at the end, to the bone.
    for (size_t i = 0; i < n; i++) {
        float a = 1.f - quick((float)i / (float)q->lead);
        if (a > 0.f) mixed_in(q->frames.p[i], q->at.first, a);
        if (q->ends && n - 1 - i < q->lead) {
            // The same stance where it now is.
            float z = 1.f - quick((float)(n - 1 - i) / (float)q->lead);
            mixed_in(q->frames.p[i], moved_to(m, q, q->frames.p[n - 1]), z);
        }
    }
    Clip own = {.fps = q->rate, .stage = q->c->stage, .things = q->c->things, .frames = q->frames};
    rig_drive(m, q->f, &own);
    Stays runs = {0};
#define FRAME_OF(t) ({ size_t f_ = place(round((t) * q->fps)); f_ < n - 1 ? f_ : n - 1; })
    for (size_t r = 0; r < p->rests.n; r++) {
        size_t part = 0;
        while (part < q->parts.n && !eq(q->parts.p[part].name, p->rests.p[r].part)) part++;
        if (part == q->parts.n) continue;
        size_t from = FRAME_OF(p->rests.p[r].from), to = FRAME_OF(p->rests.p[r].to);
        // What it sits on is what is under it; all else is on the floor.
        size_t on = q->parts.p[part].kind == REST_SEAT && p->seat > 0.05f * q->at.b->size.whole ? nearest(m, q, stage_of(&own), &q->parts.p[part], AT(own.frames, (from + to) / 2)) : 0;
        if (from + 1 < to) PUSH(m, runs, (Stay){part, on, from, to});
    }
    TouchAsk ask = {.start = 0.f, .end = 1.f / q->rate * (float)(n - 1), .fade = 0.2f * (float)q->at.b->size.slow};
    touch_settle(m, &own, q->j, q->parts, q->stage, runs, &ask, 3, q->threads);
    return own;
}
/// So many frames from one on as a loop on its spot, its hips over its root; and how far it goes in that.
static Poses rounded(Mem *m, const Figure *f, Poses frames, size_t pelvis, double from, double long_, V3 *goes) {
    size_t last = frames.n - 1, n = place(round(long_));
    if (n < 2) n = 2;
    Poses out = {0};
    V3s hips = {0};
    SIZED(m, out, n + 1);
    SIZED(m, hips, n + 1);
    for (size_t i = 0; i <= n; i++) {
        double t = least(from + long_ * (double)i / (double)n, (double)last);
        size_t k = place(t);
        if (k > last - 1) k = last - 1;
        Pose a = AT(frames, k), b = AT(frames, k + 1);
        out.p[i] = member_copy(m, a);
        mixed_in(out.p[i], b, (float)(t - (double)k));
        hips.p[i] = member_at(f, out.p[i], pelvis).t;
    }
    V3 d = sub(hips.p[n], hips.p[0]), go = v3(d.c[0], d.c[1], 0.f), mid = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < n; i++) mid = add(mid, sub(hips.p[i], mul(go, (float)i / (float)n)));
    mid = mul(mid, 1.f / (float)n);
    for (size_t i = 0; i <= n; i++) {
        Pose p = out.p[i];
        V3 root = member_at(f, p, 0).t;
        Trs at = member_at(f, p, pelvis);
        at.t = sub(sub(at.t, mul(go, (float)i / (float)n)), v3(mid.c[0] - root.c[0], mid.c[1] - root.c[1], 0.f));
        member_global(f, p, pelvis, &at);
    }
    // What the floor made a little different goes over into how it begins.
    Pose first = member_copy(m, out.p[0]);
    size_t soft = n / 5 < 1 ? 1 : n / 5 > 8 ? 8 : n / 5;
    for (size_t i = n + 1 - soft; i <= n; i++) { float x = (float)(i + soft - n) / (float)soft; mixed_in(out.p[i], first, x * x * (3.f - 2.f * x)); }
    *goes = go;
    return out;
}

// ---- what is behind it to sit on
typedef struct { const Placed *at; const Stage *stage; float top; } Behind;
static const float NOTHING = -3.40282347e+38f;
static float tall(const Behind *q, float x, float y) {
    V3 p = add(world(q->at, v3(x, y, 0.f)), v3(0.f, 0.f, q->top));
    float o = NOTHING, z;
    for (size_t k = 1; k <= q->stage->things.n; k++) if (stage_under(q->stage, k, p, &z)) o = mostf(o, z);
    return o;
}
typedef struct { float from, to, high; } Run;
/// The skin of the seat reaches behind the hips: they are over its front half, a hand from its edge.
static float over_run(const Run *r, float hips, float w) { float mid = (r->from + r->to) / 2.f; return withinf(hips, leastf(r->from + 0.10f * w, mid), mostf(r->to - 0.06f * w, mid)); }
/// A plain block to sit on.
static Mesh a_seat(Mem *m, V3 at, Quat yaw, V3 size) {
    static const Tri TRIS[12] = {{{0, 2, 1}}, {{1, 2, 3}}, {{4, 5, 6}}, {{5, 7, 6}}, {{0, 1, 4}}, {{1, 5, 4}}, {{2, 6, 3}}, {{3, 6, 7}}, {{0, 4, 2}}, {{2, 4, 6}}, {{1, 3, 5}}, {{3, 7, 5}}};
    V3s p = {0};
    Tris t = {0};
    for (int i = 0; i < 8; i++) PUSH(m, p, add(at, quat_turn(yaw, v3((i & 1 ? 0.5f : -0.5f) * size.c[0], (i & 2 ? 0.5f : -0.5f) * size.c[1], (i & 4 ? 0.5f : -0.5f) * size.c[2]))));
    for (int i = 0; i < 12; i++) PUSH(m, t, TRIS[i]);
    return mesh_of_tris(m, p, t);
}
static bool find_seat(Mem *mem, Mem *m, Clip *c, const Placed *at, GoPlan *p, const RGo *go, float floor, const char **why) {
    const GoSize *s = p->b;
    const Stage *stage = stage_of(c);
    // Under where its hips would be, or as near to that as a step or two.
    float back = stood(p).c[1], hips = back + s->thigh * 0.98f, w = s->whole, least_ = 0.12f * w, most_ = (s->shin + s->ankle) * 1.35f;
    Behind q = {at, stage, s->high * 1.05f};
#define SITS(z) ((z) - floor > least_ && (z) - floor <= most_)
    float found = tall(&q, 0.f, hips);
    if (!go->on.is) {
        // Over how much of its depth it is about as high as where it is highest there.
        LIST(Run, Runs);
        Runs runs = {0};
        for (int i = -24; i <= 40; i++) {
            float y = hips + (float)i * 0.02f * w;
            if (!(y > back + 0.05f * w)) continue;
            float z = tall(&q, 0.f, y);
            if (!SITS(z)) continue;
            Run *r = runs.n ? &runs.p[runs.n - 1] : NULL;
            if (r && y - r->to < 0.03f * w && fabsf(z - r->high) < 0.07f * w) { r->to = y; r->high = mostf(r->high, z); } else PUSH(m, runs, (Run){y, y, z});
        }
        const Run *best = NULL;
        for (size_t i = 0; i < runs.n; i++) {
            const Run *r = &runs.p[i];
            float off = fabsf(over_run(r, hips, w) - hips);
            if (r->to - r->from > 0.08f * w && off <= 0.5f * w && (!best || rank(off) < rank(fabsf(over_run(best, hips, w) - hips)))) best = r;
        }
        if (best) {
            found = best->high;
            p->shift = over_run(best, hips, w) - hips;
            if (fabsf(p->shift) < 0.02f * w) p->shift = 0.f;
        } else if (stage->things.n && found == NOTHING) {
            // There is something, and not there: it would sit down on the floor before it.
            const StageThing *near = NULL;
            V3 where = v3(0.f, 0.f, 0.f);
            for (size_t i = 0; i < stage->things.n; i++) {
                const StageThing *t = stage->things.p[i];
                V3 v = quat_turn(quat_inv(at->yaw), sub(mul(add(t->lo, t->hi), 0.5f), at->origin));
                if (SITS(t->hi.c[2]) && v.c[1] > -0.1f * w && fabsf(v.c[0]) < 1.5f * w && v.c[1] < 2.2f * w && (!near || rank(len(v)) < rank(len(where)))) { near = t; where = v; }
            }
            if (near) {
                V3 to = world(at, v3(0.f, hips, 0.f));
                *why = rig_words(mem, "go(\"sit\"): %s is not behind it: its middle is %.2f m to its %s and %.2f m back, and it sits down %.2f m back. Have the middle of the seat at (%.2f, %.2f), or say on=0 for the floor",
                    rig_quoted(m, near->name), (double)fabsf(where.c[0]), where.c[0] > 0.f ? "left" : "right", (double)where.c[1], (double)hips, (double)to.c[0], (double)to.c[1]);
                return false;
            }
        }
    }
    p->seat = (go->on.is ? (float)go->on.v : found > NOTHING ? found : 0.f) - floor;
    // How much of it there is to either side, for a hand.
    float y = hips + p->shift;
    for (int k = 0; k < 2; k++) {
        p->wide[k] = 0.f;
        for (int i = 1; i <= 30; i++) { float x = (float)i * 0.02f * w; if (!(fabsf(tall(&q, x * SIDE_OF(k), y) - floor - p->seat) < 0.02f * w)) break; p->wide[k] = x; }
    }
    if (p->seat > most_) { *why = rig_words(mem, "go(\"sit\"): the seat is %.2f m high, more than legs of %.2f m sit on", (double)p->seat, (double)(s->thigh + s->shin)); return false; }
    if (go->on.is && (float)go->on.v - floor > 0.05f * w && found == NOTHING) {
        // Nothing stands there: what it sits on is only as high as said, for its skin to rest on.
        Mesh block = a_seat(m, world(at, v3(0.f, back + s->thigh * 1.1f, p->seat / 2.f)), at->yaw, v3(0.55f * w, 0.45f * w, p->seat));
        Stage own = stage_copy(mem, stage);
        stage_put(mem, &own, "seat", &block, false);
        stage_give(mem, c, &own);
    }
    return true;
}

// ---- go()
static double hundredth(double t) { return round(t * 100.) / 100.; }
static Json did_go(Mem *m, RGoTo to, double from, double end) {
    static const char *const NAMES[10] = {"stand", "knee", "kneel", "heels", "sit", "fours", "crawl", "belly", "lie", "back"};
    JsonPairs o = {0};
    member_tell(m, &o, "go", limb_said(SPOT(NAMES, to)));
    member_tell(m, &o, "from", member_real(m, hundredth(from)));
    member_tell(m, &o, "to", member_real(m, hundredth(end)));
    return limb_object(o);
}
typedef struct { Floats rests[2]; } RestsMuch;
static float off_rest(const void *of, size_t hand, size_t i) { return leastf((1.f - AT(((const RestsMuch *)of)->rests[hand], i)) * 2.5f, 1.f); }
static bool went(Mem *mem, Mem *m, const Figure *f, Clip *c, const RGo *moves, size_t many, bool fresh, Pose first, const RoamHelp *help, const char **why) {
    RestParts parts = rest_parts(m, f);
    GoBody body, *b = &body;
    if (!go_body(m, f, parts, b, why)) return false;
    const GoSize *s = &b->size;
    Pose g0 = rig_where(m, f, first);
    // Its own floor: from between its feet, the way its hips face.
    V3 from = lerp(AT(g0, b->legs[0][2]).t, AT(g0, b->legs[1][2]).t, 0.5f);
    float floor = roamed_stands(c);
    GoPlan plan = {.m = m, .b = s, .down = 1, .help = true}, *p = &plan;
    Placed at = {.b = b, .p = p, .first = first, .yaw = quat_yaw(quat_mul(AT(g0, b->pelvis).r, quat_inv(AT(b->rest, b->pelvis).r))), .origin = v3(from.c[0], from.c[1], floor), .names = moved_plains(m, f)};
#define OWN(v) quat_turn(quat_inv(at.yaw), sub(v, at.origin))
    bool stands = !(OWN(AT(g0, b->legs[0][0]).t).c[2] < s->high * 0.85f);
    for (int k = 0; k < 2; k++) {
        V3 q = OWN(AT(g0, b->legs[k][2]).t);
        p->spot[k][0] = q.c[0];
        p->spot[k][1] = q.c[1];
        if (q.c[2] > s->ankle + 0.06f * s->whole) stands = false;
    }
    if (!stands) { *why = "go() begins from standing: put it first in the clip, or after a walk that stops; go() after go() goes on from where that one ends"; return false; }
    V3 hip = OWN(lerp(AT(g0, b->legs[0][0]).t, AT(g0, b->legs[1][0]).t, 0.5f));
    PUSH(m, p->hips, (Key){.ease = EASE_STOP, .c = {hip.c[0], hip.c[1], hip.c[2]}});
    PUSH(m, p->trunk, (Key){.ease = EASE_STOP});
    PUSH(m, p->look, (Key){.ease = EASE_STOP});
    for (int k = 0; k < 2; k++) {
        PUSH(m, p->hands[k], (Key){.ease = EASE_STOP, .c = {0.f, 0.f, 0.f, 0.f, 0.f, 0.7f, 0.f}});
        intent_foot(p, k, 0., flat_foot(p, k));
        p->feet[k].p[0].ease = EASE_STOP;
        intent_put(p, "foot", k, 0.);
    }
    Jsons did = {0};
    Breaths breaths = {0}, crept = {0};
    // A loop of crawling is only that: laid a cycle longer at either end, and cut out of the middle.
    bool round_ = false;
    double cut = 0., cut_long = 0.;
#define CREEPS(to) ((to) == GO_TO_CRAWL || (to) == GO_TO_BELLY)
    if (c->looped && fresh && many && CREEPS(moves[many - 1].to)) { *why = "go(\"crawl\") and go(\"belly\") say themselves how long their loop is: give the clip no length, and `speed` and `cycles` here"; return false; }
    for (size_t nth = 0; nth < many; nth++) {
        const RGo *go = &moves[nth];
        double begin = p->now;
        if (p->at == DOWN_STAND || p->at == DOWN_KNEEL) p->down = (int)go->knee;
        p->help = go->hands;
        Down to = DOWN_STAND, way[DOWN_ALL];
        switch (go->to) {
            case GO_TO_STAND: break;
            case GO_TO_KNEE: to = DOWN_KNEE; break;
            case GO_TO_KNEEL: to = DOWN_KNEEL; break;
            case GO_TO_HEELS: to = DOWN_HEELS; break;
            case GO_TO_FOURS: case GO_TO_CRAWL: to = DOWN_FOURS; break;
            case GO_TO_LIE: case GO_TO_BELLY: to = DOWN_FRONT; break;
            case GO_TO_BACK: to = DOWN_BACK; break;
            case GO_TO_SIT:
                if (p->at == DOWN_STAND && !find_seat(mem, m, c, &at, p, go, floor, why)) return false;
                to = p->at == DOWN_FLOOR || (p->at == DOWN_STAND && p->seat < 0.05f * s->whole) ? DOWN_FLOOR : DOWN_SIT;
                break;
        }
        // The seconds shared out as the moves would take them.
        size_t steps = way_to(p->at, to, way);
        double usual = -0.;
        for (size_t i = 0; i < steps; i++) usual += seconds(i ? way[i - 1] : p->at, way[i]);
        for (size_t i = 0; i < steps; i++) { double own = seconds(p->at, way[i]); go_one(p, way[i], go->seconds.is ? go->seconds.v * own / usual : own * s->slow); }
        bool turns = CREEPS(go->to) && c->looped && nth + 1 == many;
        double start = p->now;
        uint32_t cycles = go->cycles + (turns ? 2 : 0);
        if (go->to == GO_TO_CRAWL) crawls(p, (float)go->speed, cycles);
        if (go->to == GO_TO_BELLY) { belly_plan(p, (float)go->speed, cycles); PUSH(m, crept, (Breath){start, p->now}); }
        if (turns) { double one = (p->now - start) / (double)cycles; round_ = true; cut = start + one; cut_long = one * (double)go->cycles; }
        PUSH(mem, did, did_go(mem, go->to, begin, p->now));
        if (go->hold > 0.) {
            PUSH(m, breaths, (Breath){p->now, p->now + go->hold});
            sat_idles(p, p->now, go->hold);
            stays(p, p->now + go->hold, true);
        }
    }
    double fps = (double)c->fps, whole = (double)clip_length(c);
    size_t have = c->frames.n;
    if (fresh && whole + 1e-6 < p->now - 0.5 / fps) { *why = rig_words(mem, "go(): its moves take %.2f s and the clip is %.2f s long: give it no length, or tell the moves their seconds", p->now, whole); return false; }
    if (fresh && whole > p->now) { PUSH(m, breaths, (Breath){p->now, whole}); sat_idles(p, p->now, whole - p->now); stays(p, whole, true); }
    size_t n = place(round(p->now * fps)) + 1;
    while (p->open.n) intent_lift(p, p->open.p[0].part, p->now);
    size_t keep = 0;
    for (size_t i = 0; i < parts.n; i++) if (parts.p[i].skin.n) parts.p[keep++] = parts.p[i];
    parts.n = keep;
    Settling j;
    if (!settle_new(m, f, parts, &j, why)) return false;
    // The floor of it is what it stands on, which may be the top of something.
    Stage stage = *stage_of(c);
    stage.floored = true;
    stage.floor = floor;
    Making q = {.m = m, .f = f, .at = at, .parts = parts, .j = &j, .stage = &stage, .breaths = breaths, .g0 = g0, .n = n, .lead = place(most(round(0.3 * s->slow * fps), 1.)), .fps = fps, .rate = c->fps, .ends = p->at == DOWN_STAND, .threads = help->threads, .c = c};
    SIZED(m, q.over, n);
    FILL(q.over, ((V2){{0.f, 0.f}}));
    Clip own = make(&q);
    // One that is wide or carries much falls past what holds it where a slighter one would not: its hips go over it; where it stood, and where it
    // will, are its own.
    Floats may = {0};
    SIZED(m, may, n);
    for (size_t i = 0; i < n; i++) may.p[i] = quick(leastf((float)i / (float)q.lead, 1.f)) * (q.ends ? quick(leastf((float)(n - 1 - i) / (float)q.lead, 1.f)) : 1.f);
    for (int i = 0; i < 2 && weigh_carried(m, f, &own, b->rest, s->whole, s->slow, q.over, q.lead, may, help->threads); i++) own = make(&q);
    size_t base = fresh || !have ? 0 : have - 1;
    RestsMuch rests;
    Floats laid[2], down[2], held[2];
    // So they are flat a moment before they are there and after they have gone: curled as a hand hangs, their ends would come down through a seat's edge first.
    int64_t soon = (int64_t)ceil(0.3 * s->slow * fps), last = (int64_t)n - 1;
    for (int k = 0; k < 2; k++) {
        Floats lies = {0};
        rests.rests[k] = laid[k] = down[k] = held[k] = (Floats){0};
        SIZED(m, rests.rests[k], n);
        SIZED(m, laid[k], n);
        SIZED(m, down[k], n);
        SIZED(m, held[k], n);
        SIZED(m, lies, n);
        for (size_t i = 0; i < n; i++) {
            float v[7];
            member_along(p->hands[k], 7, (double)i / fps, -1., v);
            laid[k].p[i] = clamp01f(v[4]);
            rests.rests[k].p[i] = clamp01f(v[3]);
            lies.p[i] = clamp01f(v[3]) * clamp01f(v[6]);
            held[k].p[i] = mostf(laid[k].p[i], rests.rests[k].p[i]);
        }
        for (int64_t i = 0; i <= last; i++) {
            float o = 0.f;
            for (int64_t x = i > soon ? i - soon : 0; x <= last && x <= i + soon; x++) o = mostf(o, AT(lies, x) * leastf(2.f * (1.f - (float)(x > i ? x - i : i - x) / (float)soon), 1.f));
            down[k].p[i] = mostf(leastf(o, 1.f - laid[k].p[i]), lies.p[i]);
        }
    }
    // Hands on their way, that hang or are on a thigh keep off a wide body; those on the floor are where they rest.
    clear_hands(m, f, own.frames, own.fps, false, (bool[2]){false, false}, false, (MuchAsk){&rests, off_rest}, help->threads);
    const size_t (*arms)[3] = (const size_t (*)[3])b->arms;
    if (help->lap.on_thighs) help->lap.on_thighs(help->lap.of, m, f, b->rest, own.frames, arms, b->many, laid, false, c->fps);
    // One put down on the floor or a seat with its palm flat has its fingers flat there too.
    if (help->lap.flat) help->lap.flat(help->lap.of, m, f, b->rest, own.frames, arms, b->many, down);
    // On its way from a seat to a lap a hand turns over: in its own time, and no elbow springs round on the way.
    if (help->lap.calm) help->lap.calm(help->lap.of, m, own.frames, arms, b->many, held, 13.f * 30.f / (c->fps * (float)s->slow));
    if (round_) {
        own.frames = rounded(m, f, own.frames, b->pelvis, cut * fps, cut_long * fps, &c->roam.goes);
        // From here on it is as long as that.
        for (size_t i = 0; i < crept.n; i++) crept.p[i] = (Breath){0., cut_long};
        did.n = 0;
        PUSH(mem, did, did_go(mem, moves[many - 1].to, 0., cut_long));
    }
    n = own.frames.n;
    sole_helpers(m, f, &own);
    Poses frames = {0}, copies = member_copies(mem, own.frames);
    SIZED(mem, frames, base + n);
    copy(frames.p, c->frames.p, base * sizeof *frames.p);
    copy(frames.p + base, copies.p, n * sizeof *frames.p);
    c->frames = frames;
    V2s lap = {0};
    SIZED(mem, lap, base + n);
    for (size_t i = 0; i < lap.n; i++) {
        lap.p[i] = i < base && i < c->lap.n ? c->lap.p[i] : (V2){{0.f, 0.f}};
        if (i >= base && !round_) for (int k = 0; k < 2; k++) lap.p[i].c[k] = i - base < laid[k].n ? laid[k].p[i - base] : 0.f;
    }
    c->lap = lap;
    if (c->morphs.n) {
        FloatsList to = {0};
        SIZED(mem, to, base + n);
        for (size_t i = 0; i < to.n; i++) { Floats was = c->morphs.p[i < c->morphs.n ? i : c->morphs.n - 1]; to.p[i] = (Floats){0}; SIZED(mem, to.p[i], was.n); copy(to.p[i].p, was.p, was.n * sizeof(float)); }
        c->morphs = to;
    }
    // It drags itself along: what lies on the floor goes over it.
    double begin = (double)base / fps;
    for (size_t i = 0; i < crept.n; i++) ADDED(mem, c->roam.borne, (BorneTime){(float)(crept.p[i].from + begin), (float)(crept.p[i].to + begin), BORNE_BELLY});
    JsonPairs o = {0};
    member_tell(mem, &o, "moves", (Json){.kind = JSON_LIST, .n = did.n, .list = did.p});
    ADDED(mem, c->did, limb_object(o));
    return true;
}
bool go_moves(Mem *mem, const Figure *f, Clip *c, const RGo *moves, size_t n, bool fresh, Pose first, const RoamHelp *help, const char **why) {
    Mem own;
    mem_open(&own);
    bool ok = went(mem, &own, f, c, moves, n, fresh, first, help, why);
    if (!ok) *why = rig_words(mem, "%s", *why);
    mem_close(&own);
    return ok;
}

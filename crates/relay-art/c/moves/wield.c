#include <float.h>
#include <stdio.h>
#include "moves/moves.h"

const char *const wield_ACTS[21] = {"clear", "tuck", "hold", "aim", "raise", "lower", "fire", "reload", "inspect", "equip", "holster", "melee", "melee_2", "melee_3", "block", "sprint", "walk", "run", "jump", "land", "look"};
#define COUNT(a) (sizeof (a) / sizeof *(a))
static inline float lerpf(float a, float b, float x) { return a + (b - a) * x; }
static bool is_(const char *a, const char *b) { return !strcmp(a, b); }

// ---- ways through time
/// Where it is held: metres of a person from between the shoulders, or from the eye; how far its muzzle is up, to the left and tipped over; how much
/// its end is in the shoulder.
#define LIE(x, y, z, pitch, yaw, roll) (ArmedLie){v3(x, y, z), pitch, yaw, roll, 0.f}
typedef enum { ON_HOLD, ON_PART, ON_BELT, ON_VIEW, ON_STILL } HandOn;       // on_still: where it was when it let go, to the thing
typedef struct { double t; HandOn on; size_t part; ArmedLie view; const char *fingers; bool brings; } HandKey;     // brings: on to the next key it has the part with it
LIST(HandKey, HandKeys);
typedef struct {
    Mem *m, *keep; const Figure *f; Clip *c; Doll d;                        // keep: where what the clip has lies
    const char *what, *kind; bool first, gun, aims, loops, sword, two, pole, bow; float size, power, look[2]; double long_;
    ArmedGun a[2];
    Keys at, turn, seat, body, eye;                                         // the thing; chest and head, pitch yaw roll each; the camera, and ahead
    HandKeys hand[2];
    ArmedLie base[5]; float side_on;
    size_t eye_bone; V3 eyes;
    Trs *parts; bool *moved;                                                // of each bone of the gun, from the gun, at one frame
} Wield;
typedef enum { READY, AIM, RUN, LOW, CLOSE } Base;

/// When each kind of gun has its magazine drawn, gone, home and pressed in, by its own clip (forge/gun_act.c).
typedef struct { const char *kind; double t[4]; } Swap;
static const Swap SWAPS[5] = {{"pistol", {.22, .55, 1.18, 1.42}}, {"sniper", {.62, .92, 1.42, 1.70}}, {"scifi", {.30, .62, 1.12, 1.38}}, {"rifle", {.16, .52, 1.12, 1.38}}, {"smg", {.16, .52, 1.12, 1.38}}};
static const Swap *swap_of(const char *kind) { for (size_t i = 0; i < COUNT(SWAPS); i++) if (is_(SWAPS[i].kind, kind)) return &SWAPS[i]; return NULL; }
/// The gun's own reload begins so late, the hand first has to be there, and goes so much slower than the parts of it alone would; it waits while the
/// hand is at the belt.
#define LATE 0.32
#define SLOWER 1.15
#define FETCH 0.34
static double when(const char *kind, double t) { const Swap *s = swap_of(kind); return LATE + t * SLOWER + (s && t > s->t[1] + 0.03 ? FETCH : 0.); }
static double when_back(const char *kind, double t) {
    const Swap *s = swap_of(kind);
    const double own = (t - LATE) / SLOWER;
    return s && own > s->t[1] + 0.03 ? most(s->t[1] + 0.03, own - FETCH / SLOWER) : own;
}
static void thing(Wield *w, double t, Base base, ArmedLie by, REase e) {
    ArmedLie l = w->base[base];
    l.at = add(l.at, by.at);
    l.pitch += by.pitch; l.yaw += by.yaw; l.roll += by.roll;
    const Quat q = armed_turned(&l, STILL);
    Key k = {t, e, {q.c[0], q.c[1], q.c[2], q.c[3]}};
    if (w->turn.n) { const float *was = w->turn.p[w->turn.n - 1].c; if (was[0] * q.c[0] + was[1] * q.c[1] + was[2] * q.c[2] + was[3] * q.c[3] < 0.f) for (int i = 0; i < 4; i++) k.c[i] = -k.c[i]; }
    PUSH(w->m, w->turn, k);
    PUSH(w->m, w->at, (Key){t, e, {l.at.c[0], l.at.c[1], l.at.c[2]}});
    PUSH(w->m, w->seat, (Key){t, e, {l.seat}});
}
#define THING(t, base, x, y, z, pitch, yaw, roll) thing(w, t, base, LIE(x, y, z, pitch, yaw, roll), EASE_SMOOTH)
#define QUICK(t, base, x, y, z, pitch, yaw, roll) thing(w, t, base, LIE(x, y, z, pitch, yaw, roll), EASE_STOP)
#define BODY(t, ...) PUSH(w->m, w->body, (Key){t, EASE_SMOOTH, {__VA_ARGS__}})
#define EYE(t, ...) PUSH(w->m, w->eye, (Key){t, EASE_SMOOTH, {__VA_ARGS__}})
#define HAND(k, when_, ...) PUSH(w->m, w->hand[k], ((HandKey){.t = when_, .on = __VA_ARGS__}))
static void tells(Wield *w, const char *name, double t, int k) { ADDED(w->keep, w->c->events, (Event){.name = name, .t = (float)t, .long_ = -1.f, .bone = k < 0 ? NULL : AT(w->f->joints, w->d.arms[k][2]).name}); }

/// A quick knock that dies away.
static float knock(double t, double at, double up, double off) { return t <= at ? 0.f : (float)(t < at + up ? soft01((t - at) / up) : exp(-(t - at - up) / off)); }
/// The mean of what is near in time, `wide` frames either way less the further off. In a loop its last frame is its first.
static void smoothed(Mem *m, float *v, size_t n, size_t of, float wide, bool round) {
    Floats was = {0};
    const size_t turn = round && n > 1 ? n - 1 : 0;
    const int64_t far = (int64_t)ceilf(wide * 2.5f);
    if (wide < 0.3f || n < 2) return;
    for (size_t i = 0; i < n * of; i++) PUSH(m, was, v[i]);
    for (size_t i = 0; i < n; i++) for (size_t k = 0; k < of; k++) {
        float all = 0.f, sum = 0.f;
        for (int64_t q = -far; q <= far; q++) {
            int64_t at = (int64_t)i + q;
            at = turn ? remi(at, (int64_t)turn) : at < 0 ? 0 : at >= (int64_t)n ? (int64_t)n - 1 : at;
            const float x = (float)q / wide, by = expf(-0.5f * x * x);
            all += by;
            sum += by * was.p[(size_t)at * of + k];
        }
        v[i * of + k] = sum / all;
    }
}

// ---- how it is held, from between the shoulders or from the eye
static void bases(Wield *w) {
    const ArmedGun *a = &w->a[1];
    for (int i = 0; i < 3; i++) w->base[i] = armed_pose(a, (ArmedHow)i);
    if (!w->first) {
        w->base[LOW] = a->is_long ? LIE(-0.24f, w->side_on > 0.f ? -0.02f : 0.02f, -0.50f, -58.f, -8.f, 0.f) : LIE(-0.215f, 0.03f, -0.60f, -82.f, 0.f, 0.f);
        w->base[CLOSE] = a->is_long ? LIE(-0.10f, -0.27f, -0.10f, 14.f, 24.f, -16.f) : LIE(-0.07f, -0.33f, -0.06f, 24.f, 20.f, -16.f);
        // One with no stock comes up to the eye; the head goes down to one that has.
        if (!a->has_butt) {
            const V3 mid = lerp(AT(w->d.rest, w->d.arms[0][0]).t, AT(w->d.rest, w->d.arms[1][0]).t, 0.5f);
            w->base[AIM].at.c[2] = (w->eyes.c[2] - mid.c[2]) / w->size - a->aim.c[2] / w->size - 0.022f;
        }
        return;
    }
    if (w->gun) {
        w->base[READY] = a->is_long ? LIE(-0.095f, -0.30f, -0.175f, 1.5f, 3.5f, 0.f) : LIE(-0.075f, -0.44f, -0.17f, 2.f, 3.5f, 0.f);
        w->base[AIM] = (ArmedLie){sub(v3(0.f, a->is_long ? -0.17f : a->aim.c[1] - 0.36f, -0.002f), a->aim), 0.f, 0.f, 0.f, 0.f};
        w->base[RUN] = a->is_long ? LIE(-0.115f, -0.27f, -0.235f, 24.f, 50.f, -16.f) : LIE(-0.12f, -0.29f, -0.22f, 34.f, 12.f, 0.f);
        w->base[LOW] = a->is_long ? LIE(-0.16f, -0.16f, -0.62f, -48.f, 12.f, 0.f) : LIE(-0.17f, -0.12f, -0.62f, -74.f, 6.f, 0.f);
        w->base[CLOSE] = a->is_long ? LIE(-0.055f, -0.29f, -0.125f, 14.f, 14.f, -24.f) : LIE(-0.045f, -0.35f, -0.10f, 20.f, 18.f, -24.f);
    } else if (w->sword) {
        w->base[READY] = LIE(-0.17f, -0.42f, -0.205f, 62.f, 24.f, -8.f);
        w->base[AIM] = LIE(-0.12f, -0.36f, -0.12f, 40.f, 66.f, -30.f);
        w->base[RUN] = LIE(-0.22f, -0.32f, -0.27f, 70.f, -4.f, 0.f);
        w->base[LOW] = LIE(-0.20f, -0.14f, -0.62f, 20.f, 40.f, 0.f);
        w->base[CLOSE] = LIE(-0.05f, -0.36f, -0.16f, 74.f, 66.f, -70.f);
        if (w->two) {
            // Two hands on it: before the chest, and what is long points the way it goes.
            w->base[READY] = w->pole ? LIE(-0.15f, -0.16f, -0.27f, 24.f, 20.f, 0.f) : LIE(-0.12f, -0.38f, -0.20f, 58.f, 18.f, -4.f);
            w->base[AIM] = w->pole ? LIE(-0.13f, -0.18f, -0.17f, 30.f, 42.f, 0.f) : LIE(-0.10f, -0.34f, -0.12f, 44.f, 46.f, -12.f);
            w->base[RUN] = w->pole ? LIE(-0.15f, -0.16f, -0.31f, 40.f, 24.f, 0.f) : LIE(-0.15f, -0.32f, -0.25f, 74.f, 10.f, 0.f);
            w->base[LOW] = w->pole ? LIE(-0.17f, -0.10f, -0.66f, 8.f, 18.f, 0.f) : LIE(-0.16f, -0.18f, -0.62f, 40.f, 20.f, 0.f);
            w->base[CLOSE] = w->pole ? LIE(-0.12f, -0.18f, -0.22f, 46.f, 34.f, 0.f) : LIE(-0.07f, -0.36f, -0.18f, 72.f, 30.f, -20.f);
        }
    } else {
        w->base[READY] = LIE(-0.13f, -0.36f, -0.16f, 128.f, 12.f, 0.f);
        w->base[AIM] = LIE(-0.075f, -0.27f, -0.075f, 146.f, 10.f, 0.f);
        w->base[RUN] = LIE(-0.19f, -0.27f, -0.25f, 104.f, 16.f, 0.f);
        w->base[LOW] = LIE(-0.20f, -0.12f, -0.66f, 60.f, 0.f, 0.f);
        w->base[CLOSE] = w->base[READY];
    }
}
static size_t bone(const Wield *w, const char *name) { return w->gun ? rig_joint(w->f, name) : NO_BONE; }

// ---- what is done
/// A hand goes from where it holds to a part and back.
static void hands_on(Wield *w, int k, const char *part, double from, double to, bool brings) {
    const size_t j = bone(w, part);
    if (j == NO_BONE) return;
    HAND(k, from - 0.32, ON_HOLD);
    HAND(k, from, ON_PART, j, .fingers = "cup", .brings = brings);
    HAND(k, to, ON_PART, j, .fingers = "cup");
    HAND(k, to + 0.32, ON_HOLD);
}
static void fire(Wield *w, Base base) {
    const float p = w->power;
    const double L = w->long_;
    THING(0., base, 0, 0, 0, 0, 0, 0);
    THING(L, base, 0, 0, 0, 0, 0, 0);
    tells(w, "shot", 0., 1);
    if (is_(w->kind, "sniper")) {
        // The bolt is worked by the hand that fired, the other keeps it up.
        hands_on(w, 1, "bolt", 0.50, 1.18, false);
        THING(0.36, base, 0, 0, 0, 0, 0, 0);
        THING(0.64, base, 0, 0.012f, -0.012f, 1.5f, -1.f, -5.f * p);
        THING(1.06, base, 0, 0.004f, -0.010f, 1.f, -1.f, -4.f);
        THING(1.44, base, 0, 0, 0, 0, 0, 0);
    } else if (is_(w->kind, "pump")) {
        THING(0.38, base, 0, 0, 0, 0, 0, 0);
        THING(0.54, base, 0, 0.022f, -0.006f, 2.5f, 1.f, -3.f);
        THING(0.76, base, 0, -0.008f, 0, -1.f, 0, 1.f);
        THING(0.98, base, 0, 0, 0, 0, 0, 0);
    }
    // Keys lie in order of time.
}
static void sorted(Keys *k) { for (size_t i = 1; i < k->n; i++) for (size_t q = i; q && k->p[q].t < k->p[q - 1].t; q--) { Key x = k->p[q]; k->p[q] = k->p[q - 1]; k->p[q - 1] = x; } }

static void reload(Wield *w) {
    const char *k = w->kind;
    const double L = w->long_;
    const bool pistol = is_(k, "pistol"), has_mag = bone(w, "magazine") != NO_BONE;
    THING(0., READY, 0, 0, 0, 0, 0, 0);
    BODY(0., 0, 0, 0, 0, 0, 0);
    if (has_mag) {
        const Swap *own = swap_of(k);
        if (!own) own = &SWAPS[3];
        const bool bolt = is_(k, "sniper");
        double t[4];
        for (int q = 0; q < 4; q++) t[q] = when(k, own->t[q]);
        const double back = when(k, own->t[2] - 0.30), belt = (t[1] + back) * 0.5;
        const size_t mag = bone(w, "magazine");
        const double from = bolt ? when(k, 0.46) : t[0];
        if (bolt) hands_on(w, 1, "bolt", when(k, 0.10), when(k, 0.46), false);
        THING(from - 0.02, CLOSE, 0, 0, 0, 0, 0, 0);
        THING(t[0] + 0.12, CLOSE, 0, 0, -0.012f, -2.f, 0, 2.f);
        THING(belt, CLOSE, 0.006f, 0, 0.010f, 5.f, 2.f, -5.f);
        THING(t[2] - 0.05, CLOSE, 0, 0, 0, 2.f, 0, 0);
        QUICK(t[2] + 0.10, CLOSE, 0, 0, 0.018f, 3.f, 0, 1.f);
        THING(t[3], CLOSE, 0, 0, 0, 0, 0, 0);
        HAND(0, most(t[0] - 0.36, 0.), ON_HOLD);
        HAND(0, t[0] - 0.02, ON_PART, mag, .fingers = "cup", .brings = false);
        HAND(0, t[1], ON_PART, mag, .fingers = "cup", .brings = true);
        HAND(0, belt - 0.05, ON_BELT, mag, .fingers = "cup", .brings = true);
        HAND(0, belt + 0.05, ON_BELT, mag, .fingers = "cup", .brings = true);
        HAND(0, back, ON_PART, mag, .fingers = "cup");
        HAND(0, t[2] + 0.22, ON_PART, mag, .fingers = "cup");
        tells(w, "magazine_out", t[0] + 0.06, 0);
        tells(w, "magazine_in", t[2] + 0.18, 0);
        double free_ = t[2] + 0.22;
        // The bolt or the slide is let go by hand.
        const struct { const char *kind, *part; double a, b; } PULL[] = {{"rifle", "bolt", 1.62, 1.86}, {"smg", "bolt", 1.62, 1.86}, {"scifi", "", 1.55, 1.7}, {"pistol", "slide", 1.54, 1.62}, {"sniper", "", 0, 0}};
        for (size_t q = 0; q < COUNT(PULL); q++) if (is_(PULL[q].kind, k)) {
            const size_t j = PULL[q].part[0] ? bone(w, PULL[q].part) : NO_BONE;
            if (j == NO_BONE) break;
            HAND(0, when(k, PULL[q].a) - 0.03, ON_PART, j, .fingers = "claw");
            HAND(0, when(k, PULL[q].b), ON_PART, j, .fingers = "claw");
            free_ = when(k, PULL[q].b);
            THING(when(k, PULL[q].a) - 0.04, CLOSE, 0, 0, -0.01f, -4.f, -4.f, 10.f);
            QUICK(when(k, PULL[q].b) + 0.02, CLOSE, 0, pistol ? -0.012f : 0.012f, -0.01f, -5.f, -4.f, 10.f);
        }
        if (bolt) { hands_on(w, 1, "bolt", when(k, 1.80), when(k, 2.20), false); THING(when(k, 1.90), CLOSE, 0, 0, -0.01f, -4.f, -4.f, 10.f); THING(when(k, 2.2), CLOSE, 0, 0, -0.01f, -4.f, -4.f, 8.f); }
        HAND(0, least(free_ + 0.34, L - 0.04), ON_HOLD);
        tells(w, "reload", most(free_, bolt ? when(k, 2.2) : 0.), 0);
        BODY(from, 7.f, 4.f, 0, 12.f, -4.f, 0);
        BODY(t[3], 7.f, 4.f, 0, 12.f, -4.f, 0);
        EYE(from, 1.f, 0.8f, -1.2f);
        EYE(t[2] - 0.02, 1.2f, 0.8f, -1.2f);
        EYE(t[2] + 0.10, 0.f, 0.6f, -0.4f);
        EYE(t[3], 0.6f, 0.2f, 0.4f);
    } else {
        // Round by round, or what else it is fed with: the left hand on that part, the gun open before it.
        const struct { const char *kind, *part; double a, b; float pitch, roll, z; int hand; } FED[] = {
            {"pump", "round", 0.20, 2.20, 16.f, 30.f, 0.03f, 0}, {"shotgun", "shells", 0.52, 1.54, 6.f, -10.f, 0.f, 0}, {"revolver", "shells", 0.60, 1.74, 34.f, -34.f, 0.02f, 0},
            {"western", "cylinder", 0.44, 3.02, 38.f, 26.f, 0.02f, 0}, {"flintlock", "rod", 0.40, 2.38, 58.f, -10.f, -0.10f, 0}};
        for (size_t q = 0; q < COUNT(FED); q++) if (is_(FED[q].kind, k)) {
            const double a = when(k, FED[q].a), b = when(k, FED[q].b);
            THING(a - 0.10, CLOSE, 0, 0, FED[q].z, FED[q].pitch - 14.f, 0, FED[q].roll);
            THING((a + b) * 0.5, CLOSE, 0.004f, 0, FED[q].z + 0.006f, FED[q].pitch - 10.f, 2.f, FED[q].roll + 3.f);
            THING(b + 0.06, CLOSE, 0, 0, FED[q].z, FED[q].pitch - 14.f, 0, FED[q].roll);
            if (!is_(k, "pump")) hands_on(w, FED[q].hand, FED[q].part, a, b, false);
            else {
                // Three, one after the other: from the tube it goes down for the next, which is there from one frame to the next.
                const size_t part = bone(w, FED[q].part);
                HAND(0, a - 0.32, ON_HOLD);
                for (int i = 0; i < 3 && part != NO_BONE; i++) {
                    const double t = (9. + 40. * i) / 60.;
                    if (i) HAND(0, when(k, t) - 0.004, ON_VIEW, NO_BONE, w->first ? LIE(-0.02f, -0.30f, -0.36f, 60.f, 40.f, 0.f) : LIE(0.02f, -0.28f, -0.42f, 60.f, 40.f, 0.f), "cup");
                    HAND(0, when(k, t + (i ? 0.22 : 0.05)), ON_PART, part, .fingers = "cup");
                    HAND(0, when(k, t + 0.50), ON_PART, part, .fingers = "cup");
                }
                HAND(0, b + 0.32, ON_HOLD);
            }
            tells(w, "reload", b, FED[q].hand);
            BODY(a, 8.f, 4.f, 0, 14.f, -4.f, 0);
            BODY(b, 8.f, 4.f, 0, 14.f, -4.f, 0);
            EYE(a, 1.4f, 0.8f, -1.f);
            EYE(b, 1.4f, 0.6f, -0.8f);
        }
    }
    THING(L, READY, 0, 0, 0, 0, 0, 0);
    BODY(L, 0, 0, 0, 0, 0, 0);
}
static void inspect(Wield *w) {
    const double L = w->long_, u = L / 3.2;
    THING(0., READY, 0, 0, 0, 0, 0, 0);
    if (w->gun || w->sword) {
        const float y = w->two ? 0.25f : w->sword ? 0.4f : 1.f, turned = w->two ? 0.45f : 1.f;
        THING(0.50 * u, CLOSE, 0.03f, 0.f, 0.02f, 4.f, 34.f * y, 26.f * turned);
        THING(1.20 * u, CLOSE, 0.035f, 0.f, 0.025f, 7.f, 38.f * y, 30.f * turned);
        THING(1.85 * u, CLOSE, -0.01f, 0.f, 0.02f, 10.f, -34.f * y, -40.f * turned);
        THING(2.55 * u, CLOSE, -0.01f, w->gun ? -0.02f : 0.f, 0.025f, 12.f, -38.f * y, -44.f * turned);
        if (!w->first) { BODY(0., 0, 0, 0, 0, 0, 0); BODY(0.5 * u, 6.f, 0, 0, 16.f, -4.f, 0); BODY(2.5 * u, 6.f, 0, 0, 16.f, 4.f, 0); BODY(L, 0, 0, 0, 0, 0, 0); }
        if (!w->a[1].is_long && w->gun) { HAND(0, 0.10 * u, ON_HOLD); HAND(0, 0.60 * u, ON_BELT, NO_BONE, .fingers = "relaxed"); HAND(0, 2.55 * u, ON_BELT, NO_BONE, .fingers = "relaxed"); HAND(0, 3.0 * u, ON_HOLD); }
        else if (w->sword && w->d.two == NO_BONE) { HAND(0, 0.60 * u, ON_VIEW, NO_BONE, LIE(-0.02f, -0.40f, -0.15f, 60.f, 70.f, 0.f), "flat"); HAND(0, 2.4 * u, ON_VIEW, NO_BONE, LIE(-0.02f, -0.42f, -0.14f, 60.f, 70.f, 0.f), "flat"); }
        else if (w->gun) { HAND(0, 1.25 * u, ON_HOLD); HAND(0, 1.75 * u, ON_BELT, NO_BONE, .fingers = "relaxed"); HAND(0, 2.50 * u, ON_BELT, NO_BONE, .fingers = "relaxed"); HAND(0, 2.95 * u, ON_HOLD); }
        EYE(0.5 * u, 0.4f, 1.f, 0.6f);
        EYE(2.2 * u, 0.4f, -1.f, -0.6f);
    } else {
        // Its own hands: the backs, then the palms.
        for (int k = 0; k < 4; k++) { const ArmedLie l = k < 2 ? LIE(-0.10f, -0.42f, -0.16f, 92.f, 72.f, 90.f) : LIE(-0.11f, -0.41f, -0.16f, 98.f, -68.f, -90.f); if (!k) HAND(0, 0., ON_VIEW, NO_BONE, w->base[READY], "fist"); HAND(0, (0.60 + 0.70 * k) * u, ON_VIEW, NO_BONE, l, "open"); if (k == 3) HAND(0, L, ON_VIEW, NO_BONE, w->base[READY], "fist"); }
        THING(0.60 * u, READY, 0.03f, -0.06f, 0.f, -36.f, 60.f, 90.f);
        THING(1.30 * u, READY, 0.03f, -0.06f, 0.01f, -36.f, 60.f, 90.f);
        THING(2.00 * u, READY, 0.02f, -0.05f, 0.f, -30.f, -80.f, -90.f);
        THING(2.70 * u, READY, 0.02f, -0.05f, 0.01f, -30.f, -80.f, -90.f);
    }
    THING(L, READY, 0, 0, 0, 0, 0, 0);
}
static void melee(Wield *w, int nth) {
    const double L = w->long_, u = L / 0.80;
    THING(0., READY, 0, 0, 0, 0, 0, 0);
    double hit = 0.27 * u;
    if (w->gun && w->a[1].is_long && !w->first) {
        // Off the shoulder, and the stock comes round from its right at the height of a jaw, the muzzle back past its left ear.
        w->base[CLOSE] = LIE(-0.08f, -0.25f, -0.20f, 34.f, 40.f, -10.f);
        THING(0.15 * u, CLOSE, -0.03f, 0.05f, -0.02f, 0, -14.f, 0);
        QUICK(hit, CLOSE, 0.05f, -0.19f, 0.115f, -14.f, 74.f, 22.f);
        THING(hit + 0.09 * u, CLOSE, 0.08f, -0.18f, 0.105f, -16.f, 86.f, 26.f);
        THING(0.58 * u, CLOSE, 0.f, -0.002f * w->side_on, 0.f, 0, 0, 0);
        BODY(0., 0, 0, 0, 0, 0, 0); BODY(0.15 * u, 0, -18.f, 0, 0, 12.f, 0); BODY(hit, 9.f, 26.f, 0, 4.f, -16.f, 0); BODY(hit + 0.10 * u, 9.f, 30.f, 0, 4.f, -18.f, 0); BODY(L, 0, 0, 0, 0, 0, 0);
    } else if (w->gun && w->a[1].is_long) {
        // The stock comes round and up into whoever stands there.
        THING(0.15 * u, READY, -0.05f, 0.09f, 0.03f, 14.f, -20.f, -10.f);
        QUICK(hit, READY, 0.10f, -0.09f, 0.095f, 30.f, 66.f, 52.f);
        THING(hit + 0.09 * u, READY, 0.12f, -0.08f, 0.085f, 28.f, 73.f, 55.f);
        BODY(0., 0, 0, 0, 0, 0, 0); BODY(0.15 * u, 0, -14.f, 0, 0, 0, 0); BODY(hit, 7.f, 24.f, 0, 4.f, 0, 0); BODY(hit + 0.10 * u, 7.f, 26.f, 0, 4.f, 0, 0); BODY(L, 0, 0, 0, 0, 0, 0);
    } else if (w->gun) {
        THING(0.15 * u, READY, -0.09f, 0.14f, 0.12f, 60.f, -30.f, -10.f);
        QUICK(hit, READY, 0.05f, -0.08f, 0.07f, 6.f, 40.f, -76.f);
        THING(hit + 0.10 * u, READY, 0.13f, 0.f, 0.f, -10.f, 70.f, -80.f);
        HAND(0, 0., ON_HOLD); HAND(0, 0.16 * u, ON_VIEW, NO_BONE, w->first ? LIE(-0.17f, -0.24f, -0.22f, 100.f, 10.f, 0.f) : LIE(-0.12f, -0.30f, -0.20f, 100.f, 10.f, 0.f), "fist");
        HAND(0, hit + 0.12 * u, ON_VIEW, NO_BONE, w->first ? LIE(-0.17f, -0.24f, -0.22f, 100.f, 10.f, 0.f) : LIE(-0.12f, -0.30f, -0.20f, 100.f, 10.f, 0.f), "fist"); HAND(0, L - 0.05, ON_HOLD);
        BODY(0., 0, 0, 0, 0, 0, 0); BODY(0.15 * u, -2.f, -16.f, 0, 0, 0, 0); BODY(hit, 9.f, 18.f, 0, 4.f, 0, 0); BODY(hit + 0.10 * u, 9.f, 22.f, 0, 4.f, 0, 0); BODY(L, 0, 0, 0, 0, 0, 0);
    } else if (w->sword) {
        // From its right to its left, back, and down from above.
        static const struct { ArmedLie wind, hit, out; } CUT[3] = {
            {{{{-0.13f, 0.12f, 0.24f}}, 14.f, -62.f, -52.f, 0.f}, {{{0.15f, -0.14f, 0.10f}}, -58.f, -6.f, -76.f, 0.f}, {{{0.36f, 0.04f, -0.04f}}, -76.f, 76.f, -84.f, 0.f}},
            {{{{0.34f, 0.10f, 0.14f}}, -30.f, 82.f, 92.f, 0.f}, {{{0.15f, -0.14f, 0.10f}}, -58.f, -10.f, 94.f, 0.f}, {{{-0.08f, 0.06f, 0.f}}, -66.f, -96.f, 96.f, 0.f}},
            {{{{0.07f, 0.14f, 0.36f}}, 56.f, -10.f, 8.f, 0.f}, {{{0.13f, -0.16f, 0.12f}}, -64.f, -18.f, 8.f, 0.f}, {{{0.14f, -0.04f, -0.12f}}, -104.f, -16.f, 8.f, 0.f}}};
        static const struct { ArmedLie wind, hit, out; } BOTH[3] = {
            {{{{0.04f, 0.05f, 0.14f}}, 42.f, -32.f, -22.f, 0.f}, {{{0.12f, -0.10f, 0.05f}}, -54.f, -12.f, -40.f, 0.f}, {{{0.20f, 0.04f, -0.06f}}, -62.f, 22.f, -30.f, 0.f}},
            {{{{0.20f, 0.08f, 0.12f}}, 16.f, 34.f, 44.f, 0.f}, {{{0.12f, -0.10f, 0.05f}}, -54.f, -14.f, 60.f, 0.f}, {{{0.04f, 0.04f, -0.04f}}, -60.f, -58.f, 62.f, 0.f}},
            {{{{0.10f, 0.12f, 0.30f}}, 62.f, -16.f, 4.f, 0.f}, {{{0.12f, -0.12f, 0.10f}}, -58.f, -16.f, 4.f, 0.f}, {{{0.12f, 0.f, -0.08f}}, -88.f, -16.f, 4.f, 0.f}}};
        // A thrust, a swing from its right, and one from above.
        static const struct { ArmedLie wind, hit, out; } POLE[3] = {
            {{{{0.f, 0.14f, 0.01f}}, -6.f, -4.f, 0.f, 0.f}, {{{0.05f, -0.24f, 0.09f}}, -18.f, -14.f, 0.f, 0.f}, {{{0.05f, -0.22f, 0.08f}}, -17.f, -13.f, 0.f, 0.f}},
            {{{{-0.03f, 0.04f, 0.04f}}, 14.f, -34.f, -6.f, 0.f}, {{{0.05f, -0.10f, 0.07f}}, -20.f, -6.f, -26.f, 0.f}, {{{0.08f, -0.03f, 0.03f}}, -24.f, 14.f, -28.f, 0.f}},
            {{{{0.02f, 0.06f, 0.10f}}, 44.f, -14.f, 0.f, 0.f}, {{{0.05f, -0.12f, 0.08f}}, -22.f, -16.f, 0.f, 0.f}, {{{0.05f, -0.06f, 0.f}}, -42.f, -16.f, 0.f, 0.f}}};
        if (w->two) {
            #define KEY(of) (w->pole ? &POLE[nth].of : &BOTH[nth].of)
            thing(w, 0.20 * u, READY, *KEY(wind), EASE_SMOOTH);
            thing(w, hit + 0.02 * u, READY, *KEY(hit), EASE_LINEAR);
            thing(w, 0.40 * u, READY, *KEY(out), EASE_SMOOTH);
            thing(w, 0.48 * u, READY, *KEY(out), EASE_SMOOTH);
            #undef KEY
        } else {
        const ArmedLie *l[3] = {&CUT[nth].wind, &CUT[nth].hit, &CUT[nth].out};
        thing(w, 0.18 * u, READY, *l[0], EASE_SMOOTH);
        thing(w, hit + 0.01 * u, READY, *l[1], EASE_LINEAR);
        thing(w, 0.36 * u, READY, *l[2], EASE_OUT);
        ArmedLie rest = *l[2];
        rest.at.c[2] -= 0.02f;
        thing(w, 0.46 * u, READY, rest, EASE_SMOOTH);
        }
    } else {
        // Left, right, and one from below; the hand that does not strike stays before the chin.
        const int k = nth == 0 ? 0 : 1;
        const ArmedLie out = nth == 2 ? LIE(-0.03f, -0.36f, 0.0f, 150.f, 30.f, 0.f) : LIE(-0.03f, -0.47f, -0.07f, 14.f, 78.f, 78.f), back = nth == 2 ? LIE(-0.15f, -0.20f, -0.34f, 96.f, 14.f, 0.f) : LIE(-0.16f, -0.24f, -0.15f, 118.f, 10.f, 0.f);
        const ArmedLie g = w->base[READY], guard = w->base[AIM];
        #define FROM(l, b) LIE((l).at.c[0] - (b).at.c[0], (l).at.c[1] - (b).at.c[1], (l).at.c[2] - (b).at.c[2], (l).pitch - (b).pitch, (l).yaw - (b).yaw, (l).roll - (b).roll)
        if (k) {
            thing(w, 0.13 * u, READY, FROM(back, g), EASE_SMOOTH);
            thing(w, hit, READY, FROM(out, g), EASE_OUT);
            thing(w, hit + 0.06 * u, READY, FROM(out, g), EASE_SMOOTH);
        } else { THING(hit, READY, guard.at.c[0] - g.at.c[0], guard.at.c[1] - g.at.c[1], guard.at.c[2] - g.at.c[2], guard.pitch - g.pitch, 0, 0); THING(hit + 0.08 * u, READY, guard.at.c[0] - g.at.c[0], guard.at.c[1] - g.at.c[1], guard.at.c[2] - g.at.c[2], guard.pitch - g.pitch, 0, 0); }
        HAND(0, 0., ON_VIEW, NO_BONE, g, "fist");
        if (!k) { HAND(0, 0.12 * u, ON_VIEW, NO_BONE, back, "fist"); HAND(0, hit, ON_VIEW, NO_BONE, out, "fist"); HAND(0, hit + 0.06 * u, ON_VIEW, NO_BONE, out, "fist"); }
        else { HAND(0, hit, ON_VIEW, NO_BONE, guard, "fist"); HAND(0, hit + 0.08 * u, ON_VIEW, NO_BONE, guard, "fist"); }
        HAND(0, L, ON_VIEW, NO_BONE, g, "fist");
        #undef FROM
    }
    const float g = nth == 1 ? -1.f : 1.f;
    EYE(0., 0, 0, 0); EYE(0.15 * u, -0.6f, -1.6f * g, -0.8f * g); EYE(hit + 0.02 * u, 1.6f, 1.8f * g, 1.4f * g); EYE(hit + 0.20 * u, 0.8f, 0.9f * g, 0.5f * g); EYE(L, 0, 0, 0);
    THING(L, READY, 0, 0, 0, 0, 0, 0);
    ADDED(w->keep, w->c->events, (Event){.name = "hit", .t = (float)(hit - 0.03 * u), .long_ = (float)(0.10 * u), .bone = AT(w->f->joints, w->d.arms[!w->gun && !w->sword && nth == 0 ? 0 : 1][2]).name});
}
/// The other hand, where nothing it does was told: on what it holds, or at its own place.
static void idle_hand(Wield *w, Base from, Base to, double a, double b) {
    if (w->hand[0].n || w->gun || w->bow) return;
    if (w->d.two != NO_BONE) return;
    if (!w->first) return;
    if (w->sword) {
        const ArmedLie at = LIE(-0.24f, -0.30f, -0.36f, 100.f, 14.f, 0.f), up = LIE(-0.18f, -0.34f, -0.22f, 110.f, 20.f, 0.f);
        const bool shield = w->a[0].is_long;
        HAND(0, a, ON_VIEW, NO_BONE, shield ? up : at, "relaxed");
        HAND(0, b, ON_VIEW, NO_BONE, shield ? up : at, "relaxed");
        return;
    }
    HAND(0, a, ON_VIEW, NO_BONE, w->base[from], from == LOW ? "relaxed" : "fist");
    HAND(0, b, ON_VIEW, NO_BONE, w->base[to], to == LOW ? "relaxed" : "fist");
}
static void hops_(Wield *w, Base rests) {
    const double L = w->long_;
    THING(0., rests, 0, 0, 0, 0, 0, 0);
    EYE(0., 0, 0, 0);
    if (is_(w->what, "jump")) {
        QUICK(0.12 * L, rests, 0, 0, -0.022f, -2.5f, 0, 0);
        THING(0.45 * L, rests, -0.004f, 0, 0.022f, 3.5f, 0, 2.f);
        EYE(0.12 * L, 1.f, 0, 0);
        EYE(0.4 * L, -0.8f, 0, 0);
    } else {
        QUICK(0.24 * L, rests, 0, 0.008f, -0.042f, -5.f, 0, -3.f);
        THING(0.66 * L, rests, 0, 0, 0.006f, 1.f, 0, 0.5f);
        EYE(0.22 * L, 2.4f, 0, 0.6f);
    }
    THING(L, rests, 0, 0, 0, 0, 0, 0);
    EYE(L, 0, 0, 0);
}
/// A bow before the eyes: the left hand has it, the right one the string. Each by the times it is somewhere.
static void bowed(Wield *w) {
    typedef enum { B_READY, B_NOCK, B_DRAWN, B_LET, B_QUIVER, B_LOW, B_RUN, B_SHOWN, B_BACK, B_SHOVE } BowAt;
    static const struct { ArmedLie bow, hand; const char *fingers; } AT_[10] = {
        {{{{-0.15f, -0.46f, -0.235f}}, 74.f, 12.f, 26.f, 0.f}, {{{-0.145f, -0.36f, -0.235f}}, 112.f, 22.f, 0.f, 0.f}, "relaxed"},
        {{{{-0.045f, -0.50f, -0.165f}}, 82.f, 4.f, 20.f, 0.f}, {{{-0.050f, -0.305f, -0.165f}}, 100.f, 24.f, 0.f, 0.f}, "fist"},
        {{{{-0.020f, -0.60f, -0.085f}}, 90.f, 0.f, 12.f, 0.f}, {{{-0.095f, -0.185f, -0.085f}}, 98.f, 8.f, 0.f, 0.f}, "fist"},
        {{{{-0.020f, -0.63f, -0.070f}}, 84.f, 0.f, 10.f, 0.f}, {{{-0.150f, -0.130f, -0.080f}}, 104.f, -8.f, 0.f, 0.f}, "open"},
        {{{{-0.060f, -0.53f, -0.170f}}, 80.f, 6.f, 20.f, 0.f}, {{{-0.215f, -0.060f, -0.060f}}, 120.f, 0.f, 0.f, 0.f}, "fist"},
        {{{{-0.200f, -0.18f, -0.640f}}, 40.f, 10.f, 20.f, 0.f}, {{{-0.200f, -0.12f, -0.660f}}, 60.f, 0.f, 0.f, 0.f}, "relaxed"},
        {{{{-0.205f, -0.36f, -0.300f}}, 58.f, 26.f, 34.f, 0.f}, {{{-0.180f, -0.27f, -0.265f}}, 108.f, 16.f, 0.f, 0.f}, "fist"},
        {{{{-0.040f, -0.47f, -0.120f}}, 92.f, 58.f, 0.f, 0.f}, {{{-0.150f, -0.34f, -0.270f}}, 112.f, 22.f, 0.f, 0.f}, "relaxed"},
        {{{{-0.040f, -0.47f, -0.120f}}, 96.f, -34.f, 0.f, 0.f}, {{{-0.150f, -0.34f, -0.270f}}, 112.f, 22.f, 0.f, 0.f}, "relaxed"},
        {{{{-0.010f, -0.60f, -0.110f}}, 60.f, -40.f, 40.f, 0.f}, {{{-0.150f, -0.30f, -0.200f}}, 116.f, 18.f, 0.f, 0.f}, "fist"}};
    const double L = w->long_;
    const char *what = w->what;
    #define BOW(t, a) do { HAND(0, t, ON_VIEW, NO_BONE, AT_[a].bow, "fist"); HAND(1, t, ON_VIEW, NO_BONE, AT_[a].hand, AT_[a].fingers); } while (0)
    if (is_(what, "jump") || is_(what, "land")) hops_(w, w->aims ? AIM : READY);
    else { THING(0., READY, 0, 0, 0, 0, 0, 0); THING(L, READY, 0, 0, 0, 0, 0, 0); }
    const BowAt rest = w->aims || is_(what, "aim") || is_(what, "look") ? B_DRAWN : is_(what, "sprint") ? B_RUN : B_READY;
    if (is_(what, "raise")) { BOW(0., B_READY); BOW(0.30 * L, B_NOCK); BOW(0.38 * L, B_NOCK); BOW(0.94 * L, B_DRAWN); BOW(L, B_DRAWN); }
    else if (is_(what, "lower")) { BOW(0., B_DRAWN); BOW(0.55 * L, B_NOCK); BOW(L, B_READY); }
    else if (is_(what, "fire")) {
        const double u = w->aims ? 0. : 0.80;
        if (!w->aims) { BOW(0., B_READY); BOW(0.26, B_NOCK); BOW(0.32, B_NOCK); }
        BOW(u, B_DRAWN); BOW(u + 0.07, B_LET); BOW(u + 0.20, B_LET); BOW(u + 0.50, B_QUIVER); BOW(u + 0.60, B_QUIVER);
        if (w->aims) { BOW(u + 0.92, B_NOCK); BOW(u + 0.98, B_NOCK); BOW(L, B_DRAWN); } else BOW(L, B_READY);
        tells(w, "shot", u + 0.03, 0);
    }
    else if (is_(what, "reload")) { BOW(0., B_READY); BOW(0.32 * L, B_QUIVER); BOW(0.42 * L, B_QUIVER); BOW(0.72 * L, B_NOCK); BOW(0.80 * L, B_NOCK); BOW(L, B_READY); tells(w, "reload", 0.76 * L, 1); }
    else if (is_(what, "equip")) { BOW(0., B_LOW); BOW(L, B_READY); tells(w, "drawn", 0.1 * L, 0); }
    else if (is_(what, "holster")) { BOW(0., B_READY); BOW(L, B_LOW); tells(w, "put_away", 0.9 * L, 0); }
    else if (is_(what, "inspect")) { BOW(0., B_READY); BOW(0.26 * L, B_SHOWN); BOW(0.44 * L, B_SHOWN); BOW(0.62 * L, B_BACK); BOW(0.78 * L, B_BACK); BOW(L, B_READY); }
    else if (!strncmp(what, "melee", 5) || is_(what, "block")) { BOW(0., rest); BOW(0.30 * L, B_SHOVE); BOW(0.42 * L, B_SHOVE); BOW(L, rest); if (!is_(what, "block")) tells(w, "hit", 0.30 * L, 0); }
    else { BOW(0., rest); BOW(L, rest); }
    #undef BOW
}
/// A turn that has the blade go one way and the knuckles near another.
static Quat set_so(V3 blade, V3 knuckles) {
    const V3 b = unit(blade), k = unit(sub(knuckles, mul(b, dot(knuckles, b))));
    const Quat q = quat_between(v3(0.f, -1.f, 0.f), b);
    const V3 has = quat_turn(q, v3(0.f, 0.f, -1.f));
    return quat_norm(quat_mul(quat_axis(b, atan2f(dot(cross(has, k), b), dot(has, k))), q));
}
/// How far out to its left it goes from its hips to its knees as it stands, seen from `from`.
static float hip_out(const Wield *w, Pose p, const Trs *from) {
    const Figure *f = w->f;
    Mem own;
    mem_open(&own);
    Xfs by = {0};
    rig_moves(&own, f, p, &by);
    const float top = member_at(f, p, w->d.pelvis).t.c[2], low = w->d.legs[0][1] == NO_BONE ? top : member_at(f, p, w->d.legs[0][1]).t.c[2];
    const Quat back = quat_inv(from->r);
    float o = 0.f;
    for (size_t i = 0; i < f->skin.n && i < f->mesh.at.n; i++) {
        const size_t j = f->skin.p[i].c[0].bone;
        if (rig_under(f, j, w->d.arms[0][0]) || rig_under(f, j, w->d.arms[1][0])) continue;
        const Xf x = rig_blend(by, &f->skin.p[i]);
        const V3 at = xf_point(&x, f->mesh.at.p[i]);
        if (at.c[2] < top && at.c[2] > low) o = mostf(o, quat_turn(back, sub(at, from->t)).c[0]);
    }
    mem_close(&own);
    return o;
}
/// From outside a sword comes out of what hangs at its left hip, over the front, to where its stance has it; or goes back in.
static void sheathed(Wield *w, bool out) {
    const double L = w->long_;
    const Pose p = w->c->frames.p[0];
    const Trs plain = AT(w->d.rest, w->d.arms[1][2]), hand = member_at(w->f, p, w->d.arms[1][2]), rel = trs_from(&w->a[1].own, &plain), now = trs_then(&hand, &rel), hip = member_at(w->f, p, w->d.pelvis);
    const V3 mid = lerp(member_at(w->f, p, w->d.arms[0][0]).t, member_at(w->f, p, w->d.arms[1][0]).t, 0.5f);
    const size_t head = w->d.neck.n ? w->d.neck.p[w->d.neck.n - 1] : w->d.pelvis;
    const Quat yaw = quat_yaw(quat_norm(quat_mul(member_at(w->f, p, head).r, quat_inv(AT(w->d.rest, head).r))));
    const Trs from = {v3(hip.t.c[0], hip.t.c[1], mid.c[2]), yaw, v3(1.f, 1.f, 1.f)}, own = trs_from(&now, &from);
    // With a shield on the other arm it goes under that. By the hilt: at the hip its blade is down and back, the knuckles to the left; half way it lies before the belly and points where it came from.
    // Beside the hip and the thigh of one who is wide, too.
    V3 lies = v3(mostf(w->two ? 0.185f : 0.165f, hip_out(w, p, &from) / w->size + 0.03f), -0.165f, (hip.t.c[2] - mid.c[2]) / w->size + 0.085f);
    const V3 over = v3(0.02f, w->two ? -0.37f : -0.34f, -0.22f);
    // An arm too short for that has the hilt further ahead and up.
    const size_t *arm = w->d.arms[1];
    const V3 top = member_at(w->f, p, arm[0]).t;
    const float long_ = len(sub(AT(w->d.rest, arm[1]).t, AT(w->d.rest, arm[0]).t)) + len(sub(AT(w->d.rest, arm[2]).t, AT(w->d.rest, arm[1]).t));
    for (int i = 0; i < 20 && len(sub(add(from.t, quat_turn(from.r, mul(lies, w->size))), top)) > 0.97f * long_; i++) { lies.c[1] -= 0.008f; lies.c[2] += 0.008f; }
    const Quat low = set_so(v3(0.12f, 0.50f, -0.86f), v3(1.f, -0.25f, 0.f)), close = w->a[0].is_long ? set_so(v3(0.62f, 0.10f, -0.78f), v3(0.62f, -0.78f, 0.10f)) : set_so(v3(0.74f, 0.62f, -0.22f), v3(0.62f, -0.78f, 0.10f));
    const struct { V3 at; Quat r; } key[4] = {{lies, low}, {lies, low}, {over, close}, {mul(own.t, 1.f / w->size), own.r}};
    const double at[4] = {0., 0.14, 0.52, 1.};
    for (int i = 0; i < 4; i++) {
        const int k = out ? i : 3 - i;
        const double t = L * (out ? at[k] : 1. - at[k]);
        PUSH(w->m, w->at, (Key){t, EASE_SMOOTH, {key[k].at.c[0], key[k].at.c[1], key[k].at.c[2]}});
        PUSH(w->m, w->turn, (Key){t, EASE_SMOOTH, {key[k].r.c[0], key[k].r.c[1], key[k].r.c[2], key[k].r.c[3]}});
        PUSH(w->m, w->seat, (Key){t, EASE_SMOOTH, {0.f}});
    }
    if (w->two) {
        // The left hand is off it, out over the blade as that goes by, and closes on it before him.
        const ArmedLie off = LIE(-0.27f, -0.33f, -0.06f, 40.f, 10.f, 0.f);
        const double a = out ? 0. : 0.30 * L, b = out ? 0.66 * L : L;
        if (!out) HAND(0, 0.04 * L, ON_HOLD);
        HAND(0, a, ON_VIEW, NO_BONE, off, "relaxed"); HAND(0, b, ON_VIEW, NO_BONE, off, "relaxed");
        if (out) HAND(0, 0.96 * L, ON_HOLD);
    }
    tells(w, out ? "drawn" : "put_away", out ? 0.2 * L : 0.84 * L, 1);
}
static bool plan(Wield *w) {
    const char *what = w->what;
    const double L = w->long_;
    const Base rests = w->aims ? AIM : READY;
    #define FROM_TO(a, b) do { THING(0., a, 0, 0, 0, 0, 0, 0); THING(L, b, 0, 0, 0, 0, 0, 0); } while (0)
    if (!w->first && w->sword) sheathed(w, is_(what, "equip"));
    else if (w->bow) bowed(w);
    else if (is_(what, "hold") || is_(what, "tuck") || is_(what, "walk") || is_(what, "run")) FROM_TO(rests, rests);
    else if (is_(what, "aim") || is_(what, "look")) FROM_TO(AIM, AIM);
    else if (is_(what, "sprint")) {
        FROM_TO(RUN, RUN);
        // A short one is in one hand then.
        if (w->gun && !w->a[1].is_long) { const ArmedLie l = w->first ? LIE(-0.18f, -0.26f, -0.27f, 112.f, 16.f, 0.f) : LIE(-0.17f, -0.20f, -0.28f, 100.f, 16.f, 0.f); HAND(0, 0., ON_VIEW, NO_BONE, l, "fist"); HAND(0, L, ON_VIEW, NO_BONE, l, "fist"); }
    }
    else if (is_(what, "raise") || is_(what, "lower")) {
        const bool up = is_(what, "raise");
        THING(0., up ? READY : AIM, 0, 0, 0, 0, 0, 0);
        if (w->first) THING(L * 0.55, up ? READY : AIM, up ? 0.05f : -0.045f, 0.01f, up ? 0.025f : -0.05f, 1.5f, 1.f, up ? 5.f : -4.f);
        THING(L * 0.86, up ? AIM : READY, 0, up ? -0.004f : 0.f, up ? 0.003f : -0.004f, up ? 0.5f : -0.6f, 0, 0);
        THING(L, up ? AIM : READY, 0, 0, 0, 0, 0, 0);
    }
    else if (is_(what, "fire")) fire(w, rests);
    else if (is_(what, "reload")) reload(w);
    else if (is_(what, "inspect")) inspect(w);
    else if (is_(what, "melee")) melee(w, 0);
    else if (is_(what, "melee_2")) melee(w, 1);
    else if (is_(what, "melee_3")) melee(w, 2);
    else if (is_(what, "block")) { THING(0., READY, 0, 0, 0, 0, 0, 0); QUICK(L * 0.30, AIM, 0, 0, 0, 0, 0, 0); THING(L * 0.70, AIM, 0, 0.01f, 0, 0, 0, 0); THING(L, READY, 0, 0, 0, 0, 0, 0); }
    else if (is_(what, "equip") || is_(what, "holster")) {
        const bool out = is_(what, "equip");
        THING(0., out ? LOW : READY, 0, 0, 0, 0, 0, 0);
        THING(L * (out ? 0.62 : 0.34), READY, out ? 0.f : -0.02f, 0.01f, out ? 0.022f : -0.03f, out ? 9.f : -8.f, out ? -2.f : 0.f, out ? -7.f : 4.f);
        THING(L, out ? READY : LOW, 0, 0, 0, 0, 0, 0);
        if (w->gun) {
            if (out) { HAND(0, 0., ON_BELT, NO_BONE, .fingers = "relaxed"); HAND(0, L * 0.30, ON_BELT, NO_BONE, .fingers = "relaxed"); HAND(0, L * 0.80, ON_HOLD); }
            else { HAND(0, L * 0.18, ON_HOLD); HAND(0, L * 0.62, ON_BELT, NO_BONE, .fingers = "relaxed"); HAND(0, L, ON_BELT, NO_BONE, .fingers = "relaxed"); }
        }
        idle_hand(w, out ? LOW : READY, out ? READY : LOW, 0., L);
        tells(w, out ? "drawn" : "put_away", out ? 0.1 * L : 0.9 * L, 1);
    }
    else if (is_(what, "jump") || is_(what, "land")) hops_(w, rests);
    idle_hand(w, is_(what, "sprint") ? RUN : is_(what, "aim") || is_(what, "block") ? AIM : rests, is_(what, "sprint") ? RUN : is_(what, "aim") ? AIM : rests, 0., L);
    sorted(&w->at); sorted(&w->turn); sorted(&w->seat);
    for (size_t i = 1; i < w->turn.n; i++) {
        float *q = w->turn.p[i].c, *was = w->turn.p[i - 1].c, all = 0.f;
        for (int k = 0; k < 4; k++) all += q[k] * was[k];
        if (all < 0.f) for (int k = 0; k < 4; k++) q[k] = -q[k];
    }
    return w->at.n > 0;
}
/// What lives on it all the while: a breath, steps, a shot. A loop's go whole times round.
typedef struct { V3 at; float pitch, yaw, roll, eye[4], chest; } Alive;
static Alive alive(const Wield *w, double t) {
    Alive o = {0};
    const double L = w->long_, u = t / L * TAUd;
    const float s = (float)sin(u), s2 = (float)sin(2. * u), c2 = (float)(1. - cos(2. * u)) * 0.5f, still = is_(w->what, "aim") || is_(w->what, "look") || (w->aims && !is_(w->what, "fire")) ? 0.35f : 1.f;
    if (is_(w->what, "hold") || is_(w->what, "aim") || is_(w->what, "look")) {
        // Two breaths of about three seconds.
        const float g = w->first ? still : still * 0.5f;
        o.at = v3(0.0022f * s * g, 0.f, -0.0042f * c2 * g);
        o.pitch = 0.8f * s2 * g;
        o.yaw = 0.9f * s * g;
        o.roll = 1.1f * s * g;
    } else if (w->first && (is_(w->what, "walk") || is_(w->what, "run") || is_(w->what, "sprint"))) {
        // Two steps: it swings to each side once and down twice.
        const float much = is_(w->what, "walk") ? 1.f : is_(w->what, "run") ? 1.6f : 2.5f, g = much * (w->aims ? 0.22f : 1.f), late = (float)sin(u - 0.6), dip = (float)(0.5 - 0.5 * cos(2. * u - 0.4)) - 0.0395f;
        o.at = v3(0.0095f * s * g, 0.004f * s2 * g, -0.0105f * dip * g);
        o.pitch = -1.0f * dip * g;
        o.yaw = 0.9f * (late + 0.5646f) * g * 0.7f;
        o.roll = 1.3f * s * g;
        o.eye[0] = 0.22f * much * c2;
        o.eye[2] = 0.20f * much * s;
    }
    if (is_(w->what, "fire")) {
        const bool heavy = is_(w->kind, "shotgun") || is_(w->kind, "pump") || is_(w->kind, "sniper");
        const float p = w->power * (heavy ? 1.9f : 1.f), back = knock(t, 0., 0.030, heavy ? 0.10 : 0.055), up = knock(t, 0.008, 0.045, heavy ? 0.15 : 0.085), fades = (float)(1. - soft01(clamp01((t / L - 0.6) / 0.4)));
        const bool one = !w->a[1].is_long;
        o.at = v3(0.f, (one ? 0.020f : 0.017f) * p * back * fades, 0.003f * p * up * fades);
        o.pitch = (one ? 7.f : 1.7f) * p * up * fades;
        o.yaw = -0.35f * p * up * fades;
        o.roll = 0.9f * p * up * fades;
        o.eye[0] = -0.55f * p * up * fades;
        o.eye[2] = 0.25f * p * up * fades;
        o.chest = -1.6f * p * up * fades;
    }
    return o;
}

// ---- where hands go
/// What of the hand goes ahead and what its palm faces, told in some space.
static Quat hand_as(const DollHand *h, V3 ahead, V3 palm) {
    const Quat q = quat_between(h->ahead, unit(ahead));
    const V3 u = flat_on(quat_turn(q, h->palm), unit(ahead)), v = flat_on(palm, unit(ahead));
    return quat_norm(quat_mul(quat_axis(unit(ahead), atan2f(dot(cross(u, v), unit(ahead)), dot(u, v))), q));
}
typedef struct { bool is; V3 lo, hi; } Boxed;
/// How far a bone's own skin goes, from that bone.
static Boxed boxed(const Wield *w, size_t j) {
    Boxed o = {0};
    const Trs at = AT(w->d.rest, j);
    for (size_t v = 0; v < w->f->skin.n && v < w->f->mesh.at.n; v++) {
        if (w->f->skin.p[v].c[0].bone != j) continue;
        const Trs p = trs_at(w->f->mesh.at.p[v]), q = trs_from(&p, &at);
        for (int i = 0; i < 3; i++) { o.lo.c[i] = o.is ? leastf(o.lo.c[i], q.t.c[i]) : q.t.c[i]; o.hi.c[i] = o.is ? mostf(o.hi.c[i], q.t.c[i]) : q.t.c[i]; }
        o.is = true;
    }
    return o;
}
/// How a hand has a part of the gun: its wrist from that part's bone, in the gun's axes, and its turn since rest from the gun's.
static Trs on_part(const Wield *w, int k, size_t j) {
    const DollHand *h = &w->d.hands[k];
    const char *name = AT(w->f->joints, j).name;
    const Boxed b = boxed(w, j);
    const float g = SIDE_OF(k);
    V3 at = lerp(b.lo, b.hi, 0.5f), ahead = v3(-0.25f * g, -0.75f, 0.35f), palm = v3(-g, 0.f, 0.f);
    if (is_(name, "magazine")) {
        const bool in_grip = !w->a[1].is_long;
        at.c[2] = in_grip ? b.lo.c[2] + 0.004f : b.lo.c[2] + (b.hi.c[2] - b.lo.c[2]) * 0.30f;
        if (in_grip) { ahead = v3(-0.45f * g, -0.85f, 0.10f); palm = v3(-0.45f * g, 0.f, 0.9f); }
    } else if (is_(name, "bolt") || is_(name, "slide")) {
        // From above and from its own side, the fingers over it.
        if (k == 1) { ahead = v3(0.35f, -0.70f, 0.1f); palm = v3(0.75f, -0.1f, -0.65f); at.c[0] = b.lo.c[0]; }
        else { ahead = v3(-0.80f, -0.45f, 0.10f); palm = v3(-0.1f, 0.f, -1.f); at.c[2] = b.hi.c[2]; if (is_(name, "slide")) at.c[1] = b.lo.c[1] + (b.hi.c[1] - b.lo.c[1]) * 0.80f; }
    } else if (is_(name, "rod")) { ahead = v3(-0.5f * g, 0.35f, 0.8f); palm = v3(-0.8f * g, 0.f, -0.5f); at.c[1] = b.lo.c[1] + 0.02f; }
    else { ahead = v3(-0.45f * g, -0.55f, 0.60f); palm = v3(-0.7f * g, 0.3f, 0.65f); at.c[2] = b.lo.c[2]; }
    const Quat q = hand_as(h, ahead, palm);
    // What is thin is between the fingers' ends, what is thick in the palm.
    const bool thin = !is_(name, "magazine");
    const V3 grip = thin ? add(mul(h->ahead, 0.135f * w->size), mul(h->palm, 0.030f * w->size)) : h->grip;
    return (Trs){sub(at, quat_turn(q, grip)), q, v3(1.f, 1.f, 1.f)};
}
/// Between which two of its keys a hand is, and how far. Gives how much it has let go.
typedef struct { const HandKey *x, *y; float u; size_t nth; } Letting;
static float step_at(const Wield *w, int k, double t, Letting *o) {
    static const HandKey HOLDS = {.on = ON_HOLD};
    const HandKeys *hk = &w->hand[k];
    size_t b = 0;
    while (b < hk->n && hk->p[b].t <= t) b++;
    const HandKey *x = b ? &hk->p[b - 1] : hk->n ? &hk->p[0] : &HOLDS, *y = b < hk->n ? &hk->p[b] : hk->n ? &hk->p[hk->n - 1] : &HOLDS;
    const float long_ = (float)(y->t - x->t), u = long_ > 0.f ? clamp01f((float)(t - x->t) / long_) : 1.f, quick_ = mostf(1.f, leastf(long_ / 0.27f, 4.f));
    *o = (Letting){x, y, u, b};
    return x->on == ON_HOLD && y->on == ON_HOLD ? 0.f : x->on == ON_HOLD ? clamp01f(u * quick_) : y->on == ON_HOLD ? clamp01f((1.f - u) * quick_) : 1.f;
}
typedef struct { Trs thing, belt, view; Quat yaw; const Pose *p; } Now;
static Trs hand_at(const Wield *w, int k, const HandKey *h, const Now *n) {
    const Trs *t = &n->thing;
    if (h->on == ON_HOLD) {
        Trs o;
        if (k == 1) return armed_hand(&w->a[1].in, t);
        if (armed_other(&w->d, &w->a[1], t, n->p, &o)) return o;
        return n->belt;
    }
    if (h->on == ON_BELT) return n->belt;
    if (h->on == ON_VIEW) {
        ArmedLie l = h->view;
        if (!k) { l.at.c[0] = -l.at.c[0]; l.yaw = -l.yaw; l.roll = -l.roll; }
        const Trs lies = armed_lies(&w->a[k], &l, n->view.t, n->view.r, n->view.t, w->size);
        return armed_hand(&w->a[k].in, &lies);
    }
    const Trs s = member_at(w->f, *n->p, w->a[1].socket), j = member_at(w->f, *n->p, h->part), on = trs_from(&j, &s);
    Trs part = trs_then(t, &on);
    // The part's axes are the gun's.
    const Trs grip = on_part(w, k, h->part);
    return trs_then(&part, &grip);
}
/// Two ways lead from one turn to another, and where they are half round apart either is as short: a forearm takes the one with its thumb up.
static float way_round(const Wield *w, int k, Quat a, Quat b) {
    const float d = quat_dot(a, b);
    if (fabsf(d) > 0.64f) return d < 0.f ? -1.f : 1.f;                      // under a hundred degrees
    float up[2];
    for (int i = 0; i < 2; i++) { Quat m; for (int q = 0; q < 4; q++) m.c[q] = a.c[q] + (i ? -b.c[q] : b.c[q]); up[i] = quat_turn(quat_norm(m), w->d.hands[k].thumb).c[2]; }
    return up[1] > up[0] ? -1.f : 1.f;
}
static Quat turned_so(Quat a, Quat b, float u, float side) {
    const float d = withinf(quat_dot(a, b) * side, -0.999f, 1.f), g = acosf(d), all = sinf(g);
    if (d > 0.9995f) return quat_slerp(a, b, u);
    const float x = sinf((1.f - u) * g) / all, y = sinf(u * g) / all * side;
    Quat o;
    for (int i = 0; i < 4; i++) o.c[i] = a.c[i] * x + b.c[i] * y;
    return quat_norm(o);
}
/// From one place to the next, out round the gun a little.
static Trs between(int k, const Wield *w, const Trs *a, const Trs *b, float x, float side) {
    const float u = soft01f(x), far = len(sub(b->t, a->t)), out = sinf(PIf * u) * leastf(far * 0.16f, 0.05f * w->size);
    return (Trs){add(lerp(a->t, b->t, u), v3(SIDE_OF(k) * out * 0.7f, 0.f, k ? out * 0.4f : -out * 0.7f)), turned_so(a->r, b->r, u, side), v3(1.f, 1.f, 1.f)};
}
static Quat as_told(const void *of, V3 ahead) { (void)ahead; return *(const Quat *)of; }
/// How far out an elbow is for the wrist to be bent least, near how an arm hangs that holds something before it.
static float elbow_for(const Wield *w, int k, V3 from, const Trs *hand, Quat yaw, float like) {
    const size_t *a = w->d.arms[k];
    const float la = len(sub(AT(w->d.rest, a[1]).t, AT(w->d.rest, a[0]).t)), lb = len(sub(AT(w->d.rest, a[2]).t, AT(w->d.rest, a[1]).t));
    const V3 v = sub(hand->t, from), way = unit(v), ahead = quat_turn(hand->r, w->d.hands[k].ahead);
    const float far = withinf(len(v), fabsf(la - lb) + 0.01f, (la + lb) * 0.995f), along = (la * la - lb * lb + far * far) / (2.f * far), off = sqrtf(mostf(la * la - along * along, 0.f));
    float best = like, least_ = FLT_MAX;
    for (float e = like - 48.f; e <= like + 78.f; e += 6.f) {
        const V3 joint = add(mul(way, along), mul(doll_pole(&w->d, k, way, e, yaw), off)), fore = unit(sub(mul(way, far), joint));
        const float bent = to_degrees(acosf(withinf(dot(fore, ahead), -1.f, 1.f))), over = mostf(bent - 14.f, 0.f), heel = k ? mostf(-to_degrees(asinf(withinf(dot(fore, quat_turn(hand->r, w->d.hands[1].thumb)), -1.f, 1.f))) - 4.f, 0.f) : 0.f;
        // And its forearm is rolled no further than one goes; nor does what it holds tip out of it, its heel into the wrist.
        const Quat r = quat_mul(quat_inv(doll_easy(&w->d, k, fore, unit(sub(joint, mul(way, along))))), hand->r);
        const V3 line = unit(sub(AT(w->d.rest, a[2]).t, AT(w->d.rest, a[1]).t));
        const float roll = remf(to_degrees(2.f * atan2f(dot(v3(r.c[0], r.c[1], r.c[2]), line), r.c[3])) + 180.f, 360.f) - 180.f, round_ = mostf(fabsf(roll) - 60.f, 0.f);
        const float cost = over * over * 0.030f + round_ * round_ * 0.020f + heel * heel * 0.060f + (e - like) * (e - like) * 0.012f;
        if (cost < least_) { least_ = cost; best = e; }
    }
    return best;
}

// ---- the gun's own parts
static void parts_moved(const Wield *w, const RWield *r, Pose p, double t) {
    const double own = is_(w->what, "reload") ? when_back(w->kind, t) : t * (r->gun_long > 0. && is_(w->what, "inspect") ? r->gun_long / w->long_ : 1.);
    for (size_t i = 0; i < r->keys.n; i++) {
        const RActKey *a = &r->keys.p[i];
        const size_t j = rig_joint(w->f, member_text(w->m, a->bone));
        if (j == NO_BONE || j == w->a[1].socket || !rig_under(w->f, j, w->a[1].socket)) continue;
        Keys turns = {0}, places = {0};
        for (size_t k = 0; k < a->keys.n; k++) {
            const RKeyAt *x = &a->keys.p[k];
            if (x->rot.is) {
                Quat q = quat_euler(x->rot.v);
                if (turns.n) { const float *was = turns.p[turns.n - 1].c; if (quat_dot((Quat){{was[0], was[1], was[2], was[3]}}, q) < 0.f) q = (Quat){{-q.c[0], -q.c[1], -q.c[2], -q.c[3]}}; }
                PUSH(w->m, turns, (Key){x->t, x->ease, {q.c[0], q.c[1], q.c[2], q.c[3]}});
            }
            if (x->at.is) PUSH(w->m, places, (Key){x->t, x->ease, {(float)x->at.v.c[0], (float)x->at.v.c[1], (float)x->at.v.c[2]}});
        }
        // Told in the gun's axes, which are its socket's.
        const Trs s = AT(w->d.rest, w->a[1].socket), rest = trs_from(&AT(w->d.rest, j), &s), up = trs_from(&AT(w->d.rest, AT(w->f->joints, j).parent), &s);
        if (turns.n) { Quat q; member_along(turns, 4, own, -1., q.c); AT(p, j).r = quat_norm(quat_mul(AT(w->f->joints, j).rest.r, quat_mul(quat_inv(rest.r), quat_mul(quat_norm(q), rest.r)))); }
        if (places.n) AT(p, j).t = add(AT(w->f->joints, j).rest.t, quat_turn(quat_inv(up.r), mul(limb_along3(places, own, -1.), 1.f)));
    }
}

// ---- laid on the clip
/// The way out of a round thing for a point in it, as far as that is.
static V3 out_of(V3 p, V3 a, V3 b, float r) {
    const V3 v = sub(b, a), off = sub(p, add(a, mul(v, clamp01f(dot(sub(p, a), v) / mostf(dot(v, v), 1e-9f)))));
    return mul(unit(off), mostf(r - len(off), 0.f));
}
static void body_bent(const Wield *w, Pose p, const float b[6], Quat yaw) {
    const Doll *d = &w->d;
    if (!d->neck.n) return;
    const size_t head = d->neck.p[d->neck.n - 1];
    const Quat was = quat_norm(quat_mul(member_at(w->f, p, head).r, quat_inv(AT(d->rest, head).r)));
    for (size_t i = 0; i < d->spine.n; i++) {
        const float by = 1.f / (float)d->spine.n;
        member_give(d->rest, p, d->spine.p[i], quat_mul(turn_by(ZWAY, b[1] * by), quat_mul(turn_by(YWAY, b[2] * by), turn_by(XWAY, b[0] * by))));
    }
    const Quat own = quat_mul(quat_inv(yaw), was);
    doll_gaze(d, p, quat_norm(quat_mul(yaw, quat_mul(quat_mul(turn_by(ZWAY, b[4]), quat_mul(turn_by(YWAY, b[5]), turn_by(XWAY, b[3]))), own))));
}
double wield_long(const RWield *r) {
    char what[16], kind[16];
    snprintf(what, sizeof what, "%.*s", r->what.n < 15 ? (int)r->what.n : 15, r->what.p);
    snprintf(kind, sizeof kind, "%.*s", r->weapon.n < 15 ? (int)r->weapon.n : 15, r->weapon.p);
    if (r->seconds.is) return r->seconds.v;
    if (recipe_is(r->weapon, "bow")) {
        static const struct { const char *what; double t; } B[] = {{"raise", 0.85}, {"lower", 0.55}, {"reload", 1.15}, {"equip", 0.70}, {"holster", 0.55}, {"melee", 0.70}};
        for (size_t i = 0; i < COUNT(B); i++) if (is_(B[i].what, what)) return B[i].t;
        if (is_(what, "fire")) return recipe_is(r->pose, "aim") ? 1.55 : 1.85;
    }
    if (is_(what, "reload")) return most(when(kind, r->gun_long) + 0.22, 1.2);
    if (is_(what, "fire")) return most(r->gun_long, 0.42) + (recipe_is(r->weapon, "sniper") ? 0.30 : 0.);
    static const struct { const char *what; double t; } T[] = {{"aim", 6.}, {"hold", 6.}, {"look", 1. / 15.}, {"raise", 0.26}, {"lower", 0.26}, {"inspect", 3.6}, {"equip", 0.62}, {"holster", 0.48}, {"walk", 1.04}, {"run", 0.76}, {"sprint", 0.62}, {"jump", 0.70}, {"land", 0.42}, {"block", 0.70}};
    for (size_t i = 0; i < COUNT(T); i++) if (is_(T[i].what, what)) return T[i].t;
    return 0.80;
}
/// How far its skin stands off the line of a bone to the next, most of it; `or_`: where there is none.
static float thick(Mem *m, const Figure *f, Pose rest, size_t a, size_t b, float or_) {
    Floats far = {0};
    const V3 from = AT(rest, a).t, v = sub(AT(rest, b).t, from);
    const float all = mostf(dot(v, v), 1e-9f);
    for (size_t i = 0; i < f->skin.n; i++) {
        const Hang *h = &f->skin.p[i];
        if (h->c[0].bone != a || h->c[0].by < 0.6f) continue;
        const float x = dot(sub(f->mesh.at.p[i], from), v) / all;
        if (x > 0.15f && x < 0.8f) PUSH(m, far, len(sub(f->mesh.at.p[i], add(from, mul(v, x)))));
    }
    if (far.n < 8) return or_;
    float sum = 0.f, most_ = 0.f;
    for (size_t i = 0; i < far.n; i++) { sum += far.p[i]; most_ = mostf(most_, far.p[i]); }
    return leastf(0.4f * sum / (float)far.n + 0.6f * most_, 1.4f * or_);
}
/// What a hand holds kept out of its legs, its belly and its head over all the clip does: the arm goes ahead or up with it as far as it takes, a
/// while before and after.
static void kept_out(Wield *w, int k) {
    Mem *m = w->m;
    const Doll *d = &w->d;
    const size_t n = w->c->frames.n, socket = rig_joint(w->f, k ? "grip_r" : "grip_l"), head = d->neck.n ? d->neck.p[d->neck.n - 1] : NO_BONE;
    Mesh hung;
    if (socket == NO_BONE || !d->has_arm[k] || !hold_hung(m, w->f, socket, &hung) || !hung.at.n) return;
    // Some of its points, two fingers apart, as they lie to the hand. What is about the hand is about the arm too.
    const Trs plain = AT(d->rest, d->arms[k][2]);
    V3s some = {0};
    for (size_t i = 0; i < hung.at.n; i++) {
        const V3 v = quat_turn(quat_inv(plain.r), sub(hung.at.p[i], plain.t));
        bool near = !(len(v) > 0.09f * w->size);
        for (size_t q = 0; q < some.n && !near; q++) near = len(sub(some.p[q], v)) < 0.022f * w->size;
        if (!near) PUSH(m, some, v);
    }
    typedef struct { size_t a, b; float r; } Round;
    Round body[10];
    size_t many = 0;
    for (int q = 0; q < 2; q++) { for (int a = 0; a < 2; a++) { const float is = a ? 0.058f : 0.090f; body[many++] = (Round){d->legs[q][a], d->legs[q][a + 1], thick(m, w->f, d->rest, d->legs[q][a], d->legs[q][a + 1], is * w->size) / w->size}; } }
    // Bent up, a thigh is thicker by the hip.
    for (int q = 0; q < 2; q++) body[many++] = (Round){d->legs[q][0], d->legs[q][0], 0.125f};
    if (d->spine.n) body[many++] = (Round){d->pelvis, d->spine.p[d->spine.n / 2], 0.125f};
    if (d->spine.n) body[many++] = (Round){d->spine.p[d->spine.n / 2], d->spine.p[d->spine.n - 1], 0.115f};
    if (head != NO_BONE) body[many++] = (Round){head, head, 0.f};
    // Ahead, up, and to its own side, but for what the other hand is on too.
    Floats deep = {0}, top = {0};
    enum { WAYS_ = 3 };
    SIZED(m, deep, n * WAYS_);
    for (size_t i = 0; i < n; i++) {
        const Pose p = w->c->frames.p[i];
        const Quat faces = quat_norm(quat_mul(AT(d->rest, d->pelvis).r, quat_inv(member_at(w->f, p, d->pelvis).r)));
        const Trs hand = member_at(w->f, p, d->arms[k][2]);
        float most_[WAYS_] = {0.f, 0.f, 0.f};
        for (size_t b = 0; b < many; b++) {
            Trs from = member_at(w->f, p, body[b].a);
            const V3 to = member_at(w->f, p, body[b].b).t;
            // The middle of a skull is over and before its bone.
            const bool skull = body[b].r == 0.f;
            if (skull) from.t = add(from.t, quat_turn(quat_mul(from.r, quat_inv(AT(d->rest, head).r)), v3(0.f, -0.025f * w->size, 0.085f * w->size)));
            for (size_t q = 0; q < some.n; q++) {
                const V3 o = quat_turn(faces, out_of(trs_point(&hand, some.p[q]), from.t, skull ? from.t : to, (skull ? 0.105f : body[b].r) * w->size));
                const float all = len(o);
                if (!(all > 0.f)) continue;
                // Where it would go down or back it goes ahead all the same.
                const float aside = d->two == NO_BONE ? mostf(o.c[0] * SIDE_OF(k), 0.f) : 0.f, up = skull ? 0.f : mostf(o.c[2], 0.f), on = mostf(-o.c[1], aside > 0.4f * all ? 0.f : 0.35f * all), by = all * all / mostf(on * on + up * up + aside * aside, 1e-9f);
                const float go[WAYS_] = {on, up, aside};
                for (int a = 0; a < WAYS_; a++) most_[a] = mostf(most_[a], leastf(go[a] * by, 1.3f * all));
            }
        }
        for (int a = 0; a < WAYS_; a++) deep.p[i * WAYS_ + (size_t)a] = most_[a] * 1.15f;
    }
    const int64_t wide = (int64_t)(0.30f * w->c->fps), last = (int64_t)n - 1;
    #define ROUND(q) (size_t)(w->c->looped && last > 0 ? remi(q, last) : q < 0 ? 0 : q > last ? last : q)
    for (int64_t i = 0; i < (int64_t)n; i++) for (size_t a = 0; a < WAYS_; a++) { float t = 0.f; for (int64_t q = -wide; q <= wide; q++) t = mostf(t, deep.p[ROUND(i + q) * WAYS_ + a]); PUSH(m, top, t); }
    #undef ROUND
    smoothed(m, top.p, n, WAYS_, 0.16f * w->c->fps, w->c->looped);
    // Where it stands at either end another clip goes on: there only as far as is wanted there, whatever its knee does soon.
    const size_t few = n > 8 ? (size_t)mostf(0.24f * w->c->fps, 2.f) : 0;
    for (int end = 0; end < 2 && few && !w->c->looped && n > few; end++) {
        const size_t at = end ? n - 1 : 0, near = end ? n - 4 : 3;
        float quick = 0.f;
        for (int q = 0; q < 2; q++) quick = mostf(quick, len(sub(member_at(w->f, w->c->frames.p[at], d->legs[q][2]).t, member_at(w->f, w->c->frames.p[near], d->legs[q][2]).t)) * w->c->fps / 3.f);
        const float stands_ = 1.f - soft01f(clamp01f(quick / (0.8f * w->size)));
        for (size_t a = 0; a < WAYS_; a++) {
            const float over = (deep.p[at * WAYS_ + a] - top.p[at * WAYS_ + a]) * stands_;
            for (size_t i = 0; i < few; i++) { const size_t q = (end ? n - 1 - i : i) * WAYS_ + a; top.p[q] = mostf(top.p[q] + over * (1.f - soft01f((float)i / (float)few)), leastf(deep.p[q], top.p[q])); }
        }
    }
    for (size_t i = 0; i < n; i++) {
        const float *by = &top.p[i * WAYS_];
        if (!(by[0] + by[1] + by[2] > 0.0005f)) continue;
        const Pose p = w->c->frames.p[i];
        const Quat faces = quat_norm(quat_mul(member_at(w->f, p, d->pelvis).r, quat_inv(AT(d->rest, d->pelvis).r)));
        Trs hand = member_at(w->f, p, d->arms[k][2]);
        hand.t = add(hand.t, quat_turn(faces, v3(by[2] * SIDE_OF(k), -by[0], by[1])));
        member_bend(w->f, p, d->arms[k], hand.t, NULL, 1.f, 0.f);
        member_turned(w->f, p, d->arms[k][2], hand.r, 1.f);
    }
}
/// Its collarbones no further from where they lie as it holds a gun than some degrees.
static void shoulders_down(const Wield *w, Pose p) {
    const Doll *d = &w->d;
    static const float LIE[2][2] = {{2.f, 9.f}, {1.f, 3.f}};
    for (int k = 0; k < 2; k++) {
        const size_t j = d->clav[k];
        if (j == NO_BONE) continue;
        const Trs was = AT(p, j);
        member_give(d->rest, p, j, quat_mul(turn_by(YWAY, -LIE[k][0] * SIDE_OF(k)), turn_by(ZWAY, -LIE[k][1] * SIDE_OF(k))));
        const float off = quat_degrees(quat_mul(quat_inv(AT(p, j).r), was.r)), may = 7.f;
        if (off <= may) AT(p, j) = was; else AT(p, j).r = quat_slerp(AT(p, j).r, was.r, may / off);
    }
}
bool wield_loops(const char *what) { return is_(what, "hold") || is_(what, "aim") || is_(what, "walk") || is_(what, "run") || is_(what, "sprint"); }
const char *wield_stance(const RWield *r) { return r->stance.n ? NULL : !r->weapon.n ? "relaxed" : recipe_is(r->weapon, "bow") ? "bow" : recipe_is(r->weapon, "pistol") || recipe_is(r->weapon, "revolver") || recipe_is(r->weapon, "western") || recipe_is(r->weapon, "flintlock") ? "pistol" : "rifle"; }

bool wield_lay(Mem *mem, const Figure *f, Clip *c, const RWield *r, const char **why) {
    Mem own, *m = &own;
    mem_open(m);
    Wield *w = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *w);
    *w = (Wield){.m = m, .keep = mem, .f = f, .c = c, .what = member_text(mem, r->what), .kind = member_text(mem, r->weapon), .first = r->first, .aims = recipe_is(r->pose, "aim"), .long_ = (double)clip_length(c), .power = (float)r->power,
        .look = {(float)r->look.c[0], (float)r->look.c[1]}, .loops = c->looped};
    w->bow = is_(w->kind, "bow");
    const char *said = NULL;
    const size_t n = c->frames.n;
    if (!doll_new(m, f, &w->d, &said)) { *why = rig_words(mem, "%s", said); mem_close(m); return false; }
    const Doll *d = &w->d;
    if (!d->has_arm[0] || !d->has_arm[1]) { *why = "wield() needs a body with two arms"; mem_close(m); return false; }
    w->size = d->size;
    w->gun = armed_of(d, &w->a[1]);
    // Whose fore end is far ahead of its stock is held more side on, for that arm to come to it.
    Trs fore;
    if (w->gun && w->a[1].has_butt && armed_other(d, &w->a[1], &w->a[1].own, NULL, &fore)) w->side_on = 34.f * clamp01f((w->a[1].butt.c[1] - trs_from(&fore, &w->a[1].own).t.c[1] - 0.93f * doll_long(d, 0)) / (0.30f * doll_long(d, 0)));
    if (!w->gun) { armed_hands(d, 1, &w->a[1]); w->sword = doll_armed(d, 1); }
    armed_hands(d, 0, &w->a[0]);
    Trs far;
    w->two = !w->gun && armed_other(d, &w->a[1], &w->a[1].own, NULL, &far);
    if (w->two) { const Trs own = trs_from(&far, &w->a[1].own); w->pole = own.t.c[1] < -0.16f * w->size; }
    for (size_t i = 0; i < f->holds.n; i++) w->a[0].is_long |= !w->gun && f->holds.p[i]->has_on && !f->holds.p[i]->follows && f->holds.p[i]->hand->side == 0;
    if (is_(w->what, "clear")) {
        for (int k = 0; k < 2; k++) for (size_t i = 0; i < f->holds.n; i++) if (f->holds.p[i]->has_on && !f->holds.p[i]->follows && f->holds.p[i]->hand->side == (size_t)k) { for (int pass = 0; pass < (w->two ? 3 : 2); pass++) kept_out(w, k); break; }
        mem_close(m);
        return true;
    }
    if (!w->gun && !w->first && !(w->sword && (is_(w->what, "equip") || is_(w->what, "holster")))) { *why = "wield() from outside is for a gun: hold one, forge.hold(f, forge.gun(\"rifle\")); a sword has equip and holster, strike() and block(), bare hands strike(\"punch\"); or say first=True"; mem_close(m); return false; }
    if ((is_(w->what, "reload") || is_(w->what, "fire")) && !w->gun && !w->bow) { *why = rig_words(mem, "wield(\"%s\") is for a gun, or a bow, and there is none in its hand", w->what); mem_close(m); return false; }
    w->eye_bone = rig_joint(f, "camera");
    const size_t head = d->neck.n ? d->neck.p[d->neck.n - 1] : d->pelvis;
    w->eyes = w->eye_bone != NO_BONE ? AT(d->rest, w->eye_bone).t : add(AT(d->rest, head).t, v3(0.f, -0.085f * w->size, 0.117f * w->size));
    bases(w);
    plan(w);
    // Which way it looks, and the middle of its shoulders: not every sway of a step goes into what is aimed.
    Floats ways = {0}, mids = {0};
    SIZED(m, ways, n * 2);
    SIZED(m, mids, n * 3);
    const float fps = c->fps;
    if (w->first) c->frames = member_still(mem, f, n);
    else c->frames = member_copies(mem, c->frames);
    Floats bend = {0};
    SIZED(m, bend, n * 6);
    for (size_t i = 0; i < n; i++) {
        const double t = (double)i / (double)fps;
        float *b = &bend.p[i * 6];
        for (int k = 0; k < 6; k++) b[k] = 0.f;
        if (w->body.n) member_along(w->body, 6, t, -1., b);
        const Alive a = alive(w, t);
        b[0] += a.chest;
        if (!w->first && !w->gun) continue;
        if (!is_(w->what, "tuck")) b[1] -= w->side_on;
        // Aimed: over the stock with the cheek, more where the gun is long.
        float up = 0.f, x;
        member_along(w->seat, 1, t, -1., &x);
        const bool to = is_(w->what, "raise"), off = is_(w->what, "lower"), all = is_(w->what, "aim") || is_(w->what, "look") || w->aims;
        up = all ? 1.f : to ? soft01f((float)(t / w->long_)) : off ? 1.f - soft01f((float)(t / w->long_)) : 0.f;
        const bool lng = w->a[1].is_long;
        b[0] += up * (lng ? 5.f : 2.f) - 0.55f * w->look[1];
        // To its right the left arm has the longer way.
        b[1] += w->look[0] * (w->look[0] < 0.f ? 1.f : 0.78f);
        b[2] += up * (lng ? -5.f : 0.f);
        b[3] += up * (lng ? 15.f : 6.f) - w->look[1];
        b[4] += w->look[0];
        b[5] += up * (lng ? 17.f : 5.f) * -1.f;
    }
    Floats elbows[2] = {{0}};
    Quats borne = {0};                                                      // which way up its shoulders are, for the elbows
    LIST(Trs, Trss);
    Trss at[2] = {{0}}, things = {0};
    for (int k = 0; k < 2; k++) { SIZED(m, elbows[k], n); SIZED(m, at[k], n); }
    SIZED(m, things, n);
    for (size_t i = 0; i < n; i++) {
        const Pose p = c->frames.p[i];
        const Quat q = quat_yaw(quat_norm(quat_mul(member_at(f, p, head).r, quat_inv(AT(d->rest, head).r))));
        ways.p[i * 2] = 2.f * q.c[2] * q.c[3];
        ways.p[i * 2 + 1] = q.c[3] * q.c[3] - q.c[2] * q.c[2];
    }
    // Head over heels no head says which way it goes.
    const bool tucks = is_(w->what, "tuck");
    if (tucks) for (size_t i = 1; i < n; i++) for (size_t k = 0; k < 2; k++) ways.p[i * 2 + k] = ways.p[k];
    smoothed(m, ways.p, n, 2, w->first ? 0.f : 0.16f * fps, c->looped);
    for (size_t i = 0; i < n; i++) {
        const Quat yaw = quat_axis(ZWAY, atan2f(ways.p[i * 2], ways.p[i * 2 + 1]));
        // Through its own eyes the shoulders alone are turned to it, the left ahead for what is long.
        const bool lng = (w->gun && w->a[1].is_long) || w->pole;
        if (w->first) body_bent(w, c->frames.p[i], (float[6]){lng ? 13.f : 9.f, lng ? -34.f : w->gun ? -4.f : 0.f, 0.f, 0.f, 0.f, 0.f}, STILL);
        else {
            // Square to where it looks the stock would be in its upper arm: that shoulder goes back.
            if (w->gun && w->a[1].is_long && !w->aims && is_(w->what, "hold") && d->spine.n) {
                const size_t top = d->spine.p[d->spine.n - 1];
                const Quat q = quat_yaw(quat_mul(quat_inv(yaw), quat_mul(member_at(f, c->frames.p[i], top).r, quat_inv(AT(d->rest, top).r))));
                bend.p[i * 6 + 1] += withinf(-20.f - to_degrees(2.f * atan2f(q.c[3] < 0.f ? -q.c[2] : q.c[2], fabsf(q.c[3]))), -26.f, 0.f);
            }
            body_bent(w, c->frames.p[i], &bend.p[i * 6], yaw);
        }
        const V3 a = lerp(member_at(f, c->frames.p[i], d->arms[0][0]).t, member_at(f, c->frames.p[i], d->arms[1][0]).t, 0.5f), h = member_at(f, c->frames.p[i], d->pelvis).t;
        mids.p[i * 3] = a.c[0] - h.c[0];
        mids.p[i * 3 + 1] = a.c[1] - h.c[1];
        mids.p[i * 3 + 2] = a.c[2];
    }
    Floats raw = {0};
    for (size_t i = 0; i < n * 3; i++) PUSH(m, raw, mids.p[i]);
    smoothed(m, mids.p, n, 3, w->first ? 0.f : 0.10f * fps, c->looped);
    Floats let[2] = {{0}};
    for (int k = 0; k < 2; k++) { SIZED(mem, let[k], n); FILL(let[k], 0.f); }
    size_t carried = NO_BONE, key[2] = {0};
    float side[2] = {1.f, 1.f};                                              // for the two keys a hand is between, which way round it goes
    for (size_t i = 0; i < n; i++) {
        const double t = (double)i / (double)fps;
        Pose p = c->frames.p[i];
        const Quat yaw = quat_axis(ZWAY, atan2f(ways.p[i * 2], ways.p[i * 2 + 1]));
        if (w->gun) parts_moved(w, r, p, t);
        const Alive a = alive(w, t);
        ArmedLie l = {0};
        Quat q;
        l.at = limb_along3(w->at, t, -1.);
        member_along(w->turn, 4, t, -1., q.c);
        member_along(w->seat, 1, t, -1., &l.seat);
        // A stock sits in a shoulder that is down, whatever the arms were thrown to before.
        if (w->gun && !w->first) shoulders_down(w, p);
        const V3 h = member_at(f, p, d->pelvis).t, sr = member_at(f, p, d->arms[1][0]).t;
        V3 from = w->first ? w->eyes : v3(h.c[0] + lerpf(raw.p[i * 3], mids.p[i * 3], 0.7f), h.c[1] + lerpf(raw.p[i * 3 + 1], mids.p[i * 3 + 1], 0.7f), lerpf(raw.p[i * 3 + 2], mids.p[i * 3 + 2], 0.6f));
        const Quat view = quat_norm(quat_mul(yaw, quat_mul(turn_by(ZWAY, w->first ? 0.f : w->look[0]), turn_by(XWAY, w->first ? 0.f : -w->look[1]))));
        q = quat_norm(quat_mul(quat_norm(q), quat_mul(turn_by(ZWAY, a.yaw), quat_mul(turn_by(XWAY, -a.pitch), turn_by(YWAY, a.roll)))));
        Trs s = {add(from, quat_turn(view, mul(l.at, w->size))), quat_norm(quat_mul(view, q)), v3(1.f, 1.f, 1.f)};
        if (l.seat > 0.f && !w->first) {
            const size_t top = d->spine.n ? d->spine.p[d->spine.n - 1] : d->pelvis;
            // Thrown back or down it takes the gun along.
            const Quat chest = quat_mul(member_at(f, p, top).r, quat_inv(AT(d->rest, top).r));
            const Quat rel = quat_mul(quat_inv(yaw), chest), tilt = quat_norm(quat_mul(quat_mul(rel, quat_inv(quat_yaw(rel))), quat_inv(turn_by(XWAY, 12.f))));
            if (!w->aims) s.r = quat_norm(quat_mul(quat_mul(yaw, quat_mul(quat_slerp(STILL, tilt, 0.8f * soft01f(clamp01f((quat_degrees(tilt) - 8.f) / 14.f))), quat_inv(yaw))), s.r));
            V3 pocket = armed_pocket(sr, chest, 1, w->size);
            // One whose stock drops lies with more of it on the chest.
            if (w->side_on > 0.f) pocket = add(pocket, quat_turn(view, v3(-0.014f * w->size, -0.026f * w->size, 0.f)));
            const float in = clamp01f(1.f - fabsf(l.at.c[2] - w->base[AIM].at.c[2]) / 0.15f);
            // At the shoulder the stock sits higher and further in, for the eye to come to the sights.
            pocket = add(pocket, quat_turn(view, v3(0.032f * w->size * in, -0.014f * w->size * in, 0.058f * w->size * in)));
            s.t = lerp(s.t, sub(pocket, quat_turn(s.r, w->a[1].butt)), l.seat);
        }
        if (w->gun && !w->first && w->a[1].has_butt && d->spine.n) {
            // The end of a stock stays before the chest, wherever the gun is turned to.
            const V3 low = member_at(f, p, d->spine.p[d->spine.n / 2]).t, top = lerp(sr, member_at(f, p, d->arms[0][0]).t, 0.5f);
            for (int k = 0; k < 6; k++) {
                float in = 0.f;
                for (int q = 0; q < 6; q++) {
                    const V3 end = trs_point(&s, add(w->a[1].butt, v3(0.f, -0.05f * (float)(q / 2) * w->size, (q % 2 ? 0.045f : -0.045f) * w->size)));
                    in = mostf(in, mostf(len(out_of(end, low, top, (w->side_on > 0.f ? 0.140f : 0.128f) * w->size)), len(out_of(end, sr, sr, 0.085f * (1.f - l.seat) * w->size))));
                }
                s.t = add(s.t, quat_turn(view, v3(0.f, -in, 0.f)));
            }
        }
        s.t = add(s.t, quat_turn(view, mul(a.at, w->size)));
        Quat bears = yaw;
        if (tucks && d->spine.n) {
            // Close across the chest, whatever way up that is, from as it goes down till it is on its feet.
            const size_t top = d->spine.p[d->spine.n - 1];
            const Quat chest = quat_norm(quat_mul(member_at(f, p, top).r, quat_inv(AT(d->rest, top).r)));
            const double T = (double)(n - 1) / (double)fps;
            const float in = soft01f(clamp01f((float)((t - 0.10) / 0.26))) * (1.f - soft01f(clamp01f((float)((t - 0.62 * T) / (0.26 * T)))));
            const ArmedLie by = w->a[1].is_long ? LIE(-0.14f, -0.196f - 0.0008f * w->side_on, -0.02f, 14.f, 76.f, 0.f) : LIE(-0.14f, -0.24f, 0.03f, 86.f, 10.f, 0.f);
            const Trs close = {add(lerp(sr, member_at(f, p, d->arms[0][0]).t, 0.5f), quat_turn(chest, mul(by.at, w->size))), armed_turned(&by, chest), v3(1.f, 1.f, 1.f)};
            s = trs_mix(&s, &close, in);
            bears = quat_slerp(yaw, chest, in);
        }
        PUSH(m, borne, bears);
        // What a jump does to the one hand it does to the other.
        const V3 hops = is_(w->what, "jump") || is_(w->what, "land") ? sub(l.at, w->base[w->aims ? AIM : READY].at) : v3(0.f, 0.f, 0.f);
        // Brought as near as the other arm is long, the more the more that hand is on it.
        if (w->gun || d->two != NO_BONE) {
            Letting q0; Trs o;
            const float on = 1.f - soft01f(step_at(w, 0, t, &q0));
            const V3 sl = member_at(f, p, d->arms[0][0]).t;
            for (int k = 0; k < 6 && on > 0.f && armed_other(d, &w->a[1], &s, &p, &o); k++) {
                const V3 v = sub(sl, o.t);
                const float over = mostf(len(v) - doll_long(d, 0) * 0.972f, 0.f) * on * 1.04f;
                // Before the eye it comes straight back and stays where it is seen.
                s.t = add(s.t, w->first ? v3(0.22f * over, over, 0.f) : mul(unit(v), over));
            }
        }
        AT(things, i) = s;
        // The left hip, where the next magazine is.
        const Trs hip = member_at(f, p, d->pelvis);
        const Quat turned = w->first ? STILL : quat_yaw(quat_norm(quat_mul(hip.r, quat_inv(AT(d->rest, d->pelvis).r))));
        const Now now = {.thing = s, .view = {w->first ? add(from, quat_turn(view, mul(add(a.at, hops), w->size))) : from, view, v3(1.f, 1.f, 1.f)}, .yaw = yaw, .p = &p,
            .belt = {add(w->first ? add(w->eyes, v3(0.17f * w->size, -0.12f * w->size, -0.54f * w->size)) : hip.t, quat_turn(turned, mul(w->first ? v3(0.f, 0.f, 0.f) : v3(0.205f, -0.10f, 0.06f), w->size))), quat_mul(turned, hand_as(&d->hands[0], v3(-0.1f, -0.45f, -0.9f), v3(-1.f, 0.f, 0.1f))), v3(1.f, 1.f, 1.f)}};
        for (int k = 0; k < 2; k++) {
            Letting at_;
            const float off = step_at(w, k, t, &at_), u = at_.u;
            const HandKey *x = at_.x, *y = at_.y;
            const size_t b = at_.nth;
            const Trs one = hand_at(w, k, x, &now), two = hand_at(w, k, y, &now);
            if (key[k] != b + 1) { key[k] = b + 1; side[k] = way_round(w, k, one.r, two.r); }
            AT(at[k], i) = x == y ? two : x->on == y->on && x->on == ON_PART && x->part == y->part ? hand_at(w, k, x, &now) : between(k, w, &one, &two, u, side[k]);
            // On its way to a belt and back an arm is never quite straight.
            if (k == 0 && !w->first && !(x->on == ON_HOLD && y->on == ON_HOLD)) {
                const V3 from = member_at(f, p, d->arms[0][0]).t, off = sub(AT(at[0], i).t, from);
                const float far = len(off), near = 0.88f * doll_long(d, 0), room = 0.09f * doll_long(d, 0), much = x->on == ON_HOLD ? u : y->on == ON_HOLD ? 1.f - u : 1.f;
                if (far > near) AT(at[0], i).t = add(from, mul(unit(off), lerpf(far, near + room * tanhf((far - near) / room), much)));
            }
            const bool bare = !w->gun && !w->sword && !w->bow, has = (k == 1 && !bare) || armed_other(d, &w->a[1], &now.thing, &p, &(Trs){0}) || (w->a[0].is_long && !w->gun);
            AT(let[k], i) = w->bow ? (float)k : has ? (w->gun || k == 0 ? soft01f(off) : 0.f) : !w->first && k == 0 ? 0.f : 1.f;
            // Fingers by where it goes; between two things they open.
            if (AT(let[k], i) > 0.f && !(k == 0 && w->a[0].is_long && !w->gun)) {
                Hand hand;
                const char *none;
                if (fingers_of(m, f, AT(f->joints, d->arms[k][2]).name, (Ids){0}, &hand, &none) && fingers_has_fingers(&hand)) {
                    Digits from_, to_, open;
                    // An empty fist, or a hand that is shown.
                    const bool shown = k == 1 && is_(w->what, "inspect");
                    const float low = is_(w->what, "equip") ? 1.f - soft01f(clamp01f((float)(t / w->long_))) : is_(w->what, "holster") ? soft01f(clamp01f((float)(t / w->long_))) : 0.f;
                    if (!x->fingers || !fingers_ready(x->fingers, &from_)) fingers_ready("cup", &from_);
                    if (!y->fingers || !fingers_ready(y->fingers, &to_)) fingers_ready("cup", &to_);
                    fingers_ready("open", &open);
                    Digits now_ = fingers_mix(&from_, &to_, u);
                    if (x != y && !(x->on == y->on && x->part == y->part)) now_ = fingers_mix(&now_, &open, 0.55f * sinf(PIf * u));
                    if (k == 1 && bare) { Digits hang; fingers_ready("fist", &now_); fingers_ready("relaxed", &hang); now_ = fingers_mix(&now_, &hang, low); }
                    if (shown && bare) { Digits flat; fingers_ready("open", &flat); now_ = fingers_mix(&now_, &flat, soft01f(clamp01f((float)(most(least(t, w->long_ - t), 0.) / 0.4)))); }
                    fingers_onto(&hand, f, d->rest, p, &now_, (float[5]){1.f, 1.f, 1.f, 1.f, 1.f});
                }
            }
            if (k == 0 && x->brings) {
                // What it took goes with it.
                carried = x->part;
                const Trs grip = on_part(w, 0, carried), back = trs_from(&TRS_HERE, &grip), part = trs_then(&AT(at[0], i), &back), rel = trs_from(&part, &s);
                const Trs sock = AT(d->rest, w->a[1].socket), up = trs_from(&AT(d->rest, AT(f->joints, carried).parent), &sock), rest = trs_from(&AT(d->rest, carried), &sock);
                const Trs own_ = {rel.t, quat_norm(quat_mul(rel.r, rest.r)), v3(1.f, 1.f, 1.f)};
                AT(p, carried) = trs_from(&own_, &up);
            }
            const V3 joint = member_at(f, p, d->arms[k][0]).t;
            // Too far off to have it: it comes to it when that is near.
            if (k == 0 && (w->gun || d->two != NO_BONE)) AT(let[0], i) = mostf(AT(let[0], i), clamp01f((len(sub(AT(at[0], i).t, joint)) - doll_long(d, 0) * 0.992f) / (0.010f * w->size)));
            AT(elbows[k], i) = elbow_for(w, k, joint, &AT(at[k], i), bears, w->first ? 10.f : w->a[1].is_long ? (k ? 16.f + 0.25f * w->side_on : -4.f) : -4.f);
        }
    }
    float short_ = 0.f;
    for (int k = 0; k < 2; k++) {
        smoothed(m, elbows[k].p, n, 1, (w->first ? 0.07f : 0.13f) * fps, c->looped);
        for (size_t i = 0; i < n; i++) {
            Pose p = c->frames.p[i];
            if (k == 0 && !w->first && !w->gun) continue;
            const V3 joint = member_at(f, p, d->arms[k][0]).t, to = AT(at[k], i).t, out = doll_pole(d, k, unit(sub(to, joint)), AT(elbows[k], i), AT(borne, i));
            doll_reach(d, p, k, to, out, out, (Turning){&AT(at[k], i).r, as_told});
            const float miss = len(sub(member_at(f, p, d->arms[k][2]).t, to));
            if (k == 1 && w->gun) {
                // While that hand is off it the gun stays where it is.
                if (AT(let[1], i) > 0.f) member_global(f, p, w->a[1].socket, &AT(things, i));
                short_ = mostf(short_, miss);
            }
        }
    }
    // A forearm takes half of what the wrist is rolled, and half of a half turn is either way: it goes on the way it went, and is not half round from
    // one frame to the next.
    for (int k = 0; k < 2 && !c->looped; k++) for (size_t i = 1; i < n; i++) {
        if (k == 0 && !w->first && !w->gun) break;
        const size_t *l = d->arms[k];
        const Quat was = AT(c->frames.p[i - 1], l[1]).r, now = AT(c->frames.p[i], l[1]).r;
        if (quat_degrees(quat_mul(now, quat_inv(was))) < 100.f) continue;
        const Quat other = quat_norm(quat_mul(now, quat_axis(unit(f->joints.p[l[2]].rest.t), PIf)));
        if (quat_degrees(quat_mul(other, quat_inv(was))) > 60.f) continue;
        const Trs hand = member_at(f, c->frames.p[i], l[2]);
        AT(c->frames.p[i], l[1]).r = other;
        member_global(f, c->frames.p[i], l[2], &hand);
    }
    if (w->eye_bone != NO_BONE && w->first) for (size_t i = 0; i < n; i++) {
        float e[4] = {0.f};
        const double t = (double)i / (double)fps;
        if (w->eye.n) member_along(w->eye, 4, t, -1., e);
        const Alive a = alive(w, t);
        const Trs rest = AT(d->rest, w->eye_bone), to = {rest.t, quat_norm(quat_mul(quat_mul(turn_by(ZWAY, e[1]), quat_mul(turn_by(YWAY, e[2] + a.eye[2]), turn_by(XWAY, e[0] + a.eye[0]))), rest.r)), rest.s};
        member_global(f, c->frames.p[i], w->eye_bone, &to);
    }
    for (int k = 0; k < 2; k++) {
        Frees o = {0};
        for (size_t i = 0; i < c->free.n; i++) if (c->free.p[i].side != (size_t)k) PUSH(mem, o, c->free.p[i]);
        PUSH(mem, o, (Free){(size_t)k, let[k]});
        c->free = o;
    }
    if (short_ > 0.03f * w->size) ADDED(mem, c->notes, rig_words(mem, "wield(\"%s\"): the right arm is %.0f cm too short for where the gun goes; a shorter gun, or the body turned more to it with look=", w->what, (double)(short_ * 100.f)));
    mem_close(m);
    return true;
}

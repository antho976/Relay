// What a gun does: the parts that move, as clips. Times in seconds; turns in degrees about the bench's axes (the barrel, across, up);
// places in millimetres from rest.
#include "forge/in.h"

const char *const GUN_CLIPS[3] = {"fire", "reload", "inspect"};
#define STROKE 78.                                                          // how far a pump goes
#define NIL {{0., 0., 0.}}
#define F60(n) ((double)(n) / 60.)
typedef struct { double t; D3 to; } Key;
LIST(Key, Keys);
typedef struct { Mem *m; const GunFrame *frame; RActNoSpans acts; double length; } Reel;

static void put(Reel *r, const char *joint, RKeyAts keys) {
    // Another kind may have no such part.
    bool there = false;
    for (size_t i = 0; i < r->frame->joints.n; i++) there |= !strcmp(r->frame->joints.p[i].name, joint);
    if (!there) return;
    for (size_t i = 0; i < keys.n; i++) r->length = most(r->length, keys.p[i].t);
    PUSH(r->m, r->acts, (RActNoSpan){.a = {.is = ACT_KEY, .key = {.bone = recipe_words(joint), .keys = keys}}});
}
/// Turned: (when, about the barrel, across it, up).
static void turned(Reel *r, const char *joint, Keys keys, REase ease) {
    Mem *m = r->m;
    put(r, joint, EACH_OF(RKeyAts, k, keys, (RKeyAt){.t = k.t, .rot = {true, {{k.to.c[1], -k.to.c[0], k.to.c[2]}}}, .ease = ease}));
}
/// Moved: (when, ahead, left, up).
static void slid(Reel *r, const char *joint, Keys keys, REase ease) {
    Mem *m = r->m;
    put(r, joint, EACH_OF(RKeyAts, k, keys, (RKeyAt){.t = k.t, .at = {true, {{k.to.c[1] * 0.001, -k.to.c[0] * 0.001, k.to.c[2] * 0.001}}}, .ease = ease}));
}
#define KEYS(...) ({ Mem *m = r->m; KEPT(Keys, __VA_ARGS__); })
#define TURN(ease, joint, ...) turned(r, joint, KEYS(__VA_ARGS__), ease)
#define GO(ease, joint, ...) slid(r, joint, KEYS(__VA_ARGS__), ease)

static void pull(Reel *r, double t, double by, double back) { TURN(EASE_STOP, "trigger", {0., NIL}, {t, {{0., by, 0.}}}, {back - 0.08, {{0., by, 0.}}}, {back, NIL}); }

/// A pump drawn back and pushed home from `at` on, the bolt with it; the case that was fired thrown out to the right and the next one
/// taken in. Every place on a frame, so that the one is gone before the other is there.
static void rack(Reel *r, double at, bool fired) {
    int32_t from = int_of(round(at * 60.));
    #define F(n) F60(from + (n))
    double far = -STROKE;
    GO(EASE_STOP, "pump", {0., NIL}, {F(0), NIL}, {F(8), {{far, 0., 0.}}}, {F(12), {{far, 0., 0.}}}, {F(22), NIL}, {F(32), NIL});
    far *= 0.94;
    GO(EASE_STOP, "bolt", {0., NIL}, {F(0), NIL}, {F(8), {{far, 0., 0.}}}, {F(12), {{far, 0., 0.}}}, {F(22), NIL}, {F(32), NIL});
    if (!fired) return;
    GO(EASE_LINEAR, "shell", {0., NIL}, {F(8), NIL}, {F(10), {{-6., -52., 16.}}}, {F(13), {{-20., -190., 20.}}}, {F(17), {{-60., -420., -190.}}}, {F(18), {{0., 0., -14.}}}, {F(20), NIL}, {F(32), NIL});
    TURN(EASE_LINEAR, "shell", {0., NIL}, {F(8), NIL}, {F(10), {{0., 0., -44.}}}, {F(13), {{0., 30., -170.}}}, {F(17), {{0., 60., -340.}}}, {F(18), {{0., 0., -360.}}}, {F(32), {{0., 0., -360.}}});
    #undef F
}

/// A magazine out along its own way, gone from sight, and the next one in, pressed home.
static void swap(Reel *r, const double t[4], D2 way, double tilt) {
    double x = way.c[0], z = way.c[1];
    #define D(k) {{x * (k), 0., z * (k)}}
    GO(EASE_SMOOTH, "magazine", {0., NIL}, {t[0], NIL}, {t[0] + 0.10, D(24.)}, {t[1], {{x * 260. - 40., 20., z * 300.}}}, {t[1] + 0.02, {{x * 260. - 60., 60., z * 420.}}}, {t[2] - 0.30, {{x * 220. - 30., 40., z * 320.}}}, {t[2] - 0.02, D(30.)},
        {t[2] + 0.06, D(9.)}, {t[2] + 0.16, D(9.)}, {t[2] + 0.20, D(-1.2)}, {t[3], NIL});
    TURN(EASE_SMOOTH, "magazine", {0., NIL}, {t[0], NIL}, {t[1], {{0., tilt, 0.}}}, {t[2] - 0.30, {{10., tilt * 1.4, 0.}}}, {t[2] - 0.02, {{0., tilt * 0.12, 0.}}}, {t[2] + 0.06, NIL});
    #undef D
}

static void fire(const char *k, Reel *r) {
    if (like(k, "pistol")) {
        pull(r, 0.05, 17., 0.30);
        TURN(EASE_LINEAR, "hammer", {0., NIL}, {0.045, NIL}, {0.06, {{0., 44., 0.}}}, {0.085, {{0., -7., 0.}}}, {0.14, NIL});
        GO(EASE_STOP, "slide", {0., NIL}, {0.06, NIL}, {0.09, {{-36., 0., 0.}}}, {0.105, {{-36., 0., 0.}}}, {0.16, NIL}, {0.32, NIL});
        GO(EASE_STOP, "barrel", {0., NIL}, {0.06, NIL}, {0.075, {{-3.2, 0., -0.6}}}, {0.145, {{-3.2, 0., -0.6}}}, {0.16, NIL});
        TURN(EASE_STOP, "barrel", {0., NIL}, {0.06, NIL}, {0.075, {{0., -1.4, 0.}}}, {0.145, {{0., -1.4, 0.}}}, {0.16, NIL});
    }
    else if (like(k, "revolver") || like(k, "western")) {
        pull(r, 0.17, 21., 0.46);
        TURN(EASE_STOP, "hammer", {0., NIL}, {0.03, NIL}, {0.165, {{0., -36., 0.}}}, {0.175, {{0., -36., 0.}}}, {0.20, NIL}, {0.48, NIL});
        TURN(EASE_STOP, "cylinder", {0., NIL}, {0.03, NIL}, {0.15, {{60., 0., 0.}}}, {0.48, {{60., 0., 0.}}});
    }
    else if (like(k, "shotgun")) { pull(r, 0.05, 14., 0.34); }
    else if (like(k, "pump")) {
        pull(r, 0.05, 15., 0.28);
        rack(r, 0.40, true);
    }
    else if (like(k, "sniper")) {
        pull(r, 0.05, 14., 0.30);
        TURN(EASE_STOP, "bolt", {0., NIL}, {0.42, NIL}, {0.58, {{-62., 0., 0.}}}, {1.06, {{-62., 0., 0.}}}, {1.22, NIL}, {1.3, NIL});
        GO(EASE_STOP, "bolt", {0., NIL}, {0.58, NIL}, {0.76, {{-74., 0., 0.}}}, {0.84, {{-74., 0., 0.}}}, {1.06, NIL});
    }
    else if (like(k, "flintlock")) {
        pull(r, 0.05, 14., 0.40);
        TURN(EASE_STOP, "hammer", {0., NIL}, {0.045, NIL}, {0.085, {{0., 32., 0.}}}, {0.62, {{0., 32., 0.}}}, {0.84, {{0., -8., 0.}}}, {0.92, NIL}, {1., NIL});
        TURN(EASE_STOP, "frizzen", {0., NIL}, {0.062, NIL}, {0.10, {{0., 58., 0.}}}, {0.13, {{0., 52., 0.}}}, {0.72, {{0., 52., 0.}}}, {0.90, NIL});
    }
    else if (like(k, "scifi")) {
        pull(r, 0.05, 15., 0.34);
        GO(EASE_STOP, "bolt", {0., NIL}, {0.05, NIL}, {0.08, {{-13., 0., 0.}}}, {0.26, NIL});
        TURN(EASE_STOP, "vent", {0., NIL}, {0.09, NIL}, {0.15, {{0., -16., 0.}}}, {0.24, {{0., -14., 0.}}}, {0.40, NIL});
    }
    else {
        double far = like(k, "smg") ? -30. : -46.;
        pull(r, 0.04, 15., 0.22);
        GO(EASE_STOP, "bolt", {0., NIL}, {0.03, NIL}, {0.06, {{far, 0., 0.}}}, {0.07, {{far, 0., 0.}}}, {0.11, NIL}, {0.24, NIL});
    }
}

static void reload(const char *k, Reel *r) {
    Mem *m = r->m;
    if (like(k, "pistol")) {
        swap(r, (double[4]){0.22, 0.55, 1.18, 1.42}, (D2){{-0.301, -0.954}}, -6.);
        GO(EASE_STOP, "slide", {0., NIL}, {0.10, {{-36., 0., 0.}}}, {1.55, {{-36., 0., 0.}}}, {1.60, {{-38., 0., 0.}}}, {1.65, NIL}, {1.8, NIL});
        GO(EASE_STOP, "barrel", {0., NIL}, {0.06, {{-3.2, 0., -0.6}}}, {1.62, {{-3.2, 0., -0.6}}}, {1.65, NIL});
    }
    else if (like(k, "revolver")) {
        TURN(EASE_STOP, "crane", {0., NIL}, {0.12, NIL}, {0.36, {{-92., 0., 0.}}}, {0.42, {{-88., 0., 0.}}}, {2.0, {{-88., 0., 0.}}}, {2.20, NIL}, {2.5, NIL});
        TURN(EASE_STOP, "cylinder", {0., NIL}, {1.96, NIL}, {2.42, {{180., 0., 0.}}}, {2.5, {{180., 0., 0.}}});
        GO(EASE_SMOOTH, "shells", {0., NIL}, {0.62, NIL}, {0.74, {{-40., 0., 0.}}}, {0.80, {{-46., 0., 0.}}}, {1.0, {{-150., 60., -90.}}}, {1.3, {{-150., 60., -90.}}}, {1.55, {{-46., 0., 0.}}}, {1.72, NIL});
    }
    else if (like(k, "western")) {
        // The gate opened, the hammer half back; a case pushed out and a round let in at each of six stops; shut again.
        TURN(EASE_STOP, "hammer", {0., NIL}, {0.10, NIL}, {0.22, {{0., -15., 0.}}}, {3.24, {{0., -15., 0.}}}, {3.34, NIL}, {3.5, NIL});
        TURN(EASE_STOP, "gate", {0., NIL}, {0.24, NIL}, {0.38, {{78., 0., 0.}}}, {3.06, {{78., 0., 0.}}}, {3.18, NIL}, {3.5, NIL});
        Keys rod = KEYS({0., NIL}), around = KEYS({0., NIL});
        for (int i = 0; i < 6; i++) { double t = 0.46 + (double)i * 0.42; APPEND(rod, KEYS({t, NIL}, {t + 0.12, {{-38., 0., 0.}}}, {t + 0.22, NIL})); APPEND(around, KEYS({t + 0.24, {{60. * (double)i, 0., 0.}}}, {t + 0.36, {{60. * (double)(i + 1), 0., 0.}}})); }
        APPEND(rod, KEYS({3.5, NIL}));
        APPEND(around, KEYS({3.5, {{360., 0., 0.}}}));
        slid(r, "rod", rod, EASE_STOP);
        turned(r, "cylinder", around, EASE_STOP);
    }
    else if (like(k, "shotgun")) {
        TURN(EASE_STOP, "lever", {0., NIL}, {0.10, {{0., 0., 30.}}}, {0.34, {{0., 0., 30.}}}, {0.46, {{0., 0., 22.}}}, {2.02, {{0., 0., 22.}}}, {2.10, NIL}, {2.3, NIL});
        TURN(EASE_STOP, "barrel", {0., NIL}, {0.12, NIL}, {0.42, {{0., 33., 0.}}}, {0.50, {{0., 30., 0.}}}, {1.72, {{0., 30., 0.}}}, {2.0, NIL});
        GO(EASE_SMOOTH, "shells", {0., NIL}, {0.52, NIL}, {0.64, {{-72., 0., 0.}}}, {0.84, {{-190., 60., -60.}}}, {1.02, {{-190., 60., -60.}}}, {1.30, {{-74., 0., 0.}}}, {1.52, NIL});
    }
    else if (like(k, "pump")) {
        // Three put in from below, each pressed home into the tube; then one drawn up into the barrel.
                Keys go = KEYS({0., NIL}, {F60(8), NIL}), turn = KEYS({0., NIL}, {F60(8), NIL});
        for (int i = 0; i < 3; i++) {
            int t = 9 + i * 40;
            APPEND(go, KEYS({F60(t), {{-150., 30., -330.}}}, {F60(t + 16), {{-104., 4., -40.}}}, {F60(t + 21), {{-92., 0., -10.}}}, {F60(t + 25), {{-76., 0., -2.}}}, {F60(t + 31), NIL}, {F60(t + 39), NIL}));
            APPEND(turn, KEYS({F60(t), NIL}, {F60(t + 9), {{0., -34., 0.}}}, {F60(t + 16), {{0., -24., 0.}}}, {F60(t + 21), {{0., -9., 0.}}}, {F60(t + 26), NIL}, {F60(t + 39), NIL}));
        }
        slid(r, "round", go, EASE_SMOOTH);
        turned(r, "round", turn, EASE_SMOOTH);
        rack(r, F60(138), false);
    }
    else if (like(k, "flintlock")) {
        double l = 230.;
        TURN(EASE_STOP, "hammer", {0., NIL}, {0.10, {{0., -10., 0.}}}, {2.9, {{0., -10., 0.}}}, {3.1, NIL}, {3.2, NIL});
        TURN(EASE_STOP, "frizzen", {0., NIL}, {0.12, NIL}, {0.30, {{0., 52., 0.}}}, {2.5, {{0., 52., 0.}}}, {2.7, NIL});
        // Drawn out ahead, up to the mouth, down the barrel twice, and home.
        GO(EASE_STOP, "rod", {0., NIL}, {0.40, NIL}, {0.80, {{l, 0., 0.}}}, {1.0, {{l, 0., 16.8}}}, {1.24, {{70., 0., 16.8}}}, {1.38, {{130., 0., 16.8}}}, {1.52, {{64., 0., 16.8}}}, {1.80, {{l, 0., 16.8}}}, {2.0, {{l, 0., 0.}}}, {2.40, NIL});
    }
    else if (like(k, "sniper")) {
        TURN(EASE_STOP, "bolt", {0., NIL}, {0.10, NIL}, {0.26, {{-62., 0., 0.}}}, {2.06, {{-62., 0., 0.}}}, {2.22, NIL}, {2.4, NIL});
        GO(EASE_STOP, "bolt", {0., NIL}, {0.26, NIL}, {0.46, {{-74., 0., 0.}}}, {1.84, {{-74., 0., 0.}}}, {2.06, NIL});
        swap(r, (double[4]){0.62, 0.92, 1.42, 1.70}, (D2){{0.03, -1.}}, 8.);
    }
    else if (like(k, "scifi")) {
        TURN(EASE_STOP, "vent", {0., NIL}, {0.16, {{0., -58., 0.}}}, {0.24, {{0., -52., 0.}}}, {1.50, {{0., -52., 0.}}}, {1.66, NIL}, {1.9, NIL});
        swap(r, (double[4]){0.30, 0.62, 1.12, 1.38}, (D2){{-0.119, -0.993}}, -8.);
        GO(EASE_STOP, "bolt", {0., NIL}, {0.18, {{-13., 0., 0.}}}, {1.55, {{-13., 0., 0.}}}, {1.72, NIL});
    }
    else {
        double far = like(k, "smg") ? -30. : -46.;
        swap(r, (double[4]){0.16, 0.52, 1.12, 1.38}, like(k, "smg") ? (D2){{0.04, -1.}} : (D2){{0.14, -0.99}}, like(k, "smg") ? 5. : 14.);
        GO(EASE_STOP, "bolt", {0., NIL}, {1.62, NIL}, {1.78, {{far, 0., 0.}}}, {1.84, {{far, 0., 0.}}}, {1.90, NIL}, {2.1, NIL});
    }
}

/// What opens, opened a little while it is looked at.
static Keys opened(Mem *m, D3 by) {
    static const double WHEN[][2] = {{0., 0.}, {1.80, 0.}, {1.98, 1.}, {2.28, 1.}, {2.42, 0.}};
    return MANY_OF(Keys, COUNT(WHEN), i, (Key){WHEN[i][0], dmul(by, WHEN[i][1])});
}

/// Turned over in the hand: one side, the other, and what opens opened a little.
static void inspect(const char *k, Reel *r) {
    TURN(EASE_SMOOTH, "gun", {0., NIL}, {0.55, {{-24., -14., 34.}}}, {1.15, {{-28., -16., 38.}}}, {1.75, {{30., -10., -30.}}}, {2.35, {{34., -12., -34.}}}, {2.95, NIL}, {3., NIL});
    if (like(k, "pistol")) { slid(r, "slide", opened(r->m, (D3){{-14., 0., 0.}}), EASE_STOP); }
    else if (like(k, "western")) { turned(r, "gate", opened(r->m, (D3){{78., 0., 0.}}), EASE_STOP); TURN(EASE_STOP, "cylinder", {0., NIL}, {1.80, NIL}, {2.45, {{240., 0., 0.}}}, {3., {{240., 0., 0.}}}); }
    else if (like(k, "revolver")) { TURN(EASE_STOP, "cylinder", {0., NIL}, {1.80, NIL}, {2.45, {{240., 0., 0.}}}, {3., {{240., 0., 0.}}}); }
    else if (like(k, "shotgun")) { turned(r, "barrel", opened(r->m, (D3){{0., 12., 0.}}), EASE_STOP); }
    else if (like(k, "pump")) { D3 by = {{-38., 0., 0.}}; slid(r, "pump", opened(r->m, by), EASE_STOP); slid(r, "bolt", opened(r->m, by), EASE_STOP); }
    else if (like(k, "sniper")) { turned(r, "bolt", opened(r->m, (D3){{-62., 0., 0.}}), EASE_STOP); }
    else if (like(k, "flintlock")) { turned(r, "frizzen", opened(r->m, (D3){{0., 40., 0.}}), EASE_STOP); }
    else if (like(k, "scifi")) { turned(r, "vent", opened(r->m, (D3){{0., -50., 0.}}), EASE_STOP); }
    else { slid(r, "bolt", opened(r->m, (D3){{like(k, "smg") ? -14. : -22., 0., 0.}}), EASE_STOP); }
}

RClipRecipe gun_clip(Mem *m, const Gun *g, const GunFrame *frame, const char *which, RSpan span) {
    Reel r = {.m = m, .frame = frame};
    bool shot = like(which, "fire"), again = like(which, "reload");
    if (shot) fire(g->kind, &r); else if (again) reload(g->kind, &r); else inspect(g->kind, &r);
    // Fast things want more frames than a walk does; a clip is whole frames long.
    double fps = !shot && !again ? 30. : 60.;
    return (RClipRecipe){.name = recipe_words(shot ? "Fire" : again ? "Reload" : "Inspect"), .seconds = {true, ceil(r.length * fps - 1e-6) / fps}, .fps = fps, .acts = r.acts, .span = span};
}

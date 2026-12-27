#include "motion/move.h"

GaitWay gait_way(double way) {
    float w = (float)(remd(way + 540., 360.) - 180.);
    bool back = fabsf(w) > 100.f;
    float feet = back ? w - 180.f * signf(w) : w;
    return (GaitWay){feet, feet * 0.42f, feet * 0.52f, back};
}
static V2 round_by(float x, float y, float degrees) {
    float a = to_radians(degrees), s = sinf(a), c = cosf(a);
    return (V2){{x * c - y * s, x * s + y * c}};
}
/// A place on the ground told of a walk ahead, turned with the hips; how far the ground went by, and how far the foot rolled on it.
V2 gait_place(const GaitWay *w, V3 home, float gone, float rolled) {
    V2 h = round_by(home.c[0], home.c[1], w->hips), g = round_by(0.f, gone, w->feet), r = round_by(0.f, rolled, w->toes);
    return (V2){{h.c[0] + g.c[0] + r.c[0], h.c[1] + g.c[1] + r.c[1]}};
}
bool gait_style(const RWalk *w, const char *word) { return w->style.is && w->style.v.n == strlen(word) && !memcmp(w->style.v.p, word, w->style.v.n); }
static void or_some(RRealOpt *o, double x) { if (!o->is) *o = (RRealOpt){true, x}; }

static RWalk manner(const RWalk *w, double long_) {
    static const struct { const char *word; double stand, lift, bob, sway, twist, swing, lean, narrow, crouch; } SAID[6] = {
        {"sneak", 0.66, 0.10, 0.008, 0.02, 4., 7., 11., 0.85, 0.13}, {"limp", 0.66, 0.035, 0.014, 0.03, 3., 12., 4., 0.95, 0.01},
        {"tired", 0.68, 0.03, 0.026, 0.045, 4., 11., 6., 1., 0.02}, {"heavy", 0.67, 0.06, 0.038, 0.06, 8., 15., 1.5, 1.35, 0.02},
        {"proud", 0.6, 0.055, 0.024, 0.028, 8., 27., -0.5, 0.6, 0.}, {"scared", 0.64, 0.05, 0.012, 0.015, 2., 4., 5., 0.65, 0.05},
    };
    RWalk o = *w;
    GaitWay way = gait_way(w->way);
    if (!gait_ahead(&way)) {
        // Sideways and back, steps are flatter and the arms swing less.
        double side = fabs(sin(dto_radians((double)way.feet)));
        or_some(&o.swing, (way.back ? 14. : 20.) * (1. - 0.6 * side));
        or_some(&o.lean, way.back ? 3. : 2. + 1.5 * side);
        or_some(&o.twist, 4. * (1. - 0.6 * side));
        if (w->narrow == 0.75) o.narrow = 0.75 + 0.3 * side;
    }
    bool run = w->speed * w->speed / (9.81 * long_) > 0.5;
    for (int i = 0; i < 6; i++) {
        if (!gait_style(w, SAID[i].word)) continue;
        if (!run) or_some(&o.stand, SAID[i].stand);
        or_some(&o.lift, SAID[i].lift * long_);
        or_some(&o.bob, SAID[i].bob * long_);
        or_some(&o.sway, SAID[i].sway * long_);
        or_some(&o.twist, SAID[i].twist);
        or_some(&o.swing, SAID[i].swing);
        or_some(&o.lean, SAID[i].lean);
        if (w->narrow == 0.75) o.narrow = SAID[i].narrow;
        if (w->crouch == 0.) o.crouch = SAID[i].crouch * long_;
    }
    return o;
}
RWalk gait_suits(const RWalk *w, double long_, double heels, bool person) {
    if (!person) return manner(w, long_);
    RWalk o = *w;
    double p = stride_pace(w->speed, long_);
    bool run = w->stand.is ? w->stand.v < 0.5 : p * p > 0.5;
    StridePlain n = stride_plain(p, run);
    Manner m = manner_by(w, long_);
    double side = fabs(sin(dto_radians((double)gait_way(w->way).feet)));
    // On a small base the hips do what the ankles no longer can: they go over each foot, turn into the step and drop, and one foot is put down
    // before the other.
    or_some(&o.stand, run ? n.stand : (m.stand.is ? m.stand.v + (n.stand - 0.62) * 0.5 : n.stand) + 0.02 * heels);
    or_some(&o.lift, n.lift * m.lift * long_);
    or_some(&o.bob, n.bob * m.bob * long_ * most(1. - 0.3 * heels, 0.5));
    or_some(&o.sway, n.sway * m.sway * long_ * (1. + 0.35 * heels));
    if (w->narrow == 0.75) o.narrow = (run ? 0.42 * (m.narrow.is ? m.narrow.v / 0.75 : 1.) : m.narrow.is ? m.narrow.v : 0.68) * (1. - 0.35 * within(heels, 0., 1.2)) + 0.4 * side;
    if (w->crouch == 0.) o.crouch = m.crouch * long_;
    return o;
}

// ---- laid over the body
void gait_turn(const Figure *f, Pose p, size_t j, Quat q) { Quat r = member_at(f, p, j).r; AT(p, j).r = quat_norm(quat_mul(quat_inv(member_above(f, p, j)), quat_mul(q, r))); }

bool gait_body(Mem *m, const Figure *f, const RWalk *w, StandAsk stand, GaitBody *out, const char **why) {
    GaitBody b = {.has_stance = w->stance.is};
    Words names = moved_plains(m, f);
    if (b.has_stance) {
        if (!stand.stand) { *why = "nothing that knows a stance was handed in"; return false; }
        if (!stand.stand(stand.of, m, f, member_text(m, w->stance.v), &b.stance, why)) return false;
        b.at = rig_where(m, f, b.stance);
    }
    for (int i = 1; i <= 9; i++) { size_t j = moved_find(names, rig_words(m, "spine_%02d", i)); if (j != NO_BONE) PUSH(m, b.spine, j); }
    for (int i = 1; i <= 3; i++) { size_t j = moved_find(names, rig_words(m, "neck_%02d", i)); if (j != NO_BONE) PUSH(m, b.neck, j); }
    b.head = moved_find(names, "head");
    static const char *const ARM[4] = {"clavicle", "upperarm", "lowerarm", "hand"};
    for (int s = 0; s < 2; s++) for (int k = 0; k < 4; k++) b.arms[s][k] = moved_find(names, rig_words(m, "%s_%c", ARM[k], "lr"[s]));
    *out = b;
    return true;
}

static Quat degd(double a, V3 v) { return quat_axis(v, to_radians((float)a)); }
typedef struct { const GaitBody *b; const Figure *f; Pose p; } On;
/// Pitch ahead, roll to its right side down, yaw to its left.
static void turn(const On *o, size_t j, double x, double y, double z) { gait_turn(o->f, o->p, j, quat_mul(degd(z, ZWAY), quat_mul(degd(y, YWAY), degd(x, XWAY)))); }
static void bend(const On *o, D3 chest, D3 head) {
    const GaitBody *b = o->b;
    double n = (double)(b->spine.n ? b->spine.n : 1), m = (double)(b->neck.n + (b->head != NO_BONE));
    if (m < 1.) m = 1.;
    for (size_t i = 0; i < b->spine.n; i++) turn(o, b->spine.p[i], chest.c[0] / n, chest.c[1] / n, chest.c[2] / n);
    for (size_t i = 0; i < b->neck.n; i++) turn(o, b->neck.p[i], head.c[0] / m, head.c[1] / m, head.c[2] / m);
    if (b->head != NO_BONE) turn(o, b->head, head.c[0] / m, head.c[1] / m, head.c[2] / m);
}
static double right(double beat, double lag) { return most(cos(beat - PId - lag), 0.); }
static double both(double beat, double lag) { return cos(2. * beat - lag); }

/// Its chest and arms as it stands on guard, whatever the legs do, with what is left of each step in them.
static void lay_stance(const On *o, double beat) {
    const GaitBody *b = o->b;
    const Figure *f = o->f;
    Pose p = o->p;
    if (b->spine.n) {
        size_t n = b->spine.n, top = b->spine.p[n - 1];
        Quat to = quat_mul(turn_by(ZWAY, (float)(1.5 * cos(beat))), quat_mul(turn_by(XWAY, (float)(1.2 * both(beat, 0.9))), AT(b->at, top).r));
        // Shared out along the back, so that the last of it is just there.
        for (size_t k = 0; k < n; k++) {
            Quat left = quat_norm(quat_mul(to, quat_inv(member_at(f, p, top).r)));
            gait_turn(f, p, b->spine.p[k], quat_slerp(STILL, left, 1.f / (float)(n - k)));
        }
    }
    if (b->head != NO_BONE) {
        for (size_t k = 0; k < b->neck.n; k++) AT(p, b->neck.p[k]).r = AT(b->stance, b->neck.p[k]).r;
        AT(p, b->head).r = AT(b->stance, b->head).r;
        gait_turn(f, p, b->head, quat_norm(quat_mul(AT(b->at, b->head).r, quat_inv(member_at(f, p, b->head).r))));
    }
    for (int s = 0; s < 2; s++) {
        for (int k = 0; k < 4; k++) if (b->arms[s][k] != NO_BONE) AT(p, b->arms[s][k]).r = AT(b->stance, b->arms[s][k]).r;
        // What it carries is heavy: it comes down after each step.
        if (b->arms[s][1] != NO_BONE) gait_turn(f, p, b->arms[s][1], turn_by(XWAY, (float)(1.8 * both(beat, 1.3 + 0.3 * (double)s))));
    }
}
void gait_lay(const GaitBody *b, const Figure *f, Pose p, const RWalk *w, double at, double through) {
    On o = {b, f, p};
    GaitWay way = gait_way(w->way);
    if (!gait_ahead(&way)) {
        double h = (double)way.hips;
        // The chest nearly faces ahead, the head does; and all of it leans the way it goes.
        double tilt = 2.5 * sin(dto_radians((double)way.feet)) * (way.back ? -1. : 1.);
        bend(&o, d3(0., -tilt, -h * 0.86), d3(0., tilt * 0.8, -h * 0.14));
    }
    // Its left foot lands at 0, its right at a half.
    double beat = TAUd * at;
    // Of an arm: ahead, out, the forearm's fold, turned in, the shoulder up and ahead.
    double arms[2][6] = {{0.}, {0.}};
#define ARMS(...) do { static const double A_[6] = {__VA_ARGS__}; memcpy(arms[0], A_, sizeof A_); memcpy(arms[1], A_, sizeof A_); } while (0)
    if (gait_style(w, "sneak")) {
        bend(&o, d3(25. + 1.5 * both(beat, 0.6), 0., 0.), d3(-29., 0., 5. * sin(TAUd * through)));
        ARMS(14., 10., 48., 20., 3., 6.);
    } else if (gait_style(w, "limp")) {
        // It falls onto its right leg and hurries off it, a hand to the thigh.
        double r = right(beat, 0.7), a[2][6] = {{4., 16. + 8. * r, 22., 0., 0., 0.}, {12. + 4. * r, -3., 34., 26., -3., 5.}};
        bend(&o, d3(6. + 6. * r, 9. * r - 2., -4. * r), d3(4. - 5. * r, -6. * r, 0.));
        memcpy(arms, a, sizeof a);
    } else if (gait_style(w, "tired")) {
        bend(&o, d3(15. + 3. * both(beat, 1.1), 2.5 * sin(beat), 0.), d3(12. + 4. * both(beat, 1.8), 3. * sin(beat - 0.7), 0.));
        ARMS(6., -2., -4., 6., -5., 9.);
    } else if (gait_style(w, "heavy")) {
        bend(&o, d3(-3. + 3.5 * both(beat, 1.0), -2.5 * sin(beat - 0.4), 0.), d3(4. + 3. * both(beat, 1.6), 0., 0.));
        ARMS(-2., 17., 16., 14., 0., 5.);
    } else if (gait_style(w, "proud")) {
        bend(&o, d3(-9., 0., 0.), d3(3., 0., 0.));
        ARMS(-3., 6., 0., 0., -1., -8.);
    } else if (gait_style(w, "scared")) {
        // Small, its hands before its chest, and it looks about.
        double look = sin(TAUd * through);
        bend(&o, d3(13. + 1.5 * both(beat, 0.8), 0., 0.), d3(-9., 0., 34. * look * look * copysign(1., look)));
        ARMS(38., -4., 88., 26., 9., 9.);
    }
#undef ARMS
    if (b->has_stance) { lay_stance(&o, beat); return; }
    if (!w->style.is) return;
    for (int s = 0; s < 2; s++) {
        const size_t *j = b->arms[s];
        const double *a = arms[s], side = s ? -1. : 1.;
        if (j[2] != NO_BONE) turn(&o, j[2], -a[2], 0., 0.);
        if (j[1] != NO_BONE) { turn(&o, j[1], -a[0], -a[1] * side, 0.); turn(&o, j[1], 0., 0., -a[3] * side); }
        if (j[0] != NO_BONE) turn(&o, j[0], 0., -a[4] * side, -a[5] * side);
    }
}
/// The pelvis turned with the way it goes, and dropped on a leg that hurts.
double gait_hips(const RWalk *w, double at, double long_, double turned[3]) {
    turned[0] = 0.;
    turned[1] = 0.;
    turned[2] = (double)gait_way(w->way).hips;
    if (!gait_style(w, "limp")) return 0.;
    double r = right(TAUd * at, 0.7);
    turned[1] -= 5. * r;
    return 0.035 * long_ * r;
}

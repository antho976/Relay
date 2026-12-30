#include "act/show.h"

const char *const show_STRIKES[13] = {"slash", "backhand", "overhead", "thrust", "rising", "jab", "punch", "hook", "uppercut", "kick", "roundhouse", "knee", "bash"};
const char *const show_BLOCKS[6] = {"high", "right", "left", "low", "arms", "shield"};
const char *const show_DODGES[5] = {"hop", "step", "roll", "duck", "slip"};
const char *const show_FALLS[4] = {"back", "front", "side", "knees"};
const char *const show_GESTURES[28] = {"wave", "point", "bow", "nod", "shake", "shrug", "cheer", "clap", "beckon", "salute", "pray", "talk", "think", "laugh", "cast", "throw", "pick", "place", "lift", "set_down", "push", "pull", "drink", "stretch", "taunt", "shoot", "reload", "loose"};

float show_toward(V3 from, V3 to) { V3 v = sub(to, from); return to_degrees(atan2f(v.c[0], -v.c[1])); }
static float up_hill(Quat q, float x, float y) { V3 n = quat_turn(q, ZWAY); return -(n.c[0] * x + n.c[1] * y) / mostf(n.c[2], 0.05f); }
static float yaw_deg(Quat q) { return 2.f * to_degrees(atan2f(q.c[2], q.c[3])); }
static Quat since_rest(const Doll *d, Pose g, size_t j) { return quat_yaw(quat_mul(AT(g, j).r, quat_inv(AT(d->rest, j).r))); }

DollSet show_own(const Show *s, const DollSet *set) { return s->other ? doll_mirrored(set) : *set; }
size_t show_hand(const Show *s, int k) { return s->d.has_arm[k = show_side(s, k)] ? s->d.arms[k][2] : NO_BONE; }

/// A pose told by its arms, with what the rest of a body does as they go up: the weight to the other foot, the ribs open, the shoulders with
/// them; and never both arms quite the same.
static DollSet along(const DollSet *g, const DollSet *s, Lag *lag) {
    DollSet o = *s;
    float up[2];
    bool moved = true, same = true;
    for (int k = 0; k < 2; k++) {
        up[k] = withinf((s->arm[k][1] - g->arm[k][1]) / 130.f, -0.4f, 1.f);
        moved &= mostf(mostf(0.f, fabsf(s->arm[k][0] - g->arm[k][0])), fabsf(s->arm[k][1] - g->arm[k][1])) > 12.f;
    }
    for (int i = 0; i < 2; i++) same &= fabsf(s->arm[0][i] - s->arm[1][i]) < 8.f;
    if (moved && same) {
        PUTS(o.arm[1], s->arm[1][0] + 5.f, s->arm[1][1] - 8.f, s->arm[1][2] - 0.035f, s->arm[1][3] + 5.f);
        o.wrist[1][0] += 6.f;
        o.wrist[1][2] += 9.f;
        o.shoulder[1][0] -= 2.5f;
        o.chest[1] += 3.5f;
        o.chest[2] -= 1.5f;
        o.head[2] += 2.5f;
        o.hips[0] += 0.012f;
        lag->arm[1] += 0.045;
        lag->wrist[1] += 0.03;
    }
    float one = up[1] - up[0], both = up[0] + up[1];
    o.hips[0] += 0.030f * one;
    o.pelvis[2] -= 2.f * one;
    o.chest[2] += 5.f * one;
    o.chest[0] -= 2.5f * both;
    o.pelvis[1] += 3.f * one;
    for (int k = 0; k < 2; k++) o.shoulder[k][0] += 5.f * mostf(up[k], 0.f);
    return o;
}
/// A key pose at a time; told for a right-handed body.
/// A blow of both hands leads with what they hold, and the arms come after.
void show_led(Show *s, double t, const DollSet *own) {
    const size_t two = s->d.two;
    if (two == NO_BONE) return;
    const Quat q = {{own->aim[two][0], own->aim[two][1], own->aim[two][2], own->aim[two][3]}};
    if (quat_dot(q, q) < 0.5f) return;
    const DollHand *h = &s->d.hands[two];
    while (s->led.n && s->led.p[s->led.n - 1].t > t - 1e-3) s->led.n--;
    PUSH(s->m, s->led, (Led){t, quat_norm(quat_mul(base_turn(&s->base), quat_mul(quat_norm(q), quat_inv(doll_aimed(h->blade, h->edge)))))});
}
void show_key(Show *s, double t, const DollSet *set, const Lag *lag, REase e) {
    DollSet last = *set;
    Lag l = *lag;
    DollSet with = s->has_along ? along(&s->along, set, &l) : last, own = show_own(s, &with);
    if (s->other) { Lag o = l; l.arm[0] = o.arm[1]; l.arm[1] = o.arm[0]; l.wrist[0] = o.wrist[1]; l.wrist[1] = o.wrist[0]; }
    score_set(s->m, &s->s, t, &own, &s->base, &s->d, &l, e);
    s->set = last;
    if (s->leads) show_led(s, t + l.wrist[s->d.two == 1], &own);
}
/// What both hands hold turned as the blow leads it, evenly from one of its poses to the next.
static void led_by(Mem *m, const Show *s, const Figure *f, Poses frames, double fps) {
    const Leds l = s->led;
    const size_t n = frames.n, hand = s->d.arms[s->d.two][2];
    if (l.n < 2) return;
    LIST(Quat, Quats);
    Quats q = {0}, was = {0};
    SIZED(m, q, n);
    SIZED(m, was, n);
    for (size_t i = 0, k = 0; i < n; i++) {
        const double t = (double)i / fps;
        while (k + 2 < l.n && l.p[k + 1].t <= t) k++;
        q.p[i] = quat_slerp(l.p[k].turn, l.p[k + 1].turn, (float)clamp01((t - l.p[k].t) / (l.p[k + 1].t - l.p[k].t)));
    }
    // Round the corners it goes through its poses, three times over a few frames.
    const int64_t w = (int64_t)round(0.022 * s->d.slow * fps);
    for (int again = 0; again < 3; again++) {
        copy(was.p, q.p, n * sizeof *q.p);
        for (size_t i = 0; i < n; i++) {
            Quat sum = {{0.f, 0.f, 0.f, 0.f}};
            for (int64_t e = -w; e <= w; e++) {
                const int64_t at = (int64_t)i + e;
                const Quat a = AT(was, at < 0 ? 0 : at >= (int64_t)n ? (int64_t)n - 1 : at);
                const float way = quat_dot(a, was.p[i]) < 0.f ? -1.f : 1.f;
                for (int c = 0; c < 4; c++) sum.c[c] += way * a.c[c];
            }
            q.p[i] = quat_norm(sum);
        }
    }
    for (size_t i = 0; i < n; i++) {
        const double t = (double)i / fps, in = least(t - l.p[0].t, l.p[l.n - 1].t - t) / (0.12 * s->d.slow);
        if (in > 0.) member_turned(f, frames.p[i], hand, quat_norm(quat_mul(q.p[i], AT(s->d.rest, hand).r)), quick((float)least(in, 1.)));
    }
}
/// A foot's spot told as out from the middle in half hips, ahead in legs, and turned out.
void show_stood(const Show *s, int k, const float v[3], float out[3]) {
    float a = v[0], b = v[1], c = v[2];
    V3 p = base_point(&s->base, v3(s->d.half * a * SIDE_OF(k), doll_home(&s->d, k).c[1] - b * s->d.leg, 0.f));
    out[0] = p.c[0];
    out[1] = p.c[1];
    out[2] = s->base.yaw + c * SIDE_OF(k);
}
void show_foot(Show *s, int k, double t, float x, float y, float z, float tip, float with, float yaw, float off, REase e) { score_step(s->m, &s->s, k, t, (DollFoot){{x, y, z, tip, with, yaw, off}}, e); }
static bool last_foot(const Show *s, int k, DollFoot *out) {
    Keys had = s->s.foot[k];
    if (had.n) memcpy(out->c, had.p[had.n - 1].c, sizeof out->c);
    return had.n;
}
/// Kept where it is until `t`, flat or as it last was tipped.
void show_plant(Show *s, int k, double t) {
    DollFoot v = {{s->spot[k][0], s->spot[k][1], 0.f, 0.f, 0.f, s->spot[k][2], 0.f}};
    last_foot(s, k, &v);
    score_step(s->m, &s->s, k, t, v, EASE_STOP);
}
/// A step from where it is to a spot: off the ball, over, and down.
void show_step(Show *s, int k, double from, double to, const float spot[3], float high) {
    float b[3] = {spot[0], spot[1], spot[2]}, leg = s->d.leg;
    show_plant(s, k, from);
    DollFoot was = {{0}};
    last_foot(s, k, &was);
    const float *a = was.c;
    float long_ = hypot2(b[0] - a[0], b[1] - a[1]) / leg, turned = b[2] - a[5];
    float ahead = -quat_turn(quat_inv(base_turn(&s->base)), v3(b[0] - a[0], b[1] - a[1], 0.f)).c[1] / leg;
    float lift = leg * high * leastf(0.35f + 1.3f * long_, 1.2f);
    float push = leastf(leastf(14.f + 70.f * long_, 42.f), 6.f + 86.f * (float)(to - from) / (float)s->d.slow) * (ahead > -0.05f ? 1.f : 0.5f);
    // Ahead it lands on its heel, back on its toes.
    float land = ahead > 0.12f ? mostf(-60.f * ahead, -16.f) : ahead < -0.1f ? leastf(-70.f * ahead, 24.f) : 4.f;
    static const double AT_[3] = {0.22, 0.55, 0.88};
    static const float MIX[3] = {0.015f, 0.52f, 0.985f};
    float up[3] = {0.004f * leg, lift, lift * 0.16f}, tip[3] = {push, push * 0.35f, land}, with[3] = {0.f, 0.6f, 0.2f};
    for (int i = 0; i < 3; i++) {
        float x = MIX[i];
        show_foot(s, k, from + (to - from) * AT_[i], a[0] + (b[0] - a[0]) * x, a[1] + (b[1] - a[1]) * x, up[i], tip[i], with[i], a[5] + turned * x, 0.f, EASE_SMOOTH);
    }
    double end = from + (to - from) * 1.;
    show_foot(s, k, end, b[0], b[1], 0.f, land * 0.35f, 0.f, b[2], 0.f, EASE_SMOOTH);
    show_foot(s, k, end + show_s(s, 0.06), b[0], b[1], 0.f, 0.f, 0.f, b[2], 0.f, EASE_STOP);
    memcpy(s->spot[k], b, sizeof b);
    show_event(s, "footstep", end, -1., s->d.legs[k][2]);
}
/// A foot turned about what it stands on with its heel up, `tip` degrees: about the joint of its toes, these would sweep over the floor.
void show_pivot(Show *s, int k, double t, float yaw, float tip, REase e) {
    V3 ball = s->d.toes[k] != NO_BONE ? sole_stands(&s->d.soles[k]) : v3(0.f, 0.f, 0.f), at = v3(ball.c[0], ball.c[1], 0.f);
    float *spot = s->spot[k];
    V3 b = add(v3(spot[0], spot[1], 0.f), sub(quat_turn(turn_by(ZWAY, spot[2]), at), quat_turn(turn_by(ZWAY, yaw), at)));
    spot[0] = b.c[0];
    spot[1] = b.c[1];
    spot[2] = yaw;
    show_foot(s, k, t, b.c[0], b.c[1], 0.f, tip, 0.f, yaw, 0.f, e);
}
/// Its fingers, by a pose's name, on the side told of a right-handed body.
void show_fingers(Show *s, int k, double t, const char *pose, float much) {
    Digits d;
    if (eq(pose, "relaxed")) d = fingers_resting(s->m, s->d.f);
    else if (!fingers_ready(pose, &d)) return;
    score_finger(s->m, &s->s, show_side(s, k), t, &d, much);
}
void show_event(Show *s, const char *name, double t, double long_, size_t bone) {
    PUSH(s->m, s->events, (Event){.name = name, .t = (float)t, .long_ = long_ < 0. ? -1.f : (float)long_, .bone = bone == NO_BONE ? NULL : AT(s->d.f->joints, bone).name});
}
/// What is still to be done of the move before.
void show_finish(Show *s) { After a = s->after; s->after.is = false; if (a.is) fight_recover(s, &a); }

/// The hand put where the middle of what it holds, or its palm, is at a point of the world, in a pose; how far short it stays, in metres.
float show_hand_at(const Show *s, int k, DollSet *set, V3 p) {
    DollSet own = show_own(s, set);
    int kk = show_side(s, k);
    V3 to = quat_turn(quat_inv(base_turn(&s->base)), sub(p, doll_shoulder(&s->d, kk, &own, &s->base)));
    float long_ = doll_long(&s->d, kk), far = len(to) / long_;
    doll_told(kk, to, set->arm[k]);
    set->arm[k][2] = leastf(far, 0.985f);
    return mostf(far - 0.985f, 0.f) * long_;
}
V3 show_hand_of(const Show *s, int k, const DollSet *set) {
    int kk = show_side(s, k);
    const float *a = set->arm[k];
    DollSet own = show_own(s, set);
    return add(doll_shoulder(&s->d, kk, &own, &s->base), quat_turn(base_turn(&s->base), mul(doll_way(kk, a[0], a[1]), a[2] * doll_long(&s->d, kk))));
}
/// Goes to the pose it stands in, in so long.
void show_home(Show *s, double long_) {
    double t = s->now, late = 0.;
    // Feet that are not where the stance has them step there, one after the other.
    for (int k = 1; k >= 0; k--) {
        int kk = show_side(s, k);
        float to[3];
        show_stood(s, kk, s->stance.feet[k], to);
        const float *was = s->spot[kk];
        if (hypot2(to[0] - was[0], to[1] - was[1]) / s->d.leg + fabsf(to[2] - was[2]) / 220.f > 0.03f) {
            double a = t + long_ * (0.08 + late);
            show_step(s, kk, a, a + long_ * 0.46, to, 0.11f);
            late += 0.4;
        }
    }
    show_key(s, t + long_, &s->stance.set, &doll_EASILY, EASE_STOP);
    s->now = t + long_;
    show_close(s, t + long_ * 0.75);
    for (int k = 0; k < 2; k++) show_plant(s, show_side(s, k), s->now);
}
/// Its hands as the stance has them.
void show_close(Show *s, double t) { for (int k = 0; k < 2; k++) show_fingers(s, k, t, s->stance.fingers[k], 1.f); }
/// Where something is in the world, when it is known before the body moves.
bool show_place(Show *s, const RSpot *at, const char *what, V3 *out, const char **why) {
    if (at->is == SPOT_AT) { *out = v3((float)at->at.c[0], (float)at->at.c[1], (float)at->at.c[2]); return true; }
    if (!member_place(s->m, s->d.f, s->d.rest, s->d.rest, member_text(s->m, at->on), s->help->near, out, why)) { *why = rig_words(s->m, "%s: %s", what, *why); return false; }
    *out = base_point(&s->base, *out);
    return true;
}

/// Which stance an act is done from when none is said.
static const char *suits(const RPlay *p, const char *kind, const Doll *d) {
    bool two = d->two != NO_BONE, armed = two || doll_armed(d, p->side.is ? (int)p->side.v : 1);
    switch (p->what) {
        case PLAY_WHAT_STRIKE: case PLAY_WHAT_BLOCK: case PLAY_WHAT_DODGE: case PLAY_WHAT_HIT:
            if (!armed && ONE_OF(kind, "jab", "punch", "hook", "uppercut", "kick", "roundhouse", "knee")) return "fists";
            return two ? "two_handed" : armed ? "sword" : "fists";
        case PLAY_WHAT_GESTURE: return ONE_OF(kind, "shoot", "reload") ? "aim" : eq(kind, "loose") ? "bow" : "relaxed";
        case PLAY_WHAT_STANCE: case PLAY_WHAT_IDLE: case PLAY_WHAT_LOOK: case PLAY_WHAT_JUMP: case PLAY_WHAT_FALL: case PLAY_WHAT_FACE: break;
    }
    return "relaxed";
}
/// Where its hands, its elbows and its head are from its hips, the way they face: an elbow that is kept off its side says little.
static size_t seen_from(const Doll *d, Pose g, V3 out[5]) {
    Quat to = quat_inv(since_rest(d, g, d->pelvis));
    V3 hips = AT(g, d->pelvis).t;
    size_t n = 0;
    for (int k = 0; k < 2; k++) if (d->has_arm[k]) for (int i = 1; i < 3; i++) out[n++] = mul(quat_turn(to, sub(AT(g, d->arms[k][i]).t, hips)), i == 1 ? 0.5f : 1.f);
    if (d->neck.n) out[n++] = mul(quat_turn(to, sub(AT(g, d->neck.p[d->neck.n - 1]).t, hips)), 1.f);
    return n;
}
/// How it already stands, if that is one of the stances it could be left in; NULL for none.
static const char *stands(Mem *m, Pose g, const Doll *d, const DollBase *base, const char *style) {
    V3 now[5], then[5];
    size_t n = seen_from(d, g, now);
    const char *best = NULL;
    float least_ = 0.f;
    Pose rest = rig_rest(m, d->f);
    ArmedGun gun;
    for (size_t i = 0; i < sizeof stance_ALL / sizeof *stance_ALL - (armed_of(d, &gun) ? 0 : 2); i++) {
        Stance st = stance_of(stance_ALL[i], d, style);
        float far = 3.40282347e+38f;
        for (int k = 0; k < (d->two == 0 ? 2 : 1); k++) {
            DollSet set = k ? doll_mirrored(&st.set) : st.set;
            set = doll_resolved(d, &set);
            Pose o = member_copy(m, rest);
            doll_over(d, o, &set, base);
            seen_from(d, rig_where(m, d->f, o), then);
            float off = 0.f;
            for (size_t j = 0; j < n; j++) off = mostf(off, len(sub(then[j], now[j])));
            far = leastf(far, off);
        }
        if (!best || rank(far) < rank(least_)) { best = stance_ALL[i]; least_ = far; }
    }
    return best && least_ < 0.16f * d->leg ? best : NULL;
}

static const char *text_or(Mem *m, const RTextOpt *t, const char *or_) { return t->is ? member_text(m, t->v) : or_; }
static bool one(Show *s, const RPlay *p, const char **why) {
    // Blows go on into each other; all else waits until it is over.
    if (p->what != PLAY_WHAT_STRIKE) show_finish(s);
    s->has_along = false;
    const char *to = text_or(s->m, &p->stance, p->what == PLAY_WHAT_STANCE ? member_text(s->m, p->kind) : NULL);
    if (to && !eq(to, s->stance.name)) {
        show_finish(s);
        s->stance = stance_of(to, &s->d, s->style);
        if (s->now > 0.) show_home(s, s->d.slow * 0.6);
    }
    switch (p->what) {
        case PLAY_WHAT_STANCE: s->now += (p->seconds.is ? p->seconds.v : 0.) + p->hold; break;
        case PLAY_WHAT_IDLE: gesture_idle(s, p); break;
        case PLAY_WHAT_LOOK: return gesture_look(s, p, why);
        case PLAY_WHAT_STRIKE: return fight_strike(s, p, why);
        case PLAY_WHAT_BLOCK: fight_block(s, p); break;
        case PLAY_WHAT_DODGE: fight_dodge(s, p); break;
        case PLAY_WHAT_JUMP: fight_jump(s, p); break;
        case PLAY_WHAT_HIT: fight_hurt(s, p); break;
        case PLAY_WHAT_FALL: fight_fall(s, p); break;
        case PLAY_WHAT_GESTURE: return gesture_play(s, p, why);
        case PLAY_WHAT_FACE: break;
    }
    return true;
}

// ---- the poses of it all
typedef struct { DollSet set; DollBase base; DollFoot feet[2]; float tumble, down; } Raw;
LIST(Raw, Raws);
typedef struct {
    const Show *s;
    const Figure *f;
    size_t n;
    double fps, long_, whole;
    Reals beat;
    Floats effort, lay, down, free_;
    Waves w[14];
    bool sways;
    SwayOf sway;
    Lying skin;
    V2s over;
    float floor;
    Raws raw;
    Poses frames;
    // the fingers
    const Hand *hand; int side; Waves five[5]; bool looped;
} Film;
static float breath(const Film *q, double b) { float u = (float)fractd(b * q->whole); return u < 0.4f ? quick(u / 0.4f) : 1.f - quick((u - 0.4f) / 0.6f); }      // in over two fifths of it, out over the rest
static void plan(void *of, size_t from, size_t to) {
    Film *q = of;
    const Show *s = q->s;
    const Doll *d = &s->d;
    for (size_t i = from; i < to; i++) {
        double t = (double)i / q->fps, edge = 0.3 * d->slow;
        float u = (float)(t / q->long_);
        Raw r = {0};
        DollSet *set = &r.set;
        score_at(&s->s, t, d, set, &r.base);
        // None of it at either end of a clip that is played once, so it joins what is before and after.
        float calm = s->looped ? 1.f : quick((float)(least(t, q->long_ - t) / edge)), much = limb_along1(s->drift, t, -1.) * calm;
        float b = breath(q, AT(q->beat, i)) * calm, e = AT(q->effort, i), deep = (0.75f + 2.1f * e) * b;
        set->chest[0] -= 1.15f * deep;
        set->hips[2] += 0.0012f * deep;
        for (int k = 0; k < 2; k++) {
            float late = breath(q, most(AT(q->beat, i) - 0.05, 0.)) * calm * (0.75f + 2.1f * e);
            set->shoulder[k][0] += 1.0f * late;
            set->arm[k][1] += 0.35f * late;
            set->arm[k][0] += 0.5f * late;
        }
        if (q->sways) {
            TakenRow x = taken_sway_at(&q->sway, t);
            for (int j = 0; j < 3; j++) { set->pelvis[j] += x.c[AT_PELVIS + j] * much; set->chest[j] += x.c[AT_CHEST + j] * much; set->head[j] += 0.6f * x.c[AT_HEAD + j] * much; }
        } else {
            static const float HIPS[2] = {0.9f, 0.45f}, CHEST[3] = {0.7f, 1.1f, 0.7f}, HEAD[3] = {1.0f, 1.6f, 0.9f};
            for (int j = 0; j < 2; j++) set->pelvis[1 + j] += chance_wave(&q->w[2 + j], u) * HIPS[j] * much;
            for (int j = 0; j < 3; j++) set->chest[j] += chance_wave(&q->w[4 + j], u) * CHEST[j] * much;
            for (int j = 0; j < 3; j++) set->head[j] += chance_wave(&q->w[7 + j], u) * HEAD[j] * much;
        }
        for (int k = 0; k < 2; k++) {
            set->arm[k][0] += chance_wave(&q->w[10 + k], u) * 1.3f * much;
            set->arm[k][1] += chance_wave(&q->w[12 + k], u) * 0.9f * much;
            set->wrist[k][0] += chance_wave(&q->w[11 - k], u) * 1.8f * much;
        }
        V3 sway = v3(chance_wave(&q->w[0], u) * 0.0045f * much * d->leg, chance_wave(&q->w[1], u) * 0.0045f * much * d->leg, 0.f);
        r.base.at = add(r.base.at, add(sway, v3(AT(q->over, i).c[0], AT(q->over, i).c[1], 0.f)));
        for (int k = 0; k < 2; k++) r.feet[k] = score_foot(&s->s, k, t);
        r.tumble = s->s.tumble.n ? limb_along1(s->s.tumble, t, -1.) : 0.f;
        float lie = limb_along1(s->lying, t, -1.);
        if (lie < 1.f && r.tumble == 0.f) {
            float rise[2];
            for (int k = 0; k < 2; k++) rise[k] = s->has_hill ? up_hill(s->hill, r.feet[k].c[0], r.feet[k].c[1]) - s->up : 0.f;
            r.down = doll_short(d, set, &r.base, r.feet, rise) * (1.f - lie);
        }
        AT(q->raw, i) = r;
    }
}
/// The hands that have hold of a place are there, whatever the body does, its breath and its sway with it.
static void keep_hold(const Show *s, double t, DollSet *set, const DollBase *b) {
    const Doll *d = &s->d;
    double soft = 0.12 * d->slow;
    for (size_t i = 0; i < s->held.n; i++) {
        const HeldAt *h = &s->held.p[i];
        float w = quick((float)most(1. + least(least(t - h->from, h->to - t) / soft, 0.), 0.));
        if (w <= 0.f) continue;
        V3 v = quat_turn(quat_inv(base_turn(b)), sub(h->at, doll_shoulder(d, h->k, set, b)));
        float to[3];
        doll_told(h->k, v, to);
        to[2] = leastf(len(v) / doll_long(d, h->k), 0.985f);
        for (int j = 0; j < 3; j++) set->arm[h->k][j] += (to[j] - set->arm[h->k][j]) * w;
    }
}
static void draw(void *of, size_t from, size_t to) {
    Film *q = of;
    const Show *s = q->s;
    const Doll *d = &s->d;
    for (size_t i = from; i < to; i++) {
        Raw r = AT(q->raw, i);
        r.set.hips[2] -= AT(q->down, i) / d->leg;
        r.base.at.c[2] = q->floor;
        keep_hold(s, (double)i / q->fps, &r.set, &r.base);
        // Its feet too are up where it has climbed to.
        for (int k = 0; k < 2; k++) r.feet[k].c[2] += s->up;
        Pose p = AT(q->frames, i);
        doll_pose(d, &r.set, &r.base, r.feet, r.tumble, p);
        if (AT(q->lay, i) > 0.f) lying_put(&q->skin, d, p, q->floor, AT(q->lay, i)); else lying_arms(&q->skin, d, p, q->floor);
        if (r.feet[0].c[6] > 0.02f || r.feet[1].c[6] > 0.02f) lying_legs(&q->skin, d, p, q->floor);
        // On a hill all its feet do is turned as that is.
        if (s->has_hill) {
            Trs g[2];
            for (int k = 0; k < 2; k++) g[k] = member_at(q->f, p, d->legs[k][2]);
            for (int k = 0; k < 2; k++) {
                member_bend(q->f, p, d->legs[k], add(s->base.at, quat_turn(s->hill, sub(g[k].t, s->base.at))), NULL, 1.f, 0.f);
                member_turned(q->f, p, d->legs[k][2], quat_norm(quat_mul(s->hill, g[k].r)), 1.f);
            }
        }
    }
}
/// All of it, its hips `over` from where they are planned.
static void make(Mem *m, Film *q, unsigned threads) {
    size_t n = q->n;
    int64_t w = (int64_t)round(0.12 * q->s->d.slow * q->fps), last = (int64_t)n - 1;
    if (w < 1) w = 1;
    SIZED(m, q->raw, n);
    share(n, 4, threads, plan, q);
    // The hips come down for a leg that would not reach, a little before and after it is so.
    Floats need = {0};
    SIZED(m, need, n);
    SIZED(m, q->down, n);
    for (int64_t i = 0; i <= last; i++) {
        float o = 0.f;
        for (int64_t j = i - w; j <= i + w && j <= last; j++) o = mostf(o, AT(q->raw, j < 0 ? 0 : j).down);
        need.p[i] = o;
    }
    for (int64_t i = 0; i <= last; i++) {
        float s = 0.f, z = 0.f;
        for (int64_t j = -w; j <= w; j++) { float g = (float)(w + 1 - (j < 0 ? -j : j)); s += g * AT(need, i + j < 0 ? 0 : i + j > last ? last : i + j); z += g; }
        q->down.p[i] = s / z;
    }
    share(n, 1, threads, draw, q);
}
static float window_near(const double w[2], double t, double soft) { return quick((float)(most(w[0] - t, t - w[1]) / soft)); }
static bool only_stands(const Show *s) { for (size_t i = 0; i < s->did.n; i++) { if (!json_is(json_get(&s->did.p[i], "act"), "idle")) return false; } return s->did.n > 0; }

/// From how it was, its feet where they are planned all the while: mixed joint by joint one that stands would slide.
static void led_out(Mem *m, const Show *s, const Figure *f, Poses frames, Pose a, size_t lead, int64_t w_) {
    const Doll *d = &s->d;
    size_t n = frames.n;
    Pose was = rig_where(m, f, a), begins = rig_where(m, f, frames.p[0]), g = {0}, now = {0};
    typedef struct { Trs c[2]; Quat toe[2]; } Two;
    LIST(Two, Twos);
    Twos to = {0};
    Floats over = {0};
    SIZED(m, over, n);
    FILL(over, 0.f);
    SIZED(m, to, lead);
    for (size_t i = 0; i < lead; i++) {
        Pose p = frames.p[i];
        float x = quick((float)i / (float)lead);
        rig_globals(m, &f->joints, p, &g);
        for (size_t j = 0; j < p.n && j < a.n; j++) p.p[j] = trs_mix(&a.p[j], &p.p[j], x);
        rig_globals(m, &f->joints, p, &now);
        for (int k = 0; k < 2; k++) {
            const size_t *l = d->legs[k];
            size_t j = l[2];
            V3 off = sub(AT(was, j).t, AT(begins, j).t);
            Quat r = quat_mul(AT(was, j).r, quat_inv(AT(begins, j).r));
            Trs own = {add(AT(g, j).t, mul(off, 1.f - x)), quat_norm(quat_mul(quat_slerp(r, STILL, x), AT(g, j).r)), {{1.f, 1.f, 1.f}}};
            // As straight as it was, or all but.
            V3 hip = AT(now, l[0]).t;
            float long_ = withinf(len(sub(AT(was, l[0]).t, AT(was, l[2]).t)), d->leg * 0.997f, d->leg * 0.9995f);
            float flat = leastf(hypot2(hip.c[0] - own.t.c[0], hip.c[1] - own.t.c[1]), long_);
            over.p[i] = mostf(over.p[i], hip.c[2] - own.t.c[2] - sqrtf(long_ * long_ - flat * flat));
            to.p[i].c[k] = own;
            // Its toes lie as they are planned to, however far the foot is tipped over them by then: bent by their share alone they would be in the floor.
            if (d->toes[k] != NO_BONE) { size_t e = d->toes[k]; to.p[i].toe[k] = quat_norm(quat_mul(quat_slerp(quat_mul(AT(was, e).r, quat_inv(AT(begins, e).r)), STILL, x), AT(g, e).r)); }
        }
    }
    size_t up = AT(f->joints, d->pelvis).parent;
    for (size_t i = 0; i < lead; i++) {
        // Lower, a little before and after it must be, but not before it begins.
        int64_t w = w_ < (int64_t)i ? w_ : (int64_t)i, last = (int64_t)n - 1;
        float by = -0.f;
        for (int64_t j = -w; j <= w; j++) {
            float low = 0.f;
            for (int64_t k = -w; k <= w; k++) { int64_t at = (int64_t)i + j + k; low = mostf(low, AT(over, at < 0 ? 0 : at > last ? last : at)); }
            by += low;
        }
        by /= (float)(2 * w + 1);
        Pose p = frames.p[i];
        if (by > 0.f) {
            rig_globals(m, &f->joints, p, &g);
            Trs at = AT(g, d->pelvis);
            at.t = sub(at.t, v3(0.f, 0.f, by));
            AT(p, d->pelvis) = up == NO_BONE ? at : trs_from(&at, &AT(g, up));
        }
        for (int k = 0; k < 2; k++) { const Trs *t = &AT(to, i).c[k]; member_bend(f, p, d->legs[k], t->t, NULL, 1.f, 0.f); member_turned(f, p, d->legs[k][2], t->r, 1.f); if (d->toes[k] != NO_BONE) member_turned(f, p, d->toes[k], AT(to, i).toe[k], 1.f); }
    }
}

static void finger_frames(void *of, size_t from, size_t to) {
    Film *q = of;
    for (size_t i = from; i < to; i++) {
        double t = (double)i / q->fps;
        float v[26], calm = q->looped ? 1.f : quick((float)(least(t, q->long_ - t) / 0.3)), by[5];
        score_fingers(&q->s->s, q->side, t, v);
        Digits d;
        for (int a = 0; a < 5; a++) for (int b = 0; b < 5; b++) d.c[a][b] = v[a * 5 + b];
        // The little finger closes first and opens last.
        for (int a = 0; a < 5; a++) { float e = chance_wave(&q->five[a], (float)(t / q->long_)) * calm * 2.2f; d.c[a][0] += e; d.c[a][2] += e * 1.4f; }
        fingers_held_in(&d);
        float free_ = clamp01f(v[25]);
        for (int a = 0; a < 5; a++) by[a] = free_;
        AT(q->free_, i) = free_;
        fingers_onto(q->hand, q->f, q->s->d.rest, AT(q->frames, i), &d, by);
    }
}
static bool holds_side(const Figure *f, size_t k) { for (size_t i = 0; i < f->holds.n; i++) if (f->holds.p[i]->hand->side == k) return true; return false; }
/// The fingers of hands that hold nothing and that `f.hand()` gave no pose, never quite still.
static void hands(Mem *mem, Mem *m, Show *s, const Figure *f, Clip *c, double long_, unsigned threads) {
    for (int k = 0; k < 2; k++) {
        const char *why;
        Hand h;
        if (!s->s.fingers[k][0].n || holds_side(f, (size_t)k)) continue;
        if (!fingers_of(m, f, k ? "hand_r" : "hand_l", (Ids){0}, &h, &why) || !fingers_has_fingers(&h)) continue;
        Film q = {.s = s, .f = f, .fps = (double)c->fps, .long_ = long_, .frames = c->frames, .hand = &h, .side = k, .looped = c->looped};
        for (int i = 0; i < 5; i++) q.five[i] = chance_waves(&s->dice, long_, 5., 1.6);
        SIZED(mem, q.free_, c->frames.n);
        share(c->frames.n, 4, threads, finger_frames, &q);
        PUSH(mem, c->free, (Free){(size_t)k, q.free_});
    }
}
typedef struct { bool armed[2]; Floats much; } MuchOf;
static float much_of(const void *of, size_t side, size_t frame) { const MuchOf *q = of; return SPOT(q->armed, side) ? AT(q->much, frame) : 1.f; }

/// The poses of it all, each frame by itself.
static Clip film(Mem *mem, Mem *m, Show *s, const Figure *f, size_t n, double fps, Pose first, unsigned threads) {
    const Doll *d = &s->d;
    double slow = d->slow;
    Film q = {.s = s, .f = f, .n = n, .fps = fps, .long_ = most((double)(n - 1) / fps, 1e-3), .whole = 1., .floor = s->base.at.c[2]};
    // Breath: a wave whose pace is how hard it breathes, whole over a loop.
    SIZED(m, q.effort, n);
    SIZED(m, q.beat, n);
    SIZED(m, q.lay, n);
    SIZED(m, q.over, n);
    FILL(q.over, ((V2){{0.f, 0.f}}));
    for (size_t i = 0; i < n; i++) { q.effort.p[i] = clamp01f(limb_along1(s->breath, (double)i / fps, -1.)); q.lay.p[i] = limb_along1(s->lying, (double)i / fps, -1.); }
    q.beat.p[0] = 0.;
    for (size_t i = 1; i < n; i++) q.beat.p[i] = q.beat.p[i - 1] + (0.235 + 0.33 * (double)q.effort.p[i]) / slow / fps;
    if (s->looped) q.whole = most(round(q.beat.p[n - 1]), 1.) / most(q.beat.p[n - 1], 1e-6);
    for (int i = 0; i < 14; i++) q.w[i] = chance_waves(&s->dice, q.long_, 5.5, 1.3);
    // Whoever only stands does it as somebody was seen to.
    q.sways = only_stands(s);
    if (q.sways) q.sway = taken_sway(s->style, chance_roll(&s->dice), q.long_, slow);
    q.skin = lying_new(m, f, d);
    q.frames = member_still(mem, f, n);
    make(m, &q, threads);
    // A blow that carries both arms round to a side takes its weight past its feet: its hips go the other way for that, but not as it hits.
    if (s->blows.n && !s->looped && !s->has_hill && s->up == 0.f && !s->s.tumble.n) {
        size_t lead = place(most(round(0.3 * slow * fps), 1.));
        Floats may = {0};
        SIZED(m, may, n);
        for (size_t i = 0; i < n; i++) {
            float o = quick((float)least((double)(i < n - 1 - i ? i : n - 1 - i) / fps / (0.3 * slow), 1.));
            for (size_t j = 0; j < s->strikes.n; j++) { const double *w = s->strikes.p[j].c, t = (double)i / fps; o = leastf(o, quick((float)clamp01(most(w[0] - t, t - w[1]) / (0.14 * slow)))); }
            may.p[i] = o;
        }
        for (int i = 0; i < 2; i++) {
            Clip own = {.fps = (float)fps, .frames = member_copies(m, q.frames)};
            sole_helpers(m, f, &own);
            if (!weigh_carried(m, f, &own, d->rest, d->size, slow, q.over, lead, may, threads)) break;
            make(m, &q, threads);
        }
    }
    size_t lead = first.n ? place(most(round(0.4 * slow * fps), 1.)) : 0;
    if (lead > n) lead = n;
    int64_t w = (int64_t)round(0.12 * slow * fps);
    if (first.n) led_out(m, s, f, q.frames, first, lead, w > 1 ? w : 1);
    if (d->two != NO_BONE && !s->looped) led_by(m, s, f, q.frames, fps);
    Clip own = {.fps = (float)fps, .frames = q.frames, .looped = s->looped};
    hands(mem, m, s, f, &own, q.long_, threads);
    // So do its fingers begin as they were.
    if (first.n)
        for (size_t x = 0; x < own.free.n; x++) {
            size_t k = own.free.p[x].side;
            if (!SPOT(d->has_arm, k)) continue;
            size_t hand = d->arms[k][2];
            for (size_t j = 0; j < f->joints.n; j++)
                if (j != hand && rig_under(f, j, hand))
                    for (size_t i = 0; i < lead; i++) { Trs *p = &AT(own.frames.p[i], j); *p = trs_mix(&AT(first, j), p, quick((float)i / (float)lead)); }
        }
    // A blow begins and ends as its guard is, which other clips blend with: none of its own way round goes into that.
    MuchOf much = {0};
    SIZED(m, much.much, n);
    for (size_t i = 0; i < n; i++) {
        double t = (double)i / fps;
        float o = s->looped || !s->blows.n ? 1.f : quick((float)(least(t, (double)(n - 1) / fps - t) / (0.13 * slow)));
        for (size_t j = 0; j < s->blows.n; j++) o = leastf(o, window_near(s->blows.p[j].c, t, 0.08 * slow));
        much.much.p[i] = o;
    }
    for (size_t i = 0; i < f->holds.n; i++) { const Hold *h = f->holds.p[i]; if (h->has_on && h->hand->side < 2) much.armed[h->hand->side] = true; }
    bool two = d->two != NO_BONE, busy[2] = {two, two};
    clear_hands(m, f, own.frames, own.fps, own.looped, busy, false, (MuchAsk){&much, much_of}, threads);
    sole_helpers(m, f, &own);
    return own;
}

static double hundredth(double t) { return round(t * 100.) / 100.; }
static bool played(Mem *mem, Mem *m, const Figure *f, Clip *c, const RPlay *plays, size_t many, bool fresh, bool long_, Pose first, const PlayHelp *help, const char **why) {
    static const char *const WHATS[11] = {"stance", "idle", "look", "strike", "block", "dodge", "jump", "hit", "fall", "gesture", "face"};
    for (size_t i = 0; i < many; i++) {
        const char *kind = member_text(m, plays[i].kind);
        if ((plays[i].what == PLAY_WHAT_STRIKE && one_of(kind, creature_STRIKES, 5) && !one_of(kind, show_STRIKES, 13)) || (plays[i].what == PLAY_WHAT_GESTURE && one_of(kind, creature_GESTURES, 10) && !one_of(kind, show_GESTURES, 28))) { *why = rig_words(mem, "%s is for a body on four legs, with forefeet", rig_quoted(m, kind)); return false; }
    }
    Show show = {.m = m, .keep = mem, .help = help, .looped = c->looped, .style = ""}, *s = &show;
    Doll *d = &s->d;
    if (!doll_new(m, f, d, why)) return false;
    // Where it stands: as it stood, or at the middle.
    float floor = roamed_stands(c);
    Pose g0 = {0};
    if (first.n) g0 = rig_where(m, f, first);
    s->base = (DollBase){v3(0.f, 0.f, floor), 0.f};
    if (first.n) {
        float yaw = yaw_deg(since_rest(d, g0, d->pelvis));
        V3 at = lerp(AT(g0, d->legs[0][2]).t, AT(g0, d->legs[1][2]).t, 0.5f);
        s->base = (DollBase){v3(at.c[0], at.c[1], floor), yaw > 180.f ? yaw - 360.f : yaw < -180.f ? yaw + 360.f : yaw};
        if (c->roam.under == UNDER_SLOPE) {
            s->has_hill = true;
            s->hill = ground_tilt(c->roam.slope[0], c->roam.slope[1]);
            floor = s->base.at.c[2] = up_hill(s->hill, at.c[0], at.c[1]);
        }
    }
    s->up = floor;
    const RPlay *p0 = &plays[0];
    const char *kind0 = member_text(m, p0->kind);
    for (size_t i = many; i-- > 0;) if (plays[i].style.is) s->style = member_text(m, plays[i].style.v);
    const char *named = text_or(m, &p0->stance, p0->what == PLAY_WHAT_STANCE ? kind0 : NULL);
    if (!named) {
        // A blow or a guard has its own; all else is done from however it stands.
        bool own = p0->what == PLAY_WHAT_STRIKE || p0->what == PLAY_WHAT_BLOCK || (p0->what == PLAY_WHAT_GESTURE && ONE_OF(kind0, "shoot", "reload", "loose"));
        if (first.n && !own) named = stands(m, g0, d, &s->base, s->style);
        if (!named) named = suits(p0, kind0, d);
    }
    bool left = p0->side.is && p0->side.v == 0;
    s->other = (left && (p0->what == PLAY_WHAT_STRIKE || p0->what == PLAY_WHAT_BLOCK) && !ONE_OF(kind0, "jab", "kick")) || d->two == 0;
    s->stance = stance_of(named, d, s->style);
    s->set = s->stance.set;
    key1(m, &s->breath, 0., 0.f, EASE_SMOOTH);
    key1(m, &s->drift, 0., 1.f, EASE_SMOOTH);
    key1(m, &s->lying, 0., 0.f, EASE_SMOOTH);
    s->dice = chance_new(p0->seed);
    bool ready = false;
    // In its guard already, it stands where that has its feet, its hips turned as they are in it: not half a step over.
    if (first.n) {
        V3 at = s->base.at, foot[2];
        for (int k = 0; k < 2; k++) foot[k] = AT(g0, d->legs[k][2]).t;
        float yaw = s->base.yaw, turned = show_own(s, &s->stance.set).pelvis[1], best = 0.05f * d->leg;
        DollBase best_at = s->base;
        for (int i = 0; i < 2; i++) {
            float way = i ? yaw - turned : yaw, off[2][2], mean[2];
            s->base = (DollBase){at, way};
            for (int k = 0; k < 2; k++) { int kk = show_side(s, k); float v[3]; show_stood(s, kk, s->stance.feet[k], v); for (int a = 0; a < 2; a++) off[k][a] = foot[kk].c[a] - v[a]; }
            for (int a = 0; a < 2; a++) mean[a] = (off[0][a] + off[1][a]) / 2.f;
            float far = 0.f;
            for (int k = 0; k < 2; k++) far = mostf(far, hypot2(off[k][0] - mean[0], off[k][1] - mean[1]));
            if (far < best) { best = far; best_at = (DollBase){v3(at.c[0] + mean[0], at.c[1] + mean[1], at.c[2]), way}; }
        }
        s->base = best_at;
        ready = best < 0.03f * d->leg;
    }
    // It starts as it stands.
    for (int k = 0; k < 2; k++) {
        int kk = show_side(s, k);
        float *v = s->spot[kk];
        if (first.n) { size_t j = d->legs[kk][2]; V3 t = AT(g0, j).t; v[0] = t.c[0]; v[1] = t.c[1]; v[2] = yaw_deg(since_rest(d, g0, j)); }
        else show_stood(s, kk, s->stance.feet[k], v);
        show_foot(s, kk, 0., v[0], v[1], 0.f, 0.f, 0.f, v[2], 0.f, EASE_STOP);
    }
    show_key(s, 0., &s->stance.set, &doll_TOGETHER, EASE_STOP);
    show_close(s, 0.);
    // Having climbed it finds its feet; else it is quick about it.
    if (first.n && !ready) show_home(s, (c->roam.has_stands ? 0.75 : 0.45) * d->slow);
    for (size_t i = 0; i < many; i++) {
        double from = s->now;
        if (!one(s, &plays[i], why)) { *why = rig_words(mem, "%s", *why); return false; }
        JsonPairs o = {0};
        member_tell(mem, &o, "act", limb_said(plays[i].what < 11 ? WHATS[plays[i].what] : ""));
        member_tell(mem, &o, "kind", limb_said(member_text(mem, plays[i].kind)));
        member_tell(mem, &o, "from", member_real(mem, hundredth(from)));
        member_tell(mem, &o, "to", member_real(mem, hundredth(s->now)));
        PUSH(mem, s->did, limb_object(o));
    }
    show_finish(s);
    // As long as it is told, or as it takes.
    double fps = (double)c->fps, whole = (double)clip_length(c);
    if (fresh && long_ && whole > s->now + 0.5 / fps) s->now = whole;
    if (fresh && long_ && whole + 0.75 / fps < s->now) { *why = rig_words(mem, "its acts take %.2f s and the clip is %.2f s long: give the clip no length, or the acts their `seconds`", s->now, whole); return false; }
    size_t n = place(round(s->now * fps)) + 1;
    Clip own = film(mem, m, s, f, n, fps, first, help->threads);
    own.fps = c->fps;
    own.stage = c->stage;
    own.things = c->things;
    // Fingers that pick up or put down stay out of what that is on.
    bool puts = false;
    for (size_t i = 0; i < many; i++) puts |= ONE_OF(member_text(m, plays[i].kind), "pick", "place");
    if (puts) for (int k = 0; k < 2; k++) if (d->has_arm[k]) clear_over(f, &own, d->arms[k], NO_BONE, (OnAsk){0});
    size_t base = fresh || !c->frames.n ? 0 : c->frames.n - 1;
    float begin = (float)base / c->fps;
    Frees free_ = {0};
    for (size_t i = 0; i < c->free.n; i++) {
        Free x = {c->free.p[i].side, {0}};
        Floats had = c->free.p[i].by;
        SIZED(mem, x.by, had.n < base ? had.n : base);
        copy(x.by.p, had.p, x.by.n * sizeof(float));
        PUSH(mem, free_, x);
    }
    for (size_t i = 0; i < own.free.n; i++) {
        size_t at = 0;
        while (at < free_.n && free_.p[at].side != own.free.p[i].side) at++;
        if (at == free_.n) PUSH(mem, free_, (Free){own.free.p[i].side, {0}});
        Floats *to = &free_.p[at].by, by = own.free.p[i].by;
        while (to->n < base) PUSH(mem, *to, 0.f);
        to->n = base;
        for (size_t j = 0; j < by.n; j++) PUSH(mem, *to, by.p[j]);
    }
    c->free = free_;
    Poses frames = {0};
    SIZED(mem, frames, base + n);
    copy(frames.p, c->frames.p, base * sizeof *frames.p);
    copy(frames.p + base, own.frames.p, n * sizeof *frames.p);
    c->frames = frames;
    for (size_t i = 0; i < s->events.n; i++) { Event e = s->events.p[i]; e.t += begin; e.name = rig_words(mem, "%s", e.name); ADDED(mem, c->events, e); }
    for (size_t i = 0; i < s->tossed.n; i++) { V2 w = {{(float)s->tossed.p[i].c[0] + begin, (float)s->tossed.p[i].c[1] + begin}}; ADDED(mem, c->tossed, w); }
    for (size_t i = 0; i < s->notes.n; i++) ADDED(mem, c->notes, rig_words(mem, "%s", s->notes.p[i]));
    if (c->morphs.n) {
        FloatsList all = {0};
        Floats last = c->morphs.p[c->morphs.n - 1];
        SIZED(mem, all, base + n);
        for (size_t i = 0; i < all.n; i++) {
            Floats from = i < c->morphs.n ? c->morphs.p[i] : last;
            all.p[i] = (Floats){0};
            SIZED(mem, all.p[i], from.n);
            copy(all.p[i].p, from.p, from.n * sizeof(float));
        }
        c->morphs = all;
    }
    if (help->lives) help->lives(help->of, mem, f, c, plays, many, s->did, (double)begin);
    JsonPairs o = {0};
    member_tell(mem, &o, "acts", (Json){.kind = JSON_LIST, .n = s->did.n, .list = s->did.p});
    ADDED(mem, c->did, limb_object(o));
    if (only_stands(s)) taken_owe(mem, c, 0);
    if (s->parried) taken_owe(mem, c, 1);
    return true;
}
bool show_play(Mem *mem, const Figure *f, Clip *c, const RPlay *plays, size_t n, bool fresh, bool long_, Pose first, const PlayHelp *help, const char **why) {
    if (!n) return true;
    if (creature_acts(mem, f)) return creature_play(mem, f, c, plays, n, fresh, long_, first, help, why);
    Mem own;
    mem_open(&own);
    bool ok = played(mem, &own, f, c, plays, n, fresh, long_, first, help, why);
    if (!ok) *why = rig_words(mem, "%s", *why);
    mem_close(&own);
    return ok;
}

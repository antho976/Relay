#include "act/show.h"

// Blows, guards, falls and leaps. Each is wound up the other way first, led by the hips, past its mark and settled back; a leap is as long in
// the air as the ground's pull says.
#define KEY(t, set, lag) show_key(s, t, set, lag, EASE_SMOOTH)
static float real_or(RRealOpt x, double or_) { return (float)(x.is ? x.v : or_); }
static void loose_hands(DollSet *s) { for (int k = 0; k < 2; k++) s->aim[k][4] = 0.f; }
static DollFoot flat_at(float x, float y, float tip, float yaw) { return (DollFoot){{x, y, 0.f, tip, 0.f, yaw, 0.f}}; }
static void put_foot(Show *s, int k, double t, DollFoot v, REase e) { score_step(s->m, &s->s, k, t, v, e); }
static DollSet mixed_as(const DollSet *a, const DollSet *b, float x, const DollSet *aims) { DollSet o = doll_mix(a, b, x); memcpy(o.aim, aims->aim, sizeof o.aim); return o; }
static bool long_of(const Show *s, int kk) { const DollHand *h = &s->d.hands[kk]; return h->has_long && h->long_[0] > 0.25f * s->d.size; }

// ---- five numbers from which what they cost, squared, is least, none past its own ends
typedef struct { void *of; void (*cost)(void *of, const float x[5], float out[8]); } Costs;
static float cost_at(const Costs *c, const float x[5], float out[8]) { c->cost(c->of, x, out); float s = -0.f; for (int i = 0; i < 8; i++) s += out[i] * out[i]; return s; }
static void least_five(float x[5], const float lo[5], const float hi[5], const Costs *c) {
    float e[8], e1[8], now = cost_at(c, x, e), damp = 1e-3f;
    for (int turn = 0; turn < 12; turn++) {
        float j[5][8];
        for (int i = 0; i < 5; i++) {
            float y[5], step;
            memcpy(y, x, sizeof y);
            step = y[i] + 0.01f > hi[i] ? -0.01f : 0.01f;
            y[i] += step;
            cost_at(c, y, e1);
            for (int k = 0; k < 8; k++) j[i][k] = (e1[k] - e[k]) / step;
        }
        double a[5][6];
        for (int r = 0; r < 5; r++) {
            for (int i = 0; i < 5; i++) { double s = -0.; for (int k = 0; k < 8; k++) s += (double)(j[r][k] * j[i][k]); a[r][i] = s; }
            double s = -0.;
            for (int k = 0; k < 8; k++) s += (double)(j[r][k] * e[k]);
            a[r][5] = -s;
        }
        float was = now;
        for (int n = 0; n < 5; n++) {
            double b[5][6], step[5];
            memcpy(b, a, sizeof b);
            for (int r = 0; r < 5; r++) b[r][r] += (double)damp * (b[r][r] + 1e-3);
            grip_solve(b, step);
            float y[5];
            for (int i = 0; i < 5; i++) y[i] = withinf(x[i] + withinf((float)step[i], -0.5f, 0.5f), lo[i], hi[i]);
            float s = cost_at(c, y, e1);
            if (s < now) { memcpy(x, y, sizeof y); memcpy(e, e1, sizeof e); now = s; damp = mostf(damp * 0.3f, 1e-6f); break; }
            damp *= 6.f;
        }
        if (was - now < was * 1e-3f) break;
    }
}

/// The hips well ahead of the hand.
static const Lag WIND = {.hips = -0.05, .pelvis = -0.03, .arm = {0.02, 0.015}, .wrist = {0.04, 0.035}};

/// The point of a hand, or of what it holds, that hits: from the hand's bone at rest.
static V3 edge_of(const Show *s, int kk, const char *kind) {
    const DollHand *h = &s->d.hands[kk];
    if (long_of(s, kk) && !ONE_OF(kind, "jab", "punch", "hook", "uppercut", "bash")) return add(h->grip, mul(h->blade, h->long_[0] * (eq(kind, "thrust") ? 0.985f : 0.8f)));
    return mul(h->ahead, 0.095f * s->d.size);
}
/// Faces another way: the feet step round if it is far.
void fight_face(Show *s, float yaw, double long_) {
    float d = fmodf(yaw - s->base.yaw + 540.f, 360.f);
    d = (d < 0.f ? d + 360.f : d) - 180.f;
    if (fabsf(d) < 12.f) return;
    s->base.yaw += d;
    size_t n = place((double)ceilf(fabsf(d) / 100.f));
    float from = s->base.yaw - d;
    double t = s->now;
    int first = d > 0.f ? 0 : 1;
    for (size_t i = 0; i < n; i++)
        for (int j = 0; j < 2; j++) {
            int kk = j ? 1 - first : first;
            DollBase part = s->base;
            float to[3];
            s->base.yaw = from + d * (float)(i + 1) / (float)n;
            show_stood(s, kk, s->stance.feet[show_side(s, kk)], to);
            s->base = part;
            double a = t + long_ * ((double)i + 0.06 + 0.44 * (double)j) / (double)n;
            show_step(s, kk, a, a + long_ * 0.42 / (double)n, to, 0.12f);
        }
    DollSet g = s->stance.set;
    KEY(t + long_, &g, &doll_EASILY);
    s->now = t + long_;
}
/// Level to a place, or straight ahead when that is under it.
static V3 way_to(const Show *s, V3 target) {
    V3 v = sub(target, s->base.at);
    return hypot2(v.c[0], v.c[1]) > 0.2f * s->d.leg ? unit(v3(v.c[0], v.c[1], 0.f)) : quat_turn(base_turn(&s->base), v3(0.f, -1.f, 0.f));
}

// ---- what hits brought to what it is to hit
typedef struct { Show *s; int kk, k; size_t j; V3 from, way, target; DollBase home, there; float lunge; bool drive; DollSet was, now; float first[5]; Pose pose; } Meet;
/// Where it hits in a pose when nothing is told.
static void mine(const Meet *q, const DollSet *set, V3 *hand, V3 *on) {
    const Show *s = q->s;
    const Doll *d = &s->d;
    DollFoot foot[2];
    V3 gone = sub(s->base.at, q->home.at), step = quat_turn(base_turn(&s->base), v3(0.f, -q->lunge * d->leg, 0.f));
    for (int i = 0; i < 2; i++) foot[i] = flat_at(s->spot[i][0] + gone.c[0], s->spot[i][1] + gone.c[1], 0.f, s->spot[i][2]);
    int lead = show_side(s, 0), rear = show_side(s, 1);
    foot[lead].c[0] += step.c[0];
    foot[lead].c[1] += step.c[1];
    if (q->drive) foot[rear].c[3] = 24.f;
    DollSet own = show_own(s, set);
    own.hips[2] -= doll_short(d, &own, &s->base, foot, (float[2]){0.f, 0.f}) / d->leg;
    doll_pose(d, &own, &s->base, foot, 0.f, q->pose);
    Trs h = member_at(d->f, q->pose, q->j);
    *hand = h.t;
    // The bone's own turn since rest, carrying the point.
    *on = quat_turn(quat_norm(quat_mul(h.r, quat_inv(AT(d->rest, q->j).r))), q->from);
}
static float up_to(const Meet *q, const DollSet *set, V3 to) {
    DollSet own = show_own(q->s, set);
    V3 v = sub(to, doll_shoulder(&q->s->d, q->kk, &own, &q->s->base));
    return atan2f(v.c[2], mostf(dot(v, q->way), 0.1f * q->s->d.leg));
}
static float side_of(const Meet *q, V3 p) { V3 v = base_own(&q->home, p); return to_degrees(atan2f(v.c[0], mostf(-v.c[1], 0.05f * q->s->d.leg))); }
static DollSet put(const Meet *q, const DollSet *n, const float x[5]) {
    DollSet o = *n;
    o.arm[q->k][0] = x[0] * 60.f;
    o.arm[q->k][1] = x[1] * 60.f;
    o.arm[q->k][2] = x[2];
    o.hips[2] = q->was.hips[2] - 0.15f * x[4];
    o.chest[0] = q->was.chest[0] + 26.f * x[4];
    o.pelvis[0] = q->was.pelvis[0] + 9.f * x[4];
    return o;
}
static V3 miss(Meet *q, const float x[5]) {
    q->s->base = q->there;
    q->s->base.at = add(q->there.at, mul(q->way, x[3] * q->s->d.leg));
    DollSet set = put(q, &q->now, x);
    V3 hand, on;
    mine(q, &set, &hand, &on);
    return sub(q->target, add(hand, on));
}
static void missed(void *of, const float x[5], float out[8]) {
    Meet *q = of;
    V3 off = miss(q, x);
    for (int i = 0; i < 3; i++) out[i] = off.c[i] * 12.f / q->s->d.leg;
    out[3] = (x[0] - q->first[0]) * 0.10f;
    out[4] = (x[1] - q->first[1]) * 0.12f;
    out[5] = (x[2] - q->first[2]) * 0.5f;
    out[6] = x[3] * 0.02f;
    out[7] = x[4] * 0.30f;
}
static size_t poses_of(Blow *b, size_t i, DollSet **out) {                  // every pose of a blow, one by one; how many there are
    DollSet *own[5] = {&b->wind, &b->top, &b->hit, &b->past, &b->over};
    size_t n = 5 + b->ups.n + b->mids.n + b->backs.n;
    if (i < 5) *out = own[i];
    else if ((i -= 5) < b->ups.n) *out = &b->ups.p[i].set;
    else if ((i -= b->ups.n) < b->mids.n) *out = &b->mids.p[i].set;
    else if ((i -= b->mids.n) < b->backs.n) *out = &b->backs.p[i].set;
    return n;
}
/// The blade and the arm turned up or down to the target, the knees and the back bent for what is low, and all of it as far ahead as that blow is
/// best struck from. How far that is from where it stands, and how far round.
static V3 meet(Show *s, int kk, int k, Blow *b, const float told[5], V3 target, const char *kind, float *round_) {
    const Doll *d = &s->d;
    float leg = d->leg;
    bool thrust = eq(kind, "thrust");
    Meet m = {.s = s, .kk = kk, .k = k, .j = d->has_arm[kk] ? d->arms[kk][2] : 0, .from = edge_of(s, kk, kind), .way = way_to(s, target), .target = target, .home = s->base, .lunge = b->lunge, .drive = b->drive}, *q = &m;
    m.pose = rig_rest(s->m, d->f);
    V3 hand, on;
    mine(q, &b->hit, &hand, &on);
    float level = up_to(q, &b->hit, add(hand, on));
    // It turns until that is where this blow comes, and looks at it all the same.
    float yaw = withinf(side_of(q, target) - side_of(q, add(hand, on)), -32.f, 32.f);
    if (fabsf(yaw) < 3.f) yaw = 0.f;
    s->base.yaw += yaw;
    float look = s->other ? yaw : -yaw;
    DollSet *each = NULL;
    for (size_t i = 0; i < poses_of(b, i, &each); i++) each->head[1] += look;
    DollSet was = m.was = b->hit;
    // The arm's way and reach, how far ahead, and how far down: from how the blow is told, as little as brings it there.
    m.first[0] = was.arm[k][0] / 60.f;
    m.first[1] = was.arm[k][1] / 60.f;
    m.first[2] = was.arm[k][2];
    m.there = (DollBase){m.home.at, s->base.yaw};
    DollSet best = b->hit;
    float off = 3.40282347e+38f, far = 0.f, dip = 0.f, x[5];
    m.now = b->hit;
    memcpy(x, m.first, sizeof x);
    static const float LO[5] = {-1.6f, -1.35f, 0.36f, -0.75f, 0.f}, HI[5] = {1.7f, 1.35f, 0.985f, 1.5f, 1.f};
    // The wrist for the arm, then the arm for the wrist.
    for (int i = 0; i < 4; i++) {
        s->base.at = add(m.home.at, mul(m.way, x[3] * leg));
        if (told[4] > 0.f) {
            float tilt = (up_to(q, &m.now, target) - level) * (thrust ? 0.45f : 0.8f);
            Quat a = quat_norm(quat_mul(quat_axis(XWAY, -tilt), (Quat){{told[0], told[1], told[2], told[3]}}));
            PUTS(m.now.aim[k], a.c[0], a.c[1], a.c[2], a.c[3], told[4]);
            doll_ease(d, k, &m.now, &was);
        }
        least_five(x, LO, HI, &(Costs){q, missed});
        float left = len(miss(q, x));
        m.now = put(q, &m.now, x);
        if (left < off) { best = m.now; off = left; far = x[3] * leg; dip = x[4]; }
        if (left < 0.012f * d->size) break;
    }
    s->base = m.home;
    if (off > 0.03f * d->size)
        PUSH(s->m, s->notes, rig_words(s->m, "strike(\"%s\") stays %.0f cm short of `at`: %s", kind, (double)(off * 100.f),
            target.c[2] - m.home.at.c[2] > 2.15f * leg ? "it is too high for that" : far > 1.4f * leg ? "put it nearer, or step() to it first" : "put it where this can reach, or strike another way"));
    b->hit = best;
    // What comes before and after goes with it.
    DollSet *ends[2] = {&b->past, &b->over};
    for (int e = 0; e < 2; e++) {
        DollSet *o = ends[e];
        o->hips[2] -= 0.15f * dip;
        o->chest[0] += 26.f * dip;
        o->pelvis[0] += 9.f * dip;
        // A point goes on along its line; an edge comes down out of it.
        for (int i = 0; i < 2; i++) o->arm[k][i] += (best.arm[k][i] - was.arm[k][i]) * (thrust ? 1.f : 0.6f);
        if (thrust) memcpy(o->aim[k], best.aim[k], sizeof best.aim[k]);
    }
    for (size_t j = 0; j < b->mids.n; j++) for (int i = 0; i < 2; i++) b->mids.p[j].set.arm[k][i] += (best.arm[k][i] - was.arm[k][i]) * (float)b->mids.p[j].at;
    if (thrust && told[4] > 0.f) {
        // A point goes home along its own line, and does not swing in to it.
        DollBase stood = s->base;
        s->base = (DollBase){add(m.home.at, mul(m.way, far)), m.home.yaw + yaw};
        mine(q, &b->hit, &hand, &on);
        V3 back = mul(unit(on), 0.46f * d->arm);
        memcpy(b->wind.aim[k], best.aim[k], sizeof best.aim[k]);
        memcpy(b->top.aim[k], best.aim[k], sizeof best.aim[k]);
        for (size_t j = 0; j < b->mids.n; j++) {
            BlowPose *o = &b->mids.p[j];
            memcpy(o->set.aim[k], best.aim[k], sizeof best.aim[k]);
            show_hand_at(s, k, &o->set, sub(hand, mul(back, 2.f * (1.f - (float)o->at))));
        }
        s->base = stood;
    }
    *round_ = yaw;
    return mul(m.way, far);
}
/// How far a kick has to come nearer, or stay off.
static V3 nearer(Show *s, const Blow *b, V3 target, const char *kind) {
    float leg = s->d.leg;
    V3 hip = base_point(&s->base, v3(b->hit.hips[0] * leg, b->hit.hips[1] * leg, 0.f)), way = way_to(s, target);
    float up = target.c[2] - s->base.at.c[2] - leg * (1.f + b->hit.hips[2]), long_ = 0.98f, high = 0.72f;
    if (eq(kind, "knee")) { long_ = 0.50f; high = 0.20f; }
    if (eq(kind, "roundhouse")) { long_ = 0.96f; high = 0.80f; }
    if (up > (high + 0.12f) * leg) PUSH(s->m, s->notes, rig_words(s->m, "strike(\"%s\") stays %.0f cm short of `at`: it is too high for that", kind, (double)((up - high * leg) * 100.f)));
    up = withinf(up, -0.8f * leg, high * leg);
    float want = sqrtf(mostf((long_ * leg) * (long_ * leg) - up * up, 0.04f * leg * leg));
    return mul(way, withinf(dot(sub(target, hip), way) - want, -0.75f * leg, 1.5f * leg));
}
/// The leg that kicks: knee first, then out, back the way it came, and down.
static void kicks(Show *s, const char *kind, int kk, const float down[3], const double t[4], const V3 *target, double pace) {
    const Doll *d = &s->d;
    float leg = d->leg, ankle = AT(d->rest, d->legs[kk][2]).t.c[2], sg = SIDE_OF(kk), yaw = s->base.yaw;
    bool knee = eq(kind, "knee"), round_ = eq(kind, "roundhouse");
    DollBase b = s->base;
#define AT_LEG(out, ahead, up) base_point(&b, v3((out) * leg * sg, -(ahead) * leg, ankle + (up) * leg))
#define AIR_TO(when, p, tip, yaw_, loose) put_foot(s, kk, when, doll_air(d, kk, p, tip, yaw_, loose), EASE_SMOOTH)
    float was[3] = {s->spot[kk][0], s->spot[kk][1], s->spot[kk][2]};
    show_plant(s, kk, t[0] + 0.02 * pace);
    // The heel comes up as the weight goes over the other.
    put_foot(s, kk, t[0] + 0.10 * pace, flat_at(was[0], was[1], 30.f, was[2]), EASE_SMOOTH);
    if (hypot2(was[0] - down[0], was[1] - down[1]) > 0.08f * leg) {
        // Stepping in, it goes by close to the one that stands.
        V3 m = lerp(v3(was[0], was[1], 0.f), v3(down[0], down[1], 0.f), 0.06f);
        AIR_TO(t[0] + 0.10 * pace + (t[1] - t[0]) * 0.34, v3(m.c[0], m.c[1], ankle + 0.25f * leg), 34.f, was[2] + (yaw - was[2]) * 0.3f, 0.7f);
    } else {
        // From where it stands it comes up before it goes on, its ankle over its toes, and so high that they are off the floor.
        V3 ahead = quat_turn(turn_by(ZWAY, was[2]), v3(0.f, -0.08f * leg, 0.f));
        AIR_TO(t[0] + 0.10 * pace + (t[1] - t[0]) * 0.20, v3(was[0] + ahead.c[0], was[1] + ahead.c[1], ankle + 0.23f * leg), 40.f, was[2], 0.8f);
    }
    memcpy(s->spot[kk], down, sizeof s->spot[kk]);
    static const float HOW[3][3][3] = {{{0.08f, 0.10f, 0.30f}, {0.05f, 0.30f, 0.50f}, {0.08f, 0.06f, 0.34f}}, {{0.42f, 0.02f, 0.50f}, {0.0f, 0.98f, 0.96f}, {-0.02f, 0.36f, 0.60f}}, {{0.08f, 0.24f, 0.56f}, {0.0f, 1.13f, 0.93f}, {0.06f, 0.30f, 0.52f}}};
    const float (*how)[3] = HOW[knee ? 0 : round_ ? 1 : 2], *cham = how[0], *out = how[1], *back = how[2];
    AIR_TO(t[1] + 0.02 * pace, AT_LEG(cham[0], cham[1], cham[2]), eq(kind, "kick") ? -12.f : 26.f, yaw + (round_ ? -40.f * -sg : 0.f), 1.f);
    if (round_) AIR_TO(t[1] + (t[2] - t[1]) * 0.55, AT_LEG(0.40f, 0.55f, 0.72f), 30.f, yaw + 30.f * sg, 1.f);
    V3 p = AT_LEG(out[0], out[1], out[2]);
    if (target && !knee) { V3 v = base_own(&b, *target); p = base_point(&b, v3(v.c[0], v.c[1] + leg * 0.04f, leastf(v.c[2] - b.at.c[2], leg * (round_ ? 1.78f : 1.70f)))); }
    float toe = eq(kind, "kick") ? -14.f : round_ ? 32.f : 34.f;
    AIR_TO(t[2], p, toe, yaw, 1.f);
    p = round_ ? AT_LEG(-0.22f, 0.70f, 0.74f) : add(p, mul(sub(AT_LEG(back[0], back[1], back[2]), p), 0.12f));
    AIR_TO(t[3], p, toe, yaw, 1.f);
#define U(x) (t[3] + (x) * pace)
    AIR_TO(U(0.16), AT_LEG(back[0], back[1], back[2]), 20.f, yaw, 1.f);
    AIR_TO(U(0.34), lerp(AT_LEG(back[0], 0.f, 0.10f), v3(down[0], down[1], ankle + 0.12f * leg), 0.96f), 14.f, down[2], 0.3f);
    put_foot(s, kk, U(0.45), flat_at(down[0], down[1], 16.f, down[2]), EASE_SMOOTH);
    put_foot(s, kk, U(0.53), flat_at(down[0], down[1], 0.f, down[2]), EASE_STOP);
    // The other turns under it.
    int o = 1 - kk;
    float other[3] = {s->spot[o][0], s->spot[o][1], s->spot[o][2]};
    show_plant(s, o, t[1] - 0.06 * pace);
    show_pivot(s, o, t[2], other[2] + (round_ ? 62.f : 14.f) * SIDE_OF(o), round_ ? 16.f : 7.f, EASE_SMOOTH);
    show_plant(s, o, t[3]);
    show_pivot(s, o, U(0.34), other[2], 0.f, EASE_STOP);
    memcpy(s->spot[o], other, sizeof other);
    put_foot(s, o, U(0.36), flat_at(other[0], other[1], 0.f, other[2]), EASE_STOP);
}

static Lag paced(const Lag *l, double k) {
    return (Lag){l->hips * k, l->pelvis * k, l->chest * k, l->head * k, l->shoulder * k, {l->arm[0] * k, l->arm[1] * k}, {l->wrist[0] * k, l->wrist[1] * k}};
}
typedef struct { DollBase now, was; float yaw; } Gone;
static void goes_to(const Gone *q, const float s[3], float out[3]) {
    V3 p = base_point(&q->now, base_own(&q->was, v3(s[0], s[1], 0.f)));
    float yaw = s[2] + q->yaw;
    out[0] = p.c[0];
    out[1] = p.c[1];
    out[2] = yaw;
}
static void eased_like(const Show *s, int k, BlowPoses l, bool back, DollSet near) {
    for (size_t i = 0; i < l.n; i++) { DollSet *o = &l.p[back ? l.n - 1 - i : i].set; doll_ease(&s->d, k, o, &near); near = *o; }
}
bool fight_strike(Show *s, const RPlay *p, const char **why) {
    const Doll *d = &s->d;
    const char *kind = member_text(s->m, p->kind);
    // One blow into the next: no coming back between them, and the feet where they are.
    bool chained = s->after.is, foot = ONE_OF(kind, "kick", "roundhouse", "knee");
    s->after.is = false;
    if (p->side.is && p->side.v == 0 && !ONE_OF(kind, "jab", "hook") && !s->other && s->now == 0.) s->other = true;
    int k = !ONE_OF(kind, "jab", "hook", "bash"), kk = show_side(s, k);
    V3 target = {{0}};
    if (p->at && !show_place(s, p->at, "strike() `at`", &target, why)) return false;
    if (p->at && !chained) fight_face(s, show_toward(s->base.at, target), show_s(s, 0.45));
    Blow b = written_blow(s->m, kind, &s->stance.set, d->two != NO_BONE);
    // Its blade's way as it is told, before that is the wrist's.
    float told[5];
    memcpy(told, b.hit.aim[k], sizeof told);
    for (int i = 0; i < 2; i++) doll_ease(d, i, &b.hit, NULL);
    // Out of one blow into another that is wound up far from where that ended, the hand goes up and round outside the shoulder with its blade
    // away from the head: straight across, the blade would go through the neck and be thrust out from there with the arm.
    if (chained && !foot && !b.ups.n && long_of(s, kk)) {
        DollSet last = s->set;
        if (hypot2(b.wind.arm[k][0] - last.arm[k][0], b.wind.arm[k][1] - last.arm[k][1]) > 60.f) {
            DollSet m = doll_mix(&last, &b.wind, 0.5f);
            m.arm[k][0] = mostf(m.arm[k][0], 24.f);
            m.arm[k][1] = mostf(m.arm[k][1] + 14.f, 6.f);
            m.arm[k][2] = mostf(m.arm[k][2], 0.72f);
            doll_aim(&m, k, v3(-0.52f, 0.22f, 0.82f), v3(-0.30f, -0.93f, 0.10f));
            PUSH(s->m, b.ups, (BlowPose){m, 0.5});
        }
    }
    float force = (float)within(p->power, 0.3, 2.), leg = d->leg;
    DollSet g = s->stance.set;
    b.long_[0] *= 0.8 + 0.2 * (double)force;
    b.long_[1] /= pow((double)force, 0.25);
    if (chained) { b.long_[0] *= 0.95; b.lunge = 0.f; }
    // As near to what it is to hit as this blow wants: the feet take it there as it is wound up.
    DollBase start = s->base;
    float start_spot[2][3];
    memcpy(start_spot, s->spot, sizeof start_spot);
    if (chained && s->started) { start = s->start; memcpy(start_spot, s->start_spot, sizeof start_spot); }
    V3 by = {{0}};
    float yaw = 0.f;
    if (p->at) by = foot ? nearer(s, &b, target, kind) : meet(s, kk, k, &b, told, target, kind, &yaw);
    Gone gone_ = {.was = s->base, .yaw = yaw};
    float gone = dot(by, quat_turn(base_turn(&gone_.was), v3(0.f, -1.f, 0.f))) / leg;
    s->base = gone_.now = (DollBase){add(gone_.was.at, by), gone_.was.yaw + yaw};
    // So little is the hips' alone.
    float far = 0.f, there[2][3];
    for (int i = 0; i < 2; i++) { goes_to(&gone_, s->spot[i], there[i]); far = mostf(far, hypot2(s->spot[i][0] - there[i][0], s->spot[i][1] - there[i][1]) / leg); }
    if (far < 0.10f) far = 0.f;
    if (far > 0.f) { b.long_[0] = most(b.long_[0] + 0.10 + 0.26 * (double)far, 0.36 + 0.24 * (double)far); b.long_[4] += 0.30 * (double)far; }
    // Gone further than a step, it stays there.
    if (far > 0.45f) { start = s->base; memcpy(start_spot, there, sizeof there); }
    s->started = true;
    s->start = start;
    memcpy(s->start_spot, start_spot, sizeof start_spot);
    // The blow itself was first; what is before and after it is near to that.
    for (int i = 0; i < 2; i++) {
        doll_ease(d, i, &b.past, &b.hit);
        doll_ease(d, i, &b.over, &b.past);
        eased_like(s, i, b.backs, false, b.over);
        eased_like(s, i, b.mids, true, b.hit);
        DollSet near = b.mids.n ? b.mids.p[0].set : b.hit;
        doll_ease(d, i, &b.wind, &near);
        eased_like(s, i, b.ups, false, g);
        doll_ease(d, i, &b.top, &b.wind);
    }
    // A harder blow is wound up further, and longer.
    b.wind = doll_mix(&g, &b.wind, 0.72f + 0.28f * force);
    b.top = doll_mix(&g, &b.top, 0.72f + 0.28f * force);
    // How long it hangs at the top of it.
    double hang = 0.2 * b.long_[0], usual = -0., l[5];
    for (int i = 0; i < 5; i++) usual += b.long_[i];
    usual += hang;
    double pace = p->seconds.is ? p->seconds.v / usual : d->slow;
    for (int i = 0; i < 5; i++) l[i] = b.long_[i] * pace;
    double t0 = s->now, wound = t0 + l[0], off = wound + hang * pace, hit = off + l[1], past = hit + l[2];
    float lunge = b.lunge;
    // A cut is cracked like a whip, the hand after the arm; a point is held on its line from the start.
    Lag whip = doll_WHIP, no_arm;
    if (eq(kind, "thrust")) { whip.arm[0] = doll_WHIP.arm[0] * 0.4; whip.wrist[0] = whip.wrist[1] = 0.; }
    no_arm = whip;
    no_arm.arm[0] = no_arm.arm[1] = 0.;
    static const Lag PAST = {.hips = -0.02, .pelvis = -0.02, .arm = {0.02, 0.01}, .wrist = {0.04, 0.02}}, OVER = {.hips = 0.02, .pelvis = 0.03, .chest = 0.02, .head = 0.04, .arm = {0.03, 0.}, .wrist = {0.05, 0.03}};
    Lag wind = paced(&WIND, pace), whips = paced(&whip, pace), mids = paced(&no_arm, pace), pasts = paced(&PAST, pace), overs = paced(&OVER, pace);
    ArmedGun gun;
    s->leads = d->two != NO_BONE && !armed_of(d, &gun);
    if (s->leads && !s->led.n) { const DollSet from = show_own(s, &s->set); show_led(s, t0, &from); }
    for (size_t i = 0; i < b.ups.n; i++) KEY(t0 + l[0] * b.ups.p[i].at, &b.ups.p[i].set, &wind);
    KEY(wound, &b.wind, &wind);
    // Not still at the top of it: the hand a little further, the hips gone already.
    KEY(off, &b.top, &whips);
    for (size_t i = 0; i < b.mids.n; i++) KEY(off + l[1] * b.mids.p[i].at, &b.mids.p[i].set, &mids);
    KEY(hit, &b.hit, &whips);
    KEY(past, &b.past, &pasts);
    // Held, and still on its way: a body that is stopped dead is a statue.
    s->now = past + l[3];
    KEY(s->now, &b.over, &overs);
    s->leads = false;
    // Its feet.
    int lead = show_side(s, 0), rear = show_side(s, 1);
    double up = wound - t0;
    float to[3];
    if (foot) {
        // Onto the leg that carries it, and the other goes by.
        if (far > 0.f) { goes_to(&gone_, s->spot[1 - kk], to); show_step(s, 1 - kk, t0, t0 + up * 0.72, to, 0.08f); }
        if (far > 0.f) goes_to(&gone_, s->spot[kk], to); else memcpy(to, s->spot[kk], sizeof to);
        kicks(s, kind, kk, to, (double[4]){far > 0.f ? t0 + up * (0.5 - 0.3 * (double)leastf(far, 1.f)) : t0, wound, hit, past}, p->at ? &target : NULL, pace);
    } else {
        // A little ahead, the back foot comes up under it and the front one goes on with the blow; further, one after the other.
        bool small = gone > 0.f && far < 0.45f;
        int first = gone > 0.f ? lead : rear;
        if (far > 0.f && small) { goes_to(&gone_, s->spot[rear], to); show_step(s, rear, t0, t0 + up * 0.85, to, 0.08f); }
        else if (far > 0.f)
            for (int i = 0; i < 2; i++) { int f = i ? 1 - first : first; goes_to(&gone_, s->spot[f], to); double a = t0 + up * 0.46 * (double)i; show_step(s, f, a, a + up * 0.50, to, 0.09f); }
        if (lunge > 0.03f || (small && far > 0.f)) {
            if (small) goes_to(&gone_, s->spot[lead], to); else memcpy(to, s->spot[lead], sizeof to);
            V3 a = base_point(&s->base, sub(base_own(&s->base, v3(to[0], to[1], 0.f)), v3(0.f, lunge * leg, 0.f)));
            show_step(s, lead, wound - 0.10 * pace, hit - 0.015 * pace, (float[3]){a.c[0], a.c[1], to[2]}, 0.09f);
        }
        if (b.drive) {
            float way = s->spot[rear][2];
            show_plant(s, rear, off - 0.02 * pace);
            show_pivot(s, rear, hit + 0.02, way + (s->base.yaw - way) * 0.46f, 26.f + 26.f * lunge, EASE_SMOOTH);
            show_plant(s, rear, past);
        }
    }
    window(s->m, &s->blows, wound, past);
    window(s->m, &s->strikes, off, hit);
    show_event(s, "hit", hit - 0.03, 0.03 + l[2] * 0.4, foot ? d->legs[kk][2] : d->has_arm[kk] ? d->arms[kk][2] : 0);
    fight_puff(s, t0, s->now, 0.25f + 0.2f * force);
    s->after = (After){.is = true, .long_ = l[4], .to = start, .foot = foot, .backs = b.backs};
    memcpy(s->after.home, start_spot, sizeof start_spot);
    return true;
}
/// Breathes harder from here on, and gets over it in a while.
void fight_puff(Show *s, double from, double to, float much) {
    float was = limb_along1(s->breath, from, -1.);
    double last = s->breath.n ? s->breath.p[s->breath.n - 1].t + 1e-3 : 0.;
    key1(s->m, &s->breath, most(from, last), was, EASE_SMOOTH);
    key1(s->m, &s->breath, to, leastf(was + much, 1.f), EASE_SMOOTH);
}
static bool off_home(const Show *s, const After *a, int k) { return hypot2(a->home[k][0] - s->spot[k][0], a->home[k][1] - s->spot[k][1]) > 0.03f * s->d.leg; }
/// Back to its guard, a little past it and settled.
void fight_recover(Show *s, const After *a) {
    double t = s->now, long_ = a->long_;
    DollSet g = s->stance.set, last = s->set, over = mixed_as(&last, &g, 1.05f, &g), half = doll_mix(&last, &g, 0.5f);
    for (int k = 0; k < 2; k++) { half.arm[k][1] -= 5.f; half.arm[k][2] = leastf(half.arm[k][2], 0.8f); }
    bool both = off_home(s, a, 0) && off_home(s, a, 1);
    if (both) long_ = most(long_, show_s(s, 0.74));
    DollBase was = s->base;
    s->base = (DollBase){lerp(was.at, a->to.at, 0.5f), was.yaw + (a->to.yaw - was.yaw) * 0.5f};
    Lag slack = doll_EASILY;
    slack.arm[0] = 0.03; slack.arm[1] = 0.04;
    slack.wrist[0] = slack.wrist[1] = 0.05;
    s->leads = s->led.n > 0;
    if (!a->backs.n) KEY(t + long_ * 0.42, &half, &slack);
    for (size_t i = 0; i < a->backs.n; i++) KEY(t + long_ * a->backs.p[i].at, &a->backs.p[i].set, &slack);
    s->base = a->to;
    KEY(t + long_ * 0.8, &over, &doll_EASILY);
    show_key(s, t + long_ * 1.1, &g, &doll_EASILY, EASE_STOP);
    s->leads = false;
    // The one further from where it goes first.
    float on[2];
    for (int k = 0; k < 2; k++) on[k] = base_own(&s->base, v3(s->spot[k][0] - a->home[k][0], s->spot[k][1] - a->home[k][1], 0.f)).c[1];
    int first = on[1] < on[0];
    for (int i = 0; i < 2; i++) {
        int k = i ? 1 - first : first;
        const float *to = a->home[k];
        Keys had = s->s.foot[k];
        bool tipped = had.n && had.p[had.n - 1].c[3] > 1.f;
        if (off_home(s, a, k)) {
            double from = !both ? 0.18 : i == 0 ? 0.08 : 0.44, end = !both ? 0.62 : i == 0 ? 0.46 : 0.84;
            show_step(s, k, t + long_ * from, t + long_ * end, to, 0.08f);
        } else if (tipped && !a->foot) {
            show_plant(s, k, t + long_ * 0.15);
            show_pivot(s, k, t + long_ * 0.6, to[2], 0.f, EASE_STOP);
            memcpy(s->spot[k], to, sizeof s->spot[k]);
            put_foot(s, k, t + long_ * 0.62, flat_at(to[0], to[1], 0.f, to[2]), EASE_STOP);
        }
    }
    s->now = t + long_ * 1.1 + 0.02;
    if (s->blows.n) s->blows.p[s->blows.n - 1].c[1] = s->now;
    show_close(s, s->now);
    for (int k = 0; k < 2; k++) show_plant(s, k, s->now);
}

typedef struct { double at; float far; DollSet set; } ParryPose;
LIST(ParryPose, ParryPoses);
void fight_block(Show *s, const RPlay *p) {
    const Doll *d = &s->d;
    DollSet g = s->stance.set, b = g;
    bool armed = doll_armed(d, show_side(s, 1));
    const char *kind = member_text(s->m, p->kind);
    if (!*kind) kind = eq(s->stance.name, "shield") ? "shield" : armed ? "high" : "arms";
    PUTS(b.hips, g.hips[0], g.hips[1] + 0.03f, g.hips[2] - 0.05f);
    b.chest[0] += 5.f;
    if (!armed && eq(kind, "high")) {
        // With bare arms: over the brow, a forearm out against it, both down before the belly.
        PUTS(b.shoulder[1], 14.f, 4.f); PUTS(b.arm[1], -26.f, 50.f, 0.56f, 62.f); PUTS(b.wrist[1], 0.f, 0.f, 40.f); PUTS(b.arm[0], -8.f, 16.f, 0.42f, 8.f);
        b.head[0] += 12.f; b.chest[1] += 8.f; b.chest[2] -= 5.f; b.hips[2] -= 0.03f;
    } else if (!armed && eq(kind, "right")) {
        PUTS(b.shoulder[1], 8.f, 6.f); PUTS(b.arm[1], 32.f, 14.f, 0.56f, 4.f); PUTS(b.wrist[1], 0.f, 0.f, -30.f);
        b.chest[1] -= 20.f; b.pelvis[1] -= 8.f; b.head[1] -= 4.f;
        PUTS(b.arm[0], -6.f, 12.f, 0.42f, 8.f);
    } else if (!armed && eq(kind, "left")) {
        PUTS(b.shoulder[0], 8.f, 8.f); PUTS(b.arm[0], 32.f, 14.f, 0.56f, 4.f); PUTS(b.wrist[0], 0.f, 0.f, -30.f);
        b.chest[1] += 20.f; b.pelvis[1] += 8.f; b.head[1] += 4.f;
        PUTS(b.arm[1], -6.f, 12.f, 0.42f, 8.f);
    } else if (!armed && eq(kind, "low")) {
        b.hips[2] -= 0.07f; b.hips[1] += 0.03f; b.pelvis[0] += 10.f; b.chest[0] += 13.f;
        PUTS2(b.shoulder, 0.f, 14.f); PUTS(b.arm[0], -24.f, -52.f, 0.70f, 26.f); PUTS(b.arm[1], -20.f, -40.f, 0.66f, 30.f); PUTS2(b.wrist, -10.f, 0.f, 20.f);
        b.head[0] += 6.f;
    } else if (eq(kind, "high")) {
        PUTS(b.shoulder[1], 12.f, 6.f); PUTS(b.arm[1], 30.f, 34.f, 0.66f, 40.f); doll_aim(&b, 1, v3(0.96f, -0.24f, 0.10f), v3(0.f, -0.4f, 0.92f));
        b.head[0] += 6.f; PUTS(b.arm[0], -4.f, -2.f, 0.62f, 14.f); b.chest[2] -= 4.f;
    } else if (eq(kind, "right")) {
        PUTS(b.arm[1], 30.f, -14.f, 0.72f, 26.f); doll_aim(&b, 1, v3(0.10f, -0.30f, 0.95f), v3(-0.92f, -0.38f, 0.f)); b.chest[1] -= 14.f; PUTS(b.arm[0], 6.f, -14.f, 0.6f, 14.f);
    } else if (eq(kind, "left")) {
        PUTS(b.arm[1], -34.f, -14.f, 0.62f, 30.f); doll_aim(&b, 1, v3(-0.06f, -0.30f, 0.95f), v3(0.92f, -0.38f, 0.f)); b.chest[1] += 18.f; PUTS(b.arm[0], 60.f, -36.f, 0.6f, 18.f);
    } else if (eq(kind, "low")) {
        b.hips[2] -= 0.07f; PUTS(b.arm[1], 22.f, -34.f, 0.72f, 40.f); doll_aim(&b, 1, v3(0.34f, -0.42f, -0.84f), v3(-0.5f, -0.86f, 0.1f)); b.chest[0] += 8.f;
    } else if (eq(kind, "shield")) {
        b.hips[2] -= 0.04f; PUTS(b.shoulder[0], 12.f, 10.f); PUTS(b.arm[0], -4.f, 12.f, 0.50f, 58.f); PUTS(b.wrist[0], 0.f, 0.f, 44.f); b.head[0] += 10.f; b.chest[0] += 5.f;
    } else {
        PUTS2(b.shoulder, 12.f, 8.f); PUTS(b.arm[0], -6.f, 30.f, 0.40f, 4.f); PUTS(b.arm[1], -10.f, 30.f, 0.40f, 4.f); PUTS2(b.wrist, -6.f, 0.f, -20.f); b.head[0] += 14.f; b.chest[0] += 7.f;
    }
    // What comes from a side is met by a body put against it, and drives it to the other.
    float side = eq(kind, "right") ? -1.f : eq(kind, "left") ? 1.f : 0.f;
    b.hips[0] += 0.03f * side;
    // With something long in its hand it goes as somebody was recorded to put a sword there.
    Parries seen = {0};
    if (armed) seen = written_parry(s->m, kind);
    V3 edge = quat_turn((Quat){{b.aim[1][0], b.aim[1][1], b.aim[1][2], b.aim[1][3]}}, v3(0.f, -1.f, 0.f));
    for (size_t i = 0; i < seen.n; i++) {
        const Parry *m = &seen.p[i];
        if (m->at != 0.) continue;
        DollSet had = b;
        b = written_parried(m, &g, 1.f);
        memcpy(b.arm[0], had.arm[0], sizeof b.arm[0]);
        memcpy(b.wrist[0], had.wrist[0], sizeof b.wrist[0]);
        doll_aim(&b, 1, m->blade, edge);
        break;
    }
    for (int k = 0; k < 2; k++) doll_ease(d, k, &b, NULL);
    double pace = d->slow * most(p->seconds.is ? p->seconds.v / d->slow / 0.85 : 1., 0.2), t = s->now;
    // It gives a little the other way before it goes up.
    DollSet pre = doll_before(&g, &b, 0.10f);
    memcpy(pre.aim, g.aim, sizeof pre.aim);
    if (!seen.n) {
        KEY(t + 0.07 * pace, &pre, &doll_TOGETHER);
        static const Lag LED = {.hips = -0.05, .pelvis = -0.04, .chest = -0.02};
        KEY(t + 0.24 * pace, &b, &LED);
    } else {
        JsonPairs o = {0};
        member_tell(s->keep, &o, "parry", limb_said("recorded"));
        PUSH(s->keep, s->did, limb_object(o));
        s->parried = true;
        double from = seen.p[0].at;
        ParryPoses way = {0};
        size_t nth = 0;
        for (size_t i = 0; i < seen.n; i++) {
            const Parry *m = &seen.p[i];
            if (!(m->at < -0.02 && m->at > from + 0.05) || nth++ % 2) continue;
            float u = (float)(1. - m->at / from), far = quick(u * 2.2f);
            DollSet o_ = written_parried(m, &g, far);
            for (int j = 0; j < 4; j++) o_.arm[0][j] += (b.arm[0][j] - o_.arm[0][j]) * quick(u);
            doll_aim(&o_, 1, m->blade, edge);
            PUSH(s->m, way, (ParryPose){0.05 + (0.33 - 0.05) * (double)u, far, o_});
        }
        // The one it ends in was first; what is before it is near to that.
        DollSet near = b;
        for (size_t i = way.n; i-- > 0;) {
            DollSet *o_ = &way.p[i].set;
            float far = way.p[i].far;
            for (int k = 0; k < 2; k++) doll_ease(d, k, o_, &near);
            near = *o_;
            for (int j = 0; j < 3; j++) o_->wrist[1][j] = g.wrist[1][j] + (o_->wrist[1][j] - g.wrist[1][j]) * far;
            o_->arm[1][3] = g.arm[1][3] + (o_->arm[1][3] - g.arm[1][3]) * far;
        }
        for (size_t i = 0; i < way.n; i++) KEY(t + way.p[i].at * pace, &way.p[i].set, &doll_TOGETHER);
    }
    double struck = t + 0.33 * pace;
    show_event(s, "block", struck, 0.12, show_hand(s, !eq(kind, "shield")));
    // It is struck: all of it gives, and holds.
    float f = (float)within(p->power, 0., 2.);
    DollSet hit = b;
    hit.hips[1] += 0.045f * f;
    hit.hips[2] -= 0.03f * f;
    hit.chest[0] -= 5.f * f;
    hit.head[0] += 4.f * f;
    if (side != 0.f) {
        hit.hips[0] -= 0.065f * side * f; hit.hips[1] -= 0.03f * f; hit.chest[1] -= 9.f * side * f; hit.chest[2] += 6.f * side * f; hit.head[2] -= 5.f * side * f;
        hit.arm[side < 0.f][0] -= 9.f * f;
    }
    if (eq(kind, "high")) { hit.hips[2] -= 0.02f * f; hit.shoulder[1][0] -= 7.f * f; hit.head[0] += 5.f * f; hit.arm[1][1] -= 6.f * f; }
    for (int k = 0; k < 2; k++) { hit.arm[k][2] *= 1.f - 0.10f * f; hit.arm[k][1] -= 4.f * f; }
    KEY(struck, &b, &doll_TOGETHER);
    static const Lag GIVES = {.hips = 0.04, .pelvis = 0.03, .chest = 0.01, .head = 0.03, .wrist = {0.01, 0.01}};
    KEY(struck + 0.07 * pace, &hit, &GIVES);
    DollSet back = doll_mix(&hit, &b, 0.8f);
    KEY(struck + 0.24 * pace, &back, &doll_TOGETHER);
    double held = struck + 0.24 * pace + p->hold;
    if (p->hold > 0.05) KEY(held, &b, &doll_TOGETHER);
    DollSet over = mixed_as(&b, &g, 1.05f, &g);
    KEY(held + 0.26 * pace, &over, &doll_EASILY);
    s->now = held + 0.42 * pace;
    show_key(s, s->now, &g, &doll_EASILY, EASE_STOP);
    window(s->m, &s->blows, t, s->now);
    fight_puff(s, t, s->now, 0.15f);
}

#define A(x) (t + (x) * pace)
static float along_at(const Show *s, int k, DollBase from, V3 u) { const float *v = s->spot[show_side(s, k)]; return dot(sub(v3(v[0], v[1], 0.f), from.at), quat_turn(base_turn(&from), u)); }
static void tumbles(Show *s, const RPlay *p);
/// Out of the way: a hop, a step, a roll, down under it, or the head aside.
void fight_dodge(Show *s, const RPlay *p) {
    const Doll *d = &s->d;
    const char *kind = member_text(s->m, p->kind);
    if (!*kind) kind = "hop";
    if (eq(kind, "roll")) { tumbles(s, p); return; }
    DollSet g = s->stance.set, o;
    double t = s->now;
    bool slip = eq(kind, "slip"), duck = eq(kind, "duck"), hop = eq(kind, "hop");
    V3 u = quat_turn(turn_by(ZWAY, real_or(p->way, slip ? 90. : 180.)), v3(0.f, -1.f, 0.f));
    // Told for its own right hand: the way is the world's.
    float side = u.c[0] * (s->other ? -1.f : 1.f), ahead = -u.c[1];
    if (duck || slip) {
        double pace = p->seconds.is ? p->seconds.v / (duck ? 1. : 0.8) : d->slow, low = duck ? 0.12 : 0.;       // it can only be dropped as fast as it falls
        DollSet b = g;
        if (duck) {
            PUTS(b.hips, g.hips[0], g.hips[1] + 0.09f, -0.40f);
            b.pelvis[0] += 22.f;
            b.chest[0] += 22.f;
            b.head[0] = 2.f;
            for (int k = 0; k < 2; k++) b.arm[k][1] += 8.f;
        } else {
            PUTS(b.hips, g.hips[0] + 0.07f * side, g.hips[1] - 0.05f * ahead, g.hips[2] - 0.07f);
            b.pelvis[2] += 7.f * side; b.pelvis[0] += 8.f * ahead; b.chest[2] += 17.f * side; b.chest[0] += 16.f * ahead; b.chest[1] += 12.f * side; b.head[2] = 8.f * side;
        }
        static const Lag LED = {.hips = -0.02, .pelvis = -0.03, .head = 0.01, .arm = {0.03, 0.05}};
        o = doll_before(&g, &b, 0.08f);
        KEY(t + 0.06 * pace, &o, &doll_TOGETHER);
        KEY(t + (0.24 + low) * pace, &b, &LED);
        o = doll_mix(&g, &b, 0.97f);
        KEY(t + (0.38 + low) * pace + p->hold, &o, &doll_TOGETHER);
        o = doll_mix(&b, &g, 1.05f);
        KEY(t + (0.66 + 1.4 * low) * pace + p->hold, &o, &doll_EASILY);
        s->now = t + (0.82 + 1.5 * low) * pace + p->hold;
        show_key(s, s->now, &g, &doll_EASILY, EASE_STOP);
        show_event(s, "safe", t + (0.16 + 0.8 * low) * pace, (0.24 + 0.3 * low) * pace + p->hold, NO_BONE);
        fight_puff(s, t, s->now, 0.15f);
        return;
    }
    float far = withinf(p->far.is ? (float)p->far.v / d->leg : hop ? 1.0f : 0.55f, 0.05f, 1.7f);
    double pace = p->seconds.is ? p->seconds.v / (hop ? 0.80 : 0.72) : d->slow;
    // Down and the other way, then off.
    DollSet w = g, air = g, land = g;
    PUTS(w.hips, g.hips[0] - 0.05f * side, g.hips[1] + 0.05f * ahead, g.hips[2] - (hop ? 0.13f : 0.05f));
    w.chest[0] += 7.f - 5.f * ahead;
    w.pelvis[2] -= 4.f * side;
    static const Lag DOWN = {.chest = 0.02}, AIR = {.pelvis = -0.02, .arm = {0.01, 0.02}, .wrist = {0.04, 0.04}}, LAND = {.chest = 0.03, .head = 0.03, .shoulder = 0.03, .arm = {0.05, 0.06}, .wrist = {0.08, 0.08}};
    KEY(A(0.13), &w, &DOWN);
    DollBase from = s->base;
    V3 to = add(from.at, quat_turn(base_turn(&from), mul(u, far * d->leg)));
    air.hips[2] = hop ? -0.02f : g.hips[2] - 0.01f;
    air.pelvis[0] += 9.f * ahead;
    air.pelvis[2] += 6.f * side;
    air.chest[2] += 5.f * side;
    air.chest[0] += 6.f;
    for (int k = 0; k < 2; k++) { air.arm[k][0] += 14.f; air.arm[k][1] += 16.f; air.shoulder[k][0] += 5.f; }
    s->base.at = lerp(from.at, to, 0.56f);
    KEY(A(hop ? 0.30 : 0.32), &air, &AIR);
    s->base.at = lerp(from.at, to, 1.03f);
    PUTS(land.hips, g.hips[0] + 0.03f * side, g.hips[1] - 0.04f * ahead, g.hips[2] - (hop ? 0.13f : 0.04f));
    land.chest[0] += 9.f;
    land.pelvis[0] += 5.f;
    land.chest[2] -= 3.f * side;
    for (int k = 0; k < 2; k++) land.arm[k][1] -= 6.f;
    KEY(A(hop ? 0.47 : 0.50), &land, &LAND);
    // The foot on the side it goes to is first.
    float spots[2][3];
    s->base.at = to;
    for (int k = 0; k < 2; k++) show_stood(s, show_side(s, k), s->stance.feet[k], spots[k]);
    int first = along_at(s, 1, from, u) > along_at(s, 0, from, u);
    static const double WHEN[2][2][2] = {{{0.10, 0.34}, {0.32, 0.56}}, {{0.14, 0.38}, {0.20, 0.45}}};
    for (int i = 0; i < 2; i++) { int k = i ? 1 - first : first; show_step(s, show_side(s, k), A(WHEN[hop][i][0]), A(WHEN[hop][i][1]), spots[k], hop ? 0.075f : 0.06f); }
    o = doll_mix(&land, &g, 1.04f);
    KEY(A(0.70), &o, &doll_EASILY);
    s->now = A(0.86);
    show_key(s, s->now, &g, &doll_EASILY, EASE_STOP);
    show_event(s, "safe", A(0.12), 0.28 * pace, NO_BONE);
    for (int k = 0; k < 2; k++) show_plant(s, k, s->now);
    fight_puff(s, t, s->now, hop ? 0.25f : 0.05f);
}
static DollSet balled(const DollSet *g, float lean, float chest, float z) {
    DollSet s = *g;
    PUTS(s.hips, 0.f, 0.f, z);
    PUTS(s.pelvis, lean, 0.f, 0.f);
    PUTS(s.chest, chest, 0.f, 0.f);
    PUTS(s.head, 48.f, 0.f, 0.f);
    PUTS2(s.shoulder, 2.f, 14.f);
    PUTS2(s.arm, -10.f, -44.f, 0.60f, 12.f);
    PUTS2(s.wrist, 0.f, 0.f, 0.f);
    loose_hands(&s);
    return s;
}
/// What is long in a hand goes out to that side, along the line it rolls about: any other way it would go into the floor each time round.
static DollSet blades_out(const Show *s, DollSet o) {
    for (int k = 0; k < 2; k++) if (long_of(s, show_side(s, k))) {
        doll_aim(&o, k, v3(-0.97f, -0.10f, 0.22f), v3(0.f, -0.91f, -0.41f));
        PUTS(o.arm[k], 34.f, -30.f, 0.62f, 34.f);
    }
    return o;
}
/// Over the shoulders and up again.
static void tumbles(Show *s, const RPlay *p) {
    const Doll *d = &s->d;
    DollSet g = s->stance.set, w = g;
    double t = s->now, pace = p->seconds.is ? p->seconds.v / 1.35 : 1.16 * d->slow;
    float way = real_or(p->way, 0.), leg = d->leg, far = withinf(p->far.is ? (float)p->far.v / leg : 2.1f, 1.2f, 4.f);
    bool back = fabsf(way) > 120.f;
    // It rolls the way it goes: turned to it first, but for a roll back.
    float turned = back ? way - 180.f * (signbit(way) ? -1.f : 1.f) : way, home = s->base.yaw, round_ = back ? -1.f : 1.f;
    s->base.yaw += turned;
    V3 u = quat_turn(base_turn(&s->base), v3(0.f, back ? 1.f : -1.f, 0.f)), from = s->base.at;
#define HIP(x) add(from, mul(u, far * leg * (x)))
    // Down into it.
    PUTS(w.hips, 0.f, 0.05f, -0.20f);
    PUTS(w.pelvis, 22.f, 0.f, 0.f);
    PUTS(w.chest, 18.f, 0.f, 0.f);
    PUTS(w.head, 6.f, 0.f, 0.f);
    // The hands on their way down to the floor from wherever they were, drawn in a little.
    for (int k = 0; k < 2; k++) PUTS(w.arm[k], (g.arm[k][0] + 12.f) / 2.f, (g.arm[k][1] - 46.f) / 2.f, 0.62f, 12.f);
    KEY(A(0.16), &w, &doll_TOGETHER);
    DollSet out = blades_out(s, w);
    KEY(A(0.25), &out, &doll_TOGETHER);
    float low = -1.f + 0.40f;
    s->base.at = HIP(back ? 0.20f : 0.24f);
    DollSet dive = balled(&g, back ? -14.f : 62.f, back ? 44.f : 36.f, back ? low + 0.12f : -0.38f);
    if (back) PUTS2(dive.arm, 10.f, -20.f, 0.6f, 10.f); else PUTS2(dive.arm, 12.f, -46.f, 0.86f, 14.f);
    PUTS(dive.head, back ? 20.f : 40.f, 0.f, 0.f);
    dive = blades_out(s, dive);
    KEY(A(0.34), &dive, &doll_TOGETHER);
    double a = 0.34, z = 0.92;
    enum { N = 14 };
    key1(s->m, &s->s.tumble, A(a), 0.f, EASE_LINEAR);
    float lean = dive.pelvis[0], end = back ? -20.f : 34.f;
    for (int i = 1; i <= N; i++) {
        double x = (double)i / (double)N, e = (x + (double)quick((float)x)) / 2.;
        key1(s->m, &s->s.tumble, A(a + (z - a) * x), round_ * 360.f * (float)e, EASE_LINEAR);
    }
    static const float PARTS[3] = {0.3f, 0.6f, 1.f};
    for (int i = 0; i < 3; i++) {
        float x = PARTS[i];
        s->base.at = HIP(0.24f + 0.68f * x);
        DollSet b = balled(&g, lean + (end - lean) * x, x < 1.f ? 62.f : 36.f, low + 0.02f);
        if (x == 1.f) { PUTS(b.head, 10.f, 0.f, 0.f); PUTS2(b.arm, 14.f, -36.f, 0.7f, 10.f); }
        b = blades_out(s, b);
        KEY(A(a + (z - a) * (double)x), &b, &doll_TOGETHER);
    }
    // Legs drawn in, turning with it.
    float yaw = s->base.yaw;
    for (int k = 0; k < 2; k++) {
        const float *v = s->spot[k];
        show_plant(s, k, A(0.20));
        put_foot(s, k, A(0.36), flat_at(v[0], v[1], back ? 0.f : 46.f, v[2]), EASE_SMOOTH);
        // From when they are up behind it until they are over it: before that and after they step, not drawn along the floor.
        for (int i = 4; i <= (back ? 7 : 9); i++) {
            double x = (double)i / (double)N;
            float fx = (float)x, e = (float)((x + (double)quick(fx)) / 2.), th = round_ * 360.f * e + lean + (end - lean) * fx, tuck = sinf(fx * PIf);
            V3 q = v3(d->half * 0.95f * SIDE_OF(k), -(0.16f + 0.24f * tuck) * leg, -(0.60f - 0.16f * tuck) * leg), h = add(HIP(0.24f + 0.68f * fx), v3(0.f, 0.f, 0.40f * leg));
            float free_ = quick((fx - 0.08f) / 0.30f);
            DollFoot o = doll_air(d, k, add(h, quat_turn(quat_mul(base_turn(&s->base), turn_by(XWAY, th)), q)), 24.f, yaw, 1.f);
            o.c[3] = 24.f + (back ? 0.f : 22.f * (1.f - free_));
            o.c[6] = free_;
            put_foot(s, k, A(a + (z - a) * x), o, EASE_SMOOTH);
        }
    }
    s->base.at = HIP(1.f);
    for (int i = 0; i < 2; i++) {
        int kk = show_side(s, 1 - i);
        float v[3];
        show_stood(s, kk, s->stance.feet[1 - i], v);
        V3 near = add(v3(v[0], v[1], 0.f), mul(u, (back ? -0.05f : 0.10f) * leg));
        put_foot(s, kk, A(0.81 + 0.05 * (double)i), (DollFoot){{near.c[0], near.c[1], 0.13f * leg, 10.f, 0.3f, v[2], 0.35f}}, EASE_SMOOTH);
        put_foot(s, kk, A(0.90 + 0.05 * (double)i), flat_at(v[0], v[1], 16.f, v[2]), EASE_SMOOTH);
        put_foot(s, kk, A(0.97 + 0.05 * (double)i), flat_at(v[0], v[1], 0.f, v[2]), EASE_STOP);
        memcpy(s->spot[kk], v, sizeof v);
        show_event(s, "footstep", A(0.90 + 0.05 * (double)i), -1., d->legs[kk][2]);
    }
    DollSet up = mixed_as(&g, &w, 0.6f, &g);
    KEY(A(1.06), &up, &doll_TOGETHER);
    Mem *m = s->m;
    key1(m, &s->lying, A(0.28), 0.f, EASE_SMOOTH);
    key1(m, &s->lying, A(0.46), 1.f, EASE_LINEAR);
    key1(m, &s->lying, A(0.80), 1.f, EASE_SMOOTH);
    key1(m, &s->lying, A(0.93), 0.f, EASE_SMOOTH);
    key1(m, &s->drift, A(0.05), 0.f, EASE_HOLD);
    key1(m, &s->drift, A(1.1), 0.f, EASE_SMOOTH);
    key1(m, &s->drift, A(1.3), 1.f, EASE_SMOOTH);
    s->now = A(1.36);
    show_key(s, s->now, &g, &doll_EASILY, EASE_STOP);
    window(m, &s->tossed, A(0.28), A(1.04));
    show_event(s, "safe", A(0.30), 0.55 * pace, NO_BONE);
    fight_puff(s, t, s->now, 0.35f);
    if (fabsf(turned) > 12.f && p->count > 1) fight_face(s, home, show_s(s, 0.5));
    for (int k = 0; k < 2; k++) show_plant(s, k, s->now);
}

/// Its right hand keeps to its own place: it is up, or something long is in it.
static bool right_kept(const Show *s) { const DollHand *h = &s->d.hands[show_side(s, 1)]; return s->stance.aims[1] || (h->has_long && mostf(h->long_[0], h->long_[1]) > 0.25f * s->d.size); }
/// How a body is in the air at the top of a leap.
static DollSet aloft(const Show *s) {
    DollSet a = s->stance.set;
    PUTS(a.hips, 0.f, 0.f, 0.f);
    PUTS(a.pelvis, 6.f, 0.f, 0.f);
    PUTS(a.chest, 2.f, 4.f, 0.f);
    PUTS(a.head, 4.f, 0.f, 0.f);
    PUTS2(a.shoulder, 8.f, 2.f);
    if (!right_kept(s)) { PUTS(a.arm[0], 70.f, -16.f, 0.72f, 24.f); PUTS(a.arm[1], 56.f, 4.f, 0.78f, 26.f); PUTS2(a.wrist, -8.f, 0.f, 20.f); }
    else { PUTS(a.arm[0], 56.f, 2.f, 0.80f, 22.f); a.arm[1][0] += 20.f; a.arm[1][1] += 26.f; }
    return a;
}
/// A foot hanging under hips that are `up` over standing, the leg drawn in by a share of its length.
static DollFoot hung(const Show *s, int k, V3 at, float up, float tuck, float ankle, float stand) {
    const Doll *d = &s->d;
    DollBase b = {at, s->base.yaw};
    float long_ = d->leg * (0.985f - tuck);
    V3 p = base_point(&b, v3(d->half * 1.05f * SIDE_OF(k), 0.08f * d->leg * (k == 0 ? -1.f : 0.9f) * tuck * 6.f, 0.f));
    return doll_air(d, k, v3(p.c[0], p.c[1], mostf(stand + up - long_, ankle)), 38.f, b.yaw + 5.f * SIDE_OF(k), 0.55f);
}
/// Up off both feet and down again, as long as the ground's pull makes it.
void fight_jump(Show *s, const RPlay *p) {
    const Doll *d = &s->d;
    DollSet g = s->stance.set;
    double t = s->now, high = within(p->high.is ? p->high.v : 0.42 * (double)d->size, 0.02, 40.), pull = 9.81, v = sqrt(2. * pull * high), air = 2. * v / pull, pace = d->slow, off = t;
    float leg = d->leg, far = real_or(p->far, 0.), ahead = far / leg, high_ = (float)high / leg;
    V3 u = quat_turn(base_turn(&s->base), quat_turn(turn_by(ZWAY, real_or(p->way, 0.)), v3(0.f, -1.f, 0.f)));
    float deep = leastf(0.20f + 0.12f * high_, 0.36f);
    const char *part = member_text(s->m, p->kind);
    bool whole = !*part, start = eq(part, "start"), land = eq(part, "land"), loop = eq(part, "loop"), has_left = false;
    // The further it goes, the less its two sides do the same.
    float odd = leastf(0.25f + fabsf(ahead) * 0.5f, 1.f), ankle[2];
    DollSet left = g;
    for (int k = 0; k < 2; k++) ankle[k] = AT(d->rest, d->legs[k][2]).t.c[2];
    if (whole || start) {
        // Down, arms back; then all of it straight, heels last. A blade that hangs from a hand is kept down.
        bool still = right_kept(s);
        DollSet w = g, o = g;
        PUTS(w.hips, 0.f, 0.05f, -deep);
        PUTS(w.pelvis, 22.f + 8.f * leastf(ahead, 1.f), 0.f, 0.f);
        PUTS(w.chest, 20.f, 0.f, 0.f);
        PUTS(w.head, -2.f, 0.f, 0.f);
        if (!still) PUTS(w.arm[1], 138.f, -52.f, 0.90f, 6.f); else w.arm[1][1] -= 8.f;
        PUTS(w.arm[0], 148.f, -44.f, 0.93f, 4.f);
        w.pelvis[1] = -5.f - 6.f * odd;
        w.chest[1] = 7.f + 5.f * odd;
        w.chest[2] = -2.f;
        PUTS2(w.shoulder, -2.f, -6.f);
        static const Lag DOWN = {.pelvis = -0.02, .shoulder = 0.02, .arm = {0.03, 0.04}, .wrist = {0.07, 0.07}}, OFF = {.pelvis = -0.01, .chest = -0.01, .arm = {-0.02, -0.01}, .wrist = {0.02, 0.02}};
        KEY(A(0.30), &w, &DOWN);
        off = t + 0.50 * pace;
        PUTS(o.hips, 0.f, -0.04f - 0.10f * leastf(ahead, 1.f), 0.075f);
        PUTS(o.pelvis, 2.f + 8.f * leastf(ahead, 1.f), 0.f, 0.f);
        PUTS(o.chest, -6.f, 0.f, 0.f);
        PUTS(o.head, -4.f, 0.f, 0.f);
        PUTS2(o.shoulder, 12.f, 6.f);
        if (!still) PUTS(o.arm[1], 24.f, 24.f - 16.f * odd, 0.86f, 18.f); else { o.arm[1][1] += 34.f; o.arm[1][2] = 0.8f; }
        PUTS(o.arm[0], 16.f, 38.f, 0.89f, 13.f);
        o.pelvis[1] = -3.f;
        o.chest[1] = -5.f - 5.f * odd;
        o.chest[2] = 2.f;
        KEY(off, &o, &OFF);
        for (int k = 0; k < 2; k++) { show_plant(s, k, t + 0.33 * pace); show_foot(s, k, off, s->spot[k][0], s->spot[k][1], 0.f, 56.f, 0.15f, s->spot[k][2], 0.f, EASE_SMOOTH); }
        left = o;
        has_left = true;
        show_event(s, "takeoff", off, -1., NO_BONE);
    }
    if (land || loop) for (int k = 0; k < 2; k++) s->s.foot[k].n = 0;
    V3 from = s->base.at;
    float stand = d->mid.c[2];
    DollSet top = aloft(s);
    // In the air: what the body's weight does, whatever its limbs do.
    double x0 = land ? 0.86 : loop ? 0.5 : 0., x1 = start || loop ? 0.5 : 1., span = air * (x1 - x0);
    if (loop) {
        double long_ = p->seconds.is ? p->seconds.v : 0.8 * pace;
        show_key(s, t, &top, &doll_TOGETHER, EASE_STOP);
        for (int k = 0; k < 2; k++) for (int i = 0; i < 3; i++) put_foot(s, k, t + long_ * (0.5 * (double)i), hung(s, k, from, 0.f, 0.10f + 0.03f * (i == 1 ? 1.f : 0.f) * SIDE_OF(k), ankle[k], stand), EASE_SMOOTH);
        s->now = t + long_;
        window(s->m, &s->tossed, t, s->now + 1.);
        show_key(s, s->now, &top, &doll_TOGETHER, EASE_STOP);
        return;
    }
    size_t n = place(within(ceil(span / 0.06), 2., 60.));
    double t1 = land ? t : off;
    for (size_t i = 1; i <= n; i++) {
        double x = x0 + (x1 - x0) * (double)i / (double)n, q = x * air;
        float z = whole ? (float)(v * q - pull * q * q / 2.) : 0.f, e = quick((float)least(x / 0.28, 1.)) * quick((float)least((1. - x) / 0.30, 1.));
        // Its arms go on from how it left.
        DollSet b = has_left ? doll_mix(&left, &top, quick((float)(x / 0.36))) : top;
        // Straight as it leaves; it comes down on knees that are bent a little already, to take it up.
        float give = x > 0.5 ? 0.045f * (1.f - e) : 0.f;
        b.pelvis[0] = 3.f + 5.f * e;
        PUTS(b.hips, 0.f, 0.f, 0.05f * (1.f - e) + z / leg - 0.02f * e - give);
        if (x > 0.7) { float down = quick((float)((x - 0.7) / 0.3)); b.chest[0] += 5.f * down; for (int k = 0; k < 2; k++) b.arm[k][1] -= 14.f * down; }
        s->base.at = add(from, mul(u, far * (float)x));
        double tt = t1 + q - x0 * air;
        if (i == 1 && land) KEY(t, &b, &doll_TOGETHER);
        KEY(tt, &b, &doll_TOGETHER);
        for (int k = 0; k < 2; k++) {
            // Hung under it, drawn up a little at the top.
            float tuck = 0.02f + (0.10f + 0.05f * leastf(high_, 1.5f)) * e + (0.03f + 0.05f * odd) * e * SIDE_OF(k) + give;
            if (i >= n && !start) continue;
            DollFoot o = hung(s, k, s->base.at, leg * b.hips[2] - z, tuck, ankle[k], stand);
            o.c[2] += z;
            if (!land && i < 4) { static const float SOFT[3] = {0.25f, 0.6f, 0.9f}; float w = SOFT[i - 1]; o.c[6] *= w; o.c[4] = 0.15f + (o.c[4] - 0.15f) * w; }
            // A foot that stood turned far out comes round over those, not in the first of them.
            const float turned = s->spot[k][2] - o.c[5];
            if (!land && i < 5 && fabsf(turned) > 40.f) o.c[5] += turned * (1.f - quick((float)i / 5.f));
            put_foot(s, k, tt, o, EASE_SMOOTH);
        }
    }
    // One of its parts stays where it is, for a game that moves the body: its feet are nowhere meanwhile.
    if (start) window(s->m, &s->tossed, t + 0.33 * pace, 1e6); else if (!whole) window(s->m, &s->tossed, t, t1 + span + 0.07 * pace);
    if (start) { s->now = off + span; show_event(s, "air", s->now, -1., NO_BONE); return; }
    double down = t1 + span;
    s->base.at = add(from, mul(u, far));
    for (int k = 0; k < 2; k++) {
        double late = (0.012 + 0.035 * (double)odd) * (double)k;
        float to[3];
        if (land) show_stood(s, k, s->stance.feet[show_side(s, k)], to);
        else { V3 m = mul(u, far); to[0] = s->spot[k][0] + m.c[0]; to[1] = s->spot[k][1] + m.c[1]; to[2] = s->spot[k][2]; }
        memcpy(s->spot[k], to, sizeof to);
        put_foot(s, k, down + late, flat_at(to[0], to[1], 20.f, to[2]), EASE_SMOOTH);
        put_foot(s, k, down + late + 0.06 * pace, flat_at(to[0], to[1], 0.f, to[2]), EASE_STOP);
    }
    show_event(s, "land", down, -1., NO_BONE);
    for (int k = 0; k < 2; k++) show_event(s, "footstep", down, -1., d->legs[k][2]);
    // What it fell is taken up by legs and back.
    DollSet l = g;
    PUTS(l.hips, 0.f, 0.04f, -(deep * 0.9f + 0.03f));
    PUTS(l.pelvis, 20.f, -4.f * odd, 0.f);
    PUTS(l.chest, 18.f, 4.f + 3.f * odd, 0.f);
    PUTS(l.head, 2.f, 0.f, 0.f);
    PUTS(l.arm[0], 34.f, -48.f, 0.86f, 14.f);
    // What it holds it keeps where that is, as in all of the leap: flung out for balance with the other, the arm would whip it round.
    if (!right_kept(s)) PUTS(l.arm[1], 38.f, -50.f, 0.86f, 14.f); else l.arm[1][1] -= 10.f;
    static const Lag LAND = {.pelvis = 0.02, .chest = 0.03, .head = 0.05, .shoulder = 0.03, .arm = {0.03, 0.04}, .wrist = {0.07, 0.07}};
    KEY(down + 0.17 * pace, &l, &LAND);
    // Up again as weight comes up, slower the further it fell; a little past how it stands, and back.
    double after = pace * (1. + 0.18 * least(high / (double)leg, 1.5));
    DollSet o = doll_mix(&l, &g, 0.50f);
    KEY(down + 0.36 * after, &o, &doll_EASILY);
    o = doll_mix(&l, &g, 1.09f);
    KEY(down + 0.62 * after, &o, &doll_EASILY);
    s->now = down + 0.96 * after;
    show_key(s, s->now, &g, &doll_EASILY, EASE_STOP);
    for (int k = 0; k < 2; k++) show_plant(s, k, s->now);
    fight_puff(s, t, s->now, 0.2f);
}

/// Struck: the part that is hit goes first, the head whips after it, the feet catch up. `way`: where the blow comes from.
void fight_hurt(Show *s, const RPlay *p) {
    const Doll *d = &s->d;
    DollSet g = s->stance.set, posed[3];
    double t = s->now;
    float f = (float)within(p->power, 0.2, 3.), way = real_or(p->way, 0.), much = leastf(f, 1.45f);
    V3 u = quat_turn(turn_by(ZWAY, way), v3(0.f, 1.f, 0.f));
    // The way it is thrown: to its left, and ahead.
    float side = u.c[0] * (s->other ? -1.f : 1.f), ahead = -u.c[1];
    double pace = p->seconds.is ? p->seconds.v / (f < 0.7f ? 0.86 : 1.18) : d->slow;
    bool head = eq(member_text(s->m, p->kind), "head"), free_[2] = {true, !s->stance.aims[1]};
    // From the front, from behind it, or from its sides: how much of each.
    static const char *const PARTS[3] = {"hit_front", "hit_back", "hit_side"};
    written_blend(s->m, &g, head ? "_head" : "", PARTS, (float[3]){mostf(-ahead, 0.f) * much, mostf(ahead, 0.f) * much, side * much}, free_, posed);
    if (way == 0.f) posed[0].chest[1] += 9.f * much;
    KEY(A(0.), &g, &doll_TOGETHER);
    Lag l = {.hips = 0.03, .pelvis = 0.015, .head = head ? -0.03 : 0.02, .arm = {0.02, 0.03}, .wrist = {0.05, 0.05}};
    KEY(A(0.095), &posed[0], &l);
    show_event(s, "hurt", t, -1., NO_BONE);
    // The place that is struck goes at once and the head and the arms are still where they were; then all of it is thrown, and they whip after it.
    // Thrown off its feet's place it steps after itself.
    bool steps = !(f < 0.7f);
    float far = (p->far.is ? (float)p->far.v / d->leg : 0.32f * f) * (steps ? 1.f : 0.f);
    V3 from = s->base.at, on = quat_turn(base_turn(&s->base), u), to = add(from, mul(on, far * d->leg));
    s->base.at = lerp(from, to, steps ? 0.62f : 0.f);
    static const Lag THROWN = {.pelvis = 0.02, .chest = 0.02, .head = 0.05, .shoulder = 0.03, .arm = {0.04, 0.06}, .wrist = {0.10, 0.10}};
    KEY(A(0.27), &posed[1], &THROWN);
    s->base.at = to;
    double end = 0.62;
    DollSet last = posed[1];
    if (steps) {
        float spots[2][3], along_[2];
        for (int k = 0; k < 2; k++) { int kk = show_side(s, k); show_stood(s, kk, s->stance.feet[k], spots[k]); along_[k] = dot(sub(v3(s->spot[kk][0], s->spot[kk][1], 0.f), from), on); }
        int first = along_[1] > along_[0];
        for (int i = 0; i < 2; i++) { int k = i ? 1 - first : first; double a = 0.10 + 0.25 * (double)i; show_step(s, show_side(s, k), A(a), A(a + 0.23), spots[k], 0.06f); }
        // It catches itself: low, bent over its feet, the arms still coming down.
        l = doll_EASILY;
        l.head = 0.05;
        l.arm[0] = 0.05; l.arm[1] = 0.08;
        l.wrist[0] = l.wrist[1] = 0.12;
        KEY(A(0.56), &posed[2], &l);
        end = 0.94;
        last = posed[2];
    }
    last = doll_mix(&last, &g, 1.06f);
    KEY(A(end), &last, &doll_EASILY);
    for (int k = 0; k < 2; k++) { show_fingers(s, k, A(0.10), "open", 0.8f * leastf(much, 1.f)); show_fingers(s, k, A(0.40), "claw", 0.6f); }
    show_close(s, A(end));
    s->now = A(end + 0.24);
    show_key(s, s->now, &g, &doll_EASILY, EASE_STOP);
    for (int k = 0; k < 2; k++) show_plant(s, k, s->now);
    fight_puff(s, t, s->now, 0.2f * f);
}

typedef struct { Show *s; DollBase base; double t, pace; } Falling;
static void falls_to(const Falling *q, int k, double x, float out, float ahead, float up, float tip, float yaw, float hang) {
    const Doll *d = &q->s->d;
    V3 p = base_point(&q->base, v3(out * d->half * SIDE_OF(k), -ahead * d->leg, AT(d->rest, d->legs[k][2]).t.c[2] + up * d->leg));
    put_foot(q->s, k, q->t + x * q->pace, doll_air(d, k, p, tip, q->base.yaw + yaw * SIDE_OF(k), hang), EASE_SMOOTH);
}
/// Down, and it stays there.
void fight_fall(Show *s, const RPlay *p) {
    const Doll *d = &s->d;
    Mem *m = s->m;
    DollSet g = s->stance.set;
    double t = s->now, pace = p->seconds.is ? p->seconds.v / 1.9 : d->slow;
    float leg = d->leg, mid = d->mid.c[2];
    const char *kind = member_text(m, p->kind);
    if (!*kind) kind = "back";
    Written w;
    if (written_of(m, rig_words(m, "fall_%s", kind), &w)) {
        loose_hands(&s->stance.set);
        DollSet last;
        double end = show_written(s, &w, pace, 0., 1, 1.f, &last);
        s->stance.set = g;
        s->now = most(most(A(w.long_), end), t + (p->seconds.is ? p->seconds.v : 0.)) + p->hold;
        show_key(s, s->now, &last, &doll_TOGETHER, EASE_STOP);
        for (int k = 0; k < 2; k++) show_plant(s, k, s->now);
        // Nothing of its own moves it from here on, nor does it breathe once it lies.
        window(m, &s->tossed, t + 0.08 * d->slow, 1e6);
        key1(m, &s->drift, t + 0.1 * d->slow, 0.2f, EASE_SMOOTH);
        key1(m, &s->drift, A(1.1), 0.f, EASE_HOLD);
        key1(m, &s->breath, A(1.1), 0.f, EASE_HOLD);
        return;
    }
#define LOW(x) (-(mid - (x) * leg) / leg)
    Falling q = {s, s->base, t, pace};
    static const Lag LATE = {.chest = 0.02, .head = 0.05, .shoulder = 0.03, .arm = {0.06, 0.09}, .wrist = {0.12, 0.14}};
    DollSet a = g;
    float side = eq(kind, "side") ? p->side.is && p->side.v == 1 ? -1.f : 1.f : 0.f;
    // Thrown back, arms after it, then the seat, the back, the head.
    PUTS(a.hips, 0.04f * side, 0.07f, -0.05f); PUTS(a.pelvis, -8.f, 0.f, 7.f * side); PUTS(a.chest, -14.f, 5.f, 9.f * side); PUTS(a.head, -6.f, 0.f, 6.f * side);
    PUTS(a.arm[0], 34.f, 6.f, 0.80f, 16.f); PUTS(a.arm[1], 40.f, -4.f, 0.80f, 16.f); PUTS2(a.shoulder, 9.f, 6.f);
    loose_hands(&a);
    KEY(A(0.20), &a, &LATE);
    DollSet b = a;
    PUTS(b.hips, 0.16f * side, 0.36f, LOW(0.56f)); PUTS(b.pelvis, -22.f, 0.f, 18.f * side); PUTS(b.chest, 16.f, 4.f, 4.f * side); PUTS(b.head, 10.f, 0.f, 10.f * side);
    PUTS(b.arm[0], 30.f, -4.f, 0.86f, 10.f); PUTS(b.arm[1], 44.f, -20.f, 0.86f, 14.f);
    KEY(A(0.46), &b, &LATE);
    DollSet c = b;
    PUTS(c.hips, 0.30f * side, 0.62f, LOW(0.17f)); PUTS(c.pelvis, -46.f, 0.f, 30.f * side); PUTS(c.chest, 20.f, 2.f, 0.f); PUTS(c.head, 6.f, 0.f, 12.f * side);
    PUTS(c.arm[0], 66.f, -10.f, 0.88f, 12.f); PUTS(c.arm[1], 78.f, -24.f, 0.88f, 16.f);
    KEY(A(0.64), &c, &LATE);
    DollSet o = c;
    float lean = side == 0.f ? -87.f : -58.f, tip = side == 0.f ? 0.f : 66.f * side;
    PUTS(o.hips, 0.34f * side, 0.68f, LOW(0.09f)); PUTS(o.pelvis, lean, 0.f, tip); PUTS(o.chest, 2.f, 0.f, 0.f); PUTS(o.head, -70.f, 12.f, 10.f * side);
    PUTS(o.arm[0], 82.f, 4.f, 0.88f, 10.f); PUTS(o.arm[1], 70.f, 30.f, 0.80f, 10.f); PUTS2(o.shoulder, 6.f, -4.f);
    KEY(A(0.84), &o, &LATE);
    DollSet r = o, e = o;
    r.pelvis[0] += 3.f;
    r.chest[0] = 6.f;
    PUTS(r.head, -78.f, 16.f, 0.f);
    r.hips[2] += 0.012f;
    KEY(A(0.96), &r, &doll_TOGETHER);
    PUTS(e.head, -82.f, 30.f, 0.f); PUTS(e.arm[0], 84.f, -3.f, 0.90f, 6.f); PUTS(e.arm[1], 62.f, 8.f, 0.84f, 4.f); PUTS(e.wrist[0], 14.f, 0.f, -40.f); PUTS(e.wrist[1], 18.f, 0.f, -30.f);
    if (side != 0.f) {
        // The upper arm falls over the chest onto the floor before it, the lower stays where it was flung.
        int under = side > 0.f ? 0 : 1, over = 1 - under;
        e.arm[over][3] = 20.f;
        e.arm[under][3] = 10.f;
        show_hand_at(s, over, &e, base_point(&q.base, v3(0.92f * leg * side, 0.80f * leg, 0.075f * d->size)));
        show_hand_at(s, under, &e, base_point(&q.base, v3(1.38f * leg * side, 1.14f * leg, 0.05f * d->size)));
        PUTS(e.wrist[over], -22.f, 0.f, -20.f);
        PUTS(e.wrist[under], -8.f, 0.f, -30.f);
    }
    static const Lag WRISTS = {.wrist = {0.08, 0.08}};
    show_key(s, A(1.14), &e, &WRISTS, EASE_STOP);
    for (int i = 0; i < 2; i++) {
        int kk = show_side(s, 1 - i);
        show_plant(s, kk, A(0.16 + 0.12 * (double)i));
        if (i == 0) {
            // One foot tries to catch it.
            falls_to(&q, kk, 0.28, 1.2f, -0.30f, 0.05f, 10.f, 6.f, 0.2f);
            falls_to(&q, kk, 0.38, 1.2f, -0.38f, 0.f, 12.f, 6.f, 0.f);
            falls_to(&q, kk, 0.56, 1.2f, -0.34f, 0.f, -4.f, 8.f, 0.f);
        } else falls_to(&q, kk, 0.46, 1.1f, 0.24f, 0.10f, -14.f, 8.f, 0.4f);
        falls_to(&q, kk, 0.74 + 0.03 * (double)i, 1.3f, 0.12f + 0.04f * (float)i, 0.16f - 0.06f * (float)i, 10.f, 12.f, 0.8f);
        falls_to(&q, kk, 0.96 + 0.08 * (double)i, 1.5f, 0.22f, 0.012f, 28.f, 30.f, 1.f);
    }
    show_event(s, "land", A(0.66), -1., NO_BONE);
    key1(m, &s->lying, A(0.50), 0.f, EASE_SMOOTH);
    key1(m, &s->lying, A(0.68), 1.f, EASE_HOLD);
    s->now = most(A(1.75), t + (p->seconds.is ? p->seconds.v : 0.)) + p->hold;
    show_key(s, s->now, &e, &doll_TOGETHER, EASE_STOP);
    key1(m, &s->drift, A(0.1), 0.2f, EASE_SMOOTH);
    key1(m, &s->drift, A(0.9), 0.f, EASE_HOLD);
    key1(m, &s->breath, A(1.), 0.f, EASE_HOLD);
    window(m, &s->tossed, A(0.08), 1e6);
    for (int k = 0; k < 2; k++) { show_fingers(s, k, A(0.2), "spread", 1.f); show_fingers(s, k, A(1.3), "relaxed", 1.f); show_plant(s, k, s->now); }
}

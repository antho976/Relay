#include "motion/move.h"
#include "act/act.h"

#define LEFT_ v3(1.f, 0.f, 0.f)
#define COPY(to, from) memcpy(to, from, sizeof(to))
const DollSet doll_EASY = {.hips = {0.f, 0.f, -0.012f}, .chest = {2.f, 0.f, 0.f}, .head = {2.f, 0.f, 0.f}, .arm = {{24.f, -80.f, 0.965f, 6.f}, {24.f, -80.f, 0.965f, 6.f}},
    .wrist = {{8.f, 0.f, 14.f}, {8.f, 0.f, 14.f}}, .aim = {{0.f, 0.f, 0.f, 1.f, 0.f}, {0.f, 0.f, 0.f, 1.f, 0.f}}};
const Lag doll_TOGETHER = {0};
const Lag doll_WHIP = {.hips = -0.075, .pelvis = -0.06, .chest = -0.032, .head = -0.02, .shoulder = -0.02, .arm = {0., 0.}, .wrist = {0.03, 0.012}};
const Lag doll_EASILY = {.hips = -0.07, .pelvis = -0.05, .chest = 0., .head = -0.03, .shoulder = 0.03, .arm = {0.05, 0.07}, .wrist = {0.12, 0.14}};

static float between_bones(const Doll *d, size_t a, size_t b) { return len(sub(AT(d->rest, a).t, AT(d->rest, b).t)); }

/// Of a biped's bones; false, with why, for the first that is not there.
static bool need(Mem *m, Words names, const char *n, const char *s, size_t *out, const char **why) {
    n = rig_words(m, "%s%s", n, s);
    *out = moved_find(names, n);
    if (*out == NO_BONE) *why = rig_words(m, "act() needs a body on two legs with a %s: skeleton(\"biped\"), human() or a base() whose bones it can tell", n);
    return *out != NO_BONE;
}
static DollHand hand_new(Mem *m, const Doll *d, Words names, int k) {
    float g = SIDE_OF(k);
    if (!d->has_arm[k]) return (DollHand){.ahead = v3(0.f, 0.f, -1.f), .thumb = v3(0.f, -1.f, 0.f), .palm = v3(-g, 0.f, 0.f), .blade = v3(0.f, -1.f, 0.f), .edge = v3(0.f, 0.f, -1.f)};
    const size_t *a = d->arms[k];
    const Figure *f = d->f;
    V3 wrist = AT(d->rest, a[2]).t, arm = unit(sub(wrist, AT(d->rest, a[1]).t)), palm;
    if (!rest_palm(m, f, d->rest, a[2], &palm)) palm = unit(cross(cross(arm, v3(-g, 0.f, 0.f)), arm));
    size_t finger = moved_find(names, k ? "middle_01_r" : "middle_01_l");
    V3 mid = finger != NO_BONE ? sub(AT(d->rest, finger).t, wrist) : mul(arm, 0.086f * d->size);
    V3 ahead = unit(sub(mid, mul(palm, dot(mid, palm)))), thumb = mul(cross(palm, ahead), g);
    DollHand h = {.ahead = ahead, .thumb = thumb, .palm = palm, .blade = thumb, .edge = ahead, .grip = add(mul(ahead, 0.075f * d->size), mul(palm, 0.02f * d->size))};
    for (size_t i = 0; i < f->holds.n; i++) {
        const Hold *o = f->holds.p[i];
        if (o->hand->side != (size_t)k) continue;
        if (!o->has_on || o->follows) break;
        const GripShape *s = &o->grip.shape;
        // The way of it nearest to out by the thumb.
        bool turned = dot(s->ways[0], thumb) < 0.f;
        V3 w = turned ? mul(s->ways[0], -1.f) : s->ways[0];
        if (dot(w, thumb) > 0.4f) {
            h.blade = w;
            h.edge = unit(sub(ahead, mul(w, dot(ahead, w))));
            h.has_long = true;
            h.long_[0] = mostf(s->ends[turned ? 0 : 1], 0.f);
            h.long_[1] = mostf(s->ends[turned ? 1 : 0], 0.f);
        }
        h.grip = sub(s->at, wrist);
        h.broad = s->half[1] > 0.034f * d->size && (o->grip.kind == GRIP_PINCH || o->grip.kind == GRIP_FLAT);
        break;
    }
    return h;
}
/// As wide as it is where its hands hang, against its shoulders. Along the edges and not at the corners alone: what is made of few triangles is
/// as wide as the same of many.
static float beside_of(const Doll *d, int k) {
    if (!d->has_arm[k]) return 0.f;
    const size_t *a = d->arms[k];
    const Figure *f = d->f;
    const Mesh *m = &f->mesh;
    V3 top = AT(d->rest, a[0]).t;
    float long_ = between_bones(d, a[0], a[1]) + between_bones(d, a[1], a[2]), low = top.c[2] - long_ * 1.17f, high = top.c[2] - long_ * 0.73f, wide_ = 0.f, g = SIDE_OF(k);
    for (size_t t = 0; t < faces_of(m); t++) for (int e = 0; e < 3; e++) {
        const uint32_t *c = SPAN(m->corners, t * 3, 3);
        uint32_t v = c[e], w = c[(e + 1) % 3];
        if (rig_under(f, AT(f->skin, v).c[0].bone, a[0]) || rig_under(f, AT(f->skin, w).c[0].bone, a[0])) continue;
        V3 p = AT(m->at, v), q = AT(m->at, w);
        if (!(p.c[2] <= q.c[2])) { V3 o = p; p = q; q = o; }
        if (q.c[2] < low || p.c[2] > high) continue;
        float z[2] = {mostf(low, p.c[2]), leastf(high, q.c[2])}, x[2];
        for (int i = 0; i < 2; i++) x[i] = (q.c[2] - p.c[2] < 1e-7f ? q.c[0] : p.c[0] + (q.c[0] - p.c[0]) * clamp01f((z[i] - p.c[2]) / (q.c[2] - p.c[2]))) * g;
        wide_ = mostf(wide_, mostf(x[0], x[1]));
    }
    float out = wide_ + 0.035f * d->size - fabsf(top.c[0]);
    // Out by so much and a little ahead, as an arm at -80 hangs.
    return mostf(to_degrees(atanf(withinf(out / (long_ * 0.174f), -0.4f, 3.f))), 12.f);
}
bool doll_new(Mem *m, const Figure *f, Doll *out, const char **why) {
    Doll d = {.f = f, .rest = rig_stands(m, f), .two = NO_BONE};
    Words names = moved_plains(m, f);
    static const char *const SIDES[2] = {"_l", "_r"}, *const LEG[3] = {"thigh", "calf", "foot"}, *const ARM[3] = {"upperarm", "lowerarm", "hand"}, *const NECK[3] = {"neck_01", "neck_02", "head"};
    for (int k = 0; k < 2; k++) for (int i = 0; i < 3; i++) if (!need(m, names, LEG[i], SIDES[k], &d.legs[k][i], why)) return false;
    for (int k = 0; k < 2; k++) {
        d.has_arm[k] = true;
        for (int i = 0; i < 3; i++) { d.arms[k][i] = moved_find(names, rig_words(m, "%s%s", ARM[i], SIDES[k])); d.has_arm[k] &= d.arms[k][i] != NO_BONE; }
        d.clav[k] = moved_find(names, rig_words(m, "clavicle%s", SIDES[k]));
        d.toes[k] = NO_BONE;
        for (size_t j = f->joints.n; j-- > 0;) if (f->joints.p[j].parent == d.legs[k][2] && AT(d.rest, j).t.c[2] < AT(d.rest, d.legs[k][2]).t.c[2]) d.toes[k] = j;
    }
    d.size = motion_size(f, d.rest);
    for (int k = 0; k < 2; k++) d.hands[k] = hand_new(m, &d, names, k);
    for (size_t i = 0; i < f->holds.n && d.two == NO_BONE; i++) {
        const Hold *h = f->holds.p[i];
        if (h->has_on && h->follows && d.has_arm[1 - h->hand->side] && rig_under(f, h->joint, d.arms[1 - h->hand->side][2])) d.two = 1 - h->hand->side;
        for (size_t k = 0; k < f->holds.n && d.two != NO_BONE; k++) {
            const Hold *o = f->holds.p[k];
            if (o->hand->side == d.two && o->has_on && !o->follows) { d.apart = len(sub(grip_hand_at(h->hand, &h->grip.held, &TRS_HERE).t, AT(d.rest, o->hand->joint).t)) / d.size; d.close = d.apart < 0.34f; }
        }
    }
    for (int k = 0; k < 2; k++) d.beside[k] = beside_of(&d, k);
    if (!need(m, names, "pelvis", "", &d.pelvis, why)) return false;
    size_t a = d.legs[0][0], b = d.legs[0][1], c = d.legs[0][2];
    float high = AT(d.rest, a).t.c[2] + 0.115f * d.size, waist = 0.05f * d.size;
    for (size_t v = 0; v < f->skin.n && v < f->mesh.at.n; v++) {
        V3 p = f->mesh.at.p[v];
        if (!(fabsf(p.c[2] - high) < 0.02f * d.size)) continue;
        const char *n = AT(names, f->skin.p[v].c[0].bone);
        if (starts_with(n, "spine") || !strcmp(n, "pelvis") || starts_with(n, "thigh")) waist = mostf(waist, fabsf(p.c[0]));
    }
    d.waist[0] = waist;
    d.waist[1] = high;
    for (size_t j = 0; j < names.n; j++) if (starts_with(names.p[j], "spine_") && strlen(names.p[j]) == 8) PUSH(m, d.spine, j);
    for (int i = 0; i < 3; i++) { size_t j = moved_find(names, NECK[i]); if (j != NO_BONE) PUSH(m, d.neck, j); }
    d.slow = sqrt((double)d.size);
    d.leg = between_bones(&d, a, b) + between_bones(&d, b, c);
    d.thigh = between_bones(&d, a, b);
    for (int k = 0; k < 2; k++) if (d.has_arm[k]) d.arm = mostf(d.arm, between_bones(&d, d.arms[k][0], d.arms[k][1]) + between_bones(&d, d.arms[k][1], d.arms[k][2]));
    d.arm = mostf(d.arm, 0.1f * d.size);
    d.half = fabsf(AT(d.rest, a).t.c[0]);
    d.mid = lerp(AT(d.rest, a).t, AT(d.rest, d.legs[1][0]).t, 0.5f);
    for (int k = 0; k < 2; k++) d.soles[k] = sole_new(m, f, d.rest, d.legs[k][2], d.toes[k]);
    *out = d;
    return true;
}
V2 doll_home(const Doll *d, int k) { return (V2){{d->half * 1.12f * SIDE_OF(k), AT(d->rest, d->legs[k][2]).t.c[1] - d->mid.c[1]}}; }
bool doll_armed(const Doll *d, int k) { return d->hands[k].has_long && d->hands[k].long_[0] > 0.25f * d->size; }

Quat doll_aimed(V3 blade, V3 edge) {
    V3 b = unit(blade);
    Quat q = quat_between(ZWAY, b);
    V3 u = flat_on(quat_turn(q, v3(0.f, -1.f, 0.f)), b), v = flat_on(edge, b);
    if (len(v) < 1e-3f) return q;
    u = unit(u);
    v = unit(v);
    return quat_norm(quat_mul(quat_axis(b, atan2f(dot(cross(u, v), b), dot(u, v))), q));
}

// ---- poses
void doll_aim(DollSet *s, int k, V3 blade, V3 edge) {
    // Told for the right hand: the left does the same mirrored.
    blade.c[0] = blade.c[0] * -SIDE_OF(k);
    edge.c[0] = edge.c[0] * -SIDE_OF(k);
    Quat q = doll_aimed(blade, edge);
    memcpy(s->aim[k], q.c, sizeof q.c);
    s->aim[k][4] = 1.f;
}
static void mixed(float *o, const float *a, const float *b, size_t n, float x) { for (size_t i = 0; i < n; i++) o[i] = a[i] + (b[i] - a[i]) * x; }
static Quat aim_of(const float a[5]) { return (Quat){{a[0], a[1], a[2], a[3]}}; }
DollSet doll_mix(const DollSet *a, const DollSet *b, float x) {
    DollSet o = *a;
    mixed(o.hips, a->hips, b->hips, 3, x);
    mixed(o.pelvis, a->pelvis, b->pelvis, 3, x);
    mixed(o.chest, a->chest, b->chest, 3, x);
    mixed(o.head, a->head, b->head, 3, x);
    for (int k = 0; k < 2; k++) {
        mixed(o.shoulder[k], a->shoulder[k], b->shoulder[k], 2, x);
        mixed(o.arm[k], a->arm[k], b->arm[k], 4, x);
        mixed(o.wrist[k], a->wrist[k], b->wrist[k], 3, x);
        Quat p = aim_of(a->aim[k]), r = aim_of(b->aim[k]), q = a->aim[k][4] <= 0.f ? r : b->aim[k][4] <= 0.f ? p : quat_slerp(p, r, x);
        memcpy(o.aim[k], q.c, sizeof q.c);
        o.aim[k][4] = a->aim[k][4] + (b->aim[k][4] - a->aim[k][4]) * x;
    }
    return o;
}
DollSet doll_before(const DollSet *a, const DollSet *b, float x) {
    DollSet s = doll_mix(a, b, -x);
    COPY(s.arm, a->arm);
    COPY(s.wrist, a->wrist);
    COPY(s.aim, a->aim);
    return s;
}
DollSet doll_mirrored(const DollSet *s) {
    DollSet o = *s;
    o.hips[0] *= -1.f;
    for (int i = 1; i < 3; i++) { o.pelvis[i] *= -1.f; o.chest[i] *= -1.f; o.head[i] *= -1.f; }
    for (int k = 0; k < 2; k++) {
        COPY(o.shoulder[k], s->shoulder[1 - k]);
        COPY(o.arm[k], s->arm[1 - k]);
        COPY(o.wrist[k], s->wrist[1 - k]);
        COPY(o.aim[k], s->aim[1 - k]);
        o.aim[k][1] *= -1.f;
        o.aim[k][2] *= -1.f;
    }
    return o;
}

// ---- scores
void score_put(Mem *m, Keys *k, double t, const float *v, size_t wide_, REase e) {
    // In order, whatever comes late because of a lag: a key at another's time takes its place.
    t = most(t, 0.);
    while (k->n && k->p[k->n - 1].t > t - 1e-4) k->n--;
    Key key = {.t = t, .ease = e};
    if (wide_ > 7) give_up("a key of more than seven numbers");
    memcpy(key.c, v, wide_ * sizeof *v);
    PUSH(m, *k, key);
}
void score_set(Mem *m, Score *o, double t, const DollSet *told, const DollBase *b, const Doll *d, const Lag *lag, REase e) {
    float l = d->leg;
    DollSet s = doll_resolved(d, told);
    // How high they are is over what it stands on, wherever that is.
    V3 h = base_point(b, v3(s.hips[0] * l, s.hips[1] * l, 0.f));
    h.c[2] = s.hips[2] * l;
    score_put(m, &o->hips, t + lag->hips, h.c, 3, e);
    score_put(m, &o->pelvis, t + lag->pelvis, s.pelvis, 3, e);
    score_put(m, &o->chest, t + lag->chest, s.chest, 3, e);
    score_put(m, &o->head, t + lag->head, s.head, 3, e);
    score_put(m, &o->yaw, t + lag->hips, &b->yaw, 1, e);
    for (int k = 0; k < 2; k++) {
        score_put(m, &o->shoulder[k], t + lag->shoulder, s.shoulder[k], 2, e);
        score_put(m, &o->arm[k], t + lag->arm[k], s.arm[k], 4, e);
        score_put(m, &o->wrist[k], t + lag->wrist[k], s.wrist[k], 3, e);
    }
}
void score_finger(Mem *m, Score *o, int k, double t, const Digits *d, float much) {
    float v[28] = {0.f};
    for (int i = 0; i < 25; i++) v[i] = d->c[i / 5][i % 5];
    v[25] = much;
    for (int i = 0; i < 4; i++) score_put(m, &o->fingers[k][i], t, v + 7 * i, 7, EASE_SMOOTH);
}
void score_fingers(const Score *o, int k, double t, float out[26]) {
    float v[28];
    for (int i = 0; i < 4; i++) member_along(o->fingers[k][i], 7, t, -1., v + 7 * i);
    memcpy(out, v, 26 * sizeof *v);
}
void score_at(const Score *o, double t, const Doll *d, DollSet *s, DollBase *b) {
    V3 hips = limb_along3(o->hips, t, -1.);
    *s = doll_EASY;
    s->hips[0] = s->hips[1] = 0.f;
    s->hips[2] = hips.c[2] / d->leg;
    member_along(o->pelvis, 3, t, -1., s->pelvis);
    member_along(o->chest, 3, t, -1., s->chest);
    member_along(o->head, 3, t, -1., s->head);
    for (int k = 0; k < 2; k++) {
        member_along(o->shoulder[k], 2, t, -1., s->shoulder[k]);
        member_along(o->arm[k], 4, t, -1., s->arm[k]);
        member_along(o->wrist[k], 3, t, -1., s->wrist[k]);
    }
    *b = (DollBase){v3(hips.c[0], hips.c[1], 0.f), limb_along1(o->yaw, t, -1.)};
}

V3 doll_way(int k, float az, float el) {
    float a = to_radians(az), e = to_radians(el), sa = sinf(a), ca = cosf(a), se = sinf(e), ce = cosf(e);
    return v3(sa * ce * SIDE_OF(k), -ca * ce, se);
}
void doll_told(int k, V3 v, float out[2]) {
    v = unit(v);
    out[0] = to_degrees(atan2f(v.c[0] * SIDE_OF(k), -v.c[1]));
    out[1] = to_degrees(asinf(withinf(v.c[2], -1.f, 1.f)));
}

// ---- the trunk
void doll_borne(const Doll *d, Pose o, V3 mid, Quat q, const float chest[3], float shoulder[2][2]) {
    const Figure *f = d->f;
    // The hips are what is told: the pelvis's own joint is off them as at rest.
    Trs rest = AT(d->rest, d->pelvis), g = {add(mid, quat_turn(q, sub(rest.t, d->mid))), quat_norm(quat_mul(q, rest.r)), v3(1.f, 1.f, 1.f)};
    size_t up = AT(f->joints, d->pelvis).parent, n = d->spine.n;
    if (up != NO_BONE) { Trs u = member_at(f, o, up); g = trs_from(&g, &u); }
    AT(o, d->pelvis) = g;
    // The back shares it, the middle of it most; turns more in the chest, bends more in the loins.
    for (size_t i = 0; i < n; i++) {
        float by[2] = {1.f, 1.f};
        static const float LOW[2] = {0.8f, 0.15f};
        if (n >= 2) for (int w = 0; w < 2; w++) {
            float all = -0.f, own = 0.f, low = LOW[w];
            for (size_t k = 0; k < n; k++) {
                float u = (float)k / (float)(n - 1), x = 0.7f + low * (1.f - u) + (1.f - low) * u + 0.8f * (u * (1.f - u));
                all += x;
                if (k == i) own = x;
            }
            by[w] = own / all;
        }
        member_give(d->rest, o, d->spine.p[i], quat_mul(turn_by(ZWAY, chest[1] * by[1]), quat_mul(turn_by(YWAY, chest[2] * by[0]), turn_by(LEFT_, chest[0] * by[0]))));
    }
    for (int k = 0; k < 2; k++) if (d->clav[k] != NO_BONE)
        member_give(d->rest, o, d->clav[k], quat_mul(turn_by(YWAY, -shoulder[k][0] * SIDE_OF(k)), turn_by(ZWAY, -shoulder[k][1] * SIDE_OF(k))));
}
static void trunk(const Doll *d, Pose o, const DollSet *s, const DollBase *b, float tumble) {
    float lean = s->pelvis[0];
    // Upright in high heels its weight is over the balls of its feet: the hips are further ahead and tipped, and the loins hollow, so that the
    // chest stays over them.
    float heels = (float)rig_heels(d->f) * mostf(1.f - fabsf(lean) / 30.f, 0.f) * mostf(1.f - fabsf(s->hips[2]) / 0.2f, 0.f) * (tumble == 0.f ? 1.f : 0.f);
    float chest[3] = {s->chest[0] - 3.5f * heels, s->chest[1], s->chest[2]}, shoulder[2][2];
    lean = lean + 2.5f * heels;
    COPY(shoulder, s->shoulder);
    Quat q = quat_mul(base_turn(b), quat_mul(turn_by(LEFT_, tumble), quat_mul(turn_by(ZWAY, s->pelvis[1]), quat_mul(turn_by(YWAY, s->pelvis[2]), turn_by(LEFT_, lean)))));
    V3 mid = add(base_point(b, v3(s->hips[0] * d->leg, (s->hips[1] - 0.016f * heels) * d->leg, 0.f)), v3(0.f, 0.f, d->mid.c[2] + s->hips[2] * d->leg));
    doll_borne(d, o, mid, q, chest, shoulder);
}
/// The head turned so from rest, as far as a neck goes.
void doll_gaze(const Doll *d, Pose o, Quat want) {
    size_t n = d->neck.n;
    if (!n) return;
    size_t head = d->neck.p[n - 1], p = AT(d->f->joints, d->neck.p[0]).parent;
    Quat up = p == NO_BONE ? STILL : quat_norm(quat_mul(member_at(d->f, o, p).r, quat_inv(AT(d->rest, p).r))), q = quat_norm(quat_mul(quat_inv(up), want));
    // No neck goes further than this.
    float far = quat_degrees(q);
    if (far > 78.f) q = quat_slerp(STILL, q, 78.f / far);
    for (size_t i = 0; i < n; i++) {
        size_t j = d->neck.p[i];
        float to = j == head ? 1.f : 0.42f * (float)(i + 1) / (float)(n - 1);
        Quat r = quat_norm(quat_mul(up, quat_slerp(STILL, q, to)));
        member_turned(d->f, o, j, quat_mul(r, AT(d->rest, j).r), 1.f);
    }
}
static void look(const Doll *d, Pose o, const DollSet *s, Quat yaw) {
    doll_gaze(d, o, quat_norm(quat_mul(yaw, quat_mul(turn_by(ZWAY, s->head[1]), quat_mul(turn_by(YWAY, s->head[2]), turn_by(LEFT_, s->head[0]))))));
}

// ---- arms
typedef struct { const Doll *d; int k; V3 out; const float *w; } Bent;
static Quat bent_wrist(const void *of, V3 ahead) { const Bent *b = of; return doll_wrist(b->d, b->k, ahead, b->out, b->w); }

void doll_arm(const Doll *d, Pose o, int k, const DollSet *s, Quat yaw) {
    if (!d->has_arm[k]) return;
    V3 w = quat_turn(yaw, doll_way(k, s->arm[k][0], s->arm[k][1])), from = member_at(d->f, o, d->arms[k][0]).t, out = doll_pole(d, k, w, s->arm[k][3], yaw);
    Bent b = {d, k, out, s->wrist[k]};
    doll_reach(d, o, k, add(from, mul(w, doll_long(d, k) * withinf(s->arm[k][2], 0.2f, 0.995f))), out, out, (Turning){&b, bent_wrist});
}
void doll_swung(const Doll *d, Pose o, int k, const float how[4], const float wrist[3], Quat round) {
    if (!d->has_arm[k]) return;
    const size_t *arm = d->arms[k];
    float g = SIDE_OF(k), a = between_bones(d, arm[1], arm[0]), b = between_bones(d, arm[2], arm[1]);
    V3 from = member_at(d->f, o, arm[0]).t, down = v3(0.f, 0.f, -1.f);
    Quat q = quat_mul(round, quat_mul(turn_by(LEFT_, -how[0]), turn_by(YWAY, -how[1] * g)));
    V3 upper = quat_turn(q, down), fore = quat_turn(quat_mul(q, quat_mul(turn_by(ZWAY, -how[3] * g), turn_by(LEFT_, -mostf(how[2], 4.f)))), down);
    V3 hand = add(mul(upper, a), mul(fore, b)), line = unit(hand), to = unit(sub(mul(upper, a), mul(line, a * dot(upper, line))));
    Bent w = {d, k, to, wrist};
    doll_reach(d, o, k, add(from, hand), to, to, (Turning){&w, bent_wrist});
}
/// The way an elbow goes for an arm that points so, before it is swung: carried round with the arm from where it is with the arm down ahead, so
/// it never leaps but where no arm goes, up behind the back.
V3 doll_pole(const Doll *d, int k, V3 way, float elbow, Quat yaw) {
    (void)d;
    float g = SIDE_OF(k);
    V3 own = quat_turn(quat_inv(yaw), way), d0 = unit(v3(0.22f * g, -0.58f, -0.78f)), e0 = unit(flat_on(v3(0.24f * g, 0.72f, -0.60f), d0)), e = quat_turn(quat_between(d0, own), e0);
    // Raised, it opens out to the side.
    float up = soft01f(clamp01f((own.c[2] + 0.1f) / 0.9f));
    return quat_turn(yaw, quat_turn(quat_axis(own, to_radians((elbow + 34.f * up) * g)), e));
}
/// The upper arm and forearm rolled about their own lines so that the elbow bends as an elbow does.
static void hinge(const Doll *d, Pose o, int k, V3 out, V3 fore) {
    const size_t *arm = d->arms[k];
    V3 at[3], was[3];
    for (int i = 0; i < 3; i++) { at[i] = member_at(d->f, o, arm[i]).t; was[i] = AT(d->rest, arm[i]).t; }
    for (int i = 0; i < 2; i++) {
        // At rest the thumb is ahead of the arm and the elbow behind it.
        V3 now = unit(sub(at[i + 1], at[i])), then = unit(sub(was[i + 1], was[i]));
        Quat q = quat_between(then, now);
        V3 u = quat_turn(q, unit(flat_on(d->hands[k].thumb, then))), v = unit(flat_on(mul(i ? fore : out, -1.f), now));
        member_turned(d->f, o, arm[i], quat_norm(quat_mul(quat_mul(quat_axis(now, atan2f(dot(cross(u, v), now), dot(u, v))), q), AT(d->rest, arm[i]).r)), 1.f);
    }
}
void doll_reach(const Doll *d, Pose o, int k, V3 to, V3 out, V3 fore, Turning how) {
    if (!d->has_arm[k]) return;
    const size_t *arm = d->arms[k];
    const Figure *f = d->f;
    // The upper arm first hangs from its own shoulder as the chest has it, so its roll goes with that.
    V3 pole = add(member_at(f, o, arm[0]).t, mul(out, 10.f * d->size));
    member_bend(f, o, arm, to, &pole, 1.f, 0.f);
    // The upper arm rolled so the elbow's own hinge is across the arm: the least turn may leave it twisted.
    hinge(d, o, k, out, fore);
    Trs elbow = member_at(f, o, arm[1]);
    V3 ahead = unit(sub(member_at(f, o, arm[2]).t, elbow.t));
    Quat q = how.turn(how.of, ahead);
    // Half of a forearm's roll is in the forearm.
    Quat easy = quat_norm(quat_mul(elbow.r, quat_inv(AT(d->rest, arm[1]).r))), r = quat_norm(quat_mul(quat_inv(easy), q));
    V3 line = unit(sub(AT(d->rest, arm[2]).t, AT(d->rest, arm[1]).t));
    float t = 2.f * atan2f(dot(v3(r.c[0], r.c[1], r.c[2]), line), r.c[3]);
    t = remf(t + PIf, TAUf) - PIf;
    member_turned(f, o, arm[1], quat_norm(quat_mul(quat_axis(ahead, t * 0.5f), elbow.r)), 1.f);
    member_turned(f, o, arm[2], quat_norm(quat_mul(q, AT(d->rest, arm[2]).r)), 1.f);
}
/// About the hand's own axes at rest; the same on both sides.
static Quat bent(const Doll *d, int k, Quat easy, float flex, float dev, float roll) {
    const DollHand *h = &d->hands[k];
    float g = SIDE_OF(k);
    return quat_norm(quat_mul(easy, quat_mul(turn_by(h->ahead, -roll * g), quat_mul(turn_by(h->palm, dev * g), turn_by(h->thumb, -flex * g)))));
}
Quat doll_wrist(const Doll *d, int k, V3 ahead, V3 out, const float w[3]) { return bent(d, k, doll_easy(d, k, ahead, out), w[0], w[1], w[2]); }
Quat doll_easy(const Doll *d, int k, V3 ahead, V3 out) {
    const DollHand *h = &d->hands[k];
    Quat q = quat_between(h->ahead, ahead);
    V3 u = unit(flat_on(quat_turn(q, h->thumb), ahead)), v = unit(flat_on(mul(out, -1.f), ahead));
    return quat_norm(quat_mul(quat_axis(ahead, atan2f(dot(cross(u, v), ahead), dot(u, v))), q));
}
/// Which way a forearm goes and its elbow points, in the body's own heading.
static bool forearm(const Doll *d, int k, const float arm[4], float elbow, V3 *ahead, V3 *out) {
    if (!d->has_arm[k]) return false;
    const size_t *a = d->arms[k];
    V3 w = doll_way(k, arm[0], arm[1]);
    float la = between_bones(d, a[1], a[0]), lb = between_bones(d, a[2], a[1]), far = (la + lb) * withinf(arm[2], 0.2f, 0.995f);
    float along = (la * la - lb * lb + far * far) / (2.f * far);
    *out = doll_pole(d, k, w, elbow, STILL);
    V3 joint = add(mul(w, along), mul(*out, sqrtf(mostf(la * la - along * along, 0.f))));
    *ahead = unit(sub(mul(w, far), joint));
    return true;
}
static float apart(V3 a, V3 b) { return to_degrees(acosf(withinf(dot(a, b), -1.f, 1.f))); }
typedef struct { const Doll *d; int k; const float *arm, *like; V3 blade, edge; } Fit;
static float costs(const Fit *t, const float v[4]) {
    V3 ahead, out;
    if (!forearm(t->d, t->k, t->arm, v[0], &ahead, &out)) return 0.f;
    Quat q = bent(t->d, t->k, doll_easy(t->d, t->k, ahead, out), v[1], v[2], v[3]);
    const DollHand *h = &t->d->hands[t->k];
    float b = apart(quat_turn(q, h->blade), t->blade), e = apart(quat_turn(q, h->edge), t->edge);
    return b + 0.34f * e + 0.05f * fabsf(v[1]) + 0.05f * fabsf(v[2]) + 0.03f * fabsf(v[3]) + 0.10f * fabsf(v[0] - t->arm[3]) + (t->like ? 0.5f * mostf(fabsf(v[3] - *t->like) - 70.f, 0.f) : 0.f);
}
bool doll_fit(const Doll *d, int k, const DollSet *s, bool swing, const float *like, float wrist[3], float *elbow, float *off) {
    if (s->aim[k][4] <= 0.f || !d->has_arm[k]) return false;
    Quat q = quat_norm(aim_of(s->aim[k]));
    Fit t = {d, k, s->arm[k], like, quat_turn(q, ZWAY), quat_turn(q, v3(0.f, -1.f, 0.f))};
    // Of the elbow, then bent, leant and rolled.
    static const float LO[4] = {-25.f, -58.f, -44.f, -95.f}, HI[4] = {112.f, 62.f, 26.f, 100.f};
    float told = s->arm[k][3], best[4] = {told, 0.f, 0.f, 0.f}, least_ = 3.40282347e+38f;
    for (int e = 0; e < (swing ? 3 : 1); e++) for (int r = -1; r <= 1; r++) for (int x = -1; x <= 1; x += 2) {
        float v[4] = {swing ? 40.f * (float)e : told, 30.f * (float)x, 0.f, 70.f * (float)r}, c = costs(&t, v);
        for (float step = 32.f; step > 0.7f;) {
            bool went = false;
            for (int i = swing ? 0 : 1; i < 4; i++) for (int way = 0; way < 2; way++) {
                float w[4];
                COPY(w, v);
                w[i] = withinf(w[i] + (way ? -step : step), LO[i], HI[i]);
                float now = costs(&t, w);
                if (now < c - 1e-3f) { COPY(v, w); c = now; went = true; }
            }
            if (!went) step *= 0.5f;
        }
        if (c < least_) { COPY(best, v); least_ = c; }
    }
    V3 ahead, out;
    if (!forearm(d, k, s->arm[k], best[0], &ahead, &out)) return false;
    V3 got = quat_turn(bent(d, k, doll_easy(d, k, ahead, out), best[1], best[2], best[3]), d->hands[k].blade);
    for (int i = 0; i < 3; i++) wrist[i] = best[i + 1];
    *elbow = best[0];
    *off = apart(got, t.blade);
    return true;
}
static void point(const Doll *d, int k, DollSet *s, bool swing, const float *like) {
    float w[3], elbow, off;
    if (doll_fit(d, k, s, swing, like, w, &elbow, &off)) {
        float much = clamp01f(s->aim[k][4]);
        for (int i = 0; i < 3; i++) s->wrist[k][i] = s->wrist[k][i] + (w[i] - s->wrist[k][i]) * much;
        s->arm[k][3] = elbow;
    }
    s->aim[k][4] = 0.f;
}
DollSet doll_resolved(const Doll *d, const DollSet *s) {
    DollSet o = *s;
    for (int k = 0; k < 2; k++) point(d, k, &o, false, NULL);
    return o;
}
void doll_ease(const Doll *d, int k, DollSet *s, const DollSet *like) { point(d, k, s, true, like ? &like->wrist[k][2] : NULL); }
/// The arm that holds a thing for two hands brought before the body, for the other to reach it: a clip that knows nothing of it swings it at
/// its side.
void doll_carry(const Doll *d, Pose p) {
    if (d->two == NO_BONE) return;
    size_t top = d->spine.n ? d->spine.p[d->spine.n - 1] : d->pelvis;
    Quat yaw = quat_yaw(quat_norm(quat_mul(member_at(d->f, p, top).r, quat_inv(AT(d->rest, top).r))));
    DollSet s = stance_of("relaxed", d, "").set;
    if (d->two == 0) s = doll_mirrored(&s);
    doll_arm(d, p, (int)d->two, &s, yaw);
    // The other is led there too, for its elbow to be out before the body and not in it.
    if (d->close && d->has_arm[1 - d->two]) doll_arm(d, p, 1 - (int)d->two, &s, yaw);
}

// ---- legs
void doll_foot(const Doll *d, int k, const DollFoot *v, V3 *at, Quat *foot, Quat *toe) {
    const Sole *sole = &d->soles[k];
    float tip = (float)sole_worn(sole, (double)v->c[3]), with = v->c[4];
    Quat q = turn_by(ZWAY, v->c[5]);
    V2 rolled = sole_roll(sole, (double)tip);
    float high = mostf(rolled.c[1], sole_clear(sole, (double)tip, (double)with));
    V3 p = add(v3(v->c[0], v->c[1], 0.f), quat_turn(q, v3(0.f, rolled.c[0], 0.f)));
    *at = v3(p.c[0], p.c[1], high + v->c[2]);
    *foot = quat_norm(quat_mul(q, turn_by(LEFT_, tip)));
    *toe = quat_norm(quat_mul(q, turn_by(LEFT_, tip > 0.f ? tip * with : tip)));
}
static void stand(const Doll *d, Pose o, const DollFoot feet[2]) {
    const Figure *f = d->f;
    for (int k = 0; k < 2; k++) {
        const size_t *leg = d->legs[k];
        V3 ankle;
        Quat q, toe;
        doll_foot(d, k, &feet[k], &ankle, &q, &toe);
        V3 hip = member_at(f, o, leg[0]).t, w = unit(sub(ankle, hip));
        // The knee goes where the foot points, and a little where the hips do.
        Quat hips = quat_norm(quat_mul(member_at(f, o, d->pelvis).r, quat_inv(AT(d->rest, d->pelvis).r)));
        V3 to = quat_turn(turn_by(ZWAY, feet[k].c[5]), LEFT_), left = unit(add(mul(to, 0.65f), mul(quat_turn(hips, LEFT_), 0.35f))), fore = cross(w, left);
        if (len(fore) < 0.05f) fore = quat_turn(hips, v3(0.f, -1.f, 0.f));
        V3 pole = add(hip, mul(add(unit(fore), mul(left, 0.10f * SIDE_OF(k))), 20.f * d->size));
        float a = d->thigh, b = d->leg - d->thigh, far = withinf(len(sub(ankle, hip)), fabsf(a - b) + 1e-3f, (a + b) * 0.9995f), x = (a * a - b * b + far * far) / (2.f * far);
        V3 side = unit(flat_on(sub(pole, hip), w)), knee = add(hip, add(mul(w, x), mul(side, sqrtf(mostf(a * a - x * x, 0.f)))));
        // Turned about its left first, as hip and knee turn: then the least turn has no roll to add.
        Quat base = quat_axis(ZWAY, atan2f(left.c[1], left.c[0]));
        V3 ways[2] = {sub(knee, hip), sub(ankle, knee)};
        for (int i = 0; i < 2; i++) {
            V3 v = quat_turn(quat_inv(base), ways[i]);
            member_turned(f, o, leg[i], quat_mul(quat_mul(base, quat_axis(LEFT_, atan2f(v.c[1], -v.c[2]))), AT(d->rest, leg[i]).r), 1.f);
        }
        member_bend(f, o, leg, ankle, &pole, 1.f, 0.f);
        float loose = clamp01f(feet[k].c[6]);
        Quat shin = member_at(f, o, leg[1]).r;
        Quat hung = quat_norm(quat_mul(quat_mul(shin, quat_inv(AT(d->rest, leg[1]).r)), turn_by(LEFT_, (float)sole_worn(&d->soles[k], (double)feet[k].c[3]))));
        q = quat_slerp(q, hung, loose);
        toe = quat_slerp(toe, hung, loose);
        // Letting go it goes from how it stands to how it hangs, and between the two its toes would be in the floor: up as far as they are.
        float held = clamp01f((0.95f - loose) / 0.35f);
        held *= held * (3.f - 2.f * held);
        if (loose > 0.f && held > 0.f && feet[k].c[2] > -0.02f * d->size) {
            float tip = to_degrees(asinf(withinf(-quat_turn(q, v3(0.f, -1.f, 0.f)).c[2], -1.f, 1.f))), toes = to_degrees(asinf(withinf(-quat_turn(toe, v3(0.f, -1.f, 0.f)).c[2], -1.f, 1.f)));
            float up = sole_clear(&d->soles[k], (double)tip, tip > 1.f ? (double)withinf(toes / tip, 0.f, 1.f) : 1.) - ankle.c[2];
            if (up > 0.f) { ankle.c[2] += up * held; member_bend(f, o, leg, ankle, &pole, 1.f, 0.f); }
        }
        member_turned(f, o, leg[2], quat_mul(q, AT(d->rest, leg[2]).r), 1.f);
        if (d->toes[k] != NO_BONE) member_turned(f, o, d->toes[k], quat_mul(toe, AT(d->rest, d->toes[k]).r), 1.f);
    }
}
static void at_rest(const Doll *d, Pose o) { for (size_t j = 0; j < o.n; j++) o.p[j] = AT(d->f->joints, j).rest; }
void doll_pose(const Doll *d, const DollSet *told, const DollBase *b, const DollFoot feet[2], float tumble, Pose o) {
    DollSet s = doll_resolved(d, told);
    Quat yaw = base_turn(b);
    at_rest(d, o);
    trunk(d, o, &s, b, tumble);
    stand(d, o, feet);
    // Rolling, it is tucked in: the chin on the chest whatever the world does.
    float tucked = leastf(mostf(leastf(fabsf(tumble), 360.f - fabsf(tumble)), 0.f) / 60.f, 1.f);
    Trs curled[3];
    for (size_t i = 0; i < d->neck.n; i++) {
        size_t j = d->neck.p[i];
        Trs own = AT(o, j);
        if (tucked > 0.f) member_give(d->rest, o, j, turn_by(LEFT_, s.head[0] / (float)d->neck.n));
        SPOT(curled, i) = AT(o, j);
        o.p[j] = own;
    }
    if (tucked < 1.f) look(d, o, &s, yaw);
    for (size_t i = 0; i < d->neck.n; i++) { Trs *p = &AT(o, d->neck.p[i]); *p = trs_mix(p, &curled[i], tucked); }
    Quat round = tumble != 0.f ? quat_mul(yaw, turn_by(LEFT_, tumble)) : yaw;
    for (int k = 0; k < 2; k++) doll_arm(d, o, k, &s, round);
}
void doll_over(const Doll *d, Pose o, const DollSet *s, const DollBase *b) {
    trunk(d, o, s, b, 0.f);
    look(d, o, s, base_turn(b));
    for (int k = 0; k < 2; k++) doll_arm(d, o, k, s, base_turn(b));
}
static Pose trunk_alone(Mem *m, const Doll *d, const DollSet *s, const DollBase *b) {
    Pose o = {0};
    SIZED(m, o, d->f->joints.n);
    at_rest(d, o);
    trunk(d, o, s, b, 0.f);
    return o;
}
/// How far down the hips must come for both feet that stand to be in reach.
float doll_short(const Doll *d, const DollSet *s, const DollBase *b, const DollFoot feet[2], const float rise[2]) {
    Mem own;
    mem_open(&own);
    Pose o = trunk_alone(&own, d, s, b);
    float most_ = 0.f;
    for (int k = 0; k < 2; k++) {
        // A foot in the air is not stood on.
        if (!(feet[k].c[2] < 0.015f * d->size && feet[k].c[6] < 0.5f)) continue;
        V3 a, hip = member_at(d->f, o, d->legs[k][0]).t;
        Quat q, toe;
        doll_foot(d, k, &feet[k], &a, &q, &toe);
        a.c[2] += rise[k];
        float far = d->leg * 0.992f, flat = hypotf(hip.c[0] - a.c[0], hip.c[1] - a.c[1]);
        most_ = mostf(most_, flat >= far ? hip.c[2] - a.c[2] : hip.c[2] - a.c[2] - sqrtf(far * far - flat * flat));
    }
    mem_close(&own);
    return most_;
}
float doll_long(const Doll *d, int k) { return d->has_arm[k] ? between_bones(d, d->arms[k][1], d->arms[k][0]) + between_bones(d, d->arms[k][2], d->arms[k][1]) : d->arm; }
/// A foot in the air with its ankle at a point.
DollFoot doll_air(const Doll *d, int k, V3 ankle, float tip, float yaw, float loose) {
    const Sole *sole = &d->soles[k];
    double worn = sole_worn(sole, (double)tip);
    V2 r = sole_roll(sole, worn);
    V3 back = quat_turn(turn_by(ZWAY, yaw), v3(0.f, r.c[0], 0.f));
    float high = mostf(r.c[1], sole_clear(sole, worn, 1.));
    // One that hangs from its shin has no sole to be clear of the ground by.
    return (DollFoot){{ankle.c[0] - back.c[0], ankle.c[1] - back.c[1], loose > 0.6f ? ankle.c[2] - high : mostf(ankle.c[2] - high, 0.f), tip, 1.f, yaw, loose}};
}
V3 doll_shoulder(const Doll *d, int k, const DollSet *s, const DollBase *b) {
    if (!d->has_arm[k]) return b->at;
    Mem own;
    mem_open(&own);
    V3 at = member_at(d->f, trunk_alone(&own, d, s, b), d->arms[k][0]).t;
    mem_close(&own);
    return at;
}

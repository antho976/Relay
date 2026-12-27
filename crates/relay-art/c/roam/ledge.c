#include "roam/aloft.h"

// Onto a ledge and off it. Up: a crouch and a jump if it is out of reach, the hands hook over the edge, the feet come against the wall and take the
// swing; then the back and the arms pull while the feet walk up, the chest goes over the edge as the hands turn from pulling to pushing, one foot
// comes up beside a hand and that leg lifts the rest. A low one is only the second half of it. Down: the legs hang long, the hands let go, the ball
// of the foot meets the floor and the knees take the fall.
#define APART 0.23f
#define KN(k) (double)(k)
static inline bool in(double x, double a, double b) { return x >= a && x <= b; }

/// The ledge, and how a body hangs from it: its face, how high its top is, and how high the hips are that hang from it.
typedef struct { const Perch *s; Mem *m; float plane, top, hips; Clasp hook[2], flat[2]; } Brink;
static Cling edge_hand(const Brink *e, int k, float x, double from, double to) {
    const float size = e->s->d->size;
    const Clasp *c = &e->hook[k];
    Cling h = cling_new(from, to, c->is ? clasp_at(c, v3(x, e->plane, e->top)) : (Trs){v3(x, e->plane + 0.03f * size, e->top - 0.06f * size), STILL, {{1.f, 1.f, 1.f}}}, climb_elbow(k));
    h.bent = 1.f;
    h.over = v3(0.f, 0.10f * size, 0.07f * size);
    clasp_fingers(c, &h);
    return h;
}
/// Flat on the top, to push.
static Cling edge_palm(const Brink *e, int k, double from, double to) {
    const float size = e->s->d->size;
    const Clasp *c = &e->flat[k];
    V3 p = v3(SIDE_OF(k) * (APART + 0.02f) * size, e->plane - 0.12f * size, e->top);
    Cling h = cling_new(from, to, c->is ? clasp_at(c, p) : (Trs){p, STILL, {{1.f, 1.f, 1.f}}}, v3(0.30f * SIDE_OF(k), 0.90f, 0.38f));
    h.bent = 1.f;
    h.over = v3(0.f, 0.f, 0.06f * size);
    clasp_fingers(c, &h);
    return h;
}
/// A foot against the face, so far under the hips.
static Cling edge_foot(const Brink *e, int k, float x, float z, double from, double to) {
    Cling h = cling_new(from, to, clasp_wall(e->s, k, v3(x, e->plane, z), 48.f, 14.f), v3(0.75f * SIDE_OF(k), -0.65f, 0.12f));
    h.bent = 12.f;
    h.over = v3(0.f, 0.07f * e->s->d->size, 0.f);
    return h;
}
/// As long as its legs are, not as big as it is: a child's are short for it.
static float edge_hung(const Brink *e, int k) { return e->hips - (k == 0 ? 0.797f : 0.718f) * e->s->d->leg; }
/// As it hangs, the trunk and all.
static void still(const Brink *e, Feat *p, double t, float x, float z) {
    Mem *m = e->m;
    KEY(p->hips, t, x, e->plane + 0.33f * e->s->d->size, e->hips + z);
    KEY(p->pelvis, t, 6.f, 0.f, 1.f);
    KEY(p->chest, t, -3.f, 0.f, -1.f);
    KEY(p->head, t, -20.f, 0.f, 0.f);
    for (int k = 0; k < 2; k++) KEY(p->shoulder[k], t, 15.f, 0.f);
}
/// Once from arm to arm and back in so long, from `from` on.
static void sways(const Brink *e, Feat *p, double from, double long_) {
    static const struct { double u; float x, z; } ALL[4] = {{0., 0.f, 0.f}, {0.25, 0.014f, -0.006f}, {0.5, 0.002f, 0.004f}, {0.75, -0.014f, -0.005f}};
    Mem *m = e->m;
    const float size = e->s->d->size;
    for (int i = 0; i < 4; i++) {
        const double t = from + ALL[i].u * long_;
        const float x = ALL[i].x, z = ALL[i].z;
        still(e, p, t, x * size, z * size);
        KEY(p->pelvis, t, 6.f, x * 130.f, 1.f + x * 200.f);
        KEY(p->chest, t + 0.03 * long_, -3.f + (z > 0.f ? 3.f : 0.f), -x * 150.f, -1.f - x * 160.f);
        KEY(p->head, t + 0.06 * long_, -20.f + z * 300.f, x * 420.f, 0.f);
        for (int k = 0; k < 2; k++) KEY(p->shoulder[k], t, 15.f + x * SIDE_OF(k) * 220.f, 0.f);
    }
}
/// Fallen freely for a while: keys along the way, from a height and with a speed up.
void ledge_thrown(Mem *m, Feat *p, double t0, double seconds, V3 from, V3 to, double up) {
    for (int i = 0; i <= 8; i++) {
        double x = (double)i / 8., t = x * seconds;
        V3 at = lerp(from, to, (float)x);
        airborne_put(m, &p->hips, t0 + t, (const float[]){at.c[0], at.c[1], from.c[2] + (float)(up * t - 0.5 * FELL * t * t)}, 3, i < 8 ? EASE_LINEAR : EASE_SMOOTH);
    }
}
void ledge_quiet(Mem *m, Feat *p, double t) {
    for (int k = 0; k < 2; k++) { KEY(p->arm[k], t, HANGS); KEY(p->shoulder[k], t, 0.f, 0.f); KEY(p->wrist[k], t, 8.f, 0.f, 14.f); }
    KEY(p->pelvis, t, 0.f, 0.f, 0.f);
    KEY(p->chest, t, 2.f, 0.f, 0.f);
    KEY(p->head, t, 2.f, 0.f, 0.f);
}
/// The foot of a flat stand up on its ball by so many degrees. `half`: the sine and cosine of half of that, as the Rust's compiler has worked them
/// out: nearer than `sinf` gives them, by the last bit of the sine.
static Trs on_ball(const Doll *d, int k, const Trs *flat, float tip, V2 half) {
    V2 r = sole_roll(&d->soles[k], (double)tip);
    float up = r.c[1] - sole_roll(&d->soles[k], 0.).c[1];
    return (Trs){add(flat->t, quat_turn(flat->r, v3(0.f, r.c[0], up))), quat_norm(quat_mul(flat->r, (Quat){{half.c[0], 0.f, 0.f, half.c[1]}})), {{1.f, 1.f, 1.f}}};
}
#define SAY(name, t, j) made_event(m, &o->events, name, t, d, j)
#define HANDS(k) made_hand(d, k)
#define FEET(k) d->legs[k][2]

/// Hand over hand along it: the hand on that side, its foot, the body over; then the other foot and the other hand.
static bool shimmy(const Brink *e, const RRoam *r, Made *o, double *end_, const char **why) {
    Mem *m = e->m;
    Feat *p = &o->part;
    const Doll *d = e->s->d;
    const float size = d->size;
    const int lead = r->way.n == 5 && !memcmp(r->way.p, "right", 5);
    const float g = SIDE_OF(lead), far = 0.36f * size;
    const double w = d->slow, end = *end_ = r->speed.is ? (double)far / r->speed.v : 1.25 * w;
    if (!in(end, 0.7 * w, 3.5 * w)) { *why = rig_words(m, "climb(\"shimmy\") `speed` is %.2f to %.2f m/s for this body", (double)far / (3.5 * w), (double)far / (0.7 * w)); return false; }
    p->round = true;
    p->goes = v3(g * far, 0.f, 0.f);
    PUSH(m, p->root, (Key){.ease = EASE_SMOOTH});
    const struct { int limb; double off, lands; } GOES[4] = {{lead, 0.03, 0.30}, {2 + lead, 0.14, 0.42}, {3 - lead, 0.54, 0.82}, {1 - lead, 0.52, 0.80}};
    for (int i = 0; i < 4; i++) {
        const int limb = GOES[i].limb, k = limb % 2;
        const double off = GOES[i].off * end, lands = GOES[i].lands * end;
        // Held from where it lands to where it leaves in the next.
        Cling h = limb < 2 ? edge_hand(e, k, SIDE_OF(k) * (APART - 0.02f) * size + g * far, lands, off + end) : edge_foot(e, k, SIDE_OF(k) * 0.13f * size + g * far, edge_hung(e, k), lands, off + end);
        PUSH(m, p->holds[limb], h);
        SAY(limb < 2 ? "grab" : "footstep", lands, limb < 2 ? HANDS(k) : FEET(k));
    }
    // Away first from where it goes, then swung after it, lowest as it hangs by one hand.
    static const struct { double u; float x, z, tip; } SWUNG[5] = {{0.02, 0.02f, 0.0f, 0.f}, {0.18, 0.10f, -0.022f, 4.f}, {0.42, 0.44f, -0.008f, 5.f}, {0.68, 0.88f, -0.026f, -4.f}, {0.88, 0.99f, -0.004f, -2.f}};
    for (int i = 0; i < 5; i++) {
        const double u = SWUNG[i].u, t = u * end;
        const float tip = SWUNG[i].tip;
        still(e, p, t, g * SWUNG[i].x * far, SWUNG[i].z * size);
        KEY(p->pelvis, t, 6.f, 0.f, g * tip);
        KEY(p->chest, t + 0.04 * end, -3.f, g * tip * 1.3f, -g * tip * 0.9f);
        KEY(p->head, t, -12.f, g * 34.f, 0.f);
        for (int k = 0; k < 2; k++) KEY(p->shoulder[k], t, 15.f + ((u < 0.3) == (k == lead) && u < 0.8 ? 5.f : -3.f), 0.f);
    }
    made_borne(m, o, 0., end, BORNE_HANDS);
    return true;
}
/// The feet come off, the legs hang long, the hands let go.
static bool dropped(const Brink *e, float stand, Made *o, double *end_, const char **why) {
    Mem *m = e->m;
    Feat *p = &o->part;
    const Perch *s = e->s;
    const Doll *d = s->d;
    const float size = d->size, plane = e->plane, hips = e->hips;
    const double w = d->slow, let_go = 0.46 * w;
    for (int k = 0; k < 2; k++) {
        PUSH(m, p->holds[k], edge_hand(e, k, SIDE_OF(k) * APART * size, -1., let_go + 0.03 * w * KN(k)));
        Cling h = edge_foot(e, k, SIDE_OF(k) * 0.13f * size, edge_hung(e, k), -1., (0.12 + 0.05 * KN(k)) * w);
        h.loose = true;
        h.near = 0.24 * w;
        h.over = v3(0.f, 0.05f * size, 0.f);
        PUSH(m, p->holds[2 + k], h);
    }
    still(e, p, 0., 0.f, 0.f);
    const float back = plane + 0.36f * size;
    KEY(p->hips, 0.16 * w, 0.f, plane + 0.34f * size, hips + 0.02f * size);
    const V3 from = v3(0.f, back, hips - 0.012f * size);
    // It meets the floor on the balls of its feet, the knees a little bent.
    const float meet = stand * 0.975f + 0.045f * size;
    const double fall = most((double)(from.c[2] - meet), 0.);
    if (fall > 3.2 * (double)size) { *why = rig_words(m, "climb(\"drop\"): a fall of %.1f m is more than legs take: `high` up to %.1f m", fall, (double)(e->top + 3.2f * size - (float)fall)); return false; }
    const double air = most(sqrt(2. * fall / FELL), 0.10 * w), land = let_go + air;
    const V3 there = v3(0.f, back + 0.20f * size + 0.06f * (float)fall, meet);
    if (fall > 0.05 * (double)size) ledge_thrown(m, p, let_go, air, from, there, 0.); else { KEYV(p->hips, let_go, from.c); KEYV(p->hips, land, there.c); }
    const float deep = leastf(0.10f * size + 0.115f * (float)fall, 0.46f * size), low = leastf(deep / (0.46f * size), 1.f);
    const double give = (0.16 + 0.05 * sqrt(fall)) * w, rise = land + give + (0.42 + 0.16 * fall) * w, end = *end_ = rise + 0.35 * w;
    KEY(p->hips, land + give, 0.f, there.c[1] + 0.3f * deep, stand - deep);
    KEY(p->hips, rise, 0.f, there.c[1] - 0.01f * size, stand * 1.003f);
    KEY(p->hips, end, 0.f, there.c[1], stand);
    const float at = there.c[1] - d->mid.c[1];
    for (int k = 0; k < 2; k++) {
        V3 x = s->feet[1][k].at;
        Foothold st = foothold_new(0., 1., v3(x.c[0] * 1.15f, x.c[1] + at, 0.f));
        st.yaw = s->feet[1][k].yaw;
        Trs flat = foothold_flat(&st, d, k);
        // Ball first, the heel after it.
        Cling h = cling_new(land, land, on_ball(d, k, &flat, 26.f, (V2){{0.224951044f, 0.974370062f}}), v3(0.22f * SIDE_OF(k), -1.f, 0.f));
        h.near = least(air * 0.8, 0.26 * w);
        h.bent = 24.f;
        PUSH(m, p->holds[2 + k], h);
        PUSH(m, p->holds[2 + k], cling_new(land + 0.09 * w, end + 1., flat, v3(0.30f * SIDE_OF(k), -1.f, 0.f)));
        SAY("footstep", land, FEET(k));
        // Hung long, then drawn up a little to be ready.
        KEY(p->leg[k], 0., 18.f, 8.f, 0.f, 40.f, 10.f);
        KEY(p->leg[k], let_go - 0.05 * w, 4.f, 3.f, 0.f, 10.f, 32.f);
        KEY(p->leg[k], let_go + 0.5 * air, 20.f, 6.f, 4.f, 30.f, 24.f);
        KEY(p->leg[k], land, 14.f, 5.f, 4.f, 20.f, 20.f);
        // Up from the edge and out, then down past the knees, and to its side.
        KEY(p->arm[k], let_go, 150.f, 14.f, 0.95f, 10.f);
        KEY(p->arm[k], let_go + least(0.10 * w, 0.5 * air), 140.f, 30.f, 0.72f, 16.f);
        KEY(p->arm[k], land - 0.01 * w, 70.f, 46.f, 0.68f, 26.f);
        KEY(p->arm[k], land + give, 30.f + 20.f * low, 34.f + 14.f * low, 0.84f, 26.f);
        KEY(p->arm[k], rise, -6.f, 14.f, 0.95f, 10.f);
        KEY(p->wrist[k], land, -10.f, 0.f, 14.f);
        KEY(p->shoulder[k], let_go, 15.f, 0.f);
        KEY(p->shoulder[k], land + 0.4 * give, -4.f, 3.f);
    }
    KEY(p->pelvis, let_go, 0.f, 0.f, 0.f);
    KEY(p->chest, let_go, -4.f, 0.f, 0.f);
    KEY(p->head, 0.2 * w, 6.f, 24.f, 0.f);
    KEY(p->head, let_go + 0.3 * air, 34.f, 0.f, 0.f);
    KEY(p->pelvis, land, 8.f, 0.f, 0.f);
    KEY(p->chest, land, 6.f, 0.f, 0.f);
    KEY(p->pelvis, land + give * 1.05, 14.f + 26.f * low, 2.f, 0.f);
    KEY(p->chest, land + give * 1.25, 14.f + 20.f * low, 2.f, 0.f);
    KEY(p->head, land + give, 24.f, 0.f, 0.f);
    KEY(p->pelvis, rise, -1.f, 0.f, 0.f);
    KEY(p->chest, rise + 0.05 * w, -1.f, 0.f, 0.f);
    KEY(p->head, rise, -4.f, 0.f, 0.f);
    ledge_quiet(m, p, end);
    made_borne(m, o, 0., let_go, BORNE_HANDS);
    made_borne(m, o, let_go, land, BORNE_AIR);
    KEY(p->root, let_go, 0.f, 0.f, 0.f);
    KEY(p->root, land + give, 0.f, at, 0.f);
    return true;
}
typedef struct { bool hangs, pulls, low; float stand, long_, shoulder, need, hung, ends[2][2]; double jump; const RRoam *r; } Asked;
static Trs started(const Perch *s, int k) { Foothold f = foothold_new(0., 1., s->feet[0][k].at); f.yaw = s->feet[0][k].yaw; return foothold_flat(&f, s->d, k); }
/// Up to it and onto it, or as far as hanging from it.
static bool onto(const Brink *e, const Asked *a, Made *o, double *end_, const char **why) {
    Mem *m = e->m;
    Feat *p = &o->part;
    const Perch *s = e->s;
    const Doll *d = s->d;
    const float size = d->size, plane = e->plane, top = e->top, hips = e->hips, stand = a->stand, mid = d->mid.c[1], need = a->need;
    const double w = d->slow;
    const bool low = a->low, hangs = a->hangs, pulls = a->pulls, can_hang = a->hung >= 0.03f * size;
    // ---- to the edge
    double t = 0., on[2] = {0., 0.}, caught = 0., end;
    if (!pulls) {
        ledge_quiet(m, p, 0.);
        KEY(p->hips, 0., 0.f, mid, stand);
        KEY(p->head, 0.22 * w, low ? 22.f : -24.f, 0.f, 0.f);
        if (a->jump > 0.02 * (double)size) {
            const double crouch = 0.42 * w, off = 0.66 * w;
            KEY(p->hips, crouch, 0.f, mid + 0.05f * size, stand - (0.10f + 0.20f * need) * size);
            KEY(p->pelvis, crouch, 14.f + 18.f * need, 0.f, 0.f);
            KEY(p->chest, crouch, 10.f + 8.f * need, 0.f, 0.f);
            KEY(p->head, crouch, -28.f, 0.f, 0.f);
            const double up = sqrt(2. * FELL * (a->jump + 0.05 * (double)size)), air = up / FELL * 0.94;
            ledge_thrown(m, p, off, air, v3(0.f, mid - 0.03f * size, stand + 0.055f * size), v3(0.f, plane + 0.24f * size, 0.f), up);
            for (int k = 0; k < 2; k++) {
                KEY(p->arm[k], crouch - 0.03 * w, -38.f - 20.f * need, 12.f, 0.93f, 8.f);
                KEY(p->arm[k], off - 0.12 * w, 30.f, 12.f, 0.62f, 14.f);
                KEY(p->arm[k], off + 0.02 * w, 112.f, 10.f, 0.55f, 16.f);
                KEY(p->arm[k], off + 0.7 * air, 168.f, 6.f, 0.94f, 8.f);
                KEY(p->shoulder[k], off + 0.5 * air, 16.f, 0.f);
                KEY(p->leg[k], off, -6.f, 3.f, 2.f, 6.f, 42.f);
                KEY(p->leg[k], off + 0.7 * air, k == 1 ? 14.f : 6.f, 14.f, 18.f, k == 1 ? 50.f : 30.f, 24.f);
            }
            KEY(p->pelvis, off, -3.f, 0.f, 0.f);
            KEY(p->chest, off, -7.f, 0.f, 0.f);
            caught = off + air;
            on[0] = caught;
            on[1] = caught + 0.02 * w;
            for (int k = 0; k < 2; k++) {
                // Flat until the legs push, then up on the ball and off.
                Trs flat = started(s, k);
                PUSH(m, p->holds[2 + k], cling_new(-1., off - 0.17 * w, flat, v3(0.18f * SIDE_OF(k), -1.f, 0.f)));
                Cling h = cling_new(off, off, on_ball(d, k, &flat, 38.f, (V2){{0.32556814f, 0.945518553f}}), v3(0.12f * SIDE_OF(k), -1.f, 0.f));
                h.loose = true;
                h.near = 0.16 * w;
                h.bent = 36.f;
                PUSH(m, p->holds[2 + k], h);
            }
            SAY("jump", off, NO_BONE);
            made_borne(m, o, off, caught, BORNE_AIR);
        } else {
            // It has it from where it stands. One at its chest takes longer: the hands go up before it, then over.
            const double chest = (double)clamp01f((top / size - 0.95f) / 0.3f);
            on[0] = low ? (0.34 + 0.20 * chest) * w : 0.52 * w;
            on[1] = low ? (0.42 + 0.20 * chest) * w : 0.62 * w;
            caught = on[1];
            for (int k = 0; k < 2; k++) {
                Cling h = cling_new(-1., caught + (can_hang && !low ? 0.09 * KN(1 - k) - 0.02 : 0.14 + 0.32 * KN(1 - k)) * w, started(s, k), v3(0.18f * SIDE_OF(k), -1.f, 0.f));
                h.over = v3(0.f, 0.06f * size, 0.f);
                PUSH(m, p->holds[2 + k], h);
            }
            // Up past its own chest and then over.
            for (int k = 0; k < 2; k++) {
                KEY(p->arm[k], 0.13 * w, -8.f, 18.f, 0.60f, 14.f);
                if (low) KEY(p->arm[k], (0.23 + 0.05 * chest) * w, to_degrees(acosf(withinf((stand + a->shoulder - top - 0.14f * size) / (0.35f * a->long_), -0.4f, 0.93f))), 18.f, 0.35f, 20.f);
                else KEY(p->arm[k], 0.30 * w, 84.f, 14.f, 0.34f, 18.f);
                KEY(p->wrist[k], 0.2 * w, -34.f, 0.f, 14.f);
            }
            if (low) {
                KEY(p->hips, caught, 0.f, mid + 0.01f * size, stand - 0.07f * size);
                KEY(p->pelvis, caught, 16.f, 0.f, 0.f);
                KEY(p->chest, caught, 16.f, 0.f, 0.f);
            } else {
                KEY(p->hips, caught, 0.f, mid - 0.02f * size, stand + 0.01f * size);
                KEY(p->chest, caught, -5.f, 0.f, 0.f);
                for (int k = 0; k < 2; k++) KEY(p->shoulder[k], caught, 12.f, 0.f);
            }
        }
        for (int k = 0; k < 2; k++) SAY("grab", on[k], HANDS(k));
        t = caught;
    } else {
        still(e, p, 0., 0.f, 0.f);
        for (int k = 0; k < 2; k++) { PUSH(m, p->holds[2 + k], edge_foot(e, k, SIDE_OF(k) * 0.13f * size, edge_hung(e, k), -1., (0.20 + 0.30 * KN(1 - k)) * w)); on[k] = -1.; }
    }
    // ---- hung there, a foot after the other against the wall
    if (!pulls && !low && can_hang) {
        const double settle = (hangs ? 0.62 : 0.34) * w;
        for (int k = 0; k < 2; k++) {
            const double at = caught + (k == 1 ? 0.16 : 0.25) * w, to = hangs ? 99. : caught + settle + (0.12 + 0.30 * KN(1 - k)) * w;
            PUSH(m, p->holds[2 + k], edge_foot(e, k, SIDE_OF(k) * 0.13f * size, edge_hung(e, k), at, to));
            SAY("footstep", at, FEET(k));
        }
        // The arms take the weight, it swings in under them, and the legs push it off.
        KEY(p->hips, caught + 0.22 * w, 0.f, plane + 0.27f * size, hips - 0.020f * size);
        KEY(p->pelvis, caught + 0.10 * w, -6.f, 0.f, 0.f);
        KEY(p->chest, caught + 0.14 * w, -6.f, 0.f, 0.f);
        if (hangs) still(e, p, caught + settle, 0.f, 0.f); else KEY(p->pelvis, caught + 0.3 * w, 6.f, 0.f, 1.f);
        t = caught + settle - (hangs ? 0. : 0.06 * w);
    }
    if (hangs) {
        const double rests = t + 0.25 * w;
        end = *end_ = a->r->seconds.is ? a->r->seconds.v : rests;
        if (end < rests - 1e-6) { *why = rig_words(m, "climb(\"hang\") is there and hangs still after %.2f s: `seconds` from that on, not %.2f", rests, end); return false; }
        still(e, p, rests, 0.f, 0.f);
        // For as long as it is told it breathes, its weight going from arm to arm as in a loop.
        if (end > rests + 1.2 * w) { const double n = most(round((end - rests) / (4. * w)), 1.); for (size_t k = 0; k < place(n); k++) sways(e, p, rests + (double)k * (end - rests) / n, (end - rests) / n); }
        still(e, p, end, 0.f, 0.f);
        for (int k = 0; k < 2; k++) { PUSH(m, p->holds[k], edge_hand(e, k, SIDE_OF(k) * APART * size, on[k], 99.)); Clings *h = &p->holds[2 + k]; if (h->n) h->p[h->n - 1].to = 99.; }
        made_borne(m, o, caught, end, BORNE_HANDS);
        return true;
    }
    // ---- up: the back and the arms pull, the feet walk after
    double press = t + 0.52 * w;
    if (!low) {
        const double chest = t + 0.62 * w;
        if (can_hang) KEY(p->hips, t + 0.10 * w, 0.f, plane + 0.31f * size, hips - 0.025f * size);
        KEY(p->hips, chest, 0.015f * size, plane + 0.33f * size, top - 0.44f * size);
        KEY(p->pelvis, chest, 2.f, 4.f, -4.f);
        KEY(p->chest, chest, 6.f, -4.f, 4.f);
        KEY(p->head, chest - 0.1 * w, -24.f, 0.f, 0.f);
        KEY(p->head, chest + 0.2 * w, 10.f, 0.f, 0.f);
        for (int k = 0; k < 2; k++) { KEY(p->shoulder[k], chest, 2.f, 0.f); KEY(p->shoulder[k], chest + 0.35 * w, 12.f, 6.f); }
        // The right one steps up once more and from there onto the top; the left pushes until the chest is over.
        for (int i = 0; i < 2; i++) {
            const int k = 1 - i;
            const double from = t + (i ? 0.72 : 0.40) * w, to = t + (i ? 0.98 : 0.86) * w;
            // No nearer to the hips, as high as those are by then, than a short leg folds.
            const float high = mostf(hips, stand), by = high + (top - 0.44f * size - high) * (k == 1 ? 0.6f : 1.f);
            Cling h = edge_foot(e, k, SIDE_OF(k) * 0.17f * size, mostf(leastf(top - 0.44f * size - (i ? 0.752f : 0.797f) * d->leg, by - 0.50f * d->leg), 0.10f * size), from, to);
            h.out = v3(1.1f * SIDE_OF(k), -0.35f, 0.15f);
            h.loose = k == 0;
            h.near = 0.26 * w;
            h.past = k == 1 ? 0.10f * size : 0.f;
            h.over = v3((k == 1 ? -0.08f : 0.04f) * size, 0.16f * size, 0.f);
            PUSH(m, p->holds[2 + k], h);
            SAY("footstep", from, FEET(k));
        }
        // Over the edge, as pulling turns to pushing: one hand after the other.
        KEY(p->hips, chest + 0.34 * w, -0.01f * size, plane + 0.315f * size, top - 0.01f * size);
        KEY(p->pelvis, chest + 0.34 * w, 18.f, -3.f, 3.f);
        KEY(p->chest, chest + 0.30 * w, 16.f, 4.f, -3.f);
        for (int k = 0; k < 2; k++) {
            Cling h = edge_hand(e, k, SIDE_OF(k) * APART * size, on[k], chest + (0.02 + 0.18 * KN(k)) * w);
            h.over = v3(0.f, 0.02f * size, (can_hang ? 0.10f : 0.13f) * size);
            PUSH(m, p->holds[k], h);
        }
        on[0] = chest + 0.22 * w;
        on[1] = chest + 0.40 * w;
        press = chest + 0.72 * w;
    }
    // Off the floor together, one hangs behind and the other goes straight up onto it.
    if (low) for (int k = 0; k < 2; k++) {
        Clings *all = &p->holds[2 + k];
        if (!all->n) continue;
        Cling *h = &all->p[all->n - 1];
        h->loose = k == 0;
        h->near = 0.24 * w;
        h->to = t + (k == 0 ? 0.17 : 0.12) * w;
        if (k == 1) { h->past = 0.10f * size; h->over = v3(-0.05f * size, 0.12f * size, 0.f); h->out = v3(-0.8f, -0.6f, 0.4f); }
    }
    // ---- on straight arms, a foot up beside the hand
    const double up = press + 0.34 * w;
    KEY(p->hips, press - (low ? 0.10 : 0.) * w, -0.02f * size, plane + 0.21f * size, top + (low ? 0.20f : 0.14f) * size);
    KEY(p->pelvis, press, 36.f, -4.f, 6.f);
    KEY(p->chest, press, 24.f, 3.f, -3.f);
    KEY(p->head, press, 20.f, 0.f, 0.f);
    // Higher in boots, or the leg folds up more than it can.
    const float sole = mostf(started(s, 1).t.c[2] - 0.075f * size, 0.f);
    KEY(p->hips, up, -0.035f * size, plane + 0.10f * size, top + 0.42f * size + 1.5f * sole);
    KEY(p->pelvis, up, 46.f, -6.f, 6.f);
    KEY(p->chest, up, 28.f, 2.f, -4.f);
    for (int k = 0; k < 2; k++) { KEY(p->shoulder[k], press, -6.f, 4.f); KEY(p->shoulder[k], up, -2.f, 8.f); }
    // The one that does not come up yet hangs behind.
    KEY(p->leg[0], press - 0.10 * w, 26.f, 6.f, 6.f, 30.f, 30.f);
    KEY(p->leg[0], up, 40.f, 6.f, 6.f, 34.f, 34.f);
    float heel = -3.40282347e+38f;
    for (int k = 0; k < 2; k++) heel = mostf(heel, s->feet[1][k].at.c[1] + a->ends[k][1]);
    const float after = plane - 0.05f * size - heel;
    Trs there[2];
    for (int k = 0; k < 2; k++) {
        V3 x = s->feet[1][k].at;
        Foothold f = foothold_new(0., 1., v3(x.c[0], x.c[1] + after, top));
        f.yaw = s->feet[1][k].yaw;
        there[k] = foothold_flat(&f, d, k);
    }
    const double over = up + 0.62 * w;
    end = *end_ = over + 0.62 * w;
    PUSH(m, p->holds[3], cling_new(up, up + 0.16 * w, there[1], v3(-0.7f, -0.6f, 0.8f)));
    PUSH(m, p->holds[3], cling_new(up + 0.45 * w, end + 1., there[1], v3(-0.25f, -1.f, 0.f)));
    Cling last = cling_new(over, end + 1., there[0], v3(0.25f, -1.f, 0.f));
    last.near = 0.32 * w;
    last.over = v3(0.02f * size, 0.06f * size, 0.175f * size);
    PUSH(m, p->holds[2], last);
    SAY("footstep", up, FEET(1));
    SAY("footstep", over, FEET(0));
    for (int k = 0; k < 2; k++) {
        const double off = up + (k == 0 ? 0.14 : 0.10) * w;
        Cling h = edge_palm(e, k, on[k], off);
        h.near = low ? (0.34 - 0.10 * (double)clamp01f((top / size - 0.95f) / 0.3f)) * w : 0.34 * w;
        h.has_off = true;
        h.off = v3(SIDE_OF(k) * (k == 1 ? 0.20f : 0.10f) * size, 0.f, 0.12f * size);
        h.over = low ? v3(0.f, 0.18f * size, 0.27f * size) : v3(0.f, 0.f, 0.10f * size);
        PUSH(m, p->holds[k], h);
        // Out round the knee that is up there.
        KEY(p->arm[k], off + 0.12 * w, 36.f, k == 1 ? 52.f : 24.f, 0.80f, 26.f);
        KEY(p->arm[k], over, k == 0 ? -4.f : 14.f, 17.f, 0.93f, 14.f);
    }
    // ---- that leg lifts it
    KEY(p->hips, up + 0.28 * w, -0.055f * size, mid + after + 0.06f * size, top + 0.60f * size);
    KEY(p->hips, over - 0.02 * w, -0.04f * size, mid + after - 0.01f * size, top + stand * 0.975f);
    KEY(p->hips, over + 0.3 * w, 0.01f * size, mid + after - 0.01f * size, top + stand * 1.002f);
    KEY(p->hips, end, 0.f, mid + after, top + stand);
    KEY(p->pelvis, up + 0.34 * w, 34.f, 3.f, 4.f);
    KEY(p->chest, up + 0.38 * w, 22.f, 0.f, 0.f);
    KEY(p->head, up + 0.3 * w, 4.f, 0.f, 0.f);
    KEY(p->pelvis, over, 5.f, 3.f, -2.f);
    KEY(p->chest, over + 0.06 * w, 6.f, 0.f, 0.f);
    KEY(p->leg[0], up + 0.34 * w, 30.f, 13.f, 6.f, 96.f, 24.f);
    for (int k = 0; k < 2; k++) KEY(p->shoulder[k], over, 0.f, 0.f);
    ledge_quiet(m, p, end - 0.06 * w);
    made_borne(m, o, pulls ? 0. : low ? t + 0.12 * w : caught, up + 0.1 * w, BORNE_HANDS);
    KEY(p->root, press - 0.2 * w, 0.f, 0.f, 0.f);
    KEY(p->root, up + 0.3 * w, 0.f, 0.7f * after, top);
    KEY(p->root, over, 0.f, after, top);
    o->roam.has_stands = true;
    o->roam.stands = top;
    return true;
}
bool ledge_go(const Perch *s, const RRoam *r, Made *o, const char **why) {
    Mem *m = s->m;
    const Doll *d = s->d;
    const float size = d->size;
    const double w = d->slow;
    const bool hangs = r->how == ROAM_HOW_HANG, pulls = r->how == ROAM_HOW_PULL_UP, drops = r->how == ROAM_HOW_DROP, shimmies = r->how == ROAM_HOW_SHIMMY;
    const char *word = hangs ? "hang" : pulls ? "pull_up" : drops ? "drop" : shimmies ? "shimmy" : "mantle";
    if (s->looped && !(hangs || shimmies)) { *why = rig_words(m, "climb(\"%s\") is done once: clip(…) without loop=True", word); return false; }
    if (!s->looped && shimmies) { *why = "climb(\"shimmy\") goes round and round: clip(…, loop=True), and travel=True for the root to go with it"; return false; }
    const float top = (float)(r->high.is ? r->high.v : 2.35 * (double)size), stand = d->mid.c[2] * 0.985f;
    float shoulder = 1.4f * size;
    for (int k = 0; k < 2; k++) if (d->has_arm[k]) shoulder = mostf(shoulder, AT(d->rest, d->arms[k][0]).t.c[2]);
    shoulder -= d->mid.c[2];
    Brink e = {.s = s, .m = m, .top = top};
    Asked a = {.hangs = hangs, .pulls = pulls, .low = top < 1.32f * size, .stand = stand, .long_ = doll_long(d, 0), .shoulder = shoulder, .r = r};
    for (int k = 0; k < 2; k++) { e.hook[k] = clasp_hooked(s, k); e.flat[k] = clasp_flat(s, k, 48.f); }
    const float wrist = e.hook[0].is ? clasp_at(&e.hook[0], v3(0.f, 0.f, 0.f)).t.c[2] : -0.05f * size;
    // Its arms not quite straight, the shoulders drawn up to them.
    e.hips = top + wrist - 0.955f * a.long_ - shoulder - 0.025f * size;
    float toes = 0.f;
    for (int k = 0; k < 2; k++) {
        V3s at = sole_under(m, &d->soles[k], 9);
        a.ends[k][0] = 3.40282347e+38f;
        a.ends[k][1] = -3.40282347e+38f;
        for (size_t i = 0; i < at.n; i++) { a.ends[k][0] = leastf(a.ends[k][0], at.p[i].c[1]); a.ends[k][1] = mostf(a.ends[k][1], at.p[i].c[1]); }
        toes = mostf(toes, -(s->feet[0][k].at.c[1] + a.ends[k][0]));
    }
    // How far off the floor its shoulders must come to have hold of it.
    const float lift = top + wrist - (stand + shoulder + 0.05f * size + 0.97f * a.long_);
    // Where its arms would be all but straight it hops, as one does, and does not lie on the wall to have it.
    a.jump = a.low || pulls || drops || lift < -0.13f * size ? 0. : (double)mostf(lift, 0.035f * size);
    // Down for the jump as much as it needs, the arms back, from a step off the wall; a reach needs none.
    a.need = (float)least(a.jump / (0.5 * (double)size), 1.);
    e.plane = -(toes + (0.13f + (a.jump > 0. ? 0.10f + 0.10f * a.need : top > 1.32f * size ? 0.05f : 0.f)) * size);
    a.hung = e.hips - 0.843f * d->leg;
    const float most_ = top - lift + 0.52f * size, least_ = 0.55f * size;
    if ((hangs || pulls || shimmies || drops) && a.hung < 0.03f * size) { *why = rig_words(m, "climb(\"%s\"): from %.2f m it stands on the floor: `high` from %.2f m, or climb(\"mantle\", high=%.2f)", word, (double)top, (double)(top - a.hung + 0.03f * size), (double)top); return false; }
    if ((r->how == ROAM_HOW_MANTLE || (hangs && !s->looped)) && top > most_) { *why = rig_words(m, "climb(\"%s\"): %.2f m is higher than it can jump and take hold of, %.2f m: a ladder, or start under it hanging with climb(\"pull_up\")", word, (double)top, (double)most_); return false; }
    if (top < least_) { *why = rig_words(m, "climb(\"%s\"): %.2f m is a step, not a ledge: walk(over=…), or `high` from %.2f m", word, (double)top, (double)least_); return false; }
    Feat *p = &o->part;
    *p = FEAT(0.);
    p->calm = 0.08 * w;
    double end;
    if (s->looped && hangs) {
        // A breath and a half, the weight going from arm to arm.
        end = r->seconds.is ? r->seconds.v : 4. * w;
        p->round = true;
        for (int k = 0; k < 2; k++) { PUSH(m, p->holds[k], edge_hand(&e, k, SIDE_OF(k) * APART * size, 0., end)); PUSH(m, p->holds[2 + k], edge_foot(&e, k, SIDE_OF(k) * 0.13f * size, edge_hung(&e, k), 0., end)); }
        sways(&e, p, 0., end);
        made_borne(m, o, 0., end, BORNE_HANDS);
    } else if (shimmies) { if (!shimmy(&e, r, o, &end, why)) return false; }
    else if (drops) { if (!dropped(&e, stand, o, &end, why)) return false; }
    else if (!onto(&e, &a, o, &end, why)) return false;
    p->seconds = end;
    const float wide = (0.9f * size + (shimmies ? 3.f * 0.36f * size : 0.f)) * (r->wide.is ? (float)r->wide.v / (1.8f * size) : 1.f), low = top - 1.6f * size < 0.f || !s->looped ? 0.f : top - 2.2f * size;
    member_tell(m, &o->did, "climb", limb_said(word));
    member_tell(m, &o->did, "high", member_real32(m, top));
    // When each hand first has hold.
    Jsons on = {0};
    for (int k = 0; k < 2; k++) PUSH(m, on, member_real(m, made_cents(p->holds[k].n ? most(p->holds[k].p[0].from, 0.) : 0.)));
    member_tell(m, &o->did, "hands_at_s", (Json){.kind = JSON_LIST, .n = on.n, .list = on.p});
    made_thing(m, o, "ledge", roamed_block(m, v3(-wide, e.plane - 1.5f * size, low), v3(wide, e.plane, top)));
    if (s->looped) o->floor = FLOOR_NONE;
    o->has_edge = true;
    o->edge = v3(0.f, e.plane, top);
    o->roam.under = UNDER_SCENE;
    return true;
}

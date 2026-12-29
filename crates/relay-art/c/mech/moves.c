// How a robot moves: each clip worked out frame by frame from its own bones, feet first, and handed over as keys. What a machine does is
// quick, overshoots a little and is then still; what is heavy sags after each step. src/mech/moves.rs in C.
#include "mech/kit.h"

const MechAct mech_ACTS[4] = {{"idle", {"hover", "stand"}}, {"walk", {"fly", "run"}}, {"attack", {"fire", "strike"}}, {"shut_down", {"shutdown", "power_down", "off"}}};
const char *mech_act(const char *word) {
    for (int i = 0; i < 4; i++) {
        if (!strcmp(mech_ACTS[i].name, word)) return mech_ACTS[i].name;
        for (int k = 0; k < 3; k++) if (mech_ACTS[i].also[k] && !strcmp(mech_ACTS[i].also[k], word)) return mech_ACTS[i].name;
    }
    return NULL;
}

static const V3 EAST = {{1.f, 0.f, 0.f}}, NORTH = {{0.f, 0.f, 1.f}};
/// 0 before `a`, 1 after `b`, smooth between.
static float go(float t, float a, float b) { float x = withinf((t - a) / (b - a), 0.f, 1.f); return x * x * (3.f - 2.f * x); }
/// The same as a servo does it: fast, a little past, and back.
static float snap(float t, float a, float b) { float x = (t - a) / (b - a); return x <= 0.f ? 0.f : 1.f - expf(-5.2f * x) * (cosf(x * 6.f) + 0.45f * sinf(x * 6.f)); }
/// Up at `a`, gone some time after: a jolt.
static float kick(float t, float a, float fade) { if (t < a) return 0.f; float x = (t - a) / fade; return leastf(x * 9.f, 1.f) * expf(-3.4f * x); }
/// There from `a` to `b`, `e` long at each end.
static float hold(float t, float a, float b, float e) { return go(t, a - e, a) * (1.f - go(t, b, b + e)); }
/// Two waves that go round whole in the loop, neither with the other.
static float wave(float u, float a, float b, float s) { return 0.65f * sinf((u * a + s) * FTAU) + 0.35f * sinf((u * b + s * 1.7f) * FTAU); }
static float fractf(float x) { return x - truncf(x); }
static bool ends(const char *s, const char *with) { size_t n = strlen(s), k = strlen(with); return n >= k && !strcmp(s + n - k, with); }
static bool starts(const char *s, const char *with) { return !strncmp(s, with, strlen(with)); }

// ---- a pose: each bone's own turn, and how far it is moved, about its parent
// row: where a bone of a name is, one more than its place, 0 for none; `slots` of them, a power of two.
typedef struct { const MechBones *bones; const size_t *up; uint32_t *row; size_t slots; } Bones;
typedef struct { Mem *m; const Bones *rig; Quat *r; V3 *t; } Body;
typedef struct { Quat a; V3 b; } Own;
typedef struct { V3 c[3]; } Frame;
/// Which bone; the last of a name.
static size_t slot_of(const Bones *r, const char *n) {
    uint32_t h = 2166136261u;
    for (const char *c = n; *c; c++) h = (h ^ (uint8_t)*c) * 16777619u;
    size_t i = (h ^ h >> 15) & (r->slots - 1);
    while (r->row[i] && strcmp(r->bones->p[r->row[i] - 1].name, n) != 0) i = (i + 1) & (r->slots - 1);
    return i;
}
static size_t named(const Bones *r, const char *n) { uint32_t at = r->row[slot_of(r, n)]; return at ? at - 1 : NO_BONE; }
static Bones bones_of(Mem *m, const MechBones *b) {
    Bones r = {.bones = b, .slots = 16}; size_t cap = 0;
    while (r.slots < b->n * 2) r.slots *= 2;
    r.row = mem_grow(m, NULL, &cap, r.slots, sizeof *r.row);
    // Of two of one name the last.
    for (size_t i = 0; i < b->n; i++) r.row[slot_of(&r, b->p[i].name)] = (uint32_t)i + 1;
    return r;
}
static size_t bone_of(const Bones *r, const char *n) { size_t j = named(r, n); if (j == NO_BONE) give_up("a robot's clip: no such bone"); return j; }
static V3 rest_of(const Bones *r, const char *n) { return r->bones->p[bone_of(r, n)].at; }
static bool has(const Body *p, const char *n) { return named(p->rig, n) != NO_BONE; }
static Quat eulers(V3 d) { return quat_euler((D3){{(double)X(d), (double)Y(d), (double)Z(d)}}); }
static void twisted(Body *p, const char *n, V3 degrees) { size_t j = named(p->rig, n); if (j != NO_BONE) p->r[j] = quat_norm(quat_mul(eulers(degrees), p->r[j])); }
static void shifted(Body *p, const char *n, V3 by) { size_t j = named(p->rig, n); if (j != NO_BONE) p->t[j] = add(p->t[j], by); }
static Own own_of(const Body *p, size_t j) {
    V3 at = p->rig->bones->p[j].at; size_t up = p->rig->up[j];
    if (up == NO_BONE) return (Own){p->r[j], add(at, p->t[j])};
    Own o = own_of(p, up);
    return (Own){quat_norm(quat_mul(o.a, p->r[j])), add(o.b, quat_turn(o.a, add(sub(at, p->rig->bones->p[up].at), p->t[j])))};
}
static V3 stands(const Body *p, const char *n) { return own_of(p, bone_of(p->rig, n)).b; }
static Quat turned_as(const Body *p, const char *n) { return own_of(p, bone_of(p->rig, n)).a; }
/// Turns a bone so that in the model it stands as `q` says.
static void stand(Body *p, const char *n, Quat q) { size_t j = bone_of(p->rig, n), up = p->rig->up[j]; p->r[j] = quat_norm(quat_mul(quat_inv(up == NO_BONE ? STILL : own_of(p, up).a), q)); }

/// A turn from three ways at rest to where they are now: the first exactly, the second as near as it can be.
static Frame frame(V3 a, V3 b) { a = unit(a); V3 c = unit(cross(a, b)); return (Frame){{a, cross(c, a), c}}; }
static Quat from_to(Frame rest, Frame now) {
    // now * rest^T, as a matrix by rows.
    float m[3][3];
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) m[r][c] = now.c[0].c[r] * rest.c[0].c[c] + now.c[1].c[r] * rest.c[1].c[c] + now.c[2].c[r] * rest.c[2].c[c];
    float t = m[0][0] + m[1][1] + m[2][2], s; Quat q;
    if (t > 0.f) { s = sqrtf(t + 1.f) * 2.f; q = (Quat){{(m[2][1] - m[1][2]) / s, (m[0][2] - m[2][0]) / s, (m[1][0] - m[0][1]) / s, s / 4.f}}; }
    else if (m[0][0] > m[1][1] && m[0][0] > m[2][2]) { s = sqrtf(1.f + m[0][0] - m[1][1] - m[2][2]) * 2.f; q = (Quat){{s / 4.f, (m[0][1] + m[1][0]) / s, (m[0][2] + m[2][0]) / s, (m[2][1] - m[1][2]) / s}}; }
    else if (m[1][1] > m[2][2]) { s = sqrtf(1.f + m[1][1] - m[0][0] - m[2][2]) * 2.f; q = (Quat){{(m[0][1] + m[1][0]) / s, s / 4.f, (m[1][2] + m[2][1]) / s, (m[0][2] - m[2][0]) / s}}; }
    else { s = sqrtf(1.f + m[2][2] - m[0][0] - m[1][1]) * 2.f; q = (Quat){{(m[0][2] + m[2][0]) / s, (m[1][2] + m[2][1]) / s, s / 4.f, (m[1][0] - m[0][1]) / s}}; }
    return quat_norm(q);
}
/// The middle joint of two bones of `a` and `b` long between `p` and `q`, out to the side `pole` is on; and how far they come.
static V3 bend(V3 p, V3 *q, float a, float b, V3 pole) {
    V3 d = sub(*q, p); float far = mostf(len(d), 1e-6f);
    // Never quite straight, and never folded past itself.
    float l = withinf(far, fabsf(a - b) * 1.02f + 1e-5f, (a + b) * 0.9985f); V3 w = mul(d, 1.f / far);
    *q = add(p, mul(w, l));
    float x = (a * a - b * b + l * l) / (2.f * l), h = sqrtf(mostf(a * a - x * x, 0.f)); V3 side = sub(pole, p), out = unit(sub(side, mul(w, dot(side, w))));
    return add(p, add(mul(w, x), mul(out, h)));
}
/// Two bones led so that the third is at `to`, bent toward `pole`; `hinge` is across them at rest.
static void limb(Body *p, const char *const n[3], V3 to, V3 pole, V3 hinge) {
    V3 ra = rest_of(p->rig, n[0]), rb = rest_of(p->rig, n[1]), rc = rest_of(p->rig, n[2]), at = stands(p, n[0]), e = to, k = bend(at, &e, len(sub(rb, ra)), len(sub(rc, rb)), pole);
    V3 across = unit(cross(sub(e, at), sub(pole, at)));
    // Which way round the hinge was at rest.
    V3 was = unit(cross(sub(rc, ra), sub(rb, ra))); float s = dot(was, hinge) < 0.f ? -1.f : 1.f;
    stand(p, n[0], from_to(frame(sub(rb, ra), hinge), frame(sub(k, at), mul(across, s))));
    stand(p, n[1], from_to(frame(sub(rc, rb), hinge), frame(sub(e, k), mul(across, s))));
}

/// `k`: times its usual size.
typedef struct { float k, much, speed, cycle; uint32_t legs; } Ctx;
/// Its lights drawn in behind what they shine through, each its own way: `off` 0 as they are, 1 out.
static void dark(Body *p, float off) { const MechBones *b = p->rig->bones; for (size_t i = 0; i < b->n; i++) { V3 s = b->p[i].sink; if (X(s) != 0.f || Y(s) != 0.f || Z(s) != 0.f) p->t[i] = add(p->t[i], mul(s, off)); } }

// ---- on two legs, or on many: where a foot is
/// A foot in its round: how far along its way (1 before, -1 behind), how high (0 to 1), whether it bears, and how far through its stand or
/// its swing it is. `duty`: the share of the round it stands.
typedef struct { float along, high; bool stands; float t; } Tread;
static Tread step(float phase, float duty) {
    float p = euclid(phase, 1.f);
    if (p < duty) { float t = p / duty; return (Tread){1.f - 2.f * t, 0.f, true, t}; }
    float t = (p - duty) / (1.f - duty);
    // It leaves and lands with the ground's own speed under it, so it neither drags nor stamps along.
    float v = -2.f * (1.f - duty) / duty, t2 = t * t, t3 = t * t * t;
    float along = -(2.f * t3 - 3.f * t2 + 1.f) + (t3 - 2.f * t2 + t) * v + (-2.f * t3 + 3.f * t2) + (t3 - t2) * v;
    return (Tread){along, powf(mostf(sinf(FPI * powf(t, 0.85f)), 0.f), 0.9f), false, t};
}
/// Where a foot of heel and ball is when tipped: its toes up about the heel, its heel up about the ball.
static V3 tipped(V3 ankle, V3 heel, V3 ball, float degrees) { V3 about = degrees < 0.f ? heel : ball; return add(about, quat_turn(quat_axis(EAST, rad(degrees)), sub(ankle, about))); }
typedef struct { V3 a; float b; } Put;
typedef struct { V3 hips, lean; Put feet[2]; } Two;
typedef struct { const char *a; V3 b; float c; } Foot;
LIST(Foot, Feet);
/// Each leg of a spider, left and right of each pair.
#define LEGS(i, s, d) for (size_t i = 1; i <= legs; i++) FOR(float, d, 1.f, -1.f) for (const char *s = d##_i ? "r" : "l", *d##_s = s; d##_s; d##_s = NULL)

/// When a drone's guns fire, one after the other, as shares of the clip.
static const float SHOTS[6] = {0.335f, 0.390f, 0.445f, 0.500f, 0.555f, 0.610f};
/// When a walker's cannon fires; when its first rocket goes and how long after it each of the next.
static const float CANNON[2] = {0.445f, 0.570f};
static const V2 ROCKETS = {{0.755f, 0.011f}};

static void drone(Body *p, const char *what, float u, const Ctx *c) {
    Mem *m = p->m;
    float k = c->k;
    Words sides = THE(Words, "front_l", "front_r", "rear_l", "rear_r");
    // How far up it is, how fast its fans go round (whole turns in a loop), how far its legs are folded.
    float up = 0.85f * k;
#define WHOLE_(per_b) roundf(per_b * c->cycle)
    float high = up;
    float spun = u * WHOLE_(7.f);
    float fold = 1.f;
    V3 lean;
    if (!strcmp(what, "idle")) {
        float x = wave(u, 1.f, 2.f, 0.6f);
        float y = wave(u, 1.f, 3.f, 0.1f);
        lean = v3(1.8f * wave(u, 1.f, 2.f, 0.f), 2.4f * wave(u, 1.f, 3.f, 0.4f), 2.6f * wave(u, 1.f, 2.f, 0.7f));
        high += 0.026f * k * wave(u, 1.f, 2.f, 0.2f);
        shifted(p, "hull", v3(0.020f * k * x, 0.016f * k * y, 0.f));
        // Each fan leans for itself, against the way it drifts.
        EACH(KitName, s, sides) {
            float o = (float)s_i * 0.21f;
            twisted(p, rig_words(m, "duct_%s", s), v3(6.5f * c->much * (0.6f * wave(u, 2.f, 5.f, o) - 0.6f * y), 4.0f * c->much * (0.5f * wave(u, 3.f, 4.f, o + 0.3f) - 0.6f * x), 0.f));
        }
        // It looks: to one side, to the other, down and back.
        float look = snap(u, 0.12f, 0.20f) - snap(u, 0.38f, 0.47f) * 1.9f + snap(u, 0.68f, 0.77f) * 0.9f;
        twisted(p, "gimbal", v3(0.f, 0.f, 34.f * look * c->much));
        twisted(p, "eye", v3(-14.f * hold(u, 0.20f, 0.36f, 0.05f) + 10.f * hold(u, 0.50f, 0.64f, 0.05f), 0.f, 0.f));
    } else if (!strcmp(what, "walk")) {
        float w = withinf(c->speed / (5.f * sqrtf(k)), 0.f, 1.6f) * c->much;
        // It surges and settles, and swings from side to side; the fans lean first and the hull after them.
#define A_(s_c) sinf((u - s_c) * FTAU)
#define B_(s_d) cosf((u - s_d) * FTAU)
        lean = v3((12.f + 6.0f * A_(0.10f)) * w, 7.0f * B_(0.12f) * leastf(w, 1.f), 3.5f * B_(0.20f) * leastf(w, 1.f));
        high += k * (0.030f * B_(0.30f) + 0.008f * wave(u, 2.f, 3.f, 0.1f));
        shifted(p, "hull", v3(0.055f * k * A_(0.12f) * leastf(w, 1.f), -0.050f * k * A_(0.22f) * leastf(w, 1.f), 0.f));
        EACH(KitName, s, sides) {
            float o = (float)s_i * 0.17f;
            twisted(p, rig_words(m, "duct_%s", s), v3((15.f + 11.f * A_(-0.06f)) * w + 1.5f * wave(u, 3.f, 4.f, o), 7.0f * B_(-0.04f) * leastf(w, 1.f), 0.f));
        }
        twisted(p, "eye", v3(-(11.f + 5.0f * A_(0.12f)) * w, 0.f, 0.f));
        twisted(p, "gimbal", v3(0.f, 0.f, -4.0f * B_(0.20f) * leastf(w, 1.f) + 4.f * wave(u, 1.f, 2.f, 0.5f)));
        FOR(KitName, s, "l", "r") {
            twisted(p, rig_words(m, "aerial_%s", s), v3(-14.f * w - 5.f * wave(u, 3.f, 4.f, 0.2f), 0.f, 0.f));
        }
    } else if (!strcmp(what, "attack")) {
        float m_ = c->much;
        // It pulls up and lets its guns down, drops its nose and dives in firing one after the other, and breaks away.
        float up2 = hold(u, 0.13f, 0.17f, 0.09f);
        float on = go(u, 0.20f, 0.31f) * (1.f - go(u, 0.66f, 0.74f));
        float off = hold(u, 0.76f, 0.79f, 0.09f);
        float guns = go(u, 0.05f, 0.17f) * (1.f - go(u, 0.84f, 0.95f));
        float far = go(u, 0.20f, 0.62f) * (1.f - go(u, 0.66f, 0.96f));
        lean = v3((-13.f * up2 + 21.f * on - 17.f * off) * m_, 5.f * off * m_, -7.f * off * m_);
        shifted(p, "hull", v3(0.f, k * (0.07f * up2 - 0.20f * far * m_), k * (0.055f * up2 - 0.085f * on * m_ + 0.050f * off)));
        EACH(KitName, s, sides) {
            float front = s_i < 2 ? 1.f : -1.f;
            twisted(p, rig_words(m, "duct_%s", s), v3((-15.f * hold(u, 0.09f, 0.13f, 0.07f) + 17.f * hold(u, 0.19f, 0.40f, 0.07f) - 21.f * hold(u, 0.69f, 0.76f, 0.06f)) * m_ + front * 1.5f * wave(u, 5.f, 7.f, 0.1f * (float)s_i), 0.f, 0.f));
        }
        twisted(p, "gimbal", v3(0.f, 0.f, -26.f * (go(u, 0.02f, 0.10f) - go(u, 0.14f, 0.22f))));
        twisted(p, "eye", v3(-13.f * on * m_, 0.f, 0.f));
        FOR(KitName, s, "l", "r") {
            shifted(p, rig_words(m, "gun_%s", s), v3(0.f, 0.f, -0.026f * k * guns));
            twisted(p, rig_words(m, "gun_%s", s), v3(-(7.f * on) * m_, 0.f, 0.f));
        }
        for (size_t s_i = 0; s_i < COUNT(SHOTS); s_i++) {
            float s = SHOTS[s_i];
            const char *side = s_i % 2 == 0 ? "l" : "r"; float d = s_i % 2 == 0 ? 1.f : -1.f;
            float j = kick(u, s, 0.060f);
            shifted(p, rig_words(m, "barrel_%s", side), v3(0.f, 0.046f * k * j, 0.f));
            shifted(p, rig_words(m, "gun_%s", side), v3(0.f, 0.010f * k * j, 0.f));
            float b = kick(u, s, 0.085f) * m_;
            lean = add(lean, v3(-4.5f * b, 0.f, -3.8f * d * b));
            shifted(p, "hull", v3(0.f, 0.030f * k * b, 0.010f * k * b));
        }
    } else {
        // Down, legs out, a dip on them as they give, the fans run out, the eye sinks.
        fold = 1.f - go(u, 0.06f, 0.30f);
        float down = go(u, 0.10f, 0.52f);
        float dip = 0.026f * kick(u, 0.505f, 0.17f) - 0.006f * kick(u, 0.63f, 0.10f) + 0.006f * go(u, 0.52f, 0.72f);
        high = up * (1.f - down) - k * dip;
        // So far out that their feet stay on the floor as the hull comes down on them.
#define SINK_(d_e) (0.062f * sinf(rad(d_e)) + 0.150f * (1.f - cosf(rad(d_e))))
        float a = 0.f;
        float b = 40.f;
        for (size_t i5 = 0; i5 < 16; i5++) {
            float h = (a + b) / 2.f;
            if (SINK_(h) < mostf(dip, 0.f)) {
                a = h;
            } else {
                b = h;
            }
        }
        fold += a / 74.f;
        lean = v3(2.5f * hold(u, 0.12f, 0.44f, 0.08f) + 1.6f * kick(u, 0.51f, 0.14f), 1.5f * wave(u, 2.f, 3.f, 0.f) * (1.f - down), 0.f);
        // They go round fully to 0.52 and are still at 0.92: the turns add up as the speed falls away.
        float full = 7.f * c->cycle;
        float e = withinf((u - 0.52f) / 0.40f, 0.f, 1.f);
        spun = full * (leastf(u, 0.52f) + 0.40f * (e - e * e + e * e * e / 3.f));
        EACH(KitName, s, sides) {
            float late = 0.025f * (float)s_i;
            twisted(p, rig_words(m, "duct_%s", s), v3((s_i < 2 ? 8.f : -6.f) * snap(u, 0.72f + late, 0.88f + late), (ends(s, "l") ? 11.f : -11.f) * snap(u, 0.70f + late, 0.86f + late), 0.f));
        }
        twisted(p, "eye", v3(58.f * snap(u, 0.66f, 0.82f), 0.f, 0.f));
        FOR(KitName, s, "l", "r") {
            twisted(p, rig_words(m, "aerial_%s", s), v3(-34.f * snap(u, 0.72f, 0.88f), 0.f, 0.f));
        }
        dark(p, go(u, 0.60f, 0.63f) * 0.5f + go(u, 0.66f, 0.69f) * 0.5f);
    }
    // The light over an eye sits in its barrel, which looks along -Y.
    shifted(p, "hull", v3(0.f, 0.f, high));
    twisted(p, "hull", lean);
    EACH(KitName, s, sides) {
        float way = s_i % 3 == 0 ? 1.f : -1.f;
        twisted(p, rig_words(m, "rotor_%s", s), v3(0.f, 0.f, way * (euclid(spun, 1.f)) * 360.f));
        float side = ends(s, "l") ? 1.f : -1.f;
        float end = starts(s, "front") ? -1.f : 1.f;
        twisted(p, rig_words(m, "gear_%s", s), v3(-end * 12.f * fold, -side * 74.f * fold, 0.f));
    }
#undef WHOLE_
#undef A_
#undef B_
#undef SINK_
}

// ------------------------------------------------------------------ the spider
static void spider(Body *p, const char *what, float u, const Ctx *c) {
    Mem *m = p->m;
    float k = c->k;
    size_t legs = chassis_ways(c->legs).n;
    V3 body;
    V3 lean;
    Feet feet = {0};
    if (!strcmp(what, "idle")) {
        // It breathes through its knees, and leans over one pair and then the other.
        float rise = sinf(u * FTAU);
        body = v3(0.022f * k * wave(u, 1.f, 2.f, 0.3f), 0.012f * k * wave(u, 1.f, 3.f, 0.f), k * (0.026f * rise + 0.006f * wave(u, 3.f, 4.f, 0.f)));
        lean = v3(1.8f * wave(u, 1.f, 2.f, 0.1f), 2.4f * wave(u, 1.f, 2.f, 0.5f), 2.2f * wave(u, 1.f, 2.f, 0.8f));
        float look = snap(u, 0.10f, 0.16f) - 1.8f * snap(u, 0.34f, 0.42f) + 0.8f * snap(u, 0.62f, 0.70f);
        twisted(p, "head", v3(6.f * wave(u, 1.f, 2.f, 0.2f), 0.f, 19.f * look * c->much));
        FOR(KitName, s, "l", "r") {
            float d = !strcmp(s, "l") ? 1.f : -1.f;
            float m_ = hold(u, 0.18f, 0.20f, 0.02f) + hold(u, 0.24f, 0.26f, 0.02f) + 0.7f * hold(u, 0.72f, 0.74f, 0.03f);
            twisted(p, rig_words(m, "jaw_%s", s), v3(0.f, 0.f, d * 24.f * m_));
        }
        twisted(p, "abdomen", v3(4.5f * sinf((u - 0.10f) * FTAU) + 1.2f * wave(u, 2.f, 3.f, 0.25f), 0.f, 7.5f * sinf((u - 0.18f) * FTAU)));
        // A forefoot drums on the ground; a hind one is lifted and set down where it was.
        LEGS(i, s, d) {
            float h = i == 1 && d > 0.f ? 1.0f * hold(u, 0.46f, 0.475f, 0.030f) + 0.8f * hold(u, 0.545f, 0.555f, 0.022f) + 0.8f * hold(u, 0.610f, 0.620f, 0.022f) : i + 1 == legs && d < 0.f ? hold(u, 0.80f, 0.84f, 0.04f) : 0.f;
            PUSH(m, feet, ((Foot){rig_words(m, "%zu_%s", i, s), v3(0.f, -0.05f * k * h, 0.150f * k * h), i == 1 ? -10.f * h : 0.f}));
        }
    } else if (!strcmp(what, "walk")) {
        float duty = 0.60f;
        float half = c->speed * c->cycle * duty / 2.f;
        float lift = 0.175f * k * c->much;
        LEGS(i, s, d) {
            float off = ((i + (d < 0.f)) % 2 == 0 ? 0.f : 0.5f) + 0.045f * (float)i;
            Tread st = step(u + off, duty);
            // Up and over, and straight down at the end of it.
            float high = st.stands ? 0.f : powf(mostf(sinf(FPI * powf(st.t, 1.22f)), 0.f), 0.72f);
            PUSH(m, feet, ((Foot){rig_words(m, "%zu_%s", i, s), v3(0.f, -half * st.along, lift * high), st.stands ? 0.f : 20.f * sinf(FPI * st.t)}));
        }
        // Down as each half of them takes the weight, and over to that side.
        float w = u * FTAU;
        body = v3(0.022f * k * sinf(w - 0.5f), 0.008f * k * sinf(2.f * w), k * (0.017f * cosf(2.f * w - 0.9f) - 0.012f * kick(fractf(u * 2.f) / 2.f, 0.02f, 0.10f)));
        lean = v3(2.4f * sinf(2.f * w + 0.6f), 4.4f * sinf(w + 0.4f), 3.0f * cosf(w));
        twisted(p, "abdomen", v3(5.0f * sinf(2.f * w - 0.8f), 0.f, -8.0f * cosf(w - 0.7f)));
        twisted(p, "head", v3(-2.0f * sinf(2.f * w + 0.2f), -2.6f * sinf(w + 0.4f), -3.4f * cosf(w)));
    } else if (!strcmp(what, "attack")) {
        // It rears on its hind legs, forelegs up and jaws wide, holds, and is on its prey at once.
        float rear = go(u, 0.05f, 0.25f) * (1.f - go(u, 0.345f, 0.415f));
        float hit = go(u, 0.350f, 0.415f) * (1.f - go(u, 0.60f, 0.86f));
        float jolt = kick(u, 0.415f, 0.16f);
        float m_ = c->much;
        body = v3(0.012f * k * wave(u, 5.f, 7.f, 0.f) * rear, k * (0.13f * rear - 0.36f * hit * m_), k * (0.17f * rear - 0.15f * hit * m_ + 0.03f * jolt));
        lean = v3(-29.f * rear * m_ + 11.f * hit * m_ - 4.f * jolt, 0.f, 0.f);
        twisted(p, "head", v3(13.f * rear - 13.f * hit + 7.f * jolt, 0.f, 2.5f * wave(u, 6.f, 9.f, 0.3f) * rear));
        // Wide till it is there, then shut at once, and once more.
        float open = go(u, 0.10f, 0.22f) * (1.f - go(u, 0.392f, 0.462f)) + 0.75f * hold(u, 0.530f, 0.540f, 0.060f);
        typedef struct { const char *a; float b; } Row1;
        FOR(Row1, of1, {"l", 1.f}, {"r", -1.f}) {
            const char *s = of1.a;
            float d = of1.b;
            twisted(p, rig_words(m, "jaw_%s", s), v3(0.f, 0.f, d * (50.f * open - 15.f * go(u, 0.392f, 0.462f) * (1.f - go(u, 0.62f, 0.80f)) * (1.f - hold(u, 0.530f, 0.540f, 0.060f)))));
        }
        twisted(p, "abdomen", v3(15.f * rear * m_ + 13.f * hit * m_ - 6.f * jolt, 0.f, 0.f));
        LEGS(i, s, d) {
#define F_(x_c) v3(X(x_c) * d * k, Y(x_c) * k, Z(x_c) * k)
            V3 by = i == 1 ? ({ /* Drawn in over its knees, and thrown out ahead from there. */ V3 up = F_(v3(-0.24f, 0.30f, 0.56f + 0.035f * wave(u, 4.f, 6.f, 0.25f * d))); V3 stab = F_(v3(-0.22f, -0.46f, 0.f)); float back = go(u, 0.66f, 0.84f); add(add(mul(up, rear * leastf(m_, 1.2f)), mul(stab, go(u, 0.34f, 0.40f) * (1.f - back))), v3(0.f, 0.f, 0.12f * k * mostf(sinf(FPI * back), 0.f))); }) : i == 2 && legs == 4 ? ({ V3 up = F_(v3(0.10f, -0.12f, 0.30f)); float back = go(u, 0.70f, 0.88f); add(add(mul(up, rear * leastf(m_, 1.2f)), mul(F_(v3(0.02f, -0.22f, 0.f)), go(u, 0.35f, 0.41f) * (1.f - back))), v3(0.f, 0.f, 0.10f * k * mostf(sinf(FPI * back), 0.f))); }) : v3(0.f, 0.f, 0.f);
            PUSH(m, feet, ((Foot){rig_words(m, "%zu_%s", i, s), by, i == 1 ? -26.f * rear : 0.f}));
        }
    } else {
        // Power goes: a shudder, the body sinks between its legs to the floor, bounces, and its back comes down last.
        float sink = go(u, 0.16f, 0.50f);
        float b = 0.030f * kick(u, 0.505f, 0.16f) - 0.008f * kick(u, 0.62f, 0.10f);
        float shake = hold(u, 0.05f, 0.12f, 0.03f) * wave(u, 26.f, 41.f, 0.f);
        body = v3(0.006f * k * shake, 0.f, k * (-0.428f * sink + b));
        lean = v3(2.0f * go(u, 0.44f, 0.56f) - 1.5f * hold(u, 0.24f, 0.38f, 0.08f), 3.0f * hold(u, 0.20f, 0.40f, 0.08f), 1.2f * shake);
        // Its back is held up a while longer, and drops; then its head, and one leg slides away from under it.
        float drop = go(u, 0.690f, 0.735f);
        twisted(p, "abdomen", v3(11.f * sink * (1.f - drop) - 3.5f * drop + 3.2f * kick(u, 0.735f, 0.08f), 0.f, 0.f));
        X(lean) += 1.2f * kick(u, 0.735f, 0.09f);
        twisted(p, "head", v3(-0.8f * sink * (1.f - go(u, 0.78f, 0.83f)) - 3.f * go(u, 0.78f, 0.83f) - 2.f * kick(u, 0.83f, 0.07f), 0.f, 5.f * snap(u, 0.79f, 0.90f)));
        typedef struct { const char *a; float b; } Row2;
        FOR(Row2, of3, {"l", 1.f}, {"r", -1.f}) {
            const char *s = of3.a;
            float d = of3.b;
            twisted(p, rig_words(m, "jaw_%s", s), v3(-34.f * go(u, 0.24f, 0.46f), 0.f, d * 24.f * snap(u, 0.56f, 0.72f)));
        }
        dark(p, go(u, 0.10f, 0.13f) * 0.5f + go(u, 0.20f, 0.23f) * 0.5f);
        float slid = go(u, 0.83f, 0.92f);
        LEGS(i, s, d) {
            float w = rad(chassis_ways(c->legs).p[i - 1]);
            float far = i == 2 && d < 0.f ? 0.115f * k * slid : 0.f;
            // It gives, jerks up and comes down further out.
            float up = far > 0.f ? 0.045f * k * sqrtf(mostf(sinf(FPI * slid), 0.f)) : 0.f;
            PUSH(m, feet, ((Foot){rig_words(m, "%zu_%s", i, s), v3(d * sinf(w) * far, -cosf(w) * far, up), 0.f}));
        }
    }
    shifted(p, "hull", body);
    twisted(p, "hull", lean);
    EACH(Foot, of4, feet) {
        const char *n = of4.a;
        V3 by = of4.b;
        float tip = of4.c;
        const char *cx = rig_words(m, "coxa_%s", n), *fe = rig_words(m, "femur_%s", n), *ti = rig_words(m, "tibia_%s", n), *fo = rig_words(m, "foot_%s", n);
        V3 rc = rest_of(p->rig, cx);
        V3 rf = rest_of(p->rig, fe);
        V3 ra = rest_of(p->rig, fo);
        V3 to = add(ra, by);
        // The hip turns toward the foot, about the body's own upright.
        Own of5 = own_of(p, bone_of(p->rig, cx));
        Quat q = of5.a;
        V3 o = of5.b;
        Quat q2 = quat_mul(q, quat_inv(p->r[bone_of(p->rig, cx)]));
        V3 d = quat_turn(quat_inv(q2), sub(to, o));
        V3 e = sub(rf, rc);
        twisted(p, cx, v3(0.f, 0.f, deg(atan2f(sinf(atan2f(Y(d), X(d)) - atan2f(Y(e), X(e))), cosf(atan2f(Y(d), X(d)) - atan2f(Y(e), X(e)))))));
        V3 f = stands(p, fe);
        V3 hinge = unit(cross(NORTH, v3(X(e), Y(e), 0.f)));
        limb(p, (const char *const[3]){fe, ti, fo}, to, add(f, v3(0.f, 0.f, 10.f * k)), hinge);
        // The foot stands as it stood, but for how it is tipped as it swings; it turns with its leg.
        V3 out = unit(v3(X(ra) - X(rc), Y(ra) - Y(rc), 0.f));
        stand(p, fo, quat_axis(cross(NORTH, out), rad(tip)));
    }
#undef F_
}

static void android(Body *p, const char *what, float u, const Ctx *c) {
    Mem *m = p->m;
    float k = c->k * (1.9f / 1.8f);
    Two b = {.hips = v3(0.f, 0.f, -0.012f * k)};
    // Each arm: where its hand is from the shoulder, and how the hand is turned.
#define REST_(d_b) v3(d_b * 0.125f, -0.035f, -0.505f)
    V3 hands[2] = {REST_(1.f), REST_(-1.f)};
    float fists[2] = {0.25f, 0.25f};
    V3 elbows[2] = {v3(0.55f, 0.75f, -0.3f), v3(-0.55f, 0.75f, -0.3f)};
    // Of its right hand, each finger's own share; and how far its arms hang straight down whatever its back does.
    float ripple[4] = {0};
    float hang = 0.f;
    V3 back;
    V3 head;
    if (!strcmp(what, "idle")) {
        // It stands on one leg, then on the other: over it, that hip up, the shoulders the other way.
        float on = -1.f + 2.f * (go(u, 0.32f, 0.43f) - go(u, 0.86f, 0.98f));
        float breath = sinf(u * 2.f * FTAU);
        b.feet[0] = ((Put){v3(0.034f * k, -0.055f * k, 0.f), 0.f});
        b.feet[1] = ((Put){v3(-0.030f * k, 0.045f * k, 0.f), 0.f});
        b.hips = v3(0.064f * k * on, k * (-0.006f + 0.006f * wave(u, 1.f, 3.f, 0.4f)), k * (-0.030f - 0.010f * (1.f - on * on) + 0.003f * breath));
        b.lean = v3(0.6f * breath, -6.4f * on, 5.0f * on);
        back = v3(1.8f + 1.8f * breath, 9.0f * on, -5.0f * on);
        float look = snap(u, 0.06f, 0.11f) - snap(u, 0.24f, 0.30f);
        // It tries a hand: up before it, one finger after another, shut, and down; it watches it all the while.
        float t = hold(u, 0.53f, 0.76f, 0.06f);
        head = v3(23.f * t + 1.2f * breath, -2.0f * on, 27.f * look * c->much - 25.f * t);
        hands[1] = add(hands[1], mul(v3(0.060f, -0.265f, 0.270f), t));
        elbows[1] = v3(-0.75f, 0.55f, -0.5f);
        for (size_t i = 0; i < 4; i++) { float o = 0.013f * (float)i; ripple[i] = t * (0.70f * hold(u, 0.590f + o, 0.600f + o, 0.028f) + 0.72f * hold(u, 0.705f, 0.720f, 0.030f)); }
        fists[1] = 0.25f - 0.10f * t;
        hands[0] = add(hands[0], v3(0.012f - 0.010f * on, 0.006f * on, 0.004f * breath));
    } else if (!strcmp(what, "walk")) {
        float duty = 0.61f;
        float half = c->speed * c->cycle * duty / 2.f;
        float quick = withinf(c->speed / (1.35f * sqrtf(c->k)), 0.3f, 2.f);
        FOR(float, off, 0.f, 0.5f) {
            Tread s = step(u + off, duty);
            float d = off_i == 0 ? 1.f : -1.f;
            float tip = s.stands ? -17.f * leastf(quick, 1.3f) * (1.f - go(s.t, 0.f, 0.16f)) + 30.f * go(s.t, 0.66f, 1.f) : 30.f * (1.f - go(s.t, 0.f, 0.42f)) - 17.f * leastf(quick, 1.3f) * go(s.t, 0.5f, 1.f);
            b.feet[off_i] = ((Put){v3(0.008f * k * d, -half * s.along, 0.066f * k * c->much * s.high), tip});
        }
        float w = u * FTAU;
        float w2 = u * 2.f * FTAU;
        // Low just after a foot takes the weight, high as the other goes by; over the foot that stands, the free hip down.
        b.hips = v3(0.036f * k * sinf(w - 0.35f), -0.020f * k, k * (-0.042f - 0.024f * cosf(w2 - 0.75f)));
        b.lean = v3(3.0f, -5.6f * sinf(w - 0.55f), -8.5f * cosf(w));
        back = v3(5.0f + 1.6f * sinf(w2 + 0.4f), 7.2f * sinf(w - 0.55f), 18.f * cosf(w));
        head = v3(-6.5f - 1.2f * sinf(w2 + 0.4f), -1.4f * sinf(w - 0.55f), -9.0f * cosf(w));
        FOR(float, d, 1.f, -1.f) {
            // Against the leg of its own side.
            float a = -cosf(w + (d_i == 0 ? 0.f : FPI)) * leastf(quick, 1.4f) * c->much;
            hands[d_i] = v3(d * 0.135f, -0.055f - 0.165f * a, -0.485f + 0.050f * mostf(a, 0.f) + 0.015f * fabsf(a));
            fists[d_i] = 0.35f;
        }
    } else if (!strcmp(what, "attack")) {
        float m_ = c->much;
        // Guard, wound up on its right side with the weight behind, a step in and a straight right that goes through from
        // the heel to the fist, back faster than it came, and guard again.
        float guard = go(u, 0.03f, 0.15f) * (1.f - go(u, 0.74f, 0.95f));
        float wind = go(u, 0.14f, 0.27f) * (1.f - go(u, 0.295f, 0.370f));
        float hit = go(u, 0.300f, 0.375f) * (1.f - go(u, 0.405f, 0.500f));
        float past = hold(u, 0.378f, 0.384f, 0.018f);
        float jolt = kick(u, 0.375f, 0.09f);
        float stepped = go(u, 0.255f, 0.345f) * (1.f - go(u, 0.70f, 0.86f));
        float up = hold(u, 0.290f, 0.305f, 0.036f) + hold(u, 0.76f, 0.80f, 0.06f);
        // It takes up its stance a foot at a time, and leaves it so.
        float one = go(u, 0.02f, 0.12f) * (1.f - go(u, 0.70f, 0.86f));
        float two = go(u, 0.12f, 0.22f) * (1.f - go(u, 0.86f, 0.955f));
        float lift1 = hold(u, 0.066f, 0.074f, 0.050f);
        float lift2 = hold(u, 0.166f, 0.174f, 0.050f) + hold(u, 0.900f, 0.912f, 0.048f);
        float drive = go(u, 0.300f, 0.385f) * (1.f - go(u, 0.46f, 0.66f));
        b.feet[0] = ((Put){v3(0.03f * k * one, k * (-0.10f * one - 0.27f * stepped), k * (0.060f * up + 0.045f * lift1)), -9.f * hold(u, 0.315f, 0.330f, 0.02f)});
        b.feet[1] = ((Put){v3(-0.03f * k * two, 0.11f * k * two, 0.045f * k * lift2), 46.f * drive * leastf(m_, 1.2f)});
        b.hips = v3(k * (-0.030f * wind + 0.030f * hit), k * (0.065f * wind - 0.170f * drive - 0.030f * past), k * (-0.055f * guard - 0.035f * wind - 0.030f * drive - 0.050f * stepped));
        b.lean = v3(3.f * guard + 5.f * hit, 0.f, -20.f * wind * m_ + 38.f * drive * m_ - 8.f * guard);
        back = v3(4.f * guard - 3.f * wind + 10.f * hit * m_ + 3.f * past, 4.f * hit, -30.f * wind * m_ + 32.f * hit * m_ + 5.f * past - 6.f * jolt);
        head = v3(-3.f * guard - 6.f * hit + 5.f * past, -6.f * hit, -(Z(back) + Z(b.lean)) * 0.92f);
#define MIX_(a_c, b_c, t_c) add(a_c, mul(sub(b_c, a_c), t_c))
        hands[0] = MIX_(REST_(1.f), v3(0.045f, -0.250f, -0.045f), guard);
        hands[1] = MIX_(REST_(-1.f), v3(-0.040f, -0.225f, -0.060f), guard);
        hands[1] = MIX_(hands[1], v3(-0.120f, 0.010f, -0.165f), (wind * leastf(m_, 1.2f)));
        hands[1] = MIX_(hands[1], v3(0.120f, -0.545f, 0.010f), hit);
        hands[1] = add(hands[1], v3(0.f, -0.030f * past + 0.025f * jolt, 0.f));
        hands[0] = MIX_(hands[0], v3(0.060f, -0.110f, -0.150f), hit);
        fists[0] = 0.25f + 0.75f * guard;
        fists[1] = 0.25f + 0.75f * guard;
        elbows[0] = v3(0.5f, 0.35f, -0.9f);
        elbows[1] = v3(-0.7f, 0.45f, -0.75f);
    } else {
        // Its lights go, its head falls; a foot slips back, it comes down on that knee and its trunk after it.
        dark(p, go(u, 0.06f, 0.09f) * 0.5f + go(u, 0.14f, 0.17f) * 0.5f);
        float bow = go(u, 0.16f, 0.30f) * 0.35f + go(u, 0.44f, 0.64f) * 0.65f;
        float fall = go(u, 0.29f, 0.555f);
        float back_off = go(u, 0.29f, 0.47f);
        float j = kick(u, 0.555f, 0.12f);
        float slump = go(u, 0.70f, 0.82f);
        b.feet[1] = ((Put){v3(-0.02f * k * back_off, 0.400f * k * back_off, 0.050f * k * hold(u, 0.35f, 0.39f, 0.06f)), 74.f * go(u, 0.33f, 0.52f)});
        b.feet[0] = ((Put){v3(0.045f * k * back_off, -0.105f * k * back_off, 0.028f * k * hold(u, 0.36f, 0.38f, 0.05f)), 0.f});
        b.hips = v3(k * -0.018f * fall, k * (0.030f * fall + 0.012f * slump), k * (-0.012f - 0.448f * fall - 0.012f * j - 0.010f * slump));
        b.lean = v3(9.f * bow + 2.f * j, 3.5f * fall, -5.f * fall);
        back = v3(36.f * bow + 6.f * j + 9.f * slump, -3.f * bow, 4.f * slump);
        head = v3(29.f * snap(u, 0.12f, 0.28f) + 5.f * j + 5.f * slump, 0.f, 10.f * snap(u, 0.16f, 0.34f));
        hang = go(u, 0.16f, 0.34f);
        FOR(float, d, 1.f, -1.f) {
            // They swing a little, and less and less.
            float s = sinf((u - 0.555f) * 17.f + 0.4f * (float)d_i) * go(u, 0.44f, 0.56f) * expf(-mostf(u - 0.555f, 0.f) * 7.5f);
            hands[d_i] = v3(d * 0.055f, -0.030f + 0.060f * s, -0.512f);
            fists[d_i] = 0.25f + 0.16f * bow;
        }
    }
    shifted(p, "pelvis", b.hips);
    twisted(p, "pelvis", b.lean);
    typedef struct { const char *a; float b; } Row1;
    FOR(Row1, of3, {"spine_01", 0.12f}, {"spine_02", 0.20f}, {"spine_03", 0.26f}, {"spine_04", 0.24f}, {"spine_05", 0.18f}) {
        const char *n = of3.a;
        float s = of3.b;
        twisted(p, n, mul(back, s));
    }
    typedef struct { const char *a; float b; } Row2;
    FOR(Row2, of4, {"neck_01", 0.2f}, {"neck_02", 0.3f}, {"head", 0.5f}) {
        const char *n = of4.a;
        float s = of4.b;
        twisted(p, n, mul(head, s));
    }
    FOR(KitName, side, "l", "r") {
        float d = side_i == 0 ? 1.f : -1.f;
#define N_(b_f) rig_words(m, "%s_%s", b_f, side)
        Put of6 = b.feet[side_i];
        V3 by = of6.a;
        float tip = of6.b;
        V3 a = rest_of(p->rig, N_("foot"));
        V3 ball = rest_of(p->rig, N_("ball"));
        // The sole ends at 9.6 cm behind and bends at the ball.
        V3 heel = v3(X(a), 0.096f * k, 0.f);
        V3 toe = v3(X(ball), Y(ball), 0.f);
        V3 at = add(tipped(a, heel, toe, tip), by);
        V3 hip = stands(p, N_("thigh"));
        limb(p, (const char *const[3]){N_("thigh"), N_("calf"), N_("foot")}, at, add(hip, v3(0.10f * k * d, -4.f * k, -0.4f * k)), EAST);
        stand(p, N_("foot"), quat_axis(EAST, rad(tip)));
        // Its toes stay on the floor as the heel comes up.
        if (tip > 0.f) {
            twisted(p, N_("ball"), v3(-tip * (1.f - 0.5f * withinf(Z(by) / (0.05f * k), 0.f, 1.f)), 0.f, 0.f));
        }
        // ---- the arm
        Quat q = turned_as(p, "spine_05");
        V3 o = stands(p, N_("upperarm"));
        // Where its back would have it, or straight down from the shoulder.
        V3 to = ({ V3 a2 = quat_turn(q, mul(hands[side_i], k)); V3 b2 = mul(hands[side_i], k); V3 m_ = add(a2, mul(sub(b2, a2), hang)); float far = len(a2) + (len(b2) - len(a2)) * hang; add(o, mul(unit(m_), far)); });
        V3 pole = add(o, quat_turn(q, mul(elbows[side_i], 3.f * k)));
        V3 ru = rest_of(p->rig, N_("upperarm"));
        V3 rh = rest_of(p->rig, N_("hand"));
        // At rest the arm is all but straight: its hinge is across it and its front.
        V3 hinge = unit(cross(sub(rh, ru), v3(0.f, -1.f, 0.f)));
        limb(p, (const char *const[3]){N_("upperarm"), N_("lowerarm"), N_("hand")}, to, pole, hinge);
        // A machine's hand is as its forearm is; its fingers close about their knuckles.
        float f = fists[side_i];
        typedef struct { const char *a; float b; } Row3;
        FOR(Row3, of7, {"index", 0.9f}, {"middle", 1.f}, {"ring", 1.05f}, {"pinky", 1.1f}) {
            const char *g = of7.a;
            float s = of7.b;
            float f2 = f + (side_i == 1 ? ripple[of7_i] : 0.f);
            typedef struct { size_t a; float b; } Row4;
            FOR(Row4, of8, {1, 62.f}, {2, 82.f}, {3, 52.f}) {
                size_t j = of8.a;
                float a2 = of8.b;
                const char *name = rig_words(m, "%s_0%zu_%s", g, j, side);
                // Across the finger, in the plane of the palm.
                V3 w = rest_of(p->rig, rig_words(m, "%s_02_%s", g, side));
                V3 v = sub(w, rest_of(p->rig, rig_words(m, "%s_01_%s", g, side)));
                V3 ax = unit(cross(v, unit(cross(v3(0.f, -1.f, 0.f), v))));
                if (has(p, name)) {
                    size_t j2 = bone_of(p->rig, name);
                    p->r[j2] = quat_axis(ax, -rad(a2 * s * f2));
                }
            }
        }
        for (size_t j = 1; j <= 3; j++) {
            const char *name = rig_words(m, "thumb_0%zu_%s", j, side);
            V3 v = sub(rest_of(p->rig, rig_words(m, "thumb_03_%s", side)), rest_of(p->rig, rig_words(m, "thumb_01_%s", side)));
            V3 ax = unit(cross(v, v3(d * 0.4f, 0.8f, -0.4f)));
            size_t q2 = bone_of(p->rig, name);
            p->r[q2] = quat_axis(ax, rad(26.f * f));
        }
    }
#undef REST_
#undef MIX_
#undef N_
}

static void walker(Body *p, const char *what, float u, const Ctx *c) {
    Mem *m = p->m;
    float k = c->k;
    Two b = {.hips = v3(0.f, 0.f, -0.10f * k)};
    // How far each shank leans forward from how it stands.
    float shank[2] = {0};
    float toes[2] = {0};
    // How far its knees go out to the sides.
    float splay = 0.10f;
    V3 hull;
    V3 arms[2] = {0};
    float guns[2] = {0};
    if (!strcmp(what, "idle")) {
        // As it looks round its weight goes over, one knee gives and then the other; what is on its shoulders comes after.
#define AT_(u_b) ({ float u_b2 = euclid(u_b, 1.f); go(u_b2, 0.08f, 0.22f) - 1.9f * go(u_b2, 0.36f, 0.56f) + 0.9f * go(u_b2, 0.74f, 0.90f); })
        float look = AT_(u);
        float late = AT_((u - 0.035f));
        float s = 0.75f * AT_((u - 0.02f)) + 0.25f * wave(u, 1.f, 2.f, 0.f);
        b.hips = add(b.hips, v3(0.115f * k * s, 0.03f * k * wave(u, 1.f, 3.f, 0.3f), k * (-0.075f * fabsf(s) + 0.030f * wave(u, 2.f, 3.f, 0.1f))));
        b.lean = v3(0.7f * wave(u, 2.f, 3.f, 0.3f), 2.4f * s, 3.5f * look);
        hull = v3(1.2f * wave(u, 2.f, 3.f, 0.4f), -1.2f * s, 13.f * look * c->much);
        guns[0] = 3.0f * wave(u, 1.f, 2.f, 0.7f) - 2.f - 4.f * (look - late);
        guns[1] = 3.0f * wave(u, 1.f, 3.f, 0.2f) - 2.f + 4.f * (look - late);
        arms[0] = v3(1.2f * wave(u, 2.f, 3.f, 0.5f) + 6.f * (look - late), 0.f, 0.f);
        arms[1] = v3(1.2f * wave(u, 2.f, 3.f, 0.1f) - 6.f * (look - late), 0.f, 0.f);
        typedef struct { const char *a; float b; float c; } Row1;
        FOR(Row1, of2, {"l", 1.f, 0.f}, {"r", -1.f, 0.015f}) {
            const char *n = of2.a;
            float d = of2.b;
            float o = of2.c;
            float lag = AT_((u - o)) - AT_((u - 0.045f - o));
            twisted(p, rig_words(m, "pod_%s", n), v3(d * 13.f * lag - 2.5f * go(u, 0.60f, 0.64f) * (1.f - go(u, 0.70f, 0.74f)), 0.f, -9.f * lag));
        }
        twisted(p, "turret", v3(4.f * wave(u, 1.f, 2.f, 0.1f), 0.f, 22.f * (go(u, 0.24f, 0.30f) - go(u, 0.60f, 0.66f))));
    } else if (!strcmp(what, "walk")) {
        float duty = 0.62f;
        float half = c->speed * c->cycle * duty / 2.f;
        FOR(float, off, 0.f, 0.5f) {
            float d = off_i == 0 ? 1.f : -1.f;
            Tread s = step(u + off, duty);
            float reach = leastf(half / (1.7f * k), 1.6f);
            b.feet[off_i] = ((Put){v3(-0.02f * k * d, -half * s.along, 0.62f * k * c->much * s.high), 0.f});
            // In the swing it folds up behind; standing it leans over its foot as the hull goes by.
            shank[off_i] = s.stands ? -9.f * s.along * reach : ({ float e = sinf(FPI * s.t); -9.f * s.along * reach + 21.f * e * leastf(c->much, 1.3f); });
            b.feet[off_i].b = s.stands ? 0.f : 24.f * sinf(FPI * leastf(s.t * 1.25f, 1.f)) - 9.f * hold(s.t, 0.80f, 0.88f, 0.08f);
            toes[off_i] = s.stands ? 0.f : 20.f * sinf(FPI * s.t);
            // As much higher as its toes, or its spur, hang under the ankle.
            float hang = b.feet[off_i].b + toes[off_i];
            Z(b.feet[off_i].a) = 0.46f * k * c->much * s.high + (hang > 0.f ? 1.18f * k * sinf(rad(hang)) : 0.82f * k * sinf(rad(-hang)));
        }
        float w = u * FTAU;
        float w2 = u * 2.f * FTAU;
        // Down as each foot takes the weight, up over it.
        float drop = kick(fractf(u * 2.f) / 2.f, 0.0f, 0.22f);
        float shock = drop * sinf(u * c->cycle * 9.f * FTAU);
        b.hips = v3(0.27f * k * sinf(w - 0.55f), 0.07f * k * sinf(w2 + 0.6f), k * (-0.31f - 0.095f * cosf(w2 - 0.9f) - 0.12f * drop));
        b.lean = v3(1.8f * sinf(w2 + 0.2f), 5.4f * sinf(w - 0.40f), -6.5f * cosf(w));
        // It goes over the leg that stands, and shudders as the foot comes down.
        hull = v3(2.5f + 2.2f * sinf(w2 - 0.7f) + 3.4f * drop + 0.7f * shock, 1.8f * sinf(w - 0.95f) + 0.4f * shock, 8.0f * cosf(w - 0.35f));
        typedef struct { const char *a; float b; } Row2;
        FOR(Row2, of3, {"l", 0.f}, {"r", 0.03f}) {
            const char *n = of3.a;
            float o = of3.b;
            twisted(p, rig_words(m, "pod_%s", n), v3(3.0f * sinf(w2 - 1.3f - o * 20.f) + 3.5f * kick(euclid(u * 2.f - 0.04f - o, 1.f) / 2.f, 0.f, 0.16f), 0.f, 0.f));
        }
        for (size_t i = 0; i < 2; i++) {
            float o = i == 0 ? 0.f : FPI;
            arms[i] = v3(6.5f * cosf(w + o - 0.5f) * c->much + 2.0f * shock, 0.f, 0.f);
            guns[i] = -2.f - 3.2f * sinf(w2 - 1.6f) - 5.0f * drop;
        }
    } else if (!strcmp(what, "attack")) {
        float m_ = c->much;
        // It sets a foot out and sinks into its knees; a long burst; two shots that throw it back; then it leans back,
        // the lids go up, and all twelve go, one after another.
        float on = go(u, 0.02f, 0.10f) * (1.f - go(u, 0.93f, 1.f));
        float burst = hold(u, 0.205f, 0.385f, 0.015f);
        float salvo = go(u, 0.665f, 0.745f) * (1.f - go(u, 0.905f, 0.985f));
        b.feet[0] = ((Put){v3(0.16f * k * on, -0.46f * k * on, 0.22f * k * (sinf(FPI * go(u, 0.02f, 0.10f)) + sinf(FPI * go(u, 0.93f, 1.f)))), 0.f});
        b.hips = v3(0.05f * k * on, k * (-0.16f * on + 0.10f * burst + 0.26f * salvo), k * (-0.10f - 0.52f * on - 0.06f * burst - 0.10f * salvo));
        b.lean = v3(2.5f * on - 3.f * salvo, 0.f, 0.f);
        hull = v3(5.0f * on + 5.0f * burst - 16.f * salvo * m_, 0.f, -9.f * hold(u, 0.17f, 0.375f, 0.05f) + 9.f * hold(u, 0.430f, 0.600f, 0.04f));
        // The barrels turn up to speed, fire, and run out.
        float turns = u < 0.09f ? 0.f : ({ float a = leastf((u - 0.09f) / 0.11f, 1.f); float e = withinf((u - 0.41f) / 0.22f, 0.f, 1.f); 0.11f * a * a / 2.f + (withinf(u, 0.20f, 0.41f) - 0.20f) + 0.22f * (e - e * e + e * e * e / 3.f); });
        twisted(p, "barrel_r", v3(0.f, euclid(turns * c->cycle * 5.f * 360.f, 360.f), 0.f));
        float buzz = sinf(u * c->cycle * 13.f * FTAU);
        shifted(p, "gun_r", v3(0.f, k * (0.10f * burst + 0.022f * buzz * burst), 0.f));
        hull = add(hull, v3(0.5f * buzz * burst, 0.f, -1.6f * burst));
        guns[0] = -3.f * on + 7.f * salvo;
        guns[1] = -3.f * on + 0.8f * buzz * burst + 7.f * salvo;
        arms[1] = v3(-4.0f * burst, 0.f, 0.f);
        for (size_t s_i = 0; s_i < COUNT(CANNON); s_i++) {
            float s = CANNON[s_i];
            // The barrel is back at once and runs out slowly; the gun, the hull and then the knees take what is left.
            float slide = go(u, s, s + 0.006f) * (1.f - go(u, s + 0.030f, s + 0.100f));
            shifted(p, "barrel_l", v3(0.f, 0.70f * k * slide * leastf(m_, 1.1f), 0.f));
            float a = kick(u, s, 0.070f);
            float h = kick(u, s + 0.004f, 0.095f);
            float l = kick(u, s + 0.010f, 0.120f);
            shifted(p, "gun_l", v3(0.f, 0.16f * k * a, 0.f));
            arms[0] = add(arms[0], v3(-12.f * a * m_, 0.f, 0.f));
            hull = add(hull, v3(-9.0f * h * m_, 3.0f * h * m_, 11.0f * h * m_));
            b.lean = add(b.lean, v3(-3.0f * h * m_, 0.f, 0.f));
            b.hips = add(b.hips, v3(-0.06f * k * l, 0.30f * k * l * m_, -0.20f * k * l * m_));
            FOR(KitName, n, "l", "r") {
                twisted(p, rig_words(m, "pod_%s", n), v3(5.f * kick(u, s + 0.012f, 0.09f), 0.f, 0.f));
            }
        }
        // Lids up, the salvo, lids down; what has gone comes back behind them.
        float lid = snap(u, 0.675f, 0.735f) * (1.f - go(u, 0.915f, 0.950f));
        FOR(KitName, n, "l", "r") {
            twisted(p, rig_words(m, "hatch_%s", n), v3(-112.f * lid, 0.f, 0.f));
            twisted(p, rig_words(m, "pod_%s", n), v3(-6.f * salvo, 0.f, 0.f));
        }
        for (size_t i = 0; i < 12; i++) {
            float at = ROCKETS.c[0] + ROCKETS.c[1] * (float)i;
            const char *n = rig_words(m, "missile_%zu_%s", i / 2 + 1, i % 2 == 0 ? "l" : "r");
            float t = (u - at) * c->cycle / sqrtf(c->k);
            if (t > 0.f && u < 0.955f) {
                shifted(p, n, v3(0.f, -k * (4.f * t + 34.f * t * t), 0.f));
            }
            float j = kick(u, at, 0.045f);
            hull = add(hull, v3(-1.3f * j * m_, 0.f, (i % 2 == 0 ? 0.9f : -0.9f) * j * m_));
            Y(b.hips) += 0.03f * k * j;
            Z(b.hips) -= 0.012f * k * j;
        }
    } else {
        // Guns sink, the hull nods, the knees go out and fold until it squats, and the canopy comes up.
        float sink = go(u, 0.20f, 0.60f);
        splay = 0.10f + 3.4f * sink;
        float j = kick(u, 0.625f, 0.14f);
        b.hips = v3(0.f, 0.14f * k * sink, k * (-0.10f - 0.92f * sink - 0.09f * j));
        hull = v3(6.f * snap(u, 0.52f, 0.72f) + 2.0f * j, 1.2f * go(u, 0.55f, 0.70f), 0.f);
        for (size_t i = 0; i < 2; i++) {
            shank[i] = 20.f * sink;
            guns[i] = 26.f * snap(u, 0.10f + 0.05f * (float)i, 0.30f + 0.05f * (float)i) + 3.f * j;
            arms[i] = v3(7.f * go(u, 0.12f, 0.40f), 0.f, 0.f);
        }
        FOR(KitName, s, "l", "r") {
            twisted(p, rig_words(m, "pod_%s", s), v3(8.f * snap(u, 0.30f, 0.46f), 0.f, 0.f));
        }
        twisted(p, "turret", v3(20.f * snap(u, 0.16f, 0.30f), 0.f, 0.f));
        twisted(p, "cockpit", v3(-58.f * go(u, 0.72f, 0.90f), 0.f, 0.f));
        dark(p, go(u, 0.10f, 0.12f) * 0.4f + go(u, 0.15f, 0.17f) * 0.6f);
    }
    shifted(p, "pelvis", b.hips);
    twisted(p, "pelvis", b.lean);
    twisted(p, "torso", hull);
    FOR(KitName, side, "l", "r") {
        float d = side_i == 0 ? 1.f : -1.f;
#define N_(b_e) rig_words(m, "%s_%s", b_e, side)
        Put of5 = b.feet[side_i];
        V3 by = of5.a;
        float tip = of5.b;
        V3 rh = rest_of(p->rig, N_("shank"));
        V3 ra = rest_of(p->rig, N_("foot"));
        V3 at = add(ra, by);
        Quat q = quat_axis(EAST, rad(shank[side_i]));
        V3 hock = add(at, quat_turn(q, sub(rh, ra)));
        V3 hip = stands(p, N_("thigh"));
        limb(p, (const char *const[3]){N_("thigh"), N_("calf"), N_("shank")}, hock, add(hip, v3(splay * k * d, -9.f * k, -2.f * k)), EAST);
        // The shank goes from where the hock came to, to the ankle.
        V3 h = stands(p, N_("shank"));
        stand(p, N_("shank"), from_to(frame(sub(ra, rh), EAST), frame(sub(at, h), EAST)));
        stand(p, N_("foot"), quat_axis(EAST, rad(tip)));
        twisted(p, N_("toe_in"), v3(toes[side_i], 0.f, 0.f));
        twisted(p, N_("toe_out"), v3(toes[side_i], 0.f, 0.f));
        twisted(p, N_("toe_back"), v3(-toes[side_i] * 0.8f, 0.f, 0.f));
        twisted(p, N_("arm"), arms[side_i]);
        // The guns stay level whatever the hull does under them.
        Quat lean = quat_slerp(STILL, quat_inv(turned_as(p, "torso")), 0.55f);
        size_t j = bone_of(p->rig, N_("gun"));
        p->r[j] = quat_norm(quat_mul(eulers(v3((guns[side_i]), 0.f, 0.f)), lean));
    }
#undef AT_
#undef N_
}

/// Degrees about x, then y, then z that make a turn.
static D3 angles(Quat q) {
    double x = (double)q.c[0], y = (double)q.c[1], z = (double)q.c[2], w = (double)q.c[3], s = within(2. * (w * y - z * x), -1., 1.);
    D3 r = fabs(s) > 0.999999 ? (D3){{0., asin(s), 2. * dsignum(s) * atan2(-x, w)}} : (D3){{atan2(2. * (w * x + y * z), 1. - 2. * (x * x + y * y)), asin(s), atan2(2. * (w * z + x * y), 1. - 2. * (y * y + z * z))}};
    return (D3){{ddeg(r.c[0]), ddeg(r.c[1]), ddeg(r.c[2])}};
}
static bool still(D3 a, double e) { return fabs(a.c[0]) < e && fabs(a.c[1]) < e && fabs(a.c[2]) < e; }
MechTracks mech_tracked(Mem *m, const MechBones *b, size_t n, double fps, void (*frame)(void *of, Mem *work, size_t i, Quat *r, V3 *t), void *of) {
    const size_t many = b->n; MechTracks all = {0}, out = {0}; Quats r_ = {0}; V3s t_ = {0}; D3s last = {0};
    SIZED(m, all, many); SIZED(m, r_, many); SIZED(m, t_, many); SIZED(m, last, many);
    for (size_t j = 0; j < many; j++) { all.p[j] = (MechTrack){.bone = b->p[j].name}; SIZED(m, all.p[j].keys, n + 1); }
    for (size_t i = 0; i <= n; i++) {
        for (size_t j = 0; j < many; j++) { r_.p[j] = STILL; t_.p[j] = v3(0.f, 0.f, 0.f); }
        Mem work; mem_open(&work); frame(of, &work, i, r_.p, t_.p); mem_close(&work);
        for (size_t j = 0; j < many; j++) {
            D3 e = angles(r_.p[j]), rot, at;
            // The same turn, written near the last.
            if (i) for (int q = 0; q < 3; q++) e.c[q] += round((last.p[j].c[q] - e.c[q]) / 360.) * 360.;
            last.p[j] = e;
            for (int q = 0; q < 3; q++) { rot.c[q] = round(e.c[q] * 1e4) / 1e4; at.c[q] = round((double)t_.p[j].c[q] * 1e6) / 1e6; }
            all.p[j].keys.p[i] = (MechKey){(double)i / fps, true, true, rot, at};
        }
    }
    for (size_t j = 0; j < many; j++) {
        MechKeys keys = all.p[j].keys; bool turns_ = false, goes = false;
        for (size_t i = 0; i < keys.n; i++) { turns_ |= !still(keys.p[i].rot, 1e-3); goes |= !still(keys.p[i].at, 1e-6); }
        if (!turns_ && !goes) continue;
        for (size_t i = 0; i < keys.n; i++) { MechKey *q = &keys.p[i]; if (!turns_) q->rot = (D3){{0., 0., 0.}}; if (!goes) q->at = (D3){{0., 0., 0.}}; q->turns = turns_; q->goes = goes; }
        PUSH(m, out, all.p[j]);
    }
    return out;
}
enum { DRONE, SPIDER, HUMANOID, MECH };
typedef struct { const Bones *rig; const Ctx *c; const char *what; size_t n; double fps; float rounds, speed; int kind; bool looped, goes; } Robot;
static void framed(void *of, Mem *work, size_t i, Quat *r, V3 *t) {
    const Robot *w = of; Body p = {work, w->rig, r, t};
    // A loop's last frame is its first.
    float u = w->looped ? fractf((float)i / (float)w->n * w->rounds) : (float)i / (float)w->n;
    if (w->kind == DRONE) drone(&p, w->what, u, w->c); else if (w->kind == SPIDER) spider(&p, w->what, u, w->c); else if (w->kind == HUMANOID) android(&p, w->what, u, w->c); else walker(&p, w->what, u, w->c);
    if (w->goes) shifted(&p, "root", v3(0.f, -w->speed * (float)((double)i / w->fps), 0.f));
}
/// The clip `what` of a robot at `fps` frames a second.
MechMoved mech_moved(Mem *m, const RRobot *r, const MechBuilt *b, const char *what, const MechAsk *ask, double fps) {
    static const float USUAL[4][4] = {{4.f, 2.f, 3.0f, 3.6f}, {5.f, 0.9f, 2.2f, 3.f}, {5.f, 1.08f, 2.1f, 3.2f}, {6.f, 2.4f, 6.4f, 5.f}}, SPEEDS[4] = {5.f, 1.1f, 1.35f, 2.3f};
    int kind = recipe_is(r->kind, "drone") ? DRONE : recipe_is(r->kind, "spider") ? SPIDER : recipe_is(r->kind, "humanoid") ? HUMANOID : MECH; bool idle = !strcmp(what, "idle"), walk = !strcmp(what, "walk"), attack = !strcmp(what, "attack");
    MechMoved out = {.looped = idle || walk}; size_t many = b->bones.n; const MechKind *own = mech_kind(rig_words(m, "%.*s", (int)r->kind.n, r->kind.p));
    // Sizes go with it, times with the root of its size.
    float k = (float)(r->height / (own ? own->height : 1.8)), slow = sqrtf(k), usual = USUAL[kind][idle ? 0 : walk ? 1 : attack ? 2 : 3] * slow;
    float speed = ask->has_speed ? (float)ask->speed : SPEEDS[kind] * k / slow;
    // A faster walk is quicker steps as well as longer ones.
    float one = walk && kind != DRONE ? usual * powf(withinf(SPEEDS[kind] * k / slow / mostf(speed, 0.05f), 0.3f, 4.f), 0.55f) : usual;
    float rounds = walk && ask->has_seconds ? mostf(roundf((float)ask->seconds / one), 1.f) : 1.f, long_ = ask->has_seconds ? (float)ask->seconds : one;
    // Whole frames, so that a loop meets itself.
    size_t n = most_of(place(round((double)long_ * fps)), 2), *up = NULL, cap = 0; out.seconds = (double)n / fps;
    Ctx c = {k, (float)ask->much, speed, (float)out.seconds / rounds, r->legs}; Bones rig = bones_of(m, &b->bones);
    up = mem_grow(m, NULL, &cap, many + 1, sizeof *up); rig.up = up;
    for (size_t j = 0; j < many; j++) up[j] = b->bones.p[j].parent ? bone_of(&rig, b->bones.p[j].parent) : NO_BONE;
    Robot w = {&rig, &c, what, n, fps, rounds, speed, kind, out.looped, ask->travel && walk};
    out.keys = mech_tracked(m, &b->bones, n, fps, framed, &w);
#define AT_(s) ((double)(s) * out.seconds)
#define CUE_(...) PUSH(m, out.cues, ((MechCue){__VA_ARGS__}))
    if (attack && kind == DRONE) { for (int i = 0; i < 6; i++) CUE_("fire", AT_(SHOTS[i]), false, 0., i % 2 == 0 ? "barrel_l" : "barrel_r"); }
    else if (attack && kind == SPIDER) CUE_("strike", AT_(0.40f), true, AT_(0.10f), "head");
    else if (attack && kind == HUMANOID) CUE_("strike", AT_(0.36f), true, AT_(0.10f), "hand_r");
    else if (attack) {
        CUE_("spin_up", AT_(0.09f), false, 0., "barrel_r"); CUE_("fire", AT_(0.20f), true, AT_(0.19f), "barrel_r");
        for (int i = 0; i < 2; i++) CUE_("cannon", AT_(CANNON[i]), false, 0., "barrel_l");
        CUE_("rockets", AT_(X(ROCKETS)), true, AT_(Y(ROCKETS) * 12.f), "torso");
    } else if (!idle && !walk) CUE_("power_off", AT_(0.12f), false, 0., "root");
#undef AT_
#undef CUE_
    return out;
}

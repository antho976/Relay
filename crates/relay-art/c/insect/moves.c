// How an insect moves: worked out frame by frame, feet first, and handed over as keys. A leg swings when the one behind it has come down, the two
// of a pair by turns: at speed that is three feet down at a time, or four of eight, and a slow wave from back to front at a crawl.
#include "insect/kit.h"

const InsectAct insect_ACTS[INSECT_ACTS] = {{"idle", {"stand", "breathe", "rest"}}, {"walk", {"run", "crawl", "scuttle", "climb"}}, {"strike", {"attack", "bite", "sting", "pinch"}}, {"threaten", {"threat", "rear", "display", "roar"}}, {"hurt", {"hit", "flinch", "stagger"}},
    {"dead", {"die", "death", "kill"}}, {"jump", {"leap", "pounce", "hop"}}, {"fly", {"hover", "flap", "glide"}}, {"take_off", {"takeoff", "lift_off"}}, {"land", {"landing", "alight"}}};
const char *insect_act(const char *word) {
    for (int i = 0; i < INSECT_ACTS; i++) { const InsectAct *a = &insect_ACTS[i]; if (!strcmp(a->name, word)) return a->name; for (int k = 0; k < 4; k++) if (a->also[k] && !strcmp(a->also[k], word)) return a->name; }
    return NULL;
}
bool insect_aloft(const char *act) { return !strcmp(act, "fly") || !strcmp(act, "take_off") || !strcmp(act, "land"); }
const char *insect_cannot(const InsectKind *k, const char *act) {
    if (insect_aloft(act) && !k->flies) return "it has no wings; ant, spider, tarantula, scorpion and crab have none";
    if (!strcmp(act, "jump") && k->is != IS_LOCUST && k->is != IS_SPIDER && k->is != IS_TARANTULA && k->is != IS_MANTIS) return "locust, mantis, spider and tarantula jump; the others walk, or fly";
    return NULL;
}

/// 0 before `a`, 1 after `b`, smooth between.
static float go(float t, float a, float b) { float x = withinf((t - a) / (b - a), 0.f, 1.f); return x * x * (3.f - 2.f * x); }
/// Up at `a`, gone some time after: a jolt.
static float kick(float t, float a, float fade) { if (t < a) return 0.f; float x = (t - a) / fade; return leastf(x * 9.f, 1.f) * expf(-3.4f * x); }
/// There from `a` to `b`, `e` long at each end.
static float hold(float t, float a, float b, float e) { return go(t, a - e, a) * (1.f - go(t, b, b + e)); }
/// Two waves that go round whole in the loop, neither with the other.
static float wave(float u, float a, float b, float s) { return 0.65f * sinf((u * a + s) * FTAU) + 0.35f * sinf((u * b + s * 1.7f) * FTAU); }
/// Quick twitches with stillness between, as feelers have them.
static float twitch(float u, float n, float s) { float x = sinf((u * n + s) * FTAU); return x * x * x; }

// ---- a pose: each bone's own turn, and how far it is moved, about its parent
typedef struct { const InsectBones *bones; const size_t *up; uint32_t *row; size_t slots; } Frame;      // row: where a bone of a name is, one more than its place
typedef struct { const Frame *f; Quat *r; V3 *t; Mem *m; } Body;
static size_t slot_of(const Frame *f, const char *n) {
    uint32_t h = 2166136261u;
    for (const char *c = n; *c; c++) h = (h ^ (uint8_t)*c) * 16777619u;
    size_t i = (h ^ h >> 15) & (f->slots - 1);
    while (f->row[i] && strcmp(f->bones->p[f->row[i] - 1].name, n) != 0) i = (i + 1) & (f->slots - 1);
    return i;
}
static size_t named(const Frame *f, const char *n) { uint32_t at = f->row[slot_of(f, n)]; return at ? at - 1 : NO_BONE; }
/// Turned on top of what it is turned by, in the axes of its parent.
static void turn(Body *p, const char *n, Quat q) { size_t j = named(p->f, n); if (j != NO_BONE) p->r[j] = quat_norm(quat_mul(q, p->r[j])); }
static void swung(Body *p, const char *n, float x, float y, float z) { turn(p, n, insect_turned(x, y, z)); }
/// The same on both sides, as in a mirror; `*` in the name is the side.
static void both(Body *p, const char *n, float x, float y, float z) {
    for (int i = 0; i < 2; i++) { char *o = (char *)rig_words(p->m, "%s", n); for (char *c = o; *c; c++) if (*c == '*') *c = i ? 'r' : 'l'; swung(p, o, x, i ? -y : y, i ? -z : z); }
}
typedef struct { Quat a; V3 b; } Own;
static Own own_of(const Body *p, size_t j) {
    V3 at = p->f->bones->p[j].at; size_t up = p->f->up[j];
    if (up == NO_BONE) return (Own){p->r[j], add(at, p->t[j])};
    Own o = own_of(p, up);
    return (Own){quat_norm(quat_mul(o.a, p->r[j])), add(o.b, quat_turn(o.a, add(sub(at, p->f->bones->p[up].at), p->t[j])))};
}

// ---- legs
/// How a leg is held: turned about the upright, and how much steeper each of its parts is than at rest, its foot last. All radians.
typedef struct { float yaw, by[INSECT_LEG + 1]; Quat roll; bool rolled; } Held;      // roll: what its foot turns by besides, if it does
typedef struct { Quat q; V3 t, at; } Hull;                  // how the body is turned and moved, and where it is at rest
static float slope_of(V3 a, V3 b, V3 out) { V3 d = sub(b, a); return atan2f(Z(d), X(d) * X(out) + Y(d) * Y(out)); }
static float wrapped(float a) { return a - FTAU * roundf(a / FTAU); }
static V3 out_of(const InsectLeg *l) { return unit(v3(X(l->tip) - X(l->hip), Y(l->tip) - Y(l->hip), 0.f)); }
/// Its foot at `to` on the ground, the body as it is; `droop` tips the toes down (radians). False: out of its reach.
static bool stands(const InsectLeg *l, const Hull *h, V3 to, float droop, Held *out) {
    // It lies on the ground as it did at rest, turned about the upright alone, however the body leans: so none of it goes in.
    V3 up = v3(0.f, 0.f, 1.f), o0 = out_of(l), hinge = v3(Y(o0), -X(o0), 0.f), from = add(add(h->at, h->t), quat_turn(h->q, sub(l->hip, h->at)));
    Quat back = quat_inv(h->q), flat = quat_mul(quat_axis(up, wrapped(atan2f(X(o0), Y(o0)) - atan2f(X(to) - X(from), Y(to) - Y(from)))), quat_axis(hinge, -droop));
    V3 d = quat_turn(back, sub(add(to, quat_turn(flat, sub(l->ankle, l->tip))), from)); float a0 = atan2f(X(o0), Y(o0)), a = atan2f(X(d), Y(d));
    float yaw = withinf(wrapped(a0 - a), rad(-78.f), rad(78.f)), a1 = a0 - yaw; V3 e = v3(sinf(a1), cosf(a1), 0.f);
    float cross_ = hypotf(X(l->knee) - X(l->hip), Y(l->knee) - Y(l->hip)), way[INSECT_LEG];
    bool there = insect_reach(l->long_, l->bend, l->n, v2(dot(d, e) - cross_, Z(d) - (Z(l->knee) - Z(l->hip))), way);
    if (l->n > INSECT_LEG) give_up("a leg of more parts than there is room for");
    *out = (Held){.yaw = yaw};
    for (size_t i = 0; i < l->n; i++) out->by[i] = wrapped(way[i] - l->way[i]);
    // What its foot turns by in the leg's plane, and what is left over.
    Quat foot = quat_mul(quat_inv(quat_axis(up, yaw)), quat_mul(back, flat)); float by = 2.f * atan2f(dot(v3(foot.c[0], foot.c[1], foot.c[2]), hinge), foot.c[3]);
    out->by[l->n] = wrapped(by); out->roll = quat_mul(quat_inv(quat_axis(hinge, by)), foot); out->rolled = true;
    return there;
}
/// Held in the air: the first part so steep, each other bent so far from the one before; `ahead`: turned so far to the front (all radians).
static Held lifted(const InsectLeg *l, float steep, const float *bend, float ahead) {
    Held h = {.yaw = l->right ? -ahead : ahead}; float w = steep; V3 o = out_of(l);
    // Ahead is -Y: a left leg goes there by turning clockwise.
    h.yaw = -h.yaw;
    for (size_t i = 0; i < l->n; i++) { if (i) w -= bend[i - 1]; h.by[i] = w - l->way[i]; }
    h.by[l->n] = w - bend[l->n - 1] - slope_of(l->ankle, l->tip, o);
    return h;
}
static Held mixed(Held a, Held b, float t) { Held o = {.yaw = a.yaw + (b.yaw - a.yaw) * t}; for (int i = 0; i <= INSECT_LEG; i++) o.by[i] = a.by[i] + (b.by[i] - a.by[i]) * t; o.rolled = a.rolled || b.rolled; if (o.rolled) o.roll = quat_slerp(a.rolled ? a.roll : STILL, b.rolled ? b.roll : STILL, t); return o; }
static void held(Body *p, const InsectLeg *l, Held h) {
    V3 o = out_of(l), hinge = v3(Y(o), -X(o), 0.f); float was = 0.f;
    turn(p, l->coxa, quat_axis(v3(0.f, 0.f, 1.f), h.yaw));
    for (size_t i = 0; i < l->n; i++) { turn(p, l->limb[i], quat_axis(hinge, h.by[i] - was)); was = h.by[i]; }
    Quat q = quat_axis(hinge, h.by[l->n] - was); turn(p, l->foot, h.rolled ? quat_mul(q, h.roll) : q);
}
/// Drawn in under the body, as they are when nothing holds them open.
static Held curled(const InsectLeg *l, float much) {
    static const float TWO[2] = {2.40f, 0.55f}, THREE[3] = {1.10f, 1.00f, 0.85f}, FOUR[4] = {0.90f, 0.70f, 1.40f, 0.55f}; float bend[INSECT_LEG]; const float *of = l->n == 2 ? TWO : l->n == 3 ? THREE : FOUR; V3 o = out_of(l);
    for (size_t i = 0; i < l->n; i++) bend[i] = of[i] * much;
    // All to the middle: those in front turn back, those behind turn forward.
    return lifted(l, l->n != 2 ? 0.35f : l->bend[1] > rad(98.f) ? -0.05f : 0.55f, bend, Y(o) * 0.55f);
}
/// Trailed in flight.
static Held trailed(const InsectLeg *l, size_t pair, float sway) { const float bend[INSECT_LEG] = {1.75f, 0.35f, 0.3f, 0.3f}; return lifted(l, 0.10f + sway, bend, pair < 2 ? 0.25f : -0.55f); }

/// A foot in its round: how far along its way (1 before, -1 behind), how high (0 to 1), whether it bears, and how far through its stand or its swing it is.
/// It leaves and lands with the ground's own speed under it, so it neither drags nor stamps along: as the robot spider's (mech/moves.c).
typedef struct { float along, high; bool bears; float t; } Tread;
static Tread step(float phase, float duty) {
    float p = euclid(phase, 1.f);
    if (p < duty) { float t = p / duty; return (Tread){1.f - 2.f * t, 0.f, true, t}; }
    float t = (p - duty) / (1.f - duty), v = -2.f * (1.f - duty) / duty, t2 = t * t, t3 = t2 * t, along = -(2.f * t3 - 3.f * t2 + 1.f) + (t3 - 2.f * t2 + t) * v + (-2.f * t3 + 3.f * t2) + (t3 - t2) * v;
    return (Tread){along, powf(mostf(sinf(FPI * powf(t, 0.92f)), 0.f), 1.25f), false, t};
}

// ---- wings
/// open: 0 as they lie, 1 as they are held in flight; beat: where in its beat (whole ones go round), `much` of its full stroke.
static void winged(Body *p, const InsectBuilt *b, float open, float beat, float much, float cases) {
    for (size_t i = 0; i < b->wings.n; i++) {
        const InsectWing *w = &b->wings.p[i]; float o = w->casing ? cases : open, a = (beat - w->late) * FTAU, up = w->beat * much * sinf(a) + 6.f * much * o, twist = w->casing ? 0.f : 24.f * much * cosf(a), s = w->right ? 1.f : -1.f;
        if (o <= 0.f && much <= 0.f) continue;
        Quat q = quat_mul(quat_axis(v3(0.f, 1.f, 0.f), rad(up * s)), quat_mul(quat_axis(unit(w->span), rad(twist * -s)), quat_slerp(STILL, w->open, o)));
        turn(p, w->bone, quat_norm(q));
    }
}

// ---- one frame
typedef struct {
    const RInsect *r; const InsectBuilt *b; const InsectKind *k; const char *what; const InsectAsk *ask;
    float s, much, seconds, speed, cycle, duty, half, lift, beats, way, spin;     // s: metres its body is long; half: half a stride; spin: radians a second
    V3s heavy;                                              // places of its trunk, for what it lies on
} Ctx;
typedef struct { V3 t, lean; float curl, air, off, sway; } Stance;      // off: its feet from the ground; how the body is moved (metres) and turned (degrees); legs curled, or trailing in the air
static float under(const Ctx *c, Quat q, V3 at) { float low = 0.f; for (size_t i = 0; i < c->heavy.n; i++) low = leastf(low, Z(quat_turn(q, sub(c->heavy.p[i], at)))); return low; }

/// Feelers, mouth and tail that are never quite still.
static void alive(Body *p, const Ctx *c, float u, float n, float much) {
    both(p, "feeler_1_*", 0.f, 0.f, 0.f);
    FOR(float, s, 1.f, -1.f) {
        const char *d = s > 0.f ? "l" : "r"; float o = s > 0.f ? 0.f : 0.37f;
        swung(p, rig_words(p->m, "feeler_1_%s", d), much * (9.f * wave(u, n, n * 2.f, o) - 5.f * twitch(u, n * 3.f, o)), 0.f, s * much * 11.f * wave(u, n, n * 3.f, o + 0.2f));
        swung(p, rig_words(p->m, "feeler_2_%s", d), much * 7.f * wave(u, n * 2.f, n * 3.f, o + 0.1f), 0.f, s * much * 6.f * wave(u, n * 2.f, n, o)); swung(p, rig_words(p->m, "feeler_3_%s", d), much * 7.f * wave(u, n * 2.f, n * 3.f, o), 0.f, s * much * 8.f * wave(u, n * 2.f, n, o + 0.15f));
        swung(p, rig_words(p->m, "palp_1_%s", d), much * 9.f * twitch(u, n * 3.f, o), 0.f, s * much * 5.f * wave(u, n, n * 2.f, o)); swung(p, rig_words(p->m, "palp_2_%s", d), much * -8.f * twitch(u, n * 3.f, o + 0.05f), 0.f, 0.f);
        swung(p, rig_words(p->m, "eye_%s", d), much * 6.f * wave(u, n, n * 2.f, o), s * much * 7.f * wave(u, n, n * 3.f, o + 0.4f), 0.f);
        swung(p, rig_words(p->m, "jaw_%s", d), 0.f, 0.f, s * much * (c->k->is == IS_CRAB ? 7.f : c->k->is == IS_SPIDER || c->k->is == IS_TARANTULA ? 1.5f : 4.f) * mostf(twitch(u, n * 2.f, 0.1f), 0.f));
    }
    size_t plates = c->b->plates;
    for (size_t i = 1; i <= plates; i++) swung(p, rig_words(p->m, "abdomen_%zu", i), much * (plates == 1 ? 1.6f : 5.f / (float)plates) * sinf((u * n * 2.f - 0.06f * (float)i) * FTAU), 0.f, much * (plates == 1 ? 1.4f : 5.f / (float)plates) * wave(u, n, n * 2.f, 0.1f));
    for (size_t i = 1; i <= c->b->tail; i++) swung(p, rig_words(p->m, "tail_%zu", i), much * 1.8f * sinf((u * n - 0.07f * (float)i) * FTAU), 0.f, much * 2.2f * wave(u, n, n * 2.f, 0.05f * (float)i));
    swung(p, "sting", much * 5.f * wave(u, n * 2.f, n * 3.f, 0.f), 0.f, 0.f);
    both(p, "hand_*", 0.f, 0.f, much * 2.f * wave(u, n, n * 2.f, 0.3f));
}
/// Jaws and claws: 0 as at rest, 1 wide, below 0 shut on what they have.
static void gaping(Body *p, const Ctx *c, float jaws, float claws) {
    bool eight = c->k->is == IS_SPIDER || c->k->is == IS_TARANTULA;
    if (eight) { both(p, "jaw_*", -30.f * jaws, 0.f, 10.f * jaws); both(p, "fang_*", -62.f * jaws, 0.f, 0.f); }
    else both(p, "jaw_*", 0.f, 0.f, (c->k->is == IS_CRAB ? 16.f : 38.f) * (jaws > 0.f ? jaws : jaws * 0.35f));
    if (c->k->is == IS_SCORPION) both(p, "finger_*", 0.f, 0.f, -30.f * claws);
    if (c->k->is == IS_CRAB) both(p, "finger_*", 0.f, 0.f, 34.f * claws);
}

static void frame(Body *p, const Ctx *c, float u) {
    const InsectBuilt *b = c->b; const InsectIs is = c->k->is; const char *w = c->what; const float s = c->s, high = b->high, m = c->much; bool eight = is == IS_SPIDER || is == IS_TARANTULA, buzzes = is == IS_BEE || is == IS_WASP; size_t n = b->legs.n; V3s feet = {0}; Floats droop = {0}, high_ = {0}; Stance o = {0};
    SIZED(p->m, feet, n); SIZED(p->m, droop, n); SIZED(p->m, high_, n);      // high_: held up before it, out at its full length
    for (size_t i = 0; i < n; i++) { feet.p[i] = b->legs.p[i].tip; droop.p[i] = high_.p[i] = 0.f; }
#define EVERY(l, i) for (size_t i = 0; i < n; i++) for (const InsectLeg *l = &b->legs.p[i], *once_ = l; once_; once_ = NULL)
    float rises = rad(s_of(c->ask->slope)), steep = sinf(leastf(fabsf(rises), FPI / 2.f)), over = rad(s_of(c->ask->side)); Quat ground = quat_mul(quat_axis(v3(1.f, 0.f, 0.f), -rises), quat_axis(v3(0.f, 1.f, 0.f), -over)); V3 root = v3(0.f, 0.f, 0.f); Quat faces = STILL; float cased = 0.f;
    if (!strcmp(w, "idle")) {
        o.t = v3(0.012f * s * wave(u, 1.f, 2.f, 0.3f), 0.008f * s * wave(u, 1.f, 3.f, 0.f), high * (0.030f * sinf(u * 2.f * FTAU) + 0.012f * wave(u, 1.f, 3.f, 0.1f))); o.lean = v3(1.2f * wave(u, 1.f, 2.f, 0.1f), 1.4f * wave(u, 1.f, 2.f, 0.5f), 1.6f * wave(u, 1.f, 2.f, 0.8f));
        alive(p, c, u, 2.f, m);
        float look = go(u, 0.10f, 0.15f) - 1.7f * go(u, 0.38f, 0.44f) + 0.7f * go(u, 0.66f, 0.71f);
        if (!eight && is != IS_CRAB && is != IS_SCORPION) swung(p, "head", m * 4.f * wave(u, 1.f, 2.f, 0.2f), m * (is == IS_MANTIS ? 14.f : 3.f) * look, m * (is == IS_MANTIS ? 34.f : 10.f) * look);
        if (is == IS_MANTIS) { X(o.t) += 0.035f * s * m * sinf(u * 3.f * FTAU); swung(p, "neck", 0.f, 2.5f * m * sinf(u * 3.f * FTAU), 0.f); both(p, "arm_1_*", 3.f * m * wave(u, 1.f, 2.f, 0.f), 0.f, 0.f); }
        // It wipes its eyes and feelers, or taps the ground.
        EVERY(l, i) {
            float t = l->pair == 1 && is != IS_CRAB && is != IS_SCORPION && is != IS_BUTTERFLY && is != IS_MOTH ? hold(u, l->right ? 0.80f : 0.50f, l->right ? 0.90f : 0.60f, 0.065f) * m : 0.f;
            if (t > 0.f) { float rub = sinf(u * 26.f * FTAU / 2.f); feet.p[i] = add(feet.p[i], mul(eight ? v3(0.f, -0.10f * s, 0.11f * s * (1.f + 0.6f * rub)) : v3(-X(l->tip) * 0.45f, 0.06f * s, high * (0.55f + 0.18f * rub)), t)); droop.p[i] = 0.4f * t; }
        }
        if (is == IS_BUTTERFLY || is == IS_MOTH) { float open = 0.5f - 0.5f * cosf(u * FTAU * 2.f); winged(p, b, (is == IS_MOTH ? 0.18f : 0.75f) * open * m, 0.f, 0.f, 0.f); }
        else if (c->k->flies) { float flick = (hold(u, 0.24f, 0.25f, 0.02f) + hold(u, 0.29f, 0.30f, 0.02f)) * m; winged(p, b, 0.14f * flick, u * 24.f, 0.05f * flick, 0.f); }
        gaping(p, c, 0.f, m * 0.30f * hold(u, 0.30f, 0.36f, 0.05f)); if (is == IS_FLY) swung(p, "tongue", 14.f * m * twitch(u, 5.f, 0.f), 0.f, 0.f);
    } else if (!strcmp(w, "walk")) {
        float phase = u, body = u * FTAU; V3 ahead = v3(sinf(c->way), -cosf(c->way), 0.f); int pairs = c->k->legs, last = 0;
        for (size_t i = 0; i < n; i++) last = b->legs.p[i].pair > last ? b->legs.p[i].pair : last;
        EVERY(l, i) {
            // From the last pair on: each swings as the one behind it lands, the other side half a round later.
            int k = last - l->pair; Tread st = step(phase + c->duty - (float)k * (1.f - c->duty) - (l->right ? 0.5f : 0.f), c->duty);
            float far = st.along * c->half, by = c->speed > 1e-6f ? far / c->speed : st.along * c->cycle * c->duty / 2.f; V3 at = l->tip;
            // Where the ground has carried it while the body went over it, round the curve too.
            V3 from = quat_turn(quat_axis(v3(0.f, 0.f, 1.f), c->spin * by), v3(X(at), Y(at), 0.f)); feet.p[i] = add(v3(X(from), Y(from), Z(at)), mul(ahead, far));
            if (!st.bears) { Z(feet.p[i]) += st.high * c->lift; droop.p[i] = 0.35f * sinf(FPI * st.t); }
        }
        (void)pairs; float w2 = 2.f * body, k = leastf(m, 1.5f);
        o.t = v3(0.008f * s * k * sinf(body), 0.f, high * k * (0.030f * cosf(w2 - 0.6f) - 0.02f)); o.lean = v3(1.2f * k * sinf(w2 + 0.4f), 2.0f * k * sinf(body + 0.3f), 2.4f * k * cosf(body));
        float round_ = 1.f; alive(p, c, u, round_, 0.8f * m);
        for (size_t i = 1; i <= b->plates; i++) swung(p, rig_words(p->m, "abdomen_%zu", i), 0.f, 0.f, -k * (b->plates == 1 ? 4.f : 7.f / (float)b->plates) * cosf(body - 0.5f));
        if (!eight) swung(p, "head", 0.f, 0.f, -k * 2.4f * cosf(body));
        if (eight) swung(p, "head", 0.f, 0.f, -k * 0.9f * cosf(body - 0.4f));
        if (is == IS_CRAB || is == IS_SCORPION) both(p, "arm_1_*", 0.f, k * 2.5f * sinf(w2), 0.f);
        if (c->ask->travel) {
            float t = u * c->cycle; float a = c->spin * t; faces = quat_axis(v3(0.f, 0.f, 1.f), a);
            // Along a circle, or straight where that is too large to matter.
            V3 go_ = fabsf(c->spin) < 1e-4f ? mul(ahead, c->speed * t) : v3(c->speed / c->spin * (X(ahead) * sinf(a) - Y(ahead) * (1.f - cosf(a))), c->speed / c->spin * (Y(ahead) * sinf(a) + X(ahead) * (1.f - cosf(a))), 0.f); root = go_;
        }
    } else if (!strcmp(w, "strike")) {
        // Back, there at once, held, and home.
        float back = go(u, 0.03f, 0.26f) * (1.f - go(u, 0.30f, 0.42f)), hit = go(u, 0.30f, 0.43f) * (1.f - go(u, 0.56f, 0.92f)), jolt = kick(u, 0.42f, 0.18f) * m; alive(p, c, u, 1.f, 0.35f);
        if (is == IS_SCORPION) {
            float grab = go(u, 0.05f, 0.18f) * (1.f - go(u, 0.70f, 0.94f)); o.t = v3(0.f, s * (0.04f * back - 0.11f * hit) * m, high * (0.12f * back - 0.16f * hit)); o.lean = v3(-4.f * back + 7.f * hit, 0.f, 0.f);
            both(p, "arm_1_*", 0.f, -14.f * grab, -20.f * grab * m + 6.f * hit); gaping(p, c, 0.6f * back, 1.0f * hold(u, 0.10f, 0.22f, 0.06f) - 0.25f * hold(u, 0.32f, 0.66f, 0.05f));
            // The tail draws back and comes over like a whip: its root first, its tip last.
            static const float WHIP[5] = {51.f, 21.f, 9.f, -6.f, -19.f}; for (size_t i = 1; i <= b->tail; i++) { float late = 0.018f * (float)i, draw = go(u, 0.10f, 0.30f) * (1.f - go(u, 0.31f + late, 0.40f + late)), over_ = go(u, 0.31f + late, 0.42f + late) * (1.f - go(u, 0.52f, 0.88f)); swung(p, rig_words(p->m, "tail_%zu", i), m * (-9.f * draw + WHIP[few(i - 1, 0, 4)] * over_), 0.f, 0.f); }
            swung(p, "sting", m * (-24.f * back - 20.f * hit), 0.f, 0.f);
        } else if (is == IS_CRAB) {
            o.t = v3(0.f, s * (0.05f * back - 0.10f * hit) * m, high * (0.14f * back - 0.10f * hit)); o.lean = v3(-9.f * back + 7.f * hit, 0.f, 0.f);
            both(p, "arm_1_*", -16.f * back + 4.f * hit, -10.f * back, (20.f * back - 26.f * hit) * m); both(p, "arm_2_*", -8.f * back, 0.f, (18.f * back + 20.f * hit) * m); both(p, "hand_*", 0.f, 0.f, (14.f * back + 22.f * hit) * m); gaping(p, c, 0.5f * back, 0.95f * go(u, 0.05f, 0.18f) * (1.f - go(u, 0.35f, 0.46f)) - 0.12f * hit);
        } else if (is == IS_MANTIS) {
            // The arms are out and back before it is seen.
            float out = go(u, 0.30f, 0.40f) * (1.f - go(u, 0.42f, 0.60f)), shut = go(u, 0.38f, 0.48f) * (1.f - go(u, 0.70f, 0.96f)); o.t = v3(0.f, s * (0.03f * back - 0.07f * hit) * m, high * (0.03f * back - 0.10f * hit)); o.lean = v3(-3.f * back + 9.f * hit, 0.f, 0.f);
            swung(p, "neck", -5.f * back + 13.f * hit, 0.f, 0.f); swung(p, "head", 9.f * back - 16.f * hit, 0.f, 0.f);
            both(p, "arm_1_*", m * (8.f * back - 74.f * out - 16.f * shut), 0.f, 0.f); both(p, "arm_2_*", m * (-6.f * back + 28.f * out + 6.f * shut), 0.f, 0.f); both(p, "hand_*", m * (-10.f * back - 128.f * out), 0.f, 0.f);
        } else if (buzzes) {
            // It lifts its fore part and brings its sting round under it.
            float curl = go(u, 0.10f, 0.34f) * (1.f - go(u, 0.60f, 0.92f)); o.t = v3(0.f, s * (0.13f * curl - 0.07f * hit) * m, high * (0.60f * curl)); o.lean = v3(-(7.f * curl + 4.f * hit) * m, 0.f, 0.f);
            for (size_t i = 1; i <= b->plates; i++) swung(p, rig_words(p->m, "abdomen_%zu", i), -m * (9.f * curl + 4.f * hit), 0.f, 0.f);
            swung(p, "sting", -8.f * hit * m, 0.f, 0.f); winged(p, b, 0.85f * curl, u * c->beats, 0.55f * curl, 0.f); gaping(p, c, 0.8f * curl, 0.f);
        } else if (is == IS_BUTTERFLY || is == IS_MOTH) {
            o.t = v3(0.f, s * (0.03f * back - 0.05f * hit), high * 0.10f * back); o.lean = v3(-9.f * back + 5.f * hit, 0.f, 0.f); winged(p, b, back + hit, 0.f, 0.f, 0.f);
            for (size_t i = 0; i < b->wings.n; i++) turn(p, b->wings.p[i].bone, quat_axis(v3(0.f, 1.f, 0.f), rad((b->wings.p[i].right ? 1.f : -1.f) * m * (40.f * back - (is == IS_MOTH ? 4.f : 34.f) * hit))));
        } else if (eight) {
            // Reared up with its fore legs high, fangs out, and down on what it has.
            float rear = back, home = go(u, 0.56f, 0.92f); o.t = v3(0.f, s * (0.10f * rear - 0.20f * hit) * m, high * (0.42f * rear - 0.20f * hit)); o.lean = v3((-27.f * rear + 7.f * hit) * m - 3.f * jolt, 0.f, 0.f); gaping(p, c, 1.05f * go(u, 0.08f, 0.22f) * (1.f - go(u, 0.40f, 0.46f)), 0.f);
            EVERY(l, i) if (l->pair < 3) { float up = rear * (l->pair == 1 ? 1.f : 0.55f) * m, d = l->right ? -1.f : 1.f; feet.p[i] = add(feet.p[i], mul(v3(-d * 0.14f * s, -0.10f * s, 0.f), hit * m)); Z(feet.p[i]) += 0.16f * s * home * (1.f - home) * m; high_.p[i] = up; }
            both(p, "palp_1_*", -24.f * rear - 12.f * hit, 0.f, 10.f * rear); swung(p, "abdomen_1", 9.f * rear - 12.f * hit, 0.f, 0.f);
        } else {
            float horn = b->legs.n && c->r->horn > 0. ? 1.f : 0.f; o.t = v3(0.f, s * (0.08f * back - (is == IS_FLY || is == IS_DRAGONFLY ? 0.09f : 0.17f) * hit) * m, high * (0.05f * back - (horn > 0.f ? 0.05f : is == IS_BEETLE ? 0.f : 0.10f) * hit)); o.lean = v3((-7.f * back + (is == IS_BEETLE ? 3.f : 6.f) * hit) * m - 5.f * jolt, 0.f, 0.f); swung(p, "head", (horn > 0.f ? 16.f * back - 24.f * hit : -13.f * back + 6.f * hit) * m, 0.f, 0.f);
            // With a horn it gets under and throws up.
            if (horn > 0.f) X(o.lean) -= 15.f * go(u, 0.42f, 0.50f) * (1.f - go(u, 0.60f, 0.90f)) * m;
            gaping(p, c, 1.05f * go(u, 0.05f, 0.22f) * (1.f - go(u, 0.385f, 0.42f)) - hit, 0.f);
            if (is == IS_ANT) for (size_t i = 1; i <= b->plates; i++) swung(p, rig_words(p->m, "abdomen_%zu", i), 6.f * hit * m, 0.f, 0.f);
        }
    } else if (!strcmp(w, "threaten")) {
        float up = go(u, 0.05f, 0.24f) * (1.f - go(u, 0.78f, 0.97f)), shake = up * sinf(u * 9.f * FTAU); alive(p, c, u, 2.f, 0.5f); gaping(p, c, 0.9f * up, 0.85f * up);
        if (is == IS_SCORPION) { o.t = v3(0.f, 0.02f * s * up, high * 0.20f * up); o.lean = v3(-6.f * up, 0.f, 0.f); both(p, "arm_1_*", 0.f, -26.f * up * m, 16.f * up * m); both(p, "arm_2_*", -10.f * up, 0.f, 0.f); for (size_t i = 1; i <= b->tail; i++) swung(p, rig_words(p->m, "tail_%zu", i), (i < 3 ? -7.f : 2.f) * up * m, 0.f, 0.5f * shake); }
        else if (is == IS_CRAB) { o.t = v3(0.f, 0.03f * s * up, high * 0.22f * up); o.lean = v3(-13.f * up * m, 1.5f * shake, 0.f); both(p, "arm_1_*", -20.f * up * m, -18.f * up * m, 30.f * up * m); both(p, "arm_2_*", -12.f * up, 0.f, 34.f * up * m); both(p, "hand_*", -12.f * up, 0.f, 26.f * up * m); }
        else if (is == IS_MANTIS) { o.t = v3(0.f, 0.02f * s * up, high * 0.10f * up); o.lean = v3(-9.f * up, 1.5f * shake, 0.f); swung(p, "neck", -10.f * up, 0.f, 0.f); both(p, "arm_1_*", -26.f * up * m, 34.f * up * m, 12.f * up * m); both(p, "arm_2_*", -22.f * up, 0.f, 26.f * up * m); both(p, "hand_*", -58.f * up * m, 0.f, 0.f); cased = 0.95f * up; }
        else if (eight) {
            o.t = v3(0.f, (is == IS_TARANTULA ? 0.17f : 0.11f) * s * up, high * 0.48f * up); o.lean = v3(-31.f * up * m, 1.6f * shake, 0.f); both(p, "palp_1_*", -30.f * up, 0.f, 12.f * up);
            EVERY(l, i) if (l->pair < 3) { float t = up * (l->pair == 1 ? 1.f : 0.72f) * m, d = l->right ? -1.f : 1.f; high_.p[i] = t + 0.05f * shake * d; }
        } else {
            o.t = v3(0.f, 0.02f * s * up, high * 0.22f * up); o.lean = v3(-10.f * up * m, 1.2f * shake, 0.f); swung(p, "head", -8.f * up * m, 0.f, 0.f);
            for (size_t i = 1; i <= b->plates; i++) swung(p, rig_words(p->m, "abdomen_%zu", i), (is == IS_ANT || buzzes ? 5.f : -3.f) * up * m, 0.f, 0.4f * shake);
            both(p, "feeler_1_*", -14.f * up, 0.f, 10.f * up); cased = is == IS_BEETLE ? 0.55f * up : up;
        }
        if (c->k->flies) { bool shows = is == IS_BUTTERFLY || is == IS_MOTH || is == IS_MANTIS; winged(p, b, (shows ? 1.f : is == IS_BEETLE ? 0.5f : 0.8f) * up, u * c->beats, shows ? 0.f : 0.35f * up, cased); }
    } else if (!strcmp(w, "hurt")) {
        float j = go(u, 0.f, 0.32f) * (1.f - go(u, 0.34f, 0.92f)) * m * (is == IS_DRAGONFLY ? 0.5f : 1.f), q = go(u, 0.f, 0.15f) * (1.f - go(u, 0.15f, 0.70f)) * m; alive(p, c, u, 1.f, 0.4f); // What carries its belly low is thrown back flat: none of it goes into the floor.
        const bool low = is == IS_BEETLE || is == IS_SCORPION || is == IS_WASP || is == IS_BEE || is == IS_MOTH || is == IS_BUTTERFLY; const float dip = low ? 0.35f : 1.f;
        o.t = v3(0.015f * s * j, 0.075f * s * j, high * (low ? 0.10f : -0.12f) * j); o.lean = v3((-8.f * j + 5.f * q * sinf(u * 24.f)) * dip, (low ? 5.f : 9.f) * j, -7.f * j); gaping(p, c, 0.8f * j, 0.7f * j); swung(p, "head", -10.f * j, 0.f, 8.f * j);
        both(p, "feeler_1_*", 24.f * j, 0.f, 12.f * j); both(p, "arm_1_*", -6.f * j, -8.f * j, 8.f * j); for (size_t i = 1; i <= b->plates; i++) swung(p, rig_words(p->m, "abdomen_%zu", i), (low ? 5.f : -12.f) / (float)b->plates * j, 0.f, 0.f); for (size_t i = 1; i <= b->tail; i++) swung(p, rig_words(p->m, "tail_%zu", i), -5.f * j, 0.f, 3.f * j);
        EVERY(l, i) if (l->pair == 1) { feet.p[i] = add(feet.p[i], mul(v3(0.f, 0.f, high * (is == IS_DRAGONFLY || is == IS_BUTTERFLY || is == IS_FLY ? 0.f : 0.22f)), j)); droop.p[i] = 0.4f * j; }
        if (c->k->flies) winged(p, b, 0.35f * j, u * 12.f, 0.15f * j, 0.4f * j);
    } else if (!strcmp(w, "dead")) {
        // Its legs give, it rolls over, they fold in, stretch once more, and that is all.
        float roll = is == IS_SCORPION ? 0.f : is == IS_BUTTERFLY ? 86.f : 180.f, sink = go(u, 0.02f, 0.26f), turned_ = go(u, 0.20f, 0.50f), fold = go(u, 0.24f, 0.62f), last = 0.35f * hold(u, 0.70f, 0.72f, 0.05f) + 0.18f * hold(u, 0.84f, 0.85f, 0.04f);
        alive(p, c, u, 3.f, 0.7f * (1.f - go(u, 0.35f, 0.75f))); gaping(p, c, 0.45f * go(u, 0.3f, 0.6f), 0.35f * go(u, 0.4f, 0.8f)); o.lean = v3(5.f * sink * (1.f - turned_) + (roll > 0.f ? 6.f : 0.f) * turned_, roll * turned_ - 6.f * kick(u, 0.50f, 0.12f), 14.f * turned_); o.curl = roll > 0.f ? fold - last : 0.f; o.t = v3(0.10f * s * turned_ * (roll > 0.f ? 1.f : 0.f), 0.f, 0.f);
        for (size_t i = 1; i <= b->plates; i++) swung(p, rig_words(p->m, "abdomen_%zu", i), is == IS_SCORPION ? 0.f : -(b->plates == 1 ? 6.f : 26.f / (float)b->plates) * fold, 0.f, 0.f);
        if (is == IS_MANTIS) swung(p, "neck", 38.f * turned_, 0.f, 0.f);
        if (is == IS_BUTTERFLY) for (size_t i = 0; i < b->wings.n; i++) turn(p, b->wings.p[i].bone, quat_axis(v3(0.f, 1.f, 0.f), rad((b->wings.p[i].right ? 1.f : -1.f) * 29.f * turned_)));
        // A tail falls out behind it.
        static const float FALL[5] = {-19.f, -23.f, -26.f, -30.f, -26.f}; for (size_t i = 1; i <= b->tail; i++) swung(p, rig_words(p->m, "tail_%zu", i), FALL[few(i - 1, 0, 4)] * go(u, 0.25f + 0.03f * (float)i, 0.62f + 0.03f * (float)i), 0.f, 7.f * fold);
        both(p, "feeler_1_*", 10.f * fold, 0.f, 14.f * fold); both(p, "arm_1_*", is == IS_MANTIS ? -22.f * fold : 0.f, is == IS_SCORPION ? 10.f * sink : 8.f * fold, is == IS_MANTIS ? 0.f : -14.f * fold); both(p, "palp_1_*", 20.f * fold, 0.f, -8.f * fold);
        EVERY(l, i) if (roll <= 0.f) feet.p[i] = add(feet.p[i], mul(sub(v3(X(l->hip), Y(l->hip), 0.f), v3(X(l->tip), Y(l->tip), 0.f)), 0.20f * fold));
        // Down to what it lies on, whichever side that is.
        Quat q = insect_turned(X(o.lean), Y(o.lean), Z(o.lean)); V3 at = b->bones.p[named(p->f, "trunk")].at; float lies = -under(c, q, at) - Z(at) * 1.f, hop = (is == IS_DRAGONFLY ? 0.50f : 0.10f) * s * sinf(FPI * withinf((u - 0.20f) / 0.30f, 0.f, 1.f)) * (roll > 0.f ? 1.f : 0.f); Z(o.t) = lies * go(u, 0.02f, 0.30f) + hop;
        if (c->k->flies) winged(p, b, (is == IS_BEETLE ? 0.03f : is == IS_BUTTERFLY ? 0.f : 0.30f) * fold, u * 9.f, 0.10f * hold(u, 0.25f, 0.45f, 0.08f), is == IS_BEETLE ? 0.03f * fold : 0.35f * fold);
    } else if (!strcmp(w, "jump")) {
        // Down on its legs, off, in the air for as long as that takes, and caught.
        float crouch = go(u, 0.f, 0.22f) * (1.f - go(u, 0.27f, 0.32f)), air = withinf((u - 0.30f) / 0.42f, 0.f, 1.f), up = 4.f * air * (1.f - air), catch_ = go(u, 0.72f, 0.78f) * (1.f - go(u, 0.82f, 1.f)); float height = c->lift; alive(p, c, u, 1.f, 0.3f);
        o.t = v3(0.f, 0.f, -high * 0.42f * crouch - high * 0.40f * catch_ + height * up); o.lean = v3(-14.f * go(u, 0.22f, 0.34f) * (1.f - go(u, 0.45f, 0.70f)) + 9.f * hold(u, 0.62f, 0.70f, 0.08f) - 4.f * crouch, 0.f, 0.f); o.air = 0.f;
        float hang = go(u, 0.31f, 0.38f) * (1.f - go(u, 0.60f, 0.71f));
        EVERY(l, i) { feet.p[i] = add(feet.p[i], v3(0.f, 0.f, 0.f)); Z(feet.p[i]) += height * up; (void)l; } o.air = hang; o.sway = is == IS_LOCUST || is == IS_MANTIS ? 0.f : 0.6f;
        if (c->ask->travel) root = v3(0.f, -c->speed * air, 0.f);
        if (is == IS_LOCUST) winged(p, b, 0.7f * hang, u * 14.f, 0.5f * hang, 0.7f * hang);
    } else {
        // In the air, its own length up: its legs hang as they stood once its feet are off the ground.
        bool fly = !strcmp(w, "fly"), off = !strcmp(w, "take_off"); float x = off ? u : 1.f - u, up = fly ? 1.f : go(x, 0.30f, 1.f), open = fly ? 1.f : go(x, 0.04f, 0.26f), beat = fly ? 1.f : go(x, 0.16f, 0.34f), pace = c->speed / mostf(2.2f * sqrtf(s), 1e-3f), lean = withinf(pace, 0.f, 1.5f) * (fly ? 1.f : 0.f); alive(p, c, u, 1.f, 0.35f);
        float loop = fly ? 1.f : 0.f, thrust = sinf(u * c->beats * FTAU) * (is == IS_BUTTERFLY || is == IS_MOTH ? 1.f : 0.25f);
        o.t = v3(0.030f * s * loop * wave(u, 1.f, 2.f, 0.2f), 0.024f * s * loop * wave(u, 1.f, 3.f, 0.5f), s * up + s * loop * (0.040f * wave(u, 1.f, 2.f, 0.f)) - 0.05f * s * thrust * beat * go(up, 0.05f, 0.5f) - high * 0.30f * (fly ? 0.f : hold(x, 0.14f, 0.24f, 0.10f)));
        o.lean = v3((is == IS_BEE || is == IS_WASP || is == IS_BEETLE ? -16.f : -5.f) * up + 22.f * lean * m, 3.f * loop * wave(u, 1.f, 2.f, 0.6f), 2.f * loop * wave(u, 1.f, 2.f, 0.1f)); o.air = up > 0.f ? go(up, 0.08f, 0.80f) : 0.f; o.off = go(up, 0.f, 0.26f); o.sway = 0.08f * wave(u, 1.f, 2.f, 0.f);
        for (size_t i = 1; i <= b->plates; i++) swung(p, rig_words(p->m, "abdomen_%zu", i), (is == IS_DRAGONFLY ? 0.f : 14.f / (float)b->plates) * -up + (is == IS_BUTTERFLY || is == IS_MOTH ? 1.4f : 0.3f) * thrust * beat, 0.f, 0.f);
        winged(p, b, open, u * c->beats, beat * mostf(m, 0.2f), open);
        if (c->ask->travel && fly) root = v3(X(root), -c->speed * u * c->seconds, 0.f);
    }
    // On a slope it keeps close to it, and hangs back a little from where its feet hold.
    if (!insect_aloft(w)) { Z(o.t) -= high * 0.08f * steep; Y(o.t) += 0.025f * s * sinf(rises) * (cosf(rises) >= 0.f ? 1.f : -1.f); }
    // On its way over it is its own legs that go with it, not the floor.
    bool over_ = !strcmp(w, "dead") && is != IS_SCORPION; size_t body = named(p->f, "trunk"), base = named(p->f, "root"); Hull h = {insect_turned(X(o.lean), Y(o.lean), Z(o.lean)), o.t, b->bones.p[body].at}; LIST(Held, Helds); Helds all = {0}; SIZED(p->m, all, n);
    EVERY(l, i) {
        Held k = {0}; if (insect_aloft(w)) Z(h.t) = leastf(Z(h.t), 0.15f * high);
        stands(l, over_ ? &(Hull){STILL, v3(0.f, 0.f, -0.35f * high * go(u, 0.02f, 0.26f)), h.at} : &h, feet.p[i], droop.p[i], &k);
        if (o.off > 0.f) k = mixed(k, (Held){0}, o.off);
        if (o.air > 0.f) k = mixed(k, trailed(l, (size_t)l->pair, o.sway), o.air);
        if (o.curl > 0.f) k = mixed(k, curled(l, 1.f), withinf(o.curl, 0.f, 1.f));
        if (high_.p[i] > 0.f) { const float bend[INSECT_LEG] = {0.24f, 0.10f, 0.42f, 0.40f}; k = mixed(k, lifted(l, l->pair == 1 ? 1.12f : 0.80f, bend, l->pair == 1 ? 0.10f : 0.25f), leastf(high_.p[i], 1.1f)); }
        all.p[i] = k;
    }
    EVERY(l, i) held(p, l, all.p[i]);
#undef EVERY
    V3 at = h.at; p->r[body] = quat_norm(quat_mul(ground, h.q)); p->t[body] = sub(quat_turn(ground, add(at, o.t)), at);
    p->r[base] = quat_norm(quat_mul(ground, quat_mul(faces, quat_inv(ground)))); p->t[base] = quat_turn(ground, root);
    if (!strcmp(w, "dead") || !strcmp(w, "jump") || insect_aloft(w)) {
        // Nothing of it goes through the floor as it rolls, or as its feet leave that.
        float low = 0.f; for (size_t i = 0; i < n; i++) { const InsectLeg *l = &b->legs.p[i]; Own f = own_of(p, named(p->f, l->foot)), k = own_of(p, named(p->f, l->limb[1])); V3 tip = add(f.b, quat_turn(f.a, sub(l->tip, l->ankle))); low = leastf(low, strcmp(w, "dead") != 0 ? Z(tip) - 0.012f * s * leastf(12.f * (1.f - Z(quat_turn(f.a, v3(0.f, 0.f, 1.f)))), 1.f) : leastf(Z(tip) - 0.012f * s, leastf(Z(f.b), Z(k.b)) - (is == IS_CRAB ? 0.045f : 0.012f) * s)); }
        if (!strcmp(w, "dead")) { Own h_ = own_of(p, named(p->f, "head")); low = leastf(low, Z(h_.b) - 0.07f * s); }
        Z(p->t[body]) -= low;
    }
}

/// Degrees about x, then y, then z that make a turn.
static D3 angles(Quat q) {
    double x = (double)q.c[0], y = (double)q.c[1], z = (double)q.c[2], w = (double)q.c[3], s = within(2. * (w * y - z * x), -1., 1.);
    D3 r = fabs(s) > 0.999999 ? (D3){{0., asin(s), 2. * dsignum(s) * atan2(-x, w)}} : (D3){{atan2(2. * (w * x + y * z), 1. - 2. * (x * x + y * y)), asin(s), atan2(2. * (w * z + x * y), 1. - 2. * (y * y + z * z))}};
    return (D3){{ddeg(r.c[0]), ddeg(r.c[1]), ddeg(r.c[2])}};
}
static bool still(D3 a, double e) { return fabs(a.c[0]) < e && fabs(a.c[1]) < e && fabs(a.c[2]) < e; }

/// How far every foot can go ahead and back from where it rests, the body as low and as high as it gets: no farther than `most_`.
static float stride(const Ctx *c, float most_) {
    float far = most_; const float high = c->b->high; size_t body = 0; while (strcmp(c->b->bones.p[body].name, "trunk") != 0) body++;
    for (size_t i = 0; i < c->b->legs.n; i++) FOR(float, s, 1.f, -1.f) FOR(float, z, 0.03f, -0.13f) {
        const InsectLeg *l = &c->b->legs.p[i]; Hull h = {STILL, v3(0.f, 0.025f * c->s * sinf(rad(s_of(c->ask->slope))), z * high), c->b->bones.p[body].at}; Held k; float lo = 0.f, hi = far;
        for (int r = 0; r < 9; r++) { float x = r ? (lo + hi) / 2.f : hi; if (stands(l, &h, add(l->tip, mul(v3(sinf(c->way), -cosf(c->way), 0.f), s * x)), 0.f, &k)) { lo = x; if (!r) break; } else hi = x; }
        far = lo;
    }
    return mostf(far, most_ * 0.15f);
}
/// How fast one goes that nobody hurries, metres a second; and how far a foot can go to either side of where it rests.
static void gait(Ctx *c, float *usual) {
    const InsectLegs *l = &c->b->legs; float reach = 0.f; size_t n = 0;
    for (size_t i = 0; i < l->n; i++) { reach += hypotf(X(l->p[i].tip) - X(l->p[i].hip), Y(l->p[i].tip) - Y(l->p[i].hip)); n++; }
    reach /= mostf((float)n, 1.f); *usual = 0.50f * sqrtf(9.81f * reach) * (c->k->is == IS_MANTIS || c->k->is == IS_BUTTERFLY || c->k->is == IS_MOTH ? 0.5f : 1.f);
    // Where its steps have to be short it goes slower, and does not patter.
    float longest = stride(c, reach * (c->k->legs == 2 ? 0.34f : 0.30f)); *usual = leastf(*usual, 2.f * longest / (0.55f * 0.60f * sqrtf(c->s)));
    float v = c->speed, turn_ = fabsf(c->spin) * reach * 1.6f, all = mostf(v + turn_, 1e-4f), pace = all / *usual, most_ = longest;
    // Slow: a wave of single steps. Fast: half of its feet at a time. Longer steps first, then quicker ones.
    c->duty = withinf(0.74f - 0.20f * pace, 0.50f, 0.74f); float half = most_ * withinf(powf(pace, 0.55f), 0.25f, 1.f); c->cycle = 2.f * half / (all * c->duty); c->half = v > 1e-6f ? v * c->cycle * c->duty / 2.f : 0.f; c->lift = (0.09f + 0.06f * leastf(pace, 1.f)) * (c->k->is == IS_FLY || c->k->is == IS_BEE || c->k->is == IS_WASP ? 0.6f : 1.f) * reach * mostf(c->much, 0.1f);
}

InsectMoved insect_moved(Mem *m, const RInsect *r, const InsectBuilt *b, const char *what, const InsectAsk *ask, double fps) {
    const InsectKind *k = insect_of_kind(r); float s = b->scale, slow = mostf(sqrtf(s), 0.75f), usual = 0.f; bool idle = !strcmp(what, "idle"), walk = !strcmp(what, "walk"), fly = !strcmp(what, "fly"), jump = !strcmp(what, "jump"); size_t many = b->bones.n;
    Ctx c = {.r = r, .b = b, .k = k, .what = what, .ask = ask, .s = s, .much = s_of(ask->much), .spin = rad(s_of(ask->turn)), .way = rad(ask->has_way ? s_of(ask->way) : k->is == IS_CRAB ? 90.f : 0.f)}; InsectMoved out = {.looped = idle || walk || fly}; Ids none = {0}; (void)none;
    c.speed = 0.f; gait(&c, &usual); c.speed = ask->has_speed ? s_of(ask->speed) : fly ? 0.f : ask->turn != 0. && !ask->has_way ? 0.f : usual; if (walk && c.speed <= 0.f && c.spin == 0.f) c.speed = usual * 0.2f;
    if (walk) gait(&c, &usual);
    float one = idle ? 5.f : walk ? c.cycle : !strcmp(what, "strike") ? 1.25f * slow : !strcmp(what, "threaten") ? 2.2f * slow : !strcmp(what, "hurt") ? 0.70f * slow : !strcmp(what, "dead") ? 2.3f * slow : fly ? 1.f : jump ? 1.f : !strcmp(what, "land") ? 1.45f * slow : 1.2f * slow;
    if (jump) {
        // How long it is in the air is how high it goes.
        c.lift = (k->is == IS_LOCUST ? 1.5f : 0.75f) * s * mostf(c.much, 0.1f); float air = 2.f * sqrtf(2.f * c.lift / 9.81f); one = air / 0.42f; if (!ask->has_speed) c.speed = 2.2f * s * mostf(c.much, 0.1f); else c.speed *= air;
    }
    float rounds = walk && ask->has_seconds ? mostf(roundf((float)ask->seconds / one), 1.f) : 1.f, long_ = ask->has_seconds ? (float)ask->seconds : one;
    // Whole frames, so that a loop meets itself.
    size_t n = most_of(place(round((double)long_ * fps)), 2), *up = NULL, cap = 0; out.seconds = (double)n / fps; c.seconds = (float)out.seconds; c.cycle = walk ? c.seconds / rounds : c.cycle;
    if (walk && c.speed > 1e-6f) c.half = c.speed * c.cycle * c.duty / 2.f;
    // As fast as its wings may beat and still be seen to: four frames for each.
    { float hz = (k->is == IS_BUTTERFLY ? 5.f : k->is == IS_MOTH ? 8.f : k->is == IS_LOCUST || k->is == IS_MANTIS || k->is == IS_BEETLE ? 11.f : 14.f) * powf(0.5f / s, 0.35f); c.beats = mostf(roundf(leastf(hz, (float)fps / 4.f) * c.seconds), 1.f); }
    // Of its trunk some places, to know what it lies on.
    for (size_t i = 0; i < b->parts.n; i++) { const InsectPart *p = &b->parts.p[i]; bool trunk = !strcmp(p->bone, "trunk") || !strcmp(p->bone, "waist") || !strncmp(p->bone, "abdomen_", 8) || !strncmp(p->bone, "case_", 5); if (trunk && p->stuff != INSECT_CLAW) for (size_t j = 0; j < p->pts.n; j += 7) PUSH(m, c.heavy, p->pts.p[j]); }
    Frame f = {.bones = &b->bones, .slots = 16}; while (f.slots < many * 2) f.slots *= 2;
    f.row = mem_grow(m, NULL, &cap, f.slots, sizeof *f.row); for (size_t i = 0; i < many; i++) f.row[slot_of(&f, b->bones.p[i].name)] = (uint32_t)i + 1;
    cap = 0; up = mem_grow(m, NULL, &cap, many + 1, sizeof *up); f.up = up; for (size_t j = 0; j < many; j++) up[j] = b->bones.p[j].parent ? named(&f, b->bones.p[j].parent) : NO_BONE;
    InsectTracks all = {0}; SIZED(m, all, many); Quats r_ = {0}; V3s t_ = {0}; D3s last = {0}; SIZED(m, r_, many); SIZED(m, t_, many); SIZED(m, last, many);
    for (size_t j = 0; j < many; j++) { all.p[j] = (InsectTrack){.bone = b->bones.p[j].name}; SIZED(m, all.p[j].keys, n + 1); }
    for (size_t i = 0; i <= n; i++) {
        // A loop's last frame is its first.
        float x = (float)i / (float)n * rounds, u = walk && ask->travel ? x : out.looped ? x - floorf(x) : x;
        for (size_t j = 0; j < many; j++) { r_.p[j] = STILL; t_.p[j] = v3(0.f, 0.f, 0.f); }
        Mem work; mem_open(&work); Body p = {&f, r_.p, t_.p, &work}; frame(&p, &c, u); mem_close(&work);
        for (size_t j = 0; j < many; j++) {
            D3 e = angles(r_.p[j]), rot, at;
            // The same turn, written near the last.
            if (i) for (int q = 0; q < 3; q++) e.c[q] += round((last.p[j].c[q] - e.c[q]) / 360.) * 360.;
            last.p[j] = e;
            for (int q = 0; q < 3; q++) { rot.c[q] = round(e.c[q] * 1e4) / 1e4; at.c[q] = round((double)t_.p[j].c[q] * 1e7) / 1e7; }
            all.p[j].keys.p[i] = (InsectKey){(double)i / fps, true, true, rot, at};
        }
    }
    for (size_t j = 0; j < many; j++) {
        InsectKeys keys = all.p[j].keys; bool turns = false, goes = false;
        for (size_t i = 0; i < keys.n; i++) { turns |= !still(keys.p[i].rot, 1e-3); goes |= !still(keys.p[i].at, 1e-7); }
        if (!turns && !goes) continue;
        for (size_t i = 0; i < keys.n; i++) { InsectKey *q = &keys.p[i]; if (!turns) q->rot = (D3){{0., 0., 0.}}; if (!goes) q->at = (D3){{0., 0., 0.}}; q->turns = turns; q->goes = goes; }
        PUSH(m, out.keys, all.p[j]);
    }
#define CUE_(what_, at_, bone_) PUSH(m, out.cues, ((InsectCue){what_, (double)(at_) * out.seconds, bone_}))
    if (walk) {
        int last_ = 0; for (size_t i = 0; i < b->legs.n; i++) last_ = b->legs.p[i].pair > last_ ? b->legs.p[i].pair : last_;
        // Each foot as it comes down, where the sound of it is wanted.
        for (size_t i = 0; i < b->legs.n; i++) { const InsectLeg *l = &b->legs.p[i]; float at = euclid((float)(last_ - l->pair) * (1.f - c.duty) + (l->right ? 0.5f : 0.f) - c.duty, 1.f); for (int q = 0; q < (int)rounds; q++) CUE_("footstep", ((float)q + at) / rounds, l->foot); }
    } else if (!strcmp(what, "strike")) CUE_("strike", k->is == IS_SCORPION ? 0.48f : 0.405f, k->is == IS_SCORPION || k->is == IS_BEE || k->is == IS_WASP ? "sting" : k->arms ? "hand_r" : "head");
    else if (!strcmp(what, "threaten")) CUE_("hiss", 0.16f, "head"); else if (!strcmp(what, "dead")) { CUE_("die", 0.06f, "trunk"); CUE_("fall", 0.50f, "trunk"); } else if (jump) { CUE_("jump", 0.30f, "trunk"); CUE_("land", 0.72f, "trunk"); }
    else if (fly) CUE_("wings", 0.f, "trunk"); else if (!strcmp(what, "take_off")) { CUE_("wings", 0.16f, "trunk"); CUE_("take_off", 0.30f, "trunk"); } else if (!strcmp(what, "land")) CUE_("land", 0.70f, "trunk");
#undef CUE_
    return out;
}

/// When it is in the air, and from when on it lies: no foot is asked to stand then. Told by its cues, which go with a clip that is cut or slowed.
void insect_borne(Mem *m, const Figure *f, Clip *c) {
    if (rig_joint(f, "trunk") == NO_BONE || rig_joint(f, "coxa_2_l") == NO_BONE || rig_joint(f, "femur_3_r") == NO_BONE) return;
    float end = c->fps > 0.f ? (float)c->frames.n / c->fps : 0.f, off = -1.f;
    BorneTimes in = AGAIN(c->roam.borne); V2s down = AGAIN(c->tossed);
    for (size_t i = 0; i < c->events.n; i++) {
        const char *n = c->events.p[i].name; float t = c->events.p[i].t;
        if (!strcmp(n, "die")) PUSH(m, down, ((V2){{t, 1e6f}}));
        else if (!strcmp(n, "jump")) off = t;
        else if (!strcmp(n, "take_off")) PUSH(m, in, ((BorneTime){t, end + 0.1f, BORNE_AIR}));
        else if (!strcmp(n, "land")) { if (off >= 0.f) PUSH(m, down, ((V2){{off, t}})); else PUSH(m, in, ((BorneTime){0.f, t, BORNE_AIR})); off = -1.f; }
        else if (!strcmp(n, "wings") && t <= 0.f) PUSH(m, in, ((BorneTime){0.f, end + 0.1f, BORNE_AIR}));
    }
    c->roam.borne = in; c->tossed = down;
}

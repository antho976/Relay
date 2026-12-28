// The body below the head as MakeHuman's artists made it (assets/body, CC0): one skin for each sex, three ages, three builds and three
// weights, mixed as a recipe says, laid on our bones limb by limb, and known by how far off it is, as the rest of the field is.
#include <float.h>
#include <stdlib.h>
#include "human/files.h"
#include "human/make.h"

/// How often what holds a point is evened out with what holds those beside it.
enum { ROUNDS = 5 };
/// Places in the file's list of parts: the palm's four, then five fingers of three; and in that of its joints: five of four, thumb first, its
/// three joints and its end; the big toe's three, then four toes of four.
enum { TRUNK, NECK, HEAD, CLAVICLE, UPPER, LOWER, HAND, PALM, FINGER = 11, THIGH = 26, CALF, FOOT, PARTS = 34 };
enum { J_NECK, J_HEAD, J_SHOULDER, J_ELBOW, J_WRIST, J_HIP, J_KNEE, J_ANKLE, J_FINGER, J_TOE = 28 };

/// Which parts hold a point, and how much, in the order they were found.
typedef struct { uint8_t n, of[PARTS]; float much[PARTS]; } Held;
LIST(Held, Helds);
typedef struct { Quads faces; Helds by, own; V3s at; size_t points, shapes; const unsigned char *off; float step; } Base;

static uint32_t u32_at(size_t i) {
    const unsigned char *p = human_body_file.p;
    if (i + 4 > human_body_file.n) give_up("the body's file ends too soon");
    return p[i] | (uint32_t)p[i + 1] << 8 | (uint32_t)p[i + 2] << 16 | (uint32_t)p[i + 3] << 24;
}
static float f32_at(size_t i) { uint32_t u = u32_at(i); float f; memcpy(&f, &u, 4); return f; }
static inline int32_t i16_at(const unsigned char *p) { int32_t x = p[0] | p[1] << 8; return x >= 32768 ? x - 65536 : x; }
static void hold(Held *h, uint8_t of, float much) {
    for (int i = 0; i < h->n; i++) if (h->of[i] == of) { h->much[i] += much; return; }
    if (h->n >= PARTS) give_up("the body's file has more parts than a body");
    h->of[h->n] = of;
    h->much[h->n++] = much;
}
typedef struct { const Base *b; Helds to; const Ats *from; const Ids *near; } Evening;
static void even_out(void *of, size_t from, size_t to) {
    const Evening *e = of;
    for (size_t v = from; v < to; v++) {
        Held w = AT(e->b->by, v);
        for (int i = 0; i < w.n; i++) w.much[i] *= 0.5f;
        size_t a = AT(*e->from, v), z = AT(*e->from, v + 1);
        for (size_t x = a; x < z; x++) {
            const Held *o = &AT(e->b->by, AT(*e->near, x));
            for (int i = 0; i < o->n; i++) hold(&w, o->of[i], o->much[i] * 0.5f / (float)(z - a));
        }
        AT(e->to, v) = w;
    }
}
static int by_number(const void *a, const void *b) { uint64_t x, y; memcpy(&x, a, 8); memcpy(&y, b, 8); return x < y ? -1 : x > y; }
LIST(uint64_t, Longs);
static Base base_new(Mem *m, unsigned threads) {
    const unsigned char *p = human_body_file.p;
    size_t n = u32_at(4), nf = u32_at(8), nj = u32_at(12), ns = u32_at(20), i = 28;
    Base b = {.points = n, .shapes = ns, .step = f32_at(24)};
    if (i + nf * 8 + n * 8 + (n + nj) * (12 + 6 * ns) > human_body_file.n) give_up("the body's file ends too soon");
    Longs pairs = {0};
    SIZED(m, b.faces, nf);
    for (size_t f = 0; f < nf; f++) for (size_t k = 0; k < 4; k++) {
        const unsigned char *q = p + i + (f * 4 + k) * 2;
        AT(b.faces, f).v[k] = q[0] | (uint32_t)q[1] << 8;
        if (AT(b.faces, f).v[k] >= n) give_up("a face of the body's file has no such point");
    }
    i += nf * 8;
    SIZED(m, b.by, n);
    for (size_t v = 0; v < n; v++) {
        Held h = {0};
        for (size_t k = 0; k < 4; k++) {
            uint8_t of = p[i + v * 4 + k], much = p[i + n * 4 + v * 4 + k];
            if (!much) continue;
            if (of >= PARTS) give_up("the body's file has more parts than a body");
            h.of[h.n] = of;
            h.much[h.n++] = (float)much / 255.f;
        }
        AT(b.by, v) = h;
    }
    b.own = (Helds){0};
    SIZED(m, b.own, n);
    copy(b.own.p, b.by.p, n * sizeof *b.by.p);
    // They are laid on limbs that lie otherwise than their own: over a longer way than a bent joint wants, or a web folds.
    for (size_t f = 0; f < nf; f++) for (size_t k = 0; k < 4; k++) {
        uint64_t x = AT(b.faces, f).v[k], y = AT(b.faces, f).v[(k + 1) % 4];
        PUSH(m, pairs, x << 32 | y);
        PUSH(m, pairs, y << 32 | x);
    }
    qsort(pairs.p, pairs.n, sizeof *pairs.p, by_number);
    Ats start = {0};
    Ids near = {0};
    SIZED(m, start, n + 1);
    for (size_t v = 0, x = 0; v < n; v++) {
        AT(start, v) = near.n;
        for (; x < pairs.n && AT(pairs, x) >> 32 == v; x++) if (!x || AT(pairs, x) != AT(pairs, x - 1)) PUSH(m, near, (uint32_t)AT(pairs, x));
    }
    AT(start, n) = near.n;
    Helds next = {0};
    SIZED(m, next, n);
    for (int r = 0; r < ROUNDS; r++) {
        Evening e = {&b, next, &start, &near};
        share(n, 512, threads, even_out, &e);
        Helds t = b.by;
        b.by = next;
        next = t;
    }
    i += n * 8;
    for (size_t v = 0; v < n + nj; v++) PUSH(m, b.at, v3(f32_at(i + v * 12), f32_at(i + v * 12 + 4), f32_at(i + v * 12 + 8)));
    b.off = p + i + (n + nj) * 12;
    return b;
}

typedef struct { size_t of; float much; } Much;
LIST(Much, Muchs);
static void between(float x, float out[3]) {
    x = x * 2.f - 1.f;
    out[0] = x < 0.f ? -x : 0.f;
    out[1] = x < 0.f ? 1.f + x : 1.f - x;
    out[2] = x < 0.f ? 0.f : x;
}
/// How much of each of its shapes a recipe asks for.
static Muchs shares(Mem *mem, const HumanRecipe *h) {
    float masc = (float)within(h->masc, 0., 1.), young = withinf((20.f - (float)h->age) / 9.f, 0.f, 1.f), old = withinf(((float)h->age - 32.f) / 50.f, 0.f, 1.f);
    // Its least of each together is a famine's, not a slim person's. A half of it is one who uses his body, which is past the file's middle,
    // and the most is past the file's strongest: it was made of everybody. The file's heaviest is stout; ours is half as far again. A child
    // has neither.
    float m = (float)h->muscle, w = (float)least(h->weight, 1.), fat = mostf(2.f * w - 1.f, 0.f);
    // Under fat less of the usual muscle is seen, and all of a strong one's.
    float strong = (m < 0.5f ? 0.12f + (1.20f + 0.10f * masc) * m : 0.72f + 0.05f * masc + (0.9f - 0.45f * young) * (m - 0.5f)) - 0.22f * fat * (1.f - m);
    float heavy = w < 0.5f ? 0.14f + 0.72f * w : 0.5f + (1.75f - 0.6f * young) * (w - 0.5f), muscle[3], weight[3];
    between(withinf(strong, 0.f, 1.f), muscle);
    between(withinf(heavy, 0.f, 1.f), weight);
    // What goes past the file's ends goes on by each alone: the two together, twice as far, are no body.
    float more[2] = {2.f * mostf(strong - 1.f, 0.f), 2.f * mostf(heavy - 1.f, 0.f)}, sex[2] = {1.f - masc, masc}, age[3] = {young, (1.f - young) * (1.f - old), old * (1.f - young)};
    Muchs out = {0};
    for (size_t s = 0; s < 2; s++) for (size_t g = 0; g < 3; g++) for (size_t x = 0; x < 3; x++) for (size_t y = 0; y < 3; y++) {
        float past = x == 2 && y == 1 ? more[0] : x == 1 && y == 2 ? more[1] : x == 1 && y == 1 ? -more[0] - more[1] : 0.f, much = sex[s] * age[g] * (muscle[x] * weight[y] + past);
        if (fabsf(much) > 1e-4f) PUSH(mem, out, (Much){((s * 3 + g) * 3 + x) * 3 + y, much});
    }
    // What a heavy one carries in front: a man most of it, a woman more on her hips, and either the more with years.
    if (fat > 0.f) PUSH(mem, out, (Much){54, powf(fat, 1.4f) * (0.46f + 0.44f * masc) * (1.f - 0.6f * young) * (1.f + 0.3f * old) * (1.f - 0.4f * (float)h->muscle)});
    return out;
}

/// A limb's own directions: along it, and which of its sides is which.
typedef struct { V3 a, axes[3]; float far; } Way;
static Way way_of(V3 a, V3 b, V3 roll) {
    V3 d = sub(b, a), x = unit(d), z = unit(sub(roll, mul(x, dot(roll, x))));
    return (Way){a, {x, cross(z, x), z}, len(d)};
}
/// A limb of the file's laid on one of ours: as long as ours, `wide` times as thick.
typedef struct { bool is; Way from, to; float wide; } Laid;
static V3 laid_on(const Laid *l, V3 p) {
    V3 d = sub(p, l->from.a), s = l->to.a;
    float q[3] = {dot(d, l->from.axes[0]) * l->to.far / l->from.far, dot(d, l->from.axes[1]) * l->wide, dot(d, l->from.axes[2]) * l->wide};
    for (int k = 0; k < 3; k++) s = add(s, mul(l->to.axes[k], q[k]));
    return s;
}
/// A line through some places in order.
static float through(float x, const float (*at)[2], size_t n) {
    size_t i = 0;
    while (i + 2 < n && !(x < at[i + 1][0])) i++;
    return at[i][1] + (at[i + 1][1] - at[i][1]) * (x - at[i][0]) / (at[i + 1][0] - at[i][0]);
}

/// All that says where a place of the file's skin goes.
typedef struct {
    const Base *base;
    Muchs shares;
    V3s at;                                                        // the file's skin and joints mixed
    float g, tall[3][2], across[6][2], deep[3][2];
    V3 shift, shoulder, neck, head, top, own_ankle, own_ball, ankle;
    float floor, kf, reach, wide;
    Laid to[PARTS];
    V3s laid;
    Digits d;
    float k;
    Ids of, whose;
    V3s by;
} Laying;
static V3 on_trunk(const Laying *w, V3 p) {
    return v3(p.c[0] * (0.35f * w->g + 0.65f * through(p.c[2], w->across, 6)), p.c[1] * w->g + through(p.c[2], w->deep, 3), through(p.c[2], w->tall, 3));
}
static V3 on_foot(const Laying *w, V3 p) {
    float y = w->own_ankle.c[1] - p.c[1], all = w->own_ankle.c[1] - w->own_ball.c[1];
    y = y < 0.f ? y * w->kf : y < all ? y * w->reach / all : w->reach + (y - all) * w->kf;
    return v3(w->ankle.c[0] + (p.c[0] - w->own_ankle.c[0]) * w->kf * 0.975f, w->ankle.c[1] - y, (p.c[2] - w->floor) * w->kf);
}
/// As far as it goes, and beyond the first bound ever less.
static float at_most(float x, float from, float more) { return x < from ? x : from + more * (1.f - expf(-(x - from) / more)); }
static V3 on_column(const Laying *w, V3 p) {
    float y = w->neck.c[1] + (w->head.c[1] - w->neck.c[1]) * withinf((p.c[2] - w->neck.c[2]) / (w->head.c[2] - w->neck.c[2]), 0.f, 1.f);
    float r = mostf(hypotf(p.c[0], p.c[1] - y), 1e-6f), k = at_most(r, w->wide, 0.12f * w->wide) / r;
    return on_trunk(w, v3(p.c[0] * k, y + (p.c[1] - y) * k, at_most(p.c[2], w->top.c[2], 0.07f)));
}
static void mix_shapes(void *of, size_t from, size_t to) {
    const Laying *w = of;
    size_t all = w->base->at.n;
    for (size_t v = from; v < to; v++) for (size_t k = 0; k < 3; k++) {
        float sum = -0.f;
        for (size_t s = 0; s < w->shares.n; s++) sum += (float)i16_at(w->base->off + ((AT(w->shares, s).of * all + v) * 3 + k) * 2) * AT(w->shares, s).much;
        AT(w->at, v).c[k] = AT(w->base->at, v).c[k] + sum * w->base->step;
    }
}
static void lay_points(void *of, size_t from, size_t to) {
    const Laying *w = of;
    for (size_t v = from; v < to; v++) {
        V3 p = AT(w->at, v), q = {{0}};
        const Held *h = &AT(w->base->by, v);
        for (int i = 0; i < h->n; i++) {
            if (!(h->much[i] > 0.f)) continue;
            uint8_t k = h->of[i];
            V3 x = k == TRUNK || k == NECK ? on_trunk(w, p) : k == CLAVICLE ? add(on_trunk(w, p), mul(w->shift, withinf(p.c[0] / w->shoulder.c[0], 0.f, 1.f)))
                : k == HEAD ? on_column(w, p) : k >= FOOT ? on_foot(w, p) : w->to[k].is ? laid_on(&w->to[k], p) : p;
            q = add(q, mul(x, h->much[i]));
        }
        if (AT(w->base->at, v).c[0] == 0.f) q.c[0] = 0.f;
        AT(w->laid, v) = q;
    }
}
static void part_fingers(void *of, size_t from, size_t to) {
    const Laying *w = of;
    for (size_t x = from; x < to; x++) {
        V3 p = AT(w->laid, AT(w->of, x)), near = p;
        uint32_t i = AT(w->whose, x);
        const Digit *d = &w->d.c[i];
        float best = 0.f, far = 0.f;
        for (int n = 0; n < 3; n++) {
            V3 a = d->at[n], e = sub(d->at[n + 1], a), q = add(a, mul(e, withinf(dot(sub(p, a), e) / dot(e, e), 0.f, 1.f)));
            float l = len(sub(p, q));
            if (!n || rank(l) < rank(best)) { best = l; near = q; }
        }
        bool some = false;
        for (size_t y = 0; y < w->of.n; y++) {
            uint32_t o = AT(w->whose, y);
            if (o + 1 != i && i + 1 != o) continue;
            float l = len(sub(p, AT(w->laid, AT(w->of, y))));
            if (!some || rank(l) < rank(far)) far = l;
            some = true;
        }
        V3 own = sub(near, p);
        AT(w->by, x) = some ? mul(own, leastf(mostf(0.0052f * w->k - far, 0.f) * 0.5f / mostf(len(own), 1e-6f), 0.12f)) : (V3){{0}};
    }
}
static float held_by(const Held *h, int from, int to) {
    float s = -0.f;
    for (int i = 0; i < h->n; i++) if (h->of[i] >= from && h->of[i] < to) s += h->much[i];
    return s;
}
#define LIMB(a, c, r, x, y, q, wide) (Laid){true, way_of(a, c, r), way_of(x, y, q), wide}

Mould mould_new(Mem *m, const HumanRecipe *h, SkelBones b, unsigned threads) {
    Base base = base_new(m, threads);
    size_t all = base.at.n, points = base.points;
    Laying w = {.base = &base, .shares = shares(m, h)};
    for (size_t i = 0; i < w.shares.n; i++) if (AT(w.shares, i).of >= base.shapes) give_up("the body's file has too few shapes");
    SIZED(m, w.at, all);
    share(all, 256, threads, mix_shapes, &w);
    const V3 *j = SPAN(w.at, points, all - points);
    if (all - points < J_TOE + 19) give_up("the body's file has too few joints");
    // ---- how large it is, and how large ours is
    float s = body_scale(b), low_ = FLT_MAX;
    for (size_t v = 0; v < points; v++) low_ = leastf(low_, AT(w.at, v).c[2]);
    w.floor = low_;
    float g = s / ((j[J_SHOULDER].c[2] - low_) / 1.41f);
    w.g = g;
    V3 arm = body_bone(b, "upperarm_l"), elbow = body_bone(b, "lowerarm_l"), wrist = body_bone(b, "hand_l"), thigh = body_bone(b, "thigh_l"), knee = body_bone(b, "calf_l"), ankle = body_bone(b, "foot_l"), ball = body_bone(b, "ball_l"), head = body_bone(b, "head");
    // ---- the trunk: by height from the hips to the shoulders to the head, as wide as its bones
    V3 hip = j[J_HIP], shoulder = j[J_SHOULDER], neck = j[J_NECK], top = lerp(neck, j[J_HEAD], 0.16f);
    const float tall[3][2] = {{hip.c[2], thigh.c[2]}, {shoulder.c[2], arm.c[2]}, {top.c[2], head.c[2]}};
    const float across[6][2] = {{hip.c[2] - 0.10f, thigh.c[0] / hip.c[0]}, {hip.c[2] + 0.04f, thigh.c[0] / hip.c[0]}, {shoulder.c[2] - 0.12f, arm.c[0] / shoulder.c[0]}, {shoulder.c[2], arm.c[0] / shoulder.c[0]}, {neck.c[2] - 0.02f, g}, {neck.c[2] + 1.f, g}};
    const float deep[3][2] = {{hip.c[2], thigh.c[1] - hip.c[1]}, {shoulder.c[2] - 0.12f, 0.5f * (arm.c[1] - shoulder.c[1])}, {top.c[2], head.c[1] - top.c[1]}};
    memcpy(w.tall, tall, sizeof tall);
    memcpy(w.across, across, sizeof across);
    memcpy(w.deep, deep, sizeof deep);
    w.shoulder = shoulder;
    w.neck = neck;
    w.head = j[J_HEAD];
    w.top = top;
    w.shift = sub(arm, on_trunk(&w, shoulder));
    // ---- limbs
    V3 ahead = v3(0.f, -1.f, 0.f);
    HandFrame f = hand_frame(b);
#define FINGER_AT(i, n) j[J_FINGER + (i) * 4 + (n)]
    float middle = 0.f;
    for (int n = 0; n < 3; n++) middle += len(sub(FINGER_AT(2, n + 1), FINGER_AT(2, n)));
    V3 mid = FINGER_AT(2, 0);
    // Our wrist is where the hand begins, theirs a little up the arm: as far from the knuckle as a palm is beside a finger.
    V3 own_wrist = add(mid, mul(unit(sub(j[J_WRIST], mid)), middle * 0.0855f / 0.0973f));
    float kh = f.k * 0.0973f / middle;
    V3 side = sub(FINGER_AT(4, 0), FINGER_AT(1, 0)), own_long = unit(sub(mid, own_wrist)), own_up = unit(cross(own_long, side));
    w.d = hand_digits(h, b);
    w.k = f.k;
    w.to[UPPER] = LIMB(shoulder, j[J_ELBOW], own_up, arm, elbow, f.up, g);
    w.to[LOWER] = LIMB(j[J_ELBOW], own_wrist, own_up, elbow, wrist, f.up, 0.5f * (g + kh));
    w.to[HAND] = LIMB(own_wrist, mid, own_up, wrist, w.d.c[2].at[0], f.up, kh);
    for (int i = 1; i < 5; i++) w.to[PALM + i - 1] = LIMB(own_wrist, FINGER_AT(i, 0), own_up, wrist, w.d.c[i].at[0], f.up, kh);
    // How a thumb is turned: its nail faces across to the little finger and out of the hand's back in the hand of the file, as the hand's own
    // directions have it.
    V3 own_side = unit(sub(side, mul(own_long, dot(side, own_long)))), nail = add(mul(own_side, -0.985f), mul(own_up, -0.17f));
    for (int i = 0; i < 5; i++) for (int n = 0; n < 3; n++) {
        const Digit *d = &w.d.c[i];
        w.to[FINGER + i * 3 + n] = LIMB(FINGER_AT(i, n), FINGER_AT(i, n + 1), i ? own_up : nail, d->at[n], d->at[n + 1], d->nail, kh);
    }
    float girth = g * sqrtf((float)h->hips);
    w.to[THIGH] = LIMB(hip, j[J_KNEE], ahead, thigh, knee, ahead, girth);
    w.to[CALF] = LIMB(j[J_KNEE], j[J_ANKLE], ahead, knee, ankle, ahead, girth);
    // ---- the foot stands on the floor, straight ahead: its ball on our ball's bone, the rest as it is
    float heel = FLT_MAX, toes = -FLT_MAX;
    for (size_t v = 0; v < points; v++) if (held_by(&AT(base.by, v), FOOT, 256) > 0.5f) { heel = leastf(heel, AT(w.at, v).c[1]); toes = mostf(toes, AT(w.at, v).c[1]); }
    w.kf = foot_size(h, b, s) * 0.265f / (toes - heel);
    w.own_ankle = j[J_ANKLE];
    w.own_ball = j[J_TOE + 3];
    w.ankle = ankle;
    w.reach = (ankle.c[1] - ball.c[1]) + 0.004f * s;
    // ---- what is left of its head is the neck gone on up inside ours: no wider than it is half way, and soon at its end
    float low = lerp(neck, j[J_HEAD], 0.25f).c[2], high = lerp(neck, j[J_HEAD], 0.75f).c[2];
    w.wide = 0.02f;
    for (size_t v = 0; v < points; v++) {
        const Held *o = &AT(base.own, v);
        bool of = false;
        for (int i = 0; i < o->n; i++) of |= o->of[i] == NECK && o->much[i] > 0.5f;
        if (of && AT(w.at, v).c[2] >= low && AT(w.at, v).c[2] < high) w.wide = mostf(w.wide, AT(w.at, v).c[0]);
    }
    SIZED(m, w.laid, points);
    share(points, 128, threads, lay_points, &w);
    // ---- two fingers side by side leave air between them, or the skin made from them has them as one
    for (size_t v = 0; v < points; v++) for (int i = 1; i < 5; i++) if (held_by(&AT(base.own, v), FINGER + 3 * i, FINGER + 3 * i + 3) > 0.8f) {
        PUSH(m, w.of, (uint32_t)v);
        PUSH(m, w.whose, (uint32_t)i);
        break;
    }
    SIZED(m, w.by, w.of.n);
    for (int turn = 0; turn < 3; turn++) {
        share(w.of.n, 32, threads, part_fingers, &w);
        for (size_t x = 0; x < w.of.n; x++) { V3 *p = &AT(w.laid, AT(w.of, x)); *p = add(*p, AT(w.by, x)); }
    }
    Mould o = {.at = w.laid, .faces = base.faces};
    for (size_t v = 0; v < points; v++) {
        const Held *t = &AT(base.by, v), *own = &AT(base.own, v);
        float fine = -0.f;
        for (int i = 0; i < t->n; i++) if ((t->of[i] >= HAND && t->of[i] < THIGH) || t->of[i] >= FOOT) fine += t->much[i];
        PUSH(m, o.fine, fine > 0.3f);
        Six x = {{0}};
        for (int i = 0; i < own->n; i++) {
            if (own->of[i] >= UPPER && own->of[i] < THIGH) x.c[5] += own->much[i];
            if (own->of[i] >= FINGER && own->of[i] < THIGH) x.c[(own->of[i] - FINGER) / 3] += own->much[i];
        }
        PUSH(m, o.fingers, x);
    }
    for (int i = 0; i < 5; i++) for (int n = 0; n < 4; n++) {
        // The big one has a joint fewer: half way along its first bone stands for it.
        if (i) o.toes[i][n] = on_foot(&w, j[J_TOE + 3 + (i - 1) * 4 + n]);
        else o.toes[i][n] = n == 1 ? lerp(on_foot(&w, j[J_TOE]), on_foot(&w, j[J_TOE + 1]), 0.5f) : on_foot(&w, j[J_TOE + (n ? n - 1 : 0)]);
    }
    return o;
}

typedef struct { uint64_t ends, of; } Rim;                          // an edge's two points, the lesser first; its face and which side of it
LIST(Rim, Rims);
static int by_ends(const void *a, const void *b) {
    const Rim *x = a, *y = b;
    return x->ends != y->ends ? (x->ends < y->ends ? -1 : 1) : x->of < y->of ? -1 : x->of > y->of;
}
static Six mean(const Mould *o, const uint32_t *v, int n) {
    Six r;
    for (int k = 0; k < 6; k++) {
        float s = -0.f;
        for (int i = 0; i < n; i++) s += AT(o->fingers, v[i]).c[k];
        r.c[k] = s / (float)n;
    }
    return r;
}
/// Each face made four, and rounder (Catmull and Clark's way); the edge down the middle stays in the middle.
Mould mould_rounder(Mem *m, const Mould *o) {
    size_t n = o->at.n, nf = o->faces.n;
    Mould r = {0};
    memcpy(r.toes, o->toes, sizeof r.toes);
    V3s faces = {0}, sum = {0}, round_ = {0};
    Floats count = {0}, many = {0};
    Edges rim = {0};
    Quads of = {0};
    Rims edges = {0};
    SIZED(m, edges, nf * 4);
    SIZED(m, of, nf);
    SIZED(m, sum, n);
    SIZED(m, round_, n);
    SIZED(m, count, n);
    SIZED(m, many, n);
    SIZED(m, rim, n);
    for (size_t v = 0; v < n; v++) {
        AT(sum, v) = AT(round_, v) = (V3){{0}};
        AT(count, v) = AT(many, v) = 0.f;
        AT(rim, v) = (Edge){{UINT32_MAX, UINT32_MAX}};
        PUSH(m, r.at, AT(o->at, v));
        PUSH(m, r.fine, AT(o->fine, v));
        PUSH(m, r.fingers, AT(o->fingers, v));
    }
    for (size_t i = 0; i < nf; i++) {
        const uint32_t *f = AT(o->faces, i).v;
        V3 s = {{0}};
        for (int k = 0; k < 4; k++) s = add(s, AT(o->at, f[k]));
        s = mul(s, 0.25f);
        PUSH(m, faces, s);
        for (int k = 0; k < 4; k++) {
            uint64_t a = f[k], b = f[(k + 1) % 4];
            AT(edges, i * 4 + k) = (Rim){a < b ? a << 32 | b : b << 32 | a, (uint64_t)i << 2 | (uint64_t)k};
            AT(round_, f[k]) = add(AT(round_, f[k]), s);
            AT(many, f[k]) += 1.f;
        }
    }
    qsort(edges.p, edges.n, sizeof *edges.p, by_ends);
    for (size_t i = 0, e; i < edges.n; i = e) {
        for (e = i + 1; e < edges.n && AT(edges, e).ends == AT(edges, i).ends; e++) {}
        uint32_t v[2] = {(uint32_t)(AT(edges, i).ends >> 32), (uint32_t)AT(edges, i).ends};
        V3 mid = mul(add(AT(o->at, v[0]), AT(o->at, v[1])), 0.5f);
        for (size_t x = i; x < e; x++) AT(of, AT(edges, x).of >> 2).v[AT(edges, x).of & 3] = (uint32_t)r.at.n;
        PUSH(m, r.at, e - i == 2 ? mul(add(mul(mid, 2.f), add(AT(faces, AT(edges, i).of >> 2), AT(faces, AT(edges, i + 1).of >> 2))), 0.25f) : mid);
        PUSH(m, r.fine, AT(o->fine, v[0]) || AT(o->fine, v[1]));
        PUSH(m, r.fingers, mean(o, v, 2));
        for (int k = 0; k < 2; k++) {
            uint32_t a = v[k], b = v[1 - k];
            AT(sum, a) = add(AT(sum, a), mid);
            AT(count, a) += 1.f;
            if (e - i == 1) AT(rim, a).v[AT(rim, a).v[0] != UINT32_MAX] = b;
        }
    }
    for (size_t v = 0; v < n; v++) {
        V3 p = AT(o->at, v);
        const uint32_t *x = AT(rim, v).v;
        float k = AT(many, v);
        if (x[1] != UINT32_MAX) p = add(mul(p, 0.75f), mul(add(AT(o->at, x[0]), AT(o->at, x[1])), 0.125f));
        else if (!(k < 3.f)) p = mul(add(mul(AT(round_, v), 1.f / k), add(mul(AT(sum, v), 2.f / AT(count, v)), mul(p, k - 3.f))), 1.f / k);
        AT(r.at, v) = p;
    }
    uint32_t first = (uint32_t)r.at.n;
    for (size_t i = 0; i < nf; i++) {
        const uint32_t *f = AT(o->faces, i).v, *e = AT(of, i).v;
        for (int k = 0; k < 4; k++) PUSH(m, r.faces, (Quad){{f[k], e[k], first + (uint32_t)i, e[(k + 3) % 4]}});
        PUSH(m, r.fine, AT(o->fine, f[0]) || AT(o->fine, f[1]) || AT(o->fine, f[2]) || AT(o->fine, f[3]));
        PUSH(m, r.fingers, mean(o, f, 4));
        PUSH(m, r.at, AT(faces, i));
    }
    return r;
}
/// The body as a shape of the field.
const SkinStand *mould_stand(Mem *to, const HumanRecipe *h, SkelBones b, unsigned threads) {
    Mem own, *m = &own;
    mem_open(m);
    Mould o = mould_new(m, h, b, threads);
    o = mould_rounder(m, &o);
    o = mould_rounder(m, &o);
    Tris tris = {0};
    for (size_t i = 0; i < o.faces.n; i++) {
        const uint32_t *f = AT(o.faces, i).v;
        PUSH(m, tris, (Tri){{f[0], f[1], f[2]}});
        PUSH(m, tris, (Tri){{f[0], f[2], f[3]}});
    }
    const SkinStand *s = flesh_stand_with(m, flesh_stand_new(m, o.at, tris, o.fine, 0.024f * body_scale(b), threads), o.at, tris, o.fingers);
    MEM_KEEP(to, m, MEM_ROOT(s));
    return s;
}

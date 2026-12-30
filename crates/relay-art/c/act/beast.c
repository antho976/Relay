#include "act/show.h"

// Beasts that act, on four legs or on two with a tail behind: they stand and live, bite, pounce, claw, howl, sit, shake themselves and fall. As
// with people a pose is told by a few numbers in the body's own size, keys lie on one line of time, and the neck, the tail and the ears follow it
// later, joint by joint.
const char *const creature_STRIKES[5] = {"bite", "pounce", "claw", "butt", "kick"},
    *const creature_GESTURES[10] = {"howl", "roar", "sit", "lie", "shake_off", "sniff", "graze", "rear", "drum", "hide"};

/// A pose: how the body is moved (to its left, ahead, up, in lengths of a leg) and turned (nose down, to its left, left side up), what the back,
/// neck and head add to that, and what each foot does: out, ahead, up, tipped on its toes, and how far it goes with the body instead. How far head
/// and neck are drawn in under a shell; how an elephant's trunk curls, back to its mouth above nought and ahead and up below, and swings.
typedef struct { float at[3], body[3], back[2], neck[2], head[3], jaw, tail[2], ears, feet[4][5], drawn, trunk[2]; } Stood;
enum { NUMBERS = 40, PARTS = 6 };
_Static_assert(sizeof(Stood) == NUMBERS * sizeof(float), "nothing but numbers");
static Stood stood_mix(const Stood *a, const Stood *b, float x) {
    float p[NUMBERS], q[NUMBERS];
    Stood o;
    memcpy(p, a, sizeof p);
    memcpy(q, b, sizeof q);
    for (int i = 0; i < NUMBERS; i++) p[i] = p[i] + (q[i] - p[i]) * x;
    memcpy(&o, p, sizeof o);
    return o;
}

typedef struct { bool is; size_t limb[3], toe; Sole sole; } Paw;
/// `legs`: fore left and right, hind left and right; of one on two legs the first two are its arms, that never stand, or none. `leg`: how long a
/// hind leg is; `slow`: how much slower or quicker its size makes it than a large dog (none is quicker than a cat's). `mid`: between its feet;
/// `long_`: how far the fore are from the hind. `down`: how high it is on its belly, and on its side, against how it stands. `nod`: how far one that folds
/// its legs under it tips forward to lie on chest and belly both, in degrees; `chest`: the lowest of its chest, seen from where it turns. `under`: how far ahead
/// a hind foot goes for its heel, laid down, to be under the hip. `steep`: how each foot stands, from its toes up, in degrees. `thick`: how far the
/// skin goes from each bone of its tail.
typedef struct {
    const Figure *f; Pose rest;
    size_t pelvis, head, jaw; Ats spine, neck, tail; Floats thick; Ears ears;
    Paw legs[4]; bool two;
    float leg; double slow;
    V3 mid, chest; float long_, down[2], nod, under, steep[4];
    Gear gear;
} Beast;

static bool named_four(Words plains) { return member_find(plains, "forefoot_l") != NO_BONE && member_find(plains, "foot_l") != NO_BONE; }
static Words plain_names(Mem *m, const Figure *f) {
    Words o = {0};
    SIZED(m, o, f->joints.n);
    for (size_t i = 0; i < o.n; i++) o.p[i] = moved_plain(m, f->joints.p[i].name);
    return o;
}
bool creature_acts(Mem *mem, const Figure *f) { (void)mem; Mem m; mem_open(&m); bool is = named_four(plain_names(&m, f)) || wings_two(&m, f); mem_close(&m); return is; }
/// How far a foot that stands so steep is tipped back to lie at `at` degrees.
static float laid(float steep, float at) { return -withinf(steep - at, 0.f, 80.f); }
static bool needs(Mem *m, Words plains, const char *name, size_t *out, const char **why) {
    *out = member_find(plains, name);
    if (*out == NO_BONE) *why = rig_words(m, "a beast needs a bone %s to act", name);
    return *out != NO_BONE;
}
static bool leg_of(Mem *m, const Beast *b, Words plains, const char *name, Paw *out, const char **why) {
    const Joints *js = &b->f->joints;
    size_t j;
    if (!needs(m, plains, name, &j, why)) return false;
    size_t mid = js->p[j].parent, up = mid == NO_BONE ? NO_BONE : AT(*js, mid).parent, toe = NO_BONE;
    if (up == NO_BONE) { *why = "a foot needs a leg"; return false; }
    for (size_t k = 0; k < js->n && toe == NO_BONE; k++) if (js->p[k].parent == j && b->rest.p[k].t.c[2] < b->rest.p[j].t.c[2]) toe = k;
    *out = (Paw){true, {up, mid, j}, toe, sole_new(m, b->f, b->rest, j, toe)};
    return true;
}
static Ats chain_of(Mem *m, Words plains, const char *name) {
    Ats o = {0};
    for (int i = 1; i <= 30; i++) { size_t j = member_find(plains, rig_words(m, "%s_%02d", name, i)); if (j != NO_BONE) PUSH(m, o, j); }
    return o;
}
static float limb_long(const Beast *b, const Paw *l) { V3 a = AT(b->rest, l->limb[0]).t, c = AT(b->rest, l->limb[1]).t, d = AT(b->rest, l->limb[2]).t; return len(sub(a, c)) + len(sub(c, d)); }
static bool beast_new(Mem *m, const Figure *f, Beast *b, const char **why) {
    static const char *const FOUR[4] = {"forefoot_l", "forefoot_r", "foot_l", "foot_r"}, *const TWO[4] = {"hand_l", "hand_r", "foot_l", "foot_r"};
    Words plains = plain_names(m, f);
    *b = (Beast){.f = f, .rest = rig_where(m, f, rig_rest(m, f)), .two = !named_four(plains)};
    const char *none;
    for (int k = 0; k < 4; k++) if (!leg_of(m, b, plains, (b->two ? TWO : FOUR)[k], &b->legs[k], b->two && k < 2 ? &none : why) && !(b->two && k < 2)) return false;
    V3 mid = v3(0.f, 0.f, 0.f);
    float many = 0.f;
    for (int k = b->two ? 2 : 0; k < 4; k++) { mid = add(mid, AT(b->rest, b->legs[k].limb[2]).t); many += 1.f; }
    mid = mul(mid, 1.f / many);
    if (!needs(m, plains, "head", &b->head, why)) return false;
    for (size_t k = 0; k < plains.n; k++) if (starts_with(plains.p[k], "ear")) PUSH(m, b->ears, (Ear){k, signf(b->rest.p[k].t.c[0] - AT(b->rest, b->head).t.c[0])});
    const Paw *hind = &b->legs[2];
    float size = limb_long(b, hind);
    if (!needs(m, plains, "pelvis", &b->pelvis, why)) return false;
    // Its trunk: how low that hangs, and how wide it is.
    float hips = AT(b->rest, b->pelvis).t.c[2], belly = 3.40282347e+38f, side = 0.f;
    for (size_t i = 0; i < f->skin.n && i < f->mesh.at.n; i++) {
        size_t j = f->skin.p[i].c[0].bone;
        if (j != b->pelvis && !starts_with(AT(plains, j), "spine")) continue;
        belly = leastf(belly, f->mesh.at.p[i].c[2]);
        side = mostf(side, fabsf(f->mesh.at.p[i].c[0]));
    }
    // What folds its legs under it lies on its chest as much as on its belly, and an udder hangs lower than either: how far it nods for that.
    V3 low[2] = {v3(0.f, 0.f, 3.40282347e+38f), v3(0.f, 0.f, 3.40282347e+38f)};
    const V3 hip = AT(b->rest, b->pelvis).t;
    for (size_t i = 0; i < f->skin.n && i < f->mesh.at.n; i++) {
        size_t j = f->skin.p[i].c[0].bone;
        if (j != b->pelvis && !starts_with(AT(plains, j), "spine")) continue;
        const V3 v = f->mesh.at.p[i];
        V3 *l = &low[v.c[1] > hip.c[1] - 0.45f * size];
        if (v.c[2] < l->c[2]) *l = v;
    }
    if (low[0].c[2] < 1e30f && low[1].c[2] < 1e30f) {
        const float nod = withinf(atan2f(low[0].c[2] - low[1].c[2], mostf(low[1].c[1] - low[0].c[1], 0.1f * size)), -0.16f, 0.22f);
        b->nod = to_degrees(nod);
        b->chest = sub(low[0], v3(0.f, mid.c[1], hip.c[2]));
    }
    belly = leastf(belly, hips);
    b->down[0] = withinf((0.055f * size - belly) / size, -1.3f, 0.f);
    b->down[1] = withinf((side - hips) / size, -1.3f, 0.f);
    for (int k = 0; k < 4; k++) {
        const Paw *l = &b->legs[k];
        b->steep[k] = 70.f;
        if (l->is && l->toe != NO_BONE) { V3 d = sub(AT(b->rest, l->limb[2]).t, AT(b->rest, l->toe).t); b->steep[k] = to_degrees(atan2f(d.c[2], d.c[1])); }
    }
    V3 a = AT(b->rest, hind->limb[2]).t, v = hind->toe == NO_BONE ? v3(0.f, 0.f, 0.f) : sub(a, AT(b->rest, hind->toe).t);
    float back = sub(quat_turn(turn_by(XWAY, laid(b->steep[2], 14.f)), v), v).c[1];
    b->under = (a.c[1] + back - AT(b->rest, hind->limb[0]).t.c[1]) / size;
    b->spine = chain_of(m, plains, "spine");
    b->neck = chain_of(m, plains, "neck");
    b->tail = chain_of(m, plains, "tail");
    size_t j = member_find(plains, "tail");
    if (!b->tail.n && j != NO_BONE) PUSH(m, b->tail, j);
    for (size_t k = 0; k < b->tail.n; k++) {
        size_t at = b->tail.p[k];
        V3 a = AT(b->rest, at).t, d = sub(k + 1 < b->tail.n ? AT(b->rest, b->tail.p[k + 1]).t : a, a);
        float r = 0.f;
        // The tip has no bone after it: as its last bone goes, so does it.
        if (k + 1 == b->tail.n && k) d = sub(a, AT(b->rest, b->tail.p[k - 1]).t);
        d = unit(d);
        for (size_t i = 0; i < f->skin.n && i < f->mesh.at.n; i++) if (f->skin.p[i].c[0].bone == at) { V3 v = sub(f->mesh.at.p[i], a); r = mostf(r, len(sub(v, mul(d, dot(v, d))))); }
        PUSH(m, b->thick, leastf(r, 0.2f * size));
    }
    b->jaw = member_find(plains, "jaw");
    b->gear = wings_new(m, f);
    b->leg = size;
    b->slow = sqrt(within((double)size / (b->two ? 0.80 : 0.55), 0.38, 20.));
    // What crawls takes its time however small it is, and what hops is small and quick, but no quicker than a joint can be seen to turn.
    if (f->gait) b->slow = most(b->slow, eq(f->gait, "crawl") ? 1.25 : eq(f->gait, "leap") || eq(f->gait, "hop") ? 0.80 : 0.);
    b->mid = v3(mid.c[0], mid.c[1], 0.f);
    float y[4];
    for (int k = 0; k < 4; k++) y[k] = b->legs[k].is ? AT(b->rest, b->legs[k].limb[2]).t.c[1] : 0.f;
    b->long_ = b->two ? 0.8f * size : fabsf((y[2] + y[3]) - (y[0] + y[1])) / 2.f;
    return true;
}

// ---- a pose of it
/// What a pose is asked for: how it stands at a moment, where a foot is to be on the ground (how it is tipped, how far it has let go), how each
/// joint of the tail waves.
typedef struct { V3 to; float tip, loose; } PawAt;
typedef struct { const void *of; Stood (*at)(const void *of, double t); PawAt (*foot)(const void *of, int k, const Stood *s); void (*wave)(const void *of, size_t k, float out[2]); } Asked;

/// A leg reaches for a place with its foot. Its elbow or knee turns about the one line it turns about at rest and no other, whatever way up the
/// body is: it cannot bend the wrong way.
static Quat onto(V3 from, V3 to, V3 pin, V3 pinned) {
    // Bone and pin go together from where they were at rest.
    Quat q = quat_between(from, to);
    V3 s = quat_turn(q, pin);
    return quat_norm(quat_mul(quat_axis(to, atan2f(dot(cross(s, pinned), to), dot(s, pinned))), q));
}
static void leg_hinged(const Beast *z, Pose p, const size_t limb[3], V3 to) {
    const Figure *f = z->f;
    size_t up = limb[0], mid = limb[1], end = limb[2];
    Trs g = member_at(f, p, up), e = member_at(f, p, end);
    V3 a = g.t, b = member_at(f, p, mid).t, c = e.t;
    float la = len(sub(b, a)), lb = len(sub(c, b));
    // The line it turns about, at rest.
    V3 u = unit(sub(AT(z->rest, mid).t, AT(z->rest, up).t)), v = unit(sub(AT(z->rest, end).t, AT(z->rest, mid).t)), pin = cross(u, v);
    if (la < 1e-5f || lb < 1e-5f || len(pin) < 1e-3f) { member_bend(f, p, limb, to, NULL, 1.f, 0.f); return; }
    pin = unit(pin);
    V3 way = sub(to, a);
    float d = withinf(len(way), fabsf(la - lb) + 1e-4f, (la + lb) * 0.9995f);
    V3 dir = unit(way);
    // Which side the joint is on: that of the bone above it now, carried along with the line of the leg.
    V3 line = unit(sub(c, a)), now = quat_turn(quat_mul(g.r, quat_inv(AT(z->rest, up).r)), pin), side = cross(line, now), out = quat_turn(quat_between(line, dir), side);
    out = sub(out, mul(dir, dot(out, dir)));
    if (len(out) < 1e-4f) { member_bend(f, p, limb, to, NULL, 1.f, 0.f); return; }
    out = unit(out);
    float x = (la * la - lb * lb + d * d) / (2.f * d), h = sqrtf(mostf(la * la - x * x, 0.f));
    V3 thigh = unit(add(mul(dir, x), mul(out, h))), shin = unit(sub(mul(dir, d - x), mul(out, h))), pinned = cross(out, dir);
    member_turned(f, p, up, quat_norm(quat_mul(onto(u, thigh, pin, pinned), AT(z->rest, up).r)), 1.f);
    member_turned(f, p, mid, quat_norm(quat_mul(onto(v, shin, pin, pinned), AT(z->rest, mid).r)), 1.f);
    // The foot keeps the way it had.
    member_turned(f, p, end, e.r, 1.f);
}
/// A knee or an elbow that would be in the floor goes round to its own side, as far as it must.
static void off_floor(const Figure *f, Pose p, const size_t limb[3], float floor, float side, Quat heading, float by) {
    Trs top = member_at(f, p, limb[0]);
    V3 a = top.t, b = member_at(f, p, limb[1]).t, c = member_at(f, p, limb[2]).t;
    if (b.c[2] >= floor || len(sub(c, a)) < 1e-4f) return;
    V3 line = unit(sub(c, a)), foot = add(a, mul(line, dot(sub(b, a), line))), out = quat_turn(heading, v3(side, 0.f, 0.f));
#define ROUND(d) add(foot, quat_turn(turn_by(line, d), sub(b, foot)))
    // Whichever way round is by its own side; no further than that: past it, it would bend the wrong way.
    float way = dot(sub(ROUND(60.f), foot), out) >= dot(sub(ROUND(-60.f), foot), out) ? 1.f : -1.f, d = 96.f;
    for (int i = 1; i <= 32; i++) { float x = (float)i * 3.f; if (ROUND(way * x).c[2] >= floor) { d = x; break; } }
    float lo = d - 3.f, hi = d;
    for (int i = 0; i < 6; i++) { float m = (lo + hi) / 2.f; if (ROUND(way * m).c[2] >= floor) hi = m; else lo = m; }
    // All of the leg swings, about the line from hip to foot: turned at the joint alone it would be wrung.
    member_turned(f, p, limb[0], quat_norm(quat_mul(quat_axis(line, to_radians(way * hi * by)), top.r)), 1.f);
}
/// Nose down about its left, to its left about up, its left side up about ahead.
static Quat turned3(float down, float left, float up) { return quat_mul(turn_by(ZWAY, left), quat_mul(turn_by(XWAY, down), turn_by(v3(0.f, -1.f, 0.f), up))); }
static void turn_on(const Beast *b, Pose p, size_t j, Quat q) { AT(p, j).r = quat_norm(quat_mul(AT(b->f->joints, j).rest.r, quat_mul(quat_inv(AT(b->rest, j).r), quat_mul(q, AT(b->rest, j).r)))); }
/// A tail lies on the floor and does not go through it: each bone of it goes up as far as its end has to.
static void tail_lies(const Beast *b, Pose p, float floor) {
    for (size_t k = 0; k < b->tail.n; k++) {
        size_t j = b->tail.p[k];
        Trs g = member_at(b->f, p, j);
        V3 to = k + 1 < b->tail.n ? member_at(b->f, p, b->tail.p[k + 1]).t : k ? add(g.t, sub(g.t, member_at(b->f, p, b->tail.p[k - 1]).t)) : g.t, d = sub(to, g.t);
        float l = len(d), low = floor + (k + 1 < b->tail.n ? mostf(b->thick.p[k], b->thick.p[k + 1]) : b->thick.p[k]) + (b->f->gait ? 0.01f * b->leg : 0.f);
        if (to.c[2] >= low || l < 1e-5f) continue;
        // Where it goes from is not below that but by the little that the bones before it could not do.
        V3 flat = v3(d.c[0], d.c[1], 0.f);
        float up = withinf((low - g.t.c[2]) / l, -0.94f, 0.94f);
        flat = len(flat) < 1e-4f * l ? quat_turn(g.r, v3(0.f, 1.f, 0.f)) : flat;
        flat.c[2] = 0.f;
        V3 way = add(mul(unit(flat), sqrtf(1.f - up * up)), v3(0.f, 0.f, up));
        member_turned(b->f, p, j, quat_norm(quat_mul(quat_between(unit(d), way), g.r)), 1.f);
    }
}
static V3 pivot_of(const Beast *b) { return v3(b->mid.c[0], b->mid.c[1], AT(b->rest, b->pelvis).t.c[2]); }
/// Of a chain each joint has its share of a turn, and each later than the one before it. `p`: where it goes, already as long as its bones are many.
static void stand_as(Mem *m, const Beast *b, const Asked *ask, double t, const Trs *from, float floor, Pose p) {
    const Figure *f = b->f;
    for (size_t j = 0; j < p.n; j++) p.p[j] = AT(f->joints, j).rest;
    Stood s = ask->at(ask->of, t);
    Quat q = turned3(s.body[0], s.body[1], s.body[2]);
    // It turns about the middle of its trunk.
    V3 pivot = pivot_of(b), gone = v3(s.at[0] * b->leg, -s.at[1] * b->leg, s.at[2] * b->leg);
#define BODY(v) trs_point(from, add(add(pivot, quat_turn(q, sub(v, pivot))), gone))
    Trs hips = {BODY(AT(b->rest, b->pelvis).t), quat_norm(quat_mul(from->r, quat_mul(q, AT(b->rest, b->pelvis).r))), {{1.f, 1.f, 1.f}}};
    member_global(f, p, b->pelvis, &hips);
    double pace = b->slow;
    float n = (float)b->spine.n;
    for (size_t k = 0; k < b->spine.n; k++) { Stood o = ask->at(ask->of, t - 0.012 * (double)k * pace); turn_on(b, p, b->spine.p[k], turned3(o.back[0] / n, o.back[1] / n, 0.f)); }
    n = (float)b->neck.n;
    for (size_t k = 0; k < b->neck.n; k++) { Stood o = ask->at(ask->of, t - 0.02 * (double)k * pace); turn_on(b, p, b->neck.p[k], turned3(o.neck[0] / n, o.neck[1] / n, 0.f)); }
    Stood late = ask->at(ask->of, t - 0.035 * pace);
    turn_on(b, p, b->head, turned3(late.head[0], late.head[1], late.head[2]));
    if (b->jaw != NO_BONE) turn_on(b, p, b->jaw, turn_by(XWAY, (b->gear.trunk.n ? 0.25f : b->f->gait ? 0.75f : b->gear.stiff ? 0.5f : 1.f) * s.jaw));
    if (s.drawn != 0.f && b->neck.n) {
        // Back along the line of the neck, the whole of it.
        const size_t j = b->neck.p[0], above = AT(f->joints, j).parent;
        const V3 in = mul(sub(AT(b->rest, j).t, AT(b->rest, b->head).t), 0.92f * s.drawn);
        AT(p, j).t = add(AT(p, j).t, quat_turn(quat_inv(above == NO_BONE ? STILL : AT(b->rest, above).r), v3(0.f, in.c[1], in.c[2])));
    }
    for (size_t k = 0; k < b->gear.trunk.n; k++) {
        // It curls up from its tip, and swings from its root.
        const float many = (float)b->gear.trunk.n, x = ((float)k + 0.5f) / many;
        const Stood o = ask->at(ask->of, t - 0.05 * (double)k * pace);
        turn_on(b, p, b->gear.trunk.p[k], quat_mul(turn_by(YWAY, o.trunk[1] / many), turn_by(XWAY, o.trunk[0] / many * (0.5f + x))));
    }
    float ears = b->ears.n ? ask->at(ask->of, t - 0.05 * pace).ears : 0.f;
    // An elephant's are not laid back but spread.
    for (size_t k = 0; k < b->ears.n; k++) turn_on(b, p, b->ears.p[k].j, b->gear.trunk.n ? turn_by(ZWAY, -0.8f * ears * b->ears.p[k].side) : quat_mul(turn_by(XWAY, -ears), turn_by(ZWAY, ears * 0.3f * b->ears.p[k].side)));
    n = (float)b->tail.n;
    // One that hangs to its heels, a lion's or a cat's, is not lowered with the rest but lifted: its end struck the ground and was thrown up from it.
    float hangs = 3.40282347e+38f;
    for (size_t k = 0; k < b->tail.n; k++) hangs = leastf(hangs, AT(b->rest, b->tail.p[k]).t.c[2]);
    const float high = hangs / b->leg, room = high < 0.2f ? 1.f : withinf((high - 0.4f) / 0.25f, -1.f, 1.f);         // (a rat's lies on it already)
    for (size_t k = 0; k < b->tail.n; k++) {
        // Down its length each joint does what the last did, later.
        Stood o = ask->at(ask->of, t - (0.05 + 0.06 * (double)k) * pace);
        float w[2];
        ask->wave(ask->of, k, w);
        turn_on(b, p, b->tail.p[k], quat_mul(turn_by(ZWAY, (o.tail[1] + w[1]) * 1.3f / n), turn_by(XWAY, ((o.tail[0] < 0.f ? o.tail[0] * room : o.tail[0]) + w[0]) * 1.3f / n)));
    }
    tail_lies(b, p, floor);
    PawAt foot[4];
    for (int k = 0; k < 4; k++) if (b->legs[k].is) foot[k] = ask->foot(ask->of, k, &s);
    // Where its forefeet are to be, seen from the body: its blades go with them.
    float hung[2][2] = {{0.f}};
    for (int k = 0; k < 2; k++) {
        if (b->two || !b->legs[k].is) continue;
        float loose = foot[k].loose;
        V3 d = quat_turn(quat_inv(from->r), sub(foot[k].to, BODY(AT(b->rest, b->legs[k].limb[2]).t)));
        hung[k][0] = d.c[1] * (1.f - loose) - s.feet[k][1] * b->leg * loose;
        hung[k][1] = mostf(s.feet[k][2], 0.f) * b->leg + loose * b->leg;
    }
    wings_ride(&b->gear, f, p, hung);
    for (int k = 0; k < 4; k++) {
        const Paw *l = &b->legs[k];
        if (!l->is) continue;
        float tip = foot[k].tip, loose = foot[k].loose;
        // Off the ground it hangs under the body as it stood, drawn in or stretched.
        V3 a = AT(b->rest, l->limb[2]).t, hip = AT(b->rest, l->limb[0]).t, own = BODY(add(hip, mul(sub(a, hip), 1.f - 0.16f * withinf(s.feet[k][2], -1.5f, 3.2f))));
        own = add(own, quat_turn(from->r, quat_turn(q, v3(s.feet[k][0] * b->leg, -s.feet[k][1] * b->leg, 0.f))));
        // As it bends where it stands, wherever it points: folded under it the elbow is down, the knee up. Letting go, it goes from the one to the
        // other by its joints: no knee snaps on the way.
        Pose o = {0};
        if (loose > 0.f) o = member_copy(m, p);
        if (loose < 1.f) leg_hinged(b, p, l->limb, foot[k].to);
        if (loose > 0.f) {
            leg_hinged(b, o, l->limb, own);
            for (int i = 0; i < 3; i++) AT(p, l->limb[i]).r = quat_slerp(AT(p, l->limb[i]).r, AT(o, l->limb[i]).r, loose);
            // In the air or not, none of it is in the floor; what has gone over on its side is lifted whole.
            V3 to = member_at(f, p, l->limb[2]).t;
            float low = floor + sole_clear(&l->sole, (double)(tip + s.body[0] * loose), (double)loose);
            if (to.c[2] < low && (fabsf(s.body[2]) < 6.f || loose < 0.999f)) leg_hinged(b, p, l->limb, v3(to.c[0], to.c[1], low));
        }
        if (loose < 0.7f) off_floor(f, p, l->limb, from->t.c[2] + 0.07f * b->leg, SIDE_OF(k % 2), from->r, quick((0.7f - loose) / 0.6f));
        Quat body = quat_slerp(STILL, q, loose);
        member_turned(f, p, l->limb[2], quat_norm(quat_mul(quat_mul(from->r, quat_mul(body, turn_by(XWAY, tip))), AT(b->rest, l->limb[2]).r)), 1.f);
        if (l->toe != NO_BONE && tip != 0.f) member_turned(f, p, l->toe, quat_norm(quat_mul(quat_mul(from->r, body), AT(b->rest, l->toe).r)), 1.f - loose);
    }
#undef BODY
}
/// What to say of a foot that is off the ground for it to be where it now stands on its toes, so that nothing jumps as it lets go.
static void kept(const Beast *b, int k, const Stood *s, float out[5]) {
    const Paw *l = &b->legs[k];
    if (!l->is) { memcpy(out, (float[5]){0.f, 0.f, 0.f, 0.f, 1.f}, 5 * sizeof *out); return; }
    V3 a = AT(b->rest, l->limb[2]).t, hip = AT(b->rest, l->limb[0]).t, pivot = pivot_of(b);
    V2 r = sole_roll(&l->sole, (double)s->feet[k][3]);
    V3 on = add(a, v3(0.f, r.c[0], r.c[1] - sole_roll(&l->sole, 0.).c[1]));
    // Told from its body, that is turned and has moved.
    V3 at = add(pivot, v3(s->at[0] * b->leg, -s->at[1] * b->leg, s->at[2] * b->leg));
    V3 v = sub(add(pivot, quat_turn(turn_by(XWAY, -s->body[0]), sub(on, at))), hip), was = sub(a, hip);
    float share_ = v.c[2] / was.c[2];
    out[0] = 0.f;
    out[1] = (was.c[1] * share_ - v.c[1]) / b->leg;
    out[2] = (1.f - share_) / 0.16f;
    out[3] = s->feet[k][3] - s->body[0];
    out[4] = 1.f;
}
typedef struct { const Beast *b; const Stood *q; } Still;
static Stood still_at(const void *of, double t) { (void)t; return *((const Still *)of)->q; }
static PawAt still_foot(const void *of, int k, const Stood *s) { (void)s; const Beast *b = ((const Still *)of)->b; return (PawAt){AT(b->rest, b->legs[k].limb[2]).t, 0.f, 1.f}; }
static void still_wave(const void *of, size_t k, float out[2]) { (void)of; (void)k; out[0] = out[1] = 0.f; }
/// A head that goes down no further than the ground, however long its neck.
static void off_ground(Mem *m, const Beast *b, Stood *q) {
    const Figure *f = b->f;
    V3s on = {0};
    Trs head = AT(b->rest, b->head);
    for (size_t i = 0; i < f->skin.n && i < f->mesh.at.n; i++) if (rig_under(f, f->skin.p[i].c[0].bone, b->head)) PUSH(m, on, quat_turn(quat_inv(head.r), sub(f->mesh.at.p[i], head.t)));
    Pose p = rig_rest(m, f);
    Trs here = TRS_HERE;
    for (int n = 0; n < 24; n++) {
        Still of = {b, q};
        stand_as(m, b, &(Asked){&of, still_at, still_foot, still_wave}, 0., &here, 0.f, p);
        Trs g = member_at(f, p, b->head);
        float low = 3.40282347e+38f;
        for (size_t i = 0; i < on.n; i++) low = leastf(low, trs_point(&g, on.p[i]).c[2]);
        if (low > 0.03f * b->leg) break;
        q->neck[0] -= 3.f;
        q->head[0] += 1.f;
        q->body[0] -= 0.8f;
    }
}

// ---- a performance of it: keys on a line, where the body has gone, and what is told of it
typedef struct { double t; Stood at; REase ease; } StoodKey;
LIST(StoodKey, StoodKeys);
typedef struct { Mem *m; const Beast *b; StoodKeys keys; double now; Keys gone, step[4], wings; Events events; D2s tossed; } Acts;
static void acts_key(Acts *s, double t, const Stood *p, REase e) {
    size_t n = 0, at;
    for (size_t i = 0; i < s->keys.n; i++) if (fabs(s->keys.p[i].t - t) > 1e-6) s->keys.p[n++] = s->keys.p[i];
    s->keys.n = n;
    PUSH(s->m, s->keys, (StoodKey){t, *p, e});
    for (at = n; at > 0 && rank64(s->keys.p[at - 1].t) > rank64(t); at--) s->keys.p[at] = s->keys.p[at - 1];
    s->keys.p[at] = (StoodKey){t, *p, e};
}
static void acts_event(Acts *s, const char *name, double t, double long_, const char *bone) { PUSH(s->m, s->events, (Event){.name = name, .t = (float)t, .long_ = long_ < 0. ? -1.f : (float)long_, .bone = bone}); }
static Key key4(double t, const float v[4], REase e) { return (Key){.t = t, .ease = e, .c = {v[0], v[1], v[2], v[3]}}; }
#define KEY(when, pose) acts_key(s, when, &(pose), EASE_SMOOTH)
#define MIXED(when, a, b, x) do { Stood mixed_ = stood_mix(&(a), &(b), x); acts_key(s, when, &mixed_, EASE_SMOOTH); } while (0)
#define FOOT(q, k, ...) PUTS((q).feet[k], __VA_ARGS__)
#define A(x) (t + (x) * pace)

/// Off the ground at a moment, for so long and as fast up as that asks, `far` ahead; each foot down where it stood, on from there.
static void leap(Acts *s, double off, double air, double v, float far, const float here[4], const double downs[4]) {
    const Beast *b = s->b;
    double t = s->now;
    PUSH(s->m, s->gone, key4(off, here, EASE_LINEAR));
    V3 u = quat_turn(turn_by(ZWAY, here[3]), v3(0.f, -far, 0.f));
    for (int i = 1; i <= 8; i++) {
        double x = (double)i / 8.;
        float z = (float)(v * x * air - 9.81 * ((x * air) * (x * air)) / 2.), fx = (float)x;
        PUSH(s->m, s->gone, key4(off + x * air, (float[4]){here[0] + u.c[0] * fx, here[1] + u.c[1] * fx, here[2] + z, here[3]}, EASE_LINEAR));
    }
    for (int k = b->two ? 2 : 0; k < 4; k++) {
        Keys on = {0};
        for (size_t i = 0; i < s->step[k].n; i++) PUSH(s->m, on, s->step[k].p[i]);
        PUSH(s->m, on, (Key){.t = 0., .ease = EASE_HOLD});
        float own[5];
        member_along(on, 5, t, -1., own);
        PUSH(s->m, s->step[k], (Key){.t = off, .ease = EASE_HOLD, .c = {own[0], own[1], own[2], own[3], own[4]}});
        PUSH(s->m, s->step[k], (Key){.t = off + air * 0.45, .ease = EASE_HOLD, .c = {own[0] + u.c[0], own[1] + u.c[1], own[2]}});
        acts_event(s, "footstep", downs[k], -1., b->legs[k].is ? AT(b->f->joints, b->legs[k].limb[2]).name : NULL);
    }
}
/// Wings: shut, spread by so much between two moments, shut again.
static void spread(Acts *s, double from, double to, float much) {
    double pace = s->b->slow, till = most(to, from + 0.32 * pace);
    key1(s->m, &s->wings, from, 0.f, EASE_SMOOTH);
    key1(s->m, &s->wings, from + 0.30 * pace, much, EASE_SMOOTH);
    key1(s->m, &s->wings, till, much * 0.92f, EASE_SMOOTH);
    key1(s->m, &s->wings, till + 0.55 * pace, 0.f, EASE_SMOOTH);
}
static const char *foot_name(const Acts *s, int k) { const Paw *l = &s->b->legs[k]; return l->is ? AT(s->b->f->joints, l->limb[2]).name : NULL; }

static void idles(Acts *s, const RPlay *p, const double *whole) {
    const Beast *b = s->b;
    const Stood g = {0};
    double t = s->now, long_ = p->seconds.is ? p->seconds.v : whole ? *whole : 6. * b->slow;
    // However large and slow, it looks about once in the time there is.
    double pace = least(b->slow, long_ / 3.4), x = t + 0.6 * pace;
    Chance dice = chance_new(p->seed), *d = &dice;
    // Weight over to one side and back, and a look about, a sniff at the ground now and then.
    float side = chance_roll(d) < 0.5f ? 1.f : -1.f;
    while (x < t + long_ - 1.6 * pace) {
        Stood q = g;
        PUTS(q.at, 0.035f * side, 0.01f, -0.012f);
        PUTS(q.body, 0.f, 1.5f * side, 1.5f * side);
        float what = chance_roll(d);
        if (what < 0.62f) {
            q.neck[0] = chance_within(d, -10.f, 4.f);
            q.neck[1] = side * chance_within(d, 12.f, 30.f);
            q.head[0] = chance_within(d, -6.f, 6.f);
            q.head[1] = side * chance_within(d, 6.f, 16.f);
            q.head[2] = side * chance_within(d, -6.f, 8.f);
            q.back[1] = side * 4.f;
        } else if (what < 0.8f) {
            q.neck[0] = chance_within(d, 18.f, 34.f);
            q.neck[1] = side * 8.f;
            PUTS(q.head, 10.f, side * 6.f, 0.f);
            q.back[0] = 5.f;
        }
        // The tail swings over to the other side; what stands on two legs has it as its balance, and it is heavier.
        q.tail[0] = chance_within(d, -3.f, 7.f);
        q.tail[1] = -side * (b->two ? chance_within(d, 12.f, 24.f) : chance_within(d, 5.f, 13.f));
        KEY(x + 0.4 * pace, q);
        double hold = (double)chance_within(d, 0.5f, 1.5f) * pace;
        Stood r = q;
        r.neck[1] *= 0.93f;
        r.neck[0] += 1.5f;
        r.at[0] *= 1.05f;
        KEY(least(x + 0.4 * pace + hold, t + long_ - 0.7 * pace), r);
        x += 0.4 * pace + hold + (double)chance_within(d, 0.5f, 1.4f) * pace;
        side = -side;
    }
    s->now = t + long_;
    KEY(s->now, g);
}
static bool looks(Acts *s, const RPlay *p, const float here[4], const char **why) {
    const Beast *b = s->b;
    const Stood g = {0};
    double t = s->now, pace = b->slow;
    float yaw = p->way.is ? (float)p->way.v : 0.f, up = p->high.is ? (float)p->high.v : 0.f;
    if (p->at && p->at->is != SPOT_AT) { *why = "a creature looks at a place, (x, y, z), or a `way`"; return false; }
    if (p->at) {
        V3 h = add(AT(b->rest, b->head).t, v3(here[0], here[1], here[2])), d = sub(v3((float)p->at->at.c[0], (float)p->at->at.c[1], (float)p->at->at.c[2]), h);
        yaw = to_degrees(atan2f(d.c[0], -d.c[1])) - here[3];
        up = to_degrees(atan2f(d.c[2], hypot2(d.c[0], d.c[1])));
    }
    if (fabsf(yaw) > 130.f) { *why = rig_words(s->m, "look() is %.0f degrees round: a neck and a back go to 130", (double)fabsf(yaw)); return false; }
    Stood q = g, m;
    PUTS(q.neck, -up * 0.5f - 4.f, yaw * 0.55f);
    PUTS(q.head, -up * 0.45f, yaw * 0.3f, yaw * 0.06f);
    q.back[1] = yaw * 0.15f;
    q.ears = -8.f;
    m = stood_mix(&g, &q, 0.5f);
    m.neck[0] += 4.f;
    KEY(A(0.12), m);
    MIXED(A(0.30), g, q, 1.04f);
    KEY(A(0.42), q);
    double z = A(0.42) + (p->hold > 0. ? p->hold : 0.9 * pace);
    KEY(z, q);
    s->now = z + 0.6 * pace;
    KEY(s->now, g);
    return true;
}
static void rakes(Acts *s, const RPlay *p) {                                // a claw on two legs: its weight on one foot, the other drawn up and raked out and down
    const Stood g = {0};
    double t = s->now, pace = s->b->slow;
    int k = p->side.is && p->side.v == 0 ? 2 : 3;
    float m = k == 2 ? 1.f : -1.f;
    Stood w = g, h = g, o, up, e = g;
    PUTS(w.at, -0.15f * m, -0.05f, -0.04f); PUTS(w.body, -8.f, 0.f, 2.f * m); PUTS(w.neck, 8.f, 6.f * m); w.ears = 24.f; PUTS(w.tail, 8.f, 8.f * m); FOOT(w, k, -0.04f, 0.12f, 0.38f, 34.f, 0.f);
    PUTS(h.at, -0.15f * m, 0.02f, -0.05f); PUTS(h.body, -17.f, -5.f * m, 3.f * m); PUTS(h.neck, 14.f, 0.f); PUTS(h.head, 6.f, 0.f, 0.f); h.jaw = 24.f; h.ears = 34.f; PUTS(h.tail, -2.f, 12.f * m);
    FOOT(h, k, -0.06f, 0.58f, 0.50f, -30.f, 0.f);
    o = h;
    PUTS(o.at, -0.13f * m, 0.08f, -0.08f); PUTS(o.body, 3.f, -7.f * m, 0.f); PUTS(o.neck, 2.f, 0.f); FOOT(o, k, -0.06f, 0.42f, 0.06f, -4.f, 0.f);
    KEY(A(0.28), w);
    MIXED(A(0.35), w, g, -0.05f);
    KEY(A(0.46), h);
    KEY(A(0.58), o);
    up = stood_mix(&o, &g, 0.45f);
    FOOT(up, k, -0.03f, 0.20f, 0.14f, 14.f, 0.f);
    KEY(A(0.76), up);
    e.at[0] = -0.05f * m;
    KEY(A(0.92), e);
    acts_event(s, "hit", A(0.42), 0.14 * pace, foot_name(s, k));
    acts_event(s, "footstep", A(0.92), -1., foot_name(s, k));
    s->now = A(1.15);
    acts_key(s, s->now, &g, EASE_STOP);
}
static void claws(Acts *s, const RPlay *p) {
    const Stood g = {0};
    double t = s->now, pace = s->b->slow;
    int k = p->side.is && p->side.v == 0 ? 0 : 1;
    float m = k == 0 ? 1.f : -1.f;
    Stood w = g, h = g, o;
    PUTS(w.at, -0.07f * m, -0.10f, -0.03f); PUTS(w.body, -6.f, 0.f, 0.f); PUTS(w.neck, -12.f, 8.f * m); w.ears = 24.f; FOOT(w, k, 0.10f, 0.10f, 0.36f, 40.f, 0.f);
    PUTS(h.at, -0.05f * m, 0.10f, -0.05f); PUTS(h.body, 5.f, -5.f * m, 0.f); PUTS(h.back, 4.f, -8.f * m); PUTS(h.neck, 2.f, -8.f * m); h.jaw = 12.f; h.ears = 34.f; FOOT(h, k, -0.16f, 0.62f, 0.34f, -8.f, 0.f);
    o = h;
    FOOT(o, k, -0.34f, 0.40f, 0.14f, 10.f, 0.f);
    o.body[1] = -9.f * m;
    o.back[1] = -11.f * m;
    KEY(A(0.26), w);
    MIXED(A(0.32), w, g, -0.05f);
    KEY(A(0.44), h);
    KEY(A(0.52), o);
    // It is put down where it stands, not drawn there along the ground.
    Stood back = stood_mix(&o, &g, 0.6f);
    FOOT(back, k, -0.04f, 0.05f, 0.13f, 14.f, 0.f);
    KEY(A(0.67), back);
    KEY(A(0.80), g);
    acts_event(s, "hit", A(0.40), 0.10 * pace, foot_name(s, k));
    acts_event(s, "footstep", A(0.80), -1., foot_name(s, k));
    s->now = A(1.05);
    acts_key(s, s->now, &g, EASE_STOP);
}
/// On two legs: down on its haunches and up, its feet thrown out before it, and down on them with all it weighs.
static void drops(Acts *s, const RPlay *p, const float here[4]) {
    const Beast *b = s->b;
    const Stood g = {0};
    double t = s->now, pace = b->slow;
    float far = p->far.is ? (float)p->far.v : 3.f * b->leg, high = mostf(p->high.is ? (float)p->high.v : 0.55f * b->leg, 0.02f);
    double v = sqrt(2. * 9.81 * (double)high), air = 2. * v / 9.81, off = A(0.78), down = off + air;
    Stood w = g, o = g, u, m = g, l = g, q = g, e = g, n = g;
    PUTS(w.at, 0.f, -0.10f, -0.24f); PUTS(w.body, 14.f, 0.f, 0.f); PUTS(w.neck, -14.f, 0.f); PUTS(w.head, -2.f, 0.f, 0.f); w.ears = 22.f; PUTS(w.tail, -8.f, 0.f);
    for (int k = 2; k < 4; k++) w.feet[k][3] = 8.f;
    KEY(A(0.40), w);
    MIXED(A(0.58), w, g, -0.05f);
    PUTS(o.at, 0.f, 0.20f, 0.02f); PUTS(o.body, -6.f, 0.f, 0.f); PUTS(o.neck, -2.f, 0.f); o.jaw = 12.f; o.ears = 30.f; PUTS(o.tail, 4.f, 0.f);
    for (int k = 2; k < 4; k++) o.feet[k][3] = 40.f;
    KEY(off, o);
    u = o;
    for (int k = 2; k < 4; k++) kept(b, k, &o, u.feet[k]);
    acts_key(s, off + 0.13 * most(pace, 0.4), &u, EASE_LINEAR);
    PUTS(m.body, -20.f, 0.f, 0.f); PUTS(m.neck, 18.f, 0.f); PUTS(m.head, 4.f, 0.f, 0.f); m.jaw = 26.f; m.ears = 34.f; PUTS(m.tail, 10.f, 0.f);
    FOOT(m, 0, 0.f, 0.10f, 0.4f, 0.f, 1.f); FOOT(m, 1, 0.f, 0.10f, 0.4f, 0.f, 1.f); FOOT(m, 2, 0.02f, 0.36f, 1.8f, -24.f, 1.f); FOOT(m, 3, 0.02f, 0.30f, 2.1f, -24.f, 1.f);
    KEY(off + air * 0.52, m);
    PUTS(l.at, 0.f, -0.12f, -0.05f); PUTS(l.body, -8.f, 0.f, 0.f); PUTS(l.neck, 12.f, 0.f); l.jaw = 30.f; l.ears = 34.f; PUTS(l.tail, 6.f, 0.f); FOOT(l, 2, 0.f, 0.12f, 0.f, 0.f, 0.f);
    KEY(down, l);
    PUTS(q.at, 0.f, -0.02f, -0.27f); PUTS(q.body, 17.f, 0.f, 0.f); PUTS(q.neck, 6.f, 0.f); PUTS(q.head, -6.f, 0.f, 0.f); q.jaw = 6.f; q.ears = 30.f; PUTS(q.tail, -14.f, 0.f); FOOT(q, 2, 0.f, 0.12f, 0.f, 0.f, 0.f);
    KEY(down + 0.15 * pace, q);
    leap(s, off, air, v, far, here, (double[4]){down, down, down, down});
    spread(s, off - 0.30 * pace, down, 0.8f);
    acts_event(s, "takeoff", off, -1., NULL);
    acts_event(s, "hit", down - 0.05 * pace, 0.14 * pace, foot_name(s, 3));
    window(s->m, &s->tossed, off - 0.03, down + 0.03);
    FOOT(e, 2, 0.f, 0.12f, 0.f, 0.f, 0.f); PUTS(e.neck, 4.f, 0.f); e.ears = 8.f;
    KEY(down + 0.55 * pace, e);
    n.at[0] = -0.06f;
    FOOT(n, 2, 0.f, 0.05f, 0.10f, 16.f, 0.f);
    KEY(down + 0.70 * pace, n);
    s->now = down + 0.90 * pace;
    acts_key(s, s->now, &g, EASE_STOP);
}
/// Down on its haunches, a leap as gravity has it, and down on its fore feet first.
static void pounces(Acts *s, const RPlay *p, const float here[4]) {
    const Beast *b = s->b;
    const Stood g = {0};
    double t = s->now, pace = b->f->gait ? most(1.2 * b->slow, 1.1) : b->slow;
    float far = p->far.is ? (float)p->far.v : 1.5f * (b->long_ + b->leg), high = mostf(p->high.is ? (float)p->high.v : mostf(0.42f * b->leg, b->f->gait ? 0.16f : 0.10f), 0.02f);
    double v = sqrt(2. * 9.81 * (double)high), air = 2. * v / 9.81, off = A(0.80), down = off + air, hind = down + 0.13 * pace;
    Stood w = g, o = g, u, m, l = g, q = g, e;
    PUTS(w.at, 0.f, -0.20f, -0.26f); PUTS(w.body, -3.f, 0.f, 0.f); PUTS(w.back, 6.f, 0.f); PUTS(w.neck, 18.f, 0.f); PUTS(w.head, -18.f, 0.f, 0.f); w.ears = 22.f; PUTS(w.tail, 6.f, 0.f);
    for (int k = 2; k < 4; k++) w.feet[k][3] = 10.f;
    // One that is low to begin with goes no lower than its legs fold.
    const float lowly = b->f->gait ? withinf(-b->down[0] / 0.62f, 0.15f, 1.f) : 1.f;
    w.at[1] *= lowly, w.at[2] *= lowly;
    KEY(A(0.40), w);
    w.at[0] = 0.03f; w.tail[1] = 26.f;
    KEY(A(0.52), w);
    w.at[0] = -0.03f; w.tail[1] = -26.f;
    KEY(A(0.64), w);
    PUTS(o.at, 0.f, 0.24f, 0.02f); PUTS(o.body, -22.f, 0.f, 0.f); PUTS(o.back, -10.f, 0.f); PUTS(o.neck, 6.f, 0.f); PUTS(o.head, 8.f, 0.f, 0.f); o.jaw = 10.f; o.ears = 30.f; PUTS(o.tail, -10.f, 0.f);
    FOOT(o, 0, 0.f, 0.22f, 0.5f, 30.f, 1.f); FOOT(o, 1, 0.f, 0.30f, 0.4f, 30.f, 1.f);
    for (int k = 2; k < 4; k++) o.feet[k][3] = 46.f;
    KEY(off, o);
    // Stretched out it is off the ground: its hind feet go with it from there, not held till a leg snaps straight.
    u = o;
    for (int k = 2; k < 4; k++) kept(b, k, &o, u.feet[k]);
    acts_key(s, off + 0.06 * most(pace, 0.4), &u, EASE_LINEAR);
    m = o;
    PUTS(m.at, 0.f, 0.10f, 0.f); PUTS(m.body, -4.f, 0.f, 0.f); PUTS(m.back, -6.f, 0.f);
    FOOT(m, 0, 0.f, 0.34f, 0.9f, 6.f, 1.f); FOOT(m, 1, 0.f, 0.38f, 0.8f, 6.f, 1.f); FOOT(m, 2, 0.f, -0.34f, 0.3f, 40.f, 1.f); FOOT(m, 3, 0.f, -0.40f, 0.2f, 40.f, 1.f);
    KEY(off + air * 0.45, m);
    PUTS(l.at, 0.f, 0.05f, 0.f); PUTS(l.body, 11.f, 0.f, 0.f); PUTS(l.back, 8.f, 0.f); PUTS(l.neck, -8.f, 0.f); PUTS(l.head, 6.f, 0.f, 0.f); l.jaw = 30.f; l.ears = 34.f; PUTS(l.tail, -24.f, 0.f);
    FOOT(l, 0, 0.f, 0.10f, 0.f, 0.f, 0.f); FOOT(l, 1, 0.f, 0.16f, 0.f, 0.f, 0.f); FOOT(l, 2, 0.f, 0.05f, 0.7f, 20.f, 1.f); FOOT(l, 3, 0.f, 0.f, 0.6f, 20.f, 1.f);
    KEY(down, l);
    PUTS(q.at, 0.f, 0.08f, -0.24f); PUTS(q.body, 7.f, 0.f, 0.f); PUTS(q.back, 10.f, 0.f); PUTS(q.neck, 20.f, 0.f); PUTS(q.head, 4.f, 0.f, 0.f); q.jaw = 4.f; q.ears = 30.f;
    FOOT(q, 2, 0.f, 0.06f, 0.f, 8.f, 0.f); FOOT(q, 3, 0.f, 0.f, 0.f, 8.f, 0.f); FOOT(q, 0, 0.f, 0.10f, 0.f, 0.f, 0.f); FOOT(q, 1, 0.f, 0.16f, 0.f, 0.f, 0.f);
    // One that is low to begin with keeps its chin off the floor.
    if (b->f->gait) {
        const float x = lowly;
        l.body[0] *= x; q.at[2] *= x; q.body[0] *= x; q.back[0] *= x;
        off_ground(s->m, b, &q);
    }
    MIXED(hind, q, l, 0.25f);
    KEY(hind + 0.12 * pace, q);
    leap(s, off, air, v, far, here, (double[4]){down, down, hind, hind});
    spread(s, off - 0.30 * pace, hind, 0.8f);
    acts_event(s, "takeoff", off, -1., NULL);
    acts_event(s, "hit", down - 0.05 * pace, 0.14 * pace, "forefoot_r");
    window(s->m, &s->tossed, off - 0.03, hind + 0.03);
    s->now = hind + 0.75 * pace;
    e = q;
    PUTS(e.at, 0.f, 0.02f, -0.05f); PUTS(e.body, 2.f, 0.f, 0.f); PUTS(e.neck, 4.f, 0.f); e.ears = 8.f;
    KEY(hind + 0.42 * pace, e);
    Stood on = g, m2 = g;
    memcpy(on.feet, q.feet, sizeof on.feet);
    acts_key(s, s->now, &on, EASE_STOP);
    // Small steps put its feet where they stand.
    FOOT(on, 1, 0.f, 0.08f, 0.12f, 16.f, 0.f); FOOT(on, 2, 0.f, 0.03f, 0.10f, 16.f, 0.f);
    KEY(s->now + 0.12 * pace, on);
    FOOT(m2, 0, 0.f, 0.05f, 0.12f, 16.f, 0.f);
    KEY(s->now + 0.24 * pace, m2);
    s->now += 0.40 * pace;
    acts_key(s, s->now, &g, EASE_STOP);
}
/// Drawn back, mouth open late; the head goes first, the body after it, and shut on it.
static void bites(Acts *s, const RPlay *p, float f) {
    const Stood g = {0};
    double t = s->now, pace = s->b->slow;
    float m = p->side.is && p->side.v == 0 ? 1.f : -1.f;
    Stood w = g, w2, o = g, h, r, e = g;
    PUTS(w.at, 0.f, -0.16f * f, -0.07f); PUTS(w.body, -4.f, 0.f, 0.f); PUTS(w.back, -3.f, 4.f * m); PUTS(w.neck, -24.f, 6.f * m); PUTS(w.head, 16.f, 0.f, 0.f); w.jaw = 6.f; w.ears = 34.f; PUTS(w.tail, -8.f, 0.f);
    KEY(A(0.26), w);
    w2 = stood_mix(&w, &g, -0.06f);
    w2.jaw = 12.f;
    KEY(A(0.33), w2);
    PUTS(o.at, 0.f, 0.14f * f, -0.05f); PUTS(o.body, 4.f, 0.f, 0.f); PUTS(o.back, 5.f, -3.f * m); PUTS(o.neck, 16.f, -4.f * m); PUTS(o.head, -14.f, 0.f, 14.f * m); o.jaw = 36.f; o.ears = 40.f; PUTS(o.tail, -14.f, 0.f);
    // On two legs all of it goes down and ahead over its hips.
    if (s->b->two) { o.body[0] = 14.f; o.tail[0] = 6.f; }
    KEY(A(0.43), o);
    h = o;
    h.at[1] = 0.22f * f;
    h.neck[0] = 22.f;
    PUTS(h.head, -4.f, 0.f, 10.f * m);
    h.jaw = 3.f;
    KEY(A(0.485), h);
    r = h;
    r.neck[1] = 16.f * m; r.head[1] = 14.f * m; r.head[2] = -10.f * m; r.jaw = 5.f;
    KEY(A(0.60), r);
    r.neck[1] = -14.f * m; r.head[1] = -12.f * m; r.head[2] = 10.f * m; r.at[1] = 0.10f * f;
    KEY(A(0.72), r);
    PUTS(e.at, 0.f, -0.03f, -0.02f); PUTS(e.neck, -6.f, 0.f); e.ears = 16.f;
    KEY(A(0.94), e);
    acts_event(s, "hit", A(0.44), 0.08 * pace, AT(s->b->f->joints, s->b->head).name);
    s->now = A(1.2);
    acts_key(s, s->now, &g, EASE_STOP);
}
static void is_hit(Acts *s, const RPlay *p, float f) {
    const Stood g = {0};
    double t = s->now, pace = s->b->slow;
    // Thrown away from where it comes: to its left, and ahead.
    float way = to_radians(p->way.is ? (float)p->way.v : 0.f), x = -sinf(way) * f, y = -cosf(way) * f;
    Stood h = g, l;
    PUTS(h.at, 0.09f * x, 0.12f * y, -0.05f * f); PUTS(h.body, -3.f * y, 4.f * x, -6.f * x); PUTS(h.back, -4.f * y, 6.f * x); PUTS(h.neck, -14.f * -y - 6.f, -16.f * x); PUTS(h.head, 12.f, -10.f * x, 12.f * x);
    h.jaw = 24.f; h.ears = 44.f; PUTS(h.tail, 22.f, 0.f);
    KEY(A(0.07), h);
    l = h;
    l.at[2] = -0.12f * f;
    PUTS(l.neck, 10.f, -8.f * x); PUTS(l.head, -4.f, -6.f * x, 0.f);
    l.jaw = 10.f;
    KEY(A(0.20), l);
    MIXED(A(0.45), l, g, 0.72f);
    acts_event(s, "hurt", A(0.), -1., NULL);
    spread(s, t, A(0.20), 0.22f);
    s->now = A(0.45 + 0.35 * (double)f);
    acts_key(s, s->now, &g, EASE_STOP);
}
/// How many degrees its nose points down as it stands.
static float nose_down(const Beast *b) {
    const Figure *f = b->f;
    const V3 at = AT(b->rest, b->head).t;
    float far = 0.f, down = 0.f;
    for (size_t i = 0; i < f->skin.n && i < f->mesh.at.n; i++) {
        if (f->skin.p[i].c[0].bone != b->head) continue;
        const V3 d = sub(f->mesh.at.p[i], at);
        if (d.c[1] < 0.f && -d.c[1] - d.c[2] > far) { far = -d.c[1] - d.c[2]; down = to_degrees(atan2f(-d.c[2], -d.c[1])); }
    }
    return down;
}
static bool shelled(const Beast *b) {
    bool is = false;
    for (size_t i = 0; i < b->f->mats.n; i++) is |= eq(b->f->mats.p[i], "Shell");
    for (size_t i = 0; i < b->f->named.n; i++) is |= eq(b->f->named.p[i], "Shell");
    return is;
}
/// Head down till its brow is ahead of it, back on its haunches, and into it with all it weighs.
static void butts(Acts *s, float f) {
    const Stood g = {0};
    const Beast *b = s->b;
    double t = s->now, pace = b->slow;
    const bool trunk = b->gear.trunk.n > 0;
    // An elephant has its tusks low before it already.
    const float over = trunk ? -8.f : withinf(76.f - nose_down(b), 8.f, 66.f);
    Stood w = g, w2, o = g, r;
    const float lowly = withinf(-b->down[0] / 0.62f, 0.15f, 1.f);
    PUTS(w.at, 0.f, -0.20f * f * lowly, -0.09f * lowly); PUTS(w.body, 2.f, 0.f, 0.f); PUTS(w.back, 5.f, 0.f); PUTS(w.neck, 0.45f * over, 0.f); PUTS(w.head, 0.55f * over, 0.f, 0.f); w.ears = 30.f; PUTS(w.tail, 10.f, 0.f);
    if (trunk) PUTS(w.trunk, 150.f, 0.f);
    for (int k = 2; k < 4; k++) w.feet[k][3] = 6.f;
    KEY(A(0.34), w);
    w2 = stood_mix(&w, &g, -0.07f);
    KEY(A(0.44), w2);
    o = w;
    PUTS(o.at, 0.f, 0.26f * f * lowly, -0.05f * lowly); PUTS(o.body, 3.f, 0.f, 0.f); PUTS(o.back, -4.f, 0.f); PUTS(o.neck, 0.30f * over - (trunk ? 14.f : 4.f), 0.f); PUTS(o.head, 0.70f * over - (trunk ? 10.f : 0.f), 0.f, 0.f); PUTS(o.tail, -10.f, 0.f);
    for (int k = 2; k < 4; k++) o.feet[k][3] = 22.f;
    KEY(A(0.56), o);
    // Stopped by what it met, and tossed up.
    r = o;
    PUTS(r.at, 0.f, 0.14f * f, -0.02f); PUTS(r.neck, 0.30f * over - 24.f, 0.f); PUTS(r.head, 0.35f * over - 8.f, 0.f, 0.f);
    for (int k = 2; k < 4; k++) r.feet[k][3] = 8.f;
    KEY(A(0.72), r);
    MIXED(A(0.95), r, g, 0.82f);
    acts_event(s, "hit", A(0.52), 0.10 * pace, AT(b->f->joints, b->head).name);
    s->now = A(1.25);
    acts_key(s, s->now, &g, EASE_STOP);
}
/// Its weight over on its fore feet, its rump up, and both hind feet out behind it.
static void kicks(Acts *s, float f) {
    const Stood g = {0};
    double t = s->now, pace = most(1.12 * s->b->slow, 1.0);
    // One that crouches lies too low to throw its feet back: its rump goes up with them.
    const float up = s->b->f->gait && eq(s->b->f->gait, "hop") ? 0.14f : 0.f;
    Stood w = g, u, o, r;
    PUTS(w.at, 0.f, -0.04f, -0.10f); PUTS(w.body, -3.f, 0.f, 0.f); PUTS(w.back, 7.f, 0.f); PUTS(w.neck, 12.f, 0.f); w.ears = 34.f; PUTS(w.tail, 8.f, 0.f);
    KEY(A(0.24), w);
    u = g;
    const float lowly = 0.4f + 0.6f * withinf(-s->b->down[0] / 0.62f, 0.15f, 1.f);
    PUTS(u.at, 0.f, 0.09f, up); PUTS(u.body, 12.f * lowly, 0.f, 0.f); PUTS(u.back, 9.f, 0.f); PUTS(u.neck, 16.f, 0.f); PUTS(u.head, -6.f, 0.f, 0.f); u.ears = 40.f; PUTS(u.tail, 24.f, 0.f);
    FOOT(u, 2, 0.02f, 0.14f, 2.3f, 20.f, 1.f); FOOT(u, 3, 0.02f, 0.10f, 2.1f, 20.f, 1.f);
    KEY(A(0.44), u);
    o = u;
    PUTS(o.at, 0.f, -0.06f, 0.10f + up); PUTS(o.body, 19.f * f * lowly, 0.f, 0.f); PUTS(o.back, -8.f, 0.f); PUTS(o.neck, 22.f, 0.f);
    FOOT(o, 2, 0.04f, -0.70f, 1.2f, 30.f, 1.f); FOOT(o, 3, 0.04f, -0.64f, 1.0f, 30.f, 1.f);
    KEY(A(0.57), o);
    r = u;
    PUTS(r.at, 0.f, 0.05f, up); PUTS(r.body, 7.f * lowly, 0.f, 0.f);
    // Legs that stand out to the side have less way back to the floor.
    if (s->b->f->gait) { FOOT(r, 2, 0.f, -0.02f, 0.9f, 14.f, 0.8f); FOOT(r, 3, 0.f, -0.04f, 0.8f, 14.f, 0.8f); }
    else { FOOT(r, 2, 0.f, -0.10f, 0.9f, 18.f, 1.f); FOOT(r, 3, 0.f, -0.12f, 0.8f, 18.f, 1.f); }
    KEY(A(s->b->f->gait ? 0.74 : 0.80), r);
    PUTS(w.at, 0.f, 0.f, -0.07f); PUTS(w.neck, 6.f, 0.f); w.ears = 16.f;
    KEY(A(s->b->f->gait ? 0.90 : 0.93), w);
    acts_event(s, "takeoff", A(0.30), -1., NULL);
    acts_event(s, "hit", A(0.52), 0.10 * pace, foot_name(s, 3));
    for (int k = 2; k < 4; k++) acts_event(s, "footstep", A(0.88), -1., foot_name(s, k));
    s->now = A(1.24);
    acts_key(s, s->now, &g, EASE_STOP);
}
/// Its legs go, it comes down on its side and lies there.
static void falls(Acts *s, const RPlay *p) {
    static const float FOLD[4] = {0.10f, 0.16f, 0.05f, -0.05f}, AHEAD[4] = {0.18f, 0.02f, -0.02f, -0.16f}, UP[4] = {0.5f, 0.9f, 0.4f, 0.8f};
    const Stood g = {0};
    double t = s->now, pace = s->b->slow;
    float m = p->side.is && p->side.v == 0 ? 1.f : -1.f, lie = s->b->down[1];
    Stood a = g, k = g, over, d = g, hit, bounce;
    PUTS(a.at, 0.05f * m, 0.02f, -0.10f); PUTS(a.body, 8.f, 0.f, 8.f * -m); PUTS(a.neck, -14.f, 10.f * m); PUTS(a.head, 8.f, 0.f, (s->b->gear.stiff ? 8.f : 14.f) * m); a.jaw = 18.f; a.ears = 34.f;
    KEY(A(0.16), a);
    // Those with a gait of their own have more skin about their elbows: they go down less before they go over.
    const bool own = s->b->f->gait != NULL;
    const float under = own ? 1.f : 2.8f;
    // A frog sits on its belly already: it goes over from there.
    const bool squats = own && eq(s->b->f->gait, "leap");
    const float low = squats ? 0.05f : own ? -0.13f : -0.06f, laid_ = squats ? 0.f : 1.f;
    PUTS(k.at, squats ? 0.10f * m : 0.16f * m, 0.f, low); PUTS(k.body, 6.f, 0.f, squats ? -15.f * m : (own ? -34.f : -12.f) * m); PUTS(k.back, 6.f, 6.f * m); PUTS(k.neck, 8.f, 14.f * m); PUTS(k.head, 4.f, 0.f, 0.f); k.jaw = 12.f; k.ears = 26.f;
    // They fold under it where they stand: what bore it gives way first, and is thrown clear as it goes over. (Folded further before it leans, they
    // drew the skin of a wolf, a deer and a lion in under their elbows.)
    for (int i = 0; i < 4; i++) FOOT(k, i, 0.f, 0.f, under, 18.f * laid_, 0.f);
    KEY(A(0.40), k);
    over = k;
    PUTS(over.at, 0.27f * m, 0.f, low + 0.42f * (lie - low)); over.body[2] = -58.f * m;
    for (int i = 0; i < 4; i++) FOOT(over, i, 0.f, FOLD[i], own ? 0.3f : 0.8f, 24.f * laid_, 1.f);
    KEY(A(0.54), over);
    PUTS(d.at, 0.42f * m, 0.f, lie); PUTS(d.body, 0.f, 4.f * m, -86.f * m); PUTS(d.back, 4.f, 0.f); PUTS(d.neck, 6.f, 0.f); PUTS(d.head, 4.f, 0.f, 0.f); d.jaw = 9.f;
    for (int i = 0; i < 4; i++) FOOT(d, i, 0.f, AHEAD[i], UP[i], 20.f, 1.f);
    hit = bounce = d;
    hit.at[2] = lie - 0.01f;
    PUTS(hit.neck, -6.f, -12.f * m);
    KEY(A(0.70), hit);
    bounce.at[2] += 0.02f;
    PUTS(bounce.neck, 2.f, 6.f * m);
    KEY(A(0.82), bounce);
    KEY(A(0.98), d);
    acts_event(s, "land", A(0.68), -1., NULL);
    key1(s->m, &s->wings, t, 0.f, EASE_SMOOTH);
    key1(s->m, &s->wings, A(0.45), 0.35f, EASE_SMOOTH);
    key1(s->m, &s->wings, A(1.0), 0.16f, EASE_SMOOTH);
    window(s->m, &s->tossed, A(0.08), 1e6);
    s->now = A(1.1) + most(p->hold, 0.4);
    acts_key(s, s->now, &d, EASE_STOP);
}
/// Its feet step to where they will be, one after another, and back again as it gets up.
static Stood stepped(const Beast *b, const Stood *q, float x, bool down) {
    static const float IN[4] = {0.45f, 0.60f, 0.05f, 0.22f}, OUT[4] = {0.62f, 0.52f, 0.40f, 0.28f};
    const Stood g = {0};
    Stood p = stood_mix(&g, q, quick(x));
    for (int k = 0; k < 4; k++) {
        // Getting up they are where they stand before it is.
        float on = clamp01f(down ? (x - IN[k]) / 0.36f : (x - OUT[k]) / 0.32f), y = quick(on);
        const float *to = q->feet[k];
        for (int i = 0; i < 2; i++) p.feet[k][i] = to[i] * y;
        p.feet[k][2] = b->two && k < 2 ? to[2] * y : (down ? 0.34f : 0.40f) * leastf(fabsf(to[1]) + fabsf(to[0]), 0.4f) * sinf(PIf * on);
    }
    return p;
}
/// A head that goes down till its mouth is at the grass, as far as its neck and its forehand let it.
static void to_ground(Mem *m, const Beast *b, Stood *q) {
    const Figure *f = b->f;
    V3s on = {0};
    const Trs head = AT(b->rest, b->head), here = TRS_HERE;
    for (size_t i = 0; i < f->skin.n && i < f->mesh.at.n; i++) if (f->skin.p[i].c[0].bone == b->head || f->skin.p[i].c[0].bone == b->jaw) PUSH(m, on, quat_turn(quat_inv(head.r), sub(f->mesh.at.p[i], head.t)));
    Pose p = rig_rest(m, f);
    for (int n = 0; n < 44; n++) {
        const Still of = {b, q};
        stand_as(m, b, &(Asked){&of, still_at, still_foot, still_wave}, 0., &here, 0.f, p);
        const Trs g = member_at(f, p, b->head);
        float low = 3.40282347e+38f;
        for (size_t i = 0; i < on.n; i++) low = leastf(low, trs_point(&g, on.p[i]).c[2]);
        const float left = low / b->leg - 0.035f;
        if (left < 0.f) { if (n && left < -0.03f) { q->neck[0] -= 1.5f; continue; } break; }
        // Its neck first, then its forehand down on its bent fore legs; what is still missing its neck again.
        const bool low_ = q->body[0] >= 20.f;
        if (q->neck[0] < (low_ ? 60.f : 50.f)) q->neck[0] += withinf(60.f * left, 1.f, 4.f);
        if (!low_) { q->body[0] += 0.8f; q->at[2] -= 0.006f; }
        if (q->neck[0] > 40.f && q->head[0] > -34.f) q->head[0] -= 1.2f;
    }
}
/// Up on its hind legs, as far as `up` degrees: the hips stay over the feet they stand on.
static void reared(const Beast *b, Stood *q, float up) {
    const float half = 0.5f * b->long_ / b->leg, a = to_radians(up);
    q->body[0] = -up;
    q->at[1] = -half * (1.f - cosf(a)) - 0.10f * sinf(a);
    q->at[2] = half * sinf(a) - 0.05f * sinf(a);
}
static bool gestures(Acts *s, const RPlay *p, const char *kind, const char **why) {
    const Beast *b = s->b;
    const Stood g = {0};
    double t = s->now, pace = b->slow;
#define HOLD(usual) (p->hold > 0. ? p->hold : (usual) * pace)
    if (ONE_OF(kind, "howl", "roar")) {
        bool howl = eq(kind, "howl");
        Stood w = g, h = g, z;
        PUTS(w.at, 0.f, -0.04f, -0.03f); PUTS(w.neck, 14.f, 0.f); PUTS(w.head, 12.f, 0.f, 0.f); w.ears = 10.f;
        KEY(A(0.32), w);
        PUTS(h.at, 0.f, howl ? -0.05f : 0.05f, 0.f); PUTS(h.body, howl ? -5.f : -2.f, 0.f, 0.f); PUTS(h.neck, howl ? -46.f : -10.f, 0.f); PUTS(h.head, howl ? -34.f : -10.f, 0.f, 0.f);
        // An elephant trumpets: its trunk goes up before it.
        if (b->gear.trunk.n) { PUTS(w.trunk, 40.f, 0.f); KEY(A(0.32), w); PUTS(h.trunk, howl ? -190.f : -130.f, 0.f); }
        h.jaw = howl ? 20.f : 38.f; h.ears = 30.f; PUTS(h.tail, howl ? 4.f : -16.f, 0.f);
        MIXED(A(0.62), h, w, -0.04f);
        KEY(A(0.74), h);
        double long_ = HOLD(1.3);
        for (int i = 1; !howl && (double)i * 0.12 * pace < long_; i++) { Stood q = h; q.head[2] = q.neck[1] = i % 2 == 0 ? 7.f : -7.f; KEY(A(0.74) + (double)i * 0.12 * pace, q); }
        z = h;
        z.neck[0] += 4.f;
        z.jaw *= 0.8f;
        KEY(A(0.74) + long_, z);
        acts_event(s, kind, A(0.60), long_, AT(b->f->joints, b->head).name);
        if (!howl) spread(s, A(0.30), A(0.74) + long_, 0.75f);
        s->now = A(1.35) + long_;
    } else if (ONE_OF(kind, "sit", "lie")) {
        // Hips down first; a body that lies puts its elbows down after.
        bool sit = eq(kind, "sit");
        Stood q = g, w = g, low, o = g;
        PUTS(q.at, 0.f, -0.10f, -0.26f); PUTS(q.body, -24.f, 0.f, 0.f); PUTS(q.back, -6.f, 0.f); PUTS(q.neck, 16.f, 0.f); PUTS(q.head, 10.f, 0.f, 0.f); PUTS(q.tail, 24.f, 0.f);
        for (int k = 2; k < 4; k++) FOOT(q, k, 0.07f, 0.16f, 0.f, laid(b->steep[k], 22.f), 0.f);
        // One that has its belly near the ground as it stands sits down no further than that.
        if (sit && b->f->gait && !b->two) {
            const float x = withinf(-b->down[0] / 0.62f, 0.05f, 1.f);
            PUTS(q.at, 0.f, -0.10f * x, -0.26f * x); q.body[0] = -24.f * x; q.back[0] = -6.f * x; q.neck[0] = 16.f * x; q.head[0] = 10.f * x; q.tail[0] = 30.f;
            for (int k = 2; k < 4; k++) FOOT(q, k, 0.07f * x, 0.16f * x, 0.f, x * laid(b->steep[k], 22.f), 0.f);
            // Under a shell it lets itself down flat.
            if (shelled(b)) { q = g; q.at[2] = 0.94f * b->down[0]; }
        }
        if (!sit) {
            // Cattle and camels fold their fore legs back under them; others lay them out before them.
            const bool own = b->f->gait != NULL, tucks = own && (b->gear.stiff || eq(b->f->gait, "pace")), big = b->leg > 0.65f;
            PUTS(q.at, 0.f, 0.02f, b->down[0] - (tucks ? big ? 0.045f : 0.025f : 0.f)); PUTS(q.body, -3.f, 0.f, 0.f); PUTS(q.back, 2.f, 0.f); PUTS(q.neck, -4.f, 0.f); PUTS(q.head, 4.f, 0.f, 0.f);
            for (int k = 0; k < 4; k++) FOOT(q, k, k < 2 ? 0.04f : 0.10f, k < 2 ? 0.50f - 0.05f * (float)k : b->under, 0.f, laid(b->steep[k], 14.f), 0.f);
            for (int k = 0; own && k < 2; k++) { if (tucks) { FOOT(q, k, 0.f, 0.18f - 0.05f * (float)k, -0.05f, 120.f, 0.f); q.feet[2 + k][1] *= big ? 1.f : 0.9f; } else FOOT(q, k, 0.02f, 0.20f - 0.05f * (float)k, 0.02f, laid(b->steep[k], 14.f), 0.f); }
            // A cow would lie on its udder with its chest in the air: it nods half of what that takes, and the udder gives. A camel's belly rises
            // behind: it goes down there until all of it lies.
            const bool paces = own && eq(b->f->gait, "pace");
            if (tucks && (b->nod > 4.f || (paces && b->nod < -4.f))) {
                const float nod = to_radians(q.body[0] = b->nod * (paces ? 1.f : 0.5f)), on = AT(b->rest, b->pelvis).t.c[2] + b->chest.c[2] * cosf(nod) + b->chest.c[1] * sinf(nod);
                q.at[2] = withinf((paces ? 0.01f : 0.05f) - on / b->leg, -1.3f, 0.f);
            }
            if (b->gear.trunk.n) PUTS(q.trunk, -70.f, 0.f);
        }
        // One on two legs has them folded under it either way, as a bird has: its heels under its hips, its knees ahead by its ribs.
        if (b->two) {
            q = g;
            PUTS(q.at, 0.f, 0.02f, (sit ? 0.72f : 0.85f) * b->down[0]); PUTS(q.body, sit ? -5.f : 0.f, 0.f, 0.f);
            for (int k = 0; k < 2; k++) FOOT(q, k, 0.f, 0.12f, 1.5f, 0.f, 1.f);
            PUTS(q.neck, sit ? 4.f : 14.f, 0.f); PUTS(q.tail, -6.f, 0.f);
            for (int k = 2; k < 4; k++) FOOT(q, k, 0.04f, sit ? 0.14f : 0.21f, 0.f, laid(b->steep[k], sit ? 22.f : 12.f), 0.f);
        }
        PUTS(w.at, 0.f, -0.03f, 0.01f); PUTS(w.neck, -8.f, 0.f);
        KEY(A(0.16), w);
        for (int i = 1; i <= 8; i++) { double x = (double)i / 8.; Stood on = stepped(b, &q, (float)x, true); acts_key(s, A(0.16 + 0.54 * x), &on, i == 8 ? EASE_SMOOTH : EASE_LINEAR); }
        low = q;
        low.at[2] -= 0.012f;
        low.neck[0] += 3.f;
        KEY(A(0.78), low);
        KEY(A(0.94), q);
        double z = A(0.94) + HOLD(2.);
        KEY(z, q);
        for (int i = 1; i <= 8; i++) {
            double x = (double)i / 8.;
            Stood on = stepped(b, &q, 1.f - (float)x, false);
            float y = (float)sin(PId * x);
            on.at[1] += 0.06f * y;
            on.neck[0] += 8.f * y;
            acts_key(s, z + 0.60 * pace * x, &on, i == 8 ? EASE_SMOOTH : EASE_LINEAR);
        }
        // Up, it goes a little past and comes back, its head last.
        PUTS(o.at, 0.f, 0.012f, 0.008f); PUTS(o.neck, -5.f, 0.f); PUTS(o.back, -1.5f, 0.f); PUTS(o.tail, -4.f, 0.f);
        KEY(z + 0.76 * pace, o);
        s->now = z + 1.10 * pace;
    } else if (eq(kind, "shake_off")) {
        // From the nose back to the tail, quick.
        enum { N = 9 };
        Stood w = g;
        PUTS(w.at, 0.f, 0.f, -0.05f); PUTS(w.neck, 14.f, 0.f); PUTS(w.head, 4.f, 0.f, 0.f); w.ears = 12.f;
        KEY(A(0.22), w);
        for (int i = 0; i < N; i++) {
            float a = (i % 2 == 0 ? 1.f : -1.f) * (1.f - fabsf((float)i / (float)N - 0.35f));
            Stood q = w;
            q.head[2] = 30.f * a; q.head[1] = 6.f * a; q.neck[1] = 9.f * a; q.body[2] = 8.f * a; q.back[1] = 4.f * a; q.tail[1] = 40.f * a; q.ears = 24.f * a;
            KEY(A(0.32 + 0.075 * (double)i), q);
        }
        s->now = A(0.32 + 0.075 * (double)N + 0.45);
        MIXED(A(0.32 + 0.075 * (double)N + 0.12), g, w, 0.4f);
    } else if (eq(kind, "sniff")) {
        static const float LEFT[4] = {10.f, -4.f, -13.f, 3.f}, DOWN[4] = {0.f, 3.f, 0.f, 3.f}, NOD[4] = {0.f, -5.f, 0.f, -5.f};
        Stood q = g;
        PUTS(q.at, 0.f, 0.03f, -0.07f); PUTS(q.body, 5.f, 0.f, 0.f); PUTS(q.back, 9.f, 0.f); PUTS(q.neck, 44.f, 0.f); PUTS(q.head, -6.f, 0.f, 0.f); PUTS(q.tail, -6.f, 0.f);
        if (b->two) { PUTS(q.at, 0.f, -0.08f, -0.14f); q.body[0] = 28.f; q.neck[0] = 52.f; q.head[0] = 14.f; q.tail[0] = 14.f; off_ground(s->m, b, &q); }
        else if (b->f->gait) off_ground(s->m, b, &q);
        KEY(A(0.55), q);
        double long_ = HOLD(1.6);
        for (int i = 1; (double)i * 0.26 * pace < long_; i++) { Stood r = q; r.neck[1] = LEFT[i % 4]; r.neck[0] += DOWN[i % 4]; r.head[0] += NOD[i % 4]; KEY(A(0.55) + (double)i * 0.26 * pace, r); }
        s->now = A(1.15) + long_;
    } else if (one_of(kind, creature_GESTURES + 6, 4) && b->two) {
        *why = rig_words(s->m, "gesture(%s) is for a beast on four legs", rig_quoted(s->m, kind));
        return false;
    } else if (eq(kind, "graze")) {
        // Down to the grass, a bite torn off to one side and then the other, and up a little to chew.
        const bool trunk = b->gear.trunk.n > 0;
        Stood q = g, up;
        PUTS(q.at, 0.f, 0.02f, -0.02f); PUTS(q.back, 4.f, 0.f); PUTS(q.neck, trunk ? 6.f : 26.f, 0.f); q.ears = 6.f;
        if (!trunk) to_ground(s->m, b, &q);
        up = stood_mix(&q, &g, 0.10f);
        KEY(A(0.90), q);
        double long_ = HOLD(4.), x = A(0.90), to = A(0.90) + long_;
        for (int i = 0; x + 0.5 * pace < to; i++) {
            const float m = i % 2 ? -1.f : 1.f;
            if (trunk) {
                // It takes hold with its trunk and brings that to its mouth.
                Stood d = q, e = q;
                PUTS(d.trunk, -46.f, 18.f * m); PUTS(e.trunk, 205.f, 0.f); e.jaw = 16.f; PUTS(e.neck, -4.f, 0.f);
                KEY(x + 0.55 * pace, d);
                KEY(x + 1.30 * pace, e);
                e.jaw = 4.f;
                KEY(x + 1.60 * pace, e);
                x += 2.0 * pace;
                continue;
            }
            for (int k = 0; k < 3 && x + 0.32 * pace < to; k++, x += 0.32 * pace) {
                Stood a = q, c = q;
                a.neck[1] = c.neck[1] = 7.f * m; a.jaw = 9.f; a.head[0] += 2.f;
                c.head[0] -= 6.f; c.head[1] = 5.f * m; c.neck[0] -= 1.5f;
                KEY(x + 0.12 * pace, a);
                KEY(x + 0.24 * pace, c);
            }
            for (int k = 0; k < 4 && x + 0.20 * pace < to; k++, x += 0.20 * pace) { Stood c = up; c.jaw = k % 2 ? 1.f : 7.f; c.neck[1] = 4.f * m; KEY(x + 0.20 * pace, c); }
        }
        KEY(to, q);
        s->now = to + 1.0 * pace;
    } else if (ONE_OF(kind, "rear", "drum")) {
        const bool drum = eq(kind, "drum");
        if (drum && !(b->f->gait && eq(b->f->gait, "knuckle"))) { *why = "gesture(\"drum\") is an ape's, with fists for its chest; what stands on four feet can rear"; return false; }
        const float high = drum ? 40.f : 46.f;
        Stood w = g, h = g, a, l = g;
        PUTS(w.at, 0.f, -0.08f, -0.12f); PUTS(w.body, 3.f, 0.f, 0.f); PUTS(w.neck, 10.f, 0.f);
        KEY(A(0.30), w);
        reared(b, &h, high);
        PUTS(h.back, drum ? -4.f : 4.f, 0.f); PUTS(h.neck, 0.45f * high, 0.f); PUTS(h.head, 0.40f * high, 0.f, 0.f); h.ears = 14.f; PUTS(h.tail, 0.5f * high, 0.f); h.jaw = 12.f;
        FOOT(h, 0, 0.f, 0.30f, 1.5f, 40.f, 1.f); FOOT(h, 1, 0.f, 0.22f, 2.0f, 40.f, 1.f);
        if (drum) for (int k = 0; k < 2; k++) FOOT(h, k, -0.10f, -0.08f, 3.2f, -60.f, 1.f);
        a = stood_mix(&g, &h, 0.45f);
        FOOT(a, 0, 0.f, 0.16f, 0.9f, 30.f, 1.f); FOOT(a, 1, 0.f, 0.12f, 1.1f, 30.f, 1.f);
        KEY(A(0.48), a);
        KEY(A(0.78), h);
        double long_ = HOLD(drum ? 1.6 : 0.9), step = (drum ? 0.11 : 0.30) * pace;
        for (int i = 1; (double)i * step < long_; i++) {
            Stood q = h;
            const int k = i % 2;
            if (drum) {
                // The one that has struck is out again as the other comes in.
                FOOT(q, k, -0.16f, -0.34f, 3.4f, -60.f, 1.f); FOOT(q, 1 - k, 0.04f, 0.04f, 3.0f, -60.f, 1.f);
                q.body[1] = k ? 3.f : -3.f;
                acts_event(s, "drum", A(0.78) + (double)i * step, -1., foot_name(s, k));
            } else { FOOT(q, k, 0.f, 0.42f, 1.0f, 10.f, 1.f); FOOT(q, 1 - k, 0.f, 0.18f, 2.3f, 50.f, 1.f); q.body[0] += k ? 2.f : -2.f; }
            KEY(A(0.78) + (double)i * step, q);
        }
        const double z = A(0.78) + long_;
        KEY(z, h);
        acts_key(s, z + 0.24 * pace, &a, EASE_LINEAR);
        PUTS(l.at, 0.f, 0.03f, -0.10f); PUTS(l.body, 4.f, 0.f, 0.f); PUTS(l.neck, 12.f, 0.f);
        KEY(z + 0.42 * pace, l);
        for (int k = 0; k < 2; k++) acts_event(s, "footstep", z + 0.40 * pace, -1., foot_name(s, k));
        s->now = z + 0.85 * pace;
    } else if (eq(kind, "hide")) {
        if (!shelled(b)) { *why = "gesture(\"hide\") draws head and feet in under a shell: a turtle's. Another beast can lie"; return false; }
        // In at once, and out again a little at a time, looking first.
        Stood q = g, half;
        PUTS(q.at, 0.f, 0.f, 0.96f * b->down[0]); q.drawn = 0.66f; PUTS(q.neck, 4.f, 0.f);
        for (int k = 0; k < 4; k++) FOOT(q, k, -0.16f, k < 2 ? -0.22f : 0.24f, 3.0f, 0.f, 1.f);
        KEY(t + 0.22 * pace, q);
        const double z = t + 0.22 * pace + HOLD(2.);
        KEY(z, q);
        half = q;
        half.drawn = 0.55f;
        KEY(z + 0.9 * pace, half);
        half.neck[1] = 14.f;
        KEY(z + 1.3 * pace, half);
        half.neck[1] = -14.f; half.drawn = 0.35f;
        KEY(z + 1.8 * pace, half);
        s->now = z + 2.9 * pace;
    } else {
        *why = rig_words(s->m, "gesture(%s) is for a person's body, on two legs with hands; a beast's has %s, %s, %s, %s, %s, %s, %s, %s, %s, %s", rig_quoted(s->m, kind),
            creature_GESTURES[0], creature_GESTURES[1], creature_GESTURES[2], creature_GESTURES[3], creature_GESTURES[4], creature_GESTURES[5], creature_GESTURES[6], creature_GESTURES[7], creature_GESTURES[8], creature_GESTURES[9]);
        return false;
    }
    acts_key(s, s->now, &g, EASE_STOP);
    return true;
}
static bool acts_one(Acts *s, const RPlay *p, const double *whole, const char **why) {
    const Stood g = {0};
    float f = (float)within(p->power, 0.3, 2.), here[4];
    const char *kind = member_text(s->m, p->kind);
    bool two = s->b->two;
    member_along(s->gone, 4, s->now, -1., here);
    KEY(s->now, g);
    switch (p->what) {
        case PLAY_WHAT_IDLE: case PLAY_WHAT_STANCE: idles(s, p, whole); return true;
        case PLAY_WHAT_LOOK: return looks(s, p, here, why);
        case PLAY_WHAT_STRIKE:
            // With no kind told it bites.
            if (*kind && !eq(kind, "slash") && !one_of(kind, creature_STRIKES, 5)) { *why = rig_words(s->m, "strike(%s) is for a person's body, on two legs with hands; a beast's has bite, pounce, claw, butt, kick", rig_quoted(s->m, kind)); return false; }
            if (two && ONE_OF(kind, "butt", "kick")) { *why = rig_words(s->m, "strike(%s) is for a beast on four legs", rig_quoted(s->m, kind)); return false; }
            // What grazes and goes in a way of its own puts its head down where others bite.
            if (eq(kind, "butt") || (!eq(kind, "bite") && !one_of(kind, creature_STRIKES, 5) && s->b->f->gait && (s->b->gear.stiff || s->b->gear.trunk.n))) { butts(s, f); return true; }
            if (eq(kind, "kick")) { kicks(s, f); return true; }
            if (eq(kind, "claw")) { if (two) rakes(s, p); else claws(s, p); }
            else if (eq(kind, "pounce")) { if (two) drops(s, p, here); else pounces(s, p, here); }
            else bites(s, p, f);
            return true;
        case PLAY_WHAT_HIT: is_hit(s, p, f); return true;
        case PLAY_WHAT_FALL: falls(s, p); return true;
        case PLAY_WHAT_GESTURE: return gestures(s, p, kind, why);
        case PLAY_WHAT_BLOCK: case PLAY_WHAT_DODGE: case PLAY_WHAT_JUMP: case PLAY_WHAT_FACE: break;
    }
    *why = "a beast has idle(), look(), strike(\"bite\", \"pounce\", \"claw\", \"butt\", \"kick\"), hurt(), fall(), gesture() and walk(), whose fast ones are a trot and a gallop";
    return false;
}

// ---- all of it as frames
typedef struct { double when; int side; } Flick;
LIST(Flick, Flicks);
/// `keys`: those of a pose, seven numbers of it in each list. `t`: the moment that is drawn.
typedef struct {
    const Beast *b; const Acts *s; Keys keys[PARTS];
    double end, breaths, fps, t; bool round, fell; Waves waves[5]; Flicks flicks;
    Trs root; float floor; Poses frames;
} Reel;
/// Thrown it does none of that; it leaves off a little before, and takes it up again after.
static float calm(const Reel *q, double t) {
    float o = 1.f;
    for (size_t i = 0; i < q->s->tossed.n; i++) { const double *w = q->s->tossed.p[i].c; o = leastf(o, (float)clamp01(most(w[0] - t, t - w[1]) / (0.25 * q->b->slow))); }
    return o;
}
static Stood reel_at(const void *of, double t) {
    const Reel *q = of;
    double end = most(q->end, 1e-6), t0 = q->round ? remd(t, end) : within(t, 0., q->end);
    float v[PARTS * 7];
    for (int i = 0; i < PARTS; i++) member_along(q->keys[i], 7, t0, -1., v + i * 7);
    Stood p;
    memcpy(&p, v, sizeof p);
    float u = (float)(t0 / end), k = calm(q, t0), breath = (float)sin(t0 / end * q->breaths * TAUd);
    p.back[0] += 0.9f * breath * k;
    p.neck[0] += -0.8f * breath * k + 1.6f * chance_wave(&q->waves[0], u) * k;
    p.at[2] += 0.004f * breath * k;
    p.neck[1] += 1.8f * chance_wave(&q->waves[3], u) * k;
    // On two legs it is the tail that keeps the balance: it goes further.
    p.tail[1] += (q->b->two ? 22.f : 13.f) * chance_wave(&q->waves[1], u) * k;
    p.tail[0] += 5.f * chance_wave(&q->waves[2], u) * k;
    p.trunk[0] += (-14.f + 16.f * chance_wave(&q->waves[2], u)) * k;
    p.trunk[1] += 34.f * chance_wave(&q->waves[1], u) * k;
    // What has a trunk has no neck to speak of: that is what it has a trunk for.
    if (q->b->gear.trunk.n) { for (int i = 0; i < 2; i++) p.neck[i] *= 0.45f; for (int i = 0; i < 3; i++) p.head[i] *= 0.6f; }
    return p;
}
static PawAt reel_foot(const void *of, int k, const Stood *p) {
    const Reel *q = of;
    const Beast *b = q->b;
    const Paw *l = &b->legs[k];
    const float *own = p->feet[k];
    V3 a = AT(b->rest, l->limb[2]).t;
    // Where it stands on the ground: where it last stepped to.
    float v[5] = {0.f}, side = SIDE_OF(k % 2);
    if (q->s->step[k].n) member_along(q->s->step[k], 5, within(q->t, 0., q->end), -1., v);
    // Letting go it is drawn in under the body, not lifted off the ground.
    float up = 0.f;
    if (!q->fell) { float x = mostf(own[2], 0.f) * (1.f - own[4]), y = x / 0.45f; up = x / sqrtf(1.f + y * y); }
    V3 on = trs_point(&q->root, v3(a.c[0] + v[0] + own[0] * b->leg * side * (1.f - own[4]), a.c[1] + v[1] - own[1] * b->leg * (1.f - own[4]), a.c[2] + v[2] + up * b->leg)), by;
    // Tipped, it rolls over its toes and stays where it stands.
    float tip = own[3] + v[3];
    if (tip < 0.f) {
        V3 toe = l->toe == NO_BONE ? v3(0.f, 0.f, 0.f) : sub(a, AT(b->rest, l->toe).t);
        by = sub(quat_turn(turn_by(XWAY, tip), toe), toe);
        by.c[2] = mostf(by.c[2], sole_clear(&l->sole, (double)tip, 0.) - a.c[2]);
    } else { V2 r = sole_roll(&l->sole, (double)tip); by = v3(0.f, r.c[0], r.c[1] - sole_roll(&l->sole, 0.).c[1]); }
    return (PawAt){add(on, quat_turn(q->root.r, by)), tip, b->two && k < 2 ? 1.f : clamp01f(own[4] + v[4])};
}
static void reel_wave(const void *of, size_t k, float out[2]) {
    const Reel *q = of;
    out[0] = 0.f;
    out[1] = 5.f * chance_wave(&q->waves[4], (float)remd((q->t - 0.07 * (double)k) / most(q->end, 1e-6), 1.)) * calm(q, q->t);
}
static void reel_draw(void *of, size_t from, size_t to) {
    const Reel *all = of;
    const Beast *b = all->b;
    const Figure *f = b->f;
    Mem m;
    mem_open(&m);
    for (size_t i = from; i < to; i++) {
        Reel q = *all;
        double t = q.t = (double)i / q.fps, end = most(q.end, 1e-6);
        float g[4];
        member_along(q.s->gone, 4, within(t, 0., q.end), -1., g);
        Trs own = {v3(g[0], g[1], g[2]), turn_by(ZWAY, g[3]), {{1.f, 1.f, 1.f}}}, here = trs_then(&q.root, &own);
        Pose p = AT(q.frames, i);
        stand_as(&m, b, &(Asked){&q, reel_at, reel_foot, reel_wave}, t, &here, q.floor, p);
        if (b->gear.wings.n) {
            // Shut along it but where an act spreads them; they lift as it breathes.
            float open = limb_along1(q.s->wings, within(t, 0., q.end), -1.), breath = (float)sin(t / end * q.breaths * TAUd);
            wings_fold(&b->gear, f, p, clamp01f(open + 0.012f * breath * calm(&q, t) + 0.012f));
        }
        for (size_t k = 0; k < q.flicks.n; k++) {
            float x = (float)((t - q.flicks.p[k].when) / 0.09);
            for (size_t e = 0; e < b->ears.n; e++) {
                const Ear *ear = &b->ears.p[e];
                if ((ear->side > 0.f) != (q.flicks.p[k].side == 0)) continue;
                float v = expf(-x * x) * 22.f * calm(&q, t);
                Quat rest = AT(b->rest, ear->j).r, *r = &AT(p, ear->j).r;
                *r = quat_norm(quat_mul(*r, quat_mul(quat_inv(rest), quat_mul(turn_by(ZWAY, v * ear->side), rest))));
                break;
            }
        }
        // Fallen, nothing of it is in the floor.
        bool lies = false;
        for (size_t k = 0; k < q.s->tossed.n; k++) lies |= q.s->tossed.p[k].c[1] > 1e5 && t > q.s->tossed.p[k].c[0];
        if (!lies) continue;
        V3s at = rig_posed(&m, f, p, (Floats){0}, 1);
        float low = 3.40282347e+38f;
        for (size_t k = 0; k < at.n; k++) low = leastf(low, at.p[k].c[2]);
        if (low < q.floor) { Trs up = member_at(f, p, b->pelvis); up.t = add(up.t, v3(0.f, 0.f, q.floor - low)); member_global(f, p, b->pelvis, &up); }
    }
    mem_close(&m);
}
static Ats shapes_of(Mem *m, const Figure *f, const char *name) {           // a shape of the face, or its two sides
    Ats o = {0};
    static const char *const ENDS[3] = {"", "_l", "_r"};
    for (int e = 0; e < 3 && !(e == 1 && o.n); e++) { const char *n = rig_words(m, "%s%s", name, ENDS[e]); for (size_t i = 0; i < f->morphs.n; i++) if (eq(f->morphs.p[i].name, n)) { PUSH(m, o, i); break; } }
    return o;
}
static void raises(Clip *c, size_t i, Ats of, float much) {
    if (i < c->morphs.n) for (size_t k = 0; k < of.n; k++) if (of.p[k] < c->morphs.p[i].n) { float *v = &c->morphs.p[i].p[of.p[k]]; *v = mostf(*v, clamp01f(much)); }
}
static double hundredth(double t) { return round(t * 100.) / 100.; }
static bool acted(Mem *mem, Mem *m, const Figure *f, Clip *c, const RPlay *plays, size_t many, bool fresh, bool long_, Pose first, const PlayHelp *help, const char **why) {
    static const char *const WHATS[11] = {"stance", "idle", "look", "strike", "block", "dodge", "jump", "hit", "fall", "gesture", "face"};
    Beast beast, *b = &beast;
    if (!beast_new(m, f, b, why)) return false;
    double pace = b->slow, fps = (double)c->fps, whole = (double)clip_length(c);
    const Stage *stage = stage_of(c);
    float floor = stage->floored ? stage->floor : 0.f;
    // It goes on from where it stands and faces.
    Trs root = trs_at(v3(0.f, 0.f, floor));
    if (first.n) {
        Trs g = member_at(f, first, b->pelvis), at = AT(b->rest, b->pelvis);
        Quat q = quat_yaw(quat_mul(g.r, quat_inv(at.r)));
        V3 d = sub(g.t, quat_turn(q, at.t));
        root = (Trs){v3(d.c[0], d.c[1], floor), q, {{1.f, 1.f, 1.f}}};
    }
    Acts acts = {.m = m, .b = b}, *s = &acts;
    const Stood stands = {0};
    acts_key(s, 0., &stands, EASE_SMOOTH);
    PUSH(m, s->gone, (Key){.ease = EASE_SMOOTH});
    key1(m, &s->wings, 0., 0.f, EASE_SMOOTH);
    Jsons did = {0};
    D2s sniffs = {0};
    for (size_t i = 0; i < many; i++) {
        double from = s->now;
        if (!acts_one(s, &plays[i], fresh && long_ && many == 1 ? &whole : NULL, why)) return false;
        const char *kind = member_text(mem, plays[i].kind);
        JsonPairs o = {0};
        member_tell(mem, &o, "act", limb_said(plays[i].what < 11 ? WHATS[plays[i].what] : ""));
        member_tell(mem, &o, "kind", limb_said(kind));
        member_tell(mem, &o, "from", member_real(mem, hundredth(from)));
        member_tell(mem, &o, "to", member_real(mem, hundredth(s->now)));
        PUSH(mem, did, limb_object(o));
        if (eq(kind, "sniff")) window(m, &sniffs, hundredth(from) + 0.4 * pace, hundredth(s->now) - 0.4 * pace);
    }
    if (fresh && long_ && whole > s->now + 0.5 / fps) s->now = whole;
    if (fresh && long_ && whole + 0.75 / fps < s->now) { *why = rig_words(mem, "its acts take %.2f s and the clip is %.2f s long: give the clip no length, or the acts their `seconds`", s->now, whole); return false; }
    size_t n = place(round(s->now * fps)) + 1;
    Reel q = {.b = b, .s = s, .end = s->now, .fps = fps, .round = c->looped, .root = root, .floor = floor};
    for (int i = 0; i < PARTS; i++) {
        SIZED(m, q.keys[i], s->keys.n);
        for (size_t k = 0; k < s->keys.n; k++) {
            float v[PARTS * 7] = {0.f};
            memcpy(v, &s->keys.p[k].at, sizeof(Stood));
            q.keys[i].p[k] = (Key){.t = s->keys.p[k].t, .ease = s->keys.p[k].ease};
            memcpy(q.keys[i].p[k].c, v + i * 7, 7 * sizeof *v);
        }
    }
    // Life in all of it: breath, a tail that is never still, ears that turn to what they hear.
    static const double SLOW[5] = {5., 2.6, 3.4, 6., 1.7}, FAST[5] = {2.4, 1.1, 1.3, 2.8, 0.8};
    Chance dice = chance_new(plays[0].seed);
    for (int k = 0; k < 5; k++) q.waves[k] = chance_waves(&dice, q.end, SLOW[k] * pace, FAST[k] * pace);
    q.breaths = most(round(q.end / (2.6 * pace)), 1.);
    for (size_t i = 0, ends = place(ceil(q.end / 1.9)); i < ends; i++) {
        double t = ((double)i + (double)chance_roll(&dice)) * 1.9;
        if (t > 0.25 && t < q.end - 0.3) PUSH(m, q.flicks, (Flick){t, chance_roll(&dice) < 0.5f});
    }
    // The ground stays under what falls on it.
    for (size_t i = 0; i < s->tossed.n; i++) q.fell |= s->tossed.p[i].c[1] > 1e5;
    size_t base = fresh || !c->frames.n ? 0 : c->frames.n - 1;
    float begin = (float)base / c->fps;
    Poses frames = {0};
    SIZED(mem, frames, base + n);
    copy(frames.p, c->frames.p, base * sizeof *frames.p);
    q.frames = member_still(mem, f, n);
    copy(frames.p + base, q.frames.p, n * sizeof *frames.p);
    share(n, 2, help->threads, reel_draw, &q);
    if (f->gait) {
        // Legs folded small and tails that meet the floor turn over in a frame: they take a few.
        const Clip drawn = {.fps = c->fps, .looped = q.round, .frames = q.frames};
        for (int k = 0; k < 4; k++) {
            const Paw *l = &b->legs[k];
            const float stands_ = AT(b->rest, l->limb[2]).t.c[2] + 0.05f * b->leg + floor;
            Flags down = {0};
            for (size_t i = 0; i < n; i++) PUSH(m, down, member_at(f, q.frames.p[i], l->limb[2]).t.c[2] < stands_ && !(q.fell && (double)i > 0.30 * pace * fps));
            four_eased(m, f, &drawn, (size_t[4]){l->limb[0], l->limb[1], l->limb[2], l->toe}, &down, q.fell ? 5 : 12);
        }
        for (size_t k = 0; k < b->tail.n; k++) four_evened(&drawn, b->tail.p[k], NULL, 10.f, 16);
        for (size_t k = 0; k < b->ears.n; k++) four_evened(&drawn, b->ears.p[k].j, NULL, 10.f, 16);
    }
    if (q.round) copy(q.frames.p[n - 1].p, q.frames.p[0].p, f->joints.n * sizeof(Trs));
    if (first.n) {
        // Led out of the pose it had.
        size_t k = place(0.25 * pace * fps);
        k = k < 1 ? 1 : k > n ? n : k;
        for (size_t i = 0; i < k; i++) {
            float x = quick((float)i / (float)k);
            Pose p = q.frames.p[i];
            Trs to[4] = {0};
            // Its feet stay where they stand meanwhile, or take a step to where they are to.
            for (int g = 0; g < 4; g++) if (b->legs[g].is) {
                Trs a = member_at(f, first, b->legs[g].limb[2]), z = member_at(f, p, b->legs[g].limb[2]);
                V3 over = sub(z.t, a.t);
                to[g] = trs_mix(&a, &z, x);
                to[g].t.c[2] += 0.25f * hypotf(over.c[0], over.c[1]) * 4.f * x * (1.f - x);
            }
            for (size_t j = 0; j < p.n && j < first.n; j++) p.p[j] = trs_mix(&first.p[j], &p.p[j], x);
            for (int g = 0; g < 4; g++) if (b->legs[g].is) { leg_hinged(b, p, b->legs[g].limb, to[g].t); member_turned(f, p, b->legs[g].limb[2], to[g].r, 1.f); }
        }
    }
    c->frames = frames;
    for (size_t i = 0; i < s->events.n; i++) { Event e = s->events.p[i]; e.t += begin; e.name = rig_words(mem, "%s", e.name); if (e.bone) e.bone = rig_words(mem, "%s", e.bone); ADDED(mem, c->events, e); }
    for (size_t i = 0; i < s->tossed.n; i++) { V2 w = {{(float)s->tossed.p[i].c[0] + begin, (float)s->tossed.p[i].c[1] + begin}}; ADDED(mem, c->tossed, w); }
    if (c->morphs.n) {
        FloatsList to = {0};
        SIZED(mem, to, base + n);
        for (size_t i = 0; i < to.n; i++) { Floats from = c->morphs.p[i < c->morphs.n ? i : c->morphs.n - 1]; to.p[i] = (Floats){0}; SIZED(mem, to.p[i], from.n); copy(to.p[i].p, from.p, from.n * sizeof(float)); }
        c->morphs = to;
    }
    if (help->lives) help->lives(help->of, mem, f, c, plays, many, did, (double)begin);
    // Its lips go up off its teeth as its ears go back, and its nose works as it smells.
    Ats snarl = shapes_of(m, f, "snarl"), sniff = shapes_of(m, f, "sniff");
    if (c->morphs.n && (snarl.n || sniff.n))
        for (size_t i = 0; i < n; i++) {
            double t = (double)i / fps;
            bool down = false, nosing = false;
            for (size_t k = 0; k < s->tossed.n; k++) down |= s->tossed.p[k].c[1] > 1e5 && t > s->tossed.p[k].c[0] + 0.5;
            for (size_t k = 0; k < sniffs.n; k++) nosing |= t >= sniffs.p[k].c[0] && t < sniffs.p[k].c[1];
            raises(c, base + i, snarl, quick(clamp01f((reel_at(&q, t).ears - 14.f) / 18.f)) * (down ? 0.f : 1.f));
            if (nosing) raises(c, base + i, sniff, (float)(0.5 + 0.5 * sin(t * 17.)));
        }
    JsonPairs o = {0};
    member_tell(mem, &o, "acts", (Json){.kind = JSON_LIST, .n = did.n, .list = did.p});
    ADDED(mem, c->did, limb_object(o));
    return true;
}
bool creature_play(Mem *mem, const Figure *f, Clip *c, const RPlay *plays, size_t n, bool fresh, bool long_, Pose first, const PlayHelp *help, const char **why) {
    if (!n) return true;
    Mem own;
    mem_open(&own);
    bool ok = acted(mem, &own, f, c, plays, n, fresh, long_, first, help, why);
    if (!ok) *why = rig_words(mem, "%s", *why);
    mem_close(&own);
    return ok;
}

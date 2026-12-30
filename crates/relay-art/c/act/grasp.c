#include <float.h>
#include "base/eight.h"
#include "act/act.h"

// A thing in two hands gone through a clip as a person takes it: near where the clip has it, but no nearer to the body than its arms have room. Where
// it is, how it is turned, both elbows, both shoulders and where along it the second hand has it are found together, over all of the clip at once, so
// that all goes on evenly. What it is and who holds it is measured: points of the thing, balls that fill the body, the arms' own thickness and length.

/// What is found for a frame, in units in which one is about as much as is done lightly: where the thing goes (3), how it is turned (3), the two elbows, both
/// shoulders forward, and the second hand along it.
enum { OF_ELBOW = 6, OF_CLAV = 8, OF_SLIDE = 10, MANY = 11, POINTS = 56, ALONG = 5, BETWEEN = 6, WIDE = 2 * ALONG + POINTS * 3 + 72 };
typedef struct { float c[MANY]; Quat turn; } Told;                          // turn: how it is turned, beside the chest; those three numbers are only steps on from it
LIST(Told, Tolds);
typedef struct { V3 at, out; float area; uint32_t v; } Spot;
LIST(Spot, Spots);
typedef struct { float *x, *y, *z, *r; size_t n; } Balls;                   // eight by eight
/// One arm in a frame: its shoulder, what that turns about, how its hand is as the clip has it; as far as the elbow is round there.
typedef struct { V3 joint, clav; Trs hand; float elbow; V3 mid; float told[3], lo[3], hi[3], about; } Arm;        // lo, hi: how far its wrist goes; about: its roll is counted from there
typedef struct {
    Balls body;
    Arm arm[2];                                                             // the one that has it, the second
    Quat chest;
    Trs other; V3 along;                                                    // the second hand from the first, and the way it may go along the thing
    float on, low[2][2], floor[POINTS];                                                // on: how much the second hand is on it
} Moment;
LIST(Moment, Moments);
typedef struct {
    const Figure *f; const Doll *d; Clip *c;
    size_t k[2];                                                            // the sides of the two hands
    bool alone;                                                              // in one hand: nothing is asked but that it is out of the body
    float calm;                                                              // and coming suddenly
    float firm;                                                              // how much more being in the body weighs than at first
    float size, la[2], lb[2], thick[2][2], slide[2];
    V3 pts[POINTS]; bool near[POINTS]; size_t many;
    V3 ahead;                                                               // the way the thing points, from its hand at rest
    V3 grip[2];                                                             // the middle of each fist, from its wrist at rest
    Spots balls; Hangs hung;                                                // out: how far from the skin its middle is, as a way
    Moments at;
    float stiff;                                                            // how much less it may be turned than moved: 1, more for what is aimed
    Tolds x, next; bool looped; float fps;
    double *own, *side; float *cost;                                        // of each frame: its equations
    Flags fixed;
} Grasp;

// ---- what is measured
static bool under_any(const Figure *f, size_t j, const size_t *of, size_t n) { for (size_t i = 0; i < n; i++) if (of[i] != NO_BONE && rig_under(f, j, of[i])) return true; return false; }
/// So many places spread evenly over some faces, by their area.
static Spots spread(Mem *m, const Figure *f, Ids faces, size_t many) {
    const Mesh *g = &f->mesh;
    Spots o = {0};
    float all = 0.f, gone = 0.f;
    for (size_t i = 0; i < faces.n; i++) { const uint32_t *v = SPAN(g->corners, (size_t)faces.p[i] * 3, 3); all += len(cross(sub(AT(g->at, v[1]), AT(g->at, v[0])), sub(AT(g->at, v[2]), AT(g->at, v[0])))) * 0.5f; }
    const float step = all / (float)many;
    if (!(step > 0.f)) return o;
    float next = step * 0.5f, u = 0.5f, w = 0.5f;
    for (size_t i = 0; i < faces.n; i++) {
        const uint32_t *v = SPAN(g->corners, (size_t)faces.p[i] * 3, 3);
        const V3 a = AT(g->at, v[0]), b = sub(AT(g->at, v[1]), a), c = sub(AT(g->at, v[2]), a), n = cross(b, c);
        for (gone += len(n) * 0.5f; next < gone && o.n < many + 2; next += step) {
            u += 0.7548777f; u -= floorf(u);
            w += 0.5698403f; w -= floorf(w);
            const bool over = u + w > 1.f;
            const float x = over ? 1.f - u : u, y = over ? 1.f - w : w;
            PUSH(m, o, (Spot){add(a, add(mul(b, x), mul(c, y))), unit(n), step, v[x > 0.5f ? 1 : y > 0.5f ? 2 : 0]});
        }
    }
    return o;
}
/// The body as balls that touch its skin from within, each at a place of it: as large as goes in there before it comes to another side.
static void filled(Mem *m, Grasp *g, Ids faces) {
    const Spots some = spread(m, g->f, faces, 1100), all = spread(m, g->f, faces, 2600);
    const float cap = 0.16f * g->size;
    for (size_t i = 0; i < some.n; i++) {
        const Spot *s = &some.p[i];
        float r = cap;
        for (size_t q = 0; q < all.n; q++) {
            const V3 v = sub(s->at, all.p[q].at);
            const float in = dot(v, s->out);
            // What looks the way this place does lies over or under it; what looks to the ball's middle is a lining.
            if (!(in > 0.f) || dot(all.p[q].out, s->out) > 0.3f) continue;
            const float to = dot(v, v) / (2.f * in);
            if (to < r && dot(all.p[q].out, sub(all.p[q].at, sub(s->at, mul(s->out, to)))) > 0.f) r = to;
        }
        if (r < 0.004f * g->size) continue;
        const V3 mid = sub(s->at, mul(s->out, r));
        // A sheet has no inside: a ball there would stand before it.
        float round_ = 0.f;
        for (size_t q = 0; q < all.n; q++) { const V3 v = sub(all.p[q].at, mid); const float far = len(v); if (far > 1e-4f) round_ += all.p[q].area * dot(all.p[q].out, v) / (far * far * far); }
        if (round_ < 0.45f * 4.f * PIf) continue;
        PUSH(m, g->balls, (Spot){mid, mul(s->out, r), r, s->v});
        PUSH(m, g->hung, AT(g->f->skin, s->v));
    }
}
/// How thick an arm is by one of its ends: most of its skin is as near as that.
static float round_of(Mem *m, const Grasp *g, size_t bone, V3 from, V3 to, float lo, float hi, float or_) {
    Floats far = {0};
    const V3 v = sub(to, from);
    const float all = mostf(dot(v, v), 1e-9f);
    for (size_t i = 0; i < g->f->skin.n; i++) {
        const Hang *h = &g->f->skin.p[i];
        if (!rig_under(g->f, h->c[0].bone, bone)) continue;
        const V3 p = sub(g->f->mesh.at.p[i], from);
        const float x = dot(p, v) / all;
        if (x > lo && x < hi) PUSH(m, far, len(sub(p, mul(v, x))));
    }
    if (far.n < 6) return or_;
    float sum = 0.f, most_ = 0.f;
    for (size_t i = 0; i < far.n; i++) { sum += far.p[i]; most_ = mostf(most_, far.p[i]); }
    return leastf(0.5f * (sum / (float)far.n + most_), 1.7f * or_);
}
/// What of the thing is asked about: places all over it, the furthest first, each as far as can be from those before.
static void points_of(Mem *m, Grasp *g, Ids faces, V3 wrist) {
    const Spots all = spread(m, g->f, faces, 500);
    Floats far = {0};
    for (size_t i = 0; i < all.n; i++) PUSH(m, far, FLT_MAX);
    size_t on = 0;
    for (size_t i = 1; i < all.n; i++) if (len(sub(all.p[i].at, wrist)) > len(sub(all.p[on].at, wrist))) on = i;
    while (g->many < POINTS && all.n) {
        const V3 p = all.p[on].at;
        g->pts[g->many++] = sub(p, wrist);
        size_t next = 0;
        for (size_t i = 0; i < all.n; i++) { far.p[i] = leastf(far.p[i], len(sub(all.p[i].at, p))); if (far.p[i] > far.p[next]) next = i; }
        on = next;
        if (far.p[on] < 0.012f * g->size) break;
    }
}
/// How far along the thing its second hand may go each way: as long as it is no thicker there than where it is held.
static void slides_of(Mem *m, Grasp *g, Ids faces, const Hold *h, V3 first) {
    const GripShape *s = &h->grip.shape;
    const Spots all = spread(m, g->f, faces, 1500);
    const float cell = 0.02f * g->size, may = 1.3f * mostf(s->half[1], s->half[2]) + 0.002f, apart = dot(sub(first, s->at), s->ways[0]), room = (h->hand->wide + 0.02f) * 1.05f;
    for (int e = 0; e < 2; e++) {
        const float way = e ? 1.f : -1.f;
        float far = 0.f;
        while (far < 0.30f * g->size) {
            const float x = way * (far + 0.5f * cell + 0.5f * h->hand->wide);
            float r = 0.f;
            for (size_t i = 0; i < all.n; i++) { const V3 v = sub(all.p[i].at, s->at); const float t = dot(v, s->ways[0]); if (fabsf(t - x) < cell) r = mostf(r, len(sub(v, mul(s->ways[0], t)))); }
            if (!(r > 0.f) || r > may || fabsf(way * (far + cell) - apart) < room) break;
            far += cell;
        }
        g->slide[e] = way * mostf(far - cell, 0.f);
    }
}

// ---- a frame
HOT void in_balls_body(const Balls *b, const V3 *p, float *out, uint32_t *which) {
    F8 deep = ALL8(-1.f);
    I8 best = {0};
    for (size_t i = 0; i < b->n; i += LANES) {
        F8 x, y, z, r, far;
        load8(b->x + i, &x); load8(b->y + i, &y); load8(b->z + i, &z); load8(b->r + i, &r);
        x -= p->c[0]; y -= p->c[1]; z -= p->c[2];
        const F8 d = x * x + y * y + z * z;
        for (int k = 0; k < LANES; k++) far[k] = sqrtf(d[k]);
        const F8 in = r - far;
        const I8 more = in > deep;
        deep = PICK(more, in, deep);
        best = (more & (int32_t)i) | (~more & best);
    }
    *out = -1.f;
    *which = 0;
    for (int k = 0; k < LANES; k++) if (deep[k] > *out) { *out = deep[k]; *which = (uint32_t)(best[k] + k); }
}
TWICE(in_balls, (const Balls *b, const V3 *p, float *out, uint32_t *which), (b, p, out, which))
/// How deep a place is in the body: below zero as far as it is off it.
static float sunk(const Balls *b, V3 p) { float o; uint32_t which; in_balls(b, &p, &o, &which); return o; }
/// The same where a step to a side is asked about: of the ball that was deepest for that place before.
typedef struct { uint32_t of[2 * (ALONG + 2) + POINTS]; size_t n; bool known; } Nears;
static float sunk_by(const Balls *b, V3 p, Nears *q) {
    uint32_t *w = &SPOT(q->of, q->n++);
    float o;
    if (!q->known) { in_balls(b, &p, &o, w); return o; }
    return b->r[*w] - len(sub(p, v3(b->x[*w], b->y[*w], b->z[*w])));
}
static float off_line(V3 p, V3 a, V3 b, float *x) { const V3 v = sub(b, a), w = sub(p, a); *x = clamp01f(dot(w, v) / mostf(dot(v, v), 1e-9f)); return len(sub(w, mul(v, *x))); }
/// An elbow round the line from its shoulder to its hand, counted from down. `doll_pole` goes round at once for a hand up behind the head, where one is
/// wound up to strike; this does only for one in the chest.
static V3 elbow_out(int k, V3 way, float deg, Quat chest) {
    const float s = SIDE_OF(k);
    const V3 own = quat_turn(quat_inv(chest), way), ahead = unit(v3(0.35f * s, -0.90f, 0.10f)), low = unit(flat_on(v3(0.24f * s, 0.f, -1.f), ahead));
    return quat_turn(chest, quat_turn(quat_axis(own, to_radians(deg * s)), quat_turn(quat_between(ahead, own), low)));
}
static float round_by(V3 way, V3 from, V3 to, int k) { return to_degrees(atan2f(dot(cross(from, to), way), dot(from, to))) * SIDE_OF(k); }
static float half_turn(float deg) { return remf(deg + 180.f, 360.f) - 180.f; }
/// How both arms and the thing lie, by what is found.
typedef struct { V3 joint[2], mid[2], out[2], way[2]; Trs hand[2]; float far[2], turn[2]; } Laid;
static Quat turned_of(V3 v) { const float a = len(v); return a < 1e-7f ? STILL : quat_axis(mul(v, 1.f / a), a); }
static V3 turn_way(Quat q) {
    const V3 v = v3(q.c[0], q.c[1], q.c[2]);
    const float sine = len(v);
    return sine < 1e-7f ? mul(v, 2.f) : mul(v, 2.f * (q.c[3] < 0.f ? atan2f(-sine, -q.c[3]) : atan2f(sine, q.c[3])) / sine);
}
/// So much further on, and how far one is from another.
static Told on_by(const Told *x, const float by[MANY]) {
    Told o = *x;
    for (int k = 0; k < MANY; k++) if (k < 3 || k >= OF_ELBOW) o.c[k] += by[k];
    o.turn = quat_norm(quat_mul(turned_of(mul(v3(by[3], by[4], by[5]), 0.4f)), x->turn));
    return o;
}
static void from_to(const Told *a, const Told *b, float out[MANY]) {
    for (int k = 0; k < MANY; k++) out[k] = b->c[k] - a->c[k];
    const V3 v = turn_way(quat_mul(b->turn, quat_inv(a->turn)));
    for (int k = 0; k < 3; k++) out[3 + k] = v.c[k] / 0.4f;
}
static Laid lies_of(const Grasp *g, const Moment *t, const Told *x) {
    Laid o;
    const V3 go = quat_turn(t->chest, mul(v3(x->c[0], x->c[1], x->c[2]), 0.1f * g->size));
    const Quat turn = quat_norm(quat_mul(t->chest, quat_mul(x->turn, quat_inv(t->chest))));
    const Trs *had = &t->arm[0].hand;
    // Turned about where it is held, so that what is moved and what is turned do not pull at each other.
    const V3 fist = quat_turn(had->r, g->grip[0]);
    o.hand[0] = (Trs){add(add(had->t, go), sub(fist, quat_turn(turn, fist))), quat_norm(quat_mul(turn, had->r)), v3(1.f, 1.f, 1.f)};
    const float slid = x->c[OF_SLIDE] * 0.1f * g->size;
    o.hand[1] = (Trs){add(o.hand[0].t, quat_turn(o.hand[0].r, add(t->other.t, mul(t->along, slid)))), quat_norm(quat_mul(o.hand[0].r, t->other.r)), v3(1.f, 1.f, 1.f)};
    for (int a = 0; a < 2; a++) {
        const int k = (int)g->k[a];
        const Quat fore = quat_axis(quat_turn(t->chest, ZWAY), -0.35f * x->c[OF_CLAV + a] * SIDE_OF(k));
        o.joint[a] = add(t->arm[a].clav, quat_turn(fore, sub(t->arm[a].joint, t->arm[a].clav)));
        const V3 v = sub(o.hand[a].t, o.joint[a]), way = unit(v);
        const float la = g->la[a], lb = g->lb[a], all = la + lb, far = withinf(len(v), fabsf(la - lb) + 0.02f * all, 0.9995f * all), on = (la * la - lb * lb + far * far) / (2.f * far);
        o.far[a] = len(v) / all;
        o.way[a] = way;
        o.out[a] = elbow_out(k, way, x->c[OF_ELBOW + a] * 50.f, t->chest);
        o.mid[a] = add(o.joint[a], add(mul(way, on), mul(o.out[a], sqrtf(mostf(la * la - on * on, 0.f)))));
    }
    return o;
}
/// How a wrist is bent, leant and rolled, in degrees, as `doll_wrist` has it.
static void wrist_of(const Grasp *g, int a, const Laid *l, float about, float w[3]) {
    const int k = (int)g->k[a];
    const DollHand *h = &g->d->hands[k];
    const V3 fore = unit(sub(l->hand[a].t, l->mid[a]));
    const Quat r = quat_mul(quat_inv(doll_easy(g->d, k, fore, l->out[a])), l->hand[a].r);
    float roll = 2.f * atan2f(dot(v3(r.c[0], r.c[1], r.c[2]), h->ahead), r.c[3]);
    roll = remf(roll + PIf, TAUf) - PIf;
    Quat s = quat_norm(quat_mul(quat_inv(quat_axis(h->ahead, roll)), r));
    if (s.c[3] < 0.f) for (int i = 0; i < 4; i++) s.c[i] = -s.c[i];
    const V3 v = v3(s.c[0], s.c[1], s.c[2]);
    const float sine = len(v), much = sine < 1e-6f ? 2.f : 2.f * atan2f(sine, s.c[3]) / sine;
    w[0] = to_degrees(-dot(v, h->thumb) * much) * SIDE_OF(k);
    w[1] = to_degrees(dot(v, h->palm) * much) * SIDE_OF(k);
    w[2] = about + remf(to_degrees(-roll) * SIDE_OF(k) - about + 180.f, 360.f) - 180.f;
}
static float over(float x, float lo, float hi) { return x > hi ? x - hi : x < lo ? x - lo : 0.f; }
static const float WRIST_LO[3] = {-55.f, -38.f, -85.f}, WRIST_HI[3] = {58.f, 24.f, 85.f};
/// How far a place is in the second arm as the clip has it, where that has not come to the thing or has let go of it.
static float in_free_arm(const Grasp *g, const Moment *t, V3 p) {
    const Arm *a = &t->arm[1];
    if (t->on >= 1.f || len(sub(p, a->hand.t)) < 0.05f * g->size) return -1.f;
    float u, d = off_line(p, a->mid, a->hand.t, &u);
    const float in = g->thick[1][0] + (g->thick[1][1] - g->thick[1][0]) * u - d;
    d = off_line(p, a->joint, a->mid, &u);
    return mostf(in, g->thick[1][0] * 1.1f - d);
}
/// What there is against a frame being so: each number is about one where it begins to be seen. How many.
static size_t against(const Grasp *g, const Moment *t, const Told *x, float *r, Nears *near) {
    near->n = 0;
    const Laid l = lies_of(g, t, x);
    const float cm = 0.01f * g->size;
    size_t n = 0;
    // As the clip has it: which way it points above all, less where it is, least how it is rolled about its own length.
    const V3 told = quat_turn(quat_inv(t->chest), quat_turn(t->arm[0].hand.r, g->ahead)), is = quat_turn(x->turn, told);
    for (int i = 0; i < 3; i++) r[n++] = 0.40f * x->c[i];
    for (int i = 0; i < 3; i++) r[n++] = 0.85f * g->stiff * (is.c[i] - told.c[i]) / 0.4f;
    r[n++] = 0.30f * g->stiff * (x->turn.c[3] < 0.f ? -2.f : 2.f) * dot(v3(x->turn.c[0], x->turn.c[1], x->turn.c[2]), told) / 0.4f;
    for (int a = 0; a < 2; a++) {
        const int k = (int)g->k[a];
        const float e = round_by(l.way[a], doll_pole(g->d, k, l.way[a], 0.f, t->chest), l.out[a], k);
        r[n++] = half_turn(x->c[OF_ELBOW + a] * 50.f - t->arm[a].elbow) / 90.f;
        r[n++] = (e - 28.f) / 90.f;
        r[n++] = over(e, -20.f, 105.f) / 10.f;
        r[n++] = 0.5f * x->c[OF_CLAV + a];
        r[n++] = over(x->c[OF_CLAV + a], -0.4f, 1.1f) * 4.f;
    }
    r[n++] = 0.35f * x->c[OF_SLIDE];
    r[n++] = over(x->c[OF_SLIDE] * 0.1f * g->size, g->slide[0], g->slide[1]) / (0.3f * cm);
    for (int a = 0; a < 2; a++) {
        const float on = a ? t->on : 1.f;
        r[n++] = on * mostf(l.far[a] - (g->alone ? 0.99f : 0.965f), 0.f) * 60.f;
        r[n++] = g->alone ? 0.f : on * mostf(l.far[a] - 0.86f, 0.f) * 16.f;
        r[n++] = on * mostf(0.42f - l.far[a], 0.f) * 25.f;
        float w[3];
        wrist_of(g, a, &l, t->arm[a].about, w);
        for (int i = 0; i < 3; i++) { r[n++] = on * over(w[i], t->arm[a].lo[i], t->arm[a].hi[i]) / 9.f; r[n++] = on * w[i] / (i == 2 ? 170.f : 110.f); }
        // The forearm from the elbow to the wrist, the lower half of the upper arm and the fist.
        for (int q = 0; q < ALONG; q++) {
            const float u = (float)q / (float)(ALONG - 1);
            r[n++] = on * mostf(sunk_by(&t->body, lerp(l.mid[a], l.hand[a].t, u), near) + g->thick[a][0] + (g->thick[a][1] - g->thick[a][0]) * u - 0.3f * cm, 0.f) / cm;
        }
        r[n++] = on * mostf(sunk_by(&t->body, lerp(l.joint[a], l.mid[a], 0.75f), near) + g->thick[a][0] - 1.5f * cm, 0.f) / (2.f * cm);
        r[n++] = on * mostf(sunk_by(&t->body, add(l.hand[a].t, quat_turn(l.hand[a].r, g->grip[a])), near) + 4.5f * cm, 0.f) / cm;
    }
    // No elbow and no hand in the floor.
    for (int a = 0; a < 2; a++) { const float on = a ? t->on : 1.f; r[n++] = on * mostf(t->low[a][0] - l.mid[a].c[2], 0.f) / cm; r[n++] = on * mostf(t->low[a][1] - leastf(l.hand[a].t.c[2], add(l.hand[a].t, quat_turn(l.hand[a].r, mul(g->grip[a], 1.3f))).c[2]), 0.f) / cm; }
    // The arms by each other.
    for (int q = 1; q < 4; q++) {
        float u;
        const float x0 = (float)q / 4.f, d = off_line(lerp(l.mid[0], l.hand[0].t, x0), l.mid[1], l.hand[1].t, &u);
        r[n++] = t->on * mostf(0.5f * (g->thick[0][0] + g->thick[0][1] + g->thick[1][0] + g->thick[1][1]) - 1.5f * cm - d, 0.f) / (2.f * cm);
    }
    for (size_t i = 0; i < g->many; i++) {
        const V3 p = add(l.hand[0].t, quat_turn(l.hand[0].r, g->pts[i]));
        r[n++] = g->firm * mostf(sunk_by(&t->body, p, near) + 1.2f * cm, 0.f) / (0.6f * cm);
        r[n++] = mostf(t->floor[i] - p.c[2], 0.f) / cm;
        float in = 0.f;
        for (int a = 0; a < 2; a++) {
            if (len(sub(p, l.hand[a].t)) < 0.13f * g->size) continue;
            const float on = a ? t->on : 1.f;
            float u, d = off_line(p, l.mid[a], l.hand[a].t, &u);
            in = mostf(in, on * (g->thick[a][0] + (g->thick[a][1] - g->thick[a][0]) * u + 0.6f * cm - d));
            d = off_line(p, lerp(l.joint[a], l.mid[a], 0.3f), l.mid[a], &u);
            in = mostf(in, on * (g->thick[a][0] * 1.1f + 0.3f * cm - d));
        }
        if (t->on < 1.f) in = mostf(in, (1.f - t->on) * (in_free_arm(g, t, p) + 0.6f * cm));
        r[n++] = in / cm;
    }
    return n;
}

// ---- all of them at once
/// How quickly what is found changes, and how suddenly.
static const float FAST[MANY] = {5.f, 5.f, 5.f, 6.f, 6.f, 6.f, 5.f, 5.f, 5.f, 5.f, 4.f}, SUDDEN[MANY] = {70.f, 70.f, 70.f, 90.f, 90.f, 90.f, 70.f, 70.f, 70.f, 70.f, 50.f};
static float cost_of(const Grasp *g, size_t i, const Told *x) {
    float r[WIDE], s = 0.f;
    Nears near = {.known = false};
    const size_t n = against(g, &AT(g->at, i), x, r, &near);
    for (size_t k = 0; k < n; k++) s += r[k] * r[k];
    return s;
}
static void costs_at(void *of, size_t from, size_t to) { Grasp *g = of; for (size_t i = from; i < to; i++) g->cost[i] = cost_of(g, i, &AT(g->next, i)); }
static void slopes_at(void *of, size_t from, size_t to) {
    Grasp *g = of;
    for (size_t i = from; i < to; i++) {
        double *own = g->own + i * MANY * MANY, *side = g->side + i * MANY;
        for (int a = 0; a < MANY * MANY; a++) own[a] = 0.;
        for (int a = 0; a < MANY; a++) side[a] = 0.;
        if (AT(g->fixed, i)) continue;
        float r[WIDE], j[MANY][WIDE];
        const Told *x = &AT(g->x, i);
        Nears near = {.known = false};
        const size_t n = against(g, &AT(g->at, i), x, r, &near);
        near.known = true;
        for (int a = 0; a < MANY; a++) {
            float by[MANY] = {0.f};
            by[a] = 0.01f;
            const Told y = on_by(x, by);
            against(g, &AT(g->at, i), &y, j[a], &near);
            for (size_t k = 0; k < n; k++) j[a][k] = (j[a][k] - r[k]) * 100.f;
        }
        for (int a = 0; a < MANY; a++) {
            for (size_t k = 0; k < n; k++) if (j[a][k] != 0.f) {
                side[a] += (double)(j[a][k] * r[k]);
                for (int b = 0; b <= a; b++) own[a * MANY + b] += (double)(j[a][k] * j[b][k]);
            }
        }
    }
}
/// The frame so far on, NO_BONE past an end.
static size_t beside(const Grasp *g, size_t i, int by) {
    const int64_t n = (int64_t)g->at.n, k = (int64_t)i + by;
    if (g->looped) return (size_t)remi(k, n);
    return k < 0 || k >= n ? NO_BONE : (size_t)k;
}
static double uneven(const Grasp *g, Tolds x) {
    double s = 0.;
    for (size_t i = 0; i < x.n; i++) {
        const size_t p = beside(g, i, 1), q = beside(g, i, 2);
        if (p == NO_BONE) continue;
        float a[MANY], b[MANY];
        from_to(&x.p[i], &AT(x, p), a);
        if (q != NO_BONE) from_to(&AT(x, p), &AT(x, q), b);
        for (int k = 0; k < MANY; k++) {
            const double v = (double)(a[k] * g->fps / FAST[k]), w = q == NO_BONE ? 0. : (double)((b[k] - a[k]) * g->calm * g->fps * g->fps / SUDDEN[k]);
            s += v * v + w * w;
        }
    }
    return s;
}
/// One step for all frames: equations in a band of three frames, solved from the first to the last and back.
static void stepped(Mem *m, const Grasp *g, double damp, Tolds *to) {
    enum { BAND = 3 * MANY };
    const size_t n = g->x.n * MANY;
    LIST(double, Doubles);
    Doubles a = {0}, b = {0};
    SIZED(m, a, n * BAND);
    SIZED(m, b, n);
    FILL(a, 0.);
#define ON(r_, c_) a.p[(r_) * BAND + ((r_) - (c_))]
    for (size_t i = 0; i < g->x.n; i++) for (size_t p = 0; p < MANY; p++) {
        const size_t r = i * MANY + p;
        for (size_t q = 0; q <= p; q++) ON(r, i * MANY + q) = g->own[i * MANY * MANY + p * MANY + q];
        ON(r, r) += damp * (ON(r, r) + 0.3) + 1e-6;
        b.p[r] = -g->side[r];
    }
    // What holds the frames together. Round a loop's end each is held to where the other is now.
    for (size_t i = 0; i < g->x.n; i++) {
        const size_t f[3] = {i, beside(g, i, 1), beside(g, i, 2)};
        float d[2][MANY];
        for (int kind = 0; kind < 2; kind++) {
            if (f[kind + 1] != NO_BONE) from_to(&AT(g->x, f[kind]), &AT(g->x, f[kind + 1]), d[kind]);
            if (f[kind + 1] == NO_BONE) continue;
            static const double W[2][3] = {{-1., 1., 0.}, {1., -2., 1.}};
            for (size_t p = 0; p < MANY; p++) {
                const double by = kind ? (double)(g->calm * g->fps * g->fps / SUDDEN[p]) : (double)(g->fps / FAST[p]);
                const double is = kind ? (double)(d[1][p] - d[0][p]) : (double)d[0][p];
                for (int u = 0; u < kind + 2; u++) {
                    b.p[f[u] * MANY + p] -= by * by * W[kind][u] * is;
                    for (int v = 0; v < kind + 2; v++) if (f[v] <= f[u] && f[u] - f[v] <= 2) ON(f[u] * MANY + p, f[v] * MANY + p) += by * by * W[kind][u] * W[kind][v];
                }
            }
        }
    }
    for (size_t i = 0; i < g->x.n; i++) if (AT(g->fixed, i)) for (size_t p = 0; p < MANY; p++) { const size_t r = i * MANY + p; ON(r, r) = 1e12; b.p[r] = 0.; }
    for (size_t r = 0; r < n; r++) {
        const size_t from = r + 1 > BAND ? r + 1 - BAND : 0;
        for (size_t c = from; c <= r; c++) {
            double s = ON(r, c);
            const size_t low = c + 1 > BAND ? c + 1 - BAND : 0;
            for (size_t k = low > from ? low : from; k < c; k++) s -= ON(r, k) * ON(c, k);
            ON(r, c) = c == r ? sqrt(most(s, 1e-12)) : s / ON(c, c);
        }
        double s = b.p[r];
        for (size_t k = from; k < r; k++) s -= ON(r, k) * b.p[k];
        b.p[r] = s / ON(r, r);
    }
    for (size_t r = n; r-- > 0;) {
        double s = b.p[r];
        for (size_t k = r + 1; k < n && k < r + BAND; k++) s -= ON(k, r) * b.p[k];
        b.p[r] = s / ON(r, r);
    }
#undef ON
    for (size_t i = 0; i < g->x.n; i++) {
        float by[MANY];
        for (size_t p = 0; p < MANY; p++) by[p] = AT(g->fixed, i) ? 0.f : (float)within(b.p[i * MANY + p], -0.6, 0.6);
        to->p[i] = on_by(&AT(g->x, i), by);
    }
}
static void solved(Mem *m, Grasp *g, int turns, unsigned threads) {
    const size_t n = g->x.n;
    double damp = 1e-2, now;
    copy(g->next.p, g->x.p, n * sizeof *g->x.p);
    share(n, 4, threads, costs_at, g);
    now = uneven(g, g->x);
    for (size_t i = 0; i < n; i++) now += (double)g->cost[i];
    for (int turn = 0; turn < turns; turn++) {
        share(n, 4, threads, slopes_at, g);
        const double was = now;
        for (int tries = 0; tries < 5; tries++) {
            Mem own;
            mem_open(&own);
            stepped(&own, g, damp, &g->next);
            mem_close(&own);
            share(n, 4, threads, costs_at, g);
            double s = uneven(g, g->next);
            for (size_t i = 0; i < n; i++) s += (double)g->cost[i];
            if (s < now) { now = s; copy(g->x.p, g->next.p, n * sizeof *g->x.p); damp = most(damp * 0.3, 1e-5); break; }
            damp *= 5.;
        }
        if (was - now < was * 2e-3) break;
    }
    (void)m;
}

// ---- another way round
// From where the clip has it the nearest place may be the wrong side of the body: the arm would have to go through it. So where all is not well after
// that, each third frame is begun from several places, and the way through them that costs least is gone on from.
enum { ALONE = 13, STARTS = 15, APART = 3 };
typedef struct { float cost; Told x; } Try;
typedef struct { Grasp *g; size_t from, many; Told ends[2]; Try *tries; } Tries;       // of frame from + i * APART: STARTS of them
/// The elbows so many degrees out from hanging, as `doll_pole` counts them.
static void elbows(const Grasp *g, size_t i, Told *x, float first, float second) {
    const Laid l = lies_of(g, &AT(g->at, i), x);
    const Quat chest = AT(g->at, i).chest;
    for (int a = 0; a < 2; a++) { const int k = (int)g->k[a]; x->c[OF_ELBOW + a] = round_by(l.way[a], elbow_out(k, l.way[a], 0.f, chest), doll_pole(g->d, k, l.way[a], a ? second : first, chest), k) / 50.f; }
}
static size_t tried(const Tries *t, size_t i) { return (t->from + i * APART) % t->g->x.n; }
/// What one frame finds so as another frame has it, beside its own chest.
static Told like(const Grasp *g, size_t i, size_t as, const Told *x) {
    const Moment *a = &AT(g->at, as), *b = &AT(g->at, i);
    const Laid l = lies_of(g, a, x);
    const Quat over_ = quat_norm(quat_mul(b->chest, quat_inv(a->chest)));
    const V3 mid = mul(add(a->arm[0].joint, a->arm[1].joint), 0.5f), here = mul(add(b->arm[0].joint, b->arm[1].joint), 0.5f);
    const Trs *had = &b->arm[0].hand;
    const Quat want = quat_norm(quat_mul(over_, l.hand[0].r));
    const V3 fist = add(here, quat_turn(over_, sub(add(l.hand[0].t, quat_turn(l.hand[0].r, g->grip[0])), mid)));
    const V3 go = quat_turn(quat_inv(b->chest), sub(fist, add(had->t, quat_turn(had->r, g->grip[0]))));
    Told o = *x;
    for (int k = 0; k < 3; k++) o.c[k] = go.c[k] / (0.1f * g->size);
    const Quat turn = quat_mul(want, quat_inv(had->r));
    o.turn = quat_norm(quat_mul(quat_inv(b->chest), quat_mul(turn, b->chest)));
    return o;
}
/// One frame by itself from a place on, to the nearest that is well.
static float settled(const Grasp *g, size_t i, Told *x, int turns) {
    float now = cost_of(g, i, x), damp = 1e-2f;
    for (int turn = 0; turn < turns; turn++) {
        float r[WIDE], j[MANY][WIDE];
        Nears near = {.known = false};
        const size_t n = against(g, &AT(g->at, i), x, r, &near);
        near.known = true;
        for (int a = 0; a < MANY; a++) {
            float by[MANY] = {0.f};
            by[a] = 0.01f;
            const Told y = on_by(x, by);
            against(g, &AT(g->at, i), &y, j[a], &near);
            for (size_t k = 0; k < n; k++) j[a][k] = (j[a][k] - r[k]) * 100.f;
        }
        double h[MANY][MANY], v[MANY];
        for (int a = 0; a < MANY; a++) {
            v[a] = 0.;
            for (size_t k = 0; k < n; k++) v[a] -= (double)(j[a][k] * r[k]);
            for (int b = 0; b <= a; b++) { h[a][b] = 0.; for (size_t k = 0; k < n; k++) h[a][b] += (double)(j[a][k] * j[b][k]); }
        }
        const float was = now;
        for (int again = 0; again < 4; again++) {
            double l[MANY][MANY], b[MANY];
            for (int a = 0; a < MANY; a++) for (int c = 0; c <= a; c++) {
                double s = h[a][c] + (a == c ? (double)damp * (h[a][a] + 0.3) + 1e-6 : 0.);
                for (int k = 0; k < c; k++) s -= l[a][k] * l[c][k];
                l[a][c] = a == c ? sqrt(most(s, 1e-12)) : s / l[c][c];
            }
            for (int a = 0; a < MANY; a++) { double s = v[a]; for (int k = 0; k < a; k++) s -= l[a][k] * b[k]; b[a] = s / l[a][a]; }
            for (int a = MANY - 1; a >= 0; a--) { double s = b[a]; for (int k = a + 1; k < MANY; k++) s -= l[k][a] * b[k]; b[a] = s / l[a][a]; }
            float by[MANY];
            for (int a = 0; a < MANY; a++) by[a] = (float)within(b[a], -0.6, 0.6);
            const Told y = on_by(x, by);
            const float c = cost_of(g, i, &y);
            if (c < now) { now = c; *x = y; damp = mostf(damp * 0.3f, 1e-5f); break; }
            damp *= 6.f;
        }
        if (was - now < was * 0.01f) break;
    }
    return now;
}
static void tries_at(void *of, size_t from, size_t to) {
    const Tries *t = of;
    const Grasp *g = t->g;
    for (size_t q = from; q < to; q++) {
        const size_t i = tried(t, q / STARTS), k = q % STARTS;
        Try *o = &t->tries[q];
        if (k >= ALONE) continue;
        const bool end = q / STARTS == 0 || q / STARTS == t->many - 1;
        *o = (Try){0.f, AT(g->x, i)};
        if (end) { o->cost = k ? 1e9f : cost_of(g, i, &o->x); continue; }
        if (k == 1) o->x = like(g, i, tried(t, 0), &t->ends[0]);
        else if (k == 2) o->x = like(g, i, tried(t, t->many - 1), &t->ends[1]);
        else if (k > 2) {
            // As the clip has it and further from the chest, each elbow low or high.
            const size_t w = k - 3;
            for (int a = 0; a < MANY; a++) if (a < OF_ELBOW || w > 3) o->x.c[a] = 0.f;
            o->x.turn = STILL;
            static const float TO[6][3] = {{0.f, -1.5f, 0.f}, {0.f, -1.5f, 0.f}, {0.f, -3.f, 0.f}, {-2.f, -2.f, 0.f}, {2.f, -2.f, 0.f}, {0.f, -1.5f, 2.f}};
            if (w > 3) memcpy(o->x.c, TO[w - 4], sizeof TO[0]);
            elbows(g, i, &o->x, w > 3 ? 50.f : w & 1 ? 75.f : 10.f, w > 3 ? (w & 1 ? 80.f : 20.f) : w & 2 ? 75.f : 10.f);
        }
        o->cost = settled(g, i, &o->x, 14);
    }
}
/// And on from either end, each from where the one before it came to.
static void onward(void *of, size_t from, size_t to) {
    const Tries *t = of;
    for (size_t e = from; e < to; e++) {
        Told x = t->ends[e];
        for (size_t p = 0; p < t->many; p++) {
            const size_t q = e ? t->many - 1 - p : p, i = tried(t, q);
            Try *o = &t->tries[q * STARTS + ALONE + e];
            if (p) x = like(t->g, i, tried(t, e ? q + 1 : q - 1), &x);
            *o = (Try){p && p + 1 < t->many ? settled(t->g, i, &x, 14) : 1e9f, x};
        }
    }
}
/// What it costs to come from one to the other, `APART` frames on.
static float way_of(const Grasp *g, size_t i, const Told *a, const Told *b) {
    float s = 0.f, d[MANY];
    from_to(a, b, d);
    for (int k = 0; k < MANY; k++) { const float v = d[k] * g->fps / ((float)APART * FAST[k]); s += v * v * (float)APART; d[k] *= 0.5f; }
    const Told mid = on_by(a, d);
    // So far at once goes through anything: never cheaper than what is looked at.
    return s > 4000.f ? s * 50.f : s + (float)APART * 0.5f * cost_of(g, (i + APART / 2) % g->x.n, &mid);
}
/// Goes another way from one frame to another where there is one that costs less.
static void other_way(Mem *m, Grasp *g, size_t from, size_t to, unsigned threads) {
    Tries t = {.g = g, .from = from, .many = (to - from) / APART + 1};
    if (t.many < 3) return;
    const size_t last = tried(&t, t.many - 1);
    t.ends[0] = AT(g->x, tried(&t, 0));
    t.ends[1] = AT(g->x, last);
    size_t cap = 0;
    t.tries = mem_grow(m, NULL, &cap, t.many * STARTS, sizeof *t.tries);
    share(t.many * STARTS, 1, threads, tries_at, &t);
    share(2, 1, threads, onward, &t);
    Floats best = {0};
    Ids by = {0};
    SIZED(m, best, t.many * STARTS);
    SIZED(m, by, t.many * STARTS);
    FILL(by, 0);
    for (size_t k = 0; k < STARTS; k++) best.p[k] = t.tries[k].cost;
    for (size_t q = 1; q < t.many; q++) for (size_t k = 0; k < STARTS; k++) {
        const size_t o = q * STARTS + k;
        best.p[o] = FLT_MAX;
        for (size_t w = 0; w < STARTS; w++) {
            const size_t p = (q - 1) * STARTS + w;
            const float so = best.p[p] + (float)APART * t.tries[o].cost;
            if (so >= best.p[o] || best.p[p] >= 1e9f) continue;
            const float all = so + way_of(g, tried(&t, q - 1), &t.tries[p].x, &t.tries[o].x);
            if (all < best.p[o]) { best.p[o] = all; by.p[o] = (uint32_t)w; }
        }
    }
    size_t k = 0;
    for (size_t q = t.many - 1; q > 0; q--) {
        const size_t w = by.p[q * STARTS + k];
        const Told *a = &t.tries[(q - 1) * STARTS + w].x, *b = &t.tries[q * STARTS + k].x;
        float all[MANY];
        from_to(a, b, all);
        for (size_t e = 0; e <= APART; e++) {
            float d[MANY];
            for (int c = 0; c < MANY; c++) d[c] = all[c] * (float)e / (float)APART;
            const size_t at = (tried(&t, q - 1) + e) % g->x.n;
            if (!AT(g->fixed, at)) AT(g->x, at) = on_by(a, d);
        }
        k = w;
    }
}
static double all_of(Grasp *g, unsigned threads) {
    copy(g->next.p, g->x.p, g->x.n * sizeof *g->x.p);
    share(g->x.n, 4, threads, costs_at, g);
    double s = uneven(g, g->x);
    for (size_t i = 0; i < g->x.n; i++) s += (double)g->cost[i];
    return s;
}
/// Whether more than one way round is worth trying at a frame.
static bool hard(const Grasp *g, size_t i) { return g->cost[i] > 14.f; }
static void rerouted(Mem *m, Grasp *g, unsigned threads) {
    const size_t n = g->x.n, wide = (size_t)(0.3f * g->fps);
    Tolds was = {0};
    SIZED(m, was, n);
    double now = all_of(g, threads);
    for (int round = 0; round < 5; round++) {
        // Still through the body: from further before to further after.
        float worst = 0.f;
        for (size_t i = 0; i < n; i++) worst = mostf(worst, g->cost[i]);
        if (round > 2 && worst < 40.f) return;
        copy(was.p, g->x.p, n * sizeof *was.p);
        // A loop is gone round from where it is best, back to there.
        size_t first = 0;
        for (size_t i = 1; g->looped && i < n; i++) if (g->cost[i] < g->cost[first]) first = i;
        const size_t end = g->looped ? n : n - 1, more = (wide << round) / 2 + APART;
        size_t any = 0;
        for (size_t p = 0; p <= end; p++) {
            if (!hard(g, (first + p) % n)) continue;
            size_t to = p;
            for (size_t k = p; k <= end && k <= to + 2 * wide; k++) if (hard(g, (first + k) % n)) to = k;
            size_t from = p > more ? p - more : 0;
            to = to + more < end ? to + more : end;
            // Its last step is the end itself.
            const size_t rest = (to - from) % APART;
            if (rest && from >= APART - rest) from -= APART - rest;
            else if (rest && to + APART - rest <= end) to += APART - rest;
            else from += rest;
            other_way(m, g, first + from, first + to, threads);
            any++;
            p = to;
        }
        if (!any) return;
        solved(m, g, 30, threads);
        const double then = all_of(g, threads);
        if (then >= now) { copy(g->x.p, was.p, n * sizeof *was.p); all_of(g, threads); }
        else now = then;
    }
}

/// What goes round and round may be best held one way all along: as it is at its best, and further from the chest with each elbow low or high.
static void steadied(Mem *m, Grasp *g, unsigned threads) {
    const size_t n = g->x.n;
    Tolds best = {0}, had = {0};
    SIZED(m, best, n);
    SIZED(m, had, n);
    double now = all_of(g, threads);
    copy(had.p, g->x.p, n * sizeof *had.p);
    copy(best.p, g->x.p, n * sizeof *best.p);
    for (int k = 0; k < 5; k++) {
        size_t worst = 0, first = 0;
        for (size_t i = 1; i < n; i++) { if (g->cost[i] > g->cost[worst]) worst = i; if (g->cost[i] < g->cost[first]) first = i; }
        if (g->cost[worst] < 14.f && uneven(g, best) < 2. * (double)n) return;
        const Told as = had.p[first];
        for (size_t i = 0; i < n; i++) {
            Told x = like(g, i, first, &as);
            if (k) { x = (Told){.turn = STILL}; x.c[1] = -1.f; elbows(g, i, &x, k & 1 ? 20.f : 70.f, k & 2 ? 20.f : 70.f); }
            g->x.p[i] = x;
        }
        solved(m, g, 30, threads);
        const double then = all_of(g, threads);
        if (then < now * 0.98) { now = then; copy(best.p, g->x.p, n * sizeof *best.p); }
        else { copy(g->x.p, best.p, n * sizeof *best.p); all_of(g, threads); }
    }
}

// ---- laid on a clip
static Quat as_is(const void *of, V3 ahead) { (void)ahead; return *(const Quat *)of; }
/// How far a hand turns at its wrist and a forearm at its elbow from one frame to the next, degrees.
static void turns_at(const Grasp *g, size_t i, float o[4]) {
    const size_t p = beside(g, i, 1);
    if (p == NO_BONE) { for (int k = 0; k < 4; k++) o[k] = 0.f; return; }
    const Laid l[2] = {lies_of(g, &AT(g->at, i), &AT(g->x, i)), lies_of(g, &AT(g->at, p), &AT(g->x, p))};
    for (int a = 0; a < 2; a++) {
        float w[2][3], bent[2];
        for (int e = 0; e < 2; e++) {
            wrist_of(g, a, &l[e], 0.f, w[e]);
            bent[e] = to_degrees(acosf(withinf(dot(unit(sub(l[e].mid[a], l[e].joint[a])), unit(sub(l[e].hand[a].t, l[e].mid[a]))), -1.f, 1.f)));
        }
        const float roll = half_turn(w[1][2] - w[0][2]) * 0.5f, on = a ? leastf(AT(g->at, i).on, AT(g->at, p).on) : 1.f;
        o[2 * a] = on * len(v3(w[1][0] - w[0][0], w[1][1] - w[0][1], roll));
        o[2 * a + 1] = on * hypotf(bent[1] - bent[0], roll);
    }
}
/// Whether an arm goes much further in one frame than in those about it: such a clip is not let out (judge/clip.c).
static bool jerks(const Grasp *g) {
    const size_t n = g->x.n;
    for (size_t i = 0; i < n; i++) {
        float at[4], by[4], about[4] = {0.f};
        turns_at(g, i, at);
        for (int e = -2; e <= 2; e++) {
            const size_t k = e ? beside(g, i, e) : NO_BONE;
            if (k == NO_BONE) continue;
            turns_at(g, k, by);
            for (int q = 0; q < 4; q++) about[q] = mostf(about[q], by[q]);
        }
        for (int q = 0; q < 4; q++) if (at[q] * g->fps / 30.f > 9.f && at[q] > 2.5f * about[q] + 1.5f) return true;
    }
    return false;
}
/// How deep the thing is in the body.
static float thing_in(const Grasp *g, size_t i) {
    const Moment *t = &AT(g->at, i);
    const Trs hand = lies_of(g, t, &AT(g->x, i)).hand[0];
    float in = -1.f;
    for (size_t q = 0; q < g->many; q++) in = mostf(in, sunk(&t->body, add(hand.t, quat_turn(hand.r, g->pts[q]))));
    return in;
}
/// How deep it is at the worst moment that may still be changed.
static float deepest(const Grasp *g) {
    float in = -1.f;
    for (size_t i = 0; i < g->x.n; i++) if (!g->fixed.p[i]) in = mostf(in, thing_in(g, i));
    return in;
}
/// Nothing in anything, no wrist wrung: the clip may have it as it is.
static bool easy_so(const Grasp *g, const Moment *t, const Told *x) {
    const Laid l = lies_of(g, t, x);
    const float cm = 0.01f * g->size;
    for (int a = 0; a < 2 && !g->alone; a++) {
        if (a && t->on < 0.5f) continue;
        for (int q = 0; q < ALONG; q++) {
            const float u = (float)q / (float)(ALONG - 1);
            if (sunk(&t->body, lerp(l.mid[a], l.hand[a].t, u)) + g->thick[a][0] + (g->thick[a][1] - g->thick[a][0]) * u > 2.f * cm) return false;
        }
        if (sunk(&t->body, add(l.hand[a].t, quat_turn(l.hand[a].r, g->grip[a]))) + 4.5f * cm > 1.5f * cm || l.far[a] > 0.975f) return false;
        float w[3];
        wrist_of(g, a, &l, t->arm[a].about, w);
        for (int i = 0; i < 3; i++) if (fabsf(over(w[i], t->arm[a].lo[i], t->arm[a].hi[i])) > 22.f) return false;
        // Its elbow is where the clip's own is.
        if (len(sub(l.mid[a], t->arm[a].mid)) > 3.f * cm) return false;
    }
    for (size_t i = 0; i < g->many; i++) {
        const V3 p = add(l.hand[0].t, quat_turn(l.hand[0].r, g->pts[i]));
        if (sunk(&t->body, p) > (g->alone ? 1.8f : 0.2f) * cm || (t->on < 0.5f && in_free_arm(g, t, p) > (g->alone ? 2.f : 1.3f) * cm)) return false;
        for (int a = 0; a < 2 && !g->alone; a++) {
            float u;
            if (len(sub(p, l.hand[a].t)) < 0.13f * g->size || (a && t->on < 0.5f)) continue;
            const float d = off_line(p, l.mid[a], l.hand[a].t, &u);
            if (g->thick[a][0] + (g->thick[a][1] - g->thick[a][0]) * u - d > 1.3f * cm) return false;
        }
    }
    return true;
}
static Quat since(const Grasp *g, Pose p, size_t j) { return quat_norm(quat_mul(member_at(g->f, p, j).r, quat_inv(AT(g->d->rest, j).r))); }
/// How a frame of the clip has it all.
static Moment moment_of(Mem *m, const Grasp *g, const Hold *h, Pose p, Pose bulged, float on, float floor, Told *x) {
    const Doll *d = g->d;
    Moment t = {.on = on};
    Mem own;
    mem_open(&own);
    Xfs by = {0};
    rig_moves(&own, g->f, bulged, &by);
    const size_t n = (g->balls.n + BETWEEN + LANES - 1) / LANES * LANES;
    Floats all = {0};
    SIZED(m, all, 4 * n);
    FILL(all, 0.f);
    t.body = (Balls){all.p, all.p + n, all.p + 2 * n, all.p + 3 * n, n};
    for (size_t i = 0; i < n; i++) {
        if (i >= g->balls.n) {
            // Between the thighs is no place for it either.
            const size_t k = i - g->balls.n;
            t.body.r[i] = -1e3f;
            if (k >= BETWEEN || d->legs[0][2] == NO_BONE || d->legs[1][2] == NO_BONE) continue;
            const float u = 0.12f + 0.55f * (float)k / (float)(BETWEEN - 1);
            const V3 a = lerp(member_at(g->f, p, d->legs[0][0]).t, member_at(g->f, p, d->legs[0][1]).t, u), b = lerp(member_at(g->f, p, d->legs[1][0]).t, member_at(g->f, p, d->legs[1][1]).t, u), mid = mul(add(a, b), 0.5f);
            t.body.x[i] = mid.c[0]; t.body.y[i] = mid.c[1]; t.body.z[i] = mid.c[2]; t.body.r[i] = leastf(0.5f * len(sub(a, b)), 0.11f * g->size);
            continue;
        }
        const Xf w = rig_blend(by, &g->hung.p[i]);
        const V3 q = xf_point(&w, g->balls.p[i].at);
        t.body.x[i] = q.c[0]; t.body.y[i] = q.c[1]; t.body.z[i] = q.c[2]; t.body.r[i] = g->balls.p[i].area;
    }
    t.chest = since(g, p, d->spine.n ? d->spine.p[d->spine.n - 1] : d->pelvis);
    for (int a = 0; a < 2; a++) {
        const size_t *l = d->arms[g->k[a]], clav = d->clav[g->k[a]];
        Arm *o = &t.arm[a];
        o->joint = member_at(g->f, p, l[0]).t;
        o->clav = clav == NO_BONE ? o->joint : member_at(g->f, p, clav).t;
        o->mid = member_at(g->f, p, l[1]).t;
        o->hand = (Trs){member_at(g->f, p, l[2]).t, since(g, p, l[2]), v3(1.f, 1.f, 1.f)};
    }
    t.other = trs_from(&t.arm[1].hand, &t.arm[0].hand);
    if (h) {
        // Where the second hand has it, by the thing as it is there; not where its arm came to.
        Trs now = member_at(g->f, p, h->joint), was = trs_from(&TRS_HERE, &AT(d->rest, h->joint));
        now = trs_then(&now, &was);
        const Trs to = grip_hand_at(h->hand, &h->grip.held, &now);
        const Quat back = quat_inv(t.arm[0].hand.r), turn = quat_norm(quat_mul(to.r, quat_inv(AT(d->rest, d->arms[g->k[1]][2]).r)));
        t.other = (Trs){quat_turn(back, sub(to.t, t.arm[0].hand.t)), quat_norm(quat_mul(back, turn)), v3(1.f, 1.f, 1.f)};
        t.along = quat_turn(back, quat_turn(now.r, h->grip.shape.ways[0]));
        if (on > 0.99f) t.arm[1].hand = (Trs){to.t, turn, v3(1.f, 1.f, 1.f)};
    }
    *x = (Told){.turn = STILL};
    for (int a = 0; a < 2; a++) {
        const int k = (int)g->k[a];
        const V3 way = unit(sub(t.arm[a].hand.t, t.arm[a].joint)), off = flat_on(sub(t.arm[a].mid, t.arm[a].joint), way);
        const float e = round_by(way, elbow_out(k, way, 0.f, t.chest), len(off) > 0.02f * g->size ? off : doll_pole(d, k, way, 25.f, t.chest), k);
        t.arm[a].elbow = e;
        x->c[OF_ELBOW + a] = e / 50.f;
    }
    for (int a = 0; a < 2; a++) { t.low[a][0] = leastf(floor + 1.1f * g->thick[a][0], t.arm[a].mid.c[2]); t.low[a][1] = floor + 0.8f * g->thick[a][1]; }
    for (size_t i = 0; i < g->many; i++) t.floor[i] = leastf(floor + 0.01f * g->size, add(t.arm[0].hand.t, quat_turn(t.arm[0].hand.r, g->pts[i])).c[2]);
    const Laid l = lies_of(g, &t, x);
    for (int a = 0; a < 2; a++) wrist_of(g, a, &l, 0.f, t.arm[a].told);
    mem_close(&own);
    return t;
}
typedef struct { Grasp *g; const Hold *h; Mem *m; const Free *free; Flags easy; Poses bulged; } Look;
/// How much further each half of either arm is rolled about itself than one that is led there: a forearm has half of its hand's roll, which is another half when
/// the hand went round the other way.
typedef struct { float up[2], fore[2]; } Rolls;
static void rolled(const Figure *f, Pose p, size_t j, size_t next, float by) {
    const Trs is = member_at(f, p, j), on = member_at(f, p, next);
    member_turned(f, p, j, quat_norm(quat_mul(quat_axis(unit(sub(on.t, is.t)), by), is.r)), 1.f);
    member_turned(f, p, next, on.r, 1.f);
}
/// A hand that comes to it or leaves it turns on the way it began to, where its arm lies nearly the other way round there.
typedef struct { bool is; Quat a[4], b[4]; } Midway;
static Quat signed_as(Quat q, Quat like_) { if (quat_dot(q, like_) < 0.f) for (int i = 0; i < 4; i++) q.c[i] = -q.c[i]; return q; }
static Quat between(Quat a, Quat b, float x) {
    const float c = withinf(quat_dot(a, b), -1.f, 1.f), w = acosf(c), s = sinf(w);
    if (s < 1e-3f) return x < 0.5f ? a : b;
    Quat o;
    for (int i = 0; i < 4; i++) o.c[i] = (a.c[i] * sinf((1.f - x) * w) + b.c[i] * sinf(x * w)) / s;
    return quat_norm(o);
}
static void put_on(const Grasp *g, size_t i, Pose p, const Rolls *more, Midway *way) {
    const Moment *t = &AT(g->at, i);
    const Told *x = &AT(g->x, i);
    const Doll *d = g->d;
    const Laid l = lies_of(g, t, x);
    for (int a = 0; a < 2; a++) {
        const int k = (int)g->k[a];
        const size_t *arm = d->arms[k], clav = d->clav[k];
        const float much = a ? t->on : 1.f;
        if (!(much > 0.f)) { way->is = false; continue; }
        Trs was[4] = {AT(p, arm[0]), AT(p, arm[1]), AT(p, arm[2]), clav == NO_BONE ? TRS_HERE : AT(p, clav)};
        if (clav != NO_BONE) member_turned(g->f, p, clav, quat_norm(quat_mul(quat_axis(quat_turn(t->chest, ZWAY), -0.35f * x->c[OF_CLAV + a] * SIDE_OF(k)), member_at(g->f, p, clav).r)), 1.f);
        doll_reach(d, p, k, l.hand[a].t, l.out[a], l.out[a], (Turning){&l.hand[a].r, as_is});
        rolled(g->f, p, arm[0], arm[1], more->up[a]);
        rolled(g->f, p, arm[1], arm[2], more->fore[a]);
        if (much >= 1.f) { way->is = way->is && !a; continue; }
        for (int q = 0; q < (clav == NO_BONE ? 3 : 4); q++) {
            Trs *to = &AT(p, q < 3 ? arm[q] : clav);
            way->a[q] = way->is ? signed_as(was[q].r, way->a[q]) : was[q].r;
            way->b[q] = signed_as(to->r, way->is ? way->b[q] : was[q].r);
            const Quat turn = between(way->a[q], way->b[q], much);
            *to = trs_mix(&was[q], to, much);
            to->r = turn;
        }
        way->is = true;
    }
}
/// How far a bone is rolled from one pose to another, about the way to the next.
static float rolls_from(const Figure *f, Pose a, Pose b, size_t j, size_t next) {
    const Trs is = member_at(f, a, j), to = member_at(f, b, j);
    const V3 line = unit(sub(member_at(f, a, next).t, is.t));
    const Quat q = quat_mul(to.r, quat_inv(is.r));
    return remf(2.f * atan2f(dot(v3(q.c[0], q.c[1], q.c[2]), line), q.c[3]) + PIf, TAUf) - PIf;
}
static const Hold *second_of(const Figure *f) { for (size_t i = 0; i < f->holds.n; i++) if (f->holds.p[i]->has_on && f->holds.p[i]->follows) return f->holds.p[i]; return NULL; }
/// The hand that has what is long, where the other has none of it.
static size_t alone_in(const Doll *d) {
    ArmedGun gun;
    if (d->two != NO_BONE || armed_of(d, &gun)) return NO_BONE;
    const bool is[2] = {d->has_arm[0] && doll_armed(d, 0), d->has_arm[1] && doll_armed(d, 1)};
    return !is[0] && !is[1] ? NO_BONE : !is[0] || (is[1] && d->hands[1].long_[0] > d->hands[0].long_[0]);
}
static bool begun(Mem *m, Grasp *g, const Figure *f, const Doll *d) {
    const Hold *h = second_of(f), *first = NULL;
    const size_t lead = h ? d->two : alone_in(d);
    if (lead == NO_BONE || !d->has_arm[0] || !d->has_arm[1] || f->skin.n != f->mesh.at.n) return false;
    for (size_t i = 0; i < f->holds.n; i++) if (f->holds.p[i]->has_on && f->holds.p[i]->hand->side == lead) first = f->holds.p[i];
    if (!first) return false;
    *g = (Grasp){.f = f, .d = d, .k = {lead, 1 - lead}, .alone = !h, .calm = 1.f, .firm = 1.f, .size = d->size, .stiff = 1.f};
    ArmedGun gun;
    if (armed_of(d, &gun)) g->stiff = 6.f;
    g->ahead = unit(first->grip.shape.ways[0]);
    const size_t tops[4] = {d->arms[0][0], d->arms[1][0], d->arms[0][2], d->arms[1][2]};
    const Words names = moved_plains(m, f);
    const Ids *worn = member_layer(&f->mesh, "worn"), *swing = member_layer(&f->mesh, "swing");
    const Flags hangs = rig_added(m, f);
    Ids body = {0}, thing = {0};
    for (size_t t = 0; t < faces_of(&f->mesh); t++) {
        const uint32_t *v = SPAN(f->mesh.corners, t * 3, 3);
        const size_t j = AT(f->skin, v[0]).c[0].bone;
        if (rig_under(f, j, tops[2 + lead])) {
            bool digit = j == tops[2 + lead];
            for (int q = 0; q < 5; q++) digit |= starts_with(names.p[j], fingers_DIGITS[q]);
            digit |= strstr(names.p[j], "metacarpal") || strstr(names.p[j], "half") || strstr(names.p[j], "bend") || strstr(names.p[j], "twist");
            if (!digit && !hangs.p[j]) PUSH(m, thing, (uint32_t)t);
            continue;
        }
        if (under_any(f, j, tops, 2) || (worn && AT(*worn, t) % 2) || (swing && AT(*swing, t)) || hangs.p[j]) continue;
        PUSH(m, body, (uint32_t)t);
    }
    if (body.n < 50 || !thing.n) return false;
    filled(m, g, body);
    points_of(m, g, thing, AT(d->rest, d->arms[lead][2]).t);
    if (h) slides_of(m, g, thing, h, first->grip.shape.at);
    for (int a = 0; a < 2; a++) {
        const size_t *l = d->arms[g->k[a]];
        const V3 e = AT(d->rest, l[1]).t, w = AT(d->rest, l[2]).t;
        g->la[a] = len(sub(e, AT(d->rest, l[0]).t));
        g->lb[a] = len(sub(w, e));
        g->thick[a][0] = round_of(m, g, l[1], e, w, 0.05f, 0.35f, 0.045f * g->size);
        g->thick[a][1] = round_of(m, g, l[1], e, w, 0.75f, 0.98f, 0.030f * g->size);
        g->grip[a] = add(mul(d->hands[g->k[a]].ahead, 0.075f * g->size), mul(d->hands[g->k[a]].palm, 0.02f * g->size));
    }
    return g->balls.n > 20 && g->many > 3;
}
/// What is aimed is laid into both hands by those who know how: no better is asked of a wrist than it has there. But where it rolls about by itself, as in
/// a fall, nobody did that.
static void wrists_known(Grasp *g) {
    for (int a = 0; a < 2; a++) {
        bool known = g->stiff > 1.f;
        float lo = 0.f, hi = 0.f, was = 0.f, about = 0.f;
        bool any = false;
        for (size_t i = 0; i < g->at.n; i++) {
            const Moment *t = &g->at.p[i];
            if (a && t->on < 0.5f) continue;
            about = any ? was + remf(t->arm[a].told[2] - was + 180.f, 360.f) - 180.f : t->arm[a].told[2];
            lo = any ? leastf(lo, about) : about;
            hi = any ? mostf(hi, about) : about;
            was = about;
            any = true;
        }
        known &= any && hi - lo < 60.f;
        was = 0.5f * (lo + hi);
        for (size_t i = 0; i < g->at.n; i++) {
            Arm *o = &g->at.p[i].arm[a];
            o->about = known ? was : 0.f;
            o->told[2] = o->about + remf(o->told[2] - o->about + 180.f, 360.f) - 180.f;
            for (int k = 0; k < 3; k++) { o->lo[k] = known ? leastf(WRIST_LO[k], o->told[k] - 5.f) : WRIST_LO[k]; o->hi[k] = known ? mostf(WRIST_HI[k], o->told[k] + 5.f) : WRIST_HI[k]; }
        }
    }
}
/// Where the hand that has it jumps from one frame to the next beside its chest, it goes there over some frames before and after.
static void unjumped(Mem *m, Grasp *g) {
    enum { FEW = 7 };
    const size_t n = g->at.n;
    if (n < 2 * FEW) return;
    LIST(Trs, Placed);
    Placed was = {0};
    Floats much = {0};
    SIZED(m, was, n);
    SIZED(m, much, n);
    FILL(much, 0.f);
    for (size_t i = 0; i < n; i++) { const Arm *a = &g->at.p[i].arm[0]; const Quat back = quat_inv(g->at.p[i].chest); was.p[i] = (Trs){quat_turn(back, sub(a->hand.t, a->joint)), quat_norm(quat_mul(back, a->hand.r)), v3(1.f, 1.f, 1.f)}; }
    bool any = false;
    for (size_t i = 0; i < n; i++) {
        const size_t p = beside(g, i, -1), q = beside(g, i, 1);
        if (p == NO_BONE || q == NO_BONE) continue;
        const V3 off = sub(add(was.p[p].t, was.p[q].t), mul(was.p[i].t, 2.f));
        const float turned = fabsf(quat_degrees(quat_mul(was.p[q].r, quat_inv(was.p[i].r))) - quat_degrees(quat_mul(was.p[i].r, quat_inv(was.p[p].r)))), slow = 30.f / g->fps;
        if (len(off) < 0.05f * g->size * slow && turned < 22.f * slow) continue;
        any = true;
        for (int e = -FEW; e <= FEW; e++) { const size_t k = beside(g, i, e); if (k != NO_BONE) much.p[k] = mostf(much.p[k], soft01f(clamp01f(1.6f - 1.6f * fabsf((float)e) / (float)FEW))); }
    }
    for (size_t i = 0; any && i < n; i++) {
        if (!(much.p[i] > 0.f)) continue;
        V3 at = v3(0.f, 0.f, 0.f);
        Quat turn = {{0.f, 0.f, 0.f, 0.f}};
        float all = 0.f;
        for (int e = -FEW; e <= FEW; e++) {
            const size_t k = beside(g, i, e);
            if (k == NO_BONE) continue;
            const float by = soft01f(1.f - fabsf((float)e) / (float)(FEW + 1)), way = quat_dot(was.p[k].r, was.p[i].r) < 0.f ? -by : by;
            at = add(at, mul(was.p[k].t, by));
            for (int c = 0; c < 4; c++) turn.c[c] += way * was.p[k].r.c[c];
            all += by;
        }
        const Trs even = {mul(at, 1.f / all), quat_norm(turn), v3(1.f, 1.f, 1.f)}, to = trs_mix(&was.p[i], &even, much.p[i]);
        Moment *t = &g->at.p[i];
        t->arm[0].hand.t = add(t->arm[0].joint, quat_turn(t->chest, to.t));
        t->arm[0].hand.r = quat_norm(quat_mul(t->chest, to.r));
    }
}
static void eased(void *of, size_t from, size_t to) { Look *q = of; for (size_t i = from; i < to; i++) AT(q->easy, i) = easy_so(q->g, &AT(q->g->at, i), &AT(q->g->x, i)); }
static void sees(void *of, size_t from, size_t to) {
    Look *q = of;
    Grasp *g = q->g;
    for (size_t i = from; i < to; i++) {
        const float on = g->alone ? 0.f : q->free && i < q->free->by.n ? 1.f - clamp01f(q->free->by.p[i]) : 1.f;
        AT(g->at, i) = moment_of(&q->m[i], g, q->h, AT(g->c->frames, i), AT(q->bulged, i), on, roamed_stands(g->c), &AT(g->x, i));
    }
}
bool grasp_clear(Mem *mem, const Figure *f, const Doll *d, Clip *c, unsigned threads, float *off, float *when) {
    (void)mem;
    Mem own, *m = &own;
    mem_open(m);
    Grasp grasp, *g = &grasp;
    // The last frame of a loop is its first.
    const size_t frames = c->frames.n, n = c->looped && frames > 1 ? frames - 1 : frames;
    if (!n || !begun(m, g, f, d)) { mem_close(m); return false; }
    // A hand that lets go of it for a while has it nowhere then.
    for (size_t i = 0; g->alone && i < c->free.n; i++) for (size_t k = 0; k < c->free.p[i].by.n; k++) if (c->free.p[i].side == g->k[0] && c->free.p[i].by.p[k] > 0.f) { mem_close(m); return false; }
    g->c = c; g->looped = c->looped && n > 4; g->fps = c->fps;
    Look q = {.g = g, .h = second_of(f)};
    for (size_t i = 0; i < c->free.n; i++) if (c->free.p[i].side == g->k[1]) q.free = &c->free.p[i];
    LIST(Mem, Mems);
    Mems each = {0};
    SIZED(m, each, n);
    for (size_t i = 0; i < n; i++) mem_open(&each.p[i]);
    q.m = each.p;
    SIZED(m, q.easy, n);
    SIZED(m, g->at, n);
    SIZED(m, g->x, n);
    SIZED(m, g->next, n);
    SIZED(m, g->fixed, n);
    FILL(g->fixed, 0);
    // Its body as it is seen, thicker where it is bent.
    Clip seen = *c;
    seen.frames = member_copies(m, c->frames);
    rig_drive(m, f, &seen);
    q.bulged = seen.frames;
    share(n, 1, threads, sees, &q);
    wrists_known(g);
    share(n, 4, threads, eased, &q);
    bool easy = true;
    for (size_t i = 0; i < n; i++) easy &= q.easy.p[i] != 0;
    if (!easy) {
        size_t cap = 0;
        g->own = mem_grow(m, NULL, &cap, n * MANY * MANY, sizeof *g->own);
        cap = 0;
        g->side = mem_grow(m, NULL, &cap, n * MANY, sizeof *g->side);
        cap = 0;
        g->cost = mem_grow(m, NULL, &cap, n, sizeof *g->cost);
        unjumped(m, g);
        // An elbow goes on the way it went round.
        for (size_t i = 1; i < n; i++) for (int a = 0; a < 2; a++) { const float was = g->x.p[i - 1].c[OF_ELBOW + a]; float *e = &g->x.p[i].c[OF_ELBOW + a]; if (*e - was > 3.6f) *e -= 7.2f; else if (was - *e > 3.6f) *e += 7.2f; }
        // Where another clip goes on it is as it is there by itself, whatever comes before or after.
        for (int end = 0; end < 2 && !g->looped; end++) {
            const size_t i = end ? n - 1 : 0;
            if (!q.easy.p[i]) {
                float best = FLT_MAX;
                const Told was = g->x.p[i];
                for (int k = 0; k < 6; k++) {
                    Told x = was;
                    if (k) {
                        x.c[1] -= k > 4 ? 2.f : 0.8f;
                        elbows(g, i, &x, k & 1 ? 20.f : 70.f, k & 2 ? 20.f : 70.f);
                    }
                    const float c = settled(g, i, &x, 40);
                    if (c < best * 0.9f) { best = c; g->x.p[i] = x; }
                }
                for (int k = 0; k < 2 && thing_in(g, i) > 0.f; k++) { g->firm *= 2.5f; settled(g, i, &g->x.p[i], 40); }
                g->firm = 1.f;
            }
            g->fixed.p[i] = 1;
        }
        solved(m, g, 40, threads);
        rerouted(m, g, threads);
        if (g->looped) steadied(m, g, threads);
        // What is still in the body is so for going by too fast: there it has to give way sooner and for longer.
        for (int k = 0; k < 3; k++) {
            if (deepest(g) < -0.003f * g->size) break;
            g->firm *= 2.5f;
            solved(m, g, 30, threads);
            // Through and out again in a frame or two was the cheaper way: asked again at the new price.
            if (deepest(g) > 0.01f * g->size) { all_of(g, threads); rerouted(m, g, threads); }
        }
        // More evenly, but not through the body for it.
        for (int k = 0; k < 2 && jerks(g); k++) {
            Tolds was = {0};
            SIZED(m, was, n);
            for (size_t i = 0; i < n; i++) was.p[i] = g->x.p[i];
            const float in = deepest(g);
            g->calm *= 2.f;
            solved(m, g, 30, threads);
            if (!(deepest(g) > mostf(in, 0.f) + 0.002f * g->size)) continue;
            for (size_t i = 0; i < n; i++) g->x.p[i] = was.p[i];
            break;
        }
        const size_t few = 0.25f * g->fps > 5.f ? (size_t)(0.25f * g->fps) : 5;
        // Each hand rolls on from where it was, and as the clip had it where that stays: the forearm does not go over to its other half at once.
        Flags halves[2] = {{0}};
        for (int a = 0; a < 2; a++) {
            SIZED(m, halves[a], n);
            float was = 0.f;
            for (size_t i = 0; i < n; i++) {
                const Laid l = lies_of(g, &g->at.p[i], &g->x.p[i]);
                float w[3];
                wrist_of(g, a, &l, 0.f, w);
                halves[a].p[i] = i ? halves[a].p[i - 1] ^ (fabsf(w[2] - was) > 180.f) : 0;
                was = w[2];
            }
        }
        // Where an end stays as the clip has it its arms are rolled as they were there, and less so further on.
        Rolls ends[2] = {{{0.f}, {0.f}}, {{0.f}, {0.f}}};
        for (int e = 0; e < 2 && !g->looped; e++) {
            const size_t i = e ? n - 1 : 0;
            if (!q.easy.p[i]) continue;
            const Pose p = member_copy(m, c->frames.p[i]);
            put_on(g, i, p, &ends[e], &(Midway){0});
            Rolls o = ends[e];
            for (int a = 0; a < 2; a++) {
                if (a && g->at.p[i].on < 0.99f) continue;
                const size_t *arm = d->arms[g->k[a]];
                o.up[a] = rolls_from(f, p, c->frames.p[i], arm[0], arm[1]);
                o.fore[a] = rolls_from(f, p, c->frames.p[i], arm[1], arm[2]);
                // As the first of them has it, so all the others: over to the other half.
                if (fabsf(o.fore[a] - (halves[a].p[i] ? PIf : 0.f)) > PIf * 0.5f && fabsf(o.fore[a] + (halves[a].p[i] ? PIf : 0.f)) > PIf * 0.5f && (!e || !q.easy.p[0])) for (size_t k = 0; k < n; k++) halves[a].p[k] ^= 1;
                o.fore[a] = remf(o.fore[a] - (halves[a].p[i] ? PIf : 0.f) + PIf, TAUf) - PIf;
            }
            ends[e] = o;
        }
        Midway way = {0};
        for (size_t i = 0; i < n; i++) {
            const float by[2] = {1.f - soft01f(clamp01f((float)i / (float)few)), 1.f - soft01f(clamp01f((float)(n - 1 - i) / (float)few))};
            Rolls o;
            for (int a = 0; a < 2; a++) {
                o.up[a] = ends[0].up[a] * by[0] + ends[1].up[a] * by[1];
                o.fore[a] = ends[0].fore[a] * by[0] + ends[1].fore[a] * by[1] + (halves[a].p[i] ? PIf : 0.f);
            }
            put_on(g, i, AT(c->frames, i), &o, &way);
        }
        // How far the second hand is from it all the same.
        *off = *when = 0.f;
        for (size_t i = 0; i < n; i++) {
            const Laid l = lies_of(g, &g->at.p[i], &g->x.p[i]);
            const float so = (l.far[1] - 0.9995f) * (g->la[1] + g->lb[1]);
            if (g->at.p[i].on > 0.99f && so > *off) { *off = so; *when = (float)i / g->fps; }
        }
        if (n < frames) copy(AT(c->frames, frames - 1).p, c->frames.p[0].p, c->frames.p[0].n * sizeof(Trs));
    }
    for (size_t i = 0; i < n; i++) mem_close(&each.p[i]);
    mem_close(m);
    return !easy;
}

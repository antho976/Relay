// src/rig/beast/head.rs in C: a beast's head: its own axes, what it is made of, where its eyes, lips and ears are, and how a shape of its
// face moves each place.
#include "beast/work.h"

const char *const beast_SHAPES[BEAST_SHAPES] = {"blink", "blink_l", "blink_r", "jaw_open", "snarl", "ears_back", "sniff"};

/// The value of a smooth line at `t`, told by `n` rows of `wide` numbers: the first is where it is, number `k` its value there.
typedef struct { const float *of; size_t n, wide, k; } Told;
static float told_at(const Told *l, size_t i) { return l->of[i * l->wide]; }
static float told(const Told *l, size_t i) { return l->of[i * l->wide + l->k]; }
static float slope(const Told *l, size_t i) {
    if (i == 0 || i + 1 == l->n) return 0.f;
    float s = (told(l, i) - told(l, i - 1)) / mostf(told_at(l, i) - told_at(l, i - 1), 1e-6f), u = (told(l, i + 1) - told(l, i)) / mostf(told_at(l, i + 1) - told_at(l, i), 1e-6f);
    return s * u <= 0.f ? 0.f : 2.f * s * u / (s + u);
}
static float line(const Told *l, float t) {
    size_t n = l->n, k = 0;
    if (n < 2) give_up("a line of a head with fewer than two places");
    if (t <= told_at(l, 0)) return told(l, 0);
    if (t >= told_at(l, n - 1)) return told(l, n - 1);
    while (k < n - 2 && !(t <= told_at(l, k + 1))) k++;
    float h = mostf(told_at(l, k + 1) - told_at(l, k), 1e-6f), x = withinf((t - told_at(l, k)) / h, 0.f, 1.f), x2 = x * x, x3 = x * x * x;
    return (2.f * x3 - 3.f * x2 + 1.f) * told(l, k) + (x3 - 2.f * x2 + x) * h * slope(l, k) + (3.f * x2 - 2.f * x3) * told(l, k + 1) + (x3 - x2) * h * slope(l, k + 1);
}
static float ring(const BeastHead *h, size_t k, float t) { return line(&(Told){h->of.rings.p->c, h->of.rings.n, 5, k}, t); }

BeastHead beast_head(const BeastPlan *p) {
    float a = to_radians(p->skull.down), s = sinf(a), c = cosf(a);
    return (BeastHead){.of = p->skull, .at = beast_back(p, "head"), .ahead = v3(0.f, -c, -s), .up = v3(0.f, -s, c), .long_ = p->long_, .ears = p->ears, .young = p->young, .muscle = p->muscle, .muzzle = p->muzzle};
}
/// A place of the kind's own head on this one, whose muzzle may be longer or shorter.
static float far_of(const BeastHead *h, float t) { float from = h->of.eye.c[0] + 0.03f; return t + mostf(t - from, 0.f) * (h->muzzle - 1.f); }
static float near_of(const BeastHead *h, float t) { float from = h->of.eye.c[0] + 0.03f; return t > from ? from + (t - from) / h->muzzle : t; }
V3 beast_head_p(const BeastHead *h, float x, float t, float u) {
    return add(h->at, add(v3(x * h->long_, 0.f, 0.f), add(mul(h->ahead, far_of(h, t) * h->long_), mul(h->up, u * h->long_))));
}
V3 beast_head_way(const BeastHead *h, float x, float t, float u) { return add(v3(x, 0.f, 0.f), add(mul(h->ahead, t), mul(h->up, u))); }
V3 beast_of_place(const BeastHead *h, V3 p) {
    V3 d = sub(p, h->at);
    return v3(d.c[0] / h->long_, near_of(h, dot(d, h->ahead) / h->long_), dot(d, h->up) / h->long_);
}
HeadLine beast_outline(const BeastHead *h, float t) { return (HeadLine){ring(h, 1, t), ring(h, 2, t), ring(h, 3, t)}; }
float beast_side(const BeastHead *h, float t, float u) {
    HeadLine o = beast_outline(h, t);
    float n = ring(h, 4, t);
    return o.half * powf(1.f - powf(leastf(fabsf(u) / (u > 0.f ? o.top : -o.bottom), 0.98f), n), 1.f / n);
}
V3 beast_eye(const BeastHead *h) {
    float t = h->of.eye.c[0], u = h->of.eye.c[1];
    return beast_head_p(h, beast_side(h, t, u) - h->of.eye.c[2] * h->of.ball, t, u);
}
float beast_ball(const BeastHead *h) { return h->of.ball * h->long_ * (1.f + 0.12f * h->young); }
Axes3 beast_eye_axes(const BeastHead *h) {
    float out = to_radians(h->of.looks.c[0]), up = to_radians(h->of.looks.c[1]), tilt = to_radians(h->of.looks.c[2]);
    V3 look = unit(beast_head_way(h, sinf(out) * cosf(up), cosf(out) * cosf(up), sinf(up)));
    V3 side = unit(beast_head_way(h, cosf(out), -sinf(out), 0.f)), over = cross(side, look);
    if (dot(over, h->up) < 0.f) over = mul(over, -1.f);
    float s = sinf(tilt), c = cosf(tilt);
    return (Axes3){{add(mul(side, c), mul(over, s)), sub(mul(over, c), mul(side, s)), look}};
}
/// A place seen from the eye: along the lids, over them, before the ball's middle; in metres.
V3 beast_at_eye(const BeastHead *h, V3 p) {
    Axes3 a = beast_eye_axes(h);
    V3 d = sub(left_of(p), beast_eye(h));
    return v3(dot(d, a.c[0]), dot(d, a.c[1]), dot(d, a.c[2]));
}
float beast_in_eye(const BeastHead *h, V3 p) {
    V3 q = beast_at_eye(h, p);
    float r = beast_ball(h);
    if (q.c[2] < 0.f) return -r;
    float w = h->of.lids.c[0] * r, over = h->of.lids.c[1] * r, under = h->of.lids.c[2] * r;
    // Two arcs that meet at the corners.
    float ra = (w * w + over * over) / (2.f * over), ca = over - ra, rb = (w * w + under * under) / (2.f * under), cb = under - rb;
    return leastf(ra - sqrtf(q.c[0] * q.c[0] + sq(q.c[1] - ca)), rb - sqrtf(q.c[0] * q.c[0] + sq(-q.c[1] - cb)));
}
float beast_lips_at(const BeastHead *h, float t) {
    float at = line(&(Told){h->of.lips.p->c, h->of.lips.n, 2, 1}, t);
    if (!h->of.snout.n || t <= beast_front(h)) return at;
    // What goes on before the lips of one with a trunk is all of its nose: the line falls to the trunk's under side and follows it.
    const float *of = h->of.snout.p->c;
    return mostf(at - 5.f * (t - beast_front(h)), line(&(Told){of, h->of.snout.n, 3, 1}, t) - 1.7f * line(&(Told){of, h->of.snout.n, 3, 2}, t));
}
Axes3 beast_ear_axes(const BeastHead *h) {
    float out = to_radians(h->of.ear_way.c[0]), back = to_radians(h->of.ear_way.c[1]), open = to_radians(h->of.ear_way.c[2]);
    // An ear stands up from the head as it is held, whichever way the nose points.
    V3 along = unit(v3(sinf(out), sinf(back), cosf(out) * cosf(back)));
    V3 face = v3(sinf(open), -cosf(open), 0.f);
    face = unit(sub(face, mul(along, dot(face, along))));
    return (Axes3){{along, cross(along, face), face}};
}
/// Half as wide as an ear is at its widest.
static float ear_wide(const BeastHead *h) { return h->of.ear_size[1] * h->long_ * sqrtf(h->ears); }
float beast_in_ear(const BeastHead *h, V3 p) {
    if (beast_ear_long(h) <= 0.f) return 0.f;
    Axes3 e = beast_ear_axes(h);
    V3 d = sub(left_of(p), beast_ear_root(h));
    float a = dot(d, e.c[0]) / beast_ear_long(h), x = dot(d, e.c[1]) / ear_wide(h);
    return ease((a + 0.02f) / 0.32f) * ease((1.15f - a) / 0.1f) * ease((1.3f - fabsf(x)) / 0.3f) * ease((dot(d, e.c[2]) / h->long_ + 0.10f) / 0.06f);
}
/// How wide the ear is `on` its way up, in shares; the piece of its line is that `a` is in.
static float ear_at(const BeastHead *h, float a, float at) {
    size_t n = h->of.ear_shape.n, k = 0;
    if (n < 2) give_up("an ear with fewer than two widths");
    while (k < n - 2 && !(a <= h->of.ear_shape.p[k + 1].c[0])) k++;
    const float *u = h->of.ear_shape.p[k].c, *w = h->of.ear_shape.p[k + 1].c;
    return u[1] + (w[1] - u[1]) * withinf((at - u[0]) / mostf(w[0] - u[0], 1e-6f), 0.f, 1.f);
}
/// How far in from the ear's edge a place in it is: 0 on the edge, 1 half way to its middle and deeper. At its bottom, where it goes over into
/// the head, it has no edge.
float beast_ear_deep(const BeastHead *h, V3 p) {
    if (beast_ear_long(h) <= 0.f) return 0.f;
    Axes3 e = beast_ear_axes(h);
    V3 d = sub(left_of(p), beast_ear_root(h));
    float a = withinf(dot(d, e.c[0]) / mostf(beast_ear_long(h), 1e-6f), 0.f, 1.f), r = ear_at(h, a, a), x = fabsf(dot(d, e.c[1])) / ear_wide(h);
    return withinf(leastf(leastf((r - x) / 0.5f, (1.f - a) / 0.30f), mostf((a - 0.08f) / 0.20f, 0.62f)), 0.f, 1.f);
}
/// Where the long pale hair stands that fills an ear: inside it, along both edges, most on the one toward the brow, and none by its tip.
float beast_ear_tuft(const BeastHead *h, V3 p) {
    float inside = beast_in_ear(h, p);
    if (inside <= 0.f) return 0.f;
    Axes3 e = beast_ear_axes(h);
    V3 d = sub(left_of(p), beast_ear_root(h));
    float a = dot(d, e.c[0]) / beast_ear_long(h), x = dot(d, e.c[1]), inner = x * e.c[1].c[0] < 0.f ? 1.f : 0.70f;
    return inside * inner * ease((0.56f - beast_ear_deep(h, p)) / 0.24f) * ease((0.86f - a) / 0.25f) * ease((a - 0.10f) / 0.10f) * (1.f - beast_ear_rim(h, p).much);
}
/// How near the edge of an ear a place is, 1 on it, and the way out over that edge, a little ahead.
EarRim beast_ear_rim(const BeastHead *h, V3 p) {
    if (beast_ear_long(h) <= 0.f) return (EarRim){0};
    Axes3 e = beast_ear_axes(h);
    float wide = ear_wide(h);
    V3 d = sub(left_of(p), beast_ear_root(h));
    float a = dot(d, e.c[0]) / beast_ear_long(h), x = dot(d, e.c[1]) / wide, f = dot(d, e.c[2]) / wide;
    if (!(a >= 0.08f && a < 1.3f) || fabsf(x) > 1.5f || fabsf(f) > 0.8f) return (EarRim){0};
    float r = ear_at(h, a, leastf(a, 1.f)), edge = leastf((r - fabsf(x)) / 0.5f, (1.f - a) / 0.30f);
    V3 out = unit(add(add(mul(e.c[1], x / mostf(r, 0.2f)), mul(e.c[0], 0.30f + a)), mul(e.c[2], 0.35f)));
    return (EarRim){ease(1.2f - fabsf(edge) / 0.20f) * ease((a - 0.10f) / 0.18f) * ease((0.8f - fabsf(f)) / 0.3f), v3(p.c[0] < 0.f ? -out.c[0] : out.c[0], out.c[1], out.c[2])};
}
/// How far a place is up the ear, from its root to its tip.
float beast_up_ear(const BeastHead *h, V3 p) { return dot(sub(left_of(p), beast_ear_root(h)), beast_ear_axes(h).c[0]) / beast_ear_long(h); }

/// All of the chin goes with the jaw, none of the nose, half at the lips' corner.
float beast_of_jaw(const BeastHead *h, V3 p) {
    V3 q = beast_of_place(h, p);
    float corner = beast_corner(h), hinge = h->of.hinge[0], m = beast_lips_at(h, mostf(q.c[1], corner));
    // Behind the corner the line goes on to the hinge.
    if (q.c[1] < corner) m = m + (h->of.hinge[1] - 0.02f - m) * withinf((corner - q.c[1]) / (corner - hinge), 0.f, 1.f);
    float under = m - q.c[2], share;
    if (q.c[1] > corner) {
        float out = ease((q.c[1] - corner) / 0.14f);
        // The cheek over the corner is drawn down with it, and less and less further on.
        share = under > 0.f ? 0.5f + 0.5f * mostf(out, ease(under / 0.07f)) : (0.5f - 0.5f * out) * ease(1.f + under / 0.10f);
    } else share = ease(0.5f + under / 0.16f);
    // The throat stays with the neck, and so does what hangs under the jaw but at the chin.
    float hangs = ring(h, 2, q.c[1]) - q.c[2];
    hangs = ease(1.2f - hangs / 0.22f);
    return share * ease((q.c[1] - hinge + 0.14f) / 0.24f) * (hangs + (1.f - hangs) * ease((q.c[1] - 0.45f) / 0.25f));
}
/// Turned about the jaw's hinge, `a` more open.
static V3 opened(const BeastHead *h, V3 p, float a) {
    V3 hinge = beast_hinge(h), d = sub(p, hinge);
    float s = sinf(a), c = cosf(a);
    return add(hinge, v3(d.c[0], d.c[1] * c - d.c[2] * s, d.c[1] * s + d.c[2] * c));
}

// ---- the skull and the flesh on it
static FleshShape egg(V3 at, V3 r, Axes3 turn) { return as_form((Form){.is = FORM_EGG, .a = at, .b = r, .turn = {turn.c[0], turn.c[1], turn.c[2]}}); }
static FleshShape bar(V3 a, V3 b, float ra, float rb) { return as_form((Form){.is = FORM_BAR, .a = a, .b = b, .ra = ra, .rb = rb}); }
static FleshShape path(Mem *m, PathNodes nodes, V3 over, float e0, float e1) { return as_path(path_new(m, nodes, over, (float[2]){e0, e1})); }
static FleshWhat pressed(PressAt at, const void *of) { return (FleshWhat){.is = FLESH_PRESS, .press = at, .of = of}; }
static FleshWhat raised(float by) { return flesh_does(FLESH_RAISE, by); }
static Axes3 facing(const BeastHead *h) { return (Axes3){{v3(1.f, 0.f, 0.f), h->ahead, h->up}}; }

void head_skull(const BeastHead *h, BodyMake *b) {
    const BeastSkull *k = &h->of;
    float l = h->long_;
    b->part = part_of(PART_HEAD);
    PathNodes nodes = {0};
    for (size_t i = 0; i < k->rings.n; i++) {
        const float *r = AT(k->rings, i).c;
        float brow = r[0] < k->eye.c[0] ? 1.f + 0.10f * h->young : 1.f;
        PathNode n = {beast_head_p(h, 0.f, r[0], 0.f), {r[3] * l * brow, r[3] * l * brow, r[1] * l * brow, -r[2] * l}, r[4]};
        // Its back runs out thin inside the neck: a skull that ends blunt there is a collar behind the ears.
        if (!i && k->fang > 0.01f && k->ear_size[0] > 0.f) for (int j = 0; j < 2; j++) {
            static const float BACK[2][2] = {{-0.30f, 0.42f}, {-0.14f, 0.80f}};
            PathNode o = {.at = beast_head_p(h, 0.f, BACK[j][0], -0.02f), .square = n.square};
            for (int c = 0; c < 4; c++) o.r[c] = n.r[c] * BACK[j][1];
            PUSH(b->m, nodes, o);
        }
        PUSH(b->m, nodes, n);
    }
    body_put(b, path(b->m, nodes, h->up, 0.05f * l, 0.028f * l), flesh_join(0.16f * l), false);
    if (k->snout.n) extra_snout_flesh(h, b);
    for (size_t i = 0; i < k->lumps.n; i++) {
        const float *q = AT(k->lumps, i).c;
        float how = q[6] * l * (q[6] > 0.f ? 0.7f + 0.3f * h->muscle : 1.f);
        body_put(b, egg(beast_head_p(h, q[2], q[0], q[1]), v3(q[5] * l, q[3] * l, q[4] * l), facing(h)), raised(how), true);
    }
}

/// What the eye's lids, the lips and the chin press into the skin: of a head that lies as long as the pieces do.
typedef struct { BeastHead h; float back; } Pressing;
static float bell(float d, float at, float w) { return expf(-sq((d - at) / w)); }
/// Its lids are thick: a rim round the opening, the crease of the upper one over it, and the fold of skin that hangs above that.
static float lids(const void *of, V3 p) {
    const BeastHead *h = &((const Pressing *)of)->h;
    V3 q = beast_at_eye(h, p);
    float r = beast_ball(h);
    if (q.c[2] < 0.f) return 0.f;
    float d = -beast_in_eye(h, p) / r, over = ease(q.c[1] / (0.5f * r) + 0.5f);
    // Small eyes have thin lids, and what grazes has smooth ones.
    return r * (h->of.ball < 0.045f ? 0.6f : h->of.fang <= 0.01f ? 0.35f : 1.f) * (0.055f * bell(d, 0.12f, 0.17f) - (0.030f + 0.050f * over) * bell(d, 0.50f, 0.15f) + 0.08f * over * bell(d, 0.88f, 0.24f));
}
/// What stands further ahead of the ball than its lids are thick, by how far, and less of that the further it is from the opening.
static float cupped(const void *of, V3 p) {
    const BeastHead *h = &((const Pressing *)of)->h;
    const V3 q = mul(beast_at_eye(h, p), 1.f / beast_ball(h));
    if (q.c[2] < 0.f) return 0.f;
    const float m = hypotf(q.c[0], q.c[1]), past = q.c[2] - (1.05f - 0.5f * leastf(m * m, 1.4f));
    return -beast_ball(h) * 1.05f * leastf(mostf(past, 0.f), 1.5f) * ease((2.6f - m) / 1.5f);
}
/// A crease along the lips, and the lips' edges beside it.
static float lips(const void *of, V3 p) {
    const BeastHead *h = &((const Pressing *)of)->h;
    V3 q = beast_of_place(h, p);
    float in = ease((q.c[1] - beast_corner(h) + 0.05f) / 0.06f), d = (q.c[2] - beast_lips_at(h, q.c[1])) / 0.020f;
    // The lower lip lies a little inside the upper.
    return in * h->long_ * (0.0035f * expf(-sq(fabsf(d) - 1.f) * 3.f) - 0.0060f * expf(-d * d * 2.5f) - 0.008f * ease(-d / 1.5f) * ease(1.3f + d / 4.5f));
}
/// The lower jaw ends a little behind the upper, its chin round.
static float chin(const void *of, V3 p) {
    const Pressing *o = of;
    const BeastHead *h = &o->h;
    V3 q = beast_of_place(h, p);
    float under = beast_lips_at(h, leastf(q.c[1], 1.f)) - q.c[2];
    return -o->back * h->long_ * ease((q.c[1] - beast_front(h) + 0.14f) / 0.16f) * ease(under / 0.13f);
}
static const Pressing *pressing(Mem *m, const BeastHead *h, float back) {
    struct { Pressing *p; size_t n, cap; } one = {0};
    PUSH(m, one, (Pressing){*h, back});
    return one.p;
}

static void nose(const BeastHead *h, BodyMake *b) {
    const BeastSkull *k = &h->of;
    Mem *m = b->m;
    if (k->snout.n) return;
    float l = h->long_, nt = k->nose[0], nu = k->nose[1], nw = k->nose[2], nh = k->nose[3];
    PathNodes nodes = {0};
    if (nh > 0.9f * nw && k->fang > 0.f) {
        // A pig's is a disc of gristle, flat before, that stands out all round.
        const float DISC[3][3] = {{nt - 0.055f, 0.86f, nu - 0.01f}, {nt - 0.010f, 1.10f, nu}, {nt + 0.012f, 1.08f, nu}};
        for (int i = 0; i < 3; i++) {
            float r = DISC[i][1];
            PUSH(m, nodes, (PathNode){beast_head_p(h, 0.f, DISC[i][0], DISC[i][2]), {nw * r * l, nw * r * l, nh * r * l, nh * r * l}, 2.2f});
        }
        body_put(b, path(m, nodes, h->up, 0.03f * l, 0.012f * l), flesh_join(0.014f * l), false);
    } else if (k->ear_size[0] <= 0.f) {
        body_put(b, egg(beast_head_p(h, 0.f, nt, nu), v3(nw * l, 0.040f * l, nh * l), facing(h)), flesh_join(0.012f * l), false);
    } else {
        // It grows out of the muzzle: as wide and as high where it leaves the skin as the skin is there, blunt before, and narrower toward the lip.
        const float GROWN[4][5] = {{nt - 0.085f, 0.86f, 0.70f, 0.7f, nu}, {nt - 0.030f, 0.98f, 0.96f, 0.95f, nu}, {nt + 0.006f, 1.00f, 0.98f, 1.0f, nu}, {nt + 0.032f, 0.95f, 0.76f, 0.96f, nu - 0.10f * nh}};
        for (int i = 0; i < 4; i++) {
            const float *g = GROWN[i];
            PUSH(m, nodes, (PathNode){beast_head_p(h, 0.f, g[0], g[4]), {nw * g[1] * l, nw * g[1] * l, nh * g[2] * l, nh * g[3] * l}, 2.5f});
        }
        body_put(b, path(m, nodes, h->up, 0.02f * l, 0.020f * l), flesh_join(0.020f * l), false);
    }
    float t = k->nostril[0], u = k->nostril[1], x = k->nostril[2], s = k->nostril[3];
    if (!(s > 0.f)) return;
    // A comma: the wing of the nose over it, a hole ahead, and its tail out, down and back round the side.
    body_put(b, egg(beast_head_p(h, x + s * 0.9f, t - s * 0.9f, u + s * 0.9f), v3(s * 2.1f * l, s * 2.0f * l, s * 1.3f * l), facing(h)), raised(s * 0.26f * l), true);
    body_put(b, egg(beast_head_p(h, x, t, u), v3(s * 0.86f * l, s * 1.7f * l, s * 1.02f * l), facing(h)), flesh_take(0.004f * l), true);
    const V3 at[3] = {beast_head_p(h, x + s * 0.35f, t - s * 0.2f, u - s * 0.45f), beast_head_p(h, x + s * 1.45f, t - s * 1.0f, u - s * 0.75f), beast_head_p(h, nw * 1.04f, t - s * 3.0f, u - s * 0.20f)};
    const float r[3] = {s * 0.62f, s * 0.54f, s * 0.36f};
    for (int i = 0; i < 2; i++) body_put(b, bar(at[i], at[i + 1], r[i] * l, r[i + 1] * l), flesh_take(0.002f * l), true);
    // The groove from between them down to the lip.
    body_put(b, bar(beast_head_p(h, 0.f, nt + 0.046f, nu + 0.2f * nh), beast_head_p(h, 0.f, beast_front(h) + 0.016f, beast_lips_at(h, 1.f)), 0.0062f * l, 0.0068f * l), flesh_take(0.004f * l), false);
}

typedef struct { V3 root, along, face; float long_, wide; } Ear;
static PathNodes leaf(Mem *m, const BeastSkull *k, const Ear *e, float from, float to, float w, float before, float behind, float square) {
    PathNodes out = {0};
    for (size_t i = 0; i < k->ear_shape.n; i++) {
        const float *s = AT(k->ear_shape, i).c;
        // It bends a little back, then ahead at its tip.
        float t = from + s[0] * (to - from), bow = -sinf(t * PI_F) * 0.05f * e->long_, r = s[1] * e->wide * w;
        PUSH(m, out, (PathNode){add(e->root, add(mul(e->along, e->long_ * t), mul(e->face, bow))), {r, r, r * before, r * behind}, square});
    }
    return out;
}

/// What its fur does not lie over: its eyes' hollows, nose, lips and ears.
void head_pieces(const BeastHead *h, TableHorn horns, float much, BodyMake *b) {
    const BeastSkull *k = &h->of;
    Mem *m = b->m;
    float l = h->long_;
    Axes3 turn = facing(h);
    b->part = part_of(PART_HEAD);
    // ---- the eye in its hollow, under its brow
    V3 eye = beast_eye(h);
    float r = beast_ball(h);
    Axes3 axes = beast_eye_axes(h);
    bool eared = k->ear_size[0] > 0.f;
    // One that hunts looks from under its brow.
    float fierce = k->fang > 0.09f ? 0.55f : withinf(k->fang / 0.075f, 0.f, 1.f);
    body_put(b, egg(add(eye, mul(axes.c[2], r * 0.6f)), v3(r * 2.3f, r * 1.7f, r * 1.6f), axes), raised(-(0.18f + 0.12f * fierce) * r), true);
    body_put(b, egg(eye, all3(r * 1.14f), axes), flesh_join(0.8f * r), true);
    // A cat's muzzle and cheek stand up right before its eye: they are drawn back round it, or its lids are the walls of a pit whose floor shows below the ball.
    if (k->fang > 0.09f) body_put(b, egg(add(eye, mul(axes.c[2], r * 1.3f)), v3(r * 2.7f, r * 2.7f, r * 2.2f), axes), pressed(cupped, pressing(m, h, 0.f)), true);
    body_put(b, egg(add(eye, add(mul(axes.c[1], r * 1.15f), mul(axes.c[2], r * 0.5f))), v3(r * 2.7f, r * 1.15f, r * 1.6f), axes), raised((eared ? 0.10f + 0.16f * fierce : 0.08f + 0.09f * fierce) * r), true);
    // A scaled one's lids are drawn tight, and have none of it.
    if (eared) {
        body_put(b, egg(add(eye, mul(axes.c[2], r * 0.7f)), v3(r * 2.3f, r * 2.1f, r * 1.6f), axes), pressed(lids, pressing(m, h, 0.f)), true);
        // The skin runs in to the inner corner in a furrow, toward the nose.
        float w = k->lids.c[0] * r;
        V3 a = add(eye, add(mul(axes.c[0], -w * 0.95f), add(mul(axes.c[1], -0.02f * r), mul(axes.c[2], r * 0.75f)))), to = add(eye, add(mul(axes.c[0], -w * 1.55f), add(mul(axes.c[1], -0.30f * r), mul(axes.c[2], r * 0.75f))));
        body_put(b, bar(a, to, 0.20f * r, 0.10f * r), raised(-0.085f * r), true);
    }
    // Between the brows of a dog's kind the skull is filled: seen aslant the far eye is no knob beside a hollow.
    if (k->fang > 0.01f && k->fang <= 0.09f) body_put(b, egg(add(v3(0.f, eye.c[1], eye.c[2]), mul(h->up, 0.75f * r)), v3(fabsf(eye.c[0]) * 1.05f, r * 2.6f, r * 1.5f), turn), raised(0.38f * r), false);
    nose(h, b);
    // ---- the lips and the chin
    float corner = beast_corner(h), front = beast_front(h);
    V3 mid = beast_head_p(h, 0.f, (corner + front) / 2.f, beast_lips_at(h, 0.7f));
    // A great cat's chin is as far ahead as its lip, a wolf's is not.
    float back = k->fang > 0.09f ? 0.020f : k->fang > 0.077f ? 0.026f : k->fang > 0.01f ? 0.050f : 0.018f;
    body_put(b, egg(beast_head_p(h, 0.f, front - 0.03f, beast_lips_at(h, 1.f) - 0.10f), v3(0.25f * l, 0.16f * l, 0.16f * l), turn), pressed(chin, pressing(m, h, back)), false);
    float half = (front - corner) * h->muzzle * 0.5f + 0.10f;
    body_put(b, egg(mid, v3(0.25f * l, half * l, 0.12f * l), turn), pressed(lips, pressing(m, h, 0.f)), false);
    // ---- the bone a horn grows from, under the skin: it swells round the root
    if (much > 0.f) for (size_t i = 0; i < horns.n; i++) {
        const BeastHorn *x = &AT(horns, i);
        V3 at = beast_head_p(h, x->root.c[2], x->root.c[0], x->root.c[1]), way = unit(beast_head_way(h, x->way.c[0], x->way.c[1], x->way.c[2]));
        float thick = x->thick * l * sqrtf(much);
        // A tusk comes out of a long sheath of skin.
        body_put(b, bar(sub(at, mul(way, 0.8f * thick)), add(at, mul(way, (k->snout.n ? 4.6f : 0.75f) * thick)), (x->coil != 0.f ? 1.10f : 1.42f) * thick, (x->coil != 0.f ? 0.96f : k->snout.n ? 1.16f : 1.08f) * thick), flesh_join((x->coil != 0.f ? 0.4f : 0.8f) * thick), x->root.c[2] > 1e-4f);
    }
    if (!eared) return;
    // ---- ears: a leaf, hollow toward where it opens
    b->part = part_of(PART_EAR);
    Axes3 ways = beast_ear_axes(h);
    Ear e = {beast_ear_root(h), ways.c[0], ways.c[2], beast_ear_long(h), ear_wide(h)};
    float thin = k->ear_thin > 0.f ? k->ear_thin : 1.f;
    body_put(b, path(m, leaf(m, k, &e, -0.10f, 0.985f, 1.f, 0.30f * thin, 0.55f * thin, 3.f), e.face, 0.02f * l, 0.012f * l), flesh_join(0.03f * l), true);
    if (k->ear_thin > 0.f) return;
    // A slender tip is whole.
    float top = 0.93f - 0.55f * mostf(0.35f - AT(k->ear_shape, k->ear_shape.n - 1).c[1], 0.f);
    // It begins as softly as the ear is long: further down it would cut a short one off at its root. Its two edges run together toward the root,
    // where the hollow comes out to the skin: no bowl with a lip.
    PathNodes hollow = leaf(m, k, &e, 0.14f, top, 0.82f, 0.9f, 0.36f, 2.4f);
    for (size_t i = 0; i < hollow.n; i++) {
        PathNode *n = &AT(hollow, i);
        float low = 1.f - ease(AT(k->ear_shape, i).c[0] / 0.42f);
        n->at = add(n->at, mul(e.face, 0.42f * e.wide * low));
        for (int c = 0; c < 4; c++) n->r[c] *= 1.f - 0.42f * low;
    }
    body_put(b, path(m, hollow, e.face, withinf(0.27f * beast_ear_long(h), 0.02f * l, 0.075f * l), 0.004f * l), flesh_take(0.020f * l), true);
}

// ---- how a shape of the face moves a place
static V3 about(V3 d, V3 axis, float a) {
    float s = sinf(a), c = cosf(a);
    return add(add(mul(d, c), mul(cross(axis, d), s)), mul(axis, dot(axis, d) * (1.f - c)));
}
static float round_ball(float r, float across, float v) { return sqrtf(mostf(sq(1.10f * r) - v * v - sq(across * 0.8f), 0.f)); }
/// False where it does not reach.
static bool blinks(const BeastHead *h, V3 at, V3 *out) {
    float r = beast_ball(h);
    V3 e = beast_at_eye(h, at);
    float w = h->of.lids.c[0] * r, over = h->of.lids.c[1] * r, under = h->of.lids.c[2] * r;
    float across = mostf(1.f - sq(e.c[0] / (w * 1.25f)), 0.f);
    if (across <= 0.f || e.c[2] < -0.3f * r) return false;
    // Its lids meet a little under the middle; the upper does most of it, round the ball.
    float meet = -under * 0.55f * across, edge = e.c[1] > meet ? over * powf(across, 0.8f) : -under * powf(across, 0.8f);
    float past = mostf(e.c[1] > meet ? e.c[1] - edge : edge - e.c[1], 0.f), share = ease(1.f - past / (0.85f * r)) * ease(across * 3.f), to = (meet - edge) * share;
    Axes3 ways = beast_eye_axes(h);
    // Over the ball, not through it.
    *out = add(mul(ways.c[1], to), mul(ways.c[2], mostf((round_ball(r, e.c[0], e.c[1] + to) - round_ball(r, e.c[0], e.c[1])) * share, -0.1f * r)));
    return true;
}
static V3 ears_back(const BeastHead *h, V3 q, float ear) {
    // Turned back and down about its root.
    Axes3 e = beast_ear_axes(h);
    V3 along = e.c[0], side = e.c[1], d = sub(q, beast_ear_root(h));
    float way = cross(side, along).c[1] > 0.f ? 1.f : -1.f;
    V3 to = about(about(d, along, 0.72f * ear), side, 0.78f * way * ear);
    // Drawn out of the head a little as it folds, or its back edge sinks into the skull.
    return add(sub(to, d), mul(along, 0.018f * h->long_ * ear));
}
static V3 snarls(const BeastHead *h, V3 q, float jaw, bool whole) {
    V3 s = beast_of_place(h, q);
    float t = s.c[1], u = s.c[2], m = beast_lips_at(h, mostf(t, beast_corner(h))), lift = whole ? 1.f : 0.25f;
    // The upper lip drawn up off the teeth, most over the fang; the nose drawn up and wrinkled.
    float over = u - m, lip = over > -0.006f && jaw < 0.45f ? ease((t - beast_corner(h)) / 0.15f) * ease(1.f - over / 0.075f) * ease(s.c[0] / 0.035f) : 0.f;
    float nosed = ease((t - 0.60f) / 0.25f) * ease((u + 0.03f) / 0.05f);
    // A few folds, no two alike, that run down from the bridge of the nose and ahead.
    float w = 64.f * (t + 0.55f * fabsf(s.c[0]) - 0.20f * u);
    float fold = (0.75f * sinf(w) + 0.35f * sinf(1.7f * w + 1.f)) * ease((t - 0.52f) / 0.08f) * ease((0.86f - t) / 0.08f) * ease((u - 0.0f) / 0.04f) * (whole ? 0.006f : 0.002f);
    V3 d = beast_head_way(h, 0.010f * lip * lift, -0.012f * nosed * lift, 0.052f * lip * lift + 0.010f * nosed * lift + fold);
    // The brows come down over the eye.
    V3 e = beast_at_eye(h, q);
    float r = beast_ball(h), brow = whole ? ease(1.f - sqrtf(sq(e.c[0] / (2.2f * r)) + sq((e.c[1] - 1.1f * r) / (1.1f * r)))) : 0.f;
    return mul(add(d, beast_head_way(h, -0.006f * brow, 0.004f * brow, -0.016f * brow)), h->long_);
}
V3 beast_moved(const BeastHead *h, const char *name, V3 p, const V3 *lid, float jaw, float ear) {
    V3 none = v3(0.f, 0.f, 0.f), q = left_of(p), d;
    if (!strcmp(name, "jaw_open")) return sub(opened(h, p, 0.52f * jaw), p);
    if (!strcmp(name, "blink") || !strcmp(name, "blink_l") || !strcmp(name, "blink_r")) {
        if ((!strcmp(name, "blink_l") && p.c[0] < 0.f) || (!strcmp(name, "blink_r") && p.c[0] > 0.f)) return none;
        if (!blinks(h, lid ? left_of(*lid) : q, &d)) return none;
    } else if (!strcmp(name, "ears_back")) {
        if (ear <= 0.f) return none;
        d = ears_back(h, q, ear);
    } else if (!strcmp(name, "snarl") || !strcmp(name, "sniff")) d = snarls(h, q, jaw, !strcmp(name, "snarl"));
    else return none;
    return p.c[0] < 0.f ? mirrored(d) : d;
}

#include <float.h>
#include <stdlib.h>
#include "act/act.h"

const char *const grip_KINDS[7] = {"power", "pistol", "hook", "pinch", "tripod", "ball", "flat"};
static bool finite_in(float x, float a, float b) { return x >= a && x <= b; }

// ---- what a thing is like
/// A place and how much of the surface it stands for.
typedef struct { V3 p; float w; } Bit;
LIST(Bit, Bits);
/// The three ways a cloud of points is spread, most first.
static void spread(Bits p, V3 *mid, V3 ways[3]) {
    float all = -0.f;
    for (size_t i = 0; i < p.n; i++) all += p.p[i].w;
    all = mostf(all, 1e-12f);
    V3 s = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < p.n; i++) s = add(s, mul(p.p[i].p, p.p[i].w));
    *mid = mul(s, 1.f / all);
    double m[3][3] = {{0.}}, v[3][3] = {{1., 0., 0.}, {0., 1., 0.}, {0., 0., 1.}};
    for (size_t i = 0; i < p.n; i++) { V3 d = sub(p.p[i].p, *mid); for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) m[r][c] += (double)(d.c[r] * d.c[c] * p.p[i].w / all); }
    // Jacobi's turns: three by three needs a handful.
    static const int PAIR[3][2] = {{0, 1}, {0, 2}, {1, 2}};
    for (int n = 0; n < 24; n++) for (int q = 0; q < 3; q++) {
        int i = PAIR[q][0], j = PAIR[q][1];
        if (fabs(m[i][j]) < 1e-18) continue;
        double t = 0.5 * atan2(2. * m[i][j], m[i][i] - m[j][j]), sn = sin(t), c = cos(t);
        for (int k = 0; k < 3; k++) { double a = m[k][i], b = m[k][j]; m[k][i] = c * a + sn * b; m[k][j] = c * b - sn * a; }
        for (int k = 0; k < 3; k++) { double a = m[i][k], b = m[j][k]; m[i][k] = c * a + sn * b; m[j][k] = c * b - sn * a; }
        for (int k = 0; k < 3; k++) { double a = v[k][i], b = v[k][j]; v[k][i] = c * a + sn * b; v[k][j] = c * b - sn * a; }
    }
    int o[3] = {0, 1, 2};
    for (int i = 1; i < 3; i++) for (int k = i; k > 0 && rank64(m[o[k]][o[k]]) > rank64(m[o[k - 1]][o[k - 1]]); k--) { int x = o[k]; o[k] = o[k - 1]; o[k - 1] = x; }
    for (int k = 0; k < 3; k++) ways[k] = unit(v3((float)v[0][o[k]], (float)v[1][o[k]], (float)v[2][o[k]]));
}
static bool handle_of(const Mesh *mesh, GripHandle *out) {
    const Layer *l = mesh_layer(mesh, "mark:held");
    if (!l || l->by != BY_POINT || l->data.kind != OF_F32) return false;
    Mem own, *m = &own;
    mem_open(m);
    Bits all = {0}, first = {0};
    for (size_t i = 0; i < mesh->at.n && i < l->data.f32.n; i++) { float v = l->data.f32.p[i]; if (v > 0.2f) PUSH(m, all, (Bit){mesh->at.p[i], mostf(1.f, v)}); if (v > 0.8f) PUSH(m, first, (Bit){mesh->at.p[i], 1.f}); }
    bool ok = all.n >= 8 && first.n;
    if (ok) {
        V3 mid, ways[3];
        spread(all, &mid, ways);
        float lo = FLT_MAX, hi = -FLT_MAX, a = FLT_MAX, b = -FLT_MAX, r = 0.f;
        for (size_t i = 0; i < all.n; i++) { float x = dot(sub(all.p[i].p, mid), ways[0]); lo = leastf(lo, x); hi = mostf(hi, x); }
        for (size_t i = 0; i < first.n; i++) { float x = dot(sub(first.p[i].p, mid), ways[0]); a = leastf(a, x); b = mostf(b, x); }
        float x = (a + b) / 2.f;
        for (size_t i = 0; i < all.n; i++) { V3 d = sub(all.p[i].p, mid); r = mostf(r, len(sub(d, mul(ways[0], dot(d, ways[0]))))); }
        *out = (GripHandle){add(mid, mul(ways[0], x)), ways[0], {lo - x, hi - x}, r};
    }
    mem_close(m);
    return ok;
}
/// There, if that is on it; else where the first hand goes. All of it on the handle.
V3 grip_place(const GripHandle *h, V3 near, float wide) {
    V3 d = sub(near, h->at);
    float x = dot(d, h->way), half = leastf(wide * 0.56f, (h->ends[1] - h->ends[0]) / 2.f);
    bool on = finite_in(x, h->ends[0] + half * 0.5f, h->ends[1] - half * 0.5f) && len(sub(d, mul(h->way, x))) < h->r * 2.f;
    return add(h->at, mul(h->way, withinf(on ? x : 0.f, h->ends[0] + half, mostf(h->ends[1] - half, h->ends[0] + half))));
}
static bool handle_has(const GripHandle *h, V3 p) {
    V3 d = sub(p, h->at);
    float x = dot(d, h->way);
    return finite_in(x, h->ends[0], h->ends[1]) && len(sub(d, mul(h->way, x))) < h->r * 1.15f;
}
bool grip_thing(Mem *m, const Mesh *mesh, GripThing *out) {
    Box3 b;
    if (!mesh_box(mesh, &b)) return false;
    GripThing o = {.lo = b.lo, .hi = b.hi};
    o.has_handle = handle_of(mesh, &o.handle);
    Mem own;
    mem_open(&own);
    Mesh t = mesh_triangulate(&own, mesh);
    o.wall = wall_new(m, &t);
    o.tree = bvh_new(m, mesh_tri3s(&own, t.at, t.corners), 1);
    for (size_t i = 0; i < t.at.n; i++) PUSH(m, o.dots, t.at.p[i]);
    mem_close(&own);
    *out = o;
    return true;
}
/// Whether a point is inside: what it first sees, most ways it looks, is a back.
static bool holds(const GripThing *t, V3 p) {
    static const V3 WAYS[3] = {{{0.36f, 0.48f, 0.8f}}, {{-0.8f, 0.36f, -0.48f}}, {{0.48f, -0.8f, 0.36f}}};
    int n = 0;
    for (int k = 0; k < 3; k++) {
        Hit h;
        if (!bvh_ray(&t->tree, p, WAYS[k], 1e4f, &h)) continue;
        const V3 *c = AT(t->tree.tris, h.tri).p;
        n += dot(cross(sub(c[1], c[0]), sub(c[2], c[0])), WAYS[k]) > 0.f;
    }
    return n > 1;
}
static D3 wide_of(V3 p) { return (D3){{(double)p.c[0], (double)p.c[1], (double)p.c[2]}}; }
static V3 narrow_of(D3 p) { return v3((float)p.c[0], (float)p.c[1], (float)p.c[2]); }
bool grip_far(const GripThing *t, V3 p, float most_, float *out) {
    for (int k = 0; k < 3; k++) if (p.c[k] < t->lo.c[k] - most_ || p.c[k] > t->hi.c[k] + most_) return false;
    double far;
    D3 at, way;
    if (!wall_look(&t->wall, wide_of(p), most_, &far, &at, &way)) return false;
    float d = (float)far;
    // Off the edge of a sliver the side is a matter of rounding: what is said to be deep is asked again.
    if (d < -0.0015f && !holds(t, p)) { *out = -d; return true; }
    // And so is what is said to be clear of it, where it could be in it: a fingertip went into a handle by such an edge.
    if (d > 0.0015f && t->wall.closed) {
        bool in = true;
        for (int k = 0; k < 3; k++) in &= p.c[k] > t->lo.c[k] && p.c[k] < t->hi.c[k];
        if (in && holds(t, p)) { *out = -d; return true; }
    }
    *out = d;
    return true;
}
static float far_or(const GripThing *t, V3 p, float most_, float other) { float d; return grip_far(t, p, most_, &d) ? d : other; }
static V3 nearest(const GripThing *t, V3 p) { double d; D3 at, way; return wall_look(&t->wall, wide_of(p), 1e3f, &d, &at, &way) ? narrow_of(at) : p; }
/// Points spread over what of its surface is so near a place, each with how much it stands for.
static Bits cloud(Mem *m, const GripThing *t, V3 at, float r) {
    typedef struct { Tri3 t; int deep; } Piece;
    LIST(Piece, Pieces);
    float fine = r / 7.f;
    Bits out = {0};
    Pieces todo = {0};
    // Of no size nothing is ever fine enough: each half is halved again, forty times over.
    if (!(r > 0.f)) return out;
    for (size_t i = 0; i < t->tree.tris.n; i++) PUSH(m, todo, (Piece){t->tree.tris.p[i], 0});
    while (todo.n) {
        Piece q = todo.p[--todo.n];
        const V3 *c = q.t.p;
        float off[3], l[3];
        for (int k = 0; k < 3; k++) { float a = leastf(leastf(c[0].c[k], c[1].c[k]), c[2].c[k]), b = mostf(mostf(c[0].c[k], c[1].c[k]), c[2].c[k]); off[k] = mostf(mostf(a - at.c[k], at.c[k] - b), 0.f); }
        if (off[0] * off[0] + off[1] * off[1] + off[2] * off[2] > r * r) continue;
        for (int i = 0; i < 3; i++) l[i] = len(sub(c[(i + 1) % 3], c[i]));
        int i = l[0] >= l[1] && l[0] >= l[2] ? 0 : l[1] >= l[2] ? 1 : 2;
        if (l[i] > fine && q.deep < 40 && out.n < 40000) {
            V3 a = c[i], b = c[(i + 1) % 3], d = c[(i + 2) % 3], mid = lerp(a, b, 0.5f);
            PUSH(m, todo, (Piece){{{a, mid, d}}, q.deep + 1});
            PUSH(m, todo, (Piece){{{mid, b, d}}, q.deep + 1});
            continue;
        }
        V3 s = mul(add(add(c[0], c[1]), c[2]), 1.f / 3.f);
        if (len(sub(s, at)) <= r && (!t->has_handle || handle_has(&t->handle, s))) PUSH(m, out, (Bit){s, len(cross(sub(c[1], c[0]), sub(c[2], c[0]))) / 2.f});
    }
    return out;
}
static int by_size(const void *a, const void *b) { int32_t x = rank(*(const float *)a), y = rank(*(const float *)b); return (x > y) - (x < y); }
/// How far points go each way along `w` from `at`, but for the last few.
static V2 extent(Mem *m, Bits p, V3 at, V3 w) {
    Floats d = {0};
    for (size_t i = 0; i < p.n; i++) PUSH(m, d, dot(sub(p.p[i].p, at), w));
    if (!d.n) return (V2){{0.f, 0.f}};
    qsort(d.p, d.n, sizeof *d.p, by_size);
    return (V2){{d.p[d.n / 80], d.p[d.n - 1 - d.n / 80]}};
}
static float broad(Mem *m, Bits p, V3 at, V3 w) { V2 e = extent(m, p, at, w); return e.c[1] - e.c[0]; }
static GripShape shaped(Mem *m, const GripThing *t, V3 near, float k, const V3 *told) {
    if (!told && t->has_handle) told = &t->handle.way;
    V3 size = mul(sub(t->hi, t->lo), 0.5f), at = near, mid, ways[3];
    bool whole_ = len(size) < 0.115f * k;
    float round_ = 0.052f * k, d;
    Bits own;
    if (whole_) {
        at = grip_middle(t);
        own = cloud(m, t, at, len(size) * 1.05f);
    } else {
        // A place beside it is taken for the nearest of it.
        if (!grip_far(t, at, 0.6f * k, &d) || d > round_ * 0.6f || d < -round_) at = nearest(t, at);
        own = cloud(m, t, at, round_ * 1.4f);
        static const float R[4] = {1.4f, 1.2f, 1.f, 1.f};
        for (int i = 0; i < 4; i++) {
            Bits next = cloud(m, t, at, round_ * R[i]);
            if (next.n < 8) break;
            own = next;
            spread(own, &mid, ways);
            // To the middle of it there, but not along it.
            V3 e = sub(mid, at), along = told ? unit(*told) : ways[0];
            at = add(at, sub(e, mul(along, dot(e, along))));
        }
    }
    spread(own, &mid, ways);
    if (told) {
        V3 a = unit(*told), b = v3(0.f, 0.f, 0.f);
        for (int i = 0; i < 3; i++) { V3 w = sub(ways[i], mul(a, dot(ways[i], a))); if (!i || rank(len(w)) >= rank(len(b))) b = w; }
        ways[0] = a;
        ways[1] = unit(b);
        ways[2] = unit(cross(a, unit(b)));
        if (broad(m, own, at, ways[1]) < broad(m, own, at, ways[2])) { V3 w = ways[1]; ways[1] = ways[2]; ways[2] = mul(w, -1.f); }
    } else if (whole_) {
        // Round things have no ways of their own: the longest first.
        float w[3];
        for (int i = 0; i < 3; i++) w[i] = broad(m, own, at, ways[i]);
        for (int i = 1; i < 3; i++) for (int q = i; q > 0 && rank(w[q]) > rank(w[q - 1]); q--) { float x = w[q]; w[q] = w[q - 1]; w[q - 1] = x; V3 y = ways[q]; ways[q] = ways[q - 1]; ways[q - 1] = y; }
    }
    GripShape o = {.whole = whole_};
    V2 ends[3];
    for (int i = 0; i < 3; i++) { ends[i] = extent(m, own, at, ways[i]); o.half[i] = mostf((ends[i].c[1] - ends[i].c[0]) / 2.f, 1e-4f); o.ways[i] = ways[i]; }
    // The middle of its breadth and its depth, not of its points.
    for (int i = whole_ ? 0 : 1; i < 3; i++) at = add(at, mul(ways[i], (ends[i].c[0] + ends[i].c[1]) / 2.f));
    // Only the skin of something large was seen: it goes on inside, past any hand.
    for (int i = 0; i < 2 && !whole_; i++) {
        V3 q = add(at, mul(ways[2], (i ? -1.f : 1.f) * (o.half[2] + 0.03f * k)));
        if ((!grip_far(t, q, 0.01f * k, &d) || d < 0.f) && grip_far(t, q, 1.f, &d) && d < 0.f) { o.half[2] = mostf(o.half[2], 0.1f * k); break; }
    }
    // To its very ends: a blade of a few points by a finely wound handle is long all the same.
    float lo = FLT_MAX, hi = -FLT_MAX;
    for (size_t i = 0; i < t->dots.n; i++) { float x = dot(sub(t->dots.p[i], at), ways[0]); lo = leastf(lo, x); hi = mostf(hi, x); }
    o.at = at;
    o.long_ = (hi - lo) / 2.f;
    o.ends[0] = -lo;
    o.ends[1] = hi;
    return o;
}
GripShape grip_shape(Mem *mem, const GripThing *t, V3 near, float k, const V3 *told) {
    (void)mem;
    Mem own;
    mem_open(&own);
    GripShape o = shaped(&own, t, near, k, told);
    mem_close(&own);
    return o;
}
GripShape grip_shape_moved(const GripShape *s, const Trs *by) {
    GripShape o = *s;
    o.at = trs_point(by, s->at);
    for (int i = 0; i < 3; i++) o.ways[i] = quat_turn(by->r, s->ways[i]);
    return o;
}
/// How such a thing is held.
GripKind grip_suits(const GripShape *s, float k) {
    float a = s->half[0] / k, b = s->half[1] / k, c = s->half[2] / k;
    if (s->whole && a < 0.017f) return GRIP_PINCH;
    if (s->whole && c > 0.7f * a) return a < 0.028f ? GRIP_TRIPOD : a < 0.075f ? GRIP_BALL : GRIP_FLAT;
    // A sheet or a plate, by its edge.
    if ((c < 0.014f && b > 0.02f) || (c < 0.034f && b > 2.2f * c)) return GRIP_PINCH;
    if (b < 0.0065f && s->long_ / k < 0.12f) return GRIP_TRIPOD;
    if (mostf(b, c) < 0.048f) return GRIP_POWER;
    if (c < 0.032f) return GRIP_PINCH;
    if (c < 0.046f && s->whole) return GRIP_BALL;
    return GRIP_FLAT;
}

// ---- how it lies in the hand
/// How deep skin gives where it presses.
#define GIVES 0.0008f
/// Whether what is pinched is broad: a plate, a book, held by all the fingers' length.
static bool slab(const GripShape *s, float k) { return s->half[1] > 0.02f * k; }
static bool wraps(GripKind k) { return k == GRIP_POWER || k == GRIP_PISTOL || k == GRIP_HOOK; }
/// What of a hand is seen of the thing: `back` from the hand's space to the thing's.
typedef struct { Mem *m; const Hand *h; const GripThing *t; Trs back; } Gripped;
static bool sees(const Gripped *s, V3 p, float most_, float *out) { return grip_far(s->t, trs_point(&s->back, p), most_, out); }
static float sees_or(const Gripped *s, V3 p, float most_, float other) { float d; return sees(s, p, most_, &d) ? d : other; }
static float side_or(const Side *s, V3 p, float most_, float other) { float d; return side_far(s, p, most_, &d) ? d : other; }
/// How near the nearest of some points is. `more`: another hand's skin, or NULL.
static float least_of(const Gripped *s, Ids of, const HandMoves *m, const Side *more) {
    float most_ = 0.03f * s->h->k, o = most_;
    for (size_t i = 0; i < of.n; i++) {
        V3 p = fingers_point(s->h, of.p[i], m);
        float a = sees_or(s, p, most_, most_);
        if (more) a = leastf(a, side_or(more, p, most_, most_));
        o = leastf(o, a);
    }
    return o;
}
static Gripped seen_from(Mem *m, const Hand *h, const GripThing *t, const Trs *held) { return (Gripped){m, h, t, trs_from(&TRS_HERE, held)}; }
/// A digit's skin, from its bone `from` on.
static Ids skin_of(Mem *m, const Finger *f, size_t from) { Ids o = {0}; for (size_t k = from; k < 3; k++) for (size_t i = 0; i < f->skin[k].n; i++) PUSH(m, o, f->skin[k].p[i]); return o; }
static Ids every(Mem *m, Ids all, size_t step) { Ids o = {0}; for (size_t i = 0; i < all.n; i += step) PUSH(m, o, all.p[i]); return o; }

/// The way a handle lies across the palm, from the little finger to the first.
static V3 across(const Hand *h, float r) {
    float tilt = to_radians(withinf(24.f - 420.f * r / h->k, 8.f, 22.f));
    return add(mul(h->thumb, cosf(tilt)), mul(h->ahead, sinf(tilt)));
}
static float back_at(const Hand *h, const GripThing *t, const Trs *held, float x) {
    // How far the palm's skin is from it when it is `x` out.
    float o = 1.f;
    for (size_t i = 0; i < h->inside.n; i++) { V3 p = sub(sub(AT(h->skin, h->inside.p[i]).p, held->t), mul(h->palm, x)); o = leastf(o, far_or(t, quat_turn(quat_inv(held->r), p), 0.06f * h->k, 1.f)); }
    return o;
}
/// The thing brought out of the palm, or down on it, until they just touch.
/// `thin`: by the first of it that skin meets on its way in, for one whose wall is thinner than a step: a pole left out under its leather is a tube
/// of a millimetre and less, and went through the palm.
static Trs press(const Hand *h, const GripThing *t, Trs held, GripKind kind, bool thin) {
    if (!h->inside.n) return held;
    float reach = 0.16f * h->k, step = 0.004f * h->k, x = reach;
    // From well out, in until it touches.
    while (x > -reach && back_at(h, t, &held, x) > -GIVES) x -= step;
    float lo = x, hi = x + step;
    for (int i = 0; i < 8; i++) { float m = (lo + hi) / 2.f; if (back_at(h, t, &held, m) > -GIVES) hi = m; else lo = m; }
    if (thin) {
        const Quat back = quat_inv(held.r);
        const V3 in = quat_turn(back, h->palm);
        for (size_t i = 0; i < h->inside.n; i++) {
            Hit hit;
            if (!bvh_ray(&t->tree, quat_turn(back, sub(sub(AT(h->skin, h->inside.p[i]).p, held.t), mul(h->palm, reach))), in, reach * 2.f, &hit)) continue;
            const V3 *c = AT(t->tree.tris, hit.tri).p;
            if (dot(cross(sub(c[1], c[0]), sub(c[2], c[0])), in) < 0.f) hi = mostf(hi, reach - hit.t - GIVES);
        }
    }
    // A hook hangs on the fingers, a little off the palm.
    held.t = add(held.t, mul(h->palm, hi + (kind == GRIP_HOOK ? 0.004f * h->k : 0.f)));
    return held;
}
/// The open thumb put out of the way of a handle that comes into the palm, and of its own way round it.
typedef struct { const Hand *h; const GripThing *t; const Trs *held; const Digits *open, *shut; Ids few; float need; } Aside;
static float aside_gap(const Aside *s, const Digits *d, float out) {
    HandMoves m = fingers_moves(s->h, d);
    Trs at = *s->held, back;
    at.t = add(at.t, mul(s->h->palm, out));
    back = trs_from(&TRS_HERE, &at);
    float o = s->need, x;
    for (size_t i = 0; i < s->few.n; i++) if (grip_far(s->t, trs_point(&back, fingers_point(s->h, s->few.p[i], &m)), s->need * 2.f, &x)) o = leastf(o, x);
    return o;
}
/// How near it comes to the thing on its way in, and then as it closes.
static float aside_near(const Aside *s, const float own[5]) {
    static const float OUT[5] = {0.f, 0.01f, 0.02f, 0.035f, 0.055f}, SHUT[2] = {0.3f, 0.6f};
    Digits d = *s->open;
    copy(d.c[0], own, sizeof d.c[0]);
    float way = s->need, in = s->need;
    for (int i = 0; i < 5; i++) way = leastf(way, aside_gap(s, &d, OUT[i] * s->h->k));
    for (int i = 0; i < 2; i++) { Digits q = fingers_mix(&d, s->shut, SHUT[i]); in = leastf(in, aside_gap(s, &q, 0.f)); }
    return leastf(way, in);
}
static void aside(Mem *m, const Hand *h, const GripThing *t, const Trs *held, Digits *open, const Digits *shut) {
    if (!h->digits[0].is) return;
    Ids all = skin_of(m, &h->digits[0], 1);
    if (!all.n) return;
    Aside s = {h, t, held, open, shut, every(m, all, all.n / 48 + 1), 0.004f * h->k};
    static const float A[5] = {40.f, 25.f, 10.f, -5.f, -12.f}, B[4] = {-27.f, -18.f, -9.f, 0.f};
    float was[5], own[5], best;
    copy(was, open->c[0], sizeof was);
    copy(own, was, sizeof own);
    best = aside_near(&s, was);
    for (int a = 0; a < 5; a++) for (int b = 0; b < 4 && !(best >= s.need); b++) {
        float d[5] = {A[a], B[b], was[2], was[3], was[4]}, n = aside_near(&s, d);
        if (n > best + 1e-5f) { best = n; copy(own, d, sizeof own); }
    }
    copy(open->c[0], own, sizeof own);
}
/// The thing turned so that these of its ways go to those of the hand, by as little as does it. `two`: NULL, or where its thin way goes.
static Trs led_to(const GripShape *s, const GripAsk *ask, V3 one, const V3 *two, V3 at) {
    V3 a = quat_turn(ask->now.r, s->ways[0]);
    // The long end of a sword or a hammer goes out by the thumb; what has two ends alike, as it is told.
    float back = s->ends[0], on = s->ends[1];
    bool other = fabsf(on - back) > 0.25f * (on + back) ? back > on : ask->has_up && dot(ask->up, s->ways[0]) < 0.f;
    if (ask->has_ahead) other = false;                                       // told whole: its axis goes out by the thumb
    if (other != ask->flip) one = mul(one, -1.f);
    Quat q = quat_mul(quat_between(a, one), ask->now.r);
    if (two) {
        // What is flat lies flat: its broad side as told, either way up, whichever is nearer.
        V3 w = quat_turn(q, s->ways[2]), to = unit(sub(*two, mul(one, dot(*two, one))));
        if (dot(w, to) < 0.f) to = mul(to, -1.f);
        q = quat_mul(quat_axis(one, atan2f(dot(cross(w, to), one), dot(w, to))), q);
    }
    q = quat_norm(q);
    return (Trs){sub(at, quat_turn(q, s->at)), q, v3(1.f, 1.f, 1.f)};
}
/// How the thing lies in the hand before it is pressed there, and how the hand is open for it.
static Trs lie(Mem *mem, const Hand *h, const GripThing *t, const GripShape *s, GripKind kind, const GripAsk *ask, Digits *open) {
    float k = h->k, r = (s->half[1] + s->half[2]) / 2.f, w = clamp01f((r / k - 0.008f) / 0.05f);
    Digits d;
    switch (kind) {
    case GRIP_POWER: case GRIP_HOOK: case GRIP_PISTOL:
        d = (Digits){{{34.f + 10.f * w, -8.f - 8.f * w, 10.f, 0.f, 0.f}, {22.f - 14.f * w, 0.f, 26.f - 14.f * w, 12.f, 0.f}, {22.f - 14.f * w, 0.f, 26.f - 14.f * w, 12.f, 0.f}, {22.f - 14.f * w, 0.f, 28.f - 14.f * w, 12.f, 0.f}, {24.f - 14.f * w, -2.f, 30.f - 14.f * w, 14.f, 0.f}}};
        break;
    case GRIP_BALL:
        d = (Digits){{{46.f, -14.f, 20.f, 0.f, 0.f}, {8.f - 14.f * w, 6.f + 8.f * w, 14.f, 8.f, 0.f}, {8.f - 14.f * w, 0.f, 14.f, 8.f, 0.f}, {8.f - 14.f * w, 3.f + 6.f * w, 14.f, 8.f, 0.f}, {8.f - 14.f * w, 8.f + 12.f * w, 16.f, 8.f, 0.f}}};
        break;
    case GRIP_PINCH:
        // Something broad lies along the fingers, the thumb over it.
        if (slab(s, k)) d = (Digits){{{36.f, -4.f, 12.f, 6.f, 6.f}, {54.f, 0.f, 30.f, 12.f, 0.f}, {56.f, 0.f, 31.f, 12.f, 0.f}, {57.f, 0.f, 32.f, 12.f, 0.f}, {57.f, 0.f, 34.f, 12.f, 0.f}}};
        // The tips where the thumb's own can be, further apart for something thick.
        else { float q = leastf(s->half[2] / k / 0.02f, 2.f); d = (Digits){{{40.f, -6.f, 16.f, 4.f, 4.f}, {58.f - 14.f * q, 0.f, 62.f - 10.f * q, 28.f, 0.f}, {62.f - 14.f * q, 0.f, 66.f - 10.f * q, 30.f, 0.f}, {70.f, 0.f, 80.f, 36.f, 0.f}, {74.f, 0.f, 84.f, 38.f, 0.f}}}; }
        break;
    case GRIP_TRIPOD:
        d = (Digits){{{40.f, -6.f, 16.f, 4.f, 4.f}, {66.f, 0.f, 56.f, 18.f, 0.f}, {73.f, 0.f, 63.f, 24.f, 0.f}, {78.f, 0.f, 84.f, 40.f, 0.f}, {80.f, 0.f, 88.f, 42.f, 0.f}}};
        break;
    case GRIP_FLAT: default: {
        static const float WIDE[4] = {5.f, 0.f, 4.f, 9.f}, THUMB[5] = {4.f, -8.f, 0.f, -2.f, -4.f};
        d = (Digits){0};
        fingers_ready("flat", &d);
        for (int i = 0; i < 4; i++) { d.c[i + 1][0] = -14.f; d.c[i + 1][1] = WIDE[i]; }
        copy(d.c[0], THUMB, sizeof THUMB);
    }
    }
    fingers_held_in(&d);
    *open = d;
    Trs now = ask->now;
    if (!ask->seat) return now;
    const V3 *flat = s->half[1] > s->half[2] * 1.3f ? &h->palm : NULL;
    if (wraps(kind)) return led_to(s, ask, across(h, r), flat, add(mul(h->ahead, h->long_ * (kind == GRIP_HOOK ? 1.06f : 0.80f + 0.10f * w)), mul(h->palm, r)));
    if (kind == GRIP_BALL) {
        V3 at = add(add(mul(h->ahead, h->long_ * 0.92f), mul(h->thumb, 0.06f * h->long_)), mul(h->palm, r));
        // Round things are held as they come; a can across, a box flat.
        Quat q = s->half[0] > 1.15f * s->half[2] ? led_to(s, ask, across(h, r), flat, at).r : now.r;
        return (Trs){sub(at, quat_turn(q, s->at)), q, v3(1.f, 1.f, 1.f)};
    }
    if (kind == GRIP_FLAT) {
        // The side of it that is toward the palm as they are, or the place it is told.
        float x;
        double far;
        D3 at, way;
        V3 from = grip_far(t, ask->at, 0.02f * k, &x) ? ask->at : add(grip_middle(t), quat_turn(quat_inv(now.r), mul(h->palm, -2.f * len(sub(t->hi, t->lo)))));
        V3 c = from, n = h->palm;
        if (wall_look(&t->wall, wide_of(from), 1e4f, &far, &at, &way)) { c = narrow_of(at); n = narrow_of(way); }
        Quat q = quat_norm(quat_mul(quat_between(quat_turn(now.r, n), mul(h->palm, -1.f)), now.r));
        return (Trs){sub(add(mul(h->ahead, h->long_ * 0.7f), mul(h->palm, 0.02f * k)), quat_turn(q, c)), q, v3(1.f, 1.f, 1.f)};
    }
    // It lies on the pad of the first finger: bent as it is, that is where it is.
    float thin = s->half[2];
    HandMoves m = fingers_moves(h, &d);
    V3 tip, feels, tip2, feels2;
    bool two = fingers_tip(h, 2, &m, &tip2, &feels2);
    if (!fingers_tip(h, 1, &m, &tip, &feels)) {
        if (!two) return led_to(s, ask, across(h, r), NULL, add(mul(h->ahead, h->long_), mul(h->palm, 0.03f * k)));
        tip = tip2;
        feels = feels2;
    }
    // Up over the first knuckle for a pen; a plate lies across the fingers.
    bool pen = kind == GRIP_TRIPOD;
    V3 along = pen ? unit(add(mul(h->thumb, 0.6f), add(mul(h->ahead, 0.3f), mul(h->palm, -0.5f)))) : h->thumb, one = unit(sub(along, mul(feels, dot(along, feels))));
    V3 at = add(two ? lerp(tip, tip2, slab(s, k) ? 0.9f : 0.4f) : tip, mul(feels, thin));
    Trs held = led_to(s, ask, one, pen ? NULL : &feels, at);
    // By its point, with the most of it up.
    if (pen) { V3 mid = grip_middle(t); float low = leastf(leastf(s->ends[0], s->ends[1]), 0.032f * k); if ((ask->at.c[0] == mid.c[0] && ask->at.c[1] == mid.c[1] && ask->at.c[2] == mid.c[2]) || s->whole) held.t = add(held.t, mul(one, s->long_ - low)); }
    if (slab(s, k)) {
        // Its edge in as far as the fingers' middle joints, or as it is told.
        const Finger *f = h->digits[2].is ? &h->digits[2] : h->digits[1].is ? &h->digits[1] : NULL;
        V3 w_ = quat_turn(held.r, s->ways[1]), on = f ? quat_turn(SPOT(m.c, 2 * 3 + f->joints.n).r, unit(sub(AT(f->at, f->at.n - 1), AT(f->at, f->at.n - 2)))) : h->ahead;
        held.t = add(held.t, mul(dot(w_, on) > 0.f ? w_ : mul(w_, -1.f), mostf(s->half[1] - 0.030f * k, 0.f)));
    }
    // Out until those that hold it just touch it, and its edge is clear of the palm.
    Ids ends = {0};
    for (int i = 1; i < (slab(s, k) ? 5 : 3); i++) { const Finger *f = &h->digits[i]; if (f->is) for (size_t q = 0; q < SPOT(f->skin, f->joints.n - 1).n; q++) PUSH(mem, ends, f->skin[f->joints.n - 1].p[q]); }
    for (int i = 0; i < 6; i++) {
        Gripped see = seen_from(mem, h, t, &held);
        float x = least_of(&see, ends, &m, NULL);
        if (fabsf(x) < 2e-4f) break;
        held.t = add(held.t, mul(feels, x < 0.f ? -x + 1e-4f : -x * 0.8f));
    }
    if (slab(s, k)) {
        Ids all = {0};
        for (size_t i = 0; i < h->skin.n; i++) { size_t q = fingers_most(&h->skin.p[i]); if (q < 1 || q > 3) PUSH(mem, all, (uint32_t)i); }
        V3 w_ = quat_turn(held.r, s->ways[1]), out = dot(w_, sub(trs_point(&held, s->at), mul(h->ahead, h->long_ * 0.8f))) > 0.f ? w_ : mul(w_, -1.f);
        for (int i = 0; i < 30; i++) {
            Gripped see = seen_from(mem, h, t, &held);
            if (least_of(&see, all, &m, NULL) > -GIVES * 2.f) break;
            held.t = add(held.t, add(mul(out, 0.002f * k), mul(feels, 0.0004f * k)));
        }
    }
    return held;
}

// ---- fingers that close
/// How far a finger is spread for it to bend side by side with the middle one.
static V3 flat_of(const Hand *h, const Finger *f) { V3 v = sub(AT(f->at, f->at.n - 1), AT(f->at, 0)); return unit(sub(v, mul(h->palm, dot(v, h->palm)))); }
static float parallel(const Hand *h, int i) {
    if (!h->digits[i].is || !h->digits[2].is) return 0.f;
    V3 a = flat_of(h, &h->digits[i]), b = flat_of(h, &h->digits[2]), out = i < 2 ? h->thumb : mul(h->thumb, -1.f);
    float now = asinf(withinf(dot(a, out), -1.f, 1.f)) - asinf(withinf(dot(b, out), -1.f, 1.f));
    return withinf(to_degrees(-now), fingers_LEAST.c[i][1], fingers_MOST.c[i][1]);
}
/// One finger, or several that go as one. Which of a finger's numbers bends each of its joints:
static const int OF[3] = {0, 2, 3};
typedef struct { const Gripped *seen; const Side *palm, *more; int of[4], many, i; size_t n; Ids skin[3]; float lies[3]; } Bend;
static void bend_set(const Bend *b, Digits *d, int k, float x) { for (int q = 0; q < b->many; q++) d->c[b->of[q]][k] = x; }
/// What of it a bend of joint `k` moves, and how near that is to anything it may not go into.
static void bend_near(const Bend *b, const Digits *d, size_t from, float out[3]) {
    const Hand *h = b->seen->h;
    HandMoves m = fingers_moves(h, d);
    for (size_t k = 0; k < 3; k++) {
        float a = 1.f;
        if (k >= from && k < b->n) {
            a = least_of(b->seen, b->skin[k], &m, b->more);
            float most_ = 0.03f * h->k;
            if (k) for (size_t i = 0; i < b->skin[k].n; i++) a = leastf(a, side_or(b->palm, fingers_point(h, b->skin[k].p[i], &m), most_, most_));
        }
        out[k] = a + b->lies[k];
    }
}
static bool clear_by(const float x[3], float by) { return x[0] > by && x[1] > by && x[2] > by; }
static void bent(const Gripped *seen, const int *of, int many, Digits *d, GripKind kind, const Side *palm, const Side *more) {
    const Hand *h = seen->h;
    if (!many) return;
    Bend b = {.seen = seen, .palm = palm, .more = more, .many = many, .i = of[0]};
    int i = of[0];
    copy(b.of, of, (size_t)many * sizeof *of);
    if (!h->digits[i].is) return;
    size_t n = b.n = h->digits[i].joints.n;
    for (size_t k = 0; k < n && k < 3; k++) for (int q = 0; q < many; q++) { const Finger *f = &h->digits[of[q]]; if (f->is) for (size_t v = 0; v < f->skin[k].n; v++) PUSH(seen->m, b.skin[k], f->skin[k].p[v]); }
    // How fast each bends against the others.
    static const float RATES[4][3] = {{0.35f, 1.2f, 0.8f}, {1.f, 0.7f, 0.5f}, {0.9f, 1.f, 0.7f}, {1.f, 1.15f, 0.7f}};
    const float *rate = RATES[kind == GRIP_HOOK ? 0 : kind == GRIP_FLAT ? 1 : kind == GRIP_BALL ? 2 : 3];
    float was[3], open[3], got[3], step = 4.f, *own = d->c[i];
    const float *low = fingers_LEAST.c[i];
    bend_near(&b, d, 0, was);
    // Skin by the knuckle that lies in it a little however the finger goes, where it lies in the palm, is let be.
    Digits o = *d;
    for (size_t k = 0; k < n; k++) bend_set(&b, &o, OF[k], low[OF[k]]);
    bend_near(&b, &o, 0, open);
    for (int k = 0; k < 3; k++) b.lies[k] = open[k] < -GIVES && was[k] < -GIVES ? -mostf(was[k], -0.003f * h->k) : 0.f;
    // In it already: open until it is out.
    bend_near(&b, d, 0, got);
    if (got[0] < -GIVES || got[1] < -GIVES || got[2] < -GIVES) for (int q = 0; q < 24; q++) {
        for (size_t k = 0; k < n; k++) bend_set(&b, d, OF[k], mostf(own[OF[k]] - step * rate[k], low[OF[k]]));
        bend_near(&b, d, 0, got);
        bool end = true;
        for (size_t k = 0; k < n; k++) end &= own[OF[k]] <= low[OF[k]];
        if (clear_by(got, -GIVES) || end) break;
    }
    size_t free_ = 0;
    for (int tries = 0; free_ < n && tries < 90; tries++) {
        Digits next = *d, at = *d;
        bool moved = false;
        for (size_t k = free_; k < n; k++) {
            float x = leastf(own[OF[k]] + step * rate[k], kind == GRIP_HOOK && k == 0 ? 48.f : fingers_MOST.c[i][OF[k]]);
            moved |= x > own[OF[k]] + 1e-3f;
            bend_set(&b, &next, OF[k], x);
        }
        if (!moved) break;
        float first[3], q[3];
        bend_near(&b, &next, free_, first);
        if (clear_by(first, -GIVES)) { *d = next; continue; }
        // Back to where it just touches, by halves.
        float lo = 0.f, hi = 1.f;
        for (int t = 0; t < 7; t++) {
            float x = t < 6 ? (lo + hi) / 2.f : lo;
            at = *d;
            for (size_t k = free_; k < n; k++) bend_set(&b, &at, OF[k], own[OF[k]] + (next.c[i][OF[k]] - own[OF[k]]) * x);
            if (t == 6) break;
            bend_near(&b, &at, free_, q);
            if (clear_by(q, -GIVES)) lo = x; else { hi = x; copy(first, q, sizeof first); }
        }
        *d = at;
        // The bone nearest the knuckle that met it stays, with all before it; what is beyond goes on.
        size_t met = n - 1;
        for (size_t k = free_; k < n; k++) if (first[k] <= -GIVES) { met = k; break; }
        free_ = met + 1;
    }
    // A tip bends with the joint before it: no more than two thirds of it and a little, no less than a third.
    if (n == 3 && kind != GRIP_FLAT) {
        float pip = own[2], want = withinf(own[3], leastf(pip * 0.3f, 40.f), pip * 0.75f + 18.f);
        if (want < own[3]) bend_set(&b, d, 3, want);
        else { o = *d; bend_set(&b, &o, 3, want); bend_near(&b, &o, 0, got); if (clear_by(got, -GIVES * 2.f)) *d = o; }
    }
}

// ---- the thumb
typedef struct { const Gripped *seen; GripKind kind; const Digits *d; const Side *fingers, *other; Ids skin, pad; V3 goal, looks; float pull; } Thumb;
static void thumb_cost(const Thumb *t, const float x[5], bool led, Floats *out) {
    const Hand *h = t->seen->h;
    Mem *mem = t->seen->m;
    float k = h->k, most_ = 0.05f * k, near = most_, lies = 0.f, d;
    out->n = 0;
    Digits q = *t->d;
    copy(q.c[0], x, sizeof q.c[0]);
    HandMoves m = fingers_moves(h, &q);
    for (size_t i = 0; i < t->skin.n; i++) {
        V3 p = fingers_point(h, t->skin.p[i], &m);
        float a = sees_or(t->seen, p, most_, most_), b = side_or(t->fingers, p, 0.012f * k, most_);
        if (t->other && side_far(t->other, p, 0.012f * k, &d)) b = leastf(b, d);
        // In something: metres times much.
        PUSH(mem, *out, mostf(-leastf(a, b) - GIVES, 0.f) * 900.f / k);
    }
    V3 mid = v3(0.f, 0.f, 0.f), at, feels;
    for (size_t i = 0; i < t->pad.n; i++) {
        V3 p = fingers_point(h, t->pad.p[i], &m);
        mid = add(mid, p);
        d = leastf(sees_or(t->seen, p, most_, most_), side_or(t->fingers, p, most_, most_));
        near = leastf(near, d);
        lies += withinf(d, 0.f, 0.012f * k);
    }
    float many = (float)(t->pad.n ? t->pad.n : 1), pull = led ? 1.5f : t->pull;
    mid = mul(mid, 1.f / many);
    // First led to where it goes, then closed.
    PUSH(mem, *out, led ? 0.f : (mostf(near, -0.002f) + GIVES) * 420.f / k);
    // It lies on what it holds with its whole pad, not with one point of it.
    PUSH(mem, *out, led || t->kind != GRIP_POWER ? 0.f : lies / many * 260.f / k);
    V3 off = sub(mid, t->goal);
    for (int c = 0; c < 3; c++) PUSH(mem, *out, off.c[c] * 60.f * pull / k);
    if (fingers_tip(h, 0, &m, &at, &feels)) PUSH(mem, *out, (1.f - dot(feels, t->looks)) * 1.1f * pull);
    // As easily as a thumb goes. One that presses is bent at its end; bent back there it only points.
    static const float EASY[5] = {46.f, 30.f, 34.f, 34.f, 24.f}, FROM[2][5] = {{30.f, 4.f, 14.f, 14.f, 16.f}, {34.f, 8.f, 18.f, 22.f, 32.f}};
    for (int c = 0; c < 5; c++) {
        PUSH(mem, *out, (x[c] - FROM[t->kind == GRIP_POWER][c]) / EASY[c] * 0.32f);
        PUSH(mem, *out, mostf(fingers_LEAST.c[0][c] - x[c], 0.f) * 0.6f);
        PUSH(mem, *out, mostf(x[c] - fingers_MOST.c[0][c], 0.f) * 0.6f);
        if (c > 2) PUSH(mem, *out, t->kind == GRIP_POWER ? mostf(12.f - x[c], 0.f) * 0.12f : 0.f);
    }
}
void grip_solve(double a[5][6], double out[5]) {
    for (int i = 0; i < 5; i++) {
        int p = i;
        for (int r = i + 1; r < 5; r++) if (rank64(fabs(a[r][i])) >= rank64(fabs(a[p][i]))) p = r;
        for (int c = 0; c < 6; c++) { double x = a[i][c]; a[i][c] = a[p][c]; a[p][c] = x; }
        if (fabs(a[i][i]) < 1e-14) continue;
        for (int r = 0; r < 5; r++) {
            if (r == i) continue;
            double k = a[r][i] / a[i][i];
            for (int c = i; c < 6; c++) a[r][c] -= k * a[i][c];
        }
    }
    for (int i = 0; i < 5; i++) out[i] = fabs(a[i][i]) < 1e-14 ? 0. : a[i][5] / a[i][i];
}
static float squares(Floats v) { float s = -0.f; for (size_t i = 0; i < v.n; i++) s += v.p[i] * v.p[i]; return s; }
/// Five numbers of a thumb brought to where what it costs, squared, is least.
static float thumb_led(const Thumb *t, float x[5], bool led) {
    Mem *m = t->seen->m;
    Floats e = {0}, e1 = {0}, j[5] = {{0}, {0}, {0}, {0}, {0}};
    thumb_cost(t, x, led, &e);
    float now = squares(e), damp = 0.02f, y[5];
    for (int n = 0; n < 12; n++) {
        for (int c = 0; c < 5; c++) {
            copy(y, x, sizeof y);
            y[c] += 1.5f;
            thumb_cost(t, y, led, &e1);
            SIZED(m, j[c], e.n);
            for (size_t i = 0; i < e.n; i++) j[c].p[i] = (AT(e1, i) - e.p[i]) / 1.5f;
        }
        double a[5][6];
        for (int r = 0; r < 5; r++) {
            for (int c = 0; c < 5; c++) { double s = -0.; for (size_t i = 0; i < e.n; i++) s += (double)(j[r].p[i] * j[c].p[i]); a[r][c] = s; }
            double s = -0.;
            for (size_t i = 0; i < e.n; i++) s += (double)(j[r].p[i] * e.p[i]);
            a[r][5] = -s;
        }
        bool better = false;
        for (int q = 0; q < 5; q++) {
            double b[5][6], step[5];
            memcpy(b, a, sizeof b);
            for (int r = 0; r < 5; r++) b[r][r] += (double)damp * (b[r][r] + 1e-4);
            grip_solve(b, step);
            for (int c = 0; c < 5; c++) y[c] = withinf(x[c] + withinf((float)step[c], -18.f, 18.f), fingers_LEAST.c[0][c] - 4.f, fingers_MOST.c[0][c] + 4.f);
            thumb_cost(t, y, led, &e1);
            float s = squares(e1);
            if (s < now) {
                better = now - s > now * 1e-3f;
                copy(x, y, sizeof y);
                now = s;
                Floats was = e;
                e = e1;
                e1 = was;
                damp = mostf(damp * 0.4f, 1e-5f);
                break;
            }
            damp *= 5.f;
        }
        if (!better) break;
    }
    return now;
}
/// Five numbers found by least squares, its pad on the thing across from the fingers, none of it in the thing or in them.
static void thumb(const Gripped *seen, const GripShape *s, GripKind kind, const Trs *held, float r, Digits *d, const Side *other) {
    const Hand *h = seen->h;
    Mem *mem = seen->m;
    float k = h->k;
    const Finger *f = &h->digits[0];
    if (kind == GRIP_FLAT) return;
    if (kind == GRIP_HOOK) { static const float LOOSE[5] = {14.f, 14.f, 10.f, 12.f, 18.f}; copy(d->c[0], LOOSE, sizeof LOOSE); return; }
    HandMoves m = fingers_moves(h, d);
    Side fingers = side_hand(mem, h, &m, 0xFFF0u, NULL);
    V3 c = trs_point(held, s->at), a = quat_turn(held->r, s->ways[0]), along = dot(a, h->thumb) < 0.f ? mul(a, -1.f) : a;
    Ids all = skin_of(mem, f, 1);
    size_t step = (all.n + 69) / 70;
    Thumb t = {.seen = seen, .kind = kind, .d = d, .fingers = &fingers, .other = other, .skin = every(mem, all, step ? step : 1), .pad = f->pad.n ? f->pad : SPOT(f->skin, f->joints.n - 1)};
    // Where its pad is to be, about, and which way it is to look there.
    if (kind == GRIP_PINCH && slab(s, k)) {
        // On its other side, over the fingers' middle joints.
        const Finger *q = h->digits[2].is ? &h->digits[2] : h->digits[1].is ? &h->digits[1] : NULL;
        if (!q) return;
        V3 n = unit(quat_turn(held->r, s->ways[2]));
        if (dot(n, h->palm) > 0.f || dot(n, h->ahead) > 0.f) n = mul(n, -1.f);
        V3 on = trs_point(&m.c[2 * 3 + 1], AT(q->at, q->at.n > 1 ? 1 : 0)), p = add(lerp(on, AT(q->at, 0), 0.f), mul(h->thumb, 0.012f * k));
        t.goal = add(p, mul(n, dot(sub(c, p), n) + s->half[2] + q->thick * 0.3f));
        t.looks = mul(n, -1.f);
        t.pull = 0.4f;
    } else if (kind == GRIP_PINCH || kind == GRIP_TRIPOD) {
        V3 tip = v3(0.f, 0.f, 0.f), way = tip, x, y;
        float many = 0.f, deep = 2.f * s->half[2], q;
        for (size_t i = 1; i < 3; i++) if (fingers_tip(h, i, &m, &x, &y)) { tip = add(tip, x); way = add(way, y); many += 1.f; }
        if (many == 0.f) return;
        tip = mul(tip, 1.f / many);
        way = unit(way);
        // Straight through it from between the two that hold it.
        for (int i = 0; i < 60; i++) { float g = (float)i * 0.002f * k; if (g > 0.001f * k && sees(seen, add(tip, mul(way, g)), 0.05f, &q) && q > 0.f) { deep = g; break; } }
        t.goal = add(tip, mul(way, deep));
        t.looks = mul(way, -1.f);
        t.pull = 1.f;
    } else if (kind == GRIP_BALL) {
        V3 to = unit(add(add(mul(h->thumb, 0.8f), mul(h->palm, 0.35f)), mul(h->ahead, -0.1f)));
        t.goal = add(c, mul(to, r));
        t.looks = mul(to, -1.f);
        t.pull = 0.5f;
    } else if (kind == GRIP_PISTOL) {
        V3 to = unit(add(mul(h->palm, 0.55f), mul(h->ahead, -0.45f)));
        t.goal = add(c, add(mul(to, r + f->thick), mul(along, 0.30f * h->wide)));
        t.looks = mul(to, -1.f);
        t.pull = 0.4f;
    } else {
        // Over the front of the handle, by the first finger; a thin one it closes over the fingers.
        V3 front = unit(sub(h->palm, mul(along, dot(h->palm, along)))), to = unit(add(mul(front, 0.92f), mul(h->ahead, r < 0.012f * k ? 0.25f : -0.2f)));
        t.goal = add(c, add(mul(to, r + f->thick * 0.5f), mul(along, 0.24f * h->wide)));
        t.looks = mul(to, -1.f);
        t.pull = 0.7f;
    }
    static const float START[3][5] = {{46.f, 6.f, 20.f, 18.f, 20.f}, {58.f, 24.f, 40.f, 30.f, 30.f}, {20.f, -12.f, 0.f, 10.f, 20.f}};
    float best[5] = {0}, now = 0.f;
    for (int i = 0; i < 3; i++) {
        float x[5];
        copy(x, START[i], sizeof x);
        thumb_led(&t, x, true);
        float e = thumb_led(&t, x, false);
        if (!i || e < now) { now = e; copy(best, x, sizeof best); }
    }
    copy(d->c[0], best, sizeof best);
    fingers_held_in(d);
    // Found by some of its skin; what of the rest is still in the thing comes out as the thumb opens a little.
    if (kind == GRIP_POWER) for (int i = 0; i < 8; i++) {
        m = fingers_moves(h, d);
        if (least_of(seen, all, &m, NULL) > -0.0016f * k) break;
        for (int q = 2; q < 5; q++) d->c[0][q] = mostf(d->c[0][q] - 1.5f, fingers_LEAST.c[0][q]);
    }
    // What does not hold is folded a little more than what does.
    if ((kind == GRIP_PINCH && !slab(s, k)) || kind == GRIP_TRIPOD) {
        float from[5];
        copy(from, d->c[h->digits[2].is ? 2 : 1], sizeof from);
        for (int n = 0; n < 2; n++) {
            int i = 3 + n;
            float more = 9.f * ((float)n + 1.f), to[5] = {leastf(from[0] + more, 84.f), i == 3 ? 0.f : -2.f, leastf(from[2] + more * 1.2f, 100.f), leastf(from[3] + more * 0.6f, 60.f), 0.f};
            copy(d->c[i], to, sizeof to);
            if (!h->digits[i].is) continue;
            Ids own = skin_of(mem, &h->digits[i], 0);
            // Round it or under it, whichever is clear.
            m = fingers_moves(h, d);
            bool found = least_of(seen, own, &m, NULL) > -GIVES;
            for (int turn = 1; turn < 14 && !found; turn++) for (int w = 0; w < 2 && !found; w++) {
                Digits o = *d;
                float by = (w ? -1.f : 1.f) * 5.f * (float)turn;
                o.c[i][0] = withinf(d->c[i][0] + by, fingers_LEAST.c[i][0], 88.f);
                o.c[i][2] = withinf(d->c[i][2] + by, 0.f, 104.f);
                m = fingers_moves(h, &o);
                if (least_of(seen, own, &m, NULL) > -GIVES) { *d = o; found = true; }
            }
        }
    }
}
/// The first finger bent till its tip is where a trigger is, round what is before that and not through it.
static void pulls(const Gripped *s, Ids skin, V3 to, Digits *d) {
    const Hand *h = s->h;
    static const float LO[4] = {-10.f, -14.f, 0.f, 0.f}, HI[4] = {75.f, 14.f, 95.f, 60.f};
    float best = FLT_MAX;
    for (float step = 24.f; step > 0.7f;) {
        bool went = false;
        for (int i = 0; i < 4; i++) for (int way = -1; way <= 1; way++) {
            if (!way && best < FLT_MAX) continue;
            Digits q = *d;
            q.c[1][i] = withinf(q.c[1][i] + step * (float)way, LO[i], HI[i]);
            const HandMoves by = fingers_moves(h, &q);
            V3 at, feels;
            if (!fingers_tip(h, 1, &by, &at, &feels)) return;
            const float in = mostf(-GIVES - least_of(s, skin, &by, NULL), 0.f), cost = len(sub(at, to)) + 3.f * in + 0.00006f * h->k * fabsf(q.c[1][3] - 0.5f * q.c[1][2]) + 0.0002f * h->k * fabsf(q.c[1][1]);
            if (cost < best - 1e-6f) { best = cost; *d = q; went = true; }
        }
        if (!went) step *= 0.5f;
    }
}
/// Every digit bent until it meets the thing.
static Digits closed(Mem *m, const Hand *h, const GripThing *t, const GripShape *s, GripKind kind, const Trs *held, const Digits *open, const GripAsk *ask) {
    Gripped seen = seen_from(m, h, t, held);
    Digits d = *open;
    HandMoves here;
    for (int i = 0; i < SLOTS; i++) here.c[i] = TRS_HERE;
    Side palm = side_hand(m, h, &here, 1u, NULL), more;
    const Side *other = NULL;
    if (ask->other) {
        // The other hand as it lies on the thing, seen from this one.
        const Hold *o = ask->other;
        HandMoves by = fingers_moves(o->hand, &o->digits);
        Trs back = trs_from(&TRS_HERE, &o->grip.held);
        back = trs_then(held, &back);
        more = side_hand(m, o->hand, &by, 0xFFFFu, &back);
        other = &more;
    }
    // The fingers lie side by side round a handle and spread over a ball: their planes turned to suit.
    if (wraps(kind)) { d.c[1][1] = parallel(h, 1); d.c[3][1] = parallel(h, 3); d.c[4][1] = parallel(h, 4); }
    if (h->together) {
        // In a mitten: side by side, and none without the others.
        int of[4], many = 0;
        for (int i = 1; i < 5; i++) if (h->digits[i].is) of[many++] = i;
        float first[5];
        copy(first, d.c[many > 1 ? of[1] : 1], sizeof first);
        for (int q = 0; q < many; q++) { float own = d.c[of[q]][1]; copy(d.c[of[q]], first, sizeof first); d.c[of[q]][1] = own; }
        bent(&seen, of, many, &d, kind, &palm, other);
    }
    for (int i = 1; i < 5 && !h->together; i++) {
        if (!h->digits[i].is) continue;
        if (kind == GRIP_PISTOL && i == 1) {
            float own[5] = {6.f, d.c[i][1], 14.f, 6.f, 0.f};
            copy(d.c[i], own, sizeof own);
            Ids all = skin_of(m, &h->digits[i], 0);
            if (ask->has_trigger) { pulls(&seen, all, trs_point(held, ask->trigger), &d); continue; }
            // Beside it, not in it.
            for (int q = 0; q < 30; q++) { HandMoves by = fingers_moves(h, &d); if (least_of(&seen, all, &by, NULL) > -GIVES * 2.f || d.c[i][0] <= fingers_LEAST.c[i][0]) break; d.c[i][0] -= 1.5f; }
            continue;
        }
        // Those that do not hold are folded in after the others.
        if (((kind == GRIP_PINCH && !slab(s, h->k)) || kind == GRIP_TRIPOD) && i > 2) continue;
        bent(&seen, &i, 1, &d, kind, &palm, other);
    }
    if (h->digits[0].is) thumb(&seen, s, kind, held, (s->half[1] + s->half[2]) / 2.f, &d, other);
    return d;
}
/// How near and how deep each digit is, of those a kind holds with.
static void told(Mem *m, const Hand *h, const GripThing *t, GripKind kind, const Trs *held, const Digits *d, GripOff off[5]) {
    static const uint8_t WITH[7] = {31, 29, 30, 7, 7, 31, 30};
    Gripped seen = seen_from(m, h, t, held);
    HandMoves by = fingers_moves(h, d);
    Side fingers = {0};
    if (kind == GRIP_POWER) fingers = side_hand(m, h, &by, 0xFFF0u, NULL);
    for (int i = 0; i < 5; i++) {
        const Finger *f = &h->digits[i];
        off[i] = (GripOff){0};
        if (!f->is || !(WITH[kind] >> i & 1)) continue;
        Ids all = skin_of(m, f, 0);
        float least_ = FLT_MAX, x;
        for (size_t q = 0; q < all.n; q++) least_ = leastf(least_, sees_or(&seen, fingers_point(h, all.p[q], &by), 0.08f * h->k, 0.08f * h->k));
        float gap = least_;
        // A thumb that lies over the fingers holds too.
        if (kind == GRIP_POWER && i == 0 && least_ > 0.f) for (size_t q = 0; q < f->pad.n; q++) if (side_far(&fingers, fingers_point(h, f->pad.p[q], &by), 0.05f, &x)) gap = leastf(gap, x);
        off[i] = (GripOff){true, mostf(gap, 0.f), mostf(-least_, 0.f)};
    }
}
Grip grip_close(Mem *mem, const Hand *h, const GripThing *t, const GripAsk *ask) {
    (void)mem;
    Mem own, *m = &own;
    mem_open(m);
    float k = h->k, round_ = 0.f;
    GripShape s = shaped(m, t, ask->at, k, ask->has_axis ? &ask->axis : NULL);
    // A cup, a jar, a block: no ball, and wrapped as it stands.
    for (size_t i = 0; i < t->dots.n; i++) round_ = mostf(round_, len(sub(t->dots.p[i], s.at)));
    if (s.whole && !(round_ < s.half[2] * 1.22f) && s.half[0] > 0.024f * k && s.half[2] > 0.5f * s.half[0]) {
        if (ask->has_up && !ask->has_axis) s = shaped(m, t, ask->at, k, &ask->up);
        s.whole = false;
    }
    GripKind kind = ask->has_kind ? ask->kind : grip_suits(&s, k);
    if (s.half[2] > 0.075f * k) kind = GRIP_FLAT;
    Digits wide;
    const Trs lies = lie(m, h, t, &s, kind, ask, &wide);
    Grip o = {0};
    // Where no finger comes to it the palm may have gone through it: once more, and then as that is.
    for (int thin = 0; thin < 2; thin++) {
        Digits open = wide;
        Trs held = lies;
        if (ask->seat) {
            V3 way = quat_turn(held.r, s.ways[0]);
            float roll = to_radians(ask->roll);
            if (ask->has_ahead) { V3 u = flat_on(quat_turn(held.r, ask->ahead), way), v = flat_on(h->ahead, way); if (len(u) > 0.1f && len(v) > 0.1f) roll += atan2f(dot(cross(u, v), way), dot(u, v)); }
            Quat q = quat_axis(way, roll), r = quat_norm(quat_mul(q, held.r));
            V3 c = trs_point(&held, s.at);
            held = (Trs){sub(c, quat_turn(r, s.at)), r, v3(1.f, 1.f, 1.f)};
            if (kind != GRIP_PINCH && kind != GRIP_TRIPOD) held = press(h, t, held, kind, thin);
        }
        Digits digits = closed(m, h, t, &s, kind, &held, &open, ask);
        // Skin at a finger's root folds into a handle as the finger bends round it. More than it gives, and the thing goes out by that.
        if (ask->seat && kind == GRIP_POWER) for (int n = 0; n < 3; n++) {
            HandMoves by = fingers_moves(h, &digits);
            Gripped see = seen_from(m, h, t, &held);
            float deep = 0.f;
            for (int i = 1; i < 5; i++) if (h->digits[i].is) deep = leastf(deep, least_of(&see, h->digits[i].skin[0], &by, NULL));
            deep = -deep;
            if (deep < 0.0016f * k) break;
            held.t = add(held.t, mul(h->palm, deep - 0.0012f * k));
            digits = closed(m, h, t, &s, kind, &held, &open, ask);
        }
        if (wraps(kind)) aside(m, h, t, &held, &open, &digits);
        Grip is = {.kind = kind, .digits = digits, .open = open, .held = held, .shape = s};
        told(m, h, t, kind, &held, &digits, is.off);
        float off;
        const bool missed = grip_missed(&is, k, &off);
        if (!thin || !missed) o = is;
        if (!missed || !ask->seat) break;
    }
    mem_close(m);
    return o;
}

/// Then nothing is held. A flat hand lies on it by its palm.
bool grip_missed(const Grip *g, float k, float *out) {
    if (g->kind == GRIP_FLAT) return false;
    bool is = false;
    float o = 0.f;
    for (int i = 0; i < 5; i++) if (g->off[i].is) { float x = g->off[i].deep > 0.f ? 0.f : g->off[i].near; o = is ? leastf(o, x) : x; is = true; }
    *out = o;
    return is && o > 0.006f * mostf(k, 0.6f);
}
const char *grip_wrong(Mem *m, const Grip *g, float k) {
    const char *in = "", *off = "";
    size_t deep = 0, far = 0, all = 0;
    bool thumb_ = false;
    for (int i = 0; i < 5; i++) {
        const GripOff *o = &g->off[i];
        if (!o->is) continue;
        all++;
        if (o->deep > 0.0022f * mostf(k, 0.6f)) in = rig_words(m, "%s%s%s %.1f mm in", in, deep++ ? ", " : "", fingers_DIGITS[i], (double)(o->deep * 1000.f));
        if (o->near > 0.004f * mostf(k, 0.6f)) { off = rig_words(m, "%s%s%s %.1f mm off", off, far++ ? ", " : "", fingers_DIGITS[i], (double)(o->near * 1000.f)); thumb_ |= i == 0; }
    }
    // A hand laid on something round or small has fingers past it.
    if (g->kind == GRIP_FLAT) return deep ? in : NULL;
    // The last finger may be past the end of a handle.
    bool few = far * 2 > all || (thumb_ && g->kind != GRIP_POWER);
    return !deep && !few ? NULL : rig_words(m, "%s%s%s", in, deep && far ? ", " : "", off);
}
Trs grip_hand_at(const Hand *h, const Trs *held, const Trs *at) {
    // The hand's space at rest is from the wrist in the model's axes.
    Trs hand = trs_from(&TRS_HERE, held);
    hand = trs_then(at, &hand);
    return (Trs){hand.t, quat_norm(quat_mul(hand.r, h->rest.r)), v3(1.f, 1.f, 1.f)};
}
Trs grip_thing_at(const Hand *h, const Trs *held, const Trs *hand) {
    Trs at = {hand->t, quat_norm(quat_mul(hand->r, quat_inv(h->rest.r))), v3(1.f, 1.f, 1.f)};
    return trs_then(&at, held);
}

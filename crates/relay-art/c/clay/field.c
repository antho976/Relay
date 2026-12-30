// How far a place is from the clay: every piece in order, eight places at a time.
#include "clay/in.h"
#pragma GCC diagnostic ignored "-Wpsabi"        // eights by value: all that take them are laid into their caller (clang 21 says it too, 23 does not)

HOT F8 root8(F8 v) { F8 o; for (int i = 0; i < LANES; i++) o[i] = sqrtf(v[i]); return o; }
HOT F8 dot8(const F8 *a, const F8 *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
HOT F8 along8(const F8 *a, V3 w) { return a[0] * w.c[0] + a[1] * w.c[1] + a[2] * w.c[2]; }
HOT F8 min8(F8 a, F8 b) { return PICK(a < b, a, b); }
HOT F8 max8(F8 a, F8 b) { return PICK(a > b, a, b); }
#define WIDE_OUT 1e9f

/// Two bodies run together over `k`: round, and nothing beyond it.
HOT F8 melt8(F8 a, F8 b, float k) {
    if (k <= 0.f) return min8(a, b);
    F8 h = max8(k - ABS8(a - b), ALL8(0.f)) / k;
    return min8(a, b) - h * h * h * (k / 6.f);
}
/// About how far from an ellipsoid's skin, from the place in it along its ways.
HOT F8 egg8(F8 x, F8 y, F8 z, F8 a, F8 b, F8 c) {
    x /= a; y /= b; z /= c;
    F8 k0 = root8(x * x + y * y + z * z);
    x /= a; y /= b; z /= c;
    F8 k1 = root8(x * x + y * y + z * z), least_ = min8(a, min8(b, c));
    return PICK(k1 * least_ > 1e-6f, k0 * (k0 - 1.f) / (k1 + 1e-30f), -least_);
}
HOT F8 ball8(const ClayPiece *q, const Clay8 *p) {
    const F8 d[3] = {p->c[0] - q->c.c[0], p->c[1] - q->c.c[1], p->c[2] - q->c.c[2]};
    return egg8(along8(d, q->ways[0]), along8(d, q->ways[1]), along8(d, q->ways[2]), ALL8(q->r.c[0]), ALL8(q->r.c[1]), ALL8(q->r.c[2]));
}
/// Between two numbers in a bend, by where it goes at both.
HOT F8 bend8(float a, float pa, float b, float pb, F8 u) { return a + u * (pa + u * ((3.f * (b - a) - 2.f * pa - pb) + u * (2.f * (a - b) + pa + pb))); }
HOT F8 bend_way8(float a, float pa, float b, float pb, F8 u) { return pa + u * (2.f * (3.f * (b - a) - 2.f * pa - pb) + u * (3.f * (2.f * (a - b) + pa + pb))); }
HOT F8 bend_bent8(float a, float pa, float b, float pb, F8 u) { return 2.f * (3.f * (b - a) - 2.f * pa - pb) + u * (6.f * (2.f * (a - b) + pa + pb)); }
HOT F8 limb8(const ClayField *f, const ClayPiece *q, const ClayTold *t, const Clay8 *p) {
    F8 best = ALL8(WIDE_OUT), px = ALL8(0.f), py = px, run = px, thick_ = px;
    for (uint32_t s = t->from; s < t->to; s++) {
        const ClaySeg *g = &f->segs.p[s];
        const V3 e = sub(g->b, g->a);
        F8 r[3], x[3], y[3];
        for (int k = 0; k < 3; k++) r[k] = p->c[k] - g->a.c[k];
        F8 u = min8(max8(along8(r, e) * g->over, ALL8(0.f)), ALL8(1.f));
        // Another piece of it may be nearer to all eight already.
        F8 d2 = ALL8(0.f), limit = best + ((g->rx[0] > g->rx[1] ? g->rx[0] : g->rx[1]) + (g->ry[0] > g->ry[1] ? g->ry[0] : g->ry[1])) * 1.1f + g->off;
        for (int k = 0; k < 3; k++) { F8 d = r[k] - u * e.c[k]; d2 += d * d; }
        I8 near = (limit < 0.f) | (d2 < limit * limit);
        bool any = false;
        for (int i = 0; i < LANES; i++) any |= near[i] != 0;
        if (!any) continue;
        // From the nearest place of the straight way to that of the bent one: else it would show where one piece ends. And as if balls of its thickness
        // lay along it, side by side: the ball that is nearest where it grows thinner is a little farther on, and its last one goes over into the rest without a ring.
        F8 mx = ALL8(0.f), my = mx;
        for (int k = 0; k < 3; k++) { F8 d = r[k] - u * e.c[k]; mx += d * g->x[0].c[k]; my += d * g->y[0].c[k]; }
        const F8 flat = mx * mx / (mx * mx + my * my + 1e-20f);
        for (int go = 0; go < 10; go++) {
            F8 w[3], c[3];
            for (int k = 0; k < 3; k++) { r[k] = p->c[k] - bend8(g->a.c[k], g->pa.c[k], g->b.c[k], g->pb.c[k], u); w[k] = bend_way8(g->a.c[k], g->pa.c[k], g->b.c[k], g->pb.c[k], u); c[k] = bend_bent8(g->a.c[k], g->pa.c[k], g->b.c[k], g->pb.c[k], u); }
            F8 fast = dot8(w, w), far = root8(dot8(r, r) + 1e-20f), most_ = 0.8f * root8(fast);
            // How fast it widens the way this place lies: 1 / c2 is flat / a2 + (1 - flat) / b2.
            F8 ax = 1.f / max8(bend8(g->rx[0], g->sx[0], g->rx[1], g->sx[1], u), ALL8(0.6f * leastf(g->rx[0], g->rx[1]))), ay = 1.f / max8(bend8(g->ry[0], g->sy[0], g->ry[1], g->sy[1], u), ALL8(0.6f * leastf(g->ry[0], g->ry[1])));
            F8 fx = flat * ax * ax, fy = (1.f - flat) * ay * ay, over = 1.f / (fx + fy);
            F8 wide = root8(over) * over * (fx * ax * bend_way8(g->rx[0], g->sx[0], g->rx[1], g->sx[1], u) + fy * ay * bend_way8(g->ry[0], g->sy[0], g->ry[1], g->sy[1], u));
            wide = min8(max8(wide, -most_), most_);
            F8 was = u;
            u = min8(max8(u + (dot8(r, w) + wide * far) / (max8(fast - dot8(r, c), fast * 0.3f) + 1e-20f), ALL8(0.f)), ALL8(1.f));
            I8 on = ABS8(u - was) > 1e-4f;
            bool more = false;
            for (int i = 0; i < LANES; i++) more |= on[i] != 0;
            if (!more) break;
        }
        for (int k = 0; k < 3; k++) { r[k] = p->c[k] - bend8(g->a.c[k], g->pa.c[k], g->b.c[k], g->pb.c[k], u); x[k] = g->x[0].c[k] + (g->x[1].c[k] - g->x[0].c[k]) * u; y[k] = g->y[0].c[k] + (g->y[1].c[k] - g->y[0].c[k]) * u; }
        // A bend may run past both its ends: never to nothing.
        F8 a = max8(bend8(g->rx[0], g->sx[0], g->rx[1], g->sx[1], u), ALL8(0.6f * (g->rx[0] < g->rx[1] ? g->rx[0] : g->rx[1]))), b = max8(bend8(g->ry[0], g->sy[0], g->ry[1], g->sy[1], u), ALL8(0.6f * (g->ry[0] < g->ry[1] ? g->ry[0] : g->ry[1]))), rx = dot8(r, x) / root8(dot8(x, x) + 1e-20f), ry = dot8(r, y) / root8(dot8(y, y) + 1e-20f);
        // What goes along it is past an end; the rest is all across, whichever way the section's own two ways lean between two rounds.
        F8 w[3];
        for (int k = 0; k < 3; k++) w[k] = bend_way8(g->a.c[k], g->pa.c[k], g->b.c[k], g->pb.c[k], u);
        F8 z = dot8(r, w) / root8(dot8(w, w) + 1e-30f), across = root8(max8(dot8(r, r) - z * z, ALL8(0.f)) / (rx * rx + ry * ry + 1e-20f));
        rx *= across; ry *= across;
        // As round lengthwise as it is thick there; at its very tip half way between its two.
        F8 tip = z * z / (dot8(r, r) + 1e-20f), even = 0.5f * (a + b), thick = a * b / root8(max8((b * b * rx * rx + a * a * ry * ry) / (rx * rx + ry * ry + 1e-20f), ALL8(0.f)) + 1e-20f);
        thick = min8(thick, max8(a, b));
        F8 here = egg8(rx, ry, z, a, b, thick + (even - thick) * tip);
        U8 m = (U8)(here < best);
        best = PICK(m, here, best);
        if (q->strands) { px = PICK(m, rx / a, px); py = PICK(m, ry / b, py); run = PICK(m, g->run[0] + (g->run[1] - g->run[0]) * u, run); thick_ = PICK(m, min8(a, b), thick_); }
    }
    if (!q->strands) return best;
    // Cords side by side round it, that wind a little; none where it is thinner than they are deep.
    F8 cord;
    for (int i = 0; i < LANES; i++) {
        float n = (float)q->strands, w = atan2f(py[i], px[i]) * (n / TAU32) + 0.45f * sinf(run[i] * 2.1f + q->turn) + 0.25f * sinf(run[i] * 5.3f + q->turn * 3.f), x = w - floorf(w) - 0.5f;
        cord[i] = (0.5f - 4.f * x * x) * leastf(thick_[i] / (q->deep * 3.f), 1.f);
    }
    return best - cord * q->deep;
}
/// How much of a stroke is left at `r` from its line, `up` of it along its normal: rounded across, one height along. It is felt up and down from the
/// skin it was laid on, as other strokes have moved that; `far`, no farther, or a thin ear would have it on both sides.
HOT F8 rounded8(F8 off, F8 up, F8 w, F8 far) {
    F8 in = max8(1.f - off / (w * w), ALL8(0.f)), fade = up * up / (far * far);
    in *= max8(1.f - fade * fade, ALL8(0.f));
    return in * in;
}
/// A place's distance from a line has a least at each arm it lies beside, and a most between two such. All count, the mosts taken away: so one of each
/// comes or goes without a step, and there is always one more of the leasts. Beside a straight line there is only the one.
typedef struct { F8 much, tall; } Lined;
HOT void lined8(Lined *l, const ClaySeg *g, const F8 *d, V3 e, F8 u, F8 sign, float k) {
    F8 r[3], n[3];
    for (int i = 0; i < 3; i++) { r[i] = d[i] - u * e.c[i]; n[i] = g->x[0].c[i] + (g->x[1].c[i] - g->x[0].c[i]) * u; }
    // Its width and height go over from piece to piece in a bend, or each would be a facet of its own.
    F8 up = dot8(r, n), w = bend8(g->rx[0], g->sx[0], g->rx[1], g->sx[1], u);
    F8 in = rounded8(max8(dot8(r, r) - up * up, ALL8(0.f)), up, w, w + k), much = in * in * sign;
    l->much += much;
    l->tall += much * bend8(g->ry[0], g->sy[0], g->ry[1], g->sy[1], u);
}
HOT bool any8(U8 m) { uint32_t o = 0; for (int i = 0; i < LANES; i++) o |= m[i]; return o; }
/// A line drawn. Its pieces part where the planes across it lie, halfway between one's way and the next's: a place in between belongs to one of them,
/// within a tight bend to several. By the nearest piece alone there was a ridge along the middle of each bend, and a step where a line crosses itself.
HOT F8 line8(const ClayField *f, const ClayPiece *q, const ClayTold *t, const Clay8 *p, F8 *on) {
    Lined l = {ALL8(0.f), ALL8(0.f)};
    const F8 none = ALL8(0.f), one = ALL8(1.f);
    for (uint32_t s = t->from; s < t->to; s++) {
        const ClaySeg *g = &f->segs.p[s];
        const V3 e = sub(g->b, g->a), turn = sub(g->pb, g->pa);
        const F8 d[3] = {p->c[0] - g->a.c[0], p->c[1] - g->a.c[1], p->c[2] - g->a.c[2]}, z[3] = {p->c[0] - g->b.c[0], p->c[1] - g->b.c[1], p->c[2] - g->b.c[2]};
        const F8 past_a = along8(d, g->pa), past_b = along8(z, g->pb);      // to the bit what the piece beside it has for the plane they share
        const U8 a = (U8)(past_a > 0.f), b = (U8)(past_b > 0.f);
        if (any8(a ^ b)) {
            // Where the plane that turns from one end's to the other's goes through the place.
            F8 half = along8(d, turn) - dot(e, g->pa), root = root8(max8(half * half + 4.f * dot(e, turn) * past_a, none)), by = PICK(a, root - half, -root - half);
            F8 u = min8(max8(2.f * past_a / PICK(ABS8(by) > 1e-30f, by, one), none), one);
            lined8(&l, g, d, e, u, PICK(a ^ b, PICK(a, one, -one), none), q->k);
        }
        if (g->end[0] && any8(~a)) lined8(&l, g, d, e, none, PICK(a, none, one), q->k);
        if (g->end[1] && any8(b)) lined8(&l, g, d, e, one, PICK(b, one, none), q->k);
    }
    *on = root8(max8(l.much, none));
    return PICK(l.much > 1e-12f, *on * l.tall / max8(l.much, ALL8(1e-12f)), none);
}
/// How far the clay is moved by strokes.
HOT F8 dab8(const ClayField *f, const ClayPiece *q, const ClayTold *t, const Clay8 *p, F8 *on) {
    if (f->segs.p[t->from].bent) return line8(f, q, t, p, on);
    F8 best = ALL8(0.f), high = best, near = ALL8(WIDE_OUT);
    for (uint32_t s = t->from; s < t->to; s++) {
        const ClaySeg *g = &f->segs.p[s];
        const V3 e = sub(g->b, g->a);
        const F8 d[3] = {p->c[0] - g->a.c[0], p->c[1] - g->a.c[1], p->c[2] - g->a.c[2]};
        F8 u = min8(max8(along8(d, e) * g->over, ALL8(0.f)), ALL8(1.f)), r[3], n[3];
        for (int k = 0; k < 3; k++) { r[k] = d[k] - u * e.c[k]; n[k] = g->x[0].c[k] + (g->x[1].c[k] - g->x[0].c[k]) * u; }
        F8 up = dot8(r, n), w = g->rx[0] + (g->rx[1] - g->rx[0]) * u, tall = g->ry[0] + (g->ry[1] - g->ry[0]) * u, far = w + q->k;
        // The nearest piece counts, by plain distance: one picked by how much it raises, or by how far in its own width it is, changes over in a step.
        F8 off = max8(dot8(r, r) - up * up, ALL8(0.f)), in = rounded8(off, up, w, far);
        // One on the far side of a thin ear is not near.
        off += max8(up * up - far * far, ALL8(0.f));
        U8 m = (U8)(off < near);
        near = PICK(m, off, near);
        best = PICK(m, in, best);
        high = PICK(m, in * tall, high);
    }
    *on = best;
    return high;
}
/// A swelling: what each of its places gives by how near it is runs together, so there is no rim and no ridge. `bare`: how far off the skin is without
/// strokes, by which a place is known to lie on the side that was drawn on: on a leaf's other side the skin faces away from it, and nothing is moved.
HOT F8 swell8(const ClayField *f, const ClayPiece *q, const ClayTold *t, const Clay8 *p, F8 bare, F8 *on) {
    const F8 none = ALL8(0.f), one = ALL8(1.f);
    F8 tall = none, sum = none, mid[3] = {none, none, none}, face[3] = {none, none, none}, side[3] = {none, none, none};
    const float wide = q->r.c[0], over = 1.f / (wide * wide), least_ = wide * wide * 0.0064f;
    for (uint32_t s = t->from; s < t->to; s++) {
        const ClaySeg *g = &f->segs.p[s];
        const F8 d[3] = {p->c[0] - g->a.c[0], p->c[1] - g->a.c[1], p->c[2] - g->a.c[2]};
        const F8 high = along8(d, g->x[0]), up = high - bare, k = max8(1.f - (dot8(d, d) - high * high + up * up) * over, none), k3 = k * k * k, w = k3 * k3;
        tall += k3 * g->ry[0];
        sum += w;
        for (int i = 0; i < 3; i++) { mid[i] += w * d[i]; face[i] += w * g->x[0].c[i]; side[i] += w * g->y[0].c[i]; }
    }
    const F8 less = 1.f / (sum + 1e-20f), long_ = 1.f / root8(dot8(face, face) + 1e-30f);
    for (int i = 0; i < 3; i++) { mid[i] *= less; face[i] *= long_; }
    const F8 high = dot8(mid, face), up = high - bare, flat = max8(dot8(mid, mid) - high * high, none);
    F8 fits_ = min8(max8(((flat - up * up + least_) / (flat + up * up + least_) - 0.05f) / 0.4f, none), one);
    F8 much = min8(tall, one) * fits_ * fits_ * (3.f - 2.f * fits_);
    *on = much;
    // Half way through a leaf its other side is the nearer one: there a hollow is measured from the side it is drawn on, or it would go right through.
    const F8 through = min8(up, none) * (4.f * up * up / (flat + 4.f * up * up + 1e-20f)) * fits_;
    if (!q->step) return q->high < 0.f ? min8(much * q->high - through * min8(much * 4.f, one), none) : much * q->high;
    // Up to the edge from the higher side, and a crease along its foot.
    const F8 a = dot8(mid, side) / root8(dot8(side, side) + 1e-30f), x = a / (wide * 0.45f), in = max8(1.f - x * x, none), v = in * in;
    return PICK(a > 0.f, much * (1.f - v), none) * (q->high * 1.84f) - v * much * (0.6f * fabsf(q->high));       // so that it stands as high as asked at its highest
}
HOT F8 flap8(const ClayPiece *q, const Clay8 *p) {
    const ClayFlap *l = q->flap;
    const F8 d[3] = {p->c[0] - q->c.c[0], p->c[1] - q->c.c[1], p->c[2] - q->c.c[2]};
    F8 x = along8(d, q->ways[0]), y = along8(d, q->ways[1]), z = along8(d, q->ways[2]), near = ALL8(WIDE_OUT);
    U8 in = ALL8U(0);
    for (size_t i = 0, j = l->line.n - 1; i < l->line.n; j = i++) {
        const float *a = l->line.p[i].c, *b = l->line.p[j].c, ex = b[0] - a[0], ey = b[1] - a[1], over = 1.f / mostf(ex * ex + ey * ey, 1e-20f);
        F8 wx = x - a[0], wy = y - a[1], t = min8(max8((wx * ex + wy * ey) * over, ALL8(0.f)), ALL8(1.f)), u = wx - ex * t, v = wy - ey * t;
        near = min8(near, u * u + v * v);
        if (ey != 0.f) in ^= (U8)((a[1] > y) != (b[1] > y)) & (U8)(x < ex * (y - a[1]) / ey + a[0]);
    }
    near = root8(near);
    near = PICK(in, -near, near);
    F8 deep = l->plane[0] + l->plane[1] * x + l->plane[2] * y, gx = ALL8(l->plane[1]), gy = ALL8(l->plane[2]);
    for (size_t i = 0; i < l->knots.n; i++) {
        F8 u = x - l->knots.p[i].c[0], v = y - l->knots.p[i].c[1], r = root8(u * u + v * v) + 1e-9f;
        if (l->round) { r *= l->weight.p[i]; deep += r * (u * u + v * v); gx += 3.f * r * u; gy += 3.f * r * v; continue; }
        deep += l->weight.p[i] * r;
        gx += l->weight.p[i] * u / r;
        gy += l->weight.p[i] * v / r;
    }
    // Thinner towards its rim, and round there.
    float t = l->thick * 0.5f, r = t * 0.9f;
    F8 s = min8(max8(-near / (t * 3.f), ALL8(0.f)), ALL8(1.f)), half = t * (0.7f + 0.3f * s * (2.f - s)), a = near + r, b = (ABS8(z - deep) - half) / root8(1.f + gx * gx + gy * gy) + r;
    F8 ao = max8(a, ALL8(0.f)), bo = max8(b, ALL8(0.f));
    return root8(ao * ao + bo * bo) + min8(max8(a, b), ALL8(0.f)) - r;
}

// ---- a body of triangles
typedef struct { struct { float t; int by; } met[64]; int n; bool many; } Ways;
static bool passed(void *of, const Met *m) {
    Ways *w = of;
    if (w->n == 64) { w->many = true; return false; }
    w->met[w->n].t = m->t;
    w->met[w->n++].by = (int)m->tri;
    return true;
}
/// Whether a place is inside: how often a line from it goes out, less how often in. Where a line does not come out even, another is tried.
static bool inside(const ClayBody *b, V3 p) {
    static const V3 TRY[5] = {{{1.f, 0.0123f, 0.0271f}}, {{-0.0331f, 1.f, 0.0187f}}, {{0.0219f, -0.0413f, 1.f}}, {{-1.f, 0.217f, -0.331f}}, {{0.313f, -1.f, 0.411f}}};
    float far = len(sub(b->hi, b->lo)) * 1.1f + 1e-6f;
    int yes = 0, no = 0;
    for (int t = 0; t < 5; t++) {
        Ways w = {.n = 0};
        wide_passes(&b->wide, 0, p, TRY[t], far, passed, &w);
        int deep = 0;
        for (int i = 0; i < w.n; i++) { const V3 *c = AT(b->tree.tris, w.met[i].by).p; deep += dot(cross(sub(c[1], c[0]), sub(c[2], c[0])), TRY[t]) > 0.f ? 1 : -1; }
        if (deep > 0) yes++; else no++;
        // Whole bodies are agreed on at once; one with holes is outvoted.
        if (t == 1 && (!yes || !no)) break;
        if (yes == 3 || no == 3) break;
    }
    return yes > no;
}
/// For a look alone: by the way the nearest triangle faces, where that is plain; else as ever.
static bool inside_near(const ClayBody *b, V3 p, const Near *n) {
    const V3 *c = AT(b->tree.tris, n->tri).p, way = cross(sub(c[1], c[0]), sub(c[2], c[0])), off = sub(p, n->at);
    const float up = dot(way, off), all = len(way) * n->d;
    return all > 0.f && fabsf(up) > 0.97f * all ? up < 0.f : inside(b, p);
}
static void body8(const ClayBody *b, float k_, const Clay8 *p, F8 *d, F8 *marks, int many, float far, bool look, const ClayNear *near_) {
    if (near_ && !many) {
        for (int i = 0; i < LANES; i++) {
            int c[3];
            float s[3], x = 0.f;
            for (int k = 0; k < 3; k++) { const float v = withinf((p->c[k][i] - near_->lo.c[k]) * near_->over, 0.f, (float)CLAY_NEAR - 1.f); c[k] = v < (float)CLAY_NEAR - 1.f ? (int)v : CLAY_NEAR - 2; s[k] = v - (float)c[k]; }
            for (int e = 0; e < 8; e++) x += near_->d[c[2] + (e >> 2)][c[1] + (e >> 1 & 1)][c[0] + (e & 1)] * (e & 1 ? s[0] : 1.f - s[0]) * (e & 2 ? s[1] : 1.f - s[1]) * (e & 4 ? s[2] : 1.f - s[2]);
            (*d)[i] = x;
        }
        return;
    }
    if (look && !many) {
        // For a look alone: eight in a row that stay farther from it than it matters are known by the first and the last.
        const V3 a = v3(p->c[0][0], p->c[1][0], p->c[2][0]), z = v3(p->c[0][LANES - 1], p->c[1][LANES - 1], p->c[2][LANES - 1]);
        const float long_ = len(sub(z, a));
        Near n[2];
        const float da = bvh_nearest(&b->tree, a, far, &n[0]) ? n[0].d : far, dz = bvh_nearest(&b->tree, z, far, &n[1]) ? n[1].d : far;
        if (da + dz > long_ + 2.f * leastf(k_ + long_ * 0.5f, far * 0.8f)) {
            const bool in = da < far ? inside_near(b, a, &n[0]) : inside(b, a);
            for (int i = 0; i < LANES; i++) { const V3 at = v3(p->c[0][i], p->c[1][i], p->c[2][i]); const float r = mostf(mostf(da - len(sub(at, a)), dz - len(sub(at, z))), 0.f); (*d)[i] = in ? -r : r; }
            return;
        }
    }
    V3 was = v3(0.f, 0.f, 0.f);
    float last = 0.f;
    int in = -1;
    for (int i = 0; i < LANES; i++) {
        if (look && !many && (i & 1) && i + 1 < LANES) continue;      // for a look alone: each second one lies between its two
        V3 at = v3(p->c[0][i], p->c[1][i], p->c[2][i]);
        float step = i ? len(sub(at, was)) : 0.f, most_ = i ? leastf(far, last + step * 1.001f + 1e-9f) : far;
        Near n;
        bool near = bvh_nearest(&b->tree, at, most_, &n);
        float r = near ? n.d : most_;
        // No skin between two places that are nearer to each other than one of them is to the skin: the same side.
        if (in < 0 || !(step < last || step < r)) in = look && near ? inside_near(b, at, &n) : inside(b, at);
        (*d)[i] = in ? -r : r;
        for (int k = 0; k < many; k++) {
            float v = 0.f;
            if (near && b->marks[k]) { Tri t = AT(b->tris, AT(b->from, n.tri)); V3 s = net_shares(n.at, &(Tri3){{AT(b->p, t.v[0]), AT(b->p, t.v[1]), AT(b->p, t.v[2])}}); for (int e = 0; e < 3; e++) v += AT(*b->marks[k], t.v[e]) * s.c[e]; }
            marks[k][i] = v;
        }
        was = at;
        last = r;
    }
    if (look && !many) for (int i = 1; i + 1 < LANES; i += 2) (*d)[i] = 0.5f * ((*d)[i - 1] + (*d)[i + 1]);
}
/// The body as it counts: finer in the frames of a close look.
static const ClayBody *body_of(const ClayField *f, const ClayPiece *q) { return f->close && q->part ? q->part : q->body; }
static float body_far(const ClayField *f, const ClayPiece *q) { return q->k + q->more + f->bins.slack * 2.f + f->lift; }
void clay_nears(const ClayField *f, const ClayPiece *q, V3 lo, float side, ClayNear *out) {
    const float step = side / (float)(CLAY_NEAR - 1), far = body_far(f, q);
    out->lo = lo;
    out->over = 1.f / step;
    const ClayBody *b = body_of(f, q);
    V3 was = lo;
    float last = 0.f;
    int in = -1;
    // There and back, so that each is beside the one before.
    for (int n = 0; n < CLAY_NEAR * CLAY_NEAR * CLAY_NEAR; n++) {
        const int k = n / (CLAY_NEAR * CLAY_NEAR), y = n / CLAY_NEAR % CLAY_NEAR, j = k & 1 ? CLAY_NEAR - 1 - y : y, x = n % CLAY_NEAR, i = n / CLAY_NEAR & 1 ? CLAY_NEAR - 1 - x : x;
        const V3 at = add(lo, mul(v3((float)i, (float)j, (float)k), step));
        const float went = len(sub(at, was)), most_ = n ? leastf(far, last + went * 1.001f + 1e-9f) : far;
        Near met;
        const bool near = bvh_nearest(&b->tree, at, most_, &met);
        const float r = near ? met.d : most_;
        if (in < 0 || !(went < last || went < r)) in = near ? inside_near(b, at, &met) : inside(b, at);
        out->d[k][j][i] = in ? -r : r;
        was = at;
        last = r;
    }
}

// ---- all of them, one after another
enum { DEEP = 8 };                          // bodies within bodies
/// `soft`: with swellings among them, which ask for the distance without strokes too. Built twice, so that clay without them pays nothing.
HOT void all_eight(const ClayField *f, const ClayTold *told, size_t n, const Clay8 *p, F8 *out, F8 *marks, int many, bool soft) {
    F8 on[DEEP], got[DEEP][CLAY_MARKS];
    F8 bare[DEEP];
    int top = 0;
    on[0] = ALL8(WIDE_OUT);
    if (soft) bare[0] = on[0];
    for (int k = 0; k < many; k++) got[0][k] = ALL8(0.f);
    for (size_t i = 0; i < n; i++) {
        const ClayTold *t = &told[i];
        const ClayPiece *q = &f->pieces.p[t->piece];
        F8 d, own[CLAY_MARKS], under = ALL8(0.f);
        const F8 *of = NULL;
        switch (q->is) {
            case PIECE_OPEN:
                if (top + 1 == DEEP) give_up("clay in clay in clay, eight times over");
                top++;
                on[top] = ALL8(WIDE_OUT);
                if (soft) bare[top] = on[top];
                for (int k = 0; k < many; k++) got[top][k] = ALL8(0.f);
                continue;
            case PIECE_DAB: {
                F8 share_;
                on[top] -= soft && q->soft ? swell8(f, q, t, p, bare[top], &share_) : dab8(f, q, t, p, &share_);
                if (many && q->mark >= 0 && q->mark < many) got[top][q->mark] = max8(got[top][q->mark], share_);
                continue;
            }
            case PIECE_CLOSE: if (!top) continue; d = on[top]; if (soft) under = bare[top]; of = got[top]; top--; break;
            case PIECE_BALL: d = ball8(q, p); break;
            case PIECE_LIMB: d = limb8(f, q, t, p); break;
            case PIECE_FLAP: d = flap8(q, p); break;
            default: d = ALL8(0.f); body8(body_of(f, q), q->k + q->more, p, &d, own, many, body_far(f, q), f->look, t->near); of = own; break;
        }
        F8 was = on[top], d2 = q->how == CLAY_JOIN ? d : q->how == CLAY_CUT ? -d : d;
        on[top] = q->how == CLAY_JOIN ? melt8(was, d2, q->k) : -melt8(-was, q->how == CLAY_CUT ? d : -d, q->k);
        if (soft) {
            if (q->is != PIECE_CLOSE) under = d;
            bare[top] = q->how == CLAY_JOIN ? melt8(bare[top], under, q->k) : -melt8(-bare[top], q->how == CLAY_CUT ? under : -under, q->k);
        }
        if (!many) continue;
        // How much of the skin here is this piece's.
        float k = mostf(q->k * 0.5f, 1e-5f);
        F8 s = (q->how == CLAY_JOIN ? was - d : d2 - was) / (2.f * k) + 0.5f;
        s = min8(max8(s, ALL8(0.f)), ALL8(1.f));
        for (int m = 0; m < many; m++) got[top][m] += ((q->how == CLAY_JOIN && of ? max8(of[m], ALL8(m == q->mark ? 1.f : 0.f)) : ALL8(m == q->mark ? 1.f : 0.f)) - got[top][m]) * s;
    }
    *out = on[0];
    for (int k = 0; k < many; k++) marks[k] = got[0][k];
}
HOT void clay_hard_body(const ClayField *f, const ClayTold *told, size_t n, const Clay8 *p, F8 *out, F8 *marks, int many) { all_eight(f, told, n, p, out, marks, many, false); }
HOT void clay_soft_body(const ClayField *f, const ClayTold *told, size_t n, const Clay8 *p, F8 *out, F8 *marks, int many) { all_eight(f, told, n, p, out, marks, many, true); }
TWICE(clay_hard, (const ClayField *f, const ClayTold *told, size_t n, const Clay8 *p, F8 *out, F8 *marks, int many), (f, told, n, p, out, marks, many))
TWICE(clay_soft, (const ClayField *f, const ClayTold *told, size_t n, const Clay8 *p, F8 *out, F8 *marks, int many), (f, told, n, p, out, marks, many))
void clay_eight(const ClayField *f, const ClayTold *told, size_t n, const Clay8 *p, F8 *out, F8 *marks, int many) { (f->soft ? clay_soft : clay_hard)(f, told, n, p, out, marks, many); }

// ---- which are felt where
static float off_box(V3 p, Box3 b) { V3 d = v3(0.f, 0.f, 0.f); for (int k = 0; k < 3; k++) d.c[k] = mostf(mostf(b.lo.c[k] - p.c[k], p.c[k] - b.hi.c[k]), 0.f); return len(d); }
void clay_binned(ClayField *f, Box3 all, float slack) {
    ClayBins *b = &f->bins;
    if (!b->cell) {
        float l = 0.f;
        for (int k = 0; k < 3; k++) l = mostf(l, all.hi.c[k] - all.lo.c[k]);
        *b = (ClayBins){.lo = all.lo, .size = mostf(l / 48.f, slack), .slack = slack};
        b->cells = 1;
        for (int k = 0; k < 3; k++) { b->n[k] = (int)((all.hi.c[k] - all.lo.c[k]) / b->size) + 1; b->cells *= (size_t)b->n[k]; }
        size_t cap = 0;
        b->cell = mem_grow(f->mem, NULL, &cap, b->cells, sizeof *b->cell);
    }
    for (; b->done < f->pieces.n; b->done++) {
        const ClayPiece *q = &f->pieces.p[b->done];
        int lo[3], hi[3];
        bool every = q->is == PIECE_OPEN || q->is == PIECE_CLOSE || q->how == CLAY_KEEP;
        const float off = b->slack + (q->is == PIECE_DAB ? 0.f : f->lift);
        for (int k = 0; k < 3; k++) {
            lo[k] = every ? 0 : (int)withinf((q->box.lo.c[k] - off - b->lo.c[k]) / b->size, 0.f, (float)b->n[k] - 0.5f);
            hi[k] = every ? b->n[k] - 1 : (int)withinf((q->box.hi.c[k] + off - b->lo.c[k]) / b->size, 0.f, (float)b->n[k] - 0.5f);
        }
        for (int z = lo[2]; z <= hi[2]; z++) for (int y = lo[1]; y <= hi[1]; y++) for (int x = lo[0]; x <= hi[0]; x++) PUSH(f->mem, b->cell[((size_t)z * (size_t)b->n[1] + (size_t)y) * (size_t)b->n[0] + (size_t)x], b->done);
    }
}
/// Puts a piece on the list if it is felt there, with the segments that are.
static void felt(const ClayField *f, Mem *mem, uint32_t id, V3 at, float r, ClayTolds *out) {
    const ClayPiece *q = &AT(f->pieces, id);
    ClayTold t = {.piece = id, .from = q->from, .to = q->to};
    if (q->is == PIECE_OPEN || q->is == PIECE_CLOSE) {
        // A body of its own with nothing here is not opened at all.
        if (q->is == PIECE_CLOSE && out->n && f->pieces.p[out->p[out->n - 1].piece].is == PIECE_OPEN && q->how != CLAY_KEEP) { out->n--; return; }
        PUSH(mem, *out, t);
        return;
    }
    if (q->is != PIECE_DAB) r += f->lift;
    if (q->how != CLAY_KEEP && off_box(at, q->box) > r) return;
    if (q->is == PIECE_LIMB || q->is == PIECE_DAB) {
        uint32_t a = q->to, z = q->from;
        for (uint32_t s = q->from; s < q->to; s++) {
            const ClaySeg *g = &f->segs.p[s];
            V3 e = sub(g->b, g->a), d = sub(at, g->a);
            float u = withinf(dot(d, e) * g->over, 0.f, 1.f), far = len(sub(d, mul(e, u))) - (q->is == PIECE_DAB ? mostf(g->rx[0], g->rx[1]) * 1.42f + q->k : mostf(mostf(g->rx[0], g->rx[1]), mostf(g->ry[0], g->ry[1])) * 1.1f + q->k + q->deep + q->more + g->off);
            if (far > r) continue;
            if (s < a) a = s;
            z = s + 1;
        }
        if (a >= z) return;
        t.from = a; t.to = z;
    }
    PUSH(mem, *out, t);
}
void clay_felt(const ClayField *f, Mem *mem, V3 at, float r, uint32_t first, bool bare, ClayTolds *out) {
    const ClayBins *b = &f->bins;
    size_t c = 0;
    out->n = 0;
    for (int k = 2; k >= 0; k--) c = c * (size_t)b->n[k] + (size_t)withinf((at.c[k] - b->lo.c[k]) / b->size, 0.f, (float)b->n[k] - 0.5f);
    const Ids *l = &b->cell[c];
    for (size_t i = 0; i < l->n; i++) {
        PieceIs is = AT(f->pieces, l->p[i]).is;
        if (l->p[i] >= first && is != PIECE_GONE && !(bare && is == PIECE_DAB)) felt(f, mem, l->p[i], at, r, out);
    }
}
void clay_fewer(const ClayField *f, Mem *mem, const ClayTolds *of, V3 at, float r, ClayTolds *out) {
    out->n = 0;
    for (size_t i = 0; i < of->n; i++) { const size_t was = out->n; felt(f, mem, of->p[i].piece, at, r, out); if (out->n > was) out->p[out->n - 1].near = of->p[i].near; }
}
float clay_at(const ClayField *f, Mem *own, ClayTolds *room, V3 p, uint32_t first, float r, float step, V3 *way) {
    clay_felt(f, own, p, r, first, true, room);
    Clay8 at;
    F8 d;
    for (int k = 0; k < 3; k++) { at.c[k] = ALL8(p.c[k]); at.c[k][1 + 2 * k] += step; at.c[k][2 + 2 * k] -= step; }
    clay_eight(f, room->p, room->n, &at, &d, NULL, 0);
    if (way) *way = v3((d[1] - d[2]) / (2.f * step), (d[3] - d[4]) / (2.f * step), (d[5] - d[6]) / (2.f * step));
    return d[0];
}
/// A triangle, or the pieces of a long thin one: what is nearest on such a one is lost in the last bits of its numbers. Without width it says nothing
/// that those beside it do not.
static void cut_up(Mem *mem, const Tri3 *of, uint32_t which, int deep, Tri3s *out, Ids *from) {
    float l[3];
    int k = 0;
    for (int e = 0; e < 3; e++) { V3 d = sub(of->p[(e + 1) % 3], of->p[e]); l[e] = dot(d, d); if (l[e] > l[k]) k = e; }
    float area = len(cross(sub(of->p[1], of->p[0]), sub(of->p[2], of->p[0])));
    if (!(area > 1e-5f * l[k])) return;
    if (deep == 9 || area > 0.1f * l[k]) { PUSH(mem, *out, *of); PUSH(mem, *from, which); return; }
    V3 a = of->p[k], b = of->p[(k + 1) % 3], c = of->p[(k + 2) % 3], mid = mul(add(a, b), 0.5f);
    cut_up(mem, &(Tri3){{a, mid, c}}, which, deep + 1, out, from);
    cut_up(mem, &(Tri3){{mid, b, c}}, which, deep + 1, out, from);
}
ClayBody *clay_body(Mem *mem, V3s p, Tris tris, unsigned threads) {
    size_t cap = 0;
    ClayBody *b = mem_grow(mem, NULL, &cap, 1, sizeof *b);
    Tri3s t = {0};
    for (size_t i = 0; i < tris.n; i++) {
        Tri3 one;
        for (int k = 0; k < 3; k++) one.p[k] = AT(p, tris.p[i].v[k]);
        cut_up(mem, &one, (uint32_t)i, 0, &t, &b->from);
    }
    b->tree = bvh_new(mem, t, threads);
    b->wide = bvh_wide(mem, &b->tree, threads);
    b->tris = tris;
    b->p = p;
    Box3 box = bvh_box(&b->tree);
    b->lo = box.lo; b->hi = box.hi;
    return b;
}

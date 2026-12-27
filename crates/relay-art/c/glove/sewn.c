// A glove put together, laid out: its sheet, the pieces and the hems on it, its seams, and a cuff of its own. The C of `sewn`, `flared` and `ribbed`
// of src/rig/glove.rs.
#include "glove/in.h"

#define FLAT 0.075f              /* what share of a flared cuff lies on the glove, to be sewn to it */

/// What its lines are said by.
typedef struct { const Laid *l; const Design *d; const Shape *f; float k, end; bool bare; } Lines;
#define LINE(name) static float name(const void *of, V3 p)
#define THIS const Lines *w = of; const Laid *l = w->l; const float k = w->k
/// Which finger's skin is under a place, -1 for none, and how far along it that is.
static int on_finger(const Laid *l, V3 p, float *along) {
    const int i = glove_finger(l, p);
    if (i < 0 || !SPOT(l->tubes, i).is) return -1;
    *along = glove_near(&SPOT(l->tubes, i), p).along;
    return i;
}
LINE(ends) {
    THIS;
    const float arm = p.c[1] + w->end;
    if (!w->bare || arm < 0.02f * k) return arm;
    float along;
    const int i = on_finger(l, p, &along);
    return i >= 0 && along > 0.012f * k ? leastf(glove_stop(l, (size_t)i, w->d->fingers) - along, 0.02f * k) : 0.02f * k;
}
static float back_of(const Laid *l, V3 p) { return p.c[2] - glove_middle(l, p.c[1]).c[1]; }
/// Half as wide as the hand is, and its middle.
static V2 half(const Laid *l, float y) {
    const float a = l->row[0].c[0], b = SPOT(l->row, l->rows - 1).c[0], t = ease(y / l->limb.to);
    return (V2){{(b - a) / 2.f * t + 0.024f * l->k * (1.f - t), (a + b) / 2.f * t}};
}
LINE(hem) { const Lines *w = of; return -(p.c[1] + w->d->cuff) + 0.0105f * w->k; }
LINE(inside) {
    THIS;
    const V2 h = half(l, p.c[1]);
    float e = least_(p.c[1] - 0.010f * k, glove_knuckle(l, p.c[0]) - 0.002f * k - p.c[1], 0.016f * k);
    e = least_(e, h.c[0] - 0.003f * k - fabsf(p.c[0] - h.c[1]), 0.020f * k);
    return least_(least_(e, -0.004f * k - back_of(l, p), 0.003f * k), (l->tubes[0].is ? glove_near(&l->tubes[0], p).d : 1.f) - 0.007f * k, 0.012f * k);
}
LINE(guard) {
    THIS;
    const V2 h = half(l, p.c[1]);
    const float y = p.c[1] - glove_knuckle(l, p.c[0]), e = least_(y + 0.017f * k, 0.009f * k - y, 0.010f * k);
    return least_(least_(e, h.c[0] + 0.001f * k - fabsf(p.c[0] - h.c[1]), 0.010f * k), back_of(l, p) - 0.003f * k, 0.004f * k);
}
#define SEW (0.0021f * w->k)
LINE(hem_in) { const Lines *w = of; return hem(of, p) - SEW; }
LINE(inside_in) { const Lines *w = of; return inside(of, p) - SEW; }
LINE(guard_in) { const Lines *w = of; return guard(of, p) - SEW; }
/// Where the thumb is set in: as near to it as to the palm.
LINE(set_in) {
    THIS;
    const Tube *t = &l->tubes[0];
    const TubeNear n = glove_near(t, p);
    if (p.c[1] < 0.006f * k || n.d > w->d->thick + 0.010f * k) return -0.01f * k;
    if (n.along > t->long_ * 0.62f) return 0.01f * k;
    V3 way;
    return glove_palm(w->f, p, &way) + w->d->thick - n.d - 0.0015f * k;
}

// ---- cuffs of their own
/// A ring of places on a cuff, each with the one it goes by; and what joins it to the one before: of what it is, and whether that is an inner side.
typedef struct { Ids at; FittedOf of; bool inner; } Ring;
LIST(Ring, RingRows);
/// Rings of as many points each, joined up into one tube.
static void joined(Mem *m, FittedBits *o, RingRows all) {
    for (size_t j = 1; j < all.n; j++) {
        const Ring a = AT(all, j - 1), b = AT(all, j);
        const size_t n = b.at.n;
        for (size_t i = 0; i < n; i++) {
            const size_t i2 = (i + 1) % n;
            // Wound so that its outer side looks out when the rows go up the arm.
            fitted_tri(m, o, (Tri){{AT(a.at, i), AT(b.at, i), AT(b.at, i2)}}, b.of, b.inner);
            fitted_tri(m, o, (Tri){{AT(a.at, i), AT(b.at, i2), AT(a.at, i2)}}, b.of, b.inner);
        }
    }
}
float glove_opens(float flare, float t) { t = withinf((t - FLAT) / (1.f - FLAT), 0.f, 1.f); return flare * (0.10f * ease(t / 0.12f) + 0.90f * powf(t, 1.35f)); }
enum { FUNNEL = 36, RIBS = 104 };
typedef struct { Mem *m, *own; FittedBits *o; const Laid *l; const Design *d; RingRows all; float from, to; } Cuff;
/// A place of a flared one, `s` of the way up it. Longer on the back of the arm than inside it.
static V3 funnel(const Cuff *w, float s, float out, float dy, size_t i, V3 *by) {
    const float a = (float)i / (float)FUNNEL * TAU_, y = w->from + (w->to * (1.f + 0.07f * cosf(a)) - w->from) * s;
    V3 p = glove_round(w->l, y, a, w->d->thick + glove_opens(w->d->flare, s) + out);
    p.c[1] += dy;
    if (by) *by = glove_round(w->l, y, a, 0.f);
    return p;
}
static void funnel_ring(Cuff *w, float s, float out, float dy, FittedOf of, bool inner) {
    Ring r = {.of = of, .inner = inner};
    for (size_t i = 0; i < FUNNEL; i++) { V3 by; const V3 p = funnel(w, s, out, dy, i, &by); const uint32_t v = fitted_point(w->m, w->o, p, by, 0.f); PUSH(w->own, r.at, v); }
    PUSH(w->own, w->all, r);
}
static void funnel_sewn(Cuff *w, float s, float out, float dy) {
    // Out from the arm's middle, and a little back as it opens.
    const float k = w->l->k;
    FittedSpots way = {0};
    for (size_t i = 0; i <= FUNNEL; i++) {
        const V3 p = funnel(w, s, out, dy, i % FUNNEL, NULL);
        const V2 c = glove_middle(w->l, p.c[1]);
        PUSH(w->own, way, ((FittedSpot){p, unit(v3(p.c[0] - c.c[0], 0.25f * w->d->flare / w->d->cuff, p.c[2] - c.c[1]))}));
    }
    fitted_stitches(w->m, w->o, way, 0.0032f * k, 0.0016f * k, 0.0005f * k, 0.f);
}
/// The stiff cuff of a gauntlet: over the glove at the wrist, open like a funnel, with a band along its edge.
static void flared(Cuff *w) {
    const float k = w->l->k, from = 0.004f * k, to = -w->d->cuff, t = w->d->hem * 1.25f, edge = 1.f - 0.016f * k / (from - to), h = t + 0.0011f * k;
    w->from = from;
    w->to = to;
    // Its lower edge, turned in.
    funnel_ring(w, 0.f, -0.3f * t, 0.f, FIT_UPPER, false);
    funnel_ring(w, 0.f, 0.35f * t, 0.0016f * k, FIT_UPPER, false);
    funnel_ring(w, 0.f, t, 0.0006f * k, FIT_UPPER, false);
    const size_t many = place((double)withinf(ceilf((from - to) / (0.017f * k)), 4.f, 14.f));
    for (size_t i = 0; i <= many; i++) funnel_ring(w, FLAT + (edge - FLAT) * (float)i / (float)many, t, 0.f, FIT_UPPER, false);
    // The band stands a little over it and goes round its edge.
    funnel_ring(w, edge, h, -0.0004f * k, FIT_TRIM, false);
    funnel_ring(w, (edge + 1.f) / 2.f, h, 0.f, FIT_TRIM, false);
    funnel_ring(w, 1.f, h - 0.0004f * k, 0.f, FIT_TRIM, false);
    funnel_ring(w, 1.f, t * 0.55f, -0.0014f * k, FIT_TRIM, false);
    funnel_ring(w, 1.f, 0.f, -0.0002f * k, FIT_TRIM, false);
    funnel_ring(w, edge, -0.0005f * k, 0.f, FIT_TRIM, true);
    for (size_t i = many; i-- > 0;) funnel_ring(w, edge * (float)i / (float)many, 0.f, 0.f, FIT_LINING, true);
    joined(w->m, w->o, w->all);
    if (!w->d->stitch) return;
    funnel_sewn(w, 0.0030f * k / (from - to), t, 0.f);
    funnel_sewn(w, 0.0054f * k / (from - to), t, 0.f);
    funnel_sewn(w, edge, h, -0.0026f * k);
}
static void ribbed_ring(Cuff *w, float s, float out, float rib, FittedOf of, bool inner) {
    static const float RIB[4] = {0.f, 0.8f, 1.f, 0.8f};
    Ring r = {.of = of, .inner = inner};
    for (size_t i = 0; i < RIBS; i++) {
        const float a = (float)i / (float)RIBS * TAU_, y = w->from + (w->to - w->from) * s;
        const V3 p = glove_round(w->l, y, a, out + RIB[i % 4] * rib + w->d->flare * s);
        const uint32_t v = fitted_point(w->m, w->o, p, glove_round(w->l, y, a, 0.f), 0.f);
        PUSH(w->own, r.at, v);
    }
    PUSH(w->own, w->all, r);
}
/// A knitted cuff: ribs up the arm, a little tighter than the mitten.
static void ribbed(Cuff *w) {
    const float k = w->l->k, t = 0.0021f * k, from = 0.016f * k, to = -w->d->cuff;
    w->from = from;
    w->to = to;
    const size_t many = place((double)withinf(ceilf((from - to) / (0.012f * k)), 4.f, 14.f));
    // Fuller just below the mitten's edge, which draws it in.
    for (size_t i = 0; i < many; i++) {
        const float s = (float)i / (float)many, y = from + (to - from) * s;
        ribbed_ring(w, s, t * (0.4f + 0.6f * ease((0.004f * k - y) / (0.016f * k))) + 0.0014f * k * ease((-0.004f * k - y) / (0.012f * k)), 0.0019f * k, FIT_TRIM, false);
    }
    ribbed_ring(w, 0.985f, t + 0.0014f * k, 0.0019f * k, FIT_TRIM, false);
    ribbed_ring(w, 1.f, t * 0.6f + 0.0014f * k, 0.0010f * k, FIT_TRIM, false);
    ribbed_ring(w, 1.f, 0.0008f * k, 0.f, FIT_TRIM, false);
    ribbed_ring(w, 0.6f, 0.0006f * k, 0.f, FIT_LINING, true);
    joined(w->m, w->o, w->all);
}

// ---- a strap round the wrist, buckled on its back
enum { ROUND = 64 };
typedef struct { const Shape *f; float y; V2 even[ROUND + 1]; } Wrist;
static FittedSpot wrist_at(const Wrist *w, float a, float x) {
    const FittedSpot s = glove_onto(w->f, glove_round(w->f->l, w->y + x, a, w->f->d->thick));
    return (FittedSpot){s.at, unit(v3(s.out.c[0], s.out.c[1] * 0.4f, s.out.c[2]))};
}
static FittedSpot wrist_on(const void *of, float u, float x) { const Wrist *w = of; return wrist_at(w, fitted_turn((V2s){(V2 *)(uintptr_t)w->even, ROUND + 1, ROUND + 1}, remf(u, 1.f)), x); }
static void strap(Mem *m, FittedBits *o, const Shape *f, uint32_t i) {
    const float k = f->l->k;
    Wrist w = {.f = f, .y = -0.012f * k - (float)i * 0.026f * k};
    for (int j = 1; j <= ROUND; j++) { const float a = (float)j / 64.f * TAU_; w.even[j] = (V2){{w.even[j - 1].c[0] + len(sub(wrist_at(&w, a, 0.f).at, wrist_at(&w, w.even[j - 1].c[1], 0.f).at)), a}}; }
    const float long_ = w.even[ROUND].c[0];
    float shut = 0.95f;
    for (int j = 0; j <= ROUND; j++) if (w.even[j].c[1] >= TAU_ * 0.96f) { shut = w.even[j].c[0] / long_; break; }
    fitted_strap(m, o, k * 0.82f, &(FittedTrack){.on = {&w, wrist_on}, .length = long_, .ring = true, .shut = shut}, 0.0145f * k, 0.0034f * k, true, f->d->stitch);
}

// ---- seams along the fingers' backs, round their ends
static FittedSpot beside(const Shape *f, const Tube *t, float s, float h) {
    const TubeSpot c = glove_place(t, s);
    return glove_onto(f, add(c.at, mul(unit(add(mul(t->side, h * 0.93f), mul(t->back, 0.37f))), c.r + f->d->thick)));
}
static void finger_sewn(Mem *m, FittedBits *o, const Shape *f, size_t i, bool bare) {
    enum { STEPS = 14 };
    const Tube *t = &SPOT(f->l->tubes, i);
    const float k = f->l->k, from = i == 0 ? t->long_ * 0.42f : 0.021f * k, to = bare ? glove_stop(f->l, i, f->d->fingers) - 0.0045f * k : t->far[TUBE - 1];
    FittedSpot w[2 * (STEPS + 1) + 7];
    size_t n = 0;
#define STITCH() do { fitted_stitches(m, o, (FittedSpots){w, n, n}, 0.0027f * k, 0.0015f * k, 0.00042f * k, 0.f); n = 0; } while (0)
#define ALONG(h, j) do { SPOT(w, n) = beside(f, t, from + (to - from) * (float)(j) / (float)STEPS, h); n++; } while (0)
    for (int j = 0; j <= STEPS; j++) ALONG(1.f, j);
    if (bare) { STITCH(); for (int j = 0; j <= STEPS; j++) ALONG(-1.f, j); STITCH(); return; }
    const TubeSpot c = glove_place(t, to);
    for (int j = 1; j < 8; j++) {
        const float a = (float)j / 8.f * TAU_ / 2.f;
        SPOT(w, n) = glove_onto(f, add(c.at, mul(unit(add(add(mul(t->side, cosf(a) * 0.93f), mul(c.ahead, sinf(a) * 0.93f)), mul(t->back, 0.37f))), c.r + f->d->thick)));
        n++;
    }
    for (int j = STEPS; j >= 0; j--) ALONG(-1.f, j);
    STITCH();
}
/// A ridge down the back, from between two knuckles.
typedef struct { const Shape *f; float from[2], to[2]; } Ridge;
static FittedSpot ridge_on(const void *of, float u, float x) {
    const Ridge *r = of;
    const float q = r->from[0] + (r->to[0] - r->from[0]) * u + x, y = r->from[1] + (r->to[1] - r->from[1]) * u;
    return glove_onto(r->f, v3(q, y, glove_middle(r->f->l, y).c[1] + 0.02f * r->f->l->k));
}
static float ridge_wide(const void *of, float u) { return 0.0024f * ((const Ridge *)of)->f->l->k * (1.f - 0.75f * ease((u - 0.75f) / 0.25f)); }
static void ridge(Mem *m, FittedBits *o, const Shape *f, V2 p, V2 q) {
    const float k = f->l->k;
    const V3 a = lerp(v3(p.c[0], p.c[1], 0.f), v3(q.c[0], q.c[1], 0.f), 0.5f);
    const V2 c = glove_middle(f->l, a.c[1]);
    Ridge r = {.f = f, .from = {a.c[0], a.c[1] - 0.006f * k}};
    r.to[0] = r.from[0] + (c.c[0] - r.from[0]) * 0.42f;
    r.to[1] = r.from[1] - 0.052f * k;
    fitted_band(m, o, k, &(FittedBand){.on = {&r, ridge_on}, .wide = {&r, ridge_wide}, .high = 0.0009f * k, .thick = 0.0012f * k, .many = 12, .ring = false}, FIT_UPPER, false);
    for (int e = 0; e < 2; e++) {
        FittedSpot w[17];
        for (int i = 0; i <= 16; i++) w[i] = ridge_on(&r, (float)i / 16.f, (e ? 1.f : -1.f) * 0.0028f * k);
        fitted_stitches(m, o, (FittedSpots){w, 17, 17}, 0.0026f * k, 0.0014f * k, 0.0004f * k, 0.f);
    }
}

// ---- the whole
typedef struct { const Shape *f; const V3 *at; FittedSpot *to; } Pushing;
static void push_some(void *of, size_t from, size_t to) { const Pushing *w = of; for (size_t i = from; i < to; i++) w->to[i] = glove_onto(w->f, w->at[i]); }
/// The way out of the glove at its edge.
static V3 out_there(const Laid *l, V3 p) {
    if (p.c[1] < 0.f) return v3(0.f, -1.f, 0.f);
    float along;
    const int i = on_finger(l, p, &along);
    return i < 0 ? v3(0.f, 1.f, 0.f) : glove_place(&SPOT(l->tubes, i), along).ahead;
}
/// An edge folded in: thick to the eye, and no way to see out from under.
static void folded(Mem *m, FittedBits *o, const Shape *f, const Sheet *s, const FittedSpot *pushed, Ids r) {
    static const float FOLD[4][2] = {{0.45f, 0.25f}, {0.45f, 0.75f}, {0.f, 1.f}, {0.f, 1.12f}};
    const Laid *l = f->l;
    const float k = l->k, t = f->d->hem, first = pushed[AT(r, 0)].at.c[1], long_ = first < 0.f ? 0.020f * k : 0.009f * k;
    Mem own;
    mem_open(&own);
    V3s way = {0};
    Ids last = {0};
    for (size_t i = 0; i < r.n; i++) { PUSH(&own, way, out_there(l, pushed[AT(r, i)].at)); PUSH(&own, last, AT(r, i)); }
    for (int j = 0; j < 4; j++) {
        Ids next = {0};
        for (size_t i = 0; i < r.n; i++) {
            const uint32_t v = AT(r, i);
            const float h = AT(s->up, v);
            // Inside it goes along with the sheet, which may narrow there.
            const FittedSpot p = j == 3 ? glove_onto(f, sub(pushed[v].at, mul(AT(way, i), long_))) : pushed[v];
            const uint32_t w = fitted_point(m, o, add(add(p.at, mul(p.out, h - (t + h) * FOLD[j][1])), mul(AT(way, i), t * FOLD[j][0])), p.at, 0.f);
            PUSH(&own, next, w);
        }
        const FittedOf of = j == 3 ? FIT_LINING : AT(o->of, 0);
        for (size_t i = 0; i < r.n; i++) {
            const size_t i2 = (i + 1) % r.n;
            fitted_tri(m, o, (Tri){{AT(last, i2), AT(last, i), AT(next, i)}}, of, j == 3);
            fitted_tri(m, o, (Tri){{AT(last, i2), AT(next, i), AT(next, i2)}}, of, j == 3);
        }
        last = next;
    }
    if (f->d->stitch && first > 0.f) {
        // A hem sewn a little in from it.
        FittedSpots w = {0};
        for (size_t i = 0; i < r.n; i++) PUSH(&own, w, glove_onto(f, sub(pushed[AT(r, i)].at, mul(AT(way, i), 0.0032f * k))));
        const FittedSpot again = AT(w, 0);
        PUSH(&own, w, again);
        fitted_stitches(m, o, w, 0.0026f * k, 0.0014f * k, 0.00042f * k, 0.f);
    }
    mem_close(&own);
}
bool glove_sewn(Mem *m, const Laid *l, const Design *d, unsigned threads, FittedBits *o, size_t *sheet, const char **why) {
    const float k = l->k;
    Shape f = {.l = l, .d = d};
    if (d->mitt) {
        const Tube *last = NULL;
        for (size_t i = 1; i < 5; i++) {
            const Tube *t = &l->tubes[i];
            if (!t->is) continue;
            if (last) {
                Tube w = {.is = true, .long_ = (last->long_ + t->long_) / 2.f, .back = last->back, .side = last->side};
                for (int j = 0; j < TUBE; j++) { w.at[j] = lerp(last->at[j], t->at[j], 0.5f); w.r[j] = (last->r[j] + t->r[j]) / 2.f; w.far[j] = (last->far[j] + t->far[j]) / 2.f; }
                SPOT(f.more, f.many) = w;
                f.many++;
            }
            last = t;
        }
    }
    Mem own;
    mem_open(&own);
    // Under a cuff of its own it ends a little up the arm.
    const Lines w = {.l = l, .d = d, .f = &f, .k = k, .end = d->end == GLOVE_HEM ? d->cuff : d->end == GLOVE_FLARED ? 0.030f * k : 0.004f * k, .bare = d->fingers < 0.93f && !d->mitt};
    Sheet s;
    if (!glove_sheet(&own, &f, -w.end - 2.5f * d->cell, threads, &s, why)) { mem_close(&own); return false; }
#define G(x) ((Cut){&w, x})
    // ---- where it ends: on the arm, and on the fingers it leaves bare
    const Rings rings = glove_keep(&own, &s, G(ends));
    // ---- patches
    struct { Rows of; float h; } seams[4];
    size_t n = 0;
#define SEAM(x, high) do { SPOT(seams, n).of = glove_lines(&own, &s, G(x)); SPOT(seams, n).h = high; n++; } while (0)
    if (d->end == GLOVE_HEM) {
        glove_piece(&own, &s, G(hem), 0.0006f * k, FIT_TRIM);
        if (d->stitch) SEAM(hem_in, 0.0006f * k);
    }
    if (d->pads) {
        glove_piece(&own, &s, G(inside), 0.0010f * k, FIT_TRIM);
        glove_piece(&own, &s, G(guard), 0.0018f * k, FIT_TRIM);
        if (d->stitch) { SEAM(inside_in, 0.0010f * k); SEAM(guard_in, 0.0018f * k); }
    }
    *o = (FittedBits){0};
    FittedSpots pushed = {0};
    SIZED(&own, pushed, s.at.n);
    share(s.at.n, 64, threads, push_some, &(Pushing){&f, s.at.p, pushed.p});
    for (size_t i = 0; i < pushed.n; i++) { const FittedSpot p = AT(pushed, i); fitted_point(m, o, add(p.at, mul(p.out, AT(s.up, i))), p.at, 0.f); }
    for (size_t t = 0; t < s.tris.n; t++) fitted_tri(m, o, AT(s.tris, t), AT(s.of, t), false);
    for (size_t i = 0; i < rings.n; i++) folded(m, o, &f, &s, pushed.p, AT(rings, i));
    if (d->stitch && !d->mitt) {
        for (size_t i = 0; i < 5; i++) if (l->tubes[i].is) finger_sewn(m, o, &f, i, w.bare);
        // Three ridges down the back, from between the knuckles.
        if (!d->pads) for (size_t i = l->rows; i-- > 1;) ridge(m, o, &f, SPOT(l->row, i - 1), SPOT(l->row, i));
        if (l->tubes[0].is) SEAM(set_in, 0.f);
    }
    for (size_t i = 0; i < n; i++) for (size_t j = 0; j < SPOT(seams, i).of.n; j++) {
        const V3s line = AT(SPOT(seams, i).of, j);
        FittedSpots way = {0};
        for (size_t v = 0; v < line.n; v++) { const FittedSpot p = glove_onto(&f, AT(line, v)); PUSH(&own, way, ((FittedSpot){add(p.at, mul(p.out, SPOT(seams, i).h)), p.out})); }
        fitted_stitches(m, o, way, 0.0028f * k, 0.0015f * k, 0.00044f * k, 0.f);
    }
    Cuff c = {.m = m, .own = &own, .o = o, .l = l, .d = d};
    if (d->end == GLOVE_FLARED) flared(&c); else if (d->end == GLOVE_RIBBED) ribbed(&c);
    for (uint32_t i = 0; i < d->straps; i++) strap(m, o, &f, i);
    *sheet = pushed.n;
    mem_close(&own);
    return true;
}

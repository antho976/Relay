// Sandals: a bed the bare foot stands on, and straps drawn taut over the skin itself. One with a high heel is made on the flat foot like any other
// shoe, straps and all, and bent with it. The C of src/rig/shoe/sandal.rs.
#include "shoe/in.h"

/// How finely the skin under a strap is felt, round it and across it.
enum { ROUND = 72, ACROSS = 5, EVEN = 96 };
/// A strap's own surface: the skin cut by a few planes beside each other, each cut drawn taut: for each a ring of places, by the angle from its front or
/// top. `even`: how far along it each angle is; low: its lowest place, where it goes into the sole.
typedef struct { V3 rows[ACROSS][ROUND]; V3 mid, up; float half, k, low; V2 even[EVEN + 1]; bool ring; } Taut;

/// The place a ray meets the skin at, or what there is without.
static float felt(const Bvh *skin, V3 o, V3 d, float far, float from, float none) { Hit h; return bvh_ray(skin, o, d, far, &h) ? from - h.t : none; }

typedef struct { float x, y; uint32_t i; } Corner;
static int by_place(const void *a, const void *b) {
    const Corner *p = a, *q = b;
    const int32_t x = rank(p->x), y = rank(q->x), z = rank(p->y), w = rank(q->y);
    return x != y ? (x < y ? -1 : 1) : z != w ? (z < w ? -1 : 1) : p->i < q->i ? -1 : p->i > q->i;
}
static float turning(V2 a, V2 b, V2 c) { return (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]); }
/// A ring of distances with its hollows spanned, as a band drawn tight round it spans them.
static void tighten(const float r[ROUND], float out[ROUND]) {
    Corner order[ROUND];
    V2 hull[2 * ROUND + 2];
    size_t n = 0;
    for (uint32_t i = 0; i < ROUND; i++) { const float a = (float)i / (float)ROUND * TAU_; order[i] = (Corner){r[i] * sinf(a), r[i] * cosf(a), i}; }
    qsort(order, ROUND, sizeof *order, by_place);
    for (int pass = 0; pass < 2; pass++) {
        const size_t from = n;
        for (size_t j = 0; j < ROUND; j++) {
            const Corner c = order[pass ? ROUND - 1 - j : j];
            const V2 p = {{c.x, c.y}};
            while (n >= from + 2 && turning(SPOT(hull, n - 2), SPOT(hull, n - 1), p) <= 0.f) n--;
            SPOT(hull, n) = p;
            n++;
        }
        n--;
    }
    for (int i = 0; i < ROUND; i++) {
        const float w = (float)i / (float)ROUND * TAU_, s = sinf(w), c = cosf(w);
        float far = r[i];
        for (size_t j = 0; j < n; j++) {
            const V2 a = SPOT(hull, j), b = SPOT(hull, (j + 1) % n);
            const float d0 = b.c[0] - a.c[0], d1 = b.c[1] - a.c[1], det = s * -d1 + c * d0;
            if (fabsf(det) < 1e-12f) continue;
            const float t = (a.c[0] * -d1 + a.c[1] * d0) / det, u = (s * a.c[1] - c * a.c[0]) / det;
            if (t > 0.f && u >= -1e-4f && u <= 1.0001f) far = mostf(far, t);
        }
        out[i] = far;
    }
}
/// The planes go through `mid`, along x and `ahead`.
static Taut taut_new(const Bvh *skin, V3 mid, V3 ahead, float half, float k) {
    ahead = unit(ahead);
    // Across the strap: up the leg, or back along the foot.
    Taut t = {.mid = mid, .up = unit(v3(0.f, -ahead.c[2], ahead.c[1])), .half = half, .k = k};
    const float far = 0.10f * k;
    for (int j = 0; j < ACROSS; j++) {
        const V3 c = add(mid, mul(t.up, half * ((float)j / (float)(ACROSS - 1) * 2.f - 1.f)));
        float r[ROUND], to[ROUND];
        for (int i = 0; i < ROUND; i++) {
            const float w = (float)i / (float)ROUND * TAU_;
            // From outside in, or a hollow under the ankle's bones would end the ray too soon.
            const V3 d = add(v3(sinf(w), 0.f, 0.f), mul(ahead, cosf(w)));
            r[i] = felt(skin, add(c, mul(d, far)), mul(d, -1.f), far, far, 0.010f * k);
        }
        tighten(r, to);
        for (int i = 0; i < ROUND; i++) { const float w = (float)i / (float)ROUND * TAU_; t.rows[j][i] = add(c, add(v3(sinf(w) * to[i], 0.f, 0.f), mul(ahead, cosf(w) * to[i]))); }
    }
    return t;
}
static V3 taut_row(const Taut *t, size_t i, size_t j) { return SPOT(SPOT(t->rows, j), i % ROUND); }
static V3 taut_mix(const Taut *t, size_t i, size_t j, float v) { return lerp(taut_row(t, i, j), taut_row(t, i, j + 1), v); }
/// The place at an angle, `x` metres to a side, and the way out there.
static FittedSpot taut_at(const Taut *t, float a, float x) {
    const float y = withinf((x / t->half + 1.f) / 2.f * (float)(ACROSS - 1), 0.f, (float)(ACROSS - 1) - 1e-3f), u = remf(a / TAU_, 1.f) * (float)ROUND;
    const size_t j = place((double)floorf(y)), i = place((double)floorf(u));
    const float v = y - (float)j, w = u - (float)i;
#define Q(n) taut_mix(t, n, j, v)
    const V3 here = lerp(Q(i), Q(i + 1), w);
    // Its turn over three of the places, so that it has no corners.
    const V3 along = sub(lerp(Q(i + 1), Q(i + 2), w), lerp(Q(i + ROUND - 1), Q(i), w));
#undef Q
    const V3 n = cross(along, sub(taut_row(t, i, j + 1), taut_row(t, i, j))), out = sub(here, add(t->mid, mul(t->up, x)));
    return (FittedSpot){here, unit(dot(n, out) < 0.f ? mul(n, -1.f) : n)};
}
static FittedSpot taut_on(const void *of, float u, float x) {
    const Taut *t = of;
    u = t->ring ? remf(u, 1.f) : withinf(u, 0.f, 1.f);
    FittedSpot s = taut_at(t, fitted_turn((V2s){(V2 *)(uintptr_t)t->even, EVEN + 1, EVEN + 1}, u), x);
    s.at.c[2] = mostf(s.at.c[2], t->low);
    s.at = add(s.at, mul(s.out, 0.0004f * t->k));
    return s;
}
/// A way along it from one angle to another, or all round.
static FittedTrack taut_track(Taut *t, const float part[2], float low) {
    const float a = part ? part[0] : 0.f, b = part ? part[1] : TAU_;
    t->even[0] = (V2){{0.f, a}};
    V3 was = taut_at(t, a, 0.f).at;
    for (int i = 1; i <= EVEN; i++) { const float x = a + (b - a) * (float)i / 96.f; const V3 p = taut_at(t, x, 0.f).at; t->even[i] = (V2){{t->even[i - 1].c[0] + len(sub(p, was)), x}}; was = p; }
    const float long_ = t->even[EVEN].c[0];
    float shut = 0.7f;
    for (int i = 0; i <= EVEN; i++) if (t->even[i].c[1] >= 1.35f) { shut = t->even[i].c[0] / long_; break; }
    t->ring = !part;
    t->low = low;
    return (FittedTrack){.on = {t, taut_on}, .length = long_, .ring = t->ring, .shut = shut};
}
/// The angle to a side where it comes down to `z`.
static float taut_down(const Taut *t, float z, float side) {
    for (int i = 10; i <= 90; i++) { const float a = side * PI_ * (float)i / 100.f; if (taut_at(t, a, 0.f).at.c[2] < z) return a; }
    return side * PI_ * 0.8f;
}

/// What its straps are made with.
typedef struct { Mem *m; FittedBits *o; const Last *l; const Design *d; const Bvh *skin; float k; } With;
static float felt_top(const With *w, float y, float from) { return felt(w->skin, v3(shoe_middle(w->l, y, 0.f), y, from), v3(0.f, 0.f, -1.f), from, from, 0.06f * w->k); }
/// Over a big foot under a short leg the calf stands out as far as the instep: that is no upper side of a foot.
static float top(const With *w, float y) {
    const float most_ = w->l->foot.ankle.c[2] + 0.034f * w->k, z = felt_top(w, y, 0.3f * w->k);
    return z < most_ ? z : felt_top(w, y, most_);
}
/// Across the foot, from the bed on one side to the bed on the other.
static void across(const With *w, float s, float lean, float wide) {
    const float k = w->k, y = w->l->foot.long_ * s, z = top(w, y), sole = w->d->sole;
    Taut t = taut_new(w->skin, v3(shoe_middle(w->l, y, 0.f), y, sole + (z - sole) * 0.42f), v3(0.f, lean, 1.f), wide / 2.f, k);
    const float ends[2] = {taut_down(&t, sole + 0.001f * k, -1.f), taut_down(&t, sole + 0.001f * k, 1.f)};
    const FittedTrack track = taut_track(&t, ends, sole - 0.003f * k);
    fitted_strap(w->m, w->o, k, &track, wide, 0.0024f * k, false, w->d->stitch);
}
/// Up the back from the bed to a ring `t` round the leg.
static FittedSpot behind(const With *w, const Taut *t, float s) {
    const Foot *f = &w->l->foot;
    const float k = w->k, sole = w->d->sole, z = sole - 0.002f * k + (taut_at(t, PI_, 0.f).at.c[2] - sole) * s;
    V3 c;
    if (z > f->ankle.c[2]) c = shoe_foot_axis(f, z);
    else { const V3 h = shoe_foot_axis(f, f->ankle.c[2]); c = v3(h.c[0], leastf(h.c[1], 0.03f * k), mostf(z, sole + 0.004f * k)); }
    const float far = 0.18f * k;
    Hit h;
    const float y = bvh_ray(w->skin, v3(c.c[0] + 0.0006f * k, c.c[1] - far, c.c[2]), v3(0.f, 1.f, 0.f), far + 0.05f * k, &h) ? c.c[1] - far + h.t : c.c[1] - 0.03f * k;
    return (FittedSpot){v3(c.c[0], y, z), v3(0.f, -1.f, 0.f)};
}
/// Down the front from it to the strap over the instep.
static FittedSpot before(const With *w, const Taut *t, float s) {
    const Last *l = w->l;
    const V3 to = taut_at(t, 0.f, 0.f).at;
    const float k = w->k, y0 = l->foot.long_ * 0.53f, y1 = to.c[1], z1 = to.c[2], z0 = top(w, y0);
    // From the middle of the foot out to its upper side, by turns of the way there. Beside the middle, where a body's two halves meet and a ray may slip
    // through.
    const V3 c = v3(shoe_middle(l, y0, 0.f) + 0.0006f * k, y1 - 0.034f * k, z0 * 0.35f);
    const float p = atan2f(z0 - c.c[2], y0 - c.c[1]), q = atan2f(z1 - c.c[2], y1 - c.c[1]), a = p + (q - p) * s, far = 0.2f * k;
    const V3 dir = v3(0.f, cosf(a), sinf(a));
    const float hit = felt(w->skin, add(c, mul(dir, far)), mul(dir, -1.f), far, far, 0.04f * k);
    V3 at = add(c, mul(dir, hit));
    at.c[0] = shoe_middle(l, at.c[1], at.c[2]);
    return (FittedSpot){at, dir};
}
/// A strip taut along itself, its edges on the skin beside it.
enum { STRIP = 24 };
typedef struct { const Bvh *skin; float k; V3 own[STRIP + 1], out[STRIP + 1]; } Strip;
static FittedSpot strip_on(const void *of, float u, float x) {
    const Strip *t = of;
    const float k = t->k, s = withinf(u, 0.f, 1.f) * 24.f;
    const size_t i = least_of(place((double)floorf(s)), STRIP - 1);
    const V3 p = lerp(SPOT(t->own, i), SPOT(t->own, i + 1), s - (float)i), n = unit(lerp(SPOT(t->out, i), SPOT(t->out, i + 1), s - (float)i)), from = add(add(p, v3(x, 0.f, 0.f)), mul(n, 0.02f * k));
    // Never into the skin, nor away from it over a hollow; its edges go round with the leg a little.
    const float most_ = 0.02f * k + 0.45f * fabsf(x);
    Hit h;
    const V3 q = sub(from, mul(n, bvh_ray(t->skin, from, mul(n, -1.f), 0.04f * k, &h) ? leastf(h.t, most_) : most_));
    return (FittedSpot){add(q, mul(n, 0.0003f * k)), unit(add(n, v3(x / (0.030f * k), 0.f, 0.f)))};
}
static void strip(const With *w, const Taut *t, bool back, float wide) {
    Strip s = {.skin = w->skin, .k = w->k};
    for (int i = 0; i <= STRIP; i++) { const float u = (float)i / 24.f; const FittedSpot p = back ? behind(w, t, u) : before(w, t, u); s.own[i] = p.at; s.out[i] = p.out; }
    for (int times = 0; times < 6; times++) {
        V3 was[STRIP + 1];
        memcpy(was, s.own, sizeof was);
        for (int i = 1; i < STRIP; i++) { const float out = dot(sub(lerp(was[i - 1], was[i + 1], 0.5f), s.own[i]), s.out[i]); if (out > 0.f) s.own[i] = add(s.own[i], mul(s.out[i], out)); }
    }
    float long_ = -0.f;
    for (int i = 0; i < STRIP; i++) long_ += len(sub(s.own[i + 1], s.own[i]));
    fitted_strap(w->m, w->o, w->k, &(FittedTrack){.on = {&s, strip_on}, .length = long_, .ring = false, .shut = 0.5f}, wide, 0.0019f * w->k, false, w->d->stitch);
}

bool shoe_sandal(Mem *m, FittedBits *o, const Last *l, const Design *d, float high, Feet feet, ShoeSkins skins, unsigned threads, const char **why) {
    enum { FINE = 360, N = 72 };
    const Foot *f = &l->foot;
    const float k = f->k, a = l->y0, b = l->y1;
    Mem own;
    mem_open(&own);
    // ---- the bed, as wide as the foot: round from the toes by the outer side, on the last's own outline
    const V3 mid = v3(shoe_middle(l, (a + b) / 2.f, 0.f), (a + b) / 2.f, d->sole + 0.012f * k);
    V3 ring[FINE];
    float far[FINE + 1] = {0.f};
    for (int i = 0; i < FINE; i++) { const float w = (float)i / 360.f * TAU_; const V3 p = shoe_meet(l, mid, v3(sinf(w), cosf(w), 0.f), NULL, 0.19f * k); ring[i] = v3(p.c[0], p.c[1], d->sole); }
    for (int i = 0; i < FINE; i++) far[i + 1] = far[i] + len(sub(ring[(i + 1) % FINE], ring[i]));
    V3s line = {0};
    for (int i = 0; i < N; i++) {
        const float w = far[FINE] * (float)i / (float)N;
        const size_t j = between(PARTED((size_t)FINE + 1, x, SPOT(far, x) <= w), 1, FINE);
        V3 p = lerp(SPOT(ring, j - 1), SPOT(ring, j % FINE), (w - SPOT(far, j - 1)) / mostf(SPOT(far, j) - SPOT(far, j - 1), 1e-9f));
        // A foot stood up in one ends further ahead over its heel than one that lies flat.
        if (d->stands) p.c[1] = p.c[1] + 0.0075f * k * ease((a + 0.050f * k - p.c[1]) / (0.050f * k));
        PUSH(&own, line, p);
    }
    shoe_bed(m, o, l, d, line);
    if (d->stands) shoe_post(m, o, l, d, line);
    // ---- straps, over the skin of this leg and of the other that wears the same: a body of few triangles is not quite the same on both sides.
    // On big feet the other one is as near as this one's own side: what is over the middle is that one's.
    if (!skins.n) { *why = "it has no skin"; mem_close(&own); return false; }
    const Mesh *body = &skins.p[0]->mesh;
    const float side = shoe_foot_axis(f, 0.f).c[0];
    Tri3s tris = {0};
    for (size_t i = 0; i < feet.n; i++) {
        const Foot *x = &AT(feet, i);
        if (!shoe_foot_twin(x, f)) continue;
        const float s = foot_world(x, v3(0.f, 0.f, 0.f)).c[0];
        const bool turned = foot_flipped(x) != foot_flipped(f);
        for (size_t t = 0; t + 2 < body->corners.n; t += 3) {
            V3 p[3];
            bool on = true;
            for (size_t c = 0; c < 3; c++) { p[c] = AT(body->at, AT(body->corners, t + c)); on &= p[c].c[0] * s > 0.f; }
            if (!on) continue;
            for (int c = 0; c < 3; c++) { p[c] = foot_local(x, p[c]); on &= p[c].c[2] < f->knee.c[2] * 1.05f && fabsf(p[c].c[0] - side) < 0.11f * k && fabsf(p[c].c[1]) < 0.4f * k; }
            if (on) PUSH(&own, tris, turned ? ((Tri3){{p[0], p[2], p[1]}}) : ((Tri3){{p[0], p[1], p[2]}}));
        }
    }
    if (!tris.n) { *why = "no skin is on its feet"; mem_close(&own); return false; }
    const Bvh skin = bvh_new(&own, tris, threads);
    const With w = {m, o, l, d, &skin, k};
    const float wide = 0.0175f * k;
    const uint32_t many = d->straps;
    if (d->stands) {
        // Narrow ones: over the toes behind their tips, and over their roots, where the weight is.
        if (many >= 1) across(&w, 0.800f, 0.10f, wide * 0.62f);
        if (many >= 2) across(&w, 0.695f, 0.02f, wide * 0.62f);
    } else {
        if (many >= 1) across(&w, 0.675f, 0.06f, wide * 1.25f);
        if (many >= 2) across(&w, 0.545f, -0.16f, wide * 1.05f);
    }
    // ---- and round the leg, from the ankle up
    const uint32_t rings = many < 2 ? 0 : many - 2;
    const float low = f->ankle.c[2] + 0.034f * k, last = mostf(f->ankle.c[2] + high * (f->knee.c[2] - f->ankle.c[2]), low);
    for (uint32_t i = 0; i < rings; i++) {
        const float z = rings == 1 ? low : low + (last - low) * (float)i / (float)(rings - 1);
        Taut t = taut_new(&skin, shoe_foot_axis(f, z), v3(0.f, 1.f, -0.10f), wide * 0.46f, k);
        const FittedTrack track = taut_track(&t, NULL, 0.f);
        fitted_strap(m, o, k, &track, wide * (d->stands ? 0.56f : 0.86f), 0.0026f * k, true, d->stitch);
        // A strip up the back holds them to the bed, and one down the front the first to the strap over the instep.
        if (i + 1 == rings) strip(&w, &t, true, wide * (d->stands ? 0.50f : 1.25f));
        if (i == 0 && !d->stands) strip(&w, &t, false, wide * 0.8f);
    }
    mem_close(&own);
    return true;
}

// A snake's head, in its own lengths from the neck to the nose: two jaws, each a closed thing from the corner of the lips on, with the lining
// of the mouth between them, so that it opens without a cut. What is bent out of the plain rings: the sockets, a brow, the pits.
#include "serpent/work.h"

const float serpent_NOSTRIL[3] = {.945f, .52f, .020f};

static float held(const SerpentRing *p, float t, int what) {
    size_t n = 1;
    while (n < SERPENT_STOPS && p[n].at > p[n - 1].at) n++;
#define VALUE(i) (what == 0 ? p[i].half : what == 1 ? p[i].top : what == 2 ? p[i].under : p[i].box)
    SerpentStop s[SERPENT_STOPS] = {{0.f, 0.f}};
    for (size_t i = 0; i < n; i++) s[i] = (SerpentStop){p[i].at, VALUE(i)};
#undef VALUE
    return serpent_stops(s, t);
}
/// How a nose is rounded off: blunt, all of it from here on.
static float blunt(float t) {
    const float from = .88f, u = (t - from) / (1.f - from);
    return u <= 0.f ? 1.f : u >= 1.f ? 0.f : powf(1.f - powf(u, 2.6f), 1.f / 2.6f);
}
SkullRing snake_ring(const SerpentMade *s, float t) {
    const SerpentKind *k = s->kind; const float end = blunt(t), in = serpent_eased(t / .16f), c = k->corner;
    // At the neck it is as the body is there, however large the head.
    const Section b = serpent_section(s, s->trunk);
    SkullRing o = {.half = held(k->skull, t, 0) * end, .top = held(k->skull, t, 1) * end, .under = held(k->skull, t, 2) * end, .box = held(k->skull, t, 3)};
    if (in < 1.f) { o.half += (b.half / s->head - k->skull[0].half) * (1.f - in); o.top += (b.top / s->head - k->skull[0].top) * (1.f - in); o.under += (b.under / s->head - k->skull[0].under) * (1.f - in); }
    // The line of the lips: up to the corner behind, a little down before the nose.
    const float back = withinf((.58f - t) / (.58f - c), 0.f, 1.f), ahead = withinf((t - .62f) / .38f, 0.f, 1.f);
    o.lip = (.052f * back * back - .012f * (1.f - ahead) - .004f) * serpent_eased(t / c);
    o.gap = .010f * serpent_step(c, c + .07f, t);
    // Both jaws stay on their own side of it, however thin they end.
    o.top = mostf(o.top, o.lip + .004f); o.under = mostf(o.under, .004f - o.lip);
    return o;
}
static float curved(float c, float box) { return c < 0.f ? -powf(-c, 2.f / box) : powf(c, 2.f / box); }
V3 snake_hinge(const SerpentMade *s, float t, float x, float z) { return add(add(s->neck.at, mul(s->neck.way, t * s->head)), add(mul(s->neck.side, x * s->head), mul(s->neck.up, z * s->head))); }

typedef struct { V3 at, to; float wide, much; } Bump;
/// Plain, before anything is pressed into it. In the head's own axes: to its left, along it, up.
static V3 plain(const SerpentMade *s, float t, float phi, bool low) {
    const float c = s->kind->corner, along = low && t > c ? c + (t - c) * (SKULL_NOSE_LOW - c) / (1.f - c) : t;
    const SkullRing r = snake_ring(s, t); const float x = cosf(phi), z = sinf(phi);
    if (!low) return v3(r.half * curved(x, r.box), along, r.lip + r.gap * .5f + (r.top - r.lip) * curved(z, r.box));
    // The lower jaw lies a little within the upper lips.
    const float in = 1.f - .045f * serpent_step(c, c + .2f, t);
    return v3(r.half * in * curved(x, 2.3f), along, r.lip - r.gap * .5f - (r.under + r.lip) * curved(z, 2.3f));
}
static V3 facing(const SerpentMade *s, float t, float phi, bool low) {
    const float e = .012f; const V3 a = sub(plain(s, t + e, phi, low), plain(s, t - e, phi, low)), b = sub(plain(s, t, phi + e, low), plain(s, t, phi - e, low)), n = unit(cross(a, b));
    return low ? mul(n, -1.f) : n;
}
static size_t bumps(const SerpentMade *s, Bump out[16]) {
    const SerpentKind *k = s->kind; size_t n = 0; const float ball = k->eye[2];
    for (int i = 0; i < 2; i++) {
        const float phi = k->eye[1] * PIf / 2.f, side = i ? -1.f : 1.f, around = i ? PIf - phi : phi;
        const V3 at = plain(s, k->eye[0], around, false), to = facing(s, k->eye[0], around, false);
        out[n++] = (Bump){at, mul(to, -1.f), ball * .98f, ball * .55f};
        // A lid of scales over it that shades it: the stare of a viper. Others have a low rim there.
        out[n++] = (Bump){add(at, v3(side * ball * .10f, -.01f, ball * 1.02f)), unit(v3(side, 0.f, k->slit ? .35f : .5f)), ball * (k->slit ? 1.05f : .9f), ball * (k->keel > 0.f ? .52f : k->slit ? .26f : .16f)};
        // What fills the cheek behind it.
        out[n++] = (Bump){add(at, v3(0.f, -ball * 2.1f, -ball * .4f)), v3(side, 0.f, .15f), ball * 1.7f, ball * .16f};
        // The hollow before it.
        out[n++] = (Bump){add(at, v3(side * .01f, ball * 1.9f, -ball * .1f)), v3(-side, 0.f, .1f), ball * 1.3f, ball * .22f};
        if (k->fang > FOLDS) { const float pit = i ? PIf - .40f * PIf / 2.f : .40f * PIf / 2.f; out[n++] = (Bump){plain(s, .815f, pit, false), mul(facing(s, .815f, pit, false), -1.f), .034f, .030f}; }
        const float hole = i ? PIf - serpent_NOSTRIL[1] * PIf / 2.f : serpent_NOSTRIL[1] * PIf / 2.f;
        out[n++] = (Bump){plain(s, serpent_NOSTRIL[0], hole, false), mul(facing(s, serpent_NOSTRIL[0], hole, false), -1.f), serpent_NOSTRIL[2] * 1.5f, serpent_NOSTRIL[2] * .9f};
    }
    // A furrow down the middle of the crown.
    return n;
}
static V3 bumped(const Bump *b, size_t n, V3 p) {
    V3 by = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < n; i++) { const float d = len(sub(p, b[i].at)) / b[i].wide; if (d < 1.f) { const float w = 1.f - d * d; by = add(by, mul(b[i].to, b[i].much * w * w)); } }
    return add(p, by);
}
static V3 placed(const SerpentMade *s, V3 p) { return snake_hinge(s, p.c[1], p.c[0], p.c[2]); }
V3 snake_out(const SerpentMade *s, float t, float phi, bool low) { Bump b[16]; const size_t n = bumps(s, b); return placed(s, bumped(b, low ? 0 : n, plain(s, t, phi, low))); }

// ---- how finely
static float along_dense(const void *of, float t) { const SerpentKind *k = of; const float e = (t - k->eye[0]) / .085f, c = (t - k->corner) / .05f; return 1.f + 2.4f * expf(-e * e) + .8f * expf(-c * c) + 2.6f * serpent_step(.86f, 1.f, t); }
static float round_dense(const void *of, float p) { const SerpentKind *k = of; const float a = k->eye[1] * PIf / 2.f, x = (p - a) / .30f, y = (p - PIf + a) / .30f; return 1.f + 1.5f * expf(-x * x) + 1.5f * expf(-y * y); }
static float even(const void *of, float t) { (void)of; (void)t; return 1.f; }
typedef struct { size_t back, fore, up, low, in; } Fine;
static Fine fine(const SerpentMade *s) {
    const float q = withinf(sqrtf((float)s->of->tris / 12000.f), .42f, 1.7f);
#define SO(x, least_) ((size_t)mostf(roundf((float)(x) * q), (float)(least_)))
    return (Fine){SO(9, 4), SO(26, 10), 2 * SO(13, 5), 2 * SO(7, 3), 2 * SO(5, 2)};
#undef SO
}
typedef struct { Floats t, up, low; size_t corner; } Lattice;
static Lattice lattice(const SerpentMade *s, Mem *m) {
    const Fine f = fine(s); const float c = s->kind->corner; Lattice o = {.corner = f.back};
    const Floats a = snake_spread(m, 0.f, c, f.back, along_dense, s->kind), b = snake_spread(m, c, 1.f, f.fore, along_dense, s->kind);
    for (size_t i = 0; i < a.n; i++) PUSH(m, o.t, a.p[i]);
    for (size_t i = 1; i < b.n; i++) PUSH(m, o.t, b.p[i]);
    o.up = snake_spread(m, 0.f, PIf, f.up, round_dense, s->kind);
    o.low = snake_spread(m, 0.f, PIf, f.low, even, NULL);
    return o;
}

void snake_skin(const SerpentMade *s, SnakeSoup *o, uint32_t neck, size_t sides) {
    Mem *m = o->m; const Lattice g = lattice(s, m); const size_t nu = g.up.n, nl = g.low.n, n = nu + nl - 2; uint32_t up = 0, low = 0; Bump b[16]; const size_t many = bumps(s, b);
#define UP(i, k) snake_point(o, placed(s, bumped(b, many, plain(s, g.t.p[i], g.up.p[k], false))))
#define LOW(i, k) snake_point(o, placed(s, plain(s, g.t.p[i], g.low.p[k], true)))
    // Whole rings up to the corner of the lips, from the left lip over the crown and back below.
    for (size_t i = 1; i <= g.corner; i++) {
        const uint32_t now = (uint32_t)o->pts.n;
        // From the top round to the left, as the body's go.
        const size_t half = (nu - 1) / 2;
        for (size_t k = 0; k <= half; k++) (void)UP(i, half - k);
        for (size_t k = 1; k + 1 < nl; k++) (void)LOW(i, k);
        for (size_t k = nu - 1; k > half; k--) (void)UP(i, k);
        if (i == 1) snake_zip(o, neck, sides, now, n); else snake_strip(o, up, now, n, true);
        up = now;
    }
    // Then two jaws: each line from lip to lip, the first of them points of that last ring again.
    const size_t c = g.corner; uint32_t a = (uint32_t)o->pts.n;
    for (size_t i = c; i < g.t.n; i++) { up = (uint32_t)o->pts.n; for (size_t k = nu; k-- > 0;) (void)UP(i, k); if (i > c) snake_strip(o, a, up, nu, false); a = up; }
    for (size_t i = c; i < g.t.n; i++) { low = (uint32_t)o->pts.n; for (size_t k = 0; k < nl; k++) (void)LOW(i, k); if (i > c) snake_strip(o, a, low, nl, false); a = low; }
#undef UP
#undef LOW
}
// ---- the mouth
/// A place of its lining: u from the left lip to the right one; within the palate or over the floor.
static V3 lined(const SerpentMade *s, float t, float u, bool low, float small) {
    const float c = s->kind->corner, tt = mostf(t, c); const SkullRing r = snake_ring(s, tt); const float x = 1.f - 2.f * u, arch = 1.f - powf(fabsf(x), 2.4f);
    // The front of each lip is as thick as its sides.
    const float along = t < c ? t : c + (t - c) * (low ? SKULL_NOSE_LOW - c - .012f : 1.f - c - .016f) / (1.f - c), half = r.half * (.90f - .045f * (low ? 1.f : 0.f)) * small;
    return v3(half * x, along, r.lip + (low ? -r.gap * .5f - (r.under + r.lip) * .46f * arch * small : r.gap * .5f + (r.top - r.lip) * .40f * arch * small));
}
void snake_mouth(const SerpentMade *s, SnakeSoup *o) {
    Mem *m = o->m; const Lattice g = lattice(s, m); const Fine f = fine(s); const size_t n = f.in + 1, c = g.corner;
    for (int low = 0; low < 2; low++) {
        uint32_t was = 0;
        for (size_t i = c; i < g.t.n; i++) {
            const uint32_t now = (uint32_t)o->pts.n; const float t = g.t.p[i];
            // The lip's own edge is that of the skin; from it over a round to the lining.
            snake_point(o, placed(s, plain(s, t, 0.f, low)));
            for (size_t k = 0; k < n; k++) snake_point(o, placed(s, lined(s, t, (float)k / (float)(n - 1), low, 1.f)));
            snake_point(o, placed(s, plain(s, t, PIf, low)));
            if (i > c) { if (low) snake_strip(o, now, was, n + 2, false); else snake_strip(o, was, now, n + 2, false); }
            was = now;
        }
    }
    // Back into the throat, a sack that ends in the neck.
    static const float DEEP[4] = {.05f, .11f, .17f, .215f}, SMALL[4] = {.86f, .70f, .50f, .28f};
    uint32_t was = 0; const size_t ring = 2 * n - 2;
    for (int i = -1; i < 4; i++) {
        const uint32_t now = (uint32_t)o->pts.n; const float t = s->kind->corner - (i < 0 ? 0.f : DEEP[i]), small = i < 0 ? 1.f : SMALL[i];
        for (size_t k = 0; k < n; k++) snake_point(o, placed(s, lined(s, t, (float)k / (float)(n - 1), false, small)));
        for (size_t k = n - 1; k-- > 1;) snake_point(o, placed(s, lined(s, t, (float)k / (float)(n - 1), true, small)));
        if (i >= 0) snake_strip(o, now, was, ring, true);
        was = now;
    }
    snake_fan(o, snake_point(o, placed(s, v3(0.f, s->kind->corner - .235f, .01f))), was, ring, true);
    // The corners, where the edge of the lips runs out between the two linings.
    for (int side = 0; side < 2; side++) {
        const float t = s->kind->corner, u = side ? 1.f : 0.f; const uint32_t a = snake_point(o, placed(s, plain(s, t, side ? PIf : 0.f, false)));
        const uint32_t b = snake_point(o, placed(s, lined(s, t, u, false, 1.f))), d = snake_point(o, placed(s, lined(s, t, u, true, 1.f)));
        if (side) snake_tri(o, a, b, d); else snake_tri(o, a, d, b);
    }
}
// ---- what is in it
static V3 turned_in(const SerpentMade *s, V3 w) { return add(add(mul(s->neck.side, w.c[0]), mul(s->neck.way, w.c[1])), mul(s->neck.up, w.c[2])); }
void snake_teeth(const SerpentMade *s, SnakeSoup *o, bool low) {
    const SerpentKind *k = s->kind; const bool viper = k->fang > FOLDS; const size_t many = low ? (viper ? 6 : 9) : viper ? 0 : k->fang > 0.f ? 4 : 10;
    for (size_t i = 0; i < many; i++) for (int side = 0; side < 2; side++) {
        const float a = (float)i / (float)(many > 1 ? many - 1 : 1), from = k->fang > 0.f && !low ? .52f : .42f, to = k->fang > 0.f && !low ? .76f : .93f, t = from + (to - from) * a + .008f * hashed((uint32_t)i, (uint32_t)side + 2 * low, s->of->seed);
        const float u = side ? .93f : .07f; const V3 p = lined(s, t, u, low, 1.f); const float long_ = (.034f + .026f * a) * (.85f + .3f * hashed((uint32_t)i, 7, s->of->seed));
        const V3 way = unit(v3((side ? 1.f : -1.f) * .12f, -.28f, low ? 1.f : -1.f)), bend = v3(0.f, -.34f, 0.f);
        snake_spike(o, placed(s, p), turned_in(s, way), turned_in(s, bend), long_ * s->head, long_ * .17f * s->head, 5, 3);
    }
}
static float fang_root(const SerpentMade *s) { return s->kind->fang > FOLDS ? .885f : .86f; }
static V3 fang_in(const SerpentMade *s, bool left) { const float t = fang_root(s); V3 p = lined(s, t, left ? .22f : .78f, false, 1.f); p.c[2] += .006f; return p; }
V3 snake_fang_at(const SerpentMade *s, bool left) { return placed(s, fang_in(s, left)); }
void snake_fang(const SerpentMade *s, SnakeSoup *o, bool left) {
    const float long_ = s->kind->fang; const bool folds = long_ > FOLDS;
    // Folded it lies along the palate, its point to the throat; its bone brings it down.
    const V3 way = folds ? v3(0.f, -1.f, -.06f) : v3(0.f, -.16f, -1.f), bend = folds ? v3(0.f, 0.f, .20f) : v3(0.f, -.30f, 0.f), at = fang_in(s, left);
    snake_spike(o, placed(s, at), turned_in(s, way), turned_in(s, bend), long_ * s->head, long_ * (folds ? .085f : .13f) * s->head, 8, 7);
}
void snake_tongue(const SerpentMade *s, SnakeSoup *o) {
    // Flat, and forked for its last third: a line of flat rings, then two.
    enum { SIDES = 6, WHOLE = 7, FORK = 5 };
    const float from = s->kind->corner - .06f, split = .66f, to = .885f; uint32_t was = 0;
#define RING(x_, t_, w_, h_) ({ const uint32_t now_ = (uint32_t)o->pts.n; const SkullRing r_ = snake_ring(s, mostf(t_, s->kind->corner)); for (int k_ = 0; k_ < SIDES; k_++) { const float a_ = 2.f * PIf * (float)k_ / 6.f; \
        snake_point(o, snake_hinge(s, t_, (x_) + sinf(a_) * (w_), r_.lip - .012f + cosf(a_) * (h_))); } now_; })
    for (int i = 0; i < WHOLE; i++) {
        const float t = from + (split - from) * (float)i / 6.f; const uint32_t now = RING(0.f, t, .017f, .0085f);
        if (i) snake_strip(o, was, now, SIDES, true); else snake_fan(o, snake_point(o, snake_hinge(s, from - .01f, 0.f, snake_ring(s, s->kind->corner).lip - .012f)), now, SIDES, false);
        was = now;
    }
    snake_fan(o, snake_point(o, snake_hinge(s, split + .008f, 0.f, snake_ring(s, split).lip - .012f)), was, SIDES, true);
    for (int side = 0; side < 2; side++) {
        const float way = side ? -1.f : 1.f;
        for (int i = 0; i < FORK; i++) {
            const float a = (float)i / 4.6f, t = split - .012f + (to - split) * a; const uint32_t now = RING(way * (.0085f + .05f * a * a), t, .0085f * (1.f - a) + .002f, .0075f * (1.f - a) + .0015f);
            if (i) snake_strip(o, was, now, SIDES, true); else snake_fan(o, snake_point(o, snake_hinge(s, t - .008f, way * .0085f, snake_ring(s, t).lip - .012f)), now, SIDES, false);
            was = now;
        }
        snake_fan(o, snake_point(o, snake_hinge(s, to, way * .0595f, snake_ring(s, to).lip - .012f)), was, SIDES, true);
    }
#undef RING
}
SerpentFace serpent_face(const SerpentMade *s, V3 p) {
    const V3 d = sub(p, s->neck.at); const float l = mostf(s->head, 1e-9f), t = dot(d, s->neck.way) / l; const SkullRing r = snake_ring(s, withinf(t, 0.f, .995f));
    return (SerpentFace){t, dot(d, s->neck.side) / l, dot(d, s->neck.up) / l - r.lip, r.half, r.top - r.lip, r.under + r.lip, r.lip};
}

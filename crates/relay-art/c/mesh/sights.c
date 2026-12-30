// A tree of triangles as it is seen from one place: which of them lie in which direction is written down once, and a ray from there looks at those
// few alone. It says what `bvh_ray` says, to the bit.
#include <float.h>
#include "mesh/sights.h"

/// Six sides of a cube round the place, each of SIDE by SIDE squares.
enum { SIDE = 32, SQUARES = 6 * SIDE * SIDE };
/// How far past its edge a face still counts, on a side that goes from -1 to 1: at least, and by how it lies. How the last bits of a ray fall is the
/// less sure the more a face is seen from its edge and the narrower its corner is. Past MOST it may be anywhere in the plane that it lies in together
/// with the place, however far off: that one is looked at all round.
#define PAST 5e-4f
#define UNSURE 1e-5f
#define MOST 0.05f
#define BESIDE 1e-3f

static inline int squared(float at) { const int i = (int)((at + 1.f) * (0.5f * (float)SIDE)); return i < 0 ? 0 : i >= SIDE ? SIDE - 1 : i; }
/// Which square a direction goes through.
static inline size_t square(V3 d) {
    int k = fabsf(d.c[1]) > fabsf(d.c[0]);
    if (fabsf(d.c[2]) > fabsf(d.c[k])) k = 2;
    const float by = 1.f / fabsf(d.c[k]);
    const int x = squared(d.c[(k + 1) % 3] * by), y = squared(d.c[(k + 2) % 3] * by);
    return (size_t)(((2 * k + (d.c[k] < 0.f)) * SIDE + y) * SIDE + x);
}
typedef struct { int lo[2], hi[2]; bool is; } Spread;
/// The squares of one side that a triangle may lie behind; `p`: its corners from the place, `past`: how far past its edge it counts.
static Spread spread(const V3 p[3], float past, int side) {
    const int k = side / 2;
    const float way = side % 2 ? -1.f : 1.f;
    bool front = true;
    // How far it comes in over each of the side's four edges at the most.
    float in[4] = {-FLT_MAX, -FLT_MAX, -FLT_MAX, -FLT_MAX};
    float lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX};
    for (int c = 0; c < 3; c++) {
        const float a = p[c].c[k] * way, big = mostf(fabsf(p[c].c[(k + 1) % 3]), fabsf(p[c].c[(k + 2) % 3]));
        // From a side's middle to its edge it is 45 degrees.
        front = front && a > 0.05f * big && a > 1e-6f;
        for (int j = 0; j < 4; j++) in[j] = mostf(in[j], a + past * mostf(big, a) + (j % 2 ? -1.f : 1.f) * p[c].c[(k + 1 + j / 2) % 3]);
        for (int j = 0; front && j < 2; j++) { const float at = p[c].c[(k + 1 + j) % 3] / a; lo[j] = leastf(lo[j], at); hi[j] = mostf(hi[j], at); }
    }
    for (int j = 0; j < 4; j++) if (in[j] < 0.f) return (Spread){0};
    if (!front) return (Spread){{0, 0}, {SIDE - 1, SIDE - 1}, true};
    if (lo[0] - past > 1.f || hi[0] + past < -1.f || lo[1] - past > 1.f || hi[1] + past < -1.f) return (Spread){0};
    return (Spread){{squared(lo[0] - past), squared(lo[1] - past)}, {squared(hi[0] + past), squared(hi[1] + past)}, true};
}

/// Where a triangle is looked at: in a stretch of each side, and in all of that or near a plane through the place alone.
typedef struct { Spread on[6]; V3 up; bool plane; } Seat;
LIST(Seat, Seats);
static inline bool sits(const Seat *w, int side, int x, int y) {
    if (!w->plane) return true;
    const int k = side / 2;
    const float half = 1.f / (float)SIDE, u = (float)(2 * x + 1) * half - 1.f, v = (float)(2 * y + 1) * half - 1.f, a = w->up.c[(k + 1) % 3], b = w->up.c[(k + 2) % 3];
    return fabsf(a * u + b * v + (side % 2 ? -1.f : 1.f) * w->up.c[k]) <= (fabsf(a) + fabsf(b)) * half + BESIDE;
}
static Seat seat_of(const Sight1 *s, const V3 p[3]) {
    const V3 up = cross(s->e, s->f);
    const float e = len(s->e), f = len(s->f);
    Seat w = {0};
    // One with two corners in one place, the first of them, is never met: what is divided by is nothing at all.
    if (e == 0.f || f == 0.f) return w;
    int far = 0;
    for (int c = 1; c < 3; c++) if (dot(p[c], p[c]) > dot(p[far], p[far])) far = c;
    const V3 a = cross(p[far], p[(far + 1) % 3]), b = cross(p[far], p[(far + 2) % 3]), n = dot(a, a) > dot(b, b) ? a : b;
    for (int side = 0; side < 6; side++) w.on[side] = (Spread){{0, 0}, {SIDE - 1, SIDE - 1}, true};
    // One the place lies on, or whose plane is none.
    const Tri3 t = {{p[0], p[1], p[2]}};
    if (!(len(nearest_on(v3(0.f, 0.f, 0.f), &t)) > 1e-3f * len(p[far])) || !(len(n) > 1e-3f * dot(p[far], p[far]))) return w;
    // The share of a straight look at it, times that of a right corner.
    const float good = fabsf(dot(up, p[0])) / (len(p[far]) * e * f), past = mostf(UNSURE / mostf(good, FLT_MIN), PAST);
    if (good > 0.f && past < MOST) { for (int side = 0; side < 6; side++) w.on[side] = spread(p, past, side); return w; }
    w.plane = true;
    w.up = unit(n);
    return w;
}
#define EACH_SQUARE(w, at, ...) do { \
    for (int side_ = 0; side_ < 6; side_++) { \
        const Spread *o_ = &(w)->on[side_]; \
        for (int y_ = o_->lo[1]; o_->is && y_ <= o_->hi[1]; y_++) for (int x_ = o_->lo[0]; x_ <= o_->hi[0]; x_++) { \
            const size_t at = (size_t)((side_ * SIDE + y_) * SIDE + x_); \
            if (sits(w, side_, x_, y_)) __VA_ARGS__; \
        } \
    } \
} while (0)

Sights sights_new(Mem *m, const Bvh *b, V3 o) {
    Sights a = {.of = b, .o = o};
    if (!b->tris.n) return a;
    const size_t n = b->tris.n;
    Seats seats = {0};
    Mem own;
    mem_open(&own);
    SIZED(m, a.seen, n);
    SIZED(&own, seats, n);
    SIZED(m, a.from, SQUARES + 1);
    FILL(a.from, 0);
    for (size_t i = 0; i < b->nodes.n; i++) {
        const BvhNode *x = &AT(b->nodes, i);
        for (uint32_t j = x->first; x->count && j < x->first + x->count; j++) { Sight1 *s = &AT(a.seen, AT(b->order, j)); s->lo = sub(x->lo, o); s->hi = sub(x->hi, o); }
    }
    for (size_t t = 0; t < n; t++) {
        const Tri3 *x = &AT(b->tris, t);
        Sight1 *s = &AT(a.seen, t);
        s->e = sub(x->p[1], x->p[0]); s->f = sub(x->p[2], x->p[0]); s->s = sub(o, x->p[0]);
        s->q = cross(s->s, s->e);
        s->far = dot(s->f, s->q);
        const V3 p[3] = {sub(x->p[0], o), sub(x->p[1], o), sub(x->p[2], o)};
        seats.p[t] = seat_of(s, p);
        EACH_SQUARE(&seats.p[t], at, AT(a.from, at + 1)++);
    }
    for (size_t i = 0; i < SQUARES; i++) a.from.p[i + 1] += a.from.p[i];
    SIZED(m, a.which, a.from.p[SQUARES]);
    // Filled from the back of each, so that what square i has begins at from[i + 1] in the end.
    for (size_t t = n; t--;) EACH_SQUARE(&seats.p[t], at, AT(a.which, --AT(a.from, at + 1)) = (uint32_t)t);
    mem_close(&own);
    return a;
}
bool sights_ray(const Sights *a, V3 d, float far, Hit *out) {
    if (!a->of->tris.n) return false;
    bool plain = far < FLT_MAX;
    float per[3];
    for (int k = 0; k < 3; k++) { per[k] = turned(d.c[k], 1e-30f, 1e30f); plain &= isfinite(a->o.c[k]) && isfinite(d.c[k]); }
    if (!plain || !(fabsf(d.c[0]) + fabsf(d.c[1]) + fabsf(d.c[2]) > 1e-3f)) return bvh_ray(a->of, a->o, d, far, out);
    const size_t at = square(d);
    const Sight1 *is = NULL;
    Hit h = {0};
    for (uint32_t j = AT(a->from, at + 1), end = at + 2 <= SQUARES ? AT(a->from, at + 2) : (uint32_t)a->which.n; j < end; j++) {
        const uint32_t t = AT(a->which, j);
        const Sight1 *x = &AT(a->seen, t);
        const V3 p = cross(d, x->f);
        const float det = dot(x->e, p);
        if (fabsf(det) < 1e-14f) continue;
        const float inv = 1.f / det, u = dot(x->s, p) * inv;
        if (!(u >= 0.f && u <= 1.f)) continue;
        const float v = dot(d, x->q) * inv;
        if (v < 0.f || u + v > 1.f) continue;
        const float l = x->far * inv;
        if (!(l > 0.f && l < far)) continue;
        // Which of two a ray ends with may hang on the way down the tree.
        if (is) return bvh_ray(a->of, a->o, d, far, out);
        is = x;
        h = (Hit){l, t};
    }
    if (!is) return false;
    float in = 0.f, end = FLT_MAX;
    for (int k = 0; k < 3; k++) {
        const float u = is->lo.c[k] * per[k], v = is->hi.c[k] * per[k];
        in = mostf(in, leastf(u, v));
        end = leastf(end, mostf(u, v));
    }
    // Met beside its leaf's box, by the last bits.
    if (!(in <= end && in <= h.t)) return bvh_ray(a->of, a->o, d, far, out);
    *out = h;
    return true;
}

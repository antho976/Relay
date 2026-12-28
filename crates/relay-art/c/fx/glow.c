// Light that hangs in the air by itself, in shapes: lines and sparks, balls with something going on in them and on them, and glowing mist.
// What a ray finds of it is worked out, not sampled, so it brings a picture no noise and is as fine as the picture is, near or far. The C of
// src/fx/glow.rs.
//
// A line is a soft stroke: what a bell-shaped brush leaves that was drawn along it, so pieces of a bent line that meet end to end are one
// line, with no knots where they join. All of it lights what is round it: what it gives is put into a few boxes (`Cast`) that paths aim
// for, as they do for fire (render/flame.h).
#include "base/sort.h"
#include "fx/in.h"

V3 fx_heat(const V3 ramp[3], float h) { return heat(ramp, h); }

#define ROOT_PI 1.7724539f
#define REACH 2.7f               // how far from its middle a line is looked for, in its radius

/// What a ray sees of a line, how far off that is, and how much of what is behind it it hides.
static inline bool stroke(const FxLine *l, V3 o, V3 d, float far, V3 *c, float *off, float *hides) {
    V3 va = sub(l->at[0], o), vb = sub(l->at[1], o);
    float za = dot(va, d), zb = dot(vb, d);
    V3 pa = sub(va, mul(d, za)), e = sub(sub(vb, va), mul(d, zb - za));
    float l2 = dot(e, e), s = l2 > 1e-18f ? -dot(pa, e) / l2 : 0.5f, sc = withinf(s, 0.f, 1.f), z = za + (zb - za) * sc, r = l->r[0] + (l->r[1] - l->r[0]) * sc;
    if (z <= 0.f || z > far + r) return false;
    V3 q = add(pa, mul(e, s));
    float side = dot(q, q);
    if (side > r * r * REACH * REACH) return false;
    float long_ = sqrtf(l2), k;
    if (l->dot && long_ < r * 0.05f) {
        V3 m = add(pa, mul(e, 0.5f));
        k = expf(-dot(m, m) / (r * r));
    } else {
        float x = s * long_, part = 0.5f * (erf_of(x / r) - erf_of((x - long_) / r)), by;
        // A spark drawn out is as much fainter as it is longer; a line seen from its end is brighter.
        if (l->dot) by = r * ROOT_PI / long_;
        else { float real = sqrtf(l2 + (zb - za) * (zb - za)); by = real / mostf(long_, real * 0.4f); }
        k = part * by * expf(-side / (r * r));
    }
    // Soft where it goes into something, and right before the eye.
    k = k * step(-r, r, far - z) * step(0.f, 6.f * r, z);
    if (!(k > 1e-5f)) return false;
    for (int i = 0; i < 3; i++) c->c[i] = (l->c[0].c[i] + (l->c[1].c[i] - l->c[0].c[i]) * sc) * k;
    *off = z;
    *hides = leastf(l->hides * k, 1.f);
    return true;
}

// ---- a tree of boxes
/// Two more, the first right after it, or `many` lines from `from` on.
typedef struct { V3 lo, hi; uint32_t from, many; } Node;
LIST(Node, Nodes);
typedef struct { Nodes nodes; Ids order; } Tree;
LIST(uint64_t, Orders);

/// So that the `half` smallest are the first; no two are alike. Few are put in their order, all of them: in it a ray meets the lines of a leaf,
/// and the Rust's own way of halving does that too.
static void halved(uint64_t *p, size_t n, size_t half) {
    while (n > 16) {
        uint64_t a = p[0], b = p[n / 2], c = p[n - 1], mid = a < b ? (b < c ? b : a < c ? c : a) : (a < c ? a : b < c ? c : b);
        size_t i = 0, j = n - 1;
        for (;;) {
            while (p[i] < mid) i++;
            while (p[j] > mid) j--;
            if (i >= j) break;
            uint64_t t = p[i];
            p[i++] = p[j];
            p[j--] = t;
        }
        size_t cut = p[i] < mid ? i + 1 : i;          // all before it are less, and the middle one is not
        if (half < cut) n = cut; else { p += cut; n -= cut; half -= cut; }
        if (!half) return;
    }
    sort_numbers(p, n);
}
static void split(Mem *mem, Tree *t, const Box3 *boxes, uint32_t *some, uint64_t *room, size_t many, uint32_t from) {
    V3 lo = FAR_UP, hi = FAR_DOWN;
    for (size_t i = 0; i < many; i++) { lo = lower(lo, boxes[some[i]].lo); hi = upper(hi, boxes[some[i]].hi); }
    size_t me = t->nodes.n;
    PUSH(mem, t->nodes, (Node){lo, hi, from, (uint32_t)many});
    if (many <= 4) return;
    int k = 0;
    for (int j = 1; j < 3; j++) if (rank(hi.c[j] - lo.c[j]) >= rank(hi.c[k] - lo.c[k])) k = j;
    for (size_t i = 0; i < many; i++) { const Box3 *b = &boxes[some[i]]; room[i] = (uint64_t)((uint32_t)rank(b->lo.c[k] + b->hi.c[k]) ^ 0x80000000u) << 32 | some[i]; }
    size_t half = many / 2;
    halved(room, many, half);
    for (size_t i = 0; i < many; i++) some[i] = (uint32_t)room[i];
    split(mem, t, boxes, some, room, half, from);
    uint32_t second = (uint32_t)t->nodes.n;
    split(mem, t, boxes, some + half, room, many - half, from + (uint32_t)half);
    AT(t->nodes, me).from = second;
    AT(t->nodes, me).many = 0;
}
static Tree tree_of(Mem *mem, Box3s boxes) {
    Tree t = {0};
    Mem own;
    if (!boxes.n) return t;
    if (boxes.n > UINT32_MAX / 2) give_up("more lines than can be counted");
    mem_open(&own);
    Orders room = {0};
    SIZED(&own, room, boxes.n);
    SIZED(mem, t.order, boxes.n);
    for (size_t i = 0; i < boxes.n; i++) AT(t.order, i) = (uint32_t)i;
    split(mem, &t, boxes.p, t.order.p, room.p, boxes.n, 0);
    mem_close(&own);
    return t;
}

// ---- what it gives to what is near
/// What an effect gives, in boxes, for paths to aim at and to find by themselves. `light`: which of the picture's lights it is.
typedef struct { size_t light; const Flame *flame; V3 lo; float wide; size_t n[3]; V3s burns; } Cast;
LIST(Cast, Casts);

/// What a path from `o` counts of it, `odds` those of each light there and `pdf` the chance it had to go this way; and how far off that is.
static V3 cast_share(const Cast *c, V3 o, V3 d, float far, const float *odds, float pdf, float *off) {
    float t[2] = {0.f, far};
    V3 out = NOUGHT, next;
    through_box(c->lo, v3(c->lo.c[0] + (float)c->n[0] * c->wide, c->lo.c[1] + (float)c->n[1] * c->wide, c->lo.c[2] + (float)c->n[2] * c->wide), o, d, 1e-9f, t);
    *off = 0.f;
    if (t[1] <= t[0]) return out;
    FlamePicks picks = flame_picks(c->flame, o);
    // From place to place along the ray.
    V3 p = add(o, mul(d, t[0] + c->wide * 1e-4f));
    int32_t i[3], by[3];
    float on[3], at = t[0], odd = odds[c->light];
    for (int k = 0; k < 3; k++) {
        int32_t top = (int32_t)c->n[k] - 1, x = to_i32((p.c[k] - c->lo.c[k]) / c->wide);
        i[k] = x < 0 ? 0 : x > top ? top : x;
        by[k] = d.c[k] >= 0.f ? 1 : -1;
        on[k] = c->wide / mostf(fabsf(d.c[k]), 1e-9f);
        float edge = c->lo.c[k] + (float)(i[k] + (d.c[k] >= 0.f)) * c->wide;
        next.c[k] = fabsf(d.c[k]) < 1e-9f ? FLT_MAX : (edge - o.c[k]) / d.c[k];
    }
    while (at < t[1]) {
        int k = next.c[0] < next.c[1] && next.c[0] < next.c[2] ? 0 : next.c[1] < next.c[2] ? 1 : 2;
        float to = leastf(next.c[k], t[1]);
        V3 b = AT(c->burns, (size_t)i[0] + c->n[0] * ((size_t)i[1] + c->n[1] * (size_t)i[2]));
        if (to > at && !(b.c[0] == 0.f && b.c[1] == 0.f && b.c[2] == 0.f)) {
            float m = (at + to) / 2.f, a = odd * flame_chance(c->flame, &picks, add(o, mul(d, m))) * m * m, q = pdf / c->flame->deep;
            out = add(out, mul(b, flame_counts(c->flame, m) * (to - at) * q * q / mostf(a * a + q * q, 1e-30f)));
        }
        at = to;
        i[k] += by[k];
        next.c[k] += on[k];
        if (i[k] < 0 || i[k] >= (int32_t)c->n[k]) break;
    }
    *off = (t[0] + t[1]) / 2.f;
    return out;
}

static float mist_at(const FxMist *m, V3 p) {
    size_t i[3];
    float f[3];
    for (int k = 0; k < 3; k++) {
        float q = (p.c[k] - m->lo.c[k]) / m->step - 0.5f;
        if (!(q >= 0.f && q < (float)m->n[k] - 1.f)) return 0.f;
        i[k] = (size_t)q;
        f[k] = q - (float)i[k];
    }
    size_t y = m->n[0], z = m->n[0] * m->n[1];
    const float *v = SPAN(m->heat, i[0] + y * i[1] + z * i[2], z + y + 2);
#define ROW(o) (v[o] + (v[(o) + 1] - v[o]) * f[0])
    float a = ROW(0), b = ROW(y), c = ROW(z), d = ROW(z + y), s = a + (b - a) * f[1], t = c + (d - c) * f[1];
#undef ROW
    return s + (t - s) * f[2];
}
/// What a metre of it gives where it is `h` hot.
static V3 mist_gives(const FxMist *m, float h) { return mul(heat(m->ramp, h), m->glow); }

/// Places in it, and what each gives every way.
static FxGives gives_of(Mem *mem, const FxGlow *g) {
    FxGives some = {0};
    // What hides is a thing and gives nothing.
    if (g->lines.n) {
        FxLines lines = AT(g->lines, g->lines.n / 2);
        for (size_t j = 0; j < lines.n; j++) {
            const FxLine *l = &AT(lines, j);
            if (!(l->hides <= 0.f)) continue;
            float long_ = len(sub(l->at[1], l->at[0])), r = (l->r[0] + l->r[1]) / 2.f;
            V3 c = mul(add(l->c[0], l->c[1]), 0.5f);
            if (l->dot) { PUSH(mem, some, (FxGive){mul(add(l->at[0], l->at[1]), 0.5f), mul(c, PI_F * r * r)}); continue; }
            size_t n = whole_of(withinf(ceilf(long_ / (4.f * r)), 1.f, 8.f));
            for (size_t i = 0; i < n; i++) PUSH(mem, some, (FxGive){add(l->at[0], mul(sub(l->at[1], l->at[0]), ((float)i + 0.5f) / (float)n)), mul(c, r * ROOT_PI * long_ / (float)n)});
        }
    }
    for (size_t j = 0; j < g->balls.n; j++) {
        const FxBall *b = &AT(g->balls, j);
        if (b->smoke) continue;
        // As bright as it is to look at from three sides, most of it from about its middle.
        enum { N = 14, M = 400 };
        static const V3 ways[3][3] = {{{{0.f, 1.f, 0.f}}, {{1.f, 0.f, 0.f}}, {{0.f, 0.f, 1.f}}}, {{{1.f, 0.f, 0.f}}, {{0.f, 1.f, 0.f}}, {{0.f, 0.f, 1.f}}}, {{{0.f, 0.f, 1.f}}, {{1.f, 0.f, 0.f}}, {{0.f, 1.f, 0.f}}}};
        V3 all = NOUGHT;
        for (int w = 0; w < 3; w++) for (int i = 0; i < N * N; i++) {
            float x = (((float)(i % N) + 0.5f) / (float)N * 2.f - 1.f) * leastf(b->reach, 1.3f), y = (((float)(i / N) + 0.5f) / (float)N * 2.f - 1.f) * leastf(b->reach, 1.3f), off = hypotf(x, y), c[4];
            if (off >= b->reach) continue;
            FxPass p = {add(add(mul(ways[w][1], x), mul(ways[w][2], y)), mul(ways[w][0], -4.f)), ways[w][0], 4.f, off, FLT_MAX};
            b->paint(b->of, &p, c);
            for (int k = 0; k < 3; k++) all.c[k] += c[k] * b->by;
        }
        float k = p2(2.f * leastf(b->reach, 1.3f) * b->r) / (float)(3 * N * N);
        if (b->glows.n) {
            for (size_t i = 0; i < b->glows.n; i++) PUSH(mem, some, (FxGive){AT(b->glows, i), mul(all, k / (float)b->glows.n)});
            continue;
        }
        V3 give = mul(all, k / (float)M);
        for (int i = 0; i < M; i++) {
            float z = 1.f - 2.f * ((float)i + 0.5f) / (float)M, w = sqrtf(1.f - z * z), r = b->r * 0.9f * sqrtf((float)(i * 7 % M) / (float)M);
            Turn t = turn_of((float)i * 2.3999632f);
            PUSH(mem, some, (FxGive){add(b->at, v3(r * w * t.c, r * w * t.s, r * z)), give});
        }
    }
    for (size_t j = 0; j < g->mists.n; j++) {
        const FxMist *m = &AT(g->mists, j);
        float room = p3(m->step);
        for (size_t i = 0; i < m->heat.n; i++) {
            if (!(AT(m->heat, i) > 0.02f)) continue;
            size_t q[3] = {i % m->n[0], i / m->n[0] % m->n[1], i / (m->n[0] * m->n[1])};
            V3 at;
            for (int k = 0; k < 3; k++) at.c[k] = m->lo.c[k] + ((float)q[k] + 0.5f) * m->step;
            PUSH(mem, some, (FxGive){at, mul(mist_gives(m, AT(m->heat, i)), room)});
        }
    }
    for (size_t i = 0; i < g->fires.n; i++) PUSH(mem, some, AT(g->fires, i));
    size_t left = 0;
    for (size_t i = 0; i < some.n; i++) {
        FxGive s = AT(some, i);
        bool is = lum(s.c) > 0.f;
        for (int k = 0; k < 3; k++) is = is && isfinite(s.at.c[k]) && isfinite(s.c.c[k]);
        if (!is) continue;
        float l = lum(s.c);
        for (int k = 0; k < 3; k++) s.c.c[k] = mostf(s.c.c[k] + (l - s.c.c[k]) * g->white, 0.f);
        AT(some, left++) = s;
    }
    some.n = left;
    return some;
}
V3 fx_lights(const FxGlow *g) {
    Mem own;
    mem_open(&own);
    FxGives some = gives_of(&own, g);
    V3 all = NOUGHT;
    for (size_t i = 0; i < some.n; i++) all = add(all, mul(AT(some, i).c, g->cast));
    mem_close(&own);
    return all;
}
/// Where so much of it has been met along an axis.
static float met_at(const Keyeds *by, const FxGives *some, int k, double want) {
    double sum = 0.;
    for (size_t i = 0; i < by->n; i++) { const FxGive *s = &AT(*some, AT(*by, i).v); sum += (double)lum(s->c); if (sum >= want) return s->at.c[k]; }
    return 0.f;
}
/// What it gives, put in boxes.
static bool cast_of(Mem *mem, const FxGlow *g, Cast *out) {
    if (g->cast <= 0.f) return false;
    Mem own;
    mem_open(&own);
    FxGives some = gives_of(&own, g);
    double all = 0.;
    for (size_t i = 0; i < some.n; i++) all += (double)lum(AT(some, i).c);
    if (all <= 0. || some.n > UINT32_MAX) { mem_close(&own); return false; }
    // The box most of it is in: a few sparks far off do not make it coarse.
    float end[3][2], size[3];
    Keyeds by = {0}, spare = {0};
    SIZED(&own, by, some.n);
    for (int k = 0; k < 3; k++) {
        for (size_t i = 0; i < some.n; i++) AT(by, i) = (Keyed){(uint32_t)rank(AT(some, i).at.c[k]) ^ 0x80000000u, (uint32_t)i};
        sort_keyed(&own, &by, &spare, 1);
        end[k][0] = met_at(&by, &some, k, all * 0.004);
        end[k][1] = met_at(&by, &some, k, all * 0.996);
        size[k] = mostf(end[k][1] - end[k][0], 1e-4f);
    }
    float wide_ = mostf(mostf(size[0], size[1]), size[2]) / 22.f;
    Cast c = {.wide = wide_};
    for (int k = 0; k < 3; k++) {
        c.n[k] = whole_of(withinf(ceilf(size[k] / wide_), 1.f, 24.f)) + 4;
        c.lo.c[k] = (end[k][0] + end[k][1]) / 2.f - (float)c.n[k] * wide_ / 2.f;
    }
    V3s was = {0};
    size_t many = c.n[0] * c.n[1] * c.n[2], on[3] = {1, c.n[0], c.n[0] * c.n[1]};
    SIZED(mem, c.burns, many);
    SIZED(&own, was, many);
    FILL(c.burns, NOUGHT);
    float much = g->cast / (wide_ * wide_ * wide_);
    for (size_t s = 0; s < some.n; s++) {
        // Over the boxes round it, smoothly: what stands right in it would show each.
        const FxGive *q = &AT(some, s);
        size_t at[3];
        float w[3][3];
        for (int a = 0; a < 3; a++) {
            float x = withinf((q->at.c[a] - c.lo.c[a]) / wide_, 1.f, (float)c.n[a] - 1.001f), f = part_of(x);
            at[a] = whole_of(x);
            w[a][0] = (1.f - f) * (1.f - f) / 2.f;
            w[a][1] = 0.75f - (f - 0.5f) * (f - 0.5f);
            w[a][2] = f * f / 2.f;
        }
        for (size_t j = 0; j < 27; j++) {
            size_t d[3] = {j % 3, j / 3 % 3, j / 9};
            V3 *b = &AT(c.burns, at[0] + d[0] - 1 + c.n[0] * (at[1] + d[1] - 1 + c.n[1] * (at[2] + d[2] - 1)));
            *b = add(*b, mul(q->c, much * w[0][d[0]] * w[1][d[1]] * w[2][d[2]]));
        }
    }
    for (int k = 0; k < 3; k++) {
        size_t o = on[k];
        memcpy(was.p, c.burns.p, many * sizeof(V3));
        for (size_t i = o; i < many - o; i++) AT(c.burns, i) = add(mul(AT(was, i), 0.5f), mul(add(AT(was, i - o), AT(was, i + o)), 0.25f));
    }
    Flame *f = flame_new(mem, c.lo, wide_, c.n, c.burns);
    if (f) {
        // What the flame leaves out no path may count either.
        f->soft = g->soft * g->soft;
        FlamePicks picks;
        for (int k = 0; k < FLAME_PARTS; k++) picks.c[k] = 1.f;
        for (size_t i = 0; i < many; i++) {
            size_t q[3] = {i % c.n[0], i / c.n[0] % c.n[1], i / (c.n[0] * c.n[1])};
            V3 at;
            for (int k = 0; k < 3; k++) at.c[k] = c.lo.c[k] + ((float)q[k] + 0.5f) * wide_;
            if (flame_chance(f, &picks, at) <= 0.f) AT(c.burns, i) = NOUGHT;
        }
        c.flame = f;
        *out = c;
    }
    mem_close(&own);
    return f != NULL;
}

// ---- all of it in one picture
struct FxGlows {
    FxLines lines;               // every line at each moment, one moment after another
    size_t many, moments;
    Tree tree;
    FxBalls balls;
    V3s by;                      // how far each goes while the lens is open
    FxMists mists;
    Casts casts;
    FxChars chars;
    V3 lo, hi;                   // all of it is in here
};
typedef struct { const FxLines *lines; const Eye *eye; uint32_t across; FxGlows *g; Box3s boxes; } Drawn;
/// A line is no thinner than a pixel shows, and as wide as the lens throws it out of focus: as much fainter. While it goes on it is drawn at
/// so many moments, and each stands for all until the next.
static void widened(void *of, size_t from, size_t to) {
    const Drawn *w = of;
    size_t moments = w->g->moments, many = w->g->many;
    for (size_t j = from; j < to; j++) {
        size_t k = j / many, i = j % many, k0 = k ? k - 1 : 0, k1 = k + 1 < moments ? k + 1 : moments - 1;
        FxLine l = AT(w->lines[k], i);
        const FxLine *a = &AT(w->lines[k0], i), *b = &AT(w->lines[k1], i);
        float gone = moments > 1 ? (float)(moments - 1) / 16.f / (float)(k1 - k0) : 0.f;
        V3 by[2], way = sub(l.at[1], l.at[0]);
        for (int e = 0; e < 2; e++) by[e] = mul(sub(b->at[e], a->at[e]), gone);
        for (int e = 0; e < 2; e++) {
            V3 p = l.at[e];
            float px = eye_pixel(w->eye, p, w->across) * 0.55f, out = 0.f, r = mostf(l.r[e], 1e-9f), aside = 0.f;
            if (!w->eye->flat) { float z = mostf(dot(sub(w->eye->at, p), w->eye->back), 1e-6f); out = w->eye->lens * fabsf(z - w->eye->focus) / w->eye->focus; }
            // What goes sideways makes a line wider; a spark is drawn out instead.
            if (!l.dot) { V3 u = dot(way, way) > 0.f ? unit(way) : NOUGHT; aside = len(sub(by[e], mul(u, dot(by[e], u)))); }
            float wide_ = mostf(sqrtf(r * r + out * out * 0.5f + aside * aside * 0.3f), px), q = l.dot ? (r / wide_) * (r / wide_) : r / wide_;
            l.r[e] = wide_;
            l.c[e] = mul(l.c[e], q);
            l.hides *= sqrtf(q);
        }
        if (l.dot) { l.at[0] = sub(l.at[0], mul(by[0], 0.5f)); l.at[1] = add(l.at[1], mul(by[1], 0.5f)); }
        AT(w->g->lines, j) = l;
    }
}
static void boxed(void *of, size_t from, size_t to) {
    Drawn *w = of;
    for (size_t i = from; i < to; i++) {
        V3 lo = FAR_UP, hi = FAR_DOWN;
        for (size_t k = 0; k < w->g->moments; k++) {
            const FxLine *l = &AT(w->g->lines, k * w->g->many + i);
            for (int e = 0; e < 2; e++) for (int j = 0; j < 3; j++) { lo.c[j] = leastf(lo.c[j], l->at[e].c[j] - l->r[e] * REACH); hi.c[j] = mostf(hi.c[j], l->at[e].c[j] + l->r[e] * REACH); }
        }
        AT(w->boxes, i) = (Box3){lo, hi};
    }
}
FxGlows *fx_glows(Mem *mem, const FxGlow *all, size_t n, const Eye *eye, uint32_t across, size_t first, size_t most_, unsigned threads, FxFlames *flames) {
    FxGlows *g = one_of(mem, sizeof *g);
    g->moments = 1;
    for (size_t i = 0; i < n; i++) if (all[i].lines.n > g->moments) g->moments = all[i].lines.n;
    for (size_t i = 0; i < n; i++) {
        Cast c;
        if (!cast_of(mem, &all[i], &c) || first + g->casts.n >= most_) continue;
        c.light = first + g->casts.n;
        PUSH(mem, *flames, c.flame);
        PUSH(mem, g->casts, c);
    }
    Mem own;
    mem_open(&own);
    size_t cap = 0;
    FxLines *lines = mem_grow(&own, NULL, &cap, g->moments, sizeof *lines);
    for (size_t i = 0; i < n; i++) {
        if (!all[i].lines.n) continue;
        for (size_t k = 0; k < g->moments; k++) {
            FxLines l = AT(all[i].lines, k < all[i].lines.n ? k : all[i].lines.n - 1);
            for (size_t j = 0; j < l.n; j++) PUSH(&own, lines[k], AT(l, j));
        }
    }
    g->many = lines[0].n;
    SIZED(mem, g->lines, g->many * g->moments);
    Drawn w = {lines, eye, across, g, {0}};
    SIZED(&own, w.boxes, g->many);
    share(g->many * g->moments, 512, threads, widened, &w);
    share(g->many, 1024, threads, boxed, &w);
    g->tree = tree_of(mem, w.boxes);
    mem_close(&own);
    g->lo = FAR_UP;
    g->hi = FAR_DOWN;
    if (g->tree.nodes.n) { g->lo = AT(g->tree.nodes, 0).lo; g->hi = AT(g->tree.nodes, 0).hi; }
    for (size_t i = 0; i < n; i++) {
        for (size_t j = 0; j < all[i].chars.n; j++) PUSH(mem, g->chars, AT(all[i].chars, j));
        for (size_t j = 0; j < all[i].balls.n; j++) {
            FxBall b = AT(all[i].balls, j);
            V3 by = mul(b.speed, all[i].open);
            float r = b.r * b.reach + len(by) / 2.f;
            for (int k = 0; k < 3; k++) { g->lo.c[k] = leastf(g->lo.c[k], b.at.c[k] - r); g->hi.c[k] = mostf(g->hi.c[k], b.at.c[k] + r); }
            PUSH(mem, g->balls, b);
            PUSH(mem, g->by, by);
        }
        for (size_t j = 0; j < all[i].mists.n; j++) {
            FxMist m = AT(all[i].mists, j);
            for (int k = 0; k < 3; k++) { g->lo.c[k] = leastf(g->lo.c[k], m.lo.c[k]); g->hi.c[k] = mostf(g->hi.c[k], m.lo.c[k] + (float)m.n[k] * m.step); }
            PUSH(mem, g->mists, m);
        }
    }
    return g;
}
bool fx_glows_none(const FxGlows *g) { return !g->many && !g->balls.n && !g->mists.n; }
bool fx_glows_move(const FxGlows *g) {
    if (g->moments > 1) return true;
    for (size_t i = 0; i < g->by.n; i++) { V3 b = AT(g->by, i); if (!(b.c[0] == 0.f && b.c[1] == 0.f && b.c[2] == 0.f)) return true; }
    return false;
}
size_t fx_glows_bytes(const FxGlows *g) {
    size_t all = g->lines.n * sizeof(FxLine) + g->tree.nodes.n * sizeof(Node);
    for (size_t i = 0; i < g->mists.n; i++) all += AT(g->mists, i).heat.n * 4;
    for (size_t i = 0; i < g->casts.n; i++) all += AT(g->casts, i).burns.n * 12 + flame_bytes(AT(g->casts, i).flame);
    return all;
}
FxChars fx_glows_chars(const FxGlows *g) { return g->chars; }

typedef struct { FxGlows *g; V3 (*light)(void *of, V3 p); void *of; } LitBy;
static void lit_some(void *of, size_t from, size_t to) {
    const LitBy *w = of;
    size_t mid = w->g->moments / 2 * w->g->many;
    for (size_t i = from; i < to; i++) {
        const FxLine *m = &AT(w->g->lines, mid + i);
        if (!(m->hides > 0.f)) continue;
        V3 l = w->light(w->of, mul(add(m->at[0], m->at[1]), 0.5f));
        for (size_t k = 0; k < w->g->moments; k++) for (int e = 0; e < 2; e++) for (int j = 0; j < 3; j++) AT(w->g->lines, k * w->g->many + i).c[e].c[j] *= l.c[j];
    }
}
void fx_lit(FxGlows *g, V3 (*light)(void *of, V3 p), void *of, unsigned threads) { share(g->many, 16, threads, lit_some, &(LitBy){g, light, of}); }

/// What the air lets through, asked for at a few places, once.
typedef struct { bool is; float a, b, v[9]; } Dims;
static inline float seen(const Dims *d, float t) {
    if (!d->is) return 1.f;
    float x = withinf((t - d->a) / mostf(d->b - d->a, 1e-9f) * 8.f, 0.f, 7.999f);
    size_t i = whole_of(x);
    return d->v[i] + (d->v[i + 1] - d->v[i]) * (x - (float)i);
}
static V3 mist_along(const FxMist *m, V3 o, V3 d, float far, const Dims *dims) {
    float t[2] = {0.f, far};
    V3 out = NOUGHT;
    through_box(m->lo, v3(m->lo.c[0] + (float)m->n[0] * m->step, m->lo.c[1] + (float)m->n[1] * m->step, m->lo.c[2] + (float)m->n[2] * m->step), o, d, 1e-12f, t);
    if (t[1] <= t[0]) return out;
    float n = mostf(ceilf((t[1] - t[0]) / m->step), 1.f), go = (t[1] - t[0]) / n;
    for (size_t i = 0, all = whole_of(n); i < all; i++) {
        float at = t[0] + ((float)i + 0.5f) * go, h = mist_at(m, add(o, mul(d, at)));
        if (h > 1e-3f) out = add(out, mul(mist_gives(m, h), go * seen(dims, at)));
    }
    return out;
}
static inline FxLine between(const FxLine *a, const FxLine *b, float t) {
    return (FxLine){{lerp(a->at[0], b->at[0], t), lerp(a->at[1], b->at[1], t)}, {a->r[0] + (b->r[0] - a->r[0]) * t, a->r[1] + (b->r[1] - a->r[1]) * t}, {lerp(a->c[0], b->c[0], t), lerp(a->c[1], b->c[1], t)}, a->dot, a->hides + (b->hides - a->hides) * t};
}
V3 fx_along(const FxGlows *g, V3 o, V3 d, float far, float when, const FxPin *pin, FxDim dim, void *of, float *lets_) {
    V3 light = NOUGHT, po = pin ? pin->o : o, pd = pin ? pin->d : d;
    float lets = 1.f, in[2] = {0.f, far};
    // How far off what is solid is on the line from the middle of the lens.
    float pfar = pin && far < FLT_MAX ? dot(sub(add(o, mul(d, far)), po), pd) : far;
    through_box(g->lo, g->hi, o, d, 1e-12f, in);
    bool inside = in[1] > in[0];
    *lets_ = 1.f;
    if (!inside && !pin) return light;
    Dims dims = {.is = dim != NULL};
    if (dim) {
        dims.a = inside ? in[0] : 0.f;
        dims.b = inside ? in[1] : leastf(far, 1e6f);
        for (int i = 0; i < 9; i++) dims.v[i] = dim(of, dims.a + (dims.b - dims.a) * (float)i / 8.f);
    }
    // Balls first: what is behind a thick one is hidden by it, lines too, half way.
    enum { HIDE = 8 };
    float hid_at[HIDE], hid[HIDE];
    for (int i = 0; i < HIDE; i++) { hid_at[i] = FLT_MAX; hid[i] = 1.f; }
    for (size_t i = 0; i < g->balls.n; i++) {
        const FxBall *b = &AT(g->balls, i);
        V3 q = mul(sub(o, add(b->at, mul(AT(g->by, i), when - 0.5f))), 1.f / b->r);
        float near = -dot(q, d), off = sqrtf(mostf(dot(q, q) - near * near, 0.f)), c[4];
        if (off >= b->reach || near < -b->reach || (near - b->reach) * b->r > far) continue;
        FxPass p = {q, d, near, off, far / b->r};
        b->paint(b->of, &p, c);
        float k = seen(&dims, mostf(near, 0.f) * b->r);
        for (int j = 0; j < 3; j++) light.c[j] = light.c[j] * (1.f - c[3]) + c[j] * b->by * k;
        lets *= 1.f - c[3];
        if (i < HIDE) { hid_at[i] = near * b->r; hid[i] = 1.f - c[3]; }
    }
    for (size_t i = 0; i < g->mists.n; i++) light = add(light, mul(mist_along(&AT(g->mists, i), o, d, far, &dims), lets));
    if (!g->tree.nodes.n) { *lets_ = lets; return light; }
    float steps = (float)(g->moments - 1);
    size_t k = whole_of(when * steps), last = g->moments > 2 ? g->moments - 2 : 0, balls = g->balls.n < HIDE ? g->balls.n : HIDE;
    k = k < last ? k : last;
    float t = when * steps - (float)k, per[3];
    for (int j = 0; j < 3; j++) per[j] = 1.f / (fabsf(pd.c[j]) < 1e-12f ? copysignf(1e-12f, pd.c[j]) : pd.c[j]);
    uint32_t todo[64] = {0};
    for (size_t n = 1; n;) {
        uint32_t me = todo[--n];
        const Node *b = &AT(g->tree.nodes, me);
        float t0 = 0.f, t1 = pfar;
        for (int j = 0; j < 3; j++) {
            float x = (b->lo.c[j] - po.c[j]) * per[j], y = (b->hi.c[j] - po.c[j]) * per[j];
            t0 = mostf(t0, leastf(x, y));
            t1 = leastf(t1, mostf(x, y));
        }
        if (t0 > t1) continue;
        if (!b->many) {
            SPOT(todo, n) = b->from;
            SPOT(todo, n + 1) = me + 1;
            n += 2;
            continue;
        }
        const uint32_t *some = SPAN(g->tree.order, b->from, b->many);
        for (uint32_t j = 0; j < b->many; j++) {
            const FxLine *l = &AT(g->lines, k * g->many + some[j]);
            FxLine now;
            if (g->moments > 1) { now = between(l, &AT(g->lines, (k + 1) * g->many + some[j]), t); l = &now; }
            V3 c;
            float z, h;
            if (!stroke(l, po, pd, pfar, &c, &z, &h)) continue;
            float through = 1.f;
            for (size_t i = 0; i < balls; i++) if (z > hid_at[i]) through *= hid[i];
            light = add(mul(light, 1.f - h), mul(c, seen(&dims, z) * through));
            lets *= 1.f - h;
        }
    }
    *lets_ = lets;
    return light;
}
V3 fx_share(const FxGlows *g, V3 o, V3 d, float far, const float *odds, float pdf, FxDim dim, void *of) {
    V3 out = NOUGHT;
    for (size_t i = 0; i < g->casts.n; i++) {
        float at;
        V3 l = cast_share(&AT(g->casts, i), o, d, far, odds, pdf, &at);
        if (!(l.c[0] == 0.f && l.c[1] == 0.f && l.c[2] == 0.f)) out = add(out, mul(l, dim ? dim(of, at) : 1.f));
    }
    return out;
}

GpuGlows *fx_told(Mem *mem, const FxGlows *g) {
    GpuGlows *o = one_of(mem, sizeof *o);
    LIST(GpuLine, Lines); LIST(GpuNode, Knots); LIST(GpuBall, Balls); LIST(GpuMist, Mists); LIST(GpuCast, Lit); LIST(GpuChar, Chars);
    Lines lines = {0}; Knots nodes = {0}; Balls balls = {0}; Mists mists = {0}; Lit casts = {0}; Chars chars = {0};
    SIZED(mem, lines, g->lines.n);
    for (size_t i = 0; i < lines.n; i++) { const FxLine *l = &AT(g->lines, i); lines.p[i] = (GpuLine){{l->at[0], l->at[1]}, {l->r[0], l->r[1]}, {l->c[0], l->c[1]}, l->dot, l->hides}; }
    SIZED(mem, nodes, g->tree.nodes.n);
    for (size_t i = 0; i < nodes.n; i++) { const Node *n = &AT(g->tree.nodes, i); nodes.p[i] = (GpuNode){n->lo, n->hi, n->from, n->many}; }
    for (size_t i = 0; i < g->balls.n; i++) {
        const FxBall *b = &AT(g->balls, i);
        GpuBall a = {.at = b->at, .goes = AT(g->by, i), .r = b->r, .reach = b->reach, .by = b->by};
        if (!fx_orb_told(b, &a) && !fx_ring_told(mem, b, &a) && !fx_bed_told(b, &a) && !fx_flame_told(b, &a)) return NULL;
        PUSH(mem, balls, a);
    }
    for (size_t i = 0; i < g->mists.n; i++) {
        const FxMist *m = &AT(g->mists, i);
        PUSH(mem, mists, (GpuMist){m->lo, m->step, {m->n[0], m->n[1], m->n[2]}, m->heat.p, m->heat.n, {m->ramp[0], m->ramp[1], m->ramp[2]}, m->glow});
    }
    for (size_t i = 0; i < g->casts.n; i++) {
        const Cast *c = &AT(g->casts, i);
        Ids words = flame_words(mem, c->flame);
        PUSH(mem, casts, (GpuCast){c->light, words.p, words.n, c->lo, c->wide, {c->n[0], c->n[1], c->n[2]}, c->burns.p, c->burns.n});
    }
    for (size_t i = 0; i < g->chars.n; i++) {
        const FxChar *c = &AT(g->chars, i);
        PUSH(mem, chars, (GpuChar){c->foot, c->round, c->high, c->block, c->seed, c->breath, {c->ramp[0], c->ramp[1], c->ramp[2]}, c->by});
    }
    *o = (GpuGlows){.lines = lines.p, .many = g->many, .moments = g->moments, .nodes = nodes.p, .n_nodes = nodes.n, .order = g->tree.order.p, .n_order = g->tree.order.n, .balls = balls.p, .n_balls = balls.n,
        .mists = mists.p, .n_mists = mists.n, .casts = casts.p, .n_casts = casts.n, .chars = chars.p, .n_chars = chars.n, .lo = g->lo, .hi = g->hi};
    fx_tiles(o->tiles);
    return o;
}

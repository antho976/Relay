// Water and ways on the land: streams cut into it that go down in steps, pools, a lake, and paths. The C of src/world/course.rs.
//
// All of it is laid on the finished heights: a stream finds how high its water is all along, is given its falls, and the ground is brought
// down (or up) to its bed and its banks. The same heights are asked for by the water's own surface, so the two always meet.
#include <stdio.h>
#include <stdlib.h>
#include "world/course.h"

const char *world_shown(Mem *m, double x) {
    char t[400];
    for (int p = 0; p < 330; p++) { snprintf(t, sizeof t, "%.*f", p, x); if (strtod(t, NULL) == x) break; }
    return world_why(m, "%s", t);
}
const char *world_shownf(Mem *m, float x) {
    char t[400];
    for (int p = 0; p < 60; p++) { snprintf(t, sizeof t, "%.*f", p, (double)x); if (strtof(t, NULL) == x) break; }
    return world_why(m, "%s", t);
}

typedef struct { size_t i; float t; } Spot;
static Spot spot(const Course *c, float s) { float x = withinf(s / c->step, 0.f, (float)(c->p.n - 1)); size_t i = lower_n(place((double)x), c->p.n - 2); return (Spot){i, x - (float)i}; }
static float between(Floats v, Spot q) { float a = AT(v, q.i), b = AT(v, q.i + 1); return a + (b - a) * q.t; }
float course_long(const Course *c) { return c->step * (float)(c->p.n - 1); }
V2 course_place(const Course *c, float s) { Spot q = spot(c, s); V2 a = AT(c->p, q.i), b = AT(c->p, q.i + 1); return uv2(a.c[0] + (b.c[0] - a.c[0]) * q.t, a.c[1] + (b.c[1] - a.c[1]) * q.t); }
V2 course_way(const Course *c, float s) {
    V2 a = course_place(c, s - c->step), b = course_place(c, s + c->step); float x = b.c[0] - a.c[0], y = b.c[1] - a.c[1], l = mostf(hypotf(x, y), 1e-6f);
    return uv2(x / l, y / l);
}
float course_half(const Course *c, float s) { return between(c->half, spot(c, s)); }
float course_high(const Course *c, float s) { return between(c->z, spot(c, s)); }
float course_shift(const Course *c, V2 p) {
    float r = c->ragged, x = p.c[0], y = p.c[1];
    if (r <= 0.f) return 0.f;
    float k = 1.f / (r * 1.6f);
    return r * (noise2(x * k, y * k, 0.4f, c->seed) + 0.5f * noise2(x * k * 2.7f, y * k * 2.7f, 0.9f, c->seed ^ 5));
}
V2 course_across(const Course *c, float s, float x) { V2 o = course_place(c, s), d = course_way(c, s); return uv2(o.c[0] - d.c[1] * x, o.c[1] + d.c[0] * x); }
size_t course_after(const Course *c, float s) { size_t n = 0; for (size_t i = 0; i < c->leaps.n; i++) n += s > c->leaps.p[i].at + c->leaps.p[i].run * 0.5f; return n; }
float course_flat(const Course *c, float s, size_t k) {
    float sum = -0.f;
    if (!c->leaps.n) return course_high(c, s);
    for (size_t i = 0; i < k; i++) sum += AT(c->leaps, i).high;
    return c->first - c->gentle * s - sum;
}
/// Times its depth: next to nothing over a lip, and a hollow where it lands.
static float deep_at(const Course *c, float s) {
    float less = 0.f, more = 0.f;
    for (size_t i = 0; i < c->leaps.n; i++) {
        const Leap *l = &c->leaps.p[i]; float x = (s - l->at) / c->width, d = x < 0.f ? -0.88f * expf(-squaref(x * 2.4f)) : s < l->at + l->run * 0.6f ? -0.88f : 0.5f * expf(-squaref((x - 0.35f) * 2.6f));
        less = leastf(less, d);
        more = mostf(more, d);
    }
    return 1.f + (less < -0.02f ? less : more);
}
#define TAUF ((float)TAU64)
float still_out(const Still *w, float a) {
    size_t n = w->rim.n; float x = rest32(a / TAUF, 1.f) * (float)n; size_t i = place((double)x) % n; float v = AT(w->rim, i);
    return v + (AT(w->rim, (i + 1) % n) - v) * fractf(x);
}

/// The heights that only go down and are nowhere over the ground: water cuts through what rises in its way, it is never dammed up.
static void downward(Floats z) { float low = 3.40282347e38f; for (size_t i = 0; i < z.n; i++) { low = leastf(low, z.p[i]); z.p[i] = low; } }
static void smoothed(Mem *m, Floats v, size_t wide_) {
    Reals sum = {0};
    SIZED(m, sum, v.n + 1);
    for (int round = 0; round < 3; round++) {
        sum.p[0] = 0.;
        for (size_t i = 0; i < v.n; i++) sum.p[i + 1] = sum.p[i] + (double)v.p[i];
        for (size_t i = 0; i < v.n; i++) { size_t w = lower_n(lower_n(wide_, i), v.n - 1 - i); v.p[i] = (float)((sum.p[i + w + 1] - sum.p[i - w]) / (double)(2 * w + 1)); }
    }
}
/// One of the places, or the one there would be before the first and after the last.
static V2 knot(V2s at, ptrdiff_t i) {
    size_t n = at.n; V2 a, b;
    if (i >= 0 && (size_t)i < n) return AT(at, i);
    a = AT(at, i < 0 ? 0 : n - 1);
    b = AT(at, i < 0 ? 1 : n - 2);
    return uv2(2.f * a.c[0] - b.c[0], 2.f * a.c[1] - b.c[1]);
}
/// A smooth line through some places, so many metres from one to the next.
static V2s drawn(Mem *m, V2s at, float step) {
    V2s fine = {0}, out = {0}; float left = step;
    for (size_t i = 0; i + 1 < at.n; i++) {
        V2 a = knot(at, (ptrdiff_t)i - 1), b = AT(at, i), c = AT(at, i + 1), d = knot(at, (ptrdiff_t)i + 2); size_t k = place((double)withinf(ceilf(hypotf(c.c[0] - b.c[0], c.c[1] - b.c[1]) / step * 4.f), 4.f, 4000.f));
        for (size_t j = 0; j < k; j++) {
            float t = (float)j / (float)k; V2 p;
            for (int q = 0; q < 2; q++) { float A = a.c[q], B = b.c[q], C = c.c[q], D = d.c[q]; p.c[q] = 0.5f * (2.f * B + (C - A) * t + (2.f * A - 5.f * B + 4.f * C - D) * t * t + (3.f * B - 3.f * C + D - A) * t * t * t); }
            PUSH(m, fine, p);
        }
    }
    PUSH(m, fine, LAST(at));
    PUSH(m, out, fine.p[0]);
    for (size_t i = 0; i + 1 < fine.n; i++) {
        V2 a = fine.p[i], b = fine.p[i + 1];
        for (;;) {
            float x = b.c[0] - a.c[0], y = b.c[1] - a.c[1], l = hypotf(x, y);
            if (l < left) { left -= l; break; }
            a = uv2(a.c[0] + x * left / l, a.c[1] + y * left / l);
            PUSH(m, out, a);
            left = step;
        }
    }
    if (out.n < 2) PUSH(m, out, LAST(at));
    return out;
}

/// How near a place of the map is to a line, where it is near at all: metres to it, and how far down it that is.
typedef struct { size_t i; float d, at; } Beside;
LIST(Beside, Besides);
static Besides nearest(Mem *m, const Ground *g, const Course *c, float reach) {
    float half = g->step * (float)(g->n - 1) / 2.f; Floats best = {0}, at = {0}; Besides out = {0}; size_t whole_[2][2] = {{SIZE_MAX, 0}, {SIZE_MAX, 0}}, wide_ = 0;
    // Long bits of it at once, for each is near to the same places.
    size_t hop = upper_n(place((double)(reach / c->step / 3.f)), 1), last = c->p.n - 1;
    for (int pass = 0; pass < 2; pass++) {
        for (size_t from = 0; from < last; from += hop) {
            size_t to = lower_n(from + hop, last), box[2][2];
            for (int k = 0; k < 2; k++) {
                float a = 3.40282347e38f, b = -3.40282347e38f;
                for (size_t i = from; i <= to; i++) { float x = AT(c->p, i).c[k]; a = leastf(a, x); b = mostf(b, x); }
                box[k][0] = place((double)mostf(floorf((a - reach + half) / g->step), 0.f));
                box[k][1] = place((double)withinf(ceilf((b + reach + half) / g->step), 0.f, (float)(g->n - 1)));
                if (!pass) { whole_[k][0] = lower_n(whole_[k][0], box[k][0]); whole_[k][1] = upper_n(whole_[k][1], box[k][1]); }
            }
            if (!pass) continue;
            for (size_t y = box[1][0]; y <= box[1][1]; y++) for (size_t x = box[0][0]; x <= box[0][1]; x++) {
                float px = (float)x * g->step - half, py = (float)y * g->step - half, d2_ = 3.40282347e38f, s = 0.f;
                for (size_t j = from; j < to; j++) {
                    V2 a = c->p.p[j], b = c->p.p[j + 1]; float ex = b.c[0] - a.c[0], ey = b.c[1] - a.c[1], qx = px - a.c[0], qy = py - a.c[1], t = withinf((qx * ex + qy * ey) / mostf(ex * ex + ey * ey, 1e-12f), 0.f, 1.f), d = squaref(qx - ex * t) + squaref(qy - ey * t);
                    if (d < d2_) { d2_ = d; s = (float)j + t; }
                }
                if (d2_ > reach * reach) continue;
                size_t i = (y - whole_[1][0]) * wide_ + (x - whole_[0][0]);
                if (sqrtf(d2_) < AT(best, i)) { AT(best, i) = sqrtf(d2_); AT(at, i) = s * c->step; }
            }
        }
        if (pass) break;
        if (whole_[0][0] > whole_[0][1] || whole_[1][0] > whole_[1][1]) return out;
        wide_ = whole_[0][1] - whole_[0][0] + 1;
        SIZED(m, best, wide_ * (whole_[1][1] - whole_[1][0] + 1)); SIZED(m, at, best.n);
        FILL(best, 3.40282347e38f);
    }
    for (size_t i = 0; i < best.n; i++) if (best.p[i] < 3.40282347e38f) PUSH(m, out, (Beside){(i / wide_ + whole_[1][0]) * g->n + i % wide_ + whole_[0][0], best.p[i], at.p[i]});
    return out;
}

typedef struct { float at, high; } Fall_;
LIST(Fall_, Falls_);
static float luck(uint32_t seed, size_t k, int s) { return noise_unit(noise_hash((int32_t)k, s, 7, seed)); }
/// Often in two leaps with a ledge between: the first's share of the height, and how far on the second is.
static bool two(uint32_t seed, size_t k, float high, float width, float o[2]) { o[0] = 0.35f + 0.3f * luck(seed, k, 3); o[1] = width * (0.15f + 0.25f * luck(seed, k, 4)); return luck(seed, k, 2) < 0.55f && high > width * 0.25f; }
/// How high the water is down its course: level stretches with falls between them. `z` becomes that; where it falls, and how high.
static Falls_ stepped(Mem *m, Course *c, Floats z, RU32Opt falls, uint32_t seed) {
    size_t n = z.n, i = 0, k = 0; float step = c->step, width = c->width, long_ = step * (float)(n - 1), drop = z.p[0] - z.p[n - 1], most_ = floorf(long_ / (width * 2.4f)); Falls_ feet = {0}, steps = {0}; Floats at = {0}, mid = {0}, out = {0};
    size_t ask = place((double)(falls.is ? leastf((float)falls.v, most_ * 2.f) : drop / long_ < 0.012f ? 0.f : leastf(roundf(drop / (width * 0.34f)), most_ * 2.f)));
    c->first = z.p[0];
    c->gentle = 0.f;
    c->z = z;
    if (!ask || drop < width * 0.05f) return feet;
    // Where the ground has gone down by so much, so they stand where it is steep; those that would stand in one another are one.
    for (; k < ask; k++) {
        float to = z.p[0] - drop * ((float)k + 0.5f + (luck(seed, k, 1) - 0.5f) * 0.5f) / (float)ask;
        while (i < n - 1 && z.p[i] > to) i++;
        float s = (float)i * step;
        if (s > width * 0.6f && s < long_ - width * 0.4f && (!at.n || s - LAST(at) > width * (0.8f + 0.9f * luck(seed, k, 5)))) PUSH(m, at, s);
    }
    // What it goes down between them, and the height of the ground near the end of each stretch: it lies in the land, not on it.
    float gentle = leastf(drop / long_ * 0.25f, 0.02f), fell = 0.f;
    for (k = 0; k <= at.n; k++) { float a = k ? at.p[k - 1] : 0.f, b = k == at.n ? long_ : at.p[k], q = a + (b - a) * 0.8f; PUSH(m, mid, AT(z, lower_n(place((double)(q / step)), n - 1)) + gentle * q); }
    for (k = 0; k < at.n; k++) PUSH(m, steps, (Fall_){at.p[k], mostf(mid.p[k] - mid.p[k + 1], 0.f)});
    for (k = 0; k < steps.n; k++) {
        float a = steps.p[k].at, high = steps.p[k].high, run = 0.10f * high + 0.12f, o[2]; Leap l[2] = {{a, run, high}, {0.f, 0.f, 0.f}};
        if (two(seed, k, high, width, o)) { l[0].high = o[0] * high; l[1] = (Leap){a + run + o[1], run, (1.f - o[0]) * high}; }
        for (int j = 0; j < 2; j++) if (l[j].high > 1e-4f) PUSH(m, c->leaps, l[j]);
    }
    SIZED(m, out, n);
    for (i = 0, k = 0; i < n; i++) {
        float s = (float)i * step;
        while (k < steps.n && s > steps.p[k].at + steps.p[k].high * 0.6f + width) fell += steps.p[k++].high;
        float h = mid.p[0] - gentle * s - fell;
        if (k < steps.n) {
            float from = steps.p[k].at, high = steps.p[k].high, run = 0.10f * high + 0.12f, o[2];
            h -= high * (two(seed, k, high, width, o) ? o[0] * grid_smoothstep(from, from + run, s) + (1.f - o[0]) * grid_smoothstep(from + run + o[1], from + run + o[1] + run, s) : grid_smoothstep(from, from + run, s));
        }
        out.p[i] = h;
    }
    for (k = 0; k < steps.n; k++) if (steps.p[k].high > width * 0.08f) PUSH(m, feet, (Fall_){steps.p[k].at + 0.12f * steps.p[k].high + 0.2f, steps.p[k].high});
    c->z = out;
    c->first = mid.p[0];
    c->gentle = gentle;
    return feet;
}

static size_t doubled(size_t x) { size_t o = 1; while (o < x) o *= 2; return o; }     // next_power_of_two
static Why inside(Mem *m, float half, D2 p, const char *what) {
    if (fabs(p.c[0]) <= (double)half && fabs(p.c[1]) <= (double)half) return NULL;
    return world_why(m, "%s at (%s, %s) is off the land, which goes %s metres each way from its middle", what, world_shown(m, p.c[0]), world_shown(m, p.c[1]), world_shownf(m, half));
}
static Why fits(Mem *m, const Ground *g, float half, double w, const char *what) {
    if ((float)w >= g->step * 2.5f) return NULL;
    return world_why(m, "%s %s metres wide is too narrow for land with a height each %.2f metres: res=%zu or more, or a wider one", what, world_shown(m, w), (double)g->step, doubled(many_of(ceil(2.5 * 2. * (double)half / w)) + 1) + 1);
}
static bool one_wrong(Mem *m, const Ground *g, float half, D2s at, double width, const char *what, Why *why) {
    *why = NULL;
    for (size_t i = 0; i < at.n && !*why; i++) *why = inside(m, half, at.p[i], what);
    if (!*why) *why = at.n ? fits(m, g, half, width, what) : "a line on the land with no places";
    return *why != NULL;
}
static V2s narrowed(Mem *m, D2s at) { V2s o = {0}; for (size_t i = 0; i < at.n; i++) PUSH(m, o, uv2((float)at.p[i].c[0], (float)at.p[i].c[1])); return o; }

/// The way water goes from a place on, over the land as it lies.
static size_t cell_of(const Ground *g, float half, double x) { return lower_n(place((double)mostf(roundf(((float)x + half) / g->step), 1.f)), g->n - 2); }
static Why own_way(Mem *m, const Ground *g, D2 from, float width, unsigned threads, V2s *out) {
    size_t n = g->n, hop = place((double)mostf(ceilf(width * 2.2f / g->step), 2.f)); float half = g->step * (float)(n - 1) / 2.f, l = -0.f; Ids to = ground_drains(m, g, threads);
    size_t i = cell_of(g, half, from.c[1]) * n + cell_of(g, half, from.c[0]);
    PUSH(m, *out, uv2((float)from.c[0], (float)from.c[1]));
    for (size_t k = 1;; k++) {
        size_t next = AT(to, i); bool end = next == i || k > n * 8;
        i = end ? i : next;
        if (end || k % hop == 0) PUSH(m, *out, uv2((float)(i % n) * g->step - half, (float)(i / n) * g->step - half));
        if (end) break;
    }
    for (size_t k = 0; k + 1 < out->n; k++) l += hypotf(out->p[k + 1].c[0] - out->p[k].c[0], out->p[k + 1].c[1] - out->p[k].c[1]);
    if (l < width * 3.f) return world_why(m, "a stream that springs at (%s, %s) runs only %.0f metres to the edge of the land or a hollow: start it higher up, or say where it goes with [(x, y), (x, y), ..]", world_shown(m, from.c[0]), world_shown(m, from.c[1]), (double)l);
    return NULL;
}

bool course_none(const RLandMarks *a) { return !a->streams.n && !a->pools.n && !a->paths.n && !a->lake.is; }
/// So near that a place `x`, `y` of the map lies in one of the pools.
static bool in_still(Stills all, float x, float y) { for (size_t i = 0; i < all.n; i++) { float a = x - all.p[i].at.c[0], b = y - all.p[i].at.c[1]; if (hypotf(a, b) < still_out(&all.p[i], atan2f(b, a))) return true; } return false; }

static void pool_lay(Mem *m, Ground *g, const RPool *p, uint32_t s, float half) {
    float r = (float)p->r, x0 = (float)p->at.c[0], y0 = (float)p->at.c[1], round_[96], far = r * 2.2f; Still w = {.at = v3(x0, y0, 0.f)};
    for (int j = 0; j < 96; j++) { float a = TAUF * (float)j / 96.f, y = sinf(a), x = cosf(a); PUSH(m, w.rim, r * (1.f + 0.16f * noise2(x * 1.1f, y * 1.1f, 0.3f, s) + 0.07f * noise2(x * 3.1f, y * 3.1f, 0.7f, s))); }
    for (int j = 0; j < 96; j++) {
        float a = TAUF * (float)j / 96.f, q = still_out(&w, a) * 1.1f, z = ground_at(g, (double)(x0 + cosf(a) * q), (double)(y0 + sinf(a) * q)); int k = j;
        for (; k > 0 && rank(round_[k - 1]) > rank(z); k--) round_[k] = round_[k - 1];
        round_[k] = z;
    }
    float level = round_[14];
    for (size_t i = 0; i < g->h.n; i++) {
        float x = (float)(i % g->n) * g->step - half - x0, y = (float)(i / g->n) * g->step - half - y0, *z = &g->h.p[i];
        if (fabsf(x) > far || fabsf(y) > far) continue;
        float l = hypotf(x, y), e = l / still_out(&w, atan2f(y, x));
        if (e < 1.f) *z = level - (float)p->depth * powf(1.f - e * e, 0.6f);
        else { float edge = level + leastf(0.10f + 0.22f * (l - l / e), 0.6f + r * 0.05f); *z = edge + (*z - edge) * grid_smoothstep(0.f, 1.f, (e - 1.f) / (0.25f + leastf(fabsf(*z - level) / r, 0.9f))); }
        AT(g->wet, i) = mostf(AT(g->wet, i), 1.f - grid_smoothstep(0.97f, 1.06f + 0.5f / r, e));
    }
    w.at.c[2] = level;
    PUSH(m, g->stills, w);
}
static Why stream_lay(Mem *m, Ground *g, const RStream *w, uint32_t s, float half, unsigned threads) {
    float width = (float)w->width, step = mostf(width / 14.f, g->step * 0.35f), bend = width * (w->at.n == 1 ? 0.25f : 0.9f), depth = (float)w->depth; V2s at = {0}; Why why; Floats raw = {0};
    if (w->at.n == 1) { if ((why = own_way(m, g, w->at.p[0], width, threads, &at))) return why; } else at = narrowed(m, w->at);
    Course c = {.p = drawn(m, at, step), .step = step, .ragged = width * 0.28f, .seed = s ^ 9, .width = width}; V2s p = c.p;
    // It winds a little of itself, and more where it is told no more than where to.
    for (size_t i = 0; i < p.n; i++) {
        float d = (float)i * step, e = leastf(leastf(d, step * (float)(p.n - 1) - d) / (width * 2.f), 1.f);
        for (int k = 0; k < 2; k++) p.p[i].c[k] = withinf(p.p[i].c[k] + bend * e * noise2(d / (width * 3.2f), k ? 7.7f : 0.3f, 0.2f, s), -half, half);
    }
    // How high the ground is about it: the lowest of three places across.
    for (size_t i = 0; i < p.n; i++) {
        V2 a = p.p[i ? i - 1 : 0], b = p.p[lower_n(i + 1, p.n - 1)]; float x = b.c[0] - a.c[0], y = b.c[1] - a.c[1], l = mostf(hypotf(x, y), 1e-6f), sx = -y / l * width * 0.45f, sy = x / l * width * 0.45f, low = 3.40282347e38f;
        for (int k = -1; k < 2; k++) low = leastf(low, ground_at(g, (double)(p.p[i].c[0] + sx * (float)k), (double)(p.p[i].c[1] + sy * (float)k)));
        PUSH(m, raw, low);
    }
    smoothed(m, raw, place((double)(width * 0.8f / step)));
    downward(raw);
    Falls_ feet = stepped(m, &c, raw, w->falls, s);
    for (size_t i = 0; i < p.n; i++) {
        // Narrow at a lip, wide where it falls in.
        float d = (float)i * step, near = -0.f, end;
        for (size_t k = 0; k < feet.n; k++) { float x = (d - feet.p[k].at) / width; near += leastf(feet.p[k].high / width, 1.f) * (0.55f * expf(-squaref(x - 0.9f) * 1.6f) - 0.35f * expf(-squaref(x + 0.35f) * 6.f)); }
        end = mostf(sqrtf(leastf(d / (width * 1.5f), 1.f)), 0.25f);
        PUSH(m, c.half, width / 2.f * end * withinf(1.f + 0.35f * noise2(d / (width * 1.7f), 3.3f, 0.6f, s ^ 3) + near, 0.45f, 2.f));
    }
    Besides beside = nearest(m, g, &c, width * 4.5f);
    for (size_t j = 0; j < beside.n; j++) {
        size_t i = beside.p[j].i; float at_ = beside.p[j].at, x = (float)(i % g->n) * g->step - half, y = (float)(i / g->n) * g->step - half, fx = x / width, fy = y / width;
        // Its shore is no line either.
        float d = mostf(beside.p[j].d + width * 0.10f * noise2(fx * 1.9f, fy * 1.9f, 0.2f, s ^ 21) + width * 0.05f * noise2(fx * 5.3f, fy * 5.3f, 0.2f, s ^ 22), 0.f), e = course_half(&c, at_), on_ = at_ + course_shift(&c, uv2(x, y)), level = course_high(&c, on_), z = AT(g->h, i);
        float bed = level - depth * deep_at(&c, on_) * powf(mostf(1.f - squaref(d / e), 0.f), 0.7f) * (0.75f + 0.5f * fabsf(noise2(fx * 3.f, fy * 3.f, 0.6f, s ^ 23)));
        bool still = in_still(g->stills, x, y);
        // It lays gravel down on one side and cuts the other, by turns.
        V2 o = course_place(&c, at_), v = course_way(&c, at_); float side = signumf(v.c[0] * (y - o.c[1]) - v.c[1] * (x - o.c[0])), bar = width * (0.05f + 1.5f * withinf(side * noise2(at_ / (width * 3.4f), 0.5f, 0.7f, s ^ 24) - 0.08f, 0.f, 0.62f)), splash = 0.f, *wet = &AT(g->wet, i);
        if (d < e) z = still ? leastf(z, bed) : bed;
        else if (!still) {
            // A shelf of gravel that hardly rises out of the water, the bank a flood has cut behind it, and what it left of the ground.
            float on = mostf(d - e - bar, 0.f), shelf = level + width * 0.015f + leastf(d - e, bar) * 0.05f, cut = leastf(width * 0.055f, 1.5f) * (0.75f + 0.6f * noise2(fx * 0.8f, fy * 0.8f, 0.4f, s ^ 25));
            float edge = shelf + cut * grid_smoothstep(0.f, width * 0.10f, on) + on * (0.05f + 0.10f * leastf(on / width, 2.f)), run = withinf(1.5f * fabsf(z - level), width * 0.7f, width * 3.2f);
            z = edge + (z - edge) * grid_smoothstep(0.f, 1.f, on / run);
        }
        g->h.p[i] = z;
        for (size_t k = 0; k < feet.n; k++) { float f = feet.p[k].at, h = feet.p[k].high; splash = mostf(splash, mostf(h * 0.7f * (1.f - fabsf(at_ - f - 0.4f * h) / (h * 1.6f + 0.5f)), 0.f)); }
        *wet = mostf(mostf(*wet, 1.f - grid_smoothstep(e * 0.94f, e + width * 0.16f + 0.5f + splash, d)), 0.47f * (1.f - grid_smoothstep(e + bar * 0.9f, e + bar * 1.05f + width * 0.05f, d)));
    }
    for (size_t k = 0; k < feet.n; k++) { float f = feet.p[k].at, h = feet.p[k].high; V2 q = course_place(&c, f + 0.2f * h); PUSH(m, g->feet, (Splash){v3(q.c[0], q.c[1], course_high(&c, f + 0.3f * h + 0.3f)), h, course_half(&c, f)}); }
    if (w->stones > 0.) spill_stones(m, &c, g, (float)w->stones, s ^ 31, &g->stones);
    PUSH(m, g->lines, c);
    return NULL;
}
static void path_lay(Mem *m, Ground *g, const RLandPath *w, uint32_t s, float half) {
    float width = (float)w->width, step = mostf(width / 6.f, g->step * 0.5f); Course c = {.p = drawn(m, narrowed(m, w->at), step), .step = step, .seed = s, .width = width}; Besides beside;
    for (size_t i = 0; i < c.p.n; i++) { float d = (float)i * step; for (int k = 0; k < 2; k++) c.p.p[i].c[k] = withinf(c.p.p[i].c[k] + width * 0.45f * noise2(d / (width * 5.f), (float)k * 7.4f, 0.2f, s), -half, half); }
    for (size_t i = 0; i < c.p.n; i++) { PUSH(m, c.z, ground_at(g, (double)c.p.p[i].c[0], (double)c.p.p[i].c[1])); PUSH(m, c.half, width / 2.f); }
    smoothed(m, c.z, place((double)(width * 1.2f / step)));
    beside = nearest(m, g, &c, width * 2.f);
    for (size_t j = 0; j < beside.n; j++) {
        size_t i = beside.p[j].i; float d = beside.p[j].d, dry = 1.f - AT(g->wet, i), x = (float)(i % g->n) * g->step - half, y = (float)(i / g->n) * g->step - half, e = d + width * 0.14f * noise2(x / width * 2.2f, y / width * 2.2f, 0.2f, s ^ 1), on = (1.f - grid_smoothstep(width * 0.45f, width * 1.6f, d)) * dry;
        AT(g->h, i) += (course_high(&c, beside.p[j].at) - 0.03f * width - AT(g->h, i)) * on;
        AT(g->way, i) = mostf(AT(g->way, i), (1.f - grid_smoothstep(width * 0.30f, width * 0.62f, e)) * dry);
    }
}

/// Lays all of it on the land. Says why not in words.
Why course_lay(Mem *m, Ground *g, const RLandMarks *all, uint32_t seed, unsigned threads) {
    float half = g->step * (float)(g->n - 1) / 2.f; Why why;
    floats_to(m, &g->wet, g->h.n, 0.f);
    floats_to(m, &g->way, g->h.n, 0.f);
    g->lake = all->lake.is;
    g->level = (float)all->lake.v;
    for (size_t k = 0; k < all->pools.n; k++) {
        const RPool *p = &all->pools.p[k];
        if ((why = inside(m, half, p->at, "a pool")) || (why = fits(m, g, half, p->r * 2., "a pool"))) return why;
        pool_lay(m, g, p, seed ^ 0x9001 ^ ((uint32_t)k * 7919), half);
    }
    for (size_t k = 0; k < all->streams.n; k++) {
        const RStream *w = &all->streams.p[k];
        if (one_wrong(m, g, half, w->at, w->width, "a stream", &why) || (why = stream_lay(m, g, w, seed ^ 0x57ea ^ ((uint32_t)k * 7919), half, threads))) return why;
    }
    if (g->lake) for (size_t i = 0; i < g->h.n; i++) g->wet.p[i] = mostf(g->wet.p[i], 1.f - grid_smoothstep(g->level + 0.05f, g->level + 0.7f, g->h.p[i]));
    for (size_t k = 0; k < all->paths.n; k++) {
        const RLandPath *w = &all->paths.p[k];
        if (one_wrong(m, g, half, w->at, w->width, "a path", &why)) return why;
        path_lay(m, g, w, seed ^ 0xFA7 ^ ((uint32_t)k * 7919), half);
    }
    return NULL;
}

Floats course_off(Mem *m, Floats mark, size_t n, float step) {
    static const struct { int x, y; float l; } NEAR[4] = {{-1, 0, 1.f}, {0, -1, 1.f}, {-1, -1, 1.41421356237309504880f}, {1, -1, 1.41421356237309504880f}}; Floats d = {0};
    SIZED(m, d, mark.n);
    for (size_t i = 0; i < mark.n; i++) d.p[i] = mark.p[i] > 0.5f ? 0.f : 1e9f;
    // Two sweeps over it, there and back.
    for (int back = 0; back < 2; back++) for (size_t j = 0; j < n * n; j++) {
        size_t i = back ? n * n - 1 - j : j; float b = AT(d, i);
        for (int k = 0; k < 4; k++) { ptrdiff_t x = (ptrdiff_t)(i % n) + (back ? -NEAR[k].x : NEAR[k].x), y = (ptrdiff_t)(i / n) + (back ? -NEAR[k].y : NEAR[k].y); if (x >= 0 && y >= 0 && x < (ptrdiff_t)n && y < (ptrdiff_t)n) b = leastf(b, AT(d, (size_t)y * n + (size_t)x) + NEAR[k].l); }
        d.p[i] = b;
    }
    for (size_t i = 0; i < d.n; i++) d.p[i] *= step;
    return d;
}

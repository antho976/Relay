// The last: the smooth foot a shoe is made on, as a shoemaker has it. It is measured from the body (how long, how wide at the heel and the ball, how
// high the instep, how thick the leg all the way up), and shaped as shoes are: one toe box, a rounded heel, an instep that runs into the leg.
// The C of src/rig/shoe/last.rs.
#include "shoe/in.h"
#include <stdarg.h>
#include <stdio.h>

const char *shoe_say(Mem *m, const char *how, ...) {
    va_list a, b;
    va_start(a, how);
    va_copy(b, a);
    const int n = vsnprintf(NULL, 0, how, a);
    va_end(a);
    if (n < 0) { va_end(b); return how; }
    size_t cap = 0;
    char *o = mem_grow(m, NULL, &cap, (size_t)n + 1, 1);
    vsnprintf(o, (size_t)n + 1, how, b);
    va_end(b);
    return o;
}

/// Through some (share of the length, value), its corners eased `soft` times.
static Tab tab_new(const V2 *p, size_t n, int soft) {
    Tab t;
    for (int i = 0; i < TAB; i++) {
        const float x = (float)i / (float)(TAB - 1);
        size_t k = 0;
        while (k < n && !(p[k].c[0] >= x)) k++;
        if (k == n) k = n - 1;
        if (k == 0) { t.t[i] = p[0].c[1]; continue; }
        const V2 a = p[k - 1], b = p[k];
        t.t[i] = a.c[1] + (b.c[1] - a.c[1]) * withinf((x - a.c[0]) / mostf(b.c[0] - a.c[0], 1e-6f), 0.f, 1.f);
    }
    for (int s = 0; s < soft; s++) {
        const Tab was = t;
        for (int i = 1; i < TAB - 1; i++) t.t[i] = (was.t[i - 1] + 2.f * was.t[i] + was.t[i + 1]) / 4.f;
    }
    return t;
}
#define TAB_OF(soft, ...) ({ const V2 of_[] = {__VA_ARGS__}; tab_new(of_, sizeof of_ / sizeof *of_, soft); })
#define P(x, y) {{x, y}}
static float tab_at(const Tab *t, float x) {
    x = withinf(x, 0.f, 1.f) * (float)(TAB - 1);
    const float i = floorf(x), f = x - floorf(x), g = 1.f - f;
    const float w[4] = {g * g * g / 6.f, (3.f * f * f * f - 6.f * f * f + 4.f) / 6.f, (3.f * g * g * g - 6.f * g * g + 4.f) / 6.f, f * f * f / 6.f};
    const int at = to_i32(i) < 0 ? 0 : to_i32(i) > TAB - 1 ? TAB - 1 : to_i32(i);       // as it is; gcc cannot tell
    float s = -0.f;
    for (int k = 0; k < 4; k++) { int j = at + k - 1; j = j < 0 ? 0 : j > TAB - 1 ? TAB - 1 : j; s += w[k] * SPOT(t->t, j); }
    return s;
}

// ---- the foot
static V3 flat(V3 v) { return unit(v3(v.c[0], v.c[1], 0.f)); }
static V3 aside(V3 ahead, float side) { const V3 v = cross(ahead, v3(0.f, 0.f, 1.f)); return mul(v, v.c[0] * side < 0.f ? -1.f : 1.f); }
static float half_of(const Foot *s, V3s own, float a, float b) {
    float r = 0.f;
    for (size_t i = 0; i < own.n; i++) { const V3 p = AT(own, i); const float t = p.c[1] / s->long_; if (t >= a && t < b && p.c[2] < s->ankle.c[2]) r = mostf(r, fabsf(p.c[0])); }
    return r;
}
static Bvh skin_of(Mem *m, const Foot *f, Flags on, ShoeSkins skins, unsigned threads) {
    Tri3s tris = {0};
    for (size_t i = 0; i < skins.n; i++) {
        const Figure *u = skins.p[i];
        for (size_t t = 0; t + 2 < u->mesh.corners.n; t += 3) {
            const uint32_t *v = SPAN(u->mesh.corners, t, 3);
            if (!AT(on, AT(u->skin, v[0]).c[0].bone) || !AT(on, AT(u->skin, v[1]).c[0].bone) || !AT(on, AT(u->skin, v[2]).c[0].bone)) continue;
            PUSH(m, tris, (Tri3){{foot_local(f, AT(u->mesh.at, v[0])), foot_local(f, AT(u->mesh.at, v[1])), foot_local(f, AT(u->mesh.at, v[2]))}});
        }
    }
    return bvh_new(m, tris, threads);
}
/// What a hand round the leg would feel.
typedef struct { const Foot *f; const Bvh *tree; float reach; const float *most_; } Feel;
static bool feel(const Feel *w, float z, float a, float *out) {
    const V3 c = shoe_foot_axis(w->f, z), d = v3(sinf(a), cosf(a), 0.f);
    Hit h;
    if (!bvh_ray(w->tree, add(c, mul(d, w->reach)), mul(d, -1.f), w->reach, &h)) return false;
    *out = w->reach - h.t;
    return true;
}
static bool feel_over(const void *of, float z, float a, float *out) { return feel(of, z, a, out); }
static bool feel_leg(const void *of, float z, float a, float *out) {
    const Feel *w = of;
    if (!feel(w, z, a, out)) return false;
    const Foot *s = w->f;
    const size_t row = place((double)roundf((z - s->low) / (s->knee.c[2] - s->low) * (float)(FITTED_ROWS - 1)));
    *out = leastf(*out, w->most_[least_of(row, FITTED_ROWS - 1)]);
    return true;
}
static int by_rank(const void *a, const void *b) { const int32_t x = rank(*(const float *)a), y = rank(*(const float *)b); return x < y ? -1 : x > y; }

bool shoe_foot(Mem *m, const Figure *f, Pose g, const size_t bones[3], Flags on, ShoeSkins skins, unsigned threads, Foot *out, const char **why) {
    const size_t calf = bones[0], foot = bones[1], ball = bones[2];
    if (calf == NO_BONE) { *why = "it has no calf"; return false; }
    if (foot == NO_BONE) { *why = "it has no foot"; return false; }
    if (!skins.n) { *why = "it has no skin"; return false; }
    const Figure *bare = skins.p[0];
    Mem own;
    mem_open(&own);
    V3s pts = {0};
    for (size_t i = 0; i < bare->skin.n && i < bare->mesh.at.n; i++) if (rig_under(f, AT(bare->skin, i).c[0].bone, foot)) PUSH(&own, pts, AT(bare->mesh.at, i));
    if (pts.n < 20) { *why = shoe_say(m, "no skin hangs on %s", AT(f->joints, foot).name); mem_close(&own); return false; }
    float floor_ = FLT_MAX;
    V3 sum = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < pts.n; i++) { floor_ = leastf(floor_, AT(pts, i).c[2]); sum = add(sum, AT(pts, i)); }
    const V3 a = AT(g, foot).t;
    V3 ahead = ball != NO_BONE ? flat(sub(AT(g, ball).t, a)) : flat(sub(mul(sum, 1.f / (float)pts.n), a));
    const float side = a.c[0] >= 0.f ? 1.f : -1.f;
    V3 o = v3(a.c[0], a.c[1], floor_), way = aside(ahead, side);           // out is away from the other foot
    float long_ = 0.f;
    // Its own line: from the middle of the heel through the middle of the ball.
    for (int t = 0; t < 3; t++) {
        float lo = FLT_MAX, hi = -FLT_MAX;
        for (size_t i = 0; i < pts.n; i++) { const float y = dot(sub(AT(pts, i), o), ahead); lo = leastf(lo, y); hi = mostf(hi, y); }
        long_ = hi - lo;
        V3 mid[2];
        for (int e = 0; e < 2; e++) {
            const float from = e ? 0.6f : 0.05f, to = e ? 0.78f : 0.22f;
            float l = FLT_MAX, h = -FLT_MAX;
            for (size_t i = 0; i < pts.n; i++) {
                const V3 d = sub(AT(pts, i), o);
                const float y = (dot(d, ahead) - lo) / long_;
                if (!(y >= from && y < to)) continue;
                const float x = dot(d, way);
                l = leastf(l, x);
                h = mostf(h, x);
            }
            mid[e] = add(add(o, mul(ahead, lo + long_ * (from + to) / 2.f)), mul(way, l < h ? (l + h) / 2.f : 0.f));
        }
        ahead = flat(sub(mid[1], mid[0]));
        way = aside(ahead, side);
        o = add(mid[0], mul(ahead, -long_ * 0.135f));
    }
    Foot s = {.o = o, .out = way, .ahead = ahead, .k = long_ / 0.265f, .long_ = long_, .leg = {.from = 0.f, .to = 1.f}};
    s.ankle = foot_local(&s, a);
    s.knee = foot_local(&s, AT(g, calf).t);
    s.ball = ball != NO_BONE ? foot_local(&s, AT(g, ball).t) : v3(0.f, long_ * 0.7f, s.ankle.c[2] * 0.3f);
    if (s.knee.c[2] < s.ankle.c[2] + 0.5f * long_) {
        *why = "its leg does not stand up from its foot: shoes are put on a body that stands, so have its bones at rest upright, feet down along -z, and lay it down in a clip";
        mem_close(&own);
        return false;
    }
    V3s mine = {0};
    for (size_t i = 0; i < pts.n; i++) PUSH(&own, mine, foot_local(&s, AT(pts, i)));
    const float heel = half_of(&s, mine, 0.05f, 0.25f), wide = half_of(&s, mine, 0.55f, 0.85f);
    s.wide[0] = heel;
    s.wide[1] = wide;
    for (int i = 0; i < 16; i++) {
        const float t = 0.3f + 0.7f * (float)i / 16.f;
        float z = -FLT_MAX;
        for (size_t j = 0; j < mine.n; j++) { const V3 p = AT(mine, j); const float y = p.c[1] / long_; if (y >= t && y < t + 0.7f / 16.f && fabsf(p.c[0]) < s.wide[1] * 0.7f) z = mostf(z, p.c[2]); }
        if (z > 0.f) PUSH(m, s.top, (V2){{t + 0.35f / 16.f, z}});
    }
    // ---- the leg, by what a hand round it would feel
    const Bvh tree = skin_of(&own, &s, on, skins, threads);
    s.low = s.ankle.c[2] - 0.004f * s.k;
    float rows[FITTED_ROWS];
    Feel w = {&s, &tree, 0.16f * mostf(s.k, (s.knee.c[2] - s.ankle.c[2]) / 0.41f), rows};
    // The instep, where the lowest rows meet it, is no leg.
    for (int i = 0; i < FITTED_ROWS; i++) {
        const float z = s.low + (s.knee.c[2] - s.low) * (float)i / (float)(FITTED_ROWS - 1);
        float l[16];
        size_t n = 0;
        for (int j = 0; j < 16; j++) { float r; if (feel(&w, z, (float)j / 16.f * TAU_, &r)) { SPOT(l, n) = r; n++; } }
        if (n) qsort(l, n, sizeof *l, by_rank);
        rows[i] = (n ? SPOT(l, n / 2) : 0.04f * s.k) * 1.5f;
    }
    s.leg = fitted_limb(m, s.low, s.knee.c[2], 0.04f * s.k, 5, (FittedFeel){&w, feel_leg}, threads);
    mem_close(&own);
    *out = s;
    return true;
}
void shoe_foot_up(Mem *m, Foot *f, V3 hip, float share_, Flags on, ShoeSkins skins, unsigned threads) {
    hip = foot_local(f, hip);
    if (hip.c[2] < f->knee.c[2] + 0.2f * f->long_) return;
    Mem own;
    mem_open(&own);
    const Bvh tree = skin_of(&own, f, on, skins, threads);
    f->higher = true;
    f->hip = hip;
    const float from = f->knee.c[2] - 0.04f * f->k, to = f->knee.c[2] + (hip.c[2] - f->knee.c[2]) * leastf(share_ + 0.12f, 0.95f);
    const Feel w = {f, &tree, 0.62f * (hip.c[2] - f->knee.c[2]), NULL};
    f->over = fitted_limb(m, from, to, 0.09f * f->k, 4, (FittedFeel){&w, feel_over}, threads);
    mem_close(&own);
}
float shoe_foot_reach(const Foot *f, float z, float usual) {
    const float own = usual * f->k;
    if (!f->higher || !(z > f->knee.c[2] - 0.04f * f->k)) return own;
    float r = 0.f;
    for (size_t i = 0; i < f->over.r.n; i++) r = mostf(r, AT(f->over.r, i));
    return mostf(own, r + 0.05f * f->k);
}
Foot shoe_foot_other(const Foot *f) {
    Foot o = *f;
    o.o.c[0] = -o.o.c[0];
    o.out.c[0] = -o.out.c[0];
    o.ahead.c[0] = -o.ahead.c[0];
    return o;
}
bool shoe_foot_twin(const Foot *f, const Foot *o) {
    if (f->leg.r.n != o->leg.r.n || f->leg.from != o->leg.from || f->leg.to != o->leg.to || f->long_ != o->long_) return false;
    for (int i = 0; i < 3; i++) if (f->ankle.c[i] != o->ankle.c[i]) return false;
    for (size_t i = 0; i < f->leg.r.n; i++) if (AT(f->leg.r, i) != AT(o->leg.r, i)) return false;
    return true;
}
/// `top` is changed where it lies: feet that share it are raised by a list of their own each.
void shoe_foot_raise(Foot *f, float by) {
    f->o.c[2] -= by;
    f->ankle.c[2] += by; f->ball.c[2] += by; f->knee.c[2] += by; f->low += by; f->leg.from += by; f->leg.to += by;
    for (size_t i = 0; i < f->top.n; i++) AT(f->top, i).c[1] += by;
    if (f->higher) { f->hip.c[2] += by; f->over.from += by; f->over.to += by; }
}
float shoe_foot_height(const Foot *f, float high) {
    if (f->higher && high > 1.f) return f->knee.c[2] + (high - 1.f) * (f->hip.c[2] - f->knee.c[2]);
    return f->ankle.c[2] + high * (f->knee.c[2] - f->ankle.c[2]);
}
V3 shoe_foot_axis(const Foot *f, float z) {
    const float k = (z - f->ankle.c[2]) / (f->knee.c[2] - f->ankle.c[2]);
    const V3 p = f->higher && k > 1.f ? lerp(f->knee, f->hip, leastf((z - f->knee.c[2]) / (f->hip.c[2] - f->knee.c[2]), 1.f)) : lerp(f->ankle, f->knee, withinf(k, -0.05f, 1.2f));
    return v3(p.c[0], p.c[1], z);
}
/// How thick the leg is there, seen from its line `a` radians round from the front to its outer side.
static float leg_at(const Foot *f, float z, float a) {
    const float own = fitted_limb_at(&f->leg, z, a);
    if (!f->higher) return own;
    const float up = ease((z - f->knee.c[2]) / (0.04f * f->k) + 0.7f);
    return up > 0.f ? own + (fitted_limb_at(&f->over, z, a) - own) * up : own;
}

// ---- the last
Last shoe_last(Mem *m, const Foot *foot, const Design *d) {
    (void)m;
    const float k = foot->k, y0 = -0.0045f * k, y1 = foot->long_ + d->ahead, ll = y1 - y0;
    const float wh = mostf(foot->wide[0] + (0.0035f - 0.0020f * d->slim) * k, (0.030f - 0.004f * d->slim) * k), wb = mostf(foot->wide[1] + (0.0025f - 0.0025f * d->slim) * k, (0.044f - 0.006f * d->slim) * k);
    const float b = (foot->long_ * 0.70f - y0) / ll;                        // where the ball is, of the shoe's own length
#define ENDS(x) (b + (1.f - b) * (x))
    const float side = d->taper[0], inner = d->taper[1];
    Last l = {.foot = *foot, .y0 = y0, .y1 = y1, .toe = {ENDS(d->toe[0]), d->toe[1], d->toe[2]}, .room = {d->room[0], d->room[1]}, .loose = d->loose, .slouch = d->slouch, .slim = d->slim};
    l.out = TAB_OF(5, P(0.f, wh), P(0.24f, wh * 1.01f), P(0.42f, (wh + wb) * 0.49f), P(b * 0.88f, wb * 1.0f), P(b, wb * 0.985f), P(ENDS(0.45f), wb * (1.f - side * 0.45f)), P(1.f, wb * (1.f - side)));
    l.inn = TAB_OF(5, P(0.f, wh), P(0.2f, wh), P(0.42f, wb * 0.76f), P(b * 0.86f, wb * 0.92f), P(b, wb * 0.99f), P(ENDS(0.45f), wb * (1.f - inner * 0.45f)), P(1.f, wb * (1.f - inner)));
    l.mid = TAB_OF(5, P(0.f, 0.f), P(b * 0.9f, 0.f), P(1.f, -wb * d->lean));
#define SEAT(t) (d->sole + (d->heel - d->sole) * (1.f - ease(((t) - 0.25f) / 0.36f)) + d->spring * sq(mostf(((t) - 0.74f) / 0.26f, 0.f)))
    // How high it is over where it meets the sole: over the foot that is in it, and never less than a toe box is.
    const float room = (0.0045f - 0.0020f * d->slim) * k;
    const Tab box = TAB_OF(1, P(0.f, 0.080f), P(0.32f, 0.080f), P(0.45f, 0.066f), P(0.56f, 0.052f), P(0.68f, 0.040f), P(0.80f, 0.032f), P(1.f, 0.029f));
    V2 high[TAB], seat[TAB];
    for (int i = 0; i < TAB; i++) {
        const float t = (float)i / (float)(TAB - 1), y = y0 + t * ll;
        float skin = -FLT_MAX;
        for (size_t j = 0; j < foot->top.n; j++) if (fabsf(AT(foot->top, j).c[0] * foot->long_ - y) < 0.022f * k) skin = mostf(skin, AT(foot->top, j).c[1]);
        const float least_ = tab_at(&box, t) * k * (1.f - d->slim * (0.22f + 0.38f * ease((t - 0.74f) / 0.26f)));
        high[i] = (V2){{t, mostf(least_, skin + room - SEAT(t))}};
        seat[i] = (V2){{t, SEAT(t)}};
    }
    // It only rises, from the toes back.
    for (int i = TAB - 2; i >= 0; i--) high[i].c[1] = mostf(high[i].c[1], high[i + 1].c[1] - 0.0002f * k);
    l.high = tab_new(high, TAB, 14);
    l.seat = tab_new(seat, TAB, 1);
    return l;
}
float shoe_seat(const Last *l, float y) { return tab_at(&l->seat, last_share(l, y)); }
float shoe_middle(const Last *l, float y, float z) {
    const float up = ease((z - l->foot.ankle.c[2]) / (0.05f * l->foot.k));
    return tab_at(&l->mid, last_share(l, y)) * (1.f - up) + shoe_foot_axis(&l->foot, z).c[0] * up;
}
float shoe_half(const Last *l, float y, float side) { return tab_at(side > 0.f ? &l->out : &l->inn, last_share(l, y)); }

static float body(const Last *l, V3 p) {
    const float k = l->foot.k, t0 = last_share(l, p.c[1]), up = p.c[2] - tab_at(&l->seat, t0);
    // The heel is fullest a little over the sole and draws in above, to the tendon.
    const float full = 0.021f * k;
    const float back = up < full ? 0.0040f * k * sq(leastf((full - up) / full, 1.3f)) : (0.0085f + 0.0045f * l->slim) * k * powf(leastf((up - full) / (0.045f * k), 1.6f), 1.5f);
    const float t = t0 - back * ease((0.42f - t0) / 0.24f) / (l->y1 - l->y0);
    const float high = tab_at(&l->high, t), belly = leastf(high, 0.046f * k) * 0.40f;
    const float x = p.c[0] - tab_at(&l->mid, t);
    const float side = powf(fabsf(x) / tab_at(x > 0.f ? &l->out : &l->inn, t), 2.2f);
    const float end = t > l->toe[0] ? powf((t - l->toe[0]) / (1.f - l->toe[0]), l->toe[1]) : t < 0.2f ? powf((0.2f - t) / 0.2f, 2.3f) : 0.f;
    const float plan = powf(side + end, 1.f / 2.2f);
    // Round over the instep, fuller over the toes.
    const float q = 2.05f + l->toe[2] * ease((t - 0.5f) / 0.35f);
    // Drawn in a little to where it meets the sole, less at the tip, which would stand out over it.
    const float inn = 0.945f + 0.04f * ease((t - 0.72f) / 0.2f);
    const float rise = up > belly ? (up - belly) / (high - belly) : (belly - up) / belly * powf(1.f - powf(inn, q), 1.f / q);
    return (powf(powf(plan, q) + powf(rise, q), 1.f / q) - 1.f) * 0.042f * k;
}
/// The room between the leg and the shaft, folds of a soft one with it.
static float shaft(const Last *l, float z, float a) {
    const Foot *f = &l->foot;
    const float k = f->k, h = (z - f->ankle.c[2]) / (f->knee.c[2] - f->ankle.c[2]);
    // A shaft stands straight where a leg goes in under the calf: a boot has to let a foot through.
    const float own = leg_at(f, z, a), long_ = f->knee.c[2] - f->low;
    float hull = own;
    for (int i = 0; i < 7; i++) { const float y = f->low + long_ * (float)i / 7.f; hull = mostf(hull, leg_at(f, y, a) - fabsf(y - z) * 0.2f); }
    const float straight = leastf(0.25f + l->loose / (0.012f * k), 0.92f);
    const float room = l->room[0] + (l->room[1] - l->room[0]) * ease(h / 0.5f);
    float r = own + (hull - own) * straight + room + l->loose * (0.45f + 0.55f * ease(h / 0.7f));
    if (l->slouch > 0.f) {
        // Folds lie deepest over the ankle and die away up the shaft, each a little aslant.
        const float up = (z - f->ankle.c[2]) / k, deep = 0.07f + 0.17f * l->slouch;
        const float near = ease((up + 0.012f) / 0.03f) * (1.f - ease((up - deep * 0.45f) / (deep * 0.75f)));
        const float s = up / (0.027f + 0.010f * l->slouch) + 0.42f * sinf(a - 0.5f) + 0.22f * sinf(2.f * a + 1.1f) + 0.10f * sinf(3.f * a - 0.7f);
        const float fold = powf(fabsf(sinf(s * PI_)), 0.75f) - 0.62f;
        r += near * fold * (0.0012f + 0.0078f * l->slouch) * k * (0.75f + 0.25f * cosf(a + 0.9f * s));
    }
    return r;
}
float shoe_f(const Last *l, V3 p) {
    const Foot *foot = &l->foot;
    const float own = body(l, p);
    const V3 c = shoe_foot_axis(foot, p.c[2]);
    const float x = p.c[0] - c.c[0], y = p.c[1] - c.c[1], d = hypotf(x, y), far = d - 0.14f * foot->k;
    // Far from the leg it does not matter how thick that is.
    const float leg = far > own + 0.05f ? far : d - shaft(l, mostf(p.c[2], foot->low), atan2f(x, y)) + mostf(foot->low - p.c[2], 0.f) * 0.9f;
    return fitted_least(own, leg, foot->k * (0.010f + 0.016f * l->slim + (0.034f - 0.010f * l->slim) * ease((p.c[1] - foot->ankle.c[1] + 0.02f * foot->k) / (0.06f * foot->k))));
}
FittedSpot shoe_on(const Last *l, V3 p) {
    V3 n = v3(0.f, 0.f, 1.f);
    const float e = 0.0012f * l->foot.k;
    for (int t = 0; t < 5; t++) {
        V3 g;
        for (int i = 0; i < 3; i++) { V3 a = p, b = p; a.c[i] += e; b.c[i] -= e; g.c[i] = (shoe_f(l, a) - shoe_f(l, b)) / (2.f * e); }
        const float s = mostf(len(g), 0.2f);
        n = mul(g, 1.f / s);
        const float d = withinf(shoe_f(l, p) / s, -0.02f, 0.02f);
        p = sub(p, mul(n, d));
        if (fabsf(d) < 1e-5f) break;
    }
    return (FittedSpot){p, unit(n)};
}
V3 shoe_meet(const Last *l, V3 o, V3 d, const High *high, float most_) {
#define WAY(r) ({ V3 at_ = add(o, mul(d, r)); if (high) at_.c[2] = high->at(high->of, at_.c[1]); at_; })
    const float step = 0.007f * l->foot.k;
    float r = most_;
    while (r > step && shoe_f(l, WAY(r)) > 0.f) r -= step;
    float a = mostf(r, 0.f), b = r + step;
    for (int i = 0; i < 12; i++) { const float mid = (a + b) / 2.f; if (shoe_f(l, WAY(mid)) > 0.f) b = mid; else a = mid; }
    return r <= 0.f ? o : WAY((a + b) / 2.f);
}
static float beside(const Last *l, float y, float z) { return shoe_f(l, v3(shoe_middle(l, y, z), y, z)); }
V3s shoe_profile(Mem *m, const Last *l, bool back, float top) {
    const float k = l->foot.k, step = 0.003f * k, z = shoe_seat(l, back ? l->y0 : l->y1), way = back ? 1.f : -1.f, e = 0.001f * k;
    // In from outside.
    float y = back ? l->y0 - 0.04f * k : l->y1 + 0.04f * k;
    while (beside(l, y, z) > 0.f && (y - l->y0) * way < l->y1) y += way * 0.001f * k;
    float p[2] = {y, z};
    V3s out = {0};
    for (int i = 0; i < 900; i++) {
        float g[2] = {0.f, 0.f};
        for (int t = 0; t < 3; t++) {
            g[0] = (beside(l, p[0] + e, p[1]) - beside(l, p[0] - e, p[1])) / (2.f * e);
            g[1] = (beside(l, p[0], p[1] + e) - beside(l, p[0], p[1] - e)) / (2.f * e);
            const float d = beside(l, p[0], p[1]) / mostf(g[0] * g[0] + g[1] * g[1], 0.04f);
            p[0] = p[0] - g[0] * d;
            p[1] = p[1] - g[1] * d;
        }
        PUSH(m, out, v3(shoe_middle(l, p[0], p[1]), p[0], p[1]));
        if (p[1] >= top) break;
        const float s = mostf(hypotf(g[0], g[1]), 1e-3f);
        const float t0 = back ? g[1] / s : -g[1] / s, t1 = back ? -g[0] / s : g[0] / s;
        p[0] = p[0] + t0 * step;
        p[1] = p[1] + t1 * step;
    }
    return out;
}

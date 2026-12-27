// A foot stood up in a high heel. The ankle is turned down by the angle the heel and the foot's own length ask, the toes lie flat on the ground, and
// between them the sole goes down in one curve: less steep under the heel than under the instep, as a shoemaker's shank does. It is a map of places,
// the same for all that lies there, so nothing that lay beside something else lies in it afterwards. What stands upright on the floor, a heel or a
// platform, is made as it stands and brought back (`shoe_arch_back`) to be bent with the rest. The C of src/rig/shoe/arch.rs.
#include "shoe/in.h"

#define STEEP 62.f               /* how steep a sole may be under the instep: a dancer on the tips of the toes is past it */
#define HEEL 0.62f               /* how much of that it is under the heel */
#define STEP 0.005f
#define FROM (-1.5f)
#define TO 3.f
#define LOW 0.045f               /* how far under the ankle the tendon comes to the heel, of a foot of 26.5 cm */

/// Turned down ahead by `a`.
static void down(const float p[2], float a, float out[2]) {
    const float s = sinf(a), c = cosf(a), y = p[0], z = p[1];
    out[0] = y * c + z * s;
    out[1] = z * c - y * s;
}
/// How steep the sole is at a share of the foot's length, `b` that of its ball, of 1 at its steepest.
static float steep(float t, float b) { return (HEEL + (1.f - HEEL) * ease((t - 0.10f) / 0.32f)) * (1.f - ease((t - b + 0.145f) / 0.26f)); }
static V3 on(const Arch *a, float y) {
    const float x = withinf((y / a->long_ - FROM) / STEP, 0.f, (float)a->line.n - 1.001f);
    const size_t i = place((double)x);
    const V3 *l = SPAN(a->line, i, 2);
    return lerp(l[0], l[1], x - truncf(x));
}
/// Where a place `z` over the sole at `y` along it is, as if the leg went along with the foot.
static void sole(const Arch *a, float y, float z, float out[2]) {
    static const float W[5] = {0.12f, 0.24f, 0.28f, 0.24f, 0.12f};
    const V3 p = on(a, y);
    // Higher up by how the sole goes over a longer way, or what is over the ball would be pinched.
    const float off = 0.34f * mostf(z, 0.f);
    float turn = -0.f;
    for (int i = 0; i < 5; i++) turn += on(a, y + (float)(i - 2) * off).c[2] * W[i];
    out[0] = p.c[0] + z * sinf(turn);
    out[1] = p.c[1] + z * cosf(turn);
}
static V3s line_of(Mem *m, const Foot *f, float b, float spring, float most_) {
#define OF(t) (most_ * steep(t, b) - spring * ease(((t) - b - 0.07f) / 0.24f))
    const float step = STEP * f->long_;
    float at[2] = {FROM * f->long_, 0.f};
    V3s out = {0};
    const size_t n = place((double)roundf((TO - FROM) / STEP));
    for (size_t i = 0; i <= n; i++) {
        const float t = FROM + (float)i * STEP, turn = OF(t + STEP / 2.f);
        PUSH(m, out, v3(at[0], at[1], OF(t)));
        at[0] = at[0] + step * cosf(turn);
        at[1] = at[1] - step * sinf(turn);
    }
    return out;
}
static float falls(V3s l, float b) {
#define AT_(t) AT(l, place((double)roundf(((t) - FROM) / STEP))).c[1]
    return AT_(0.12f) - AT_(b + 0.10f);
}
bool shoe_arch(Mem *m, const Foot *f, float drop, float spring, Arch *out, float *most_) {
    const float b = withinf(f->ball.c[1] / f->long_, 0.62f, 0.76f);
    float lo = 0.f, hi = to_radians(STEEP);
    Mem own;
    mem_open(&own);
    *most_ = falls(line_of(&own, f, b, spring, hi), b);
    const bool good = !(drop > *most_);
    for (int i = 0; good && i < 24; i++) { const float mid = (lo + hi) / 2.f; if (falls(line_of(&own, f, b, spring, mid), b) > drop) hi = mid; else lo = mid; }
    mem_close(&own);
    if (!good) return false;
    Arch a = {.o = foot_world(f, v3(0.f, 0.f, 0.f)), .out = foot_way(f, v3(1.f, 0.f, 0.f)), .ahead = foot_way(f, v3(0.f, 1.f, 0.f)), .k = f->k, .long_ = f->long_, .ankle = {f->ankle.c[1], f->ankle.c[2]},
              .tendon = leastf(0.15f * f->k, 0.6f * (f->knee.c[2] - f->ankle.c[2]) + LOW * f->k), .line = line_of(m, f, b, spring, hi)};
    // The leg stays: its ankle is where it was.
    float to[2];
    sole(&a, a.ankle[0], a.ankle[1], to);
    for (size_t i = 0; i < a.line.n; i++) { V3 *l = &AT(a.line, i); l->c[0] += a.ankle[0] - to[0]; l->c[1] += a.ankle[1] - to[1]; }
    a.turn = on(&a, a.ankle[0]).c[2];
    *out = a;
    return true;
}
Arch shoe_arch_over(const Arch *a) {
    Arch o = *a;
    o.o.c[0] = -o.o.c[0];
    o.out.c[0] = -o.out.c[0];
    o.ahead.c[0] = -o.ahead.c[0];
    return o;
}
/// How much a place goes with the foot and not with the leg, by its way from the ankle: ahead and down it does, up it does not.
static float with(const Arch *a, const float p[2]) {
    const float y = p[0] - a->ankle[0], z = p[1] - a->ankle[1];
    float t = to_degrees(atan2f(z, y));
    if (t < -90.f) t += 360.f;
    const float w = t < 100.f ? 1.f - ease((t + 18.f) / 96.f) : ease((t - 118.f) / 100.f);
    const float near = ease(hypotf(y, z) / (0.034f * a->k));
    return (0.5f + (w - 0.5f) * near) * (1.f - ease((z / a->k - 0.035f) / 0.055f));
}
void shoe_arch_to(const Arch *a, const float p[2], float out[2]) {
    const float from[2] = {p[0] - a->ankle[0], p[1] - a->ankle[1]}, w = with(a, p);
    // About the ankle by its share, so that nothing gets nearer to the bone; then what the sole's own curve adds.
    float by[2] = {0.f, 0.f};
    if (w > 0.f) {
        float own[2], all[2], under[2];
        down(from, a->turn * w, own);
        down(from, a->turn, all);
        sole(a, p[0], p[1], under);
        for (int i = 0; i < 2; i++) by[i] = own[i] - from[i] + w * (under[i] - a->ankle[i] - all[i]);
    }
    // Behind, what is over the heel is drawn back and up with it, less and less up the tendon.
    const float back = ease((-from[0] / a->k - 0.004f) / 0.026f), up = from[1] + LOW * a->k;
    if (back > 0.f && up < a->tendon) {
        const float soft = 0.012f * a->k, z = a->ankle[1] - LOW * a->k + (up > 0.f ? soft * (1.f - expf(-up / soft)) : up), s = 1.f - ease(up / a->tendon);
        float heel[2];
        sole(a, p[0], z, heel);
        const float drawn[2] = {(heel[0] - p[0]) * s, (heel[1] - z) * s};
        for (int i = 0; i < 2; i++) by[i] = by[i] + (drawn[i] - by[i]) * back;
    }
    out[0] = p[0] + by[0];
    out[1] = p[1] + by[1];
}
/// How that turns and stretches what is there: rows first.
static void way(const Arch *t, const float p[2], float out[2][2]) {
    const float e = 4e-4f * t->k;
    for (int i = 0; i < 2; i++) {
        float a[2] = {p[0], p[1]}, b[2] = {p[0], p[1]}, x[2], y[2];
        a[i] += e;
        b[i] -= e;
        shoe_arch_to(t, a, x);
        shoe_arch_to(t, b, y);
        out[0][i] = (x[0] - y[0]) / (2.f * e);
        out[1][i] = (x[1] - y[1]) / (2.f * e);
    }
}
void shoe_arch_back(const Arch *a, const float q[2], float out[2]) {
    // As the foot alone has it, then nearer by where that comes out.
    float from[2], p[2];
    down((const float[2]){q[0] - a->ankle[0], q[1] - a->ankle[1]}, -a->turn, from);
    p[0] = from[0] + a->ankle[0];
    p[1] = from[1] + a->ankle[1];
    for (int i = 0; i < 40; i++) {
        float at[2], w[2][2];
        shoe_arch_to(a, p, at);
        const float d[2] = {q[0] - at[0], q[1] - at[1]};
        if (mostf(fabsf(d[0]), fabsf(d[1])) < 2e-7f) break;
        way(a, p, w);
        const float det = w[0][0] * w[1][1] - w[0][1] * w[1][0];
        if (fabsf(det) < 1e-3f) { p[0] = p[0] + d[0] * 0.5f; p[1] = p[1] + d[1] * 0.5f; continue; }
        const float step[2] = {(w[1][1] * d[0] - w[0][1] * d[1]) / det, (w[0][0] * d[1] - w[1][0] * d[0]) / det};
        const float s = leastf(0.03f * a->k / mostf(hypotf(step[0], step[1]), 1e-9f), 1.f);
        p[0] = p[0] + step[0] * s;
        p[1] = p[1] + step[1] * s;
    }
    out[0] = p[0];
    out[1] = p[1];
}
float shoe_arch_lowest(const Arch *a, float thick) {
    float r = FLT_MAX;
    for (int i = 0; i <= 90; i++) { float to[2]; shoe_arch_to(a, (const float[2]){a->long_ * (0.55f + 0.005f * (float)i), -thick}, to); r = leastf(r, to[1]); }
    return r;
}
static V3 local(const Arch *a, V3 p) { const V3 d = sub(p, a->o); return v3(dot(d, a->out), dot(d, a->ahead), d.c[2]); }
V3 shoe_arch_moves(const Arch *a, V3 p, float much) {
    const V3 at = local(a, p);
    float q[2];
    shoe_arch_to(a, &at.c[1], q);
    return mul(add(mul(a->ahead, q[0] - at.c[1]), v3(0.f, 0.f, q[1] - at.c[2])), much);
}
/// How places beside one there move with it, `much` of the way.
static void part(const Arch *a, V3 p, float much, float out[4]) {
    const V3 at = local(a, p);
    float w[2][2];
    way(a, &at.c[1], w);
    out[0] = 1.f + (w[0][0] - 1.f) * much;
    out[1] = w[0][1] * much;
    out[2] = w[1][0] * much;
    out[3] = 1.f + (w[1][1] - 1.f) * much;
}
V3 shoe_arch_along(const Arch *a, V3 p, V3 v, float much) {
    float w[4];
    part(a, p, much, w);
    const V3 at = v3(dot(v, a->out), dot(v, a->ahead), v.c[2]);
    return unit(add(mul(a->out, at.c[0]), add(mul(a->ahead, w[0] * at.c[1] + w[1] * at.c[2]), v3(0.f, 0.f, w[2] * at.c[1] + w[3] * at.c[2]))));
}
V3 shoe_arch_turned(const Arch *a, V3 p, V3 n, float much) {
    float w[4];
    part(a, p, much, w);
    const V3 at = v3(dot(n, a->out), dot(n, a->ahead), n.c[2]);
    // By the inverse of how places move, turned over.
    const float det = mostf(w[0] * w[3] - w[1] * w[2], 1e-3f), y = (w[3] * at.c[1] - w[2] * at.c[2]) / det, z = (w[0] * at.c[2] - w[1] * at.c[1]) / det;
    return unit(add(mul(a->out, at.c[0]), add(mul(a->ahead, y), v3(0.f, 0.f, z))));
}
bool shoe_arch_own(const Arch *a, V3 p) { return p.c[0] * a->o.c[0] >= 0.f; }
/// All of it beside the foot, none a hand further off.
float shoe_arch_near(const Arch *a, V3 p) {
    const V3 at = local(a, p);
    const float k = a->k, y = at.c[1], off = mostf(mostf(mostf(fabsf(at.c[0]) - 0.080f * k, -0.060f * k - y), y - a->long_ - 0.05f * k), 0.f);
    return at.c[2] > a->ankle[1] + mostf(0.09f * k, a->tendon) ? 0.f : 1.f - ease(off / (0.09f * k));
}
const FittedArch shoe_ARCH = {shoe_arch_own, shoe_arch_near, shoe_arch_along, shoe_arch_turned, shoe_arch_moves};

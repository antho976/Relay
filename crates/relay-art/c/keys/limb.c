#include "keys/keys.h"

// A row of bones brought to a place. Each joint is bent more or less than it is by one share for all of them, so a leg folds as that leg folds, and what
// comes out hangs on the pose alone: no frame knows of the one before it, and nothing drifts or shakes.

static V3 across(V3 v, V3 dir) { return sub(v, mul(dir, dot(v, dir))); }
/// A turn as one vector, no longer than half round.
static V3 turned_by(V3 a, V3 b) {
    const V3 x = cross(a, b);
    const float s = len(x), c = dot(a, b);
    return s < 1e-7f ? v3(0.f, 0.f, 0.f) : mul(x, atan2f(s, c) / s);
}
static Quat turn_of(V3 v) { const float l = len(v); return l < 1e-8f ? STILL : quat_axis(mul(v, 1.f / l), l); }

V3 keys_tip(const KeysRow *row, Pose g) { return trs_point(&AT(g, row->bones.p[row->bones.n - 1]), row->end); }
void keys_under(const Figure *f, Pose p, Pose g, size_t j) {
    for (size_t k = j; k < f->joints.n; k++) {
        const size_t up = f->joints.p[k].parent;
        if (k != j && !rig_under(f, k, j)) continue;
        AT(g, k) = up == NO_BONE ? AT(p, k) : trs_then(&AT(g, up), &AT(p, k));
    }
}

enum { LINE = 64 };
float keys_lead(const Figure *f, Pose p, Pose g, const size_t *bones, size_t n, V3 end, V3 to, const V3 *pole) {
    if (!n) return 0.f;
    // Of more than so many only the last: a chain of a hundred links is led by its end.
    if (n > LINE) { bones += n - LINE; n = LINE; }
    V3 at[LINE + 1], by[LINE], own[LINE];
    float long_[LINE], all = 0.f, most_ = 0.f;
    for (size_t i = 0; i < n; i++) at[i] = AT(g, bones[i]).t;
    at[n] = trs_point(&AT(g, bones[n - 1]), end);
    for (size_t i = 0; i < n; i++) { const V3 d = sub(at[i + 1], at[i]); long_[i] = len(d); all += long_[i]; own[i] = long_[i] > 1e-7f ? unit(d) : v3(0.f, 0.f, 0.f); }
    if (all < 1e-6f) return len(sub(to, at[n]));
    const V3 want = sub(to, at[0]);
    V3 line = sub(at[n], at[0]);
    line = len(line) > 0.02f * all ? unit(line) : len(own[0]) > 0.f ? own[0] : v3(0.f, 0.f, -1.f);
    for (size_t i = 0; i < n; i++) { if (long_[i] < 1e-7f) own[i] = line; by[i] = turned_by(line, own[i]); most_ = mostf(most_, len(by[i])); }
    // All but straight it would not know which way to fold: a little of a bow, to the pole, or up and away from the middle of the body.
    const float seed = 1.f - soft01f(clamp01f(most_ / 0.12f));
    if (seed > 0.f && n > 1) {
        V3 out = pole ? across(sub(*pole, at[0]), line) : v3(0.f, 0.f, 0.f);
        if (len(out) < 1e-5f) out = across(v3(at[0].c[0], at[0].c[1] * 0.2f, 0.6f * all), line);
        if (len(out) < 0.05f * all) out = across(v3(0.f, -1.f, 0.01f), line);
        const V3 hinge = unit(cross(line, unit(out)));
        most_ = 0.f;
        for (size_t i = 0; i < n; i++) { by[i] = add(mul(by[i], 1.f - seed), mul(hinge, seed * 0.12f * (1.f - 2.f * (float)i / (float)(n - 1)))); most_ = mostf(most_, len(by[i])); }
    }
    // Never quite straight, where the last degrees of a knee jump, and never folded past what a joint folds.
    const float full = 0.9995f * all, soft = 0.985f * all;
    float far = len(want);
    const float asked = far;
    if (far > soft) far = soft + (full - soft) * (1.f - expf(-(far - soft) / (full - soft)));
    float a = 0.f, b = most_ > 1e-6f ? 2.6f / most_ : 0.f;
    V3 sum = v3(0.f, 0.f, 0.f);
    for (int k = 0; k < 26; k++) {
        const float mid = (a + b) / 2.f;
        sum = v3(0.f, 0.f, 0.f);
        for (size_t i = 0; i < n; i++) sum = add(sum, mul(quat_turn(turn_of(mul(by[i], mid)), line), long_[i]));
        if (len(sum) > far) a = mid; else b = mid;
    }
    const float bent = (a + b) / 2.f;
    sum = v3(0.f, 0.f, 0.f);
    V3 bulge = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < n; i++) { sum = add(sum, mul(quat_turn(turn_of(mul(by[i], bent)), line), long_[i])); if (i + 1 < n) bulge = add(bulge, sum); }
    const V3 dir = asked > 1e-6f ? unit(want) : line, now = len(sum) > 1e-6f ? unit(sum) : line;
    Quat all_ = quat_between(now, dir);
    if (pole && n > 1) {
        const V3 x = across(quat_turn(all_, bulge), dir), y = across(sub(*pole, at[0]), dir);
        if (len(x) > 1e-4f * all && len(y) > 1e-5f) all_ = quat_mul(quat_axis(dir, atan2f(dot(cross(unit(x), unit(y)), dir), dot(unit(x), unit(y)))), all_);
    }
    // Each bone turned as its line is, and no further about it.
    for (size_t i = 0; i < n; i++) {
        const size_t j = bones[i], up = AT(f->joints, j).parent;
        const Quat q = quat_mul(all_, quat_mul(turn_of(mul(by[i], bent)), quat_inv(turn_of(turned_by(line, own[i])))));
        const Quat r = quat_norm(quat_mul(q, AT(g, j).r));
        AT(p, j).r = quat_norm(quat_mul(quat_inv(up == NO_BONE ? STILL : AT(g, up).r), r));
        AT(g, j) = up == NO_BONE ? AT(p, j) : trs_then(&AT(g, up), &AT(p, j));
        // A bone between, that is none of the row's, rides along.
        if (i + 1 < n && AT(f->joints, bones[i + 1]).parent != j) keys_under(f, p, g, j);
    }
    return len(sub(trs_point(&AT(g, bones[n - 1]), end), to));
}
float keys_put(const Figure *f, const KeysRow *row, Pose p, Pose g, const Quat *foot, V3 to, const V3 *pole) {
    const size_t n = row->bones.n;
    if (!foot || row->foot >= n) return keys_lead(f, p, g, row->bones.p, n, row->end, to, pole);
    // The foot is turned as it is told, whole; what is above it brings its joint there.
    const size_t j = AT(row->bones, row->foot), last = row->bones.p[n - 1];
    const Quat q = quat_mul(*foot, quat_inv(AT(g, j).r));
    const V3 joint = sub(to, quat_turn(q, sub(trs_point(&AT(g, last), row->end), g.p[j].t)));
    const size_t above = AT(f->joints, j).parent;
    keys_lead(f, p, g, row->bones.p, row->foot, trs_from(&AT(g, j), &AT(g, above)).t, joint, pole);
    AT(p, j).r = quat_norm(quat_mul(quat_inv(AT(g, above).r), *foot));
    keys_under(f, p, g, j);
    return len(sub(trs_point(&AT(g, last), row->end), to));
}

// What moves: where bones are at a moment of a clip, and clips as few numbers as show the same.
#include <float.h>
#include "small/model.h"

static void quat_unit(float q[4]) { float l = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]); if (!(l > 1e-12f)) { q[0] = q[1] = q[2] = 0.f; q[3] = 1.f; return; } for (int k = 0; k < 4; k++) q[k] /= l; }
void slim_at(const SlimTrack *t, float when, float *out) {
    const size_t n = t->times.n, each = t->each;
    size_t lo = 0, hi = n - 1;
    const float *v = t->values.p;
    const size_t row = each * (t->curve ? 3 : 1), in_ = t->curve ? each : 0;
    if (when <= t->times.p[0] || n == 1) { copy(out, SPAN(t->values, in_, each), each * sizeof *out); return; }
    if (when >= t->times.p[hi]) { copy(out, SPAN(t->values, hi * row + in_, each), each * sizeof *out); return; }
    while (hi - lo > 1) { const size_t mid = (lo + hi) / 2; if (t->times.p[mid] <= when) lo = mid; else hi = mid; }
    const float d = t->times.p[hi] - t->times.p[lo], s = d > 0.f ? (when - t->times.p[lo]) / d : 0.f;
    const float *a = v + lo * row + in_, *b = v + hi * row + in_;
    if (t->steps) { copy(out, a, each * sizeof *out); return; }
    if (t->curve) {
        const float s2 = s * s, s3 = s2 * s, *leaves = a + each, *comes = v + hi * row;
        for (size_t k = 0; k < each; k++) out[k] = (2.f * s3 - 3.f * s2 + 1.f) * a[k] + d * (s3 - 2.f * s2 + s) * leaves[k] + (3.f * s2 - 2.f * s3) * b[k] + d * (s3 - s2) * comes[k];
    } else {
        float side = 1.f;
        if (t->what == 1) { float c = 0.f; for (int k = 0; k < 4; k++) c += a[k] * b[k]; side = c < 0.f ? -1.f : 1.f; }
        for (size_t k = 0; k < each; k++) out[k] = a[k] + (b[k] * side - a[k]) * s;
    }
    if (t->what == 1) quat_unit(out);
}

/// Where each point is at a moment, as a card works it out.
V3s slim_posed(Mem *m, const SlimModel *t, const SlimClip *c, float when) {
    Mem own;
    mem_open(&own);
    SlimBones b = {0};
    LIST(Xf, Xfs);
    Xfs at = {0}, by = {0};
    V3s out = {0};
    SIZED(&own, b, t->bones.n);
    copy(b.p, t->bones.p, b.n * sizeof *b.p);
    for (size_t i = 0; c && i < c->tracks.n; i++) {
        const SlimTrack *k = &c->tracks.p[i];
        if (k->what < 3) slim_at(k, when, k->what == 0 ? AT(b, k->of).by : k->what == 1 ? AT(b, k->of).turn : AT(b, k->of).size);
    }
    SIZED(&own, at, b.n);
    for (size_t i = 0; i < b.n; i++) {
        const Xf mine = slim_placed(b.p[i].by, b.p[i].turn, b.p[i].size);
        // A bone comes after the one it hangs on.
        at.p[i] = b.p[i].parent == UINT32_MAX ? mine : xf_after(&AT(at, b.p[i].parent), &mine);
    }
    SIZED(&own, by, t->joints.n);
    for (size_t i = 0; i < by.n; i++) by.p[i] = xf_after(&AT(at, t->joints.p[i].bone), &t->joints.p[i].inverse);
    SIZED(m, out, t->points.n);
    for (size_t i = 0; i < out.n; i++) {
        const SlimPoint *p = &t->points.p[i];
        V3 sum = {{0}};
        for (int k = 0; k < 4; k++) if (p->weight[k] > 0.f) sum = add(sum, mul(xf_point(&AT(by, p->joint[k]), p->at), p->weight[k]));
        out.p[i] = by.n ? sum : p->at;
    }
    mem_close(&own);
    return out;
}

/// How far two of a track's values are apart, as parts of what one still sees: a quarter of a degree, half a millimetre, a two hundredth of a size or a shape.
static float apart(int what, size_t each, const float *a, const float *b, float metres) {
    float o = 0.f;
    if (what == 1) { float d = 0.f; for (int k = 0; k < 4; k++) d += a[k] * b[k]; d = fabsf(d); return d >= 1.f ? 0.f : sqrtf(2.f * (1.f - d)) * 2.f / .0044f; }
    for (size_t k = 0; k < each; k++) o = mostf(o, fabsf(a[k] - b[k]));
    return o / (what == 0 ? metres * .0004f : .005f);
}
/// Each clip at even moments: thirty a second, or fifteen or ten where one does not see the difference; what does not move in it as one number, or none where that is how it
/// stands. `metres`: how large the whole is.
void slim_fewer_keys(Mem *m, SlimModel *t, float metres, float fast) {
    static const float RATE[3] = {10.f, 15.f, 30.f};
    for (size_t i = 0; i < t->clips.n; i++) {
        SlimClip *c = &t->clips.p[i];
        const float long_ = c->to - c->from;
        SlimTracks out = {0};
        // The tracks of a bone's shape and place are asked for at the same moments, so that they share their times.
        Floats times[3] = {0};
        for (int r = 0; r < 3; r++) {
            const size_t steps = (size_t)place((double)mostf(ceilf(leastf(long_ * leastf(RATE[r], fast), 100000.f) - 1e-3f), 1.f));
            for (size_t k = 0; k <= steps && long_ > 0.f; k++) PUSH(m, times[r], c->from + long_ * (float)k / (float)steps);
            if (!times[r].n) PUSH(m, times[r], c->from);
        }
        for (size_t k = 0; k < c->tracks.n; k++) {
            const SlimTrack *q = &c->tracks.p[k];
            Mem own;
            mem_open(&own);
            const Floats *fine = &times[2];
            Floats all = {0};
            SIZED(&own, all, fine->n * q->each);
            for (size_t f = 0; f < fine->n; f++) {
                float *to = SPAN(all, f * q->each, q->each);
                slim_at(q, fine->p[f], to);
                if (q->what != 1 || !f) continue;
                float d = 0.f;
                for (int a = 0; a < 4; a++) d += to[a] * (to - 4)[a];
                if (d < 0.f) for (int a = 0; a < 4; a++) to[a] = -to[a];
            }
            float still = 0.f, rest = 0.f, zero[4] = {0};
            for (size_t f = 1; f < fine->n; f++) still = mostf(still, apart(q->what, q->each, all.p, all.p + f * q->each, metres));
            if (q->what < 3) { const SlimBone *b = &AT(t->bones, q->of); rest = apart(q->what, q->each, all.p, q->what == 0 ? b->by : q->what == 1 ? b->turn : b->size, metres); }
            else for (size_t a = 0; a < q->each; a++) rest = mostf(rest, apart(3, 1, all.p + a, t->morphs.n > q->of + a ? &t->morphs.p[q->of + a].is : zero, metres));
            SlimTrack o = {.of = q->of, .what = q->what, .each = q->each};
            if (still < .25f) {
                if (rest >= .25f) { PUSH(m, o.times, c->from); for (size_t a = 0; a < q->each; a++) PUSH(m, o.values, all.p[a]); PUSH(m, out, o); }
                mem_close(&own);
                continue;
            }
            int best = 2;
            for (int r = 0; r < 2 && best == 2; r++) {
                SlimTrack some = {.what = q->what, .each = q->each, .times = times[r]};
                for (size_t f = 0; f < times[r].n; f++) { float v[1024]; if (q->each > 1024) break; slim_at(q, times[r].p[f], v); for (size_t a = 0; a < q->each; a++) PUSH(&own, some.values, v[a]); }
                if (some.values.n != times[r].n * q->each) break;
                float off = 0.f;
                for (size_t f = 0; f < fine->n; f++) { float v[1024]; slim_at(&some, fine->p[f], v); off = mostf(off, apart(q->what, q->each, v, all.p + f * q->each, metres)); }
                if (off < 1.f) best = r;
            }
            o.times = times[best];
            if (best == 2) for (size_t a = 0; a < all.n; a++) PUSH(m, o.values, all.p[a]);
            else for (size_t f = 0; f < o.times.n; f++) {
                float v[1024];
                slim_at(q, o.times.p[f], v);
                if (q->what == 1 && f) { float d = 0.f; const float *was = SPAN(o.values, (f - 1) * 4, 4); for (int a = 0; a < 4; a++) d += v[a] * was[a]; if (d < 0.f) for (int a = 0; a < 4; a++) v[a] = -v[a]; }
                for (size_t a = 0; a < q->each; a++) PUSH(m, o.values, v[a]);
            }
            PUSH(m, out, o);
            mem_close(&own);
        }
        c->tracks = out;
    }
}

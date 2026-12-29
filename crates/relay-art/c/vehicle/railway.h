// The line that rails lie on, for who draws them (rails.c) and who sets a train on them (call/room.c), so that both mean the same one:
// a natural spline through its places, which bends as evenly as a railway does, told in even steps.
#pragma once
#include <math.h>
#include "base/vec.h"

enum { RAILWAY_PLACES = 64, RAILWAY_STEPS = 4096 };
#define RAILWAY_LONG 400.                        // metres, the longest piece
typedef struct { D3 at[RAILWAY_STEPS]; size_t n; double step, all, tight; bool round; } Railway;   // `tight`: the radius of its tightest bend

static inline double railway_far(D3 a, D3 b) { return sqrt((a.c[0] - b.c[0]) * (a.c[0] - b.c[0]) + (a.c[1] - b.c[1]) * (a.c[1] - b.c[1]) + (a.c[2] - b.c[2]) * (a.c[2] - b.c[2])); }
/// False where there is no line: fewer than two places or too many, two that are one, or too long a line. One whose last place is its first is
/// a ring.
static inline bool railway_laid(const D3 *p, size_t n, Railway *out) {
    enum { MORE = 6, ALL = RAILWAY_PLACES + 2 * MORE, FINE = 48 };
    out->n = 0;
    if (n < 2 || n > RAILWAY_PLACES) return false;
    bool round = n > 3 && railway_far(p[0], p[n - 1]) < 1e-6;
    D3 q[ALL], m[ALL];
    double t[ALL], a[ALL], long_ = 0.;
    size_t k = 0;
    // A ring goes on past both its ends, so that it closes as smoothly as it goes elsewhere.
    if (round) for (size_t i = 0; i < MORE; i++) q[k++] = p[((n - 1) * MORE + i - MORE) % (n - 1)];
    size_t first = k;
    for (size_t i = 0; i < n; i++) q[k++] = p[i];
    size_t last = k - 1;
    if (round) for (size_t i = 0; i < MORE; i++) q[k++] = p[(i + 1) % (n - 1)];
    t[0] = 0.;
    for (size_t i = 1; i < k; i++) { double d = railway_far(q[i], q[i - 1]); if (!(d > 1e-3)) return false; t[i] = t[i - 1] + d; }
    // Its second derivatives, none at the ends.
    a[0] = 0.;
    for (int c = 0; c < 3; c++) m[0].c[c] = m[k - 1].c[c] = 0.;
    for (size_t i = 1; i + 1 < k; i++) {
        double h = t[i] - t[i - 1], g = t[i + 1] - t[i], w = 2. * (h + g) - h * a[i - 1];
        a[i] = g / w;
        for (int c = 0; c < 3; c++) m[i].c[c] = (6. * ((q[i + 1].c[c] - q[i].c[c]) / g - (q[i].c[c] - q[i - 1].c[c]) / h) - h * m[i - 1].c[c]) / w;
    }
    for (size_t i = k - 1; i-- > 1;) for (int c = 0; c < 3; c++) m[i].c[c] -= a[i] * m[i + 1].c[c];
    // Walked twice: how long it is, then a place every step.
    for (int go = 0; go < 2; go++) {
        double gone = 0., next = 0.;
        D3 was = q[first];
        if (go) {
            out->n = (size_t)ceil(long_ / 0.1) + 1;
            if (out->n < 3) out->n = 3;
            if (out->n > RAILWAY_STEPS) out->n = RAILWAY_STEPS;
            out->step = long_ / (double)(out->n - 1);
        }
        size_t put = 0;
        for (size_t i = first; i < last; i++) for (int j = 1; j <= FINE; j++) {
            double h = t[i + 1] - t[i], u = (double)j / (double)FINE, v = 1. - u;
            D3 at;
            for (int c = 0; c < 3; c++) at.c[c] = v * q[i].c[c] + u * q[i + 1].c[c] + h * h / 6. * ((v * v * v - v) * m[i].c[c] + (u * u * u - u) * m[i + 1].c[c]);
            double d = railway_far(at, was);
            while (go && put < out->n && next <= gone + d + 1e-9) {
                double f = d > 0. ? (next - gone) / d : 0.;
                for (int c = 0; c < 3; c++) out->at[put].c[c] = was.c[c] + (at.c[c] - was.c[c]) * f;
                next = out->step * (double)++put;
            }
            gone += d;
            was = at;
        }
        if (!go) { long_ = gone; if (!(long_ > 0.5) || long_ > RAILWAY_LONG) return false; }
        else while (put < out->n) out->at[put++] = q[last];
    }
    out->all = long_;
    out->round = round;
    out->tight = 1e9;
    // By three places two metres apart, for less would measure how it was cut into steps.
    size_t s = (size_t)most(1., floor(2. / out->step + 0.5));
    for (size_t i = s; i + s < out->n; i += 2) {
        double ax = out->at[i].c[0] - out->at[i - s].c[0], ay = out->at[i].c[1] - out->at[i - s].c[1], bx = out->at[i + s].c[0] - out->at[i].c[0], by = out->at[i + s].c[1] - out->at[i].c[1];
        double turn = fabs(atan2(ax * by - ay * bx, ax * bx + ay * by));
        if (turn > 1e-9) out->tight = least(out->tight, (hypot(ax, ay) + hypot(bx, by)) / 2. / turn);
    }
    return true;
}
/// The place `s` metres along it; past an end straight on, on a ring round again.
static inline D3 railway_at(const Railway *k, double s) {
    if (k->round) { s = fmod(s, k->all); if (s < 0.) s += k->all; }
    double x = s / k->step;
    size_t i = x <= 0. ? 0 : (size_t)x;
    if (i > k->n - 2) i = k->n - 2;
    D3 o;
    for (int c = 0; c < 3; c++) o.c[c] = k->at[i].c[c] + (k->at[i + 1].c[c] - k->at[i].c[c]) * (x - (double)i);
    return o;
}

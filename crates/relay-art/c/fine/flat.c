// A piece of cloth laid flat: as rigid as it can lie (Liu, Zhang, Xu, Gotsman and Gortler 2008), from where its own UVs have it. See fine.h.
#include "fine/fine.h"
#include <float.h>

typedef struct { float p[3][2], w[3]; double area; } Rest;       // a triangle by itself on the plane, and how stiff the side across from each corner is
LIST(Rest, Rests);
static bool rest_of(const FinePiece *p, size_t t, Rest *o) {
    const Tri *v = &AT(p->tris, t);
    const V3 a = AT(p->at, v->v[0]), e = sub(AT(p->at, v->v[1]), a), f = sub(AT(p->at, v->v[2]), a), x = unit(e), n = cross(e, f);
    const float l = len(n);
    *o = (Rest){0};
    if (!(l > 1e-14f) || !isfinite(l)) return false;
    const V3 y = cross(mul(n, 1.f / l), x);
    o->p[1][0] = len(e); o->p[2][0] = dot(f, x); o->p[2][1] = dot(f, y);
    o->area = (double)l / 2.;
    for (int k = 0; k < 3; k++) {
        const float *c = o->p[k], *q = o->p[(k + 1) % 3], *r = o->p[(k + 2) % 3];
        const float ux = q[0] - c[0], uy = q[1] - c[1], vx = r[0] - c[0], vy = r[1] - c[1];
        o->w[k] = withinf((ux * vx + uy * vy) / l, .02f, 20.f) * .5f;
    }
    return true;
}
/// The two sizes a triangle has on the plane against its own: the larger and the smaller; below 0 where it is turned over.
static void sizes(const Rest *r, const V2 q[3], double out[2]) {
    const double l = (double)r->p[1][0], x = (double)r->p[2][0], y = (double)r->p[2][1];
    const double a = (double)(q[1].c[0] - q[0].c[0]) / l, c = (double)(q[1].c[1] - q[0].c[1]) / l;
    const double b = ((double)(q[2].c[0] - q[0].c[0]) - a * x) / y, d = ((double)(q[2].c[1] - q[0].c[1]) - c * x) / y;
    const double p = hypot((a + d) / 2., (c - b) / 2.), s = hypot((a - d) / 2., (c + b) / 2.);
    out[0] = p + s; out[1] = p - s;
}
static double far_off(const Rests *rests, const FinePiece *p, const V2s *at) {
    double off = 0., all = 0.;
    for (size_t t = 0; t < rests->n; t++) {
        const Rest *r = &rests->p[t];
        double s[2];
        if (!(r->area > 0.)) continue;
        const Tri *v = &AT(p->tris, t);
        sizes(r, (const V2[3]){AT(*at, v->v[0]), AT(*at, v->v[1]), AT(*at, v->v[2])}, s);
        all += r->area;
        if (s[0] > 1.2 || s[1] < 1. / 1.2) off += r->area;
    }
    return all > 0. ? off / all : 0.;
}
/// Every side of every triangle pulls its two ends to be apart as they are on the cloth.
static void pulls(const Rests *rests, const Tris *tris, const V2s *x, V2s *out) {
    FILL(*out, ((V2){{0.f, 0.f}}));
    for (size_t t = 0; t < rests->n; t++) for (int k = 0; k < 3; k++) {
        const uint32_t i = tris->p[t].v[(k + 1) % 3], j = tris->p[t].v[(k + 2) % 3];
        const float w = rests->p[t].w[k];
        for (int c = 0; c < 2; c++) { const float d = w * (x->p[i].c[c] - x->p[j].c[c]); out->p[i].c[c] += d; out->p[j].c[c] -= d; }
    }
}
static double both(const V2s *a, const V2s *b, int c) { double s = 0.; for (size_t i = 0; i < a->n; i++) s += (double)a->p[i].c[c] * (double)b->p[i].c[c]; return s; }
static void settle(Mem *m, const Rests *rests, const FinePiece *p, V2s *x) {
    const size_t n = x->n;
    V2s b = {0}, r = {0}, d = {0}, q = {0}, z = {0};
    Floats stiff = {0};
    SIZED(m, b, n); SIZED(m, r, n); SIZED(m, d, n); SIZED(m, q, n); SIZED(m, z, n); SIZED(m, stiff, n);
    FILL(stiff, 1e-12f);
    for (size_t t = 0; t < rests->n; t++) for (int k = 0; k < 3; k++) for (int e = 1; e < 3; e++) AT(stiff, p->tris.p[t].v[(k + e) % 3]) += rests->p[t].w[k];
    double was = DBL_MAX;
    for (int turn = 0; turn < 30; turn++) {
        FILL(b, ((V2){{0.f, 0.f}}));
        double strain = 0.;
        for (size_t t = 0; t < rests->n; t++) {
            const Rest *o = &rests->p[t];
            const uint32_t *v = p->tris.p[t].v;
            double s = 0., c = 0.;
            for (int k = 0; k < 3; k++) {
                const int i = (k + 1) % 3, j = (k + 2) % 3;
                const double rx = (double)(o->p[i][0] - o->p[j][0]), ry = (double)(o->p[i][1] - o->p[j][1]), ux = (double)(x->p[v[i]].c[0] - x->p[v[j]].c[0]), uy = (double)(x->p[v[i]].c[1] - x->p[v[j]].c[1]), w = (double)o->w[k];
                c += w * (rx * ux + ry * uy); s += w * (rx * uy - ry * ux);
                strain += w * (rx * rx + ry * ry + ux * ux + uy * uy);
            }
            const double l = hypot(s, c);
            strain -= 2. * l;
            if (l > 1e-30) { s /= l; c /= l; } else { s = 0.; c = 1.; }
            for (int k = 0; k < 3; k++) {
                const int i = (k + 1) % 3, j = (k + 2) % 3;
                const double rx = (double)(o->p[i][0] - o->p[j][0]), ry = (double)(o->p[i][1] - o->p[j][1]), w = (double)o->w[k], gx = w * (c * rx - s * ry), gy = w * (s * rx + c * ry);
                b.p[v[i]].c[0] += (float)gx; b.p[v[i]].c[1] += (float)gy; b.p[v[j]].c[0] -= (float)gx; b.p[v[j]].c[1] -= (float)gy;
            }
        }
        if (turn && strain > was * .997) break;
        was = strain;
        // Conjugate gradients, from where it lies.
        pulls(rests, &p->tris, x, &q);
        // What is left to do is held against all there is to do: under that the numbers are only noise, which moves the whole piece away without end.
        double rz[2], first[2] = {0., 0.};
        for (size_t i = 0; i < n; i++) for (int c = 0; c < 2; c++) first[c] += (double)b.p[i].c[c] * (double)b.p[i].c[c] / (double)stiff.p[i];
        for (size_t i = 0; i < n; i++) for (int c = 0; c < 2; c++) { r.p[i].c[c] = b.p[i].c[c] - q.p[i].c[c]; z.p[i].c[c] = r.p[i].c[c] / stiff.p[i]; d.p[i].c[c] = z.p[i].c[c]; }
        for (int c = 0; c < 2; c++) rz[c] = both(&r, &z, c);
        const double enough = (first[0] + first[1]) * 1e-10 + 1e-30;
        for (int step = 0; step < 120 && (rz[0] > enough || rz[1] > enough); step++) {
            pulls(rests, &p->tris, &d, &q);
            for (int c = 0; c < 2; c++) {
                const double dq = both(&d, &q, c);
                if (!(dq > 1e-30) || !(rz[c] > enough * .01)) { rz[c] = 0.; continue; }
                const float a = (float)(rz[c] / dq);
                for (size_t i = 0; i < n; i++) { x->p[i].c[c] += a * d.p[i].c[c]; r.p[i].c[c] -= a * q.p[i].c[c]; z.p[i].c[c] = r.p[i].c[c] / stiff.p[i]; }
                const double now = both(&r, &z, c);
                const float g = (float)(now / rz[c]);
                for (size_t i = 0; i < n; i++) d.p[i].c[c] = z.p[i].c[c] + g * d.p[i].c[c];
                rz[c] = now;
            }
        }
    }
}

/// The set's own ways on a triangle: how many metres a step along its u and along its v is.
static bool steps(const FinePiece *p, size_t t, double out[2], double *turned) {
    const Tri *v = &AT(p->tris, t);
    const V3 e = sub(AT(p->at, v->v[1]), AT(p->at, v->v[0])), f = sub(AT(p->at, v->v[2]), AT(p->at, v->v[0]));
    const V2 a = AT(p->uv, v->v[0]), b = AT(p->uv, v->v[1]), c = AT(p->uv, v->v[2]);
    const float a0 = b.c[0] - a.c[0], a1 = b.c[1] - a.c[1], b0 = c.c[0] - a.c[0], b1 = c.c[1] - a.c[1], det = a0 * b1 - b0 * a1;
    *turned = (double)det;
    if (!(fabsf(det) > 1e-16f)) return false;
    out[0] = (double)len(mul(sub(mul(e, b1), mul(f, a1)), 1.f / det));
    out[1] = (double)len(mul(sub(mul(f, a0), mul(e, b0)), 1.f / det));
    return true;
}
enum { BINS = 48 };
/// A band whose own UVs are straight already: only how far along it a place is, is made true, bit by bit, and how wide it is.
static bool band(Mem *m, const FinePiece *p, const Rests *rests, const double by[2], bool over, V2s *out, int *long_) {
    float lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX};
    double filled = 0.;
    for (size_t i = 0; i < p->uv.n; i++) for (int k = 0; k < 2; k++) { lo[k] = leastf(lo[k], p->uv.p[i].c[k]); hi[k] = mostf(hi[k], p->uv.p[i].c[k]); }
    const double wide_[2] = {(double)(hi[0] - lo[0]) * by[0], (double)(hi[1] - lo[1]) * by[1]};
    const int l = wide_[0] >= wide_[1] ? 0 : 1;
    if (!(wide_[l] > wide_[1 - l] * 3.) || !(hi[1 - l] > lo[1 - l])) return false;
    double sum[BINS] = {0.}, weight[BINS] = {0.}, along[BINS + 1];
    for (size_t t = 0; t < p->tris.n; t++) {
        double s[2], det;
        if (!steps(p, t, s, &det)) continue;
        filled += fabs(det) / 2.;
        const Tri *v = &p->tris.p[t];
        const float mid = (p->uv.p[v->v[0]].c[l] + p->uv.p[v->v[1]].c[l] + p->uv.p[v->v[2]].c[l]) / 3.f;
        const size_t b = place((double)((mid - lo[l]) / (hi[l] - lo[l])) * (double)BINS), k = b < BINS ? b : BINS - 1;
        SPOT(sum, k) += s[l] * AT(*rests, t).area; SPOT(weight, k) += AT(*rests, t).area;
    }
    if (filled < .7 * (double)(hi[0] - lo[0]) * (double)(hi[1] - lo[1])) return false;
    along[0] = 0.;
    double last = by[l];
    for (int k = 0; k < BINS; k++) { if (weight[k] > 0.) last = sum[k] / weight[k]; along[k + 1] = along[k] + last * (double)(hi[l] - lo[l]) / (double)BINS; }
    SIZED(m, *out, p->uv.n);
    for (size_t i = 0; i < p->uv.n; i++) {
        const double x = (double)((p->uv.p[i].c[l] - lo[l]) / (hi[l] - lo[l])) * (double)BINS;
        size_t k = place(x);
        if (k >= BINS) k = BINS - 1;
        const double a = SPOT(along, k) + (SPOT(along, k + 1) - SPOT(along, k)) * (x - (double)k), w = (double)(p->uv.p[i].c[1 - l] - lo[1 - l]) * by[1 - l];
        // To the right as it runs, and never seen from behind.
        out->p[i] = (V2){{(float)a, (float)((l == 0) == over ? -w : w)}};
    }
    *long_ = l;
    return true;
}
static void turned_by(V2s *at, double s, double c) { for (size_t i = 0; i < at->n; i++) { const double x = (double)at->p[i].c[0], y = (double)at->p[i].c[1]; at->p[i] = (V2){{(float)(x * c - y * s), (float)(x * s + y * c)}}; } }

FineFlat weft_flat(Mem *m, const FinePiece *p, FineAlong along, V3 way, double turn) {
    FineFlat o = {0};
    Rests rests = {0};
    SIZED(m, rests, p->tris.n);
    double by[2] = {0., 0.}, side = 0., seen = 0.;
    for (size_t t = 0; t < p->tris.n; t++) {
        double s[2], det;
        if (!rest_of(p, t, &rests.p[t])) continue;
        o.area += rests.p[t].area;
        if (!steps(p, t, s, &det)) continue;
        seen += rests.p[t].area; side += det;
        for (int k = 0; k < 2; k++) by[k] += s[k] * s[k] * rests.p[t].area;
    }
    SIZED(m, o.at, p->at.n);
    FILL(o.at, ((V2){{0.f, 0.f}}));
    // UVs without a size: a colour out of a palette, or none at all.
    if (!(seen > o.area * .5) || !(o.area > 0.)) { o.none = true; return o; }
    for (int k = 0; k < 2; k++) by[k] = sqrt(by[k] / seen);
    const bool over = side < 0.;
    int l = 0;
    V2s strip = {0};
    if ((along == FINE_AUTO || along == FINE_LONG) && band(m, p, &rests, by, over, &strip, &l)) {
        const double off = far_off(&rests, p, &strip);
        if (off < .15) { o.at = strip; o.off = off; o.strip = true; }
    }
    if (!o.strip) {
        const V2 q = p->uv.p[0];
        for (size_t i = 0; i < p->at.n; i++) o.at.p[i] = (V2){{(p->uv.p[i].c[0] - q.c[0]) * (float)by[0] * (over ? -1.f : 1.f), (p->uv.p[i].c[1] - q.c[1]) * (float)by[1]}};
        settle(m, &rests, p, &o.at);
        o.off = far_off(&rests, p, &o.at);
    }
    // Which way it goes: along itself where it is far longer than wide, else as `way` runs over it, else forward.
    double s = 0., c = 1.;
    if (!o.strip) {
        double mid[2] = {0., 0.}, xx = 0., xy = 0., yy = 0.;
        for (size_t i = 0; i < o.at.n; i++) for (int k = 0; k < 2; k++) mid[k] += (double)o.at.p[i].c[k] / (double)o.at.n;
        for (size_t t = 0; t < p->tris.n; t++) for (int k = 0; k < 3; k++) { const V2 q = o.at.p[p->tris.p[t].v[k]]; const double x = (double)q.c[0] - mid[0], y = (double)q.c[1] - mid[1], w = rests.p[t].area; xx += w * x * x; xy += w * x * y; yy += w * y * y; }
        const double angle = .5 * atan2(2. * xy, xx - yy), apart = hypot((xx - yy) / 2., xy), mean = (xx + yy) / 2.;
        const bool slim = mean + apart > 9. * (mean - apart);
        s = sin(angle); c = cos(angle);
        if (along != FINE_LONG && !(along == FINE_AUTO && slim)) {
            for (int again = 0; again < 2; again++) {
                const V3 to = unit(again ? (fabsf(way.c[1]) < .9f ? v3(0.f, -1.f, 0.f) : v3(1.f, 0.f, 0.f)) : way);
                double sum[2] = {0., 0.};
                for (size_t t = 0; t < p->tris.n; t++) {
                    const Rest *r = &rests.p[t];
                    if (!(r->area > 0.)) continue;
                    const Tri *v = &p->tris.p[t];
                    const V3 e = sub(AT(p->at, v->v[1]), AT(p->at, v->v[0])), f = sub(AT(p->at, v->v[2]), AT(p->at, v->v[0])), x = unit(e), y = cross(unit(cross(e, f)), x);
                    const V2 a = o.at.p[v->v[0]], b = o.at.p[v->v[1]], g = o.at.p[v->v[2]];
                    const double wx = (double)dot(to, x), wy = (double)dot(to, y), q1 = wy / (double)r->p[2][1], q0 = (wx - q1 * (double)r->p[2][0]) / (double)r->p[1][0];
                    for (int k = 0; k < 2; k++) sum[k] += r->area * (q0 * (double)(b.c[k] - a.c[k]) + q1 * (double)(g.c[k] - a.c[k]));
                }
                const double much = hypot(sum[0], sum[1]);
                if (much < o.area * .12 && !again) continue;
                if (much > 0.) { s = sum[1] / much; c = sum[0] / much; }
                break;
            }
        }
    }
    const double r = turn * M_PI / 180., cs = cos(r), sn = sin(r);
    // Its way to the right, and `turn` against the clock from there: the cloth is turned back by it.
    turned_by(&o.at, -s, c);
    turned_by(&o.at, -sn, cs);
    return o;
}

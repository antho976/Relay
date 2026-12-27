// See rest.h.
#include "render/rest.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/// What falls when it is tipped by less than three degrees does not stand: a sword on the tip of its guard.
#define TIPS .05f

/// The middle of its weight: of what it holds, or of its skin when it does not close.
static V3 heart_of(const Mesh *m, const V3s *at) {
    double v = 0., s[3] = {0}, a = 0., t[3] = {0};
    V3 o = at->n ? at->p[0] : v3(0.f, 0.f, 0.f);
    for (size_t f = 0; f < m->corners.n / 3; f++) {
        V3 p[3];
        for (size_t k = 0; k < 3; k++) p[k] = sub(AT(*at, AT(m->corners, f * 3 + k)), o);
        double vol = (double)dot(p[0], cross(p[1], p[2])) / 6., area = (double)len(cross(sub(p[1], p[0]), sub(p[2], p[0]))) / 2.;
        v += vol;
        a += area;
        for (int k = 0; k < 3; k++) { double c = (double)(p[0].c[k] + p[1].c[k] + p[2].c[k]); s[k] += vol * c / 4.; t[k] += area * c / 3.; }
    }
    double size = sqrt(a);
    bool holds_ = v > size * (size * size) * 1e-4;
    V3 c;
    for (int k = 0; k < 3; k++) c.c[k] = (float)(holds_ ? s[k] / v : t[k] / most(a, 1e-12));
    return add(o, c);
}

static int64_t order(double x) { int64_t b; memcpy(&b, &x, 8); return b ^ (int64_t)((uint64_t)(b >> 63) >> 1); }
static int by_place(const void *a, const void *b) {
    const D2 *p = a, *q = b;
    for (int k = 0; k < 2; k++) { int64_t x = order(p->c[k]), y = order(q->c[k]); if (x != y) return x < y ? -1 : 1; }
    return 0;
}
/// The hull of points on a plane, turning left. The C of cloth/wear.rs, `hull`; `p` is put in order.
static D2s ring_of(Mem *m, D2s p) {
    if (p.n) qsort(p.p, p.n, sizeof *p.p, by_place);
    size_t n = 0;
    for (size_t i = 0; i < p.n; i++) if (!n || p.p[n - 1].c[0] != p.p[i].c[0] || p.p[n - 1].c[1] != p.p[i].c[1]) p.p[n++] = p.p[i];
    p.n = n;
    if (n < 3) return p;
    D2s out = {0};
    for (int pass = 0; pass < 2; pass++) {
        size_t from = out.n;
        for (size_t i = 0; i < n; i++) {
            D2 q = AT(p, pass ? n - 1 - i : i);
            while (out.n >= from + 2) {
                D2 a = AT(out, out.n - 2), b = AT(out, out.n - 1);
                if ((b.c[0] - a.c[0]) * (q.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (q.c[0] - a.c[0]) > 0.) break;
                out.n--;
            }
            PUSH(m, out, q);
        }
        out.n--;
    }
    return out;
}

/// How far inside of what it touches the ground with its weight lies, `down` being the way down; below nothing, it falls.
static float holds(Mem *m, const V3s *hull, V3 heart, V3 down, float near) {
    float low = -FLT_MAX;
    for (size_t i = 0; i < hull->n; i++) low = mostf(low, dot(hull->p[i], down));
    V3 x = unit(cross(down, fabsf(down.c[0]) < .8f ? v3(1.f, 0.f, 0.f) : v3(0.f, 1.f, 0.f))), y = cross(down, x);
    D2s flat = {0};
    for (size_t i = 0; i < hull->n; i++) if (dot(hull->p[i], down) > low - near) { V3 d = sub(hull->p[i], heart); PUSH(m, flat, ((D2){{(double)dot(d, x), (double)dot(d, y)}})); }
    D2s ring = ring_of(m, flat);
    if (ring.n < 3) return -1.f;
    double turn = 0.;
    for (size_t i = 0; i < ring.n; i++) { D2 a = ring.p[i], b = ring.p[(i + 1) % ring.n]; turn += a.c[0] * b.c[1] - b.c[0] * a.c[1]; }
    turn = turn == turn ? copysign(1., turn) : turn;
    float o = FLT_MAX;
    for (size_t i = 0; i < ring.n; i++) {
        D2 a = ring.p[i], b = ring.p[(i + 1) % ring.n];
        double d[2] = {b.c[0] - a.c[0], b.c[1] - a.c[1]};
        o = leastf(o, (float)((d[1] * a.c[0] - d[0] * a.c[1]) * turn / most(hypot(d[0], d[1]), 1e-12)));
    }
    return o;
}

static V3s placed(Mem *m, const Mesh *a, const Xf *put, V3 turned, Xf *to) {
    Xf by = xf_at(d3(0., 0., 0.), wide(turned));
    *to = xf_after(&by, put);
    V3s at = {0};
    SIZED(m, at, a->at.n);
    for (size_t i = 0; i < at.n; i++) at.p[i] = xf_point(to, a->at.p[i]);
    return at;
}
static float lowest(const V3s *at) { float o = FLT_MAX; for (size_t i = 0; i < at->n; i++) o = leastf(o, at->p[i].c[2]); return o; }

/// The turn that brings the way `n` to straight down, as rows (rig/math.rs, `between` and `turn`).
static Xf to_down(V3 n) {
    V3 a = unit(n), b = unit(v3(0.f, 0.f, -1.f));
    float d = dot(a, b), q[4];
    if (d < -.99999f) {
        V3 x = unit(cross(a, fabsf(a.c[0]) < .9f ? v3(1.f, 0.f, 0.f) : v3(0.f, 1.f, 0.f)));
        float half = 3.14159265358979323846f / 2.f, s = sinf(half);
        for (int k = 0; k < 3; k++) q[k] = x.c[k] * s;
        q[3] = cosf(half);
    } else {
        V3 c = cross(a, b);
        float w = 1.f + d, l = sqrtf(c.c[0] * c.c[0] + c.c[1] * c.c[1] + c.c[2] * c.c[2] + w * w);
        for (int k = 0; k < 3; k++) q[k] = l > 1e-12f ? c.c[k] / l : 0.f;
        q[3] = l > 1e-12f ? w / l : 1.f;
    }
    Xf o = xf_none();
    V3 u = v3(q[0], q[1], q[2]);
    for (int k = 0; k < 3; k++) {
        V3 e = v3(k == 0, k == 1, k == 2), t = mul(cross(u, e), 2.f), c = add(add(e, mul(t, q[3])), cross(u, t));
        for (int r = 0; r < 3; r++) o.m[r][k] = (double)c.c[r];
    }
    return o;
}

typedef struct { bool is; float by; V3 way; } Side;
bool rest_down(const Mesh *a, const Xf *put, V3 turned, RestHull hull_of, Xf *out) {
    Mem own;
    mem_open(&own);
    Xf to;
    V3s at = placed(&own, a, put, turned, &to), hull = {0};
    Tris tris = {0};
    // One that its weight is well inside of; of a thing that is nowhere so, a sword that balances at its guard, the best it has.
    Side best = {0}, firm = {0};
    V3 heart = v3(0.f, 0.f, 0.f);
    if (hull_of(&own, at, &hull, &tris)) {
        heart = heart_of(a, &at);
        float size = 0.f;
        for (size_t i = 0; i < hull.n; i++) size = mostf(size, len(sub(hull.p[i], heart)));
        for (size_t f = 0; f < tris.n; f++) {
            V3 p[3];
            for (int k = 0; k < 3; k++) p[k] = AT(hull, tris.p[f].v[k]);
            V3 n = cross(sub(p[1], p[0]), sub(p[2], p[0]));
            if (len(n) < size * size * 1e-7f) continue;
            n = unit(n);
            if (holds(&own, &hull, heart, n, size * 1e-3f) < size * .004f) {
                // By what truly touches there, or it would lie on air.
                float by = holds(&own, &hull, heart, n, size * 2e-5f);
                if (by >= 0.f && (!firm.is || by > firm.by)) firm = (Side){true, by, n};
                continue;
            }
            // Down is -Z: the more of it this side looks that way, the less it turns.
            if (!best.is || n.c[2] < best.by) best = (Side){true, n.c[2], n};
        }
    }
    Side side = best.is ? best : firm;
    if (side.is) {
        Xf by = to_down(side.way);
        float low = FLT_MAX;
        for (size_t i = 0; i < at.n; i++) low = leastf(low, xf_point(&by, at.p[i]).c[2]);
        V3 now = xf_point(&by, heart);
        Xf lift = xf_move(d3((double)(heart.c[0] - now.c[0]), (double)(heart.c[1] - now.c[1]), (double)-low)), both = xf_after(&lift, &by);
        *out = xf_after(&both, &to);
    }
    mem_close(&own);
    return side.is;
}

bool rest_wrong(const Mesh *a, const Xf *put, V3 turned, float scale, const float *up, RestHull hull_of, RestSaid *out) {
    Mem own;
    mem_open(&own);
    Xf to;
    V3s at = placed(&own, a, put, turned, &to), hull = {0};
    Tris tris = {0};
    float low = up ? lowest(&at) * scale + *up : 0.f;
    bool wrong = low > .003f;
    if (wrong) snprintf(out->c, sizeof out->c, "hangs %.0f mm over the floor", (double)(low * 1000.f));
    else if (hull_of(&own, at, &hull, &tris)) {
        float size = 0.f;
        for (size_t i = 0; i < hull.n; i++) size = mostf(size, len(sub(hull.p[i], AT(hull, 0))));
        if (!(low < -.02f * size * scale)) {
            V3 heart = heart_of(a, &at);
            float high = heart.c[2] - lowest(&hull), by = holds(&own, &hull, heart, v3(0.f, 0.f, -1.f), size * .004f);
            wrong = by < 0.f || by < TIPS * high;
            if (by < 0.f) snprintf(out->c, sizeof out->c, "touches the floor at one side only, and would fall over");
            else if (wrong) snprintf(out->c, sizeof out->c, "stands on %.0f mm at its weight's height of %.0f mm, and would fall over at a touch", (double)(by * scale * 1000.f), (double)(high * scale * 1000.f));
        }
    }
    mem_close(&own);
    return wrong;
}

// Cloth under a belt: src/rig/cinch.rs in C. A garment falls with nothing round it, and a belt laid round it as it hangs is a hoop. So where
// one is worn the cloth is drawn in to the waist first. What was to spare there lies in small gathers that open out over and under the belt.
#include "dress/in.h"
#include "dress/press.h"

// How far over a belt and under it the cloth goes from drawn in to as it hangs, metres on a grown body, and so far it hangs down over it at most.
#define OVER 0.060f
#define BELOW 0.050f
#define SAG 0.0035f
// Gathers are about so far apart, no nearer than so many points of the cloth, and stand off by so much at most.
#define APART 0.034f
#define POINTS 3.5f
#define HIGH 0.0045f
// The folds a gown's skirt is gathered in: how deep, and how far down they are gone.
#define PLEAT 0.014f
#define SKIRT 0.55f
#define FAR 0.11f                                            // what stands off the waist by more than this hangs beside it and is not under the belt
#define HALF 3.14159265358979323846f
#define TURN 6.28318530717958647692f
enum { N = 72 };

/// How far out the body is that way at that height: from its middle, the first of it that faces out.
static bool body(const Bvh *skin, V3 at, float size, V3 way, float z, float *out) {
    V3 o = v3(at.c[0], at.c[1], z);
    float gone = 0.f;
    for (int k = 0; k < 6; k++) {
        Hit h;
        if (!bvh_ray(skin, o, way, 0.45f * size, &h)) return false;
        gone += h.t;
        if (dot(side_out(&AT(skin->tris, h.tri)), way) > 0.f) { *out = gone; return true; }
        gone += 1e-4f;
        o = add(v3(at.c[0], at.c[1], z), mul(way, gone));
    }
    return false;
}
static V3 dir(int i) { float a = (float)i / (float)N * TURN; return v3(sinf(a), cosf(a), 0.f); }

bool cinch_drawn(PressLayer *l, const Bvh *skin, V3 at, float w, float size, float room, bool gown) {
    room = room + l->thick / 2.f + 0.002f;
    // Leather does not go into the hollows of a waist: straight from what stands out to the next.
    V3 own[N];
    int many = 0;
    for (int i = 0; i < N; i++) {
        static const float UP[3] = {-0.4f, 0.f, 0.4f};
        bool is = false;
        float r = 0.f, x;
        for (int k = 0; k < 3; k++) if (body(skin, at, size, dir(i), at.c[2] + UP[k] * w, &x) && (!is || rank(x) >= rank(r))) { is = true; r = x; }
        if (is) own[many++] = mul(dir(i), r);
    }
    if (many * 10 < N * 9) return false;
    float taut[N], sum = -0.f;
    for (int i = 0; i < N; i++) {
        V3 d = dir(i);
        // The far side of the hull that way: where the line from the middle leaves it.
        float out = 0.f;
        for (int a = 0; a < many; a++) for (int b = a; b < many; b++) {
            V3 p = own[a], q = own[b];
            float x = p.c[0] * d.c[1] - p.c[1] * d.c[0], y = q.c[0] * d.c[1] - q.c[1] * d.c[0];
            if (x * y > 0.f) continue;
            float t = fabsf(x - y) < 1e-9f ? 0.f : x / (x - y);
            out = mostf(out, dot(add(mul(p, 1.f - t), mul(q, t)), d));
        }
        taut[i] = out + room;
        sum += taut[i];
    }
    // How long the cloth's sides are there: no gather is finer than it can show.
    float length = 0.f, n = 0.f;
    for (size_t t = 0; t < l->tris.n; t++) {
        V3 a = AT(l->at, l->tris.p[t].v[0]), b = AT(l->at, l->tris.p[t].v[1]);
        if (fabsf(a.c[2] - at.c[2]) < 0.08f * size && !AT(l->arm, l->tris.p[t].v[0])) { V3 d = sub(a, b); length += sqrtf(dot(d, d)); n += 1.f; }
    }
    if (n < 8.f) return false;
    float apart = mostf(APART * size, length / n * POINTS), mean = sum / (float)N, folds = mostf(roundf(TURN * mean / apart), 6.f);
    bool any = false;
    for (size_t v = 0; v < l->at.n; v++) {
        if (AT(l->arm, v)) continue;
        V3 *p = &l->at.p[v];
        float up = p->c[2] - at.c[2], far = mostf(fabsf(up) - w / 2.f - 0.003f * size, 0.f) / (up > 0.f ? OVER * size : BELOW * size), down = gown && up < 0.f ? -up - w / 2.f : 0.f;
        if (far >= 1.f && !(down > 0.f && down < SKIRT * size)) continue;
        V3 flat = v3(p->c[0] - at.c[0], p->c[1] - at.c[1], 0.f);
        float r = sqrtf(dot(flat, flat));
        if (r < 0.02f * size) continue;
        V3 way = mul(flat, 1.f / r);
        float turn = atan2f(way.c[0], way.c[1]) / TURN, x = remf(turn, 1.f) * (float)N, b;
        size_t i = place((double)x);
        float part = x - (float)i, ring = taut[i % N] * (1.f - part) + taut[(i + 1) % N] * part;
        float to = far > 0.f && body(skin, at, size, way, p->c[2], &b) ? mostf(ring, b + room) : ring, spare = r - to;
        if (spare <= 0.f || (spare > FAR * size && down <= 0.f)) continue;
        float k = spare > FAR * size ? 0.f : 1.f - ease01(far);
        // Gathers, none two alike: as deep as what is to spare takes up.
        float a = turn * TURN, wave = sinf(a * folds + 1.9f * sinf(a * 3.f + 0.7f) + 0.8f * sinf(a * 7.f + 2.1f));
        float deep = leastf(apart / HALF * sqrtf(spare / ring), HIGH * size) * (0.75f + 0.25f * sinf(a * 5.f + 1.3f)), show = ease01(far / 0.22f) * (1.f - ease01((far - 0.25f) / 0.75f));
        // In a skirt each is a round fold with a narrow hollow beside it, and some go further down than others.
        float hem = SKIRT * size * (0.72f + 0.28f * sinf(a * 4.f + 0.4f));
        float skirt = down > 0.f ? PLEAT * size * ease01(down / (0.05f * size)) * (1.f - ease01(down / hem)) * (1.f - 1.6f * raised_to((1.f - wave) / 2.f, 3)) : 0.f;
        float now = mostf(r + (to - r) * k + (down > 0.f ? skirt : deep * show * wave), to);
        *p = v3(at.c[0] + way.c[0] * now, at.c[1] + way.c[1] * now, p->c[2] - (up > 0.f ? SAG * size * show * leastf(spare / (0.012f * size), 1.f) : 0.f));
        any = true;
    }
    return any;
}

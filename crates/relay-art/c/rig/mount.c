// src/rig/mount.rs in C.
#include <float.h>
#include "base/sort.h"
#include "rig/mount.h"

enum { GRID = 25 };                                          // so many places a side is the ground under it looked at
static const float WORN = 0.08f, LOOSE = 0.35f;              // farther apart than this, on the way out, is another thing; a skirt is met up to so far

/// The outermost of what is worn on the way out from a point.
static bool met(const Bvh *on, V3 from_, V3 d, const FarAsk *far, V3 *out) {
    // A ray right along where two triangles meet can slip between them: then one a hair beside it is asked.
    static const float beside[3] = {0.f, 3e-4f, -7e-4f};
    V3 side = unit(cross(d, fabsf(d.c[2]) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f)));
    for (int i = 0; i < 3; i++) {
        V3 o = add(from_, mul(add(side, cross(d, side)), beside[i]));
        float from = 0.f, at = 0.f;
        bool is = false;
        Hit h;
        while (bvh_ray(on, add(o, mul(d, from)), d, is ? mostf(LOOSE - (from - at), 0.f) : 0.6f, &h)) {
            const V3 *t = AT(on->tris, h.tri).p;
            from += h.t + 1e-5f;
            if (is && from - at > WORN && !(far && far->is && far->is(far->of, h.tri, add(o, mul(d, from))))) break;
            if (dot(cross(sub(t[1], t[0]), sub(t[2], t[0])), d) > 0.f) { is = true; at = from; }
        }
        if (is) { *out = add(from_, mul(d, at)); return true; }
    }
    return false;
}
static bool looked(Mem *m, const PlaceAsk *bones, const char *place, V3 *o, V3 *d, const char **why) {
    D3 from, way;
    if (!bones->look(bones->of, m, place, &from, &way, why)) return false;
    *o = v3((float)from.c[0], (float)from.c[1], (float)from.c[2]);
    *d = unit(v3((float)way.c[0], (float)way.c[1], (float)way.c[2]));
    return true;
}
/// A beast's back lies level, and by the degrees of a person's, 0 ahead and 180 behind, one looks along it and never at what is over it. Where that way
/// meets nothing it is gone round the bone as it lies: 0 under it, 90 outside, 180 on top.
static bool round_as_it_lies(Mem *m, const PlaceAsk *bones, const Bvh *on, const char *s, const FarAsk *far, OnSkin *out) {
    const char *turn = strchr(s, '@'), *part = strchr(s, ':'), *no;
    float degrees;
    if (!turn || strchr(s, '+') || !rig_number(turn + 1, strlen(turn + 1), &degrees)) return false;
    const int name = (int)((part && part < turn ? part : turn) - s);
    V3 from, to, here, d, side, at;
    if (!looked(m, bones, rig_words(m, "%.*s:0@0", name, s), &from, &d, &no) || !looked(m, bones, rig_words(m, "%.*s:1@0", name, s), &to, &d, &no)
        || !looked(m, bones, s, &here, &d, &no) || !looked(m, bones, rig_words(m, "%.*s@90", (int)(turn - s), s), &here, &side, &no)) return false;
    const V3 along = sub(to, from);
    if (len(along) < 1e-5f || fabsf(along.c[2]) > 0.8f * len(along)) return false;
    const V3 axis = unit(along), up = unit(sub(v3(0.f, 0.f, 1.f), mul(axis, axis.c[2])));
    side = sub(side, mul(axis, dot(side, axis)));
    if (len(side) < 0.1f) return false;
    side = unit(side);
    d = unit(add(mul(up, -cosf(to_radians(degrees))), mul(side, sinf(to_radians(degrees)))));
    if (!met(on, here, d, far, &at)) return false;
    *out = (OnSkin){at, d};
    return true;
}
bool mount_point(Mem *m, const PlaceAsk *bones, const Bvh *on, const char *s, const FarAsk *far, OnSkin *out, const char **why) {
    V3 o, d, from, at;
    if (!looked(m, bones, s, &o, &d, why)) return false;
    if (met(on, o, d, far, &at)) { *out = (OnSkin){at, d}; return true; }
    // Past the end of the bone and of the body with it: round that end, as far on as is asked or, farther than it goes, at its very tip.
    const char *colon = strchr(s, ':'), *round_ = colon ? strchr(colon + 1, '@') : NULL;
    float part;
    if (round_ && rig_number(colon + 1, (size_t)(round_ - colon - 1), &part) && !(part >= 0.f && part <= 1.f)) {
        if (!looked(m, bones, rig_words(m, "%.*s:%d@%s", (int)(colon - s), s, part < 0.f ? 0 : 1, round_ + 1), &from, &at, why)) return false;
        float past = len(sub(o, from)), best = 0.f;
        V3 way = unit(sub(o, from));
        bool any = false;
        for (int k = 1; k <= 18; k++) {
            float a = to_radians((float)k * 5.f);
            V3 w = unit(add(mul(d, cosf(a)), mul(way, sinf(a))));
            if (!met(on, from, w, far, &at)) continue;
            float off = fabsf(dot(sub(at, from), way) - past);
            if (!any || rank(off) < rank(best)) { any = true; best = off; *out = (OnSkin){at, w}; }
        }
        if (any) return true;
    }
    if (round_as_it_lies(m, bones, on, s, far, out)) return true;
    *why = rig_words(m, "there is nothing to mount it on at %s: the body has no skin that way", rig_quoted(m, s));
    return false;
}

Ground mount_plumb(OnSkin p, float sink) {
    V3 y = unit(v3(-p.out.c[0], -p.out.c[1], 0.f)), z = v3(0.f, 0.f, 1.f);
    if (len(y) < 0.5f) y = v3(0.f, 1.f, 0.f);
    return (Ground){.ways = {cross(y, z), y, z}, .at = add(p.at, mul(y, sink)), .half = {1.f, 1.f}};
}
void mount_at_belt(Mem *m, Ground *g, Tri3s belt, float sink) {
    const float NEAR = 0.10f, FROM = 0.25f;
    if (!belt.n) return;
    V3 out = mul(g->ways[1], -1.f);
    Bvh on = bvh_new(m, belt, 1);
    V3s hits = {0};
    for (int k = -40; k <= 40; k++) {
        V3 o = add(add(g->at, mul(out, FROM)), v3(0.f, 0.f, NEAR * (float)k / 40.f));
        Hit h;
        if (bvh_ray(&on, o, mul(out, -1.f), FROM + 0.1f, &h)) PUSH(m, hits, sub(o, mul(out, h.t)));
    }
    if (hits.n) g->at = sub(AT(hits, hits.n / 2), mul(out, sink));
}

typedef struct { const Ground *g; const Bvh *on, *round; V3s low; Flags known; V3 out; } Clearing;
static bool of_belt(Clearing *c, uint32_t t) {
    if (!c->round) return false;
    uint8_t *k = &AT(c->known, t);
    if (!*k) { Near n; const V3 *p = AT(c->on->tris, t).p; *k = bvh_nearest(c->round, mul(add(p[0], add(p[1], p[2])), 1.f / 3.f), 1e-4f, &n) ? 1 : 2; }
    return *k == 1;
}
static void leaning(const Ground *g, float a, V3 out[3]) {
    float s = sinf(a), c = cosf(a);
    V3 y = g->ways[1], z = g->ways[2];
    out[0] = g->ways[0];
    out[1] = sub(mul(y, c), mul(z, s));
    out[2] = add(mul(y, s), mul(z, c));
}
/// The worst place of it at a lean and so far off: how far it is inside of the outermost there, and of what.
static float worst(Clearing *c, float a, float off, size_t *tri) {
    const float FROM = 0.12f, GAP = 0.002f, OVER = 0.012f;     // from how far out one looks, how near it lies; what stands up over the belt has a trunk behind it that bends
    V3 w[3];
    float deep = -FLT_MAX;
    *tri = 0;
    leaning(c->g, a, w);
    for (size_t i = 0; i < c->low.n; i++) {
        V3 p = c->low.p[i], q = add(c->g->at, add(mul(c->out, off), add(mul(w[0], p.c[0]), add(mul(w[1], p.c[1]), mul(w[2], p.c[2])))));
        Hit h;
        if (!bvh_ray(c->on, add(q, mul(c->out, FROM)), mul(c->out, -1.f), FROM + 0.04f, &h) || !(p.c[2] < -0.016f || !of_belt(c, h.tri))) continue;
        // An arm that hangs beside what stands up there is not behind it.
        if (p.c[2] > 0.f && !(FROM - h.t < 0.07f)) continue;
        float x = FROM - h.t + (p.c[2] > 0.f ? OVER : GAP);
        if (x > deep) { deep = x; *tri = h.tri; }
    }
    return deep;
}
static uint32_t square(float x) {
    double f = (double)floorf(x / 0.002f);
    int32_t i = f >= 2147483647. ? INT32_MAX : f <= -2147483648. ? INT32_MIN : f == f ? (int32_t)f : 0;
    return (uint32_t)i ^ 0x80000000u;
}
bool mount_clear(Mem *m, Ground *g, const Bvh *on, V3s kit, Tri3s belt, size_t *tri, float *deep) {
    static const float away[12] = {0.f, 0.0025f, 0.005f, 0.0075f, 0.010f, 0.015f, 0.020f, 0.025f, 0.030f, 0.035f, 0.042f, 0.050f};
    const float MOST = 0.10f, LEAN = 0.7f, step = 0.035f;      // (an ogre's thigh is 80 mm out of its hip) how far inside of what is there it may have been, how far it may lean
    Clearing c = {.g = g, .on = on, .out = mul(g->ways[1], -1.f)};
    Bvh round_;
    // Its loops lie round the belt itself, and what is below them over it. Few of the others are enough: the innermost in each square of 2 mm.
    Keyeds keys = {0}, spare = {0};
    for (size_t i = 0; i < kit.n; i++) if (kit.p[i].c[2] < -0.012f || kit.p[i].c[2] > 0.03f) PUSH(m, keys, (Keyed){(uint64_t)square(kit.p[i].c[0]) << 32 | square(kit.p[i].c[2]), (uint32_t)i});
    sort_keyed(m, &keys, &spare, 1);
    for (size_t i = 0; i < keys.n; i++) {
        V3 p = AT(kit, keys.p[i].v);
        if (!i || keys.p[i].key != keys.p[i - 1].key) PUSH(m, c.low, p);
        else if (p.c[1] > c.low.p[c.low.n - 1].c[1]) c.low.p[c.low.n - 1] = p;
    }
    if (belt.n) { round_ = bvh_new(m, belt, 1); c.round = &round_; SIZED(m, c.known, on->tris.n); FILL(c.known, 0); }
    size_t first, other;
    float far = worst(&c, 0.f, 0.f, &first), best = 0.f, lean = 0.f, off = 0.f;
    *tri = first;
    *deep = far;
    if (far <= 0.f) return true;
    if (far > MOST) return false;
    bool any = false;
    // Close under the belt a lean does nothing: there its loops give a little. Over the folds of a coat its straps hold it that far off.
    for (int i = 0; i < 12; i++) {
        float dear = away[i] * 22.f;
        size_t last = place((double)(LEAN / step)), k = 0;
        bool found = false;
        for (; k <= last && (!any || (float)k * step + dear < best); k++) if (worst(&c, (float)k * step, away[i], &other) <= 0.f) { found = true; break; }
        if (!found) continue;
        float lo = (float)(k ? k - 1 : 0) * step, hi = (float)k * step;
        for (int n = 0; n < 6; n++) { float mid = (lo + hi) / 2.f; if (worst(&c, mid, away[i], &other) > 0.f) lo = mid; else hi = mid; }
        if (!any || hi + dear < best) { any = true; best = hi + dear; lean = hi; off = away[i]; }
    }
    if (!any) return false;
    V3 w[3];
    leaning(g, lean, w);
    for (int k = 0; k < 3; k++) g->ways[k] = w[k];
    g->at = add(g->at, mul(c.out, off));
    return true;
}

static void frame(V3 z, V3 out[3]) {
    V3 x = unit(cross(fabsf(z.c[2]) > 0.96f ? v3(0.f, -signf(z.c[2]), 0.f) : v3(0.f, 0.f, 1.f), z));
    out[0] = x;
    out[1] = cross(z, x);
    out[2] = z;
}
static float grid(size_t c) { return (float)c / (float)(GRID - 1) * 2.f - 1.f; }
typedef struct { bool is[GRID * GRID]; float h[GRID * GRID]; } Highs;
/// Looked at from over it.
static void highs(const Bvh *on, const Ground *g, Highs *out) {
    float top = mostf(mostf(g->half[0], g->half[1]), 0.03f) + 0.02f;
    for (size_t k = 0; k < GRID * GRID; k++) {
        V3 q = add(add(g->at, mul(g->ways[0], grid(k % GRID) * g->half[0])), add(mul(g->ways[1], grid(k / GRID) * g->half[1]), mul(g->ways[2], top)));
        Hit h;
        out->is[k] = bvh_ray(on, q, mul(g->ways[2], -1.f), top * 2.2f, &h);
        out->h[k] = out->is[k] ? top - h.t : 0.f;
    }
}
static size_t apart2(size_t a, size_t b) { size_t x = a > b ? a - b : b - a; return x * x; }
Ground mount_ground(Mem *m, const Bvh *on, OnSkin p, const float half[2], bool bend, float sink) {
    Ground g = {.at = p.at, .half = {mostf(half[0], 0.004f), mostf(half[1], 0.004f)}};
    Highs h;
    frame(p.out, g.ways);
    highs(on, &g, &h);
    // Turned to what is found, a few times.
    for (int t = 0; t < 3; t++) {
        float n = 0.f, sum = -0.f, slope[2];
        for (size_t k = 0; k < GRID * GRID; k++) if (h.is[k]) { n += 1.f; sum += h.h[k]; }
        if (n < 9.f) break;
        for (int a = 0; a < 2; a++) {
            float mid = -0.f, s = 0.f, w = 0.f;
            for (size_t k = 0; k < GRID * GRID; k++) if (h.is[k]) mid += grid(a ? k / GRID : k % GRID);
            mid /= n;
            for (size_t k = 0; k < GRID * GRID; k++) if (h.is[k]) { float x = grid(a ? k / GRID : k % GRID) - mid; s += x * h.h[k]; w += x * x; }
            slope[a] = s / mostf(w, 1e-6f) / g.half[a];
        }
        V3 z = unit(sub(g.ways[2], add(mul(g.ways[0], slope[0]), mul(g.ways[1], slope[1]))));
        g.at = add(g.at, mul(g.ways[2], sum / n));
        frame(z, g.ways);
        highs(on, &g, &h);
    }
    // What is past an edge is as high as what is beside it.
    float raw[GRID * GRID], soft[GRID * GRID], was[GRID * GRID];
    for (size_t k = 0; k < GRID * GRID; k++) {
        size_t near = SIZE_MAX;
        raw[k] = h.h[k];
        for (size_t o = 0; !h.is[k] && o < GRID * GRID; o++) if (h.is[o]) { size_t d = apart2(o % GRID, k % GRID) + apart2(o / GRID, k / GRID); if (d < near) { near = d; raw[k] = h.h[o]; } }
        soft[k] = raw[k];
    }
    for (int t = 0; bend && t < 6; t++) {
        memcpy(was, soft, sizeof was);
        for (size_t k = 0; k < GRID * GRID; k++) {
            size_t i = k % GRID, j = k / GRID;
            float s = -0.f;
            s += was[i ? k - 1 : k]; s += was[i + 1 < GRID ? k + 1 : k]; s += was[j ? k - GRID : k]; s += was[j + 1 < GRID ? k + GRID : k];
            soft[k] = (was[k] * 2.f + s) / 6.f;
        }
    }
    // On what stands out most under it: nothing of it is inside.
    float lift = bend ? 0.f : -FLT_MAX;
    for (size_t k = 0; k < GRID * GRID; k++) { float u = grid(k % GRID), v = grid(k / GRID); if (u * u + v * v < 1.05f) lift = mostf(lift, bend ? raw[k] - soft[k] : raw[k]); }
    g.lift = lift - sink;
    if (bend) { SIZED(m, g.high, GRID * GRID); memcpy(g.high.p, soft, sizeof soft); }
    return g;
}

/// How high the ground is so far right and up, and how it slopes.
static float over(const Ground *g, float x, float y, float slope[2]) {
    float c[2] = {x, y}, cell[2];
    for (int k = 0; k < 2; k++) { c[k] = withinf((c[k] / g->half[k] + 1.f) / 2.f * (float)(GRID - 1), 0.f, (float)(GRID - 1) - 1e-3f); cell[k] = g->half[k] * 2.f / (float)(GRID - 1); }
    size_t i = place((double)c[0]), j = place((double)c[1]);
    float u = c[0] - truncf(c[0]), v = c[1] - truncf(c[1]);
    float a = AT(g->high, j * GRID + i), b = AT(g->high, j * GRID + i + 1), e = AT(g->high, (j + 1) * GRID + i), d = AT(g->high, (j + 1) * GRID + i + 1);
    slope[0] = ((b - a) * (1.f - v) + (d - e) * v) / cell[0];
    slope[1] = ((e - a) * (1.f - u) + (d - b) * u) / cell[1];
    return (a * (1.f - u) + b * u) * (1.f - v) + (e * (1.f - u) + d * u) * v;
}
static float over_mid(const Ground *g) { float s[2]; return g->high.n ? over(g, 0.f, 0.f, s) : 0.f; }
Xf mount_xf(const Ground *g) {
    V3 at = add(g->at, mul(g->ways[2], g->lift + over_mid(g)));
    Xf o;
    for (int r = 0; r < 3; r++) { for (int k = 0; k < 3; k++) o.m[r][k] = (double)g->ways[k].c[r]; o.m[r][3] = (double)at.c[r]; }
    return o;
}
V3 mount_seat(const Ground *g) { return add(g->at, mul(g->ways[2], over_mid(g))); }
void mount_lay(Mem *m, const Ground *g, Mesh *mesh) {
    if (!g->high.n) { Xf x = mount_xf(g); mesh_move(m, mesh, &x); return; }
    for (size_t i = 0; i < mesh->at.n; i++) {
        V3 p = mesh->at.p[i];
        float s[2], h = over(g, p.c[0], p.c[1], s);
        V3 z = unit(sub(g->ways[2], add(mul(g->ways[0], s[0]), mul(g->ways[1], s[1]))));
        mesh->at.p[i] = add(add(add(g->at, mul(g->ways[0], p.c[0])), mul(g->ways[1], p.c[1])), add(mul(g->ways[2], h), mul(z, p.c[2] + g->lift)));
    }
}
void mount_half(const Mesh *mesh, bool bend, float out[2]) {
    float low = FLT_MAX;
    if (!bend) { for (size_t i = 0; i < mesh->at.n; i++) low = leastf(low, mesh->at.p[i].c[2]); low += 0.012f; }
    out[0] = out[1] = 0.f;
    for (size_t i = 0; i < mesh->at.n; i++) if (mesh->at.p[i].c[2] <= low) for (int k = 0; k < 2; k++) out[k] = mostf(out[k], fabsf(mesh->at.p[i].c[k]));
}

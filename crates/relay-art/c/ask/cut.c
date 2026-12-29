// What a picture is of with all above a height taken off, as a house is looked into from above: `cut` of an ask. What was solid there is
// closed with a flat face of one colour, so that a wall is a wall and not two sheets.
#include "ask/draw.h"
#include "base/sort.h"
#include <float.h>

/// Along the cut, with what is solid at its left.
typedef struct { double from[2], to[2]; } Seam;
LIST(Seam, Seams);
/// A corner of what is left of a triangle: between two of the old ones.
typedef struct { uint32_t a, b; float t; } Corner;

static Data mixed(Mem *m, const Data *d, const Corner *of, size_t n) {
    Data o = {.kind = d->kind};
#define MIX(l, how) o.l = (typeof(o.l)){0}; SIZED(m, o.l, n); for (size_t i = 0; i < n; i++) { const Corner c = of[i]; const typeof(*d->l.p) x = AT(d->l, c.a), y = AT(d->l, c.b); o.l.p[i] = how; } break
    switch (d->kind) {
    case OF_F32: MIX(f32, x + (y - x) * c.t);
    case OF_V2: MIX(v2, ((V2){{x.c[0] + (y.c[0] - x.c[0]) * c.t, x.c[1] + (y.c[1] - x.c[1]) * c.t}}));
    case OF_V3: MIX(v3, add(x, mul(sub(y, x), c.t)));
    case OF_RGBA8: MIX(rgba, ((Rgba){{(uint8_t)((float)x.c[0] + ((float)y.c[0] - (float)x.c[0]) * c.t + .5f), (uint8_t)((float)x.c[1] + ((float)y.c[1] - (float)x.c[1]) * c.t + .5f), (uint8_t)((float)x.c[2] + ((float)y.c[2] - (float)x.c[2]) * c.t + .5f), (uint8_t)((float)x.c[3] + ((float)y.c[3] - (float)x.c[3]) * c.t + .5f)}}));
    case OF_U32: MIX(u32, c.t < .5f ? x : y);
    default: give_up("a layer of no kind");
    }
#undef MIX
    return o;
}
/// What of a mesh is below `z` once it is put at `xf`; `seams`: where it was cut through.
static Mesh below(Mem *m, const Mesh *a, const Xf *xf, float z, Seams *seams) {
    Mem own;
    mem_open(&own);
    typedef struct { Corner *p; size_t n, cap; } Corners;
    Corners at = {0};
    Ids face = {0};
    Floats high = {0};
    V3s there = {0};
    SIZED(&own, high, a->at.n);
    SIZED(&own, there, a->at.n);
    for (size_t i = 0; i < a->at.n; i++) { there.p[i] = xf_point(xf, a->at.p[i]); high.p[i] = there.p[i].c[2] - z; }
    // A mirrored one has its insides out.
    const bool turned = xf->m[0][0] * (xf->m[1][1] * xf->m[2][2] - xf->m[1][2] * xf->m[2][1]) - xf->m[0][1] * (xf->m[1][0] * xf->m[2][2] - xf->m[1][2] * xf->m[2][0]) + xf->m[0][2] * (xf->m[1][0] * xf->m[2][1] - xf->m[1][1] * xf->m[2][0]) < 0.;
    for (size_t f = 0; f < faces_of(a); f++) {
        const uint32_t c0 = AT(a->from, f), n = AT(a->from, f + 1) - c0;
        if (n != 3) continue;                     // all that is drawn is of triangles
        const uint32_t *v = &AT(a->corners, c0);
        float h[3];
        int up = 0;
        for (int k = 0; k < 3; k++) { h[k] = AT(high, v[k]); up += h[k] > 0.f; }
        if (up == 3) continue;
        if (!up) { for (uint32_t k = 0; k < 3; k++) PUSH(&own, at, ((Corner){c0 + k, c0 + k, 0.f})); PUSH(&own, face, (uint32_t)f); continue; }
        // The one that is alone on its side comes first.
        uint32_t k = 0;
        while ((h[k] > 0.f) != (up == 1)) k++;
        const uint32_t a0 = k, a1 = (k + 1) % 3, a2 = (k + 2) % 3;
        const float t1 = h[a0] / (h[a0] - h[a1]), t2 = h[a0] / (h[a0] - h[a2]);
        const Corner x1 = {c0 + a0, c0 + a1, t1}, x2 = {c0 + a0, c0 + a2, t2}, o1 = {c0 + a1, c0 + a1, 0.f}, o2 = {c0 + a2, c0 + a2, 0.f}, o0 = {c0 + a0, c0 + a0, 0.f};
        if (up == 1) { const Corner is[6] = {x1, o1, o2, x1, o2, x2}; for (int q = 0; q < 6; q++) PUSH(&own, at, is[q]); PUSH(&own, face, (uint32_t)f); PUSH(&own, face, (uint32_t)f); }
        else { const Corner is[3] = {o0, x1, x2}; for (int q = 0; q < 3; q++) PUSH(&own, at, is[q]); PUSH(&own, face, (uint32_t)f); }
        const V3 p0 = AT(there, v[a0]), p1 = add(p0, mul(sub(AT(there, v[a1]), p0), t1)), p2 = add(p0, mul(sub(AT(there, v[a2]), p0), t2));
        // Seen from above, what is inside lies at the left of the way from the one to the other.
        const bool on = (up == 1) != turned;
        Seam s = {{(double)p1.c[0], (double)p1.c[1]}, {(double)p2.c[0], (double)p2.c[1]}};
        if (!on) s = (Seam){{s.to[0], s.to[1]}, {s.from[0], s.from[1]}};
        PUSH(m, *seams, s);
    }
    Mesh o = {0};
    PUSH(m, o.from, 0);
    for (size_t i = 0; i < at.n; i++) {
        const V3 p = AT(a->at, AT(a->corners, at.p[i].a)), q = AT(a->at, AT(a->corners, at.p[i].b));
        PUSH(m, o.at, at.p[i].t > 0.f ? add(p, mul(sub(q, p), at.p[i].t)) : p);
        PUSH(m, o.corners, (uint32_t)i);
        if (i % 3 == 2) PUSH(m, o.from, (uint32_t)i + 1);
    }
    for (size_t i = 0; i < a->layers.n; i++) {
        const Layer *l = &a->layers.p[i];
        Data d;
        if (l->by == BY_FACE) d = data_pick(m, &l->data, face);
        else if (l->by == BY_CORNER) d = mixed(m, &l->data, at.p, at.n);
        else continue;
        if (!mesh_set(m, &o, l->name, l->by, &d)) give_up("a layer of another length");
    }
    mem_close(&own);
    return o;
}
/// A number by which numbers sort as they are.
static uint64_t in_order(double x) { uint64_t b; x += 0.; memcpy(&b, &x, sizeof b); return b >> 63 ? ~b : b | UINT64_C(1) << 63; }
/// Fills what the seams of one thing go round: in strips between the heights where any of them begins or ends.
static void closed(Mem *m, const Seams *seams, float z, V3s *at) {
    Mem own;
    mem_open(&own);
    Keyeds y = {0}, order = {0}, spare = {0};
    Ids go = {0};
    #define LOW(i) least(AT(*seams, i).from[1], AT(*seams, i).to[1])
    #define HIGH(i) most(AT(*seams, i).from[1], AT(*seams, i).to[1])
    #define Y(k) ((AT(y, k).v & 1 ? AT(*seams, AT(y, k).v / 2).to : AT(*seams, AT(y, k).v / 2).from)[1])
    for (uint32_t i = 0; i < seams->n; i++) {
        PUSH(&own, y, ((Keyed){in_order(seams->p[i].from[1]), i * 2}));
        PUSH(&own, y, ((Keyed){in_order(seams->p[i].to[1]), i * 2 + 1}));
        PUSH(&own, order, ((Keyed){in_order(LOW(i)), i}));
    }
    sort_keyed(&own, &y, &spare, 1);
    sort_keyed(&own, &order, &spare, 1);
    size_t next = 0;
    for (size_t k = 0; k + 1 < y.n; k++) {
        const double lo = Y(k), hi = Y(k + 1), mid = (lo + hi) / 2.;
        if (hi - lo < 1e-7) continue;
        size_t left = 0;
        for (size_t i = 0; i < go.n; i++) if (HIGH(go.p[i]) > mid) go.p[left++] = go.p[i];
        go.n = left;
        for (; next < order.n && LOW(order.p[next].v) < mid; next++) if (HIGH(order.p[next].v) > mid) PUSH(&own, go, order.p[next].v);
        // Where each crosses the strip, from the left.
        typedef struct { double x, lo, hi; int up; } Cross;
        typedef struct { Cross *p; size_t n, cap; } Crosses;
        Crosses met = {0};
        Keyeds by_x = {0};
        for (size_t i = 0; i < go.n; i++) {
            const Seam s = AT(*seams, go.p[i]);
            const double by = (s.to[0] - s.from[0]) / (s.to[1] - s.from[1]);
            PUSH(&own, by_x, ((Keyed){in_order(s.from[0] + by * (mid - s.from[1])), (uint32_t)met.n}));
            PUSH(&own, met, ((Cross){s.from[0] + by * (mid - s.from[1]), s.from[0] + by * (lo - s.from[1]), s.from[0] + by * (hi - s.from[1]), s.to[1] < s.from[1] ? 1 : -1}));
        }
        sort_keyed(&own, &by_x, &spare, 1);
        int in = 0;
        for (size_t i = 0; i < met.n; i++) in += met.p[i].up;
        if (in) continue;                         // not closed: a sheet, of which nothing is inside
        for (size_t i = 0; i + 1 < met.n; i++) {
            const Cross a = AT(met, by_x.p[i].v), b = AT(met, by_x.p[i + 1].v);
            in += a.up;
            if (in <= 0) continue;
            if (b.x - a.x < 1e-7) continue;
            const V3 p[4] = {v3((float)a.lo, (float)lo, z), v3((float)b.lo, (float)lo, z), v3((float)b.hi, (float)hi, z), v3((float)a.hi, (float)hi, z)};
            static const int IS[6] = {0, 1, 2, 0, 2, 3};
            for (int q = 0; q < 6; q++) PUSH(m, *at, p[SPOT(IS, q)]);
        }
    }
    #undef Y
    #undef LOW
    #undef HIGH
    mem_close(&own);
}
Things draw_cut(Mem *m, const Things *all, float z, V3 color) {
    Things out = {0};
    V3s caps = {0};
    for (size_t i = 0; i < all->n; i++) {
        Thing t = all->p[i];
        if (t.many.n) {
            // Of what is there many times each is there or not: a tuft is, a tree whose middle is above it is not.
            Box3 b;
            Twins left = {0};
            if (!mesh_box(t.mesh, &b)) continue;
            const V3 mid = mul(add(b.lo, b.hi), .5f);
            for (size_t k = 0; k < t.many.n; k++) {
                Xf by;
                for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) by.m[r][c] = (double)t.many.p[k].xf.m[r][c];
                const Xf to = xf_after(&t.xf, &by);
                if (xf_point(&to, mid).c[2] <= z) PUSH(m, left, t.many.p[k]);
            }
            if (!left.n) continue;
            t.many = left;
            PUSH(m, out, t);
            continue;
        }
        Box3 b = {v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)};
        for (size_t k = 0; k < t.mesh->at.n; k++) { const V3 p = xf_point(&t.xf, t.mesh->at.p[k]); b.lo = lower(b.lo, p); b.hi = upper(b.hi, p); }
        if (b.hi.c[2] <= z) { PUSH(m, out, t); continue; }
        if (b.lo.c[2] > z) continue;
        Seams seams = {0};
        size_t cap = 0;
        Mesh *left = mem_grow(m, NULL, &cap, 1, sizeof *left);
        *left = below(m, t.mesh, &t.xf, z, &seams);
        if (t.seen && t.subject) closed(m, &seams, z, &caps);
        t.mesh = left;
        if (left->corners.n) PUSH(m, out, t);
    }
    if (caps.n) {
        size_t cap = 0;
        Mesh *top = mem_grow(m, NULL, &cap, 1, sizeof *top);
        Tris tris = {0};
        for (uint32_t i = 0; i + 2 < caps.n; i += 3) PUSH(m, tris, ((Tri){{i, i + 1, i + 2}}));
        *top = mesh_of_tris(m, caps, tris);
        Material x = material_plain();
        Materials own = {0};
        x.name = "what is cut";
        x.color = color;
        x.rough = .9f;
        PUSH(m, own, x);
        PUSH(m, out, (Thing){.mesh = top, .mats = own, .xf = xf_none(), .seen = true, .subject = true});
    }
    return out;
}

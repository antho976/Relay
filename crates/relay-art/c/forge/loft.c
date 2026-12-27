// src/forge/loft.rs in C: skins drawn over rings of points, with every corner laid out flat as it is made.
#include "forge/in.h"
#include "orn/orn.h"

static const float FIST = 0.09f;       // how much of a handle one hand takes, metres
static bool same(V3 a, V3 b) { return X(a) == X(b) && Y(a) == Y(b) && Z(a) == Z(b); }

static void tri(Loft *k, const uint32_t t[3], const V3 say[3], LoftEdge edge) {
    V3 p[3]; for (int i = 0; i < 3; i++) p[i] = AT(k->pts, t[i]);
    if (same(p[0], p[1]) || same(p[1], p[2]) || same(p[0], p[2])) return;
    PUSH(k->m, k->tris, (Tri){{t[0], t[1], t[2]}});
    for (int i = 0; i < 3; i++) PUSH(k->m, k->say, say[i]);
    PUSH(k->m, k->soft, edge == PLAIN ? 0.f : edge == HARD ? -1.f : 1.f);
    PUSH(k->m, k->wear, k->rub);
}

float loft_next(Loft *k, bool fits) { if (fits) { k->panel += 1.f; return -k->panel; } k->strip += 1.f; return k->strip; }

static Floats far_of(Mem *m, V3s line) {
    Floats f = {0}; float a = 0.f; PUSH(m, f, 0.f);
    for (size_t i = 1; i < line.n; i++) { a += len(sub(line.p[i], line.p[i - 1])); PUSH(m, f, a); }
    return f;
}

Floats loft_far(Mem *m, V3s line) {
    if (line.n < 2) return FLOATS(line.n, i, 0.f);
    Floats f = far_of(m, line); float all = mostf(LAST(f), 1e-9f);
    for (size_t i = 0; i < f.n; i++) f.p[i] = f.p[i] / all;
    return f;
}

/// How wide a ring is, each of its points as far from its middle; `n` columns of it.
static Floats round_of(Mem *m, V3s r, size_t n, size_t cols) {
    Floats x = {0}; PUSH(m, x, 0.f);
    for (size_t i = 0; i < cols; i++) PUSH(m, x, x.p[i] + len(sub(AT(r, (i + 1) % n), AT(r, i))));
    float half = AT(x, cols) / 2.f;
    for (size_t i = 0; i < x.n; i++) x.p[i] = x.p[i] - half;
    return x;
}

void loft_rings(Loft *k, Rows rings, bool shut, bool fits, LoftEdge edge) {
    Mem *m = k->m;
    size_t n = rings.n ? rings.p[0].n : 0;
    if (n < 2 || rings.n < 2) return;
    size_t first = k->pts.n;
    for (size_t j = 0; j < rings.n; j++) APPEND(k->pts, rings.p[j]);
    size_t cols = shut ? n : n - 1;
    float number = loft_next(k, fits);
    Floats along = {0}; float a = 0.f; PUSH(m, along, 0.f);
    for (size_t j = 1; j < rings.n; j++) {
        float s = 0.f;
        for (size_t i = 0; i < n; i++) s += len(sub(AT(rings.p[j], i), AT(rings.p[j - 1], i)));
        a += s / (float)n; PUSH(m, along, a);
    }
    Floats was = round_of(m, rings.p[0], n, cols);
    float start = 0.f;
    for (size_t j = 1; j < rings.n; j++) {
        Floats now = round_of(m, rings.p[j], n, cols);
        for (size_t i = 0; i < cols; i++) {
            size_t o = (i + 1) % n;
            uint32_t v[4] = {(uint32_t)(first + (j - 1) * n + i), (uint32_t)(first + (j - 1) * n + o), (uint32_t)(first + j * n + i), (uint32_t)(first + j * n + o)};
            V3 u[4] = {v3(was.p[i], along.p[j - 1] - start, number), v3(was.p[i + 1], along.p[j - 1] - start, number), v3(now.p[i], along.p[j] - start, number), v3(now.p[i + 1], along.p[j] - start, number)};
            V3 p[4]; for (int q = 0; q < 4; q++) p[q] = AT(k->pts, v[q]);
            #define T3(x, y, z) tri(k, (uint32_t[]){v[x], v[y], v[z]}, (V3[]){u[x], u[y], u[z]}, edge)
            if (len(sub(p[0], p[3])) <= len(sub(p[1], p[2])) * 1.002f) { T3(0, 1, 3); T3(0, 3, 2); } else { T3(0, 1, 2); T3(1, 3, 2); }
            #undef T3
        }
        was = now;
        // A long and narrow one that is only laid out goes on beside itself.
        if (!fits && along.p[j] - start > mostf(4.f * (was.p[cols] - was.p[0]), 0.5f) && j + 1 < rings.n) { number = loft_next(k, false); start = along.p[j]; }
    }
}

void loft_cap(Loft *k, V3s ring, V3 out, LoftEdge edge) {
    size_t n = ring.n;
    if (n < 3) return;
    Mem *m = k->m;
    uint32_t first = (uint32_t)k->pts.n; float number = loft_next(k, false);
    APPEND(k->pts, ring);
    V3 o = ring.p[0], x = unit(sub(ring.p[n / 2], o)), y = cross(out, x);
    float s = 0.f;
    for (size_t i = 1; i < n - 1; i++) s += dot(cross(sub(ring.p[i], o), sub(ring.p[i + 1], o)), out);
    bool turn = s < 0.f;
    for (size_t i = 1; i < n - 1; i++) {
        size_t t[3] = {0, turn ? i + 1 : i, turn ? i : i + 1}; uint32_t v[3]; V3 q[3];
        for (int c = 0; c < 3; c++) { v[c] = first + (uint32_t)t[c]; q[c] = v3(dot(sub(ring.p[t[c]], o), x), dot(sub(ring.p[t[c]], o), y), number); }
        tri(k, v, q, edge);
    }
}

void loft_flat(Loft *k, V3s pts, V2s on, Tris tris, V3 up, bool fits) {
    Mem *m = k->m;
    uint32_t first = (uint32_t)k->pts.n; float number = loft_next(k, fits);
    APPEND(k->pts, pts);
    for (size_t i = 0; i < tris.n; i++) {
        Tri t = tris.p[i]; V3 a = AT(pts, t.v[0]), b = AT(pts, t.v[1]), c = AT(pts, t.v[2]);
        float area = dot(cross(sub(b, a), sub(c, a)), up);
        if (fabsf(area) < 3e-10f) continue;          // a sliver of a letter is no face
        if (area < 0.f) { uint32_t w = t.v[1]; t.v[1] = t.v[2]; t.v[2] = w; }
        uint32_t v[3]; V3 q[3];
        for (int c3 = 0; c3 < 3; c3++) { v[c3] = first + t.v[c3]; q[c3] = v3(AT(on, t.v[c3]).c[0], AT(on, t.v[c3]).c[1], number); }
        tri(k, v, q, PLAIN);
    }
}

void loft_laid(Loft *k, V3s pts, V2s on, Tris tris, LoftEdge edge) {
    Mem *m = k->m;
    uint32_t first = (uint32_t)k->pts.n; float number = loft_next(k, false);
    APPEND(k->pts, pts);
    for (size_t i = 0; i < tris.n; i++) {
        uint32_t v[3]; V3 q[3];
        for (int c = 0; c < 3; c++) { uint32_t t = tris.p[i].v[c]; v[c] = first + t; q[c] = v3(AT(on, t).c[0], AT(on, t).c[1], number); }
        tri(k, v, q, edge);
    }
}

void loft_turned(Loft *k, V3 at, V3 up, V3 side, V2s prof, size_t n, float flat, LoftEdge edge) {
    Mem *m = k->m;
    side = unit(sub(side, mul(up, dot(side, up))));
    V3 fore = mul(cross(up, side), flat);
    bool grows = LAST(prof).c[1] >= AT(prof, 0).c[1];
    Rows rings = ROWS(prof.n, j, ({ V2 q = prof.p[j]; float r = q.c[0], z = q.c[1];
        LINE(n, i, ({ float a = (float)i / (float)n * FTAU, s = sinf(a), c = cosf(a); add(at, add(mul(up, z), add(mul(side, c * r), mul(fore, s * r)))); })); }));
    if (!grows) ROUND_AGAIN(rings);                   // outward whichever way it was drawn
    loft_rings(k, rings, true, false, edge);
    if (prof.p[grows ? 0 : prof.n - 1].c[0] > 1e-6f) loft_cap(k, rings.p[0], neg(up), edge);
    if (prof.p[grows ? prof.n - 1 : 0].c[0] > 1e-6f) loft_cap(k, LAST(rings), up, edge);
}

static V3s ring_at(Mem *m, V3 c, float r, V3 side, V3 fore, size_t n) {
    return LINE(n, i, ({ float a = (float)i / (float)n * FTAU, s = sinf(a), o = cosf(a); add(c, add(mul(side, o * r), mul(fore, s * r))); }));
}

void loft_bar(Loft *k, V3s line, Floats r, size_t n) {
    Mem *m = k->m;
    size_t many = line.n;
    if (many < 2) return;
    V3 w0 = unit(sub(line.p[1], line.p[0])), side = unit(cross(w0, fabsf(Z(w0)) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f)));
    Rows rings = {0};
    for (size_t i = 0; i < many; i++) {
        V3 w = unit(sub(line.p[least_of(i + 1, many - 1)], line.p[i ? i - 1 : 0]));
        side = unit(sub(side, mul(w, dot(side, w))));
        V3 fore = cross(w, side);
        float q = AT(r, i);
        if (i == 0) FOR(float, a, 0.35f, 0.75f) PUSH(m, rings, ring_at(m, sub(line.p[0], mul(w, q * cosf(a) * 0.8f)), q * sinf(a), side, fore, n));
        PUSH(m, rings, ring_at(m, line.p[i], q, side, fore, n));
        if (i + 1 == many) FOR(float, a, 0.75f, 0.35f) PUSH(m, rings, ring_at(m, add(line.p[i], mul(w, q * cosf(a) * 0.8f)), q * sinf(a), side, fore, n));
    }
    loft_rings(k, rings, true, false, SMOOTH);
    loft_cap(k, rings.p[0], unit(sub(line.p[0], line.p[1])), SMOOTH);
    loft_cap(k, LAST(rings), unit(sub(line.p[many - 1], line.p[many - 2])), SMOOTH);
}

void loft_hoop(Loft *k, V3s line, V3 up, V2s shape, LoftEdge edge) {
    Mem *m = k->m;
    size_t n = line.n;
    if (!n) return;                                                         // of a thing too small to have one
    V3 mid = v3(0.f, 0.f, 0.f), turn = mid;
    for (size_t i = 0; i < n; i++) mid = add(mid, line.p[i]);
    mid = mul(mid, 1.f / (float)n);
    // Outward by which way the whole of it goes round, so that a line that bends in keeps its side.
    for (size_t i = 0; i < n; i++) turn = add(turn, cross(sub(line.p[i], mid), sub(line.p[(i + 1) % n], mid)));
    float side = dot(turn, up) < 0.f ? -1.f : 1.f;
    Rows rings = ROWS(n, i, ({ V3 w = unit(sub(line.p[(i + 1) % n], line.p[(i + n - 1) % n])), out = mul(unit(cross(w, up)), side), c = line.p[i];
        MOVED(q, shape, add(c, add(mul(out, q.c[0]), mul(up, q.c[1])))); }));
    PUSH(m, rings, AT(rings, 0));
    V3 a = AT(rings.p[0], 0), b = AT(rings.p[0], 1), c = AT(AT(rings, 1), 0);
    if (dot(cross(sub(b, a), sub(c, a)), sub(mul(add(a, b), 0.5f), line.p[0])) < 0.f) ROUND_AGAIN(rings);
    loft_rings(k, rings, true, false, edge);
}

void loft_band(Loft *k, V3s line, V3s up, Floats wide, float thick, bool ends) {
    Mem *m = k->m;
    size_t n = line.n;
    if (n < 2) return;
    float e = thick * 0.32f, half = thick / 2.f;
    Rows rings = ROWS(n, i, ({
        V3 w = unit(sub(line.p[least_of(i + 1, n - 1)], line.p[i ? i - 1 : 0])), u = unit(sub(AT(up, i), mul(w, dot(AT(up, i), w)))), s = cross(u, w), o = line.p[i];
        float h = AT(wide, i) / 2.f;
        V2s q;
        if (k->woven) {
            float t = thick / 2.f, r = leastf(thick * 0.55f, h * 0.2f);
            q = V2S(v2(-h, -t * 0.4f), v2(-h + r * 0.35f, -t * 0.95f), v2(-h + r * 1.3f, -t), v2(-h + r * 1.9f, -t * 0.62f), v2(h - r * 1.9f, -t * 0.62f), v2(h - r * 1.3f, -t), v2(h - r * 0.35f, -t * 0.95f), v2(h, -t * 0.4f));
            for (size_t j = 8; j-- > 0;) PUSH(m, q, v2(q.p[j].c[0], -q.p[j].c[1]));
        } else q = V2S(v2(-h, -thick / 2.f + e), v2(-h + e, -thick / 2.f), v2(h - e, -thick / 2.f), v2(h, -thick / 2.f + e), v2(h, half - e), v2(h - e, half), v2(h * 0.5f, half), v2(0.f, half), v2(-h * 0.5f, half), v2(-h + e, half), v2(-h, half - e));
        MOVED(x, q, add(o, add(mul(s, x.c[0]), mul(u, x.c[1])))); }));
    loft_rings(k, rings, true, false, PLAIN);
    if (!ends) return;
    loft_cap(k, rings.p[0], unit(sub(line.p[0], line.p[1])), PLAIN);
    loft_cap(k, rings.p[n - 1], unit(sub(line.p[n - 1], line.p[n - 2])), PLAIN);
}

void loft_touched(Loft *k, float how) { PUSH(k->m, k->used, (LoftUse){(uint32_t)k->pts.n, how}); }
void loft_broken(Loft *k, size_t from) { PUSH(k->m, k->torn, (Edge){{(uint32_t)from, UINT32_MAX}}); }
void loft_whole(Loft *k) { uint32_t n = (uint32_t)k->pts.n; if (k->torn.n && LAST(k->torn).v[1] > n) LAST(k->torn).v[1] = n; }
void loft_hold(Loft *k, V3 from, V3 to) { k->held[0] = from; k->held[1] = to; k->has_held = true; }

V3s loft_places(const Loft *o) { Mem *m = o->m; V3s at = AGAIN(o->pts); PUSH(m, at, o->held[0]); PUSH(m, at, o->held[1]); return at; }

void loft_add(Loft *k, const Loft *o, V3s at) {
    Mem *m = k->m;
    uint32_t first = (uint32_t)k->pts.n, many = (uint32_t)o->pts.n;
    for (size_t i = 0; i < o->torn.n; i++) {
        Edge t = o->torn.p[i]; uint32_t to = t.v[1] > UINT32_MAX - first ? UINT32_MAX : t.v[1] + first;
        PUSH(m, k->torn, (Edge){{t.v[0] + first, to < first + many ? to : first + many}});
    }
    if (o->has_held) loft_hold(k, AT(at, many), AT(at, many + 1));
    if (o->used.n) {
        float now = k->used.n ? LAST(k->used).how : 0.f;
        PUSH(m, k->used, (LoftUse){first, 0.f});
        for (size_t i = 0; i < o->used.n; i++) PUSH(m, k->used, (LoftUse){o->used.p[i].from + first, o->used.p[i].how});
        PUSH(m, k->used, (LoftUse){first + many, now});
    }
    for (size_t i = 0; i < many; i++) PUSH(m, k->pts, AT(at, i));
    for (size_t i = 0; i < o->tris.n; i++) { Tri t = o->tris.p[i]; PUSH(m, k->tris, (Tri){{t.v[0] + first, t.v[1] + first, t.v[2] + first}}); }
    for (size_t i = 0; i < o->say.n; i++) { V3 s = o->say.p[i]; PUSH(m, k->say, v3(X(s), Y(s), Z(s) > 0.f ? Z(s) + k->strip : Z(s) - k->panel)); }
    APPEND(k->soft, o->soft);
    APPEND(k->wear, o->wear);
    k->strip += o->strip;
    k->panel += o->panel;
}

Loft loft_copy(const Loft *k) {
    Mem *m = k->m; Loft s = *k;
    s.pts = AGAIN(k->pts); s.tris = AGAIN(k->tris); s.say = AGAIN(k->say); s.soft = AGAIN(k->soft); s.wear = AGAIN(k->wear); s.used = AGAIN(k->used); s.torn = AGAIN(k->torn);
    return s;
}

Loft loft_flipped(const Loft *k) {
    Loft s = loft_copy(k);
    for (size_t i = 0; i < s.tris.n; i++) { uint32_t *v = s.tris.p[i].v, w = v[1]; v[1] = v[2]; v[2] = w; V3 *q = &AT(s.say, i * 3), u = q[1]; q[1] = q[2]; q[2] = u; }
    return s;
}

static void marked(Mem *m, Mesh *to, const char *name, uint32_t by, Floats of) { mesh_set(m, to, name, by, &(Data){.kind = OF_F32, .f32 = of}); }

Mesh loft_mesh(const Loft *k, unsigned threads) {
    Mem *m = k->m;
    size_t n = k->pts.n;
    Mesh out = mesh_of_tris(m, k->pts, k->tris);
    bool any = false;
    for (size_t i = 0; i < k->used.n; i++) any |= k->used.p[i].how > 0.f;
    if (any) {
        Floats on = FLOATS(n, i, 0.f);
        for (size_t i = 0; i < k->used.n; i++) { size_t to = i + 1 < k->used.n ? k->used.p[i + 1].from : n; for (size_t j = k->used.p[i].from; j < to; j++) AT(on, j) = k->used.p[i].how; }
        marked(m, &out, LOFT_USED, BY_POINT, on);
    }
    if (k->torn.n) {
        Floats on = FLOATS(n, i, 0.f);
        for (size_t i = 0; i < k->torn.n; i++) for (size_t j = k->torn.p[i].v[0]; j < least_of(k->torn.p[i].v[1], n); j++) AT(on, j) = 1.f;
        marked(m, &out, "mark:broken", BY_POINT, on);
    }
    if (k->has_held) {
        V3 a = k->held[0], b = k->held[1], way = unit(sub(b, a)); float all = len(sub(b, a));
        marked(m, &out, LOFT_HELD, BY_POINT, FLOATS(n, i, ({ float x = dot(sub(k->pts.p[i], a), way); !(x >= -1e-4f && x <= all + 1e-4f) ? 0.f : x <= FIST ? 1.f : 0.5f; })));
    }
    mesh_set(m, &out, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = LINE2(k->say.n, i, v2(X(k->say.p[i]), Y(k->say.p[i])))});
    mesh_set(m, &out, ORN_STRIP, BY_CORNER, &(Data){.kind = OF_V3, .v3 = k->say});
    marked(m, &out, "wear", BY_FACE, k->wear);
    any = false;
    for (size_t i = 0; i < k->soft.n; i++) any |= k->soft.p[i] != 0.f;
    if (any) marked(m, &out, "soft", BY_FACE, k->soft);
    return mesh_weld(m, &out, 2e-7f, threads);
}

V3s loft_curve(Mem *m, V3s p, size_t per) {
    size_t n = p.n;
    V3s out = {0};
    for (size_t i = 0; i + 1 < n; i++) {
        const float *a = p.p[i ? i - 1 : 0].c, *b = p.p[i].c, *c = p.p[i + 1].c, *d = p.p[least_of(i + 2, n - 1)].c;
        for (size_t k = 0; k < per; k++) {
            float t = (float)k / (float)per; V3 o;
            for (int x = 0; x < 3; x++) o.c[x] = b[x] + 0.5f * t * (c[x] - a[x] + t * (2.f * a[x] - 5.f * b[x] + 4.f * c[x] - d[x] + t * (3.f * (b[x] - c[x]) + d[x] - a[x])));
            PUSH(m, out, o);
        }
    }
    PUSH(m, out, LAST(p));
    return out;
}

V3s loft_fair(Mem *m, V3s p, size_t per) {
    size_t n = p.n;
    if (n < 3) return AGAIN(p);
    Floats h = FLOATS(n - 1, i, powf(mostf(len(sub(p.p[i + 1], p.p[i])), 1e-7f), 0.75f));
    V3s bend = LINE(n, i, v3(0.f, 0.f, 0.f));         // how it bends at each point, none at its ends
    Floats c = FLOATS(n, i, 0.f);
    for (size_t i = 1; i < n - 1; i++) {
        float q = 2.f * (h.p[i - 1] + h.p[i]) - h.p[i - 1] * c.p[i - 1];
        c.p[i] = h.p[i] / q;
        for (int k = 0; k < 3; k++) bend.p[i].c[k] = (6.f * ((p.p[i + 1].c[k] - p.p[i].c[k]) / h.p[i] - (p.p[i].c[k] - p.p[i - 1].c[k]) / h.p[i - 1]) - h.p[i - 1] * bend.p[i - 1].c[k]) / q;
    }
    for (size_t i = n - 2; i > 0; i--) for (int k = 0; k < 3; k++) bend.p[i].c[k] = bend.p[i].c[k] - c.p[i] * bend.p[i + 1].c[k];
    V3s out = {0};
    for (size_t i = 0; i < n - 1; i++) for (size_t j = 0; j < per; j++) {
        float b = (float)j / (float)per, a = 1.f - (float)j / (float)per; V3 o;
        for (int k = 0; k < 3; k++) o.c[k] = a * p.p[i].c[k] + b * p.p[i + 1].c[k] + ((a * a * a - a) * bend.p[i].c[k] + (b * b * b - b) * bend.p[i + 1].c[k]) * h.p[i] * h.p[i] / 6.f;
        PUSH(m, out, o);
    }
    PUSH(m, out, p.p[n - 1]);
    return out;
}

V3s loft_even(Mem *m, V3s p, size_t n) {
    Floats far = far_of(m, p);
    float all = LAST(far);
    return LINE(n, i, ({
        float x = all * (float)i / (float)(n - 1); size_t k = 0;
        while (k < far.n && far.p[k] <= x) k++;
        k = few(k, 1, p.n - 1);
        lerp(AT(p, k - 1), AT(p, k), withinf((x - AT(far, k - 1)) / mostf(AT(far, k) - far.p[k - 1], 1e-9f), 0.f, 1.f)); }));
}

void loft_sort(Floats f) { for (size_t i = 1; i < f.n; i++) { float x = f.p[i]; size_t j = i; while (j > 0 && rank(f.p[j - 1]) > rank(x)) { f.p[j] = f.p[j - 1]; j--; } f.p[j] = x; } }

V2s loft_flat_of(Mem *m, V3s l) { return LINE2(l.n, i, v2(mostf(X(l.p[i]), 0.f), Y(l.p[i]))); }

Rows loft_dedup(Rows r) {
    size_t n = 0;
    for (size_t i = 0; i < r.n; i++) {
        bool like = n && r.p[n - 1].n == r.p[i].n;
        for (size_t k = 0; like && k < r.p[i].n; k++) like = same(r.p[n - 1].p[k], r.p[i].p[k]);
        if (!like) r.p[n++] = r.p[i];
    }
    r.n = n;
    return r;
}

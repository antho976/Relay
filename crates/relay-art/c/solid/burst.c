// A thing that blew up from within: src/burst.rs in C.
#include "solid/in.h"

static float share_of(uint32_t h) { return (float)h / (float)UINT32_MAX; }
/// Smooth from 0 to 1 and back, about every `x` of 1.
static float wave(float x, uint32_t seed) {
    float i = floorf(x), t = x - i;
    uint32_t n = (uint32_t)i32_of((double)i), s = mixed(seed);
    float a = share_of(mixed(n ^ s)), b = share_of(mixed((n + 1) ^ s));
    return a + (b - a) * t * t * (3.f - 2.f * t);
}
static uint64_t edge_key(uint32_t a, uint32_t b) { return a < b ? two(a, b) : two(b, a); }

/// With no edge longer than so much, and split nowhere else: a drum's small ribs stay as they are.
static void finer(Mem *mem, const Mesh *m, float edge, unsigned threads, V3s *p, Tris *tris) {
    Mesh one = mesh_weld(mem, m, 1e-6f, threads), t = mesh_triangulate(mem, &one);
    for (size_t i = 0; i < t.at.n; i++) PUSH(mem, *p, t.at.p[i]);
    for (size_t f = 0; f < faces_of(&t); f++) PUSH(mem, *tris, tri_at(&t, f));
    for (int k = 0; k < 12; k++) {
        Mem own;
        mem_open(&own);
        Seen mids;
        seen_open(&mids, &own, 64);
        Tris next = {0};
        size_t was = p->n;
        for (size_t f = 0; f < tris->n; f++) for (int j = 0; j < 3; j++) {
            uint32_t a = tris->p[f].v[j], b = tris->p[f].v[(j + 1) % 3], lo = a < b ? a : b, hi = a < b ? b : a;
            if (!(len(sub(AT(*p, lo), AT(*p, hi))) > edge)) continue;
            uint32_t *at = solid_seen(&mids, edge_key(a, b));
            if (*at != UINT32_MAX) continue;
            *at = (uint32_t)p->n;
            V3 mid = mul(add(p->p[lo], p->p[hi]), 0.5f);
            PUSH(mem, *p, mid);
        }
        if (p->n == was) { mem_close(&own); break; }
        for (size_t f = 0; f < tris->n; f++) {
            Tri t3 = tris->p[f];
            uint32_t half[3], v[3], h[3];
            int many = 0, turn = 0;
            for (int j = 0; j < 3; j++) { half[j] = solid_found(&mids, edge_key(t3.v[j], t3.v[(j + 1) % 3])); many += half[j] != UINT32_MAX; }
            // Turned so that the edge that is split is its first, or the one that is not is its last.
            if (many == 1) while (half[turn] == UINT32_MAX) turn++;
            if (many == 2) { while (half[turn] != UINT32_MAX) turn++; turn = (turn + 1) % 3; }
            for (int j = 0; j < 3; j++) { v[j] = t3.v[(j + turn) % 3]; h[j] = half[(j + turn) % 3]; }
            switch (many) {
                case 1:
                    PUSH(&own, next, (Tri){{v[0], h[0], v[2]}});
                    PUSH(&own, next, (Tri){{h[0], v[1], v[2]}});
                    break;
                case 2:
                    PUSH(&own, next, (Tri){{v[0], h[0], v[2]}});
                    PUSH(&own, next, (Tri){{h[0], h[1], v[2]}});
                    PUSH(&own, next, (Tri){{h[0], v[1], h[1]}});
                    break;
                case 3:
                    PUSH(&own, next, (Tri){{v[0], h[0], h[2]}});
                    PUSH(&own, next, (Tri){{h[0], v[1], h[1]}});
                    PUSH(&own, next, (Tri){{h[2], h[1], v[2]}});
                    PUSH(&own, next, (Tri){{h[0], h[1], h[2]}});
                    break;
                default: PUSH(&own, next, (Tri){{v[0], v[1], v[2]}});
            }
        }
        SIZED(mem, *tris, next.n);
        copy(tris->p, next.p, next.n * sizeof *next.p);
        mem_close(&own);
    }
}

/// Of one side of a sheet both, and the edge where it tore.
static Mesh sheet(Mem *mem, Mem *own, V3s points, Tris tris, float thick) {
    Mesh one = mesh_of_tris(own, points, tris);
    thick = mostf(thick, 1e-5f);
    V3s up = solid_normals(own, &one);
    uint32_t many = (uint32_t)points.n;
    size_t n = tris.n;
    for (size_t i = 0; i < many; i++) { V3 p = sub(one.at.p[i], mul(AT(up, i), thick)); PUSH(own, points, p); }
    Longs room = {0};
    Edges rim = {0};
    solid_rims(own, tris.p, n, &room, &rim);
    for (size_t t = 0; t < n; t++) { Tri x = tris.p[t]; PUSH(own, tris, (Tri){{x.v[0] + many, x.v[2] + many, x.v[1] + many}}); }
    for (size_t i = 0; i < rim.n; i++) {
        uint32_t a = rim.p[i].v[0], b = rim.p[i].v[1];
        PUSH(own, tris, (Tri){{b, a, a + many}});
        PUSH(own, tris, (Tri){{b, a + many, b + many}});
    }
    return mesh_of_tris(mem, points, tris);
}

/// A piece that flew, about its own middle: bent and crumpled as what was torn off and struck the ground.
static Why flown(Mem *mem, Mem *own, V3s at_, Tris all, const Torn *a, V3 lo, V3 size, Mesh *out) {
    V2 mid = {{lo.c[0] + size.c[0] / 2.f, lo.c[1] + size.c[1] / 2.f}};
    float wide_ = mostf(size.c[0], size.c[1]) / 2.f;
    uint32_t seed = a->seed ^ a->piece * 7919;
#define U(k) share_of(mixed(seed ^ (k) * 0x9e3779b9u))
    // Where on its side a scrap was, how far round it goes and how high.
    float at = TAU32 * U(1u), round_ = TAU32 * (0.055f + 0.06f * U(2u)), low = 0.12f + 0.35f * U(3u), high = 0.20f + 0.22f * U(4u);
    bool lid = a->piece == 1;
    Ids made = {0};
    V3s points = {0};
    Tris tris = {0};
    SIZED(own, made, at_.n);
    FILL(made, UINT32_MAX);
    for (size_t f = 0; f < all.n; f++) {
        V3 p[3];
        for (int k = 0; k < 3; k++) p[k] = AT(at_, all.p[f].v[k]);
        V3 c = mul(add(add(p[0], p[1]), p[2]), 1.f / 3.f), way = cross(sub(p[1], p[0]), sub(p[2], p[0]));
        float up = (c.c[2] - lo.c[2]) / size.c[2], far = hypotf(c.c[0] - mid.c[0], c.c[1] - mid.c[1]);
        bool flat = way.c[2] > 0.7f * len(way), keep;
        if (lid) keep = up > 0.8f && flat && far < wide_ * 0.97f;
        else {
            float off = rest_of(atan2f(c.c[1] - mid.c[1], c.c[0] - mid.c[0]) - at + TAU32 * 1.5f, TAU32) - TAU32 / 2.f, ragged = wave(up * 9.f, seed ^ 3) - 0.5f;
            keep = !flat && far > wide_ * 0.8f && fabsf(off) < round_ * (0.8f + 0.7f * ragged) && fabsf((up - low) / high - 0.5f) < 0.42f + 0.25f * (wave(off / round_ * 3.f + 5.f, seed ^ 9) - 0.5f);
        }
        if (!keep) continue;
        Tri t;
        for (int k = 0; k < 3; k++) {
            uint32_t *m = &AT(made, all.p[f].v[k]);
            if (*m == UINT32_MAX) { *m = (uint32_t)points.n; PUSH(own, points, p[k]); }
            t.v[k] = *m;
        }
        PUSH(own, tris, t);
    }
    if (!tris.n) return solid_why(mem, "burst() found nothing of piece %u on it", a->piece);
    V3 from = points.p[0], to = from;
    for (size_t i = 1; i < points.n; i++) { from = lower(from, points.p[i]); to = upper(to, points.p[i]); }
    V3 c = mul(add(from, to), 0.5f);
    float bend = (lid ? 0.9f : 1.6f) * (0.6f + 0.8f * U(5u)) / wide_, s = sinf(TAU32 * U(6u)), k = cosf(TAU32 * U(6u));
#undef U
    for (size_t i = 0; i < points.n; i++) {
        V3 q = sub(points.p[i], c);
        // Creased in slow folds, then rolled up a little about a line through it.
        float fold = wide_ * 0.13f * ((wave(q.c[0] / wide_ * 3.f + 7.f, seed ^ 21) - 0.5f) + (wave(q.c[1] / wide_ * 3.4f + 9.f, seed ^ 22) - 0.5f) + 0.6f * (wave((q.c[0] + q.c[2]) / wide_ * 6.f + 11.f, seed ^ 23) - 0.5f));
        if (lid) {
            float x = q.c[0] * k + q.c[1] * s, y = q.c[1] * k - q.c[0] * s, bs = sinf(x * bend), bc = cosf(x * bend);
            q = v3(bs / bend, y, (1.f - bc) / bend + fold);
        } else {
            float bs = sinf(q.c[2] * bend), bc = cosf(q.c[2] * bend), lift = (1.f - bc) / bend + fold;
            q = v3(q.c[0] + cosf(at) * lift, q.c[1] + sinf(at) * lift, bs / bend);
        }
        points.p[i] = q;
    }
    *out = sheet(mem, own, points, tris, wide_ * 0.012f);
    return NULL;
}

typedef struct { float at, low; } Tear;             // where it is at its foot, and how low that is
LIST(Tear, Tears);
typedef struct { Tears tear; V2 mid; V3 lo; float tall; uint32_t seed; } Torn_up;
/// Where a tear is at a height: it goes up in zigzags.
static float tear_at(const Torn_up *t, size_t i, float z) {
    return AT(t->tear, i).at + TAU32 / (float)t->tear.n * 0.42f * (wave((z - t->lo.c[2]) / t->tall * 7.f, t->seed ^ ((uint32_t)i * 77 + 5)) - 0.5f);
}
static float turn_of(const Torn_up *t, V3 p) { return rest_of(atan2f(p.c[1] - t->mid.c[1], p.c[0] - t->mid.c[0]), TAU32); }

static Why burst(Mem *mem, Mem *own, const Mesh *thing, const Torn *a, unsigned threads, Mesh *out) {
    Box3 box;
    if (!mesh_box(thing, &box)) return "nothing to burst";
    V3 lo = box.lo, hi = box.hi, size = sub(hi, lo);
    float tall = size.c[2];
    if (tall < 1e-6f || leastf(size.c[0], size.c[1]) < 1e-6f) return "burst() is for what is closed and stands in z, such as a drum";
    // The square of so long an edge is no number any more, and it would be split without end. (The Rust does.)
    if (!(mostf(mostf(size.c[0], size.c[1]), tall) < 1e18f)) return "burst() is for something of a size there is";
    V3s at = {0}, points = {0};
    Tris all = {0}, tris = {0};
    finer(own, thing, mostf(mostf(size.c[0], size.c[1]), tall) / 34.f, threads, &at, &all);
    if (a->piece) return flown(mem, own, at, all, a, lo, size, out);
    Torn_up t = {.mid = {{(lo.c[0] + hi.c[0]) / 2.f, (lo.c[1] + hi.c[1]) / 2.f}}, .lo = lo, .tall = tall, .seed = a->seed};
    V2 mid = t.mid;
    float wide_ = mostf(size.c[0], size.c[1]) / 2.f;
    size_t n = a->petals > 2 ? a->petals : 2;
#define U(i, k) share_of(mixed((uint32_t)(i) ^ mixed(a->seed ^ (k) * 0x9e3779b9u)))
    SIZED(own, t.tear, n);
    for (size_t i = 0; i < n; i++) t.tear.p[i] = (Tear){((float)i + 0.55f * U(i, 1u)) / (float)n * TAU32, lo.c[2] + tall * leastf((float)a->start + 0.22f * U(i, 2u), 0.9f)};
    Ids home = {0};
    Seen made;
    seen_open(&made, own, at.n);
    for (size_t f = 0; f < all.n; f++) {
        V3 p[3];
        for (int k = 0; k < 3; k++) p[k] = AT(at, all.p[f].v[k]);
        V3 c = mul(add(add(p[0], p[1]), p[2]), 1.f / 3.f), way = cross(sub(p[1], p[0]), sub(p[2], p[0]));
        float up = (c.c[2] - lo.c[2]) / tall, turn = turn_of(&t, c);
        bool flat = fabsf(way.c[2]) > 0.7f * sqrtf(way.c[0] * way.c[0] + way.c[1] * way.c[1] + way.c[2] * way.c[2]);
        // Its lid has flown off, and bites out of its rim with it.
        if ((up > 0.8f && flat && hypotf(c.c[0] - mid.c[0], c.c[1] - mid.c[1]) < wide_ * 0.93f) || up > 0.72f + 0.5f * wave(turn / TAU32 * 19.f, a->seed ^ 0x51)) continue;
        size_t own_ = n - 1;
        for (size_t i = n; i-- > 0;) if (turn >= tear_at(&t, i, c.c[2])) { own_ = i; break; }
        Tri x;
        for (int k = 0; k < 3; k++) {
            // The foot of the tear a place is nearest to.
            float my = turn_of(&t, p[k]), near = 0.f;
            size_t foot = 0;
            for (size_t i = 0; i < n; i++) {
                float d = fmodf(fabsf(my - tear_at(&t, i, p[k].c[2])), TAU32);
                d = leastf(d, TAU32 - d);
                if (!i || rank(d) < rank(near)) { near = d; foot = i; }
            }
            uint32_t key = p[k].c[2] > t.tear.p[foot].low ? (uint32_t)own_ : UINT32_MAX, *m = solid_seen(&made, two(all.p[f].v[k], key));
            if (*m == UINT32_MAX) { *m = (uint32_t)points.n; PUSH(own, points, p[k]); PUSH(own, home, key); }
            x.v[k] = *m;
        }
        PUSH(own, tris, x);
    }
    if (!tris.n) return "burst() left nothing of it";
    // It tore in long bends, and not in steps from one face to the next.
    Longs room = {0};
    Edges rim = {0};
    solid_rims(own, tris.p, tris.n, &room, &rim);
    typedef struct { V3 s; float n; } Sum;
    LIST(Sum, Sums);
    Sums sum = {0};
    SIZED(own, sum, points.n);
    for (int k = 0; k < 3; k++) {
        memset(sum.p, 0, sum.n * sizeof *sum.p);
        for (size_t i = 0; i < rim.n; i++) for (int e = 0; e < 2; e++) {
            Sum *s = &AT(sum, rim.p[i].v[e]);
            s->s = add(s->s, AT(points, rim.p[i].v[1 - e]));
            s->n += 1.f;
        }
        for (size_t i = 0; i < points.n; i++) if (sum.p[i].n > 0.f) points.p[i] = add(mul(points.p[i], 0.5f), mul(sum.p[i].s, 0.5f / sum.p[i].n));
    }
    float open = turned_deg((float)a->open);
    for (size_t v = 0; v < points.n; v++) {
        V3 *p = &points.p[v];
        float up = withinf((p->c[2] - lo.c[2]) / tall, 0.f, 1.f);
        // What did not tear is blown out and dented.
        float swell = 0.13f * mostf(sinf(up * PI32), 0.f) * wave(turn_of(&t, *p) / TAU32 * 6.f + up * 2.f, a->seed ^ 0x77);
        for (int k = 0; k < 2; k++) p->c[k] = mid.c[k] + (p->c[k] - mid.c[k]) * (1.f + swell);
        if (home.p[v] == UINT32_MAX) continue;
        size_t i = home.p[v], j = (i + 1) % n;
        float hinge = mostf(AT(t.tear, i).low, AT(t.tear, j).low), on = p->c[2] - hinge;
        if (on <= 0.f) continue;
        float from = tear_at(&t, i, hinge), far = rest_of(tear_at(&t, j, hinge) - from, TAU32), s = sinf(from + far / 2.f), c = cosf(from + far / 2.f);
        // Round an arc, each strip by its own.
        float bent = open * (0.45f + 0.85f * U(i, 3u)) / mostf(hi.c[2] - hinge, 1e-4f), gs = sinf(bent * on), gc = cosf(bent * on);
        float x = p->c[0] - mid.c[0], y = p->c[1] - mid.c[1], over = x * c + y * s - wide_, side = -x * s + y * c;
        float crease = wide_ * 0.16f * (wave(on / tall * 6.f + side / wide_ * 2.5f, a->seed ^ ((uint32_t)i + 900)) - 0.5f) * leastf(on / tall * 3.f, 1.f);
        float r = wide_ + over * gc + (1.f - gc) / bent + crease * gc;
        side = side * (1.f - 0.25f * on / tall);
        *p = v3(mid.c[0] + r * c - side * s, mid.c[1] + r * s + side * c, hinge + gs / bent - (over + crease) * gs);
    }
#undef U
    *out = sheet(mem, own, points, tris, wide_ * 0.012f);
    return NULL;
}
Why solid_burst(Mem *mem, const Mesh *m, const Torn *how, unsigned threads, Mesh *out) {
    Mem own;
    mem_open(&own);
    Why bad = burst(mem, &own, m, how, threads, out);
    mem_close(&own);
    return bad;
}

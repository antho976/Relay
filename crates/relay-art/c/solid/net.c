// A body's skin as points and triangles fine enough to sculpt: split until no edge is longer than asked, moved along its normals with
// no fold left in it, thinned again for the game. src/sculpt/net.rs.
#include <float.h>
#include "other/meshopt.h"
#include "solid/in.h"

enum { GRAIN = 4096 };
static const uint32_t NONE = UINT32_MAX;

static uint32_t root(Ids o, uint32_t x) {
    while (AT(o, x) != x) { AT(o, x) = AT(o, AT(o, x)); x = AT(o, x); }
    return x;
}
/// Joined to the lower of the two.
static void join(Ids o, uint32_t a, uint32_t b) {
    a = root(o, a);
    b = root(o, b);
    AT(o, a > b ? a : b) = a < b ? a : b;
}
static Ids each_own(Mem *mem, size_t n) { Ids o = {0}; SIZED(mem, o, n); for (size_t i = 0; i < n; i++) o.p[i] = (uint32_t)i; return o; }
/// The points of the triangles that hang together, joined.
static Ids tied(Mem *mem, const Net *n) {
    Ids own = each_own(mem, n->p.n);
    for (size_t f = 0; f < n->tris.n; f++) for (int k = 1; k < 3; k++) join(own, n->tris.p[f].v[0], n->tris.p[f].v[k]);
    return own;
}
static uint32_t corner(const Net *n, uint32_t c) { return AT(n->tris, c / 3).v[c % 3]; }
static uint32_t after(uint32_t c) { return c / 3 * 3 + (c + 1) % 3; }
static V3 point(const Net *n, uint32_t v) { return AT(n->p, v); }
static V3 raw(const Net *n, Tri t) { V3 a = point(n, t.v[0]); return mul(cross(sub(point(n, t.v[1]), a), sub(point(n, t.v[2]), a)), 0.5f); }

// ---- edges: each once with its corners, both sides of it next to each other
typedef struct { const Net *n; Keyeds all; } Edging;
static void name_edges(void *of, size_t from, size_t to) {
    Edging *w = of;
    for (size_t c = from; c < to; c++) {
        uint32_t a = corner(w->n, (uint32_t)c), b = corner(w->n, after((uint32_t)c));
        AT(w->all, c) = (Keyed){two(a < b ? a : b, a > b ? a : b), (uint32_t)c};
    }
}
static Keyeds edges(Mem *mem, const Net *n, unsigned threads) {
    if (n->tris.n >= UINT32_MAX / 3) give_up("more triangles than a net can hold");
    Edging w = {.n = n};
    Keyeds spare = {0};
    SIZED(mem, w.all, n->tris.n * 3);
    share(w.all.n, GRAIN, threads, name_edges, &w);
    sort_keyed(mem, &w.all, &spare, threads);
    return w.all;
}
static size_t same_edge(Keyeds e, size_t i) { size_t j = i; while (j < e.n && e.p[j].key == AT(e, i).key) j++; return j; }

/// A triangle with a point on some of its edges cut into those it comes to; how many.
static int halved(V3s p, Tri t, const uint32_t m[3], Tri out[4]) {
    int many = (m[0] != NONE) + (m[1] != NONE) + (m[2] != NONE), k = 0;
    if (many == 0) { out[0] = t; return 1; }
    if (many == 3) {
        out[0] = (Tri){{t.v[0], m[0], m[2]}};
        out[1] = (Tri){{m[0], t.v[1], m[1]}};
        out[2] = (Tri){{m[2], m[1], t.v[2]}};
        out[3] = (Tri){{m[0], m[1], m[2]}};
        return 4;
    }
    while ((m[k] != NONE) != (many == 1)) k++;              // the one edge that is halved, or the one that is not
    if (many == 2) k = (k + 2) % 3;                         // the corner both halved edges meet at
    uint32_t a = t.v[k], b = t.v[(k + 1) % 3], c = t.v[(k + 2) % 3];
    if (many == 1) { out[0] = (Tri){{a, m[k], c}}; out[1] = (Tri){{m[k], b, c}}; return 2; }
    uint32_t ab = m[k], ca = m[(k + 2) % 3];
    out[0] = (Tri){{a, ab, ca}};
    // The strip left, cut the short way.
    if (len(sub(AT(p, ab), AT(p, c))) <= len(sub(AT(p, b), AT(p, ca)))) { out[1] = (Tri){{ab, b, c}}; out[2] = (Tri){{ab, c, ca}}; }
    else { out[1] = (Tri){{ab, b, ca}}; out[2] = (Tri){{b, c, ca}}; }
    return 3;
}
/// Every triangle cut at the points `mid` has for its three edges.
static void cut_at(Mem *mem, Net *n, Ids mid) {
    Tris all = {0};
    SIZED(mem, all, n->tris.n * 2);
    all.n = 0;
    for (size_t f = 0; f < n->tris.n; f++) {
        Tri out[4];
        uint32_t m[3] = {AT(mid, f * 3), AT(mid, f * 3 + 1), AT(mid, f * 3 + 2)};
        int many = halved(n->p, n->tris.p[f], m, out);
        for (int k = 0; k < many; k++) PUSH(mem, all, out[k]);
    }
    n->tris = all;
}

// ---- made of a mesh, and what it is
static const char *called(Mem *mem, const char *name) {
    size_t cap = 0, n = strlen(name) + 1;
    char *o = mem_grow(mem, NULL, &cap, n, 1);
    memcpy(o, name, n);
    return o;
}
static Floats copied(Mem *mem, Floats v) { Floats o = {0}; SIZED(mem, o, v.n); copy(o.p, v.p, v.n * sizeof *v.p); return o; }
Net net_bare(Mem *mem, const Mesh *m) {
    Net n = {0};
    if (m->corners.n % 3 || m->corners.n / 3 != faces_of(m)) give_up("a net of a mesh that is not all triangles");
    SIZED(mem, n.p, m->at.n);
    copy(n.p.p, m->at.p, m->at.n * sizeof *n.p.p);
    SIZED(mem, n.tris, m->corners.n / 3);
    for (size_t f = 0; f < n.tris.n; f++) n.tris.p[f] = tri_at(m, f);
    return n;
}
NetMarks net_marks_of(Mem *mem, const Mesh *m) {
    NetMarks o = {0};
    for (size_t l = 0; l < m->layers.n; l++) {
        const Layer *y = &AT(m->layers, l);
        if (y->data.kind != OF_F32 || y->by != BY_POINT || strncmp(y->name, MARK, sizeof MARK - 1)) continue;
        NetMark k = {called(mem, y->name + sizeof MARK - 1), copied(mem, y->data.f32)};
        PUSH(mem, o, k);
    }
    return o;
}
Net net_of(Mem *mem, const Mesh *m, unsigned threads) {
    Mem own;
    mem_open(&own);
    Mesh w = mesh_weld(&own, m, 1e-6f, threads), t = mesh_triangulate(&own, &w);
    Net n = net_bare(mem, &t);
    n.marks = net_marks_of(mem, &t);
    mem_close(&own);
    return n;
}

bool net_closed(const Net *n, unsigned threads, V3 *where) {
    Mem own;
    mem_open(&own);
    Keyeds e = edges(&own, n, threads);
    bool closed = true;
    for (size_t i = 0, j; i < e.n && closed; i = j) {
        j = same_edge(e, i);
        // As many one way as the other: two parts that share an edge are closed too.
        size_t one = 0;
        for (size_t k = i; k < j; k++) one += corner(n, e.p[k].v) == corner(n, e.p[i].v);
        if (one * 2 != j - i) { *where = AT(n->p, e.p[i].key >> 32); closed = false; }
    }
    mem_close(&own);
    return closed;
}
Box3 net_box(const Net *n) {
    Box3 b = {v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)};
    for (size_t i = 0; i < n->p.n; i++) { b.lo = lower(b.lo, n->p.p[i]); b.hi = upper(b.hi, n->p.p[i]); }
    return b;
}
// The Rust adds these up in doubles on many threads, in whatever pieces they take; here it is one after another, always the same.
float net_area(const Net *n, unsigned threads) {
    (void)threads;
    double s = 0.;
    for (size_t f = 0; f < n->tris.n; f++) s += (double)len(raw(n, n->tris.p[f]));
    return (float)s;
}
float net_volume(const Net *n, unsigned threads) {
    (void)threads;
    V3 o = n->p.n ? n->p.p[0] : v3(0.f, 0.f, 0.f);
    double s = 0.;
    for (size_t f = 0; f < n->tris.n; f++) { Tri t = n->tris.p[f]; s += (double)(dot(raw(n, t), sub(point(n, t.v[0]), o)) / 3.f); }
    return (float)s;
}

Around net_round(Mem *mem, const Net *n) {
    Around o = {0};
    o.start = zeroes_u32(mem, n->p.n + 1);
    size_t all = n->tris.n * 3;
    for (uint32_t c = 0; c < all; c++) AT(o.start, corner(n, c) + 1)++;
    for (size_t i = 1; i < o.start.n; i++) o.start.p[i] += o.start.p[i - 1];
    Mem own;
    mem_open(&own);
    Ids at = {0};
    SIZED(&own, at, o.start.n);
    copy(at.p, o.start.p, at.n * sizeof *at.p);
    SIZED(mem, o.corners, all);
    for (uint32_t c = 0; c < all; c++) AT(o.corners, AT(at, corner(n, c))++) = c;
    mem_close(&own);
    return o;
}

/// Points worked out one by one, from what the net was before.
typedef struct { const Net *n; const Around *a; V3s normals, to; const Floats *h; float by; } Moving3;
static void ways(void *of, size_t from, size_t to) {
    Moving3 *w = of;
    for (size_t v = from; v < to; v++) {
        V3 s = v3(0.f, 0.f, 0.f);
        for (uint32_t i = AT(w->a->start, v); i < AT(w->a->start, v + 1); i++) {
            uint32_t c = AT(w->a->corners, i), d = after(c);
            V3 a = point(w->n, corner(w->n, c)), e = sub(point(w->n, corner(w->n, d)), a), f = sub(point(w->n, corner(w->n, after(d))), a), n = cross(e, f);
            float l = len(n);
            if (!(l < 1e-20f)) s = add(s, mul(n, atan2f(l, dot(e, f)) / l));
        }
        AT(w->to, v) = unit(s);
    }
}
V3s net_normals(Mem *mem, const Net *n, const Around *a, unsigned threads) {
    Moving3 w = {.n = n, .a = a};
    SIZED(mem, w.to, n->p.n);
    share(n->p.n, GRAIN, threads, ways, &w);
    return w.to;
}

Sharps net_sharp(Mem *mem, const Net *n, float degrees, unsigned threads) {
    float least_ = cosf(turned_deg(degrees));
    Sharps o = {0};
    Mem own;
    mem_open(&own);
    Keyeds e = edges(&own, n, threads);
    for (size_t i = 0; i + 1 < e.n; i++) {
        Keyed a = e.p[i], b = e.p[i + 1];
        if (a.key != b.key) continue;
        V3 f = unit(raw(n, AT(n->tris, a.v / 3))), g = unit(raw(n, AT(n->tris, b.v / 3)));
        if (dot(f, g) > least_ || (f.c[0] == 0.f && f.c[1] == 0.f && f.c[2] == 0.f) || (g.c[0] == 0.f && g.c[1] == 0.f && g.c[2] == 0.f)) continue;
        // The other face falls away from this one.
        Sharp s = {{AT(n->p, a.key >> 32), AT(n->p, a.key & 0xffffffffu)}, {f, g}};
        if (dot(sub(point(n, corner(n, after(after(b.v)))), s.ends[0]), f) < 0.f) PUSH(mem, o, s);
    }
    mem_close(&own);
    return o;
}

// ---- split
static float across_from(V3 a, V3 b, V3 o) { V3 u = sub(a, o), v = sub(b, o); return atan2f(len(cross(u, v)), dot(u, v)); }
/// Two faces of one plane share the better of their two diagonals, so that long thin ones do not come to ever thinner.
static void turned_over(Net *n, unsigned threads) {
    for (int again = 0; again < 6; again++) {
        Mem own;
        mem_open(&own);
        Keyeds e = edges(&own, n, threads);
        Flags busy = flags(&own, n->tris.n);
        bool any = false;
        for (size_t i = 0; i + 1 < e.n; i++) {
            if (e.p[i].key != e.p[i + 1].key) continue;
            uint32_t c = e.p[i].v, d = e.p[i + 1].v, f = c / 3, g = d / 3;
            if (AT(busy, f) || AT(busy, g)) continue;
            uint32_t a = corner(n, c), b = corner(n, after(c)), x = corner(n, after(after(c))), y = corner(n, after(after(d)));
            if (corner(n, d) != b || x == y) continue;
            V3 pa = point(n, a), pb = point(n, b), was = raw(n, AT(n->tris, f));
            // The angles across from the edge: together over half a turn, the other way is better.
            if (across_from(pa, pb, point(n, x)) + across_from(pa, pb, point(n, y)) < PI32 + 0.02f || dot(unit(was), unit(raw(n, AT(n->tris, g)))) < 0.99995f) continue;
            Tri p = {{a, y, x}}, q = {{y, b, x}};
            if (dot(raw(n, p), was) <= 0.f || dot(raw(n, q), was) <= 0.f) continue;
            AT(n->tris, f) = p;
            AT(n->tris, g) = q;
            AT(busy, f) = 1;
            AT(busy, g) = 1;
            any = true;
        }
        mem_close(&own);
        if (!any) return;
    }
}
static float longest(const Net *n, uint32_t f) {
    Tri t = AT(n->tris, f);
    V3 p[3] = {point(n, t.v[0]), point(n, t.v[1]), point(n, t.v[2])};
    float l = 0.f;
    for (int k = 0; k < 3; k++) l = mostf(l, len(sub(p[k], p[(k + 1) % 3])));
    return l;
}
void net_split(Mem *mem, Net *n, float edge, unsigned threads) {
    enum { FEW = 250000 };
    for (;;) {
        Mem own;
        mem_open(&own);
        Keyeds e = edges(&own, n, threads);
        Ids mid = {0};
        SIZED(&own, mid, n->tris.n * 3);
        FILL(mid, NONE);
        size_t had = n->p.n;
        // Lines within a flat side are cut after the lines round it: a long side's diagonal halved again and again would come to a
        // crowd of faces ever thinner.
        bool first = n->tris.n < FEW;
        Flags later = flags(&own, first ? n->tris.n * 3 : 0), rim = flags(&own, first ? n->tris.n : 0);
        if (first) {
            V3s way = {0};
            SIZED(&own, way, n->tris.n);
            for (size_t f = 0; f < way.n; f++) way.p[f] = unit(raw(n, n->tris.p[f]));
            for (size_t i = 0, j; i < e.n; i = j) {
                j = same_edge(e, i);
                float l = len(sub(AT(n->p, e.p[i].key >> 32), AT(n->p, e.p[i].key & 0xffffffffu)));
                bool flat = j - i == 2 && dot(AT(way, e.p[i].v / 3), AT(way, e.p[i + 1].v / 3)) > 0.99995f;
                for (size_t k = i; k < j; k++) {
                    uint32_t c = e.p[k].v;
                    AT(later, c) = flat;
                    if (!flat && l > edge && l > 0.5f * longest(n, c / 3)) AT(rim, c / 3) = 1;
                }
            }
        }
        for (size_t i = 0, j; i < e.n; i = j) {
            j = same_edge(e, i);
            uint32_t a = (uint32_t)(e.p[i].key >> 32), b = (uint32_t)e.p[i].key;
            float l = len(sub(point(n, a), point(n, b)));
            if (!(l > edge)) continue;
            // A long thin face is cut across before it is cut along, or it would come to a crowd of thin ones.
            bool cut = false, wait = false;
            for (size_t k = i; k < j; k++) {
                uint32_t c = e.p[k].v;
                bool outer = first && AT(rim, c / 3);
                cut = cut || l > 0.8f * longest(n, c / 3) || (outer && !AT(later, c));
                wait = wait || (outer && AT(later, c));
            }
            if (!cut || wait) continue;
            uint32_t fresh = (uint32_t)n->p.n;
            if (n->p.n >= UINT32_MAX - 1) give_up("more points than a net can hold");
            V3 half = lerp(point(n, a), point(n, b), 0.5f);
            PUSH(mem, n->p, half);
            for (size_t m = 0; m < n->marks.n; m++) { Floats *v = &n->marks.p[m].v; float x = (AT(*v, a) + AT(*v, b)) / 2.f; PUSH(mem, *v, x); }
            for (size_t k = i; k < j; k++) AT(mid, e.p[k].v) = fresh;
        }
        bool done = n->p.n == had;
        if (!done) {
            cut_at(mem, n, mid);
            if (n->tris.n < FEW) turned_over(n, threads);
        }
        mem_close(&own);
        if (done) return;
    }
}

// ---- marks
Floats *net_mark(const Net *n, const char *name) {
    for (size_t k = 0; k < n->marks.n; k++) if (!strcmp(n->marks.p[k].name, name)) return &n->marks.p[k].v;
    return NULL;
}
void net_write(Mem *mem, Net *n, const char *name, Floats v, bool over) {
    Floats *was = net_mark(n, name);
    if (!was) { NetMark k = {called(mem, name), copied(mem, v)}; PUSH(mem, n->marks, k); return; }
    if (over) { *was = copied(mem, v); return; }
    for (size_t i = 0; i < was->n && i < v.n; i++) was->p[i] = mostf(was->p[i], v.p[i]);
}

// ---- moved
bool net_steep(const Net *n, Floats h) {
    size_t many = 0;
    for (size_t f = 0; f < n->tris.n; f++) {
        Tri t = n->tris.p[f];
        bool steep = false;
        for (int k = 0; k < 3 && !steep; k++) { uint32_t a = t.v[k], b = t.v[(k + 1) % 3]; steep = fabsf(AT(h, a) - AT(h, b)) > 0.8f * len(sub(point(n, a), point(n, b))); }
        many += steep;
    }
    return many * 400 > n->tris.n;
}

typedef struct { const Net *n; V3s normals; Floats h; const Wide *tree; float deepest; } Holding;
static void hold(void *of, size_t from, size_t to) {
    Holding *w = of;
    for (size_t v = from; v < to; v++) {
        float h = AT(w->h, v);
        if (!(h < -0.1f * w->deepest)) continue;
        V3 way = mul(AT(w->normals, v), -1.f);
        Hit hit;
        if (wide_ray(w->tree, add(AT(w->n->p, v), mul(way, w->deepest * 1e-3f + 1e-6f)), way, -h * 2.6f, &hit)) AT(w->h, v) = mostf(h, -0.4f * hit.t);
    }
}
void net_held(const Net *n, V3s normals, Floats h, unsigned threads) {
    float low = 0.f;
    for (size_t i = 0; i < h.n; i++) low = leastf(low, h.p[i]);
    float deepest = -low;
    // Twice its room over its skin: how thick a body's walls are.
    if (!(deepest > 0.3f * (2.f * net_volume(n, threads) / mostf(net_area(n, threads), 1e-12f)))) return;
    Mem own;
    mem_open(&own);
    Tri3s t = {0};
    SIZED(&own, t, n->tris.n);
    for (size_t f = 0; f < t.n; f++) for (int k = 0; k < 3; k++) t.p[f].p[k] = point(n, n->tris.p[f].v[k]);
    Bvh b = bvh_new(&own, t, threads);
    Wide tree = bvh_wide(&own, &b, threads);
    Holding w = {n, normals, h, &tree, deepest};
    share(h.n, 1024, threads, hold, &w);
    mem_close(&own);
}

static V3 moved(const Net *n, V3s normals, const Floats *h, uint32_t v) { return add(point(n, v), mul(AT(normals, v), AT(*h, v))); }
typedef struct { const Net *n; V3s normals; const Floats *h; Flags bad; } Folding;
static void folded(void *of, size_t from, size_t to) {
    Folding *w = of;
    for (size_t f = from; f < to; f++) {
        Tri t = AT(w->n->tris, f);
        V3 a = moved(w->n, w->normals, w->h, t.v[0]), b = moved(w->n, w->normals, w->h, t.v[1]), c = moved(w->n, w->normals, w->h, t.v[2]);
        V3 n = cross(sub(b, a), sub(c, a)), was = raw(w->n, t);
        AT(w->bad, f) = dot(n, was) < 0.05f * len(n) * len(was);
    }
}
static void move_all(void *of, size_t from, size_t to) { Moving3 *w = of; for (size_t v = from; v < to; v++) AT(w->to, v) = moved(w->n, w->normals, w->h, (uint32_t)v); }
/// Moves every point by `h` along the way it faces, never through the other side of a thin wall; where that would turn a face over
/// the points about it go as far as their neighbours do.
void net_push(Mem *mem, Net *n, V3s normals, const Around *a, Floats from, unsigned threads) {
    if (from.n != n->p.n || normals.n != n->p.n) give_up("a net pushed by other than one number a point");
    Mem own;
    mem_open(&own);
    Floats h = copied(&own, from), eased = {0};
    net_held(n, normals, h, threads);
    Folding w = {.n = n, .normals = normals, .h = &h, .bad = flags(&own, n->tris.n)};
    Flags touched = flags(&own, n->p.n);
    Ids bad = {0};
    for (int turn = 0; turn < 12; turn++) {
        share(n->tris.n, GRAIN, threads, folded, &w);
        bad.n = 0;
        eased.n = 0;
        for (size_t f = 0; f < n->tris.n; f++) if (w.bad.p[f]) for (int k = 0; k < 3; k++) { uint32_t v = n->tris.p[f].v[k]; if (!AT(touched, v)) { AT(touched, v) = 1; PUSH(&own, bad, v); } }
        if (!bad.n) break;
        for (size_t i = 0; i < bad.n; i++) {
            uint32_t v = bad.p[i];
            float many = 0.f, s = 0.f;
            AT(touched, v) = 0;
            for (uint32_t k = AT(a->start, v); k < AT(a->start, v + 1); k++) {
                uint32_t c = after(AT(a->corners, k));
                many += 1.f; s += AT(h, corner(n, c));
                many += 1.f; s += AT(h, corner(n, after(c)));
            }
            float x = turn > 8 ? AT(h, v) * 0.3f : s / mostf(many, 1.f);        // at last not at all
            PUSH(&own, eased, x);
        }
        for (size_t i = 0; i < bad.n; i++) AT(h, bad.p[i]) = eased.p[i];
    }
    Moving3 go = {.n = n, .normals = normals, .h = &h};
    SIZED(&own, go.to, n->p.n);
    share(n->p.n, GRAIN, threads, move_all, &go);
    copy(n->p.p, go.to.p, n->p.n * sizeof *n->p.p);
    (void)mem;
    mem_close(&own);
}

static void ease(void *of, size_t from, size_t to) {
    Moving3 *w = of;
    for (size_t v = from; v < to; v++) {
        V3 s = v3(0.f, 0.f, 0.f);
        float many = 0.f;
        for (uint32_t i = AT(w->a->start, v); i < AT(w->a->start, v + 1); i++) { s = add(s, point(w->n, corner(w->n, after(AT(w->a->corners, i))))); many += 1.f; }
        AT(w->to, v) = lerp(AT(w->n->p, v), mul(s, 1.f / mostf(many, 1.f)), w->by);
    }
}
/// Its small lumps gone, its large shape and size as they were: what an outline is drawn by.
void net_eased(Mem *mem, Net *n, size_t times, unsigned threads) {
    (void)mem;
    Mem own;
    mem_open(&own);
    Around a = net_round(&own, n);
    V3s was = {0}, to = {0};
    SIZED(&own, was, n->p.n);
    copy(was.p, n->p.p, n->p.n * sizeof *was.p);
    SIZED(&own, to, n->p.n);
    // Never farther than two of its own steps: a thin tip would draw in.
    float step = sqrtf(net_area(n, threads) / (float)(n->tris.n ? n->tris.n : 1)) * 2.8f;
    for (size_t t = 0; t < times; t++) for (int back = 0; back < 2; back++) {
        Moving3 w = {.n = n, .a = &a, .to = to, .by = back ? -0.62f : 0.6f};
        share(n->p.n, GRAIN, threads, ease, &w);
        copy(n->p.p, to.p, to.n * sizeof *to.p);
    }
    for (size_t v = 0; v < n->p.n; v++) {
        V3 d = sub(n->p.p[v], was.p[v]);
        float l = len(d);
        if (l > step) n->p.p[v] = add(was.p[v], mul(d, step / l));
    }
    mem_close(&own);
}
/// Smoother where a mark says so.
void net_soften(Mem *mem, Net *n, const char *mark, size_t times, unsigned threads) {
    const Floats *much = net_mark(n, mark);
    if (!much) return;
    Mem own;
    mem_open(&own);
    Net soft = {.tris = n->tris};
    SIZED(&own, soft.p, n->p.n);
    copy(soft.p.p, n->p.p, n->p.n * sizeof *soft.p.p);
    net_eased(&own, &soft, times, threads);
    for (size_t v = 0; v < n->p.n && v < much->n; v++) n->p.p[v] = lerp(n->p.p[v], soft.p.p[v], much->p[v]);
    mem_close(&own);
    (void)mem;
}

// ---- pieces
size_t net_pieces(const Net *n) {
    Mem own;
    mem_open(&own);
    Ids o = tied(&own, n);
    Flags seen = flags(&own, n->p.n);
    size_t many = 0;
    for (size_t f = 0; f < n->tris.n; f++) { uint32_t r = root(o, n->tris.p[f].v[0]); many += !AT(seen, r); AT(seen, r) = 1; }
    mem_close(&own);
    return many;
}
/// Only the points a triangle has, in the order they are met.
static void compact(Mem *mem, Net *n) {
    Mem own;
    mem_open(&own);
    Ids to = {0}, from = {0};
    SIZED(&own, to, n->p.n);
    FILL(to, NONE);
    for (size_t f = 0; f < n->tris.n; f++) for (int k = 0; k < 3; k++) {
        uint32_t v = n->tris.p[f].v[k];
        if (AT(to, v) == NONE) { AT(to, v) = (uint32_t)from.n; PUSH(&own, from, v); }
        n->tris.p[f].v[k] = AT(to, v);
    }
    V3s p = {0};
    SIZED(mem, p, from.n);
    for (size_t i = 0; i < from.n; i++) p.p[i] = AT(n->p, from.p[i]);
    n->p = p;
    for (size_t m = 0; m < n->marks.n; m++) {
        Floats v = {0};
        SIZED(mem, v, from.n);
        for (size_t i = 0; i < from.n; i++) v.p[i] = AT(n->marks.p[m].v, from.p[i]);
        n->marks.p[m].v = v;
    }
    mem_close(&own);
}
static void without(Net *n, Flags gone) {
    size_t left = 0;
    for (size_t f = 0; f < n->tris.n; f++) if (!AT(gone, f)) n->tris.p[left++] = n->tris.p[f];
    n->tris.n = left;
}
void net_drop_crumbs(Mem *mem, Net *n, size_t least_) {
    Mem own;
    mem_open(&own);
    Ids o = tied(&own, n), count = zeroes_u32(&own, n->p.n);
    Flags gone = flags(&own, n->tris.n);
    bool any = false;
    for (size_t f = 0; f < n->tris.n; f++) AT(count, root(o, n->tris.p[f].v[0]))++;
    for (size_t f = 0; f < n->tris.n; f++) { gone.p[f] = AT(count, root(o, n->tris.p[f].v[0])) < least_; any = any || gone.p[f]; }
    if (any) { without(n, gone); compact(mem, n); }
    mem_close(&own);
}
void net_drop_hollows(Mem *mem, Net *n, float share_) {
    Mem own;
    mem_open(&own);
    Ids o = tied(&own, n), count = zeroes_u32(&own, n->p.n);
    Reals room = {0};
    SIZED(&own, room, n->p.n);
    FILL(room, 0.);
    V3 from = n->p.n ? n->p.p[0] : v3(0.f, 0.f, 0.f);
    for (size_t f = 0; f < n->tris.n; f++) {
        Tri t = n->tris.p[f];
        uint32_t r = root(o, t.v[0]);
        AT(count, r)++;
        AT(room, r) += (double)dot(sub(point(n, t.v[0]), from), cross(sub(point(n, t.v[1]), from), sub(point(n, t.v[2]), from)));
    }
    size_t most_ = place((double)((float)n->tris.n * share_));
    Flags gone = flags(&own, n->tris.n);
    bool any = false;
    for (size_t f = 0; f < n->tris.n; f++) { uint32_t r = root(o, n->tris.p[f].v[0]); gone.p[f] = AT(room, r) < 0. && AT(count, r) <= most_; any = any || gone.p[f]; }
    if (any) { without(n, gone); compact(mem, n); }
    mem_close(&own);
}

// ---- thinned for the game
static Tri in_order(Tri t) {
    uint32_t a = t.v[0], b = t.v[1], c = t.v[2], x;
    if (a > b) { x = a; a = b; b = x; }
    if (b > c) { x = b; b = c; c = x; }
    if (a > b) { x = a; a = b; b = x; }
    return (Tri){{a, b, c}};
}
/// Whether it goes round its points as their numbers rise.
static bool ahead(Tri t) {
    Tri k = in_order(t);
    for (int r = 0; r < 3; r++) if (t.v[r] == k.v[0] && t.v[(r + 1) % 3] == k.v[1] && t.v[(r + 2) % 3] == k.v[2]) return true;
    return false;
}
/// Two faces back to back on the same three points are nothing: what thinning folds up goes. Two that face one way are each a sheet's
/// own, and without them the sheets behind would meet turned over.
static void unfold(Net *n, unsigned threads) {
    for (;;) {
        Mem own;
        mem_open(&own);
        Keyeds all = {0}, spare = {0};
        for (size_t f = 0; f < n->tris.n; f++) PUSH(&own, all, (Keyed){in_order(n->tris.p[f]).v[2], (uint32_t)f});
        sort_keyed(&own, &all, &spare, threads);
        for (size_t i = 0; i < all.n; i++) { Tri k = in_order(AT(n->tris, all.p[i].v)); all.p[i].key = two(k.v[0], k.v[1]); }
        sort_keyed(&own, &all, &spare, threads);
        Flags gone = flags(&own, n->tris.n);
        Ids a = {0}, b = {0};
        bool any = false;
        for (size_t i = 0, j; i < all.n; i = j) {
            uint32_t last = in_order(AT(n->tris, all.p[i].v)).v[2];
            a.n = b.n = 0;
            for (j = i; j < all.n && all.p[j].key == all.p[i].key && in_order(AT(n->tris, all.p[j].v)).v[2] == last; j++) {
                uint32_t f = all.p[j].v;
                if (ahead(AT(n->tris, f))) PUSH(&own, a, f); else PUSH(&own, b, f);
            }
            for (size_t k = 0; k < a.n && k < b.n; k++) { AT(gone, a.p[k]) = 1; AT(gone, b.p[k]) = 1; any = true; }
        }
        if (any) without(n, gone);
        mem_close(&own);
        if (!any) return;
    }
}

/// The way a face goes off an edge that runs from `at` along `along`.
static V3 off(const Net *n, uint32_t c, V3 along) { V3 d = sub(point(n, corner(n, after(after(c)))), point(n, corner(n, c))); return unit(sub(d, mul(along, dot(d, along)))); }
static void side_by_side(Ids own, uint32_t c, uint32_t d) { join(own, c, after(d)); join(own, after(c), d); }
static V3 mean_way(const Net *n, const uint32_t *c, size_t many) {
    V3 s = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < many; i++) s = add(s, unit(raw(n, AT(n->tris, c[i] / 3))));
    return unit(s);
}
/// Where two sheets of the skin came to share an edge or a point, each gets its own, `by` apart. Whether there was any. `halves`: NULL, or where the points
/// go that faces are to be cut at, three each as `cut_at` has them, for who cuts them.
static bool part(Mem *mem, Net *n, float by, unsigned threads, Ids *halves) {
    Mem room;
    mem_open(&room);
    size_t had = n->p.n;
    Edges mids = {0};
    Keyeds e = edges(&room, n, threads);
    Ids own = each_own(&room, n->tris.n * 3), left = {0};
    for (size_t i = 0, j; i < e.n; i = j) {
        j = same_edge(e, i);
        if (j - i == 2) { side_by_side(own, e.p[i].v, e.p[i + 1].v); continue; }
        uint32_t way = corner(n, e.p[i].v);
        left.n = 0;
        for (size_t k = i; k < j; k++) if (corner(n, e.p[k].v) != way) PUSH(&room, left, e.p[k].v);
        for (size_t k = i; k < j && left.n; k++) {
            uint32_t c = e.p[k].v;
            if (corner(n, c) != way) continue;
            // The body between two faces: from one, round through the inside, to the first that comes back.
            V3 along = unit(sub(point(n, corner(n, after(c))), point(n, corner(n, c)))), x = off(n, c, along), y = mul(cross(along, x), -1.f);
            size_t best = 0;
            float least_ = 0.f;
            for (size_t q = 0; q < left.n; q++) {
                V3 w = off(n, left.p[q], along);
                float a = atan2f(dot(w, y), dot(w, x));
                if (a <= 0.f) a += TAU32;
                if (!q || rank(a) < rank(least_)) { least_ = a; best = q; }
            }
            uint32_t d = left.p[best];
            left.p[best] = left.p[--left.n];
            side_by_side(own, c, d);
            // Two faces that meet here and nowhere else need no more than a point of their own on the edge.
            if (left.n) PUSH(&room, mids, (Edge){{c, d}});
        }
    }
    Ids first = {0};
    Keyeds to = {0}, spare = {0};
    SIZED(&room, first, n->p.n);
    FILL(first, NONE);
    for (uint32_t c = 0; c < own.n; c++) {
        uint32_t f = root(own, c), v = corner(n, c);
        if (AT(first, v) == NONE) AT(first, v) = f;
        else if (AT(first, v) != f) PUSH(&room, to, (Keyed){two(v, f), c});
    }
    sort_keyed(&room, &to, &spare, threads);
    Ids some = {0};
    for (size_t i = 0, j; i < to.n; i = j) {
        some.n = 0;
        for (j = i; j < to.n && to.p[j].key == to.p[i].key; j++) PUSH(&room, some, to.p[j].v);
        uint32_t v = (uint32_t)(to.p[i].key >> 32), fresh = (uint32_t)n->p.n;
        V3 at = sub(point(n, v), mul(mean_way(n, some.p, some.n), by));
        PUSH(mem, n->p, at);
        for (size_t m = 0; m < n->marks.n; m++) { Floats *x = &n->marks.p[m].v; float was = AT(*x, v); PUSH(mem, *x, was); }
        for (size_t k = 0; k < some.n; k++) AT(n->tris, some.p[k] / 3).v[some.p[k] % 3] = fresh;
    }
    if (mids.n) {
        Ids mid = {0};
        SIZED(halves ? mem : &room, mid, n->tris.n * 3);
        FILL(mid, NONE);
        for (size_t i = 0; i < mids.n; i++) {
            Edge pair = mids.p[i];
            uint32_t a = corner(n, pair.v[0]), b = corner(n, after(pair.v[0])), fresh = (uint32_t)n->p.n;
            V3 at = sub(lerp(point(n, a), point(n, b), 0.5f), mul(mean_way(n, pair.v, 2), by));
            PUSH(mem, n->p, at);
            for (size_t m = 0; m < n->marks.n; m++) { Floats *x = &n->marks.p[m].v; float half = (AT(*x, a) + AT(*x, b)) / 2.f; PUSH(mem, *x, half); }
            for (int k = 0; k < 2; k++) AT(mid, pair.v[k]) = fresh;
        }
        if (halves) *halves = mid; else cut_at(mem, n, mid);
    }
    mem_close(&room);
    return n->p.n > had;
}

/// The triangles of a mesh on its places: points that lie in one are one, and what is no triangle then is left out. `from`: the face each was,
/// `first`: a point of the mesh at each place.
static Net placed(Mem *mem, const Mesh *m, Ids *from, Ids *first) {
    Net n = {0};
    Words there;
    Ids to = {0};
    words_open(&there, mem, 3, m->at.n);
    for (size_t i = 0; i < m->at.n; i++) {
        V3 p = m->at.p[i];
        uint32_t k = words_place(&there, (uint32_t[3]){bits(p.c[0] + 0.f), bits(p.c[1] + 0.f), bits(p.c[2] + 0.f)});
        if (k == n.p.n) { PUSH(mem, n.p, p); PUSH(mem, *first, (uint32_t)i); }
        PUSH(mem, to, k);
    }
    for (size_t f = 0; f < faces_of(m); f++) {
        Tri t = tri_at(m, f);
        for (int k = 0; k < 3; k++) t.v[k] = AT(to, t.v[k]);
        if (t.v[0] == t.v[1] || t.v[1] == t.v[2] || t.v[2] == t.v[0]) continue;
        PUSH(mem, n.tris, t);
        PUSH(mem, *from, (uint32_t)f);
    }
    return n;
}
/// How many edges have more than two faces, or two that are turned over against each other.
static size_t pinches(Mem *mem, const Net *n, unsigned threads) {
    const Keyeds e = edges(mem, n, threads);
    size_t bad = 0;
    for (size_t i = 0, j; i < e.n; i = j) { j = same_edge(e, i); bad += j - i > 2 || (j - i == 2 && corner(n, e.p[i].v) == corner(n, e.p[i + 1].v)); }
    return bad;
}
/// A layer's values, each halfway between two.
static Data between(Mem *mem, const Data *d, Ids a, Ids b) {
    Data x = data_pick(mem, d, a), y = data_pick(mem, d, b);
    for (size_t i = 0; i < a.n; i++) {
        if (AT(a, i) == AT(b, i)) continue;
        switch (d->kind) {
            case OF_F32: AT(x.f32, i) = (AT(x.f32, i) + AT(y.f32, i)) / 2.f; break;
            case OF_V2: for (int k = 0; k < 2; k++) AT(x.v2, i).c[k] = (AT(x.v2, i).c[k] + AT(y.v2, i).c[k]) / 2.f; break;
            case OF_V3: AT(x.v3, i) = lerp(AT(x.v3, i), AT(y.v3, i), .5f); break;
            case OF_RGBA8: for (int k = 0; k < 4; k++) AT(x.rgba, i).c[k] = (uint8_t)((AT(x.rgba, i).c[k] + AT(y.rgba, i).c[k]) / 2); break;
            default: break;
        }
    }
    return x;
}
bool net_unpinched(Mem *mem, const Mesh *was, Mesh *m, unsigned threads) {
    Mem own;
    mem_open(&own);
    bool any = false;
    // Sheets apart by more than they were may meet anew where they were let apart: a few times round, as a sculpted body has it.
    for (int turn = 0; turn < 4; turn++) {
        Ids from = {0}, first = {0};
        Net n = placed(&own, m, &from, &first);
        const size_t bad = pinches(&own, &n, threads);
        if (!bad) break;
        if (!turn) {
            Ids f = {0}, i = {0};
            const Net old = placed(&own, was, &f, &i);
            if (bad <= pinches(&own, &old, threads)) break;
        }
        // Which of its faces are left once those back to back are gone: they stay in order.
        Tris before = {0};
        SIZED(&own, before, n.tris.n);
        copy(before.p, n.tris.p, n.tris.n * sizeof *before.p);
        const Ids whole_ = tied(&own, &n);
        Floats had_ = zeroes(&own, n.p.n), left = zeroes(&own, n.p.n);
        unfold(&n, threads);
        Flags stays = flags(&own, before.n);
        size_t k_ = 0;
        for (size_t f = 0; f < before.n; f++) {
            const uint32_t r = root(whole_, before.p[f].v[0]);
            const float area = len(raw(&n, before.p[f]));
            AT(had_, r) += area;
            if (k_ < n.tris.n && !memcmp(&before.p[f], &AT(n.tris, k_), sizeof(Tri))) { AT(stays, f) = 1; AT(left, r) += area; k_++; }
        }
        if (k_ != n.tris.n) give_up("faces that were not there");
        // A thin plate that was folded onto itself is all back to back, and would be gone: such a piece stays as it is.
        Ids face = {0}, plain = {0};
        n.tris.n = 0;
        for (size_t f = 0; f < before.n; f++) {
            const uint32_t r = root(whole_, before.p[f].v[0]);
            if (AT(left, r) < AT(had_, r) * .98f) PUSH(&own, plain, (uint32_t)f);
            else if (AT(stays, f)) { PUSH(&own, n.tris, before.p[f]); PUSH(&own, face, AT(from, f)); }
        }
        if (!n.tris.n) break;
        const Tris all_ = before;
        before = (Tris){0};
        SIZED(&own, before, n.tris.n);
        const size_t had = n.p.n;
        copy(before.p, n.tris.p, n.tris.n * sizeof *before.p);
        const Box3 box = net_box(&n);
        Ids mid = {0};
        (void)part(&own, &n, mostf(len(sub(box.hi, box.lo)) * 4e-5f, 4e-6f), threads, &mid);
        // Every new point is one there was, or lies between two; and so is every corner.
        Ids pa = {0}, pb = {0}, ca = {0}, cb = {0}, of = {0};
        SIZED(&own, pa, n.p.n);
        SIZED(&own, pb, n.p.n);
        for (size_t i = 0; i < n.p.n; i++) pa.p[i] = pb.p[i] = AT(first, i < had ? i : 0);
        Tris tris = {0};
        for (size_t f = 0; f < n.tris.n; f++) {
            const Tri t = n.tris.p[f];
            uint32_t h[3] = {NONE, NONE, NONE};
            for (size_t k = 0; k < 3; k++) {
                const uint32_t a = AT(first, before.p[f].v[k]), b = AT(first, before.p[f].v[(k + 1) % 3]);
                if (mid.n) h[k] = AT(mid, f * 3 + k);
                if (t.v[k] >= had) AT(pa, t.v[k]) = AT(pb, t.v[k]) = a;
                if (h[k] != NONE) { AT(pa, h[k]) = a; AT(pb, h[k]) = b; }
            }
            Tri out[4];
            const int many = halved(n.p, t, h, out);
            for (int o = 0; o < many; o++) {
                PUSH(&own, tris, out[o]);
                PUSH(&own, of, face.p[f]);
                for (int c = 0; c < 3; c++) {
                    uint32_t a = 0, b = 0;
                    for (uint32_t k = 0; k < 3; k++) if (out[o].v[c] == t.v[k]) a = b = k; else if (out[o].v[c] == h[k]) { a = k; b = (k + 1) % 3; }
                    PUSH(&own, ca, face.p[f] * 3 + a);
                    PUSH(&own, cb, face.p[f] * 3 + b);
                }
            }
        }
        if (n.p.n == had && face.n + plain.n == all_.n) break;
        for (size_t i = 0; i < plain.n; i++) {
            const uint32_t f = AT(from, plain.p[i]);
            PUSH(&own, tris, AT(all_, plain.p[i]));
            PUSH(&own, of, f);
            for (uint32_t c = 0; c < 3; c++) { PUSH(&own, ca, f * 3 + c); PUSH(&own, cb, f * 3 + c); }
        }
        Mesh next = mesh_of_tris(&own, n.p, tris);
        for (size_t l = 0; l < m->layers.n; l++) {
            const Layer *y = &AT(m->layers, l);
            Data d = y->by == BY_POINT ? between(&own, &y->data, pa, pb) : y->by == BY_FACE ? data_pick(&own, &y->data, of) : between(&own, &y->data, ca, cb);
            if (!mesh_set(&own, &next, y->name, y->by, &d)) give_up("a layer that does not fit its mesh");
        }
        *m = mesh_compact(mem, &next);
        any = true;
    }
    mem_close(&own);
    return any;
}

/// Faces that still lie folded on their neighbours are eased flat.
static void unknot(Net *n, unsigned threads) {
    Mem own;
    mem_open(&own);
    Around a = net_round(&own, n);
    V3s to = {0};
    Ids bad = {0};
    for (int again = 0; again < 8; again++) {
        V3s way = net_normals(&own, n, &a, threads);
        Flags touched = flags(&own, n->p.n);
        bad.n = to.n = 0;
        for (size_t f = 0; f < n->tris.n; f++) {
            Tri t = n->tris.p[f];
            V3 w = unit(raw(n, t));
            bool lies = false;
            for (int k = 0; k < 3; k++) lies = lies || dot(w, AT(way, t.v[k])) < 0.12f;
            if (lies) for (int k = 0; k < 3; k++) if (!AT(touched, t.v[k])) { AT(touched, t.v[k]) = 1; PUSH(&own, bad, t.v[k]); }
        }
        if (!bad.n) break;
        for (size_t i = 0; i < bad.n; i++) {
            uint32_t v = bad.p[i], from = AT(a.start, v), end = AT(a.start, v + 1);
            V3 s = v3(0.f, 0.f, 0.f);
            for (uint32_t k = from; k < end; k++) s = add(s, point(n, corner(n, after(AT(a.corners, k)))));
            PUSH(&own, to, lerp(point(n, v), mul(s, 1.f / (float)(end > from ? end - from : 1)), 0.6f));
        }
        for (size_t i = 0; i < bad.n; i++) AT(n->p, bad.p[i]) = to.p[i];
    }
    mem_close(&own);
}

Mesh net_mesh(Mem *mem, const Net *n) {
    Mesh m = mesh_of_tris(mem, n->p, n->tris);
    for (size_t k = 0; k < n->marks.n; k++) set_f32(mem, &m, solid_why(mem, "%s%s", MARK, n->marks.p[k].name), BY_POINT, n->marks.p[k].v);
    return m;
}

static Ids fewer(Mem *mem, Ids index, V3s at, size_t corners, float error, uint32_t how) { return thin_checked(mem, index, at, (Floats){0}, (Floats){0}, (Flags){0}, corners, error, THIN_ABSOLUTE | how); }
/// How many triangles keep a sculpted body's large shape within `off` metres, within twice that, four times, and so on.
void net_needs(Mem *mem, const Mesh *m, float off_, unsigned threads, size_t out[6]) {
    (void)mem;
    Mem own;
    mem_open(&own);
    Net soft = net_bare(&own, m);
    net_eased(&own, &soft, 5, threads);
    Ids kept = m->corners;
    for (int k = 0; k < 6; k++) { kept = fewer(&own, kept, soft.p, 60, off_ * (float)(1 << k), 0); out[k] = kept.n / 3; }
    mem_close(&own);
}

enum { REGULAR = 16 };
/// As `fewer`, but where the body has the mark "fine" it gets four times the triangles for its size. Each side is thinned with the other held.
static Ids fewer_but(Mem *mem, Ids index, V3s at, const Net *n, size_t many) {
    const Floats *fine = net_mark(n, "fine");
    Flags held[2] = {flags(mem, at.n), flags(mem, at.n)};
    float area[2] = {0.f, 0.f};
    size_t have[2] = {0, 0};
    for (size_t i = 0; i < at.n; i++) { const bool is = AT(*fine, i) > .1f; AT(held[0], i) = is ? 0 : THIN_LOCK; AT(held[1], i) = is ? THIN_LOCK : 0; }
    for (size_t f = 0; f < index.n / 3; f++) {
        const uint32_t *t = index.p + f * 3;
        const int side = AT(held[1], t[0]) && AT(held[1], t[1]) && AT(held[1], t[2]) ? 0 : 1;
        area[side] += len(cross(sub(AT(at, t[1]), AT(at, t[0])), sub(AT(at, t[2]), AT(at, t[0]))));
        have[side]++;
    }
    const float all = area[0] * 4.f + area[1];
    size_t want[2];
    want[0] = all > 0.f ? (size_t)((float)many * area[0] * 4.f / all) : 0;
    want[1] = many - (want[0] < many ? want[0] : many);
    for (int side = 0; side < 2; side++) {
        const size_t rest = index.n / 3 - have[side], aim = (rest + want[side]) * 3;
        if (have[side] <= want[side]) continue;
        const size_t was = index.n / 3;
        index = thin_checked(mem, index, at, (Floats){0}, (Floats){0}, held[side], (rest + want[side] * 5 / 2) * 3, FLT_MAX, THIN_ABSOLUTE | REGULAR);
        index = thin_checked(mem, index, at, (Floats){0}, (Floats){0}, held[side], aim, FLT_MAX, THIN_ABSOLUTE);
        have[side] -= was - index.n / 3;
    }
    return index;
}

static bool of_two(const Mesh *m, const char *name) {
    const Floats *v = f32s(m, name);
    if (v) for (size_t i = 0; i < v->n; i++) if (v->p[i] != v->p[0]) return true;
    return false;
}
static size_t threes(size_t n) { return n < SIZE_MAX / 16 ? n : SIZE_MAX / 16; }
/// A sculpted body for the game: as few triangles as keep its shape within a hair of its size, and no more than `most`. Points stay
/// points it had.
Mesh net_thin(Mem *mem, const Mesh *m, size_t most_, bool exact, unsigned threads) {
    if (m->corners.n % 3 || m->corners.n / 3 != faces_of(m)) {
        Mem own;
        mem_open(&own);
        Mesh t = mesh_triangulate(&own, m), o = net_thin(mem, &t, most_, exact, threads);
        mem_close(&own);
        return o;
    }
    Mem own;
    mem_open(&own);
    Mesh o;
    most_ = threes(most_);
    if (of_two(m, "inner")) {
        // Two materials meet on it: the line between them is kept.
        if (solid_fewer(mem, m, most_, 0.f, &o)) o = mesh_copy(mem, m);
        Floats ones = {0};
        SIZED(&own, ones, faces_of(&o));
        FILL(ones, 1.f);
        set_f32(mem, &o, "soft", BY_FACE, ones);
        mem_close(&own);
        return o;
    }
    Box3 box = {{{0.f, 0.f, 0.f}}, {{0.f, 0.f, 0.f}}};
    mesh_box(m, &box);
    float size = len(sub(box.hi, box.lo));
    // By its large shape: pits and grain are the normal map's, and would only fold the few faces there are.
    Net n = net_bare(&own, m);
    net_eased(&own, &n, 5, threads);
    // How few keep within a hair of it; then so many and a few more, but spread evenly: long thin ones lie badly in a picture. A game
    // wants no more than `most` however rough it is.
    size_t few = most_;
    if (!exact) {
        size_t least_ = most_ / 12 > 200 ? most_ / 12 : 200, now = fewer(&own, m->corners, n.p, least_ * 3, size * 2.5e-4f, 0).n / 3 * 5 / 4;
        few = now < most_ ? now : most_;
    }
    // Evenly down to some more than that, and the rest where they are missed least: a hole's rim and a thin edge are small, and even
    // ones alone would cut them to a few corners.
    n.marks = net_marks_of(&own, m);
    const Floats *finer = net_mark(&n, "fine");
    bool any = false;
    for (size_t i = 0; finer && !any && i < finer->n; i++) any = finer->p[i] > .1f;
    Ids kept = any ? fewer_but(&own, m->corners, n.p, &n, few) : fewer(&own, m->corners, n.p, few * 5 / 2 * 3, FLT_MAX, REGULAR);
    if (!any) kept = fewer(&own, kept, n.p, few * 3, FLT_MAX, 0);
    n.tris = (Tris){0};
    for (size_t f = 0; f < kept.n / 3; f++) PUSH(&own, n.tris, (Tri){{AT(kept, f * 3), AT(kept, f * 3 + 1), AT(kept, f * 3 + 2)}});
    unfold(&n, threads);
    // A corner's UV is that of any corner its point had: carried as if it were two marks.
    const V2s *had = v2s(m, "uv");
    for (int k = 0; k < 2; k++) {
        Floats one = zeroes(&own, m->at.n);
        if (had) for (size_t c = 0; c < m->corners.n && c < had->n; c++) AT(one, m->corners.p[c]) = had->p[c].c[k];
        PUSH(&own, n.marks, (NetMark){"", one});
    }
    // Parting one place may bring another beside it to light.
    for (int turns = 0; part(&own, &n, mostf(size * 4e-5f, 4e-6f), threads, NULL) && turns < 4;) turns++;
    compact(&own, &n);
    net_drop_crumbs(&own, &n, 40);
    net_drop_hollows(&own, &n, 0.01f);
    unknot(&n, threads);
    Floats v = AT(n.marks, n.marks.n - 1).v, u = AT(n.marks, n.marks.n - 2).v;
    n.marks.n -= 2;
    V2s uv = {0};
    for (size_t f = 0; f < n.tris.n; f++) for (int k = 0; k < 3; k++) { uint32_t i = n.tris.p[f].v[k]; PUSH(&own, uv, (V2){{AT(u, i), AT(v, i)}}); }
    const Floats *in = f32s(m, "inner");
    o = net_mesh(mem, &n);
    set_v2(mem, &o, "uv", BY_CORNER, uv);
    size_t faces = faces_of(&o);
    Floats all = {0}, worn = zeroes(&own, faces);
    SIZED(&own, all, faces);
    FILL(all, in && in->n ? in->p[0] : 0.f);
    set_f32(mem, &o, "inner", BY_FACE, all);
    const Floats *edge = f32s(&o, "mark:edge");
    if (edge) for (size_t f = 0; f < faces; f++) { Tri t = n.tris.p[f]; worn.p[f] = (AT(*edge, t.v[0]) + AT(*edge, t.v[1]) + AT(*edge, t.v[2])) / 3.f; }
    set_f32(mem, &o, "wear", BY_FACE, worn);
    // Its own ways are in its normal map: shaded all smooth, or the picture is cut at every knick.
    FILL(all, 1.f);
    set_f32(mem, &o, "soft", BY_FACE, all);
    mem_close(&own);
    return o;
}

// ---- marks carried over
static bool a_mark(const char *name) { return !strncmp(name, MARK, sizeof MARK - 1); }
bool net_marked(const Mesh *m) {
    for (size_t l = 0; l < m->layers.n; l++) { const char *n = AT(m->layers, l).name; if (a_mark(n) && strcmp(n, "mark:wind")) return true; }
    return false;
}
V3 net_shares(V3 p, const Tri3 *of) {
    V3 a = of->p[0], b = of->p[1], c = of->p[2], n = cross(sub(b, a), sub(c, a));
    float l = dot(n, n);
    if (l < 1e-30f) return v3(1.f, 0.f, 0.f);
    float v = withinf(dot(cross(sub(p, a), sub(c, a)), n) / l, 0.f, 1.f), w = withinf(dot(cross(sub(b, a), sub(p, a)), n) / l, 0.f, 1.f);
    return v3(mostf(1.f - v - w, 0.f), v, w);
}
typedef struct { bool is; Tri t; V3 s; } On;
LIST(On, Ons);
typedef struct { const Mesh *whole, *to; const Bvh *tree; float near; Ons on; } Carrying;
static void lay_on(void *of, size_t from, size_t to) {
    Carrying *w = of;
    for (size_t i = from; i < to; i++) {
        Near n;
        On o = {0};
        if (bvh_nearest(w->tree, AT(w->to->at, i), w->near, &n)) {
            Tri3 p = tri3_at(w->whole, n.tri);
            o = (On){true, tri_at(w->whole, n.tri), net_shares(n.at, &p)};
        }
        AT(w->on, i) = o;
    }
}
void net_carry(Mem *mem, const Mesh *const *from, size_t n, Mesh *to, float near, unsigned threads) {
    typedef struct { const char **p; size_t n, cap; } Names;
    Mem own;
    mem_open(&own);
    Names names = {0};
    for (size_t k = 0; k < n; k++) for (size_t l = 0; l < from[k]->layers.n; l++) {
        const char *name = AT(from[k]->layers, l).name;
        bool had = !a_mark(name);
        for (size_t i = 0; i < names.n; i++) had = had || !strcmp(names.p[i], name);
        if (!had) PUSH(&own, names, name);
    }
    if (names.n) {
        Mesh all = solid_joined(&own, from, n), whole_ = mesh_triangulate(&own, &all);
        Bvh tree = solid_tree(&own, &whole_, threads);
        Box3 b = {{{0.f, 0.f, 0.f}}, {{0.f, 0.f, 0.f}}};
        if (tree.nodes.n) b = bvh_box(&tree);
        Carrying w = {.whole = &whole_, .to = to, .tree = &tree, .near = len(sub(b.hi, b.lo)) * near};
        SIZED(&own, w.on, to->at.n);
        share(to->at.n, 512, threads, lay_on, &w);
        for (size_t k = 0; k < names.n; k++) {
            const Layer *y = mesh_layer(&whole_, names.p[k]);
            Floats got = zeroes(&own, to->at.n);
            if (y->data.kind == OF_F32 && y->by == BY_POINT) for (size_t i = 0; i < got.n; i++) {
                On o = w.on.p[i];
                if (o.is) got.p[i] = -0.f + AT(y->data.f32, o.t.v[0]) * o.s.c[0] + AT(y->data.f32, o.t.v[1]) * o.s.c[1] + AT(y->data.f32, o.t.v[2]) * o.s.c[2];
            }
            set_f32(mem, to, names.p[k], BY_POINT, got);
        }
    }
    mem_close(&own);
}

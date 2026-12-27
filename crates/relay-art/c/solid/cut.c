// A closed body and its order: impl_mesh.rs, sort.rs, collider.rs, disjoint_sets.rs, impl_transform.rs and svd.rs of manifold-rust,
// and the normals of face_op.rs.
#include "solid/cut.h"

void cut_fell(Cut *w) { longjmp(w->out, 1); }
bool cut_try(Cut *w, void (*what)(Cut *w, void *of), void *of) {
    if (setjmp(w->out)) return false;
    what(w, of);
    return true;
}
const char *cut_name(CutEnd e) {
    switch (e) {
        case CUT_FINE: return "NoError";
        case CUT_NOT_FINITE: return "NonFiniteVertex";
        case CUT_NOT_MANIFOLD: return "NotManifold";
        case CUT_TOO_LARGE: return "ResultTooLarge";
        case CUT_NOT_CLOSED: return "NotClosed";
        case CUT_FELL: break;
    }
    return "it broke in the cutting";
}
Solid3 cut_none(CutEnd e) { return (Solid3){.box = NO_ROOM, .eps = -1., .tol = -1., .end = e, .first = -1}; }
void cut_emptied(Solid3 *s, CutEnd e) {
    Solid3 none = cut_none(e);
    none.eps = s->eps;
    none.tol = s->tol;
    *s = none;
}
#define COPIED(mem, to, from) do { SIZED(mem, to, (from).n); copy((to).p, (from).p, (from).n * sizeof *(from).p); } while (0)
Solid3 cut_copy(Mem *mem, const Solid3 *s) {
    Solid3 o = {.box = s->box, .eps = s->eps, .tol = s->tol, .end = s->end, .soup = s->soup, .first = s->first};
    COPIED(mem, o.at, s->at);
    COPIED(mem, o.normal, s->normal);
    COPIED(mem, o.flat, s->flat);
    COPIED(mem, o.half, s->half);
    COPIED(mem, o.whence, s->whence);
    COPIED(mem, o.origins, s->origins);
    COPIED(mem, o.tree.box, s->tree.box);
    COPIED(mem, o.tree.up, s->tree.up);
    COPIED(mem, o.tree.down, s->tree.down);
    return o;
}
int32_t cut_ids(Cut *w, uint32_t n) { return (int32_t)atomic_fetch_add(w->ids, n); }

void cut_box(Solid3 *s) {
    Room r = NO_ROOM;
    for (size_t i = 0; i < s->at.n; i++) if (!isnan(s->at.p[i].c[0])) room_add(&r, s->at.p[i]);
    s->box = r;
    if (!triple_ok(r.lo) || !triple_ok(r.hi)) cut_emptied(s, CUT_FINE);
}
void cut_eps(Solid3 *s, double least_eps) {
    double m[3];
    for (int k = 0; k < 3; k++) m[k] = most(fabs(s->box.lo.c[k]), fabs(s->box.hi.c[k]));
    double e = most(least_eps, 1e-12 * most(most(m[0], m[1]), m[2]));
    s->eps = isfinite(e) ? e : -1.;
    s->tol = most(s->tol, s->eps);
}
bool cut_whole(const Solid3 *s) {
    size_t n = s->half.n;
    const Half *h = s->half.p;
    if (n % 3) return false;
    for (size_t i = 0; i < n; i++) {
        if (h[i].from == -1 && h[i].to == -1 && h[i].pair == -1) continue;
        size_t next = i % 3 == 2 ? i - 2 : i + 1;
        if (h[i].from < 0 || (size_t)h[i].from >= s->at.n || h[i].to < 0 || (size_t)h[i].to >= s->at.n || h[i].to != h[next].from || h[i].from == h[i].to || h[i].pair < 0 || (size_t)h[i].pair >= n) return false;
        Half o = h[h[i].pair];
        if (o.pair < 0 || (size_t)o.pair != i || h[i].from != o.to || h[i].to != o.from) return false;
    }
    return true;
}
/// How many edges go out from the point of `start`, gone round once; 0 if it does not come back to it.
static size_t fan(const Solid3 *s, size_t start) {
    size_t i = start;
    const Half *h = s->half.p;
    for (size_t k = 1; k <= s->half.n; k++) {
        size_t p = (size_t)h[i].pair;           // `cut_whole` has seen that every pair is one
        i = p % 3 == 2 ? p - 2 : p + 1;
        if (i == start) return k;
    }
    return 0;
}
bool cut_strict(Cut *w, const Solid3 *s) {
    if (!cut_whole(s)) return false;
    Keyeds e = {0}, spare = {0};
    SIZED(w->mem, e, s->half.n);
    size_t n = 0;
    for (size_t i = 0; i < s->half.n; i++) if (s->half.p[i].from >= 0) e.p[n++] = (Keyed){two((uint32_t)s->half.p[i].from, (uint32_t)s->half.p[i].to), (uint32_t)i};
    e.n = n;
    sort_keyed(w->mem, &e, &spare, 1);
    for (size_t a = 0, b; a < n; a = b) {
        for (b = a + 1; b < n && e.p[b].key >> 32 == e.p[a].key >> 32; b++) if (e.p[b].key == e.p[b - 1].key) return false;
        if (fan(s, e.p[a].v) != b - a) return false;
    }
    return true;
}

enum { AWAY = -2 };
void cut_edges(Cut *w, Solid3 *s, const Tri *tri, size_t n) {
    s->half.n = 0;
    if (!n) return;
    if (n > INT32_MAX / 3) cut_fell(w);
    size_t all = n * 3, half = all / 2;
    SIZED(w->mem, s->half, all);
    Keyeds e = {0}, spare = {0};
    SIZED(w->mem, e, all);
    Half *h = s->half.p;
    for (size_t i = 0; i < all; i++) {
        uint32_t a = tri[i / 3].v[i % 3], b = tri[i / 3].v[(i + 1) % 3];
        h[i] = (Half){(int32_t)a, (int32_t)b, -1};
        e.p[i] = (Keyed){(uint64_t)(a < b) << 63 | (a < b ? two(a, b) : two(b, a)), (uint32_t)i};
    }
    sort_keyed(w->mem, &e, &spare, 1);
    // Two faces over the same three points, back to back, are nothing: their edges are found together and taken away.
    size_t begun = 0;
    for (size_t i = 0; i < half; i++) {
        uint32_t p0 = e.p[i].v;
        Half h0 = h[p0];
        for (size_t k = begun + half; k < 2 * half; k++) {
            uint32_t p1 = e.p[k].v;
            if (h0.from != h[p1].to || h0.to != h[p1].from) break;
            if (h[p1].pair == AWAY || h[next_of((int32_t)p0)].to != h[next_of((int32_t)p1)].to) continue;
            h[p0].pair = AWAY;
            h[p1].pair = AWAY;
            Keyed x = e.p[k];
            e.p[k] = e.p[i + half];
            e.p[i + half] = x;
            break;
        }
        if (i + 1 < half) {
            Half next = h[e.p[i + 1].v];
            if (next.from != h0.from || next.to != h0.to) begun = i + 1;
        }
    }
    for (size_t i = 0; i < half; i++) {
        uint32_t p0 = e.p[i].v, p1 = e.p[i + half].v;
        if (h[p0].pair != AWAY) {
            h[p0].pair = (int32_t)p1;
            h[p1].pair = (int32_t)p0;
        } else {
            h[p0] = (Half){-1, -1, -1};
            h[p1] = (Half){-1, -1, -1};
        }
    }
}

// ---- order: points and faces along a curve through the box
static uint32_t spread(uint32_t v) {
    v = 0xFF0000FFu & v * 0x00010001u;
    v = 0x0F00F00Fu & v * 0x00000101u;
    v = 0xC30C30C3u & v * 0x00000011u;
    return 0x49249249u & v * 0x00000005u;
}
static uint32_t along(D3 p, const Room *r) {
    uint32_t x[3];
    for (int k = 0; k < 3; k++) x[k] = spread((uint32_t)most(least(1024. * ((p.c[k] - r->lo.c[k]) / (r->hi.c[k] - r->lo.c[k])), 1023.), 0.));
    return x[0] * 4 + x[1] * 2 + x[2];
}
static void faces_at(Cut *w, const Solid3 *s, Rooms *box, Ids *key) {
    size_t n = tris_of(s);
    SIZED(w->mem, *box, n);
    SIZED(w->mem, *key, n);
    for (size_t f = 0; f < n; f++) {
        Room r = NO_ROOM;
        key->p[f] = UINT32_MAX;
        if (s->half.p[f * 3].pair >= 0) {
            D3 mid = d3(0., 0., 0.);
            for (size_t i = 0; i < 3; i++) {
                D3 p = G(s->at, s->half.p[f * 3 + i].from);
                mid = dadd(mid, p);
                room_add(&r, p);
            }
            key->p[f] = along(dper(mid, 3.), &s->box);
        }
        box->p[f] = r;
    }
}
/// The first of `n` sorted that has no place any more.
static size_t kept_of(const Keyeds *e) { size_t n = e->n; while (n && e->p[n - 1].key == UINT32_MAX) n--; return n; }

static int clz32(uint32_t x) { return x ? __builtin_clz(x) : 32; }
/// How many leading bits two leaves share, told by their places where their codes are one.
static int shared(const Ids *key, int64_t i, int64_t j) {
    if (j < 0 || j >= (int64_t)key->n) return -1;
    uint32_t x = key->p[i] ^ key->p[j];
    return x ? clz32(x) : 32 + clz32((uint32_t)i ^ (uint32_t)j);
}
static void forks_grown(Cut *w, Forks *t) {
    size_t n = t->down.n;
    if (!n) return;
    Ids met = zeroes_u32(w->mem, n);
    for (size_t leaf = 0; leaf <= n; leaf++) {
        for (int32_t node = (int32_t)leaf * 2;;) {
            int32_t up = G(t->up, node);
            if (up < 0 || ++G(met, up / 2) < 2) break;
            Pair c = G(t->down, up / 2);
            Room a = G(t->box, c.v[0]), b = G(t->box, c.v[1]);
            for (int k = 0; k < 3; k++) { a.lo.c[k] = least(a.lo.c[k], b.lo.c[k]); a.hi.c[k] = most(a.hi.c[k], b.hi.c[k]); }
            G(t->box, up) = a;
            node = up;
        }
    }
}
static Forks grown(Cut *w, const Rooms *leaf, const Ids *key) {
    Forks t = {0};
    size_t n = leaf->n;
    if (!n) return t;
    SIZED(w->mem, t.box, 2 * n - 1);
    SIZED(w->mem, t.up, 2 * n - 1);
    SIZED(w->mem, t.down, n - 1);
    FILL(t.box, NO_ROOM);
    FILL(t.up, -1);
    for (size_t k = 0; k + 1 < n; k++) {
        int64_t i = (int64_t)k, way = shared(key, i, i + 1) - shared(key, i, i - 1) > 0 ? 1 : -1, far = 128, long_ = 0;
        int common = shared(key, i, i - way);
        while (shared(key, i, i + way * far) > common) far *= 4;
        for (int64_t step = far / 2; step > 0; step /= 2) if (shared(key, i, i + way * (long_ + step)) > common) long_ += step;
        int64_t a = i, b = i + way * long_;
        if (a > b) { int64_t x = a; a = b; b = x; }
        common = shared(key, a, b);
        int64_t split = a, step = b - a;
        do {
            step = (step + 1) >> 1;
            if (split + step < b && shared(key, a, split + step) > common) split += step;
        } while (step > 1);
        int32_t one = (int32_t)(split == a ? split * 2 : split * 2 + 1), other = split + 1 == b ? (int32_t)(b * 2) : split + 1 < (int64_t)n - 1 ? (int32_t)(split * 2 + 3) : one;
        t.down.p[k] = (Pair){{one, other}};
        G(t.up, one) = (int32_t)(i * 2 + 1);
        G(t.up, other) = (int32_t)(i * 2 + 1);
    }
    for (size_t i = 0; i < n; i++) t.box.p[i * 2] = leaf->p[i];
    forks_grown(w, &t);
    return t;
}
void cut_seek(Cut *w, const Forks *t, const Room *q, void (*met)(Cut *w, void *of, size_t leaf), void *of) {
    if (!t->down.n || q->lo.c[0] > q->hi.c[0] || q->lo.c[1] > q->hi.c[1] || q->lo.c[2] > q->hi.c[2]) return;
    int32_t wait[64];
    int top = 0;
    for (int32_t node = 1;;) {
        Pair c = G(t->down, node / 2);
        bool on[2];
        for (int i = 0; i < 2; i++) {
            bool in = room_meets(q, &G(t->box, c.v[i]));
            if (in && !(c.v[i] & 1)) met(w, of, (size_t)c.v[i] / 2);
            on[i] = in && c.v[i] & 1;
        }
        if (on[0] || on[1]) {
            node = c.v[on[0] ? 0 : 1];
            if (on[0] && on[1]) {
                if (top == 64) cut_fell(w);
                wait[top++] = c.v[1];
            }
        } else {
            if (!top) return;
            node = wait[--top];
        }
    }
}

static void points_sorted(Cut *w, Solid3 *s) {
    Mem *mem = w->mem;
    size_t n = s->at.n;
    Keyeds e = {0}, spare = {0};
    SIZED(mem, e, n);
    for (size_t i = 0; i < n; i++) e.p[i] = (Keyed){isnan(s->at.p[i].c[0]) ? UINT32_MAX : along(s->at.p[i], &s->box), (uint32_t)i};
    sort_keyed(mem, &e, &spare, 1);
    size_t m = kept_of(&e);
    Ints to = {0};
    SIZED(mem, to, n);
    FILL(to, -1);
    for (size_t i = 0; i < m; i++) to.p[e.p[i].v] = (int32_t)i;
    for (size_t i = 0; i < s->half.n; i++) if (s->half.p[i].from >= 0) {
        s->half.p[i].from = G(to, s->half.p[i].from);
        s->half.p[i].to = G(to, s->half.p[i].to);
    }
    D3s at = {0}, normal = {0};
    SIZED(mem, at, m);
    for (size_t i = 0; i < m; i++) at.p[i] = s->at.p[e.p[i].v];
    if (s->normal.n == n) {
        SIZED(mem, normal, m);
        for (size_t i = 0; i < m; i++) normal.p[i] = s->normal.p[e.p[i].v];
        s->normal = normal;
    }
    s->at = at;
}
void cut_sort(Cut *w, Solid3 *s) {
    Mem *mem = w->mem;
    s->tree = (Forks){0};
    if (!s->half.n) return;
    points_sorted(w, s);
    Rooms box = {0}, box2 = {0};
    Ids key = {0}, key2 = {0};
    faces_at(w, s, &box, &key);
    size_t n = box.n;
    Keyeds e = {0}, spare = {0};
    SIZED(mem, e, n);
    for (size_t i = 0; i < n; i++) e.p[i] = (Keyed){key.p[i], (uint32_t)i};
    sort_keyed(mem, &e, &spare, 1);
    size_t m = kept_of(&e);
    SIZED(mem, box2, m);
    SIZED(mem, key2, m);
    for (size_t i = 0; i < m; i++) { box2.p[i] = box.p[e.p[i].v]; key2.p[i] = (uint32_t)e.p[i].key; }
    if (s->whence.n == n) {
        Whences o = {0};
        SIZED(mem, o, m);
        for (size_t i = 0; i < m; i++) o.p[i] = s->whence.p[e.p[i].v];
        s->whence = o;
    }
    if (s->flat.n == n) {
        D3s o = {0};
        SIZED(mem, o, m);
        for (size_t i = 0; i < m; i++) o.p[i] = s->flat.p[e.p[i].v];
        s->flat = o;
    }
    Ints to = {0};
    SIZED(mem, to, n);
    FILL(to, -1);
    for (size_t i = 0; i < m; i++) to.p[e.p[i].v] = (int32_t)i;
    Halves o = {0};
    SIZED(mem, o, m * 3);
    for (size_t i = 0; i < m * 3; i++) {
        Half h = s->half.p[e.p[i / 3].v * 3 + i % 3];
        if (h.pair >= 0) h.pair = 3 * G(to, h.pair / 3) + h.pair % 3;
        o.p[i] = h;
    }
    s->half = o;
    if (m) s->tree = grown(w, &box2, &key2);
}
void cut_unused(Cut *w, Solid3 *s) {
    Flags used = {0};
    SIZED(w->mem, used, s->at.n);
    memset(used.p, 0, used.n);
    for (size_t i = 0; i < s->half.n; i++) if (s->half.p[i].from >= 0) G(used, s->half.p[i].from) = 1;
    for (size_t i = 0; i < used.n; i++) if (!used.p[i]) s->at.p[i] = d3(NAN, NAN, NAN);
}

// ---- which mesh a face is of
void cut_named(Cut *w, Solid3 *s) {
    int32_t id = cut_ids(w, 1);
    s->first = id;
    SIZED(w->mem, s->whence, tris_of(s));
    for (size_t f = 0; f < s->whence.n; f++) s->whence.p[f] = (Whence){id, id, -1, (int32_t)f};
    s->origins.n = 0;
    PUSH(w->mem, s->origins, (Origin){id, id});
}
void cut_renamed(Cut *w, Solid3 *s) {
    size_t n = s->origins.n;
    if (!n) return;
    int32_t id = cut_ids(w, (uint32_t)n);
    for (size_t f = 0; f < s->whence.n; f++) {
        size_t a = 0, b = n;
        while (a < b) { size_t m = (a + b) / 2; if (s->origins.p[m].mesh < s->whence.p[f].mesh) a = m + 1; else b = m; }
        if (a < n && s->origins.p[a].mesh == s->whence.p[f].mesh) s->whence.p[f].mesh = id + (int32_t)a;
    }
    for (size_t i = 0; i < n; i++) s->origins.p[i].mesh = id + (int32_t)i;
}

// ---- normals
static const double O120 = 0x1p-120;
static double ratio(double z) {
    double p = z * (1.66666666666666657415e-01 + z * (-3.25565818622400915405e-01 + z * (2.01212532134862925881e-01 + z * (-4.00555345006794114027e-02 + z * (7.91534994289814532176e-04 + z * 3.47933107596021167570e-05)))));
    double q = 1. + z * (-2.40339491173441421878e+00 + z * (2.02094576023350569471e+00 + z * (-6.88283971605453293030e-01 + z * 7.70381505559019352791e-02)));
    return p / q;
}
static uint64_t bits64(double x) { uint64_t b; memcpy(&b, &x, 8); return b; }
/// acos as the crate has it, which is FreeBSD's and may differ from the machine's own in the last bit.
double cut_acos(double x) {
    const double HI = 1.57079632679489655800e+00, LO = 6.12323399573676603587e-17;
    uint32_t hx = (uint32_t)(bits64(x) >> 32), ix = hx & 0x7fffffffu;
    if (ix >= 0x3ff00000u) {
        if (!((ix - 0x3ff00000u) | (uint32_t)bits64(x))) return hx >> 31 ? 2. * HI + O120 : 0.;
        return NAN;
    }
    if (ix < 0x3fe00000u) return ix <= 0x3c600000u ? HI + O120 : HI - (x - (LO - x * ratio(x * x)));
    if (hx >> 31) {
        double z = (1. + x) * 0.5, s = sqrt(z), k = ratio(z) * s - LO;
        return 2. * (HI - (s + k));
    }
    double z = (1. - x) * 0.5, s = sqrt(z), df;
    uint64_t b = bits64(s) & 0xffffffff00000000u;
    memcpy(&df, &b, 8);
    double c = (z - df * df) / (s + df), k = ratio(z) * s + c;
    return 2. * (df + k);
}
void cut_normals(Cut *w, Solid3 *s) {
    size_t n = s->at.n;
    const D3 *at = s->at.p;
    SIZED(w->mem, s->normal, n);
    Ints first = {0};
    SIZED(w->mem, first, n);
    FILL(first, INT32_MAX);
    for (size_t i = s->half.n; i--;) if (s->half.p[i].from >= 0 && (size_t)s->half.p[i].from < n) first.p[s->half.p[i].from] = (int32_t)i;
    for (size_t v = 0; v < n; v++) {
        D3 sum = d3(0., 0., 0.);
        if (first.p[v] != INT32_MAX) for (size_t h = (size_t)first.p[v];;) {
            int32_t pair = G(s->half, h).pair;
            if (pair < 0) break;
            h = (size_t)next_of(pair);
            Half e = G(s->half, h);
            size_t a = (size_t)e.from, b = (size_t)e.to, c = (size_t)G(s->half, next_of((int32_t)h)).to;
            if (a < n && b < n && c < n) {
                D3 on = dsub(at[b], at[a]), back = dsub(at[a], at[c]);
                double l = sqrt(dsize2(on)), m = sqrt(dsize2(back));
                if (l > 0. && m > 0.) {
                    on = dper(on, l);
                    back = dper(back, m);
                    if (isfinite(on.c[0]) && isfinite(back.c[0])) {
                        double phi = cut_acos(-within(ddot(back, on), -1., 1.));
                        if (isfinite(phi) && h / 3 < s->flat.n) sum = dadd(sum, dmul(s->flat.p[h / 3], phi));
                    }
                }
            }
            if (h == (size_t)first.p[v]) break;
        }
        double l = sqrt(dsize2(sum));
        s->normal.p[v] = l > 0. ? dper(sum, l) : d3(0., 0., 0.);
    }
}
void cut_flat(Cut *w, Solid3 *s) {
    Mem *mem = w->mem;
    size_t n = tris_of(s), was = s->flat.n;
    SIZED(mem, s->flat, n);
    for (size_t f = was; f < n; f++) s->flat.p[f] = d3(0., 0., 1.);
    Keyeds e = {0}, spare = {0};
    SIZED(mem, e, n);
    for (size_t f = 0; f < n; f++) {
        double area2 = 0.;
        if (f < s->whence.n) s->whence.p[f].flat = -1;
        if (s->half.p[f * 3].from >= 0) {
            D3 v = G(s->at, s->half.p[f * 3].from), c = dcross(dsub(G(s->at, s->half.p[f * 3].to), v), dsub(G(s->at, s->half.p[f * 3 + 1].to), v)), u = dunit(c);
            s->flat.p[f] = isnan(u.c[0]) ? d3(0., 0., 1.) : u;
            area2 = dsize2(c);
        }
        e.p[f] = (Keyed){~bits64(area2), (uint32_t)f};
    }
    sort_keyed(mem, &e, &spare, 1);
    // From the largest face on, what lies in its plane becomes one with it.
    Sizes next = {0};
    for (size_t k = 0; k < n; k++) {
        size_t f = e.p[k].v;
        if (f >= s->whence.n || s->whence.p[f].flat >= 0) continue;
        s->whence.p[f].flat = (int32_t)f;
        if (s->half.p[f * 3].from < 0) continue;
        D3 base = G(s->at, s->half.p[f * 3].from), up = s->flat.p[f];
        next.n = 0;
        for (size_t i = 0; i < 3; i++) PUSH(mem, next, f * 3 + i);
        while (next.n) {
            int32_t pair = G(s->half, next.p[--next.n]).pair;
            if (pair < 0) continue;
            size_t h = (size_t)next_of(pair), g = h / 3;
            if (g >= s->whence.n || s->whence.p[g].flat >= 0) continue;
            D3 v = G(s->at, G(s->half, h).to);
            if (!(fabs(ddot(dsub(v, base), up)) < s->tol)) continue;
            s->whence.p[g].flat = (int32_t)f;
            s->flat.p[g] = up;
            if (next.n && next.p[next.n - 1] == (size_t)s->half.p[h].pair) next.n--;
            else PUSH(mem, next, h);
            PUSH(mem, next, (size_t)next_of((int32_t)h));
        }
    }
    cut_normals(w, s);
}

// ---- which belong together
Sets cut_sets(Mem *mem, size_t n) { Sets s = {0}; SIZED(mem, s, n); for (size_t i = 0; i < n; i++) s.p[i] = i; return s; }
uint32_t cut_root(Cut *w, Sets *s, uint32_t i) {
    for (;;) {
        uint32_t p = (uint32_t)G(*s, i);
        if (p == i) return i;
        uint32_t g = (uint32_t)G(*s, p);
        if (g != p) s->p[i] = (s->p[i] & 0xFFFFFFFF00000000u) | g;
        i = g;
    }
}
void cut_unite(Cut *w, Sets *s, uint32_t a, uint32_t b) {
    a = cut_root(w, s, a);
    b = cut_root(w, s, b);
    if (a == b) return;
    uint32_t ra = (uint32_t)(s->p[a] >> 32), rb = (uint32_t)(s->p[b] >> 32);
    if (ra > rb || (ra == rb && a < b)) {
        uint32_t x = a; a = b; b = x;
        x = ra; ra = rb; rb = x;
    }
    s->p[a] = two(ra, b);
    if (ra == rb) s->p[b] = two(rb + 1, b);
}
uint32_t cut_groups(Cut *w, Sets *s, Ints *of) {
    SIZED(w->mem, *of, s->n);
    Ints name = {0};
    SIZED(w->mem, name, s->n);
    FILL(name, -1);
    int32_t n = 0;
    for (size_t i = 0; i < s->n; i++) {
        uint32_t r = cut_root(w, s, (uint32_t)i);
        if (name.p[r] < 0) name.p[r] = n++;
        of->p[i] = name.p[r];
    }
    return (uint32_t)n;
}

// ---- moved and turned: only the block a plane cuts with is
typedef struct { D3 c[3]; } M3;           // by columns
static D3 by_m3(const M3 *m, D3 b) { return dadd(dadd(dmul(m->c[0], b.c[0]), dmul(m->c[1], b.c[1])), dmul(m->c[2], b.c[2])); }
static M3 turned_over(const M3 *m) { M3 o; for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) o.c[i].c[k] = m->c[k].c[i]; return o; }
static M3 undone(const M3 *a) {
#define E(c_, r_) (a->c[c_].c[r_])
    double det = E(0, 0) * (E(1, 1) * E(2, 2) - E(2, 1) * E(1, 2)) + E(0, 1) * (E(1, 2) * E(2, 0) - E(2, 2) * E(1, 0)) + E(0, 2) * (E(1, 0) * E(2, 1) - E(2, 0) * E(1, 1)), k = 1. / det;
    return (M3){{
        dmul(d3(E(1, 1) * E(2, 2) - E(2, 1) * E(1, 2), E(2, 1) * E(0, 2) - E(0, 1) * E(2, 2), E(0, 1) * E(1, 2) - E(1, 1) * E(0, 2)), k),
        dmul(d3(E(1, 2) * E(2, 0) - E(2, 2) * E(1, 0), E(2, 2) * E(0, 0) - E(0, 2) * E(2, 0), E(0, 2) * E(1, 0) - E(1, 2) * E(0, 0)), k),
        dmul(d3(E(1, 0) * E(2, 1) - E(2, 0) * E(1, 1), E(2, 0) * E(0, 1) - E(0, 0) * E(2, 1), E(0, 0) * E(1, 1) - E(1, 0) * E(0, 1)), k)}};
#undef E
}
typedef struct { double c, s; } Half_turn;
static void swap_neg(D3 *x, D3 *y) { for (int k = 0; k < 3; k++) { double z = -x->c[k]; x->c[k] = y->c[k]; y->c[k] = z; } }
static void conjugate(int x, int y, int z, double s[6], double q[4]) {       // s: 00 10 11 20 21 22
    double ch = 2. * (s[0] - s[2]), sh = s[1], k = 1. / sqrt(ch * ch + sh * sh);
    bool b = 5.82842712474619 * sh * sh < ch * ch && isfinite(k);
    ch = b ? k * ch : 0.9238795325112867;
    sh = b ? k * sh : 0.3826834323650898;
    double scale = 1. / (ch * ch + sh * sh), a = (ch * ch - sh * sh) * scale, e = 2. * sh * ch * scale;
    double s00 = a * (a * s[0] + e * s[1]) + e * (a * s[1] + e * s[2]), s10 = a * (-e * s[0] + a * s[1]) + e * (-e * s[1] + a * s[2]);
    double s11 = -e * (-e * s[0] + a * s[1]) + a * (-e * s[1] + a * s[2]), s20 = a * s[3] + e * s[4], s21 = -e * s[3] + a * s[4], s22 = s[5];
    double tmp[3] = {sh * q[0], sh * q[1], sh * q[2]};
    sh *= q[3];
    q[z] = q[z] * ch + sh;
    q[3] = q[3] * ch - tmp[z];
    q[x] = q[x] * ch + tmp[y];
    q[y] = q[y] * ch - tmp[x];
    s[0] = s11; s[1] = s21; s[2] = s22; s[3] = s10; s[4] = s20; s[5] = s00;
}
static Half_turn givens(double a1, double a2) {
    double rho = sqrt(a1 * a1 + a2 * a2);
    Half_turn g = {fabs(a1) + most(rho, 1e-6), rho > 1e-6 ? a2 : 0.};
    if (a1 < 0.) { double x = g.s; g.s = g.c; g.c = x; }
    double k = 1. / sqrt(g.c * g.c + g.s * g.s);
    g.c *= k;
    g.s *= k;
    return g;
}
/// The most a matrix makes anything longer: svd.rs as far as its first number.
static double stretch(const M3 *m) {
    M3 mt = turned_over(m), mm = {{by_m3(&mt, m->c[0]), by_m3(&mt, m->c[1]), by_m3(&mt, m->c[2])}};
    double s[6] = {mm.c[0].c[0], mm.c[0].c[1], mm.c[1].c[1], mm.c[0].c[2], mm.c[1].c[2], mm.c[2].c[2]}, q[4] = {0., 0., 0., 1.};
    for (int i = 0; i < 12; i++) { conjugate(0, 1, 2, s, q); conjugate(1, 2, 0, s, q); conjugate(2, 0, 1, s, q); }
    double x = q[0], y = q[1], z = q[2], k = q[3];
    M3 v = {{d3(1. - 2. * (y * y + z * z), 2. * (x * y - k * z), 2. * (x * z + k * y)), d3(2. * (x * y + k * z), 1. - 2. * (x * x + z * z), 2. * (y * z - k * x)), d3(2. * (x * z - k * y), 2. * (y * z + k * x), 1. - 2. * (x * x + y * y))}};
    M3 b = {{by_m3(m, v.c[0]), by_m3(m, v.c[1]), by_m3(m, v.c[2])}};
    double r[3] = {ddot(b.c[0], b.c[0]), ddot(b.c[1], b.c[1]), ddot(b.c[2], b.c[2])};
    static const int PAIRS[3][2] = {{0, 1}, {0, 2}, {1, 2}};
    for (int i = 0; i < 3; i++) {
        int f = PAIRS[i][0], g = PAIRS[i][1];
        if (!(r[f] < r[g])) continue;
        swap_neg(&b.c[f], &b.c[g]);
        double t = r[f]; r[f] = r[g]; r[g] = t;
    }
    Half_turn g1 = givens(b.c[0].c[0], b.c[0].c[1]);
    double a = -2. * g1.s * g1.s + 1., e = 2. * g1.c * g1.s, r00 = a * b.c[0].c[0] + e * b.c[0].c[1], r02 = b.c[0].c[2];
    Half_turn g2 = givens(r00, r02);
    a = -2. * g2.s * g2.s + 1.;
    e = 2. * g2.c * g2.s;
    return a * r00 + e * r02;
}
static D3 unit_or_none(D3 a) { D3 n = dunit(a); return isfinite(n.c[0]) ? n : d3(0., 0., 0.); }
static D3 by_t(const D3 t[4], D3 p) { return dadd(dadd(dadd(dmul(t[0], p.c[0]), dmul(t[1], p.c[1])), dmul(t[2], p.c[2])), dmul(t[3], 1.)); }
Solid3 cut_moved(Cut *w, const Solid3 *s, const D3 t[4]) {
    bool same = true, straight = true;
    for (int c = 0; c < 4; c++) for (int r = 0; r < 3; r++) same &= t[c].c[r] == (c == r ? 1. : 0.);
    if (same) return cut_copy(w->mem, s);
    if (s->end) return cut_none(s->end);
    Solid3 o = cut_copy(w->mem, s);
    M3 m = {{t[0], t[1], t[2]}}, back = undone(&m), over = turned_over(&back);
    o.eps = s->eps * stretch(&m);
    o.first = -1;
    for (size_t i = 0; i < o.at.n; i++) o.at.p[i] = by_t(t, s->at.p[i]);
    for (size_t i = 0; i < o.flat.n; i++) o.flat.p[i] = unit_or_none(by_m3(&over, s->flat.p[i]));
    for (size_t i = 0; i < o.normal.n; i++) o.normal.p[i] = unit_or_none(by_m3(&over, s->normal.p[i]));
    // Turned inside out it never is: it is only moved, made larger and turned.
    cut_box(&o);
    cut_eps(&o, o.eps);
    if (!o.half.n || o.tree.down.n + 1 != tris_of(s)) { o.tree = (Forks){0}; return o; }
    for (int r = 0; r < 3; r++) { int none = 0; for (int c = 0; c < 3; c++) none += t[c].c[r] == 0.; straight &= none == 2; }
    if (straight) {
        for (size_t i = 0; i < o.tree.box.n; i++) o.tree.box.p[i] = room_two(by_t(t, o.tree.box.p[i].lo), by_t(t, o.tree.box.p[i].hi));
    } else {
        Rooms box = {0};
        Ids key = {0};
        faces_at(w, &o, &box, &key);
        for (size_t i = 0; i < box.n; i++) G(o.tree.box, i * 2) = box.p[i];
        forks_grown(w, &o.tree);
    }
    return o;
}
Solid3 cut_cube(Cut *w, const D3 t[4]) {
    static const Tri FACES[12] = {{{1, 0, 4}}, {{2, 4, 0}}, {{1, 3, 0}}, {{3, 1, 5}}, {{3, 2, 0}}, {{3, 7, 2}}, {{5, 4, 6}}, {{5, 1, 4}}, {{6, 4, 2}}, {{7, 6, 2}}, {{7, 3, 5}}, {{7, 5, 6}}};
    Solid3 s = cut_none(CUT_FINE);
    for (int i = 0; i < 8; i++) PUSH(w->mem, s.at, by_t(t, d3(i >> 2 & 1, i >> 1 & 1, i & 1)));
    cut_edges(w, &s, FACES, 12);
    cut_named(w, &s);
    cut_box(&s);
    cut_eps(&s, -1.);
    cut_sort(w, &s);
    cut_flat(w, &s);
    return s;
}
double cut_volume(const Solid3 *s) {
    double sum = 0., rest = 0.;
    for (size_t f = 0; f < tris_of(s); f++) {
        if (s->half.p[f * 3].from < 0) continue;
        D3 a = AT(s->at, s->half.p[f * 3].from), b = AT(s->at, s->half.p[f * 3 + 1].from), c = AT(s->at, s->half.p[f * 3 + 2].from);
        double x = ddot(dcross(dsub(b, a), dsub(c, a)), a) / 6., t = sum + x;
        rest += (sum - t) + x;
        sum = t;
    }
    return sum + rest;
}

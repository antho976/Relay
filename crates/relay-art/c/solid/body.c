// A shop of closed bodies: `Shop` of src/solid.rs, and what it reaches of manifold-rust's manifold.rs, manifold_meshgl.rs,
// manifold_boolean.rs and robust/soup.rs.
#include <math.h>
#include "solid/cut.h"

/// A body has its memory to itself, so that it can go before the shop does.
typedef struct { Mem mem; Solid3 s; bool gone; } Held;
typedef struct { Held *held; } Stored;
typedef struct { int32_t id; Mesh mesh; bool cutter; } Came;            // which mesh each id was
LIST(Stored, Storeds);
LIST(Came, Cames);
struct Shop { Mem *mem; unsigned threads; pthread_mutex_t lock; atomic_uint ids; Storeds body; Cames from; };

Shop *shop_open(Mem *mem, unsigned threads) {
    size_t cap = 0;
    Shop *s = mem_grow(mem, NULL, &cap, 1, sizeof *s);
    s->mem = mem;
    s->threads = threads;
    atomic_init(&s->ids, 1);
    if (pthread_mutex_init(&s->lock, NULL)) give_up("no lock to be had");
    return s;
}
void shop_close(Shop *s) {
    for (size_t i = 0; i < s->body.n; i++) if (!s->body.p[i].held->gone) mem_close(&s->body.p[i].held->mem);
    s->body.n = 0;
    pthread_mutex_destroy(&s->lock);
}
static const Solid3 *held(Shop *s, Body b) {
    pthread_mutex_lock(&s->lock);
    Held *h = AT(s->body, b.i).held;
    pthread_mutex_unlock(&s->lock);
    if (h->gone) give_up("a body that was let go");
    return &h->s;
}
static Body keep(Shop *s, const Solid3 *of) {
    size_t cap = 0;
    Held *h = mem_grow(s->mem, NULL, &cap, 1, sizeof *h);
    mem_open(&h->mem);
    h->s = cut_copy(&h->mem, of);
    pthread_mutex_lock(&s->lock);
    Body b = {(uint32_t)s->body.n};
    PUSH(s->mem, s->body, (Stored){h});
    pthread_mutex_unlock(&s->lock);
    return b;
}
void shop_drop(Shop *s, Body b) {
    pthread_mutex_lock(&s->lock);
    Held *h = AT(s->body, b.i).held;
    bool was = h->gone;
    h->gone = true;
    pthread_mutex_unlock(&s->lock);
    if (!was) mem_close(&h->mem);
}

/// One step on bodies, in memory of its own, its answer kept: what breaks in it is a body that says so.
typedef struct Doing { Shop *shop; const Solid3 *a, *b; BodyOp op; int32_t id; D3 way; double at; const Mesh *mesh; bool strict; Solid3 out, other; void (*as)(Cut *w, struct Doing *s); } Doing;
static void one_step(Cut *w, void *of) { Doing *s = of; s->as(w, s); }
static void worked(Shop *shop, Doing *s, Mem *mem) {
    Cut w;
    w.mem = mem;
    w.ids = &shop->ids;
    if (!cut_try(&w, one_step, s)) s->out = s->other = cut_none(CUT_FELL);
}
static Body stepped(Shop *shop, Doing s) {
    Mem own;
    mem_open(&own);
    worked(shop, &s, &own);
    Body b = keep(shop, &s.out);
    mem_close(&own);
    return b;
}

// ---- in
/// What is closed but not everywhere a surface, as the triangles it is: each edge between its ends met as often there as back.
static CutEnd heaped(Cut *w, Solid3 *s, const Tri *tri, const Whence *of, size_t n) {
    Mem *mem = w->mem;
    size_t points = s->at.n;
    Words seen_;
    words_open(&seen_, mem, 6, points);
    Ids one = {0}, first = {0};
    SIZED(mem, one, points);
    for (size_t i = 0; i < points; i++) {
        uint32_t key[6];
        for (int k = 0; k < 3; k++) { double x = s->at.p[i].c[k] == 0. ? 0. : s->at.p[i].c[k]; memcpy(key + k * 2, &x, 8); }
        uint32_t at = words_place(&seen_, key);
        if (at == first.n) PUSH(mem, first, (uint32_t)i);
        one.p[i] = G(first, at);
    }
    Halves h = {0};
    Whences whence = {0};
    Keyeds e = {0}, spare = {0};
    for (size_t f = 0; f < n; f++) {
        uint32_t v[3];
        for (int k = 0; k < 3; k++) v[k] = G(one, tri[f].v[k]);
        if (v[0] == v[1] || v[1] == v[2] || v[2] == v[0] || cut_on_line(s->at.p[tri[f].v[0]], s->at.p[tri[f].v[1]], s->at.p[tri[f].v[2]])) continue;
        for (int k = 0; k < 3; k++) {
            uint32_t a = v[k], b = v[(k + 1) % 3];
            PUSH(mem, e, (Keyed){a < b ? two(a, b) : two(b, a), (uint32_t)h.n});
            PUSH(mem, h, (Half){(int32_t)tri[f].v[k], (int32_t)tri[f].v[(k + 1) % 3], -1});
        }
        PUSH(mem, whence, of[f]);
    }
    if (whence.n < 4) return CUT_NOT_CLOSED;
    sort_keyed(mem, &e, &spare, 1);
    for (size_t from = 0, to; from < e.n; from = to) {
        int64_t more = 0;
        for (to = from; to < e.n && e.p[to].key == e.p[from].key; to++) more += G(one, h.p[e.p[to].v].from) < G(one, h.p[e.p[to].v].to) ? 1 : -1;
        if (more) return CUT_NOT_CLOSED;
        // The last there with the last back.
#define THERE(i) (one.p[h.p[e.p[i].v].from] < one.p[h.p[e.p[i].v].to])
        for (size_t a = to, b = to;;) {
            while (a > from && !THERE(a - 1)) a--;
            while (b > from && THERE(b - 1)) b--;
            if (a == from || b == from) break;
            uint32_t x = e.p[--a].v, y = e.p[--b].v;
            h.p[x].pair = (int32_t)y;
            h.p[y].pair = (int32_t)x;
        }
#undef THERE
    }
    s->half = h;
    s->whence = whence;
    s->flat.n = s->normal.n = 0;
    for (size_t f = 0; f < whence.n; f++) {
        D3 a = G(s->at, h.p[f * 3].from), u = dcross(dsub(G(s->at, h.p[f * 3 + 1].from), a), dsub(G(s->at, h.p[f * 3 + 2].from), a));
        double l = dlen(u);
        PUSH(mem, s->flat, l > 0. ? dper(u, l) : d3(0., 0., 0.));
    }
    s->soup = true;
    return CUT_FINE;
}
static void taken_in(Cut *w, Doing *x) {
    const Mesh *m = x->mesh;
    Mem *mem = w->mem;
    size_t n = m->corners.n / 3;
    x->out = cut_none(x->strict ? CUT_NOT_MANIFOLD : CUT_NOT_CLOSED);
    if (m->at.n < 4 || n < 4) return;
    if (m->at.n > INT32_MAX || m->corners.n > INT32_MAX) { x->out = cut_none(CUT_TOO_LARGE); return; }
    Solid3 s = cut_none(CUT_FINE);
    for (size_t i = 0; i < m->at.n; i++) {
        D3 p = wide(m->at.p[i]);
        if (!triple_ok(p)) { x->out = cut_none(CUT_NOT_FINITE); return; }
        PUSH(mem, s.at, p);
    }
    int32_t id = cut_ids(w, 1);
    Tris tri = {0};
    Whences of = {0};
    for (size_t f = 0; f < n; f++) {
        Tri t = tri_at(m, f);
        for (int k = 0; k < 3; k++) if (t.v[k] >= m->at.n) cut_fell(w);
        if (t.v[0] == t.v[1] || t.v[1] == t.v[2] || t.v[2] == t.v[0]) continue;
        PUSH(mem, tri, t);
        PUSH(mem, of, (Whence){id, x->id, (int32_t)f, (int32_t)f});
    }
    PUSH(mem, s.origins, (Origin){id, x->id});
    for (size_t i = 0; i < of.n; i++) PUSH(mem, s.whence, of.p[i]);
    cut_edges(w, &s, tri.p, tri.n);
    if (!cut_whole(&s)) {
        if (x->strict) return;
        CutEnd bad = heaped(w, &s, tri.p, of.p, tri.n);
        if (bad) { x->out = cut_none(bad); return; }
        cut_box(&s);
        cut_eps(&s, 0.);
        x->out = s;
        return;
    }
    cut_box(&s);
    cut_eps(&s, 0.);
    cut_flat(w, &s);
    cut_clean(w, &s, 0);
    cut_unused(w, &s);
    cut_sort(w, &s);
    x->out = s;
}
Why shop_body(Shop *s, const Mesh *m, bool cutter, const char *what, Body *out) {
    Mem own;
    mem_open(&own);
    Mesh t = solid_plain(s->mem, m, s->threads);
    int32_t id = (int32_t)atomic_fetch_add(&s->ids, 1);
    Doing x = {.mesh = &t, .strict = true, .as = taken_in, .id = id};
    worked(s, &x, &own);
    if (x.out.end || !x.out.half.n) { x.strict = false; worked(s, &x, &own); }
    Why bad = NULL;
    if (x.out.end || !x.out.half.n) {
        Report r = mesh_report(&t, s->threads);
        if (r.leaks && r.open) bad = solid_why(s->mem, "%s is not closed (%zu open edges, the first at [%.3f, %.3f, %.3f]), so it cannot be cut or joined: a lathe closes by beginning and ending at radius 0 (a ring by ending on its first point again), a sheet with thicken(), what else has holes with mend()",
            what, r.open, (double)r.leak.c[0], (double)r.leak.c[1], (double)r.leak.c[2]);
        else bad = solid_why(s->mem, "%s cannot be used as a solid (%s)", what, x.out.end ? cut_name(x.out.end) : "it is so thin for its size that nothing of it is left once points too near to tell apart are made one");
    } else {
        *out = keep(s, &x.out);
        pthread_mutex_lock(&s->lock);
        PUSH(s->mem, s->from, (Came){id, t, cutter});
        pthread_mutex_unlock(&s->lock);
    }
    mem_close(&own);
    return bad;
}

// ---- out
static void simpler(Cut *w, Doing *x) {
    if (x->a->soup) { x->out = cut_none(CUT_NOT_MANIFOLD); return; }
    Solid3 s = cut_copy(w->mem, x->a);
    if (s.half.n) {
        double was = s.tol, tol = x->at == 0. ? was : x->at;
        if (tol > was) { s.tol = tol; cut_flat(w, &s); }
        cut_tidy(w, &s, 0);
        cut_sort(w, &s);
        s.tol = was;
    }
    x->out = s;
}
Why shop_mesh(Shop *shop, Mem *mem, Body b, Mesh *out) {
    const Solid3 *of = held(shop, b);
    if (of->end) return solid_why(mem, "the solids could not be worked (%s)", cut_name(of->end));
    Mem own;
    mem_open(&own);
    // What a cut leaves thinner than a hundredth of a millimetre is not a face.
    Doing x = {.a = of, .at = 1e-5, .as = simpler};
    worked(shop, &x, &own);
    const Solid3 *s = &x.out;
    if (s->end == CUT_FELL) { mem_close(&own); return solid_why(mem, "the solids could not be worked (%s)", cut_name(s->end)); }
    size_t n = tris_of(s);
    Keyeds order = {0}, spare = {0};
    SIZED(&own, order, n);
    for (size_t f = 0; f < n; f++) order.p[f] = (Keyed){s->first >= 0 ? 0 : two((uint32_t)AT(s->whence, f).first ^ 0x80000000u, (uint32_t)AT(s->whence, f).mesh ^ 0x80000000u), (uint32_t)f};
    if (s->first < 0) sort_keyed(&own, &order, &spare, 1);
    V3s at = {0};
    Tris tris = {0};
    V2s uv = {0};
    Floats wear = {0}, inner = {0};
    SIZED(mem, at, s->at.n);
    for (size_t i = 0; i < s->at.n; i++) at.p[i] = v3((float)s->at.p[i].c[0], (float)s->at.p[i].c[1], (float)s->at.p[i].c[2]);
    SIZED(&own, tris, n);
    SIZED(&own, uv, n * 3);
    SIZED(&own, wear, n);
    SIZED(&own, inner, n);
    int32_t run = INT32_MIN;
    Came came = {0};
    bool known = false;
    for (size_t t = 0; t < n; t++) {
        size_t f = order.p[t].v;
        Whence y = AT(s->whence, f);
        if (y.mesh != run) {
            int32_t id = -1;
            run = y.mesh;
            for (size_t i = 0; i < s->origins.n; i++) if (s->origins.p[i].mesh == run) id = s->origins.p[i].first;
            known = false;
            pthread_mutex_lock(&shop->lock);
            for (size_t i = 0; i < shop->from.n && !known; i++) if (shop->from.p[i].id == id) { came = shop->from.p[i]; known = true; }
            pthread_mutex_unlock(&shop->lock);
        }
        Tri v;
        for (size_t k = 0; k < 3; k++) v.v[k] = (uint32_t)AT(s->half, f * 3 + k).from;
        tris.p[t] = v;
        size_t face = (size_t)(y.face >= 0 ? y.face : y.flat);
        if (known && face < faces_of(&came.mesh)) {
            const V2s *u = v2s(&came.mesh, "uv");
            Tri3 on = tri3_at(&came.mesh, face);
            V2 has[3] = {AT(*u, face * 3), AT(*u, face * 3 + 1), AT(*u, face * 3 + 2)};
            for (size_t k = 0; k < 3; k++) uv.p[t * 3 + k] = solid_mix(AT(at, v.v[k]), &on, has);
            wear.p[t] = AT(*f32s(&came.mesh, "wear"), face);
            inner.p[t] = came.cutter ? 1.f : AT(*f32s(&came.mesh, "inner"), face);
        } else {                                                // a plane's cut has no mesh behind it
            for (size_t k = 0; k < 3; k++) uv.p[t * 3 + k] = (V2){{0.f, 0.f}};
            wear.p[t] = 0.f;
            inner.p[t] = 1.f;
        }
    }
    *out = mesh_of_tris(mem, at, tris);
    set_v2(mem, out, "uv", BY_CORNER, uv);
    set_f32(mem, out, "wear", BY_FACE, wear);
    set_f32(mem, out, "inner", BY_FACE, inner);
    mem_close(&own);
    return NULL;
}

// ---- worked
static void two_mixed(Cut *w, Doing *x) { x->out = cut_two(w, x->a, x->b, x->op); }
Body shop_mix(Shop *s, Body a, Body b, BodyOp op) {
    const Solid3 *p = held(s, a), *q = held(s, b);
    return stepped(s, (Doing){.a = p, .b = q, .op = op, .as = two_mixed});
}
Body shop_mix_all(Shop *s, const Body *of, size_t n, BodyOp op) {
    Mem room[2];
    int now = 0;
    mem_open(&room[0]);
    mem_open(&room[1]);
    Doing x = {.op = op, .as = two_mixed, .out = cut_none(CUT_FINE)};
    if (n) x.out = cut_copy(&room[0], held(s, of[0]));
    for (size_t i = 1; i < n; i++) {
        Solid3 so_far = x.out;
        now = 1 - now;
        x.a = &so_far;
        x.b = held(s, of[i]);
        worked(s, &x, &room[now]);
        mem_close(&room[1 - now]);
        mem_open(&room[1 - now]);
    }
    Body b = keep(s, &x.out);
    mem_close(&room[0]);
    mem_close(&room[1]);
    return b;
}

// Sines and their like as the crate has them, which are FreeBSD's: the machine's own may differ in the last bit.
static uint64_t bits64(double x) { uint64_t b; memcpy(&b, &x, 8); return b; }
static uint32_t high(double x) { return (uint32_t)(bits64(x) >> 32); }
#define PI64 3.14159265358979323846
static double sine(double x) {
    if ((high(x) & 0x7fffffffu) < 0x3e500000u) return x;
    double z = x * x, y = z * z;
    double r = 8.33333333332248946124e-03 + z * (-1.98412698298579493134e-04 + z * 2.75573137070700676789e-06) + z * y * (-2.50507602534068634195e-08 + z * 1.58969099521155010221e-10), v = z * x;
    return x + v * (-1.66666666666666324348e-01 + z * r);
}
static double cosine(double x) {
    if ((high(x) & 0x7fffffffu) < 0x3e46a09eu) return 1.;
    double z = x * x, y = z * z;
    double r = z * (4.16666666666666019037e-02 + z * (-1.38888888888741095749e-03 + z * 2.48015872894767294178e-05)) + y * y * (-2.75573143513906633035e-07 + z * (2.08757232129817482790e-09 + z * -1.13596475577881948265e-11));
    double h = 0.5 * z, a = 1. - h;
    return a + (((1. - a) - h) + (z * r - x * 0.));
}
static double sin_deg(double x) {
    if (!isfinite(x)) return NAN;
    if (x < 0.) return -sin_deg(-x);
    double q = rint(x / 90.);
    int64_t quo = q < 9e18 ? (int64_t)q : INT64_MAX;
    double r = x - (double)quo * 90.;
    if (r > 45.) { quo++; r -= 90.; }
    else if (r < -45.) { quo--; r += 90.; }
    else if (r == 45. && quo % 2) { quo++; r = -45.; }
    else if (r == -45. && quo % 2) { quo--; r = 45.; }
    double a = r * PI64 / 180.;
    switch ((quo % 4 + 4) % 4) {
        case 0: return sine(a);
        case 1: return cosine(a);
        case 2: return -sine(a);
        default: return -cosine(a);
    }
}
static double cos_deg(double x) { return sin_deg(x + 90.); }
static double arc_tan(double x) {
    static const double HI[4] = {4.63647609000806093515e-01, 7.85398163397448278999e-01, 9.82793723247329054082e-01, 1.57079632679489655800e+00};
    static const double LO[4] = {2.26987774529616870924e-17, 3.06161699786838301793e-17, 1.39033110312309984516e-17, 6.12323399573676603587e-17};
    static const double A[11] = {3.33333333333329318027e-01, -1.99999999998764832476e-01, 1.42857142725034663711e-01, -1.11111104054623557880e-01, 9.09088713343650656196e-02, -7.69187620504482999495e-02,
        6.66107313738753120669e-02, -5.83357013379057348645e-02, 4.97687799461593236017e-02, -3.65315727442169155270e-02, 1.62858201153657823623e-02};
    uint32_t ix = high(x);
    bool under = ix >> 31;
    ix &= 0x7fffffffu;
    if (ix >= 0x44100000u) { if (isnan(x)) return x; double z = HI[3] + 0x1p-120; return under ? -z : z; }
    int id = -1;
    if (ix < 0x3fdc0000u) { if (ix < 0x3e400000u) return x; }
    else {
        x = fabs(x);
        if (ix < 0x3fe60000u) { id = 0; x = (2. * x - 1.) / (2. + x); }
        else if (ix < 0x3ff30000u) { id = 1; x = (x - 1.) / (x + 1.); }
        else if (ix < 0x40038000u) { id = 2; x = (x - 1.5) / (1. + 1.5 * x); }
        else { id = 3; x = -1. / x; }
    }
    double z = x * x, y = z * z;
    double a = z * (A[0] + y * (A[2] + y * (A[4] + y * (A[6] + y * (A[8] + y * A[10]))))), b = y * (A[1] + y * (A[3] + y * (A[5] + y * (A[7] + y * A[9]))));
    if (id < 0) return x - x * (a + b);
    double o = HI[id] - (x * (a + b) - LO[id] - x);
    return under ? -o : o;
}
static double arc_tan2(double y, double x) {
    if (isnan(x) || isnan(y)) return x + y;
    if (x == 1.) return arc_tan(y);
    bool down = signbit(y), left = signbit(x);
    if (y == 0.) return left ? (down ? -PI64 : PI64) : y;
    if (x == 0.) return down ? -PI64 / 2. : PI64 / 2.;
    uint32_t ix = high(x) & 0x7fffffffu, iy = high(y) & 0x7fffffffu;
    if (ix == 0x7ff00000u) {                  // no length is endless here: it was divided by one
        double q = iy == 0x7ff00000u ? (left ? 3. * PI64 / 4. : PI64 / 4.) : left ? PI64 : 0.;
        return down ? -q : q;
    }
    if (ix + (64u << 20) < iy || iy == 0x7ff00000u) return down ? -PI64 / 2. : PI64 / 2.;
    double z = left && iy + (64u << 20) < ix ? 0. : arc_tan(fabs(y / x));
    const double LOW = 1.2246467991473531772E-16;
    return left ? (down ? (z - LOW) - PI64 : PI64 - (z - LOW)) : down ? -z : z;
}
static D3 by3(const D3 m[3], D3 b) { return dadd(dadd(dmul(m[0], b.c[0]), dmul(m[1], b.c[1])), dmul(m[2], b.c[2])); }
/// All that lies past a plane, as far as there is any of a body.
static Solid3 past(Cut *w, const Room *r, D3 way, double off) {
    D3 n = dunit(way), mid = dmul(dadd(r->hi, r->lo), 0.5), size = dsub(r->hi, r->lo), o[3], t[4];
    double x = mid.c[0] - n.c[0] * off, y = mid.c[1] - n.c[1] * off, z = mid.c[2] - n.c[2] * off;
    double far = sqrt(x * x + y * y + z * z) + 0.5 * sqrt(size.c[0] * size.c[0] + size.c[1] * size.c[1] + size.c[2] * size.c[2]);
    const D3 X = d3(1., 0., 0.), Y = d3(0., 1., 0.), Z = d3(0., 0., 1.), NIL = d3(0., 0., 0.);
    Solid3 s = cut_cube(w, (D3[4]){d3(2., 0., 0.), d3(0., 2., 0.), d3(0., 0., 2.), d3(-1., -1., -1.)});
    s = cut_moved(w, &s, (D3[4]){X, Y, Z, X});
    s = cut_moved(w, &s, (D3[4]){d3(far, 0., 0.), d3(0., far, 0.), d3(0., 0., far), NIL});
    s = cut_moved(w, &s, (D3[4]){X, Y, Z, d3(off, 0., 0.)});
    double up = n.c[2], lean = !isfinite(up) || !(up >= -1. && up <= 1.) ? NAN : up == 1. ? PI64 / 2. : up == -1. ? -(PI64 / 2.) : PI64 / 2. - cut_acos(up);
    double deg_y = -(lean * (180. / PI64)), deg_z = arc_tan2(n.c[1], n.c[0]) * (180. / PI64);
    double sx = sin_deg(0.), cx = cos_deg(0.), sy = sin_deg(deg_y), cy = cos_deg(deg_y), sz = sin_deg(deg_z), cz = cos_deg(deg_z);
    const D3 rx[3] = {X, d3(0., cx, sx), d3(0., -sx, cx)}, ry[3] = {d3(cy, 0., -sy), Y, d3(sy, 0., cy)}, rz[3] = {d3(cz, sz, 0.), d3(-sz, cz, 0.), Z};
    for (int k = 0; k < 3; k++) o[k] = by3(rz, ry[k]);
    for (int k = 0; k < 3; k++) t[k] = by3(o, rx[k]);
    t[3] = NIL;
    return cut_moved(w, &s, t);
}
static void trimmed(Cut *w, Doing *x) {
    x->out = cut_none(CUT_FINE);
    if (!x->a->half.n) return;
    Solid3 side = past(w, &x->a->box, x->way, x->at);
    x->out = cut_two(w, x->a, &side, BODY_KEEP);
}
Body shop_trim(Shop *s, Body b, D3 way, double at) {
    const Solid3 *a = held(s, b);
    return stepped(s, (Doing){.a = a, .way = way, .at = at, .as = trimmed});
}
static void halved(Cut *w, Doing *x) {
    if (x->a->end) { x->out = x->other = cut_none(x->a->end); return; }
    x->out = x->other = cut_none(CUT_FINE);
    if (!x->a->half.n) return;
    Solid3 side = past(w, &x->a->box, x->way, x->at);
    x->out = cut_two(w, x->a, &side, BODY_KEEP);
    x->other = cut_two(w, x->a, &side, BODY_CUT);
}
void shop_split(Shop *s, Body b, D3 way, double at, Body out[2]) {
    Doing x = {.a = held(s, b), .way = way, .at = at, .as = halved};
    Mem own;
    mem_open(&own);
    worked(s, &x, &own);
    out[0] = keep(s, &x.out);
    out[1] = keep(s, &x.other);
    mem_close(&own);
}
LIST(Solid3, Solids);
typedef struct { Doing step; Solids parts; } Apart;
static void taken_apart(Cut *w, Doing *x) {
    Solids *parts = &((Apart *)x)->parts;              // `step` is its first
    const Solid3 *a = x->a;
    Mem *mem = w->mem;
    if (a->soup) { PUSH(mem, *parts, cut_none(CUT_NOT_MANIFOLD)); return; }
    if (!a->at.n) { if (a->end) PUSH(mem, *parts, *a); return; }
    Sets sets = cut_sets(mem, a->at.n);
    for (size_t i = 0; i < a->half.n; i++) if (ahead(a->half.p[i])) cut_unite(w, &sets, (uint32_t)a->half.p[i].from, (uint32_t)a->half.p[i].to);
    Ints of = {0}, local = {0}, face = {0};
    uint32_t n = cut_groups(w, &sets, &of);
    if (n <= 1) { PUSH(mem, *parts, *a); return; }
    Solids s = {0};
    SIZED(mem, s, n);
    FILL(s, cut_none(CUT_FINE));
    SIZED(mem, local, a->at.n);
    size_t faces = tris_of(a);
    SIZED(mem, face, faces);
    for (size_t v = 0; v < a->at.n; v++) {
        Solid3 *o = &G(s, G(of, v));
        local.p[v] = (int32_t)o->at.n;
        PUSH(mem, o->at, a->at.p[v]);
        if (a->normal.n) PUSH(mem, o->normal, G(a->normal, v));
    }
    for (size_t f = 0; f < faces; f++) {
        if (a->half.p[f * 3].from < 0) continue;
        Solid3 *o = &G(s, G(of, a->half.p[f * 3].from));
        face.p[f] = (int32_t)tris_of(o);
        if (a->flat.n == faces) PUSH(mem, o->flat, a->flat.p[f]);
        if (a->whence.n == faces) PUSH(mem, o->whence, a->whence.p[f]);
        for (size_t k = 0; k < 3; k++) PUSH(mem, o->half, a->half.p[f * 3 + k]);
    }
    for (size_t i = 0; i < n; i++) {
        Solid3 *o = &s.p[i];
        if (!o->half.n) continue;
        o->tol = a->tol;
        o->eps = a->eps;                 // untold it is -1, and a body less than a metre long was tidied away whole
        o->first = a->first;
        for (size_t k = 0; k < a->origins.n; k++) PUSH(mem, o->origins, a->origins.p[k]);
        for (size_t e = 0; e < o->half.n; e++) {
            Half *h = &o->half.p[e];
            h->from = G(local, h->from);
            h->to = G(local, h->to);
            if (h->pair >= 0) h->pair = 3 * G(face, h->pair / 3) + h->pair % 3;
        }
        cut_box(o);
        cut_sort(w, o);
        PUSH(mem, *parts, *o);
    }
}
Bodies shop_apart(Shop *s, Mem *mem, Body b) {
    Apart x = {.step = {.a = held(s, b), .as = taken_apart, .out = cut_none(CUT_FINE)}};
    Bodies out = {0};
    Mem own;
    mem_open(&own);
    worked(s, &x.step, &own);
    if (x.step.out.end) { Body bad = keep(s, &x.step.out); PUSH(mem, out, bad); }
    else for (size_t i = 0; i < x.parts.n; i++) { Body part = keep(s, &x.parts.p[i]); PUSH(mem, out, part); }
    mem_close(&own);
    return out;
}
static void hulled(Cut *w, Doing *x) {
    if (!x->a->half.n) x->out = cut_copy(w->mem, x->a);
    else x->out = cut_hull(w, x->a->at);
}
Body shop_hull(Shop *s, Body b) { const Solid3 *a = held(s, b); return stepped(s, (Doing){.a = a, .as = hulled}); }
bool shop_empty(Shop *s, Body b) { return !held(s, b)->half.n; }
double shop_volume(Shop *s, Body b) { return fabs(cut_volume(held(s, b))); }
void shop_box(Shop *s, Body b, D3 *lo, D3 *hi) { const Room *r = &held(s, b)->box; *lo = r->lo; *hi = r->hi; }
V3s shop_points(Shop *s, Mem *mem, Body b) {
    const D3s *at = &held(s, b)->at;
    V3s o = {0};
    SIZED(mem, o, at->n);
    for (size_t i = 0; i < at->n; i++) o.p[i] = v3((float)at->p[i].c[0], (float)at->p[i].c[1], (float)at->p[i].c[2]);
    return o;
}

typedef struct { const Solid3 *s; Mem *mem; const double *z; Flats *out; size_t n; Flags on; struct { uint64_t *p; size_t n, cap; } met; double at; } Slicing;
static double z_of(Cut *w, const Solid3 *s, size_t half) { return G(s->at, G(s->half, half).from).c[2]; }
static void on_slice(Cut *w, void *of, size_t face) {
    Slicing *x = of;
    double lo = INFINITY, hi = -INFINITY;
    for (size_t j = 0; j < 3; j++) { double z = z_of(w, x->s, 3 * face + j); lo = least(lo, z); hi = most(hi, z); }
    if (!(lo <= x->at && hi > x->at)) return;
    PUSH(w->mem, x->met, face);
    G(x->on, face) = 1;
}
static void sliced(Cut *w, void *of) {
    Slicing *x = of;
    const Solid3 *s = x->s;
    SIZED(w->mem, x->on, tris_of(s));
    FILL(x->on, 0);
    for (size_t i = 0; i < x->n; i++) {
        double h = x->at = x->z[i];
        Room q = s->box;
        q.lo.c[2] = q.hi.c[2] = h;
        x->met.n = 0;
        cut_seek(w, &s->tree, &q, on_slice, x);
        sort_numbers(x->met.p, x->met.n);
        Flats out = {0};
        for (size_t m = 0; m < x->met.n; m++) {
            size_t first = (size_t)x->met.p[m], face = first, k = 0;
            if (!G(x->on, first)) continue;
            for (size_t j = 0; j < 3; j++) if (z_of(w, s, 3 * first + j) > h && z_of(w, s, 3 * first + (j + 1) % 3) <= h) { k = (j + 1) % 3; break; }
            D2s l = {0};
            do {
                if (l.n > tris_of(s)) cut_fell(w);
                G(x->on, face) = 0;
                if (G(s->at, G(s->half, 3 * face + k).to).c[2] <= h) k = (k + 1) % 3;
                Half up = G(s->half, 3 * face + k);
                D3 lo = G(s->at, up.from), hi = G(s->at, up.to);
                double a = (h - lo.c[2]) / (hi.c[2] - lo.c[2]);
                PUSH(x->mem, l, (D2){{lo.c[0] * (1. - a) + hi.c[0] * a, lo.c[1] * (1. - a) + hi.c[1] * a}});
                if (up.pair < 0) cut_fell(w);
                face = (size_t)up.pair / 3;
                k = ((size_t)up.pair % 3 + 1) % 3;
            } while (face != first);
            PUSH(x->mem, out, l);
        }
        x->out[i] = out;
    }
}
void shop_slices(Shop *s, Mem *mem, Body b, const double *z, size_t n, Flats *out) {
    Slicing x = {.s = held(s, b), .mem = mem, .z = z, .out = out, .n = n};
    for (size_t i = 0; i < n; i++) out[i] = (Flats){0};
    if (x.s->soup || !x.s->half.n) return;
    Mem own;
    mem_open(&own);
    Cut w;
    w.mem = &own;
    w.ids = &s->ids;
    if (!cut_try(&w, sliced, &x)) for (size_t i = 0; i < n; i++) out[i] = (Flats){0};
    mem_close(&own);
}

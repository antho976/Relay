// See in.h. A model taken apart: the pieces that hang together, how each lies and runs, which are alike, which touch.
#include "beside/in.h"
#include "mesh/bvh.h"

enum { PIECES = 64, OF_ONE = 12, SAMPLES = 1500 };
static float sq(float x) { return x * x; }
static bool sound(V3 p) { return fabsf(p.c[0]) < 1e6f && fabsf(p.c[1]) < 1e6f && fabsf(p.c[2]) < 1e6f; }

// ---- points that are one
typedef struct { int32_t k[4]; uint32_t at; } Cell;
typedef struct { Cell *p; size_t n; } Cells;
static Cells table(Mem *m, size_t many) { size_t n = 64; while (n < many * 2) n *= 2; Cells c = {mem_grow(m, NULL, &(size_t){0}, n, sizeof(Cell)), n}; for (size_t i = 0; i < n; i++) c.p[i].at = UINT32_MAX; return c; }
static Cell *look(Cells *c, const int32_t k[4]) {
    uint64_t h = 1469598103934665603u;
    for (int i = 0; i < 4; i++) h = (h ^ (uint32_t)k[i]) * 1099511628211u;
    size_t i = (h ^ h >> 29) & (c->n - 1);
    while (c->p[i].at != UINT32_MAX && memcmp(c->p[i].k, k, sizeof c->p[i].k)) i = (i + 1) & (c->n - 1);
    return &c->p[i];
}
/// Each point's number once those of one part that lie in one cell are one.
static size_t welded(Mem *own, const V3 *at, const uint32_t *of, size_t n, V3 from, float cell, uint32_t *to) {
    Cells c = table(own, n);
    size_t many = 0;
    for (size_t i = 0; i < n; i++) {
        int32_t k[4] = {0, 0, 0, (int32_t)of[i]};
        for (int q = 0; q < 3; q++) k[q] = (int32_t)withinf(roundf((at[i].c[q] - from.c[q]) / cell), -1e9f, 1e9f);
        Cell *e = look(&c, k);
        if (e->at == UINT32_MAX) { copy(e->k, k, sizeof k); e->at = (uint32_t)many++; }
        to[i] = e->at;
    }
    return many;
}
static uint32_t root(uint32_t *of, uint32_t i) { while (of[i] != i) { of[i] = of[of[i]]; i = of[i]; } return i; }

// ---- how a piece lies
static void ways_of(const V3 *p, size_t n, V3 mid, V3 out[3]) {
    double a[3][3] = {{0}}, v[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    for (size_t i = 0; i < n; i++) { const V3 d = sub(p[i], mid); for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) a[r][c] += (double)d.c[r] * (double)d.c[c]; }
    for (int turn = 0; turn < 24; turn++) for (int r = 0; r < 2; r++) for (int c = r + 1; c < 3; c++) {
        if (fabs(a[r][c]) < 1e-30) continue;
        const double t = 0.5 * atan2(2. * a[r][c], a[c][c] - a[r][r]), co = cos(t), si = sin(t);
        for (int k = 0; k < 3; k++) { const double x = a[k][r], y = a[k][c]; a[k][r] = co * x - si * y; a[k][c] = si * x + co * y; }
        for (int k = 0; k < 3; k++) { const double x = a[r][k], y = a[c][k]; a[r][k] = co * x - si * y; a[c][k] = si * x + co * y; }
        for (int k = 0; k < 3; k++) { const double x = v[k][r], y = v[k][c]; v[k][r] = co * x - si * y; v[k][c] = si * x + co * y; }
    }
    for (int c = 0; c < 3; c++) out[c] = unit(v3((float)v[0][c], (float)v[1][c], (float)v[2][c]));
}
static float boxed(const V3 *p, size_t n, const V3 ax[3], V3 *mid, float half[3]) {
    float lo[3] = {FLT_MAX, FLT_MAX, FLT_MAX}, hi[3] = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
    for (size_t i = 0; i < n; i++) for (int k = 0; k < 3; k++) { const float x = dot(p[i], ax[k]); lo[k] = leastf(lo[k], x); hi[k] = mostf(hi[k], x); }
    *mid = v3(0.f, 0.f, 0.f);
    for (int k = 0; k < 3; k++) { *mid = add(*mid, mul(ax[k], 0.5f * (lo[k] + hi[k]))); half[k] = 0.5f * (hi[k] - lo[k]); }
    const float least_ = 1e-3f * mostf(mostf(half[0], half[1]), half[2]);
    return mostf(half[0], least_) * mostf(half[1], least_) * mostf(half[2], least_);
}
static bool alike(float a, float b, float by) { return fabsf(a - b) <= by * mostf(a, b); }
static void lain(const V3 *p, size_t n, BesidePiece *o) {
    static const V3 WORLD[3] = {{{1.f, 0.f, 0.f}}, {{0.f, 1.f, 0.f}}, {{0.f, 0.f, 1.f}}};
    V3 mid = v3(0.f, 0.f, 0.f), own[3], at[2];
    float half[2][3];
    for (size_t i = 0; i < n; i++) mid = add(mid, mul(p[i], 1.f / (float)n));
    ways_of(p, n, mid, own);
    // The world's own ways where they fit about as tight: a maker thinks in those.
    const float world = boxed(p, n, WORLD, &at[0], half[0]), theirs = boxed(p, n, own, &at[1], half[1]);
    const int k = world > 1.12f * theirs;
    const V3 *ax = k ? own : WORLD;
    int by[3] = {0, 1, 2};
    for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) if (half[k][by[j + 1]] > half[k][by[j]]) { const int t = by[j]; by[j] = by[j + 1]; by[j + 1] = t; }
    // What is turned round a way goes along that, however flat it is; what is as long as wide and high stands up.
    const float *h = half[k];
    const bool flat = alike(h[by[0]], h[by[1]], 0.06f) && !alike(h[by[1]], h[by[2]], 0.06f), cube = alike(h[by[0]], h[by[2]], 0.06f);
    if (flat) { const int t = by[2]; by[2] = by[1]; by[1] = by[0]; by[0] = t; }
    if (cube && !k) { by[0] = 2; by[1] = 0; by[2] = 1; }
    o->mid = at[k];
    for (int i = 0; i < 3; i++) { o->ax[i] = ax[by[i]]; o->half[i] = mostf(h[by[i]], 1e-6f); }
    // Up, to the front, to its left rather than the other way.
    for (int i = 0; i < 3; i++) { int big = 0; for (int c = 1; c < 3; c++) if (fabsf(o->ax[i].c[c]) > fabsf(o->ax[i].c[big])) big = c; if (o->ax[i].c[big] < 0.f) o->ax[i] = mul(o->ax[i], -1.f); }
    o->round = alike(o->half[1], o->half[2], 0.06f);
}
static float along(const BesidePiece *o, V3 p) { return withinf(dot(sub(p, o->mid), o->ax[0]) / (2.f * o->half[0]) + 0.5f, 0.f, 1.f); }
/// How it runs along its first way, by points spread over it.
static void run_of(const V3 *p, size_t n, BesidePiece *o, BesideRun *r) {
    enum { S = BESIDE_SLICES };
    float lo[S][2], hi[S][2];
    size_t in[S] = {0};
    memset(r, 0, sizeof *r);
    r->bend = -1.f;
    for (int s = 0; s < S; s++) for (int c = 0; c < 2; c++) { lo[s][c] = FLT_MAX; hi[s][c] = -FLT_MAX; }
    for (size_t i = 0; i < n; i++) {
        const size_t s = place((double)(along(o, p[i]) * ((float)S - 0.001f)));
        for (int c = 0; c < 2; c++) { const float x = dot(sub(p[i], o->mid), o->ax[c + 1]); lo[s][c] = leastf(lo[s][c], x); hi[s][c] = mostf(hi[s][c], x); }
        in[s]++;
    }
    int was = -1;
    for (int s = 0; s < S; s++) {
        if (in[s] < 4) continue;
        const float x = 0.5f * (lo[s][0] + hi[s][0]), y = 0.5f * (lo[s][1] + hi[s][1]);
        r->mid[s] = v3(0.f, x, y);
        r->out[s] = mostf(hi[s][0] - lo[s][0], hi[s][1] - lo[s][1]) * 0.5f;
        for (int q = was + 1; q < s; q++) { const float t = was < 0 ? 1.f : (float)(q - was) / (float)(s - was); r->mid[q] = was < 0 ? r->mid[s] : lerp(r->mid[was], r->mid[s], t); r->out[q] = was < 0 ? r->out[s] : r->out[was] + (r->out[s] - r->out[was]) * t; }
        was = s;
    }
    if (was < 0) return;
    for (int q = was + 1; q < S; q++) { r->mid[q] = r->mid[was]; r->out[q] = r->out[was]; }
    // How far its middle leaves the line from one end to the other.
    float far = 0.f, wide_ = 0.f;
    for (int s = 0; s < S; s++) { far = mostf(far, len(sub(r->mid[s], lerp(r->mid[0], r->mid[S - 1], (float)s / (float)(S - 1))))); wide_ = mostf(wide_, r->out[s]); }
    o->bent = far / (2.f * o->half[0]);
    // Where it turns off: as far as it goes straight on from an end, and then plainly not.
    for (int end = 0; end < 2; end++) {
#define MID(s) (r->mid[end ? S - 1 - (s) : (s)])
        int k = 2;
        for (; k < S; k++) {
            const V3 step = mul(sub(MID(k - 1), MID(0)), 1.f / (float)(k - 1));
            const V3 at = add(MID(0), mul(step, (float)k));
            if (len(sub(MID(k), at)) > 0.3f * mostf(o->thick, 0.02f * o->half[0])) break;
        }
        float off = 0.f;
        const V3 step = mul(sub(MID(k - 1), MID(0)), 1.f / (float)(k - 1));
        for (int s = k; s < S; s++) off = mostf(off, len(sub(MID(s), add(MID(0), mul(step, (float)s)))));
        if (k < S && k > S / 4 && off > 1.5f * o->thick) { const float t = ((float)k - 0.5f) / (float)(S - 1); r->bend = end ? 1.f - t : t; break; }
#undef MID
    }
    // Its ends, and between them where it is widest and narrowest.
    r->knot[0] = 0.f;
    r->knots = 1;
    if (!o->rod) {
        float even[S];
        for (int s = 0; s < S; s++) even[s] = s && s + 1 < S ? 0.25f * (r->out[s - 1] + r->out[s + 1]) + 0.5f * r->out[s] : r->out[s];
        const float least_ = 0.1f * wide_;
        int from = 0, best = 0, up = 0;
        for (int s = 1; s < S && r->knots + 1 < BESIDE_KNOTS; s++) {
            if (!up) { if (fabsf(even[s] - even[from]) > least_) { up = even[s] > even[from] ? 1 : -1; best = s; } continue; }
            if ((float)up * (even[s] - even[best]) > 0.f) { best = s; continue; }
            if ((float)up * (even[best] - even[s]) > least_) {
                const float t = (float)best / (float)(S - 1);
                if (t > 0.06f && t < 0.94f) { r->turn[r->knots] = (int8_t)up; r->knot[r->knots++] = t; }
                up = -up;
                best = s;
            }
        }
    }
    r->knot[r->knots++] = 1.f;
    // And between two of those wherever it goes least straight from one to the other.
    while (!o->rod && r->knots < BESIDE_KNOTS) {
        size_t in = 0;
        float most_ = 0.06f * wide_, at = 0.f;
        for (size_t k = 0; k + 1 < r->knots; k++) {
            const float a = r->knot[k], b = r->knot[k + 1];
            const float from = r->out[place((double)(a * (float)(S - 1) + 0.5f))], to = r->out[place((double)(b * (float)(S - 1) + 0.5f))];
            for (int s = 0; s < S; s++) {
                const float t = (float)s / (float)(S - 1);
                if (t < a + 0.11f || t > b - 0.11f) continue;
                const float off = fabsf(r->out[s] - (from + (to - from) * (t - a) / (b - a)));
                if (off > most_) { most_ = off; at = t; in = k + 1; }
            }
        }
        if (!in) break;
        for (size_t k = r->knots; k > in; k--) { r->knot[k] = r->knot[k - 1]; r->turn[k] = r->turn[k - 1]; }
        r->knot[in] = at;
        r->turn[in] = 0;
        r->knots++;
    }
}

// ---- names
static bool number_or(char c) { return (c >= '0' && c <= '9') || c == '#' || c == '_' || c == '.' || c == '-' || c == ' '; }
/// `leg_l`, `leg#2`, `Wheel_FL` without what tells them apart.
static size_t stem(const char *n) {
    static const char *const SIDES[] = {"left", "right", "front", "back", "fl", "fr", "bl", "br", "rl", "rr", "l", "r"};
    size_t k = strlen(n);
    for (int turn = 0; turn < 3; turn++) {
        while (k > 1 && number_or(n[k - 1])) k--;
        for (size_t i = 0; i < sizeof SIDES / sizeof *SIDES; i++) { const size_t s = strlen(SIDES[i]); if (k > s + 2 && n[k - s - 1] == '_' && !strncasecmp(n + k - s, SIDES[i], s)) { k -= s + 1; break; } }
    }
    return k;
}
static bool same_size(const BesidePiece *a, const BesidePiece *b) { return alike(a->half[0], b->half[0], 0.04f) && alike(a->half[1], b->half[1], 0.06f) && alike(a->half[2], b->half[2], 0.06f); }
static const char *many_(Mem *m, const char *n, size_t k, size_t many) {
    const size_t s = strlen(n);
    if (n[k - 1] == 's' || n[k - 1] == 'S') return ask_say(m, "the %zu %.*s", many, (int)k, n);
    (void)s;
    return ask_say(m, "the %zu %.*ss", many, (int)k, n);
}
static void things_of(Mem *m, const BodyOf *b, BesideModel *o, const Ids *of_part, float side) {
    const size_t n = o->pieces.n;
    Flags taken = {0};
    SIZED(m, taken, n);
    FILL(taken, 0);
#define NAME(i) (AT(b->parts, AT(o->pieces, i).part).name)
    for (size_t i = 0; i < n; i++) {
        if (taken.p[i] || o->pieces.p[i].thing == UINT32_MAX) continue;
        BesideThing t = {0};
        const char *name = *NAME(i) ? NAME(i) : "it";
        const size_t k = stem(name);
        for (size_t j = i; j < n; j++) {
            const char *other = NAME(j);
            if (o->pieces.p[j].thing == UINT32_MAX || !same_size(&o->pieces.p[i], &o->pieces.p[j]) || !(o->pieces.p[i].part == o->pieces.p[j].part || (stem(other) == k && !strncmp(other, name, k)))) continue;
            PUSH(m, t.of, (uint32_t)j);
            t.area += o->pieces.p[j].area;
            taken.p[j] = 1;
        }
        const BesidePiece *p = &o->pieces.p[i];
        const bool lone = AT(*of_part, p->part) == 1;
        t.many = t.of.n > 1;
        // One of several of a part says how long it is, so that it is known.
        const char *size = ask_say(m, "%s long", differ_length(m, side, 2.f * mostf(mostf(p->half[0], p->half[1]), p->half[2])));
        if (t.many && AT(*of_part, p->part) == t.of.n) t.name = many_(m, name, strlen(name), t.of.n);
        else if (t.many && lone) t.name = many_(m, name, k, t.of.n);
        else if (t.many) t.name = ask_say(m, "%s (the %zu pieces %s)", name, t.of.n, size);
        else t.name = lone ? name : ask_say(m, "%s (the piece %s)", name, size);
        PUSH(m, o->things, t);
    }
    // Each of several by itself too.
    for (size_t q = 0, all = o->things.n; q < all; q++) {
        if (!o->things.p[q].many || o->things.p[q].of.n > 8) continue;
        for (size_t j = 0; j < o->things.p[q].of.n; j++) {
            const uint32_t i = o->things.p[q].of.p[j];
            const V3 c = o->pieces.p[i].mid;
            BesideThing t = {.area = o->pieces.p[i].area};
            PUSH(m, t.of, i);
            t.name = AT(*of_part, o->pieces.p[i].part) == 1 ? NAME(i) : ask_say(m, "one of %s, at [%.3g, %.3g, %.3g]", o->things.p[q].name, (double)c.c[0], (double)c.c[1], (double)c.c[2]);
            PUSH(m, o->things, t);
        }
    }
#undef NAME
}

/// Which pieces touch, and where: a few hundred places of one held against the triangles of the other.
static void touching(Mem *m, Mem *own, const Tri3s *tris, const V3s *spots, BesideModel *o) {
    const size_t n = o->pieces.n;
    const float near = 0.02f * o->reach;
    Bvh *tree = mem_grow(own, NULL, &(size_t){0}, n + 1, sizeof *tree);
    Box3 *box = mem_grow(own, NULL, &(size_t){0}, n + 1, sizeof *box);
    for (size_t i = 0; i < n; i++) { tree[i] = bvh_on(own, tris[i], 1); box[i] = bvh_box(&tree[i]); }
    for (size_t i = 0; i < n; i++) for (size_t j = i + 1; j < n; j++) {
        bool far = false;
        for (int c = 0; c < 3; c++) far |= box[i].lo.c[c] > box[j].hi.c[c] + near || box[j].lo.c[c] > box[i].hi.c[c] + near;
        if (far) continue;
        float d[2][256], best = near;
        size_t many[2];
        for (int k = 0; k < 2; k++) {
            const V3s *s = &spots[k ? j : i];
            const size_t step = 1 + s->n / 256;
            many[k] = 0;
            for (size_t q = 0; q < s->n && many[k] < 256; q += step) { Near at; const float x = bvh_nearest(&tree[k ? i : j], s->p[q], near, &at) ? at.d : FLT_MAX; SPOT(d[k], many[k]++) = x; best = leastf(best, x); }
        }
        if (!(best < near)) continue;
        V3 sum = v3(0.f, 0.f, 0.f);
        float w = 0.f;
        for (int k = 0; k < 2; k++) { const V3s *s = &spots[k ? j : i]; const size_t step = 1 + s->n / 256; for (size_t q = 0; q < many[k]; q++) if (d[k][q] < best + 0.25f * near) { sum = add(sum, s->p[q * step]); w += 1.f; } }
        PUSH(m, o->touch, ((BesideTouch){(uint32_t)i, (uint32_t)j, mul(sum, 1.f / w)}));
    }
    for (size_t i = 0; i < o->touch.n; i++) for (int k = 0; k < 2; k++) { BesidePiece *p = &AT(o->pieces, k ? o->touch.p[i].b : o->touch.p[i].a); const float t = along(p, o->touch.p[i].at); p->low |= t < 0.2f; p->high |= t > 0.8f; }
}

/// Every edge once, with what is on both sides of it.
static Ids seams_of(Mem *m, Mem *own, const Ids *corners, size_t points) {
    Ids out = {0}, first = {0}, next = {0};
    SIZED(own, first, points);
    FILL(first, UINT32_MAX);
    for (size_t i = 0; i < corners->n; i++) {
        const size_t t = i / 3;
        const uint32_t a = corners->p[i], b = AT(*corners, t * 3 + (i + 1) % 3), lo = a < b ? a : b, hi = a < b ? b : a;
        uint32_t e = AT(first, lo);
        while (e != UINT32_MAX && (AT(out, e * 4 + 1) != hi || AT(out, e * 4 + 3) != UINT32_MAX)) e = AT(next, e);
        if (e != UINT32_MAX) { out.p[e * 4 + 3] = (uint32_t)t; continue; }
        PUSH(own, next, first.p[lo]);
        first.p[lo] = (uint32_t)(out.n / 4);
        PUSH(m, out, lo);
        PUSH(m, out, hi);
        PUSH(m, out, (uint32_t)t);
        PUSH(m, out, UINT32_MAX);
    }
    return out;
}
/// What the holes of each piece hold, were each shut from its rim to its middle: a handle that ends open in the wall it stands on has no other volume. Six times as much, about `mid` of its piece.
static double shut(Mem *own, const BesideModel *o, size_t of, V3 mid) {
    Ids by = {0}, many = {0};
    V3s sum = {0};
    const size_t n = o->mesh.at.n;
    SIZED(own, by, n);
    SIZED(own, many, n);
    SIZED(own, sum, n);
    FILL(many, 0);
    FILL(sum, ((V3){{0.f, 0.f, 0.f}}));
    for (size_t i = 0; i < n; i++) by.p[i] = (uint32_t)i;
#define TOP(x_) ({ uint32_t q_ = (x_); while (AT(by, q_) != q_) { by.p[q_] = AT(by, by.p[q_]); q_ = by.p[q_]; } q_; })
#define OPEN(e) (o->edges.p[(e) + 3] == UINT32_MAX && AT(o->piece, o->edges.p[e]) == of)
    for (size_t e = 0; e + 3 < o->edges.n; e += 4) if (OPEN(e)) { const uint32_t a = TOP(o->edges.p[e]), b = TOP(o->edges.p[e + 1]); by.p[a] = b; }
    for (size_t e = 0; e + 3 < o->edges.n; e += 4) if (OPEN(e)) { const uint32_t a = TOP(o->edges.p[e]); many.p[a] += 2; sum.p[a] = add(sum.p[a], add(AT(o->mesh.at, o->edges.p[e]), AT(o->mesh.at, o->edges.p[e + 1]))); }
    double out = 0.;
    for (size_t e = 0; e + 3 < o->edges.n; e += 4) {
        if (!OPEN(e)) continue;
        const uint32_t top = TOP(o->edges.p[e]), *c = SPAN(o->mesh.corners, (size_t)o->edges.p[e + 2] * 3, 3);
        uint32_t a = o->edges.p[e], b = o->edges.p[e + 1];
        // The way its own face goes along it, turned round.
        for (int k = 0; k < 3; k++) if (c[k] == a && c[(k + 1) % 3] == b) { const uint32_t t = a; a = b; b = t; break; }
        const V3 middle = mul(sum.p[top], 1.f / (float)many.p[top]);
        out += (double)dot(sub(middle, mid), cross(sub(o->mesh.at.p[a], mid), sub(o->mesh.at.p[b], mid)));
    }
#undef OPEN
#undef TOP
    return out;
}
/// Fire and what else shines by itself and is seen through: where it ends is nowhere, and never twice the same.
bool differ_airy(const BodyOf *b, uint32_t part) {
    const char *mat = AT(b->parts, part).mat;
    for (size_t i = 0; mat && i < b->looks.n; i++) { const Material *k = &b->looks.p[i]; if (k->name && !strcmp(k->name, mat)) return k->holes == HOLES_BLEND && (k->emit.c[0] > 0.f || k->emit.c[1] > 0.f || k->emit.c[2] > 0.f || k->water); }
    return false;
}
BesideModel differ_model(Mem *m, const BodyOf *b, const Mesh *s, unsigned threads) {
    BesideModel o = {.reach = 1.f};
    Mem own;
    mem_open(&own);
    (void)threads;
    const size_t faces = s->corners.n / 3;
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    Ids tris = {0}, part = {0}, id = {0}, of = {0}, piece = {0};
    V3s at = {0};
    for (size_t t = 0; t < faces && t < b->part.n; t++) {
        const Tri3 q = review_tri(s, t);
        if (!sound(q.p[0]) || !sound(q.p[1]) || !sound(q.p[2]) || b->part.p[t] >= b->parts.n) continue;
        PUSH(&own, tris, (uint32_t)t);
        for (int k = 0; k < 3; k++) { PUSH(&own, at, q.p[k]); PUSH(&own, part, b->part.p[t]); lo = lower(lo, q.p[k]); hi = upper(hi, q.p[k]); }
    }
    if (!tris.n) { mem_close(&own); return o; }
    o.reach = mostf(0.5f * len(sub(hi, lo)), 1e-6f);
    // What hangs together, part by part.
    SIZED(&own, id, at.n);
    const size_t points = welded(&own, at.p, part.p, at.n, lo, 2e-5f * o.reach, id.p);
    SIZED(&own, of, points);
    for (size_t i = 0; i < points; i++) of.p[i] = (uint32_t)i;
    for (size_t t = 0; t < tris.n; t++) for (size_t k = 1; k < 3; k++) { const uint32_t x = root(of.p, id.p[t * 3]), y = root(of.p, id.p[t * 3 + k]); if (x != y) of.p[y] = x; }
    typedef struct { uint32_t root, part; float area; uint32_t to; } Lump;
    struct { Lump *p; size_t n, cap; } lumps = {0};
    Ids lump = {0}, known = {0};
    SIZED(&own, known, points);
    FILL(known, UINT32_MAX);
    SIZED(&own, lump, tris.n);
    Floats area = {0};
    float whole_ = 0.f;
    SIZED(&own, area, tris.n);
    for (size_t t = 0; t < tris.n; t++) {
        const uint32_t r = root(of.p, id.p[t * 3]);
        if (known.p[r] == UINT32_MAX) { known.p[r] = (uint32_t)lumps.n; PUSH(&own, lumps, ((Lump){r, part.p[t * 3], 0.f, UINT32_MAX})); }
        area.p[t] = 0.5f * len(cross(sub(at.p[t * 3 + 1], at.p[t * 3]), sub(at.p[t * 3 + 2], at.p[t * 3])));
        lump.p[t] = known.p[r];
        lumps.p[lump.p[t]].area += area.p[t];
        whole_ += area.p[t];
    }
    // The large ones of each part are pieces; the small rest of it is one, which nothing is said of.
    Ids many = {0};
    SIZED(&own, many, b->parts.n);
    FILL(many, 0);
    for (size_t i = 0; i < b->parts.n && o.pieces.n + 2 < PIECES; i++) {
        size_t n = 0;
        float all = 0.f, big = 0.f;
        for (size_t l = 0; l < lumps.n; l++) if (lumps.p[l].part == i) { n++; all += lumps.p[l].area; }
        if (!n) continue;
        const float least_ = n > 1 ? mostf(0.02f * all, 0.002f * whole_) : 0.f;
        Ids large = {0};
        for (size_t l = 0; l < lumps.n; l++) if (lumps.p[l].part == i && lumps.p[l].area >= least_) { PUSH(&own, large, (uint32_t)l); big += lumps.p[l].area; }
        // Leaves, rivets, planks by the dozen: together they are what the maker calls it.
        const bool one = large.n > OF_ONE || big < 0.7f * all || !large.n || o.pieces.n + large.n + 1 >= PIECES;
        uint32_t rest = UINT32_MAX;
        for (size_t l = 0; l < lumps.n; l++) {
            Lump *x = &lumps.p[l];
            if (x->part != i) continue;
            const bool own_ = !one && x->area >= least_;
            if (own_ || rest == UINT32_MAX) {
                x->to = (uint32_t)o.pieces.n;
                PUSH(m, o.pieces, ((BesidePiece){.part = (uint32_t)i, .thing = own_ || one ? 0 : UINT32_MAX}));
                if (!own_) rest = x->to; else many.p[i]++;
                if (one) many.p[i] = 1;
            } else x->to = rest;
            o.pieces.p[x->to].area += x->area;
        }
    }
    SIZED(m, o.soft, o.pieces.n);
    for (size_t i = 0; i < o.soft.n; i++) o.soft.p[i] = differ_airy(b, o.pieces.p[i].part);
    SIZED(&own, piece, tris.n);
    for (size_t t = 0; t < tris.n; t++) { const uint32_t to = lumps.p[lump.p[t]].to; piece.p[t] = to == UINT32_MAX ? (uint32_t)o.pieces.n - 1 : to; }
    // ---- light enough to be drawn again and again
    Ids by = {0}, few = {0};
    SIZED(&own, by, at.n);
    SIZED(&own, few, at.n);
    for (size_t i = 0; i < at.n; i++) by.p[i] = piece.p[i / 3];
    const size_t n = welded(&own, at.p, by.p, at.n, lo, tris.n > 40000 ? o.reach / 260.f : 2e-5f * o.reach, few.p);
    SIZED(m, o.mesh.at, n);
    SIZED(m, o.piece, n);
    SIZED(m, o.way, n);
    FILL(o.way, ((V3){{0.f, 0.f, 0.f}}));
    for (size_t i = at.n; i-- > 0;) { o.mesh.at.p[few.p[i]] = at.p[i]; o.piece.p[few.p[i]] = by.p[i]; }
    PUSH(m, o.mesh.from, 0u);
    for (size_t t = 0; t < tris.n; t++) {
        const uint32_t *c = &few.p[t * 3];
        if (c[0] == c[1] || c[1] == c[2] || c[0] == c[2]) continue;
        const V3 *p = o.mesh.at.p, w = cross(sub(p[c[1]], p[c[0]]), sub(p[c[2]], p[c[0]]));
        for (int k = 0; k < 3; k++) { PUSH(m, o.mesh.corners, c[k]); o.way.p[c[k]] = add(o.way.p[c[k]], w); }
        PUSH(m, o.mesh.from, (uint32_t)o.mesh.corners.n);
        PUSH(m, o.from, tris.p[t]);
    }
    for (size_t i = 0; i < n; i++) o.way.p[i] = unit(o.way.p[i]);
    o.edges = seams_of(m, &own, &o.mesh.corners, n);
    // ---- how each lies
    Tri3s *list = mem_grow(&own, NULL, &(size_t){0}, o.pieces.n + 1, sizeof *list);
    V3s *spots = mem_grow(&own, NULL, &(size_t){0}, o.pieces.n + 1, sizeof *spots);
    for (size_t t = 0; t < tris.n; t++) PUSH(&own, AT(((struct { Tri3s *p; size_t n; }){list, o.pieces.n}), piece.p[t]), ((Tri3){{at.p[t * 3], at.p[t * 3 + 1], at.p[t * 3 + 2]}}));
    SIZED(m, o.runs, o.pieces.n);
    for (size_t i = 0; i < o.pieces.n; i++) {
        BesidePiece *p = &o.pieces.p[i];
        const BodySpots sown = review_sprinkle(&own, list[i].p, list[i].n, SAMPLES);
        const size_t step = 1 + list[i].n / 4000;
        for (size_t q = 0; q < sown.n; q++) PUSH(&own, spots[i], sown.p[q].at);
        const size_t even = spots[i].n;
        for (size_t q = 0; q < list[i].n; q += step) for (int k = 0; k < 3; k++) PUSH(&own, spots[i], list[i].p[q].p[k]);
        lain(spots[i].p, spots[i].n, p);
        // Its lying is told by even points, its size by all.
        (void)even;
        double volume = 0.;
        const V3 mid = p->mid;
        for (size_t q = 0; q < list[i].n; q++) { const Tri3 *x = &list[i].p[q]; volume += (double)dot(sub(x->p[0], mid), cross(sub(x->p[1], mid), sub(x->p[2], mid))) / 6.; }
        if (o.pieces.n < 200) volume += shut(&own, &o, i, mid) / 6.;
        p->thick = p->area > 0.f ? (float)(2. * fabs(volume)) / p->area : 0.f;
        // As long as it is by what it holds and how much skin it has: a rod is many times as long as thick, however it goes.
        const float long_ = volume != 0. ? sq(p->area) / (float)(12.5663706 * fabs(volume)) : 0.f;
        p->rod = p->thick > 0.f && long_ > 1.6f * p->half[0] && long_ > 9.f * p->thick;
        run_of(spots[i].p, spots[i].n, p, &o.runs.p[i]);
        // A straight one is as wide as it is thick, and is told by that; what is thin all round a middle line, a shade, a seat, is no rod.
        p->rod = p->rod && p->half[0] > p->half[1] && p->bent > 0.04f && p->bent * 2.f * p->half[0] > 0.8f * p->thick;
        if (p->rod) { o.runs.p[i].knots = 2; o.runs.p[i].knot[1] = 1.f; }
    }
    touching(m, &own, list, spots, &o);
    things_of(m, b, &o, &many, 2.f * o.reach);
    mem_close(&own);
    return o;
}

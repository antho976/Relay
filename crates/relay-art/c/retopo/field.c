// Which way rows of faces go over a skin, and where they lie: the two fields of "Instant Field-Aligned Meshes" (Jakob, Tarini, Panozzo, Sorkine-Hornung, 2015),
// found from coarse to fine, each point by those round it. Written anew for this tool: rows of another width from place to place, lines the rows lie on.
#include "retopo/in.h"

static V3 flat_on(V3 v, V3 n) { return sub(v, mul(n, dot(v, n))); }

// ---- how round it is: what turns the skin's way as one goes along it, a table of three by three
typedef struct { float m[6]; } Turning;     // xx yy zz xy xz yz
LIST(Turning, Turnings);
static V3 turned_by(const Turning *t, V3 v) {
    const float *m = t->m;
    return v3(m[0] * v.c[0] + m[3] * v.c[1] + m[4] * v.c[2], m[3] * v.c[0] + m[1] * v.c[1] + m[5] * v.c[2], m[4] * v.c[0] + m[5] * v.c[1] + m[2] * v.c[2]);
}
static Turning turning_of(V3 x, V3 y, float a, float b, float c) {      // a xx + b (xy + yx) + c yy
    Turning t;
    static const int R[6] = {0, 1, 2, 0, 0, 1}, C[6] = {0, 1, 2, 1, 2, 2};
    for (int i = 0; i < 6; i++) t.m[i] = a * x.c[R[i]] * x.c[C[i]] + b * (x.c[R[i]] * y.c[C[i]] + y.c[R[i]] * x.c[C[i]]) + c * y.c[R[i]] * y.c[C[i]];
    return t;
}
typedef struct { const RetopoWeave *w; V3s n, eased; Turnings was, to; Flags known, sharp, middle; float edge; } Rounds;
static void ease_ways(void *of, size_t from, size_t to) {
    Rounds *r = of;
    Mem own;
    mem_open(&own);
    RetopoWeave w = *r->w;
    w.mem = &own;
    Ids near = {0};
    for (size_t i = from; i < to; i++) {
        V3 s = mul(AT(r->n, i), 2.f);
        retopo_round(&w, (uint32_t)i, &near);
        // Over a crease the skin looks another way, and that is no roundness.
        for (size_t j = 0; j < near.n; j++) if (!AT(r->sharp, i) && !AT(r->sharp, near.p[j])) s = add(s, AT(r->n, near.p[j]));
        for (int k = 0; k < 3; k++) if (AT(r->middle, i) >> k & 1) s.c[k] = 0.f;
        AT(r->eased, i) = unit(s);
    }
    mem_close(&own);
}
static void round_some(void *of, size_t from, size_t to) {
    Rounds *r = of;
    Mem own;
    mem_open(&own);
    RetopoWeave w = *r->w;
    w.mem = &own;
    Ids near = {0};
    for (size_t i = from; i < to; i++) {
        AT(r->was, i) = (Turning){{0.f}};
        AT(r->known, i) = 0;
        if (!AT(w.of, i).n || AT(r->sharp, i)) continue;
        const V3 n = AT(r->n, i), x = any_across(n), y = cross(n, x), p = AT(w.p, i);
        // The nearest table, by least squares, that says how the skin's way changes toward each neighbour.
        double aa = 0., ab = 0., bb = 0., bc = 0., cc = 0., ra = 0., rb = 0., rc = 0.;
        int many = 0;
        retopo_round(&w, (uint32_t)i, &near);
        for (size_t j = 0; j < near.n; j++) {
            if (AT(r->sharp, near.p[j])) continue;
            // On a middle its other half looks as this one does, mirrored.
            for (int side = 0; side < 8; side++) {
                if (side & ~AT(r->middle, i)) continue;
                V3 d = sub(AT(w.p, near.p[j]), p), dn = sub(AT(r->n, near.p[j]), n);
                for (int k = 0; k < 3; k++) if (side >> k & 1) { d.c[k] = -d.c[k]; dn.c[k] = -dn.c[k]; }
                const double u = (double)dot(d, x), v = (double)dot(d, y), nu = (double)dot(dn, x), nv = (double)dot(dn, y);
                aa += u * u; ab += u * v; bb += u * u + v * v; bc += u * v; cc += v * v;
                ra += u * nu; rb += v * nu + u * nv; rc += v * nv;
                many++;
            }
        }
        if (many < 3) continue;
        const double e = (aa + cc) * 1e-2;
        aa += e; bb += e; cc += e;
        const double det = aa * (bb * cc - bc * bc) - ab * ab * cc;
        if (!(fabs(det) > 1e-300)) continue;
        const double a = (ra * (bb * cc - bc * bc) - ab * (rb * cc - bc * rc)) / det, b = (aa * (rb * cc - bc * rc) - ab * ra * cc) / det, c = (aa * (bb * rc - bc * rb) - ab * (ab * rc) + ra * (ab * bc)) / det;
        AT(r->was, i) = turning_of(x, y, (float)a, (float)b, (float)c);
        AT(r->known, i) = 1;
    }
    mem_close(&own);
}
static void ease_rounds(void *of, size_t from, size_t to) {
    Rounds *r = of;
    Mem own;
    mem_open(&own);
    RetopoWeave w = *r->w;
    w.mem = &own;
    Ids near = {0};
    for (size_t i = from; i < to; i++) {
        Turning s = {{0.f}};
        float sum = 0.f;
        retopo_round(&w, (uint32_t)i, &near);
        for (size_t j = 0; j <= near.n; j++) {
            const size_t k = j < near.n ? near.p[j] : i;
            if (!AT(r->known, k) || dot(AT(r->n, k), AT(r->n, i)) < .3f) continue;
            for (int c = 0; c < 6; c++) s.m[c] += AT(r->was, k).m[c];
            sum += 1.f;
        }
        for (int c = 0; c < 6; c++) s.m[c] = sum > 0.f ? s.m[c] / sum : 0.f;
        AT(r->to, i) = s;
    }
    mem_close(&own);
}
/// The two ways a skin is roundest and flattest at a point: how round along `x`, which is set, and across it.
static void roundest(const Turning *t, V3 n, V3 *x, float *most_, float *least_) {
    const V3 u = any_across(n), v = cross(n, u), tu = turned_by(t, u), tv = turned_by(t, v);
    const float a = dot(u, tu), b = dot(u, tv), c = dot(v, tv), half = (a + c) / 2.f, d = sqrtf((a - c) * (a - c) / 4.f + b * b);
    const float ang = .5f * atan2f(2.f * b, a - c), hi = half + d, lo = half - d;
    *x = add(mul(u, cosf(ang)), mul(v, sinf(ang)));
    *most_ = hi;
    *least_ = lo;
    if (fabsf(lo) > fabsf(hi)) { *x = cross(n, *x); *most_ = lo; *least_ = hi; }
}
/// How the skin looks at each point, on a middle as if its other half were there.
static V3s ways_with(Mem *mem, const RetopoForm *f, const RetopoWeave *w, Flags *sharp, Flags *middle) {
    V3s n = retopo_ways(mem, w);
    *sharp = flags(mem, n.n);
    *middle = flags(mem, n.n);
    for (size_t i = 0; i < n.n; i++) {
        const int on = retopo_middles(f, w, i);
        AT(*middle, i) = (uint8_t)on;
        AT(*sharp, i) = AT(w->line, i).n && !on;
        if (!on) continue;
        V3 v = AT(n, i);
        for (int k = 0; k < 3; k++) if (on >> k & 1) v.c[k] = 0.f;
        v = unit(v);
        if (dot(v, v) > .5f) AT(n, i) = v;
    }
    return n;
}
static double faces_for(const Floats *area, const Floats *rel, const Floats *round_, const Floats *times, float base, Floats *size) {
    double sum = 0.;
    for (size_t i = 0; i < area->n; i++) {
        // However few there are, a limb is not to have fewer than six rows round it, as far as a third of the usual width does it.
        const float round_most = 1.05f / mostf(round_->p[i], 1e-6f), s = mostf(leastf(base * rel->p[i], round_most), base * .3f) * times->p[i];
        AT(*size, i) = s;
        sum += (double)AT(*area, i) / ((double)s * (double)s);
    }
    return sum;
}
void retopo_sizes(Mem *mem, const RetopoForm *f, const RetopoWeave *w, const RetopoAsk *ask, double quads, Floats *size, V3s *bends) {
    const size_t n = w->p.n;
    Rounds r = {.w = w, .known = flags(mem, n)};
    r.n = ways_with(mem, f, w, &r.sharp, &r.middle);
    for (int k = 0; k < 2; k++) { r.eased = (V3s){0}; SIZED(mem, r.eased, n); share(n, PIECE, w->threads, ease_ways, &r); r.n = r.eased; }
    SIZED(mem, r.was, n);
    share(n, PIECE, w->threads, round_some, &r);
    for (int k = 0; k < 3; k++) {
        r.to = (Turnings){0};
        SIZED(mem, r.to, n);
        share(n, PIECE, w->threads, ease_rounds, &r);
        r.was = r.to;
        FILL(r.known, 1);
    }
    Floats area = zeroes(mem, n), rel = {0}, round_ = {0}, times = {0};
    for (size_t i = 0; i < w->tris.n; i++) { const Tri t = AT(w->tris, i); if (t.v[0] == NONE) continue; const float a = len(retopo_way(w, t)) / 6.f; for (int k = 0; k < 3; k++) AT(area, t.v[k]) += a; }
    SIZED(mem, rel, n); SIZED(mem, round_, n); SIZED(mem, times, n); SIZED(mem, *size, n); SIZED(mem, *bends, n);
    const float whole_ = sqrtf((float)f->area), bend = ask->bend;
    for (size_t i = 0; i < n; i++) {
        V3 x;
        float a, b;
        roundest(&AT(r.was, i), AT(r.n, i), &x, &a, &b);
        const float most_ = fabsf(a);
        AT(round_, i) = bend > 0.f ? most_ : 0.f;
        // As far off everywhere: an edge as the root of how round it is.
        AT(rel, i) = powf(mostf(most_ * whole_, .8f), -.5f * bend);
        AT(*bends, i) = mul(x, withinf((most_ - fabsf(b)) * whole_ * .02f, 0.f, 1.f));
        float t = 1.f;
        const V3 p = AT(w->p, i);
        for (size_t k = 0; k < ask->rings.n; k++) {
            const float far = len(sub(p, AT(ask->rings, k).at)) / AT(ask->rings, k).r;
            if (far < 2.f) t = leastf(t, far < 1.2f ? .45f : .45f + .55f * (far - 1.2f) / .8f);
        }
        AT(times, i) = t;
    }
    if (f->much.n) {
        for (size_t i = 0; i < n; i++) {
            Near near;
            if (!bvh_nearest(&f->tree, AT(w->p, i), f->size, &near)) continue;
            const Tri v = AT(f->tris, near.tri);
            float m = 0.f;
            for (int k = 0; k < 3; k++) m = mostf(m, AT(f->much, v.v[k]));
            if (m > 0.f) AT(times, i) /= sqrtf(m);
        }
    }
    // Never far narrower than the whole skin would have it: of a net that has shrunk to a rest no fine one is made.
    const float narrow = sqrtf((float)(f->area / quads)) * .05f;
    float lo = narrow, hi = f->size * 10.f, base = 0.f;
    for (int turn = 0; turn < 2; turn++) {
        lo = narrow;
        hi = f->size * 10.f;
        for (int k = 0; k < 40; k++) { base = sqrtf(lo * hi); if (faces_for(&area, &rel, &round_, &times, base, size) > quads) lo = base; else hi = base; }
        if (turn) break;
        // From one width to the next by steps: rows that end at once leave more points where not four of them meet.
        Ids near = {0};
        RetopoWeave w_ = *w;
        w_.mem = mem;
        for (int pass = 0; pass < 12; pass++) {
            bool any = false;
            for (size_t j = 0; j < n; j++) {
                const size_t i = pass & 1 ? n - 1 - j : j;
                retopo_round(&w_, (uint32_t)i, &near);
                for (size_t k = 0; k < near.n; k++) {
                    const float most_ = AT(*size, near.p[k]) + .22f * len(sub(AT(w->p, i), AT(w->p, near.p[k])));
                    if (AT(*size, i) > most_ * 1.001f) { AT(*size, i) = most_; any = true; }
                }
            }
            if (!any) break;
        }
        for (size_t i = 0; i < n; i++) { AT(rel, i) = AT(*size, i) / base; AT(times, i) = 1.f; AT(round_, i) = 0.f; }
        // So eased it is no longer held to a third.
        for (size_t i = 0; i < n; i++) AT(rel, i) = mostf(AT(rel, i), .3f);
        for (size_t i = 0; i < n; i++) if (AT(*size, i) < base * .3f) AT(times, i) = AT(*size, i) / (base * .3f);
    }
    // And no jump along the lines, where nobody knows how round it is.
    (void)base;
}

// ---- from coarse to fine
typedef struct {
    size_t n;
    Ids start, near;            // whose neighbours are near[start[i]] up to start[i + 1]
    Floats weight, area, size;
    V3s p, v, q, o;             // its place, the skin's way there, the rows' way and place
    V3s along;                  // which way they are drawn, as long as much it counts: 2 and more, no other
    Flags line;                 // 1: on a line that goes `along`; 2: a corner
    Ids up;                     // which point of the coarser one each is in
    Ids order, colour;          // points that are no neighbours, one lot after another
} Level;
LIST(Level, Levels);
static void coloured(Mem *mem, Level *l) {
    Ids c = {0}, count = zeroes_u32(mem, 66);
    SIZED(mem, c, l->n);
    FILL(c, NONE);
    for (size_t i = 0; i < l->n; i++) {
        uint64_t used = 0;
        for (size_t k = AT(l->start, i); k < AT(l->start, i + 1); k++) { const uint32_t x = AT(c, AT(l->near, k)); if (x < 64) used |= (uint64_t)1 << x; }
        AT(c, i) = ~used ? (uint32_t)__builtin_ctzll(~used) : 63;
        AT(count, AT(c, i) + 1)++;
    }
    for (size_t k = 0; k < 65; k++) AT(count, k + 1) += AT(count, k);
    l->colour = zeroes_u32(mem, 66);
    copy(l->colour.p, count.p, 66 * sizeof(uint32_t));
    SIZED(mem, l->order, l->n);
    for (size_t i = 0; i < l->n; i++) { AT(l->order, AT(count, AT(c, i))) = (uint32_t)i; AT(count, AT(c, i))++; }
}
/// Neighbours in pairs of a list of (from, to, weight) summed up.
static void neighbours(Mem *mem, Level *l, Keyeds *e, const Floats *w, unsigned threads) {
    Keyeds spare = {0};
    sort_keyed(mem, e, &spare, threads);
    l->start = zeroes_u32(mem, l->n + 1);
    for (size_t i = 0, j; i < e->n; i = j) {
        const uint64_t key = AT(*e, i).key;
        float sum = 0.f;
        for (j = i; j < e->n && e->p[j].key == key; j++) sum += AT(*w, e->p[j].v);
        PUSH(mem, l->near, (uint32_t)key);
        PUSH(mem, l->weight, sum);
        AT(l->start, (key >> 32) + 1)++;
    }
    for (size_t i = 0; i < l->n; i++) AT(l->start, i + 1) += AT(l->start, i);
}
static Level finest(Mem *mem, const RetopoWeave *w, const V3s *ways) {
    Level l = {.n = w->p.n, .p = w->p, .v = *ways, .size = w->size};
    Keyeds e = {0};
    Floats one = {0};
    l.area = zeroes(mem, l.n);
    for (size_t i = 0; i < w->tris.n; i++) {
        const Tri t = AT(w->tris, i);
        if (t.v[0] == NONE) continue;
        const float a = len(retopo_way(w, t)) / 6.f;
        for (int k = 0; k < 3; k++) {
            AT(l.area, t.v[k]) += a;
            PUSH(mem, e, ((Keyed){two(t.v[k], t.v[(k + 1) % 3]), (uint32_t)one.n}));
            PUSH(mem, one, .5f);
            PUSH(mem, e, ((Keyed){two(t.v[(k + 1) % 3], t.v[k]), (uint32_t)one.n}));
            PUSH(mem, one, .5f);
        }
    }
    neighbours(mem, &l, &e, &one, w->threads);
    coloured(mem, &l);
    return l;
}
static Level coarser(Mem *mem, Level *f, unsigned threads) {
    Keyeds e = {0}, spare = {0};
    Edges ends = {0};
    for (uint32_t i = 0; i < f->n; i++) for (size_t k = AT(f->start, i); k < AT(f->start, i + 1); k++) {
        const uint32_t j = AT(f->near, k);
        if (j < i) continue;
        const float a = mostf(AT(f->area, i), 1e-20f), b = mostf(AT(f->area, j), 1e-20f), like = dot(AT(f->v, i), AT(f->v, j)) * (a > b ? a / b : b / a);
        PUSH(mem, e, ((Keyed){~risingf(like) & 0xffffffffu, (uint32_t)ends.n}));
        PUSH(mem, ends, ((Edge){{i, j}}));
    }
    sort_keyed(mem, &e, &spare, threads);
    SIZED(mem, f->up, f->n);
    FILL(f->up, NONE);
    Level c = {0};
    Edges of = {0};
    for (size_t i = 0; i < e.n; i++) {
        const Edge x = AT(ends, AT(e, i).v);
        if (AT(f->up, x.v[0]) != NONE || AT(f->up, x.v[1]) != NONE) continue;
        AT(f->up, x.v[0]) = AT(f->up, x.v[1]) = (uint32_t)of.n;
        PUSH(mem, of, x);
    }
    for (uint32_t i = 0; i < f->n; i++) if (AT(f->up, i) == NONE) { AT(f->up, i) = (uint32_t)of.n; PUSH(mem, of, ((Edge){{i, NONE}})); }
    c.n = of.n;
    for (size_t i = 0; i < c.n; i++) {
        const uint32_t a = AT(of, i).v[0], b = AT(of, i).v[1];
        const bool two_ = b != NONE;
        const float x = AT(f->area, a), y = two_ ? AT(f->area, b) : 0.f, sum = x + y, s = sum > 1e-20f ? y / sum : 0.f;
        PUSH(mem, c.p, two_ ? lerp(AT(f->p, a), AT(f->p, b), s) : AT(f->p, a));
        V3 n = two_ ? unit(lerp(AT(f->v, a), AT(f->v, b), s)) : AT(f->v, a);
        if (dot(n, n) < .5f) n = AT(f->v, a);
        PUSH(mem, c.v, n);
        PUSH(mem, c.area, sum);
        PUSH(mem, c.size, two_ ? AT(f->size, a) * (1.f - s) + AT(f->size, b) * s : AT(f->size, a));
        // What they are drawn to: both where they agree, else the stronger.
        V3 u = AT(f->along, a);
        if (two_) {
            const V3 v = AT(f->along, b);
            const float lu = len(u), lv = len(v);
            if (lu > 0.f && lv > 0.f) {
                const V3 t = mul(retopo_turned(mul(v, 1.f / lv), n, u), lv), m = add(u, t);
                u = mul(unit(m), len(m) / 2.f);
            } else if (lv > lu) u = v;
        }
        const float l = len(u);
        u = flat_on(u, n);
        PUSH(mem, c.along, mul(unit(u), l));
        uint8_t line = AT(f->line, a);
        if (two_ && AT(f->line, b) > line) line = AT(f->line, b);
        // A corner and a point of a line are held to their place; what is of both is not known to be either.
        PUSH(mem, c.line, two_ && AT(f->line, a) && AT(f->line, b) && AT(f->line, a) != AT(f->line, b) ? 1 : line);
    }
    Keyeds g = {0};
    for (uint32_t i = 0; i < f->n; i++) for (size_t k = AT(f->start, i); k < AT(f->start, i + 1); k++) {
        const uint32_t a = AT(f->up, i), b = AT(f->up, AT(f->near, k));
        if (a != b) PUSH(mem, g, ((Keyed){two(a, b), (uint32_t)k}));
    }
    neighbours(mem, &c, &g, &f->weight, threads);
    coloured(mem, &c);
    return c;
}

// ---- which way
/// Two ways, each of the four a cross has there, that go most alike.
static void both_ways(V3 q0, V3 n0, V3 q1, V3 n1, V3 *a, V3 *b) {
    const V3 A[2] = {q0, cross(n0, q0)}, B[2] = {q1, cross(n1, q1)};
    float best = -1.f;
    int x = 0, y = 0;
    for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) { const float s = fabsf(dot(A[i], B[j])); if (s > best) { best = s; x = i; y = j; } }
    *a = A[x];
    *b = dot(A[x], B[y]) < 0.f ? mul(B[y], -1.f) : B[y];
}
typedef struct { Level *l; size_t from; } Lot;
static void turn_some(void *of, size_t from, size_t to) {
    const Lot *w = of;
    Level *l = w->l;
    for (size_t x = from; x < to; x++) {
        const uint32_t i = AT(l->order, w->from + x);
        const V3 n = AT(l->v, i), drawn = AT(l->along, i);
        const float much = len(drawn);
        if (much >= 2.f) { AT(l->q, i) = mul(drawn, 1.f / much); continue; }
        V3 sum = AT(l->q, i);
        float had = 0.f;
        for (size_t k = AT(l->start, i); k < AT(l->start, i + 1); k++) {
            const uint32_t j = AT(l->near, k);
            const float weight = AT(l->weight, k);
            V3 a, b;
            both_ways(sum, n, AT(l->q, j), AT(l->v, j), &a, &b);
            sum = add(mul(a, had), mul(b, weight));
            sum = flat_on(sum, n);
            had += weight;
            const float s = len(sum);
            if (s > 1e-20f) sum = mul(sum, 1.f / s);
        }
        if (much > 0.f && had > 0.f) sum = add(sum, mul(retopo_turned(mul(drawn, 1.f / much), n, sum), much));
        sum = unit(flat_on(sum, n));
        if (dot(sum, sum) > .5f) AT(l->q, i) = sum;
    }
}

// ---- and where
static V3 nearest_corner(V3 o, V3 q, V3 n, V3 p, float s) {
    const V3 t = cross(n, q), d = sub(p, o);
    return add(o, add(mul(q, roundf(dot(q, d) / s) * s), mul(t, roundf(dot(t, d) / s) * s)));
}
static V3 corner_below(V3 o, V3 q, V3 n, V3 p, float s) {
    const V3 t = cross(n, q), d = sub(p, o);
    return add(o, add(mul(q, floorf(dot(q, d) / s) * s), mul(t, floorf(dot(t, d) / s) * s)));
}
/// The point nearest to two that lies on the planes of both.
static V3 between(V3 p0, V3 n0, V3 p1, V3 n1) {
    const float a = dot(n0, p0), b = dot(n0, p1), c = dot(n1, p0), d = dot(n1, p1), e = dot(n0, n1), k = 1.f / (1.0001f - e * e);
    const float x = 2.f * (b - a - e * (c - d)) * k, y = 2.f * (c - d - e * (b - a)) * k;
    return sub(mul(add(p0, p1), .5f), mul(add(mul(n0, x), mul(n1, y)), .25f));
}
typedef struct { V3 p, n, q, o; float s; } Spot;
static void both_places(const Spot *a, const Spot *b, V3 *x, V3 *y) {
    const V3 ta = cross(a->n, a->q), tb = cross(b->n, b->q), mid = between(a->p, a->n, b->p, b->n);
    const V3 oa = corner_below(a->o, a->q, a->n, mid, a->s), ob = corner_below(b->o, b->q, b->n, mid, b->s);
    float best = FLT_MAX;
    *x = oa;
    *y = ob;
    for (int i = 0; i < 4; i++) {
        const V3 u = add(oa, mul(add(mul(a->q, (float)(i & 1)), mul(ta, (float)(i >> 1))), a->s));
        for (int j = 0; j < 4; j++) {
            const V3 v = add(ob, mul(add(mul(b->q, (float)(j & 1)), mul(tb, (float)(j >> 1))), b->s)), d = sub(u, v);
            const float c = dot(d, d);
            if (c < best) { best = c; *x = u; *y = v; }
        }
    }
}
static void place_some(void *of, size_t from, size_t to) {
    const Lot *w = of;
    Level *l = w->l;
    for (size_t x = from; x < to; x++) {
        const uint32_t i = AT(l->order, w->from + x);
        Spot a = {AT(l->p, i), AT(l->v, i), AT(l->q, i), AT(l->o, i), AT(l->size, i)};
        const uint8_t line = AT(l->line, i);
        if (line == 2) { AT(l->o, i) = a.p; continue; }
        float had = 0.f;
        for (size_t k = AT(l->start, i); k < AT(l->start, i + 1); k++) {
            const uint32_t j = AT(l->near, k);
            const float weight = AT(l->weight, k);
            Spot b = {AT(l->p, j), AT(l->v, j), AT(l->q, j), AT(l->o, j), AT(l->size, j)};
            V3 q0, q1, u, v;
            both_ways(a.q, a.n, b.q, b.n, &q0, &q1);
            Spot a_ = a;
            a_.q = q0;
            b.q = q1;
            both_places(&a_, &b, &u, &v);
            a.o = mul(add(mul(u, had), mul(v, weight)), 1.f / (had + weight));
            a.o = sub(a.o, mul(a.n, dot(a.n, sub(a.o, a.p))));
            had += weight;
        }
        // On a line its rows lie on the line.
        if (line == 1) { const V3 t = unit(AT(l->along, i)); a.o = add(a.p, mul(t, dot(sub(a.o, a.p), t))); }
        if (had > 0.f || line) AT(l->o, i) = nearest_corner(a.o, a.q, a.n, a.p, a.s);
    }
}
static void over_lots(Level *l, unsigned threads, int turns, Job job) {
    for (int t = 0; t < turns; t++) for (size_t c = 0; c < 64; c++) {
        Lot lot = {l, AT(l->colour, c)};
        const size_t n = AT(l->colour, c + 1) - lot.from;
        if (n) share(n, 256, threads, job, &lot);
    }
}
static float chance(uint32_t i, uint32_t k) { return (float)(mixed(i * 7919u + k * 104729u + 17u) >> 8) / 16777216.f; }
static Levels levels_of(Mem *mem, const RetopoWeave *w, const V3s *ways, V3s along, Flags line) {
    Levels all = {0};
    Level l = finest(mem, w, ways);
    l.along = along;
    l.line = line;
    PUSH(mem, all, l);
    while (AT(all, all.n - 1).n > 1 && all.n < 40) {
        Level c = coarser(mem, &AT(all, all.n - 1), w->threads);
        if (c.n >= AT(all, all.n - 1).n) break;
        PUSH(mem, all, c);
    }
    return all;
}
static void find_ways(Mem *mem, Levels *all, unsigned threads) {
    for (size_t k = all->n; k-- > 0;) {
        Level *l = &AT(*all, k);
        SIZED(mem, l->q, l->n);
        for (uint32_t i = 0; i < l->n; i++) {
            const V3 n = AT(l->v, i), x = any_across(n);
            const float a = chance(i, 1) * TAU32;
            V3 q = add(mul(x, cosf(a)), mul(cross(n, x), sinf(a)));
            if (k + 1 < all->n) { const V3 u = unit(flat_on(AT(AT(*all, k + 1).q, AT(l->up, i)), n)); if (dot(u, u) > .5f) q = u; }
            AT(l->q, i) = q;
        }
        over_lots(l, threads, k ? 6 : 12, turn_some);
    }
}
static void find_places(Mem *mem, Levels *all, unsigned threads) {
    for (size_t k = all->n; k-- > 0;) {
        Level *l = &AT(*all, k);
        l->o = (V3s){0};
        SIZED(mem, l->o, l->n);
        for (uint32_t i = 0; i < l->n; i++) {
            const V3 n = AT(l->v, i), q = AT(l->q, i), p = AT(l->p, i);
            const float s = AT(l->size, i);
            V3 o = add(p, mul(add(mul(q, chance(i, 2) - .5f), mul(cross(n, q), chance(i, 3) - .5f)), s));
            if (k + 1 < all->n) { o = AT(AT(*all, k + 1).o, AT(l->up, i)); o = sub(o, mul(n, dot(n, sub(o, p)))); }
            AT(l->o, i) = o;
        }
        over_lots(l, threads, k ? 6 : 16, place_some);
    }
}

typedef struct { V3s along; Flags line; } Drawn;
static Drawn drawn_to(Mem *mem, const RetopoWeave *w, const RetopoAsk *ask, const V3s *ways, const V3s *bends) {
    Drawn d = {0};
    SIZED(mem, d.along, w->p.n);
    d.line = flags(mem, w->p.n);
    for (size_t i = 0; i < w->p.n; i++) {
        const V3 n = AT(*ways, i), p = AT(w->p, i);
        const Ids *l = &AT(w->line, i);
        AT(d.along, i) = bends ? mul(AT(*bends, i), .35f) : v3(0.f, 0.f, 0.f);
        for (size_t k = 0; k < ask->rings.n; k++) {
            const RetopoRing *r = &AT(ask->rings, k);
            const V3 off = flat_on(sub(p, r->at), n);
            const float far = len(sub(p, r->at)) / r->r;
            if (far > 1.35f || !(len(off) > r->r * .08f)) continue;
            AT(d.along, i) = mul(unit(cross(n, off)), far < 1.1f ? 1.4f : 1.4f * (1.35f - far) / .25f);
        }
        if (l->n == 2) {
            const V3 t = unit(flat_on(sub(AT(w->p, l->p[1]), AT(w->p, l->p[0])), n));
            if (dot(t, t) > .5f) { AT(d.along, i) = mul(t, 4.f); AT(d.line, i) = 1; }
        }
        if (AT(w->held, i)) {
            AT(d.line, i) = 2;
            if (l->n) { const V3 t = unit(flat_on(sub(AT(w->p, l->p[0]), p), n)); if (dot(t, t) > .5f) AT(d.along, i) = mul(t, 1.f); }
        }
    }
    return d;
}
RetopoField retopo_field(Mem *mem, const RetopoForm *f, const RetopoWeave *w, const RetopoAsk *ask, Floats size, V3s bends) {
    RetopoWeave w_ = *w;
    w_.size = size;
    Mem own;
    mem_open(&own);
    Flags sharp, middle;
    const V3s ways = ways_with(mem, f, w, &sharp, &middle);
    const Drawn d = drawn_to(&own, w, ask, &ways, bends.n ? &bends : NULL);
    Levels all = levels_of(&own, &w_, &ways, d.along, d.line);
    find_ways(&own, &all, w->threads);
    find_places(&own, &all, w->threads);
    RetopoField o = {.n = ways, .size = size};
    SIZED(mem, o.q, w->p.n);
    SIZED(mem, o.o, w->p.n);
    copy(o.q.p, AT(all, 0).q.p, w->p.n * sizeof(V3));
    copy(o.o.p, AT(all, 0).o.p, w->p.n * sizeof(V3));
    mem_close(&own);
    return o;
}

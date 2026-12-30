// See skin.h. A place is held against the nearest triangle itself, not against a grid of numbers: a sharp edge stays sharp, and a wall may be as thin
// as it likes. The grid only says where no triangle need be asked.
#include "base/sort.h"
#include "physics/skin.h"

#define NONE UINT32_MAX
static float d2(V3 a) { return dot(a, a); }

// ---- the tree
typedef struct { Mem *m; PhSkin *s; Ids *order; const V3 *mid; Keyeds keys, spare; } Grow;
static void put_box(const SkinTri *t, V3 *lo, V3 *hi) { for (int k = 0; k < 3; k++) { *lo = lower(*lo, t->p[k]); *hi = upper(*hi, t->p[k]); } }
static uint32_t grow(Grow *g, size_t from, size_t to) {
    V3 lo = v3(INFINITY, INFINITY, INFINITY), hi = v3(-INFINITY, -INFINITY, -INFINITY);
    for (size_t i = from; i < to; i++) put_box(&AT(g->s->tris, AT(*g->order, i)), &lo, &hi);
    const uint32_t at = (uint32_t)g->s->nodes.n;
    PUSH(g->m, g->s->nodes, (SkinNode){lo, hi, (uint32_t)from, (uint32_t)(to - from)});
    if (to - from <= 4) return at;
    const V3 d = sub(hi, lo);
    const int k = d.c[0] >= d.c[1] && d.c[0] >= d.c[2] ? 0 : d.c[1] >= d.c[2] ? 1 : 2;
    g->keys.n = 0;
    for (size_t i = from; i < to; i++) { const uint32_t t = g->order->p[i]; PUSH(g->m, g->keys, (Keyed){(uint64_t)((int64_t)rank(g->mid[t].c[k]) + INT32_MAX + 1), t}); }
    sort_keyed(g->m, &g->keys, &g->spare, 1);
    for (size_t i = 0; i < g->keys.n; i++) g->order->p[from + i] = g->keys.p[i].v;
    const size_t mid = (from + to) / 2;
    (void)grow(g, from, mid);
    const uint32_t right = grow(g, mid, to);
    AT(g->s->nodes, at).from = right;
    AT(g->s->nodes, at).count = 0;
    return at;
}

// ---- the nearest
typedef struct { float d; V3 at, way; bool rim; } Best;
/// The nearest place of a triangle, and the way out of the skin there.
static void near_tri(const SkinTri *t, V3 p, Best *b) {
    const V3 a = t->p[0], ab = sub(t->p[1], a), ac = sub(t->p[2], a), ap = sub(p, a);
    const float d1 = dot(ab, ap), d2_ = dot(ac, ap);
    V3 at, way; int edge = -1;
    if (d1 <= 0.f && d2_ <= 0.f) { at = a; way = t->corner[0]; edge = 0; goto done; }
    const V3 bp = sub(p, t->p[1]);
    const float d3_ = dot(ab, bp), d4 = dot(ac, bp);
    if (d3_ >= 0.f && d4 <= d3_) { at = t->p[1]; way = t->corner[1]; edge = 1; goto done; }
    const float vc = d1 * d4 - d3_ * d2_;
    if (vc <= 0.f && d1 >= 0.f && d3_ <= 0.f) { at = add(a, mul(ab, d1 / (d1 - d3_))); way = t->edge[0]; edge = 0; goto done; }
    const V3 cp = sub(p, t->p[2]);
    const float d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0.f && d5 <= d6) { at = t->p[2]; way = t->corner[2]; edge = 2; goto done; }
    const float vb = d5 * d2_ - d1 * d6;
    if (vb <= 0.f && d2_ >= 0.f && d6 <= 0.f) { at = add(a, mul(ac, d2_ / (d2_ - d6))); way = t->edge[2]; edge = 2; goto done; }
    const float va = d3_ * d6 - d5 * d4;
    if (va <= 0.f && d4 - d3_ >= 0.f && d5 - d6 >= 0.f) { at = add(t->p[1], mul(sub(t->p[2], t->p[1]), (d4 - d3_) / ((d4 - d3_) + (d5 - d6)))); way = t->edge[1]; edge = 1; goto done; }
    const float k = 1.f / (va + vb + vc);
    at = add(a, add(mul(ab, vb * k), mul(ac, vc * k))); way = t->n;
done:;
    const float d = d2(sub(p, at));
    if (d < b->d) *b = (Best){d, at, way, edge >= 0 && t->open};
}
static float box_far(const SkinNode *b, V3 p) {
    float d = 0.f;
    for (int k = 0; k < 3; k++) { const float x = p.c[k] < b->lo.c[k] ? b->lo.c[k] - p.c[k] : p.c[k] > b->hi.c[k] ? p.c[k] - b->hi.c[k] : 0.f; d += x * x; }
    return d;
}
static bool near_in(const PhSkin *s, uint32_t root, V3 p, float most2, Best *b) {
    struct { uint32_t at; float d; } stack[64];
    size_t n = 0;
    *b = (Best){.d = most2};
    const float first = box_far(&AT(s->nodes, root), p);
    if (first < most2) { stack[0].at = root; stack[0].d = first; n = 1; }
    while (n) {
        n--;
        if (stack[n].d >= b->d) continue;
        const uint32_t at = stack[n].at; const SkinNode *o = &AT(s->nodes, at);
        if (o->count) { const SkinTri *t = SPAN(s->tris, o->from, o->count); for (uint32_t i = 0; i < o->count; i++) near_tri(&t[i], p, b); continue; }
        const uint32_t l = at + 1, r = o->from; const float dl = box_far(&AT(s->nodes, l), p), dr = box_far(&AT(s->nodes, r), p);
        const bool left = dl <= dr;
        if ((left ? dr : dl) < b->d) { SPOT(stack, n).at = left ? r : l; stack[n].d = left ? dr : dl; n++; }
        if ((left ? dl : dr) < b->d) { SPOT(stack, n).at = left ? l : r; stack[n].d = left ? dl : dr; n++; }
    }
    return b->d < most2;
}
/// Of one lump: how far, below 0 inside.
static bool signed_in(const PhSkin *s, const SkinLump *l, V3 p, float most_, double *d, D3 *way) {
    Best b;
    if (!near_in(s, l->root, p, most_ < 1e18f ? most_ * most_ : INFINITY, &b)) return false;
    const D3 off = dsub(wide(p), wide(b.at)); const double far = dlen(off); const bool in = ddot(off, wide(b.way)) < 0.;
    if (s->sheet > 0. && !s->ground) { *d = far - s->sheet; *way = far > 1e-7 * s->size ? dmul(off, 1. / far) : wide(b.way); return true; }
    // Beside the rim of a land nothing is under it.
    if (s->ground && b.rim && (in || far > 0.)) { const double up = ddot(off, wide(b.way)); if (up < 0.7 * far) return false; }
    *d = in ? -far : far;
    *way = far > 1e-6 * s->size ? dmul(off, (in ? -1. : 1.) / far) : wide(b.way);
    return true;
}
static float grid_at(const PhSkin *s, V3 p, float *off) {
    int at[3]; V3 q;
    for (int k = 0; k < 3; k++) { const float x = (p.c[k] - s->first.c[k]) / s->cell; at[k] = x > 0.f ? (int)leastf(roundf(x), (float)(s->side[k] - 1)) : 0; q.c[k] = s->first.c[k] + (float)at[k] * s->cell; }
    *off = len(sub(p, q));
    return AT(s->field, ((size_t)at[2] * (size_t)s->side[1] + (size_t)at[1]) * (size_t)s->side[0] + (size_t)at[0]);
}
static bool near_all(const PhSkin *s, V3 p, float most_, double *d, D3 *way) {
    bool any = false;
    for (size_t i = 0; i < s->lumps.n; i++) {
        const SkinLump *l = &s->lumps.p[i]; double x; D3 w;
        if (l->hollow || !signed_in(s, l, p, most_, &x, &w)) continue;
        if (!any || x < *d) { *d = x; *way = w; }
        any = true;
    }
    // A space shut in it is outside as well.
    if (!any || *d < 0.) for (size_t i = 0; i < s->lumps.n; i++) {
        const SkinLump *l = &s->lumps.p[i]; double x; D3 w;
        if (!l->hollow || !signed_in(s, l, p, most_, &x, &w)) continue;
        if (!any || x > *d) { *d = x; *way = w; any = true; }
    }
    return any;
}
bool husk_near(const PhSkin *s, D3 at, double most_, double *d, D3 *way) {
    const V3 p = thin(at); float far = (float)(most_ + s->sheet);
    if (s->field.n) {
        float off; const float is = grid_at(s, p, &off);
        if (is - off > far) return false;
        if (is + off < -far) far = INFINITY;
    }
    return near_all(s, p, far, d, way) && *d <= most_;
}

// ---- made
typedef struct { uint64_t key; uint32_t v[2], at; } Side;
LIST(Side, Sides);
static uint64_t stirred(uint64_t x) { x ^= x >> 30; x *= 0xBF58476D1CE4E5B9ull; x ^= x >> 27; x *= 0x94D049BB133111EBull; return x ^ x >> 31; }
/// The same number for each corner at one place.
static Ids placed(Mem *m, const V3s *p) {
    Keyeds k = {0}, spare = {0}; Ids id = {0};
    SIZED(m, k, p->n); SIZED(m, id, p->n);
    for (size_t i = 0; i < p->n; i++) {
        uint32_t b[3];
        for (int c = 0; c < 3; c++) { const float x = p->p[i].c[c] + 0.f; memcpy(&b[c], &x, 4); }
        k.p[i] = (Keyed){stirred(stirred(b[0] + 1ull) ^ stirred((uint64_t)b[1] << 32 | b[2])), (uint32_t)i};
    }
    sort_keyed(m, &k, &spare, 1);
    for (size_t i = 0; i < k.n; i++) {
        const uint32_t v = k.p[i].v; uint32_t is = v;
        // Those of one key may still be of two places: each is held against those before it.
        for (size_t j = i; j > 0 && k.p[j - 1].key == k.p[i].key && i - j < 8;) { j--; if (d2(sub(p->p[k.p[j].v], p->p[v])) == 0.f) { is = id.p[k.p[j].v]; break; } }
        id.p[v] = is;
    }
    return id;
}
static uint32_t root(Ids *up, uint32_t i) { while (AT(*up, i) != i) { up->p[i] = AT(*up, up->p[i]); i = up->p[i]; } return i; }
typedef struct { const PhSkin *s; Floats *out; } Fielding;
static void field_some(void *of, size_t from, size_t to) {
    const Fielding *f = of; const PhSkin *s = f->s;
    for (size_t i = from; i < to; i++) {
        const size_t x = i % (size_t)s->side[0], y = i / (size_t)s->side[0] % (size_t)s->side[1], z = i / (size_t)s->side[0] / (size_t)s->side[1]; double d; D3 way;
        const V3 p = add(s->first, mul(v3((float)x, (float)y, (float)z), s->cell));
        AT(*f->out, i) = near_all(s, p, INFINITY, &d, &way) ? (float)(d + s->sheet) : INFINITY;
    }
}
/// A line in bits no longer than `step`.
static void bits(Mem *m, SkinSpots *to, V3 a, V3 b, float step, size_t most_) {
    const float l = len(sub(b, a));
    const size_t n = step > 0.f && l > step ? (size_t)leastf(ceilf(l / step), (float)most_) : 1;
    for (size_t i = 0; i < n; i++) PUSH(m, *to, ((SkinSpot){lerp(a, b, ((float)i + 0.5f) / (float)n), mul(sub(b, a), 0.5f / (float)n)}));
}
static void in_lots(Mem *m, Mem *own, PhSkin *s, SkinSpots all) {
    // Halved along their longest way until few are left together.
    typedef struct { uint32_t from, to; } Run; LIST(Run, Runs);
    Runs todo = {0}; Keyeds k = {0}, spare = {0};
    if (all.n) PUSH(own, todo, ((Run){0, (uint32_t)all.n}));
    while (todo.n) {
        const Run r = todo.p[--todo.n];
        V3 lo = AT(all, r.from).p, hi = lo;
        for (uint32_t i = r.from; i < r.to; i++) { lo = lower(lo, all.p[i].p); hi = upper(hi, all.p[i].p); }
        if (r.to - r.from <= 12) {
            SkinLot l = {lerp(lo, hi, 0.5f), 0.f, (uint32_t)s->spots.n, r.to - r.from};
            for (uint32_t i = r.from; i < r.to; i++) { l.far = mostf(l.far, len(sub(all.p[i].p, l.mid)) + len(all.p[i].half)); PUSH(m, s->spots, all.p[i]); }
            l.far *= 1.0001f;
            PUSH(m, s->lots, l);
            continue;
        }
        const V3 d = sub(hi, lo); const int c = d.c[0] >= d.c[1] && d.c[0] >= d.c[2] ? 0 : d.c[1] >= d.c[2] ? 1 : 2;
        SkinSpots was = {0};
        k.n = 0;
        for (uint32_t i = r.from; i < r.to; i++) { PUSH(own, was, all.p[i]); PUSH(own, k, (Keyed){(uint64_t)((int64_t)rank(all.p[i].p.c[c]) + INT32_MAX + 1), i - r.from}); }
        sort_keyed(own, &k, &spare, 1);
        for (size_t i = 0; i < k.n; i++) all.p[r.from + i] = AT(was, k.p[i].v);
        const uint32_t mid = (r.from + r.to) / 2;
        PUSH(own, todo, ((Run){mid, r.to})); PUSH(own, todo, ((Run){r.from, mid}));
    }
}
enum { SPOTS = 6000 };
/// No more of them than so many: in each small box the one farthest out.
static SkinSpots fewer(Mem *own, SkinSpots all, V3s ways, V3 lo, V3 hi) {
    const V3 mid = lerp(lo, hi, 0.5f);
    bool first = true;
    for (float n = 45.f; first || all.n > SPOTS; n *= 0.75f, first = false) {
        const float cell = len(sub(hi, lo)) / n; Keyeds k = {0}, spare = {0}; SkinSpots o = {0}; V3s oways = {0};
        SIZED(own, k, all.n);
        for (size_t i = 0; i < all.n; i++) {
            uint64_t key = 0; const SkinSpot *a = &all.p[i]; const bool edge = d2(a->half) > 0.f;
            // The two sides of a thin wall are not one, and what lies along an edge is not what lies beside it.
            const V3 w = AT(ways, i); const int c0 = fabsf(w.c[0]) > fabsf(w.c[1]) && fabsf(w.c[0]) > fabsf(w.c[2]) ? 0 : fabsf(w.c[1]) > fabsf(w.c[2]) ? 1 : 2;
            for (int c = 0; c < 3; c++) key = key << 20 | (uint64_t)((a->p.c[c] - lo.c[c]) / (edge ? cell * 0.4f : cell));
            key = key << 4 | (uint64_t)(c0 * 2 + (w.c[c0] < 0.f)) << 1 | edge;
            k.p[i] = (Keyed){key, (uint32_t)i};
        }
        sort_keyed(own, &k, &spare, 1);
        for (size_t i = 0; i < k.n;) {
            size_t best = i, j = i;
            for (; j < k.n && k.p[j].key == k.p[i].key; j++) if (d2(sub(all.p[k.p[j].v].p, mid)) > d2(sub(all.p[k.p[best].v].p, mid))) best = j;
            PUSH(own, o, all.p[k.p[best].v]); PUSH(own, oways, ways.p[k.p[best].v]);
            i = j;
        }
        all = o; ways = oways;
    }
    return all;
}
static void together(Ids *up, size_t a, size_t b) { const uint32_t x = root(up, (uint32_t)a), y = root(up, (uint32_t)b); if (x != y) up->p[x > y ? x : y] = x < y ? x : y; }
/// How far round their edge it is from one triangle to another through the stuff the first one shuts in. Two that lie on each other are a whole turn apart.
static float round_(const V3s *at, size_t a, size_t b) {
#define TIP(e) AT(*at, (e) - (e) % 3 + ((e) + 2) % 3)
    const V3 from = AT(*at, a), along = unit(sub(AT(*at, a - a % 3 + (a + 1) % 3), from)); V3 u = sub(TIP(a), from), v = sub(TIP(b), from);
    u = unit(sub(u, mul(along, dot(u, along)))); v = sub(v, mul(along, dot(v, along)));
    const float turn = -atan2f(dot(v, cross(along, u)), dot(v, u));
    return turn < 1e-4f ? turn + 6.2831853f : turn;
}
/// Whether what lies between the two ends of an edge can meet something before they do: of a sharp one, or a long one that is not flat.
static bool bends(const V3s *at, size_t e, float turned, float long_) { return turned < 0.94f || (turned < 0.9998f && d2(sub(AT(*at, e), AT(*at, e - e % 3 + (e + 1) % 3))) > long_ * long_); }
bool husk_new(Mem *m, PhTris of, SkinAs as, double thick, unsigned threads, PhSkin *out) {
    Mem own_, *own = &own_; mem_open(own);
    PhSkin s = {0}; V3s at = {0}; Ids id, up = {0}, order = {0}, lump = {0}; Sides sides = {0};
    s.lo = v3(INFINITY, INFINITY, INFINITY); s.hi = v3(-INFINITY, -INFINITY, -INFINITY);
    for (size_t i = 0; i < of.n; i++) {
        const D3 *p = of.p[i].p;
        if (!dfinite(p[0]) || !dfinite(p[1]) || !dfinite(p[2]) || dlen(p[0]) > 1e12 || dlen(p[1]) > 1e12 || dlen(p[2]) > 1e12) continue;
        for (int k = 0; k < 3; k++) { const V3 q = thin(p[k]); PUSH(own, at, q); s.lo = lower(s.lo, q); s.hi = upper(s.hi, q); }
    }
    s.size = at.n ? (double)len(sub(s.hi, s.lo)) : 0.;
    if (!(s.size > 0.) || !isfinite(s.size) || at.n > UINT32_MAX / 2) { mem_close(own); return false; }
    id = placed(own, &at);
    // What is no more than a line has no side; its neighbours meet across it, as its two long edges are the same places.
    const size_t n = at.n / 3; Flags none = {0}; V3s way = {0};
    SIZED(own, none, n); SIZED(own, way, n);
    for (size_t i = 0; i < n; i++) {
        const V3 w = cross(sub(at.p[i * 3 + 1], at.p[i * 3]), sub(at.p[i * 3 + 2], at.p[i * 3]));
        none.p[i] = id.p[i * 3] == id.p[i * 3 + 1] || id.p[i * 3 + 1] == id.p[i * 3 + 2] || id.p[i * 3 + 2] == id.p[i * 3];
        way.p[i] = unit(w);
    }
    SIZED(own, up, n);
    for (uint32_t i = 0; i < up.n; i++) up.p[i] = i;
    for (size_t i = 0; i < n; i++) {
        if (none.p[i]) continue;
        for (int k = 0; k < 3; k++) {
            const uint32_t a = id.p[i * 3 + (size_t)k], b = id.p[i * 3 + (size_t)(k + 1) % 3];
            PUSH(own, sides, ((Side){(uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a), {a, b}, (uint32_t)(i * 3 + (size_t)k)}));
        }
    }
    Keyeds k = {0}, spare = {0};
    SIZED(own, k, sides.n);
    for (size_t i = 0; i < sides.n; i++) k.p[i] = (Keyed){sides.p[i].key, (uint32_t)i};
    sort_keyed(own, &k, &spare, 1);
    const float long_ = (float)s.size * 0.08f;
    // Over each edge: the way between those that meet there. An edge as often gone one way as the other is shut.
    V3s edge = {0}, corner = {0}; Flags open = {0}, sharp = {0}; bool closed = true;
    SIZED(own, edge, at.n); SIZED(own, corner, at.n); SIZED(own, open, at.n); SIZED(own, sharp, at.n);
    FILL(corner, v3(0.f, 0.f, 0.f)); FILL(open, 0); FILL(sharp, 0);
    for (size_t i = 0; i < k.n;) {
        size_t j = i; int to = 0;
        for (; j < k.n && k.p[j].key == k.p[i].key; j++) { const Side *e = &sides.p[k.p[j].v]; to += e->v[0] < e->v[1] ? 1 : -1; }
        closed = closed && !to;
        if (to) {
            V3 sum = v3(0.f, 0.f, 0.f); bool bent = false; const V3 first = way.p[sides.p[k.p[i].v].at / 3];
            for (size_t q = i; q < j; q++) { const V3 w = way.p[sides.p[k.p[q].v].at / 3]; sum = add(sum, w); bent = bent || bends(&at, sides.p[k.p[i].v].at, dot(first, w), long_); }
            for (size_t q = i; q < j; q++) { const uint32_t e = sides.p[k.p[q].v].at; edge.p[e] = d2(sum) > 1e-12f ? unit(sum) : way.p[e / 3]; open.p[e] = 1; sharp.p[e] = (bent || j - i == 1) && q == i; together(&up, sides.p[k.p[i].v].at / 3, e / 3); }
        } else for (size_t q = i; q < j; q++) {
            // Where more than two meet, as of boxes set side by side, each goes with the one that shuts the same stuff in.
            const Side *e = &sides.p[k.p[q].v], *with = NULL; float turn = INFINITY;
            if (e->v[0] > e->v[1]) continue;
            for (size_t o = i; o < j; o++) {
                const Side *f = &sides.p[k.p[o].v];
                if (f->v[0] < f->v[1] || open.p[f->at]) continue;
                const float a = j - i == 2 ? 1.f : round_(&at, e->at, f->at);
                if (a < turn) { turn = a; with = f; }
            }
            if (!with) continue;
            const V3 a = way.p[e->at / 3], b = way.p[with->at / 3], sum = add(a, b);
            open.p[with->at] = 2;
            edge.p[e->at] = d2(sum) > 1e-12f ? unit(sum) : a; edge.p[with->at] = d2(sum) > 1e-12f ? unit(sum) : b;
            sharp.p[e->at] = bends(&at, e->at, dot(a, b), long_);
            together(&up, e->at / 3, with->at / 3);
        }
        for (size_t q = i; q < j; q++) { uint8_t *o = &open.p[sides.p[k.p[q].v].at]; *o = *o == 1; }
        i = j;
    }
    // One place where two lumps meet is a corner of each.
    if (closed) {
        SIZED(own, k, at.n);
        for (size_t i = 0; i < at.n; i++) k.p[i] = (Keyed){(uint64_t)root(&up, (uint32_t)(i / 3)) << 32 | id.p[i], (uint32_t)i};
        sort_keyed(own, &k, &spare, 1);
        for (size_t i = 0, first = 0; i < k.n; i++) { if (k.p[i].key != k.p[first].key) first = i; id.p[k.p[i].v] = k.p[first].v; }
    }
    // At a corner: by how wide each triangle is there.
    for (size_t i = 0; i < n; i++) for (size_t c = 0; c < 3 && !none.p[i]; c++) {
        const V3 a = at.p[i * 3 + c], u = unit(sub(at.p[i * 3 + (c + 1) % 3], a)), v = unit(sub(at.p[i * 3 + (c + 2) % 3], a));
        V3 *to = &AT(corner, id.p[i * 3 + c]);
        *to = add(*to, mul(way.p[i], acosf(withinf(dot(u, v), -1.f, 1.f))));
    }
    s.sheet = closed ? 0. : most(least(thick, 0.02 * s.size), 0.001 * s.size) / 2.;
    s.ground = !closed && as == SKIN_GROUND;
    // Lump by lump, each with a tree of its own.
    SIZED(own, lump, at.n); FILL(lump, NONE);
    LIST(Ids, Lots); Lots lots = {0}; Reals holds = {0};
    for (size_t i = 0; i < n; i++) {
        if (none.p[i]) continue;
        uint32_t *l = &AT(lump, closed ? root(&up, (uint32_t)i) : 0);
        if (*l == NONE) { *l = (uint32_t)lots.n; PUSH(own, lots, (Ids){0}); PUSH(own, holds, 0.); }
        PUSH(own, lots.p[*l], (uint32_t)i);
        const D3 o = wide(s.lo), a = dsub(wide(at.p[i * 3]), o), b = dsub(wide(at.p[i * 3 + 1]), o), c = dsub(wide(at.p[i * 3 + 2]), o);
        holds.p[*l] += ddot(a, dcross(b, c));
    }
    // One turned inside out is a space shut in another when it lies in it; else it is a part of the thing, turned wrong.
    LIST(Box3, Boxes); Boxes room = {0};
    for (size_t l = 0; l < lots.n; l++) {
        Box3 b = {at.p[lots.p[l].p[0] * 3], at.p[lots.p[l].p[0] * 3]};
        for (size_t i = 0; i < lots.p[l].n; i++) for (size_t c = 0; c < 3; c++) { const V3 p = at.p[lots.p[l].p[i] * 3 + c]; for (int k = 0; k < 3; k++) { b.lo.c[k] = leastf(b.lo.c[k], p.c[k]); b.hi.c[k] = mostf(b.hi.c[k], p.c[k]); } }
        PUSH(own, room, b);
    }
    Flags wrong = {0}; SIZED(own, wrong, lots.n); FILL(wrong, 0);
    for (size_t l = 0; closed && l < lots.n; l++) if (holds.p[l] < 0.) {
        bool shut = false;
        for (size_t o = 0; o < lots.n && !shut; o++) { shut = holds.p[o] > 0.; for (int k = 0; k < 3; k++) shut = shut && room.p[o].lo.c[k] <= room.p[l].lo.c[k] && room.p[o].hi.c[k] >= room.p[l].hi.c[k]; }
        wrong.p[l] = !shut;
    }
    V3s mid = {0};
    Grow g = {.m = own, .s = &s, .order = &order};
    PhSkin raw = {0};
    for (size_t l = 0; l < lots.n; l++) for (size_t i = 0; i < lots.p[l].n; i++) {
        const size_t t = lots.p[l].p[i]; SkinTri x = {.n = way.p[t]};
        for (size_t c = 0; c < 3; c++) { x.p[c] = at.p[t * 3 + c]; x.edge[c] = edge.p[t * 3 + c]; const V3 w = corner.p[id.p[t * 3 + c]]; x.corner[c] = d2(w) > 1e-12f ? unit(w) : x.n; x.open |= (uint8_t)(open.p[t * 3 + c] << c); }
        if (wrong.p[l]) { x.n = mul(x.n, -1.f); for (size_t c = 0; c < 3; c++) { x.edge[c] = mul(x.edge[c], -1.f); x.corner[c] = mul(x.corner[c], -1.f); } }
        PUSH(own, raw.tris, x);
        PUSH(own, mid, mul(add(add(x.p[0], x.p[1]), x.p[2]), 1.f / 3.f));
        PUSH(own, order, (uint32_t)order.n);
    }
    if (!raw.tris.n) { mem_close(own); return false; }
    SkinNodes nodes = {0}; const SkinTris laid = raw.tris;
    s.tris = laid; g.mid = mid.p;
    for (size_t l = 0, from = 0; l < lots.n; l++) {
        const size_t to = from + lots.p[l].n; const uint32_t r = grow(&g, from, to);
        PUSH(m, s.lumps, ((SkinLump){AT(s.nodes, r).lo, AT(s.nodes, r).hi, r, holds.p[l] < 0. && closed && !wrong.p[l]}));
        from = to;
    }
    s.tris = (SkinTris){0};
    SIZED(m, s.tris, laid.n); SIZED(m, nodes, s.nodes.n);
    for (size_t i = 0; i < laid.n; i++) s.tris.p[i] = laid.p[order.p[i]];
    copy(nodes.p, s.nodes.p, nodes.n * sizeof *nodes.p);
    s.nodes = nodes;
    // Its places: each corner once, and along each sharp edge.
    SkinSpots spots = {0}; V3s ways = {0};
    const float step = (float)s.size * 0.035f;
    for (size_t i = 0; i < at.n; i++) if (id.p[i] == i && !none.p[i / 3]) { PUSH(own, spots, ((SkinSpot){.p = at.p[i]})); PUSH(own, ways, corner.p[i]); }
    for (size_t i = 0; i < at.n && as == SKIN_THING; i++) if (sharp.p[i] && !none.p[i / 3]) { bits(own, &spots, at.p[i], at.p[i - i % 3 + (i + 1) % 3], step, 64); while (ways.n < spots.n) PUSH(own, ways, edge.p[i]); }
    if (as == SKIN_THING) spots = fewer(own, spots, ways, s.lo, s.hi);
    if (as == SKIN_THING || spots.n <= SPOTS) in_lots(m, own, &s, spots);
    // How thick: from places of the skin straight in, the near ones.
    s.thin = s.size;
    if (closed) for (size_t i = 0, every = s.tris.n / 200 + 1; i < s.tris.n; i += every) {
        const SkinTri *t = &s.tris.p[i]; const V3 c = mul(add(add(t->p[0], t->p[1]), t->p[2]), 1.f / 3.f);
        for (double in = s.size * 0.25; in > s.size * 0.004; in *= 0.7) { double d; D3 w; if (!near_all(&s, add(c, mul(t->n, -(float)in)), INFINITY, &d, &w)) break; if (d < 0. && -d > in * 0.7) { s.thin = least(s.thin, in * 2.); break; } if (in < s.size * 0.006) s.thin = least(s.thin, in * 2.); }
    } else s.thin = s.sheet * 2.;
    // The grid, unless it is a land.
    if (s.tris.n < 400000 && (as == SKIN_THING || s.size < 3.)) {
        const V3 d = sub(s.hi, s.lo);
        s.cell = mostf(mostf(d.c[0], d.c[1]), d.c[2]) / 28.f;
        for (int c = 0; c < 3; c++) s.side[c] = (int)(d.c[c] / s.cell) + 3;
        s.first = sub(s.lo, v3(s.cell, s.cell, s.cell));
        Floats field = {0};
        SIZED(m, field, (size_t)s.side[0] * (size_t)s.side[1] * (size_t)s.side[2]);
        share(field.n, 256, threads, field_some, &(Fielding){&s, &field});
        s.field = field;
    }
    mem_close(own);
    *out = s;
    return true;
}
double husk_hollow(const PhSkin *s, const Convex *hull) {
    if (s->sheet > 0.) return s->size;
    double worst = 0.;
    for (size_t i = 0; i < hull->sides.n; i++) {
        const ConvexSide *f = &hull->sides.p[i]; const D3 a = AT(hull->p, AT(hull->ring, f->from));
        for (uint32_t k = 1; k + 1 < f->many; k++) {
            const D3 b = AT(hull->p, AT(hull->ring, f->from + k)), c = AT(hull->p, AT(hull->ring, f->from + k + 1));
            const double wide_ = most(dlen(dsub(b, a)), dlen(dsub(c, a))); const int n = (int)within(ceil(wide_ / (0.04 * s->size)), 1., 24.);
            for (int x = 0; x <= n; x++) for (int y = 0; y + x <= n; y++) {
                const double u = (double)x / n, v = (double)y / n; double d; D3 w;
                const D3 p = dadd(dmul(a, 1. - u - v), dadd(dmul(b, u), dmul(c, v)));
                if (near_all(s, thin(p), INFINITY, &d, &w)) worst = most(worst, d);
            }
        }
    }
    return worst;
}

// ---- two of them
/// Corners and edges of a large one that lie in a box: of a land not every place is kept.
static void spots_in(Mem *m, const PhSkin *s, V3 lo, V3 hi, float step, SkinSpots *out) {
    uint32_t stack[96]; size_t n = 0;
    out->n = 0;
    for (size_t l = 0; l < s->lumps.n; l++) {
        stack[0] = s->lumps.p[l].root; n = 1;
        while (n) {
            const uint32_t at = stack[--n]; const SkinNode *b = &AT(s->nodes, at); bool off = false;
            for (int k = 0; k < 3; k++) off = off || b->lo.c[k] > hi.c[k] || b->hi.c[k] < lo.c[k];
            if (off || out->n > 4096) continue;
            if (!b->count) { SPOT(stack, n) = b->from; n++; SPOT(stack, n) = at + 1; n++; continue; }
            for (uint32_t i = 0; i < b->count; i++) {
                const SkinTri *t = &AT(s->tris, b->from + i);
                for (int k = 0; k < 3; k++) {
                    const V3 a = t->p[k], d = sub(t->p[(k + 1) % 3], a); float from = 0.f, to = 1.f; bool in = true;
                    for (int c = 0; c < 3; c++) {
                        if (fabsf(d.c[c]) < 1e-12f) { in = in && a.c[c] >= lo.c[c] && a.c[c] <= hi.c[c]; continue; }
                        const float x = (lo.c[c] - a.c[c]) / d.c[c], y = (hi.c[c] - a.c[c]) / d.c[c];
                        from = mostf(from, leastf(x, y)); to = leastf(to, mostf(x, y));
                    }
                    if (!in || from > to) continue;
                    if (from == 0.f) PUSH(m, *out, ((SkinSpot){.p = a}));
                    // An edge that is flat, or a hollow one, touches nothing first.
                    if (dot(t->edge[k], t->n) > 0.9999f) continue;
                    const V3 p = add(a, mul(d, from)), q = add(a, mul(d, to));
                    bits(m, out, p, q, step, 32);
                }
            }
        }
    }
}
/// Places of `a` against `b`, which stands there: each within `most_` with the way out of `b`, told in the space of `b`.
typedef struct { D3 p, n; double d; } Told;
typedef void (*Tell)(void *of, const Told *t);
static void against(Mem *m, SkinSpots *spare, const PhSkin *a, const PhSkin *b, const D33 *r, D3 x, double most_, Tell tell, void *of) {
    // p of `a` in b's space: r p + x.
    const float far = (float)(most_ + b->sheet);
    const V3 rows[3] = {thin(r->r[0]), thin(r->r[1]), thin(r->r[2])}, by = thin(x), lo = sub(b->lo, v3(far, far, far)), hi = add(b->hi, v3(far, far, far));
#define THERE(p) add(v3(dot(rows[0], p), dot(rows[1], p), dot(rows[2], p)), by)
    const SkinSpot *all; SkinLot one, *lots; size_t many;
    if (!a->lots.n || (a->size > 3. * b->size && a->tris.n > 200)) {
        // The box of `b`, seen from `a`.
        const D3 c = dmul(dadd(wide(b->lo), wide(b->hi)), 0.5), h = dmul(dsub(wide(b->hi), wide(b->lo)), 0.5), mid = d33_back(r, dsub(c, x)); V3 l, u;
        for (int k = 0; k < 3; k++) { const double e = fabs(r->r[0].c[k]) * h.c[0] + fabs(r->r[1].c[k]) * h.c[1] + fabs(r->r[2].c[k]) * h.c[2] + (double)far + a->sheet; l.c[k] = (float)(mid.c[k] - e); u.c[k] = (float)(mid.c[k] + e); }
        spots_in(m, a, l, u, (float)b->size * 0.05f, spare);
        if (!spare->n) return;
        all = spare->p; one = (SkinLot){.far = INFINITY, .count = (uint32_t)spare->n}; lots = &one; many = 1;
    } else { all = a->spots.p; lots = a->lots.p; many = a->lots.n; }
    for (size_t l = 0; l < many; l++) {
        const SkinLot *o = &lots[l];
        if (o->far < INFINITY) {
            const V3 c = THERE(o->mid); bool off = false;
            for (int k = 0; k < 3; k++) off = off || c.c[k] - o->far > hi.c[k] || c.c[k] + o->far < lo.c[k];
            if (off) continue;
            if (b->field.n) { float d; const float is = grid_at(b, c, &d); if (is - d - o->far > far) continue; }
        }
        for (uint32_t i = 0; i < o->count; i++) {
            const SkinSpot *s = &all[o->from + i]; const V3 p = THERE(s->p), h = v3(dot(rows[0], s->half), dot(rows[1], s->half), dot(rows[2], s->half)); Told t; bool off = false;
            for (int k = 0; k < 3; k++) off = off || p.c[k] - fabsf(h.c[k]) > hi.c[k] || p.c[k] + fabsf(h.c[k]) < lo.c[k];
            if (off) continue;
            const double long_ = (double)len(h);
            t.p = wide(p);
            // A sheet is as thick on this side too.
            if (!husk_near(b, t.p, most_ + a->sheet + long_, &t.d, &t.n)) continue;
            // Of an edge the place that is nearest, or two that cross would go through each other unseen.
            if (long_ > 0.) {
                const D3 way = wide(h);
                if (t.d - fabs(ddot(t.n, way)) - 0.25 * long_ > most_ + a->sheet) continue;
                // Down from the middle to the end; where it goes up again there, to where the two slopes meet.
                double from = 0., to = ddot(t.n, way) > 0. ? -1. : 1., at_ = to, low_ = t.d, down = ddot(t.n, way), high = 0., up = 0.; const D3 mid = t.p;
                for (int k = 0; k < 4; k++) {
                    const D3 q = dmad(mid, way, at_); double met; D3 n;
                    if (!husk_near(b, q, fabs(t.d) + 2. * long_, &met, &n)) break;
                    const double slope = ddot(n, way);
                    if (met < t.d) { t.d = met; t.n = n; t.p = q; }
                    if ((slope > 0.) == (to > from)) { to = at_; high = met; up = slope; }
                    else { if (!k) break; from = at_; low_ = met; down = slope; }
                    const double wide_ = to - from, x = fabs(down - up) > 1e-12 ? (high - low_ + down * from - up * to) / (down - up) : (from + to) / 2., next = most(least((x - from) / wide_, 0.95), 0.05) * wide_ + from;
                    if (fabs(next - at_) * long_ < 1e-4 * b->size) break;
                    at_ = next;
                }
                if (t.d > most_ + a->sheet) continue;
            }
            t.p = dmad(t.p, t.n, -a->sheet); t.d -= a->sheet;
            tell(of, &t);
        }
    }
}
typedef struct { Mem *m; SkinTouches *to; const D33 *r; D3 x; } Meeting;
static void of_first(void *of, const Told *t) {             // a place of the first, told in the second's space
    const Meeting *s = of; const D3 at = dadd(d33_on(s->r, dmad(t->p, t->n, t->d * -0.5)), s->x);
    PUSH(s->m, *s->to, ((SkinTouch){at, dmul(d33_on(s->r, t->n), -1.), t->d}));
}
static void of_second(void *of, const Told *t) { const Meeting *s = of; PUSH(s->m, *s->to, ((SkinTouch){dmad(t->p, t->n, t->d * -0.5), t->n, t->d})); }
size_t husk_meet(Mem *m, SkinRoom *room, const PhSkin *a, const PhSkin *b, const D33 *turned, D3 x, double most_, PhMeeting out[SKIN_WAYS]) {
    SkinTouches *all = &room->all; size_t n = 0;
    all->n = 0;
    Meeting s = {m, all, turned, x}; const D33 back = d33_flip(turned);
    against(m, &room->spots, b, a, turned, x, most_, of_second, &s);
    against(m, &room->spots, a, b, &back, dmul(d33_back(turned, x), -1.), most_, of_first, &s);
    // Those that push the same way are one side of it, the deepest side first.
    while (n < SKIN_WAYS && all->n) {
        size_t best = 0, left = 0;
        for (size_t i = 1; i < all->n; i++) if (all->p[i].d < all->p[best].d) best = i;
        const D3 way = all->p[best].n; const double deep = all->p[best].d;
        D3 sum = D0;
        room->few.n = 0;
        for (size_t i = 0; i < all->n; i++) {
            const SkinTouch t = all->p[i];
            if (!(ddot(t.n, way) > 0.966)) { all->p[left++] = t; continue; }
            PUSH(m, room->few, ((PhPoint){t.at, t.d}));
            sum = dmad(sum, t.n, 1. / (1. + square((t.d - deep) / (1e-3 * least(a->size, b->size)))));
        }
        all->n = left;
        PhMeeting *o = &out[n++];
        o->n = dunit(sum);
        o->count = phmeet_few(room->few, o->n, o->p);
    }
    return n;
}
typedef struct { double deep, gap; } Depth;
static void deeper(void *of, const Told *t) { Depth *d = of; if (-t->d > d->deep) d->deep = -t->d; if (t->d < d->gap) d->gap = t->d; }
double husk_deep(const PhSkin *a, const PhSkin *b, const D33 *turned, D3 x, double far, double *gap) {
    Mem own; mem_open(&own);
    SkinSpots spare = {0}; Depth d = {0., far}; const D33 back = d33_flip(turned);
    // What is inside is found by how near its skin is too; deeper than this the grid knows of it.
    against(&own, &spare, b, a, turned, x, most(far, 0.06 * a->size), deeper, &d);
    against(&own, &spare, a, b, &back, dmul(d33_back(turned, x), -1.), most(far, 0.06 * b->size), deeper, &d);
    mem_close(&own);
    if (gap) *gap = d.gap;
    return d.deep;
}

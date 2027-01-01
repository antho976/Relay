// The triangles of a stretch of skin made even: long edges cut, short ones drawn together, edges turned, points drawn to the middle of those round them, and
// every point back onto the part it is of. As Botsch and Kobbelt have it (A remeshing approach to multiresolution modeling, 2004), with an edge as long as is
// wanted there, and lines that stay lines: where two parts meet, the borders of a picture, what is sharp.
#include "onebody/in.h"
#include "solid/net.h"

static const float SHARP = .7f;            // an edge whose two sides differ by more (the cosine) is a line
static V3 way_of(const OneEven *e, uint32_t f) { const Tri t = AT(e->t, f); return cross(sub(AT(e->p, t.v[1]), AT(e->p, t.v[0])), sub(AT(e->p, t.v[2]), AT(e->p, t.v[0]))); }
static uint32_t part_of(const OneEven *e, uint32_t f) { return AT(e->from->label_part, AT(e->label, f)); }
static inline uint32_t corner_on(const OneEven *e, uint32_t c) { return AT(e->t, c / 3).v[c % 3]; }
static inline uint32_t after(uint32_t c) { return c % 3 == 2 ? c - 2 : c + 1; }

/// How long an edge is to be at a place.
static float wanted(const OneEven *e, V3 p) {
    Near n;
    if (!bvh_nearest(e->line, p, FLT_MAX, &n)) return FLT_MAX;
    const OneBit *b = &AT(*e->bits, n.tri);
    const float size = AT(e->size, b->joint);
    float at = b->k > 0.f ? withinf(size, .5f * e->detail * b->k / ONE_ROUND, e->detail * b->k / ONE_ROUND) : size;
    float o = at + .45f * mostf(n.d - .8f * b->k, 0.f);
    if (b->fold > 0.f) o = leastf(o, .33f * b->fold + .4f * mostf(n.d - 2.5f * b->fold, 0.f));
    // A joint hardly round at all is not cut into dust.
    o = mostf(o, size / 16.f);
    return n.d > 2.5f * mostf(b->k, size) ? FLT_MAX : o;
}
/// Whether the maker's own points may go: only near by.
static bool near_by(const OneEven *e, V3 p) {
    Near n;
    if (!bvh_nearest(e->line, p, FLT_MAX, &n)) return false;
    const OneBit *b = &AT(*e->bits, n.tri);
    return n.d < mostf(1.5f * b->k, .8f * AT(e->size, b->joint));
}
/// Back onto the part, where that looks the same way; else it stays.
static V3 back(const OneEven *e, uint32_t part, V3 p, V3 way, float far) {
    Near n;
    if (e->melted) return p;
    if (!bvh_nearest(&e->from->trees[part], p, far, &n)) return p;
    const Tri3 *t = &AT(e->from->trees[part].tris, n.tri);
    return dot(unit(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0]))), way) > .2f ? n.at : p;
}
typedef struct { OneRound r; Flags line, lines; } Knit;     // line: by corner, whether the edge from it is one; lines: how many of those at each point, 3 for more
static Knit knit(Mem *mem, const OneEven *e) {
    Knit k = {.r = onebody_round(mem, e->p.n, &e->t)};
    V3s way = {0};
    SIZED(mem, way, e->t.n);
    for (size_t f = 0; f < way.n; f++) way.p[f] = unit(way_of(e, (uint32_t)f));
    SIZED(mem, k.line, e->t.n * 3); SIZED(mem, k.lines, e->p.n); FILL(k.lines, 0);
    for (uint32_t c = 0; c < k.line.n; c++) {
        const uint32_t w = k.r.twin.p[c], f = c / 3, g = w / 3;
        k.line.p[c] = w == NONE || AT(e->label, f) != AT(e->label, g) || dot(way.p[f], AT(way, g)) < SHARP;
        if (!k.line.p[c] || (w != NONE && w < c)) continue;
        const uint32_t a = corner_on(e, c), b = corner_on(e, after(c));
        if (AT(k.lines, a) < 3) k.lines.p[a]++;
        if (AT(k.lines, b) < 3) k.lines.p[b]++;
    }
    return k;
}
static V3 onto_line(const OneEven *e, V3 p, float far) { Near n; return e->edges && bvh_nearest(e->edges, p, far, &n) ? n.at : p; }

typedef struct { OneEven *e; Ids at; } Wanting;
static void want_some(void *of, size_t from, size_t to) { Wanting *w = of; for (size_t i = from; i < to; i++) AT(w->e->want, i) = wanted(w->e, AT(w->e->p, i)); }

static bool cut(OneEven *e) {
    Mem own;
    mem_open(&own);
    const Knit k = knit(&own, e);
    Ids mid = {0};
    SIZED(&own, mid, e->t.n * 3); FILL(mid, NONE);
    const size_t had = e->p.n;
    if (had > 6000000) { mem_close(&own); return false; }
    for (uint32_t c = 0; c < mid.n; c++) {
        const uint32_t w = k.r.twin.p[c], a = corner_on(e, c), b = corner_on(e, after(c));
        if (w == NONE || w < c) continue;
        const V3 p = AT(e->p, a), q = AT(e->p, b);
        const float l = len(sub(p, q)), want = leastf(AT(e->want, a), AT(e->want, b));
        if (!(l > 1.45f * want)) continue;
        V3 x = lerp(p, q, .5f);
        x = k.line.p[c] ? onto_line(e, x, .3f * l) : back(e, part_of(e, c / 3), x, unit(add(way_of(e, c / 3), way_of(e, w / 3))), .3f * l);
        mid.p[c] = AT(mid, w) = (uint32_t)e->p.n;
        PUSH(e->mem, e->p, x); PUSH(e->mem, e->held, 0); PUSH(e->mem, e->want, 0.f);
        PUSH(e->mem, e->fine, mostf(AT(e->fine, a), AT(e->fine, b))); PUSH(e->mem, e->lost, mostf(AT(e->lost, a), AT(e->lost, b)));
    }
    if (e->p.n > had) {
        for (size_t i = had; i < e->p.n; i++) e->want.p[i] = wanted(e, e->p.p[i]);
        Tris t = {0};
        Ids label = {0};
        for (size_t f = 0; f < e->t.n; f++) {
            Tri out[4];
            const int n = net_halved(e->p, e->t.p[f], mid.p + f * 3, out);
            for (int i = 0; i < n; i++) { PUSH(e->mem, t, SPOT(out, i)); PUSH(e->mem, label, e->label.p[f]); }
        }
        LET_GO(e->mem, e->t); LET_GO(e->mem, e->label);
        e->t = t; e->label = label;
    }
    const bool any = e->p.n > had;
    mem_close(&own);
    return any;
}
/// Triangles that are gone and points nobody has go. `gone`: 1 for such a triangle.
static void swept(OneEven *e, const Flags *gone) {
    size_t n = 0, m = 0;
    Ids to = {0};
    SIZED(e->mem, to, e->p.n); FILL(to, NONE);
    for (size_t f = 0; f < e->t.n; f++) if (!gone->p[f]) { e->t.p[n] = e->t.p[f]; e->label.p[n++] = e->label.p[f]; }
    e->t.n = e->label.n = n;
    // Held points come first and are named from outside: they keep their numbers.
    for (size_t i = 0; i < e->p.n; i++) if (e->held.p[i] == 2) to.p[i] = 0;
    for (size_t f = 0; f < n; f++) for (int k = 0; k < 3; k++) AT(to, e->t.p[f].v[k]) = 0;
    for (size_t i = 0; i < to.n; i++) if (!to.p[i]) { e->p.p[m] = e->p.p[i]; e->held.p[m] = e->held.p[i]; e->want.p[m] = e->want.p[i]; AT(e->fine, m) = AT(e->fine, i); AT(e->lost, m) = AT(e->lost, i); to.p[i] = (uint32_t)m++; }
    e->p.n = e->held.n = e->want.n = e->fine.n = e->lost.n = m;
    for (size_t f = 0; f < n; f++) for (int k = 0; k < 3; k++) e->t.p[f].v[k] = to.p[e->t.p[f].v[k]];
    LET_GO(e->mem, to);
}
/// How far the form may go from what it was at a point: a fold, a lid, a wrinkle the maker drew near a joint stays, what is only finer than it need be goes.
static float leave(const OneEven *e, uint32_t i) { const float want = AT(e->want, i); return withinf(.2f * AT(e->fine, i), .01f * want, .03f * want); }
/// Point a goes into b, if nothing is spoilt by it.
static bool drawn(OneEven *e, const Knit *k, uint32_t c, bool from_first, Flags *gone, Flags *busy, Ids *mark, uint32_t turn, Flags may) {
    const uint32_t x = corner_on(e, c), y = corner_on(e, after(c)), a = from_first ? x : y, b = from_first ? y : x;
    if (AT(e->held, a) || !AT(may, a)) return false;
    const bool line = AT(k->line, c);
    const uint32_t lines = AT(k->lines, a);
    if (lines && !(line && lines == 2)) return false;
    const V3 pa = AT(e->p, a), pb = AT(e->p, b);
    const float want = AT(e->want, a);
    if (lines) {        // only where the line goes straight on
        for (uint32_t i = AT(k->r.start, a); i < AT(k->r.start, a + 1); i++) {
            const uint32_t q = k->r.corner.p[i], in = q % 3 ? q - 1 : q + 2;
            const uint32_t o = AT(k->line, q) ? corner_on(e, after(q)) : AT(k->line, in) ? corner_on(e, in) : NONE;
            if (o != NONE && o != b && dot(unit(sub(pa, AT(e->p, o))), unit(sub(pb, pa))) < .8f) return false;
        }
    }
    size_t both = 0;
    for (uint32_t i = AT(k->r.start, a); i < AT(k->r.start, a + 1); i++) { const uint32_t q = after(k->r.corner.p[i]); AT(*mark, corner_on(e, q)) = turn; AT(*mark, corner_on(e, after(q))) = turn; }
    for (uint32_t i = AT(k->r.start, b); i < AT(k->r.start, b + 1); i++) {
        const uint32_t q = after(k->r.corner.p[i]);
        for (int j = 0; j < 2; j++) { const uint32_t v = corner_on(e, j ? after(q) : q); if (v != a && AT(*mark, v) == turn) { AT(*mark, v) = 0; both++; } }
    }
    if (both != 2) return false;
    float near = FLT_MAX;
    for (uint32_t i = AT(k->r.start, a); i < AT(k->r.start, a + 1); i++) {
        const uint32_t q = k->r.corner.p[i], f = q / 3;
        Tri t = AT(e->t, f);
        if (t.v[0] == b || t.v[1] == b || t.v[2] == b) continue;
        const V3 was = way_of(e, f);
        t.v[q % 3] = b;
        const V3 u = sub(AT(e->p, t.v[1]), AT(e->p, t.v[0])), v = sub(AT(e->p, t.v[2]), AT(e->p, t.v[0])), w = sub(v, u), is = cross(u, v);
        const float most_ = mostf(mostf(len(u), len(v)), len(w));
        if (most_ > 1.6f * want && most_ > 1.01f * mostf(mostf(len(sub(AT(e->p, AT(e->t, f).v[0]), AT(e->p, AT(e->t, f).v[1]))), len(sub(AT(e->p, AT(e->t, f).v[1]), AT(e->p, AT(e->t, f).v[2])))), len(sub(AT(e->p, AT(e->t, f).v[2]), AT(e->p, AT(e->t, f).v[0]))))) return false;
        if (len(is) < 1e-3f * most_ * most_ && len(was) > len(is)) return false;
        if (len(was) > 1e-3f * most_ * most_ && dot(unit(was), unit(is)) < .85f) return false;
        const V3 o = AT(e->p, t.v[0]);
        near = leastf(near, len(sub(pa, nearest_on(pa, &(Tri3){{o, add(o, u), add(o, v)}}))));
    }
    // On a line it lies beside the new one, which is an edge of those.
    const float lost = AT(e->lost, a) + (near < FLT_MAX ? near : 0.f);
    if (lost > leave(e, a)) return false;
    AT(e->lost, b) = mostf(AT(e->lost, b), lost);
    for (int s = 0; s < 2; s++) { const uint32_t o = s ? b : a; for (uint32_t i = AT(k->r.start, o); i < AT(k->r.start, o + 1); i++) { const Tri t = AT(e->t, k->r.corner.p[i] / 3); for (int j = 0; j < 3; j++) AT(*busy, t.v[j]) = 1; } }
    for (uint32_t i = AT(k->r.start, a); i < AT(k->r.start, a + 1); i++) {
        const uint32_t f = k->r.corner.p[i] / 3;
        Tri *t = &AT(e->t, f);
        if (t->v[0] == b || t->v[1] == b || t->v[2] == b) AT(*gone, f) = 1;
        else for (int j = 0; j < 3; j++) if (t->v[j] == a) t->v[j] = b;
    }
    return true;
}
typedef struct { const OneEven *e; Flags *may; } May;
static void may_some(void *of, size_t from, size_t to) { May *w = of; for (size_t i = from; i < to; i++) AT(*w->may, i) = !w->e->held.p[i] && near_by(w->e, w->e->p.p[i]); }
static bool gathered(OneEven *e) {
    Mem own;
    mem_open(&own);
    const Knit k = knit(&own, e);
    Flags gone = {0}, busy = {0}, may = {0};
    Ids mark = {0};
    SIZED(&own, gone, e->t.n); FILL(gone, 0);
    SIZED(&own, busy, e->p.n); FILL(busy, 0);
    SIZED(&own, may, e->p.n); SIZED(&own, mark, e->p.n); FILL(mark, 0);
    share(may.n, 512, e->threads, may_some, &(May){e, &may});
    Keyeds short_ = {0}, spare = {0};
    for (uint32_t c = 0; c < k.line.n; c++) {
        const uint32_t w = k.r.twin.p[c], a = corner_on(e, c), b = corner_on(e, after(c));
        if (w == NONE || w < c || (!may.p[a] && !AT(may, b))) continue;
        const float l = len(sub(AT(e->p, a), AT(e->p, b)));
        uint32_t bits_;
        memcpy(&bits_, &l, 4);
        if (l < .72f * leastf(AT(e->want, a), AT(e->want, b))) PUSH(&own, short_, (Keyed){bits_, c});
    }
    sort_keyed(&own, &short_, &spare, 1);
    size_t many = 0;
    uint32_t turn = 0;
    for (size_t i = 0; i < short_.n; i++) {
        const uint32_t c = short_.p[i].v, a = corner_on(e, c), b = corner_on(e, after(c));
        if (busy.p[a] || busy.p[b]) continue;
        // The one with fewer lines goes first.
        const bool first = AT(k.lines, a) <= AT(k.lines, b);
        if (drawn(e, &k, c, first, &gone, &busy, &mark, ++turn, may) || drawn(e, &k, c, !first, &gone, &busy, &mark, ++turn, may)) many++;
    }
    if (many) swept(e, &gone);
    mem_close(&own);
    return many > 0;
}
static float narrow(V3 a, V3 b, V3 c) {     // the cotangent of the corner at c
    const V3 u = sub(a, c), v = sub(b, c);
    return dot(u, v) / mostf(len(cross(u, v)), 1e-20f);
}
void onebody_turned(OneEven *e, float least_) {
    for (int times = 0; times < 4; times++) {
        Mem own;
        mem_open(&own);
        const Knit k = knit(&own, e);
        Flags busy = {0}, may = {0};
        SIZED(&own, busy, e->p.n); FILL(busy, 0);
        SIZED(&own, may, e->p.n);
        share(may.n, 512, e->threads, may_some, &(May){e, &may});
        size_t many = 0;
        for (uint32_t c = 0; c < k.line.n; c++) {
            const uint32_t w = k.r.twin.p[c];
            if (w == NONE || w < c || k.line.p[c]) continue;
            const uint32_t a = corner_on(e, c), b = corner_on(e, after(c)), x = corner_on(e, after(after(c))), y = corner_on(e, after(after(w)));
            if ((!may.p[a] && !AT(may, b) && !AT(may, x) && !AT(may, y)) || busy.p[a] || busy.p[b] || busy.p[x] || busy.p[y] || x == y) continue;
            const V3 pa = AT(e->p, a), pb = AT(e->p, b), px = AT(e->p, x), py = AT(e->p, y);
            if (narrow(pa, pb, px) + narrow(pa, pb, py) > -.02f) continue;
            bool there = false;
            for (uint32_t i = AT(k.r.start, x); i < AT(k.r.start, x + 1) && !there; i++) { const Tri t = AT(e->t, k.r.corner.p[i] / 3); there = t.v[0] == y || t.v[1] == y || t.v[2] == y; }
            if (there) continue;
            const V3 was = unit(add(way_of(e, c / 3), way_of(e, w / 3))), one = unit(cross(sub(py, pa), sub(px, pa))), two = unit(cross(sub(px, pb), sub(py, pb)));
            if (dot(one, was) < least_ || dot(two, was) < least_) continue;
            AT(e->t, c / 3) = (Tri){{a, y, x}};
            AT(e->t, w / 3) = (Tri){{b, x, y}};
            busy.p[a] = busy.p[b] = busy.p[x] = busy.p[y] = 1;
            many++;
        }
        mem_close(&own);
        if (!many) break;
    }
}
typedef struct { const OneEven *e; const Knit *k; const Flags *may; V3s to; } Easing;
static void ease_some(void *of, size_t from, size_t to) {
    Easing *w = of;
    const OneEven *e = w->e;
    for (size_t i = from; i < to; i++) {
        const V3 p = AT(e->p, i);
        AT(w->to, i) = p;
        if (!AT(*w->may, i) || AT(w->k->lines, i) > 2 || AT(w->k->lines, i) == 1) continue;
        const uint32_t first = AT(w->k->r.start, i), last = AT(w->k->r.start, i + 1);
        V3 ends[2], sum = v3(0.f, 0.f, 0.f), way = sum;
        int n = 0;
        float all = 0.f, far = 0.f, short_ = FLT_MAX;
        for (uint32_t j = first; j < last; j++) {
            const uint32_t c = AT(w->k->r.corner, j), in = after(after(c)), a = corner_on(e, after(c)), b = corner_on(e, in);
            const V3 x = way_of(e, c / 3), pa = AT(e->p, a), pb = AT(e->p, b);
            const float by = len(x);
            sum = add(sum, mul(add(add(pa, pb), p), by / 3.f)); all += by; way = add(way, x);
            far = mostf(far, mostf(len(sub(pa, p)), len(sub(pb, p))));
            short_ = leastf(short_, len(sub(pa, p)));
            if (AT(w->k->line, c) && n < 2) ends[n++] = pa;
            // The edge into it is seen from the other side, but where there is none.
            if (AT(w->k->line, in) && AT(w->k->r.twin, in) == NONE && n < 2) ends[n++] = pb;
        }
        // What was left finer than is wanted has a form that wants it.
        if (!(all > 0.f) || short_ < .4f * AT(e->want, i)) continue;
        if (w->k->lines.p[i] == 2) {
            if (n != 2 || dot(unit(sub(ends[0], p)), unit(sub(p, ends[1]))) < .8f) continue;
            const V3 t = unit(sub(ends[0], ends[1])), m = lerp(ends[0], ends[1], .5f);
            w->to.p[i] = onto_line(e, add(p, mul(t, .6f * dot(sub(m, p), t))), .25f * far);
            continue;
        }
        const V3 n_ = unit(way), d = sub(mul(sum, 1.f / all), p), q = add(p, mul(sub(d, mul(n_, dot(d, n_))), .7f));
        w->to.p[i] = back(e, part_of(e, AT(w->k->r.corner, first) / 3), q, n_, .5f * far);
    }
}
static void eased(OneEven *e) {
    Mem own;
    mem_open(&own);
    const Knit k = knit(&own, e);
    Flags may = {0};
    SIZED(&own, may, e->p.n);
    share(may.n, 512, e->threads, may_some, &(May){e, &may});
    Easing w = {.e = e, .k = &k, .may = &may};
    SIZED(&own, w.to, e->p.n);
    share(e->p.n, 256, e->threads, ease_some, &w);
    // Who turns a triangle over stays.
    Flags stays = {0};
    SIZED(&own, stays, e->p.n); FILL(stays, 0);
    for (int times = 0; times < 4; times++) {
        bool any = false;
        for (size_t f = 0; f < e->t.n; f++) {
            const Tri t = e->t.p[f];
            const V3 a = AT(w.to, t.v[0]), was = way_of(e, (uint32_t)f), is = cross(sub(AT(w.to, t.v[1]), a), sub(AT(w.to, t.v[2]), a));
            if (dot(was, is) >= .5f * len(was) * len(is) && len(is) > .05f * len(was)) continue;
            for (int j = 0; j < 3; j++) if (!stays.p[t.v[j]]) { stays.p[t.v[j]] = 1; w.to.p[t.v[j]] = AT(e->p, t.v[j]); any = true; }
        }
        if (!any) break;
    }
    copy(e->p.p, w.to.p, e->p.n * sizeof *e->p.p);
    SIZED(e->mem, e->want, e->p.n);
    share(e->p.n, 512, e->threads, want_some, &(Wanting){.e = e});
    mem_close(&own);
}
/// Whether a triangle looks into the part it is of: what melted looks out between its parts, never back.
static bool inward(const OneEven *e, uint32_t f) {
    const OneFrom *o = e->from;
    const Tri t = AT(e->t, f);
    const uint32_t part = part_of(e, f);
    const V3 p = mul(add(add(AT(e->p, t.v[0]), AT(e->p, t.v[1])), AT(e->p, t.v[2])), 1.f / 3.f);
    Near n;
    if (!bvh_nearest(&o->trees[part], p, FLT_MAX, &n)) return false;
    const size_t c = (AT(o->first, part) + (size_t)n.tri) * 3;
    return dot(way_of(e, f), add(add(AT(o->ways, c), AT(o->ways, c + 1)), AT(o->ways, c + 2))) < 0.f;
}
void onebody_unfolded(OneEven *e) {
    Mem own;
    mem_open(&own);
    const OneRound r = onebody_round(&own, e->p.n, &e->t);
    Flags bad = {0};
    V3s to = {0};
    SIZED(&own, bad, e->p.n); SIZED(&own, to, e->p.n);
    for (int times = 0; times < 24; times++) {
        bool any = false;
        FILL(bad, 0);
        for (uint32_t c = 0; c < r.twin.n; c++) {
            const uint32_t w = r.twin.p[c], f = c / 3, g = w / 3;
            if (w == NONE || w < c || dot(unit(way_of(e, f)), unit(way_of(e, g))) > -.1f || (!inward(e, f) && !inward(e, g))) continue;
            for (int k = 0; k < 3; k++) AT(bad, AT(e->t, f).v[k]) = AT(bad, AT(e->t, g).v[k]) = 1;
            any = true;
        }
        if (!any) break;
        copy(to.p, e->p.p, e->p.n * sizeof *to.p);
        for (size_t i = 0; i < e->p.n; i++) {
            if (!bad.p[i] || e->held.p[i]) continue;
            V3 sum = v3(0.f, 0.f, 0.f);
            const uint32_t a = AT(r.start, i), b = AT(r.start, i + 1);
            for (uint32_t j = a; j < b; j++) { const uint32_t c = AT(r.corner, j); sum = add(sum, add(AT(e->p, corner_on(e, after(c))), AT(e->p, corner_on(e, after(after(c)))))); }
            if (b > a) to.p[i] = lerp(e->p.p[i], mul(sum, .5f / (float)(b - a)), .7f);
        }
        copy(e->p.p, to.p, e->p.n * sizeof *to.p);
    }
    mem_close(&own);
}
void onebody_again(OneEven *e) {
    e->melted = true;
    SIZED(e->mem, e->want, e->p.n);
    share(e->p.n, 512, e->threads, want_some, &(Wanting){.e = e});
    for (int i = 0; i < 4 && gathered(e); i++) ;
    for (int i = 0; i < 4 && cut(e); i++) ;
    onebody_turned(e, .9f);
    for (int i = 0; i < 2 && gathered(e); i++) ;
    e->melted = false;
}
void onebody_evened(OneEven *e) {
    Floats many = {0};
    SIZED(e->mem, many, e->p.n); FILL(many, 0.f);
    SIZED(e->mem, e->fine, e->p.n); FILL(e->fine, 0.f);
    SIZED(e->mem, e->lost, e->p.n); FILL(e->lost, 0.f);
    for (uint32_t c = 0; c < e->t.n * 3; c++) {
        const uint32_t a = corner_on(e, c), b = corner_on(e, after(c));
        const float l = len(sub(AT(e->p, a), AT(e->p, b)));
        e->fine.p[a] += l; e->fine.p[b] += l; AT(many, a) += 1.f; AT(many, b) += 1.f;
    }
    for (size_t i = 0; i < many.n; i++) e->fine.p[i] /= mostf(many.p[i], 1.f);
    LET_GO(e->mem, many);
    SIZED(e->mem, e->want, e->p.n);
    share(e->p.n, 512, e->threads, want_some, &(Wanting){.e = e});
    // What was sharp, and where stretches meet, before anything moves.
    Bvh lines;
    Tri3s l = {0};
    { const Knit k = knit(e->mem, e); for (uint32_t c = 0; c < k.line.n; c++) if (k.line.p[c] && (AT(k.r.twin, c) == NONE || c < k.r.twin.p[c])) { const V3 a = AT(e->p, corner_on(e, c)), b = AT(e->p, corner_on(e, after(c))); PUSH(e->mem, l, ((Tri3){{a, b, b}})); } }
    if (l.n) { lines = bvh_new(e->mem, l, e->threads); e->edges = &lines; }
    for (int times = 0; times < 5; times++) {
        for (int i = 0; i < 8 && cut(e); i++) ;
        for (int i = 0; i < 6 && gathered(e); i++) ;
        onebody_turned(e, .9f);
        eased(e);
        eased(e);
    }
    onebody_turned(e, .9f);
    e->edges = NULL;
}

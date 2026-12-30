// An even net over a body's skin: edges split, drawn together and turned until all are about as long as was asked, creases and rims kept as lines.
#include "other/meshopt.h"
#include "solid/net.h"
#include "retopo/in.h"

static bool in(Tri t, uint32_t v) { return t.v[0] == v || t.v[1] == v || t.v[2] == v; }
static bool listed(const Ids *l, uint32_t v) { for (size_t i = 0; i < l->n; i++) if (l->p[i] == v) return true; return false; }
static void dropped(Ids *l, uint32_t v) { size_t n = 0; for (size_t i = 0; i < l->n; i++) if (l->p[i] != v) l->p[n++] = l->p[i]; l->n = n; }
static uint32_t third(Tri t, uint32_t a, uint32_t b) { for (int k = 0; k < 3; k++) if (t.v[k] != a && t.v[k] != b) return t.v[k]; return NONE; }
static float apart(const RetopoWeave *w, uint32_t a, uint32_t b) { return len(sub(AT(w->p, a), AT(w->p, b))); }
/// How long the edge between two points should be.
static float wanted(const RetopoWeave *w, uint32_t a, uint32_t b) { return leastf(AT(w->size, a), AT(w->size, b)); }
bool retopo_lined(const RetopoWeave *w, uint32_t a, uint32_t b) { return listed(&AT(w->line, a), b); }
static void keep_line(RetopoWeave *w, uint32_t a, uint32_t b) { if (a == b || retopo_lined(w, a, b)) return; PUSH(w->mem, AT(w->line, a), b); PUSH(w->mem, AT(w->line, b), a); }
static bool drop_line(RetopoWeave *w, uint32_t a, uint32_t b) { if (!retopo_lined(w, a, b)) return false; dropped(&AT(w->line, a), b); dropped(&AT(w->line, b), a); return true; }

/// Triangles that are gone leave the list, and each point's own are found anew.
void retopo_index(RetopoWeave *w) {
    size_t n = 0;
    for (size_t i = 0; i < w->tris.n; i++) { const Tri t = AT(w->tris, i); if (t.v[0] != NONE) { AT(w->tris, n) = t; n++; } }
    w->tris.n = n;
    while (w->of.n < w->p.n) PUSH(w->mem, w->of, ((Ids){0}));
    while (w->line.n < w->p.n) PUSH(w->mem, w->line, ((Ids){0}));
    while (w->held.n < w->p.n) PUSH(w->mem, w->held, 0);
    for (size_t i = 0; i < w->of.n; i++) AT(w->of, i).n = 0;
    for (size_t i = 0; i < n; i++) for (int k = 0; k < 3; k++) PUSH(w->mem, AT(w->of, AT(w->tris, i).v[k]), (uint32_t)i);
}
size_t retopo_beside(const RetopoWeave *w, uint32_t a, uint32_t b, uint32_t out[2]) {
    const Ids *l = &AT(w->of, a);
    size_t n = 0;
    for (size_t i = 0; i < l->n; i++) if (in(AT(w->tris, l->p[i]), b)) { if (n < 2) out[n] = l->p[i]; n++; }
    return n;
}
void retopo_round(const RetopoWeave *w, uint32_t v, Ids *out) {
    out->n = 0;
    const Ids *l = &AT(w->of, v);
    for (size_t i = 0; i < l->n; i++) for (int k = 0; k < 3; k++) {
        const uint32_t x = AT(w->tris, l->p[i]).v[k];
        size_t at = 0;
        if (x == v) continue;
        while (at < out->n && out->p[at] < x) at++;
        if (at < out->n && out->p[at] == x) continue;
        PUSH(w->mem, *out, x);
        for (size_t j = out->n - 1; j > at; j--) out->p[j] = out->p[j - 1];
        out->p[at] = x;
    }
}
/// Whether a point is free enough to go into another: a corner stays, one on a line goes along it alone.
bool retopo_may_go(const RetopoWeave *w, uint32_t from, uint32_t to) {
    if (AT(w->held, from)) return false;
    const size_t n = AT(w->line, from).n;
    return !n || (n == 2 && retopo_lined(w, from, to));
}
bool retopo_draw(RetopoWeave *w, uint32_t from, uint32_t to, Ids *ra, Ids *rb) {
    uint32_t both[2] = {0, 0};
    const size_t sides = retopo_beside(w, from, to, both);
    if (sides != 1 && sides != 2) return false;
    // Only the points beside the edge may be neighbours of both ends, or the skin would pinch.
    retopo_round(w, from, ra);
    retopo_round(w, to, rb);
    size_t common = 0;
    for (size_t x = 0, y = 0; x < ra->n && y < rb->n;) { if (ra->p[x] < rb->p[y]) x++; else if (ra->p[x] > rb->p[y]) y++; else { common++; x++; y++; } }
    if (common != sides) return false;
    // Two rims of one skin are not to meet, and a body of four faces is the least there is.
    if (sides == 2 && ra->n <= 3 && rb->n <= 3) return false;
    // A line that ends at both would become none, or two lines one.
    const bool lined = retopo_lined(w, from, to);
    if (AT(w->line, from).n && !lined) return false;
    if (lined) {
        const Ids *l = &AT(w->line, from);
        for (size_t j = 0; j < l->n; j++) if (l->p[j] != to && retopo_lined(w, l->p[j], to)) return false;
    }
    for (size_t s = 0; s < sides; s++) {
        const Tri v = AT(w->tris, both[s]);
        AT(w->tris, both[s]) = (Tri){{NONE, NONE, NONE}};
        for (int k = 0; k < 3; k++) dropped(&AT(w->of, v.v[k]), both[s]);
        // A line along a side that goes lies on the other side from now on, which is the same edge once both ends are one.
    }
    const Ids moved = AT(w->of, from);
    for (size_t j = 0; j < moved.n; j++) { Tri *t = &AT(w->tris, moved.p[j]); for (int k = 0; k < 3; k++) if (t->v[k] == from) t->v[k] = to; PUSH(w->mem, AT(w->of, to), moved.p[j]); }
    AT(w->of, from).n = 0;
    while (AT(w->line, from).n) { const uint32_t o = AT(w->line, from).p[0]; (void)drop_line(w, from, o); if (o != to) keep_line(w, o, to); }
    return true;
}
bool retopo_turn(RetopoWeave *w, uint32_t a, uint32_t b) {
    uint32_t st[2] = {0, 0}, none[2];
    if (retopo_lined(w, a, b) || retopo_beside(w, a, b, st) != 2) return false;
    const uint32_t s = st[0], t = st[1], c = third(AT(w->tris, s), a, b), d = third(AT(w->tris, t), a, b);
    if (c == NONE || d == NONE || c == d || retopo_beside(w, c, d, none)) return false;
    const Tri v = AT(w->tris, s);
    int k = 0;
    while (k < 3 && v.v[k] != c) k++;
    const uint32_t p = v.v[(k + 1) % 3], q = v.v[(k + 2) % 3];
    AT(w->tris, s) = (Tri){{c, p, d}};
    AT(w->tris, t) = (Tri){{c, d, q}};
    dropped(&AT(w->of, q), s);
    dropped(&AT(w->of, p), t);
    PUSH(w->mem, AT(w->of, d), s);
    PUSH(w->mem, AT(w->of, c), t);
    return true;
}
typedef struct { const RetopoWeave *w; V3s to; const V3s *was; } Waying;
static void way_some(void *of, size_t from, size_t to) {
    Waying *y = of;
    for (size_t i = from; i < to; i++) {
        V3 n = v3(0.f, 0.f, 0.f);
        const Ids *l = &AT(y->w->of, i);
        for (size_t j = 0; j < l->n; j++) {
            const Tri t = AT(y->w->tris, l->p[j]);
            // By the angle it has there, so that how it is cut into triangles does not matter.
            int k = 0;
            while (k < 2 && t.v[k] != i) k++;
            const V3 a = AT(y->w->p, t.v[k]), u = unit(sub(AT(y->w->p, t.v[(k + 1) % 3]), a)), v = unit(sub(AT(y->w->p, t.v[(k + 2) % 3]), a));
            n = add(n, mul(unit(cross(u, v)), acosf(withinf(dot(u, v), -1.f, 1.f))));
        }
        AT(y->to, i) = unit(n);
    }
}
V3s retopo_ways(Mem *mem, const RetopoWeave *w) {
    Waying y = {.w = w};
    SIZED(mem, y.to, w->p.n);
    share(w->p.n, PIECE, w->threads, way_some, &y);
    return y.to;
}

// ---- made even
LIST(uint64_t, Pairs);
static Pairs edges_in(const RetopoWeave *w) {
    Pairs e = {0};
    for (size_t i = 0; i < w->tris.n; i++) { const Tri t = AT(w->tris, i); if (t.v[0] != NONE) for (int k = 0; k < 3; k++) PUSH(w->mem, e, pair_of(t.v[k], t.v[(k + 1) % 3])); }
    sort_numbers(e.p, e.n);
    size_t n = 0;
    for (size_t i = 0; i < e.n; i++) if (!i || e.p[i] != e.p[n - 1]) e.p[n++] = e.p[i];
    e.n = n;
    return e;
}
static void split(RetopoWeave *w, float part) {
    for (int pass = 0; pass < 14; pass++) {
        Pairs all = edges_in(w);
        size_t n = 0;
        for (size_t i = 0; i < all.n; i++) { const uint64_t e = AT(all, i); const uint32_t a = (uint32_t)(e >> 32), b = (uint32_t)e; if (apart(w, a, b) > wanted(w, a, b) * part * 1.4f) all.p[n++] = e; }
        all.n = n;
        if (!n || w->tris.n > 4000000) break;
        Seen mid;
        seen_open(&mid, w->mem, n);
        for (size_t i = 0; i < n; i++) {
            const uint32_t a = (uint32_t)(AT(all, i) >> 32), b = (uint32_t)AT(all, i), m = (uint32_t)w->p.n;
            const V3 half = lerp(AT(w->p, a), AT(w->p, b), .5f);
            const float size = (AT(w->size, a) + AT(w->size, b)) / 2.f;
            PUSH(w->mem, w->p, half);
            PUSH(w->mem, w->size, size);
            PUSH(w->mem, w->line, ((Ids){0}));
            PUSH(w->mem, w->held, 0);
            *solid_seen(&mid, AT(all, i)) = m;
            if (drop_line(w, a, b)) { keep_line(w, a, m); keep_line(w, m, b); }
        }
        Tris out = {0};
#define TRI(x, y, z) PUSH(w->mem, out, (Tri){{x, y, z}})
        for (size_t i = 0; i < w->tris.n; i++) {
            const Tri t = AT(w->tris, i);
            uint32_t m[3];
            int cut = 0, k = 0;
            if (t.v[0] == NONE) continue;
            for (int j = 0; j < 3; j++) { m[j] = solid_found(&mid, pair_of(t.v[j], t.v[(j + 1) % 3])); cut += m[j] != NONE; }
            if (cut == 0) PUSH(w->mem, out, t);
            else if (cut == 1) {
                while (m[k] == NONE) k++;
                const uint32_t a = t.v[k], b = t.v[(k + 1) % 3], c = t.v[(k + 2) % 3];
                TRI(a, m[k], c);
                TRI(m[k], b, c);
            } else if (cut == 2) {
                while (m[k] != NONE) k++;
                const uint32_t a = t.v[k], b = t.v[(k + 1) % 3], c = t.v[(k + 2) % 3], x = m[(k + 1) % 3], y = m[(k + 2) % 3];
                TRI(x, c, y);
                if (apart(w, a, x) < apart(w, b, y)) { TRI(a, b, x); TRI(a, x, y); } else { TRI(a, b, y); TRI(b, x, y); }
            } else { TRI(t.v[0], m[0], m[2]); TRI(m[0], t.v[1], m[1]); TRI(m[2], m[1], t.v[2]); TRI(m[0], m[1], m[2]); }
        }
#undef TRI
        w->tris = out;
    }
    retopo_index(w);
}
/// Whether a triangle of `v` other than those two would turn over if `v` went to `at`.
static bool turns_over(const RetopoWeave *w, uint32_t v, uint32_t other, V3 at) {
    const Ids *l = &AT(w->of, v);
    for (size_t j = 0; j < l->n; j++) {
        const Tri t = AT(w->tris, l->p[j]);
        if (in(t, other)) continue;
        V3 q[3];
        for (int k = 0; k < 3; k++) q[k] = t.v[k] == v ? at : AT(w->p, t.v[k]);
        if (dot(unit(retopo_way(w, t)), unit(cross(sub(q[1], q[0]), sub(q[2], q[0])))) < .3f) return true;
    }
    return false;
}
static void collapse(RetopoWeave *w, float part) {
    Pairs all = edges_in(w);
    Keyeds shorts = {0}, spare = {0};
    for (size_t i = 0; i < all.n; i++) {
        const uint64_t e = AT(all, i);
        const uint32_t a = (uint32_t)(e >> 32), b = (uint32_t)e;
        const float l = apart(w, a, b);
        if (l < wanted(w, a, b) * part * .75f) PUSH(w->mem, shorts, ((Keyed){risingf(l), (uint32_t)i}));
    }
    sort_keyed(w->mem, &shorts, &spare, w->threads);
    Ids ra = {0}, rb = {0};
    for (size_t i = 0; i < shorts.n; i++) {
        const uint64_t e = AT(all, AT(shorts, i).v);
        const uint32_t a = (uint32_t)(e >> 32), b = (uint32_t)e;
        if (!AT(w->of, a).n || !AT(w->of, b).n || apart(w, a, b) >= wanted(w, a, b) * part * .75f) continue;
        for (int turn = 0; turn < 2; turn++) {
            const uint32_t from = turn ? b : a, to = turn ? a : b;
            if (!retopo_may_go(w, from, to)) continue;
            const bool both = retopo_may_go(w, to, from) && !AT(w->line, from).n;
            const V3 at = both ? lerp(AT(w->p, a), AT(w->p, b), .5f) : AT(w->p, to);
            const float most_ = wanted(w, a, b) * part * 1.4f;
            bool bad = turns_over(w, from, to, at) || (both && turns_over(w, to, from, at));
            for (int s = 0; s < 2 && !bad; s++) {
                retopo_round(w, s ? to : from, &ra);
                for (size_t j = 0; j < ra.n && !bad; j++) bad = ra.p[j] != a && ra.p[j] != b && len(sub(AT(w->p, ra.p[j]), at)) > most_;
            }
            if (bad || !retopo_draw(w, from, to, &ra, &rb)) continue;
            AT(w->p, to) = at;
            break;
        }
    }
    retopo_index(w);
}
static int off_by(size_t n, int more, int want) { const int x = (int)n + more - want; return x * x; }
static int want_at(const RetopoWeave *w, uint32_t v) { return AT(w->line, v).n ? 5 : 6; }
static void flip(RetopoWeave *w) {
    Pairs all = edges_in(w);
    for (size_t i = 0; i < all.n; i++) {
        const uint32_t a = (uint32_t)(AT(all, i) >> 32), b = (uint32_t)AT(all, i);
        uint32_t st[2] = {0, 0};
        if (retopo_lined(w, a, b) || retopo_beside(w, a, b, st) != 2) continue;
        const Tri s = AT(w->tris, st[0]), t = AT(w->tris, st[1]);
        const uint32_t c = third(s, a, b), d = third(t, a, b);
        if (c == NONE || d == NONE || c == d) continue;
        const uint32_t v4[4] = {a, b, c, d};
        int was = 0, now = 0;
        for (int k = 0; k < 4; k++) { const int want = want_at(w, v4[k]); const size_t n = AT(w->of, v4[k]).n; was += off_by(n, 0, want); now += off_by(n, k < 2 ? -1 : 1, want); }
        if (now >= was) continue;
        int k = 0;
        while (k < 2 && s.v[k] != c) k++;
        const uint32_t p = s.v[(k + 1) % 3], q = s.v[(k + 2) % 3];
        const V3 ws = retopo_way(w, s), wt = retopo_way(w, t), mean = unit(add(ws, wt));
        if (dot(unit(retopo_way(w, (Tri){{c, p, d}})), mean) < .7f || dot(unit(retopo_way(w, (Tri){{c, d, q}})), mean) < .7f) continue;
        (void)retopo_turn(w, a, b);
    }
}
typedef struct { const RetopoWeave *w; const RetopoForm *f; float part; V3s to; } Smooth;
static void smooth(void *of, size_t from, size_t to) {
    Smooth *s = of;
    const RetopoWeave *w = s->w;
    for (size_t i = from; i < to; i++) {
        const V3 p = AT(w->p, i);
        const Ids *own = &AT(w->of, i), *line = &AT(w->line, i);
        AT(s->to, i) = p;
        if (!own->n || AT(w->held, i)) continue;
        if (line->n == 2) {
            // Along its line, half way between its two there; the line itself stays, cut as fine as it is.
            const V3 a = AT(w->p, line->p[0]), b = AT(w->p, line->p[1]), u = unit(sub(b, a));
            const float ahead = dot(sub(b, p), u), behind = dot(sub(p, a), u), go = (ahead - behind) / 4.f;
            const V3 end = go > 0.f ? b : a;
            const float far = len(sub(end, p));
            if (far > 0.f && ahead > 0.f && behind > 0.f) AT(s->to, i) = add(p, mul(sub(end, p), withinf(fabsf(go) / far, 0.f, .5f)));
            continue;
        }
        if (line->n) continue;
        V3 mid = v3(0.f, 0.f, 0.f), n = mid;
        float sum = 0.f;
        for (size_t j = 0; j < own->n; j++) {
            const Tri t = AT(w->tris, own->p[j]);
            const V3 way = retopo_way(w, t), m = mul(add(add(AT(w->p, t.v[0]), AT(w->p, t.v[1])), AT(w->p, t.v[2])), 1.f / 3.f);
            const float a = len(way);
            n = add(n, way);
            mid = add(mid, mul(m, a));
            sum += a;
        }
        if (!(sum > 0.f)) continue;
        n = unit(n);
        const V3 d = sub(mul(mid, 1.f / sum), p), q = add(p, mul(sub(d, mul(n, dot(d, n))), .8f));
        Near near;
        if (retopo_on_skin(s->f, q, n, AT(w->size, i) * s->part * 4.f, &near)) AT(s->to, i) = near.at;
    }
}
void retopo_even(RetopoWeave *w, const RetopoForm *f, float part, int turns) {
    for (int turn = 0; turn < turns; turn++) {
        split(w, part);
        collapse(w, part);
        flip(w);
        for (int k = 0; k < 2; k++) {
            Smooth s = {w, f, part, {0}};
            SIZED(w->mem, s.to, w->p.n);
            share(w->p.n, PIECE, w->threads, smooth, &s);
            w->p = s.to;
        }
    }
}

// ---- creases
typedef struct { const RetopoForm *f; const V3s *p; const Tris *tris; Pairs edge; Ids side; Flags sharp; float reach, hard, soft; } Creasing;
/// The mean way the skin looks a little to one side of an edge: over a few places, as a rough skin looks everywhere.
static V3 looks(const Creasing *c, V3 at, V3 along, V3 off, V3 up) {
    static const float FAR[6][2] = {{1.f, 0.f}, {1.f, .6f}, {1.f, -.6f}, {1.6f, 0.f}, {.7f, .3f}, {.7f, -.3f}};
    V3 sum = v3(0.f, 0.f, 0.f);
    for (int i = 0; i < 6; i++) {
        const V3 q = add(at, add(mul(off, FAR[i][0] * c->reach), mul(along, FAR[i][1] * c->reach)));
        Near n;
        if (!bvh_nearest(&c->f->tree, q, c->reach * 4.f, &n)) continue;
        const Tri3 *t = &AT(c->f->tree.tris, n.tri);
        const V3 way = unit(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0])));
        if (dot(way, up) > -.2f) sum = add(sum, way);
    }
    return unit(sum);
}
static void crease_some(void *of, size_t from, size_t to) {
    Creasing *c = of;
    for (size_t i = from; i < to; i++) {
        const uint32_t a = (uint32_t)(AT(c->edge, i) >> 32), b = (uint32_t)AT(c->edge, i), s = AT(c->side, i * 2), t = AT(c->side, i * 2 + 1);
        AT(c->sharp, i) = 0;
        if (t == NONE) { AT(c->sharp, i) = 3; continue; }
        const V3 p = AT(*c->p, a), q = AT(*c->p, b), along = unit(sub(q, p));
        V3 off[2], way[2], look[2];
        for (int k = 0; k < 2; k++) {
            const Tri v = AT(*c->tris, k ? t : s);
            const V3 r = AT(*c->p, third(v, a, b)), d = sub(r, p);
            off[k] = unit(sub(d, mul(along, dot(d, along))));
            way[k] = unit(cross(sub(AT(*c->p, v.v[1]), AT(*c->p, v.v[0])), sub(AT(*c->p, v.v[2]), AT(*c->p, v.v[0]))));
        }
        const float turn = dot(way[0], way[1]);
        if (turn > c->soft) continue;
        // Round a pipe the skin turns too, but not at once: what counts is how much of the turn lies close by the edge.
        float least_ = 1.f;
        for (int k = 0; k < 2; k++) {
            const V3 at = lerp(p, q, k ? .7f : .3f);
            for (int j = 0; j < 2; j++) look[j] = looks(c, at, along, off[j], way[j]);
            least_ = k ? mostf(least_, dot(look[0], look[1])) : dot(look[0], look[1]);
        }
        const float at_most = mostf(turn, least_);
        AT(c->sharp, i) = at_most < c->hard ? 2 : at_most < c->soft ? 1 : 0;
    }
}
RetopoWeave retopo_weave(Mem *mem, const RetopoForm *f, const RetopoAsk *ask, float edge, float part) {
    // What lies within a tenth of an edge goes first: grain, and small bevels, which become the sharp edge they stand for.
    Ids index = {0};
    for (size_t i = 0; i < f->tris.n; i++) for (int k = 0; k < 3; k++) PUSH(mem, index, AT(f->tris, i).v[k]);
    // Where two middles meet the point stays, or the skin would leave both there.
    Flags corner = flags(mem, f->p.n);
    for (size_t i = 0; i < f->p.n; i++) { int on = 0; for (int k = 0; k < 3; k++) on += retopo_on_middle(f, AT(f->p, i), k); AT(corner, i) = on > 1 ? THIN_LOCK : 0; }
    const Ids kept = thin_checked(mem, index, f->p, (Floats){0}, (Floats){0}, corner, 12, edge * .08f, THIN_ABSOLUTE);
    RetopoWeave w = {.mem = mem, .threads = f->threads};
    // What was thinned may lie on itself, or touch itself along an edge: there each sheet gets its own.
    Tris less = {0};
    for (size_t i = 0; i < kept.n / 3; i++) PUSH(mem, less, (Tri){{AT(kept, i * 3), AT(kept, i * 3 + 1), AT(kept, i * 3 + 2)}});
    // Points a hair apart are one first: a sliver between them that went leaves a slit.
    const Mesh was = mesh_of_tris(mem, f->p, f->tris), all = mesh_of_tris(mem, f->p, less), near = mesh_weld(mem, &all, edge * 2e-3f, f->threads);
    less.n = 0;
    for (size_t i = 0; i < faces_of(&near); i++) { const Tri t = tri_at(&near, i); if (t.v[0] != t.v[1] && t.v[1] != t.v[2] && t.v[2] != t.v[0]) PUSH(mem, less, t); }
    const Mesh sound = mesh_of_tris(mem, near.at, less);
    Mesh one = mesh_compact(mem, &sound);
    (void)net_unpinched(mem, &was, &one, f->threads);
    w.p = one.at;
    for (size_t i = 0; i < w.p.n; i++) for (int k = 0; k < 3; k++) if (f->halves >> k & 1 && AT(w.p, i).c[k] - f->mid[k] < edge * 4e-3f) AT(w.p, i).c[k] = f->mid[k];
    for (size_t i = 0; i < w.p.n; i++) PUSH(mem, w.size, edge);
    for (size_t i = 0; i < faces_of(&one); i++) PUSH(mem, w.tris, tri_at(&one, i));
    retopo_index(&w);
    Creasing c = {.f = f, .p = &w.p, .tris = &w.tris, .edge = edges_in(&w), .reach = edge * .2f};
    const float sharp = ask->sharp > 0.f ? ask->sharp : 40.f;
    c.hard = cosf(turned_deg(sharp));
    c.soft = cosf(turned_deg(sharp * .7f));
    for (size_t i = 0; i < c.edge.n; i++) { uint32_t s[2] = {NONE, NONE}; const size_t n = retopo_beside(&w, (uint32_t)(AT(c.edge, i) >> 32), (uint32_t)AT(c.edge, i), s); if (n != 2) s[1] = NONE; PUSH(mem, c.side, s[0]); PUSH(mem, c.side, s[1]); }
    SIZED(mem, c.sharp, c.edge.n);
    share(c.edge.n, 64, f->threads, crease_some, &c);
    // A line goes on where it turns a little less; one that is short and hangs on nothing is none.
    for (bool more = true; more;) {
        more = false;
        Flags on = flags(mem, w.p.n);
        for (size_t i = 0; i < c.edge.n; i++) if (AT(c.sharp, i) >= 2) { AT(on, AT(c.edge, i) >> 32) = 1; AT(on, (uint32_t)AT(c.edge, i)) = 1; }
        for (size_t i = 0; i < c.edge.n; i++) if (AT(c.sharp, i) == 1 && (AT(on, AT(c.edge, i) >> 32) || AT(on, (uint32_t)AT(c.edge, i)))) { AT(c.sharp, i) = 2; more = true; }
    }
    Ids group = {0};
    Floats length = zeroes(mem, w.p.n);
    SIZED(mem, group, w.p.n);
    for (size_t i = 0; i < w.p.n; i++) AT(group, i) = (uint32_t)i;
#define ROOT(x) ({ uint32_t r_ = (x); while (AT(group, r_) != r_) { AT(group, r_) = AT(group, AT(group, r_)); r_ = AT(group, r_); } r_; })
    for (size_t i = 0; i < c.edge.n; i++) if (AT(c.sharp, i) >= 2) { const uint32_t a = ROOT((uint32_t)(AT(c.edge, i) >> 32)), b = ROOT((uint32_t)AT(c.edge, i)); AT(group, a > b ? a : b) = a < b ? a : b; }
    for (size_t i = 0; i < c.edge.n; i++) if (AT(c.sharp, i) >= 2) { const uint32_t a = (uint32_t)(AT(c.edge, i) >> 32), b = (uint32_t)AT(c.edge, i); AT(length, ROOT(a)) += apart(&w, a, b); }
    for (size_t i = 0; i < c.edge.n; i++) {
        const uint32_t a = (uint32_t)(AT(c.edge, i) >> 32), b = (uint32_t)AT(c.edge, i);
        if (AT(c.sharp, i) == 3 || (AT(c.sharp, i) == 2 && AT(length, ROOT(a)) > edge * 2.f)) keep_line(&w, a, b);
    }
#undef ROOT
    // An end of a line, a place where several meet, and one where it turns sharply: a corner.
    for (size_t v = 0; v < w.p.n; v++) {
        const Ids *l = &AT(w.line, v);
        if (!l->n) continue;
        if (l->n != 2) { AT(w.held, v) = 1; continue; }
        // How it turns within a third of an edge: a ring cut coarsely turns a little at each point, a corner at once.
        V3 end[2];
        for (int k = 0; k < 2; k++) {
            uint32_t was = (uint32_t)v, at = l->p[k];
            float far = apart(&w, was, at);
            for (int steps = 0; far < edge * .35f && steps < 64; steps++) {
                const Ids *m = &AT(w.line, at);
                if (m->n != 2) break;
                const uint32_t next = m->p[0] == was ? m->p[1] : m->p[0];
                if (next == v) break;
                far += apart(&w, at, next);
                was = at;
                at = next;
            }
            end[k] = unit(sub(AT(w.p, at), AT(w.p, v)));
        }
        if (dot(end[0], end[1]) > -cosf(turned_deg(52.f))) AT(w.held, v) = 1;
    }
    retopo_even(&w, f, part, 5);
    return w;
}

#include "drape/post.h"
#include <stdlib.h>

#define THIN 0.08                      // metres: twice what is in it over its skin is half the thickness of a pole
#define THREAD_ 0.001                  // thinner than that it is a hair, and cloth does not lie on it
#define LONG_ 32.                      // the skin's square over what is in it times its length: 12.6 for a pole, 50 for a board or a disc of ground, hundreds for a shell
enum { POSTS = 400, POST_FACES = 60000, WALLS = 4 };
static uint32_t top_(Ids up, uint32_t v) { while (AT(up, v) != v) v = AT(up, v) = AT(up, AT(up, v)); return v; }
static D3 tri_way(D3s at, Tri v) { return dcross(dsub(AT(at, v.v[1]), AT(at, v.v[0])), dsub(AT(at, v.v[2]), AT(at, v.v[0]))); }
static bool apart_by(D3 alo, D3 ahi, D3 blo, D3 bhi, double by) { for (int k = 0; k < 3; k++) if (alo.c[k] - by > bhi.c[k] || blo.c[k] - by > ahi.c[k]) return true; return false; }

void drape_posts(Mem *mem, const Mesh *body, size_t which, D3 lo, D3 hi, unsigned threads, DrapePosts *to, Mesh *rest) {
    *rest = *body;
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    D3s at = {0};
    for (size_t i = 0; i < body->at.n; i++) PUSH(m, at, wide(AT(body->at, i)));
    const Ids one = drape_one(m, at, 1e-6);
    Ids up = {0};
    SIZED(m, up, at.n);
    for (size_t i = 0; i < at.n; i++) AT(up, i) = AT(one, i);
    const size_t n = body->corners.n / 3;
    for (size_t t = 0; t < n; t++) for (int k = 1; k < 3; k++) AT(up, top_(up, AT(body->corners, t * 3))) = top_(up, AT(body->corners, t * 3 + (size_t)k));
    // How much skin each piece has and how much is in it, from a place of its own.
    typedef struct { D3 lo, hi, from; double skin, in; size_t faces; bool is; } Piece;
    LIST(Piece, Pieces);
    Pieces p = {0};
    ZEROED(m, p, at.n);
    for (size_t t = 0; t < n; t++) {
        Piece *q = &AT(p, top_(up, AT(body->corners, t * 3)));
        D3 v[3];
        for (size_t k = 0; k < 3; k++) v[k] = AT(at, AT(body->corners, t * 3 + k));
        if (!q->faces++) { q->from = q->lo = q->hi = v[0]; }
        for (int k = 0; k < 3; k++) { q->lo = dleast(q->lo, v[k]); q->hi = dmost(q->hi, v[k]); v[k] = dsub(v[k], q->from); }
        q->skin += dlen(dcross(dsub(v[1], v[0]), dsub(v[2], v[0]))) / 2.;
        q->in += ddot(v[0], dcross(v[1], v[2])) / 6.;
    }
    size_t many = 0, faces = 0;
    const double more = dlen(dsub(hi, lo)) * 0.3;
    for (size_t i = 0; i < p.n; i++) {
        Piece *q = &AT(p, i);
        if (q->faces < 4) continue;
        const double in = fabs(q->in), long_ = dlen(dsub(q->hi, q->lo)), half = 2. * in / most(q->skin, 1e-12);
        // Long for what it is thick, too: a ball or a small box has a way out on every side, and is lain on as all else.
        q->is = half > THREAD_ && half < THIN && long_ > 8. * half && q->skin * q->skin < LONG_ * in * long_ && !apart_by(lo, hi, q->lo, q->hi, more);
        many += q->is;
        faces += q->is ? q->faces : 0;
    }
    if (!many || many > POSTS || faces > POST_FACES) { mem_close(&own); return; }
    Ids name = {0}, as = {0};
    SIZED(m, name, p.n);
    FILL(name, NOT_ONE);
    const size_t first = to->n;
    SIZED(m, as, at.n);
    FILL(as, NOT_ONE);
    Flags keep = {0};
    SIZED(m, keep, n);
    for (size_t t = 0; t < n; t++) {
        const uint32_t r = top_(up, AT(body->corners, t * 3));
        const Piece *q = &AT(p, r);
        AT(keep, t) = !q->is;
        if (!q->is) continue;
        if (AT(name, r) == NOT_ONE) {
            AT(name, r) = (uint32_t)to->n;
            PUSH(mem, *to, ((DrapePost){.body = which, .lo = q->lo, .hi = q->hi, .mid = dmul(dadd(q->lo, q->hi), 0.5), .thick = 4. * fabs(q->in) / q->skin, .long_ = dlen(dsub(q->hi, q->lo))}));
        }
        DrapePost *o = &AT(*to, AT(name, r));
        Tri v;
        for (size_t k = 0; k < 3; k++) {
            const uint32_t w = AT(one, AT(body->corners, t * 3 + k));
            if (AT(as, w) == NOT_ONE) { AT(as, w) = (uint32_t)o->at.n; PUSH(mem, o->at, AT(at, w)); }
            v.v[k] = AT(as, w);
        }
        if (v.v[0] == v.v[1] || v.v[1] == v.v[2] || v.v[2] == v.v[0]) continue;
        if (q->in < 0.) { o->turned = true; const uint32_t x = v.v[1]; v.v[1] = v.v[2]; v.v[2] = x; }
        PUSH(mem, o->tris, v);
    }
    size_t kept = first;
    for (size_t i = first; i < to->n; i++) {
        DrapePost o = AT(*to, i);
        V3s thin = {0};
        for (size_t k = 0; k < o.at.n; k++) PUSH(m, thin, narrow(AT(o.at, k)));
        const Mesh form = mesh_of_tris(m, thin, o.tris);
        o.wall = cloth_wall(mem, &form, threads);
        const SideList s = cloth_sides_of(m, o.tris);
        o.sides = COPY_OF(mem, s.ends);
        // Nearer to its middle than half its box is wide where it is bent: the face nearest to that.
        double d;
        D3 on, way;
        if (cloth_wall_look(o.wall, o.mid, (float)o.long_, &d, &on, &way)) o.mid = on;
        // From the point furthest from one end to the one furthest from that.
        size_t a = 0, b = 0;
        for (int turn = 0; turn < 2; turn++) { a = b; for (size_t k = 0; k < o.at.n; k++) if (dlen(dsub(AT(o.at, k), AT(o.at, a))) > dlen(dsub(AT(o.at, b), AT(o.at, a)))) b = k; }
        o.along = dunit(dsub(AT(o.at, b), AT(o.at, a)));
        AT(*to, kept++) = o;
    }
    *rest = mesh_keep(mem, body, keep);
    mem_close(&own);
}

static bool into(const DrapePost *a, const DrapePost *b) {
    if (apart_by(a->lo, a->hi, b->lo, b->hi, 0.)) return false;
    for (size_t e = 0; e < a->sides.n; e++) {
        const D3 p = AT(a->at, AT(a->sides, e).v[0]), q = AT(a->at, AT(a->sides, e).v[1]);
        if (!apart_by(dleast(p, q), dmost(p, q), b->lo, b->hi, 0.) && cloth_wall_between(b->wall, p, q)) return true;
    }
    return false;
}
static uint32_t with_of(DrapePosts p, uint32_t i) { while (AT(p, i).with != i) i = AT(p, i).with; return i; }
static bool against(const DrapePost *a, const DrapePost *b, double near) {
    if (apart_by(a->lo, a->hi, b->lo, b->hi, near)) return false;
    for (size_t e = 0; e < a->sides.n; e++) {
        const D3 p = AT(a->at, AT(a->sides, e).v[0]), d = dsub(AT(a->at, AT(a->sides, e).v[1]), p);
        const int many = (int)ceil(within(dlen(d) / (b->thick * 0.3), 1., 50.));
        for (int k = 0; k < many; k++) {
            const D3 q = dadd(p, dmul(d, (double)k / many));
            double by;
            D3 on, way;
            if (!apart_by(q, q, b->lo, b->hi, near) && cloth_wall_look(b->wall, q, (float)near, &by, &on, &way)) return true;
        }
    }
    return false;
}
void drape_posts_met(DrapePosts posts, double near) {
    for (size_t i = 0; i < posts.n; i++) AT(posts, i).with = (uint32_t)i;
    for (size_t i = 0; i < posts.n; i++) for (size_t j = 0; j < i; j++) {
        const uint32_t a = with_of(posts, (uint32_t)i), b = with_of(posts, (uint32_t)j);
        if (a != b && (against(&AT(posts, i), &AT(posts, j), near) || against(&AT(posts, j), &AT(posts, i), near))) { if (a < b) AT(posts, b).with = a; else AT(posts, a).with = b; }
    }
}
void drape_post_walls(Mem *mem, DrapePosts posts, unsigned threads, ClothWall *walls[4], size_t *many) {
    Mem own;
    mem_open(&own);
    Ids in = {0};
    V3s at[WALLS] = {{0}};
    Tris tris[WALLS] = {{0}};
    *many = 0;
    for (size_t i = 0; i < posts.n; i++) {
        bool full[WALLS] = {false};
        for (size_t j = 0; j < i; j++) if (!full[AT(in, j)]) full[AT(in, j)] = into(&AT(posts, i), &AT(posts, j)) || into(&AT(posts, j), &AT(posts, i));
        uint32_t w = 0;
        while (w < WALLS - 1 && full[w]) w++;
        PUSH(&own, in, w);
        const DrapePost *p = &AT(posts, i);
        const uint32_t first = (uint32_t)at[w].n;
        for (size_t k = 0; k < p->at.n; k++) PUSH(&own, at[w], narrow(AT(p->at, k)));
        for (size_t k = 0; k < p->tris.n; k++) { Tri v = AT(p->tris, k); for (int c = 0; c < 3; c++) v.v[c] += first; PUSH(&own, tris[w], v); }
        if (w + 1 > *many) *many = w + 1;
    }
    for (size_t w = 0; w < *many; w++) { const Mesh all = mesh_of_tris(&own, at[w], tris[w]); walls[w] = cloth_wall(mem, &all, threads); }
    mem_close(&own);
}
const char *drape_post_said(Mem *m, const DrapePost *p, const char *body) {
    return drape_why(m, p->long_ >= 1. ? "%s, the piece of it %.1f m long and %.0f mm thick about (%.2f, %.2f, %.2f)" : "%s, the piece of it %.2f m long and %.0f mm thick about (%.2f, %.2f, %.2f)", body, p->long_, p->thick * 1e3, p->mid.c[0], p->mid.c[1], p->mid.c[2]);
}

// ------------------------------------------------------------------ cloth all on one side of it

static const double SPOTS[13][3] = {{1., 0., 0.}, {0., 1., 0.}, {0., 0., 1.}, {0.75, 0.25, 0.}, {0.5, 0.5, 0.}, {0.25, 0.75, 0.}, {0., 0.75, 0.25}, {0., 0.5, 0.5}, {0., 0.25, 0.75}, {0.25, 0., 0.75}, {0.5, 0., 0.5}, {0.75, 0., 0.25}, {1. / 3., 1. / 3., 1. / 3.}};
static D3 spot(D3s at, Tri t, const double g[3]) { D3 s = d3(0., 0., 0.); for (int k = 0; k < 3; k++) s = dadd(s, dmul(AT(at, t.v[k]), g[k])); return s; }
/// How far from `p` along `way` it is to where one is out of that post, and of whatever one comes into then; `most_` where that is not to be had.
static double out_by(DrapePosts posts, const DrapePost *own, const DrapeRoom *r, D3 p, D3 way, double most_) {
    double t = 1e-5, by, d;
    D3 n, on;
    for (int turn = 0; turn < 12; turn++) {
        const D3 q = dadd(p, dmul(way, t));
        bool in = cloth_wall_ray(own->wall, q, way, most_, &by, &n) && ddot(n, way) > 0.;
        if (!turn && !in) return 0.;
        for (size_t i = 0; i < posts.n && !in; i++) {
            const DrapePost *o = &AT(posts, i);
            if (o != own && !apart_by(q, q, o->lo, o->hi, 0.)) in = cloth_wall_ray(o->wall, q, way, most_, &by, &n) && ddot(n, way) > 0.;
        }
        if (in) by += r->gap;
        for (size_t i = 0; i < r->rest.n && !in; i++) if (cloth_wall_look(r->rest.p[i], q, 0.06f, &d, &on, &n) && d < r->gap * 0.5) { if (ddot(n, way) < 0.1) return most_; by = (r->gap - d) / ddot(n, way); in = true; }
        if (!in && r->floored && q.c[2] < r->floor + r->gap * 0.5) { if (way.c[2] < 0.1) return most_; by = (r->floor + r->gap - q.c[2]) / way.c[2]; in = true; }
        if (!in) return t;
        t += by;
        if (!(t < most_)) return most_;
    }
    return most_;
}
/// `a`, `b`: the ends of the side of the post that comes through there, where it is one.
typedef struct { uint32_t tri; bool side; D3 at, a, b; } TouchAt;
LIST(TouchAt, Touches);
typedef struct { D3s at; Tris tris; Bvh tree; Tri3s faces; } Sheet;
/// Where the sheet and a post go through each other: places of the sheet within it, and where its sides come through.
static Touches touched(Mem *m, const Sheet *s, const DrapePost *p, bool only) {
    Touches o = {0};
    for (size_t e = 0; e < p->sides.n; e++) {
        const D3 a = AT(p->at, AT(p->sides, e).v[0]), d = dsub(AT(p->at, AT(p->sides, e).v[1]), a);
        const double l = dlen(d);
        Hit h;
        if (!(l > 1e-9) || !bvh_ray(&s->tree, narrow(a), narrow(dmul(d, 1. / l)), (float)l, &h)) continue;
        PUSH(m, o, ((TouchAt){h.tri, true, dadd(a, dmul(d, (double)h.t / l)), a, dadd(a, d)}));
        if (only) return o;
    }
    for (size_t t = 0; t < s->tris.n; t++) {
        const Tri v = AT(s->tris, t);
        D3 lo = AT(s->at, v.v[0]), hi = lo;
        for (int k = 1; k < 3; k++) { lo = dleast(lo, AT(s->at, v.v[k])); hi = dmost(hi, AT(s->at, v.v[k])); }
        if (apart_by(lo, hi, p->lo, p->hi, 0.)) continue;
        for (int k = 0; k < 3 && only; k++) if (cloth_wall_between(p->wall, AT(s->at, v.v[k]), AT(s->at, v.v[(k + 1) % 3]))) { PUSH(m, o, ((TouchAt){.tri = (uint32_t)t, .at = AT(s->at, v.v[k])})); return o; }
        for (int g = 0; g < 13 && !only; g++) {
            const D3 q = spot(s->at, v, SPOTS[g]);
            double d;
            D3 on, way;
            if (cloth_wall_look(p->wall, q, (float)p->thick, &d, &on, &way) && d < 0.) PUSH(m, o, ((TouchAt){.tri = (uint32_t)t, .at = q}));
        }
    }
    return o;
}
/// On which side of the sheet most of the post is where it is near it: below 0 behind its faces, above it before them, -1 to 1.
static double leans(const Sheet *s, const DrapePost *p, Flags rim) {
    double sum = 0., all = 0.;
    const double far = p->thick * 1.5 + 0.02;
    for (size_t i = 0; i < p->at.n; i += p->at.n / 2000 + 1) {
        Near n;
        if (!bvh_nearest(&s->tree, narrow(AT(p->at, i)), (float)far, &n)) continue;
        const Tri v = AT(s->tris, n.tri);
        if (AT(rim, v.v[0]) || AT(rim, v.v[1]) || AT(rim, v.v[2])) continue;
        const D3 off = dsub(AT(p->at, i), wide(n.at));
        const double by = ddot(off, dunit(tri_way(s->at, v)));
        if (fabs(by) < 0.5 * dlen(off)) continue;
        sum += by;
        all += fabs(by);
    }
    return all > 0. ? sum / all : 0.;
}
#define ASIDE 0.15                     // metres: a post no further than that from the cloth's edge may go past it instead
#define STEEP 0.7                      // what is moved takes along what is round it, so much less far each metre
enum { EVENED = 12 };                  // how often each point's way out of the cloth is made that of those round it
DrapeCleared drape_cleared(Mem *mem, D3s at, Tris tris, Flags held, bool pins, DrapePosts posts, const DrapeRoom *room, double most_) {
    DrapeCleared out = {.post = SIZE_MAX, .stuck = SIZE_MAX};
    (void)mem;
    if (!posts.n) return out;
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    const SideList s = cloth_sides_of(m, tris);
    Flags rim = {0}, moved = {0};
    ZEROED(m, rim, at.n);
    ZEROED(m, moved, at.n);
    for (size_t e = 0; e < s.ends.n; e++) if (AT(s.from, e + 1) - AT(s.from, e) == 1) AT(rim, AT(s.ends, e).v[0]) = AT(rim, AT(s.ends, e).v[1]) = 1;
    D3 lo = d3(MOST, MOST, MOST), hi = d3(-MOST, -MOST, -MOST);
    for (size_t i = 0; i < at.n; i++) { lo = dleast(lo, AT(at, i)); hi = dmost(hi, AT(at, i)); }
    D3s before = {0}, next = {0};
    ZEROED(m, before, at.n);
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) { D3 *b = &AT(before, AT(tris, t).v[k]); *b = dadd(*b, tri_way(at, AT(tris, t))); }
    for (size_t i = 0; i < at.n; i++) AT(before, i) = dunit(AT(before, i));
    for (int turn = 0; turn < EVENED; turn++) {
        next.n = 0;
        APPEND(m, next, before);
        for (size_t e = 0; e < s.ends.n; e++) { const Edge v = AT(s.ends, e); AT(next, v.v[0]) = dadd(AT(next, v.v[0]), AT(before, v.v[1])); AT(next, v.v[1]) = dadd(AT(next, v.v[1]), AT(before, v.v[0])); }
        for (size_t i = 0; i < at.n; i++) AT(before, i) = dunit(AT(next, i));
    }
    // How far each point is from the cloth's edge, and which way that is further.
    Reals rimmed = {0};
    SIZED(m, rimmed, at.n);
    for (size_t i = 0; i < at.n; i++) AT(rimmed, i) = AT(rim, i) ? 0. : ASIDE * 2.;
    for (bool less = true; less;) {
        less = false;
        for (size_t e = 0; e < s.ends.n; e++) for (int k = 0; k < 2; k++) {
            const uint32_t a = AT(s.ends, e).v[k], b = AT(s.ends, e).v[1 - k];
            const double d = AT(rimmed, a) + dlen(dsub(AT(at, a), AT(at, b)));
            if (d < AT(rimmed, b) - 1e-9) { AT(rimmed, b) = d; less = true; }
        }
    }
    D3s inward = {0};
    ZEROED(m, inward, at.n);
    for (size_t e = 0; e < s.ends.n; e++) {
        const Edge v = AT(s.ends, e);
        const D3 d = dsub(AT(at, v.v[1]), AT(at, v.v[0]));
        const double l = dlen(d), by = l > 1e-9 ? (AT(rimmed, v.v[1]) - AT(rimmed, v.v[0])) / (l * l) : 0.;
        for (int k = 0; k < 2; k++) AT(inward, v.v[k]) = dadd(AT(inward, v.v[k]), dmul(d, by));
    }
    for (size_t i = 0; i < at.n; i++) AT(inward, i) = dunit(dsub(AT(inward, i), dmul(AT(before, i), ddot(AT(inward, i), AT(before, i)))));
    D3s way = {0};
    Reals far = {0};
    SIZED(m, way, at.n);
    SIZED(m, far, at.n);
    for (int turn = 0; turn < 8; turn++) {
        Mem step;
        mem_open(&step);
        V3s thin = {0};
        for (size_t i = 0; i < at.n; i++) PUSH(&step, thin, narrow(AT(at, i)));
        const Mesh form = mesh_of_tris(&step, thin, tris);
        Sheet sheet = {.at = at, .tris = tris, .faces = mesh_tri3s(&step, form.at, form.corners)};
        sheet.tree = bvh_new(&step, sheet.faces, room->threads);
        FILL(far, 0.);
        FILL(way, d3(0., 0., 0.));
        bool any = false;
        // Each place's way out to either side, and how far the furthest of each goes.
        typedef struct { Touches t; Reals to[2]; D3s by[2], in; double worst[2], up, past; size_t at[2]; } Goes;
        LIST(Goes, GoesList);
        GoesList goes = {0};
        ZEROED(&step, goes, posts.n);
        for (size_t i = 0; i < posts.n; i++) {
            const DrapePost *p = &AT(posts, i);
            Goes *g = &AT(goes, i);
            if (apart_by(lo, hi, p->lo, p->hi, most_)) continue;
            g->t = touched(&step, &sheet, p, false);
            for (size_t k = 0; k < g->t.n; k++) {
                const TouchAt *q = &AT(g->t, k);
                const Tri v = AT(tris, q->tri);
                const D3 n = dunit(dadd(dadd(AT(before, v.v[0]), AT(before, v.v[1])), AT(before, v.v[2])));
                g->up += n.c[2];
                const D3 in = dunit(dadd(dadd(AT(inward, v.v[0]), AT(inward, v.v[1])), AT(inward, v.v[2])));
                const double past = (AT(rimmed, v.v[0]) + AT(rimmed, v.v[1]) + AT(rimmed, v.v[2])) / 3. + most(out_by(posts, p, room, q->at, in, most_), room->gap);
                for (int c = 0; c < 3 && !pins; c++) if (AT(held, v.v[c])) g->past = most_;
                PUSH(&step, g->in, in);
                g->past = most(g->past, past);
                // Straight across the post it is nearer, where the cloth stands across it; not at its end, which the cloth goes over.
                const D3 flat = dsub(n, dmul(p->along, ddot(n, p->along)));
                const bool two = dlen(flat) > 0.2 && dlen(flat) < 0.98;
                for (int b = 0; b < 2; b++) {
                    D3 o = b ? dmul(n, -1.) : n;
                    double d = out_by(posts, p, room, q->at, o, most_);
                    if (two && d > p->thick * 1.5) {
                        const D3 o2 = dmul(dunit(flat), b ? -1. : 1.);
                        const double d2 = out_by(posts, p, room, q->at, o2, most_);
                        if (d2 < d * 0.7) { d = d2; o = o2; }
                    }
                    // On its very skin there is no way out of it, and its side still comes through by as much as is before the cloth.
                    if (q->side && d < room->gap) d = room->gap + within(most(ddot(dsub(q->a, q->at), o), ddot(dsub(q->b, q->at), o)), 0., p->thick);
                    PUSH(&step, g->by[b], o);
                    PUSH(&step, g->to[b], d);
                    if (d > g->worst[b]) { g->worst[b] = d; g->at[b] = k; }
                }
            }
        }
        // One side for good: cloth that was moved once lies every way, and would tell of another each time. Of two alike the upper one, for cloth lies on what it is hung over.
        for (uint32_t w = 0; w < posts.n; w++) {
            double all = 0., lean = 0., up = 0., worst[2] = {0., 0.};
            uint8_t is = 0;
            for (uint32_t i = w; i < posts.n; i++) if (with_of(posts, i) == w) {
                const Goes *g = &AT(goes, i);
                if (AT(posts, i).side == 3) continue;
                if (AT(posts, i).side) is = AT(posts, i).side;
                if (!g->t.n || is) continue;
                const double much = (double)g->t.n;
                all += much;
                up += g->up;
                lean += much * leans(&sheet, &AT(posts, i), rim);
                for (int b = 0; b < 2; b++) worst[b] = most(worst[b], g->worst[b]);
            }
            if (!is && all > 0.) {
                const double high = within(up / all, -1., 1.) * 0.4;
                lean /= all;
                is = worst[0] * (1. - high) <= worst[1] * (1. + high) ? 1 : 2;
                // Cloth bent over a pole that lies level in the bend itself has more of it outside than in, and is meant to lie on it all the same.
                const uint8_t by = lean < 0. ? 1 : 2;
                if (fabs(lean) > ((by == 1 ? -high : high) > 0.1 ? 0.75 : 0.4)) { if (worst[by - 1] < most_ && worst[by - 1] < worst[2 - by] * 4. + 0.02) is = by; }
            }
            // One that stands across the edge is passed beside it, where that is no longer way: to lift the edge over its end is what nobody does.
            for (uint32_t i = w; i < posts.n; i++) if (is && with_of(posts, i) == w && AT(posts, i).side != 3 && AT(goes, i).t.n) {
                const Goes *g = &AT(goes, i);
                AT(posts, i).side = g->past < ASIDE && g->past < g->worst[is - 1] * (!room->laid ? 0. : AT(posts, i).side ? 0.5 : 1.3) ? 3 : is;
            }
        }
        for (size_t i = 0; i < posts.n; i++) {
            const Goes *g = &AT(goes, i);
            if (!g->t.n) continue;
            if (AT(posts, i).side == 3) {
                // The edge beside it comes in past it, and what is behind that goes along.
                if (!(g->past < most_)) continue;
                any = true;
                for (size_t k = 0; k < g->t.n; k++) for (size_t v = 0; v < at.n; v++) {
                    if (!AT(rim, v) || (AT(held, v) && !pins) || !(dlen(dsub(AT(at, v), AT(g->t, k).at)) < g->past + AT(posts, i).thick) || !(g->past > AT(far, v))) continue;
                    AT(far, v) = g->past;
                    AT(way, v) = AT(g->in, k);
                }
                if (g->past > out.far) { const TouchAt *q = &AT(g->t, 0); out.far = g->past; out.point = AT(tris, q->tri).v[0]; out.post = i; out.where = q->at; }
                continue;
            }
            const int side = AT(posts, i).side == 2;
            if (!(g->worst[side] < most_)) {
                if (out.stuck == SIZE_MAX) { const TouchAt *q = &AT(g->t, g->at[side]); out.stuck = i; out.stuck_at = AT(tris, q->tri).v[0]; out.stuck_where = q->at; out.stuck_far = most_; }
                continue;
            }
            any = true;
            for (size_t k = 0; k < g->t.n; k++) {
                const Tri v = AT(tris, AT(g->t, k).tri);
                const double d = AT(g->to[side], k);
                for (int c = 0; c < 3; c++) if (d > AT(far, v.v[c])) {
                    if (AT(held, v.v[c]) && !pins) continue;
                    AT(far, v.v[c]) = d;
                    AT(way, v.v[c]) = AT(g->by[side], k);
                    if (d > out.far) { out.far = d; out.point = v.v[c]; out.post = i; out.where = AT(at, v.v[c]); }
                }
            }
        }
        if (any) {
            for (bool less = true; less;) {
                less = false;
                for (size_t e = 0; e < s.ends.n; e++) for (int k = 0; k < 2; k++) {
                    const uint32_t a = AT(s.ends, e).v[k], b = AT(s.ends, e).v[1 - k];
                    const double d = AT(far, a) - STEEP * dlen(dsub(AT(at, a), AT(at, b)));
                    if (d > AT(far, b) + 1e-6 && !AT(held, b)) { AT(far, b) = d; AT(way, b) = AT(way, a); less = true; }
                }
            }
            for (size_t i = 0; i < at.n; i++) if (AT(far, i) > 0.) { AT(at, i) = dadd(AT(at, i), dmul(AT(way, i), AT(far, i))); AT(moved, i) = 1; }
        }
        mem_close(&step);
        if (!any) break;
    }
    for (size_t i = 0; i < at.n; i++) out.points += AT(moved, i);
    // What still goes through it is not kept off it: it would hold it there.
    V3s thin = {0};
    for (size_t i = 0; i < at.n; i++) PUSH(m, thin, narrow(AT(at, i)));
    const Mesh form = mesh_of_tris(m, thin, tris);
    Sheet sheet = {.at = at, .tris = tris, .faces = mesh_tri3s(m, form.at, form.corners)};
    sheet.tree = bvh_new(m, sheet.faces, room->threads);
    for (size_t i = 0; i < posts.n; i++) { DrapePost *p = &AT(posts, i); p->through = !apart_by(lo, hi, p->lo, p->hi, most_) && touched(m, &sheet, p, true).n > 0; }
    mem_close(&own);
    return out;
}
bool drape_tied(DrapePosts posts, double gap, D3 from, D3 *to, size_t *post) {
    bool is = false;
    for (int turn = 0; turn < 4; turn++) {
        bool in = false;
        for (size_t i = 0; i < posts.n; i++) {
            const DrapePost *p = &AT(posts, i);
            double d, by;
            D3 on, n, w;
            if (apart_by(*to, *to, p->lo, p->hi, 0.) || !cloth_wall_look(p->wall, *to, (float)p->thick, &d, &on, &n) || !(d < 5e-4)) continue;
            if (!is) *post = i;
            in = is = true;
            const D3 back = dunit(dsub(from, *to));
            // By the side the cloth comes from, unless that is along the pole.
            if (ddot(back, n) < 0.3 && cloth_wall_ray(p->wall, *to, back, p->thick * 2., &by, &w) && ddot(w, back) > 0.3) *to = dadd(*to, dmul(back, by + gap / ddot(w, back)));
            else *to = dadd(*to, dmul(n, gap - d));
        }
        if (!in) break;
    }
    return is;
}

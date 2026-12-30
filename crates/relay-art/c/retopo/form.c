// The body as it is: its points made one, sheets that share an edge parted, and cut in half where both halves are alike.
#include <stdlib.h>
#include "solid/net.h"
#include "retopo/in.h"

bool retopo_on_skin(const RetopoForm *f, V3 q, V3 up, float far, Near *out) {
    static const float OFF[4] = {0.f, .04f, .12f, .3f};
    for (int k = 0; k < 4; k++) {
        if (!bvh_nearest(&f->tree, add(q, mul(up, OFF[k] * far)), far, out)) return false;
        const Tri3 *t = &AT(f->tree.tris, out->tri);
        const V3 way = cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0]));
        if (dot(way, up) >= -.2f * len(way)) return true;
    }
    return false;
}
typedef struct { const RetopoForm *f; int axis; float mid; Floats off; Reals sum; } Mirrored;
static void mirrored(void *of, size_t from, size_t to) {
    Mirrored *w = of;
    for (size_t i = from; i < to; i++) {
        // Places all over it, as many where it is large.
        const double at = ((double)i + .5) / (double)w->off.n * AT(w->sum, w->sum.n - 1);
        size_t lo = 0, hi = w->sum.n - 1;
        while (lo < hi) { const size_t k = (lo + hi) / 2; if (AT(w->sum, k) < at) lo = k + 1; else hi = k; }
        const Tri3 *t = &AT(w->f->tree.tris, lo);
        float u = (float)(mixed((uint32_t)i * 2u + 1u) >> 8) / 16777216.f, v = (float)(mixed((uint32_t)i * 2u + 2u) >> 8) / 16777216.f;
        if (u + v > 1.f) { u = 1.f - u; v = 1.f - v; }
        V3 q = add(t->p[0], add(mul(sub(t->p[1], t->p[0]), u), mul(sub(t->p[2], t->p[0]), v)));
        q.c[w->axis] = 2.f * w->mid - q.c[w->axis];
        Near n;
        AT(w->off, i) = bvh_nearest(&w->f->tree, q, w->f->size, &n) ? len(sub(n.at, q)) : w->f->size;
    }
}
/// Whether one side is the other's image: most of it within a five hundredth of its size, none of it farther off than an eightieth, but where a hole in the
/// one has nothing for the other. `leans`: not quite.
static bool alike(Mem *mem, const RetopoForm *f, int axis, float mid, bool *leans) {
    Mirrored w = {.f = f, .axis = axis, .mid = mid};
    double all = 0., sum = 0.;
    for (size_t i = 0; i < f->tree.tris.n; i++) { const Tri3 *t = &AT(f->tree.tris, i); all += (double)len(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0]))); PUSH(mem, w.sum, all); }
    SIZED(mem, w.off, 6000);
    share(w.off.n, 64, f->threads, mirrored, &w);
    float worst = 0.f;
    size_t far = 0;
    for (size_t i = 0; i < w.off.n; i++) { sum += (double)AT(w.off, i); worst = mostf(worst, AT(w.off, i)); far += AT(w.off, i) > f->size / 80.f; }
    const double mean = sum / (double)w.off.n;
    if (mean > (double)f->size * 2e-3 || (far && (!f->hollow || far * 500 > w.off.n || worst > f->size / 40.f))) return false;
    // Two halves cut into triangles another way differ by a little of what those are long, and are the same.
    *leans |= mean > most((double)f->size * 5e-5, sqrt(all / (double)f->tris.n) * .02);
    return true;
}

/// What of the triangles lies on the upper side of a middle, those across it cut there.
static void cut_half(RetopoForm *f, int axis, float mid) {
    Mem *mem = f->mem;
    const float near = f->size * 1e-5f;
    V3s p = {0};
    Floats much = {0};
    Tris out = {0};
    Seen made;
    seen_open(&made, mem, 1024);
    for (size_t i = 0; i < f->p.n; i++) { V3 q = AT(f->p, i); if (fabsf(q.c[axis] - mid) < near) q.c[axis] = mid; PUSH(mem, p, q); if (f->much.n) PUSH(mem, much, AT(f->much, i)); }
    for (size_t i = 0; i < f->tris.n; i++) {
        const Tri t = AT(f->tris, i);
        float d[3];
        for (int k = 0; k < 3; k++) d[k] = AT(p, t.v[k]).c[axis] - mid;
        if (d[0] <= 0.f && d[1] <= 0.f && d[2] <= 0.f) continue;
        uint32_t poly[6];
        size_t n = 0;
        for (int k = 0; k < 3; k++) {
            const int l = (k + 1) % 3;
            if (d[k] >= 0.f) { SPOT(poly, n) = t.v[k]; n++; }
            if (!((d[k] > 0.f && d[l] < 0.f) || (d[k] < 0.f && d[l] > 0.f))) continue;
            const uint64_t key = pair_of(t.v[k], t.v[l]);
            uint32_t *id = solid_seen(&made, key);
            if (*id == NONE) {
                const uint32_t a = (uint32_t)(key >> 32), b = (uint32_t)key;
                const float da = AT(p, a).c[axis] - mid, db = AT(p, b).c[axis] - mid, s = da / (da - db);
                V3 q = lerp(AT(p, a), AT(p, b), s);
                q.c[axis] = mid;
                *id = (uint32_t)p.n;
                PUSH(mem, p, q);
                if (much.n) { const float x = AT(much, a) + (AT(much, b) - AT(much, a)) * s; PUSH(mem, much, x); }
            }
            SPOT(poly, n) = *id;
            n++;
        }
        for (size_t k = 1; k + 1 < n; k++) {
            const Tri x = {{poly[0], SPOT(poly, k), SPOT(poly, k + 1)}};
            if (x.v[0] != x.v[1] && x.v[1] != x.v[2] && x.v[2] != x.v[0]) PUSH(mem, out, x);
        }
    }
    f->p = p;
    f->tris = out;
    f->much = much;
}
bool retopo_on_middle(const RetopoForm *f, V3 p, int axis) { return (f->halves >> axis & 1) && fabsf(p.c[axis] - f->mid[axis]) <= f->size * 2e-6f; }

/// The middles a point lies on, one bit each, where no other line but they goes through it; 0 for all others.
int retopo_middles(const RetopoForm *f, const RetopoWeave *w, size_t i) {
    const Ids *l = &AT(w->line, i);
    int all = 0;
    if (!f->halves || !l->n) return 0;
    for (size_t j = 0; j < l->n; j++) {
        int on = 0;
        for (int k = 0; k < 3; k++) if (retopo_on_middle(f, AT(w->p, i), k) && retopo_on_middle(f, AT(w->p, l->p[j]), k)) on |= 1 << k;
        if (!on) return 0;
        all |= on;
    }
    return all;
}

/// A scan's holes, a face or a few that are missing: closed from their middle. An opening that is meant (a pipe's end, a cup's rim) has more edges or is wider.
static void holes_closed(RetopoForm *f) {
    enum { EDGES = 12 };
    Mem own;
    mem_open(&own);
    Seen edge;
    seen_open(&edge, &own, f->tris.n * 3);
    // Every edge as it is gone along once; what is left has no face on its other side.
    for (size_t i = 0; i < f->tris.n; i++) { const Tri t = AT(f->tris, i); for (int k = 0; k < 3; k++) *solid_seen(&edge, two(t.v[k], t.v[(k + 1) % 3])) = 0; }
    IdLists next = {0};
    SIZED(&own, next, f->p.n);
    for (size_t i = 0; i < next.n; i++) AT(next, i) = (Ids){0};
    const size_t had = f->tris.n;
    for (size_t i = 0; i < had; i++) {
        const Tri t = AT(f->tris, i);
        for (int k = 0; k < 3; k++) { const uint32_t a = t.v[k], b = t.v[(k + 1) % 3]; if (solid_found(&edge, two(b, a)) == NONE) PUSH(&own, AT(next, b), a); }
    }
    Ids came = {0}, todo = {0};
    SIZED(&own, came, next.n);
    FILL(came, NONE);
    for (uint32_t i = 0; i < next.n; i++) while (AT(next, i).n) {
        // The shortest way round back to it: where two holes share a point, one of them.
        uint32_t at[EDGES], deep = 0, last = NONE;
        todo.n = 0;
        PUSH(&own, todo, i);
        for (size_t from = 0, to = 1; from < to && deep < EDGES && last == NONE; from = to, to = todo.n, deep++)
            for (size_t x = from; x < to && last == NONE; x++) {
                const uint32_t v = AT(todo, x);
                const Ids *l = &AT(next, v);
                for (size_t k = 0; k < l->n && last == NONE; k++) {
                    if (l->p[k] == i) last = v;
                    else if (AT(came, l->p[k]) == NONE) { AT(came, l->p[k]) = v; PUSH(&own, todo, l->p[k]); }
                }
            }
        size_t n = 0;
        float round_ = 0.f;
        for (uint32_t v = last; v != NONE && n < EDGES; v = v == i ? NONE : AT(came, v)) { SPOT(at, n) = v; n++; }
        for (size_t k = 0; k < todo.n; k++) AT(came, AT(todo, k)) = NONE;
        // From the last to the first: turned round.
        for (size_t k = 0; k < n / 2; k++) { const uint32_t x = SPOT(at, k); SPOT(at, k) = SPOT(at, n - 1 - k); SPOT(at, n - 1 - k) = x; }
        for (size_t k = 0; k < n; k++) round_ += len(sub(AT(f->p, SPOT(at, k)), AT(f->p, SPOT(at, (k + 1) % n))));
        if (n < 3 || at[0] != i || round_ > f->size * (n < 5 ? .1f : .04f)) break;
        for (size_t k = 0; k < n; k++) { Ids *l = &AT(next, SPOT(at, k)); size_t m = 0; bool gone = false; for (size_t x = 0; x < l->n; x++) { if (!gone && l->p[x] == SPOT(at, (k + 1) % n)) gone = true; else l->p[m++] = l->p[x]; } l->n = m; }
        V3 mid = v3(0.f, 0.f, 0.f);
        float much = 0.f;
        for (size_t k = 0; k < n; k++) { mid = add(mid, mul(AT(f->p, SPOT(at, k)), 1.f / (float)n)); if (f->much.n) much += AT(f->much, SPOT(at, k)) / (float)n; }
        if (n == 3) { const Tri t = {{at[0], at[1], at[2]}}; PUSH(f->mem, f->tris, t); continue; }
        const uint32_t m = (uint32_t)f->p.n;
        PUSH(f->mem, f->p, mid);
        if (f->much.n) PUSH(f->mem, f->much, much);
        for (size_t k = 0; k < n; k++) { const Tri t = {{SPOT(at, k), SPOT(at, (k + 1) % n), m}}; PUSH(f->mem, f->tris, t); }
    }
    mem_close(&own);
}
static int by_angle(const void *a, const void *b) { const int32_t x = rank(*(const float *)a), y = rank(*(const float *)b); return (x > y) - (x < y); }
/// How much its faces turn at their edges, the middle one of them all, radians.
static float roughness(Mem *mem, const V3s *p, const Tris *t, const EdgeMap *e) {
    Floats a = {0};
    const size_t step = e->ends.n > 60000 ? e->ends.n / 60000 : 1;
    for (size_t i = 0; i < e->ends.n; i += step) {
        uint32_t s[2];
        if (!edge_twins(e, i, s)) continue;
        V3 n[2];
        for (int k = 0; k < 2; k++) { const Tri v = AT(*t, s[k]); n[k] = unit(cross(sub(AT(*p, v.v[1]), AT(*p, v.v[0])), sub(AT(*p, v.v[2]), AT(*p, v.v[0])))); }
        PUSH(mem, a, acosf(withinf(dot(n[0], n[1]), -1.f, 1.f)));
    }
    if (!a.n) return 0.f;
    qsort(a.p, a.n, sizeof *a.p, by_angle);
    return AT(a, a.n / 2);
}
/// A scanner's shake: a mesh far finer than what is asked whose every edge turns. No row could follow it, and all of it would be sharp lines. It is eased
/// out without making the body thinner (Taubin), as far as it goes; the picture is baked from the body as it was.
static void quieted(RetopoForm *f, size_t asked) {
    if (f->tris.n < asked * 4) return;
    Mem own;
    mem_open(&own);
    const Mesh m = mesh_of_tris(&own, f->p, f->tris);
    const EdgeMap e = edges_of(&own, &m, f->threads);
    if (roughness(&own, &f->p, &f->tris, &e) > .24f) for (int turn = 0; turn < 12; turn++) {
        for (int k = 0; k < 2; k++) {
            V3s sum = {0};
            Ids many = zeroes_u32(&own, f->p.n);
            SIZED(&own, sum, f->p.n);
            FILL(sum, v3(0.f, 0.f, 0.f));
            for (size_t i = 0; i < e.ends.n; i++) {
                const Edge x = AT(e.ends, i);
                for (int s = 0; s < 2; s++) { AT(sum, x.v[s]) = add(AT(sum, x.v[s]), AT(f->p, x.v[1 - s])); AT(many, x.v[s])++; }
            }
            for (size_t i = 0; i < f->p.n; i++) if (AT(many, i)) AT(f->p, i) = lerp(AT(f->p, i), mul(AT(sum, i), 1.f / (float)AT(many, i)), k ? -.53f : .5f);
        }
        if (roughness(&own, &f->p, &f->tris, &e) < .12f) break;
    }
    mem_close(&own);
}
/// Whether part of it is a room shut in, or it has a rim.
static bool has_rooms(Mem *mem, const Mesh *m, const Tris *t, unsigned threads) {
    const EdgeMap e = edges_of(mem, m, threads);
    Ids up = {0};
    SIZED(mem, up, m->at.n);
    for (size_t i = 0; i < up.n; i++) AT(up, i) = (uint32_t)i;
#define TOP(x) ({ uint32_t x_ = (x); while (AT(up, x_) != x_) { AT(up, x_) = AT(up, AT(up, x_)); x_ = AT(up, x_); } x_; })
    for (size_t i = 0; i < e.ends.n; i++) {
        uint32_t s[2];
        if (!edge_twins(&e, i, s)) return true;
        const uint32_t a = TOP(AT(e.ends, i).v[0]), b = TOP(AT(e.ends, i).v[1]);
        AT(up, b) = a;
    }
    Reals holds = {0};
    SIZED(mem, holds, m->at.n);
    FILL(holds, 0.);
    const V3 o = AT(m->at, 0);
    for (size_t i = 0; i < t->n; i++) { const Tri x = AT(*t, i); AT(holds, TOP(x.v[0])) += (double)dot(sub(AT(m->at, x.v[0]), o), cross(sub(AT(m->at, x.v[1]), o), sub(AT(m->at, x.v[2]), o))); }
#undef TOP
    for (size_t i = 0; i < holds.n; i++) if (AT(holds, i) < 0.) return true;
    return false;
}
static size_t parts_of(size_t points, const Tris *t) {
    Mem own;
    mem_open(&own);
    Ids up = {0};
    SIZED(&own, up, points);
    FILL(up, NONE);
    size_t n = 0;
#define TOP(x) ({ uint32_t x_ = (x); while (AT(up, x_) != x_) { AT(up, x_) = AT(up, AT(up, x_)); x_ = AT(up, x_); } x_; })
    for (size_t i = 0; i < t->n; i++) for (int k = 0; k < 3; k++) { const uint32_t v = AT(*t, i).v[k]; if (AT(up, v) == NONE) { AT(up, v) = v; n++; } }
    for (size_t i = 0; i < t->n; i++) for (int k = 1; k < 3; k++) { const uint32_t a = TOP(AT(*t, i).v[0]), b = TOP(AT(*t, i).v[k]); if (a != b) { AT(up, b) = a; n--; } }
#undef TOP
    mem_close(&own);
    return n;
}
/// Crumbs a sculpt left lying about, each no larger than a few of the faces it is to have, all of them a hundredth of its skin at most: no face is spent on them.
static void crumbs_out(RetopoForm *f, size_t asked) {
    Mem own;
    mem_open(&own);
    Ids up = {0};
    SIZED(&own, up, f->p.n);
    for (size_t i = 0; i < up.n; i++) AT(up, i) = (uint32_t)i;
#define TOP(x) ({ uint32_t x_ = (x); while (AT(up, x_) != x_) { AT(up, x_) = AT(up, AT(up, x_)); x_ = AT(up, x_); } x_; })
    for (size_t i = 0; i < f->tris.n; i++) for (int k = 1; k < 3; k++) { const uint32_t a = TOP(AT(f->tris, i).v[0]), b = TOP(AT(f->tris, i).v[k]); AT(up, b) = a; }
    Reals area = {0};
    SIZED(&own, area, f->p.n);
    FILL(area, 0.);
    double all = 0., small = 0.;
    for (size_t i = 0; i < f->tris.n; i++) {
        const Tri t = AT(f->tris, i);
        const double a = (double)len(cross(sub(AT(f->p, t.v[1]), AT(f->p, t.v[0])), sub(AT(f->p, t.v[2]), AT(f->p, t.v[0]))));
        AT(area, TOP(t.v[0])) += a;
        all += a;
    }
    const double least_ = least(all * 2e-3, all * 12. / (double)asked);
    for (size_t i = 0; i < area.n; i++) if (AT(area, i) < least_) small += AT(area, i);
    if (small > 0. && small < all * .01) {
        size_t n = 0;
        for (size_t i = 0; i < f->tris.n; i++) if (AT(area, TOP(AT(f->tris, i).v[0])) >= least_) { f->tris.p[n] = f->tris.p[i]; n++; }
        f->tris.n = n;
    }
#undef TOP
    mem_close(&own);
}
static void planted(RetopoForm *f) {
    f->parts = parts_of(f->p.n, &f->tris);
    Tri3s t = {0};
    SIZED(f->mem, t, f->tris.n);
    f->area = 0.;
    for (size_t i = 0; i < f->tris.n; i++) {
        Tri v = AT(f->tris, i);
        for (int k = 0; k < 3; k++) AT(t, i).p[k] = AT(f->p, v.v[k]);
        f->area += (double)len(cross(sub(t.p[i].p[1], t.p[i].p[0]), sub(t.p[i].p[2], t.p[i].p[0]))) / 2.;
    }
    f->tree = bvh_new(f->mem, t, f->threads);
}
Why retopo_form(Mem *mem, const Mesh *m, const RetopoAsk *ask, RetopoForm *out, RetopoForm *all_) {
    RetopoForm f = {.mem = mem, .threads = ask->threads};
    Box3 b;
    if (!mesh_box(m, &b)) return "nothing to lay a clean mesh on";
    f.size = len(sub(b.hi, b.lo));
    if (!(f.size > 0.f) || !isfinite(f.size)) return "nothing to lay a clean mesh on: it has no size";
    Mesh all = mesh_triangulate(mem, m), one;
    if (ask->much.n == m->at.n && m->at.n) set_f32(mem, &all, "much", BY_POINT, ask->much);
    one = mesh_weld(mem, &all, f.size * 1e-6f, ask->threads);
    // Edges of three faces and more: each sheet gets its own.
    const Mesh none = {0};
    (void)net_unpinched(mem, &none, &one, ask->threads);
    f.p = one.at;
    for (size_t i = 0; i < one.at.n; i++) if (!isfinite(dot(AT(one.at, i), AT(one.at, i)))) return "a point of it is no number";
    for (size_t i = 0; i < faces_of(&one); i++) { Tri t = tri_at(&one, i); if (t.v[0] != t.v[1] && t.v[1] != t.v[2] && t.v[2] != t.v[0]) PUSH(mem, f.tris, t); }
    const Floats *much = f32s(&one, "much");
    if (much) f.much = *much;
    if (!f.tris.n) return "nothing to lay a clean mesh on: no face of it has an area";
    crumbs_out(&f, ask->tris);
    holes_closed(&f);
    quieted(&f, ask->tris);
    planted(&f);
    one = mesh_of_tris(mem, f.p, f.tris);
    f.hollow = has_rooms(mem, &one, &f.tris, ask->threads);
    for (int k = 0; k < 3; k++) {
        const float middle = (b.lo.c[k] + b.hi.c[k]) / 2.f, deep = b.hi.c[k] - b.lo.c[k];
        // The middle of its box, or nought where that is as near as makes no matter.
        const float mid = fabsf(middle) < f.size * 2e-3f ? 0.f : middle;
        if (ask->halves == 0 || deep < f.size * 1e-3f) continue;
        // As many as let the number be met within a hundredth: what one part has all of them have, two triangles at a time.
        const size_t parts = f.halves & (f.halves - 1) ? 8 : f.halves ? 4 : 2;
        if (ask->halves < 0 && f.halves && (ask->tris % (parts * 2)) * 100 > ask->tris) continue;
        if (ask->halves > 0 ? !(ask->halves >> k & 1) : !alike(mem, &f, k, mid, &f.leans)) continue;
        // Asked for, they are made alike whatever they were, and go back to where they were if that is near.
        bool leans = false;
        if (ask->halves > 0 && alike(mem, &f, k, mid, &leans)) f.leans |= leans;
        f.halves |= 1 << k;
        f.mid[k] = mid;
    }
    *all_ = f;
    all_->halves = 0;
    // Only one half is worked on: what was marked on another counts there.
    if (f.halves && f.much.n) {
        const Floats had = f.much;
        f.much = (Floats){0};
        for (size_t i = 0; i < had.n; i++) {
            float most_ = AT(had, i);
            for (int part = 1; part < 8; part++) {
                if (part & ~f.halves) continue;
                V3 q = AT(f.p, i);
                for (int k = 0; k < 3; k++) if (part >> k & 1) q.c[k] = 2.f * f.mid[k] - q.c[k];
                Near n;
                if (!bvh_nearest(&f.tree, q, f.size, &n)) continue;
                const Tri v = AT(f.tris, n.tri);
                const V3 s = net_shares(n.at, &AT(f.tree.tris, n.tri));
                most_ = mostf(most_, AT(had, v.v[0]) * s.c[0] + AT(had, v.v[1]) * s.c[1] + AT(had, v.v[2]) * s.c[2]);
            }
            PUSH(mem, f.much, most_);
        }
    }
    for (int k = 0; k < 3; k++) if (f.halves >> k & 1) cut_half(&f, k, f.mid[k]);
    if (!f.tris.n) return "nothing is left of it on one side of its middle";
    if (f.halves) planted(&f);
    *out = f;
    return NULL;
}

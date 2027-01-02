// What went wrong with a cloth, told only where it can be seen: a body that comes through the cloth over it, and cloth that has gone through itself.
// A crossing by itself is no fault: a towel is tucked under a collar, and layers deep in a fold may pass each other by a hair. It is one where a piece of
// what lies below stands out over what lies above, by more than a hair, and nothing covers it.
#include "drape/in.h"
#include "drape/taut.h"
#include <stdlib.h>

#define OVER 0.0008                    // metres: less is not seen at arm's length
#define UNDER 0.015                    // what is further below than that is no cloth that ought to be above
enum { WAYS = 24 };                    // so many ways out of a place are looked along
enum { OPEN = 6 };                     // free ones of a place where cloth that is drawn out or sunk in is noticed: a corner crumpled behind a neck had 2 to 5, through a gap

/// Which of these places, each with its way out, are seen from anywhere: so many free ways of 24 at the least.
static Flags seen(Mem *m, const Mesh *all, size_t many, V3s at, V3s out, int least_, unsigned threads) {
    V3s from = {0}, way = {0};
    for (size_t i = 0; i < at.n; i++) for (int k = 0; k < WAYS; k++) {
        const double z = 1. - ((double)k + 0.5) / (double)WAYS * 0.9, r = sqrt(1. - z * z), a = 2.399963 * (double)k;
        const V3 n = AT(out, i), x = unit(fabsf(n.c[2]) < 0.9f ? cross(v3(0.f, 0.f, 1.f), n) : cross(v3(1.f, 0.f, 0.f), n)), y = cross(n, x);
        PUSH(m, from, add(AT(at, i), mul(n, 3e-4f)));
        PUSH(m, way, add(mul(n, (float)z), add(mul(x, (float)(r * cos(a))), mul(y, (float)(r * sin(a))))));
    }
    Flags is = {0};
    ZEROED(m, is, at.n);
    if (!from.n) return is;
    const DrapeHit *h = drape_rays(m, all, many, from, way, 10.f, threads);
    for (size_t i = 0; i < at.n; i++) { int free_ = 0; for (int k = 0; k < WAYS; k++) free_ += h[i * WAYS + (size_t)k].body == UINT32_MAX; AT(is, i) = free_ >= least_; }
    return is;
}
Flags drape_in_sight(Mem *mem, const Mesh *bodies, size_t many, D3s now, Tris tris, V3s at, bool sunk, unsigned threads) {
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    LIST(Mesh, Forms);
    Forms all = {0};
    V3s sheet = {0}, on = {0}, out = {0}, back = {0};
    for (size_t i = 0; i < now.n; i++) PUSH(m, sheet, narrow(AT(now, i)));
    for (size_t b = 0; b < many; b++) PUSH(m, all, bodies[b]);
    PUSH(m, all, mesh_of_tris(m, sheet, tris));
    Flags is = {0};
    ZEROED(mem, is, at.n);
    if (at.n) {
        const DrapeHit *h = sunk ? drape_rays(m, all.p, many, at, (V3s){0}, 1.f, threads) : drape_rays(m, &AT(all, many), 1, at, (V3s){0}, 1.f, threads);
        for (size_t i = 0; i < at.n; i++) { const bool hit = h[i].body != UINT32_MAX; PUSH(m, on, hit ? h[i].at : AT(at, i)); PUSH(m, out, hit ? h[i].way : v3(0.f, 0.f, 1.f)); PUSH(m, back, mul(AT(out, i), -1.f)); }
        const Flags front = seen(m, all.p, all.n, on, out, OPEN, threads), behind = seen(m, all.p, all.n, on, back, OPEN, threads);
        for (size_t i = 0; i < at.n; i++) AT(is, i) = AT(front, i) || AT(behind, i);
    }
    mem_close(&own);
    return is;
}
static uint32_t top_of(Ids up, uint32_t i) { while (AT(up, i) != i) i = AT(up, i) = AT(up, AT(up, i)); return i; }
static int by_high(const void *a, const void *b) { const DrapeOut *x = a, *y = b; return x->high != y->high ? x->high > y->high ? -1 : 1 : x->point < y->point ? -1 : x->point > y->point; }

DrapeOuts drape_out_of(Mem *mem, const Mesh *bodies, size_t many, D3s now, Tris tris, unsigned threads) {
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    DrapeOuts o = {0};
    V3s sheet = {0};
    V3 lo = v3(INFINITY, INFINITY, INFINITY), hi = mul(lo, -1.f);
    for (size_t i = 0; i < now.n; i++) { const V3 p = narrow(AT(now, i)); PUSH(m, sheet, p); for (int k = 0; k < 3; k++) { lo.c[k] = leastf(lo.c[k], p.c[k]); hi.c[k] = mostf(hi.c[k], p.c[k]); } }
    const Mesh cloth = mesh_of_tris(m, sheet, tris);
    LIST(Mesh, Forms);
    Forms all = {0};
    for (size_t b = 0; b < many; b++) PUSH(m, all, bodies[b]);
    PUSH(m, all, cloth);
    for (size_t b = 0; b < many; b++) {
        // Its places, once each, and the sides between them that come near the cloth.
        const Mesh *body = &bodies[b];
        D3s at = {0};
        Tris faces = {0};
        for (size_t i = 0; i < body->at.n; i++) PUSH(m, at, wide(AT(body->at, i)));
        const Ids one = drape_one(m, at, 1e-7);
        for (size_t k = 0; k + 2 < body->corners.n; k += 3) PUSH(m, faces, (Tri){{AT(one, AT(body->corners, k)), AT(one, AT(body->corners, k + 1)), AT(one, AT(body->corners, k + 2))}});
        const D3s ways = drape_ways(m, at, faces);
        const SideList s = cloth_sides_of(m, faces);
        Flags near = {0}, start = {0};
        ZEROED(m, near, at.n);
        ZEROED(m, start, at.n);
        V3s from = {0}, way = {0};
        Edges of = {0};
        for (size_t e = 0; e < s.ends.n; e++) {
            const Edge q = AT(s.ends, e);
            const V3 a = narrow(AT(at, q.v[0])), c = narrow(AT(at, q.v[1]));
            bool in = dlen(dsub(AT(at, q.v[0]), AT(at, q.v[1]))) > 1e-7;
            for (int k = 0; k < 3; k++) in &= leastf(a.c[k], c.c[k]) < hi.c[k] + 1e-3f && mostf(a.c[k], c.c[k]) > lo.c[k] - 1e-3f;
            if (!in) continue;
            AT(near, q.v[0]) = AT(near, q.v[1]) = true;
            PUSH(m, from, a);
            PUSH(m, way, sub(c, a));
            PUSH(m, of, q);
        }
        if (!of.n) continue;
        // drape_rays goes as far for all: each side has its own length.
        double longest = 0.;
        for (size_t i = 0; i < way.n; i++) longest = most(longest, (double)len(AT(way, i)));
        const DrapeHit *cut = drape_rays(m, &cloth, 1, from, way, (float)longest, threads);
        Flags through = {0};
        ZEROED(m, through, of.n);
        size_t cuts = 0;
        for (size_t i = 0; i < of.n; i++) {
            if (cut[i].body == UINT32_MAX || cut[i].far > len(AT(way, i))) continue;
            AT(through, i) = true;
            cuts++;
            const Edge q = AT(of, i);
            const D3 out = dunit(dadd(AT(ways, q.v[0]), AT(ways, q.v[1])));
            D3 n = dunit(wide(cut[i].way));
            const double with = ddot(n, out);
            if (fabs(with) < 0.25) continue;                         // the cloth stands on it there: neither is above
            if (with < 0.) n = dmul(n, -1.);
            for (int k = 0; k < 2; k++) if (ddot(dsub(AT(at, q.v[k]), wide(cut[i].at)), n) > 0.) AT(start, q.v[k]) = true;
        }
        if (!cuts) continue;
        // How high each stands over the cloth below it.
        Ids who = {0};
        V3s places = {0}, down = {0};
        for (size_t i = 0; i < at.n; i++) if (AT(near, i) && dlen(AT(ways, i)) > 0.5) { PUSH(m, who, (uint32_t)i); PUSH(m, places, narrow(AT(at, i))); PUSH(m, down, narrow(dmul(AT(ways, i), -1.))); }
        const DrapeHit *under = drape_rays(m, &cloth, 1, places, down, (float)UNDER, threads);
        Reals high = {0};
        ZEROED(m, high, at.n);
        for (size_t i = 0; i < who.n; i++) if (under[i].body != UINT32_MAX) AT(high, AT(who, i)) = (double)under[i].far * fabs(ddot(dunit(wide(under[i].way)), AT(ways, AT(who, i))));
        // What hangs together above it, and whether the cloth goes round it: a collar over a towel is above it too, but no cloth comes through at its other side.
        Ids up = {0};
        SIZED(m, up, at.n);
        for (size_t i = 0; i < at.n; i++) AT(up, i) = (uint32_t)i;
        for (size_t i = 0; i < of.n; i++) { const Edge q = AT(of, i); if (!AT(through, i) && AT(high, q.v[0]) > 0. && AT(high, q.v[1]) > 0.) AT(up, top_of(up, q.v[0])) = top_of(up, q.v[1]); }
        typedef struct { size_t cut, open; bool begins, is; uint32_t top; V3 lo, hi; } Patch;
        LIST(Patch, Patches);
        Patches p = {0};
        ZEROED(m, p, at.n);
        for (size_t i = 0; i < at.n; i++) if (AT(high, i) > 0.) {
            Patch *a = &AT(p, top_of(up, (uint32_t)i));
            const V3 x = narrow(AT(at, i));
            if (!a->is) { a->is = true; a->top = (uint32_t)i; a->lo = a->hi = x; }
            if (AT(high, i) > AT(high, a->top)) a->top = (uint32_t)i;
            for (int k = 0; k < 3; k++) { a->lo.c[k] = leastf(a->lo.c[k], x.c[k]); a->hi.c[k] = mostf(a->hi.c[k], x.c[k]); }
            a->begins |= AT(start, i);
        }
        for (size_t i = 0; i < of.n; i++) for (int k = 0; k < 2; k++) {
            const uint32_t v = AT(of, i).v[k], w = AT(of, i).v[1 - k];
            if (!(AT(high, v) > 0.)) continue;
            Patch *a = &AT(p, top_of(up, v));
            if (AT(through, i)) a->cut++; else if (!(AT(high, w) > 0.)) a->open++;
        }
        const size_t first = o.n;
        V3s tops = {0}, outs = {0};
        for (size_t i = 0; i < at.n; i++) if (AT(p, i).begins && AT(p, i).cut >= 3 && AT(p, i).open * 3 < AT(p, i).cut && AT(high, AT(p, i).top) > OVER) {
            const Patch *a = &AT(p, i);
            PUSH(mem, o, ((DrapeOut){.body = b, .point = a->top, .at = AT(at, a->top), .high = AT(high, a->top), .wide = (double)len(sub(a->hi, a->lo))}));
            PUSH(m, tops, narrow(AT(at, a->top)));
            PUSH(m, outs, narrow(AT(ways, a->top)));
        }
        const Flags is = seen(m, all.p, all.n, tops, outs, 2, threads);
        size_t kept = first;
        for (size_t i = first; i < o.n; i++) if (AT(is, i - first)) AT(o, kept++) = AT(o, i);
        o.n = kept;
    }
    if (o.n > 1) qsort(o.p, o.n, sizeof *o.p, by_high);
    mem_close(&own);
    return o;
}

DrapeOuts drape_crossed(Mem *mem, const Mesh *bodies, size_t many, D3s now, Tris tris, Edges edges, const Pierced *cut, size_t cuts, unsigned threads) {
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    DrapeOuts o = {0}, all_ = {0};
    V3s sheet = {0};
    for (size_t i = 0; i < now.n; i++) PUSH(m, sheet, narrow(AT(now, i)));
    LIST(Mesh, Forms);
    Forms all = {0};
    for (size_t b = 0; b < many; b++) PUSH(m, all, bodies[b]);
    PUSH(m, all, mesh_of_tris(m, sheet, tris));
    // Crossings beside each other are one place: by the points of the sides that cross.
    Ids up = {0}, place = {0};
    SIZED(m, up, now.n);
    SIZED(m, place, now.n);
    FILL(place, NOT_ONE);
    for (size_t i = 0; i < now.n; i++) AT(up, i) = (uint32_t)i;
    for (size_t i = 0; i < cuts; i++) {
        const Edge e = AT(edges, cut[i].edge);
        const Tri t = AT(tris, cut[i].tri);
        const uint32_t r = top_of(up, e.v[0]);
        AT(up, top_of(up, e.v[1])) = r;
        for (int k = 0; k < 3; k++) AT(up, top_of(up, t.v[k])) = top_of(up, r);
    }
    typedef struct { V3 lo, hi; } Room3;
    LIST(Room3, Rooms3);
    Rooms3 rooms = {0};
    V3s at = {0}, outs = {0};
    for (size_t i = 0; i < cuts; i++) {
        const Edge e = AT(edges, cut[i].edge);
        const Tri t = AT(tris, cut[i].tri);
        const D3 a = AT(now, e.v[0]), b = AT(now, e.v[1]), p = dadd(a, dmul(dsub(b, a), cut[i].s)), n = dunit(dcross(dsub(AT(now, t.v[1]), AT(now, t.v[0])), dsub(AT(now, t.v[2]), AT(now, t.v[0]))));
        const double by[2] = {ddot(dsub(a, p), n), ddot(dsub(b, p), n)}, high = least(fabs(by[0]), fabs(by[1]));
        const uint32_t r = top_of(up, e.v[0]);
        const V3 q = narrow(p);
        if (AT(place, r) == NOT_ONE) { AT(place, r) = (uint32_t)all_.n; PUSH(m, all_, ((DrapeOut){.body = SIZE_MAX, .point = t.v[0], .at = p, .high = -1.})); PUSH(m, rooms, ((Room3){q, q})); PUSH(m, at, q); PUSH(m, outs, narrow(n)); }
        const uint32_t k = AT(place, r);
        Room3 *x = &AT(rooms, k);
        for (int c = 0; c < 3; c++) { x->lo.c[c] = leastf(x->lo.c[c], q.c[c]); x->hi.c[c] = mostf(x->hi.c[c], q.c[c]); }
        if (high > AT(all_, k).high) { AT(all_, k).high = high; AT(all_, k).at = p; AT(all_, k).point = t.v[0]; AT(at, k) = q; AT(outs, k) = narrow(n); }
        AT(all_, k).wide = (double)len(sub(x->hi, x->lo));
    }
    // Either side of the layer that is crossed may be the one that is seen.
    V3s back = {0};
    for (size_t i = 0; i < outs.n; i++) PUSH(m, back, mul(AT(outs, i), -1.f));
    const Flags front = seen(m, all.p, all.n, at, outs, 2, threads), behind = seen(m, all.p, all.n, at, back, 2, threads);
    for (size_t i = 0; i < all_.n; i++) if ((AT(front, i) || AT(behind, i)) && AT(all_, i).high > OVER * 0.5 && AT(all_, i).wide > 0.008) PUSH(mem, o, AT(all_, i));
    if (o.n > 1) qsort(o.p, o.n, sizeof *o.p, by_high);
    mem_close(&own);
    return o;
}

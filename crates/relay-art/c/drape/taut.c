// The way a line or a band takes over bodies when it is drawn taut: never through them, straight over hollows, and where it leaves them. Many rays at once.
#include "base/sort.h"
#include "forge/in.h"
#include "drape/taut.h"
#include <float.h>

typedef struct { V3s p, n; Flags held; bool closed; } Laid;                 // the places of its underside, the way out there, which stay where they were put
typedef struct { Mem *m; const Bvh *g; float wide, gap; } Taut;             // what it lies on, how broad it rests, how far over the skin
/// How a place of a line is held: by a finger until it is taut, or by rubbing: along its way it may move, and not slip aside.
enum { LOOSE, FINGER, RUBS = 3 };
static V3 side_of(const Bvh *g, uint32_t t) { Tri3 q = AT(g->tris, t); return unit(cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0]))); }
static V3 flat_to(V3 v, V3 way) { return unit(sub(v, mul(way, dot(v, way)))); }
static V3 any_side(V3 n) { return unit(cross(n, fabsf(Z(n)) < 0.9f ? AXIS_Z : AXIS_X)); }
static float long_of(V3s l) { float s = 0.f; for (size_t i = 1; i < l.n; i++) s += len(sub(l.p[i], l.p[i - 1])); return s; }

/// Where the surface nearest to a place is, and the way out there, evened over `about`; false when none is within `far`.
static bool foot(const Bvh *g, V3 at, float far, float about, V3 *on, V3 *out, float *off) {
    Near q;
    if (!g || !bvh_nearest(g, at, far, &q)) return false;
    V3 n = side_of(g, q.tri), x = any_side(n), y = cross(n, x), sum = n;
    for (int i = 0; i < 8; i++) {
        float a = (float)i / 8.f * FTAU; Hit h;
        if (bvh_ray(g, add(add(q.at, mul(n, about)), add(mul(x, cosf(a) * about), mul(y, sinf(a) * about))), neg(n), about * 2.5f, &h)) { V3 o = side_of(g, h.tri); if (dot(o, n) > 0.2f) sum = add(sum, o); }
    }
    *on = q.at; *out = unit(sum); *off = q.d;
    return true;
}

/// The same for a place on something that has thin things lying on it: out is where the open is, all round.
static bool put_on(const Bvh *g, V3 at, float far, float about, V3 *on, V3 *out, float *off) {
    V3 open = NO_AXIS; int n = 0; Hit h; Near q;
    if (!g || !bvh_nearest(g, at, far, &q)) return false;
    if (q.d < about * 3.f) for (int i = 0; i < 48; i++) {
        const float z = 1.f - 2.f * ((float)i + 0.5f) / 48.f, r = sqrtf(1.f - z * z), a = (float)i * 2.39996f; const V3 d = v3(cosf(a) * r, sinf(a) * r, z);
        if (bvh_ray(g, mad(at, d, about * 6.f), neg(d), about * 24.f, &h) && dot(side_of(g, h.tri), d) < 0.f) continue;
        open = add(open, d); n++;
    }
    if (n && len(open) > (float)n * 0.3f) {
        const V3 o = unit(open);
        if (bvh_ray(g, mad(at, o, about * 6.f), neg(o), about * 12.f, &h) && dot(side_of(g, h.tri), o) > 0.3f) { *on = mad(at, o, about * 6.f - h.t); V3 near; float gap; *out = o; if (foot(g, mad(*on, o, about * 0.05f), about, about, &near, &open, &gap) && dot(open, o) > 0.5f) *out = open; *off = q.d; return true; }
    }
    return foot(g, at, far, about, on, out, off);
}

/// How far a place has to go out along `n` to be over the skin; less than 0 where it is over it already, -FLT_MAX where there is nothing.
/// `skin`, where it is asked for, has the ways out of all that is met added to it.
static float rise(const Bvh *g, V3 q, V3 n, V3 side, float wide, float from, V3 *skin) {
    static const float AT_[5] = {0.f, -0.48f, 0.48f, -0.24f, 0.24f};
    float most_ = -FLT_MAX;
    for (size_t i = 0; i < (wide > 0.f ? COUNT(AT_) : 1); i++) {
        Hit h;
        if (!bvh_ray(g, add(add(q, mul(side, AT_[i] * wide)), mul(n, from)), neg(n), from * 2.f, &h)) continue;
        V3 o = side_of(g, h.tri);
        // Met from within: the place it was asked from is in the thing too.
        if (dot(o, n) < 0.f) { most_ = mostf(most_, from); continue; }
        most_ = mostf(most_, from - h.t);
        if (skin && from - h.t > -0.0015f) *skin = add(*skin, o);
    }
    return most_;
}

/// How far over the line from `a` to `b` the thing under it stands up, over so much width.
static float stands_up(const Taut *t, V3 a, V3 b, V3 out, float wide) {
    float most_ = 0.f; V3 side = unit(cross(out, sub(b, a)));
    if (!t->g) return 0.f;
    for (int i = 0; i <= 8; i++) { float up = rise(t->g, lerp(a, b, (float)i / 8.f), out, side, wide, mostf(len(sub(b, a)), wide), NULL); most_ = mostf(most_, up); }
    return most_;
}

// ---- drawn taut
#define BEFORE(i) ((i) ? (i) - 1 : l->closed ? n - 1 : 0)
#define AFTER(i) ((i) + 1 < n ? (i) + 1 : l->closed ? 0 : n - 1)

/// The same line with its places evenly apart between those that are held.
static void spread(Mem *m, Laid *l, float step) {
    Laid o = {.closed = l->closed}; size_t n = l->p.n, from = 0;
    if (l->closed) for (size_t i = 0; i < n; i++) if (AT(l->held, i)) { from = i; break; }
    #define ROUND(i) (l->closed ? ((i) + from) % n : (i))
    const size_t ends = l->closed ? n : n - 1;
    for (size_t i = 0; i < ends;) {
        size_t j = i + 1; float all = len(sub(AT(l->p, ROUND(j)), AT(l->p, ROUND(i))));
        while (j < ends && !AT(l->held, ROUND(j))) { all += len(sub(AT(l->p, ROUND(j + 1)), AT(l->p, ROUND(j)))); j++; }
        const size_t cuts = few(spot(ceilf(all / step)), 1, 600); size_t k = i; float gone = 0.f, next = len(sub(l->p.p[ROUND(i + 1)], l->p.p[ROUND(i)]));
        for (size_t c = 0; c < cuts; c++) {
            const float x = all * (float)c / (float)cuts;
            while (k + 1 < j && gone + next < x) { gone += next; k++; next = len(sub(l->p.p[ROUND(k + 1)], l->p.p[ROUND(k)])); }
            const float u = withinf((x - gone) / mostf(next, 1e-9f), 0.f, 1.f);
            PUSH(m, o.p, c ? lerp(l->p.p[ROUND(k)], l->p.p[ROUND(k + 1)], u) : l->p.p[ROUND(i)]);
            PUSH(m, o.n, c ? unit(lerp(AT(l->n, ROUND(k)), AT(l->n, ROUND(k + 1)), u)) : l->n.p[ROUND(i)]);
            PUSH(m, o.held, c ? 0 : l->held.p[ROUND(i)]);
        }
        i = j;
    }
    if (!l->closed) { PUSH(m, o.p, LAST(l->p)); PUSH(m, o.n, LAST(l->n)); PUSH(m, o.held, LAST(l->held)); }
    #undef ROUND
    *l = o;
}

static V3 goes(const Laid *l, size_t i) { const size_t n = l->p.n; return unit(sub(l->p.p[AFTER(i)], l->p.p[BEFORE(i)])); }

/// The ways out: of the skin where it lies on it, out of its own bend where it goes round an edge, and evened between.
static void faced(const Taut *t, Laid *l, float step, int evened) {
    Mem *m = t->m; const size_t n = l->p.n; V3s own = LINE(n, i, NO_AXIS);
    for (size_t i = 0; i < n; i++) {
        const V3 w = goes(l, i), u = flat_to(l->n.p[i], w), a = l->p.p[BEFORE(i)], b = l->p.p[AFTER(i)]; V3 skin = NO_AXIS;
        if (t->g) rise(t->g, l->p.p[i], u, cross(u, w), t->wide * 0.8f, mostf(step, 0.004f), &skin);
        if (dot(skin, u) > 0.f) own.p[i] = unit(skin);
        const V3 bend = sub(mul(l->p.p[i], 2.f), add(a, b)); const float how = len(bend) / mostf(len(sub(b, a)), 1e-9f);
        if (dot(bend, u) > 0.f && how > 0.05f) own.p[i] = add(own.p[i], mul(unit(bend), leastf(how * 3.f, 2.f)));
    }
    for (int k = 0; k < evened; k++) {
        const V3s was = AGAIN(l->n);
        for (size_t i = 0; i < n; i++) { const V3 s = add(mul(own.p[i], 0.35f), add(add(was.p[BEFORE(i)], was.p[AFTER(i)]), was.p[i])); l->n.p[i] = flat_to(len(s) > 0.2f ? s : was.p[i], goes(l, i)); }
    }
}

static void pulled(const Taut *t, Laid *l, float step, int rounds) {
    const size_t n = l->p.n;
    const float from = mostf(mostf(step * 1.5f, t->wide * 0.35f), 0.005f);
    for (int r = 0; r < rounds; r++) {
        const float much = r + 8 < rounds ? 1.55f : 1.f;
        for (size_t k = 0; k < n; k++) {
            const size_t i = r % 2 ? n - 1 - k : k, a = BEFORE(i), b = AFTER(i);
            const V3 w = unit(sub(l->p.p[b], l->p.p[a])), u = flat_to(l->n.p[i], w), side = cross(u, w);
            if (!l->held.p[i]) l->p.p[i] = lerp(l->p.p[i], mul(add(l->p.p[a], l->p.p[b]), 0.5f), much);
            else if (l->held.p[i] == RUBS) { const V3 by = mul(sub(mul(add(l->p.p[a], l->p.p[b]), 0.5f), l->p.p[i]), much); l->p.p[i] = add(l->p.p[i], sub(by, mul(side, dot(by, side)))); }
            if (!t->g) continue;
            const float up = t->gap;
            const float need = rise(t->g, l->p.p[i], u, side, t->wide, from, NULL) + up;
            if (need > 0.f) l->p.p[i] = add(l->p.p[i], mul(u, need));
            // Halfway to the next too, so that it does not cut through an edge there.
            if (b == i) continue;
            const float mid = rise(t->g, mul(add(l->p.p[i], l->p.p[b]), 0.5f), u, side, t->wide, from, NULL) + up;
            if (mid > 0.f) { if (!(l->held.p[i] & 1) || l->held.p[i] == RUBS) l->p.p[i] = add(l->p.p[i], mul(u, mid)); if (!(l->held.p[b] & 1) || l->held.p[b] == RUBS) l->p.p[b] = add(l->p.p[b], mul(u, mid)); }
        }
    }
}

static void drawn(const Taut *t, Laid *l, float step) {
    float all = long_of(l->p); if (l->closed && l->p.n) all += len(sub(l->p.p[0], LAST(l->p)));
    step = mostf(step, all / 500.f);
    // Only its ends are held. Where it was laid through on the way it lies on that side of things, and gives along them till it is taut.
    for (size_t i = l->closed ? 0 : 1; i + (l->closed ? 0 : 1) < l->p.n; i++) if (l->held.p[i] == FINGER) l->held.p[i] = RUBS;
    int levels = 0; float at = step;
    while (at * 20.f < all && levels < 6) { at *= 2.f; levels++; }
    for (; levels >= 0; levels--, at *= 0.5f) {
        spread(t->m, l, at);
        faced(t, l, at, 6);
        pulled(t, l, at, 24); faced(t, l, at, 6); pulled(t, l, at, 24);
        if (levels) continue;
        pulled(t, l, at, 10);
        faced(t, l, at, 10);
    }
}

static void first_way(const Taut *t, V3s places, const V3 *out, bool closed, Laid *to) {
    Mem *m = t->m; Laid l = {.closed = closed}; V3s at = {0}, ways = {0}; const float reach = mostf(0.03f, t->wide * 1.5f);
    for (size_t i = 0; i < places.n; i++) {
        V3 on, n; float off;
        const bool lies = put_on(t->g, places.p[i], 10.f, mostf(t->wide * 0.4f, 0.003f), &on, &n, &off);
        PUSH(m, at, lies && off < reach ? add(on, mul(n, t->gap)) : places.p[i]);
        PUSH(m, ways, out ? *out : lies ? n : NO_AXIS);
    }
    // In the air one way for all of it: up, but where it goes up itself.
    { const V3 goes_ = sub(LAST(at), at.p[0]), up = closed || len(goes_) < 1e-6f || fabsf(Z(goes_)) > 0.9f * len(goes_) ? AXIS_Y : AXIS_Z; for (size_t i = 0; i < ways.n; i++) if (len(ways.p[i]) < 0.5f) ways.p[i] = up; }
    const size_t spans = closed ? at.n : at.n - 1;
    for (size_t i = 0; i < spans; i++) {
        const size_t j = (i + 1) % at.n; const V3 a = at.p[i], b = at.p[j], u = ways.p[i], v = ways.p[j]; const float far = len(sub(b, a));
        // The two sides of a thing with nothing said of which way round: the shortest, where one is.
        V3 by = NO_AXIS; Hit h;
        if (t->g && dot(u, v) < -0.5f && !out && bvh_ray(t->g, add(a, mul(u, 0.001f)), sub(b, a), 1.f, &h)) {
            float best = FLT_MAX; const V3 w = unit(sub(b, a)), x = any_side(w), y = cross(w, x); V3 all[16]; float high[16];
            for (int q = 0; q < 16; q++) { const float r = (float)q / 16.f * FTAU; all[q] = add(mul(x, cosf(r)), mul(y, sinf(r))); high[q] = stands_up(t, a, b, all[q], 0.f); if (high[q] < best) { best = high[q]; by = all[q]; } }
            // As far one way as another: over the top.
            for (int q = 0; q < 16; q++) if (high[q] < best + far * 0.05f && Z(all[q]) > Z(by) + 0.01f) by = all[q];
        }
        const bool round_it = len(by) > 0.5f;
        const size_t cuts = 16;
        for (size_t c = 0; c < cuts; c++) {
            const float k = (float)c / (float)cuts; V3 p = lerp(a, b, k), n = unit(round_it ? k < 0.5f ? lerp(u, by, k * 2.f) : lerp(by, v, k * 2.f - 1.f) : lerp(u, v, k));
            if (len(n) < 0.5f) n = u;
            if (c && t->g) { const float high = far * 0.8f + t->wide; if (bvh_ray(t->g, add(p, mul(n, high)), neg(n), high, &h)) p = add(p, mul(n, high - h.t + t->gap)); }
            PUSH(m, l.p, p); PUSH(m, l.n, n); PUSH(m, l.held, c ? LOOSE : FINGER);
        }
    }
    if (!closed) { PUSH(m, l.p, LAST(at)); PUSH(m, l.n, LAST(ways)); PUSH(m, l.held, FINGER); }
    *to = l;
}

typedef struct { size_t from, to; } Run;       // the triangles of one mesh among all
/// A number for each triangle that all of its loose piece share, and for each such number whether that piece is open somewhere. Points of one place are one.
static void loose_of(Mem *m, const Tri3s *all, Run r, unsigned threads, Ids *piece, Flags *open) {
    const size_t n = (r.to - r.from) * 3;
    Ids no = MANY_OF(Ids, n, i, (uint32_t)i), up = MANY_OF(Ids, n / 3, i, (uint32_t)i);
    Keyeds by = {0}, spare = {0};
    #define PLACE(i) all->p[r.from + (i) / 3].p[(i) % 3]
    for (size_t i = 0; i < n; i++) {
        uint64_t key = 0;
        for (int k = 0; k < 3; k++) { const float x = PLACE(i).c[k] + 0.f; uint32_t b; memcpy(&b, &x, 4); key = (key ^ b) * 0x9e3779b97f4a7c15u; key ^= key >> 29; }
        PUSH(m, by, (Keyed){key, (uint32_t)i});
    }
    sort_keyed(m, &by, &spare, threads);
    for (size_t i = 1; i < n; i++) if (by.p[i].key == by.p[i - 1].key) AT(no, by.p[i].v) = AT(no, by.p[i - 1].v);
    #undef PLACE
    by.n = 0;
    for (size_t i = 0; i < n; i++) { const uint32_t a = AT(no, i), b = AT(no, i % 3 == 2 ? i - 2 : i + 1); PUSH(m, by, (Keyed){a == b ? UINT64_MAX : (uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a), (uint32_t)i}); }
    sort_keyed(m, &by, &spare, threads);
    #define TOP(x) ({ uint32_t t_ = (x); while (AT(up, t_) != t_) t_ = AT(up, t_) = AT(up, AT(up, t_)); t_; })
    for (size_t i = 1; i < n; i++) if (by.p[i].key == by.p[i - 1].key && by.p[i].key != UINT64_MAX) { const uint32_t a = TOP(by.p[i].v / 3), b = TOP(by.p[i - 1].v / 3); AT(up, a < b ? b : a) = a < b ? a : b; }
    SIZED(m, *open, n / 3); FILL(*open, 0);
    for (size_t i = 0; i < n; i++) if (by.p[i].key != UINT64_MAX && (!i || by.p[i - 1].key != by.p[i].key) && (i + 1 == n || by.p[i + 1].key != by.p[i].key)) AT(*open, TOP(by.p[i].v / 3)) = 1;
    SIZED(m, *piece, n / 3);
    for (size_t i = 0; i < n / 3; i++) AT(*piece, i) = TOP((uint32_t)i);
    #undef TOP
}
/// An open sheet that lies on a body looks the way the body does there, whichever way it was made: from its back a line would be taken to lie within it, and be put out farther each time.
static void sheets_out(Tri3s *all, const Run *of, size_t many, unsigned threads) {
    enum { SOME = 2000 };
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    LIST(Ids, Lists); LIST(Flags, Marks);
    Lists pieces = {0}; Marks opens = {0};
    Tri3s shut = {0}, under = {0};
    bool any = false;
    for (size_t i = 0; i < many; i++) {
        Ids piece; Flags open;
        piece = (Ids){0}; open = (Flags){0};
        loose_of(m, all, of[i], threads, &piece, &open);
        for (size_t t = 0; t < piece.n; t++) {
            const bool is = AT(open, AT(piece, t));
            any |= is;
            if (!is) PUSH(m, shut, AT(*all, of[i].from + t));
            if (!is || !i) PUSH(m, under, AT(*all, of[i].from + t));
        }
        PUSH(m, pieces, piece); PUSH(m, opens, open);
    }
    if (!any || !under.n) { mem_close(&own); return; }
    const Bvh g[2] = {bvh_on(m, shut, threads), bvh_on(m, under, threads)};           // the first thing it lies on, open or not, says which way out is, but not of itself
    for (size_t i = 0; i < many; i++) {
        const Bvh *on = &g[i > 0];
        const Ids piece = AT(pieces, i);
        if (!on->tris.n) continue;
        Ids count = MANY_OF(Ids, piece.n, t, 0u), nth = MANY_OF(Ids, piece.n, t, 0u);
        Floats side = MANY_OF(Floats, piece.n, t, 0.f), sum = MANY_OF(Floats, piece.n, t, 0.f);
        Box3s box = MANY_OF(Box3s, piece.n, t, ((Box3){v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)}));
        for (size_t t = 0; t < piece.n; t++) {
            const uint32_t p = AT(piece, t);
            AT(count, p)++;
            for (int k = 0; k < 3; k++) for (int c = 0; c < 3; c++) { const float x = AT(*all, of[i].from + t).p[k].c[c]; Box3 *b = &AT(box, p); b->lo.c[c] = leastf(b->lo.c[c], x); b->hi.c[c] = mostf(b->hi.c[c], x); }
        }
        for (size_t t = 0; t < piece.n; t++) {
            const uint32_t p = AT(piece, t);
            if (!AT(AT(opens, i), p) || AT(nth, p)++ % (AT(count, p) / SOME + 1)) continue;
            const Tri3 q = AT(*all, of[i].from + t);
            const V3 w = cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0])), mid = mul(add(q.p[0], add(q.p[1], q.p[2])), 1.f / 3.f);
            Near at;
            AT(sum, p) += len(w);
            if (bvh_nearest(on, mid, len(sub(AT(box, p).hi, AT(box, p).lo)), &at)) AT(side, p) += dot(w, side_of(on, at.tri));
        }
        for (size_t t = 0; t < piece.n; t++) {
            const uint32_t p = AT(piece, t);
            if (AT(side, p) < -.3f * AT(sum, p)) { Tri3 *q = &AT(*all, of[i].from + t); const V3 x = q->p[1]; q->p[1] = q->p[2]; q->p[2] = x; }
        }
    }
    mem_close(&own);
}
static Bvh tree_of(Mem *m, const Mesh *on, size_t many, bool sheets, unsigned threads) {
    Tri3s all = {0};
    LIST(Run, Runs);
    Runs of = {0};
    for (size_t i = 0; i < many; i++) { const Mesh o = mesh_triangulate(m, &on[i]); const Tri3s t = mesh_tri3s(m, o.at, o.corners); PUSH(m, of, (Run){all.n, all.n + t.n}); for (size_t k = 0; k < t.n; k++) PUSH(m, all, AT(t, k)); }
    if (sheets && many > 1) sheets_out(&all, of.p, many, threads);
    return bvh_new(m, all, threads);
}
static bool there(V3 p) { for (int k = 0; k < 3; k++) if (!(fabsf(p.c[k]) < 1e5f)) return false; return true; }
Why drape_taut(Mem *mem, const Mesh *on, size_t many, V3s places, const V3 *out, bool closed, float wide, float gap, float step, unsigned threads, DrapeTaut *to) {
    if (places.n < (closed ? 3u : 2u) || places.n > 1000) return solid_why(mem, "it goes through %zu places: %s", places.n, closed ? "3 to 1000 of a closed one" : "2 to 1000");
    for (size_t i = 0; i < places.n; i++) if (!there(places.p[i])) return solid_why(mem, "place %zu of what it goes through is nowhere", i);
    for (size_t i = 1; i < places.n; i++) if (len(sub(places.p[i], places.p[i - 1])) < 1e-6f) return solid_why(mem, "places %zu and %zu of what it goes through are one", i - 1, i);
    if (!(wide >= 0.f && wide < 10.f) || !(gap >= 0.f && gap < 1.f) || !(step == 0.f || (step > 1e-5f && step < 10.f))) return "wide, gap and step are metres: wide 0 to 10, gap 0 to 1, step the places are apart";
    if (out && !(there(*out) && len(*out) > 1e-6f)) return "out is a direction";
    Mem own;
    mem_open(&own);
    const Bvh g = tree_of(&own, on, many, true, threads);
    const Taut t = {&own, g.tris.n ? &g : NULL, wide, gap};
    const V3 o = out ? unit(*out) : NO_AXIS;
    Laid l;
    first_way(&t, places, out ? &o : NULL, closed, &l);
    drawn(&t, &l, step > 0.f ? step : mostf(wide * 0.3f, 0.004f));
    *to = (DrapeTaut){0};
    const size_t n = l.p.n;
    for (size_t i = 0; i < n; i++) {
        Near q;
        const float off = t.g && bvh_nearest(t.g, l.p.p[i], 10.f, &q) ? mostf(q.d - gap, 0.f) : FLT_MAX;
        PUSH(mem, to->at, l.p.p[i]);
        PUSH(mem, to->out, l.n.p[i]);
        PUSH(mem, to->off, off);
        PUSH(mem, to->along, to->long_);
        const V3 u = l.n.p[i], side = cross(u, goes(&l, i));
        const float reach = mostf(wide, 0.05f), AT_[5] = {0.f, -0.48f, 0.48f, -0.24f, 0.24f};
        float over = INFINITY;
        Hit h;
        for (int k = 0; t.g && k < 5; k++) if (bvh_ray(t.g, add(mad(l.p.p[i], side, AT_[k] * wide), mul(u, reach)), neg(u), reach * 2.f, &h)) over = leastf(over, h.t - reach);
        PUSH(mem, to->over, over);
        // Within something: its other side is what one sees looking out, and the nearest of it looks away too.
        const bool in = off < FLT_MAX && bvh_ray(t.g, l.p.p[i], u, 10.f, &h) && dot(side_of(t.g, h.tri), u) > 0.f && dot(sub(l.p.p[i], q.at), side_of(t.g, q.tri)) < 0.f;
        PUSH(mem, to->in, in ? q.d : 0.f);
        if (i + 1 < n || closed) to->long_ += len(sub(l.p.p[(i + 1) % n], l.p.p[i]));
    }
    mem_close(&own);
    return NULL;
}

typedef struct { const Bvh *g; V3s from, way; float far; DrapeHit *to; const size_t *ends; size_t many; } Rays;
static void rays(void *of, size_t from, size_t to) {
    const Rays *r = of;
    for (size_t i = from; i < to; i++) {
        DrapeHit h = {.far = INFINITY, .body = UINT32_MAX, .face = UINT32_MAX};
        uint32_t tri = 0;
        bool is = false;
        const V3 p = AT(r->from, i);
        if (there(p) && r->way.n) {
            Hit q;
            const V3 d = AT(r->way, i);
            if (there(d) && len(d) > 1e-12f && bvh_ray(r->g, p, unit(d), r->far, &q)) { is = true; tri = q.tri; h.far = q.t; h.at = mad(p, unit(d), q.t); }
        } else if (there(p)) {
            Near q;
            if (bvh_nearest(r->g, p, r->far, &q)) { is = true; tri = q.tri; h.far = q.d; h.at = q.at; }
        }
        if (is) {
            h.way = side_of(r->g, tri);
            h.body = 0;
            while (h.body + 1 < r->many && tri >= r->ends[h.body]) h.body++;
            h.face = tri - (uint32_t)(h.body ? r->ends[h.body - 1] : 0);
        }
        r->to[i] = h;
    }
}
DrapeHit *drape_rays(Mem *mem, const Mesh *on, size_t many, V3s from, V3s way, float far, unsigned threads) {
    Mem own;
    mem_open(&own);
    size_t ends[DRAPE_BODIES], all = 0, cap = 0;
    if (many > DRAPE_BODIES || (way.n && way.n != from.n)) give_up("rays that were not looked at first");
    for (size_t i = 0; i < many; i++) { const Mesh o = mesh_triangulate(&own, &on[i]); ends[i] = all += o.corners.n / 3; }
    const Bvh g = tree_of(&own, on, many, false, threads);
    DrapeHit *to = mem_grow(mem, NULL, &cap, from.n + 1, sizeof *to);
    Rays r = {&g, from, way, far, to, ends, many};
    share(from.n, 1024, threads, rays, &r);
    mem_close(&own);
    return to;
}

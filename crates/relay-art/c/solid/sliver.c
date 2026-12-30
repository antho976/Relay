// Triangles with no area to speak of, which cutting leaves along long edges: what lies on them is not lit and not painted. Their short side is
// drawn together, or their long side turned over into the face beside it. The surface moves by less than a fiftieth of a millimetre, and stays closed.
#include "solid/in.h"

static const float FLAT = 1.5e-10f, NEAR = 2e-5f;      // twice their area; the check (check/check.c) names what is below 1e-10. How far a point may go, metres
typedef struct { const Mesh *m; Ids start, faces; Flags held, gone; } Round;     // the faces round each point; those that were changed in this round

static void round_open(Mem *mem, Round *r, const Mesh *m) {
    *r = (Round){.m = m, .start = zeroes_u32(mem, m->at.n + 1), .held = flags(mem, faces_of(m)), .gone = flags(mem, faces_of(m))};
    for (size_t c = 0; c < m->corners.n; c++) AT(r->start, m->corners.p[c] + 1)++;
    for (size_t v = 0; v < m->at.n; v++) r->start.p[v + 1] += r->start.p[v];
    Ids put = {0};
    SIZED(mem, put, r->start.n);
    copy(put.p, r->start.p, put.n * sizeof *put.p);
    SIZED(mem, r->faces, m->corners.n);
    for (size_t c = 0; c < m->corners.n; c++) AT(r->faces, AT(put, m->corners.p[c])++) = (uint32_t)(c / 3);
}
static bool free_round(const Round *r, uint32_t v) { for (uint32_t i = AT(r->start, v); i < AT(r->start, v + 1); i++) if (AT(r->held, AT(r->faces, i))) return false; return true; }
static bool has_point(Tri t, uint32_t v) { return t.v[0] == v || t.v[1] == v || t.v[2] == v; }
static size_t both_have(const Round *r, uint32_t a, uint32_t b) { size_t n = 0; for (uint32_t i = AT(r->start, a); i < AT(r->start, a + 1); i++) n += has_point(tri_at(r->m, AT(r->faces, i)), b); return n; }
static bool beside(const Round *r, uint32_t a, uint32_t b) { return both_have(r, a, b) > 0; }
static V3 way_of(V3 a, V3 b, V3 c) { return cross(sub(b, a), sub(c, a)); }

/// Point `v` goes to where `w` is, and the two faces between them with it.
static bool drawn_in(Round *r, Mesh *m, uint32_t v, uint32_t w) {
    if (!(len(sub(AT(m->at, v), AT(m->at, w))) < NEAR) || both_have(r, v, w) != 2 || !free_round(r, v) || !free_round(r, w)) return false;
    // What both are joined to is the far corners of those two, else the body would be pinched there.
    size_t common = 0;
    for (uint32_t i = AT(r->start, v); i < AT(r->start, v + 1); i++) {
        const Tri t = tri_at(m, AT(r->faces, i));
        V3 was[3], is[3];
        for (int k = 0; k < 3; k++) { was[k] = AT(m->at, t.v[k]); is[k] = t.v[k] == v ? AT(m->at, w) : was[k]; }
        // Each neighbour is met going round once as the corner after `v`.
        for (int k = 0; k < 3; k++) if (t.v[k] == v && t.v[(k + 1) % 3] != w) common += beside(r, w, t.v[(k + 1) % 3]);
        if (has_point(t, w)) continue;
        const V3 a = way_of(was[0], was[1], was[2]), b = way_of(is[0], is[1], is[2]);
        const float la = len(a), lb = len(b);
        if (la >= FLAT ? lb < FLAT || dot(a, b) < .9f * la * lb : lb < la) return false;
    }
    if (common != 2) return false;
    for (uint32_t i = AT(r->start, w); i < AT(r->start, w + 1); i++) AT(r->held, AT(r->faces, i)) = 1;
    for (uint32_t i = AT(r->start, v); i < AT(r->start, v + 1); i++) {
        const uint32_t f = AT(r->faces, i);
        AT(r->held, f) = 1;
        if (has_point(tri_at(m, f), w)) AT(r->gone, f) = 1;
        for (size_t k = 0; k < 3; k++) if (AT(m->corners, f * 3 + k) == v) AT(m->corners, f * 3 + k) = w;
    }
    return true;
}
/// What face `g`, whose corners `ca` and `cb` lie at the ends of a side, has `x` of the way from the one to the other.
static void between(Data *d, size_t ca, size_t cb, float x, size_t to) {
    switch (d->kind) {
        case OF_F32: AT(d->f32, to) = AT(d->f32, ca) + (AT(d->f32, cb) - AT(d->f32, ca)) * x; break;
        case OF_V2: { const V2 a = AT(d->v2, ca), b = AT(d->v2, cb); for (int k = 0; k < 2; k++) AT(d->v2, to).c[k] = a.c[k] + (b.c[k] - a.c[k]) * x; break; }
        case OF_V3: AT(d->v3, to) = lerp(AT(d->v3, ca), AT(d->v3, cb), x); break;
        case OF_RGBA8: AT(d->rgba, to) = AT(d->rgba, x < .5f ? ca : cb); break;
        default: AT(d->u32, to) = AT(d->u32, x < .5f ? ca : cb);
    }
}
static void same_as(Data *d, size_t from, size_t to) { between(d, from, from, 0.f, to); }
/// The long side of `f`, from its corner `k` on, goes from between it and `g` to between their far corners. Both lie in what was `g` then, and have all it had.
static bool turned_over(Mem *mem, Round *r, Mesh *m, uint32_t f, uint32_t k, uint32_t g) {
    const Tri t = tri_at(m, f), u = tri_at(m, g);
    const uint32_t a = t.v[k], b = t.v[(k + 1) % 3], c = t.v[(k + 2) % 3];
    uint32_t j = 0;
    while (j < 3 && !(u.v[j] == b && u.v[(j + 1) % 3] == a)) j++;
    if (j == 3 || AT(r->held, f) || AT(r->held, g)) return false;
    const uint32_t d = u.v[(j + 2) % 3];
    if (c == d || !free_round(r, c) || beside(r, c, d)) return false;
    const V3 pa = AT(m->at, a), pb = AT(m->at, b), pc = AT(m->at, c), pd = AT(m->at, d), was = face_way(m, g), one = way_of(pa, pd, pc), other = way_of(pd, pb, pc);
    const float least = leastf(len(one), len(other));
    if (!(least > 2.f * len(face_way(m, f)))) return false;
    if (len(was) >= FLAT && !(dot(one, was) > .9f * len(one) * len(was) && dot(other, was) > .9f * len(other) * len(was))) return false;
    const V3 along = sub(pb, pa);
    const float x = withinf(dot(sub(pc, pa), along) / mostf(dot(along, along), 1e-30f), 0.f, 1.f);
    const size_t gb = g * 3 + j, ga = g * 3 + (j + 1) % 3, gd = g * 3 + (j + 2) % 3;
    for (size_t l = 0; l < m->layers.n; l++) {
        Data *v = &m->layers.p[l].data;
        if (m->layers.p[l].by == BY_FACE) same_as(v, g, f);
        if (m->layers.p[l].by != BY_CORNER) continue;
        // `f` becomes a, d, c; `g` becomes d, b, c. What `g` has is read before it is written over.
        same_as(v, ga, f * 3); same_as(v, gd, f * 3 + 1); between(v, ga, gb, x, f * 3 + 2);
        Data own = data_pick(mem, v, (Ids){(uint32_t[]){(uint32_t)gd, (uint32_t)gb, (uint32_t)(f * 3 + 2)}, 3, 3});
        for (size_t q = 0; q < 3; q++) switch (v->kind) {
            case OF_F32: AT(v->f32, g * 3 + q) = own.f32.p[q]; break;
            case OF_V2: AT(v->v2, g * 3 + q) = own.v2.p[q]; break;
            case OF_V3: AT(v->v3, g * 3 + q) = own.v3.p[q]; break;
            case OF_RGBA8: AT(v->rgba, g * 3 + q) = own.rgba.p[q]; break;
            default: AT(v->u32, g * 3 + q) = own.u32.p[q];
        }
    }
    const uint32_t to[2][3] = {{a, d, c}, {d, b, c}};
    for (size_t q = 0; q < 3; q++) { AT(m->corners, f * 3 + q) = to[0][q]; AT(m->corners, g * 3 + q) = to[1][q]; }
    AT(r->held, f) = AT(r->held, g) = 1;
    return true;
}
void solid_unslivered(Mem *mem, Mesh *m, unsigned threads) {
    enum { ROUNDS = 24 };
    for (size_t f = 0; f < faces_of(m); f++) if (AT(m->from, f + 1) != (f + 1) * 3) return;
    for (int round = 0; round < ROUNDS; round++) {
        Ids flat = {0};
        Mem own;
        mem_open(&own);
        for (size_t f = 0; f < faces_of(m); f++) if (!(len(face_way(m, f)) >= FLAT)) PUSH(&own, flat, (uint32_t)f);
        if (!flat.n) { mem_close(&own); return; }
        const EdgeMap e = edges_of(&own, m, threads);
        Round r;
        round_open(&own, &r, m);
        bool any = false, gone = false;
        for (size_t i = 0; i < flat.n; i++) {
            const uint32_t f = flat.p[i];
            if (r.held.p[f]) continue;
            const Tri t = tri_at(m, f);
            float l[3];
            for (int k = 0; k < 3; k++) l[k] = len(sub(AT(m->at, t.v[(k + 1) % 3]), AT(m->at, t.v[k])));
            const uint32_t low = l[0] <= l[1] && l[0] <= l[2] ? 0 : l[1] <= l[2] ? 1 : 2, high = l[0] >= l[1] && l[0] >= l[2] ? 0 : l[1] >= l[2] ? 1 : 2;
            const uint32_t v = t.v[low], w = t.v[(low + 1) % 3];
            if (drawn_in(&r, m, v, w) || drawn_in(&r, m, w, v)) { any = gone = true; continue; }
            uint32_t two_[2];
            const uint32_t edge = AT(e.corner_edge, f * 3 + high);
            if (edge_kind(&e, m, edge) != EDGE_WHOLE || !edge_twins(&e, edge, two_)) continue;
            any |= turned_over(&own, &r, m, f, high, two_[0] == f ? two_[1] : two_[0]);
        }
        if (gone) {
            for (size_t f = 0; f < r.gone.n; f++) r.gone.p[f] = !r.gone.p[f];
            *m = mesh_keep(mem, m, r.gone);
        }
        mem_close(&own);
        if (!any) return;
    }
}

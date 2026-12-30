// A door, a lid, a hammer turned about its hinge: at which degree it meets what else there is. Whoever writes a model by hand says how a node turns and
// never sees it turned.
#include "probe/probe.h"
#include "mesh/bvh.h"

enum { EACH = 4, STEPS = 96 };
typedef struct { uint32_t mine, other, part[2]; float far; V3 where; } Touch;         // pieces, PROBE_NONE: none; their parts; far: how far from the axis
LIST(Touch, Touches);
typedef struct { Tri3s tris; Ids of; V3s ends; Ids whose; Bvh tree; } Side;            // of: of each triangle, which of the shape's; ends: two an edge; whose: a triangle of each edge
typedef struct {
    Mem *m;
    const ProbeFile *f;
    const ProbeForm *s;
    V3 at, way;
    Side go, stay;
    Touches rest;                // what it is in as it stands
    float least;                 // what goes in no deeper is none: a round pin in a round hole is of flat sides both
    unsigned threads;
} Turning;

bool probe_hangs(const ProbeFile *f, uint32_t node, uint32_t on) {
    for (size_t k = 0; node != PROBE_NONE && k <= f->stands.n; k++) { if (node == on) return true; node = AT(f->stands, node).up; }
    return false;
}
static V3 round_(const Turning *w, V3 p, float degrees) {
    const float a = degrees * (float)(M_PI / 180.), c = cosf(a), s = sinf(a);
    const V3 d = sub(p, w->at);
    return add(w->at, add(add(mul(d, c), mul(cross(w->way, d), s)), mul(w->way, dot(w->way, d) * (1.f - c))));
}
static float off_axis(const Turning *w, V3 p) { const V3 d = sub(p, w->at); return len(sub(d, mul(w->way, dot(w->way, d)))); }

static uint32_t part_of(const Turning *w, uint32_t t) { return AT(w->f->part, AT(w->s->tri, t)); }
/// The pair as it touches where it stands; NULL: it does not.
static const Touch *at_rest(const Turning *w, uint32_t mine, uint32_t other) {
    for (size_t i = 0; i < w->rest.n; i++) if (w->rest.p[i].mine == mine && w->rest.p[i].other == other) return &w->rest.p[i];
    return NULL;
}
/// One way for each edge, all of it that goes through the other side's triangles and was not in them before.
typedef struct { const Turning *w; const Side *of; V3s from, to; const Ids *whose; bool back, first; float turn; Touches found; } Going;       // back: seen from what turns
static void through(void *of, size_t from, size_t to) {
    Going *g = of;
    const Turning *w = g->w;
    for (size_t i = from; i < to; i++) {
        const V3 a = AT(g->from, i), b = AT(g->to, i), d = sub(b, a);
        float past = -1.f;
        size_t n = 0;
        Hit h;
        for (int k = 0; k < 16 && n < EACH && bvh_next(&g->of->tree, a, d, past, 1.f, &h); k++) {
            past = h.t;
            const Tri3 *t = &AT(g->of->tris, h.tri);
            const V3 way = unit(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0]))), at = add(a, mul(d, h.t));
            const uint32_t tri[2] = {g->back ? AT(g->of->of, h.tri) : AT(*g->whose, i), g->back ? AT(*g->whose, i) : AT(g->of->of, h.tri)};
            Touch x = {AT(w->s->piece, tri[0]), AT(w->s->piece, tri[1]), {part_of(w, tri[0]), part_of(w, tri[1])}, off_axis(w, at), g->back ? round_(w, at, g->turn) : at};
            if (!g->first) {
                if (leastf(fabsf(dot(sub(a, at), way)), fabsf(dot(sub(b, at), way))) < w->least) continue;
                // A hinge is in its door: there it may go round. Farther out than it was, the two are met anew.
                const Touch *was = at_rest(w, x.mine, x.other);
                if (was && x.far < was->far * 1.1f + 2.f * w->least) continue;
            }
            bool had = false;
            for (size_t j = 0; j < n; j++) {
                Touch *o = &AT(g->found, i * EACH + j);
                if (o->mine != x.mine || o->other != x.other) continue;
                had = true;
                if (x.far > o->far) *o = x;
            }
            if (!had) AT(g->found, i * EACH + n++) = x;
        }
    }
}
/// What is met at `turn` degrees, and on the way there from `before`.
static void met_at(const Turning *w, float turn, float before, bool first, Touches *out) {
    Mem own, *m = &own;
    mem_open(m);
    const Side *side[2] = {&w->go, &w->stay};
    for (int back = 0; back < 2; back++) {
        const Side *mine = side[back];
        const size_t edges = mine->whose.n;
        const float sign = back ? -1.f : 1.f;
        // As they stand, and the way of each end from the last step to this.
        Going g = {.w = w, .of = side[!back], .back = back, .first = first, .turn = turn};
        Ids whose = {0};
        SIZED(m, g.from, edges * (first ? 1 : 3)); SIZED(m, g.to, g.from.n); SIZED(m, whose, g.from.n); SIZED(m, g.found, g.from.n * EACH);
        for (size_t i = 0; i < edges; i++) {
            V3 now[2], was[2];
            for (size_t k = 0; k < 2; k++) { const V3 p = AT(mine->ends, i * 2 + k); now[k] = round_(w, p, sign * turn); was[k] = round_(w, p, sign * before); }
            AT(g.from, i) = now[0]; AT(g.to, i) = now[1]; AT(whose, i) = AT(mine->whose, i);
            for (size_t k = 0; k < 2 && !first; k++) {
                const size_t at = edges * (k + 1) + i;
                AT(g.from, at) = was[k];
                AT(g.to, at) = now[k];
                AT(whose, at) = AT(mine->whose, i);
            }
        }
        for (size_t i = 0; i < g.found.n; i++) g.found.p[i].mine = PROBE_NONE;
        g.whose = &whose;
        share(g.from.n, 512, w->threads, through, &g);
        for (size_t i = 0; i < g.found.n; i++) {
            const Touch *x = &g.found.p[i];
            if (x->mine == PROBE_NONE) continue;
            size_t j = 0;
            while (j < out->n && !(out->p[j].mine == x->mine && out->p[j].other == x->other)) j++;
            if (j == out->n) PUSH(w->m, *out, *x); else if (x->far > out->p[j].far) out->p[j] = *x;
        }
    }
    mem_close(m);
}
/// `room`: how near the axis, how far from it, and between which heights along it what turns can come; where nothing is said, all of it.
static void sided(Turning *w, Side *o, const Flags *goes, bool go, const float *room) {
    Mem *m = w->m;
    const Mesh *s = &w->s->mesh;
    for (size_t t = 0; t < s->corners.n / 3; t++) {
        if (AT(*goes, t) != go) continue;
        Tri3 q;
        float lo = 1e30f, hi = -1e30f, near = 1e30f, long_ = 0.f;
        for (size_t k = 0; k < 3; k++) q.p[k] = AT(s->at, AT(s->corners, t * 3 + k));
        for (size_t k = 0; k < 3; k++) { const float h = dot(sub(q.p[k], w->at), w->way); lo = leastf(lo, h); hi = mostf(hi, h); near = leastf(near, off_axis(w, q.p[k])); long_ = mostf(long_, len(sub(q.p[k], q.p[(k + 1) % 3]))); }
        if (room && (near - long_ > room[0] || hi < room[1] || lo > room[2])) continue;
        PUSH(m, o->tris, q);
        PUSH(m, o->of, (uint32_t)t);
        // Each edge from the side that has its lower number first; one with a single face from that.
        for (size_t k = 0; k < 3; k++) {
            const uint32_t a = AT(s->corners, t * 3 + k), b = AT(s->corners, t * 3 + (k + 1) % 3);
            if (a > b && !(w->s->pieces.n && AT(w->s->pieces, AT(w->s->piece, t)).open)) continue;
            PUSH(m, o->ends, q.p[k]);
            PUSH(m, o->ends, q.p[(k + 1) % 3]);
            PUSH(m, o->whose, (uint32_t)t);
        }
    }
    o->tree = bvh_on(m, o->tris, w->threads);
}
ProbeTurned probe_turned(Mem *m, const ProbeFile *f, const ProbeForm *s, uint32_t node, V3 at, V3 way, float to, unsigned threads) {
    Turning w = {.m = m, .f = f, .s = s, .at = at, .way = unit(way), .threads = threads};
    ProbeTurned o = {0};
    Flags goes = {0};
    const size_t n = s->mesh.corners.n / 3;
    float room[3] = {0.f, 1e30f, -1e30f};
    SIZED(m, goes, n);
    for (size_t t = 0; t < n; t++) {
        goes.p[t] = probe_hangs(f, AT(f->node, AT(f->part, AT(s->tri, t))), node);
        for (size_t k = 0; k < 3 && goes.p[t]; k++) { const V3 p = AT(s->mesh.at, AT(s->mesh.corners, t * 3 + k)); const float h = dot(sub(p, at), w.way); room[0] = mostf(room[0], off_axis(&w, p)); room[1] = leastf(room[1], h); room[2] = mostf(room[2], h); }
        o.tris += goes.p[t];
    }
    if (!o.tris || o.tris == n) return o;
    w.least = withinf(0.002f * room[0], 1e-4f, 2e-3f);
    sided(&w, &w.go, &goes, true, NULL);
    sided(&w, &w.stay, &goes, false, room);
    if (!w.stay.tris.n) return o;
    met_at(&w, 0.f, 0.f, true, &w.rest);
    // No farther in a step than the farthest point can go without passing what is thin unseen: its way there is looked at too.
    const int steps = (int)withinf(ceilf(fabsf(to) / 2.5f), 4.f, (float)STEPS);
    o.apart = room[0] * fabsf(to) / (float)steps * (float)(M_PI / 180.);
    for (int k = 1; k <= steps; k++) {
        const float before = to * (float)(k - 1) / (float)steps, now = to * (float)k / (float)steps;
        Touches l = {0};
        met_at(&w, now, before, false, &l);
        for (size_t i = 0; i < l.n; i++) {
            const ProbeMeets x = {l.p[i].part[0], l.p[i].part[1], before, now, l.p[i].where};
            bool had = false;
            for (size_t j = 0; j < o.met.n; j++) had |= o.met.p[j].other == x.other && o.met.p[j].mine == x.mine;
            if (!had) PUSH(m, o.met, x);
        }
    }
    // The degree itself, of the first few.
    for (size_t i = 0; i < o.met.n && i < 6; i++) for (int k = 0; k < 4; k++) {
        ProbeMeets *x = &o.met.p[i];
        const float mid = .5f * (x->from + x->till);
        Touches l = {0};
        met_at(&w, mid, x->from, false, &l);
        bool is = false;
        for (size_t j = 0; j < l.n && !is; j++) if (l.p[j].part[0] == x->mine && l.p[j].part[1] == x->other) { is = true; x->at = l.p[j].where; }
        if (is) x->till = mid; else x->from = mid;
    }
    return o;
}

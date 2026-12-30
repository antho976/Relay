// Whole rows taken out. Between two lines of a clean mesh runs a row of faces, side by side from one end to the other or round and back; closed like a
// drawer it leaves everything beside it as even as it was. So a mesh laid a little too fine loses its rows where nothing is lost by it, along a blade, a
// beam, a straight limb, and has more of them left where it is round.
#include "retopo/in.h"

typedef struct { uint32_t u, v; } Rung;                 // an edge the row is made of; its two ends become one
LIST(Rung, Rungs);
typedef struct { Rungs rungs; Ids faces; V3s to; float cost; } Strip;
LIST(Strip, Strips);

static uint32_t face_with(const RetopoRows *r, uint32_t a, uint32_t b) {       // the face that goes from a to b
    const Ids *l = &AT(r->of, a);
    for (size_t i = 0; i < l->n; i++) { const RetopoFace f = AT(r->faces, l->p[i]); const int n = retopo_sides(f); for (int k = 0; k < n; k++) if (f.v[k] == a && f.v[(k + 1) % n] == b) return l->p[i]; }
    return NONE;
}
static bool lined(const RetopoRows *r, uint32_t a, uint32_t b) { const Ids *l = &AT(r->line, a); for (size_t i = 0; i < l->n; i++) if (l->p[i] == b) return true; return false; }
/// On from face `f`, entered over the edge u-v (which it has from u to v), to the end; false where the row meets itself.
static bool walk(Mem *mem, const RetopoRows *r, uint32_t f, uint32_t u, uint32_t v, uint32_t first, Flags *on, Rungs *rungs, Ids *faces, bool *ring) {
    *ring = false;
    for (;;) {
        if (f == NONE) return true;
        if (f == first && faces->n) { *ring = true; return true; }
        if (AT(*on, f)) return false;
        AT(*on, f) = 1;
        PUSH(mem, *faces, f);
        const RetopoFace q = AT(r->faces, f);
        if (q.v[3] == NONE) return true;                // it ends in the point of a face of three
        int k = 0;
        while (k < 3 && q.v[k] != u) k++;
        u = q.v[(k + 3) % 4];
        v = q.v[(k + 2) % 4];
        PUSH(mem, *rungs, ((Rung){u, v}));
        f = face_with(r, u, v);
    }
}
static V3 on_way(const RetopoRows *r, uint32_t at, uint32_t from, const Flags *in) {     // the neighbour that lies straight on
    const V3 p = AT(r->p, at), d = unit(sub(p, AT(r->p, from)));
    const Ids *l = &AT(r->of, at);
    float best = .2f;
    V3 o = p;
    for (size_t i = 0; i < l->n; i++) {
        if (AT(*in, l->p[i])) continue;
        const RetopoFace f = AT(r->faces, l->p[i]);
        const int n = retopo_sides(f);
        int k = 0;
        while (k < n - 1 && f.v[k] != at) k++;
        for (int s = 0; s < 2; s++) { const V3 x = AT(r->p, f.v[(k + (s ? 1 : n - 1)) % n]); const float c = dot(unit(sub(x, p)), d); if (c > best) { best = c; o = x; } }
    }
    return o;
}
static float off_line(V3 p, V3 a, V3 b) { const V3 d = sub(b, a); const float l = dot(d, d), t = l > 0.f ? withinf(dot(sub(p, a), d) / l, 0.f, 1.f) : 0.f; return len(sub(p, add(a, mul(d, t)))); }
/// Where each rung's two ends go, and what is lost by it; false where they may not be one.
static bool weighed(Mem *mem, const RetopoRows *r, const RetopoForm *f, const Floats *finer, Strip *s, const Flags *in) {
    double sum = 0.;
    float worst = 0.f;
    for (size_t i = 0; i < s->rungs.n; i++) {
        const uint32_t u = AT(s->rungs, i).u, v = AT(s->rungs, i).v;
        const V3 a = AT(r->p, u), b = AT(r->p, v);
        const size_t lu = AT(r->line, u).n, lv = AT(r->line, v).n;
        const bool along = lined(r, u, v);
        if (AT(r->held, u) && AT(r->held, v)) return false;
        if (lu && lv && !along) return false;
        V3 to = lerp(a, b, .5f);
        Near n;
        if (AT(r->held, u) || (lu && !lv)) to = a;
        else if (AT(r->held, v) || (lv && !lu)) to = b;
        else if (along) { if (bvh_nearest(&r->rails, to, AT(r->size, u) * 8.f, &n)) to = n.at; }
        else if (retopo_on_skin(f, to, AT(r->up, u), AT(r->size, u) * 8.f, &n)) to = n.at;
        PUSH(mem, s->to, to);
        const V3 x = on_way(r, u, v, in), y = on_way(r, v, u, in);
        const float e = mostf(off_line(a, x, to), off_line(b, to, y)), wide = mostf(len(sub(x, to)), len(sub(y, to)));
        // How much longer than wide its neighbours would be.
        const float many = wide / mostf(leastf(AT(r->size, u), AT(r->size, v)), 1e-12f);
        // Where finer faces were asked for the same loss counts as much more.
        const float t = leastf(AT(*finer, u), AT(*finer, v)), c = e / (t * t) + AT(r->size, u) / t * (.004f * many + (many > 3.2f ? .01f * (many - 3.2f) * (many - 3.2f) : 0.f));
        sum += (double)c * (double)c;
        worst = mostf(worst, c);
    }
    s->cost = sqrtf((float)(sum / (double)s->rungs.n)) + worst * .5f;
    return true;
}
/// Whether the skin is whole and turns no face over once it is closed.
static bool closes(Mem *mem, const RetopoRows *r, const Strip *s, Ids *name, Flags *in) {
    bool good = true;
    Ids touched = {0};
    Longs edge = {0};
    for (size_t i = 0; i < s->rungs.n && good; i++) {
        const uint32_t u = AT(s->rungs, i).u, v = AT(s->rungs, i).v;
        good = u != v && AT(*name, u) == NONE && AT(*name, v) == NONE;
        if (good) AT(*name, u) = AT(*name, v) = (uint32_t)i;
    }
    for (size_t i = 0; i < s->rungs.n && good; i++) for (int e = 0; e < 2 && good; e++) {
        const Ids *l = &AT(r->of, e ? AT(s->rungs, i).v : AT(s->rungs, i).u);
        for (size_t j = 0; j < l->n && good; j++) {
            const uint32_t f = l->p[j];
            if (AT(*in, f)) continue;
            AT(*in, f) = 2;
            PUSH(mem, touched, f);
            const RetopoFace q = AT(r->faces, f);
            const int n = retopo_sides(q);
            uint32_t id[4];
            V3 was[4], now[4];
            for (int k = 0; k < n; k++) {
                const uint32_t m = AT(*name, q.v[k]);
                id[k] = m == NONE ? q.v[k] : (uint32_t)r->p.n + m;
                was[k] = AT(r->p, q.v[k]);
                now[k] = m == NONE ? was[k] : AT(s->to, m);
                for (int h = 0; h < k; h++) good &= id[h] != id[k];
            }
            for (int k = 0; k < n; k++) if (id[k] >= r->p.n || id[(k + 1) % n] >= r->p.n) PUSH(mem, edge, two(id[k], id[(k + 1) % n]));
            const V3 a = n == 4 ? cross(sub(was[2], was[0]), sub(was[3], was[1])) : cross(sub(was[1], was[0]), sub(was[2], was[0]));
            const V3 b = n == 4 ? cross(sub(now[2], now[0]), sub(now[3], now[1])) : cross(sub(now[1], now[0]), sub(now[2], now[0]));
            good &= dot(unit(a), unit(b)) > .5f;
            // No corner of it turns inside out either.
            for (int k = 0; k < n && good; k++) good = dot(cross(sub(now[(k + 1) % n], now[k]), sub(now[(k + n - 1) % n], now[k])), b) > 0.f;
        }
    }
    // The same edge the same way twice: more than two faces would share it.
    if (good) { sort_numbers(edge.p, edge.n); for (size_t i = 1; i < edge.n; i++) good &= edge.p[i] != edge.p[i - 1]; }
    for (size_t i = 0; i < touched.n; i++) AT(*in, touched.p[i]) = 0;
    for (size_t i = 0; i < s->rungs.n; i++) { AT(*name, AT(s->rungs, i).u) = NONE; AT(*name, AT(s->rungs, i).v) = NONE; }
    return good;
}
static void leaves(Ids *l, uint32_t f) { size_t n = 0; for (size_t i = 0; i < l->n; i++) if (l->p[i] != f) l->p[n++] = l->p[i]; l->n = n; }
static void unline(RetopoRows *r, uint32_t a, uint32_t b) { leaves(&AT(r->line, a), b); leaves(&AT(r->line, b), a); }
static size_t close_strip(RetopoRows *r, const Strip *s) {
    size_t less = 0;
    for (size_t i = 0; i < s->faces.n; i++) {
        RetopoFace *q = &AT(r->faces, AT(s->faces, i));
        less += retopo_sides(*q) == 4 ? 2 : 1;
        for (int k = 0; k < 4; k++) if (q->v[k] != NONE) leaves(&AT(r->of, q->v[k]), AT(s->faces, i));
        *q = (RetopoFace){{NONE, NONE, NONE, NONE}};
    }
    for (size_t i = 0; i < s->rungs.n; i++) {
        const uint32_t u = AT(s->rungs, i).u, v = AT(s->rungs, i).v;
        AT(r->middle, u) |= AT(r->middle, v);
        AT(r->middle, v) = AT(r->middle, u);
        const bool stay_v = AT(r->held, v) || (AT(r->line, v).n && !AT(r->line, u).n);
        const uint32_t to = stay_v ? v : u, from = stay_v ? u : v;
        AT(r->p, to) = AT(s->to, i);
        const V3 n = unit(add(AT(r->n, u), AT(r->n, v)));
        if (dot(n, n) > .5f) AT(r->n, to) = n;
        const Ids l = AT(r->of, from);
        for (size_t j = 0; j < l.n; j++) { RetopoFace *x = &AT(r->faces, l.p[j]); for (int k = 0; k < 4; k++) if (x->v[k] == from) x->v[k] = to; PUSH(r->mem, AT(r->of, to), l.p[j]); }
        AT(r->of, from).n = 0;
        while (AT(r->line, from).n) { const uint32_t o = AT(r->line, from).p[0]; unline(r, from, o); if (o != to && !lined(r, to, o)) { PUSH(r->mem, AT(r->line, to), o); PUSH(r->mem, AT(r->line, o), to); } }
    }
    return less;
}
void retopo_strips(RetopoRows *r, const RetopoForm *f, const RetopoAsk *ask, size_t most_) {
    Floats finer = {0};
    SIZED(r->mem, finer, r->p.n);
    for (size_t i = 0; i < r->p.n; i++) AT(finer, i) = ask->rings.n || f->much.n ? retopo_finer(f, ask, AT(r->p, i)) : 1.f;
    for (int pass = 0; pass < 200; pass++) {
        size_t now = retopo_count(r);
        if (now <= most_) return;
        Mem own;
        mem_open(&own);
        Strips all = {0};
        Flags seen = flags(&own, r->faces.n * 2), on = flags(&own, r->faces.n);
        Ids name = {0};
        SIZED(&own, name, r->p.n);
        FILL(name, NONE);
        Keyeds e = {0}, spare = {0};
        for (uint32_t q = 0; q < r->faces.n; q++) for (int way = 0; way < 2; way++) {
            const RetopoFace g = AT(r->faces, q);
            if (g.v[0] == NONE || g.v[3] == NONE) break;
            if (AT(seen, q * 2 + (uint32_t)way)) continue;
            const uint32_t a = g.v[way], b = g.v[way + 1];
            Strip s = {0};
            Rungs back = {0};
            bool ring = false, good = walk(&own, r, q, a, b, q, &on, &s.rungs, &s.faces, &ring);
            if (good && !ring) {
                PUSH(&own, s.rungs, ((Rung){a, b}));
                // The other way its ends are met the other way round.
                bool none = false;
                const uint32_t h = face_with(r, b, a);
                Ids more = {0};
                if (h != NONE) good = walk(&own, r, h, b, a, NONE, &on, &back, &more, &none);
                for (size_t i = 0; i < back.n; i++) PUSH(&own, s.rungs, ((Rung){back.p[i].v, back.p[i].u}));
                for (size_t i = 0; i < more.n; i++) PUSH(&own, s.faces, more.p[i]);
            }
            // The same row is not looked at again from its other faces.
            for (size_t i = 0; i < s.rungs.n; i++) for (int k = 0; k < 2; k++) {
                const Rung x = s.rungs.p[i];
                const uint32_t h = k ? face_with(r, x.u, x.v) : face_with(r, x.v, x.u);
                if (h == NONE) continue;
                const RetopoFace o = AT(r->faces, h);
                for (uint32_t c = 0; c < 4; c++) if ((o.v[c] == x.u && o.v[(c + 1) % 4] == x.v) || (o.v[c] == x.v && o.v[(c + 1) % 4] == x.u)) AT(seen, h * 2 + (c & 1)) = 1;
            }
            if (good) good = weighed(&own, r, f, &finer, &s, &on) && closes(&own, r, &s, &name, &on);
            for (size_t i = 0; i < s.faces.n; i++) AT(on, s.faces.p[i]) = 0;
            if (!good) { FILL(on, 0); continue; }
            PUSH(&own, e, ((Keyed){risingf(s.cost), (uint32_t)all.n}));
            PUSH(&own, all, s);
        }
        sort_keyed(&own, &e, &spare, r->threads);
        // The cheapest first, and none beside one that went in this pass: what that cost it is not known.
        Flags near = flags(&own, r->p.n);
        bool any = false;
        const float limit = e.n ? AT(all, AT(e, 0).v).cost * 1.5f : 0.f;
        for (size_t i = 0; i < e.n && now > most_; i++) {
            const Strip *s = &AT(all, AT(e, i).v);
            if (any && s->cost > limit) break;
            size_t less = 0;
            for (size_t k = 0; k < s->faces.n; k++) less += retopo_sides(AT(r->faces, s->faces.p[k])) == 4 ? 2 : 1;
            bool by = now < most_ + less;               // it would be too many at once
            for (size_t k = 0; k < s->rungs.n && !by; k++) by = AT(near, s->rungs.p[k].u) || AT(near, s->rungs.p[k].v);
            if (by) continue;
            for (size_t k = 0; k < s->rungs.n; k++) for (int c = 0; c < 2; c++) {
                const Ids *l = &AT(r->of, c ? s->rungs.p[k].v : s->rungs.p[k].u);
                for (size_t j = 0; j < l->n; j++) for (int v = 0; v < 4; v++) { const uint32_t x = AT(r->faces, l->p[j]).v[v]; if (x != NONE) AT(near, x) = 1; }
            }
            now -= close_strip(r, s);
            any = true;
        }
        retopo_snap(r, f);
        mem_close(&own);
        if (!any) return;
    }
}

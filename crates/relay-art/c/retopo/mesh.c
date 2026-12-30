// From a body to its clean mesh, a few times over until the number is met.
#include <stdlib.h>
#include "solid/net.h"
#include "retopo/in.h"

typedef struct { const RetopoForm *f; const Bvh *tree; Floats off; size_t step; } Offs;
static void off_some(void *of, size_t from, size_t to) {
    Offs *w = of;
    for (size_t i = from; i < to; i++) {
        const Tri3 *t = &AT(w->f->tree.tris, i * w->step);
        const V3 q = mul(add(add(t->p[0], t->p[1]), t->p[2]), 1.f / 3.f);
        Near n;
        AT(w->off, i) = bvh_nearest(w->tree, q, w->f->size, &n) ? len(sub(n.at, q)) : w->f->size;
    }
}
static int by_float(const void *a, const void *b) { const int32_t x = rank(*(const float *)a), y = rank(*(const float *)b); return (x > y) - (x < y); }

/// The other halves put to it, what lay on a middle now within the skin like all else.
static RetopoRows whole_of(Mem *mem, const RetopoRows *r, const RetopoForm *f) {
    RetopoRows o = {.mem = mem, .threads = r->threads};
    Ids name = {0};
    Edges lines = {0};
    Tri3s rails = {0};
    SIZED(mem, name, r->p.n);
    FILL(name, NONE);
    Flags held = {0}, middle = {0};
    for (size_t i = 0; i < r->p.n; i++) if (AT(r->of, i).n) {
        AT(name, i) = (uint32_t)o.p.n;
        PUSH(mem, o.p, AT(r->p, i)); PUSH(mem, o.n, AT(r->n, i)); PUSH(mem, o.up, AT(r->up, i)); PUSH(mem, o.size, AT(r->size, i)); PUSH(mem, held, AT(r->held, i)); PUSH(mem, middle, AT(r->middle, i));
    }
    for (size_t i = 0; i < r->faces.n; i++) {
        RetopoFace q = AT(r->faces, i);
        if (q.v[0] == NONE) continue;
        for (int k = 0; k < 4; k++) if (q.v[k] != NONE) q.v[k] = AT(name, q.v[k]);
        PUSH(mem, o.faces, q);
    }
#define ON_ONE(a, b) ({ bool on_ = false; for (int k_ = 0; k_ < 3; k_++) on_ |= (f->halves >> k_ & 1) && (a).c[k_] == f->mid[k_] && (b).c[k_] == f->mid[k_]; on_; })
    for (uint32_t i = 0; i < r->p.n; i++) {
        const Ids *l = &AT(r->line, i);
        for (size_t j = 0; j < l->n; j++) if (l->p[j] > i && AT(name, i) != NONE && AT(name, l->p[j]) != NONE && !ON_ONE(AT(r->p, i), AT(r->p, l->p[j]))) PUSH(mem, lines, ((Edge){{AT(name, i), AT(name, l->p[j])}}));
    }
    for (size_t i = 0; i < r->rails.tris.n; i++) if (!ON_ONE(r->rails.tris.p[i].p[0], r->rails.tris.p[i].p[1])) PUSH(mem, rails, r->rails.tris.p[i]);
#undef ON_ONE
    for (int k = 0; k < 3; k++) {
        if (!(f->halves >> k & 1)) continue;
        Ids to = {0};
        for (size_t i = 0, n = o.p.n; i < n; i++) {
            V3 q = AT(o.p, i), u = AT(o.n, i), up = AT(o.up, i);
            const float s = AT(o.size, i);
            if (AT(middle, i) >> k & 1) { AT(held, i) = 0; PUSH(mem, to, (uint32_t)i); continue; }
            q.c[k] = 2.f * f->mid[k] - q.c[k];
            u.c[k] = -u.c[k];
            up.c[k] = -up.c[k];
            PUSH(mem, o.up, up);
            PUSH(mem, to, (uint32_t)o.p.n);
            PUSH(mem, o.p, q);
            PUSH(mem, o.n, u);
            PUSH(mem, o.size, s);
            const uint8_t h = AT(held, i), on = AT(middle, i);
            PUSH(mem, held, h);
            PUSH(mem, middle, on);
        }
        for (size_t i = 0, n = o.faces.n; i < n; i++) {
            const RetopoFace q = AT(o.faces, i);
            const uint32_t a = AT(to, q.v[0]), b = AT(to, q.v[1]), c = AT(to, q.v[2]);
            PUSH(mem, o.faces, q.v[3] == NONE ? ((RetopoFace){{a, c, b, NONE}}) : ((RetopoFace){{a, AT(to, q.v[3]), c, b}}));
        }
        for (size_t i = 0, n = lines.n; i < n; i++) { const Edge e = AT(lines, i); const Edge x = {{AT(to, e.v[0]), AT(to, e.v[1])}}; PUSH(mem, lines, x); }
        for (size_t i = 0, n = rails.n; i < n; i++) { Tri3 t = AT(rails, i); for (int c = 0; c < 3; c++) t.p[c].c[k] = 2.f * f->mid[k] - t.p[c].c[k]; PUSH(mem, rails, t); }
    }
    for (size_t i = 0; i < o.p.n; i++) { PUSH(mem, o.of, ((Ids){0})); PUSH(mem, o.line, ((Ids){0})); }
    for (size_t i = 0; i < o.faces.n; i++) for (int k = 0; k < 4; k++) if (AT(o.faces, i).v[k] != NONE) PUSH(mem, AT(o.of, AT(o.faces, i).v[k]), (uint32_t)i);
    for (size_t i = 0; i < lines.n; i++) { const Edge e = AT(lines, i); PUSH(mem, AT(o.line, e.v[0]), e.v[1]); PUSH(mem, AT(o.line, e.v[1]), e.v[0]); }
    for (size_t i = 0; i < o.p.n; i++) { const size_t n = AT(o.line, i).n; PUSH(mem, o.held, (uint8_t)(n == 1 || n > 2 || (AT(held, i) && n))); }
    o.middle = flags(mem, o.p.n);
    o.rails = bvh_new(mem, rails, r->threads);
    return o;
}

/// What came off on the way: a hollow that was closed, a mouth whose lips have met, the thread in the corner of an eye. Where there are more parts than the
/// body has, the smallest go; and a room that is shut in where the body has none, which nobody sees.
typedef struct { Ids faces; double area, holds; } Part;
LIST(Part, Parts);
static void shut_out(RetopoRows *r, const RetopoForm *f) {
    Flags seen = flags(r->mem, r->faces.n);
    Parts parts = {0};
    double whole_ = 0.;
    for (size_t i = 0; i < r->faces.n; i++) {
        if (AT(seen, i) || AT(r->faces, i).v[0] == NONE) continue;
        Part one = {0};
        PUSH(r->mem, one.faces, (uint32_t)i);
        AT(seen, i) = 1;
        V3 o = AT(r->p, AT(r->faces, i).v[0]);
        for (int k = 0; k < 3; k++) if (f->halves >> k & 1) o.c[k] = f->mid[k];
        for (size_t k = 0; k < one.faces.n; k++) {
            const RetopoFace q = AT(r->faces, one.faces.p[k]);
            for (int c = 0; c < retopo_sides(q); c++) {
                const Ids *l = &AT(r->of, q.v[c]);
                for (size_t j = 0; j < l->n; j++) if (!AT(seen, l->p[j])) { AT(seen, l->p[j]) = 1; PUSH(r->mem, one.faces, l->p[j]); }
                if (c < 2) continue;
                const V3 a = sub(AT(r->p, q.v[0]), o), b = sub(AT(r->p, q.v[c - 1]), o), d = sub(AT(r->p, q.v[c]), o);
                one.area += (double)len(cross(sub(b, a), sub(d, a))) / 2.;
                one.holds += (double)dot(a, cross(b, d)) / 6.;
            }
        }
        whole_ += one.area;
        PUSH(r->mem, parts, one);
    }
    size_t left = parts.n;
    for (;;) {
        Part *least_ = NULL;
        for (size_t i = 0; i < parts.n; i++) if (parts.p[i].faces.n && ((!f->hollow && parts.p[i].holds < 0.) || (left > f->parts && parts.p[i].area < whole_ * .01)) && (!least_ || parts.p[i].area < least_->area)) least_ = &parts.p[i];
        if (!least_ || left == 1) return;
        for (size_t k = 0; k < least_->faces.n; k++) {
            RetopoFace *q = &AT(r->faces, least_->faces.p[k]);
            for (int c = 0; c < 4; c++) if (q->v[c] != NONE) AT(r->of, q->v[c]).n = 0;
            q->v[0] = NONE;
        }
        least_->faces.n = 0;
        left--;
    }
}
/// A point goes `by` of the way to the middle of its own faces.
static void drawn_in(RetopoRows *r, uint32_t v, float by) {
    const Ids *l = &AT(r->of, v);
    V3 mid = v3(0.f, 0.f, 0.f);
    float n = 0.f;
    for (size_t k = 0; k < l->n; k++) { const RetopoFace q = AT(r->faces, l->p[k]); for (int c = 0; c < retopo_sides(q); c++) { mid = add(mid, AT(r->p, q.v[c])); n += 1.f; } }
    AT(r->p, v) = lerp(AT(r->p, v), mul(mid, 1.f / n), by);
}
/// Two points in one place or as good as that, on either lip of a slit say, would be made one by whoever reads the mesh, and their edges have four faces: each
/// goes back a little into its own side, one of them further, or two with the same middle would meet again.
static void parted(Mem *mem, RetopoRows *r, float least_) {
    for (int turn = 0; turn < 6; turn++) {
        Keyeds e = {0}, spare = {0};
        for (size_t i = 0; i < r->p.n; i++) if (AT(r->of, i).n) PUSH(mem, e, ((Keyed){risingf(AT(r->p, i).c[0]), (uint32_t)i}));
        sort_keyed(mem, &e, &spare, r->threads);
        bool any = false;
        for (size_t i = 0; i < e.n; i++) {
            const uint32_t a = AT(e, i).v;
            const float near = mostf(least_, AT(r->size, a) * .015f);
            for (size_t j = i + 1; j < e.n; j++) {
                const uint32_t b = AT(e, j).v;
                const V3 off = sub(AT(r->p, b), AT(r->p, a));
                if (off.c[0] > near) break;
                if (dot(off, off) > near * near) continue;
                drawn_in(r, a, .04f);
                drawn_in(r, b, .06f);
                any = true;
            }
        }
        if (!any) return;
    }
}
/// Let go of along such an edge, a splinter of a rim as thin as paper is a part by itself: where there are more parts than the body has, those of less than a
/// hundredth go.
static void small_off(Mem *mem, Mesh *m, Ids *four, size_t parts) {
    Ids up = {0};
    SIZED(mem, up, m->at.n);
    for (size_t i = 0; i < up.n; i++) AT(up, i) = (uint32_t)i;
#define TOP(x) ({ uint32_t x_ = (x); while (AT(up, x_) != x_) { AT(up, x_) = AT(up, AT(up, x_)); x_ = AT(up, x_); } x_; })
    for (size_t i = 0; i < faces_of(m); i++) for (int k = 1; k < 3; k++) { const Tri t = tri_at(m, i); const uint32_t a = TOP(t.v[0]), b = TOP(t.v[k]); AT(up, b) = a; }
    Reals area = {0};
    SIZED(mem, area, m->at.n);
    FILL(area, 0.);
    double all = 0.;
    for (size_t i = 0; i < faces_of(m); i++) { const double a = (double)len(face_way(m, i)); AT(area, TOP(tri_at(m, i).v[0])) += a; all += a; }
    size_t had = 0;
    for (size_t i = 0; i < area.n; i++) had += AT(area, i) > 0.;
    if (had <= parts) return;
    Tris t = {0};
    Ids of = {0};
    for (size_t i = 0; i < faces_of(m); i++) if (AT(area, TOP(tri_at(m, i).v[0])) >= all * .01) { PUSH(mem, t, tri_at(m, i)); PUSH(mem, of, AT(*four, i)); }
#undef TOP
    const Mesh left = mesh_of_tris(mem, m->at, t);
    *m = mesh_compact(mem, &left);
    *four = of;
    set_u32(mem, m, "four", BY_FACE, of);
}
/// The rows as a mesh of triangles.
static Mesh finished(Mem *mem, const RetopoRows *r, const RetopoForm *f, RetopoTold *told) {
    V3s p = {0};
    Tris t = {0};
    Ids four = {0}, name = {0};
    uint32_t face = 0;
    SIZED(mem, name, r->p.n);
    FILL(name, NONE);
    for (size_t i = 0; i < r->p.n; i++) if (AT(r->of, i).n) { AT(name, i) = (uint32_t)p.n; PUSH(mem, p, AT(r->p, i)); }
    // Two points that are the ends of one edge are not to be those of a face's cut as well, or four triangles would share it.
    Seen edge;
    seen_open(&edge, mem, r->faces.n * 2);
    for (size_t i = 0; i < r->faces.n; i++) { const RetopoFace q = AT(r->faces, i); if (q.v[0] != NONE) for (int k = 0, n = retopo_sides(q); k < n; k++) *solid_seen(&edge, pair_of(q.v[k], q.v[(k + 1) % n])) = 0; }
    for (size_t i = 0; i < r->faces.n; i++) {
        const RetopoFace q = AT(r->faces, i);
        if (q.v[0] == NONE) continue;
        const bool is = q.v[3] != NONE;
        int k = is && !retopo_cut_first(r, f, q) ? 1 : 0;
        if (is) {
            const uint64_t cut[2] = {pair_of(q.v[0], q.v[2]), pair_of(q.v[1], q.v[3])};
            if (solid_found(&edge, cut[k]) != NONE) k = 1 - k;
            if (solid_found(&edge, cut[k]) != NONE) {
                // Neither way: from a point in its middle.
                V3 mid = mul(add(add(AT(r->p, q.v[0]), AT(r->p, q.v[1])), add(AT(r->p, q.v[2]), AT(r->p, q.v[3]))), .25f);
                const uint32_t m = (uint32_t)p.n;
                PUSH(mem, p, mid);
                for (int s = 0; s < 4; s++) { PUSH(mem, t, ((Tri){{AT(name, q.v[s]), AT(name, q.v[(s + 1) % 4]), m}})); PUSH(mem, four, face); face++; }
                continue;
            }
            *solid_seen(&edge, cut[k]) = 0;
        }
        for (int s = 0; s < (is ? 2 : 1); s++) { PUSH(mem, t, ((Tri){{AT(name, q.v[k]), AT(name, q.v[k + 1 + s]), AT(name, q.v[(k + 2 + s) % 4])}})); PUSH(mem, four, face); }
        told->quads += is;
        face++;
    }
    // Two that are no face are not to lie as a face's two do, or they would be read as one (quads.c).
    for (size_t i = 0; i + 1 < t.n; i++) {
        if (AT(four, i) == AT(four, i + 1)) { i++; continue; }
        for (int k = 0; k < 2 && retopo_pair(AT(t, i).v, AT(t, i + 1).v); k++) { const Tri x = AT(t, i); AT(t, i) = (Tri){{x.v[1], x.v[2], x.v[0]}}; }
    }
    Mesh m = mesh_of_tris(mem, p, t);
    set_u32(mem, &m, "four", BY_FACE, four);
    // Two sides of something as thin as nothing may have come to share an edge all the same.
    const Mesh none = {0};
    if (net_unpinched(mem, &none, &m, r->threads)) {
        four = mesh_layer(&m, "four")->data.u32;
        small_off(mem, &m, &four, f->parts);
        p = m.at;
    }
    told->tris = faces_of(&m);
    // How many rows meet at each point: edges between faces, not those within one.
    Ids rows = zeroes_u32(mem, p.n);
    Flags rim = flags(mem, p.n);
    const EdgeMap e = edges_of(mem, &m, r->threads);
    for (size_t i = 0; i < e.ends.n; i++) {
        uint32_t s[2];
        const Edge x = AT(e.ends, i);
        const bool twins = edge_twins(&e, i, s);
        if (!twins) { AT(rim, x.v[0]) = 1; AT(rim, x.v[1]) = 1; }
        else if (AT(four, s[0]) == AT(four, s[1])) continue;
        AT(rows, x.v[0])++;
        AT(rows, x.v[1])++;
    }
    for (size_t i = 0; i < p.n; i++) if (!AT(rim, i)) { told->inner++; told->odd += AT(rows, i) != 4; }
    return m;
}
/// How far the body's skin lies from it.
static void told_off(Mem *mem, const Mesh *m, const RetopoForm *f, RetopoTold *told) {
    Tri3s at = {0};
    SIZED(mem, at, faces_of(m));
    for (size_t i = 0; i < at.n; i++) AT(at, i) = tri3_at(m, i);
    const Bvh tree = bvh_new(mem, at, f->threads);
    Offs o = {.f = f, .tree = &tree, .step = f->tris.n > 40000 ? f->tris.n / 40000 : 1};
    SIZED(mem, o.off, f->tris.n / o.step);
    share(o.off.n, 256, f->threads, off_some, &o);
    double sum = 0.;
    for (size_t i = 0; i < o.off.n; i++) sum += (double)AT(o.off, i);
    qsort(o.off.p, o.off.n, sizeof *o.off.p, by_float);
    told->off = (float)(sum / (double)o.off.n);
    told->far = AT(o.off, o.off.n * 99 / 100);
}

/// One go at it: laid `over` times as fine as asked, then rows left out where they are missed least.
static Mesh one_go(Mem *mem, const RetopoForm *f, const RetopoForm *all, const RetopoAsk *ask, double over, RetopoTold *told) {
    size_t parts = 1;
    for (int k = 0; k < 3; k++) if (f->halves >> k & 1) parts *= 2;
    const double want = (double)ask->tris / (double)parts;
    double quads = want / 2. * over;
    RetopoRows r = {0};
    RetopoWeave w = {0};
    float laid = 0.f;
    double had = 0.;
    for (int turn = 0; turn < 5; turn++) {
        const float edge = sqrtf((float)(f->area / quads));
        Floats size = {0};
        V3s bends = {0};
        // The net is laid anew only where rows of another width want another.
        if (!turn || fabsf(edge / laid - 1.f) > .15f) {
            w = retopo_weave(mem, f, ask, edge, .3f);
            retopo_sizes(mem, f, &w, ask, quads, &size, &bends);
            for (size_t i = 0; i < w.p.n; i++) AT(w.size, i) = AT(size, i);
            retopo_even(&w, f, .3f, 3);
            laid = edge;
        }
        size = (Floats){0};
        bends = (V3s){0};
        retopo_sizes(mem, f, &w, ask, quads, &size, &bends);
        const RetopoField field = retopo_field(mem, f, &w, ask, size, bends);
        RetopoRows now = retopo_rows(mem, f, &w, &field);
        shut_out(&now, f);
        const double got = (double)retopo_count(&now) / over;
        // The one that is kept has enough, and not many more than that.
        if (!turn || (had < want ? got > had : got >= want && got < had)) { r = now; had = got; }
        if (got >= want && got <= want * (1. + .16 * over * over - .13)) break;
        quads *= within(want * 1.02 / most(got, 1.), .3, 3.);
    }
    retopo_settle(&r, f);
    const size_t folds = retopo_folds(&r), spare = folds * 2 < (size_t)(want * .06) ? folds * 2 : (size_t)(want * .06);
    retopo_strips(&r, f, ask, (size_t)want + spare);
    retopo_unbridged(&r);
    shut_out(&r, f);
    retopo_fewer(&r, (size_t)want);
    retopo_settle(&r, f);
    // Two triangles each: with all of them gone it is still within a hundredth of its number.
    retopo_untangle(&r, f, (size_t)(want * .004));
    Mesh m = {0};
    for (int turn = 0; turn < 4; turn++) {
        RetopoRows o = r;
        if (f->halves) { retopo_unbridged(&r); o = whole_of(mem, &r, f); }
        if (f->leans) retopo_refit(&o, all);
        shut_out(&o, all);
        parted(mem, &o, f->size * 2e-5f);
        if (!f->halves) r = o;
        *told = (RetopoTold){.halves = f->halves};
        m = finished(mem, &o, all, told);
        if (told->tris <= ask->tris) break;
        // Where neither way across a face will do it takes four triangles: as many go elsewhere.
        const size_t over_ = (told->tris - ask->tris + parts - 1) / parts, now = retopo_count(&r);
        retopo_fewer(&r, now > over_ + 4 ? now - over_ : 4);
        retopo_refit(&r, f);
    }
    if (told->tris) told_off(mem, &m, all, told);
    return m;
}
const char *retopo_mesh(Mem *mem, const Mesh *body, const RetopoAsk *asked, Mesh *out, RetopoTold *told) {
    Mem own;
    mem_open(&own);
    RetopoAsk ask = *asked;
    if (!ask.threads) ask.threads = 1;
    if (ask.tris < 12) ask.tris = 12;
    RetopoForm f, all;
    *told = (RetopoTold){0};
    Why why = retopo_form(&own, body, &ask, &f, &all);
    if (why) { why = solid_why(mem, "%s", why); mem_close(&own); return why; }
    // A place where rows go round lies on the half that is worked on, or its image does.
    RetopoRings rings = {0};
    for (size_t i = 0; i < ask.rings.n; i++) {
        RetopoRing r = AT(ask.rings, i);
        for (int k = 0; k < 3; k++) if (f.halves >> k & 1 && r.at.c[k] < f.mid[k]) r.at.c[k] = 2.f * f.mid[k] - r.at.c[k];
        PUSH(&own, rings, r);
    }
    ask.rings = rings;
    // A skin that is rough all over is best laid as fine as it is to be; one with long straight stretches finer, so that they can lose rows.
    double best = 1e30;
    static const double OVER[2] = {1.08, 1.5};
    for (int k = 0; k < 2; k++) {
        Mem go;
        mem_open(&go);
        RetopoTold one;
        Mesh m = one_go(&go, &f, &all, &ask, OVER[k], &one);
        const double miss = one.tris ? ((double)one.off + (double)one.far * .25) * (1. + .5 * (double)one.odd / (double)(one.inner + 1)) + (one.tris > ask.tris ? (double)f.size : 0.) : 1e29;
        if (miss < best) { best = miss; *told = one; *out = m; MEM_KEEP(&own, &go, MEM_ROOT(*out)); } else mem_close(&go);
    }
    // Many small pieces with a few triangles each draw together into points: that is a mesh of no size, which the asset would lose without a word.
    double had = 0., has = 0.;
    for (size_t i = 0; i < f.tris.n; i++) had += (double)len(cross(sub(AT(f.p, f.tris.p[i].v[1]), AT(f.p, f.tris.p[i].v[0])), sub(AT(f.p, f.tris.p[i].v[2]), AT(f.p, f.tris.p[i].v[0])))) / 2.;
    for (size_t i = 0; told->tris && i < faces_of(out); i++) has += (double)len(face_way(out, i));
    if (!told->tris || !(has > had * 1e-3)) { mem_close(&own); *out = (Mesh){0}; return "nothing is left of it with so few triangles"; }
    MEM_KEEP(mem, &own, MEM_ROOT(*out));
    return NULL;
}

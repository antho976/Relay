// The pieces a thing comes apart into, and the step each goes at. What is hit goes first; a board breaks across, in splinters; a wall along
// rough faces, in lumps; a pane in shards. A break is one body with a rough side, which cuts a piece in two: so the two halves fit.
#include "stages/in.h"

enum { MOST = 110 };                                    // more than these do not fall by themselves

// ---- how a shell lies: its longest way first, its thinnest last
typedef struct { D3 way[3]; double lo[3], hi[3]; } Lie;
static void reach(Lie *l, const V3s *at) {
    for (int k = 0; k < 3; k++) {
        l->lo[k] = INFINITY; l->hi[k] = -INFINITY;
        for (size_t i = 0; i < at->n; i++) { const double x = ddot(wide(at->p[i]), l->way[k]); l->lo[k] = least(l->lo[k], x); l->hi[k] = most(l->hi[k], x); }
    }
}
static double thick(const Lie *l, int k) { return most(l->hi[k] - l->lo[k], 0.); }
static void ordered(Lie *l) {
    for (int turn = 0; turn < 3; turn++) for (int k = 0; k < 2; k++) if (thick(l, k) < thick(l, k + 1)) {
        const Lie was = *l;
        l->way[k] = was.way[k + 1]; l->lo[k] = was.lo[k + 1]; l->hi[k] = was.hi[k + 1];
        l->way[k + 1] = was.way[k]; l->lo[k + 1] = was.lo[k]; l->hi[k + 1] = was.hi[k];
    }
}
static double tri_heavy(const Tri3 *t) { return dlen(dcross(dsub(wide(t->p[1]), wide(t->p[0])), dsub(wide(t->p[2]), wide(t->p[0])))) / 2.; }
static double area_of(const Mesh *m) { double a = 0.; for (size_t f = 0; f < faces_of(m); f++) { const Tri3 t = tri3_at(m, f); a += tri_heavy(&t); } return a; }
static Lie lie_of(const Mesh *m) {
    double a[3][3] = {{0}}, v[3][3] = {{1., 0., 0.}, {0., 1., 0.}, {0., 0., 1.}}, all = 0.;
    D3 mid = d3(0., 0., 0.);
    for (size_t f = 0; f < faces_of(m); f++) { const Tri3 t = tri3_at(m, f); const double w = tri_heavy(&t); mid = dadd(mid, dmul(dadd(dadd(wide(t.p[0]), wide(t.p[1])), wide(t.p[2])), w / 3.)); all += w; }
    if (all > 0.) mid = dmul(mid, 1. / all);
    for (size_t f = 0; f < faces_of(m); f++) {
        const Tri3 t = tri3_at(m, f);
        const double w = tri_heavy(&t);
        for (int k = 0; k < 3; k++) { const D3 q = dsub(wide(t.p[k]), mid); for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) a[i][j] += q.c[i] * q.c[j] * w; }
    }
    // Jacobi's: turned until it lies along its own axes.
    for (int k = 0; k < 24; k++) {
        const int p = k % 3 == 2 ? 1 : 0, q = k % 3 == 0 ? 1 : 2;
        if (!(fabs(a[p][q]) > 1e-300)) continue;
        const double h = (a[q][q] - a[p][p]) / (2. * a[p][q]), t = (h < 0. ? -1. : 1.) / (fabs(h) + sqrt(h * h + 1.)), c = 1. / sqrt(t * t + 1.), s = t * c;
        for (int i = 0; i < 3; i++) { const double x = a[i][p], y = a[i][q]; a[i][p] = c * x - s * y; a[i][q] = s * x + c * y; }
        for (int i = 0; i < 3; i++) { const double x = a[p][i], y = a[q][i]; a[p][i] = c * x - s * y; a[q][i] = s * x + c * y; }
        for (int i = 0; i < 3; i++) { const double x = v[i][p], y = v[i][q]; v[i][p] = c * x - s * y; v[i][q] = s * x + c * y; }
    }
    Lie own = {0}, plain = {.way = {d3(1., 0., 0.), d3(0., 1., 0.), d3(0., 0., 1.)}};
    for (int i = 0; i < 3; i++) own.way[i] = stages_long1(d3(v[0][i], v[1][i], v[2][i]));
    reach(&own, &m->at);
    reach(&plain, &m->at);
    double x = 1., y = 1.;
    for (int k = 0; k < 3; k++) { x *= thick(&own, k) + 1e-6; y *= thick(&plain, k) + 1e-6; }
    Lie *best = y < x * 1.15 ? &plain : &own;
    ordered(best);
    return *best;
}

// ---- the rough side of a break
typedef struct { StagesStuff is; bool courses, laid; uint32_t seed; double cell, course; } Rough;     // laid: the top of a wall that is being built
/// A body past the plane through `at`, `way` into it: wide enough for all that reaches `ra`, `rb` along `a` and `b`, and `deep`.
static Mesh rough_side(Mem *m, StagesDice *d, const Rough *r, D3 at, D3 way, D3 a, D3 b, double ra, double rb, double deep) {
    const double wide_ = most(ra, rb) * 2.;
    size_t na = 9, nb = 9;
    double high = wide_ * 0.05;
    if (r->is == STAGES_WOOD) { na = place(within(ra * 2. / 0.015, 5., 11.)); nb = place(within(rb * 2. / 0.025, 2., 4.)); high = least(within(ra * 1.15, 0.010, 0.14), r->cell * 0.4); }
    else if (r->is == STAGES_PANE) { na = 5; nb = 1; high = r->cell * 0.05; }
    else if (r->is == STAGES_METAL) { na = 12; nb = 2; high = r->cell * 0.07; }
    else { const double fine = r->cell / 5.; na = place(within(ra * 2. / fine, 5., 26.)); nb = place(within(rb * 2. / fine, 3., 26.)); high = r->cell * 0.16; while (na * nb > 70) { na = na * 9 / 10; nb = nb * 9 / 10; } }
    if (r->laid) { na = place(within(ra * 2. / (r->course * 1.4), 6., 40.)); nb = 1; high = r->course; }
    ra *= 1.06; rb *= 1.06; ra += 0.004; rb += 0.004;
    // Wood tears along its grain: a slant, short teeth, and now and then a long splinter; no two as wide.
    Reals row = {0}, col = {0};
    const double slant = stages_both(d) * 0.8;
    double sum = 0.;
    for (size_t i = 0; i <= na; i++) {
        const double x = stages_toss(d), t = stages_toss(d), w = stages_span(d, 0.35, 1.65);
        PUSH(m, col, sum);
        sum += w;
        const double up = t < 0.26 ? 0.45 + 0.75 * x : t < 0.45 ? -0.35 - 0.6 * x : (x - 0.5) * 0.5;
        PUSH(m, row, r->is == STAGES_WOOD ? up + slant * ((double)i / (double)na * 2. - 1.) * 0.6 : (x - 0.5) * 1.6);
    }
    for (size_t i = 0; i <= na; i++) col.p[i] /= AT(col, na);
    V3s pts = {0};
    Tris tris = {0};
    const uint32_t line = (uint32_t)nb + 1, flat = (uint32_t)(na + 1) * line;
    for (size_t i = 0; i <= na; i++) for (size_t k = 0; k <= nb; k++) {
        const double x = -ra + 2. * ra * AT(col, i), y = -rb + 2. * rb * (double)k / (double)nb, big = r->cell * 0.55;
        D3 p = dadd(at, dadd(dmul(a, x), dmul(b, y)));
        double h;
        if (r->is == STAGES_WOOD) h = high * (0.8 * AT(row, i) + 0.25 * both_ways(r->seed, i / 2, k) + 0.10 * both_ways(r->seed + 1, i, k));
        else if (r->is == STAGES_PANE) h = high * solid_noise(dmul(p, 2. / r->cell), r->seed);
        else if (r->is == STAGES_METAL) h = high * (0.7 * AT(row, i) + solid_noise(dmul(p, 2. / r->cell), r->seed));
        else h = high * (solid_noise(dmul(p, 1. / big), r->seed) + 0.45 * solid_noise(dmul(p, 3.1 / big), r->seed + 1)) + within(high * 0.18, 0., 0.02) * both_ways(r->seed, i, k);
        if (r->laid) h = r->course * round(1.6 * solid_noise(dmul(a, ddot(p, a) / (r->course * 9.)), r->seed) + 0.35 * both_ways(r->seed, i / 2, 0));
        // Bricks part along their courses, half a brick to and fro.
        if (r->courses) { const int64_t c = whole(floor(p.c[2] / 0.0775)); h = 0.055 * (double)(int64_t)(stirred((uint64_t)c * 77 + r->seed) % 3) - 0.055 + round(h / 0.11) * 0.11 + 0.006 * both_ways(r->seed, i, k); }
        PUSH(m, pts, stages_thin(dadd(p, dmul(way, h))));
    }
    for (int k = 0; k < 4; k++) PUSH(m, pts, stages_thin(dadd(dadd(at, dadd(dmul(a, k & 1 ? ra : -ra), dmul(b, k & 2 ? rb : -rb))), dmul(way, deep + high * 3.))));
    // `a`, `b` and `way` are right-handed: the rough side looks back, the flat one on.
#define QUAD_(p, q, s, t) do { PUSH(m, tris, ((Tri){{p, q, s}})); PUSH(m, tris, ((Tri){{p, s, t}})); } while (0)
    for (uint32_t i = 0; i < na; i++) for (uint32_t k = 0; k < nb; k++) {
        const uint32_t p = i * line + k, q = p + line;
        QUAD_(p, p + 1, q + 1, q);
    }
    // Its far side is plain, and each of the four between them a fan from either end.
    QUAD_(flat, flat + 1, flat + 3, flat + 2);
#define SIDE_(from, step, n, u, v) do { \
        for (uint32_t i = 0; i < (n); i++) PUSH(m, tris, ((Tri){{(from) + i * (step), (from) + (i + 1) * (step), i < (n) / 2 ? (u) : (v)}})); \
        PUSH(m, tris, ((Tri){{(from) + (n) / 2 * (step), (v), (u)}})); } while (0)
    const uint32_t a_ = (uint32_t)na, b_ = (uint32_t)nb, end = a_ * line;
    SIDE_(0, line, a_, flat, flat + 1);
    SIDE_(end + b_, 0u - line, a_, flat + 3, flat + 2);
    SIDE_(end, 1, b_, flat + 1, flat + 3);
    SIDE_(b_, 0u - 1u, b_, flat + 2, flat);
    return mesh_of_tris(m, pts, tris);
}

// ---- a shell in pieces
/// How a shell was parted: each part is its own two together, or a leaf (`a` UINT32_MAX).
typedef struct { Body body; uint32_t a, b; int stays; } Part;
LIST(Part, Parts);
LIST(Parts, PartsList);
typedef struct { uint32_t shell, node; Body body; bool cut; Mesh mesh; Box3 box; double area; StagesStuff is; uint32_t part, slot; D3 grain; } Leaf;
LIST(Leaf, Leaves);
LIST(Leaves, LeavesList);
typedef struct { const StagesOf *of; const StagesHow *how; Shop *shop; const StagesLot *lot; double cell, size; Mem *m; LeavesList got; PartsList how_; Flags split; } Cutting;

/// Without the hollows a break may shut in it, which nobody sees.
static void filled(Mem *m, Mesh *of) {
    Mem own;
    mem_open(&own);
    const StagesLot lot = stages_shells(&own, of);
    Ids keep = {0}, used = {0};
    for (size_t i = 0; i < lot.all.n; i++) {
        const StagesShell *s = &lot.all.p[i];
        const D3 from = wide(s->lo);
        double v = 0.;
        for (uint32_t k = 0; k < s->n; k++) { const Tri3 t = tri3_at(of, AT(lot.faces, s->from + k)); v += ddot(dsub(wide(t.p[0]), from), dcross(dsub(wide(t.p[1]), from), dsub(wide(t.p[2]), from))); }
        if (v > 0.) for (uint32_t k = 0; k < s->n; k++) PUSH(&own, keep, AT(lot.faces, s->from + k));
    }
    if (keep.n && keep.n < faces_of(of)) {
        SIZED(&own, used, of->at.n);
        FILL(used, UINT32_MAX);
        *of = stages_shell(m, of, keep.p, keep.n, &used);
    }
    mem_close(&own);
}
/// The mesh of a body, as the whole one has it: what a break shows wears the part's own `inner`.
static bool dressed(Mem *m, Shop *shop, Body b, const StagesOf *of, uint32_t part, uint32_t own, D3 along, Mesh *out) {
    if (shop_empty(shop, b) || shop_volume(shop, b) < 1e-10 || shop_mesh(shop, m, b, out)) return false;
    const size_t n = faces_of(out);
    const Floats *inner = f32s(out, "inner");
    const bool other = part < of->inner.n && of->inner.p[part] != UINT32_MAX;
    const uint32_t slot = other ? of->inner.p[part] : own;
    if (!inner) give_up("a body whose faces say not where they come from");
    Ids mat = {0}, who = {0};
    SIZED(m, mat, n);
    SIZED(m, who, n);
    FILL(who, part);
    for (size_t f = 0; f < n; f++) { const float x = inner->p[f]; mat.p[f] = x > 0.5f ? slot : u32_of((double)-x); }
    V2s *uv = v2s(out, "uv");
    // The grain of what is broken runs on: along u, in metres.
    D3 side = fabs(along.c[2]) < 0.9 ? stages_long1(dcross(along, d3(0., 0., 1.))) : d3(0., 1., 0.), over = dcross(along, side);
    // What is the same all through has the colour of its skin there.
    V2 like = {{0.f, 0.f}};
    for (size_t f = 0; f < n && !other; f++) if (!(inner->p[f] > 0.5f)) { like = AT(*uv, f * 3); break; }
    for (size_t f = 0; f < n; f++) {
        if (!(inner->p[f] > 0.5f)) continue;
        if (!other) { for (size_t k = 0; k < 3; k++) AT(*uv, f * 3 + k) = like; continue; }
        const D3 w = wide(face_way(out, f));
        const bool flat = fabs(ddot(w, side)) > fabs(ddot(w, over)), end = fabs(ddot(stages_long1(w), along)) > 0.8;
        for (size_t k = 0; k < 3; k++) {
            const D3 p = wide(corner_at(out, f * 3 + k));
            AT(*uv, f * 3 + k) = end ? (V2){{(float)ddot(p, side), (float)ddot(p, over)}} : (V2){{(float)ddot(p, along), (float)(flat ? ddot(p, over) : ddot(p, side))}};
        }
    }
    set_u32(m, out, "mat", BY_FACE, mat);
    set_u32(m, out, "part", BY_FACE, who);
    filled(m, out);
    return n > 0;
}
static void forgotten(Parts *of) { for (size_t i = 0; i < of->n; i++) of->p[i].stays = 0; }
/// 1: all of it stays; -1: none; 0: too small to count; 2: some.
static int told_of(Parts *of, uint32_t i) {
    Part *p = &AT(*of, i);
    if (p->a == UINT32_MAX) return p->stays;
    const int a = told_of(of, p->a), b = told_of(of, p->b);
    return p->stays = !a || a == b ? b : !b ? a : 2;
}
/// What stays of it as one body: a half that stays whole is as it was before it was parted.
static Body kept_of(Shop *shop, const Parts *of, uint32_t i) {
    const Part *p = &AT(*of, i);
    if (p->stays != 2) return p->body;
    const Part *a = &AT(*of, p->a), *b = &AT(*of, p->b);
    if (a->stays < 1) return kept_of(shop, of, p->b);
    if (b->stays < 1) return kept_of(shop, of, p->a);
    const Body x = kept_of(shop, of, p->a), y = kept_of(shop, of, p->b);
    return shop_mix(shop, x, y, BODY_JOIN);
}
static Body together(Shop *shop, Parts *of, uint32_t from) { (void)told_of(of, from); return kept_of(shop, of, from); }
static size_t cuts_wanted(const Cutting *w, const StagesShell *s, StagesStuff is, const Lie *l, StagesDice *d) {
    const double x = thick(l, 0), y = thick(l, 1);
    (void)s;
    if (is == STAGES_SOFT || is == STAGES_METAL) return 0;
    // What is put up comes in whole boards and panes; only walls grow.
    if (w->how->kind == STAGES_BUILD && is != STAGES_MASS) return 0;
    if (is == STAGES_WOOD && x > y * 1.8) return x > w->size * 0.18 && x > 0.12 ? (stages_toss(d) < 0.88 ? stages_toss(d) < 0.22 && x > w->size * 0.35 ? 2 : 1 : 0) : 0;
    return x > w->cell * 1.35 ? 99 : 0;
}
static void shell_cut(void *of_, size_t from, size_t to) {
    Cutting *w = of_;
    for (size_t i = from; i < to; i++) {
        const StagesShell *s = &AT(w->lot->all, i);
        const Leaf whole_ = {.shell = (uint32_t)i, .is = s->part < w->of->parts.n ? stages_stuff(w->of->parts.p[s->part]) : STAGES_MASS, .box = {s->lo, s->hi}, .part = s->part, .slot = s->slot};
        Leaves out = {0};
        Mem own;
        mem_open(&own);
        StagesDice d = {w->how->seed * 1000003u + i * 7919u + 17u};
        if (AT(w->split, i)) {
            Ids used = {0};
            SIZED(&own, used, w->of->whole->at.n);
            FILL(used, UINT32_MAX);
            Mesh one = stages_shell(&own, w->of->whole, &AT(w->lot->faces, s->from), s->n, &used);
            const Lie lie = lie_of(&one);
            const size_t want = cuts_wanted(w, s, whole_.is, &lie, &d);
            const Ids *mat = u32s(&one, "mat");
            Floats inner = {0};
            for (size_t f = 0; f < s->n; f++) PUSH(&own, inner, mat ? -(float)AT(*mat, f) : 0.f);
            set_f32(&own, &one, "inner", BY_FACE, inner);
            const bool board = want < 99, brick = s->part < w->of->parts.n && strcasestr(w->of->parts.p[s->part], "brick");
            Body all;
            Parts look = {0};
            Ids turns = {0};
            if (want && !shop_body(w->shop, &one, false, "a shell", &all)) { PUSH(w->m, look, ((Part){all, UINT32_MAX, UINT32_MAX, 0})); PUSH(&own, turns, 0); }
            for (size_t at = 0; at < look.n; at++) {
                const Body b = look.p[at].body;
                const uint32_t depth = AT(turns, at);
                const V3s pts = shop_points(w->shop, &own, b);
                Lie l = lie;
                reach(&l, &pts);
                if (!board) ordered(&l);
                const bool building = w->how->kind == STAGES_BUILD && !board;
                // A wall grows from the ground: it is parted level first.
                if (building) for (int k = 1; k < 3; k++) if (fabs(l.way[k].c[2]) > 0.9 && thick(&l, k) > w->cell * 0.8) { const Lie was = l; l.way[0] = was.way[k]; l.lo[0] = was.lo[k]; l.hi[0] = was.hi[k]; l.way[k] = was.way[0]; l.lo[k] = was.lo[0]; l.hi[k] = was.hi[0]; }
                const double x = thick(&l, 0);
                const bool done = !pts.n || (board ? depth >= want || x < 0.1 : x < w->cell * (building && fabs(l.way[0].c[2]) > 0.9 ? 0.8 : 1.35) || depth > 9);
                if (done) { PUSH(w->m, out, ((Leaf){.shell = (uint32_t)i, .node = (uint32_t)at, .body = b, .cut = true, .is = whole_.is, .part = s->part, .slot = s->slot, .grain = lie.way[0]})); continue; }
                const double t = stages_span(&d, board ? 0.28 : 0.36, board ? 0.72 : 0.64);
                D3 way = l.way[0];
                if (!board) {
                    // A slab stays a slab: its breaks go through it, not along it.
                    const double lean = building ? 0. : whole_.is == STAGES_PANE ? 0.55 : brick ? 0.05 : 0.30, p = stages_both(&d), q = stages_both(&d);
                    way = stages_long1(dadd(way, dadd(dmul(l.way[1], p * lean), dmul(l.way[2], q * lean * within(thick(&l, 2) / w->cell, 0.15, 1.)))));
                }
                D3 a = stages_long1(dsub(l.way[1], dmul(way, ddot(way, l.way[1])))), c = dcross(way, a), mid = d3(0., 0., 0.);
                for (int k = 0; k < 3; k++) mid = dadd(mid, dmul(l.way[k], k ? (l.lo[k] + l.hi[k]) / 2. : l.lo[0] + x * t));
                const Rough r = {whole_.is, brick && fabs(way.c[2]) < 0.5, building && fabs(way.c[2]) > 0.9, (uint32_t)(d.s >> 32), least(w->cell, most(x, 0.02)), brick ? 0.0775 : least(0.2, w->cell * 0.3)};
                double ra = 0., rb = 0., deep = 0.;
                for (size_t k = 0; k < pts.n; k++) { const D3 q = dsub(wide(pts.p[k]), mid); ra = most(ra, fabs(ddot(q, a))); rb = most(rb, fabs(ddot(q, c))); deep = most(deep, ddot(q, way)); }
                const Mesh tool = rough_side(&own, &d, &r, mid, way, a, c, ra, rb, deep);
                Body by;
                if (shop_body(w->shop, &tool, true, "a break", &by)) { PUSH(w->m, out, ((Leaf){.shell = (uint32_t)i, .node = (uint32_t)at, .body = b, .cut = true, .is = whole_.is, .part = s->part, .slot = s->slot, .grain = lie.way[0]})); continue; }
                const Body two[2] = {shop_mix(w->shop, b, by, BODY_CUT), shop_mix(w->shop, b, by, BODY_KEEP)};
                const uint32_t to_ = (uint32_t)look.n;
                look.p[at].a = to_; look.p[at].b = to_ + 1;
                for (int k = 0; k < 2; k++) { PUSH(w->m, look, ((Part){two[k], UINT32_MAX, UINT32_MAX, 0})); PUSH(&own, turns, depth + 1); }
            }
            AT(w->how_, i) = look;
            // The leaves of one break only: what is one piece still is the shell itself.
            if (out.n < 2) out.n = 0;
            size_t kept = 0;
            for (size_t k = 0; k < out.n; k++) {
                Leaf *l = &out.p[k];
                Box3 box;
                if (!dressed(w->m, w->shop, l->body, w->of, l->part, l->slot, lie.way[0], &l->mesh) || !mesh_box(&l->mesh, &box)) continue;
                l->box = box;
                l->area = area_of(&l->mesh);
                out.p[kept++] = *l;
            }
            out.n = kept;
        }
        if (!out.n) {
            Leaf l = whole_;
            for (size_t f = 0; f < s->n; f++) { const Tri3 t = tri3_at(w->of->whole, AT(w->lot->faces, s->from + f)); l.area += tri_heavy(&t); }
            PUSH(w->m, out, l);
        }
        mem_close(&own);
        AT(w->got, i) = out;
    }
}

// ---- what goes with what
static float gap(const Box3 *a, const Box3 *b) {
    V3 d = v3(0.f, 0.f, 0.f);
    for (int k = 0; k < 3; k++) d.c[k] = mostf(mostf(a->lo.c[k] - b->hi.c[k], b->lo.c[k] - a->hi.c[k]), 0.f);
    return len(d);
}
static V3 middle(const Box3 *b) { return lerp(b->lo, b->hi, 0.5f); }
static float large(const Box3 *b) { return len(sub(b->hi, b->lo)); }
static Box3 round_both(const Box3 *a, const Box3 *b) { return (Box3){lower(a->lo, b->lo), upper(a->hi, b->hi)}; }
static bool other_name(const StagesOf *of, uint32_t a, uint32_t b) { return a != b && a < of->parts.n && b < of->parts.n && strcmp(of->parts.p[a], of->parts.p[b]); }
/// Each leaf's unit: a nail goes with its board, and of a thousand tiles those that lie together.
static Ids units_of(Mem *m, const StagesOf *of, const Leaves *l, double size, bool apart, size_t *many) {
    Ids own = {0}, order = {0}, seeds = {0};
    Keyeds by = {0}, spare = {0};
    SIZED(m, own, l->n);
    FILL(own, UINT32_MAX);
    for (uint32_t i = 0; i < l->n; i++) PUSH(m, by, ((Keyed){~(uint64_t)rank((float)l->p[i].area) & 0x7fffffffu, i}));
    sort_keyed(m, &by, &spare, 1);
    for (size_t i = 0; i < by.n; i++) PUSH(m, order, by.p[i].v);
    // Large ones by themselves; more are chosen far from those there are.
    for (size_t i = 0; i < order.n && seeds.n < MOST * 2 / 3; i++) if (large(&l->p[order.p[i]].box) > (float)size * 0.13f) PUSH(m, seeds, order.p[i]);
    // What is of small things alone, as a roof of slates, has its own units too when it is put up: six, far from one another.
    for (size_t i = 0; apart && i < order.n; i++) {
        const uint32_t part = l->p[order.p[i]].part;
        bool had = false;
        for (size_t k = 0; k < seeds.n && !had; k++) had = !other_name(of, l->p[seeds.p[k]].part, part);
        if (had || seeds.n + 6 >= MOST) continue;
        const size_t first = seeds.n;
        PUSH(m, seeds, order.p[i]);
        while (seeds.n < first + 6) {
            uint32_t best = UINT32_MAX;
            float most_ = 0.f;
            for (uint32_t q = 0; q < l->n; q++) {
                if (other_name(of, l->p[q].part, part)) continue;
                float near = INFINITY;
                for (size_t k = first; k < seeds.n; k++) near = leastf(near, len(sub(middle(&l->p[q].box), middle(&l->p[seeds.p[k]].box))));
                if (near > most_) { most_ = near; best = q; }
            }
            if (best == UINT32_MAX || most_ < (float)size * 0.05f) break;
            PUSH(m, seeds, best);
        }
    }
    size_t left = 0;
    for (size_t i = seeds.n; i < order.n; i++) left += large(&l->p[order.p[i]].box) > (float)size * 0.07f;
    Floats far = {0};
    SIZED(m, far, l->n);
    FILL(far, INFINITY);
    for (size_t s = 0; s < MOST && (s < seeds.n || left); s++) {
        if (s == seeds.n) {
            uint32_t best = UINT32_MAX;
            for (uint32_t i = 0; i < l->n; i++) if (large(&l->p[i].box) > (float)size * 0.07f && far.p[i] > 0.f && (best == UINT32_MAX || far.p[i] > far.p[best])) best = i;
            if (best == UINT32_MAX) break;
            PUSH(m, seeds, best);
        }
        const Leaf *a = &AT(*l, seeds.p[s]);
        for (size_t i = 0; i < l->n; i++) {
            const Leaf *b = &l->p[i];
            const bool nail = large(&b->box) <= (float)size * 0.07f;
            float d = gap(&a->box, &b->box) + 0.25f * len(sub(middle(&a->box), middle(&b->box))) + ((a->is == b->is && !(apart && other_name(of, a->part, b->part))) || (nail && !apart) ? 0.f : (float)size * (apart ? 1.f : 0.25f));
            // Pieces of one shell are no one's but their own while there is room.
            if (a->shell == b->shell && i != seeds.p[s]) d += (float)size * 0.05f;
            if (i == seeds.p[s]) d = 0.f;
            if (d < far.p[i]) { far.p[i] = d; own.p[i] = (uint32_t)s; }
        }
    }
    if (!seeds.n) { FILL(own, 0); seeds.n = l->n ? 1 : 0; }
    *many = seeds.n;
    return own;
}

// ---- when each goes
typedef struct { Box3 box; double area, at; uint32_t when; StagesStuff is; double heft; uint32_t part; } Unit;
LIST(Unit, Units);
/// What is put up after what: walls that carry, the frame, what fills it, the roof and what is let into it.
static double rank_built(const StagesOf *of, const Unit *u) {
    static const struct { const char *in; double at; } LATER[] = {{"plaster", 1.6}, {"render", 1.6}, {"clay", 2.6}, {"slate", 2.6}, {"tile", 2.6}, {"thatch", 2.6}, {"shingle", 2.6}, {"roof", 2.4}, {"door", 2.2}, {"shutter", 2.2}, {"window", 2.2}, {"frame", 0.8}, {"beam", 0.6}};
    const char *name = u->part < of->parts.n ? of->parts.p[u->part] : "";
    for (size_t i = 0; i < sizeof LATER / sizeof *LATER; i++) if (strcasestr(name, LATER[i].in)) return LATER[i].at;
    return u->is == STAGES_MASS ? 0. : u->is == STAGES_WOOD ? 0.8 : u->is == STAGES_METAL ? 1.2 : 2.4;
}
/// How much of it is gone (of what is built: there) after each step.
static double share_at(const StagesHow *how, uint32_t step) {
    if (how->kind == STAGES_BUILD) return (double)step / (double)(how->steps + 1);
    static const double BY[2][3] = {{0.07, 0.36, 0.76}, {0.10, 0.52, 0.52}};
    const double *GONE = BY[how->kind == STAGES_FIRE];
    const double t = how->steps > 1 ? (double)(step - 1) / (double)(how->steps - 1) * 2. : 2., k = floor(least(t, 1.));
    return within((GONE[place(k)] + (GONE[place(k) + 1] - GONE[place(k)]) * (t - k)) * how->much, 0., 0.96);
}
static void whens(Mem *m, const StagesOf *of, const StagesHow *how, Units *u, const Box3 *all, StagesDice *d) {
    const V3 wide_ = sub(all->hi, all->lo);
    const double size = (double)len(wide_);
    double sum = 0.;
    for (size_t i = 0; i < u->n; i++) {
        Unit *x = &u->p[i];
        const D3 c = wide(middle(&x->box));
        const double up = (c.c[2] - (double)all->lo.c[2]) / most((double)wide_.c[2], 1e-6), rough = stages_both(d);
        sum += x->area;
        if (how->kind == STAGES_BUILD) x->at = rank_built(of, x) * 0.5 + ((double)x->box.lo.c[2] - (double)all->lo.c[2]) / most((double)wide_.c[2], 1e-6) + rough * 0.03;
        else x->at = dlen(dsub(c, how->at)) / size - 0.42 * up + rough * 0.12 + ((double)(x->box.lo.c[2] - all->lo.c[2]) < 0.03 * size && x->area > 0. ? 0.10 : 0.);
        x->when = STAGES_STAYS;
    }
    Keyeds by = {0}, spare = {0};
    for (uint32_t i = 0; i < u->n; i++) PUSH(m, by, ((Keyed){(uint64_t)((int64_t)rank((float)u->p[i].at) + INT32_MAX + 1), i}));
    sort_keyed(m, &by, &spare, 1);
    double gone = 0.;
    size_t k = 0;
    for (uint32_t s = 1; s <= how->steps; s++) {
        const double to = share_at(how, s) * sum;
        size_t one = 0;
        for (; k < by.n && (gone + u->p[by.p[k].v].area * 0.5 <= to || (!one && k + 1 < by.n)); k++, one++) { u->p[by.p[k].v].when = s; gone += u->p[by.p[k].v].area; }
    }
}
/// What would hang in the air falls with what held it (of what is built: comes after it). What hung free in the whole one does so still.
static void hold(Mem *m, const StagesHow *how, Units *u, const Box3 *all) {
    const float near = (float)most((double)len(sub(all->hi, all->lo)) * 0.006, 0.002);
    LIST(Box3, Boxes);
    Boxes box = {0};
    Flags there = {0};
    for (size_t i = 0; i < u->n; i++) { PUSH(m, box, u->p[i].box); PUSH(m, there, 1); }
    const Flags was = stages_held(m, box.p, box.n, &there, all->lo.c[2], near);
    const bool built = how->kind == STAGES_BUILD;
    for (uint32_t k = 1; k <= how->steps; k++) {
        const uint32_t s = k;
        for (size_t i = 0; i < u->n; i++) there.p[i] = built ? u->p[i].when <= s : u->p[i].when > s;
        const Flags is = stages_held(m, box.p, box.n, &there, all->lo.c[2], near);
        for (size_t i = 0; i < u->n; i++) if (there.p[i] && !is.p[i] && was.p[i]) u->p[i].when = built ? s + 1 : s;
    }
    if (built) for (size_t i = 0; i < u->n; i++) if (u->p[i].when > how->steps) u->p[i].when = how->steps + 1;
}

/// What opens is one piece; what is in it goes by its own pieces, the upper half first. Neither is cut.
static StagesWhy as_told(Mem *m, const StagesOf *of, const StagesHow *how, StagesBits *out) {
    Mem own;
    mem_open(&own);
    const StagesLot lot = stages_shells(&own, of->whole);
    Ids used = {0}, moves = {0};
    Keyeds by = {0}, spare = {0};
    Mesh rest = {0};
    SIZED(&own, used, of->whole->at.n);
    FILL(used, UINT32_MAX);
    for (uint32_t i = 0; i < lot.all.n; i++) {
        const StagesShell *s = &lot.all.p[i];
        if (s->part < of->what.n && of->what.p[s->part]) { PUSH(&own, moves, i); PUSH(&own, by, ((Keyed){(uint64_t)((int64_t)rank(s->lo.c[2] + s->hi.c[2]) + INT32_MAX + 1), i})); continue; }
        Mesh one = stages_shell(&own, of->whole, &AT(lot.faces, s->from), s->n, &used);
        stages_bare(m, &one);
        mesh_add(m, &rest, &one);
    }
    StagesWhy why = moves.n ? NULL : "nothing of what stages() `what` names is there";
    const bool fill = how->kind == STAGES_FILL;
    out->still[0] = mesh_copy(m, &rest);
    for (uint32_t s = 1; s <= how->steps; s++) out->still[s] = mesh_copy(m, &rest);
    sort_keyed(&own, &by, &spare, 1);
    Mesh all = {0};
    // Many of them: the lower half stays. One lot: it goes down in the shape its top has, and ends where it ended.
    for (size_t k = 0; k < by.n; k++) {
        const StagesShell *s = &lot.all.p[by.p[k].v];
        Mesh one = stages_shell(&own, of->whole, &AT(lot.faces, s->from), s->n, &used);
        stages_bare(&own, &one);
        if (!fill || k < by.n / 2) mesh_add(&own, &all, &one);
    }
    if (fill && moves.n < 6 && !why) {
        all = (Mesh){0};
        Shop *shop = shop_open(&own, of->threads);
        for (size_t k = 0; k < by.n; k++) {
            const StagesShell *s = &lot.all.p[by.p[k].v];
            Mesh one = stages_shell(&own, of->whole, &AT(lot.faces, s->from), s->n, &used), low, half;
            const Ids *mat = u32s(&one, "mat");
            Floats inner = {0};
            for (size_t f = 0; f < s->n; f++) PUSH(&own, inner, mat ? -(float)AT(*mat, f) : 0.f);
            set_f32(&own, &one, "inner", BY_FACE, inner);
            low = mesh_copy(&own, &one);
            const Xf down = xf_move(d3(0., 0., -0.5 * (double)(s->hi.c[2] - s->lo.c[2])));
            mesh_move(&own, &low, &down);
            Body a, b;
            if (shop_body(shop, &one, false, "what is in it", &a) || shop_body(shop, &low, false, "what is in it", &b)) { why = "stages(\"fill\"): what is in it is not closed, so it cannot be made less"; break; }
            const StagesOf plain = {.inner = {0}};
            if (dressed(&own, shop, shop_mix(shop, a, b, BODY_KEEP), &plain, s->part, s->slot, d3(1., 0., 0.), &half)) { stages_bare(&own, &half); mesh_add(&own, &all, &half); }
        }
        shop_close(shop);
    }
    Box3 box;
    if (!why && fill && how->steps) mesh_add(m, &out->still[1], &all);
    if (!why && !fill && mesh_box(&all, &box)) PUSH(m, out->all, ((StagesBit){.mesh = mesh_copy(m, &all), .lo = box.lo, .hi = box.hi, .when = 1, .is = STAGES_WOOD}));
    mem_close(&own);
    return why;
}
StagesWhy stages_bits(Mem *m, const StagesOf *of, const StagesHow *how, StagesBits *out) {
    Box3 all;
    if (!faces_of(of->whole) || !mesh_box(of->whole, &all)) return "stages of what has no faces";
    *out = (StagesBits){.lo = all.lo, .hi = all.hi, .size = (double)len(sub(all.hi, all.lo))};
    if (how->kind == STAGES_OPEN || how->kind == STAGES_FILL) return as_told(m, of, how, out);
    if (how->kind == STAGES_SEASON || how->kind == STAGES_AGE) {
        Mesh *one = &SPOT(out->still, how->step);
        *one = mesh_copy(m, of->whole);
        stages_bare(m, one);
        stages_lying(m, of, how, out, one);
        return NULL;
    }
    Mem own;
    mem_open(&own);
    const StagesLot lot = stages_shells(&own, of->whole);
    const double size = (double)len(sub(all.hi, all.lo));
    Cutting w = {.of = of, .how = how, .lot = &lot, .m = &own, .size = size};
    StagesDice d = {how->seed * 6364136223846793005u + 99u};
    // So large that all that is cut comes to some thirty pieces.
    double lo = size / 40., hi = size;
    for (int k = 0; k < 24; k++) {
        const double c = sqrt(lo * hi);
        double n = 0.;
        for (size_t i = 0; i < lot.all.n; i++) {
            const StagesShell *s = &lot.all.p[i];
            const V3 e = sub(s->hi, s->lo);
            const double x = (double)e.c[0], y = (double)e.c[1], z = (double)e.c[2], big = most(x, most(y, z));
            if (big > c * 1.35 && !(s->part < of->parts.n && stages_stuff(of->parts.p[s->part]) == STAGES_WOOD && big > (x + y + z - big - least(x, least(y, z))) * 1.8)) n += most(x / c, 1.) * most(y / c, 1.) * most(z / c, 1.);
        }
        if (n > 62.) lo = c; else hi = c;
    }
    w.cell = within(hi, size * 0.08, size * 0.17);
    SIZED(&own, w.split, lot.all.n);
    SIZED(&own, w.got, lot.all.n);
    memset(w.got.p, 0, w.got.n * sizeof *w.got.p);
    SIZED(&own, w.how_, lot.all.n);
    memset(w.how_.p, 0, w.how_.n * sizeof *w.how_.p);
    size_t splits = 0;
    Keyeds by = {0}, spare = {0};
    for (uint32_t i = 0; i < lot.all.n; i++) PUSH(&own, by, ((Keyed){~(uint64_t)rank(len(sub(lot.all.p[i].hi, lot.all.p[i].lo))) & 0x7fffffffu, i}));
    sort_keyed(&own, &by, &spare, 1);
    FILL(w.split, 0);
    for (size_t k = 0; k < by.n && splits < 60; k++) { const StagesShell *s = &lot.all.p[by.p[k].v]; if (s->n >= 4 && len(sub(s->hi, s->lo)) > (float)size * 0.12f) { w.split.p[by.p[k].v] = 1; splits++; } }
    w.shop = shop_open(&own, of->threads);
    // All that is cut is asked of the shop, from any thread; the rest is only looked at.
    share(lot.all.n, 1, of->threads, shell_cut, &w);
    Leaves leaves = {0};
    for (size_t i = 0; i < w.got.n; i++) for (size_t k = 0; k < w.got.p[i].n; k++) PUSH(&own, leaves, w.got.p[i].p[k]);
    size_t many = 0;
    const Ids whose = units_of(&own, of, &leaves, size, how->kind == STAGES_BUILD, &many);
    Units units = {0};
    for (size_t i = 0; i < many; i++) PUSH(&own, units, ((Unit){.area = 0.}));
    for (size_t i = 0; i < leaves.n; i++) {
        Unit *u = &AT(units, whose.p[i]);
        const Leaf *l = &leaves.p[i];
        if (u->area > 0.) u->box = round_both(&u->box, &l->box); else u->box = l->box;
        if (l->area > u->heft) { u->heft = l->area; u->is = l->is; u->part = l->part; }
        u->area += most(l->area, 1e-12);
    }
    whens(&own, of, how, &units, &all, &d);
    hold(&own, how, &units, &all);
    Ids used = {0};
    SIZED(&own, used, of->whole->at.n);
    FILL(used, UINT32_MAX);
    *out = (StagesBits){.lo = all.lo, .hi = all.hi, .size = size};
    for (size_t i = 0; i < units.n; i++) PUSH(m, out->all, ((StagesBit){.when = units.p[i].when, .is = units.p[i].is, .lo = units.p[i].box.lo, .hi = units.p[i].box.hi}));
    // Those pieces of a shell that go together are one, without the break between them; all of them are the shell it was.
    for (size_t i = 0; i < leaves.n; i++) {
        size_t from = i, to = i, same = 0;
        while (from && leaves.p[from - 1].shell == leaves.p[i].shell) from--;
        while (to < leaves.n && leaves.p[to].shell == leaves.p[i].shell) to++;
        bool first = true;
        for (size_t k = from; k < to; k++) if (whose.p[k] == whose.p[i]) { same++; first &= k >= i; }
        if (!first) continue;
        const Leaf *l = &leaves.p[i];
        Mesh one = {0};
        if (same == to - from) one = stages_shell(m, of->whole, &AT(lot.faces, lot.all.p[l->shell].from), lot.all.p[l->shell].n, &used);
        else if (same == 1) one = mesh_copy(m, &l->mesh);
        else {
            Parts *by_ = &AT(w.how_, l->shell);
            forgotten(by_);
            for (size_t k = from; k < to; k++) AT(*by_, leaves.p[k].node).stays = whose.p[k] == whose.p[i] ? 1 : -1;
            const Body b = together(w.shop, by_, 0);
            if (!dressed(m, w.shop, b, of, l->part, l->slot, l->grain, &one)) one = (Mesh){0};
        }
        if (!faces_of(&one)) continue;
        stages_bare(m, &one);
        mesh_add(m, &AT(out->all, whose.p[i]).mesh, &one);
    }
    // What goes next has come loose already, and is seen by itself.
    const bool built = how->kind == STAGES_BUILD, loose = how->kind == STAGES_DAMAGE && how->steps > 1;
    for (uint32_t s = 0; s <= how->steps; s++) {
        const uint32_t over = loose && s && s < how->steps ? s + 1 : s;
        Mesh *still = &out->still[s];
        *still = (Mesh){0};
        for (size_t i = 0; i < leaves.n;) {
            size_t to = i, stay = 0;
            const bool bends = loose && units.p[whose.p[i]].is == STAGES_METAL;
            for (; to < leaves.n && leaves.p[to].shell == leaves.p[i].shell; to++) { const uint32_t at = units.p[whose.p[to]].when; stay += built ? at <= s : at > (bends ? s : over); }
            Mesh one = {0};
            const StagesShell *sh = &lot.all.p[leaves.p[i].shell];
            if (stay == to - i) one = stages_shell(m, of->whole, &AT(lot.faces, sh->from), sh->n, &used);
            else if (stay) {
                Parts *by_ = &AT(w.how_, leaves.p[i].shell);
                forgotten(by_);
                for (size_t k = i; k < to; k++) { const uint32_t at = units.p[whose.p[k]].when; AT(*by_, leaves.p[k].node).stays = (built ? at <= s : at > over) ? 1 : -1; }
                const Body b = together(w.shop, by_, 0);
                if (!dressed(m, w.shop, b, of, leaves.p[i].part, leaves.p[i].slot, leaves.p[i].grain, &one)) one = (Mesh){0};
            }
            if (faces_of(&one)) { stages_bare(m, &one); mesh_add(m, bends ? &out->metal[s] : still, &one); }
            i = to;
        }
        if (faces_of(&out->metal[s])) out->metal[s] = stages_bent(m, &out->metal[s], how, s, &out->lo, &out->hi);
    }
    // What comes off is bent as it was by the blow that took it.
    for (size_t i = 0; loose && i < out->all.n; i++) { StagesBit *b = &out->all.p[i]; Box3 box; if (b->is != STAGES_METAL || b->when > how->steps || !faces_of(&b->mesh)) continue; b->mesh = stages_bent(m, &b->mesh, how, b->when, &out->lo, &out->hi); if (mesh_box(&b->mesh, &box)) { b->lo = box.lo; b->hi = box.hi; } }
    shop_close(w.shop);
    mem_close(&own);
    return NULL;
}

// See torn.h.
#include "crack/torn.h"
#include "crack/in.h"
#include "crack/weigh.h"
#include "solid/in.h"
#include "base/sort.h"

/// A number as a key: smaller ones first.
static uint64_t dkey(double x) { uint64_t b; memcpy(&b, &x, 8); return b >> 63 ? ~b : b | 1ull << 63; }
double torn_lumps(uint64_t seed, double x, double y, double size) { return solid_noise(d3(x / size, y / size, 0.37), seed); }

// ---- the flat, and where the break runs
TornFlat torn_flat(const Mesh *all, bool level) {
    // Through it is the way it is thinnest; of a wall that is level.
    D3 best = d3(0., 1., 0.); double least_ = INFINITY; TornFlat f; const size_t step = 1 + all->at.n / 20000;
    for (int k = 0; k < (level ? 180 : 900); k++) {
        // The ways it is likely to be first: only what is clearly thinner takes their place.
        const double a = level ? k * TAU_ / 360. : k * 2.399963229728653, z = level ? 0. : 1. - (k - 2.5) / 897.5, r = sqrt(most(1. - z * z, 0.)); double lo = INFINITY, hi = -INFINITY;
        const D3 way = level ? d3(-sin(a), cos(a), 0.) : k == 0 ? d3(0., 0., 1.) : k == 1 ? d3(0., 1., 0.) : k == 2 ? d3(1., 0., 0.) : d3(cos(a) * r, sin(a) * r, z);
        for (size_t i = 0; i < all->at.n; i += step) { const double x = ddot(wide(all->at.p[i]), way); lo = least(lo, x); hi = most(hi, x); }
        if (hi - lo < least_ * 0.98) { least_ = hi - lo; best = way; }
    }
    {
        // As it truly lies: the mean of the faces that look nearly so.
        D3 sum = d3(0., 0., 0.);
        for (size_t t = 0; t < faces_of(all); t++) { const D3 n = wide(face_way(all, t)); const double x = ddot(n, best), l = dlen(n); if (fabs(x) > 0.985 * l) sum = dadd(sum, dmul(n, x < 0. ? -1. : 1.)); }
        if (level) sum.c[2] = 0.;
        if (dlen(sum) > 1e-20) best = dmul(sum, 1. / dlen(sum));
    }
    f.w = best;
    f.v = fabs(best.c[2]) < 0.7 ? stages_long1(dsub(d3(0., 0., 1.), dmul(best, best.c[2]))) : stages_long1(dsub(d3(0., 1., 0.), dmul(best, best.c[1])));
    f.u = dcross(f.v, f.w);
    D3 lo = d3(INFINITY, INFINITY, INFINITY), hi = d3(-INFINITY, -INFINITY, -INFINITY); const D3 ax[3] = {f.u, f.v, f.w};
    for (size_t i = 0; i < all->at.n; i++) for (int k = 0; k < 3; k++) { const double x = ddot(wide(all->at.p[i]), ax[k]); lo.c[k] = least(lo.c[k], x); hi.c[k] = most(hi.c[k], x); }
    f.lu = hi.c[0] - lo.c[0]; f.lv = hi.c[1] - lo.c[1]; f.lw = hi.c[2] - lo.c[2];
    f.at = dadd(dadd(dmul(f.u, lo.c[0]), dmul(f.v, lo.c[1])), dmul(f.w, lo.c[2]));
    return f;
}
static D2 on_flat(const TornFlat *f, D3 p) { const D3 q = dsub(p, f->at); return (D2){{ddot(q, f->u), ddot(q, f->v)}}; }
static Shard shard(StagesDice *d, D2 at, double r, int n, bool out) {
    Shard s = {.at = at, .n = n, .out = out}; const double from = stages_span(d, 0., TAU_);
    for (int k = 0; k < n; k++) { const double off = stages_both(d), a = from + (k + off * 0.45) / n * TAU_, far = stages_span(d, 0.5, 1.05); s.way[k] = (D2){{cos(a), sin(a)}}; s.far[k] = r * far; }
    return s;
}
static double off_shard(const Shard *s, double u, double v) { double x = -INFINITY; for (int k = 0; k < s->n; k++) x = most(x, s->way[k].c[0] * (u - s->at.c[0]) + s->way[k].c[1] * (v - s->at.c[1]) - s->far[k]); return x; }
/// How far from the line, on its one side over 0.
static double off_line(const D2s *l, double u, double v) {
    double best = INFINITY, sign = 1.;
    for (size_t i = 0; i + 1 < l->n; i++) {
        const D2 a = l->p[i], b = l->p[i + 1]; const double x = b.c[0] - a.c[0], y = b.c[1] - a.c[1], ll = x * x + y * y, pu = u - a.c[0], pv = v - a.c[1]; double t = ll > 0. ? (pu * x + pv * y) / ll : 0.;
        // Its two ends run on.
        t = within(t, i ? 0. : -1e6, i + 2 < l->n ? 1. : 1e6);
        const double du = pu - x * t, dv = pv - y * t, d = hypot(du, dv), side = x * pv - y * pu;
        // At a corner the piece that is more to the side says which.
        if (d < best - 1e-9 || (d < best + 1e-9 && fabs(side) / sqrt(most(ll, 1e-30)) > fabs(best) * 0.7)) { best = least(best, d); sign = side < 0. ? -1. : 1.; }
    }
    return best * sign;
}
TornEdge torn_edge(Mem *m, const TornFlat *f, const Torn_ *how) {
    TornEdge e = {.bite = how->bite, .seed = stirred(how->seed ^ 0x51ED270B9F1E3C77u), .side = 1.}; StagesDice d = {e.seed};
    for (size_t i = 0; i < how->along.n; i++) { const D2 p = on_flat(f, how->along.p[i]); if (!e.line.n || hypot(p.c[0] - e.line.p[e.line.n - 1].c[0], p.c[1] - e.line.p[e.line.n - 1].c[1]) > 1e-6) PUSH(m, e.line, p); }
    if (e.line.n > 1) {
        double sum = 0.;
        for (int i = 0; i < 40; i++) for (int k = 0; k < 40; k++) sum += off_line(&e.line, (i + .5) / 40. * f->lu, (k + .5) / 40. * f->lv) > 0. ? 1. : -1.;
        if (how->keeps) { const D2 k = on_flat(f, how->keep); sum = off_line(&e.line, k.c[0], k.c[1]); }
        e.side = sum < 0. ? -1. : 1.;
        // Bites out of what stands and lumps left past the line, few large ones and more small.
        for (size_t i = 0; i + 1 < e.line.n; i++) {
            const D2 a = e.line.p[i], b = e.line.p[i + 1]; const double l = hypot(b.c[0] - a.c[0], b.c[1] - a.c[1]), nu = -(b.c[1] - a.c[1]) / l * e.side, nv = (b.c[0] - a.c[0]) / l * e.side;
            const double toss = stages_toss(&d); const size_t n = place(within(l / (how->bite * 0.62) + toss, 1., 400.));
            for (size_t k = 0; k < n; k++) {
                const double t = stages_toss(&d), x = stages_toss(&d), r = how->bite * (0.22 + 0.85 * x * x), off = stages_span(&d, -0.35, 0.6), which = stages_toss(&d); const bool out = which < 0.42;
                const double way = (out ? -off : off) * r; const int sides = 4 + (int)(stages_toss(&d) * 3.);
                PUSH(m, e.bites, shard(&d, (D2){{a.c[0] + (b.c[0] - a.c[0]) * t + nu * way, a.c[1] + (b.c[1] - a.c[1]) * t + nv * way}}, out ? r * 0.8 : r, sides, out));
            }
        }
    }
    for (size_t i = 0; i < how->at.n; i++) {
        const D2 c = on_flat(f, how->at.p[i]);
        PUSH(m, e.holes, shard(&d, c, how->bite * 0.95, 7, false));
        for (int k = 0; k < 7; k++) { const double off = stages_both(&d), a = (k + off * 0.5) / 7. * TAU_, r = how->bite * stages_span(&d, 0.2, 0.5), far = how->bite * stages_span(&d, 0.65, 0.95); const int sides = 4 + (int)(stages_toss(&d) * 3.); PUSH(m, e.bites, shard(&d, (D2){{c.c[0] + cos(a) * far, c.c[1] + sin(a) * far}}, r, sides, k % 3 == 2)); }
    }
    e.none = e.line.n < 2 && !e.holes.n;
    return e;
}
double torn_from(const TornEdge *e, double u, double v) {
    double d = e->line.n > 1 ? off_line(&e->line, u, v) * e->side : 1e3;
    if (e->none) return 1e3;
    for (size_t i = 0; i < e->holes.n; i++) d = least(d, off_shard(&e->holes.p[i], u, v));
    for (size_t i = 0; i < e->bites.n; i++) { const double x = off_shard(&e->bites.p[i], u, v); d = e->bites.p[i].out ? most(d, -x) : least(d, x); }
    return d + 0.1 * e->bite * torn_lumps(e->seed + 3, u, v, e->bite * 0.4);
}

// ---- bodies whose materials are kept
Why torn_body(Shop *s, Mem *m, const Mesh *of, Body *out) {
    Mesh part = mesh_copy(m, of); const Ids *mat = u32s(&part, "mat"); Floats inner = {0};
    for (size_t f = 0; f < faces_of(&part); f++) PUSH(m, inner, mat ? -(float)AT(*mat, f) : 0.f);
    set_f32(m, &part, "inner", BY_FACE, inner);
    return shop_body(s, &part, false, "the mesh", out);
}
bool torn_mesh(Shop *s, Mem *m, Body b, uint32_t slot, Mesh *out) {
    if (shop_empty(s, b) || shop_mesh(s, m, b, out)) return false;
    solid_unslivered(m, out, 1);
    if (!faces_of(out)) return false;
    solid_piece_said(m, out, 0, 0.f, slot);
    return true;
}

Body torn_joined(Shop *s, const Body *of, size_t n) {
    if (n < 3) return shop_mix_all(s, of, n, BODY_JOIN);
    const Body a = torn_joined(s, of, n / 2), b = torn_joined(s, of + n / 2, n - n / 2), o = shop_mix(s, a, b, BODY_JOIN);
    if (n > 3) shop_drop(s, a);
    shop_drop(s, b);
    return o;
}
typedef struct { Shop *s; Mem *mem; Body of; const Body *in; uint32_t slot; TornPieces *out; } Eachs;
static void each_some(void *of, size_t from, size_t to) {
    const Eachs *e = of;
    for (size_t i = from; i < to; i++) {
        Mem own; mem_open(&own); Mesh one; const Body b = shop_mix(e->s, e->of, e->in[i], BODY_KEEP);
        e->out->p[i] = (TornPiece){0};
        if (torn_mesh(e->s, &own, b, e->slot, &one)) e->out->p[i].mesh = mesh_copy(e->mem, &one);
        shop_drop(e->s, b); mem_close(&own);
    }
}
void torn_each(Shop *s, Mem *mem, Body of, const Body *in, size_t n, uint32_t slot, unsigned threads, TornPieces *out) {
    SIZED(mem, *out, n);
    share(n, 1, threads, each_some, &(Eachs){s, mem, of, in, slot, out});
}
/// Without the crumbs and slivers of less than so much; what is left over of nothing is empty.
Body torn_whole(Shop *s, Mem *m, Body b, double least_) {
    const Bodies all = shop_apart(s, m, b); Bodies keep = {0};
    for (size_t i = 0; i < all.n; i++) if (shop_volume(s, all.p[i]) >= least_) PUSH(m, keep, all.p[i]);
    return keep.n == all.n ? b : torn_joined(s, keep.p, keep.n);
}

// ---- bricks
typedef struct { double lo[3], hi[3]; int skin; uint32_t clump, lump; double d; TornIs is; bool sound, far; D2 cut_at, cut_way; uint32_t near_; } Brick;      // in the flat: u, v, w
LIST(Brick, Bricks);
typedef struct { uint32_t a, b; int way; } Joint;        // side by side along `way`, b the farther
LIST(Joint, Joints);
typedef struct { Mem *m; const Torn_ *how; TornFlat f; TornEdge e; Bricks all; Joints joints; Ids from; double cell; } Wall_;       // from: where each brick's joints begin in `of`
static double mid_(const Brick *b, int k) { return (b->lo[k] + b->hi[k]) / 2.; }

static void courses(Wall_ *w) {
    const D3 b = w->how->brick; const TornFlat *f = &w->f; const size_t rows = place(within(ceil(f->lv / b.c[2] - 0.15), 1., 2000.)), skins = place(within(round(f->lw / b.c[1]), 1., 12.)), n = place(within(ceil(f->lu / b.c[0]) + 2., 1., 4000.)); const double deep = f->lw / (double)skins;
    for (size_t r = 0; r < rows; r++) for (size_t s = 0; s < skins;) {
        // Along the wall, or through two skins of it.
        const bool head = s + 1 < skins && (skins == 2 ? r % 2 == 1 : r % 2 == 1 ? s % 2 == 0 : s % 2 == 1); const double long_ = head ? b.c[1] : b.c[0], off = head ? b.c[1] * 0.5 : r % 2 ? b.c[0] * 0.5 : 0.; const size_t through = head ? 2 : 1;
        for (size_t i = 0; i < n * (head ? place(ceil(b.c[0] / b.c[1])) : 1); i++) {
            Brick x = {.skin = (int)s, .lo = {(double)i * long_ - off, (double)r * b.c[2], (double)s * deep}, .hi = {(double)(i + 1) * long_ - off, (double)(r + 1) * b.c[2], (double)(s + through) * deep}};
            if (x.hi[0] <= 1e-6 || x.lo[0] >= f->lu - 1e-6) continue;
            x.lo[0] = most(x.lo[0], 0.); x.hi[0] = least(x.hi[0], f->lu); x.hi[1] = least(x.hi[1], f->lv);
            PUSH(w->m, w->all, x);
        }
        s += through;
    }
}
/// Of single bricks: as long, deep and high as most of them are.
static D3 usual_brick(const Wall_ *w, const Mesh *const *parts, size_t many) {
    D3 o; const D3 ax[3] = {w->f.u, w->f.w, w->f.v};
    for (int k = 0; k < 3; k++) {
        Mem few; mem_open(&few); LIST(uint64_t, Sizes_); Sizes_ all = {0};
        for (size_t i = 0; i < many; i++) { double lo = INFINITY, hi = -INFINITY; for (size_t v = 0; v < parts[i]->at.n; v++) { const double p = ddot(wide(parts[i]->at.p[v]), ax[k]); lo = least(lo, p); hi = most(hi, p); } PUSH(&few, all, place(within(hi - lo, 0., 1e3) * 1e6)); }
        sort_numbers(all.p, all.n); o.c[k] = most((double)AT(all, all.n * 3 / 5) / 1e6, 1e-3);
        mem_close(&few);
    }
    return o;
}
static void laid(Wall_ *w, const Mesh *const *parts, size_t many) {
    for (size_t i = 0; i < many; i++) {
        Brick x = {.lo = {INFINITY, INFINITY, INFINITY}, .hi = {-INFINITY, -INFINITY, -INFINITY}}; const D3 ax[3] = {w->f.u, w->f.v, w->f.w};
        for (size_t v = 0; v < parts[i]->at.n; v++) for (int k = 0; k < 3; k++) { const double p = ddot(dsub(wide(parts[i]->at.p[v]), w->f.at), ax[k]); x.lo[k] = least(x.lo[k], p); x.hi[k] = most(x.hi[k], p); }
        x.skin = (int)round(x.lo[2] / most(w->how->brick.c[1], 1e-3));
        PUSH(w->m, w->all, x);
    }
}
static void side_by_side(Wall_ *w) {
    Mem *m = w->m; Bricks *a = &w->all; Keyeds k = {0}, spare = {0}; const double gap = most(w->how->joint * 1.8, 0.004) + 0.004; double widest = 0.;
    // In order along the wall; none reaches farther back than the longest is long.
    for (size_t i = 0; i < a->n; i++) { PUSH(m, k, ((Keyed){dkey(a->p[i].lo[0]), (uint32_t)i})); widest = most(widest, a->p[i].hi[0] - a->p[i].lo[0]); }
    sort_keyed(m, &k, &spare, 1);
    for (size_t i = 0; i < k.n; i++) {
        const uint32_t p = k.p[i].v;
        for (size_t j = i + 1; j < k.n; j++) {
            const uint32_t q = k.p[j].v; const Brick *x = &a->p[p], *y = &a->p[q]; int way = -1, over = 0;
            if (y->lo[0] > x->hi[0] + gap) break;
            for (int c = 0; c < 3; c++) {
                const double both = least(x->hi[c], y->hi[c]) - most(x->lo[c], y->lo[c]), small = least(x->hi[c] - x->lo[c], y->hi[c] - y->lo[c]);
                if (both > small * 0.18) over++; else if (both > -gap) way = c;
            }
            if (over == 2 && way >= 0) PUSH(m, w->joints, (mid_(x, way) < mid_(y, way) ? (Joint){p, q, way} : (Joint){q, p, way}));
        }
    }
}
typedef struct { uint64_t name; uint32_t at; } Named_;
LIST(Named_, Nameds);
/// Which group of bricks each is of: the nearest of places thrown over the wall, wider than high; one skin's by itself, or through all of them.
static void grouped(Wall_ *w) {
    const double c = w->cell, high = c * 0.62; const uint64_t seed = w->e.seed + 11; Keyeds k = {0}, spare = {0};
    for (size_t i = 0; i < w->all.n; i++) {
        Brick *b = &w->all.p[i]; const double u = mid_(b, 0), v = mid_(b, 1), by = b->far ? 1.8 : 1.; double best = INFINITY; uint64_t name = 0; const int64_t gi = whole(within(floor(u / c / by), -1e15, 1e15)), gj = whole(within(floor(v / high / by), -1e15, 1e15));
        for (int64_t di = -1; di < 2; di++) for (int64_t dj = -1; dj < 2; dj++) {
            const uint64_t id = stirred(seed ^ (uint64_t)(gi + di) * 0x9E3779B97F4A7C15u ^ (uint64_t)(gj + dj) * 0xC2B2AE3D27D4EB4Fu ^ (b->far ? 77u : 0u)); const double pu = ((double)(gi + di) + hash_unit(id, 1)) * c * by, pv = ((double)(gj + dj) + hash_unit(id, 2)) * high * by, d = hypot((u - pu) / c, (v - pv) / high);
            if (d < best) { best = d; name = id; }
        }
        if (hash_unit(name, 3) < 0.6 && !b->far) name = stirred(name + 1u + (uint64_t)b->skin);
        PUSH(w->m, k, ((Keyed){name, (uint32_t)i}));
    }
    sort_keyed(w->m, &k, &spare, 1);
    uint32_t n = 0;
    for (size_t i = 0; i < k.n; i++) { if (i && k.p[i].key != k.p[i - 1].key) n++; w->all.p[k.p[i].v].clump = n; }
}
/// Which bricks go: by groups, along their joints or sheared through.
static void decided(Wall_ *w) {
    Mem *m = w->m; const double bite = w->how->bite; Reals sum = {0}, many = {0}, u = {0}, v = {0}; size_t n = 0;
    for (size_t i = 0; i < w->all.n; i++) {
        Brick *b = &w->all.p[i];
        // Each skin of the wall ends somewhere else.
        b->d = torn_from(&w->e, mid_(b, 0), mid_(b, 1)) + 0.3 * bite * torn_lumps(w->e.seed + 20 + (uint64_t)b->skin, mid_(b, 0), mid_(b, 1), bite * 1.1);
        b->far = b->d < -1.6 * bite; b->sound = b->d > 1.3 * bite;
    }
    grouped(w);
    for (size_t i = 0; i < w->all.n; i++) n = most_u(n, w->all.p[i].clump + 1);
    SIZED(m, sum, n); SIZED(m, many, n); SIZED(m, u, n); SIZED(m, v, n); FILL(sum, 0.); FILL(many, 0.); FILL(u, 0.); FILL(v, 0.);
    for (size_t i = 0; i < w->all.n; i++) { const Brick *b = &w->all.p[i]; sum.p[b->clump] += b->d; many.p[b->clump] += 1.; u.p[b->clump] += mid_(b, 0); v.p[b->clump] += mid_(b, 1); }
    for (size_t i = 0; i < w->all.n; i++) {
        Brick *b = &w->all.p[i]; const uint32_t c = b->clump; const uint64_t id = stirred(w->e.seed + 900u + c); const double k = most(many.p[c], 1.), mean = sum.p[c] / k + (hash_unit(id, 1) + hash_unit(id, 2) - 1.) * 0.35 * bite, how = hash_unit(id, 3);
        if (b->sound || b->far) { b->is = b->far ? TORN_FELL : TORN_STANDS; continue; }
        b->is = 0.65 * mean + 0.35 * b->d < 0. ? TORN_FELL : TORN_STANDS;
        // A few of a skin are gone farther in.
        if (b->skin == 0 && mean > 0. && mean < 0.7 * bite && hash_unit(id, 4) < 0.08) b->is = TORN_FELL;
        if (how > 0.55 || fabs(mean) > 0.6 * bite) continue;
        // Sheared: a straight crack goes through this group, and through the bricks in its way.
        const double pu = u.p[c] / k, pv = v.p[c] / k, e = 0.12 * bite; double gu = torn_from(&w->e, pu + e, pv) - torn_from(&w->e, pu - e, pv), gv = torn_from(&w->e, pu, pv + e) - torn_from(&w->e, pu, pv - e); const double l = hypot(gu, gv), a = (hash_unit(id, 5) - 0.5) * 0.9;
        if (l < 1e-9) continue;
        gu /= l; gv /= l;
        const D2 way = {{gu * cos(a) - gv * sin(a), gu * sin(a) + gv * cos(a)}}, at = {{pu - way.c[0] * mean, pv - way.c[1] * mean}}; const double s = way.c[0] * (mid_(b, 0) - at.c[0]) + way.c[1] * (mid_(b, 1) - at.c[1]), r = (fabs(way.c[0]) * (b->hi[0] - b->lo[0]) + fabs(way.c[1]) * (b->hi[1] - b->lo[1])) / 2.;
        b->is = s > r * 0.62 ? TORN_STANDS : s < -r * 0.62 ? TORN_FELL : TORN_CUT;
        // One lying along the crack is not split along itself.
        if (b->is == TORN_CUT && fabs(way.c[0]) < 0.45) b->is = s > 0. ? TORN_STANDS : TORN_FELL;
        b->cut_at = at; b->cut_way = way;
    }
}
static D3 in_room(const TornFlat *f, double u, double v, double w) { return dadd(f->at, dadd(dadd(dmul(f->u, u), dmul(f->v, v)), dmul(f->w, w))); }
/// A gap of a brick or two that is closed in on nearly every side is none: nothing there had a way out.
static void closed_in(Wall_ *w) {
    Ids stand = {0}, all = {0}; const size_t n = w->all.n; SIZED(w->m, stand, n); SIZED(w->m, all, n);
    for (int go = 0; go < 3; go++) {
        FILL(stand, 0); FILL(all, 0);
        for (size_t i = 0; i < w->joints.n; i++) { const Joint *j = &w->joints.p[i]; all.p[j->a]++; all.p[j->b]++; stand.p[j->b] += w->all.p[j->a].is != TORN_FELL; stand.p[j->a] += w->all.p[j->b].is != TORN_FELL; }
        for (size_t i = 0; i < n; i++) { Brick *b = &w->all.p[i]; if (b->is == TORN_FELL && !b->far && all.p[i] > 3 && stand.p[i] * 10 >= all.p[i] * 7) b->is = TORN_STANDS; }
    }
}
/// Does what is told in on= touch it, on whichever side?
static bool leans_on(const Wall_ *w, const Bvh *on, const Brick *b) {
    const D3 ax[3] = {w->f.u, w->f.v, w->f.w};
    for (int k = 0; k < 3; k++) for (int side = 0; side < 2; side++) for (int i = 0; i < 5; i++) {
        double p[3]; for (int c = 0; c < 3; c++) p[c] = mid_(b, c);
        if (i) { const int g = (k + 1) % 3, h = (k + 2) % 3; p[g] += (i & 1 ? 0.35 : -0.35) * (b->hi[g] - b->lo[g]); p[h] += (i & 2 ? 0.35 : -0.35) * (b->hi[h] - b->lo[h]); }
        if (bvh_meets(on, stages_thin(in_room(&w->f, p[0], p[1], p[2])), stages_thin(dmul(ax[k], side ? 1. : -1.)), (float)((b->hi[k] - b->lo[k]) / 2. + 0.025))) return true;
    }
    return false;
}
/// What cannot stand falls (weigh.h): how much of what the break left, 0 to 1.
static double held(Wall_ *w) {
    Mem *m = w->m; const size_t n = w->all.n; size_t meant = 0, fell; WeighBlocks is = {0}; WeighJoints by = {0}; const double high = w->how->brick.c[2]; double foot = INFINITY;
    const Bvh on = w->how->on.n ? bvh_new(m, w->how->on, w->how->threads) : (Bvh){0};
    for (size_t i = 0; i < n; i++) foot = least(foot, w->all.p[i].lo[1]);
    for (size_t i = 0; i < n; i++) {
        const Brick *b = &w->all.p[i]; WeighBlock x = {.gone = b->is == TORN_FELL, .held = b->lo[1] < foot + high * 0.4, .weak = within(0.55 + b->d / most(w->how->bite, 1e-6), 0.55, 1.)};
        memcpy(x.lo, b->lo, sizeof x.lo); memcpy(x.hi, b->hi, sizeof x.hi);
        // Of one that is cracked through only the part that stands.
        if (b->is == TORN_CUT && fabs(b->cut_way.c[0]) > 0.1) { const double at = within(b->cut_at.c[0] - (mid_(b, 1) - b->cut_at.c[1]) * b->cut_way.c[1] / b->cut_way.c[0], b->lo[0] + 0.01, most(b->hi[0] - 0.01, b->lo[0] + 0.01)); if (b->cut_way.c[0] > 0.) x.lo[0] = at; else x.hi[0] = at; }
        if (on.nodes.n && !x.gone && !x.held) x.held = leans_on(w, &on, b);
        PUSH(m, is, x);
    }
    for (size_t i = 0; i < w->joints.n; i++) PUSH(m, by, ((WeighJoint){w->joints.p[i].a, w->joints.p[i].b, w->joints.p[i].way}));
    for (size_t i = 0; i < n; i++) meant += !is.p[i].gone;
    fell = masonry_weighed(&is, &by, w->e.seed + 21);
    for (size_t i = 0; i < n; i++) if (is.p[i].gone) w->all.p[i].is = TORN_FELL;
    return (double)fell / (double)most_u(meant, 1);
}
static void beside(Wall_ *w) {
    // Next to what fell: 1, next to those: 2.
    for (uint32_t go = 1; go < 3; go++) for (size_t i = 0; i < w->joints.n; i++) {
        Brick *a = &w->all.p[w->joints.p[i].a], *b = &w->all.p[w->joints.p[i].b];
        for (int k = 0; k < 2; k++) { if (a->is != TORN_FELL && !a->near_ && (go == 1 ? b->is != TORN_STANDS : b->near_ == 1)) a->near_ = go; Brick *x = a; a = b; b = x; }
    }
}
/// The fallen as lumps: some groups in one, the rest brick by brick.
static uint32_t lumped(Wall_ *w) {
    Mem *m = w->m; Ids up = {0}; const size_t n = w->all.n; uint32_t many = 0;
    for (size_t i = 0; i < n; i++) PUSH(m, up, (uint32_t)i);
#define TOP(i) ({ uint32_t t_ = (i); while (up.p[t_] != t_) { up.p[t_] = up.p[up.p[t_]]; t_ = up.p[t_]; } t_; })
    for (size_t i = 0; i < w->joints.n; i++) {
        const Joint *j = &w->joints.p[i]; const Brick *a = &w->all.p[j->a], *b = &w->all.p[j->b];
        if (a->is != TORN_FELL || b->is != TORN_FELL || a->clump != b->clump || hash_unit(stirred(w->e.seed + 900u + a->clump), 6) > (a->far ? 0.85 : 0.5)) continue;
        // Here and there the mortar let go.
        if (hash_unit(w->e.seed + 40, i) < 0.12) continue;
        const uint32_t x = TOP(j->a), y = TOP(j->b);
        if (x != y) up.p[most_u(x, y)] = x < y ? x : y;
    }
    for (size_t i = 0; i < n; i++) if (w->all.p[i].is != TORN_STANDS) { const uint32_t t = TOP((uint32_t)i); w->all.p[i].lump = t == i ? many++ : w->all.p[t].lump; }
    return many;
}
/// A block in the flat, its outside out: to be cut or joined with.
static Mesh block_in(Mem *m, const TornFlat *f, const double lo[3], const double hi[3]) {
    static const uint32_t F[12][3] = {{0, 2, 3}, {0, 3, 1}, {4, 5, 7}, {4, 7, 6}, {0, 1, 5}, {0, 5, 4}, {2, 6, 7}, {2, 7, 3}, {0, 4, 6}, {0, 6, 2}, {1, 3, 7}, {1, 7, 5}};
    V3s at = {0}; Tris tris = {0};
    for (int k = 0; k < 8; k++) PUSH(m, at, stages_thin(in_room(f, k & 1 ? hi[0] : lo[0], k & 2 ? hi[1] : lo[1], k & 4 ? hi[2] : lo[2])));
    for (int k = 0; k < 12; k++) PUSH(m, tris, ((Tri){{F[k][0], F[k][1], F[k][2]}}));
    return mesh_of_tris(m, at, tris);
}
/// The mortar between two, a little behind their faces.
static bool mortar_between(const Brick *a, const Brick *b, int way, double lo[3], double hi[3]) {
    for (int c = 0; c < 3; c++) {
        if (c == way) { lo[c] = a->hi[c] - 0.002; hi[c] = b->lo[c] + 0.002; }
        else { lo[c] = most(a->lo[c], b->lo[c]) + 0.007; hi[c] = least(a->hi[c], b->hi[c]) - 0.007; }
        if (hi[c] - lo[c] < 0.0015) return false;
    }
    return true;
}
typedef struct { double lo[3], hi[3]; } Bed;
LIST(Bed, Beds);
/// Those that run on in one line, course by course, are one: a strip of mortar has no ends where a brick over it ends.
static Beds in_line(Mem *m, const Beds *of) {
    Beds o = {0};
    for (size_t i = 0; i < of->n; i++) {
        const Bed *b = &of->p[i]; size_t k = 0;
        for (; k < o.n; k++) {
            Bed *q = &o.p[k];
            if (fabs(q->lo[1] - b->lo[1]) + fabs(q->hi[1] - b->hi[1]) > 0.002 || fabs(q->lo[2] - b->lo[2]) + fabs(q->hi[2] - b->hi[2]) > 0.002 || b->lo[0] > q->hi[0] + 0.03 || q->lo[0] > b->hi[0] + 0.03) continue;
            q->lo[0] = least(q->lo[0], b->lo[0]); q->hi[0] = most(q->hi[0], b->hi[0]); break;
        }
        if (k == o.n) PUSH(m, o, *b);
    }
    return o;
}
static void mortared(Wall_ *w, Mem *mem, TornPieces *out) {
    Mem few; mem_open(&few); Beds beds = {0}; const uint32_t slot = w->how->mortar_slot;
    LIST(Mesh, Forms); Forms form = {0}; uint32_t lumps = 0;
    for (size_t i = 0; i < w->all.n; i++) if (w->all.p[i].is != TORN_STANDS) lumps = (uint32_t)most_u(lumps, w->all.p[i].lump + 1);
    SIZED(&few, form, (size_t)lumps + 1); FILL(form, ((Mesh){0}));
    for (size_t i = 0; i < w->joints.n; i++) {
        const Joint *j = &w->joints.p[i]; const Brick *a = &w->all.p[j->a], *b = &w->all.p[j->b]; double lo[3], hi[3]; size_t to;
        if (a->is == TORN_STANDS && b->is == TORN_STANDS) to = lumps;
        else if (a->is == TORN_FELL && b->is == TORN_FELL && a->lump == b->lump) to = a->lump;
        else continue;
        if (!mortar_between(a, b, j->way, lo, hi)) continue;
        if (to == lumps && j->way == 1) { PUSH(&few, beds, ((Bed){{lo[0], lo[1], lo[2]}, {hi[0], hi[1], hi[2]}})); continue; }
        const Mesh k = block_in(&few, &w->f, lo, hi);
        mesh_add(&few, &AT(form, to), &k);
    }
    // What was no neighbour yet when it came may be one now.
    for (size_t was = 0; beds.n != was;) { was = beds.n; beds = in_line(&few, &beds); }
    for (size_t i = 0; i < beds.n; i++) { const Mesh k = block_in(&few, &w->f, beds.p[i].lo, beds.p[i].hi); mesh_add(&few, &AT(form, lumps), &k); }
    for (size_t i = 0; i < form.n; i++) {
        Mesh *f = &form.p[i]; Ids mat = {0}, zero = {0}; Floats inner = {0};
        if (!faces_of(f)) continue;
        for (size_t k = 0; k < faces_of(f); k++) { PUSH(&few, mat, slot); PUSH(&few, zero, 0); PUSH(&few, inner, 1.f); }
        V2s flat = {0}; for (size_t k = 0; k < f->corners.n; k++) PUSH(&few, flat, ((V2){{0.f, 0.f}}));
        (void)mesh_give(&few, f, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = flat});
        set_f32(&few, f, "inner", BY_FACE, inner);
        solid_piece_said(&few, f, 0, 0.f, slot);
        PUSH(mem, *out, ((TornPiece){.mesh = mesh_copy(mem, f), .from = UINT32_MAX, .lump = i < lumps ? (uint32_t)i : 0, .fell = i < lumps}));
    }
    mem_close(&few);
}
typedef struct { const Wall_ *w; const Mesh *const *parts; Ids which; Mem *mem; TornPieces *to; Flags *whole_; } Cutting;
static void cut_some(void *of, size_t from, size_t to) {
    const Cutting *c = of; const Wall_ *w = c->w;
    for (size_t i = from; i < to; i++) {
        const uint32_t at = c->which.p[i]; const Brick *b = &w->all.p[at]; Mem own; mem_open(&own);
        Shop *shop = shop_open(&own, 1); Body body, by; const D3 way = dadd(dmul(w->f.u, -b->cut_way.c[0]), dmul(w->f.v, -b->cut_way.c[1])); const D3 mid = in_room(&w->f, mid_(b, 0), mid_(b, 1), mid_(b, 2)), on = in_room(&w->f, b->cut_at.c[0], b->cut_at.c[1], mid_(b, 2));
        const Mesh tool = crack_rough(&own, stirred(w->e.seed + 5000u + at), &c->parts[at]->at, dadd(mid, dmul(way, ddot(dsub(on, mid), way))), way, 0.011); Mesh half;
        if (torn_body(shop, &own, c->parts[at], &body) || shop_body(shop, &tool, true, "a break", &by)) c->whole_->p[i] = 1;
        else for (int k = 0; k < 2; k++) if (torn_mesh(shop, &own, shop_mix(shop, body, by, k ? BODY_KEEP : BODY_CUT), w->how->slot, &half)) c->to->p[i * 2 + (size_t)k] = (TornPiece){.mesh = mesh_copy(c->mem, &half), .from = at, .lump = b->lump, .fell = k == 1};
        shop_close(shop); mem_close(&own);
    }
}
static Why bricks_off(Mem *mem, Wall_ *w, const Mesh *const *parts, TornPieces *out, TornParts *became) {
    Ids cut = {0}; TornPieces made = {0}; Flags whole_ = {0};
    for (size_t i = 0; i < w->all.n; i++) if (w->all.p[i].is == TORN_CUT) PUSH(w->m, cut, (uint32_t)i);
    SIZED(w->m, made, cut.n * 2); FILL(made, ((TornPiece){0})); SIZED(w->m, whole_, cut.n); FILL(whole_, 0);
    share(cut.n, 1, w->how->threads, cut_some, &(Cutting){w, parts, cut, mem, &made, &whole_});
    // One that is not closed cannot be cut: it goes or stays whole.
    for (size_t i = 0; i < cut.n; i++) if (whole_.p[i]) { Brick *b = &w->all.p[cut.p[i]]; b->is = b->d > 0. ? TORN_STANDS : TORN_FELL; }
    for (size_t i = 0; i < made.n; i++) if (faces_of(&made.p[i].mesh)) PUSH(mem, *out, made.p[i]);
    if (w->how->mortar) mortared(w, mem, out);
    for (size_t i = 0; i < w->all.n; i++) {
        const Brick *b = &w->all.p[i]; TornPart p = {.near_ = b->near_ != 0, .is = b->is, .lump = b->lump, .by = d3(0., 0., 0.), .turn = d3(0., 0., 0.)};
        // Knocked a little where its neighbour was torn off.
        if (b->is == TORN_STANDS && b->near_ == 1 && w->how->joint > 0.002) { StagesDice d = {stirred(w->e.seed + 7000u + i)}; const double much = stages_toss(&d); if (much < 0.5) { const double x = stages_both(&d), y = stages_both(&d), z = stages_both(&d), a = stages_both(&d), c = stages_both(&d), e = stages_both(&d), j = w->how->joint; p.by = dadd(dadd(dmul(w->f.u, x * j * 0.5), dmul(w->f.w, y * j * 1.1)), dmul(w->f.v, z * j * 0.15)); p.turn = dadd(dmul(w->f.v, a * 0.05), dadd(dmul(w->f.u, c * 0.02), dmul(w->f.w, e * 0.02))); } }
        PUSH(mem, *became, p);
    }
    return NULL;
}
/// Blocks for all of these bricks, runs of one course in one.
static Body blocks(Wall_ *w, Shop *shop, Mem *m, const Ids *of, double grow, double out_) {
    Bodies all = {0}; Keyeds k = {0}, spare = {0};
    for (size_t i = 0; i < of->n; i++) { const Brick *b = &w->all.p[of->p[i]]; const uint64_t row = place(b->lo[1] / w->how->brick.c[2] + 0.5), s = (uint64_t)b->skin; PUSH(m, k, ((Keyed){row << 48 | s << 40 | (uint64_t)place(most(b->lo[0], 0.) * 1e4 + 0.5), of->p[i]})); }
    sort_keyed(m, &k, &spare, 1);
    for (size_t i = 0; i < k.n;) {
        const Brick *a = &w->all.p[k.p[i].v]; double lo[3], hi[3]; size_t j = i + 1; memcpy(lo, a->lo, sizeof lo); memcpy(hi, a->hi, sizeof hi);
        while (j < k.n) { const Brick *b = &w->all.p[k.p[j].v]; if (k.p[j].key >> 40 != k.p[i].key >> 40 || b->lo[0] > hi[0] + 1e-6 || fabs(b->hi[2] - hi[2]) > 1e-6 || fabs(b->lo[1] - lo[1]) > 1e-6) break; hi[0] = most(hi[0], b->hi[0]); j++; }
        // Beyond the wall itself where it ends; each a hair another size, so that no two sides lie in one.
        const double hair = 2e-5 * (double)(i % 7), size[3] = {w->f.lu, w->f.lv, w->f.lw};
        for (int c = 0; c < 3; c++) { lo[c] -= lo[c] < 1e-4 ? out_ : grow + hair; hi[c] += hi[c] > size[c] - 1e-4 ? out_ : grow + hair; }
        const Mesh b = block_in(m, &w->f, lo, hi); Body x;
        if (!shop_body(shop, &b, true, "a break", &x)) PUSH(m, all, x);
        i = j;
    }
    return torn_joined(shop, all.p, all.n);
}
static Why wall_off(Mem *mem, Wall_ *w, const Mesh *part, TornPieces *out) {
    Mem *m = w->m; Shop *shop = shop_open(m, w->how->threads); Body wall, gone; Ids fell = {0}; Mesh one; const double j = w->how->joint; uint32_t lumps = 0; const D3 step = w->how->brick;
    Why bad = torn_body(shop, m, part, &wall);
    if (bad) { bad = solid_why(mem, "%s", bad); shop_close(shop); return bad; }
    for (size_t i = 0; i < w->all.n; i++) if (w->all.p[i].is == TORN_FELL) { PUSH(m, fell, (uint32_t)i); lumps = (uint32_t)most_u(lumps, w->all.p[i].lump + 1); }
    if (!fell.n) { PUSH(mem, *out, ((TornPiece){.mesh = mesh_copy(mem, part)})); shop_close(shop); return NULL; }
    gone = blocks(w, shop, m, &fell, j * 0.5, 0.05);
    // Joints open a little behind the broken faces, and bricks sheared by a crack.
    Bodies more = {0}; PUSH(m, more, gone);
    for (size_t i = 0; i < fell.n; i++) {
        const Brick *b = &w->all.p[fell.p[i]]; const double in = 0.013 + 0.007 * hash_unit(w->e.seed + 60, i); bool edge = false;
        for (int e = 0; e < 1; e++) edge = !b->far;
        if (!edge) continue;
        for (int side = 0; side < 2 && j > 1e-4; side++) {
            const double z = side ? b->hi[1] : b->lo[1]; double lo[3] = {b->lo[0] - in, z - j * 0.5, b->lo[2] - (b->lo[2] < 1e-4 ? 0.05 : in)}, hi[3] = {b->hi[0] + in, z + j * 0.5 - 1e-5 * (double)(i % 5), b->hi[2] + (b->hi[2] > w->f.lw - 1e-4 ? 0.05 : in)};
            const Mesh k = block_in(m, &w->f, lo, hi); Body x;
            if (!shop_body(shop, &k, true, "a joint", &x)) PUSH(m, more, x);
        }
    }
    for (size_t i = 0; i < w->joints.n; i++) {
        // The upright joints of what stands over or under a gone one.
        const Joint *o = &w->joints.p[i]; const Brick *a = &w->all.p[o->a], *b = &w->all.p[o->b];
        if (o->way == 1 || a->is == TORN_FELL || b->is == TORN_FELL || a->near_ != 1 || b->near_ != 1 || !(j > 1e-4)) continue;
        double lo[3], hi[3];
        for (int c = 0; c < 3; c++) { lo[c] = most(a->lo[c], b->lo[c]); hi[c] = least(a->hi[c], b->hi[c]); if (c == o->way) { lo[c] = a->hi[c] - j * 0.5; hi[c] = lo[c] + j; } }
        const double in = 0.014, up = hi[1], low = lo[1], size = w->f.lw; if (o->way == 0) { if (lo[2] < 1e-4) lo[2] -= 0.05; if (hi[2] > size - 1e-4) hi[2] += 0.05; }
        for (int side = 0; side < 2; side++) {
            // Only where that side is open.
            bool open = false; const double z = side ? up : low;
            for (size_t k = 0; k < fell.n && !open; k++) { const Brick *g = &w->all.p[fell.p[k]]; open = fabs((side ? g->lo[1] : g->hi[1]) - z) < step.c[2] * 0.3 && g->lo[0] < hi[0] && g->hi[0] > lo[0] && g->lo[2] < hi[2] && g->hi[2] > lo[2]; }
            if (!open) continue;
            lo[1] = side ? up - in : low - j; hi[1] = side ? up + j : low + in;
            const Mesh k = block_in(m, &w->f, lo, hi); Body x;
            if (!shop_body(shop, &k, true, "a joint", &x)) PUSH(m, more, x);
        }
    }
    const Body tool = torn_joined(shop, more.p, more.n); Body stands = shop_mix(shop, wall, tool, BODY_CUT);
    for (size_t i = 0; i < w->all.n; i++) {
        const Brick *b = &w->all.p[i]; V3s about = {0}; Body by, there;
        if (b->is != TORN_CUT) continue;
        double lo[3], hi[3]; for (int c = 0; c < 3; c++) { lo[c] = b->lo[c] - j * 0.5 - 1e-5; hi[c] = b->hi[c] + j * 0.5 + 1e-5; if (c == 2) { if (b->lo[c] < 1e-4) lo[c] -= 0.05; if (b->hi[c] > w->f.lw - 1e-4) hi[c] += 0.05; } }
        const Mesh box = block_in(m, &w->f, lo, hi); for (size_t k = 0; k < box.at.n; k++) PUSH(m, about, box.at.p[k]);
        const D3 way = dadd(dmul(w->f.u, -b->cut_way.c[0]), dmul(w->f.v, -b->cut_way.c[1])), mid = in_room(&w->f, mid_(b, 0), mid_(b, 1), mid_(b, 2)), on = in_room(&w->f, b->cut_at.c[0], b->cut_at.c[1], mid_(b, 2)); const Mesh past_ = crack_rough(m, stirred(w->e.seed + 5000u + i), &about, dadd(mid, dmul(way, ddot(dsub(on, mid), way))), way, 0.011);
        if (shop_body(shop, &past_, true, "a break", &by) || shop_body(shop, &box, true, "a break", &there)) continue;
        const Body off = shop_mix(shop, there, by, BODY_KEEP); Mesh half;
        if (torn_mesh(shop, m, shop_mix(shop, wall, off, BODY_KEEP), w->how->slot, &half)) PUSH(mem, *out, ((TornPiece){.mesh = mesh_copy(mem, &half), .lump = b->lump, .fell = true}));
        stands = shop_mix(shop, stands, off, BODY_CUT);
    }
    // What the cuts left hanging in the air by itself goes with the rest.
    Bodies left = shop_apart(shop, m, stands); double large = 0.; size_t big = 0;
    for (size_t i = 0; i < left.n; i++) { const double v = shop_volume(shop, left.p[i]); if (v > large) { large = v; big = i; } }
    const double crumb = step.c[0] * step.c[1] * step.c[2]; Bodies keep = {0};
    for (size_t i = 0; i < left.n; i++) if (i == big || shop_volume(shop, left.p[i]) > crumb * 25.) PUSH(m, keep, left.p[i]);
    if (keep.n) { stands = keep.n > 1 ? shop_mix_all(shop, keep.p, keep.n, BODY_JOIN) : keep.p[0]; if (torn_mesh(shop, m, stands, w->how->slot, &one)) PUSH(mem, *out, ((TornPiece){.mesh = mesh_copy(mem, &one)})); }
    // What fell, lump by lump; of very many those by the break.
    Keyeds k = {0}, spare = {0}; Reals near = {0}; SIZED(m, near, lumps); FILL(near, INFINITY); LIST(Ids, Lots); Lots lot = {0}; SIZED(m, lot, lumps); FILL(lot, ((Ids){0}));
    for (size_t i = 0; i < fell.n; i++) { const Brick *b = &w->all.p[fell.p[i]]; near.p[b->lump] = least(near.p[b->lump], fabs(b->d)); PUSH(m, lot.p[b->lump], fell.p[i]); }
    for (size_t i = 0; i < lumps; i++) if (lot.p[i].n) PUSH(m, k, ((Keyed){dkey(near.p[i]), (uint32_t)i}));
    sort_keyed(m, &k, &spare, 1);
    Bodies in = {0}; TornPieces piece = {0};
    for (size_t i = 0; i < k.n && i < w->how->most_; i++) PUSH(m, in, blocks(w, shop, m, &lot.p[k.p[i].v], -j * 0.25, 0.05));
    torn_each(shop, mem, wall, in.p, in.n, w->how->slot, w->how->threads, &piece);
    for (size_t i = 0; i < in.n; i++) if (faces_of(&piece.p[i].mesh)) { piece.p[i].lump = k.p[i].v; piece.p[i].fell = true; PUSH(mem, *out, piece.p[i]); }
    shop_close(shop);
    return NULL;
}

// ---- all else: broken as crack.h does it, and sorted by the line
static Why others_off(Mem *mem, Mem *m, const Mesh *part, const Torn_ *how, TornPieces *out) {
    const TornFlat f = torn_flat(part, false); Torn_ own = *how; Meshes made = {0}; V3s mid = {0};
    const D3 half = in_room(&f, f.lu / 2., f.lv / 2., f.lw / 2.); const D3 hit = how->at.n ? how->at.p[0] : half;
    if (!how->along.n && !how->at.n) PUSH(m, own.at, half);
    const TornEdge e = torn_edge(m, &f, &own); const double cell = how->bite * 0.42, n = f.lu * f.lv / (cell * cell) * (f.lw > cell ? f.lw / cell : 1.);
    const Crack c = {.of = how->of, .n = place(within(n, 6., (double)how->most_)), .seed = how->seed, .along = d3(1., 1., 1.), .hit = how->at.n ? &hit : NULL, .size = 0.};
    Why bad = crack_pieces(m, &part, 1, &c, how->slot, how->threads, &made, &mid);
    if (bad) return solid_why(mem, "%s", bad);
    Shop *shop = shop_open(m, how->threads); Body all; Bodies gone = {0}; Ids stay = {0};
    for (size_t i = 0; i < made.n; i++) {
        const Xf to = xf_move(wide(mid.p[i]));
        mesh_move(m, &made.p[i], &to);
        // What is more past the break than before it.
        const D3 q = dsub(wide(mid.p[i]), f.at); const double d = torn_from(&e, ddot(q, f.u), ddot(q, f.v));
        if (d < 0.) { Body x; PUSH(mem, *out, ((TornPiece){.mesh = mesh_copy(mem, &made.p[i]), .lump = (uint32_t)i, .fell = true})); if (!torn_body(shop, m, &made.p[i], &x)) PUSH(m, gone, x); } else PUSH(m, stay, (uint32_t)i);
    }
    if (stay.n) {
        Mesh one;
        bad = torn_body(shop, m, part, &all);
        if (!bad) {
            // What hangs on nothing falls with the rest; dust between the pieces goes.
            const double whole_ = shop_volume(shop, all), dust = whole_ / (double)most_u(made.n, 1) * 0.15; Body b = all;
            if (gone.n) {
                const Bodies parts = shop_apart(shop, m, shop_mix(shop, all, torn_joined(shop, gone.p, gone.n), BODY_CUT)); Bodies keep = {0};
                for (size_t i = 0; i < parts.n; i++) {
                    const double v = shop_volume(shop, parts.p[i]);
                    if (v >= whole_ * 0.04) PUSH(m, keep, parts.p[i]);
                    else if (v >= dust && torn_mesh(shop, m, parts.p[i], how->slot, &one)) PUSH(mem, *out, ((TornPiece){.mesh = mesh_copy(mem, &one), .lump = (uint32_t)(made.n + i), .fell = true}));
                }
                if (keep.n) b = torn_joined(shop, keep.p, keep.n); else stay.n = 0;
            }
            if (stay.n && torn_mesh(shop, m, b, how->slot, &one)) PUSH(mem, *out, ((TornPiece){.mesh = mesh_copy(mem, &one)}));
        }
        else bad = solid_why(mem, "%s", bad);
    }
    shop_close(shop);
    return bad;
}
Why torn_off(Mem *mem, const Mesh *const *parts, size_t many, const Torn_ *how, TornPieces *out, TornParts *became) {
    if (!many) return "nothing to break";
    if (how->of == CRACK_PLASTER) return many > 1 ? "broken(of=\"plaster\") takes one mesh, the coat itself" : torn_flakes(mem, parts[0], how, out);
    if (how->of == CRACK_WOOD && many == 1) return torn_split(mem, parts[0], how, out);
    Mem own; mem_open(&own); Why bad = NULL;
    if (how->of != CRACK_BRICK) bad = many > 1 ? "a list of meshes is a wall of single bricks: broken(of=\"brick\"); of anything else one mesh at a time" : others_off(mem, &own, parts[0], how, out);
    else {
        const Mesh all = many > 1 ? solid_joined(&own, parts, many) : *parts[0]; Wall_ w = {.m = &own, .how = how, .f = torn_flat(&all, true)};
        Torn_ told = *how; w.how = &told;
        if (!(told.brick.c[0] > 0.)) told.brick = many > 1 ? usual_brick(&w, parts, many) : d3(0.25, 0.125, 0.075);
        // Never so small beside the wall that they could not be counted.
        for (int k = 0; k < 3; k++) told.brick.c[k] = most(told.brick.c[k], most(w.f.lu, most(w.f.lv, w.f.lw)) / 4000.);
        w.e = torn_edge(&own, &w.f, how); w.cell = most(how->bite * 0.42, told.brick.c[0] * 1.25);
        if (w.e.none) bad = "broken(of=\"brick\") is told where: along=[(x, y, z), ..], a line past which it is gone, or at=(x, y, z), a hole";
        else {
            if (many > 1) laid(&w, parts, many); else courses(&w);
            if (w.all.n > 60000) { mem_close(&own); return "that is more than 60000 bricks: break the part of the wall that breaks"; }
            side_by_side(&w);
            // A bite may take the foot from under all of it. Of a few ways it could have broken the first that leaves most of it standing, or the one that leaves most.
            double least_ = INFINITY; Bricks best = {0};
            for (uint64_t go = 0; go < 5 && least_ > 0.2; go++) {
                told.seed = how->seed + go * 1000003u; w.e = torn_edge(&own, &w.f, &told);
                for (size_t i = 0; i < w.all.n; i++) { w.all.p[i].is = TORN_STANDS; w.all.p[i].clump = 0; }
                decided(&w); closed_in(&w);
                const double fell = held(&w);
                if (fell < least_) { least_ = fell; SIZED(&own, best, w.all.n); copy(best.p, w.all.p, w.all.n * sizeof *best.p); }
            }
            copy(w.all.p, best.p, w.all.n * sizeof *best.p);
            beside(&w); (void)lumped(&w);
            bad = many > 1 ? bricks_off(mem, &w, parts, out, became) : wall_off(mem, &w, parts[0], out);
        }
    }
    mem_close(&own);
    return bad;
}

// The points of the rows moved: along the skin until faces are even, and off it until the skin lies as near to the faces as it can, half of it on either side.
#include "solid/net.h"
#include "retopo/in.h"

typedef struct { const RetopoRows *r; const RetopoForm *f; V3s to; float much; bool on_skin; } Easing;
static void ease(void *of, size_t from, size_t to) {
    Easing *e = of;
    const RetopoRows *r = e->r;
    for (size_t i = from; i < to; i++) {
        const V3 p = AT(r->p, i), n = AT(r->n, i);
        AT(e->to, i) = p;
        const Ids *l = &AT(r->of, i), *line = &AT(r->line, i);
        if (!l->n || AT(r->held, i)) continue;
        Near near;
        if (line->n) {
            if (line->n != 2) continue;
            V3 q = add(mul(p, 1.f - e->much), mul(add(AT(r->p, line->p[0]), AT(r->p, line->p[1])), e->much / 2.f));
            if (bvh_nearest(&r->rails, q, AT(r->size, i) * 4.f, &near)) AT(e->to, i) = near.at;
            continue;
        }
        V3 sum = v3(0.f, 0.f, 0.f);
        float all = 0.f;
        for (size_t j = 0; j < l->n; j++) {
            const RetopoFace q = AT(r->faces, l->p[j]);
            const int m = retopo_sides(q);
            int k = 0;
            while (k < m && q.v[k] != i) k++;
            // Each edge is seen from both its faces; the far corner of a face of four counts a little, against its going thin.
            const float x = 1.f;
            sum = add(sum, mul(add(AT(r->p, q.v[(k + 1) % m]), AT(r->p, q.v[(k + m - 1) % m])), x));
            all += 2.f * x;
            if (m == 4) { sum = add(sum, mul(AT(r->p, q.v[(k + 2) % m]), .35f)); all += .35f; }
        }
        V3 d = sub(mul(sum, 1.f / all), p);
        d = mul(sub(d, mul(n, dot(d, n))), e->much);
        V3 q = add(p, d);
        if (e->on_skin && retopo_on_skin(e->f, q, AT(r->up, i), AT(r->size, i) * 3.f, &near)) q = near.at;
        AT(e->to, i) = q;
    }
}
void retopo_snap(RetopoRows *r, const RetopoForm *f) {
    if (f->halves) for (size_t i = 0; i < r->p.n; i++) for (int k = 0; k < 3; k++) if (AT(r->middle, i) >> k & 1) AT(r->p, i).c[k] = f->mid[k];
}
static void eased(RetopoRows *r, const RetopoForm *f, float much, int turns, bool on_skin) {
    for (int t = 0; t < turns; t++) {
        Easing e = {r, f, {0}, much, on_skin};
        SIZED(r->mem, e.to, r->p.n);
        share(r->p.n, PIECE, r->threads, ease, &e);
        r->p = e.to;
        retopo_snap(r, f);
    }
}
static V3 face_looks(const RetopoRows *r, RetopoFace q) {
    const V3 a = AT(r->p, q.v[0]), b = AT(r->p, q.v[1]), c = AT(r->p, q.v[2]);
    return q.v[3] == NONE ? cross(sub(b, a), sub(c, a)) : cross(sub(c, a), sub(AT(r->p, q.v[3]), b));
}
static void looked(RetopoRows *r) {
    V3s n = {0};
    SIZED(r->mem, n, r->p.n);
    for (size_t i = 0; i < r->p.n; i++) {
        V3 s = v3(0.f, 0.f, 0.f);
        const Ids *l = &AT(r->of, i);
        for (size_t j = 0; j < l->n; j++) s = add(s, face_looks(r, AT(r->faces, l->p[j])));
        s = unit(s);
        AT(n, i) = dot(s, s) > .5f ? s : AT(r->n, i);
    }
    r->n = n;
}
/// How a triangle lies on the skin it stands for: 0 as that looks, up to 1 and more where it is turned over; and a little for how far off it is.
static float amiss(const RetopoForm *f, V3 a, V3 b, V3 c, float size) {
    const V3 mid = mul(add(add(a, b), c), 1.f / 3.f), way = cross(sub(b, a), sub(c, a));
    Near n;
    if (!bvh_nearest(&f->tree, mid, f->size, &n)) return 0.f;
    const Tri3 *t = &AT(f->tree.tris, n.tri);
    const float l = len(way), round_ = mostf(mostf(len(sub(b, a)), len(sub(c, a))), len(sub(c, b)));
    const float up = l > 1e-30f ? dot(way, unit(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0])))) / l : -1.f;
    // One as thin as a hair is as bad as one turned over: what way it looks says nothing.
    return (up < .05f ? 1.f - up : 0.f) + (l < round_ * round_ * .03f ? .5f : 0.f) + leastf(len(sub(n.at, mid)) / size, 1.f) * .15f;
}
bool retopo_cut_first(const RetopoRows *r, const RetopoForm *f, RetopoFace q) {
    const V3 p[4] = {AT(r->p, q.v[0]), AT(r->p, q.v[1]), AT(r->p, q.v[2]), AT(r->p, q.v[3])};
    float cost[2];
    const V3 up = unit(add(add(AT(r->n, q.v[0]), AT(r->n, q.v[1])), add(AT(r->n, q.v[2]), AT(r->n, q.v[3]))));
    for (int k = 0; k < 2; k++) {
        const V3 a = p[k], b = p[k + 1], c = p[k + 2], d = p[(k + 3) % 4], x = cross(sub(b, a), sub(c, a)), y = cross(sub(c, a), sub(d, a));
        Near n;
        const V3 mid = lerp(a, c, .5f);
        cost[k] = bvh_nearest(&f->tree, mid, f->size, &n) ? len(sub(n.at, mid)) : 0.f;
        // One that turns a side over is none, be it against what is round it or against the skin there.
        if (dot(x, up) <= 0.f || dot(y, up) <= 0.f) cost[k] += f->size;
        const float size = AT(r->size, q.v[0]), off = amiss(f, a, b, c, size) + amiss(f, a, c, d, size);
        if (off >= .5f) cost[k] += f->size * off * 2.f;
        // Of two as near as each other the shorter.
        cost[k] += len(sub(c, a)) * 2e-3f;
    }
    return cost[0] <= cost[1];
}

static float face_amiss(const RetopoRows *r, const RetopoForm *f, RetopoFace q, uint32_t v, V3 p) {
    V3 at[4];
    const int n = retopo_sides(q);
    for (int k = 0; k < n; k++) at[k] = q.v[k] == v ? p : AT(r->p, q.v[k]);
    const float size = AT(r->size, q.v[0]);
    if (n == 3) return amiss(f, at[0], at[1], at[2], size);
    const float x = amiss(f, at[0], at[1], at[2], size) + amiss(f, at[0], at[2], at[3], size);
    return x < .3f ? x : leastf(x, amiss(f, at[1], at[2], at[3], size) + amiss(f, at[1], at[3], at[0], size));
}
static float point_amiss(const RetopoRows *r, const RetopoForm *f, uint32_t v, V3 p, float most_) {
    const Ids *l = &AT(r->of, v);
    float sum = 0.f;
    for (size_t i = 0; i < l->n && sum < most_; i++) sum += face_amiss(r, f, AT(r->faces, l->p[i]), v, p);
    return sum;
}
typedef struct { const RetopoRows *r; const RetopoForm *f; Flags is; float from; } Looking;
static void look_over(void *of, size_t from, size_t to) {
    Looking *w = of;
    for (size_t i = from; i < to; i++) { const RetopoFace q = AT(w->r->faces, i); AT(w->is, i) = q.v[0] != NONE && face_amiss(w->r, w->f, q, NONE, v3(0.f, 0.f, 0.f)) >= w->from; }
}
/// In the folds of a toe or an ear, where faces are as wide as the form: points round a face that is turned over against the very skin under it tried at
/// places about them, for as long as fewer are.
static void unturned(RetopoRows *r, const RetopoForm *f) {
    static const float ABOUT[8][2] = {{1.f, 0.f}, {.7f, .7f}, {0.f, 1.f}, {-.7f, .7f}, {-1.f, 0.f}, {-.7f, -.7f}, {0.f, -1.f}, {.7f, -.7f}};
    size_t left = SIZE_MAX / 20;
    for (int turn = 0; turn < 10; turn++) {
        Looking w = {.r = r, .f = f, .is = flags(r->mem, r->faces.n), .from = .5f};
        share(r->faces.n, PIECE, r->threads, look_over, &w);
        // It goes on while it helps: a heap that is no body has as many as before, however often.
        size_t now = 0;
        for (size_t i = 0; i < w.is.n; i++) now += AT(w.is, i);
        if (!now || now * 20 > left * 19) break;
        left = now;
        bool any = false;
        for (uint32_t i = 0; i < r->faces.n; i++) {
            if (!AT(w.is, i)) continue;
            const RetopoFace face = AT(r->faces, i);
            for (int c = 0; c < retopo_sides(face); c++) {
                const uint32_t v = face.v[c];
                const Ids *l = &AT(r->of, v), *line = &AT(r->line, v);
                if (AT(r->held, v) || (line->n && line->n != 2)) continue;
                const V3 p = AT(r->p, v), n = AT(r->up, v), x = any_across(n), y = cross(n, x);
                float is = point_amiss(r, f, v, p, 1e9f);
                V3 best = p, mid = v3(0.f, 0.f, 0.f);
                float all = 0.f, wide_ = 0.f;
                for (size_t j = 0; j < l->n; j++) {
                    const RetopoFace q = AT(r->faces, l->p[j]);
                    for (int k = 0; k < retopo_sides(q); k++) if (q.v[k] != v) { mid = add(mid, AT(r->p, q.v[k])); wide_ += len(sub(AT(r->p, q.v[k]), p)); all += 1.f; }
                }
                mid = mul(mid, 1.f / all);
                wide_ /= all;
                for (int k = 0; k < (line->n ? 7 : 18); k++) {
                    V3 q;
                    Near near;
                    if (line->n) q = lerp(AT(r->p, line->p[0]), AT(r->p, line->p[1]), (float)(k + 1) / 8.f);
                    else if (k < 2) q = k ? lerp(p, mid, .5f) : mid;
                    else { const float *a = ABOUT[(k - 2) % 8], s = wide_ * (k < 10 ? .2f : .5f) / (float)(1 + turn / 3); q = add(p, add(mul(x, a[0] * s), mul(y, a[1] * s))); }
                    if (line->n ? bvh_nearest(&r->rails, q, AT(r->size, v) * 4.f, &near) : retopo_on_skin(f, q, AT(r->up, v), AT(r->size, v) * 4.f, &near)) q = near.at;
                    const float now = point_amiss(r, f, v, q, is);
                    if (now < is - .05f) { is = now; best = q; }
                }
                const V3 d = sub(best, p);
                if (dot(d, d) > 0.f) { AT(r->p, v) = best; any = true; }
            }
        }
        retopo_snap(r, f);
        if (!any) break;
    }
}

static void leave(Ids *l, uint32_t v) { size_t n = 0; for (size_t i = 0; i < l->n; i++) if (l->p[i] != v) l->p[n++] = l->p[i]; l->n = n; }
/// Many sharp lines closer together than a face is wide (a cracked edge, the folds between toes) hold points where no face can lie. Round a face that is
/// turned over whatever was tried they are let go of; the middle and rims stay.
static bool let_go(RetopoRows *r, const RetopoForm *f) {
    Looking w = {.r = r, .f = f, .is = flags(r->mem, r->faces.n), .from = .95f};
    share(r->faces.n, PIECE, r->threads, look_over, &w);
    bool any = false;
    for (uint32_t i = 0; i < r->faces.n; i++) {
        if (!AT(w.is, i)) continue;
        const RetopoFace q = AT(r->faces, i);
        for (int k = 0; k < retopo_sides(q); k++) {
            const uint32_t v = q.v[k];
            const Ids was = AT(r->line, v);
            for (size_t j = was.n; j-- > 0;) {
                const uint32_t o = was.p[j];
                if ((AT(r->middle, v) & AT(r->middle, o)) || retopo_rim(r, v, o)) continue;
                leave(&AT(r->line, v), o);
                leave(&AT(r->line, o), v);
                AT(r->held, o) = AT(r->line, o).n == 1 || AT(r->line, o).n > 2;
                any = true;
            }
            AT(r->held, v) = AT(r->line, v).n == 1 || AT(r->line, v).n > 2;
        }
    }
    return any;
}

// ---- off the skin, to where it lies best
typedef struct { V3 p, n; } Sample;
LIST(Sample, Samples);
typedef struct { bool is; Tri t; V3 s, off; } Pull;
LIST(Pull, Pulls);
static Samples samples_of(Mem *mem, const RetopoForm *f, size_t many) {
    Samples s = {0};
    const double step = f->area / (double)many;
    double at = step * .5, sum = 0.;
    uint32_t k = 0;
    for (size_t i = 0; i < f->tree.tris.n; i++) {
        const Tri3 *t = &AT(f->tree.tris, i);
        const V3 way = cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0])), n = unit(way);
        sum += (double)len(way) / 2.;
        while (at < sum) {
            float u = (float)(mixed(k * 2u + 1u) >> 8) / 16777216.f, v = (float)(mixed(k * 2u + 2u) >> 8) / 16777216.f;
            if (u + v > 1.f) { u = 1.f - u; v = 1.f - v; }
            PUSH(mem, s, ((Sample){add(t->p[0], add(mul(sub(t->p[1], t->p[0]), u), mul(sub(t->p[2], t->p[0]), v))), n}));
            at += step;
            k++;
        }
    }
    return s;
}
typedef struct { const Samples *of; const Tris *tris; const Bvh *tree; float far; Pulls to; } Pulling;
static void pull(void *of, size_t from, size_t to) {
    Pulling *w = of;
    for (size_t i = from; i < to; i++) {
        const Sample s = AT(*w->of, i);
        Near n;
        AT(w->to, i) = (Pull){0};
        if (!bvh_nearest(w->tree, s.p, w->far, &n)) continue;
        const Tri3 *t = &AT(w->tree->tris, n.tri);
        if (dot(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0])), s.n) <= 0.f) continue;
        AT(w->to, i) = (Pull){true, AT(*w->tris, n.tri), net_shares(n.at, t), sub(s.p, n.at)};
    }
}
static Tris as_tris(Mem *mem, const RetopoRows *r, const RetopoForm *f) {
    Tris t = {0};
    for (size_t i = 0; i < r->faces.n; i++) {
        const RetopoFace q = AT(r->faces, i);
        if (q.v[0] == NONE) continue;
        if (q.v[3] == NONE) { PUSH(mem, t, ((Tri){{q.v[0], q.v[1], q.v[2]}})); continue; }
        const int k = retopo_cut_first(r, f, q) ? 0 : 1;
        PUSH(mem, t, ((Tri){{q.v[k], q.v[k + 1], q.v[k + 2]}}));
        PUSH(mem, t, ((Tri){{q.v[k], q.v[k + 2], q.v[(k + 3) % 4]}}));
    }
    return t;
}
static void nearer(RetopoRows *r, const RetopoForm *f, const Samples *s) {
    Mem own;
    mem_open(&own);
    const Tris tris = as_tris(&own, r, f);
    Tri3s at = {0};
    SIZED(&own, at, tris.n);
    for (size_t i = 0; i < tris.n; i++) for (int k = 0; k < 3; k++) AT(at, i).p[k] = AT(r->p, AT(tris, i).v[k]);
    const Bvh tree = bvh_new(&own, at, r->threads);
    Pulling w = {.of = s, .tris = &tris, .tree = &tree, .far = f->size / 8.f};
    SIZED(&own, w.to, s->n);
    share(s->n, PIECE, r->threads, pull, &w);
    V3s sum = {0};
    SIZED(&own, sum, r->p.n);
    FILL(sum, v3(0.f, 0.f, 0.f));
    Floats much = zeroes(&own, r->p.n);
    for (size_t i = 0; i < w.to.n; i++) {
        const Pull *x = &AT(w.to, i);
        if (!x->is) continue;
        for (int k = 0; k < 3; k++) { const float b = x->s.c[k]; AT(sum, x->t.v[k]) = add(AT(sum, x->t.v[k]), mul(x->off, b)); AT(much, x->t.v[k]) += b; }
    }
    for (size_t i = 0; i < r->p.n; i++) {
        if (!(AT(much, i) > 0.f)) continue;
        V3 d = mul(AT(sum, i), 1.5f / (AT(much, i) + .5f));
        const V3 n = AT(r->n, i);
        const Ids *line = &AT(r->line, i);
        if (AT(r->held, i)) d = mul(d, 1.f);
        else if (!line->n) d = mul(n, dot(d, n));
        else if (line->n == 2) { const V3 t = unit(sub(AT(r->p, line->p[1]), AT(r->p, line->p[0]))); d = sub(d, mul(t, dot(d, t))); }
        const float l = len(d), most_ = AT(r->size, i) * .12f;
        if (l > most_) d = mul(d, most_ / l);
        AT(r->p, i) = add(AT(r->p, i), d);
    }
    retopo_snap(r, f);
    mem_close(&own);
}
// ---- faces that lie the wrong way up
/// The worst corner of the faces round a point, were it at `p`: its sine as the skin is looked down on, 1 square, below 0 turned over.
static float worst_corner(const RetopoRows *r, uint32_t v, V3 p) {
    const Ids *l = &AT(r->of, v);
    float worst = 1.f;
    for (size_t i = 0; i < l->n; i++) {
        const RetopoFace q = AT(r->faces, l->p[i]);
        const int n = retopo_sides(q);
        V3 at[4], up = v3(0.f, 0.f, 0.f);
        for (int k = 0; k < n; k++) { at[k] = q.v[k] == v ? p : AT(r->p, q.v[k]); up = add(up, AT(r->up, q.v[k])); }
        up = unit(up);
        for (int k = 0; k < n; k++) {
            const V3 a = sub(at[(k + 1) % n], at[k]), b = sub(at[(k + n - 1) % n], at[k]);
            const float s = dot(cross(a, b), up) / mostf(len(a) * len(b), 1e-30f);
            worst = leastf(worst, s);
        }
    }
    return worst;
}
/// Points with such a corner tried at a few places on the skin, or on their line, and left at the best.
static void righted(RetopoRows *r, const RetopoForm *f) {
    for (int turn = 0; turn < 12; turn++) {
        bool any = false;
        for (uint32_t v = 0; v < r->p.n; v++) {
            const Ids *l = &AT(r->of, v), *line = &AT(r->line, v);
            if (!l->n || AT(r->held, v)) continue;
            const V3 p = AT(r->p, v);
            const float had = worst_corner(r, v, p);
            if (had > .2f) continue;
            V3 near = v3(0.f, 0.f, 0.f), wide_ = near;
            float many = 0.f, all = 0.f;
            for (size_t i = 0; i < l->n; i++) {
                const RetopoFace q = AT(r->faces, l->p[i]);
                const int n = retopo_sides(q);
                for (int k = 0; k < n; k++) {
                    if (q.v[k] == v) continue;
                    wide_ = add(wide_, AT(r->p, q.v[k]));
                    all += 1.f;
                    if (q.v[(k + 1) % n] == v || q.v[(k + n - 1) % n] == v) { near = add(near, AT(r->p, q.v[k])); many += 1.f; }
                }
            }
            near = mul(near, 1.f / many);
            wide_ = mul(wide_, 1.f / all);
            V3 best = p;
            float is = had;
            for (int k = 0; k < 7; k++) {
                V3 q = k == 0 ? near : k == 1 ? wide_ : k == 2 ? lerp(p, near, .5f) : k == 3 ? lerp(p, wide_, .5f) : k == 4 ? sub(mul(near, 1.6f), mul(p, .6f)) : k == 5 ? lerp(near, wide_, 2.f) : lerp(p, near, .25f);
                Near n;
                if (line->n) {
                    if (line->n != 2) break;
                    q = lerp(AT(r->p, line->p[0]), AT(r->p, line->p[1]), (float)(k + 1) / 8.f);
                    if (bvh_nearest(&r->rails, q, AT(r->size, v) * 4.f, &n)) q = n.at;
                } else if (retopo_on_skin(f, q, AT(r->up, v), AT(r->size, v) * 4.f, &n)) q = n.at;
                const float s = worst_corner(r, v, q);
                if (s > is + .02f) { is = s; best = q; }
            }
            if (is > had) { AT(r->p, v) = best; any = true; }
        }
        retopo_snap(r, f);
        if (!any) break;
    }
}
static Samples samples_for(const RetopoRows *r, const RetopoForm *f) { const size_t n = r->faces.n * 16; return samples_of(r->mem, f, n < 6000 ? 6000 : n > 400000 ? 400000 : n); }
void retopo_refit(RetopoRows *r, const RetopoForm *f) {
    const Samples s = samples_for(r, f);
    looked(r);
    for (int t = 0; t < 6; t++) { nearer(r, f, &s); looked(r); }
    righted(r, f);
    unturned(r, f);
}
void retopo_settle(RetopoRows *r, const RetopoForm *f) {
    eased(r, f, .5f, 14, true);
    righted(r, f);
    looked(r);
    const Samples s = samples_for(r, f);
    for (int t = 0; t < 12; t++) {
        nearer(r, f, &s);
        if (t < 8) { eased(r, f, .1f, 1, false); looked(r); }
        if (t == 5) { righted(r, f); unturned(r, f); for (int k = 0; k < 3 && let_go(r, f); k++) { eased(r, f, .3f, 2, true); righted(r, f); unturned(r, f); } }
    }
    righted(r, f);
    unturned(r, f);
}
void retopo_untangle(RetopoRows *r, const RetopoForm *f, size_t most_) {
    for (int turn = 0; turn < 4 && most_; turn++) {
        Looking w = {.r = r, .f = f, .is = flags(r->mem, r->faces.n), .from = .5f};
        share(r->faces.n, PIECE, r->threads, look_over, &w);
        bool any = false;
        for (uint32_t i = 0; i < r->faces.n && most_; i++) {
            if (!AT(w.is, i) || AT(r->faces, i).v[0] == NONE) continue;
            // A face of three has none to close: the one of four beside it that goes takes the fold along.
            uint32_t at = i;
            if (retopo_sides(AT(r->faces, i)) == 3) {
                at = NONE;
                for (int k = 0; k < 3 && at == NONE; k++) { const Ids *l = &AT(r->of, AT(r->faces, i).v[k]); for (size_t j = 0; j < l->n && at == NONE; j++) if (AT(w.is, l->p[j]) && retopo_sides(AT(r->faces, l->p[j])) == 4) at = l->p[j]; }
                if (at == NONE) continue;
            }
            if (!retopo_close(r, at)) continue;
            AT(w.is, at) = 0;
            most_--;
            any = true;
        }
        if (!any) break;
        looked(r);
        righted(r, f);
        unturned(r, f);
    }
}

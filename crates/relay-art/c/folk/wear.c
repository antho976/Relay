// One over another: whoever wears a shirt, a vest and a coat that were each cut and hung by themselves has the shirt pressed flat where the vest lies
// on it and the vest under the coat, with no cloth coming through another, and no triangle under them that nobody ever sees.
#include <float.h>
#include "folk/in.h"

#define APART 0.0022f                                               /* how far one cloth lies under the next, metres */
typedef struct { Wide tree; bool is; } Shell;
typedef struct { FolkLayers *all; const Shell *shells; size_t own; V3s out; uint8_t *hid; V3 *deep; float *over; } Wearing;

/// From the skin outward through a point of a cloth: which way that is, and from where.
static V3 outward(const FolkLayer *l, size_t v, V3 *from, float *far) {
    const V3 p = AT(l->at, v), up = AT(l->up, v);
    if (l->skin) { *from = sub(p, mul(up, 0.025f)); *far = 0.025f; return up; }
    V3 q = AT(l->under, v), d = sub(p, q); float n = len(d);
    // Right on the skin there is no telling by the two places alone.
    if (n < 0.004f || dot(d, up) < 0.1f * n) { q = sub(p, mul(up, 0.012f)); d = up; n = 0.012f; } else d = mul(d, 1.f / n);
    *from = q; *far = n;
    return d;
}
/// How far under the innermost cloth over it a place of this one has to go to lie below that; 0 where nothing is over it.
static float too_far(const Wearing *w, V3 q, V3 d, float far) {
    float in = far; Hit hit;
    // What stands out through the one over it, by less than a cloth ever stands off a body there, goes back under it.
    for (size_t k = w->own + 1; k < w->all->n; k++) if (w->shells[k].is && wide_ray(&w->shells[k].tree, q, d, far + APART, &hit) && hit.t - APART < in) in = hit.t - APART;
    return far - in;
}
#define SAGS 0.03f                                                  /* and how deep one is looked for in the other, along the way it faces */
/// Which way the triangle of a cloth that a ray met faces.
static V3 faces_way(const FolkLayer *l, uint32_t t) { const uint32_t *v = AT(l->tris, t).v; return unit(cross(sub(AT(l->at, v[1]), AT(l->at, v[0])), sub(AT(l->at, v[2]), AT(l->at, v[0])))); }
/// Where a place of a cloth goes to lie under all that is worn over it: along the way out from the skin, and then, for a skirt that spans from leg to
/// leg, along the way it faces itself.
static V3 beneath(const Wearing *w, V3 q, V3 d, float far, V3 up) {
    const bool skin = w->all->p[w->own].skin; const float by = too_far(w, q, d, far); V3 p = add(q, mul(d, by > 0.f ? mostf(far - by, skin ? far - 0.007f : 0.0006f) : far)); float deep = 0.f; Hit hit;
    if (skin) return p;
    for (size_t k = w->own + 1; k < w->all->n; k++) if (w->shells[k].is && wide_ray(&w->shells[k].tree, add(p, mul(up, APART)), mul(up, -1.f), SAGS, &hit) && dot(faces_way(&w->all->p[k], hit.tri), up) > 0.3f) deep = mostf(deep, hit.t);
    return add(p, mul(up, -deep));
}
static void press_some(void *of, size_t from, size_t to) {
    Wearing *w = of; const FolkLayer *l = &w->all->p[w->own];
    for (size_t v = from; v < to; v++) { V3 q; float far; const V3 d = outward(l, v, &q, &far); w->out.p[v] = beneath(w, q, d, far, l->up.p[v]); }
}
/// The same of places within its triangles, that come through though none of their three points does: by how much each has to go.
static const float WITHIN[4][3] = {{.5f, .5f, 0.f}, {0.f, .5f, .5f}, {.5f, 0.f, .5f}, {.334f, .333f, .333f}};
static void bulge_some(void *of, size_t from, size_t to) {
    Wearing *w = of; const FolkLayer *l = &w->all->p[w->own];
    for (size_t t = from; t < to; t++) {
        V3 q[3], d[3]; float far[3];
        for (int k = 0; k < 3; k++) d[k] = outward(l, l->tris.p[t].v[k], &q[k], &far[k]);
        for (int i = 0; i < 4; i++) {
            V3 a = {{0}}, b = {{0}}, up = {{0}};
            for (int k = 0; k < 3; k++) { a = add(a, mul(q[k], WITHIN[i][k])); b = add(b, mul(add(q[k], mul(d[k], far[k])), WITHIN[i][k])); up = add(up, mul(l->up.p[l->tris.p[t].v[k]], WITHIN[i][k])); }
            const V3 way = sub(b, a); const float n = len(way);
            w->deep[4 * t + (size_t)i] = n > 1e-5f && len(up) > 0.1f ? sub(beneath(w, a, mul(way, 1.f / n), n, unit(up)), b) : v3(0.f, 0.f, 0.f);
        }
    }
}
/// An outer cloth that sags between two points of the one under it goes up onto that, by no more than it is thick with folds.
static void raise_some(void *of, size_t from, size_t to) {
    Wearing *w = of; const FolkLayer *l = &w->all->p[w->own];
    for (size_t v = from; v < to; v++) {
        const V3 p = l->at.p[v], up = l->up.p[v]; float out = 0.f; Hit hit;
        for (size_t k = 0; k < w->own; k++) if (w->shells[k].is && wide_ray(&w->shells[k].tree, add(p, mul(up, -APART)), up, 0.022f, &hit) && dot(faces_way(&w->all->p[k], hit.tri), up) > 0.3f) out = mostf(out, hit.t);
        w->out.p[v] = add(p, mul(up, out));
    }
}
/// How far hair goes out from a place to lie on the last cloth it is under, from that one's own side of it, not in it.
static float lifted(const Wearing *w, V3 p, V3 d) {
    float out = 0.f; Hit hit;
    // The way it faces itself: hair behind a shoulder goes back, not out over the arm. Of a skull only as much as another skull was flatter there.
    for (size_t k = 0; k < w->own; k++) {
        const bool skin = w->all->p[k].skin; const float from = skin ? 0.001f : 0.004f;
        if (w->shells[k].is && wide_ray(&w->shells[k].tree, add(p, mul(d, -from)), d, skin || w->all->p[w->own].beard ? 0.018f : 0.06f, &hit) && dot(faces_way(&w->all->p[k], hit.tri), d) > 0.1f) out = mostf(out, hit.t + (skin ? 0.001f : 0.f));
    }
    return out;
}
static void lift_some(void *of, size_t from, size_t to) {
    Wearing *w = of; const FolkLayer *l = &w->all->p[w->own];
    for (size_t v = from; v < to; v++) { const V3 d = l->up.p[v]; w->out.p[v] = add(l->at.p[v], mul(d, lifted(w, l->at.p[v], d))); }
}
static void lift_within(void *of, size_t from, size_t to) {
    Wearing *w = of; const FolkLayer *l = &w->all->p[w->own];
    for (size_t t = from; t < to; t++) {
        for (int i = 0; i < 4; i++) {
            V3 p = {{0}}, way = {{0}};
            for (int k = 0; k < 3; k++) { p = add(p, mul(l->at.p[l->tris.p[t].v[k]], WITHIN[i][k])); way = add(way, mul(l->up.p[l->tris.p[t].v[k]], WITHIN[i][k])); }
            w->deep[4 * t + (size_t)i] = len(way) > 0.1f ? mul(unit(way), lifted(w, p, unit(way))) : v3(0.f, 0.f, 0.f);
        }
    }
}
/// Each point goes as far as the worst place of any triangle it is in needs.
static void with_worst(Mem *m, FolkLayer *l, const V3 *deep) {
    V3s by = {0};
    SIZED(m, by, l->at.n);
    FILL(by, v3(0.f, 0.f, 0.f));
    for (size_t t = 0; t < l->tris.n; t++) for (int k = 0; k < 4; k++) for (int j = 0; j < 3; j++) if (WITHIN[k][j] > 0.f) { V3 *x = &by.p[l->tris.p[t].v[j]]; const V3 to = deep[4 * t + (size_t)k]; if (dot(to, to) > dot(*x, *x)) *x = to; }
    // Both sides of a seam alike.
    for (size_t v = 0; v < l->at.n; v++) { V3 *x = &by.p[AT(l->sewn, v)]; if (dot(by.p[v], by.p[v]) > dot(*x, *x)) *x = by.p[v]; }
    for (size_t v = 0; v < l->at.n; v++) l->at.p[v] = add(l->at.p[v], by.p[l->sewn.p[v]]);
}
/// Whether somebody outside could ever see a place: he could, if one of the ways out of it is free of all that is worn over it.
static void cover_some(void *of, size_t from, size_t to) {
    Wearing *w = of; const FolkLayer *l = &w->all->p[w->own];
    for (size_t v = from; v < to; v++) {
        // Out of the skin from a little under it: a toe that comes out through a boot by less than that is in it. Out of a cloth from half way to the
        // skin: a fold of a shirt that comes out through a sleeve is one that belongs under it.
        V3 q; float far; const V3 d = outward(l, v, &q, &far), n = l->skin ? l->up.p[v] : d, o = l->skin ? add(l->at.p[v], mul(n, -leastf(l->in.p[v], 0.03f))) : l->hair ? add(l->at.p[v], mul(n, -0.001f)) : add(q, mul(d, far * 0.45f));
        const V3 x = unit(cross(n, fabsf(n.c[2]) < 0.8f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), y = cross(n, x); int free_ = 0; const int few = l->skin ? 1 : 3;      // one or two ways out are the gap at a waist, up which nobody looks
        for (int i = 0; i < 25 && free_ < 15; i++) {
            // Straight out, and eight ways round at each of three slants: under a hem one looks up at a slant.
            static const float UP[3] = {0.72f, 0.42f, 0.17f}, ROUND[8][2] = {{1.f, 0.f}, {.707f, .707f}, {0.f, 1.f}, {-.707f, .707f}, {-1.f, 0.f}, {-.707f, -.707f}, {0.f, -1.f}, {.707f, -.707f}};
            const float up = i ? UP[(i - 1) / 8] : 1.f, side = sqrtf(1.f - up * up); const V3 a = add(mul(n, up), add(mul(x, side * ROUND[(i + 7) % 8][0]), mul(y, side * ROUND[(i + 7) % 8][1]))); bool one = a.c[2] < -0.45f;      // up a skirt nobody looks
            for (size_t k = w->own + 1; k < w->all->n && !one; k++) { Hit hit; one = w->shells[k].is && wide_ray(&w->shells[k].tree, o, a, 0.40f, &hit); }
            free_ += !one;
        }
        w->over[v] = withinf(1.3f - (float)free_ / 10.f, 0.f, 1.f);
        w->hid[v] = free_ <= few || (l->skin && l->in.p[v] == FLT_MAX);
    }
}
// ---- which bones it goes with
typedef struct { FolkLayers *all; const Shell *shells; size_t own; const float *over; Hang *out; const Flags *limb; float top; } Hanging;
/// What a place of a layer hangs on.
static void hangs_at(const FolkLayer *l, uint32_t t, V3 p, float by, Share *w, size_t *n) {
    const uint32_t *v = AT(l->tris, t).v; const Tri3 x = {{AT(l->at, v[0]), AT(l->at, v[1]), AT(l->at, v[2])}}; const V3 e = sub(x.p[1], x.p[0]), g = sub(x.p[2], x.p[0]), q = sub(p, x.p[0]);
    const float ee = dot(e, e), eg = dot(e, g), gg = dot(g, g), qe = dot(q, e), qg = dot(q, g), all = ee * gg - eg * eg, b = all > 1e-14f ? withinf((gg * qe - eg * qg) / all, 0.f, 1.f) : 0.f, c = all > 1e-14f ? withinf((ee * qg - eg * qe) / all, 0.f, 1.f - b) : 0.f, s[3] = {1.f - b - c, b, c};
    for (int k = 0; k < 3; k++) for (int j = 0; j < HANGS; j++) { const Share h = AT(l->hang, v[k]).c[j]; if (h.by > 0.f && s[k] > 0.f) w[(*n)++] = (Share){h.bone, h.by * s[k] * by}; }
}
static Hang summed(Share *w, size_t n) {
    Share o[HANGS * 4]; size_t many = 0;
    for (size_t i = 0; i < n; i++) { size_t k = 0; while (k < many && o[k].bone != w[i].bone) k++; if (k < many) o[k].by += w[i].by; else o[many++] = w[i]; }
    return rig_hang_on((Shares){o, many, HANGS * 4}, 4);
}
/// A cloth under another moves as that does, all the more the less it shows: trousers under a coat go with the coat, not through it. Hair goes with
/// the cloth it lies on.
static void hang_some(void *of, size_t from, size_t to) {
    const Hanging *w = of; const FolkLayer *l = &w->all->p[w->own];
    for (size_t v = from; v < to; v++) {
        float by = l->hair ? 1.f : w->over[v], near = l->hair ? 0.075f : 0.12f; const FolkLayer *on = NULL; uint32_t tri = 0; Hit hit; V3 q; float far; const V3 p = l->at.p[v], d = l->hair ? mul(l->up.p[v], -1.f) : outward(l, v, &q, &far);
        w->out[v] = AT(l->hang, v);
        if (!(by > 0.f) || l->beard) continue;
        for (size_t k = l->hair ? 1 : w->own + 1; k < (l->hair ? w->own : w->all->n); k++) {
            if (!w->shells[k].is || !wide_ray(&w->shells[k].tree, add(p, mul(d, -0.004f)), d, near, &hit) || !((dot(faces_way(&w->all->p[k], hit.tri), d) > 0.f) == !l->hair)) continue;
            near = hit.t; on = &w->all->p[k]; tri = hit.tri;
        }
        if (!on) continue;
        // What stands far off, a skirt round a leg, does not take it along, nor does what hangs on quite other bones: a plate on a sleeve, the
        // other leg's side of a coat.
        if (l->hair) by = withinf(1.25f - near / 0.06f, 0.f, 1.f);
        else {
            Share other[HANGS * 4]; size_t k = 0; float same = 0.f;
            hangs_at(on, tri, add(p, mul(d, near - 0.004f)), 1.f, other, &k);
            const Hang whole_ = summed(other, k);
            for (int j = 0; j < HANGS; j++) for (int i = 0; i < HANGS; i++) if (whole_.c[j].by > 0.f && l->hang.p[v].c[i].by > 0.f && whole_.c[j].bone == l->hang.p[v].c[i].bone) same += leastf(whole_.c[j].by, l->hang.p[v].c[i].by);
            // At the hips a skirt's own bones are as good as those of the hips and the legs; further down they go with neither leg.
            float mine = 0.f, its = 0.f; const float down = withinf((p.c[2] - w->top + 0.16f) / 0.08f, 0.f, 1.f);
            for (int j = 0; j < HANGS; j++) { const uint8_t a = AT(*w->limb, l->hang.p[v].c[j].bone), b = AT(*w->limb, whole_.c[j].bone); if (l->hang.p[v].c[j].by > 0.f && (a == FOLK_LEFT || a == FOLK_RIGHT || a == FOLK_HIPS)) mine += l->hang.p[v].c[j].by; if (whole_.c[j].by > 0.f && (b == FOLK_SKIRT_TOP || b == FOLK_HIPS)) its += whole_.c[j].by; }
            same = mostf(same, leastf(mine, its) * down);
            by *= withinf((p.c[2] > w->top ? 0.12f - near : 0.07f - near) / 0.03f, 0.f, 1.f) * withinf(same / 0.3f, 0.f, 1.f);
        }
        Share s[HANGS * 4]; size_t n = 0;
        for (int j = 0; j < HANGS; j++) if (l->hang.p[v].c[j].by > 0.f) s[n++] = (Share){l->hang.p[v].c[j].bone, l->hang.p[v].c[j].by * (1.f - by)};
        hangs_at(on, tri, add(p, mul(d, near - 0.004f)), by, s, &n);
        w->out[v] = summed(s, n);
    }
}
/// What it took from what lies over it, evened out over the cloth: two points beside each other that went with different things would tear it.
static void evened(Mem *m, const FolkLayer *l, const Hangs *was, Hangs *now, size_t bones) {
    const size_t n = l->at.n; Floats off = {0}, next = {0}; Ids many = {0}; Flags any = {0};
    SIZED(m, off, n * bones); FILL(off, 0.f); SIZED(m, any, n); FILL(any, 0); SIZED(m, many, n); FILL(many, 0);
    for (size_t v = 0; v < n; v++) for (int k = 0; k < HANGS; k++) { const Share a = AT(*was, v).c[k], b = AT(*now, v).c[k]; if (a.by > 0.f) AT(off, v * bones + a.bone) -= a.by; if (b.by > 0.f) AT(off, v * bones + b.bone) += b.by; }
    for (size_t t = 0; t < l->tris.n; t++) for (int k = 0; k < 3; k++) many.p[AT(l->sewn, l->tris.p[t].v[k])] += 2;
    SIZED(m, next, n * bones);
    for (int round = 0; round < 8; round++) {
        FILL(next, 0.f);
        for (size_t t = 0; t < l->tris.n; t++) for (int k = 0; k < 3; k++) {
            const size_t a = l->sewn.p[l->tris.p[t].v[k]], b = l->sewn.p[l->tris.p[t].v[(k + 1) % 3]]; float *x = &AT(next, a * bones), *y = &AT(next, b * bones); const float *p = &AT(off, a * bones), *q = &AT(off, b * bones);
            for (size_t j = 0; j < bones; j++) { x[j] += q[j]; y[j] += p[j]; }
        }
        for (size_t v = 0; v < n; v++) if (l->sewn.p[v] == v && many.p[v]) for (size_t j = 0; j < bones; j++) off.p[v * bones + j] = 0.4f * off.p[v * bones + j] + 0.6f * next.p[v * bones + j] / (float)many.p[v];
    }
    for (size_t v = 0; v < n; v++) {
        const size_t s = l->sewn.p[v]; Shares w = {0};
        for (size_t j = 0; j < bones; j++) { float by = off.p[s * bones + j]; for (int k = 0; k < HANGS; k++) if (was->p[s].c[k].by > 0.f && was->p[s].c[k].bone == j) by += was->p[s].c[k].by; if (by > 2e-3f) PUSH(m, w, ((Share){(uint16_t)j, by})); }
        if (w.n) now->p[v] = rig_hang_on(w, 6);
    }
}
void folk_worn(Mem *m, FolkLayers *all, const Flags *limb, float top, unsigned threads) {
    Mem own; size_t cap = 0, cap2 = 0; Shell *shells; float **over;
    mem_open(&own);
    shells = mem_grow(&own, NULL, &cap, all->n + 1, sizeof *shells);
    over = mem_grow(&own, NULL, &cap2, all->n + 1, sizeof *over);
    for (size_t i = 0; i < all->n; i++) over[i] = NULL;
#define SHELL(i) do { const FolkLayer *l_ = &all->p[i]; Ids c_ = {0}; for (size_t t_ = 0; t_ < l_->tris.n; t_++) for (int k_ = 0; k_ < 3; k_++) PUSH(&own, c_, l_->tris.p[t_].v[k_]); shells[i] = (Shell){bvh_wide_over(&own, mesh_tri3s(&own, l_->at, c_), threads), l_->tris.n > 0}; } while (0)
    for (size_t i = 0; i < all->n; i++) if (!all->p[i].hair) SHELL(i);
    V3s bare = {0};
    if (all->n && all->p[0].skin) bare = COPY_OF(&own, all->p[0].at);
    for (int round = 0; round < 3; round++) {
        // From the outside in each goes under what is over it; from the inside out what still sags into another goes up.
        for (size_t i = all->n; i-- > 0;) {
            FolkLayer *l = &all->p[i];
            if (l->hair || i + 1 == all->n || !l->at.n) continue;
            Wearing w = {.all = all, .shells = shells, .own = i};
            SIZED(m, w.out, l->at.n);
            share(l->at.n, 128, threads, press_some, &w);
            l->at = w.out;
            // Its triangles too: the points of each go as much deeper as the worst of it needs.
            size_t c = 0;
            w.deep = mem_grow(&own, NULL, &c, l->tris.n * 4 + 1, sizeof *w.deep);
            share(l->tris.n, 64, threads, bulge_some, &w);
            with_worst(&own, l, w.deep);
            // Skin gives way by so much and no more, and a face not at all: its lids and lips are folds, and what faces into one is under nothing.
            if (l->skin) for (size_t v = 0; v < l->at.n; v++) { const V3 by = sub(l->at.p[v], AT(bare, v)); const float far = len(by), most_ = AT(l->face, v) ? 0.f : 0.007f; if (far > most_) l->at.p[v] = add(bare.p[v], mul(by, most_ / far)); }
            SHELL(i);
        }
        for (size_t i = 1; i < all->n; i++) {
            FolkLayer *l = &all->p[i];
            if (l->hair || !l->at.n) continue;
            Wearing w = {.all = all, .shells = shells, .own = i};
            SIZED(m, w.out, l->at.n);
            share(l->at.n, 128, threads, raise_some, &w);
            l->at = w.out;
            SHELL(i);
        }
    }
    for (size_t i = 0; i < all->n; i++) {
        FolkLayer *l = &all->p[i];
        if (!l->hair || !l->at.n) continue;
        Wearing w = {.all = all, .shells = shells, .own = i}; const V3s was = l->at;
        SIZED(m, w.out, l->at.n);
        share(l->at.n, 128, threads, lift_some, &w);
        l->at = w.out;
        size_t c = 0;
        w.deep = mem_grow(&own, NULL, &c, l->tris.n * 4 + 1, sizeof *w.deep);
        for (int round = 0; round < 2; round++) { share(l->tris.n, 64, threads, lift_within, &w); with_worst(&own, l, w.deep); }
        SIZED(m, l->gone, l->at.n);
        for (size_t v = 0; v < l->at.n; v++) l->gone.p[v] = len(sub(l->at.p[v], was.p[v]));
        // In front and at the sides, from the chin down, what fills hair out would be drawn over the shoulders as a sheet: there are its strips alone.
        float top = -FLT_MAX, mid = 0.f; size_t many = 0;
        for (size_t v = 0; v < was.n; v++) top = mostf(top, was.p[v].c[2]);
        for (size_t v = 0; v < was.n; v++) if (was.p[v].c[2] > top - 0.08f) { mid += was.p[v].c[1]; many++; }
        mid /= (float)(many ? many : 1);
        for (size_t t = l->mop; t < l->tris.n; t++) {
            const uint32_t *v = l->tris.p[t].v; float gone = 0.f, wide_ = 0.f, low = FLT_MAX, back = FLT_MAX;
            for (int k = 0; k < 3; k++) { const V3 a = was.p[v[k]]; gone = mostf(gone, l->gone.p[v[k]]); low = leastf(low, a.c[2]); back = leastf(back, a.c[1]); wide_ = mostf(wide_, len(sub(l->at.p[v[k]], l->at.p[v[(k + 1) % 3]])) / mostf(len(sub(a, was.p[v[(k + 1) % 3]])), 1e-3f)); }
            if ((low < top - 0.2f && back < mid + 0.05f && gone > 0.003f) || wide_ > 1.6f) PUSH(m, l->sheets, (uint32_t)t);
        }
        // And under a hat.
        V3s next = {0};
        SIZED(m, next, l->at.n);
        w.out = next;
        share(l->at.n, 128, threads, press_some, &w);
        l->at = next;
    }
    for (size_t i = 0; i < all->n; i++) {
        FolkLayer *l = &all->p[i]; size_t c = 0;
        l->keep = (Flags){0};
        SIZED(m, l->keep, l->tris.n);
        FILL(l->keep, 1);
        // The side of a head of hair that lies on a coat was lifted onto it with the rest: it is in the hair now, and crumpled.
        for (size_t t = 0; l->hair && t < l->tris.n; t++) { const uint32_t *v = l->tris.p[t].v; const V3 up = add(add(l->up.p[v[0]], l->up.p[v[1]]), l->up.p[v[2]]); const float gone = l->gone.n ? leastf(leastf(l->gone.p[v[0]], l->gone.p[v[1]]), l->gone.p[v[2]]) : 0.f;
            // And on top of a shoulder it would lie as a flap: there are its strips alone.
            if (t >= l->mop && ((len(up) > 0.5f && dot(faces_way(l, (uint32_t)t), unit(up)) < 0.35f) || (gone > 0.006f && fabsf(faces_way(l, (uint32_t)t).c[2]) > 0.45f))) l->keep.p[t] = 0; }
        for (size_t k = 0; k < l->sheets.n; k++) l->keep.p[l->sheets.p[k]] = 0;
        if (i + 1 == all->n || !l->at.n) continue;
        // What is tucked in at a waist ends a hand's breadth further down: below a crotch a shirt would hang out between the legs of the trousers.
        float tucked = -FLT_MAX, mine = -FLT_MAX;
        for (size_t v = 0; v < l->at.n; v++) mine = mostf(mine, l->at.p[v].c[2]);
        for (size_t k = i + 1; k < all->n && !l->skin && !l->hair; k++) if (all->p[k].waist && all->p[k].at.n) { float high = -FLT_MAX; for (size_t v = 0; v < all->p[k].at.n; v++) high = mostf(high, all->p[k].at.p[v].c[2]); if (mine > high + 0.1f) tucked = mostf(tucked, high - 0.09f); }
        uint8_t *hid = mem_grow(&own, NULL, &c, l->at.n, 1); size_t c3 = 0; over[i] = mem_grow(&own, NULL, &c3, l->at.n, sizeof *over[i]);
        Wearing w = {.all = all, .shells = shells, .own = i, .hid = hid, .over = over[i]};
        share(l->at.n, 64, threads, cover_some, &w);
        // One triangle further than what shows stays: cloth moves on what is under it.
        size_t c2 = 0; uint8_t *near = mem_grow(&own, NULL, &c2, l->at.n, 1);
        memset(near, 0, l->at.n);
        for (size_t t = 0; t < l->tris.n; t++) { const uint32_t *v = l->tris.p[t].v; for (int k = 0; k < 3; k++) if (!hid[v[k]]) near[v[0]] = near[v[1]] = near[v[2]] = 1; }
        // And one further in, for into a cut one could see, or past the rim of a plate as an arm moves; and what a hem swings over, or is drawn up from, stays for as far as it does.
        float hem = -FLT_MAX;
        for (size_t k = i + 1; k < all->n; k++) if (all->p[k].round) { float low = FLT_MAX; for (size_t v = 0; v < all->p[k].at.n; v++) low = leastf(low, all->p[k].at.p[v].c[2]); hem = mostf(hem, low + 0.17f); }
        if (!l->hair) {
            size_t c4 = 0; uint8_t *more = mem_grow(&own, NULL, &c4, l->at.n, 1);
            memcpy(more, near, l->at.n);
            for (size_t t = 0; t < l->tris.n; t++) { const uint32_t *v = l->tris.p[t].v; if (near[v[0]] || near[v[1]] || near[v[2]]) more[v[0]] = more[v[1]] = more[v[2]] = 1; }
            memcpy(near, more, l->at.n);
        }
        for (size_t v = 0; v < l->at.n; v++) if (l->at.p[v].c[2] < hem && l->at.p[v].c[2] > hem - 0.25f) near[v] = 1;
        for (size_t t = 0; t < l->tris.n; t++) { const uint32_t *v = l->tris.p[t].v; l->keep.p[t] &= (near[v[0]] || near[v[1]] || near[v[2]]) && (l->at.p[v[0]].c[2] > tucked || l->at.p[v[1]].c[2] > tucked || l->at.p[v[2]].c[2] > tucked); for (int k = 0; k < 3; k++) if (l->skin && l->in.p[v[k]] == FLT_MAX) l->keep.p[t] = 0; }
        // What is left of it under there lies deeper still, so that none of it comes through by a hair's breadth.
        for (size_t v = 0; v < l->at.n; v++) if (hid[v]) { V3 q; float far; const V3 d = outward(l, v, &q, &far); l->at.p[v] = add(l->at.p[v], mul(d, l->skin ? -0.004f : -leastf(0.007f, 0.6f * far))); }
    }
    // From the outside in, and then hair, which goes with what is outermost.
    for (size_t k = 0; k < 2 * all->n; k++) {
        const size_t i = k < all->n ? all->n - 1 - k : k - all->n; FolkLayer *l = &all->p[i]; Hangs next = {0};
        if (l->hair != (k >= all->n) || !l->at.n || (!l->hair && !over[i])) continue;
        SIZED(m, next, l->at.n);
        Hanging w = {all, shells, i, over[i], next.p, limb, top};
        share(l->at.n, 64, threads, hang_some, &w);
        for (size_t v = 0; v < next.n; v++) next.p[v] = next.p[AT(l->sewn, v)];
        const Hangs was = l->hang;
        if (limb->n) evened(&own, l, &was, &next, limb->n);
        l->hang = next;
    }
    mem_close(&own);
}

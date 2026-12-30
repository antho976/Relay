// A thing where it was hit. Sheet gives: it goes in, stands up a little round that and is creased, both its sides alike. Wood is pressed in, longer along its
// grain. Of stone, brick and plaster a piece is gone, and of glass all the way through: that is cut, and what it shows is of the inside.
#include "crack/in.h"

typedef struct { D3 at, in, a, b; double r, deep, through; } Hit_;         // `in`: the way in; `a` along the grain, if there is one
LIST(Hit_, Hits_);
typedef struct { const Dented *how; Hits_ all; uint64_t seed; } Blows;
static double smooth_(double from, double to, double x) { const double t = within((x - from) / (to - from), 0., 1.); return t * t * (3. - 2. * t); }

/// Whether an edge is where a blow bends it, and too long to be bent.
static bool bends_here(const void *of, V3 a, V3 b) {
    const Blows *w = of; const D3 p = wide(a), d = dsub(wide(b), p); const double l2 = ddot(d, d);
    for (size_t i = 0; i < w->all.n; i++) {
        const Hit_ *h = &w->all.p[i]; const double t = l2 > 0. ? within(ddot(dsub(h->at, p), d) / l2, 0., 1.) : 0., far = dlen(dsub(dadd(p, dmul(d, t)), h->at));
        if (far < h->r * 1.8) return true;
    }
    return false;
}
/// How far a place goes.
static D3 pressed(const void *of, D3 p) {
    const Blows *w = of; D3 o = d3(0., 0., 0.);
    for (size_t i = 0; i < w->all.n; i++) {
        const Hit_ *h = &w->all.p[i]; const D3 q = dsub(p, h->at); const double x = ddot(q, h->a), y = ddot(q, h->b), under = fabs(ddot(q, h->in)), fades = 1. - smooth_(h->r, h->r * 2.2, under);
        if (fades <= 0.) continue;
        if (w->how->of == CRACK_WOOD) {
            // Longer along the grain, its floor in lines.
            const double u = hypot(x / 1.45, y) / h->r;
            if (u >= 1.) continue;
            const double lines = solid_noise(d3(x / (h->r * 0.8), y / (h->r * 0.09), 0.2), w->seed + i);
            o = dadd(o, dmul(h->in, h->deep * fades * (1. - smooth_(0.62, 1., u)) * (0.9 + 0.22 * lines)));
        } else {
            const double u = hypot(x, y) / h->r;
            if (u >= 1.7) continue;
            const double in = u < 1. ? pow(1. - u * u, 1.6) : 0., up = u > 0.75 ? smooth_(0.75, 1.1, u) * (1. - smooth_(1.1, 1.7, u)) : 0.;
            const double crumple = solid_noise(dmul(p, 2.2 / h->r), w->seed + i) * 0.16 * in;
            o = dadd(o, dmul(h->in, h->deep * fades * (in - 0.07 * up + crumple)));
        }
    }
    return o;
}
static Why bent_in(Mem *mem, const Mesh *m, Blows *w, Mesh *out) {
    double least_ = INFINITY;
    for (size_t i = 0; i < w->all.n; i++) least_ = least(least_, w->all.p[i].r);
    *out = stages_finer(mem, m, least_ / (w->how->of == CRACK_WOOD ? 11. : 8.), bends_here, w);
    for (size_t i = 0; i < out->at.n; i++) {
        const D3 p = wide(out->at.p[i]); D3 by = pressed(w, p);
        // Sheet is bent past its strength: flat between its creases.
        if (w->how->of == CRACK_SHEET) by = dadd(dmul(by, 0.35), dmul(stages_creased(p, least_ * 0.42, pressed, w), 0.65));
        out->at.p[i] = stages_thin(dadd(p, by));
    }
    return NULL;
}

/// What is knocked out: rings about the way in, how deep each place is told by its stuff; over the skin it is wide enough to take all of it.
static Mesh knocked(Mem *m, const Hit_ *h, CrackStuff of, uint64_t seed) {
    const int ROUND = 36, RINGS = 9;
    V3s pts = {0}; Tris tris = {0}; double rim[36];
    for (int k = 0; k < ROUND; k++) {
        const double a = (double)k / ROUND * TAU_; const D3 q = d3(cos(a) * 1.4, sin(a) * 1.4, 0.4);
        rim[k] = 1. + 0.3 * solid_noise(q, seed) + 0.16 * solid_noise(dmul(q, 2.7), seed + 1) + (of == CRACK_PLASTER ? 0.10 : 0.05) * (hash_unit(seed, (uint64_t)k) - 0.5);
        // Glass is left in points between the cracks that ran out.
        if (of == CRACK_GLASS) rim[k] = 0.72 + 0.5 * hash_unit(seed, (uint64_t)(k / 2)) * (k % 2 ? 1. : 0.55);
    }
    const double tall = most(h->r * 0.5, h->deep * 0.5);
#define PLACE(x, y, down) PUSH(m, pts, stages_thin(dadd(h->at, dadd(dadd(dmul(h->a, x), dmul(h->b, y)), dmul(h->in, down)))))
    for (int g = 1; g <= RINGS; g++) for (int k = 0; k < ROUND; k++) {
        const double t = (double)g / RINGS, a = (double)(k + (of == CRACK_GLASS ? 0. : 0.5 * (g % 2))) / ROUND * TAU_, r = h->r * rim[k] * t, x = cos(a) * r, y = sin(a) * r; const D3 q = d3(x / h->r, y / h->r, 0.7);
        double down;
        if (of == CRACK_GLASS) down = h->through;
        else if (of == CRACK_PLASTER) down = g == RINGS ? 0. : h->deep * (1. + 0.14 * solid_noise(dmul(q, 3.), seed + 2));
        else down = h->deep * (pow(most(1. - t * t, 0.), 0.75) * (1. + 0.45 * solid_noise(dmul(q, 1.7), seed + 2)) + 0.16 * solid_noise(dmul(q, 4.5), seed + 3) * (1. - t) + 0.06 * (hash_unit(seed + 4, (uint64_t)(g * ROUND + k)) - 0.5));
        PLACE(x, y, down);
    }
    const uint32_t foot = (uint32_t)pts.n; PLACE(0., 0., of == CRACK_GLASS ? h->through : h->deep * (of == CRACK_PLASTER ? 1. : 1. + 0.4 * solid_noise(d3(0., 0., 1.2), seed + 2)));
    const uint32_t lid = (uint32_t)pts.n;
    for (int k = 0; k < ROUND; k++) { const double a = (double)(k + (of == CRACK_GLASS ? 0. : 0.5 * (RINGS % 2))) / ROUND * TAU_, r = h->r * rim[k] * (of == CRACK_GLASS ? 1. : 1.15); PLACE(cos(a) * r, sin(a) * r, -tall); }
    const uint32_t head = (uint32_t)pts.n; PLACE(0., 0., -tall);
#define FACE3(x, y, z) PUSH(m, tris, ((Tri){{x, y, z}}))
    // `a`, `b` and the way in are right-handed: seen from below they run round.
    for (uint32_t k = 0; k < (uint32_t)ROUND; k++) { const uint32_t n = (k + 1) % (uint32_t)ROUND; FACE3(foot, k, n); FACE3(head, lid + n, lid + k); }
    for (uint32_t g = 0; g < (uint32_t)RINGS; g++) for (uint32_t k = 0; k < (uint32_t)ROUND; k++) {
        const uint32_t n = (k + 1) % (uint32_t)ROUND, p = g * (uint32_t)ROUND + k, q = g * (uint32_t)ROUND + n, r = g + 1 < (uint32_t)RINGS ? p + (uint32_t)ROUND : lid + k, s = g + 1 < (uint32_t)RINGS ? q + (uint32_t)ROUND : lid + n;
        FACE3(p, r, s); FACE3(p, s, q);
    }
    Mesh o = mesh_of_tris(m, pts, tris);
    solid_box_uv(m, &o, 3, 1., (D2){{0., 0.}});
    return o;
}

static Why dent(Mem *mem, Mem *own, const Mesh *m, const Dented *how, unsigned threads, Mesh *out) {
    Mesh all = mesh_triangulate(own, m); Box3 box; Blows w = {.how = how, .seed = stirred(how->seed ^ 0xA24BAED4963EE407u)};
    if (!mesh_box(&all, &box)) return "nothing to hit";
    const double size = dlen(dsub(wide(box.hi), wide(box.lo))), r = how->r > 0. ? how->r : size * 0.07;
    const Bvh tree = bvh_new(own, mesh_tri3s(own, all.at, all.corners), threads); const D3 long_ = dsub(wide(box.hi), wide(box.lo));
    D3 grain = how->grain;
    if (dlen(grain) < 1e-9) { grain = d3(0., 0., 0.); grain.c[long_.c[0] >= long_.c[1] && long_.c[0] >= long_.c[2] ? 0 : long_.c[1] >= long_.c[2] ? 1 : 2] = 1.; }
    for (size_t i = 0; i < how->at.n; i++) {
        Near n;
        if (!bvh_nearest(&tree, stages_thin(how->at.p[i]), INFINITY, &n)) return "nothing to hit";
        Hit_ h = {.at = wide(n.at), .r = r};
        const D3 out_ = stages_long1(wide(face_way(&all, n.tri)));
        h.in = dlen(how->way) > 1e-9 ? stages_long1(how->way) : dmul(out_, -1.);
        // A blow from behind is one from before.
        if (ddot(h.in, out_) > 0.) h.in = dmul(h.in, -1.);
        D3 a = dsub(grain, dmul(h.in, ddot(grain, h.in)));
        if (dlen(a) < 0.2) a = dcross(h.in, fabs(h.in.c[2]) < 0.8 ? d3(0., 0., 1.) : d3(1., 0., 0.));
        h.a = stages_long1(a); h.b = dcross(h.in, h.a);
        static const double DEEP[CRACK_STUFFS] = {[CRACK_GLASS] = 1., [CRACK_WOOD] = 0.16, [CRACK_STONE] = 0.4, [CRACK_BRICK] = 0.5, [CRACK_PLASTER] = 0.12, [CRACK_SHEET] = 0.3};
        h.deep = how->deep > 0. ? how->deep : r * DEEP[how->of];
        // Through this wall and not the next.
        h.through = h.deep;
        if (how->of == CRACK_GLASS) {
            // A round wall falls away from where it was hit: as deep as it goes under all of the hole.
            const double before = r; double most_ = 0.;
            for (int k = 0; k < 25; k++) {
                const double a_ = (double)k / 12. * TAU_, q = k == 24 ? 0. : k < 12 ? r * 0.55 : r * 1.15; const V3 way = stages_thin(h.in); double from = 0.;
                const V3 o = stages_thin(dadd(h.at, dadd(dadd(dmul(h.a, cos(a_) * q), dmul(h.b, sin(a_) * q)), dmul(h.in, -before)))); Hit x;
                if (!bvh_ray(&tree, o, way, INFINITY, &x)) continue;
                from = (double)x.t;
                const V3 past = add(o, mul(way, (float)(from + size * 1e-5)));
                if (bvh_ray(&tree, past, way, INFINITY, &x)) most_ = most(most_, from + (double)x.t - before);
            }
            h.through = most_ + size * 1e-3;
        }
        PUSH(own, w.all, h);
    }
    if (how->of == CRACK_SHEET || how->of == CRACK_WOOD) return bent_in(mem, &all, &w, out);
    Shop *shop = shop_open(own, threads); Body b, tool;
    Why bad = shop_body(shop, m, false, "what is hit", &b);
    for (size_t i = 0; i < w.all.n && !bad; i++) {
        const Mesh k = knocked(own, &w.all.p[i], how->of, w.seed + i * 101);
        bad = shop_body(shop, &k, true, "a blow", &tool);
        if (!bad) b = shop_mix(shop, b, tool, BODY_CUT);
    }
    if (!bad) bad = shop_empty(shop, b) ? "dents() leaves nothing of it: a smaller size=" : shop_mesh(shop, mem, b, out);
    if (bad) bad = solid_why(mem, "%s", bad);
    shop_close(shop);
    return bad;
}
Why crack_dent(Mem *mem, const Mesh *m, const Dented *how, unsigned threads, Mesh *out) {
    Mem own; mem_open(&own);
    Why bad = dent(mem, &own, m, how, threads, out);
    mem_close(&own);
    return bad;
}

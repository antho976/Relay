// What of a body is seen under what it wears, and where it comes through, in every pose it is given: of each point of the first mesh how much of the open
// it sees past the second, and how far it stands out of what lay over it at rest. A maker leaves out what is never seen, and mends where it comes through.
#include "door/door.h"
#include <float.h>

enum { WAYS = 32 };
typedef struct { const ImportArray *j, *w; } Hangs;
typedef struct {
    const V3s *rest[2]; const Hangs *hangs; const Ids *corners; const ImportArray *poses; size_t bones, pose; V3s at[2], out; Bvh *tree, *own; float near_, back; const V3 *ways;
    float *seen, *deep; bool *over; uint32_t *by, *when;
} Worn;
typedef struct { Worn *w; int which; } Bent;
static void bend_some(void *of, size_t from, size_t to) {
    const Bent *b = of;
    const Worn *w = b->w;
    const Hangs *h = &w->hangs[b->which];
    for (size_t i = from; i < to; i++) {
        const V3 p = AT(*w->rest[b->which], i);
        double sum[3] = {0., 0., 0.}, all = 0.;
        for (size_t k = 0; k < 4; k++) {
            const double much = import_at(h->w, i, 0, k);
            if (!(much > 0.)) continue;
            const size_t row = (w->pose - 1) * w->bones + (size_t)import_at(h->j, i, 0, k);
            for (size_t r = 0; r < 3; r++) sum[r] += much * (import_at(w->poses, row, r, 0) * (double)p.c[0] + import_at(w->poses, row, r, 1) * (double)p.c[1] + import_at(w->poses, row, r, 2) * (double)p.c[2] + import_at(w->poses, row, r, 3));
            all += much;
        }
        AT(w->at[b->which], i) = all > 0. ? v3((float)(sum[0] / all), (float)(sum[1] / all), (float)(sum[2] / all)) : p;
    }
}
/// The way each point of the body looks, by the area of the triangles round it.
static void looks_out(const Worn *w) {
    const V3s out = w->out;
    FILL(out, v3(0.f, 0.f, 0.f));
    for (size_t t = 0; t + 2 < w->corners->n; t += 3) {
        const uint32_t *c = &w->corners->p[t];
        const V3 a = AT(w->at[0], c[0]), n = cross(sub(AT(w->at[0], c[1]), a), sub(AT(w->at[0], c[2]), a));
        for (int k = 0; k < 3; k++) AT(out, c[k]) = add(AT(out, c[k]), n);
    }
    for (size_t i = 0; i < out.n; i++) { const float l = len(out.p[i]); out.p[i] = l > 1e-20f ? mul(out.p[i], 1.f / l) : v3(0.f, 0.f, 1.f); }
}
/// Whether its own other side comes before that: the inner side of cloth has its outer side at its back, and only then what lies over both.
static bool behind_itself(const Worn *w, V3 p, V3 n, float before) {
    Hit h;
    return before > 4e-4f && bvh_ray(w->own, add(p, mul(n, -2e-4f)), mul(n, -1.f), before - 2e-4f, &h);
}
static void see_some(void *of, size_t from, size_t to) {
    const Worn *w = of;
    for (size_t i = from; i < to; i++) {
        const V3 p = AT(w->at[0], i), n = AT(w->out, i);
        // Two ways across it: whichever axis it looks along least is no way along it.
        const V3 side = unit(cross(n, fabsf(n.c[0]) < .6f ? v3(1.f, 0.f, 0.f) : v3(0.f, 1.f, 0.f))), up = cross(n, side);
        Hit h;
        const bool above = bvh_ray(w->tree, p, n, w->near_, &h);
        if (!w->pose) w->over[i] = above;
        // At rest what lies a little behind it is what it is to lie under; later what it was under, however far behind it that is by then. Farther at rest it may be the other side of a sleeve.
        if (!above && (w->over[i] || !w->pose) && bvh_ray(w->tree, p, mul(n, -1.f), w->pose ? w->back : w->back * .25f, &h) && !behind_itself(w, p, n, h.t)) {
            w->over[i] = true;
            if (h.t > w->deep[i]) { w->deep[i] = h.t; w->when[i] = (uint32_t)w->pose; w->by[i] = h.tri; }
            continue;
        }
        size_t open = 0;
        for (size_t k = 0; k < WAYS; k++) open += !bvh_meets(w->tree, p, add(mul(n, w->ways[k].c[2]), add(mul(side, w->ways[k].c[0]), mul(up, w->ways[k].c[1]))), 4.f);
        w->seen[i] = mostf(w->seen[i], (float)open / (float)WAYS);
    }
}
static const char *hangs_of(Door *d, size_t i, size_t bones, Hangs *out) {
    const char *why = NULL;
    const size_t points = d->in.p[i].mesh.at.n;
    out->j = door_array(d->m, &d->in.p[i], "j", points, 1, 4, &why);
    out->w = why ? NULL : door_array(d->m, &d->in.p[i], "w", points, 1, 4, &why);
    if (why) return why;
    if (!out->j || !out->w) return "each of the two needs j and w (n, 4): the bones each point hangs on, and how much";
    for (size_t p = 0; p < points; p++) for (size_t k = 0; k < 4; k++) {
        const double b = import_at(out->j, p, 0, k), much = import_at(out->w, p, 0, k);
        if (!(b >= 0. && b < (double)bones) || !(much >= 0. && much < 1e6)) return jot_fmt(d->m, "point %zu hangs on bone %g by %g, and there are %zu bones", p, b, much, bones);
    }
    return NULL;
}
const char *door_worn(Door *d) {
    Mem *m = d->m;
    const Mesh *body = &d->in.p[0].mesh, *over = &d->in.p[1].mesh;
    const double bones = door_real(d, "bones", 0.);
    const ImportArray *poses = door_any(d, "poses");
    const char *why;
    if (!faces_of(body) || !faces_of(over)) return "a body, and something it wears, with points and triangles";
    if (poses && (!(bones >= 1. && bones <= 65535.) || poses->deep != 3 || poses->each != 4 || poses->rows % (size_t)bones || poses->rows / (size_t)bones > 4000)) return "poses is (poses * bones, 3, 4), how each bone has moved from where it rests, 4,000 poses at most, and bones how many there are";
    Hangs hangs[2] = {{0}, {0}};
    const size_t many = poses ? poses->rows / (size_t)bones : 0;
    for (size_t i = 0; many && i < 2; i++) if ((why = hangs_of(d, i, (size_t)bones, &hangs[i]))) return why;
    for (size_t i = 0; many && i < poses->rows; i++) for (size_t k = 0; k < 12; k++) if (!(fabs(import_at(poses, i, k / 4, k % 4)) < 1e6)) return jot_fmt(m, "poses[%zu, %zu, %zu] is no number", i, k / 4, k % 4);
    V3 ways[WAYS];      // as many of them to each part of the half round above it, the flattest seen as little as the eye sees them
    for (size_t k = 0; k < WAYS; k++) {
        const double z = sqrt(((double)k + .5) / (double)WAYS), r = sqrt(1. - z * z), a = (double)k * 2.399963229728653;
        ways[k] = v3((float)(r * cos(a)), (float)(r * sin(a)), (float)z);
    }
    Worn w = {.rest = {&body->at, &over->at}, .hangs = hangs, .corners = &body->corners, .poses = poses, .bones = (size_t)bones, .near_ = (float)door_real(d, "near", .08), .back = (float)door_real(d, "back", .05), .ways = ways};
    const size_t n = body->at.n;
    Floats seen = {0}, deep = {0};
    Ids by = {0}, when = {0};
    LIST(bool, Yes);
    Yes was = {0};
    SIZED(m, seen, n); SIZED(m, deep, n); SIZED(m, by, n); SIZED(m, when, n); SIZED(m, was, n); SIZED(m, w.out, n); SIZED(m, w.at[0], n); SIZED(m, w.at[1], over->at.n);
    for (size_t i = 0; i < n; i++) { seen.p[i] = deep.p[i] = 0.f; by.p[i] = when.p[i] = 0; was.p[i] = false; w.at[0].p[i] = body->at.p[i]; }
    for (size_t i = 0; i < over->at.n; i++) w.at[1].p[i] = over->at.p[i];
    w.seen = seen.p; w.deep = deep.p; w.by = by.p; w.when = when.p; w.over = was.p;
    Tri3s tris = mesh_tri3s(m, w.at[1], over->corners);
    Tri3s skin = mesh_tri3s(m, w.at[0], body->corners);
    Bvh tree = bvh_new(m, tris, d->threads), own = bvh_new(m, skin, d->threads);
    w.tree = &tree;
    w.own = &own;
    for (w.pose = 0; w.pose <= many; w.pose++) {
        if (w.pose) {
            share(n, 2048, d->threads, bend_some, &(Bent){&w, 0});
            share(over->at.n, 2048, d->threads, bend_some, &(Bent){&w, 1});
            for (size_t t = 0; t < tris.n; t++) for (size_t k = 0; k < 3; k++) tris.p[t].p[k] = AT(w.at[1], AT(over->corners, t * 3 + k));
            for (size_t t = 0; t < skin.n; t++) for (size_t k = 0; k < 3; k++) skin.p[t].p[k] = AT(w.at[0], AT(body->corners, t * 3 + k));
            bvh_moved(&tree, tris);
            bvh_moved(&own, skin);
        }
        looks_out(&w);
        share(n, 256, d->threads, see_some, &w);
        if (d->go_on && !d->go_on(d->of)) return "nobody waits for it any more";
    }
    door_give(d, "seen", seen.p, n, 1, 1, 'f', 4);
    door_give(d, "deep", deep.p, n, 1, 1, 'f', 4);
    door_give(d, "by", by.p, n, 1, 1, 'u', 4);
    door_give(d, "when", when.p, n, 1, 1, 'u', 4);
    return NULL;
}

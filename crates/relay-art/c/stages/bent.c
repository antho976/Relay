// Metal does not break as stone does: it is dented where it was hit and crushed by what comes down on it. Its faces are parted first where they are
// too large to bend, each keeping its place on the picture.
#include "stages/in.h"

/// Each edge longer than `most_` is halved, in all faces it is of, until none is.
Mesh stages_finer(Mem *m, const Mesh *of, double most_, bool (*here)(const void *how, V3 a, V3 b), const void *how) {
    Mem own;
    mem_open(&own);
    Mesh now = mesh_triangulate(m, of);
    for (int turn = 0; turn < 7; turn++) {
        Seen half;
        seen_open(&half, &own, faces_of(&now));
        const size_t had = faces_of(&now);
        size_t split = 0;
        V3s at = {0};
        for (size_t i = 0; i < now.at.n; i++) PUSH(m, at, now.at.p[i]);
        for (size_t c = 0; c < had * 3; c++) {
            const uint32_t a = now.corners.p[c], b = now.corners.p[c - c % 3 + (c + 1) % 3];
            if ((double)len(sub(now.at.p[a], now.at.p[b])) <= most_ || (here && !here(how, now.at.p[a], now.at.p[b]))) continue;
            uint32_t *p = solid_seen(&half, a < b ? two(a, b) : two(b, a));
            if (*p == UINT32_MAX) { *p = (uint32_t)at.n; PUSH(m, at, lerp(now.at.p[a], now.at.p[b], 0.5f)); split++; }
        }
        if (!split || at.n > 120000) break;
        const V2s *uv = v2s(&now, "uv");
        Tris t = {0};
        V2s to = {0};
        Ids from = {0};
        for (size_t f = 0; f < had; f++) {
            uint32_t v[3], mid[3];
            V2 u[3] = {{{0.f, 0.f}}, {{0.f, 0.f}}, {{0.f, 0.f}}}, w[3];
            int n = 0;
            for (int k = 0; k < 3; k++) { v[k] = now.corners.p[f * 3 + (size_t)k]; if (uv) u[k] = AT(*uv, f * 3 + (size_t)k); }
            for (int k = 0; k < 3; k++) { const uint32_t a = v[k], b = v[(k + 1) % 3]; mid[k] = solid_found(&half, a < b ? two(a, b) : two(b, a)); n += mid[k] != UINT32_MAX; for (int c = 0; c < 2; c++) w[k].c[c] = (u[k].c[c] + u[(k + 1) % 3].c[c]) * 0.5f; }
#define FACE_(a, ua, b, ub, c, uc) do { PUSH(m, t, ((Tri){{a, b, c}})); PUSH(m, to, ua); PUSH(m, to, ub); PUSH(m, to, uc); PUSH(&own, from, (uint32_t)f); } while (0)
            if (n == 0) FACE_(v[0], u[0], v[1], u[1], v[2], u[2]);
            else if (n == 3) { for (int k = 0; k < 3; k++) { const int o = (k + 2) % 3; FACE_(v[k], u[k], mid[k], w[k], mid[o], w[o]); } FACE_(mid[0], w[0], mid[1], w[1], mid[2], w[2]); }
            else {
                int k = 0;
                while (n == 1 ? mid[k] == UINT32_MAX : mid[k] != UINT32_MAX) k++;       // the one that is halved; or the one that is not
                const int a = k, b = (k + 1) % 3, c = (k + 2) % 3;
                if (n == 1) { FACE_(v[a], u[a], mid[a], w[a], v[c], u[c]); FACE_(mid[a], w[a], v[b], u[b], v[c], u[c]); }
                else { FACE_(v[c], u[c], mid[c], w[c], mid[b], w[b]); FACE_(v[a], u[a], v[b], u[b], mid[b], w[b]); FACE_(v[a], u[a], mid[b], w[b], mid[c], w[c]); }
            }
#undef FACE_
        }
        Mesh next = mesh_of_tris(m, at, t);
        if (uv) set_v2(m, &next, "uv", BY_CORNER, to);
        for (size_t i = 0; i < now.layers.n; i++) if (now.layers.p[i].by == BY_FACE) { const Data d = data_pick(m, &now.layers.p[i].data, from); if (!mesh_set(m, &next, now.layers.p[i].name, BY_FACE, &d)) give_up("a layer of the faces that were halved"); }
        now = next;
        mem_close(&own);
        mem_open(&own);
    }
    mem_close(&own);
    return now;
}
typedef struct { D3 at, way; double r, deep; } Dent;
LIST(Dent, Dents);
typedef struct { Dents all; D3 low, foot; double size, high, down, lean, cell; uint64_t seed; } Blow;

/// How far a point goes: into the dents, and down with what buckles.
static D3 gone(const void *blow, D3 from) {
    const Blow *b = blow;
    D3 p = from;
    double hurt = 0.;
    for (size_t k = 0; k < b->all.n; k++) {
        const Dent *x = &b->all.p[k];
        const double far = dlen(dsub(p, x->at)) / x->r;
        if (far >= 1.) continue;
        const double w = 1. - far * far;
        p = dadd(p, dmul(x->way, -x->deep * w));
        hurt = most(hurt, w * x->deep / x->r);
    }
    if (b->down > 0.) {
        const double u = (from.c[2] - b->low.c[2]) / b->high, w = within(u * 4., 0., 1.);
        const D3 out = dsub(from, d3(b->foot.c[0], b->foot.c[1], from.c[2]));
        const double turn = atan2(out.c[1], out.c[0]), fold = 0.6366197723675814 * asin(sin(u * 17. + 2.6 * solid_noise(d3(cos(turn) * 1.3, sin(turn) * 1.3, 0.5), b->seed + 40)));
        p = dadd(p, dmul(out, b->down * 0.20 * fold * w));
        p.c[2] = b->low.c[2] + (p.c[2] - b->low.c[2]) * (1. - b->down * (0.75 + 0.5 * solid_noise(d3(cos(turn), sin(turn), 2.5), b->seed + 41)));
        p.c[0] += cos(b->lean) * b->down * u * u * b->size * 0.16;
        p.c[1] += sin(b->lean) * b->down * u * u * b->size * 0.16;
        hurt = most(hurt, b->down * w * 0.7);
    }
    // Where it is hurt it is crumpled as well.
    D3 more;
    for (int c = 0; c < 3; c++) more.c[c] = solid_noise(dadd(dmul(from, 1.7 / b->cell), d3(31. * c, 7., 3.)), b->seed + 60) * b->cell * least(hurt, 0.6) * 0.9;
    return dadd(dsub(p, from), more);
}
/// The same in flat pieces that meet in creases, as sheet does that is bent past its strength: known at the corners of a slanted lattice and even between them.
D3 stages_creased(D3 p, double cell, D3 (*moved)(const void *of, D3 p), const void *of) {
    static const double TURN[3][3] = {{0.36, 0.48, -0.8}, {-0.8, 0.6, 0.}, {0.48, 0.64, 0.6}};
    double q[3], w[3];
    for (int i = 0; i < 3; i++) { const double v = (TURN[i][0] * p.c[0] + TURN[i][1] * p.c[1] + TURN[i][2] * p.c[2]) / cell; q[i] = floor(v); w[i] = v - q[i]; }
    int in[3] = {0, 1, 2};
    for (int i = 0; i < 2; i++) for (int k = 0; k < 2 - i; k++) if (w[in[k]] < w[in[k + 1]]) { const int o = in[k]; in[k] = in[k + 1]; in[k + 1] = o; }
    D3 sum = d3(0., 0., 0.);
    double had = 1.;
    for (int k = 0; k <= 3; k++) {
        const double next = k < 3 ? w[in[k]] : 0.;
        D3 at;
        for (int c = 0; c < 3; c++) at.c[c] = (TURN[0][c] * q[0] + TURN[1][c] * q[1] + TURN[2][c] * q[2]) * cell;
        if (had - next > 1e-9) sum = dadd(sum, dmul(moved(of, at), had - next));
        had = next;
        if (k < 3) q[in[k]] += 1.;
    }
    return sum;
}
Mesh stages_bent(Mem *m, const Mesh *metal, const StagesHow *how, uint32_t step, const V3 *lo, const V3 *hi) {
    const D3 low = wide(*lo), size3 = dsub(wide(*hi), low);
    const double size = dlen(size3), t = how->steps > 1 ? (double)step / (double)how->steps : 1.;
    if (!step || !faces_of(metal)) return mesh_copy(m, metal);
    Mem own;
    mem_open(&own);
    Mesh o = stages_finer(m, metal, size / 34., NULL, NULL);
    const V3s ways = solid_normals(&own, &o);
    StagesDice d = {how->seed * 53u + 1u};
    // Crushed from above: it buckles in folds and leans; what is low and wide only sags.
    const double tall = size3.c[2] / most(most(size3.c[0], size3.c[1]), 1e-6);
    Blow b = {.low = low, .foot = dadd(low, d3(size3.c[0] / 2., size3.c[1] / 2., 0.)), .size = size, .high = most(size3.c[2], 1e-6), .cell = size / 11., .seed = how->seed,
        .down = within(tall, 0.15, 1.) * (t < 0.5 ? 0. : (t - 0.4) * 0.85) * least(how->much, 1.4)};
    // The blow itself, then others; those of an earlier step are there still, and deeper.
    const size_t many = place(2. + 7. * t);
    for (size_t i = 0; i < many; i++) {
        const double pick = stages_toss(&d), r = size * stages_span(&d, 0.09, 0.19), deep = stages_span(&d, 0.22, 0.42);
        size_t at = place(pick * (double)o.at.n);
        if (!i) { double best = INFINITY; for (size_t k = 0; k < o.at.n; k++) { const double far = dlen(dsub(wide(o.at.p[k]), how->at)); if (far < best) { best = far; at = k; } } }
        PUSH(&own, b.all, ((Dent){wide(AT(o.at, at)), wide(AT(ways, at)), r * (i ? 1. : 1.35), r * deep * (0.55 + 0.75 * t) * how->much}));
    }
    StagesDice side = {how->seed * 53u + 2u};
    b.lean = stages_span(&side, 0., 6.283185307179586);
    for (size_t i = 0; i < o.at.n; i++) {
        const D3 from = wide(o.at.p[i]);
        D3 p = dadd(from, dadd(dmul(stages_creased(from, b.cell, gone, &b), 0.8), dmul(gone(&b, from), 0.2)));
        p.c[2] = most(p.c[2], low.c[2]);
        o.at.p[i] = stages_thin(p);
    }
    mem_close(&own);
    return o;
}

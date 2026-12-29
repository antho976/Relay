// What comes to lie on it from above: snow in rounded caps with icicles under their rims, moss and fallen leaves in patches. The surface as it is
// seen from the sky, on a net, each level of it by itself (marching squares), so a cap ends where what it lies on does.
#include "stages/in.h"

typedef struct { float z, up; bool is, ground; } Seen_;
LIST(Seen_, Seens);
typedef struct { const Bvh *tree; double x0, y0, h, high; size_t nx, ny; Seens at; bool floored; float floor; double margin; } Net_;     // floored: where nothing of it is, the ground is seen
static Seen_ looked(const Net_ *n, double x, double y) {
    Hit h;
    const V3 from = v3((float)x, (float)y, (float)n->high);
    if (!bvh_ray(n->tree, from, v3(0.f, 0.f, -1.f), 1e6f, &h)) return n->floored ? (Seen_){n->floor, 1.f, true, true} : (Seen_){0};
    const Tri3 *t = &AT(n->tree->tris, h.tri);
    const V3 w = unit(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0])));
    return (Seen_){(float)n->high - h.t, fabsf(w.c[2]), true, false};
}
static void rays(void *of, size_t from, size_t to) {
    Net_ *n = of;
    for (size_t j = from; j < to; j++) for (size_t i = 0; i < n->nx; i++) AT(n->at, j * n->nx + i) = looked(n, n->x0 + n->h * (double)i, n->y0 + n->h * (double)j);
}
static double smooth(double a, double b, double x) { const double t = within((x - a) / (b - a), 0., 1.); return t * t * (3. - 2. * t); }

typedef struct { uint32_t slot, part; double deep, steep, flat, patch, share, hangs; size_t tris; } Lying;       // steep, flat: how far up it looks for none and all of it; patch: how wide, 0: everywhere
typedef struct { Seen_ s; double x, y, much; bool on; } Node;
LIST(Node, Nodes);
static bool same(const Node *a, const Node *b, double h) { return a->on && b->on && fabs((double)(a->s.z - b->s.z)) < h * 1.7; }
static void dress(Mem *m, Mesh *of, uint32_t slot, uint32_t part) {
    const size_t n = faces_of(of);
    V2s uv = {0};
    Ids mat = {0}, who = {0};
    for (size_t c = 0; c < n * 3; c++) { const V3 p = corner_at(of, c); PUSH(m, uv, ((V2){{p.c[0], p.c[1]}})); }
    // A side is laid out by its height, or its picture would be drawn out along it.
    for (size_t f = 0; f < n; f++) { const V3 w = unit(face_way(of, f)); if (fabsf(w.c[2]) < 0.5f) for (size_t k = 0; k < 3; k++) { const V3 p = corner_at(of, f * 3 + k); uv.p[f * 3 + k] = (V2){{fabsf(w.c[0]) > fabsf(w.c[1]) ? p.c[1] : p.c[0], p.c[2]}}; } }
    SIZED(m, mat, n); FILL(mat, slot);
    SIZED(m, who, n); FILL(who, part);
    set_v2(m, of, "uv", BY_CORNER, uv);
    set_f32(m, of, "wear", BY_FACE, zeroes(m, n));
    set_u32(m, of, "mat", BY_FACE, mat);
    set_u32(m, of, "part", BY_FACE, who);
}
static void caps(Mem *m, const Net_ *net, const Lying *l, StagesDice *d, uint64_t seed, Mesh *to) {
    Mem own;
    mem_open(&own);
    Nodes at = {0};
    Floats off = {0};
    const size_t nx = net->nx, ny = net->ny;
#define EACH_NEAR(f, k, i, j) do { \
        if ((i) > 0) *f = leastf(*f, f[-1] + 1.f); \
        if ((i) + 1 < nx) *f = leastf(*f, f[1] + 1.f); \
        if ((j) > 0) *f = leastf(*f, *(f - nx) + 1.f); \
        if ((j) + 1 < ny) *f = leastf(*f, f[nx] + 1.f); \
        if ((i) > 0 && (j) > 0) *f = leastf(*f, *(f - nx - 1) + 1.4142f); \
        if ((i) + 1 < nx && (j) > 0) *f = leastf(*f, *(f - nx + 1) + 1.4142f); \
        if ((i) > 0 && (j) + 1 < ny) *f = leastf(*f, f[nx - 1] + 1.4142f); \
        if ((i) + 1 < nx && (j) + 1 < ny) *f = leastf(*f, f[nx + 1] + 1.4142f); } while (0)
    // How far the ground is from what stands on it: there it lies thick, and thins out.
    for (size_t k = 0; k < net->at.n; k++) PUSH(&own, off, net->at.p[k].ground ? 1e6f : 0.f);
    for (int turn = 0; turn < 2; turn++) for (size_t q = 0; q < off.n; q++) { const size_t k = turn ? off.n - 1 - q : q; float *f = &off.p[k]; if (*f > 0.f) EACH_NEAR(f, k, k % nx, k / nx); }
    for (size_t j = 0; j < ny; j++) for (size_t i = 0; i < nx; i++) {
        Node n = {.s = net->at.p[j * nx + i], .x = net->x0 + net->h * (double)i, .y = net->y0 + net->h * (double)j};
        n.much = n.s.is ? smooth(l->steep, l->flat, (double)n.s.up) : 0.;
        if (l->patch > 0.) { const double k = 0.5 + 0.5 * solid_noise(d3(n.x / l->patch, n.y / l->patch, (double)n.s.z / l->patch), seed); n.much *= smooth(1. - l->share, 1. - l->share + 0.16, k); }
        if (n.s.ground) { const double t = (double)off.p[j * nx + i] * net->h / most(net->margin, 1e-6), k = 0.5 + 0.5 * solid_noise(d3(n.x / most(net->margin, 0.05), n.y / most(net->margin, 0.05), 3.), seed + 5); n.much *= 1. - smooth(0.12, 0.45 + 0.5 * k, t); }
        n.on = n.much > 0.12;
        PUSH(&own, at, n);
    }
    // How far each is from where its level ends, in steps of the net: twice through, there and back.
    Floats far = {0};
    SIZED(&own, far, at.n);
    for (size_t j = 0; j < ny; j++) for (size_t i = 0; i < nx; i++) {
        const Node *n = &at.p[j * nx + i];
        bool rim = !n->on || !i || !j || i + 1 == nx || j + 1 == ny;
        if (!rim) rim = !same(n, n - 1, net->h) || !same(n, n + 1, net->h) || !same(n, n - nx, net->h) || !same(n, n + nx, net->h);
        far.p[j * nx + i] = rim ? 0.5f : 1e6f;
    }
    for (int turn = 0; turn < 2; turn++) for (size_t q = 0; q < at.n; q++) {
        const size_t k = turn ? at.n - 1 - q : q, i = k % nx, j = k / nx;
        float *f = &far.p[k];
        if (*f >= 1.f) EACH_NEAR(f, k, i, j);
    }
    // The points: one of each node, one of each step of the net that leaves a level, seen from that level.
    V3s top = {0}, low = {0};
    Tris tris = {0};
    Ids of_node = {0}, of_step = {0};
    SIZED(&own, of_node, at.n); FILL(of_node, UINT32_MAX);
    SIZED(&own, of_step, at.n * 4); FILL(of_step, UINT32_MAX);        // to the right and up, from either end
    const double soft = most(l->deep * 1.3, net->h);
    for (size_t j = 0; j + 1 < ny; j++) for (size_t i = 0; i + 1 < nx; i++) {
        const size_t c[4] = {j * nx + i, j * nx + i + 1, (j + 1) * nx + i + 1, (j + 1) * nx + i};
        int lot[4];
        for (int k = 0; k < 4; k++) lot[k] = at.p[c[k]].on ? k : -1;
        for (int turn = 0; turn < 3; turn++) for (int k = 0; k < 4; k++) { const int o = (k + 1) & 3; if (lot[k] >= 0 && lot[o] >= 0 && same(&at.p[c[k]], &at.p[c[o]], net->h)) lot[k] = lot[o] = lot[k] < lot[o] ? lot[k] : lot[o]; }
        for (int g = 0; g < 4; g++) {
            uint32_t v[8];
            size_t n = 0;
            for (int k = 0; k < 4; k++) {
                const int o = (k + 1) & 3;
                if (lot[k] == g) {
                    uint32_t *p = &of_node.p[c[k]];
                    if (*p == UINT32_MAX) {
                        const Node *q = &at.p[c[k]];
                        const double t = within((double)far.p[c[k]] * net->h / soft, 0., 1.), deep = l->deep * sqrt(1. - (1. - t) * (1. - t)) * q->much * (0.8 + 0.35 * solid_noise(d3(q->x / (soft * 5.), q->y / (soft * 5.), 0.5), seed + 9));
                        *p = (uint32_t)top.n;
                        PUSH(&own, top, v3((float)q->x, (float)q->y, q->s.z + (float)deep));
                        PUSH(&own, low, v3((float)q->x, (float)q->y, q->s.z - (float)least(l->deep * 0.4, 0.012)));
                    }
                    v[n++] = *p;
                }
                if ((lot[k] == g) == (lot[o] == g)) continue;
                // Where the level ends on the way: halved until it is told.
                const size_t in = lot[k] == g ? c[k] : c[o], out = lot[k] == g ? c[o] : c[k], first = in < out ? in : out;
                const size_t step = first * 4 + ((in < out ? out - in : in - out) == 1 ? 0 : 2) + (in > out);
                uint32_t *p = &AT(of_step, step);
                if (*p == UINT32_MAX) {
                    const Node *a = &at.p[in], *b = &at.p[out];
                    double x = 0., y = 1.;
                    Seen_ last = a->s;
                    for (int q = 0; q < 6; q++) {
                        const double t = (x + y) / 2.;
                        const Seen_ s = looked(net, a->x + (b->x - a->x) * t, a->y + (b->y - a->y) * t);
                        const bool on = s.is && fabs((double)(s.z - last.z)) < net->h * 1.2 && smooth(l->steep, l->flat, (double)s.up) > 0.1;
                        if (on) { x = t; last = s; } else y = t;
                    }
                    const bool thins = b->s.is && fabs((double)(b->s.z - a->s.z)) < net->h * 1.7;
                    if (thins) x = least(x, 0.6);
                    *p = (uint32_t)top.n;
                    const double px = a->x + (b->x - a->x) * x, py = a->y + (b->y - a->y) * x;
                    PUSH(&own, top, v3((float)px, (float)py, last.z + (float)(l->deep * (thins ? 0.04 : 0.16))));
                    PUSH(&own, low, v3((float)px, (float)py, last.z - (float)least(l->deep * 0.4, 0.012)));
                }
                v[n++] = *p;
            }
            for (size_t k = 1; k + 1 < n; k++) if (v[0] != v[k] && v[k] != v[k + 1] && v[0] != v[k + 1]) PUSH(&own, tris, ((Tri){{v[0], v[k], v[k + 1]}}));
        }
    }
    if (tris.n) {
        // Rims: the ways no other face goes back along.
        Seen edges;
        seen_open(&edges, &own, tris.n * 3);
        for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) *solid_seen(&edges, two(tris.p[t].v[k], tris.p[t].v[(k + 1) % 3])) = 1;
        V3s all = {0};
        Tris whole_ = {0};
        const uint32_t n = (uint32_t)top.n;
        for (size_t i = 0; i < n; i++) PUSH(m, all, top.p[i]);
        for (size_t i = 0; i < n; i++) PUSH(m, all, low.p[i]);
        double next = 0.;
        Mesh ice = {0};
        for (size_t t = 0; t < tris.n; t++) {
            const Tri q = tris.p[t];
            PUSH(m, whole_, q);
            PUSH(m, whole_, ((Tri){{q.v[0] + n, q.v[2] + n, q.v[1] + n}}));
            for (int k = 0; k < 3; k++) {
                const uint32_t a = q.v[k], b = q.v[(k + 1) % 3];
                if (solid_found(&edges, two(b, a)) != UINT32_MAX) continue;
                PUSH(m, whole_, ((Tri){{a, a + n, b + n}}));
                PUSH(m, whole_, ((Tri){{a, b + n, b}}));
                if (!(l->hangs > 0.)) continue;
                const V3 p = lerp(low.p[a], low.p[b], 0.5f), out = unit(v3(top.p[b].c[1] - top.p[a].c[1], top.p[a].c[0] - top.p[b].c[0], 0.f));
                next -= (double)len(sub(top.p[a], top.p[b]));
                if (next > 0.) continue;
                const double gap_ = stages_span(d, 0.2, 1.6), long_ = l->hangs * stages_span(d, 0.15, 1.), r = long_ * stages_span(d, 0.045, 0.08) + 0.002;
                next = gap_ * l->hangs * 0.9;
                // Only over the edge of something, with room under it.
                const Seen_ under = looked(net, (double)(p.c[0] + out.c[0] * 0.02f) + (double)out.c[0] * net->h * 0.4, (double)(p.c[1] + out.c[1] * 0.02f) + (double)out.c[1] * net->h * 0.4);
                if ((double)(p.c[2] - (under.is ? under.z : net->floor)) < long_ * 2.5) continue;
                V3s at_ = {0};
                Tris t_ = {0};
                const V3 c = v3(p.c[0] - out.c[0] * (float)r, p.c[1] - out.c[1] * (float)r, p.c[2] + (float)l->deep * 0.3f);
                for (int i = 0; i < 6; i++) for (int s = 0; s < 2; s++) { const double w = 1.0471975511965976 * i, rr = s ? r * 0.55 : r; PUSH(&own, at_, v3(c.c[0] + (float)(cos(w) * rr), c.c[1] + (float)(sin(w) * rr), c.c[2] - (float)(s ? long_ * 0.45 : 0.))); }
                PUSH(&own, at_, v3(c.c[0], c.c[1], c.c[2] - (float)long_));
                PUSH(&own, at_, c);
                for (uint32_t i = 0; i < 6; i++) {
                    const uint32_t e = i * 2, f = (i + 1) % 6 * 2;
                    PUSH(&own, t_, ((Tri){{e, e + 1, f + 1}})); PUSH(&own, t_, ((Tri){{e, f + 1, f}}));
                    PUSH(&own, t_, ((Tri){{e + 1, 12, f + 1}})); PUSH(&own, t_, ((Tri){{e, f, 13}}));
                }
                const Mesh one = mesh_of_tris(&own, at_, t_);
                mesh_add(&own, &ice, &one);
            }
        }
        Mesh made = mesh_of_tris(m, all, whole_), less;
        if (faces_of(&made) > l->tris && !solid_fewer(m, &made, l->tris, 0.f, &less)) made = less;
        if (faces_of(&ice)) mesh_add(m, &made, &ice);
        dress(m, &made, l->slot, l->part);
        mesh_add(m, to, &made);
    }
    mem_close(&own);
}
/// Leaves by themselves: a pointed oval with a fold, on what they fell on and round its foot.
static void leaves(Mem *m, const Net_ *net, const StagesBits *bits, uint32_t slot, StagesDice *d, size_t many, Mesh *to) {
    V3s at = {0};
    Tris t = {0};
    V2s uv = {0};
    static const float EDGE[6][2] = {{-.5f, 0.f}, {-.18f, .27f}, {.2f, .22f}, {.5f, 0.f}, {.2f, -.22f}, {-.18f, -.27f}};
    const double wide_ = (double)(bits->hi.c[0] - bits->lo.c[0]), deep = (double)(bits->hi.c[1] - bits->lo.c[1]), size = bits->size;
    for (size_t i = 0; i < many; i++) {
        const bool ground = i % 3 != 0;
        double x = stages_toss(d), y = stages_toss(d);
        const double away = pow(stages_toss(d), 2.2) * size * 0.3 + 0.02, side = stages_toss(d) * 4.;
        x = (double)bits->lo.c[0] + x * wide_; y = (double)bits->lo.c[1] + y * deep;
        if (ground) { if (side < 1.) x = (double)bits->lo.c[0] - away; else if (side < 2.) x = (double)bits->hi.c[0] + away; else if (side < 3.) y = (double)bits->lo.c[1] - away; else y = (double)bits->hi.c[1] + away; }
        const Seen_ s = looked(net, x, y);
        const double way = stages_toss(d) * 6.283185307179586, large = stages_span(d, 0.035, 0.085), fold = stages_span(d, 0.05, 0.4), tip = stages_both(d) * 0.35, u = stages_toss(d), v = stages_toss(d);
        if (s.ground ? !ground : s.up < 0.62f) continue;
        const double z = (double)s.z;
        const uint32_t base = (uint32_t)at.n;
        for (int k = 0; k < 6; k++) {
            const double a = (double)EDGE[k][0] * large, b = (double)EDGE[k][1] * large;
            PUSH(m, at, v3((float)(x + a * cos(way) - b * sin(way)), (float)(y + a * sin(way) + b * cos(way)), (float)(z + 0.003 + fabs(b) * fold + (a + large / 2.) * fabs(tip))));
        }
        static const uint8_t T[4][3] = {{0, 3, 2}, {0, 2, 1}, {0, 4, 3}, {0, 5, 4}};
        for (int k = 0; k < 4; k++) {
            PUSH(m, t, ((Tri){{base + T[k][0], base + T[k][1], base + T[k][2]}}));
            // Of one leaf's own colour: a small spot of the picture.
            for (int c = 0; c < 3; c++) PUSH(m, uv, ((V2){{(float)u + EDGE[T[k][c]][0] * 0.02f, (float)v + EDGE[T[k][c]][1] * 0.02f}}));
        }
    }
    if (!t.n) return;
    Mesh one = mesh_of_tris(m, at, t);
    dress(m, &one, slot, 0);
    set_v2(m, &one, "uv", BY_CORNER, uv);
    mesh_add(m, to, &one);
}
void stages_lying(Mem *m, const StagesOf *of, const StagesHow *how, const StagesBits *bits, Mesh *to) {
    if (of->more == UINT32_MAX || !faces_of(of->whole)) return;
    Mem own;
    mem_open(&own);
    StagesDice d = {how->seed * 131u + 5u + how->step};
    // What grew on it is not what it lies on.
    const Ids *part = u32s(of->whole, "part");
    Flags keep = {0};
    SIZED(&own, keep, faces_of(of->whole));
    uint32_t last = UINT32_MAX;
    bool firm = true;
    for (size_t f = 0; f < keep.n; f++) { if (part && part->p[f] != last) { last = part->p[f]; firm = last >= of->parts.n || !(strcasestr(of->parts.p[last], "leaves") || strcasestr(of->parts.p[last], "grass") || strcasestr(of->parts.p[last], "ivy") || strcasestr(of->parts.p[last], "leaf")); } keep.p[f] = firm; }
    const Mesh hard = mesh_keep(&own, of->whole, keep);
    if (!faces_of(&hard)) { mem_close(&own); return; }
    const Bvh tree = solid_tree(&own, &hard, of->threads);
    const bool season = how->kind == STAGES_SEASON;
    const double size = bits->size, margin = season ? size * 0.20 : 0., wide_ = (double)(bits->hi.c[0] - bits->lo.c[0]) + margin * 2., deep = (double)(bits->hi.c[1] - bits->lo.c[1]) + margin * 2., h = most(most(wide_, deep) / 150., 0.004);
    Net_ net = {.tree = &tree, .h = h, .x0 = (double)bits->lo.c[0] - margin - h * 1.5, .y0 = (double)bits->lo.c[1] - margin - h * 1.5, .high = (double)bits->hi.c[2] + 1., .floored = season, .floor = bits->lo.c[2], .margin = margin};
    net.nx = place(ceil(wide_ / h)) + 4;
    net.ny = place(ceil(deep / h)) + 4;
    SIZED(&own, net.at, net.nx * net.ny);
    share(net.ny, 8, of->threads, rays, &net);
    const size_t most_ = place(within((double)faces_of(of->whole) * 0.3, 1800., 16000.));
    if (how->kind == STAGES_SEASON && how->step == how->steps) {
        const double thick = within(size * 0.022, 0.012, 0.20) * how->much;
        caps(m, &net, &(const Lying){.slot = of->more, .deep = thick, .steep = 0.34, .flat = 0.72, .hangs = size > 1.6 ? within(size * 0.03, 0.05, 0.34) : 0., .tris = most_}, &d, how->seed, to);
    } else if (how->kind == STAGES_SEASON) {
        caps(m, &net, &(const Lying){.slot = of->more, .deep = within(size * 0.004, 0.006, 0.05) * how->much, .steep = 0.6, .flat = 0.85, .patch = within(size * 0.16, 0.1, 1.4), .share = 0.38, .tris = most_ / 2}, &d, how->seed, to);
        leaves(m, &net, bits, of->more, &d, place(within(260. * sqrt(size), 160., 900.) * how->much), to);
    } else {
        const double old = how->step >= 2 ? 1. : 0.;
        caps(m, &net, &(const Lying){.slot = of->more, .deep = within(size * 0.004, 0.005, 0.05) * (1. + old) * how->much, .steep = 0.45, .flat = 0.8, .patch = within(size * 0.10, 0.06, 0.9), .share = 0.34 + 0.22 * old, .tris = most_ / 2}, &d, how->seed, to);
    }
    mem_close(&own);
}

// What stands round a building while it is put up: a scaffold that grows with it, boards and stones in piles. It goes with the last step.
#include "stages/in.h"

typedef struct { Mem *m; const StagesOf *of; Mesh to; uint32_t slot, part; StagesDice *d; } Site;
/// A bar from `a` to `b` of `n` sides (4: a board as wide and thick as said).
static void bar(Site *s, D3 a, D3 b, size_t n, double wide_, double thick, D3 up) {
    const D3 way = stages_long1(dsub(b, a));
    D3 side = dcross(way, up);
    if (dlen(side) < 1e-6) side = dcross(way, d3(1., 0., 0.));
    side = stages_long1(side);
    const D3 over = dcross(side, way);
    const double off = stages_toss(s->d) * 3.;
    V3s at = {0};
    Tris t = {0};
    V2s uv = {0};
    for (int e = 0; e < 2; e++) for (size_t i = 0; i < n; i++) {
        const double w = 6.283185307179586 * ((double)i + 0.5) / (double)n, k = n == 4 ? 0.7071067811865476 : 0.5;
        PUSH(s->m, at, stages_thin(dadd(e ? b : a, dadd(dmul(side, cos(w) * wide_ * k), dmul(over, sin(w) * thick * k)))));
    }
    const uint32_t q = (uint32_t)n;
    for (uint32_t i = 0; i < q; i++) { const uint32_t k = (i + 1) % q; PUSH(s->m, t, ((Tri){{i, k, q + k}})); PUSH(s->m, t, ((Tri){{i, q + k, q + i}})); }
    for (uint32_t i = 1; i + 1 < q; i++) { PUSH(s->m, t, ((Tri){{0, i + 1, i}})); PUSH(s->m, t, ((Tri){{q, q + i, q + i + 1}})); }
    Mesh one = mesh_of_tris(s->m, at, t);
    if (mesh_report(&one, 1).volume < 0.) mesh_flip(s->m, &one);
    const size_t faces = faces_of(&one);
    for (size_t c = 0; c < faces * 3; c++) { const D3 p = dsub(wide(corner_at(&one, c)), a); PUSH(s->m, uv, ((V2){{(float)(ddot(p, way) + off), (float)(ddot(p, side) + ddot(p, over) + off * 1.7)}})); }
    Ids mat = {0}, who = {0};
    SIZED(s->m, mat, faces); FILL(mat, s->slot);
    SIZED(s->m, who, faces); FILL(who, s->part);
    set_v2(s->m, &one, "uv", BY_CORNER, uv);
    set_f32(s->m, &one, "wear", BY_FACE, zeroes(s->m, faces));
    set_u32(s->m, &one, "mat", BY_FACE, mat);
    set_u32(s->m, &one, "part", BY_FACE, who);
    mesh_add(s->m, &s->to, &one);
}
static void put(Mem *m, StagesBits *bits, const Mesh *of, uint32_t when, uint32_t until) {
    Box3 box;
    if (faces_of(of) && mesh_box(of, &box)) PUSH(m, bits->all, ((StagesBit){.mesh = mesh_copy(m, of), .lo = box.lo, .hi = box.hi, .when = when, .until = until, .is = STAGES_WOOD}));
}
void stages_site(Mem *m, const StagesOf *of, const StagesHow *how, StagesBits *bits) {
    const D3 lo = wide(bits->lo), hi = wide(bits->hi), size = dsub(hi, lo);
    if (size.c[2] < 2.2 || of->more == UINT32_MAX) return;
    Mem own;
    mem_open(&own);
    StagesDice d = {how->seed * 31u + 7u};
    const uint32_t last = how->steps + 1;
    const size_t had = bits->all.n;
    // About its foot, not its eaves: the lowest third says how wide it is.
    D3 a = hi, b = lo;
    double tall[STAGES_MOST + 2] = {0.};
    for (size_t i = 0; i < had; i++) {
        const StagesBit *x = &bits->all.p[i];
        if ((double)x->lo.c[2] < lo.c[2] + size.c[2] * 0.33) for (int k = 0; k < 2; k++) { a.c[k] = least(a.c[k], (double)x->lo.c[k]); b.c[k] = most(b.c[k], (double)x->hi.c[k]); }
        for (uint32_t s = 1; s <= how->steps; s++) if (x->when <= s) tall[s] = most(tall[s], (double)x->hi.c[2] - lo.c[2]);
    }
    const double lift = 1.9, deep = 0.95, gap = 0.45;
    const D3 up = d3(0., 0., 1.);
    // Before it and to its left, where nothing is hidden that is looked at.
    for (int side = 0; side < 2; side++) {
        const D3 along = side ? d3(0., 1., 0.) : d3(1., 0., 0.), out = side ? d3(-1., 0., 0.) : d3(0., -1., 0.);
        const double from = side ? a.c[1] : a.c[0], to = side ? b.c[1] : b.c[0], wall = side ? -a.c[0] : -a.c[1], long_ = to - from + 0.4;
        const size_t bays = place(within(round(long_ / 2.2), 1., 8.));
        if (side && long_ < 3.) continue;
#define AT_(u, v, z) dadd(dadd(dmul(along, from - 0.2 + (u)), dmul(out, wall + gap + (v))), d3(0., 0., lo.c[2] + (z)))
        for (size_t k = 0; k < 8; k++) {
            const double z0 = lift * (double)k, z1 = z0 + lift;
            uint32_t when = 0;
            for (uint32_t s = 1; s <= how->steps && !when; s++) if (tall[s] > z0 + 1.2 && (!k || z1 < size.c[2] * 0.72)) when = s;
            if (!when) break;
            Site s = {.m = &own, .of = of, .slot = of->more, .d = &d};
            for (size_t i = 0; i <= bays; i++) {
                const double u = long_ * (double)i / (double)bays;
                for (int v = 0; v < 2; v++) {
                    const double x = stages_both(&d) * 0.03, top = stages_span(&d, 0.25, 1.1);
                    bar(&s, AT_(u + x, deep * v, z0 - (k ? 0.15 : 0.)), AT_(u - x, deep * v, z1 + (v ? top : 0.12)), 7, 0.085, 0.085, along);
                }
                const double e = stages_span(&d, 0.1, 0.3);
                bar(&s, AT_(u + 0.07, -0.3, z1 - 0.10), AT_(u + 0.07, deep + e, z1 - 0.10), 6, 0.07, 0.07, up);
            }
            for (int v = 0; v < 2; v++) {
                const double e = stages_span(&d, 0.15, 0.45), g = stages_span(&d, 0.15, 0.45);
                bar(&s, AT_(-e, deep * v + 0.07, z1 - 0.17), AT_(long_ + g, deep * v + 0.07, z1 - 0.17), 6, 0.075, 0.075, up);
                if (v) bar(&s, AT_(-e * 0.7, deep + 0.07, z1 + 0.95), AT_(long_ + g * 0.7, deep + 0.07, z1 + 0.95), 6, 0.06, 0.06, up);
            }
            // One brace a lift, to and fro.
            bar(&s, AT_(k % 2 ? 0. : long_ / (double)bays, deep + 0.13, z0 + 0.1), AT_(k % 2 ? long_ / (double)bays : 0., deep + 0.13, z1 - 0.05), 6, 0.06, 0.06, up);
            for (int p = 0; p < 4; p++) {
                const double e = stages_span(&d, 0.05, 0.35), g = stages_span(&d, 0.05, 0.35), v = 0.08 + 0.225 * (double)p, w = stages_both(&d) * 0.02;
                bar(&s, AT_(-e, v + w, z1 - 0.035), AT_(long_ + g, v - w, z1 - 0.035), 4, 0.205, 0.038, up);
            }
            put(m, bits, &s.to, when, last);
        }
#undef AT_
    }
    // Boards on bearers, and stones or bricks in rows beside them.
    Site s = {.m = &own, .of = of, .slot = of->more, .d = &d};
    const D3 at = d3(b.c[0] + 1.3, a.c[1] - 0.4, lo.c[2]);
    for (int i = 0; i < 2; i++) bar(&s, dadd(at, d3(-0.45, 0.5 + 1.5 * i, 0.04)), dadd(at, d3(0.45, 0.5 + 1.5 * i, 0.04)), 4, 0.08, 0.08, up);
    for (int row = 0; row < 5; row++) for (int k = 0; k < 4; k++) {
        const double e = stages_both(&d) * 0.12, w = stages_both(&d) * 0.015, z = 0.105 + 0.045 * (double)row;
        if (row == 4 && k > 1) continue;
        bar(&s, dadd(at, d3(-0.33 + 0.22 * k + w, e, z)), dadd(at, d3(-0.33 + 0.22 * k - w, 2.6 + e, z)), 4, 0.2, 0.04, up);
    }
    put(m, bits, &s.to, 1, last);
    for (size_t i = 0; i < had; i++) {
        const StagesBit *x = &bits->all.p[i];
        const Ids *mat = u32s(&x->mesh, "mat"), *part = u32s(&x->mesh, "part");
        const size_t face = stages_face(of, x);
        if (x->is != STAGES_MASS || !mat || face >= mat->n || !part || part->p[face] >= of->parts.n || strcasestr(of->parts.p[part->p[face]], "plaster")) continue;
        const bool brick = strcasestr(of->parts.p[part->p[face]], "brick");
        const double l = brick ? 0.215 : 0.36, w = brick ? 0.1 : 0.24, h = brick ? 0.066 : 0.2;
        Site p = {.m = &own, .of = of, .slot = mat->p[face], .part = part->p[face], .d = &d};
        for (int z = 0; z < (brick ? 7 : 3); z++) for (int y = 0; y < 4; y++) for (int c = 0; c < (brick ? 6 : 3); c++) {
            const double gone = stages_toss(&d), e = stages_both(&d) * 0.02, g = stages_both(&d) * 0.012;
            if ((z == (brick ? 6 : 2) && gone < 0.55) || (z == 1 && !brick && gone < 0.1 && y == 3)) continue;
            const D3 q = dadd(at, d3(1.0 + (w + 0.012) * (double)c + g, 0.6 + (l + 0.015) * (double)y + e, h * ((double)z + 0.5) + 0.002 * z));
            bar(&p, dsub(q, d3(e * 0.3, l / 2., 0.)), dadd(q, d3(e * 0.3, l / 2., 0.)), 4, w, h, up);
        }
        put(m, bits, &p.to, 1, last);
        break;
    }
    mem_close(&own);
}

// What is too small to follow as it falls: stones and loose bricks, splinters, shards, strewn where larger pieces came down.
#include "stages/in.h"

static const float ROUND[12][3] = {{0.f, .526f, .851f}, {0.f, -.526f, .851f}, {0.f, .526f, -.851f}, {0.f, -.526f, -.851f}, {.526f, .851f, 0.f}, {-.526f, .851f, 0.f}, {.526f, -.851f, 0.f}, {-.526f, -.851f, 0.f},
    {.851f, 0.f, .526f}, {-.851f, 0.f, .526f}, {.851f, 0.f, -.526f}, {-.851f, 0.f, -.526f}};
static const uint8_t SIDES[20][3] = {{0, 9, 1}, {0, 1, 8}, {0, 8, 4}, {0, 4, 5}, {0, 5, 9}, {1, 9, 7}, {1, 7, 6}, {1, 6, 8}, {8, 6, 10}, {8, 10, 4}, {4, 10, 2}, {4, 2, 5}, {5, 2, 11}, {5, 11, 9}, {9, 11, 7}, {3, 6, 7}, {3, 10, 6}, {3, 2, 10}, {3, 11, 2}, {3, 7, 11}};
static const uint8_t CUBE[12][3] = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4}, {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}};

/// One small thing about nothing, `r` large; what it is made of says which.
static Mesh small(Mem *m, StagesDice *d, StagesStuff is, bool brick, double r) {
    V3s at = {0};
    Tris t = {0};
    if (is == STAGES_MASS && !brick) {
        const double x = stages_span(d, 0.75, 1.2), y = stages_span(d, 0.6, 1.05), z = stages_span(d, 0.45, 0.8);
        for (int i = 0; i < 12; i++) { const double k = r * stages_span(d, 0.68, 1.12); PUSH(m, at, v3((float)(ROUND[i][0] * x * k), (float)(ROUND[i][1] * y * k), (float)(ROUND[i][2] * z * k))); }
        for (int i = 0; i < 20; i++) PUSH(m, t, ((Tri){{SIDES[i][0], SIDES[i][1], SIDES[i][2]}}));
        return mesh_of_tris(m, at, t);
    }
    double x = 0.1075, y = 0.051, z = 0.0325, sharp = 1.;
    if (brick) { const double part = stages_toss(d); if (part < 0.6) x *= stages_span(d, 0.35, 0.8); }
    else if (is == STAGES_WOOD) { x = r * stages_span(d, 1.2, 3.2); y = r * stages_span(d, 0.12, 0.34); z = r * stages_span(d, 0.07, 0.16); sharp = stages_span(d, 0.05, 0.4); }
    else { x = r; y = r * stages_span(d, 0.35, 0.9); z = least(r * 0.08, 0.0025); sharp = stages_span(d, 0.02, 0.6); }
    for (int i = 0; i < 8; i++) {
        const double a = i & 1 ? x : -x, k = i & 1 ? sharp : 1., j = brick ? 0.0035 : is == STAGES_WOOD ? y * 0.3 : r * 0.12, p = stages_both(d), q = stages_both(d);
        PUSH(m, at, v3((float)(a + p * (brick && i & 1 ? 0.018 : j)), (float)((i & 2 ? y : -y) * k + q * j), (float)(i & 4 ? z * most(k, 0.4) : -z)));
    }
    for (int i = 0; i < 12; i++) PUSH(m, t, ((Tri){{CUBE[i][0], CUBE[i][1], CUBE[i][2]}}));
    return mesh_of_tris(m, at, t);
}
void stages_dust(Mem *m, const StagesOf *of, const StagesHow *how, StagesBits *bits) {
    Mem own;
    mem_open(&own);
    StagesDice d = {how->seed * 77u + 3u};
    const size_t had = bits->all.n;
    Ids faces = {0};
    for (size_t i = 0; i < had; i++) PUSH(&own, faces, (uint32_t)stages_face(of, &bits->all.p[i]));
    for (uint32_t s = 1; s <= how->steps; s++) {
        Ids lost = {0};
        for (uint32_t i = 0; i < had; i++) { const StagesBit *b = &bits->all.p[i]; if (b->when == s && b->is != STAGES_METAL && b->is != STAGES_SOFT && faces_of(&b->mesh)) PUSH(&own, lost, i); }
        const size_t many = lost.n ? place(least((10. + 26. * (double)s) * how->rubble * within(sqrt(bits->size), 1., 2.4), 400.)) : 0;
        enum { LOTS = 3 };
        Mesh lot[LOTS] = {{0}};
        for (size_t i = 0; i < many; i++) {
            const double pick = stages_toss(&d);
            const StagesBit *b = &AT(bits->all, AT(lost, place(pick * (double)lost.n)));
            const Ids *part = u32s(&b->mesh, "part"), *mat = u32s(&b->mesh, "mat");
            const size_t face = AT(faces, AT(lost, place(pick * (double)lost.n)));
            const uint32_t p = part && face < part->n ? part->p[face] : 0;
            const char *name = p < of->parts.n ? of->parts.p[p] : "";
            const bool inner = p < of->inner.n && of->inner.p[p] != UINT32_MAX, brick = b->is == STAGES_MASS && strcasestr(name, "brick");
            const double way = stages_toss(&d) * 6.283185307179586, far = pow(stages_toss(&d), 0.7) * 0.26 * bits->size, big = pow(stages_toss(&d), 2.2);
            const double r = within(bits->size * 0.012, 0.008, 0.05) * (0.45 + 2.1 * big);
            const bool whole_ = brick && r > 0.025;
            V3 at = lerp(b->lo, b->hi, 0.5f);
            at.c[0] += (float)(cos(way) * far);
            at.c[1] += (float)(sin(way) * far);
            // Not in what still stands there.
            bool in = false;
            for (size_t k = 0; k < had && !in; k++) { const StagesBit *o = &bits->all.p[k]; in = o->when > s && o->lo.c[2] < bits->lo.c[2] + (float)r * 2.f && at.c[0] > o->lo.c[0] && at.c[0] < o->hi.c[0] && at.c[1] > o->lo.c[1] && at.c[1] < o->hi.c[1]; }
            const double turn = stages_toss(&d) * 360., tip = stages_both(&d) * (b->is == STAGES_MASS ? 25. : 7.), u = stages_toss(&d), v = stages_toss(&d);
            Mesh one = small(&own, &d, b->is, whole_, r);
            if (in) continue;
            Box3 box;
            const Xf lean = xf_at(d3(0., 0., 0.), d3(tip, tip * 0.6, turn));
            mesh_move(&own, &one, &lean);
            if (!mesh_box(&one, &box)) continue;
            const Xf put = xf_move(d3((double)at.c[0], (double)at.c[1], (double)bits->lo.c[2] - (double)box.lo.c[2] - r * 0.12));
            const size_t n = faces_of(&one);
            V2s uv = {0};
            Ids slot = {0}, who = {0};
            const V2s *skin = v2s(&b->mesh, "uv");
            for (size_t f = 0; f < n; f++) {
                const size_t side = solid_side(unit(face_way(&one, f))), a = side == 0 ? 1 : 0, c = side == 2 ? 1 : 2;
                for (size_t k = 0; k < 3; k++) { const V3 q = corner_at(&one, f * 3 + k); PUSH(&own, uv, inner || !skin || !skin->n ? (V2){{q.c[a] + (float)u, q.c[c] + (float)v}} : AT(*skin, face * 3)); }
                PUSH(&own, slot, inner ? of->inner.p[p] : mat && face < mat->n ? mat->p[face] : 0);
                PUSH(&own, who, p);
            }
            mesh_move(&own, &one, &put);
            Floats wear = zeroes(&own, n);
            set_v2(&own, &one, "uv", BY_CORNER, uv);
            set_f32(&own, &one, "wear", BY_FACE, wear);
            set_u32(&own, &one, "mat", BY_FACE, slot);
            set_u32(&own, &one, "part", BY_FACE, who);
            mesh_add(m, &lot[i % LOTS], &one);
        }
        for (int k = 0; k < LOTS; k++) { Box3 box; if (mesh_box(&lot[k], &box) && faces_of(&lot[k])) PUSH(m, bits->all, ((StagesBit){.mesh = lot[k], .lo = box.lo, .hi = box.hi, .when = s, .dust = true})); }
    }
    mem_close(&own);
}

#include "stuff/course.h"

#define FLOOR 0.75f                // flatter than this and it is a floor
#define ROUND 6.28318530717958647692528676655900577f
enum { STEPS = COURSE_STEPS };

typedef struct { double area, at[2], four[2], out; V3 lo, hi; } Sum;
typedef struct { double area, turn, mid[2]; } Wall;
static float on(const float p[2], const float w[2]) { return p[0] * w[0] + p[1] * w[1]; }

Courses courses_of(Mem *m, const Mesh *mesh, size_t count) {
    Mem own;
    mem_open(&own);
    if (!count) count = 1;
    size_t n = faces_of(mesh), cap = 0;
    const Layer *part = mesh_layer(mesh, "part");
    if (part && (part->by != BY_FACE || part->data.kind != OF_U32)) part = NULL;
#define OF(f) ({ size_t p_ = part ? AT(part->data.u32, f) : 0; p_ < count - 1 ? p_ : count - 1; })
#define CORNERS(f) for (size_t c = AT(mesh->from, f); c < AT(mesh->from, (f) + 1); c++)
    Sum *sums = mem_grow(&own, NULL, &cap, count, sizeof *sums);
    for (size_t i = 0; i < count; i++) for (int k = 0; k < 3; k++) { sums[i].lo.c[k] = __FLT_MAX__; sums[i].hi.c[k] = -__FLT_MAX__; }
    cap = 0;
    Wall *walls = mem_grow(&own, NULL, &cap, n + 1, sizeof *walls);
    for (size_t f = 0; f < n; f++) {
        // Which way each face of its sides looks from above.
        V3 way = face_way(mesh, f);
        double flat = hypot((double)way.c[0], (double)way.c[1]), all = hypot(flat, (double)way.c[2]), mid[2] = {-0., -0.};
        size_t many = AT(mesh->from, f + 1) - AT(mesh->from, f);
        CORNERS(f) { V3 p = AT(mesh->at, AT(mesh->corners, c)); mid[0] += (double)p.c[0]; mid[1] += (double)p.c[1]; }
        Wall w = {.mid = {mid[0] / (double)(many ? many : 1), mid[1] / (double)(many ? many : 1)}};
        if (all > 0. && flat / all > 0.44) { w.area = (double)len(way); w.turn = atan2((double)way.c[1], (double)way.c[0]); }
        walls[f] = w;
        Sum *s = &sums[OF(f)];
        s->area += w.area;
        for (int k = 0; k < 2; k++) s->at[k] += w.area * w.mid[k];
        s->four[0] += w.area * cos(4. * w.turn);
        s->four[1] += w.area * sin(4. * w.turn);
        CORNERS(f) { V3 p = AT(mesh->at, AT(mesh->corners, c)); s->lo = lower(s->lo, p); s->hi = upper(s->hi, p); }
    }
    for (size_t i = 0; i < count; i++) for (int k = 0; k < 2; k++) sums[i].at[k] /= most(sums[i].area, 1e-12);
    for (size_t f = 0; f < n; f++) {
        const Wall *w = &walls[f];
        Sum *s = &sums[OF(f)];
        double d[2] = {w->mid[0] - s->at[0], w->mid[1] - s->at[1]};
        s->out += w->area * fabs((d[0] * cos(w->turn) + d[1] * sin(w->turn)) / most(hypot(d[0], d[1]), 1e-9));
    }
    // How wide the round ones are, height by height; below 0 where no point of the mesh is.
    Courses out = {0};
    SIZED(m, out, count);
    cap = 0;
    double **rings = mem_grow(&own, NULL, &cap, count, sizeof *rings);
    for (size_t i = 0; i < count; i++) {
        const Sum *s = &sums[i];
        Course c = {.round = s->area > 0. && hypot(s->four[0], s->four[1]) < 0.4 * s->area && s->out > 0.95 * s->area};
        if (c.round) {
            cap = 0;
            rings[i] = mem_grow(&own, NULL, &cap, STEPS, sizeof(double));
            for (int k = 0; k < STEPS; k++) rings[i][k] = -1.;
        }
        // A turn less than half a degree is none.
        float turn = (float)(atan2(s->four[1], s->four[0]) / 4.);
        if (fabsf(turn) < 0.009f) turn = 0.f;
        c.ways[0][0] = c.ways[1][1] = cosf(turn);
        c.ways[0][1] = sinf(turn);
        c.ways[1][0] = -sinf(turn);
        for (int k = 0; k < 2; k++) { c.from[k] = __FLT_MAX__; c.all[k] = -__FLT_MAX__; }
        out.p[i] = c;
    }
    for (size_t f = 0; f < n; f++) {
        size_t k = OF(f);
        const Sum *s = &sums[k];
        Course *to = &out.p[k];
        CORNERS(f) {
            V3 p = AT(mesh->at, AT(mesh->corners, c));
            if (to->round) {
                size_t i = place((double)((p.c[2] - s->lo.c[2]) / mostf(s->hi.c[2] - s->lo.c[2], 1e-6f) * (float)STEPS));
                double *r = &rings[k][i < STEPS - 1 ? i : STEPS - 1];
                // The outermost: a lid's points lie at the same height as its rim's.
                *r = most(*r < 0. ? 0. : *r, hypot((double)p.c[0] - s->at[0], (double)p.c[1] - s->at[1]));
            } else for (int i = 0; i < 2; i++) {
                float x = on(p.c, to->ways[i]);
                to->from[i] = leastf(to->from[i], x);
                to->all[i] = mostf(to->all[i], x);
            }
        }
    }
    for (size_t i = 0; i < count; i++) {
        Course *c = &out.p[i];
        const Sum *s = &sums[i];
        if (!c->round) {
            for (int k = 0; k < 2; k++) c->all[k] = mostf(c->all[k] - c->from[k], 1e-6f);
            continue;
        }
        // Heights with no point of the mesh lie between those that have one.
        const double *ring = rings[i];
        double wide_[STEPS], up = 0., step = most((double)(s->hi.c[2] - s->lo.c[2]) / (double)STEPS, 1e-9);
        for (int k = 0, below = -1; k < STEPS; k++) {
            if (ring[k] >= 0.) { wide_[k] = ring[k]; below = k; continue; }
            int above = k + 1;
            while (above < STEPS && ring[above] < 0.) above++;
            wide_[k] = below >= 0 && above < STEPS ? ring[below] + (ring[above] - ring[below]) * (double)(k - below) / (double)(above - below) : below >= 0 ? ring[below] : above < STEPS ? ring[above] : 1.;
        }
        cap = 0;
        float *ups = mem_grow(m, NULL, &cap, STEPS, sizeof *ups);
        cap = 0;
        float *wides = mem_grow(m, NULL, &cap, STEPS, sizeof *wides);
        ups[0] = 0.f;
        for (int k = 1; k < STEPS; k++) { up += hypot(step, wide_[k] - wide_[k - 1]); ups[k] = (float)up; }
        c->widest = 0.f;
        for (int k = 0; k < STEPS; k++) { wides[k] = (float)wide_[k]; c->widest = mostf(c->widest, wides[k]); }
        for (int k = 0; k < 2; k++) c->at[k] = (float)s->at[k];
        c->low = s->lo.c[2];
        c->step = (float)step;
        c->up = ups;
        c->wide = wides;
    }
    mem_close(&own);
    return out;
}

/// So much longer that a whole number of half bricks go into it.
static float fit(const Course *c, int i, float length) {
    float halves = roundf(c->all[i] / length * 2.f);
    return halves < 2.f ? 1.f : halves * length / 2.f / c->all[i];
}
V2 course_at(const Course *c, V3 p, V3 n, float length, float high) {
    if (!c->round) {
        float q[2];
        for (int i = 0; i < 2; i++) q[i] = on(p.c, c->ways[i]) - c->from[i];
        if (fabsf(n.c[2]) > FLOOR) {
            int i = c->all[1] > c->all[0];
            return (V2){{q[i] * fit(c, i, length), q[1 - i]}};
        }
        int i = fabsf(on(n.c, c->ways[0])) > fabsf(on(n.c, c->ways[1]));
        return (V2){{q[i] * fit(c, i, length) + (i == 1 ? length / 2.f : 0.f), p.c[2]}};
    }
    float d[2] = {p.c[0] - c->at[0], p.c[1] - c->at[1]}, r = hypotf(d[0], d[1]), i = withinf((p.c[2] - c->low) / c->step - 0.5f, 0.f, (float)(STEPS - 1));
    size_t k = place((double)i);
    if (k > STEPS - 2) k = STEPS - 2;
    float t = i - (float)k;
    // A flat top is laid in rings from its rim.
    bool lid = fabsf(n.c[2]) > 0.97f;
    float v = lid ? c->up[k] + mostf(c->widest - r, 0.f) : c->up[k] + (c->up[k + 1] - c->up[k]) * t + c->low;
    // As wide as the row's middle is, all through the row.
    float mid = (floorf(v / high) + 0.5f) * high, row = mid - (lid ? 0.f : c->low), round_;
    if (lid) round_ = mostf(r + v - mid, high / 2.f);
    else {
        size_t lo = 0, hi = STEPS;
        while (lo < hi) { size_t half = (lo + hi) / 2; if (c->up[half] < row) lo = half + 1; else hi = half; }
        round_ = c->wide[lo < STEPS - 1 ? lo : STEPS - 1];
    }
    float turn = atan2f(d[1], d[0]) / ROUND + 0.5f;
    return (V2){{turn * mostf(roundf(ROUND * round_ / length), 3.f) * length, v}};
}

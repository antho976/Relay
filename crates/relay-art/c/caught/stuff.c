// One stuff of a model with its pictures as they lie on it.
#include "caught/in.h"

static uint32_t root(Ids *of, uint32_t i) { while (AT(*of, i) != i) { of->p[i] = AT(*of, of->p[i]); i = of->p[i]; } return i; }
static uint64_t hashed(const int32_t v[5]) { uint64_t h = 0x9e3779b97f4a7c15u; for (int i = 0; i < 5; i++) { h = (h ^ (uint32_t)v[i]) * 0xbf58476d1ce4e5b9u; h ^= h >> 29; } return h; }
static int32_t steps(float x, float by) { return (int32_t)withinf(x * by, -2e9f, 2e9f); }
/// Triangles that share a corner, in space and in the picture, are of one piece.
static void pieces(Mem *m, CaughtStuff *s, float size) {
    typedef struct { int32_t v[5]; uint32_t tri; } Corner;
    LIST(Corner, Corners);
    Corners table = {0};
    size_t room = 64;
    while (room < s->tris.n * 6) room *= 2;
    SIZED(m, table, room);
    for (size_t i = 0; i < room; i++) table.p[i].tri = CAUGHT_NONE;
    SIZED(m, s->chart, s->tris.n);
    for (size_t i = 0; i < s->tris.n; i++) s->chart.p[i] = (uint32_t)i;
    const float by = 1e5f / mostf(size, 1e-9f);
    for (size_t i = 0; i < s->tris.n; i++) for (size_t k = 0; k < 3; k++) {
        const size_t c = (size_t)s->tris.p[i] * 3 + k;
        const V3 p = AT(s->b->mesh->at, AT(s->b->mesh->corners, c));
        const V2 u = AT(*s->uv, c);
        const int32_t v[5] = {steps(p.c[0], by), steps(p.c[1], by), steps(p.c[2], by), steps(u.c[0], 1e5f), steps(u.c[1], 1e5f)};
        size_t at = hashed(v) & (room - 1);
        while (table.p[at].tri != CAUGHT_NONE && memcmp(table.p[at].v, v, sizeof v)) at = (at + 1) & (room - 1);
        if (table.p[at].tri == CAUGHT_NONE) { memcpy(table.p[at].v, v, sizeof v); table.p[at].tri = (uint32_t)i; continue; }
        const uint32_t a = root(&s->chart, (uint32_t)i), b = root(&s->chart, table.p[at].tri);
        s->chart.p[a > b ? a : b] = a > b ? b : a;
    }
    for (size_t i = 0; i < s->tris.n; i++) s->chart.p[i] = root(&s->chart, (uint32_t)i);
    LET_GO(m, table);
}
static float over(float x) { return x - floorf(x); }
/// Where a corner lies on the grid, in pixels, after what the material does with its UVs.
static V2 corner(const CaughtStuff *s, size_t c) {
    const V2 q = AT(*s->uv, c);
    const float u = q.c[0], v = 1.f - q.c[1];
    const MatLaid *a = &s->a->color_map;
    return (V2){{(a->by[0][0] * u + a->by[0][1] * v + a->by[0][2]) * (float)s->w, (a->by[1][0] * u + a->by[1][1] * v + a->by[1][2]) * (float)s->h}};
}
static void laid(CaughtStuff *s, uint32_t i, const V2 p[3]) {
    float lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX};
    for (int k = 0; k < 3; k++) for (int d = 0; d < 2; d++) { lo[d] = leastf(lo[d], p[k].c[d]); hi[d] = mostf(hi[d], p[k].c[d]); }
    const float turn = (p[1].c[0] - p[0].c[0]) * (p[2].c[1] - p[0].c[1]) - (p[1].c[1] - p[0].c[1]) * (p[2].c[0] - p[0].c[0]);
    if (!(fabsf(turn) > 1e-9f)) return;
    const size_t y0 = place((double)ceilf(lo[1] - .5f)), y1 = place((double)floorf(hi[1] - .5f) + 1.);
    // Row by row from side to side: a long sliver that lies askew costs no more than the rows it crosses.
    for (size_t y = y0; y < y1 && y < s->h; y++) {
        const float Y = (float)y + .5f;
        float from = FLT_MAX, to = -FLT_MAX;
        for (int k = 0; k < 3; k++) {
            const V2 a = p[k], b = p[(k + 1) % 3];
            if ((a.c[1] > Y) == (b.c[1] > Y)) continue;
            const float x = a.c[0] + (b.c[0] - a.c[0]) * (Y - a.c[1]) / (b.c[1] - a.c[1]);
            from = leastf(from, x);
            to = mostf(to, x);
        }
        if (!(from <= to)) continue;
        const size_t x0 = place((double)ceilf(from - .5f)), x1 = place((double)floorf(to - .5f) + 1.);
        for (size_t x = x0; x < x1 && x < s->w; x++) s->own.p[y * s->w + x] = i;
    }
}
bool caught_stuff(Mem *m, const BodyOf *b, const V2s *uv, const Ids *slots, uint32_t mat, unsigned threads, CaughtStuff *s) {
    const Material *a = &AT(b->looks, mat);
    const Picture *p = a->color_map.of;
    const Mesh *me = b->mesh;
    *s = (CaughtStuff){.b = b, .a = a, .uv = uv, .mat = mat, .threads = threads};
    if (!p || p->wide < CAUGHT_LEAST || p->high < CAUGHT_LEAST || a->glass > 0.f || a->alpha < .99f || a->holes == HOLES_BLEND || a->hair || a->ink || a->water) return false;
    const size_t big = p->wide > p->high ? p->wide : p->high, each = (big + CAUGHT_SIDE - 1) / CAUGHT_SIDE;
    s->w = p->wide / each;
    s->h = p->high / each;
    if (s->w < CAUGHT_TILE || s->h < CAUGHT_TILE) return false;
    for (int i = 0; i <= 1024; i++) s->cube[i] = cbrtf((float)i / 1024.f);
    for (int i = 0; i < 256; i++) s->light[i] = material_to_linear((float)i / 255.f);
    float lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX};
    double flat = 0.;
    for (size_t t = 0; t < me->corners.n / 3; t++) {
        if ((slots ? AT(*slots, t) : 0) != mat) continue;
        const V3 q[3] = {AT(me->at, AT(me->corners, t * 3)), AT(me->at, AT(me->corners, t * 3 + 1)), AT(me->at, AT(me->corners, t * 3 + 2))}, out = cross(sub(q[1], q[0]), sub(q[2], q[0]));
        const V2 u[3] = {corner(s, t * 3), corner(s, t * 3 + 1), corner(s, t * 3 + 2)};
        const float area = len(out) / 2.f, on = fabsf((u[1].c[0] - u[0].c[0]) * (u[2].c[1] - u[0].c[1]) - (u[1].c[1] - u[0].c[1]) * (u[2].c[0] - u[0].c[0])) / 2.f;
        if (!isfinite(area) || !isfinite(on) || !(area > 0.f)) continue;
        PUSH(m, s->tris, (uint32_t)t);
        PUSH(m, s->face, unit(out));
        PUSH(m, s->metres, on > 1e-6f ? sqrtf(area / on) : 0.f);
        s->area += (double)area;
        flat += (double)on;
        for (int k = 0; k < 3; k++) for (int d = 0; d < 2; d++) { lo[d] = leastf(lo[d], u[k].c[d]); hi[d] = mostf(hi[d], u[k].c[d]); }
    }
    if (!s->tris.n || !(flat > 100.)) return false;
    // Pieces laid whole pictures aside of the first are still one use each; what goes over the edge, or over the whole more than once, repeats.
    s->tiled = flat > 1.6 * (double)s->w * (double)s->h || hi[0] - lo[0] > (float)s->w * 1.02f || hi[1] - lo[1] > (float)s->h * 1.02f;
    if (!s->tiled) { const float x0 = floorf(lo[0] / (float)s->w + .02f), y0 = floorf(lo[1] / (float)s->h + .02f); s->tiled = hi[0] > (x0 + 1.02f) * (float)s->w || hi[1] > (y0 + 1.02f) * (float)s->h; }
    pieces(m, s, review_size(me));
    SIZED(m, s->own, s->w * s->h);
    FILL(s->own, CAUGHT_NONE);
    // What is laid again and again is full after a few times over: the rest of it would only be laid on top.
    double full = s->tiled ? 3. * (double)s->w * (double)s->h : INFINITY;
    for (size_t i = 0; i < s->tris.n && full > 0.; i++) {
        V2 u[3];
        float off[2];
        for (size_t k = 0; k < 3; k++) u[k] = corner(s, (size_t)s->tris.p[i] * 3 + k);
        const float side[2] = {(float)s->w, (float)s->h};
        for (int d = 0; d < 2; d++) off[d] = floorf((u[0].c[d] + u[1].c[d] + u[2].c[d]) / 3.f / side[d]) * side[d];
        for (int k = 0; k < 3; k++) for (int d = 0; d < 2; d++) u[k].c[d] -= off[d];
        full -= (double)leastf(fabsf((u[1].c[0] - u[0].c[0]) * (u[2].c[1] - u[0].c[1]) - (u[1].c[1] - u[0].c[1]) * (u[2].c[0] - u[0].c[0])) / 2.f, (float)s->w * (float)s->h);
        laid(s, (uint32_t)i, u);
    }
    s->pixel = flat > 0. ? (float)sqrt(s->area / flat) : 0.f;
    return true;
}
/// The dot of another picture of the same stuff at the middle of a pixel of the grid; one that is laid otherwise is read where it lies.
Rgba caught_dot(const CaughtStuff *s, const MatLaid *a, size_t x, size_t y) {
    const Picture *p = a->of;
    const MatLaid *c = &s->a->color_map;
    size_t X, Y;
    if (!memcmp(a->by, c->by, sizeof a->by)) { X = (x * 2 + 1) * p->wide / (s->w * 2); Y = (y * 2 + 1) * p->high / (s->h * 2); }
    else {
        // Back from the grid to the UVs, and on into the other's.
        const float gx = ((float)x + .5f) / (float)s->w - c->by[0][2], gy = ((float)y + .5f) / (float)s->h - c->by[1][2], det = c->by[0][0] * c->by[1][1] - c->by[0][1] * c->by[1][0];
        if (!(fabsf(det) > 1e-12f)) return (Rgba){{128, 128, 255, 255}};
        const float u = (gx * c->by[1][1] - gy * c->by[0][1]) / det, v = (gy * c->by[0][0] - gx * c->by[1][0]) / det;
        X = place((double)(over(a->by[0][0] * u + a->by[0][1] * v + a->by[0][2]) * (float)p->wide));
        Y = place((double)(over(a->by[1][0] * u + a->by[1][1] * v + a->by[1][2]) * (float)p->high));
    }
    return picture_dot(p, X < p->wide ? X : p->wide - 1, Y < p->high ? Y : p->high - 1);
}
bool caught_tile(const CaughtStuff *s, size_t tx, size_t ty, CaughtTile *o) {
    size_t n = 0;
    for (size_t y = ty; y < ty + CAUGHT_TILE && y < s->h; y += 4) for (size_t x = tx; x < tx + CAUGHT_TILE && x < s->w; x += 4) n += s->own.p[y * s->w + x] != CAUGHT_NONE;
    if (n < 24) return false;
    const Material *a = s->a;
    const MatLaid *maps[3] = {&a->color_map, &a->orm_map, &a->normal_map};
    // What is laid as the colour is lies straight on the grid: its columns and rows are worked out once.
    size_t across[3][CAUGHT_WIDE], down[3][CAUGHT_WIDE], x[CAUGHT_WIDE], y[CAUGHT_WIDE];
    bool same[3];
    for (int i = 0; i < CAUGHT_WIDE; i++) {
        const int64_t W = (int64_t)s->w, H = (int64_t)s->h, rx = (int64_t)tx + i - CAUGHT_RIM, ry = (int64_t)ty + i - CAUGHT_RIM;
        x[i] = (size_t)(((rx % W) + W) % W);
        y[i] = (size_t)(((ry % H) + H) % H);
    }
    for (int k = 0; k < 3; k++) {
        same[k] = maps[k]->of && !memcmp(maps[k]->by, a->color_map.by, sizeof a->color_map.by);
        if (same[k]) for (int i = 0; i < CAUGHT_WIDE; i++) { across[k][i] = (x[i] * 2 + 1) * maps[k]->of->wide / (s->w * 2); down[k][i] = (y[i] * 2 + 1) * maps[k]->of->high / (s->h * 2); }
    }
    for (int j = 0; j < CAUGHT_WIDE; j++) for (int i = 0; i < CAUGHT_WIDE; i++) {
        const int at = j * CAUGHT_WIDE + i;
        Rgba q[3] = {{{0}}};
        for (int k = 0; k < 3; k++) if (maps[k]->of) q[k] = same[k] ? picture_dot(maps[k]->of, across[k][i], down[k][j]) : caught_dot(s, maps[k], x[i], y[j]);
        o->l[at] = s->cube[(int)((.2126f * s->light[q[0].c[0]] + .7152f * s->light[q[0].c[1]] + .0722f * s->light[q[0].c[2]]) * 1024.f)];
        o->r[at] = a->rough;
        o->k[at] = a->metal;
        if (a->orm_map.of) { o->r[at] *= (float)q[1].c[1] / 255.f; o->k[at] *= (float)q[1].c[2] / 255.f; }
        o->n[0][at] = o->n[1][at] = 0.f;
        if (a->normal_map.of) {
            const float z = mostf((float)q[2].c[2] / 127.5f - 1.f, .1f);
            for (int k = 0; k < 2; k++) o->n[k][at] = ((float)q[2].c[k] / 127.5f - 1.f) / z * a->bump;
        }
    }
    return true;
}
V3 caught_linear(const CaughtStuff *s, size_t x, size_t y) { const Rgba c = caught_dot(s, &s->a->color_map, x, y); return v3(s->light[c.c[0]], s->light[c.c[1]], s->light[c.c[2]]); }
/// OKLab of a colour in linear numbers.
V3 caught_eye(V3 c) {
    const float l = cbrtf(.4122214708f * c.c[0] + .5363325363f * c.c[1] + .0514459929f * c.c[2]), a = cbrtf(.2119034982f * c.c[0] + .6806995451f * c.c[1] + .1073969566f * c.c[2]), b = cbrtf(.0883024619f * c.c[0] + .2817188376f * c.c[1] + .6299787005f * c.c[2]);
    return v3(.2104542553f * l + .793617785f * a - .0040720468f * b, 1.9779984951f * l - 2.428592205f * a + .4505937099f * b, .0259040371f * l + .7827717662f * a - .808675766f * b);
}
void caught_mean(const float *of, int r, float *out) {
    enum { W = CAUGHT_WIDE };
    float by[W * W], sum[W];
    const float each = 1.f / (float)((2 * r + 1) * (2 * r + 1));
    for (int i = 0; i < W; i++) sum[i] = 0.f;
    for (int i = 0; i < W * W; i++) out[i] = 0.f;
    for (int i = 0; i < W * W; i++) by[i] = 0.f;
    for (int j = 0; j < W; j++) for (int k = -r; k <= r; k++) for (int i = r; i < W - r; i++) by[j * W + i] += of[j * W + i + k];
    // Down by sums that run on: what goes in at the front goes out at the back.
    for (int j = 0; j < W; j++) {
        for (int i = 0; i < W; i++) sum[i] += by[j * W + i];
        if (j > 2 * r) for (int i = 0; i < W; i++) sum[i] -= by[(j - 2 * r - 1) * W + i];
        if (j >= 2 * r) for (int i = 0; i < W; i++) out[(j - r) * W + i] = sum[i] * each;
    }
}
V3 caught_at(const CaughtStuff *s, size_t x, size_t y, uint32_t *tri) {
    uint32_t i = s->own.p[y * s->w + x];
    // One in use near by, for the middle of a tile that has a gap there.
    for (int r = 1; i == CAUGHT_NONE && r < CAUGHT_TILE; r++) for (int k = 0; k < 8 && i == CAUGHT_NONE; k++) i = caught_own(s, (int64_t)x + (k % 3 - 1) * r, (int64_t)y + (k / 3 - 1) * r);
    if (i == CAUGHT_NONE) i = 0;
    *tri = AT(s->tris, i);
    const size_t t = (size_t)*tri * 3;
    const Mesh *me = s->b->mesh;
    V2 u[3];
    for (size_t k = 0; k < 3; k++) u[k] = corner(s, t + k);
    const float W = (float)s->w, H = (float)s->h, ox = floorf((u[0].c[0] + u[1].c[0] + u[2].c[0]) / 3.f / W) * W, oy = floorf((u[0].c[1] + u[1].c[1] + u[2].c[1]) / 3.f / H) * H;
    const float X = (float)x + .5f + ox, Y = (float)y + .5f + oy, det = (u[1].c[0] - u[0].c[0]) * (u[2].c[1] - u[0].c[1]) - (u[1].c[1] - u[0].c[1]) * (u[2].c[0] - u[0].c[0]);
    float a = 1.f / 3.f, c = 1.f / 3.f;
    if (fabsf(det) > 1e-9f) {
        a = withinf(((X - u[0].c[0]) * (u[2].c[1] - u[0].c[1]) - (Y - u[0].c[1]) * (u[2].c[0] - u[0].c[0])) / det, 0.f, 1.f);
        c = withinf(((u[1].c[0] - u[0].c[0]) * (Y - u[0].c[1]) - (u[1].c[1] - u[0].c[1]) * (X - u[0].c[0])) / det, 0.f, 1.f - a);
    }
    const V3 p = AT(me->at, AT(me->corners, t)), q = AT(me->at, AT(me->corners, t + 1)), r = AT(me->at, AT(me->corners, t + 2));
    return add(p, add(mul(sub(q, p), a), mul(sub(r, p), c)));
}

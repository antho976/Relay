// The normal picture: whether it is one, and whether its green points up.
//
// A true one is the slope of some height: how its slope across changes downward is how its slope down changes across, but for the sign that says which way
// green points. Asked of the whole at once that drowns in what the grain of a scan and the squares of a JPEG do; so each small square of it is asked by itself, at
// four sizes, and they are counted. Of sound files nine squares in ten that know say the same.
#include "skin_of/in.h"

enum { BLOCK = 24, SIZES_ = 4 };
typedef struct { size_t w, h; Floats x, y; Ids chart; } Slopes;
typedef struct { uint32_t n, wrong, right, sure, sound; } Votes;
typedef struct { uint32_t x, y, size; uint8_t side; } Bad;          // a square whose green points down; `side`: 1 on a mirrored piece
LIST(Bad, Bads);

static Slopes smaller(Mem *m, const Slopes *s) {
    Slopes o = {.w = s->w / 2, .h = s->h / 2};
    SIZED(m, o.x, o.w * o.h);
    SIZED(m, o.y, o.w * o.h);
    SIZED(m, o.chart, o.w * o.h);
    for (size_t y = 0; y < o.h; y++) for (size_t x = 0; x < o.w; x++) {
        const size_t i = 2 * y * s->w + 2 * x, at[4] = {i, i + 1, i + s->w, i + s->w + 1}, to = y * o.w + x;
        float a = 0.f, b = 0.f;
        uint32_t c = AT(s->chart, i);
        for (int k = 0; k < 4; k++) { a += AT(s->x, at[k]); b += AT(s->y, at[k]); if (AT(s->chart, at[k]) != c) c = PROBE_NONE; }
        o.x.p[to] = a / 4.f;
        o.y.p[to] = b / 4.f;
        o.chart.p[to] = c;
    }
    return o;
}
/// Of each square and side: how its two slopes go together, 2 where it does not know; and a place in it.
typedef struct { float r[2]; uint32_t at[2][2]; } Square;
LIST(Square, Squares);
typedef struct { const DyedStuff *a; const Slopes *s; Squares all; size_t across; } Counting;
static void squares(void *of, size_t from, size_t to) {
    const Counting *w = of;
    const DyedStuff *a = w->a;
    const Slopes *s = w->s;
    for (size_t b = from; b < to; b++) {
        const size_t by = 1 + b / w->across * BLOCK, bx = 1 + b % w->across * BLOCK;
        double aa[2] = {0., 0.}, bb[2] = {0., 0.}, ab[2] = {0., 0.};
        uint32_t n[2] = {0, 0};
        Square o = {{2.f, 2.f}, {{0, 0}, {0, 0}}};
        for (size_t y = by; y < by + BLOCK; y++) for (size_t x = bx; x < bx + BLOCK; x++) {
            const size_t i = y * s->w + x;
            const uint32_t c = s->chart.p[i];
            if (c == PROBE_NONE || s->chart.p[i - 1] != c || s->chart.p[i + 1] != c || s->chart.p[i - s->w] != c || s->chart.p[i + s->w] != c) continue;
            const double p = (double)(s->x.p[i + s->w] - s->x.p[i - s->w]), q = (double)(s->y.p[i + 1] - s->y.p[i - 1]);
            const bool side = !a->tiles && a->mirrored && c < a->charts && a->mirrored[c], back = a->turned && c < a->charts && a->turned[c] < 0.;
            aa[side] += p * p; bb[side] += q * q; ab[side] += back ? -p * q : p * q;
            if (++n[side] == 40) { o.at[side][0] = (uint32_t)x; o.at[side][1] = (uint32_t)y; }
        }
        for (int k = 0; k < 2; k++) {
            if (n[k] < BLOCK * BLOCK / 4) continue;
            // One that leans only one way, a groove or an edge, knows nothing of the other.
            const double low = least(aa[k], bb[k]);
            if (low < 2e-4 * (double)n[k] || low < .1 * most(aa[k], bb[k])) continue;
            o.r[k] = (float)(ab[k] / sqrt(aa[k] * bb[k]));
        }
        AT(w->all, b) = o;
    }
}
static void count(Dyed *d, const Slopes *s, uint32_t size, Votes out[2], Bads *bad) {
    if (s->w < BLOCK + 2 || s->h < BLOCK + 2) return;
    Counting w = {.a = d->a, .s = s, .across = (s->w - 2) / BLOCK};
    SIZED(d->m, w.all, w.across * ((s->h - 2) / BLOCK));
    share(w.all.n, 64, d->threads, squares, &w);
    for (size_t b = 0; b < w.all.n; b++) for (int k = 0; k < 2; k++) {
        const Square *q = &w.all.p[b];
        const float r = q->r[k];
        if (r > 1.5f) continue;
        out[k].n++;
        out[k].wrong += r > .3f;
        out[k].right += r < -.3f;
        out[k].sure += r > .6f;
        out[k].sound += r < -.6f;
        if (r > .3f) PUSH(d->m, *bad, ((Bad){q->at[k][0] * size, q->at[k][1] * size, BLOCK * size, (uint8_t)k}));
    }
}
static bool leads(uint32_t a, uint32_t b, uint32_t n) { return a * 4 >= n && a >= 5 * b; }

/// What it is instead, and how to mend it; NULL: it may well be one.
static const char *no_relief(Dyed *d, const Picture *p, const DyedGrid *g, const char **fix) {
    Mem *m = d->m;
    const DyedStuff *a = d->a;
    uint32_t n = 0, tall[3][256] = {{0}}, gray = 0, odd = 0, back = 0;
    double sum = 0., two = 0.;
    const size_t step = 1 + g->w * g->h / 200000;
    for (size_t i = 0; i < g->own.n; i += step) {
        if (g->own.p[i] == PROBE_NONE) continue;
        const Rgba c = dyed_px(p, g, i % g->w, i / g->w);
        const float x = (float)c.c[0] / 127.5f - 1.f, y = (float)c.c[1] / 127.5f - 1.f, z = (float)c.c[2] / 127.5f - 1.f;
        n++;
        for (int k = 0; k < 3; k++) tall[k][c.c[k]]++;
        gray += abs(c.c[0] - c.c[1]) < 9 && abs(c.c[1] - c.c[2]) < 9;
        odd += fabsf(sqrtf(x * x + y * y + z * z) - 1.f) > .25f;
        back += z < 0.f;
        sum += (double)c.c[0]; two += (double)c.c[0] * (double)c.c[0];
    }
    if (n < 64) return NULL;
    int mid[3];
    for (int k = 0; k < 3; k++) { uint32_t s = 0; mid[k] = 0; while (mid[k] < 255 && (s += tall[k][mid[k]]) * 2 < n) mid[k]++; }
    if (a->maps[PROBE_COLOR] == p && odd > n / 10) { *fix = "the normal picture there, or none"; return "is its colour picture"; }
    if (gray > n * 97ull / 100 && odd > n / 5) {
        if (sqrt(most(two / n - sum / n * sum / n, 0.)) < 1.) { *fix = "128, 128, 255 is flat; or leave it out"; return SAY("is one grey, %d: that is no direction", mid[0]); }
        *fix = "make slopes of it: red -dh/dx, green dh/dy with y down, blue 1, made one long, then half of it plus a half";
        return "is grey: a height, not which way the surface looks";
    }
    if (mid[2] >= 246 && mid[0] >= 180 && mid[0] <= 196 && mid[1] >= 180 && mid[1] <= 196) { *fix = "write its numbers as they are: x * 127.5 + 127.5, with no conversion to sRGB"; return SAY("was brightened as a colour is: flat is %d, %d there and should be 128, 128, so all of it leans to a corner", mid[0], mid[1]); }
    if (mid[2] >= 240 && mid[0] >= 48 && mid[0] <= 62 && mid[1] >= 48 && mid[1] <= 62) { *fix = "read and write it as numbers, not as sRGB"; return SAY("was darkened as a colour is made linear: flat is %d, %d there and should be 128, 128, so all of it leans to a corner", mid[0], mid[1]); }
    // Directions of the model itself, not of its surface: they are where the surface looks, all round.
    if (back > n / 8 && odd < n / 5) {
        // The best turn, stretch and mirror of the one that gives the other, since nobody knows how the model stood when it was baked.
        double ww[3][3] = {{0.}}, wn[3][3] = {{0.}}, nn = 0., many = 0.;
        for (size_t i = 0; i < g->own.n && !a->tiles; i += step) {
            const uint32_t t = g->own.p[i];
            if (t == PROBE_NONE) continue;
            const Rgba c = dyed_px(p, g, i % g->w, i / g->w);
            const Tri3 q = dyed_tri(d->f, a->tris[t]);
            const V3 w = unit(cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0]))), is_ = v3((float)c.c[0] / 127.5f - 1.f, (float)c.c[1] / 127.5f - 1.f, (float)c.c[2] / 127.5f - 1.f);
            for (int r = 0; r < 3; r++) for (int k = 0; k < 3; k++) { ww[r][k] += (double)w.c[r] * (double)w.c[k]; wn[r][k] += (double)w.c[r] * (double)is_.c[k]; }
            nn += (double)dot(is_, is_);
            many += 1.;
        }
        double with = 0., own[3][3];
        memcpy(own, wn, sizeof own);
        for (int r = 0; r < 3; r++) ww[r][r] += 1e-3 * many + 1e-9;
        for (int r = 0; r < 3; r++) for (int q = 0; q < 3; q++) {
            if (q == r) continue;
            const double by = ww[q][r] / ww[r][r];
            for (int k = 0; k < 3; k++) { ww[q][k] -= by * ww[r][k]; wn[q][k] -= by * wn[r][k]; }
        }
        for (int r = 0; r < 3; r++) for (int k = 0; k < 3; k++) with += wn[r][k] / ww[r][r] * own[r][k];
        if (many > 50. && with > .6 * nn) { *fix = "bake it in tangent space, where flat is 128, 128, 255"; return "holds directions of the model (object space), not of its surface"; }
    }
    return NULL;
}

typedef struct { const DyedStuff *a; const Picture *p; const DyedGrid *g; Slopes *s; } Leaning;
static void leanings(void *of, size_t from, size_t to) {
    const Leaning *l = of;
    for (size_t y = from; y < to; y++) for (size_t x = 0; x < l->g->w; x++) {
        const size_t i = y * l->g->w + x;
        const Rgba c = dyed_px(l->p, l->g, x, y);
        const float z = (float)c.c[2] / 127.5f - 1.f;
        l->s->chart.p[i] = z < .15f ? PROBE_NONE : dyed_chart(l->a, l->g->own.p[i]);
        l->s->x.p[i] = z < .15f ? 0.f : ((float)c.c[0] / 127.5f - 1.f) / z;
        l->s->y.p[i] = z < .15f ? 0.f : ((float)c.c[1] / 127.5f - 1.f) / z;
    }
}

void dyed_relief(Dyed *d) {
    Mem *m = d->m;
    const DyedStuff *a = d->a;
    const Picture *p = a->maps[PROBE_NORMAL];
    const DyedGrid g = dyed_grid(m, a, p, d->threads);
    const ProbeSpots none = {0};
    const Tri3s bare = {0};
    const char *fix = "", *is = no_relief(d, p, &g, &fix);
    if (is) { dyed_tell(d, "normal_not", SAY("%sits normal picture %s", a->of, is), fix, none, NULL, bare); return; }
    Slopes s = {.w = g.w, .h = g.h};
    SIZED(m, s.x, g.w * g.h);
    SIZED(m, s.y, g.w * g.h);
    SIZED(m, s.chart, g.w * g.h);
    Leaning way = {a, p, &g, &s};
    share(g.h, 32, d->threads, leanings, &way);
    Votes v[SIZES_][2] = {{{0}}};
    Bads bad[SIZES_] = {{0}};
    for (int k = 0; k < SIZES_; k++) {
        count(d, &s, 1u << k, v[k], &bad[k]);
        for (int i = 0; i < 2; i++) { const double n = most((double)v[k][i].n, 1.); const double x[5] = {(double)v[k][i].n, v[k][i].wrong / n, v[k][i].right / n, v[k][i].sure / n, v[k][i].sound / n}; memcpy(d->n->votes[i][k], x, sizeof x); }
        if (k + 1 < SIZES_) s = smaller(m, &s);
    }
    // One size by itself may be the grain of how it was made; two that follow each other are the relief.
    bool wrong[2] = {false, false}, right[2] = {false, false};
    for (int i = 0; i < 2; i++) for (int k = 0; k + 1 < SIZES_; k++) {
        if (v[k][i].n < 12 || v[k + 1][i].n < 4) continue;
        wrong[i] |= leads(v[k][i].wrong, v[k][i].right, v[k][i].n) && leads(v[k + 1][i].wrong, v[k + 1][i].right, v[k + 1][i].n);
        right[i] |= leads(v[k][i].right, v[k][i].wrong, v[k][i].n) && leads(v[k + 1][i].right, v[k + 1][i].wrong, v[k + 1][i].n);
    }
    // Two pictures in one: some squares surely so and others surely not, or the fine of it one way and the large the other.
    int two = -1;
    for (int k = 0; k + 1 < SIZES_ && two < 0; k++) {
        const uint32_t n = v[k][0].n + v[k][1].n, w = v[k][0].sure + v[k][1].sure, r = v[k][0].sound + v[k][1].sound;
        if (n >= 40 && w * 5 >= n && r * 5 >= n && !(v[k][0].n * 5 >= n && v[k][1].n * 5 >= n && (leads(v[k][0].sure, v[k][0].sound, v[k][0].n) != leads(v[k][1].sure, v[k][1].sound, v[k][1].n)))) two = k;
        for (int j = k + 1; j < SIZES_ && two < 0; j++) {
            const uint32_t n2 = v[j][0].n + v[j][1].n, r2 = v[j][0].sound + v[j][1].sound, w2 = v[j][0].sure + v[j][1].sure;
            if (n >= 40 && n2 >= 12 && leads(w, r, n) && leads(r2, w2, n2) && w * 2 >= n && r2 * 2 >= n2) two = k;
            const uint32_t fine = v[k][0].wrong + v[k][1].wrong, up = v[k][0].right + v[k][1].right, large = v[j][0].right + v[j][1].right, down = v[j][0].wrong + v[j][1].wrong;
            if (j >= k + 2 && n >= 100 && n2 >= 40 && fine * 4 >= n * 3 && fine >= 20 * up && large * 5 >= n2 && large >= 8 * down) two = k;
        }
    }
    const bool partly = wrong[0] != wrong[1] && (wrong[0] ? right[1] : right[0]);
    if (two < 0 && !wrong[0] && !wrong[1]) return;
    if (two < 0 && !partly) {
        if (right[0] || right[1]) return;
        dyed_tell(d, "normal_green", SAY("%sits normal picture has green pointing down (DirectX): bumps are lit from below", a->of), "turn green over (255 - green): glTF and this tool want it up; Unreal turns it over itself on import of a .glb", none, NULL, bare);
        return;
    }
    // Where: the squares that are wrong, on the surface.
    ProbeSpots at = {0};
    Tri3s faces = {0};
    const int side = wrong[1] ? 1 : 0;
    double area = 0.;
    size_t many = 0, all = 0;
    if (partly && two < 0) {
        for (size_t i = 0; i < a->charts; i++) { all++; many += a->mirrored[i] == side; }
        for (size_t i = 0; i < a->n; i++) {
            if (a->mirrored[a->chart[i]] != side) continue;
            const Tri3 q = dyed_tri(d->f, a->tris[i]);
            const float x = (float)dyed_area(&q);
            area += (double)x;
            PUSH(m, at, ((ProbeSpot){mul(add(add(q.p[0], q.p[1]), q.p[2]), 1.f / 3.f), x, 1, AT(d->f->part, a->tris[i]), NULL}));
            if (d->f->marked) PUSH(m, faces, q);
        }
        const ProbeSpots w = probe_grouped(m, &at, a->s->big * .08f);
        dyed_tell(d, "normal_mirrored", SAY("%sits normal picture is wrong on the %s UV pieces (%zu of %zu, %s of the surface): there dents read as bumps. %s", a->of, side ? "mirrored" : "unmirrored", many, all, dyed_share(m, a->area > 0. ? area / a->area : 0.), probe_where(m, d->f, &w, 3, NULL)),
            "bake with the third axis turned over where a UV piece is mirrored, or turn green over on those pieces", at, "m2", faces);
        return;
    }
    for (size_t i = 0; i < bad[two].n && !a->tiles; i++) {
        const Bad *b = &bad[two].p[i];
        const uint32_t t = AT(g.own, (size_t)b->y * g.w + b->x);
        if (t == PROBE_NONE) continue;
        const double wide_ = dyed_metres(a, t, g.w, g.h) * (double)b->size;
        PUSH(m, at, ((ProbeSpot){dyed_at(a, &g, b->x, b->y), (float)(wide_ * wide_), 1, AT(d->f->part, a->tris[t]), NULL}));
        if (d->f->marked) PUSH(m, faces, dyed_tri(d->f, a->tris[t]));
    }
    const ProbeSpots w = probe_grouped(m, &at, a->s->big * .08f);
    dyed_tell(d, "normal_mixed", SAY("%sits normal picture is two that disagree: green points down in %s of it at about %u pixels' size, and up in the rest%s%s", a->of, dyed_share(m, (double)(v[two][0].sure + v[two][1].sure) / (double)(v[two][0].n + v[two][1].n)), 3u << two, at.n ? ": " : "", at.n ? probe_where(m, d->f, &w, 3, NULL) : ""),
        "turn green over in the fine one before the two are laid over each other", at, "m2", faces);
}

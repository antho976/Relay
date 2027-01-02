// What lies beyond the pieces of a picture: a game's smaller copies of it mix that in, and it shows as a line on every seam. And places that are blurred
// where all the rest is sharp.
#include "skin_of/in.h"

enum { RINGS = 4, SQUARE = 16, LAG = 8 };
typedef struct { uint32_t at, from; } Step;
LIST(Step, Steps);
static float far(V3 a, V3 b) { return len(sub(a, b)); }

static void beyond(Dyed *d, const DyedGrid *g, const V3s *lab) {
    static const int BY[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    Mem *m = d->m;
    const DyedStuff *a = d->a;
    const size_t w = g->w, h = g->h;
    Flags had = {0};
    Steps now = {0}, next = {0};
    SIZED(m, had, w * h);
    for (size_t i = 0; i < w * h; i++) had.p[i] = g->own.p[i] != PROBE_NONE;
    // The rim: a pixel in use beside one that is not, or beside another piece.
    double n[RINGS] = {0.}, bad[RINGS] = {0.}, long_ = 0., lined = 0., inside = 0.;
    ProbeSpots at = {0};
    Tri3s faces = {0};
    V3 out = v3(0.f, 0.f, 0.f), in = out;
    double outs = 0.;
    for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
        const size_t i = y * w + x;
        const uint32_t t = g->own.p[i];
        if (t == PROBE_NONE) continue;
        for (int k = 0; k < 4; k++) {
            const int64_t X = (int64_t)x + BY[k][0], Y = (int64_t)y + BY[k][1], X2 = (int64_t)x - 2 * BY[k][0], Y2 = (int64_t)y - 2 * BY[k][1];
            if (X < 0 || Y < 0 || X >= (int64_t)w || Y >= (int64_t)h || X2 < 0 || Y2 < 0 || X2 >= (int64_t)w || Y2 >= (int64_t)h) continue;
            const size_t j = (size_t)Y * w + (size_t)X, inner = (size_t)Y2 * w + (size_t)X2;
            const uint32_t o = g->own.p[j], own = dyed_chart(a, t);
            const bool other = o != PROBE_NONE && dyed_chart(a, o) != own;
            if (o != PROBE_NONE && !other) continue;
            // Where the piece itself changes at its rim nothing can be told.
            if (g->own.p[inner] == PROBE_NONE || dyed_chart(a, g->own.p[inner]) != own || far(lab->p[inner], lab->p[i]) > .06f) continue;
            const double metres = dyed_metres(a, t, w, h);
            const bool line = far(lab->p[j], lab->p[i]) > .12f;
            n[0] += 1.;
            // Coarse noise is as unlike itself a step inward: that much is no edge.
            const int64_t X3 = (int64_t)x - 3 * BY[k][0], Y3 = (int64_t)y - 3 * BY[k][1];
            if (X3 >= 0 && Y3 >= 0 && X3 < (int64_t)w && Y3 < (int64_t)h) inside += far(lab->p[(size_t)Y3 * w + (size_t)X3], lab->p[i]) > .12f;
            bad[0] += line;
            long_ += metres;
            if (line) {
                lined += metres;
                out = add(out, lab->p[j]); in = add(in, lab->p[i]); outs += 1.;
                PUSH(m, at, ((ProbeSpot){dyed_at(a, g, x, y), (float)metres, 1, AT(d->f->part, a->tris[t]), NULL}));
                if (d->f->marked) PUSH(m, faces, dyed_tri(d->f, a->tris[t]));
            }
            if (!other && !had.p[j]) { had.p[j] = 1; PUSH(m, now, ((Step){(uint32_t)j, (uint32_t)i})); }
        }
    }
    for (int ring = 1; ring < RINGS; ring++) {
        next.n = 0;
        for (size_t s = 0; s < now.n; s++) {
            const size_t x = now.p[s].at % w, y = now.p[s].at / w;
            for (int k = 0; k < 4; k++) {
                const int64_t X = (int64_t)x + BY[k][0], Y = (int64_t)y + BY[k][1];
                if (X < 0 || Y < 0 || X >= (int64_t)w || Y >= (int64_t)h) continue;
                const size_t j = (size_t)Y * w + (size_t)X;
                if (had.p[j]) continue;
                had.p[j] = 1;
                PUSH(m, next, ((Step){(uint32_t)j, now.p[s].from}));
                n[ring] += 1.;
                bad[ring] += far(lab->p[j], lab->p[now.p[s].from]) > .12f;
            }
        }
        const Steps t = now;
        now = next;
        next = t;
    }
    for (int k = 0; k < RINGS; k++) d->n->ring[k] = n[k] > 0. ? bad[k] / n[k] : 0.;
    // The pixel right beyond is often still filled, by whoever drew half a pixel more; the second is what the first smaller copy mixes in.
    const double here = n[0] > 0. ? (bad[0] - 1.2 * inside) / n[0] : 0., next_ = n[1] > 0. ? bad[1] / n[1] - 1.2 * inside / most(n[0], 1.) : 0.;
    const bool second = here < .35 && next_ > .6;
    if (second) lined = long_ * bad[1] / n[1];
    d->n->ring_n = lined / most((double)a->s->big, 1e-9);
    if (n[0] < 60. || !(here > .35 || second) || lined < .3 * (double)a->s->big || !at.n) return;
    const ProbeSpots seen = probe_grouped(m, &at, a->s->big * .08f);
    const float light = (float)(outs > 0. ? (double)out.c[0] / outs : 0.), own = (float)(outs > 0. ? (double)in.c[0] / outs : 0.);
    dyed_tell(d, "uv_bleed", SAY("%s%s beyond the edge of its UV pieces the picture is %s: along %s of seams (%s of them) that mixes in, a %s line from a few metres off. %s", a->of, second ? "two pixels" : "right", light < .15f ? "black" : light > .93f ? "white" : "another colour", probe_mm(m, lined), dyed_share(m, lined / most(long_, 1e-12)), light < own ? "dark" : "light", probe_where(m, d->f, &seen, 2, NULL)),
        SAY("spread each piece's own colour %u pixels outward over what is unused", (unsigned)most(4., (double)w / 128.)), at, "m", faces);
}

// ---- blur: how little changes from pixel to pixel where much does over eight
typedef struct { float metres, area; uint8_t pixels; uint32_t own; uint32_t x, y; } Patch_;
LIST(Patch_, Patches_);
typedef struct { const Dyed *d; const DyedGrid *g; const V3s *lab; Patches_ all; } Look_;
static void squares(void *of, size_t from, size_t to) {
    Look_ *l = of;
    const DyedGrid *g = l->g;
    const DyedStuff *a = l->d->a;
    const size_t w = g->w, across = w / SQUARE;
    for (size_t b = from; b < to; b++) {
        const size_t bx = b % across * SQUARE, by = b / across * SQUARE;
        double sum[4] = {0.};
        uint32_t n = 0, own = PROBE_NONE, ox = 0, oy = 0;
        AT(l->all, b) = (Patch_){.own = PROBE_NONE};
        for (size_t y = by; y < by + SQUARE; y++) for (size_t x = bx; x < bx + SQUARE; x++) {
            if (x < LAG || y < LAG || x + LAG >= w || y + LAG >= g->h) continue;
            const size_t i = y * w + x;
            const uint32_t t = g->own.p[i], c = dyed_chart(a, t);
            if (t == PROBE_NONE || dyed_chart(a, g->own.p[i - LAG]) != c || dyed_chart(a, g->own.p[i + LAG]) != c || dyed_chart(a, g->own.p[i - LAG * w]) != c || dyed_chart(a, g->own.p[i + LAG * w]) != c) continue;
            for (int k = 0; k < 4; k++) {
                const size_t f = (size_t)1 << k;
                sum[k] += (double)(fabsf(2.f * l->lab->p[i].c[0] - l->lab->p[i - f].c[0] - l->lab->p[i + f].c[0]) + fabsf(2.f * l->lab->p[i].c[0] - l->lab->p[i - f * w].c[0] - l->lab->p[i + f * w].c[0]));
            }
            if (++n == 40 || own == PROBE_NONE) { own = t; ox = (uint32_t)x; oy = (uint32_t)y; }
        }
        if (n < SQUARE * SQUARE / 3) continue;
        // What the steps of eight bits make by themselves is taken off.
        for (int k = 0; k < 4; k++) sum[k] = most(sum[k] / (double)n - .003, 0.);
        if (sum[3] < .01) continue;
        const bool sharp = sum[0] > .16 * sum[3], soft = sum[1] < .11 * sum[3];
        const double metres = dyed_metres(a, own, w, g->h);
        AT(l->all, b) = (Patch_){(float)metres * (sharp ? 1.f : soft ? 8.f : 3.f), (float)(metres * metres * (double)n), sharp ? 1 : soft ? 8 : 3, own, ox, oy};
    }
}
static int by_metres(const void *a, const void *b) { const Patch_ *x = a, *y = b; return x->metres < y->metres ? -1 : x->metres > y->metres ? 1 : 0; }
static void blur(Dyed *d, const DyedGrid *g, const V3s *lab) {
    Mem *m = d->m;
    const DyedStuff *a = d->a;
    Look_ l = {d, g, lab, {0}};
    Patches_ is = {0};
    if (g->w < 256 || g->h < 256) return;
    SIZED(m, l.all, (g->w / SQUARE) * (g->h / SQUARE));
    share(l.all.n, 64, d->threads, squares, &l);
    double all = 0., sum = 0., soft = 0., sharp = 0.;
    // What was enlarged is soft all over. One soft line, as of a shade that fades out beside a sharp edge or where hair thins out, is as it was meant: it has what is plain on both its sides.
    Flags alone_ = {0};
    SIZED(m, alone_, l.all.n);
    const size_t wide_ = g->w / SQUARE, high_ = g->h / SQUARE;
    for (size_t i = 0; i < l.all.n; i++) {
        size_t n = 0;
        const size_t x = i % wide_, y = i / wide_;
        for (size_t k = 0; k < 9; k++) {
            const size_t a_ = x + k % 3, b_ = y + k / 3;          // one further on than it is, for none is below 0
            if (k == 4 || !a_ || !b_ || a_ > wide_ || b_ > high_) continue;
            const Patch_ *b = &AT(l.all, (b_ - 1) * wide_ + a_ - 1);
            n += b->own != PROBE_NONE && b->pixels == 8;
        }
        alone_.p[i] = l.all.p[i].pixels == 8 && n < 5;
    }
    for (size_t i = 0; i < l.all.n; i++) if (alone_.p[i]) l.all.p[i].own = PROBE_NONE;
    for (size_t i = 0; i < l.all.n; i++) if (l.all.p[i].own != PROBE_NONE && l.all.p[i].metres > 0.f) { PUSH(m, is, l.all.p[i]); all += (double)l.all.p[i].area; if (l.all.p[i].pixels < 8) sharp += (double)l.all.p[i].area; }
    if (is.n < 24) return;
    qsort(is.p, is.n, sizeof *is.p, by_metres);
    size_t k = 0;
    while (k + 1 < is.n && (sum += (double)is.p[k].area) * 2. < all) k++;
    const float usual = is.p[k].metres;
    ProbeSpots at = {0};
    Tri3s faces = {0};
    double size = 0.;
    for (size_t i = 0; i < is.n; i++) {
        const Patch_ *b = &is.p[i];
        if (b->pixels < 8 || b->metres < 5.f * usual) continue;
        soft += (double)b->area;
        size += (double)(b->area * b->metres);
        PUSH(m, at, ((ProbeSpot){dyed_at(a, g, b->x, b->y), b->area, 1, AT(d->f->part, a->tris[b->own]), NULL}));
        if (d->f->marked) PUSH(m, faces, dyed_tri(d->f, a->tris[b->own]));
    }
    d->n->soft = soft / most(all, 1e-12);
    d->n->soft_of = all / most(a->area, 1e-12);
    if (!(soft > .03 * all) || !(sharp > .6 * all) || !(soft > .01 * a->s->area)) return;
    const ProbeSpots seen = probe_grouped(m, &at, a->s->big * .08f);
    dyed_tell(d, "blurred", SAY("%sits colour is blurred on %s of what has detail: nothing finer than %s there, %s elsewhere. %s", a->of, dyed_share(m, soft / all), probe_mm(m, size / soft), probe_mm(m, (double)usual), probe_where(m, d->f, &seen, 3, NULL)),
        "paint or bake that place at the picture's full size, not enlarged from a smaller one", at, "m2", faces);
}

void dyed_edges(Dyed *d) {
    Mem *m = d->m;
    const Picture *p = d->a->maps[PROBE_COLOR];
    if (d->a->mat->clear || d->a->tiles || p->wide < 16 || p->high < 16) return;
    const DyedGrid g = dyed_grid(d, p);
    Rgbas px = {0};
    V3s lab = {0};
    SIZED(m, px, g.w * g.h);
    for (size_t y = 0; y < g.h; y++) for (size_t x = 0; x < g.w; x++) px.p[y * g.w + x] = dyed_px(p, &g, x, y);
    SIZED(m, lab, px.n);
    subject_labs(px.p, px.n, d->threads, lab.p);
    beyond(d, &g, &lab);
    blur(d, &g, &lab);
}

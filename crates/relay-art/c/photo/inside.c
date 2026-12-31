// See inside.h.
#include "photo/inside.h"

enum { WAYS = 9, ACROSS = 400 };
BodyOf photo_clay(Mem *m, const BodyOf *b) {
    BodyOf o = *b;
    o.looks = (Materials){0};
    o.painted = true;
    for (size_t i = 0; i < b->looks.n; i++) {
        const Material *is = &b->looks.p[i];
        Material a = material_plain();
        a.name = is->name;
        a.color = v3(0.4f, 0.4f, 0.4f);
        a.rough = 0.75f;
        a.tint = true;
        a.normal_map = is->normal_map;
        a.bump = is->bump;
        a.holes = is->holes;
        a.cut = is->cut;
        a.alpha = is->alpha;
        if (a.holes != HOLES_NONE) a.color_map = is->color_map;
        PUSH(m, o.looks, a);
    }
    return o;
}

// ---- lines
/// Softened by about `s` pixels, with nothing outside the picture: three times the mean of a stretch, which costs the same however wide it is.
static void soften(Mem *m, float *v, size_t w, size_t h, float s) {
    const size_t r = place((double)floorf((sqrtf(4.f * s * s + 1.f) - 1.f) / 2.f + 0.5f));
    if (!r) return;
    const float by = 1.f / (float)(2 * r + 1);
    Floats line = {0}, sum = {0}, was = {0};
    SIZED(m, line, w);
    SIZED(m, sum, w);
    SIZED(m, was, w * h);
    for (int turn = 0; turn < 3; turn++) {
        for (size_t y = 0; y < h; y++) {
            float *o = v + y * w;
            double all = 0.;
            copy(line.p, o, w * sizeof *o);
            for (size_t x = 0; x < r && x < w; x++) all += (double)line.p[x];
            for (size_t x = 0; x < w; x++) {
                if (x + r < w) all += (double)line.p[x + r];
                o[x] = (float)all * by;
                if (x >= r) all -= (double)line.p[x - r];
            }
        }
        copy(was.p, v, w * h * sizeof *v);
        // The sum is made anew now and then, so that what rounding leaves does not grow.
        for (size_t y = 0; y < h; y++) {
            if (y % 64 == 0) {
                FILL(sum, 0.f);
                for (size_t j = y > r ? y - r : 0; j < h && j < y + r; j++) for (size_t x = 0; x < w; x++) sum.p[x] += was.p[j * w + x];
            }
            const float *in = y + r < h ? was.p + (y + r) * w : NULL, *out = y >= r ? was.p + (y - r) * w : NULL;
            float *o = v + y * w;
            if (in) for (size_t x = 0; x < w; x++) sum.p[x] += in[x];
            for (size_t x = 0; x < w; x++) o[x] = sum.p[x] * by;
            if (out) for (size_t x = 0; x < w; x++) sum.p[x] -= out[x];
        }
    }
}
/// What is left of a mask `k` pixels in from its edge.
static Flags inward(Mem *m, const Flags *on, size_t w, size_t h, int k) {
    Flags o = {0}, was = {0};
    SIZED(m, o, on->n);
    SIZED(m, was, on->n);
    copy(o.p, on->p, on->n);
    for (; k > 0; k--) {
        copy(was.p, o.p, o.n);
        for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) { const size_t i = y * w + x; o.p[i] = x && y && x + 1 < w && y + 1 < h && was.p[i] && was.p[i - 1] && was.p[i + 1] && was.p[i - w] && was.p[i + w]; }
    }
    return o;
}
static void slope(const Floats *l, size_t w, size_t i, float g[2]) { g[0] = 0.5f * (l->p[i + 1] - l->p[i - 1]); g[1] = 0.5f * (l->p[i + w] - l->p[i - w]); }
typedef struct { Floats way[WAYS]; } Runs;
/// How strongly lines run each way round each pixel, once they are as strong there as everywhere and what runs so all over is taken off. `in`: clear of the outline.
static Runs runs_of(Mem *m, const Floats *light, const Flags *both, const Flags *in, const Floats *round_, float held, size_t w, size_t h, unsigned threads) {
    Runs o = {0};
    Mem own;
    mem_open(&own);
    const size_t n = w * h;
    const Floats l = sides_blur(&own, light, both, w, h, (float)ACROSS / 400.f, threads);
    Floats much = {0}, near = {0}, here = {0};
    SIZED(&own, much, n);
    SIZED(&own, near, n);
    SIZED(&own, here, n);
    for (int k = 0; k < WAYS; k++) { SIZED(m, o.way[k], n); FILL(o.way[k], 0.f); }
    for (size_t i = 0; i < n; i++) {
        float g[2] = {0.f, 0.f};
        if (in->p[i]) slope(&l, w, i, g);
        much.p[i] = near.p[i] = sqrtf(g[0] * g[0] + g[1] * g[1]);
        here.p[i] = in->p[i] ? 1.f : 0.f;
    }
    soften(&own, near.p, w, h, (float)ACROSS / 8.f);
    soften(&own, here.p, w, h, (float)ACROSS / 8.f);
    for (size_t i = 0; i < n; i++) {
        if (!in->p[i] || !(much.p[i] > 0.f)) continue;
        float g[2];
        slope(&l, w, i, g);
        const float k = leastf(much.p[i] / (near.p[i] / mostf(here.p[i], 1e-3f) + 0.004f), 3.f);
        float way = atan2f(g[1], g[0]) / 3.14159265f * (float)WAYS;
        if (way < 0.f) way += (float)WAYS;
        const float f = way - floorf(way);
        const size_t q = place((double)way) % WAYS;
        o.way[q].p[i] += k * (1.f - f);
        o.way[(q + 1) % WAYS].p[i] += k * f;
    }
    for (int k = 0; k < WAYS; k++) {
        soften(&own, o.way[k].p, w, h, (float)ACROSS / 90.f);
        double all = 0.;
        for (size_t i = 0; i < n; i++) all += (double)o.way[k].p[i];
        const float mean = (float)(all / (double)held);
        for (size_t i = 0; i < n; i++) o.way[k].p[i] -= mean * round_->p[i];
    }
    mem_close(&own);
    return o;
}
/// How much goes on round each pixel: where the picture changes both ways, as at an eye, a corner or the end of a crease; a long edge by itself is little.
static Floats going_on(Mem *m, const Floats *light, const Flags *on, size_t w, size_t h, float side, unsigned threads) {
    static const float S[2] = {1.6f * (float)ACROSS / 300.f, 1.6f * (float)ACROSS / 150.f};
    Floats o = {0}, xx = {0}, yy = {0}, xy = {0}, here = {0};
    const size_t n = w * h;
    Mem own;
    mem_open(&own);
    SIZED(m, o, n);
    FILL(o, 0.f);
    SIZED(&own, xx, n);
    SIZED(&own, yy, n);
    SIZED(&own, xy, n);
    SIZED(&own, here, n);
    const Flags in = inward(&own, on, w, h, 7);
    for (int k = 0; k < 2; k++) {
        const Floats l = sides_blur(&own, light, &in, w, h, S[k], threads);
        for (size_t i = 0; i < n; i++) { float g[2] = {0.f, 0.f}; if (in.p[i]) slope(&l, w, i, g); xx.p[i] = g[0] * g[0]; yy.p[i] = g[1] * g[1]; xy.p[i] = g[0] * g[1]; }
        soften(&own, xx.p, w, h, 2.f * S[k]);
        soften(&own, yy.p, w, h, 2.f * S[k]);
        soften(&own, xy.p, w, h, 2.f * S[k]);
        for (size_t i = 0; i < n; i++) if (in.p[i]) { const float d = xx.p[i] - yy.p[i]; o.p[i] += S[k] * sqrtf(mostf(0.5f * (xx.p[i] + yy.p[i] - sqrtf(d * d + 4.f * xy.p[i] * xy.p[i])), 0.f)); }
    }
    for (size_t i = 0; i < n; i++) here.p[i] = on->p[i] ? 1.f : 0.f;
    soften(&own, o.p, w, h, 0.25f * side);
    soften(&own, here.p, w, h, 0.25f * side);
    for (size_t i = 0; i < n; i++) o.p[i] /= 0.35f + here.p[i];
    mem_close(&own);
    return o;
}
PhotoInner photo_inner(Mem *m, const BodyOf *clay, const Mesh *s, const PhotoStage *g, unsigned threads) {
    const size_t gw = g->g.w, gh = g->g.h;
    size_t many = 0;
    for (size_t i = 0; i < gw * gh; i++) many += g->g.want.on.p[i];
    const float k = leastf((float)ACROSS / mostf(sqrtf((float)many), 1.f), 1.f);
    const size_t to[2] = {place((double)mostf(roundf((float)gw * k), 8.f)), place((double)mostf(roundf((float)gh * k), 8.f))}, n = to[0] * to[1];
    PhotoInner o = {.w = to[0], .h = to[1], .by = (float)gw / (float)to[0], .side = 0.45f * k * sqrtf((float)many)};
    Mem own;
    mem_open(&own);
    Rgbas there = {0};
    SIZED(&own, there, gw * gh);
    for (size_t i = 0; i < there.n; i++) { const uint8_t x = g->g.want.on.p[i] ? 255 : 0; there.p[i] = (Rgba){{x, x, x, 255}}; }
    there = snap_shrink(&own, gw, gh, &AT(there, 0), to, threads);
    const Rgbas want = snap_shrink(&own, gw, gh, &AT(g->g.want.px, 0), to, threads);
    const SeePhoto mine = see_photo(&own, clay, s, &g->cam, to, 2, (SeeLight){-20.f, 50.f, 1.f, false, false}, threads);
    Floats a = {0}, b = {0}, round_ = {0};
    V3s lab[2] = {{0}, {0}};
    for (int k = 0; k < 2; k++) { SIZED(&own, lab[k], n); subject_labs(k ? &AT(mine.px, 0) : &AT(want, 0), n, threads, lab[k].p); }
    SIZED(&own, a, n);
    SIZED(&own, b, n);
    SIZED(&own, round_, n);
    SIZED(m, o.on, n);
    SIZED(m, o.both, n);
    for (size_t i = 0; i < n; i++) {
        o.on.p[i] = there.p[i].c[0] >= 128;
        o.both.p[i] = o.on.p[i] && mine.px.p[i].c[3] >= 128;
        a.p[i] = lab[0].p[i].c[0];
        b.p[i] = lab[1].p[i].c[0];
    }
    o.much = going_on(m, &a, &o.on, to[0], to[1], o.side, threads);
    const Flags in = inward(&own, &o.both, to[0], to[1], 4);
    float held = 0.f, most_ = 0.f;
    for (size_t i = 0; i < n; i++) { round_.p[i] = in.p[i] ? 1.f : 0.f; held += round_.p[i]; most_ = mostf(most_, o.much.p[i]); }
    SIZED(m, o.like, n);
    FILL(o.like, 0.f);
    if (held > 400.f && most_ > 0.002f) {
        soften(&own, round_.p, to[0], to[1], (float)ACROSS / 90.f);
        const Runs p = runs_of(&own, &a, &o.both, &in, &round_, held, to[0], to[1], threads), q = runs_of(&own, &b, &o.both, &in, &round_, held, to[0], to[1], threads);
        Floats sum[3] = {{0}, {0}, {0}};
        double all[3] = {0., 0., 0.};
        for (int j = 0; j < 3; j++) { SIZED(&own, sum[j], n); FILL(sum[j], 0.f); }
        for (int j = 0; j < WAYS; j++) for (size_t i = 0; i < n; i++) { const float x = p.way[j].p[i], y = q.way[j].p[i]; sum[0].p[i] += x * y; sum[1].p[i] += x * x; sum[2].p[i] += y * y; }
        for (int j = 0; j < 3; j++) { for (size_t i = 0; i < n; i++) all[j] += (double)sum[j].p[i]; soften(&own, sum[j].p, to[0], to[1], 0.25f * o.side); }
        o.is = all[1] > 0. && all[2] > 0.;
        if (o.is) o.alike = (float)(all[0] / sqrt(all[1] * all[2]));
        for (size_t i = 0; i < n; i++) { const float x = sum[1].p[i] * sum[2].p[i]; o.like.p[i] = x > 1e-12f ? withinf(sum[0].p[i] / sqrtf(x), -1.f, 1.f) : 0.f; }
    }
    mem_close(&own);
    return o;
}

// ---- which places
/// A box of a side round a place, in the ground's pixels, moved a little (`reach` twentieths of its side at most) to where it cuts through the thing least: a whole head rather than three quarters of one.
static void framed(const PhotoInner *o, float side, int reach, size_t x, size_t y, int64_t box[4]) {
    const int64_t w = (int64_t)o->w, h = (int64_t)o->h, c = whole((double)leastf(roundf(side), (float)(w < h ? w : h)));
    float best = FLT_MAX;
    // How much of the thing each box holds, by sums over all that is above and left.
    Mem own;
    mem_open(&own);
    Ids sum = {0};
    SIZED(&own, sum, (o->w + 1) * (o->h + 1));
    FILL(sum, 0u);
    for (size_t k = 0; k < o->on.n; k++) { const size_t i = (k / o->w + 1) * (o->w + 1) + k % o->w + 1; sum.p[i] = sum.p[i - 1] + sum.p[i - o->w - 1] - sum.p[i - o->w - 2] + (o->on.p[k] ? 1u : 0u); }
    for (int j = -reach; j <= reach; j++) for (int i = -reach; i <= reach; i++) {
        int64_t l = (int64_t)x - c / 2 + whole((double)((float)i * 0.05f * side)), t = (int64_t)y - c / 2 + whole((double)((float)j * 0.05f * side));
        l = l < 0 ? 0 : l > w - c ? w - c : l;
        t = t < 0 ? 0 : t > h - c ? h - c : t;
        float cut = 0.f;
        for (int64_t k = 0; k < c; k++) {
            const size_t row = (size_t)((t + k) * w + l), col = (size_t)(t * w + l + k);
            cut += (float)(AT(o->on, row) + AT(o->on, row + (size_t)c - 1) + AT(o->on, col) + AT(o->on, col + (size_t)((c - 1) * w)));
        }
        const size_t a = (size_t)(t * (w + 1) + l), d = a + (size_t)(c * (w + 1)), side_ = (size_t)c;
        const float held = (float)(AT(sum, d + side_) + AT(sum, a) - AT(sum, a + side_) - AT(sum, d)) / (float)(c * c), at = cut / (float)c + 0.7f * (1.f - held) + 0.02f * hypotf((float)i, (float)j);
        if (at < best) { best = at; box[0] = l; box[1] = t; box[2] = l + c; box[3] = t + c; }
    }
    mem_close(&own);
}
/// Where the middle of a box is on the model, or what of the model is nearest to that; false: there is nothing of it.
static bool on_model(const PhotoShown *s, PhotoClose *p) {
    const SeeSeen *g = &s->stage->rim.seen;
    const float mx = 0.5f * (p->box[0] + p->box[2]), my = 0.5f * (p->box[1] + p->box[3]);
    float best = FLT_MAX;
    size_t at = SIZE_MAX;
    for (size_t y = place((double)p->box[1]); y < g->h && (float)y < p->box[3]; y++) for (size_t x = place((double)p->box[0]); x < g->w && (float)x < p->box[2]; x++) {
        const float d = ((float)x - mx) * ((float)x - mx) + ((float)y - my) * ((float)y - my);
        if (d < best && g->tri.p[y * g->w + x] != SEE_NONE) { best = d; at = y * g->w + x; }
    }
    if (at == SIZE_MAX) return false;
    p->at = photo_there(g, &s->stage->cam, at);
    p->tri = g->tri.p[at];
    return true;
}
PhotoCloses photo_closest(Mem *m, const PhotoShown *all, size_t n, size_t most_) {
    PhotoCloses out = {0};
    Mem own;
    mem_open(&own);
    struct { size_t n; Flags gone; float usual, top, high; } *known = mem_grow(&own, NULL, &(size_t){0}, n + 1, sizeof *known);
    for (size_t i = 0; i < n; i++) {
        const PhotoInner *o = all[i].inner;
        double sum = 0.;
        size_t many = 0, lo = SIZE_MAX, hi = 0;
        known[i].n = 0;
        known[i].gone = (Flags){0};
        SIZED(&own, known[i].gone, o->on.n);
        FILL(known[i].gone, 0);
        for (size_t k = 0; k < o->on.n; k++) if (o->on.p[k]) { sum += (double)o->much.p[k]; many++; if (lo == SIZE_MAX) lo = k / o->w; hi = k / o->w; }
        known[i].usual = many ? (float)(sum / (double)many) : 0.f;
        known[i].top = many ? (float)lo : 0.f;
        known[i].high = many ? (float)(hi - lo + 1) : 1.f;
    }
    while (out.n < most_) {
        const bool first = !out.n;
        float best = 0.f;
        size_t shot = 0, at = 0;
        for (size_t i = 0; i < n; i++) {
            const PhotoInner *o = all[i].inner;
            if (!o->is || !(known[i].usual > 0.f)) continue;
            // What is shown already of one photograph says less than the first of another.
            const float by = (first ? 1.f : known[i].n ? 0.6f : 1.f) / known[i].usual;
            for (size_t k = 0; k < o->much.n; k++) {
                if (!o->both.p[k] || known[i].gone.p[k]) continue;
                const float x = o->much.p[k] * by * (first ? 1.2f - 0.6f * ((float)(k / o->w) - known[i].top) / known[i].high : 1.f - mostf(o->like.p[k], 0.f));
                if (x > best) { best = x; shot = i; at = k; }
            }
        }
        if (!(best > 0.f)) break;
        const PhotoInner *o = all[shot].inner;
        int64_t b[4] = {0};
        framed(o, o->side * (first ? 1.3f : 1.f), first ? 6 : 2, at % o->w, at / o->w, b);
        PhotoClose p = {.shot = shot, .alike = o->like.p[at]};
        for (int k = 0; k < 4; k++) p.box[k] = leastf((float)b[k] * o->by, (float)(k % 2 ? all[shot].stage->g.h : all[shot].stage->g.w));
        known[shot].n++;
        const bool is = on_model(&all[shot], &p);
        // Nothing round it again, in no photograph.
        for (size_t i = 0; i < n; i++) {
            const PhotoInner *q = all[i].inner;
            V2 mid = {{(float)(b[0] + b[2]) / 2.f, (float)(b[1] + b[3]) / 2.f}};
            if (i != shot) {
                if (!is) continue;
                mid = see_at(&all[i].stage->cam, p.at);
                mid = (V2){{mid.c[0] * (float)q->w, mid.c[1] * (float)q->h}};
            }
            const float far = 0.75f * q->side * (first && i == shot ? 1.15f : 1.f);
            for (size_t k = 0; k < q->on.n; k++) known[i].gone.p[k] |= (fabsf((float)(k % q->w) - mid.c[0]) < far && fabsf((float)(k / q->w) - mid.c[1]) < far) || (i == shot && k == at);
        }
        if (is) PUSH(m, out, p);
    }
    mem_close(&own);
    return out;
}

// ---- drawn
static float light_of(Rgba c) { return 0.299f * (float)c.c[0] + 0.587f * (float)c.c[1] + 0.114f * (float)c.c[2]; }
/// The dark and the light of what is there, but for the few darkest and lightest.
static bool from_to(const Rgbas *px, const Flags *on, float lo, float hi, float out[2]) {
    size_t many[256] = {0}, n = 0, sum = 0;
    for (size_t i = 0; i < px->n; i++) if (AT(*on, i)) { many[place((double)leastf(light_of(px->p[i]), 255.f))]++; n++; }
    out[0] = out[1] = -1.f;
    for (int i = 0; i < 256; i++) {
        sum += many[i];
        if (out[0] < 0.f && (float)sum >= lo * (float)n) out[0] = (float)i;
        if (out[1] < 0.f && (float)sum >= hi * (float)n) out[1] = (float)i;
    }
    return n > 20 && out[1] > out[0] + 1.f;
}
/// A pixel as light as it would be if what is `from` dark to light went over what is `to`.
static Rgba lit_as(Rgba c, const float from[2], const float to[2]) {
    const float l = light_of(c), is = withinf(to[0] + (l - from[0]) * (to[1] - to[0]) / (from[1] - from[0]), 0.f, 255.f), by = is / mostf(l, 1.f);
    for (int k = 0; k < 3; k++) c.c[k] = (uint8_t)place((double)withinf((float)c.c[k] * by, 0.f, 255.f));
    return c;
}
static void cell(Mem *m, SeePaper *p, const PhotoCell *c, size_t left, size_t top) {
    static const float CLAY[2] = {38.f, 222.f};
    const ApartGround *g = &c->stage.g;
    const size_t w = g->w, h = g->h, y0 = top + 9;
    const Rgba pale = {{230, 232, 236, 255}};
    float theirs[2], own[2], grey[2];
    const bool as = from_to(&g->want.px, &g->want.on, 0.05f, 0.97f, theirs) && from_to(&c->stage.shot.px, &g->mine.on, 0.05f, 0.97f, own), clay = from_to(&c->clay.px, &g->mine.on, 0.02f, 0.99f, grey);
    see_say(p, ask_say(m, "%c %s", c->letter, c->head), (int64_t)left + 1, (int64_t)top + 1, 1, pale);
    size_t x0 = left;
    for (int k = 0; k < 3; k++) {
        if (k == 1 && !c->lit) continue;
        if (k) see_say(p, k == 1 ? "YOURS, AS LIGHT AS THE PHOTO" : "YOURS AS CLAY", (int64_t)x0 + 1, (int64_t)top + 1, 1, pale);
        for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
            Rgba q = AT(*(k == 2 ? &c->clay.px : k ? &c->stage.shot.px : &g->want.px), y * w + x);
            if (k == 1 && c->grey) { const uint8_t v = (uint8_t)place((double)light_of(q)); q = (Rgba){{v, v, v, q.c[3]}}; }
            if (k == 1 && as) q = lit_as(q, own, theirs);
            if (k == 2 && clay) q = lit_as(q, grey, CLAY);
            see_dot(p, (int64_t)(x0 + x), (int64_t)(y0 + y), q);
        }
        x0 += w + 3;
    }
}
SeePaper photo_cells(Mem *m, const SeePaper *over, const PhotoCells *cells) {
    enum { HEAD = 9, WIDE = 1230 };
    struct { size_t x, y; } *at = mem_grow(m, NULL, &(size_t){0}, cells->n + 1, sizeof *at);
    size_t w = over->w, h = over->h;
    for (size_t i = 0, x = 0, y = over->h + 3, high = 0; i < cells->n; i++) {
        const PhotoCell *c = &cells->p[i];
        const size_t wide = c->stage.g.w * (c->lit ? 3 : 2) + (c->lit ? 6 : 3), tall = c->stage.g.h + HEAD;
        if (x && x + wide > WIDE) { x = 0; y += high + 3; high = 0; }
        at[i].x = x;
        at[i].y = y;
        x += wide;
        high = tall > high ? tall : high;
        w = x > w ? x : w;
        h = y + high > h ? y + high : h;
        x += 6;
    }
    SeePaper p = see_paper(m, w, h);
    for (size_t y = 0; y < over->h; y++) copy(SPAN(p.px, y * w, over->w), SPAN(over->px, y * over->w, over->w), over->w * sizeof *p.px.p);
    for (size_t i = 0; i < cells->n; i++) cell(m, &p, &cells->p[i], at[i].x, at[i].y);
    return p;
}

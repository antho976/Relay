// See in.h.
#include "photo/in.h"

/// A part of the plate at a size: averaged down, or drawn larger between its pixels.
static ApartSide part_of(Mem *m, const PlateOf *p, const CutOf *c, const float b[4], const size_t to[2], unsigned threads) {
    Rgbas px = {0};
    Flags on = {0};
    SIZED(m, px, to[0] * to[1]);
    SIZED(m, on, to[0] * to[1]);
    const float kx = (b[2] - b[0]) / (float)to[0], ky = (b[3] - b[1]) / (float)to[1];
    // As many places of a pixel as it has pixels of the plate in it.
    const size_t nx = place((double)ceilf(mostf(kx, 1.f))), ny = place((double)ceilf(mostf(ky, 1.f))), many = nx * ny;
    for (size_t y = 0; y < to[1]; y++) for (size_t x = 0; x < to[0]; x++) {
        float sum[3] = {0.f}, in = 0.f;
        for (size_t j = 0; j < many; j++) {
            const float u = withinf(b[0] + ((float)x + ((float)(j % nx) + 0.5f) / (float)nx) * kx - 0.5f, 0.f, (float)p->w - 1.f), v = withinf(b[1] + ((float)y + ((float)(j / nx) + 0.5f) / (float)ny) * ky - 0.5f, 0.f, (float)p->h - 1.f);
            const size_t x0 = place((double)u), y0 = place((double)v), x1 = x0 + 1 < p->w ? x0 + 1 : x0, y1 = y0 + 1 < p->h ? y0 + 1 : y0, at[4] = {y0 * p->w + x0, y0 * p->w + x1, y1 * p->w + x0, y1 * p->w + x1};
            const float fx = u - (float)x0, fy = v - (float)y0, k[4] = {(1.f - fx) * (1.f - fy), fx * (1.f - fy), (1.f - fx) * fy, fx * fy};
            for (int q = 0; q < 4; q++) { const Rgba e = AT(p->px, at[q]); for (int i = 0; i < 3; i++) sum[i] += (float)e.c[i] * k[q]; in += AT(c->mask, at[q]) ? k[q] : 0.f; }
        }
        Rgba *o = &px.p[y * to[0] + x];
        for (int i = 0; i < 3; i++) o->c[i] = (uint8_t)place((double)(sum[i] / (float)many + 0.5f));
        o->c[3] = 255;
        on.p[y * to[0] + x] = in >= 0.5f * (float)many;
    }
    return sides_side(m, px, on, threads);
}
/// Gaps one sees through, and dark hollows that look like the ground: where the two differ, a patch of the photograph that has the colour of the ground at that
/// height is ground, and one that has nothing of it is not. A cut leaves small ones to whoever knows the model.
static void gaps(ApartGround *g) {
    Mem own;
    mem_open(&own);
    const size_t w = g->w, h = g->h;
    V3s ground = {0}, body = {0};
    Floats many = {0}, whole_ = {0};
    SIZED(&own, ground, h);
    SIZED(&own, body, h);
    SIZED(&own, many, h);
    SIZED(&own, whole_, h);
    for (size_t i = 0; i < h; i++) { ground.p[i] = body.p[i] = v3(0.f, 0.f, 0.f); many.p[i] = whole_.p[i] = 0.f; }
    for (size_t i = 0; i < w * h; i++) {
        if (!g->want.on.p[i] && !g->mine.on.p[i]) { ground.p[i / w] = add(ground.p[i / w], g->want.lab.p[i]); many.p[i / w] += 1.f; }
        if (g->want.on.p[i] && g->mine.on.p[i]) { body.p[i / w] = add(body.p[i / w], g->want.lab.p[i]); whole_.p[i / w] += 1.f; }
    }
    // Of what only the photograph has, first what looks like the ground by itself: a gap and the limb beside it are one patch, and neither on the whole.
    for (int turn = -1; turn < 2; turn++) {
        const size_t least_ = turn < 0 ? h / 60 * (h / 60) + 6 : 6;
        Flags odd = {0};
        Ids of;
        CutLumps lumps;
        V3s mean = {0};
        SIZED(&own, odd, w * h);
        for (size_t i = 0; i < w * h; i++) {
            odd.p[i] = turn > 0 ? !g->want.on.p[i] && g->mine.on.p[i] : g->want.on.p[i] && !g->mine.on.p[i];
            if (turn >= 0 || !odd.p[i]) continue;
            const float n = many.p[i / w], c = whole_.p[i / w];
            odd.p[i] = n > 0.f && c > 0.f && len(sub(g->want.lab.p[i], mul(ground.p[i / w], 1.f / n))) < 0.5f * len(sub(g->want.lab.p[i], mul(body.p[i / w], 1.f / c)));
        }
        subject_pieces(&own, odd.p, w, h, false, &of, &lumps);
        SIZED(&own, mean, lumps.n);
        FILL(mean, ((V3){{0.f}}));
        for (size_t i = 0; i < w * h; i++) if (odd.p[i]) AT(mean, of.p[i]) = add(mean.p[of.p[i]], mul(g->want.lab.p[i], 1.f / (float)lumps.p[of.p[i]].n));
        Flags flip = {0};
        SIZED(&own, flip, lumps.n);
        for (size_t k = 0; k < lumps.n; k++) {
            const CutLump *l = &lumps.p[k];
            const size_t about = h / 25 + 1, from = l->b[1] > about ? l->b[1] - about : 0, to = l->b[3] + about < h ? l->b[3] + about : h;
            V3 a = v3(0.f, 0.f, 0.f), b = a;
            float n = 0.f, c = 0.f;
            for (size_t y = from; y < to; y++) { a = add(a, ground.p[y]); n += many.p[y]; b = add(b, body.p[y]); c += whole_.p[y]; }
            flip.p[k] = 0;
            if (n < 20.f || c < 20.f || l->n < least_) continue;
            const float out = len(sub(mean.p[k], mul(a, 1.f / n))), in = len(sub(mean.p[k], mul(b, 1.f / c)));
            flip.p[k] = turn > 0 ? in < 0.4f * out && out > 0.12f : out < 0.4f * in && in > 0.12f;
        }
        for (size_t i = 0; i < w * h; i++) if (odd.p[i] && flip.p[of.p[i]]) g->want.on.p[i] = turn > 0;
    }
    mem_close(&own);
}
PhotoStage photo_stage(Mem *m, const BodyOf *b, const Mesh *s, const PlateOf *plate, const CutOf *cut, const Eye *eye, const float box[4], const size_t to[2], bool mend, SeeLight *lit, bool lit_is, unsigned threads) {
    PhotoStage o = {.g = {.w = to[0], .h = to[1], .threads = threads}};
    const float w = (float)plate->w, h = (float)plate->h;
    const size_t n = to[0] * to[1];
    copy(o.box, box, sizeof o.box);
    o.g.want = part_of(m, plate, cut, box, to, threads);
    const SeeCam all = {*eye, {0.f, 0.f}};
    o.cam = see_crop(&all, (float[4]){box[0] / w, box[1] / h, box[2] / w, box[3] / h});
    o.rim.seen = see_seen(m, s, &o.cam, to, NULL, threads);
    Flags on = {0}, both = {0};
    SIZED(m, on, n);
    SIZED(m, both, n);
    for (size_t i = 0; i < n; i++) { on.p[i] = o.rim.seen.tri.p[i] != SEE_NONE; both.p[i] = on.p[i] && o.g.want.on.p[i]; }
    if (!lit_is) {
        const V3s face = see_facing(m, s, &o.cam, &o.rim.seen, threads);
        Floats l = {0};
        float by[3];
        SIZED(m, l, n);
        for (size_t i = 0; i < n; i++) l.p[i] = o.g.want.lab.p[i].c[0];
        l = sides_blur(m, &l, &o.g.want.on, to[0], to[1], (float)to[1] / 90.f, threads);
        *lit = SEE_LIGHT;
        if (sides_lit(&l, &face, &both, by) && by[2] > 0.1f) *lit = (SeeLight){withinf(by[0], -80.f, 80.f), withinf(by[1], -10.f, 75.f), 1.f, false, false};
    }
    o.shot = see_photo(m, b, s, &o.cam, to, mend || n > 200000 ? 1 : 2, *lit, threads);
    Rgbas px = {0};
    SIZED(m, px, n);
    copy(px.p, o.shot.px.p, n * sizeof *px.p);
    o.g.mine = sides_side(m, px, on, threads);
    if (mend) { sides_mend(&o.g); gaps(&o.g); }
    return o;
}
static uint8_t grey(Rgba c) { return (uint8_t)(((uint32_t)c.c[0] * 77 + (uint32_t)c.c[1] * 150 + (uint32_t)c.c[2] * 29) >> 8); }
static void drawn(Mem *m, SeePaper *p, const PhotoRow *r, size_t left, size_t top, unsigned threads) {
    enum { HEAD = 9 };
    const ApartGround *g = &r->stage->g;
    const size_t w = r->to[0], h = r->to[1];
    Rgbas on[2] = {{0}, {0}};
    for (int k = 0; k < 2; k++) {
        const Flags *f = k ? &g->mine.on : &g->want.on;
        SIZED(m, on[k], f->n);
        for (size_t i = 0; i < f->n; i++) { const uint8_t x = f->p[i] ? 255 : 0; on[k].p[i] = (Rgba){{x, x, x, 255}}; }
        on[k] = snap_shrink(m, g->w, g->h, &AT(on[k], 0), r->to, threads);
    }
    const int64_t next = (int64_t)w + 3, from = (int64_t)left, l = r->less ? from - next : from, t = (int64_t)top + HEAD;
    const Rgba pale = {{230, 232, 236, 255}};
    const Rgbas want = snap_shrink(m, g->w, g->h, &AT(g->want.px, 0), r->to, threads), mine = snap_shrink(m, g->w, g->h, &AT(r->stage->shot.px, 0), r->to, threads);
    if (r->across) {
        const Rgbas two = snap_shrink(m, g->w, g->h, &AT(r->across->shot.px, 0), r->to, threads);
        for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) for (int k = 0; k < 3; k++) see_dot(p, l + (int64_t)x + k * next, t + (int64_t)y, AT(*(k == 2 ? &two : k ? &mine : &want), y * w + x));
        see_say(p, r->head, l + 1, (int64_t)top + 1, 1, pale);
        for (int k = 0; k < 2; k++) see_say(p, ask_say(m, "%c: %s %.0f", 'A' + k, r->level ? "TILT" : "TURN", (double)r->turn[k]), l + (k + 1) * next + 1, (int64_t)top + 1, 1, pale);
        return;
    }
#define IN(k, i) (AT(on[k], i).c[0] >= 128)
#define EDGE(k, i) (IN(k, i) && ((x && !IN(k, i - 1)) || (x + 1 < w && !IN(k, i + 1)) || (y && !IN(k, i - w)) || (y + 1 < h && !IN(k, i + w))))
    // Both as light as each other on the whole, so that one does not hide the other.
    double sum[2] = {0., 0.}, n = 1.;
    for (size_t i = 0; i < w * h; i++) if (IN(0, i) && IN(1, i)) { sum[0] += grey(want.p[i]); sum[1] += grey(mine.p[i]); n += 1.; }
    const float by = withinf((float)((sum[0] + n) / (sum[1] + n)), 0.4f, 3.f);
    for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
        const size_t i = y * w + x;
        const int64_t px = l + (int64_t)x, py = (int64_t)y + t;
        const Rgba a = want.p[i], b = mine.p[i];
        const bool theirs = IN(0, i), own = IN(1, i);
        if (!r->less) see_dot(p, px, py, a);
        see_dot(p, px + next, py, b);
        const float ga = (float)grey(a), gb = own ? leastf((float)grey(b) * by, 255.f) : ga;
        const uint8_t v = (uint8_t)place((double)((ga + gb) * 0.5f * (theirs || own ? 1.f : 0.45f)));
        see_dot(p, px + 2 * next, py, (Rgba){{v, v, v, 255}});
        if (theirs && !own) see_dot(p, px + 2 * next, py, (Rgba){{240, 60, 50, 190}});
        if (!theirs && own) see_dot(p, px + 2 * next, py, (Rgba){{60, 130, 255, 190}});
        if (EDGE(0, i)) see_dot(p, px + 2 * next, py, (Rgba){{255, 214, 90, 235}});
    }
#undef IN
#undef EDGE
    if (!r->less) see_say(p, r->head, l + 1, (int64_t)top + 1, 1, pale);
    see_say(p, r->less ? ask_say(m, "YOURS AS %s", r->head) : "YOURS", l + next + 1, (int64_t)top + 1, 1, pale);
    see_say(p, w > 150 ? "BOTH: RED MISSING, BLUE TOO MUCH" : "RED MISSING", l + 2 * next + 1, (int64_t)top + 1, 1, pale);
    for (size_t i = 0; i < r->frames.n; i++) for (int k = r->less ? 1 : 0; k < 2; k++) {
        const PhotoFrame *f = &r->frames.p[i];
        const float kx = (float)w / (float)g->w, ky = (float)h / (float)g->h;
        const int64_t x = whole((double)(f->box[0] * kx)) + l + k * next, y = whole((double)(f->box[1] * ky)) + t, wide = whole((double)((f->box[2] - f->box[0]) * kx)), high = whole((double)((f->box[3] - f->box[1]) * ky));
        see_frame(p, x, y, wide, high, (Rgba){{120, 235, 160, 255}});
        see_say(p, ask_say(m, "%c", f->letter), x + 3, y + 3, 2, (Rgba){{120, 235, 160, 255}});
    }
    for (size_t i = r->marks.n; i; i--) for (int k = r->less ? 1 : 0; k < 3; k += r->less ? 1 : 2) {
        const float kx = (float)w / (float)g->w, ky = (float)h / (float)g->h;
        const int64_t x = whole((double)(r->marks.p[i - 1].c[0] * kx)) + l + k * next, y = whole((double)(r->marks.p[i - 1].c[1] * ky)) + t, right = l + (int64_t)w - 10 + k * next, end = t + (int64_t)h - 14;
        // Beside the place, not on it.
        int64_t tx = x + 5, ty = y + 3;
        tx = tx > right ? x - 14 : tx;
        ty = ty > end ? end : ty;
        for (int d = -1; d < 2; d++) for (int e = -1; e < 2; e++) see_dot(p, x + d, y + e, (Rgba){{255, 240, 120, 255}});
        see_say(p, ask_say(m, "%u", AT(r->numbers, i - 1)), tx < l + k * next ? l + k * next : tx, ty, 2, (Rgba){{255, 240, 120, 255}});
    }
}
SeePaper photo_paper(Mem *m, const PhotoRows *rows, unsigned threads) {
    enum { HEAD = 9, WIDE = 1500, GAP = 6 };
    // Beside each other while there is room, then below.
    struct { size_t x, y; } *at = mem_grow(m, NULL, &(size_t){0}, rows->n + 1, sizeof *at);
    size_t w = 1, h = 1;
    for (size_t i = 0, x = 0, y = 0, high = 0; i < rows->n; i++) {
        const size_t wide = rows->p[i].to[0] * (rows->p[i].less ? 2 : 3) + 6, tall = rows->p[i].to[1] + HEAD;
        if (x && x + wide > WIDE) { x = 0; y += high + 2; high = 0; }
        at[i].x = x;
        at[i].y = y;
        x += wide;
        high = tall > high ? tall : high;
        w = x > w ? x : w;
        h = y + high > h ? y + high : h;
        x += GAP;
    }
    SeePaper p = see_paper(m, w, h);
    for (size_t i = 0; i < rows->n; i++) drawn(m, &p, &rows->p[i], at[i].x, at[i].y, threads);
    return p;
}
